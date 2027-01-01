/*
 * OpenLogic - File, Export, Logic Project
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <set>
#include <sstream>

#include <gio/gio.h>
#include <glib/gstdio.h>
#include <glibmm/checksum.h>
#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include "pbd/basename.h"
#include "pbd/file_utils.h"

#include "ardour/audio_track.h"
#include "ardour/audioregion.h"
#include "ardour/audiosource.h"
#include "ardour/automation_control.h"
#include "ardour/automation_list.h"
#include "ardour/dB.h"
#include "ardour/event_type_map.h"
#include "ardour/filename_extensions.h"
#include "ardour/gain_control.h"
#include "ardour/io.h"
#include "ardour/location.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/midi_track.h"
#include "ardour/mute_control.h"
#include "ardour/playlist.h"
#include "ardour/plugin_insert.h"
#include "ardour/route_group.h"
#include "ardour/session.h"
#include "ardour/solo_control.h"
#include "ardour/unknown_processor.h"
#include "ardour/varispeed.h"
#include "ardour/vst3_plugin.h"

#include "temporal/tempo.h"

#include "ardour_ui.h"
#include "editor.h"
#include "gui_object.h"
#include "logic_flex.h"
#include "logic_buses.h"
#include "logic_dialogs.h"
#include "logic_menus.h"
#include "logic_project_file.h"
#include "logic_project_seed.h"
#include "logic_stacks.h"
#include "logic_stock.h"
#include "logic_strip.h"
#include "logic_takes.h"
#include "route_time_axis.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

namespace {

typedef std::vector<std::string> Names;

double
quarters (timepos_t const& t)
{
	const Beats  b = t.beats ();
	const double q = b.get_beats () + b.get_ticks () / (double) ticks_per_beat;
	if (t.time_domain () != Temporal::AudioTime) {
		return q;
	}
	/* a tick is some samples long: the part of one that is left */
	const TempoMap::SharedPtr map (TempoMap::use ());
	const samplepos_t         a = map->sample_at (b), c = map->sample_at (b + Beats::ticks (1));
	return c > a ? q + (t.samples () - a) / (double) (c - a) / ticks_per_beat : q;
}

double
decibels (double gain)
{
	return gain <= 1e-7 ? -200 : 20 * log10 (gain);
}

void
once (Names& l, std::string const& s)
{
	if (std::find (l.begin (), l.end (), s) == l.end ()) {
		l.push_back (s);
	}
}

std::string
seed ()
{
	std::string      out (project_seed_size, '\0');
	GConverter*      z    = G_CONVERTER (g_zlib_decompressor_new (G_ZLIB_COMPRESSOR_FORMAT_ZLIB));
	gsize            read = 0, written = 0;
	GError*          e    = 0;
	GConverterResult r    = g_converter_convert (z, project_seed_data, sizeof (project_seed_data), &out[0], out.size (), G_CONVERTER_INPUT_AT_END, &read, &written, &e);
	g_object_unref (z);
	g_clear_error (&e);
	return r == G_CONVERTER_ERROR || written != out.size () ? std::string () : out;
}

/* ---- the sound ---- */

/** The files of the project, as Logic wants them: both sides in one, and 24 bits */
class Files
{
public:
	/** @p known: a file that says what is already written there. That is not written again */
	Files (Session& s, std::string const& folder, std::string const& known = "")
		: _s (s)
		, _folder (folder)
		, _known (known)
	{
		std::string all;
		try {
			all = known.empty () ? std::string () : Glib::file_get_contents (known);
		} catch (Glib::Error const&) {
			/* the first time */
		}
		std::istringstream in (all);
		for (std::string l; std::getline (in, l);) {
			std::istringstream one (l);
			one.imbue (std::locale::classic ());
			Known              k;
			std::string        key;
			if (std::getline (one, key, '\t') && std::getline (one, k.name, '\t') && one >> k.louder >> k.frames) {
				_before[key] = k;
			}
		}
	}

	/** what is there now, for the next time */
	bool remember () const
	{
		std::ostringstream o;
		o.imbue (std::locale::classic ());
		for (auto const& i : _now) {
			o << i.first << '\t' << i.second.name << '\t' << i.second.louder << ' ' << i.second.frames << '\n';
		}
		return _known.empty () || g_file_set_contents (_known.c_str (), o.str ().data (), o.str ().size (), 0);
	}

	/** @return its number in the project, -1 if it could not be written. @p louder: what it was lowered, in dB */
	int of (AudioRegion const& r, ProjectFile::Project& p, double& louder)
	{
		std::vector<std::shared_ptr<AudioSource>> src;
		std::string                               key;
		for (uint32_t c = 0; c < std::min (2u, r.n_channels ()); ++c) {
			std::shared_ptr<AudioSource> a = std::dynamic_pointer_cast<AudioSource> (r.source (c));
			if (!a) {
				return -1;
			}
			src.push_back (a);
			key += a->id ().to_s () + " ";
		}
		auto i = _done.find (key);
		if (i == _done.end ()) {
			Done d;
			d.number = src.empty () ? -1 : again (key, src, p, d.louder);
			if (d.number < 0 && !src.empty ()) {
				d.number = write (src, p, d.louder);
				if (d.number >= 0) {
					_now[key] = { p.files[d.number].name, d.louder, (int64_t) p.files[d.number].frames };
				}
			}
			i        = _done.insert ({ key, d }).first;
		}
		louder = i->second.louder;
		return i->second.number;
	}

private:
	struct Done {
		int    number = -1;
		double louder = 0;
	};
	struct Known {
		std::string name;
		double      louder = 0;
		int64_t     frames = 0;
	};

	ProjectFile::File file (std::string const& name, samplecnt_t all, size_t n) const
	{
		ProjectFile::File f;
		f.name     = name;
		f.folder   = "Audio Files";
		f.rate     = _s.nominal_sample_rate ();
		f.channels = n;
		f.offset   = 44;
		f.frames   = all;
		f.bits     = 24;
		f.size     = 44 + all * n * 3 + (all * n * 3 & 1);
		return f;
	}

	/** the one of the last time, if nothing has changed */
	int again (std::string const& key, std::vector<std::shared_ptr<AudioSource>> const& src, ProjectFile::Project& p, double& louder)
	{
		auto              i   = _before.find (key);
		const samplecnt_t all = src[0]->length ().samples ();
		if (i == _before.end () || i->second.frames != all) {
			return -1;
		}
		const ProjectFile::File f = file (i->second.name, all, src.size ());
		GStatBuf                st;
		if (g_stat (Glib::build_filename (_folder, f.name).c_str (), &st) || (uint64_t) st.st_size != f.size || !_names.insert (Glib::ustring (f.name.substr (0, f.name.size () - 4)).casefold ().raw ()).second) {
			return -1;
		}
		louder    = i->second.louder;
		_now[key] = i->second;
		p.files.push_back (f);
		return p.files.size () - 1;
	}

