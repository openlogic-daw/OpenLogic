/*
 * OpenLogic - the MIDI effects as LV2 plug-ins
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cstring>
#include <ctime>
#include <string>

#ifdef HAVE_LV2_1_18_6
#include <lv2/atom/atom.h>
#include <lv2/atom/util.h>
#include <lv2/core/lv2.h>
#include <lv2/midi/midi.h>
#include <lv2/state/state.h>
#include <lv2/time/time.h>
#include <lv2/urid/urid.h>
#else
#include <lv2/lv2plug.in/ns/ext/atom/atom.h>
#include <lv2/lv2plug.in/ns/ext/atom/util.h>
#include <lv2/lv2plug.in/ns/ext/midi/midi.h>
#include <lv2/lv2plug.in/ns/ext/state/state.h>
#include <lv2/lv2plug.in/ns/ext/time/time.h>
#include <lv2/lv2plug.in/ns/ext/urid/urid.h>
#include <lv2/lv2plug.in/ns/lv2core/lv2.h>
#endif

#include "midi.h"

using namespace OpenLogicMidi;

/* The ports of each effect, in this order: the controls, the meters, the keys
 * that sound if it tells them, the tempo, the switch, the MIDI input and the
 * output. The host switches the effect off with a port of ours, so that we can
 * end the notes that sound */

static char const* const uri_start = "urn:openlogic:midi:";

/** ports for the keys that sound: 22 in each one, that a float can hold */
static const int key_ports = 6;
static const int key_bits  = 22;

/** the numbers that the host gives to the names that we need */
struct Names {
	LV2_URID blank;
	LV2_URID object;
	LV2_URID sequence;
	LV2_URID type_double;
	LV2_URID type_float;
	LV2_URID type_int;
	LV2_URID type_long;
	LV2_URID chunk;
	LV2_URID midi;
	LV2_URID position;
	LV2_URID bar;
	LV2_URID bar_beat;
	LV2_URID beats_per_bar;
	LV2_URID beat_unit;
	LV2_URID speed;
	LV2_URID memory;
};

struct Plugin {
	Kind                kind;
	Effect*             effect;
	std::vector<float*> ports;
	int                 keys;
	int                 tempo;
	int                 enabled;
	int                 in;
	int                 out;
	bool                fresh;
	bool                active;
	Names               names;
	/** what the effect remembers while there is none */
	std::vector<float>  memory;
	/** channel and key of the notes that sounded when it was stopped */
	std::vector<int>    ends;
	double              rate;
	/** how much the output can hold */
	uint32_t            room;
};

static std::vector<Kind> const&
kinds ()
{
	static std::vector<Kind> all;
	if (all.empty ()) {
		add_arpeggiator (all);
		add_chords (all);
		add_events (all);
		add_modulator (all);
	}
	return all;
}

static bool
learn_names (Names& n, const LV2_Feature* const* features)
{
	for (int i = 0; features && features[i]; ++i) {
		if (strcmp (features[i]->URI, LV2_URID__map) == 0) {
			LV2_URID_Map* m = (LV2_URID_Map*) features[i]->data;
			n.blank         = m->map (m->handle, LV2_ATOM__Blank);
			n.object        = m->map (m->handle, LV2_ATOM__Object);
			n.sequence      = m->map (m->handle, LV2_ATOM__Sequence);
			n.type_double   = m->map (m->handle, LV2_ATOM__Double);
			n.type_float    = m->map (m->handle, LV2_ATOM__Float);
			n.type_int      = m->map (m->handle, LV2_ATOM__Int);
			n.type_long     = m->map (m->handle, LV2_ATOM__Long);
			n.chunk         = m->map (m->handle, LV2_ATOM__Chunk);
			n.midi          = m->map (m->handle, LV2_MIDI__MidiEvent);
			n.position      = m->map (m->handle, LV2_TIME__Position);
			n.bar           = m->map (m->handle, LV2_TIME__bar);
			n.bar_beat      = m->map (m->handle, LV2_TIME__barBeat);
			n.beats_per_bar = m->map (m->handle, LV2_TIME__beatsPerBar);
			n.beat_unit     = m->map (m->handle, LV2_TIME__beatUnit);
			n.speed         = m->map (m->handle, LV2_TIME__speed);
			n.memory        = m->map (m->handle, "urn:openlogic:memory");
			return true;
		}
	}
	return false;
}

