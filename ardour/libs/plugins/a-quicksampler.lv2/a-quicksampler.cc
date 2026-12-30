/*
 * OpenLogic - Quick Sampler as an LV2 plug-in
 *
 * The file is read by the worker of the host. The sample that was there is
 * given back to it, so that nothing is freed while it sounds.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <cstdlib>
#include <cstring>
#include <string>

#ifdef _WIN32
#include <windows.h>
#define ENABLE_SNDFILE_WINDOWS_PROTOTYPES 1
#endif
#include <sndfile.h>

#ifdef HAVE_LV2_1_18_6
#include <lv2/atom/atom.h>
#include <lv2/atom/forge.h>
#include <lv2/atom/util.h>
#include <lv2/core/lv2.h>
#include <lv2/midi/midi.h>
#include <lv2/patch/patch.h>
#include <lv2/state/state.h>
#include <lv2/time/time.h>
#include <lv2/urid/urid.h>
#include <lv2/worker/worker.h>
#else
#include <lv2/lv2plug.in/ns/ext/atom/atom.h>
#include <lv2/lv2plug.in/ns/ext/atom/forge.h>
#include <lv2/lv2plug.in/ns/ext/atom/util.h>
#include <lv2/lv2plug.in/ns/ext/midi/midi.h>
#include <lv2/lv2plug.in/ns/ext/patch/patch.h>
#include <lv2/lv2plug.in/ns/ext/state/state.h>
#include <lv2/lv2plug.in/ns/ext/time/time.h>
#include <lv2/lv2plug.in/ns/ext/urid/urid.h>
#include <lv2/lv2plug.in/ns/ext/worker/worker.h>
#include <lv2/lv2plug.in/ns/lv2core/lv2.h>
#endif

#include "engine.h"

#define QS_URN "urn:openlogic:quicksampler"

using namespace QuickSampler;

namespace {

enum { CONTROL, NOTIFY, OUT_L, OUT_R, PLAYHEAD, FIRST };
enum { ENABLE = FIRST + n_params, n_ports };
enum { path_max = 2048 };

/** what goes to the worker and comes back */
struct Order {
	enum What { Load, Loaded, Free } what;
	Sample const* sample;
	char          path[path_max];
};

Sample*
read_file (char const* path)
{
	SF_INFO info;
	memset (&info, 0, sizeof (info));
#ifdef _WIN32
	std::wstring w (path_max, L'\0');
	if (!MultiByteToWideChar (CP_UTF8, 0, path, -1, &w[0], path_max)) {
		return 0;
	}
	SNDFILE* f = sf_wchar_open (w.c_str (), SFM_READ, &info);
#else
	SNDFILE* f = sf_open (path, SFM_READ, &info);
#endif
	if (!f) {
		return 0;
	}
	Sample* s = 0;
	/* ten minutes: more does not belong in a sampler */
	const sf_count_t n = std::min<sf_count_t> (info.frames, (sf_count_t) info.samplerate * 600);
	if (n > 1 && info.channels > 0 && info.channels <= 64 && info.samplerate > 0) {
		s       = new Sample;
		s->rate = info.samplerate;
		const int channels = std::min (2, info.channels);
		for (int c = 0; c < channels; ++c) {
			s->channel[c].resize (n);
		}
		std::vector<float> buf (4096 * info.channels);
		sf_count_t         at = 0;
		while (at < n) {
			const sf_count_t got = sf_readf_float (f, buf.data (), std::min<sf_count_t> (4096, n - at));
			if (got <= 0) {
				break;
			}
			for (sf_count_t i = 0; i < got; ++i) {
				for (int c = 0; c < channels; ++c) {
					s->channel[c][at + i] = buf[i * info.channels + c];
				}
			}
			at += got;
		}
		for (int c = 0; c < channels; ++c) {
			s->channel[c].resize (at);
		}
		if (at < 2) {
			delete s;
			s = 0;
		}
	}
	sf_close (f);
	return s;
}

struct Plugin {
	Plugin (double rate) : engine (rate) {}