	int write (std::vector<std::shared_ptr<AudioSource>> const& src, ProjectFile::Project& p, double& louder)
	{
		const samplecnt_t   all = src[0]->length ().samples (), chunk = 65536;
		const size_t        n   = src.size ();
		std::vector<Sample> b (chunk);
		/* 4 GB is what fits in one */
		if (all < 1 || all * n * 3 > 0xffff0000ull) {
			return -1;
		}
		float peak = 0;
		for (auto const& a : src) {
			for (samplepos_t at = 0; at < all; at += chunk) {
				const samplecnt_t k = a->read (b.data (), at, std::min (chunk, all - at));
				for (samplecnt_t i = 0; i < k; ++i) {
					peak = std::max (peak, fabsf (b[i]));
				}
			}
		}
		/* what is over 0 dB would be cut: the region gives it back */
		louder            = peak > 1 ? std::min (30., ceil (20 * log10 ((double) peak))) : 0;
		const double gain = pow (10, -louder / 20) * 8388607;

		std::string name = basename_nosuffix (src[0]->name ());
		if (n > 1 && name.size () > 2 && (name.compare (name.size () - 2, 2, "%L") == 0 || name.compare (name.size () - 2, 2, "-L") == 0)) {
			name.erase (name.size () - 2);
		}
		for (char& c : name) {
			c = strchr ("\\/:*?\"<>|%", c) || (unsigned char) c < 32 ? '-' : c;
		}
		name.resize (std::min<size_t> (name.size (), 100));
		name = Glib::ustring (name).validate () && !name.empty () ? name : std::string ("Audio");
		std::string one = name;
		for (int i = 2; Glib::file_test (Glib::build_filename (_folder, one + ".wav"), Glib::FILE_TEST_EXISTS) || !_names.insert (Glib::ustring (one).casefold ().raw ()).second; ++i) {
			one = string_compose ("%1 %2", name, i);
		}
		const ProjectFile::File f = file (one + ".wav", all, n);

		g_mkdir_with_parents (_folder.c_str (), 0755);
		FILE* o = g_fopen (Glib::build_filename (_folder, f.name).c_str (), "wb");
		if (!o) {
			return -1;
		}
		std::string h ("RIFF    WAVEfmt                     data    ", 44);
		auto        put = [&h] (size_t at, uint32_t v, int bytes) {
			for (int i = 0; i < bytes; ++i) {
				h[at + i] = (char) (v >> (8 * i));
			}
		};
		put (4, f.size - 8, 4);
		put (16, 16, 4);
		put (20, 1, 2);
		put (22, n, 2);
		put (24, f.rate, 4);
		put (28, f.rate * n * 3, 4);
		put (32, n * 3, 2);
		put (34, 24, 2);
		put (40, all * n * 3, 4);
		bool        good = fwrite (h.data (), 1, h.size (), o) == h.size ();
		std::string bytes;
		for (samplepos_t at = 0; good && at < all; at += chunk) {
			const samplecnt_t k = std::min (chunk, all - at);
			bytes.assign (k * n * 3, '\0');
			for (size_t c = 0; c < n; ++c) {
				std::fill (b.begin (), b.end (), 0);
				src[c]->read (b.data (), at, k);
				for (samplecnt_t i = 0; i < k; ++i) {
					const int32_t v = std::max (-8388608., std::min (8388607., (double) llrint (b[i] * gain)));
					char*         d = &bytes[(i * n + c) * 3];
					d[0]            = (char) v;
					d[1]            = (char) (v >> 8);
					d[2]            = (char) (v >> 16);
				}
			}
			good = fwrite (bytes.data (), 1, bytes.size (), o) == bytes.size ();
		}
		if (f.size & 1 || (all * n * 3 & 1)) {
			good = good && fputc (0, o) != EOF;
		}
		if (fclose (o) || !good) {
			return -1;
		}
		p.files.push_back (f);
		return p.files.size () - 1;
	}

	Session&                    _s;
	std::string                 _folder, _known;
	std::map<std::string, Done> _done;
	std::map<std::string, Known> _before, _now;
	std::set<std::string>       _names;
};

/* ---- what is played ---- */

ProjectFile::Region
region_of (Region& r)
{
	ProjectFile::Region o;
	o.name                                          = r.name ();
	o.at                                            = quarters (r.position ());
	o.length                                        = quarters (r.end_position ()) - o.at;
	o.muted                                         = r.muted ();
	o.shift                                         = transposition (std::dynamic_pointer_cast<Region> (r.shared_from_this ()));
	std::vector<std::shared_ptr<Region>> const more = copies_after (std::dynamic_pointer_cast<Region> (r.shared_from_this ()));
	if (!more.empty ()) {
		o.looped = true;
		o.loop   = quarters (more.back ()->end_position ()) - o.at;
	}
	return o;
}

void
add_notes (MidiRegion& r, ProjectFile::Region& to)
{
	std::shared_ptr<MidiModel> m = r.model ();
	if (!m) {
		return;
	}
	const double from = quarters (r.start ());
	auto         in   = [&] (double t) { return t >= from - 1e-6 && t < from + to.length - 1e-6; };
	auto         beat = [] (Beats const& b) { return b.get_beats () + b.get_ticks () / (double) ticks_per_beat; };
	for (auto const& n : m->notes ()) {
		if (in (beat (n->time ()))) {
			to.notes.push_back ({ std::max (0., beat (n->time ()) - from), beat (n->length ()), n->note (), n->velocity (), n->channel () });
		}
	}
	for (auto const& i : m->controls ()) {
		std::shared_ptr<Evoral::ControlList> l = i.second ? i.second->list () : std::shared_ptr<Evoral::ControlList> ();
		if (!l) {
			continue;
		}
		const Evoral::Parameter& p  = i.first;
		const uint8_t            ch = p.channel () & 15;
		for (auto const& e : *l) {
			const double t = quarters (e->when);
			const int    v = std::max (0, (int) lrint (e->value));
			if (!in (t)) {
				continue;
			}
			ProjectFile::Control c = { std::max (0., t - from), 0, 0, 0 };
			const uint8_t        low = std::min (127, v);
			switch (p.type ()) {
				case MidiCCAutomation:
					c.status = 0xb0 | ch, c.data1 = p.id () & 127, c.data2 = low;
					break;
				case MidiPitchBenderAutomation:
					c.status = 0xe0 | ch, c.data1 = v & 127, c.data2 = std::min (127, v >> 7);
					break;
				case MidiChannelPressureAutomation:
					c.status = 0xd0 | ch, c.data1 = low, c.data2 = low;
					break;
				case MidiNotePressureAutomation:
					c.status = 0xa0 | ch, c.data1 = p.id () & 127, c.data2 = low;
					break;
				default:
					continue;
			}
			to.controls.push_back (c);
		}
	}
	std::stable_sort (to.controls.begin (), to.controls.end (), [] (ProjectFile::Control const& a, ProjectFile::Control const& b) { return a.at < b.at; });
}

/* ---- automation ---- */

/** A line, with what Logic writes between its points: a ramp here has another shape there */
void
add_line (ProjectFile::Track& t, ProjectFile::Automation::What what, int index, std::shared_ptr<AutomationControl> c, int& off)
{
	std::shared_ptr<AutomationList> l = c ? c->alist () : std::shared_ptr<AutomationList> ();
	if (!l || l->empty ()) {
		return;
	}
	if (c->automation_state () == ARDOUR::Off) {
		++off;
		return;
	}
	ProjectFile::Automation a;
	a.what           = what;
	a.index          = index;
	const bool level = what == ProjectFile::Automation::Volume || what == ProjectFile::Automation::SendLevel;
	auto       value = [level, what] (double v) { return level ? decibels (v) : what == ProjectFile::Automation::SendMute ? (v < .5 ? 1. : 0.) : v; };
	timepos_t  before;
	double     last = 0, y = 0;
	for (auto const& e : *l) {
		const double at = quarters (e->when);
		if (!a.points.empty () && what != ProjectFile::Automation::Mute && what != ProjectFile::Automation::SendMute && fabs (e->value - y) > 1e-6 && at > last) {
			const int n = std::min (4000, (int) ((at - last) * 60));
			for (int i = 1; i < n; ++i) {
				const double x = last + (at - last) * i / n;
				a.points.push_back ({ x, value (l->eval (timepos_t (Beats::from_double (x)))), false });
			}
		}
		a.points.push_back ({ at, value (e->value), true });
		last = at;
		y    = e->value;
	}
	t.automation.push_back (a);
}