static LV2_Handle
instantiate (const LV2_Descriptor* descriptor, double rate, const char*, const LV2_Feature* const* features)
{
	Names names;
	if (!learn_names (names, features)) {
		return 0;
	}
	for (size_t i = 0; i < kinds ().size (); ++i) {
		Kind const& k = kinds ()[i];
		if (strcmp (descriptor->URI + strlen (uri_start), k.name) != 0) {
			continue;
		}
		Plugin* self  = new Plugin;
		int     n     = k.controls + k.meters;
		self->kind    = k;
		self->rate    = rate;
		self->effect  = 0;
		self->names   = names;
		self->keys    = k.keys ? n : -1;
		n += k.keys ? key_ports : 0;
		self->tempo   = n++;
		self->enabled = n++;
		self->in      = n++;
		self->out     = n++;
		self->ports.assign (n, 0);
		self->fresh  = true;
		self->active = true;
		self->room   = 0;
		return self;
	}
	return 0;
}

static void
connect_port (LV2_Handle handle, uint32_t port, void* data)
{
	Plugin* self = (Plugin*) handle;
	if (port < self->ports.size ()) {
		self->ports[port] = (float*) data;
	}
}

static void
deactivate (LV2_Handle handle)
{
	Plugin* self = (Plugin*) handle;
	if (self->effect && self->effect->memory ()) {
		self->memory = *self->effect->memory ();
	}
	for (int i = 0; self->effect && i < 16 * 128; ++i) {
		if (self->effect->_sounds[i / 128][i % 128] > 0) {
			self->ends.push_back (i);
		}
	}
	delete self->effect;
	self->effect = 0;
}

/** reads the controls. All at once: here nothing clicks */
static void
listen (Plugin* self)
{
	Effect& e     = *self->effect;
	bool    moved = self->fresh;
	for (int i = 0; i < self->kind.controls; ++i) {
		const double to = self->ports[i] ? *self->ports[i] : 0;
		if (std::isfinite (to) && e._p[i] != to) {
			e._p[i] = to;
			moved   = true;
		}
	}
	self->fresh = false;
	if (moved) {
		e.set ();
	}
}

static void
activate (LV2_Handle handle)
{
	static unsigned count = 0;
	Plugin*         self  = (Plugin*) handle;
	deactivate (handle);
	Effect* e  = self->kind.make ();
	e->_rate   = self->rate;
	e->_chance = (double) (time (0) % 100000) * 16 + ++count % 16;
	e->_p.assign (self->kind.controls, 0);
	e->begin ();
	if (e->memory () && e->memory ()->size () == self->memory.size ()) {
		*e->memory () = self->memory;
	}
	for (int i : self->ends) {
		e->send (0x80 + i / 128, i % 128, 64);
	}
	self->ends.clear ();
	self->effect = e;
	self->fresh  = true;
}

/** @return a number of the host, whatever its type is */
static double
number (Plugin const* self, const LV2_Atom* a, double otherwise)
{
	Names const& n = self->names;
	if (!a) {
		return otherwise;
	}
	if (a->type == n.type_float) {
		return ((const LV2_Atom_Float*) a)->body;
	}
	if (a->type == n.type_double) {
		return ((const LV2_Atom_Double*) a)->body;
	}
	if (a->type == n.type_int) {
		return ((const LV2_Atom_Int*) a)->body;
	}
	if (a->type == n.type_long) {
		return ((const LV2_Atom_Long*) a)->body;
	}
	return otherwise;
}

/** The host says where the song is when it starts, stops or jumps, but also in
 * the middle, rounded to a tick. Then our own count is the exact one */