	Engine                   engine;
	Sample const*            sample = 0;
	const LV2_Atom_Sequence* control = 0;
	LV2_Atom_Sequence*       notify  = 0;
	float*                   port[n_ports] = {};
	float                    params[n_params];

	LV2_Worker_Schedule* schedule = 0;
	LV2_Atom_Forge       forge;
	LV2_Atom_Forge_Frame frame;

	char path[path_max]   = ""; ///< of what sounds
	char wanted[path_max] = ""; ///< of what is asked for
	bool ask = false, busy = false, tell = false, was_on = true;

	LV2_URID atom_Blank, atom_Object, atom_URID, atom_Path, atom_Float, midi_Event;
	LV2_URID patch_Get, patch_Set, patch_property, patch_value, time_Position, time_bpm, state_Changed, qs_sample;
};

LV2_Handle
instantiate (LV2_Descriptor const*, double rate, char const*, LV2_Feature const* const* features)
{
	LV2_URID_Map*        map      = 0;
	LV2_Worker_Schedule* schedule = 0;
	for (int i = 0; features[i]; ++i) {
		if (!strcmp (features[i]->URI, LV2_URID__map)) {
			map = (LV2_URID_Map*) features[i]->data;
		} else if (!strcmp (features[i]->URI, LV2_WORKER__schedule)) {
			schedule = (LV2_Worker_Schedule*) features[i]->data;
		}
	}
	if (!map || !schedule) {
		return 0;
	}
	Plugin* p   = new Plugin (rate);
	p->schedule = schedule;
	memcpy (p->params, defaults, sizeof (p->params));
	p->engine.set_params (p->params);
	lv2_atom_forge_init (&p->forge, map);
	auto id           = [map] (char const* u) { return map->map (map->handle, u); };
	p->atom_Blank     = id (LV2_ATOM__Blank);
	p->atom_Object    = id (LV2_ATOM__Object);
	p->atom_URID      = id (LV2_ATOM__URID);
	p->atom_Path      = id (LV2_ATOM__Path);
	p->atom_Float     = id (LV2_ATOM__Float);
	p->midi_Event     = id (LV2_MIDI__MidiEvent);
	p->patch_Get      = id (LV2_PATCH__Get);
	p->patch_Set      = id (LV2_PATCH__Set);
	p->patch_property = id (LV2_PATCH__property);
	p->patch_value    = id (LV2_PATCH__value);
	p->time_Position  = id (LV2_TIME__Position);
	p->time_bpm       = id (LV2_TIME__beatsPerMinute);
	p->state_Changed  = id ("http://lv2plug.in/ns/ext/state#StateChanged");
	p->qs_sample      = id (QS_URN ":sample");
	return p;
}

void
connect_port (LV2_Handle h, uint32_t n, void* data)
{
	Plugin* p = (Plugin*) h;
	if (n == CONTROL) {
		p->control = (LV2_Atom_Sequence const*) data;
	} else if (n == NOTIFY) {
		p->notify = (LV2_Atom_Sequence*) data;
	} else if (n < n_ports) {
		p->port[n] = (float*) data;
	}
}

void
deactivate (LV2_Handle h)
{
	((Plugin*) h)->engine.silence ();
}

void
cleanup (LV2_Handle h)
{
	Plugin* p = (Plugin*) h;
	delete p->sample;
	delete p;
}

/** the window learns which file it is; an empty one is none */
void
tell_file (Plugin* p)
{
	LV2_Atom_Forge_Frame f;
	lv2_atom_forge_frame_time (&p->forge, 0);
	lv2_atom_forge_object (&p->forge, &f, 0, p->patch_Set);
	lv2_atom_forge_key (&p->forge, p->patch_property);
	lv2_atom_forge_urid (&p->forge, p->qs_sample);
	lv2_atom_forge_key (&p->forge, p->patch_value);
	lv2_atom_forge_path (&p->forge, p->path, strlen (p->path));
	lv2_atom_forge_pop (&p->forge, &f);
}