/* ---- the Mixer ---- */

/** the four letters that are in the identifier of a VST3 */
std::string
letters (std::string const& hex)
{
	std::string s;
	for (size_t i = 0; i + 2 <= hex.size (); i += 2) {
		s += (char) strtol (hex.substr (i, 2).c_str (), 0, 16);
	}
	return s;
}

/** What the plug-in itself wrote: JUCE adds something at the end of a VST3, and
 * a bank of VST2 around it if it takes the place of one, that an Audio Unit does not have */
std::string
without_private (std::string s)
{
	static const std::string mark = "JUCEPrivateData";
	if (s.size () > 176 && s.compare (0, 4, "VstW") == 0) {
		s.erase (0, 176);
	}
	if (s.size () >= mark.size () + 8 && s.compare (s.size () - mark.size (), mark.size (), mark) == 0) {
		const size_t at = s.size () - mark.size () - 8;
		uint64_t     n  = 0;
		for (int i = 7; i >= 0; --i) {
			n = n << 8 | (uint8_t) s[at + i];
		}
		if (n <= at) {
			s.resize (at - n);
		}
	}
	return s;
}

/** @return false if a Mac would not know what it is */
bool
plugin_of (std::shared_ptr<Processor> p, bool instrument, ProjectFile::Plugin& o)
{
	o.name       = p->name ();
	o.apple      = false;
	o.instrument = instrument;
	o.slot       = 0;
	o.notes      = false;
	o.off        = !p->enabled ();
	if (std::shared_ptr<UnknownProcessor> u = std::dynamic_pointer_cast<UnknownProcessor> (p)) {
		std::string role, record;
		bool        on = true;
		u->saved_state ().get_property ("role", role);
		if (!u->from_logic () || !u->saved_state ().get_property ("logic-record", record)) {
			return false;
		}
		gsize   n = 0;
		guchar* d = g_base64_decode (record.c_str (), &n);
		o.state.assign ((char const*) d, n);
		g_free (d);
		u->saved_state ().get_property ("active", on);
		o.off        = !on;
		o.instrument = role == X_("instrument");
		o.notes      = role == X_("midi");
		return n > 0;
	}
	std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (p);
	const std::string stock = ARDOUR_UI::instance ()->gui_object_state->get_string (string_compose ("logic %1", p->id ()), X_("stock"));
	if (pi && !stock.empty ()) {
		/* one of Logic, that is played by ours: with its settings, and what was changed here */
		const std::string record = ARDOUR_UI::instance ()->gui_object_state->get_string (string_compose ("logic %1", p->id ()), X_("record"));
		if (!record.empty ()) {
			gsize   n = 0;
			guchar* d = g_base64_decode (record.c_str (), &n);
			o.state.assign ((char const*) d, n);
			g_free (d);
			o.name  = stock;
			o.apple = true;
			save_stock (pi, o);
			return n > 0;
		}
	}
	if (instrument && pi && !is_channel_eq (p)) {
		/* a sampler of Logic, that is played by the one of OpenLogic */
		const std::string record = ARDOUR_UI::instance ()->gui_object_state->get_string (string_compose ("logic %1", p->id ()), X_("record"));
		if (!record.empty ()) {
			gsize   n = 0;
			guchar* d = g_base64_decode (record.c_str (), &n);
			o.state.assign ((char const*) d, n);
			g_free (d);
			o.apple = true;
			return n > 0;
		}
	}
	if (is_channel_eq (p)) {
		o.name                   = "Channel EQ";
		o.apple                  = true;
		const std::string record = ARDOUR_UI::instance ()->gui_object_state->get_string (string_compose ("logic %1", p->id ()), X_("record"));
		if (!record.empty ()) {
			gsize   n = 0;
			guchar* d = g_base64_decode (record.c_str (), &n);
			o.state.assign ((char const*) d, n);
			g_free (d);
		} else {
			ProjectFile::put_settings (o, std::vector<float> (), 2);
		}
		ProjectFile::put_settings (o, eq_values (pi, ProjectFile::settings_of (o)), 2);
		return true;
	}
	std::shared_ptr<VST3Plugin>   v  = pi ? std::dynamic_pointer_cast<VST3Plugin> (pi->plugin ()) : std::shared_ptr<VST3Plugin> ();
	if (!v) {
		return false;
	}
	o.name         = v->name ();
	o.type         = instrument ? "aumu" : "aufx";
	std::string id = v->unique_id ();
	std::transform (id.begin (), id.end (), id.begin (), [] (unsigned char c) { return toupper (c); });
	const std::string known = ARDOUR_UI::instance ()->gui_object_state->get_string (string_compose ("logic %1", p->id ()), X_("au"));
	if (known.size () == 12) {
		/* it came from a Mac */
		o.type  = known.substr (0, 4);
		o.maker = known.substr (4, 4);
		o.code  = known.substr (8, 4);
	} else if (id.compare (0, 14, "56535443683033") == 0) {
		/* COFFEE The Pun: another number, as it is seen in Logic */
		o.name  = "COFFEEPUN x64";
		o.type  = "aumf";
		o.maker = "Acst";
		o.code  = "Ch06";
	} else if (id.size () == 32 && id.compare (0, 16, "ABCDEF019182FAEB") == 0) {
		o.maker = letters (id.substr (16, 8));
		o.code  = letters (id.substr (24, 8));
	} else {
		return false;
	}
	std::string component, controller;
	if (v->save_parts (component, controller) && !component.empty ()) {
		std::string state = without_private (component);
		if (state.size () > 160 && state.compare (0, 4, "CcnK") == 0 && state.compare (8, 4, "FBCh") == 0) {
			/* a bank that the plug-in itself writes, with the number that it has on the Mac */
			size_t n = 0;
			for (int i = 156; i < 160; ++i) {
				n = n << 8 | (uint8_t) state[i];
			}
			state.replace (16, 4, o.code);
			state.resize (std::min (state.size (), 160 + n));
		}
		o.settings["jucePluginState"] = state;
	}
	return true;
}

struct Lost {
	Names plugins, inside, outputs, sounds;
	int   off = 0, parameters = 0;
	XMLNode kept = XMLNode ("Kept"); /* the plug-ins with their state */
};