static void
place (Plugin* self, const LV2_Atom_Object* o)
{
	Names const& n = self->names;
	if (o->body.otype != n.position) {
		return;
	}
	const LV2_Atom* bar   = 0;
	const LV2_Atom* beat  = 0;
	const LV2_Atom* per   = 0;
	const LV2_Atom* unit  = 0;
	const LV2_Atom* speed = 0;
	lv2_atom_object_get (o, n.bar, &bar, n.bar_beat, &beat, n.beats_per_bar, &per, n.beat_unit, &unit, n.speed, &speed, 0);
	Effect&    e     = *self->effect;
	const bool rolls = speed ? number (self, speed, 0) != 0 : e._rolls;
	if (beat && rolls) {
		const double b = (number (self, bar, 0) * number (self, per, 4) + number (self, beat, 0)) * 4 / hi (1, number (self, unit, 4));
		if (std::isfinite (b) && (!e._rolls || fabs (b - e._beat) > .01)) {
			e._beat = b;
		}
	}
	const bool begins = rolls && !e._rolls;
	e._rolls          = rolls;
	if (begins) {
		e.roll ();
	}
}

/** @return false if there is no room for the message */
static bool
write (Plugin* self, uint32_t frame, uint32_t size, uint8_t const* data)
{
	LV2_Atom_Sequence* s = (LV2_Atom_Sequence*) self->ports[self->out];
	struct {
		LV2_Atom_Event event;
		uint8_t        data[8];
	} m;
	if (size <= sizeof (m.data)) {
		m.event.time.frames = frame;
		m.event.body.type   = self->names.midi;
		m.event.body.size   = size;
		memcpy (m.data, data, size);
		return lv2_atom_sequence_append_event (s, self->room, &m.event) != 0;
	}
	/* a long one is copied in two parts */
	const uint32_t total = sizeof (LV2_Atom_Event) + size;
	if (self->room < s->atom.size || self->room - s->atom.size < lv2_atom_pad_size (total)) {
		return false;
	}
	LV2_Atom_Event* e = lv2_atom_sequence_end (&s->body, s->atom.size);
	e->time.frames    = frame;
	e->body.type      = self->names.midi;
	e->body.size      = size;
	memcpy (e + 1, data, size);
	s->atom.size += lv2_atom_pad_size (total);
	return true;
}

/** what the effect has sent goes to the host. What does not fit waits for the
 * next time, so that no note is left without its end */
static void
flush (Plugin* self, uint32_t frame)
{
	Effect& e = *self->effect;
	int     n = 0;
	for (; n < e._sent; ++n) {
		const uint8_t d[] = { (uint8_t) e._out[n][1], (uint8_t) (e._out[n][2] & 127), (uint8_t) (e._out[n][3] & 127) };
		if (!write (self, frame, e._out[n][0], d)) {
			break;
		}
	}
	if (n > 0) {
		std::copy (e._out[n], e._out[e._sent], e._out[0]);
		e._sent -= n;
	}
}

static void
hear (Plugin* self, uint32_t frame, const LV2_Atom* a)
{
	uint8_t const* d = (uint8_t const*) (a + 1);
	Effect&        e = *self->effect;
	if (a->size == 0) {
		return;
	}
	if (a->size > 3 || d[0] >= 0xf0 || d[0] < 0x80) {
		/* these are not for the channel: they go on as they are */
		write (self, frame, a->size, d);
		return;
	}
	const int b = a->size > 1 ? d[1] & 127 : 0, c = a->size > 2 ? d[2] & 127 : 0;
	if (self->active) {
		e.hear (d[0], b, c);
	} else {
		e.pass (d[0], b, c);
	}
}

