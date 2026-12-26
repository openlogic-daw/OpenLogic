/*
 * OpenLogic - the effects as LV2 plug-ins
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include <algorithm>
#include <cstring>
#include <string>

#ifdef HAVE_LV2_1_18_6
#include <lv2/atom/atom.h>
#include <lv2/atom/util.h>
#include <lv2/core/lv2.h>
#include <lv2/state/state.h>
#include <lv2/time/time.h>
#include <lv2/urid/urid.h>
#else
#include <lv2/lv2plug.in/ns/ext/atom/atom.h>
#include <lv2/lv2plug.in/ns/ext/atom/util.h>
#include <lv2/lv2plug.in/ns/ext/state/state.h>
#include <lv2/lv2plug.in/ns/ext/time/time.h>
#include <lv2/lv2plug.in/ns/ext/urid/urid.h>
#include <lv2/lv2plug.in/ns/lv2core/lv2.h>
#endif

#include "effect.h"

using namespace OpenLogic;

/* Each effect is there twice: for two channels, and with #mono for one. In mono
 * it hears the same at both sides, and those that sound wide have two outputs.
 *
 * Its ports, in this order: the controls, the meters, the latency, the tempo,
 * the place in the song, the inputs, the side chain, the outputs. Not all have
 * all of them */

static char const* const uri_start = "urn:openlogic:";

/** samples between two looks at the controls */
static const uint32_t step = 32;

/** the numbers that the host gives to the names that we need */
struct Names {
	LV2_URID blank;
	LV2_URID object;
	LV2_URID type_double;
	LV2_URID type_float;
	LV2_URID type_int;
	LV2_URID type_long;
	LV2_URID chunk;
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
	double              rate;
	bool                mono;
	Effect*             effect;
	std::vector<float*> ports;
	/** the first ones after the meters, -1 if there is none */
	int                 latency;
	int                 tempo;
	int                 position;
	int                 in;
	int                 side;
	int                 out;
	bool                fresh;
	double              smooth;
	/** only if the host has them */
	bool                named;
	Names               names;
	/** of the song, see Effect::_beat */
	double              beat;
	/** what the effect remembers while there is none */
	std::vector<float>  memory;
};

static std::vector<Kind> const&
kinds ()
{
	static std::vector<Kind> all;
	if (all.empty ()) {
		add_amps (all);
		add_beats (all);
		add_delay (all);
		add_distortion (all);
		add_dynamics (all);
		add_eq (all);
		add_filter (all);
		add_imaging (all);
		add_metering (all);
		add_modulation (all);
		add_multi (all);
		add_pedals (all);
		add_pitch (all);
		add_reverb (all);
		add_spectral (all);
		add_utility (all);
	}
	return all;
}

static void
learn_names (Plugin* self, const LV2_Feature* const* features)
{
	self->named = false;
	for (int i = 0; features && features[i]; ++i) {
		if (strcmp (features[i]->URI, LV2_URID__map) == 0) {
			LV2_URID_Map* m = (LV2_URID_Map*) features[i]->data;
			Names&        n = self->names;
			n.blank         = m->map (m->handle, LV2_ATOM__Blank);
			n.object        = m->map (m->handle, LV2_ATOM__Object);
			n.type_double   = m->map (m->handle, LV2_ATOM__Double);
			n.type_float    = m->map (m->handle, LV2_ATOM__Float);
			n.type_int      = m->map (m->handle, LV2_ATOM__Int);
			n.type_long     = m->map (m->handle, LV2_ATOM__Long);
			n.chunk         = m->map (m->handle, LV2_ATOM__Chunk);
			n.position      = m->map (m->handle, LV2_TIME__Position);
			n.bar           = m->map (m->handle, LV2_TIME__bar);
			n.bar_beat      = m->map (m->handle, LV2_TIME__barBeat);
			n.beats_per_bar = m->map (m->handle, LV2_TIME__beatsPerBar);
			n.beat_unit     = m->map (m->handle, LV2_TIME__beatUnit);
			n.speed         = m->map (m->handle, LV2_TIME__speed);
			n.memory        = m->map (m->handle, "urn:openlogic:memory");
			self->named     = true;
		}
	}
}