/** the automation of a plug-in that Logic knows, from 0 to 1. @p k: its place */
void
add_values (ProjectFile::Track& t, std::shared_ptr<Processor> p, int k, Lost& lost)
{
	std::shared_ptr<PluginInsert> i  = std::dynamic_pointer_cast<PluginInsert> (p);
	const bool                    eq = is_channel_eq (p);
	if (!i) {
		return;
	}
	auto add = [&] (std::shared_ptr<AutomationControl> c, int n, std::function<double (double)> to) {
		if (!c || !c->list () || c->list ()->empty ()) {
			return;
		}
		ProjectFile::Automation a;
		a.what   = ProjectFile::Automation::PluginValue;
		a.plugin = k;
		a.index  = n;
		for (auto const& e : *c->list ()) {
			a.points.push_back ({ quarters (e->when), std::max (0., std::min (1., to (e->value))), true });
		}
		t.automation.push_back (a);
	};
	const std::string stock = ARDOUR_UI::instance ()->gui_object_state->get_string (string_compose ("logic %1", p->id ()), X_("stock"));
	/* its switch is of the channel in Logic, and not one more of its values */
	const uint32_t port = i->plugin ()->designated_bypass_port ();
	if (port != UINT32_MAX && k < 16) {
		std::shared_ptr<AutomationControl> c = i->automation_control (Evoral::Parameter (PluginAutomation, 0, port));
		if (c && c->list () && !c->list ()->empty ()) {
			ProjectFile::Automation a;
			a.what         = ProjectFile::Automation::Bypass;
			a.plugin       = k;
			const bool off = i->type () == ARDOUR::VST3;
			for (auto const& e : *c->list ()) {
				a.points.push_back ({ quarters (e->when), (e->value > .5) == off ? 1. : 0., true });
			}
			t.automation.push_back (a);
		}
	}
	if (eq) {
		for (int n = 1; n <= 33; ++n) {
			add (eq_control (i, n), n - 1, [n] (double v) { return eq_to_unit (n, eq_value (n, v, true)); });
		}
	} else if (!stock.empty ()) {
		/* ours have another order: each one goes with the number that Logic gives it */
		std::set<uint32_t> known;
		for (int n = 0; n < 256; ++n) {
			std::function<double (double)>     from;
			std::shared_ptr<AutomationControl> c = stock_control (i, stock, n, from);
			if (!c || !from || !known.insert (c->parameter ().id ()).second) {
				continue;
			}
			const double lo = from (0), hi = from (1);
			const bool   frequency = lo > 0 && fabs (from (.5) - (lo + hi) / 2) > 1e-6 * hi;
			add (c, n, [lo, hi, frequency] (double v) { return frequency ? log (std::max (lo, v) / lo) / log (hi / lo) : hi > lo ? (v - lo) / (hi - lo) : 0; });
		}
		for (auto const& c : p->controls ()) {
			lost.parameters += c.first.id () != port && !known.count (c.first.id ()) && c.second && c.second->list () && !c.second->list ()->empty ();
		}
	} else if (std::dynamic_pointer_cast<VST3Plugin> (i->plugin ())) {
		for (uint32_t n = 0; n < i->plugin ()->parameter_count () && n < 256; ++n) {
			bool           ok = false;
			const uint32_t q  = i->plugin ()->nth_parameter (n, ok);
			if (ok && q != port) {
				std::shared_ptr<AutomationControl> c = i->automation_control (Evoral::Parameter (PluginAutomation, 0, q));
				add (c, n, [c] (double v) { return c->internal_to_interface (v); });
			}
		}
	} else {
		for (auto const& c : p->controls ()) {
			lost.parameters += c.first.id () != port && c.second && c.second->list () && !c.second->list ()->empty ();
		}
	}
}

/** all but its regions */
ProjectFile::Track
track_of (Session& s, std::shared_ptr<Route> r, Lost& lost)
{
	ProjectFile::Track t;
	const bool         audio = (bool) std::dynamic_pointer_cast<AudioTrack> (r), midi = (bool) std::dynamic_pointer_cast<MidiTrack> (r);
	const Stacks::Kind stack = Stacks::kind (r);
	t.name                   = route_name (r);
	t.icon                   = atoi (ARDOUR_UI::instance ()->gui_object_state->get_string (string_compose ("logic %1", r->id ()), X_("icon-of-logic")).c_str ());
	t.has_mix                = true;
	t.kind                   = r->is_master () ? ProjectFile::Track::StereoOut : audio ? ProjectFile::Track::Audio : midi && stack == Stacks::None ? ProjectFile::Track::Instrument : stack == Stacks::Folder ? ProjectFile::Track::Folder : ProjectFile::Track::Aux;
	t.stereo                 = !audio || r->input ()->n_ports ().n_audio () > 1;
	t.volume                 = decibels (r->gain_control ()->get_value ());
	t.pan                    = r->pan_azimuth_control () ? r->pan_azimuth_control ()->get_value () : .5;
	t.muted                  = r->mute_control ()->muted_by_self ();
	t.solo                   = r->solo_control () && r->solo_control ()->self_soloed ();
	t.color                  = ProjectFile::nearest_color (r->presentation_info ().color () >> 8);
	if (r->route_group ()) {
		int n = 0;
		for (auto const& g : s.route_groups ()) {
			++n;
			t.group = g == r->route_group () && n <= 32 ? n : t.group;
		}
	}
	if (t.kind == ProjectFile::Track::Aux) {
		t.bus = Buses::number (r);
	}
	if (!r->is_master () && t.kind != ProjectFile::Track::Folder) {
		std::shared_ptr<Route> const m = s.master_out ();
		if (!m || !r->output ()->connected_to (m->input ())) {
			std::shared_ptr<RouteList const> all = s.get_routes ();
			t.output                             = ProjectFile::Track::ToNothing;
			for (auto const& o : *all) {
				if (o != r && Buses::number (o) && r->output ()->connected_to (o->input ())) {
					t.output = Buses::number (o);
				}
			}
			if (t.output == ProjectFile::Track::ToNothing && r->output ()->connected ()) {
				t.output = ProjectFile::Track::ToStereoOut;
				once (lost.outputs, t.name);
			}
		}
		for (auto const& p : Buses::sends (r)) {
			const int n = Buses::number (Buses::target (p));
			if (!n || !Buses::level (p)) {
				continue;
			}
			const Buses::Mode m = Buses::mode (p);
			t.sends.push_back ({ (int) t.sends.size (), n, decibels (Buses::level (p)->get_value ()), m == Buses::PreFader ? ProjectFile::Send::PreFader : m == Buses::PostFader ? ProjectFile::Send::PostFader : ProjectFile::Send::PostPan, !p->enabled () });
			add_line (t, ProjectFile::Automation::SendLevel, t.sends.size () - 1, Buses::level (p), lost.off);
			add_line (t, ProjectFile::Automation::SendMute, t.sends.size () - 1, Buses::sounds (p), lost.off);
		}
	}
	std::shared_ptr<Processor> const          instrument = r->the_instrument ();
	std::vector<std::shared_ptr<Processor>> order, order_fx;
	int                                     nth = 0;
	r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
		std::shared_ptr<Processor> p = w.lock ();
		if (!p || !p->display_to_user () || (!std::dynamic_pointer_cast<PluginInsert> (p) && !std::dynamic_pointer_cast<UnknownProcessor> (p))) {
			return;
		}
		ProjectFile::Plugin o;
		if (plugin_of (p, p == instrument, o)) {
			t.plugins.push_back (o);
			if (o.notes) {
				order.push_back (p);
			} else {
				order_fx.push_back (p);
			}
		} else {
			once (lost.plugins, p->name ());
			/* for when Logic has changed the project: see bring_back () */
			XMLNode* k = lost.kept.add_child (X_("Plugin"));
			k->set_property (X_("route"), r->name ());
			k->set_property (X_("at"), nth);
			k->set_property (X_("instrument"), p == instrument);
			k->add_child_nocopy (p->get_state ());
		}
		++nth;
	});
	/* Logic has those of the notes apart */
	std::stable_sort (t.plugins.begin (), t.plugins.end (), [] (ProjectFile::Plugin const& a, ProjectFile::Plugin const& b) { return a.notes < b.notes; });
	order.insert (order.end (), order_fx.begin (), order_fx.end ());
	/* the place of the instrument is always the first one, also if it is empty */
	const size_t skip = t.kind == ProjectFile::Track::Instrument && !order_fx.empty () && order_fx.front () != instrument;
	for (size_t k = 0; k < order.size (); ++k) {
		add_values (t, order[k], k + skip, lost);
	}
	add_line (t, ProjectFile::Automation::Volume, 0, r->gain_control (), lost.off);
	add_line (t, ProjectFile::Automation::Pan, 0, r->pan_azimuth_control (), lost.off);
	add_line (t, ProjectFile::Automation::Mute, 0, r->mute_control (), lost.off);
	return t;
}