void
event (Plugin* p, LV2_Atom_Event const* ev)
{
	if (ev->body.type == p->midi_Event) {
		if (ev->body.size > 0 && ev->body.size <= 3) {
			p->engine.midi ((uint8_t const*) (ev + 1), ev->body.size);
		}
		return;
	}
	if (ev->body.type != p->atom_Blank && ev->body.type != p->atom_Object) {
		return;
	}
	LV2_Atom_Object const* o = (LV2_Atom_Object const*) &ev->body;
	if (o->body.otype == p->time_Position) {
		LV2_Atom const* bpm = 0;
		lv2_atom_object_get (o, p->time_bpm, &bpm, 0);
		if (bpm && bpm->type == p->atom_Float) {
			p->engine.set_tempo (((LV2_Atom_Float const*) bpm)->body);
		}
	} else if (o->body.otype == p->patch_Get) {
		p->tell = true;
	} else if (o->body.otype == p->patch_Set) {
		LV2_Atom const *what = 0, *value = 0;
		lv2_atom_object_get (o, p->patch_property, &what, p->patch_value, &value, 0);
		if (what && value && what->type == p->atom_URID && ((LV2_Atom_URID const*) what)->body == p->qs_sample
		    && value->type == p->atom_Path && value->size < path_max) {
			memcpy (p->wanted, value + 1, value->size);
			p->wanted[value->size] = 0;
			p->ask                 = true;
		}
	}
}

void
run (LV2_Handle h, uint32_t n)
{
	Plugin* p = (Plugin*) h;
	if (!p->control || !p->notify) {
		return;
	}
	const uint32_t room = p->notify->atom.size;
	lv2_atom_forge_set_buffer (&p->forge, (uint8_t*) p->notify, room);
	lv2_atom_forge_sequence_head (&p->forge, &p->frame, 0);

	for (int i = 0; i < n_params; ++i) {
		p->params[i] = *p->port[FIRST + i];
	}
	const bool on = *p->port[ENABLE] > 0;
	if (!on && p->was_on) {
		p->engine.silence ();
	}
	p->was_on = on;

	uint32_t at = 0;
	LV2_ATOM_SEQUENCE_FOREACH (p->control, ev)
	{
		const uint32_t t = std::min<int64_t> (n, std::max<int64_t> (at, ev->time.frames));
		if (t > at) {
			p->engine.run (p->port[OUT_L] + at, p->port[OUT_R] + at, t - at);
			at = t;
		}
		if (on || ev->body.type != p->midi_Event) {
			event (p, ev);
		}
	}
	if (n > at) {
		p->engine.run (p->port[OUT_L] + at, p->port[OUT_R] + at, n - at);
	}
	*p->port[PLAYHEAD] = p->engine.playhead ();

	if (p->ask && !p->busy) {
		Order o;
		o.what   = Order::Load;
		o.sample = 0;
		memcpy (o.path, p->wanted, path_max);
		if (p->schedule->schedule_work (p->schedule->handle, sizeof (o), &o) == LV2_WORKER_SUCCESS) {
			p->ask  = false;
			p->busy = true;
		}
	}
	if (p->tell) {
		p->tell = false;
		LV2_Atom_Forge_Frame f;
		lv2_atom_forge_frame_time (&p->forge, 0);
		lv2_atom_forge_object (&p->forge, &f, 0, p->state_Changed);
		lv2_atom_forge_pop (&p->forge, &f);
		tell_file (p);
	}
	lv2_atom_forge_pop (&p->forge, &p->frame);
}

/* ---- worker ---- */

LV2_Worker_Status
work (LV2_Handle, LV2_Worker_Respond_Function respond, LV2_Worker_Respond_Handle handle, uint32_t size, void const* data)
{
	if (size != sizeof (Order)) {
		return LV2_WORKER_ERR_UNKNOWN;
	}
	Order o;
	memcpy (&o, data, sizeof (o));
	if (o.what == Order::Free) {
		delete o.sample;
		return LV2_WORKER_SUCCESS;
	}
	o.what   = Order::Loaded;
	o.sample = o.path[0] ? read_file (o.path) : 0;
	if (respond (handle, sizeof (o), &o) != LV2_WORKER_SUCCESS) {
		delete o.sample;
		return LV2_WORKER_ERR_NO_SPACE;
	}
	return LV2_WORKER_SUCCESS;
}