static LV2_Handle
instantiate (const LV2_Descriptor* descriptor, double rate, const char*, const LV2_Feature* const* features)
{
	std::string name = descriptor->URI + strlen (uri_start);
	const bool  mono = name.size () > 5 && name.compare (name.size () - 5, 5, "#mono") == 0;
	if (mono) {
		name.resize (name.size () - 5);
	}
	for (size_t i = 0; i < kinds ().size (); ++i) {
		Kind const& k = kinds ()[i];
		if (name != k.name) {
			continue;
		}
		Plugin* self  = new Plugin;
		int     n     = k.controls + k.meters;
		self->kind    = k;
		self->rate    = rate;
		self->mono    = mono;
		self->effect  = 0;
		self->latency  = k.latency ? n++ : -1;
		self->tempo    = k.tempo ? n++ : -1;
		self->position = k.position ? n++ : -1;
		self->in       = n;
		n += mono ? 1 : 2;
		self->side = k.side ? n++ : -1;
		self->out  = n;
		n += mono && !k.wide ? 1 : 2;
		self->ports.assign (n, 0);
		self->fresh  = true;
		self->smooth = 1 - exp (-(double) step / (.008 * rate));
		self->beat   = 0;
		learn_names (self, features);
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
	delete self->effect;
	self->effect = 0;
}

/** What is not a number would stay in the filters for ever */
static double
sane (float x)
{
	return std::isfinite (x) ? x : 0;
}

/** reads the controls; says if one has moved */
static bool
listen (Plugin* self)
{
	Effect& e     = *self->effect;
	bool    moved = self->fresh;
	for (int i = 0; i < self->kind.controls; ++i) {
		const double to = self->ports[i] ? *self->ports[i] : 0;
		if (!std::isfinite (to)) {
			continue;
		}
		if (self->fresh) {
			e._raw[i] = to;
			e._p[i]   = to;
		} else if (e._raw[i] != to || e._p[i] != to) {
			const double d = to - e._p[i];
			e._raw[i]      = to;
			e._p[i]        = fabs (d) < 1e-6 + 1e-4 * fabs (to) ? to : e._p[i] + d * self->smooth;
			moved          = true;
		}
	}
	self->fresh = false;
	return moved;
}

/** A new effect remembers nothing. What takes long is done here, not in the
 * first run (); there it reads the controls again */
static void
activate (LV2_Handle handle)
{
	Plugin* self = (Plugin*) handle;
	deactivate (handle);
	Effect* e = self->kind.make ();
	e->_rate  = self->rate;
	e->_mono  = self->mono;
	e->_p.assign (self->kind.controls, 0);
	e->_raw.assign (self->kind.controls, 0);
	e->start ();
	if (e->memory () && e->memory ()->size () == self->memory.size ()) {
		*e->memory () = self->memory;
	}
	self->effect = e;
	self->fresh  = true;
	for (int i = 0; i < self->kind.controls; ++i) {
		if (!self->ports[i]) {
			return;
		}
	}
	listen (self);
	e->set ();
	self->fresh = true;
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

/** The host says where the song is when it starts, stops or jumps. In between,
 * and when it does not play, the beats are counted in run () */
static void
place (Plugin* self, const LV2_Atom_Event* event)
{
	Names const& n = self->names;
	if (event->body.type != n.object && event->body.type != n.blank) {
		return;
	}
	const LV2_Atom_Object* o = (const LV2_Atom_Object*) &event->body;
	if (o->body.otype != n.position) {
		return;
	}
	const LV2_Atom* bar   = 0;
	const LV2_Atom* beat  = 0;
	const LV2_Atom* per   = 0;
	const LV2_Atom* unit  = 0;
	const LV2_Atom* speed = 0;
	lv2_atom_object_get (o, n.bar, &bar, n.bar_beat, &beat, n.beats_per_bar, &per, n.beat_unit, &unit, n.speed, &speed, 0);
	if (!beat || number (self, speed, 1) == 0) {
		return;
	}
	const double b = (number (self, bar, 0) * number (self, per, 4) + number (self, beat, 0)) * 4 / hi (1, number (self, unit, 4));
	/* it is said all the time, rounded to a tick: our own count is the exact one */
	if (std::isfinite (b) && fabs (b - self->beat) > .01) {
		self->beat = b;
	}
}

static void
run (LV2_Handle handle, uint32_t n_samples)
{
	Plugin*      self = (Plugin*) handle;
	Effect&      e    = *self->effect;
	const bool   both = !self->mono || self->kind.wide;
	const float* il   = self->ports[self->in];
	const float* ir   = self->mono ? il : self->ports[self->in + 1];
	const float* key  = self->side >= 0 ? self->ports[self->side] : 0;
	float*       ol   = self->ports[self->out];
	float*       or_  = both ? self->ports[self->out + 1] : 0;

	if (self->tempo >= 0 && self->ports[self->tempo] && *self->ports[self->tempo] > 1) {
		e._bpm = *self->ports[self->tempo];
	}

	const LV2_Atom_Sequence* events = self->position >= 0 && self->named ? (const LV2_Atom_Sequence*) self->ports[self->position] : 0;
	const LV2_Atom_Event*    event  = events ? lv2_atom_sequence_begin (&events->body) : 0;
	const double             a_beat = e._bpm / 60 / self->rate;

	for (uint32_t from = 0; from < n_samples || self->fresh; from += step) {
		while (event && !lv2_atom_sequence_is_end (&events->body, events->atom.size, event) && event->time.frames < (int64_t) from + step) {
			place (self, event);
			event = lv2_atom_sequence_next (event);
		}
		if (listen (self)) {
			e.set ();
		}
		const uint32_t to = from + step < n_samples ? from + step : n_samples;
		for (uint32_t i = from; i < to; ++i) {
			/* the inputs may be the outputs */
			Frame s (sane (il[i]), sane (ir[i]));
			if (key) {
				e._key = Frame (sane (key[i]), sane (key[i]));
			}
			e._beat = self->beat;
			self->beat += a_beat;
			e.run (s);
			ol[i] = s.l;
			if (or_) {
				or_[i] = s.r;
			}
		}
	}

	for (int i = 0; i < self->kind.meters; ++i) {
		float* port = self->ports[self->kind.controls + i];
		if (port) {
			*port = e._meter[i];
		}
	}
	if (self->latency >= 0 && self->ports[self->latency]) {
		*self->ports[self->latency] = e._latency;
	}
}

static void
cleanup (LV2_Handle handle)
{
	deactivate (handle);
	delete (Plugin*) handle;
}

/** Only Match EQ has something to keep: its two curves */
static LV2_State_Status
save (LV2_Handle handle, LV2_State_Store_Function store, LV2_State_Handle state, uint32_t, const LV2_Feature* const*)
{
	Plugin*                   self = (Plugin*) handle;
	std::vector<float> const& m    = self->effect && self->effect->memory () ? *self->effect->memory () : self->memory;
	if (!self->named || m.empty ()) {
		return LV2_STATE_SUCCESS;
	}
	return store (state, self->names.memory, &m[0], m.size () * sizeof (float), self->names.chunk, LV2_STATE_IS_POD);
}

static LV2_State_Status
restore (LV2_Handle handle, LV2_State_Retrieve_Function retrieve, LV2_State_Handle state, uint32_t, const LV2_Feature* const*)
{
	Plugin*  self  = (Plugin*) handle;
	size_t   size  = 0;
	uint32_t type  = 0;
	uint32_t flags = 0;
	if (!self->named) {
		return LV2_STATE_SUCCESS;
	}
	const float* m = (const float*) retrieve (state, self->names.memory, &size, &type, &flags);
	if (!m || type != self->names.chunk) {
		return LV2_STATE_SUCCESS;
	}
	self->memory.assign (m, m + size / sizeof (float));
	for (size_t i = 0; i < self->memory.size (); ++i) {
		self->memory[i] = sane (self->memory[i]);
	}
	if (self->effect && self->effect->memory () && self->effect->memory ()->size () == self->memory.size ()) {
		/* the same size: nothing moves under the sound */
		std::copy (self->memory.begin (), self->memory.end (), self->effect->memory ()->begin ());
		self->fresh = true;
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
			uris.push_back (uris.back () + "#mono");
		}
		for (size_t i = 0; i < uris.size (); ++i) {
			const LV2_Descriptor d = { uris[i].c_str (), instantiate, connect_port, activate, run, deactivate, cleanup, extension_data };
			list.push_back (d);
		}
	}
	return index < list.size () ? &list[index] : 0;
}