/** The notes of Flex Pitch and the flex markers of a region. @p frames: of its file */
void
add_flex (AudioRegion& a, ProjectFile::Region& o, int64_t frames)
{
	std::shared_ptr<FlexState const> const f = a.flex ();
	if (!f || !f->enabled || f->neutral ()) {
		return;
	}
	const samplepos_t                  start = a.start_sample (), at = a.position_sample ();
	const std::vector<FlexState::Mark> map   = f->map ();
	/* Logic counts the file, and the region what is heard */
	const int64_t first = llrint (FlexState::source_of (map, start)), last = llrint (FlexState::source_of (map, start + a.length_samples ()));
	if (last <= first) {
		return;
	}
	o.start    = first;
	o.frames   = std::min<int64_t> (last, frames) - first;
	auto heard = [&] (double s) { return quarters (timepos_t (std::max<samplepos_t> (0, llrint (at + s - start)))) - o.at; };
	auto mark  = [&] (samplepos_t from, samplepos_t to) {
		ProjectFile::FlexPoint x;
		x.at    = from - first;
		x.heard = heard (to);
		o.flex.push_back (x);
	};
	auto sort = [&] () { std::stable_sort (o.flex.begin (), o.flex.end (), [] (ProjectFile::FlexPoint const& x, ProjectFile::FlexPoint const& y) { return x.at < y.at; }); };
	/* the markers that are heard. What is after the last one moves with it, if the end is not held */
	for (size_t i = 1; i < map.size (); ++i) {
		auto same = [&] (FlexState::Mark const& m) { return m.from == map[i].from; };
		if ((i + 1 == map.size () && (map.size () > 2 || f->extra || f->transpose)) || (std::any_of (f->marks.begin (), f->marks.end (), same) && std::none_of (f->notes.begin (), f->notes.end (), [&] (FlexState::Note const& n) { return !f->time () && n.from == map[i].from; }))) {
			mark (map[i].from, map[i].to);
		}
	}
	if (f->time ()) {
		/* its notes are the same points, with what was done to them in Flex Pitch */
		o.flex.erase (std::remove_if (o.flex.begin (), o.flex.end (), [&] (ProjectFile::FlexPoint const& x) { return std::any_of (f->notes.begin (), f->notes.end (), [&] (FlexState::Note const& n) { return n.from == x.at + first; }); }), o.flex.end ());
	}
	for (size_t i = 0; i < f->notes.size (); ++i) {
		FlexState::Note        n = f->notes[i];
		if (f->time ()) {
			n.at  = llrint (FlexState::heard_of (map, n.from));
			n.end = llrint (FlexState::heard_of (map, n.until));
		}
		ProjectFile::FlexPoint x;
		x.at        = n.from - first;
		x.heard     = heard (n.at);
		x.length    = n.until - n.from;
		x.note      = true;
		x.pitch     = n.pitch;
		x.change    = n.key + n.fine / 100 - n.pitch;
		x.drift_in  = n.in / 100;
		x.drift_out = n.out / 100;
		x.vibrato   = n.vibrato / 100 - 1;
		x.formant   = n.formant / 100;
		x.gain      = n.gain;
		std::copy (n.glide, n.glide + 3, x.glide);
		o.flex.push_back (x);
	}
	sort ();
	/* the ends of the notes that are held too: those that are not where the rest leaves them */
	std::vector<FlexState::Mark> ends;
	for (FlexState::Note const& n : f->notes) {
		const ProjectFile::FlexMap now (o, 1);
		if (n.until < f->hi && std::none_of (o.flex.begin (), o.flex.end (), [&] (ProjectFile::FlexPoint const& x) { return llabs (x.at + first - n.until) < 8; })
		    && fabs (now.heard (n.until - first) - heard (n.end)) > 4 * (heard (n.end) - heard (n.end - 1000)) / 1000) {
			ends.push_back ({ n.until, n.end });
		}
	}
	for (auto const& m : ends) {
		mark (m.from, m.to);
	}
	sort ();
}

/** The controls of a mode, in the scales of Logic */
void
flex_values (FlexState const& f, int (&v)[3])
{
	auto       at    = [] (double x, int most) { return std::max (0, std::min (most, (int) lrint (x))); };
	const int  decay = f.decay > 0 ? at (log (f.decay / .1) / .06115, 48) : 49;
	switch (f.mode) {
		case FlexState::Pitch:
			v[0] = at (f.formant_track * 100, 100);
			v[1] = at (48 + f.formant_shift / 50, 96);
			v[2] = f.keep_unvoiced;
			break;
		case FlexState::Monophonic: v[0] = f.percussive; break;
		case FlexState::Polyphonic: v[0] = f.complex; break;
		case FlexState::Slicing:
			v[0] = f.fill;
			v[1] = decay;
			v[2] = at (f.slice - 1, 99);
			break;
		case FlexState::Rhythmic:
			v[0] = at (f.loop, 100);
			v[1] = decay;
			v[2] = at (100 - f.offset, 100);
			break;
		case FlexState::Tempophone:
			v[0] = at (log (f.grain / .1) / .08603, 100);
			v[1] = at (f.cross, 100);
			break;
		default: break;
	}
}

int
flex_mode (std::shared_ptr<Route> r, bool& automatic)
{
	const FlexTrack t = flex_track (r);
	automatic         = t.automatic;
	if (!t.on) {
		return ProjectFile::Track::NoFlex;
	}
	switch (t.mode) {
		case FlexState::Pitch: return ProjectFile::Track::FlexPitch;
		case FlexState::Monophonic: return ProjectFile::Track::Monophonic;
		case FlexState::Slicing: return ProjectFile::Track::Slicing;
		case FlexState::Rhythmic: return ProjectFile::Track::Rhythmic;
		case FlexState::Polyphonic: return ProjectFile::Track::Polyphonic;
		case FlexState::Speed: return ProjectFile::Track::Speed;
		case FlexState::Tempophone: return ProjectFile::Track::Tempophone;
		default: return ProjectFile::Track::NoFlex;
	}
}

/** Two regions that overlap, with the second one fading in: in Logic they meet in
 * the middle, and the sound of the crossfade is taken from beyond their edges */