LV2_Worker_Status
work_response (LV2_Handle h, uint32_t size, void const* data)
{
	Plugin* p = (Plugin*) h;
	if (size != sizeof (Order)) {
		return LV2_WORKER_ERR_UNKNOWN;
	}
	Order o;
	memcpy (&o, data, sizeof (o));
	/* also if it can not be read: the project does not forget where it was */
	memcpy (p->path, o.path, path_max);
	Sample const* old = p->engine.set_sample (o.sample);
	p->sample         = o.sample;
	p->busy           = false;
	p->tell           = true;
	if (old) {
		o.what   = Order::Free;
		o.sample = old;
		p->schedule->schedule_work (p->schedule->handle, sizeof (o), &o);
	}
	return LV2_WORKER_SUCCESS;
}

/* ---- state ---- */

struct Paths {
	LV2_State_Map_Path*  map  = 0;
	LV2_State_Free_Path* free = 0;

	Paths (LV2_Feature const* const* features)
	{
		for (int i = 0; features && features[i]; ++i) {
			if (!strcmp (features[i]->URI, LV2_STATE__mapPath)) {
				map = (LV2_State_Map_Path*) features[i]->data;
			} else if (!strcmp (features[i]->URI, LV2_STATE__freePath)) {
				free = (LV2_State_Free_Path*) features[i]->data;
			}
		}
	}
	void done (char* s)
	{
		if (free) {
			free->free_path (free->handle, s);
		} else {
#ifndef _WIN32 // https://github.com/drobilla/lilv/issues/14
			::free (s);
#endif
		}
	}
};

LV2_State_Status
save (LV2_Handle h, LV2_State_Store_Function store, LV2_State_Handle handle, uint32_t, LV2_Feature const* const* features)
{
	Plugin*     p    = (Plugin*) h;
	char const* path = p->ask || p->busy ? p->wanted : p->path;
	if (!path[0]) {
		return LV2_STATE_SUCCESS;
	}
	Paths paths (features);
	if (!paths.map) {
		return LV2_STATE_ERR_NO_FEATURE;
	}
	char* a = paths.map->abstract_path (paths.map->handle, path);
	store (handle, p->qs_sample, a, strlen (a) + 1, p->atom_Path, LV2_STATE_IS_POD);
	paths.done (a);
	return LV2_STATE_SUCCESS;
}

LV2_State_Status
restore (LV2_Handle h, LV2_State_Retrieve_Function retrieve, LV2_State_Handle handle, uint32_t, LV2_Feature const* const* features)
{
	Plugin*  p    = (Plugin*) h;
	size_t   size = 0;
	uint32_t type = 0, flags = 0;
	void const* v = retrieve (handle, p->qs_sample, &size, &type, &flags);
	if (!v) {
		return LV2_STATE_SUCCESS; /* one without a file, or a setting of the user: what is there stays */
	}
	Paths paths (features);
	if (!paths.map) {
		return LV2_STATE_ERR_NO_FEATURE;
	}
	char* a = paths.map->absolute_path (paths.map->handle, (char const*) v);
	if (strlen (a) < path_max) {
		strcpy (p->wanted, a);
		p->ask = true;
	}
	paths.done (a);
	return LV2_STATE_SUCCESS;
}

void const*
extension_data (char const* uri)
{
	static const LV2_Worker_Interface worker = { work, work_response, 0 };
	static const LV2_State_Interface  state  = { save, restore };
	return !strcmp (uri, LV2_WORKER__interface) ? (void const*) &worker : !strcmp (uri, LV2_STATE__interface) ? (void const*) &state : 0;
}

const LV2_Descriptor descriptor = { QS_URN, instantiate, connect_port, 0, run, deactivate, cleanup, extension_data };

} // namespace

#undef LV2_SYMBOL_EXPORT
#ifdef _WIN32
#define LV2_SYMBOL_EXPORT __declspec(dllexport)
#else
#define LV2_SYMBOL_EXPORT __attribute__ ((visibility ("default")))
#endif
extern "C" LV2_SYMBOL_EXPORT LV2_Descriptor const*
lv2_descriptor (uint32_t index)
{
	return index ? 0 : &descriptor;
}