static void
run (LV2_Handle handle, uint32_t n_samples)
{
	Plugin*                  self = (Plugin*) handle;
	Effect&                  e    = *self->effect;
	const LV2_Atom_Sequence* in   = (const LV2_Atom_Sequence*) self->ports[self->in];
	LV2_Atom_Sequence*       out  = (LV2_Atom_Sequence*) self->ports[self->out];
	if (!out) {
		return;
	}
	/* at first the host says in it how much there is */
	self->room     = out->atom.size;
	out->atom.type = self->names.sequence;
	out->body.unit = 0;
	out->body.pad  = 0;
	lv2_atom_sequence_clear (out);

	if (self->ports[self->tempo] && *self->ports[self->tempo] > 1) {
		e._bpm = *self->ports[self->tempo];
	}
	listen (self);
	const bool active = !self->ports[self->enabled] || *self->ports[self->enabled] > .5;
	if (active != self->active) {
		/* the keys that are held now will end without us */
		e.quiet ();
		self->active = active;
	}
	flush (self, 0);

	const LV2_Atom_Event* event = in ? lv2_atom_sequence_begin (&in->body) : 0;
	for (uint32_t i = 0; i < n_samples; ++i) {
		while (event && !lv2_atom_sequence_is_end (&in->body, in->atom.size, event) && event->time.frames <= (int64_t) i) {
			if (event->body.type == self->names.midi) {
				hear (self, i, &event->body);
				flush (self, i);
			} else if (event->body.type == self->names.object || event->body.type == self->names.blank) {
				place (self, (const LV2_Atom_Object*) &event->body);
			}
			event = lv2_atom_sequence_next (event);
		}
		if (active) {
			e.step ();
		} else {
			e._beat += e._bpm / 60 / e._rate;
		}
		if (e._sent > 0) {
			flush (self, i);
		}
	}

	for (int i = 0; i < self->kind.meters; ++i) {
		if (float* port = self->ports[self->kind.controls + i]) {
			*port = e._meter[i];
		}
	}
	for (int i = 0; self->keys >= 0 && i < key_ports; ++i) {
		int bits = 0;
		for (int k = 0; k < key_bits && i * key_bits + k < 128; ++k) {
			for (int c = 0; c < 16; ++c) {
				if (e._sounds[c][i * key_bits + k] > 0) {
					bits |= 1 << k;
					break;
				}
			}
		}
		if (float* port = self->ports[self->keys + i]) {
			*port = bits;
		}
	}
}

static void
cleanup (LV2_Handle handle)
{
	deactivate (handle);
	delete (Plugin*) handle;
}

/** Only Chord Trigger has something to keep: its chords */
static LV2_State_Status
save (LV2_Handle handle, LV2_State_Store_Function store, LV2_State_Handle state, uint32_t, const LV2_Feature* const*)
{
	Plugin*                   self = (Plugin*) handle;
	std::vector<float> const& m    = self->effect && self->effect->memory () ? *self->effect->memory () : self->memory;
	if (m.empty ()) {
		return LV2_STATE_SUCCESS;
	}
	return store (state, self->names.memory, &m[0], m.size () * sizeof (float), self->names.chunk, LV2_STATE_IS_POD);
}

static LV2_State_Status
restore (LV2_Handle handle, LV2_State_Retrieve_Function retrieve, LV2_State_Handle state, uint32_t, const LV2_Feature* const*)
{
	Plugin*      self  = (Plugin*) handle;
	size_t       size  = 0;
	uint32_t     type  = 0;
	uint32_t     flags = 0;
	const float* m     = (const float*) retrieve (state, self->names.memory, &size, &type, &flags);
	if (!m || type != self->names.chunk) {
		return LV2_STATE_SUCCESS;
	}
	self->memory.assign (m, m + size / sizeof (float));
	for (size_t i = 0; i < self->memory.size (); ++i) {
		self->memory[i] = std::isfinite (self->memory[i]) ? clamp (self->memory[i], 0, 255) : 0;
	}
	if (self->effect && self->effect->memory () && self->effect->memory ()->size () == self->memory.size ()) {
		std::copy (self->memory.begin (), self->memory.end (), self->effect->memory ()->begin ());
	}
	return LV2_STATE_SUCCESS;
}

static const void*
extension_data (const char* uri)
{
	static const LV2_State_Interface state = { save, restore };
	return strcmp (uri, LV2_STATE__interface) == 0 ? &state : 0;
}

LV2_SYMBOL_EXPORT
const LV2_Descriptor*
lv2_descriptor (uint32_t index)
{
	static std::vector<std::string>    uris;
	static std::vector<LV2_Descriptor> list;
	if (list.empty ()) {
		for (size_t i = 0; i < kinds ().size (); ++i) {
			uris.push_back (std::string (uri_start) + kinds ()[i].name);
		}
		for (size_t i = 0; i < uris.size (); ++i) {
			const LV2_Descriptor d = { uris[i].c_str (), instantiate, connect_port, activate, run, deactivate, cleanup, extension_data };
			list.push_back (d);
		}
	}
	return index < list.size () ? &list[index] : 0;
}