void
close_crossfades (ProjectFile::Project const& p, ProjectFile::Track& t, std::shared_ptr<Track> track)
{
	const TempoMap::SharedPtr map (TempoMap::use ());
	const double              rate = track->session ().nominal_sample_rate ();
	auto                      at   = [&] (double quarters) { return map->sample_at (Beats::from_double (quarters)) / rate; };
	for (size_t i = 0; i + 1 < t.regions.size (); ++i) {
		ProjectFile::Region& a = t.regions[i];
		ProjectFile::Region& b = t.regions[i + 1];
		if (!a.audio || !b.audio || b.fade_in <= 0) {
			continue;
		}
		const double ra = p.files[a.file].rate, rb = p.files[b.file].rate, from = at (b.at), tempo = quarters (timepos_t ((samplepos_t) llrint ((from + 1) * rate))) - b.at;
		/* with Flex, what they take from the file is not what they last */
		const bool                 fa = t.flex && !a.flex.empty (), fb = t.flex && !b.flex.empty ();
		const ProjectFile::FlexMap ma (a, tempo / ra), mb (b, tempo / rb);
		const double               stop = ma.heard (a.frames), over = (fa ? at (a.at + stop) : at (a.at) + a.frames / ra) - from;
		if (over < .002 || fabs (over * 1000 - b.fade_in) > 3 || over >= b.frames / rb) {
			continue;
		}
		const double  on   = quarters (timepos_t ((samplepos_t) llrint ((from + over / 2) * rate))) - b.at;
		const int64_t less = fb ? llrint (mb.source (on)) : llrint (over / 2 * rb);
		a.frames           = fa ? llrint (ma.source (stop - on)) : a.frames - llrint (over / 2 * ra);
		a.cross    = over * 1000;
		a.fade_out = 0;
		b.at += on;
		b.start += less;
		b.frames -= less;
		for (auto& x : b.flex) {
			x.at -= less;
			x.heard -= on;
		}
		b.fade_in  = 0;
		b.cross_in = true;
	}
}

void
add_regions (std::shared_ptr<Track> track, std::shared_ptr<Playlist> list, ProjectFile::Project& p, ProjectFile::Track& t, Files& files, Lost& lost)
{
	t.flex = flex_mode (track, t.flex_automatic);
	if (t.flex) {
		FlexState usual;
		usual.mode = flex_track (track).mode;
		flex_values (usual, t.flex_values);
	}
	RegionList all (*list->region_list ());
	all.sort ([] (std::shared_ptr<Region> const& a, std::shared_ptr<Region> const& b) { return a->position () < b->position (); });
	const double rate = track->session ().nominal_sample_rate ();
	for (auto const& r : all) {
		if (is_loop_copy (r)) {
			continue;
		}
		ProjectFile::Region o = region_of (*r);
		if (std::shared_ptr<MidiRegion> m = std::dynamic_pointer_cast<MidiRegion> (r)) {
			add_notes (*m, o);
		} else if (std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (r)) {
			double louder = 0;
			o.audio       = true;
			o.file        = files.of (*a, p, louder);
			if (o.file < 0) {
				once (lost.sounds, r->name ());
				continue;
			}
			t.stereo   = t.stereo || p.files[o.file].channels > 1;
			o.start    = a->start_sample ();
			o.frames   = std::min<int64_t> (a->length_samples (), (int64_t) p.files[o.file].frames - o.start);
			o.gain     = decibels (a->scale_amplitude ()) + louder;
			auto fade  = [&] (bool on, std::shared_ptr<AutomationList> l) { return on && l && !l->empty () && l->back ()->when.samples () > 64 ? l->back ()->when.samples () * 1000. / rate : 0; };
			o.fade_in  = fade (a->fade_in_active (), a->fade_in ());
			o.fade_out = fade (a->fade_out_active (), a->fade_out ());
			if (o.start < 0 || o.frames < 1) {
				continue;
			}
			if (t.flex) {
				if (a->flex ()->mode == flex_track (track).mode) {
					flex_values (*a->flex (), t.flex_values);
				}
				add_flex (*a, o, p.files[o.file].frames);
			}
		} else {
			continue;
		}
		t.regions.push_back (o);
	}
	close_crossfades (p, t, track);
}

/** what it plays, and its takes and alternatives */
void
add_all_regions (std::shared_ptr<Track> track, ProjectFile::Project& p, ProjectFile::Track& t, Files& files, Lost& lost)
{
	add_regions (track, track->playlist (), p, t, files, lost);
	auto lane = [&] (std::shared_ptr<Playlist> l, std::string const& name, bool comp) {
		std::vector<ProjectFile::Region> heard;
		heard.swap (t.regions);
		add_regions (track, l, p, t, files, lost);
		ProjectFile::Lane o;
		o.name    = name;
		o.comp    = comp;
		o.regions = t.regions;
		t.regions.swap (heard);
		return o;
	};
	for (auto const& l : Takes::of (track)) {
		const std::string n = Takes::name (track, l);
		t.takes.push_back (lane (l, n, n.compare (0, 5, "Take ") != 0));
	}
	const Takes::List others = Takes::inactive (track);
	if (!others.empty ()) {
		t.alternative = Takes::alternative_name (track, track->playlist ());
		for (auto const& l : others) {
			t.alternatives.push_back (lane (l, Takes::alternative_name (track, l), false));
		}
	}
	RouteTimeAxisView* v = dynamic_cast<RouteTimeAxisView*> (PublicEditor::instance ().time_axis_view_from_stripable (track));
	t.takes_open         = v && v->logic_takes_shown ();
}

/* ---- the package ---- */

std::string
plist (std::string const& inside)
{
	return "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n<plist version=\"1.0\">\n<dict>\n" + inside + "</dict>\n</plist>\n";
}

std::string
entry (char const* key, std::string const& value)
{
	return string_compose ("\t<key>%1</key>\n\t%2\n", key, value);
}

std::string
text (std::string const& s)
{
	return "<string>" + Glib::Markup::escape_text (s).raw () + "</string>";
}

std::string
number (int n)
{
	return string_compose ("<integer>%1</integer>", n);
}

bool
write_package (std::string const& dir, std::string const& name, std::string const& data, ProjectFile::Project const& p, std::string const& where = "000", bool with_info = true)
{
	std::string files = "<array>\n";
	for (auto const& f : p.files) {
		files += "\t\t" + text ("Audio Files/" + f.name) + "\n";
	}
	files += "\t</array>";
	/* Logic does not count the Stereo Out */
	const int         shown = std::count_if (p.tracks.begin (), p.tracks.end (), [] (ProjectFile::Track const& t) { return t.kind != ProjectFile::Track::StereoOut; });
	const std::string none = "<array/>";
	const std::string key  = p.key.size () > 3 ? p.key.substr (0, p.key.size () - 3) : "C";
	const std::string info = plist (entry ("BundleVersion", "<real>2</real>") + entry ("HasProjectFolder", "<false/>") + entry ("LastSavedFrom", text ("Logic Pro 13.0 (7801)"))
	                                + entry ("VariantNames", "<dict>\n\t\t<key>0</key>\n\t\t" + text (name) + "\n\t</dict>") + entry ("VariantNamesV2", "<dict>\n\t\t<key>0</key>\n\t\t<string>{PROJECT_NAME}</string>\n\t</dict>")
	                                + entry ("WasOnceSavedFromLPX", "<true/>") + entry ("projectAssetFlags", number (8201)));
	const std::string meta = plist (entry ("AudioFiles", files) + entry ("BeatsPerMinute", string_compose ("<real>%1</real>", p.tempos.front ().bpm)) + entry ("FrameRateIndex", number (1)) + entry ("HasARAPlugins", "<false/>")
	                                + entry ("HasGrid", "<false/>") + entry ("ImpulsResponsesFiles", none) + entry ("NumberOfTracks", number (shown)) + entry ("PlaybackFiles", none) + entry ("QuicksamplerFiles", none)
	                                + entry ("SampleRate", number (p.rate)) + entry ("SamplerInstrumentsFiles", none) + entry ("SignatureKey", number (ProjectFile::key_number (p.key))) + entry ("SongGenderKey", text (p.key.size () > 3 && p.key.compare (p.key.size () - 3, 3, "min") == 0 ? "minor" : "major"))
	                                + entry ("SongKey", text (key)) + entry ("SongSignatureDenominator", number (p.meters.front ().den)) + entry ("SongSignatureNumerator", number (p.meters.front ().num)) + entry ("SurroundFormatIndex", number (5))
	                                + entry ("SurroundModeIndex", number (0)) + entry ("UltrabeatFiles", none) + entry ("UnusedAudioFiles", none) + entry ("Version", number (3)) + entry ("isTimeCodeBased", "<false/>"));
	const std::string alternative = Glib::build_filename (dir, "Alternatives", where), resources = Glib::build_filename (dir, "Resources");
	if (g_mkdir_with_parents (alternative.c_str (), 0755) || g_mkdir_with_parents (resources.c_str (), 0755)) {
		return false;
	}
	return g_file_set_contents (Glib::build_filename (alternative, "ProjectData").c_str (), data.data (), data.size (), 0) && g_file_set_contents (Glib::build_filename (alternative, "MetaData.plist").c_str (), meta.data (), meta.size (), 0)
	       && (!with_info || g_file_set_contents (Glib::build_filename (resources, "ProjectInformation.plist").c_str (), info.data (), info.size (), 0));
}

std::string
some_of (Names const& l)
{
	std::string s;
	for (size_t i = 0; i < l.size () && i < 8; ++i) {
		s += (i ? ", " : "") + l[i];
	}
	return l.size () > 8 ? string_compose (_("%1 and %2 more"), s, l.size () - 8) : s;
}

/** all that there is in the project, as Logic has it. @return its ProjectData */
std::string
gather (Editor& e, Files& files, ProjectFile::Project& p, Lost& lost)
{
	Session* const            s = e.session ();
	const TempoMap::SharedPtr map (TempoMap::use ());

	p.rate = s->nominal_sample_rate ();
	p.key  = static_cast<PublicEditor&> (e).logic_key ();
	{
		const auto& all = map->tempos ();
		for (auto i = all.begin (); i != all.end (); ++i) {
			const double at   = i->beats ().get_beats () + i->beats ().get_ticks () / (double) ticks_per_beat;
			auto         next = std::next (i);
			p.tempos.push_back ({ p.tempos.empty () ? 0 : at, i->quarter_notes_per_minute () });
			if (i->actually_ramped () && next != all.end ()) {
				/* one that changes little by little, in steps of a quarter note */
				const double end = next->beats ().get_beats () + next->beats ().get_ticks () / (double) ticks_per_beat;
				for (double t = floor (at) + 1; t < end; t += 1) {
					p.tempos.push_back ({ t, map->quarters_per_minute_at (timepos_t (Beats::from_double (t))) });
				}
			}
		}
		for (auto const& m : map->meters ()) {
			p.meters.push_back ({ p.meters.empty () ? 0 : m.beats ().get_beats () + m.beats ().get_ticks () / (double) ticks_per_beat, m.divisions_per_bar (), m.note_value () });
		}
	}
	Locations::LocationList marks = s->locations ()->list ();
	marks.sort ([] (Location* a, Location* b) { return a->start () < b->start (); });
	for (auto const* l : marks) {
		if (l->is_mark () && !l->is_hidden () && !l->is_xrun () && !l->is_cue_marker ()) {
			p.markers.push_back ({ quarters (l->start ()), l->name () });
		}
	}

	std::vector<std::shared_ptr<Route>> top, mixer;
	{
		RouteList all (*s->get_routes ());
		all.sort (Stripable::Sorter ());
		for (auto const& r : all) {
			if (r->is_auditioner () || r->is_monitor () || r->is_singleton () || Stacks::parent (r)) {
				continue;
			}
			(Buses::only_in_mixer (r) ? mixer : top).push_back (r);
		}
	}
	{
		Progress                                                    progress (_("Saving project…"));
		uint32_t                                                    n = 0;
		std::function<void (std::shared_ptr<Route>, int)> const add = [&] (std::shared_ptr<Route> r, int depth) {
			progress.at (++n, std::max<uint32_t> (n, s->nroutes ()));
			ProjectFile::Track t = track_of (*s, r, lost);
			t.depth              = depth;
			if (std::shared_ptr<MidiTrack> m = std::dynamic_pointer_cast<MidiTrack> (r)) {
				if (m->logic_lead () && m->logic_note_in () >= 0) {
					t.note_in  = m->logic_note_in ();
					t.note_out = m->logic_note_out ();
				}
			}
			if (std::shared_ptr<Track> k = std::dynamic_pointer_cast<Track> (r)) {
				add_all_regions (k, p, t, files, lost);
			}
			const Stacks::Routes in = depth < 7 && Stacks::kind (r) != Stacks::None ? Stacks::children (r) : Stacks::Routes ();
			t.stack                 = !in.empty ();
			p.tracks.push_back (t);
			for (auto const& c : in) {
				add (c, depth + 1);
			}
		};
		for (auto const& r : top) {
			add (r, 0);
		}
		for (auto const& r : mixer) {
			p.auxes.push_back (track_of (*s, r, lost));
		}
	}
	if (s->master_out ()) {
		p.tracks.push_back (track_of (*s, s->master_out (), lost));
		if (s->master_out ()->volume_control ()) {
			p.master = decibels (s->master_out ()->volume_control ()->get_value ());
		}
	}

	p.varispeed  = Varispeed::on ();
	p.speed      = Varispeed::ratio ();
	p.speed_mode = Varispeed::mode ();

	return ProjectFile::compose (seed (), p);
}

std::string
checksum (std::string const& data)
{
	return Glib::Checksum::compute_checksum (Glib::Checksum::CHECKSUM_SHA1, data);
}

/** what Logic does with the version of before: it goes to Project File Backups, that has ten */
void
keep_before (std::string const& alternative)
{
	const std::string all = Glib::build_filename (alternative, "Project File Backups");
	std::string       to;
	gint64            oldest = G_MAXINT64;
	for (int i = 0; i < 10; ++i) {
		const std::string one = Glib::build_filename (all, string_compose ("0%1", i)), file = Glib::build_filename (one, "ProjectData");
		GStatBuf          st;
		if (g_stat (file.c_str (), &st)) {
			to = one;
			break;
		}
		if ((gint64) st.st_mtime < oldest) {
			oldest = st.st_mtime;
			to     = one;
		}
	}
	g_mkdir_with_parents (to.c_str (), 0755);
	for (char const* n : { "ProjectData", "MetaData" }) {
		const std::string from = Glib::build_filename (alternative, std::string (n) + ".bak"), name = Glib::build_filename (to, strcmp (n, "MetaData") ? n : "MetaData.plist");
		if (Glib::file_test (from, Glib::FILE_TEST_EXISTS)) {
			g_remove (name.c_str ());
			g_rename (from.c_str (), name.c_str ());
		}
	}
}

} // namespace

std::string
package_of (std::string const& session_dir)
{
	std::string d = session_dir;
	while (d.size () > 3 && (d.back () == '/' || d.back () == '\\')) {
		d.erase (d.size () - 1);
	}
	d = Glib::path_get_dirname (d);
	return Glib::str_has_suffix (Glib::ustring (d).lowercase ().raw (), ".logicx") ? d : std::string ();
}

/** The part of the package that Logic reads. The project of OpenLogic is in a folder of its own inside,
 * that Logic keeps when it saves, and nothing is lost there */
bool
save_package (Editor& e, std::string const& package, std::string const& own)
{
	Session* s = e.session ();
	if (!s || s->actively_recording ()) {
		return false;
	}
	ProjectFile::Project p, again;
	Lost                 lost;
	Files                files (*s, Glib::build_filename (package, "Media", "Audio Files"), Glib::build_filename (own, "logic-audio"));
	const std::string    data = gather (e, files, p, lost);
	if (data.empty () || !ProjectFile::parse (data, again).empty () || again.tracks.size () != p.tracks.size ()) {
		return false;
	}
	/* the one that Logic would open */
	const std::string old = ProjectFile::active_alternative (package), where = old.empty () ? std::string ("000") : Glib::path_get_basename (old), dir = Glib::build_filename (package, "Alternatives", where);
	const std::string a = Glib::build_filename (dir, "ProjectData"), b = Glib::build_filename (dir, "MetaData.plist"), a2 = Glib::build_filename (dir, "ProjectData.bak"), b2 = Glib::build_filename (dir, "MetaData.bak");
	const bool        had = Glib::file_test (a, Glib::FILE_TEST_EXISTS);
	if (had) {
		g_remove (a2.c_str ());
		g_remove (b2.c_str ());
		if (g_rename (a.c_str (), a2.c_str ())) {
			return false;
		}
		g_rename (b.c_str (), b2.c_str ());
	}
	if (!write_package (package, basename_nosuffix (package), data, p, where, old.empty ())) {
		if (had) {
			g_remove (a.c_str ());
			g_remove (b.c_str ());
			g_rename (a2.c_str (), a.c_str ());
			g_rename (b2.c_str (), b.c_str ());
		}
		return false;
	}
	if (had) {
		keep_before (dir);
	}
	const std::string sum = checksum (data);
	XMLTree           kept;
	kept.set_root (new XMLNode (lost.kept));
	kept.write (Glib::build_filename (own, "logic-kept"));
	return files.remember () && g_file_set_contents (Glib::build_filename (own, "logic-save").c_str (), sum.data (), sum.size (), 0);
}

/** @return the project of OpenLogic that is inside, without its folder, or nothing. @p same: Logic has not saved it since */
std::string
own_project (std::string const& package, bool& same)
{
	std::string best;
	gint64      newest = 0;
	same = false;
	try {
		Glib::Dir d (package);
		for (std::string const& n : d) {
			const std::string dir = Glib::build_filename (package, n);
			if (Glib::file_test (Glib::build_filename (dir, n + statefile_suffix), Glib::FILE_TEST_EXISTS) && Glib::file_test (Glib::build_filename (dir, "logic-save"), Glib::FILE_TEST_EXISTS)) {
				GStatBuf st;
				if (!g_stat (Glib::build_filename (dir, "logic-save").c_str (), &st) && (best.empty () || (gint64) st.st_mtime > newest)) {
					best   = n; /* the last one that was saved here */
					newest = st.st_mtime;
				}
				const std::string now = ProjectFile::active_alternative (package);
				same = !now.empty () && checksum (Glib::file_get_contents (Glib::build_filename (now, "ProjectData"))) == Glib::file_get_contents (Glib::build_filename (dir, "logic-save"));
				if (same) {
					best = n;
					break;
				}
			}
		}
	} catch (Glib::Error const&) {
	}
	return best;
}

bool
logic_has_changed (std::string const& session_dir)
{
	const std::string package = package_of (session_dir), now = package.empty () ? std::string () : ProjectFile::active_alternative (package);
	if (now.empty ()) {
		return false;
	}
	try {
		return checksum (Glib::file_get_contents (Glib::build_filename (now, "ProjectData"))) != Glib::file_get_contents (Glib::build_filename (session_dir, "logic-save"));
	} catch (Glib::Error const&) {
		return false;
	}
}

bool
write_logic_project (Editor& e, std::string const& path, std::string& said)
{
	Session* s = e.session ();
	if (!s || s->actively_recording ()) {
		return false;
	}
	if (Glib::file_test (path, Glib::FILE_TEST_EXISTS)) {
		/* it can be somebody's work, and not all of it is known here */
		said = _("There is already something with that name. Choose another one");
		return false;
	}
	const std::string part = path + ".part";
	if (Glib::file_test (part, Glib::FILE_TEST_EXISTS)) {
		PBD::remove_directory (part);
	}

	ProjectFile::Project      p;
	Lost                      lost;
	Files                     files (*s, Glib::build_filename (part, "Media", "Audio Files"));
	const std::string data = gather (e, files, p, lost);
	bool              good = !data.empty () && write_package (part, basename_nosuffix (path), data, p);
	if (good) {
		/* it must be possible to read what has been written */
		ProjectFile::Project again;
		good = ProjectFile::read (part, again).empty () && again.tracks.size () == p.tracks.size () && again.auxes.size () == p.auxes.size ();
	}
	if (!good || g_rename (part.c_str (), path.c_str ())) {
		PBD::remove_directory (part);
		said = _("The project could not be written");
		return false;
	}

	auto say = [&] (std::string const& l) { said += (said.empty () ? "" : "\n\n") + l; };
	if (!lost.plugins.empty ()) {
		say (string_compose (_("Logic Pro does not have these plug-ins, and their slots are empty: %1"), some_of (lost.plugins)));
	}
	if (!lost.sounds.empty ()) {
		say (string_compose (_("The audio of these regions could not be written: %1"), some_of (lost.sounds)));
	}
	if (!lost.outputs.empty ()) {
		say (string_compose (_("These channels used other outputs of the audio device, and go to the Stereo Out: %1"), some_of (lost.outputs)));
	}
	if (lost.parameters) {
		say (string_compose (_("The automation of plug-ins was not written (%1)"), lost.parameters));
	}
	if (lost.off) {
		say (string_compose (_("Automation that was not in Read was not written (%1)"), lost.off));
	}
	if (p.rate != 44100 && p.rate != 48000) {
		say (_("Logic Pro will open the project at 48 kHz. Choose its sample rate in Project Settings, Audio"));
	}
	return true;
}

void
export_logic_project (Editor& e)
{
	Session* s = e.session ();
	if (!s) {
		return;
	}
	std::vector<std::string> const to = ask_files (SaveFile, _("Logic Project"), "*.logicx", Glib::path_get_dirname (s->path ()), s->snap_name () + ".logicx");
	if (to.empty ()) {
		return;
	}
	std::string path = to.front (), said;
	if (!Glib::str_has_suffix (Glib::ustring (path).lowercase ().raw (), ".logicx")) {
		path += ".logicx";
	}
	const bool good = write_logic_project (e, path, said);
	if (!good) {
		if (!said.empty ()) {
			notice (said);
		}
	} else if (said.empty ()) {
		notice (string_compose (_("%1 has been saved for Logic Pro"), basename_nosuffix (path)));
	} else {
		ask_buttons (string_compose (_("%1 has been saved for Logic Pro, but not all of it"), basename_nosuffix (path)), said, { _("OK") }, 0);
	}
}

} // namespace Logic
