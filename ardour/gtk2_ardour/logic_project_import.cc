/*
 * OpenLogic - File, Import, Logic Projects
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

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include <glib/gstdio.h>

#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include "pbd/basename.h"
#include "pbd/control_math.h"
#include "pbd/file_utils.h"
#include "pbd/controllable.h"
#include "pbd/memento_command.h"
#include "pbd/unwind.h"
#include "pbd/stateful_diff_command.h"

#include "evoral/Event.h"

#include "ardour/graph_hold.h"
#include "ardour/audioregion.h"
#include "ardour/automation_control.h"
#include "ardour/automation_list.h"
#include "ardour/audioengine.h"
#include "ardour/dB.h"
#include "ardour/filename_extensions.h"
#include "ardour/filesystem_paths.h"
#include "ardour/gain_control.h"
#include "ardour/io.h"
#include "ardour/location.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/midi_track.h"
#include "ardour/mute_control.h"
#include "ardour/playlist.h"
#include "ardour/plugin_insert.h"
#include "ardour/plugin_manager.h"
#include "ardour/region_factory.h"
#include "ardour/route_group.h"
#include "ardour/session.h"
#include "ardour/session_directory.h"
#include "ardour/solo_control.h"
#include "ardour/source.h"
#include "ardour/unknown_processor.h"
#include "ardour/utils.h"
#include "ardour/vst3_plugin.h"

#include "temporal/tempo.h"

#include "actions.h"
#include "ardour_ui.h"
#include "editor.h"
#include "gui_object.h"
#include "logic_flex.h"
#include "logic_takes.h"
#include "logic_bar.h"
#include "logic_buses.h"
#include "logic_dialogs.h"
#include "logic_menus.h"
#include "logic_project_file.h"
#include "logic_samples.h"
#include "logic_stacks.h"
#include "logic_stock.h"
#include "logic_strip.h"
#include "midi_time_axis.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

namespace {

/** a Mac writes the accents of a file apart from the letters */
std::string
same_name (std::string const& s)
{
	return Glib::ustring (s).normalize (Glib::NORMALIZE_DEFAULT_COMPOSE).casefold ().raw ();
}

/** Looks for the files of a project where Logic leaves them */
class Finder
{
public:
	Finder (std::string const& package) : _package (package), _beside (Glib::path_get_dirname (package)) {}

	std::string find (ProjectFile::File const& f)
	{
		std::vector<std::string> in;
		const std::string        media = Glib::build_filename (_package, "Media");
		if (!f.folder.empty () && f.folder[0] != '/' && f.folder[0] != '~' && f.folder.find ("..") == std::string::npos) {
			in.push_back (Glib::build_filename (media, f.folder));
			in.push_back (Glib::build_filename (_beside, f.folder));
		}
		in.push_back (Glib::build_filename (media, "Audio Files"));
		in.push_back (media);
		in.push_back (Glib::build_filename (_beside, "Audio Files"));
		in.push_back (_beside);
		const std::string name = same_name (f.name);
		for (auto const& d : in) {
			std::map<std::string, std::string> const& l = names (d);
			auto                                      i = l.find (name);
			if (i != l.end ()) {
				return i->second;
			}
		}
		return "";
	}

	/** the sound of a sampler, that is in a folder of its own or in the library */
	std::string sample (std::string const& name)
	{
		if (!_looked) {
			_looked = true;
			look (Glib::build_filename (_package, "Media", "Samples"), 0);
			look (Glib::build_filename (_beside, "Samples"), 0);
		}
		auto i = _samples.find (same_name (name));
		if (i == _samples.end () && !_library) {
			/* only if it is not in the project: it has thousands of files */
			_library = true;
			look (Glib::build_filename (Glib::get_user_special_dir (Glib::USER_DIRECTORY_DOCUMENTS), "Logic-Pro-Library-bundle", "Samples"), 0);
		}
		i = _samples.find (same_name (name));
		return i == _samples.end () ? std::string () : i->second;
	}

private:
	void look (std::string const& dir, int depth)
	{
		if (depth > 6 || !Glib::file_test (dir, Glib::FILE_TEST_IS_DIR)) {
			return;
		}
		for (auto const& f : names (dir)) {
			_samples.insert (f); /* the first one stays */
		}
		try {
			Glib::Dir d (dir);
			for (std::string const& n : d) {
				look (Glib::build_filename (dir, n), depth + 1);
			}
		} catch (Glib::Error const&) {
		}
	}

	std::map<std::string, std::string> _samples;
	bool                               _looked = false, _library = false;

	std::map<std::string, std::string> const& names (std::string const& dir)
	{
		auto i = _dirs.find (dir);
		if (i != _dirs.end ()) {
			return i->second;
		}
		std::map<std::string, std::string>& l = _dirs[dir];
		if (Glib::file_test (dir, Glib::FILE_TEST_IS_DIR)) {
			try {
				Glib::Dir d (dir);
				for (std::string const& n : d) {
					const std::string p = Glib::build_filename (dir, n);
					if (Glib::file_test (p, Glib::FILE_TEST_IS_REGULAR)) {
						l[same_name (n)] = p;
					}
				}
			} catch (Glib::Error const&) {
				/* it can not be read: as if it was empty */
			}
		}
		return l;
	}

	std::string                                               _package, _beside;
	std::map<std::string, std::map<std::string, std::string>> _dirs;
};

void
once (std::vector<std::string>& l, std::string const& s)
{
	if (std::find (l.begin (), l.end (), s) == l.end ()) {
		l.push_back (s);
	}
}

/** letters and numbers only: "COFFEE The Pun" and "Coffee-ThePun" */
std::string
plain (std::string const& s)
{
	std::string out;
	for (unsigned char c : s) {
		if (isalnum (c)) {
			out += tolower (c);
		}
	}
	return out;
}

/** Four letters as they are in the identifier of a VST3 */
std::string
in_hex (std::string const& s)
{
	std::string out;
	char        b[4];
	for (unsigned char c : s) {
		snprintf (b, sizeof (b), "%02X", c);
		out += b;
	}
	return out;
}

/** The same plug-in, if it is in this computer. Many of them have the codes of
 * their Audio Unit in the identifier of the VST3: first the one of JUCE, that
 * has both, and then the one that is also a VST2, that has only its own. If
 * not, by its name: Logic keeps 11 letters */
PluginInfoPtr
same_plugin (ProjectFile::Plugin const& p, bool instrument)
{
	/* "COFFEEPUN x64", as much of it as there is room for */
	std::string name = p.name;
	for (char const* tail : { " x64", " x6", " x", " " }) {
		const std::string t = tail;
		if (name.size () > t.size () && name.compare (name.size () - t.size (), t.size (), t) == 0) {
			name.resize (name.size () - t.size ());
			break;
		}
	}
	const std::string n = plain (name), code = in_hex (p.code), maker = in_hex (p.maker);
	PluginManager&    m = PluginManager::instance ();
	PluginInfoPtr     best;
	int               how = 0;
	for (PluginInfoList const* l : { &m.vst3_plugin_info (), &m.windows_vst_plugin_info () }) {
		for (auto const& i : *l) {
			if (is_stock (i)) {
				continue; /* ours take only the place of those of Logic: another maker may use the same name */
			}
			if (i->is_instrument () != instrument || m.get_status (i) == PluginManager::Hidden || m.get_status (i) == PluginManager::Concealed) {
				continue;
			}
			std::string id = i->unique_id;
			std::transform (id.begin (), id.end (), id.begin (), [] (unsigned char c) { return toupper (c); });
			int k = 0;
			if (i->type == ARDOUR::VST3 && code.size () == 8 && id.size () == 32) {
				bool c = false, f = false;
				for (int o = 0; o < 32; o += 8) {
					c = c || id.compare (o, 8, code) == 0;
					f = f || id.compare (o, 8, maker) == 0;
				}
				k = c && f ? 4 : id.compare (0, 14, "565354" + code) == 0 ? 3 : 0;
			}
			const std::string o = plain (i->name);
			if (!k && !n.empty ()) {
				k = o == n ? 2 : name.size () >= 11 && o.compare (0, n.size (), n) == 0 ? 1 : 0;
			}
			if (k > how) {
				how  = k;
				best = i;
			}
		}
	}
	return best;
}

/** the one of this computer, also if it came with Logic */
PluginInfoPtr
plugin_here (ProjectFile::Plugin const& p, bool instrument)
{
	return p.apple ? stock_plugin (p, instrument) : same_plugin (p, instrument);
}

/** @return false if they are in a way that is not known: it keeps those of the factory */
bool
load_settings (std::shared_ptr<Processor> p, ProjectFile::Plugin const& from)
{
	std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (p);
	std::shared_ptr<VST3Plugin>   v  = pi ? std::dynamic_pointer_cast<VST3Plugin> (pi->plugin ()) : std::shared_ptr<VST3Plugin> ();
	if (!v) {
		return false;
	}
	auto part = [&] (char const* k) {
		auto i = from.settings.find (k);
		return i == from.settings.end () ? std::string () : i->second;
	};
	/* JUCE writes the same in all of its formats. The one of Steinberg makes
	 * an Audio Unit out of a VST3, with its two parts */
	std::string juce = part ("jucePluginState"), own, other;
	if (!juce.empty () && v->save_parts (own, other) && own.size () >= 176 && own.compare (0, 4, "VstW") == 0) {
		/* one that takes the place of a VST2 (COFFEE The Pun) wants it inside of
		 * a bank of those. Its own one has all that goes before */
		auto big = [&own] (size_t at, uint32_t v) {
			for (int i = 0; i < 4; ++i) {
				own[at + i] = (char) (v >> (24 - 8 * i));
			}
		};
		if (juce.size () > 160 && juce.compare (0, 4, "CcnK") == 0 && juce.compare (8, 4, "FBCh") == 0) {
			/* those of Acustica write a bank of their own, with a number that is not the one of the Mac */
			juce.replace (16, 4, own.substr (32, 4));
		}
		big (20, 152 + juce.size ());
		big (172, juce.size ());
		juce = own.substr (0, 176) + juce;
	}
	return !juce.empty () ? v->load_parts (juce, "") : !part ("Processor State").empty () && v->load_parts (part ("Processor State"), part ("Controller State"));
}

/** "Cmaj", "F#min", "Bbmaj": its place in key_name () */
int
key_number (std::string const& k)
{
	static int const tones[] = { 9, 11, 0, 2, 4, 5, 7 };
	if (k.size () < 4 || k[0] < 'A' || k[0] > 'G') {
		return -1;
	}
	const int t = tones[k[0] - 'A'] + (k[1] == '#') - (k[1] == 'b');
	return (t + 12) % 12 + (k.compare (k.size () - 3, 3, "min") == 0 ? 12 : 0);
}

/** what a track plays, and its takes and alternatives */
std::vector<std::vector<ProjectFile::Region>*>
lists (ProjectFile::Track& t)
{
	std::vector<std::vector<ProjectFile::Region>*> all = { &t.regions };
	for (auto* l : { &t.takes, &t.alternatives }) {
		for (auto& i : *l) {
			all.push_back (&i.regions);
		}
	}
	return all;
}

/** nothing can be before the beginning here: all of it goes some bars later */
void
move_to_start (ProjectFile::Project& p)
{
	double first = 0;
	for (auto& t : p.tracks) {
		for (auto const* l : lists (t)) {
			for (auto const& r : *l) {
				first = std::min (first, r.at);
			}
		}
	}
	for (auto const& m : p.markers) {
		first = std::min (first, m.at);
	}
	if (first < 0) {
		const double bar = p.meters.front ().num * 4. / p.meters.front ().den;
		const double by  = ceil (-first / bar - 1e-6) * bar;
		for (auto& t : p.tracks) {
			for (auto* l : lists (t)) {
				for (auto& r : *l) {
					r.at += by;
				}
			}
		}
		for (auto* l : { &p.tracks, &p.auxes }) {
			for (auto& t : *l) {
				for (auto& a : t.automation) {
					for (auto& q : a.points) {
						q.at += by;
					}
				}
			}
		}
		for (auto& m : p.markers) {
			m.at += by;
		}
		for (size_t i = 1; i < p.tempos.size (); ++i) {
			p.tempos[i].at += by;
		}
		for (size_t i = 1; i < p.meters.size (); ++i) {
			p.meters[i].at += by;
		}
	}
}

/** Pitch Correction is not here yet. Where the notes of a track are known, by Flex
 * Pitch, each one goes to the nearest of its scale, that is what it would do.
 * @return the names of those tracks */
std::vector<std::string>
correct_pitch (ProjectFile::Project& p)
{
	std::vector<std::string> names;
	for (auto& t : p.tracks) {
		if (t.flex != ProjectFile::Track::FlexPitch) {
			continue;
		}
		for (auto const& i : t.plugins) {
			const std::vector<float> v = i.apple && !i.off && i.name == "PitchCor" ? ProjectFile::settings_of (i) : std::vector<float> ();
			if (v.size () < 17) {
				continue;
			}
			/* from the sixth one on, the twelve notes that it may be, from C */
			bool some = false;
			for (int k = 0; k < 12; ++k) {
				some = some || v[5 + k] > .5;
			}
			for (auto* l : lists (t)) for (auto& r : *l) {
				for (auto& x : r.flex) {
					if (!some || !x.note || x.pitch <= 0) {
						continue;
					}
					const double now  = x.pitch + x.change + r.shift;
					double       best = 1e9;
					for (int k = (int) floor (now) - 6; k <= (int) floor (now) + 7; ++k) {
						if (k >= 0 && v[5 + k % 12] > .5 && fabs (k - now) < fabs (best - now)) {
							best = k;
						}
					}
					if (best < 1e8) {
						x.change = best - x.pitch - r.shift;
						once (names, t.name);
					}
				}
			}
			break;
		}
	}
	return names;
}

/** The main track of a stack that is not of instruments has no regions here: each
 * subtrack gets them. @return the names of those stacks */
std::vector<std::string>
regions_to_subtracks (ProjectFile::Project& p)
{
	std::vector<std::string> names;
	for (size_t i = 0; i < p.tracks.size (); ++i) {
		ProjectFile::Track& t = p.tracks[i];
		if (t.kind != ProjectFile::Track::Folder) {
			continue; /* a summing stack plays them itself */
		}
		bool some = false;
		for (size_t k = i + 1; k < p.tracks.size () && p.tracks[k].depth > t.depth; ++k) {
			for (auto const& r : t.regions) {
				if (!r.audio && p.tracks[k].kind == ProjectFile::Track::Instrument) {
					p.tracks[k].regions.push_back (r);
					some = true;
				}
			}
			std::stable_sort (p.tracks[k].regions.begin (), p.tracks[k].regions.end (), [] (ProjectFile::Region const& a, ProjectFile::Region const& b) { return a.at < b.at; });
		}
		if (some) {
			once (names, t.name);
		}
	}
	return names;
}

/** In Logic a crossfade takes sound from beyond the edges of the two regions, half
 * of it from each one. Here they overlap, and the second one fades in over the first */
void
open_crossfades (ProjectFile::Project& p)
{
	auto seconds = [&] (double from, double to) {
		double s = 0;
		for (size_t i = 0; i < p.tempos.size (); ++i) {
			const double a = i ? p.tempos[i].at : -1e9, b = i + 1 < p.tempos.size () ? p.tempos[i + 1].at : 1e9;
			s += std::max (0., std::min (b, to) - std::max (a, from)) * 60 / p.tempos[i].bpm;
		}
		return s;
	};
	auto bpm = [&] (double at) {
		double v = p.tempos.front ().bpm;
		for (auto const& i : p.tempos) {
			v = i.at <= at ? i.bpm : v;
		}
		return v;
	};
	for (auto& t : p.tracks) for (auto* l : lists (t)) {
		std::vector<ProjectFile::Region>& all = *l;
		for (size_t i = 0; i < all.size (); ++i) {
			ProjectFile::Region& a = all[i];
			if (a.cross <= 0 || !a.audio) {
				continue;
			}
			if (i + 1 >= all.size () || !all[i + 1].audio) {
				a.fade_out = a.cross;
				continue;
			}
			ProjectFile::Region& b    = all[i + 1];
			const double         ra   = p.files[a.file].rate ? p.files[a.file].rate : 44100, rb = p.files[b.file].rate ? p.files[b.file].rate : 44100;
			/* with Flex, what they take from the file is not what they last */
			const bool                 fa = t.flex && !a.flex.empty (), fb = t.flex && !b.flex.empty ();
			const ProjectFile::FlexMap ma (a, bpm (b.at) / 60 / ra), mb (b, bpm (b.at) / 60 / rb);
			const double               stop = ma.heard (a.frames);
			/* from the end of one to the beginning of the other */
			const double         end  = seconds (a.at, b.at) - (fa ? seconds (a.at, a.at + stop) : a.frames / ra);
			double               half = a.cross / 2000;
			if (fabs (end) > half) {
				a.fade_out = a.cross;
				continue;
			}
			/* not more than what there is in the files */
			half = std::min (half, b.start / rb);
			if (p.files[a.file].frames) {
				half = std::min (half, std::max (0., (p.files[a.file].frames - a.start - a.frames) / ra - end));
			}
			half = std::min (half, std::min (a.frames / ra, b.frames / rb) / 2);
			if (half < .001) {
				continue;
			}
			const double  back = half * bpm (b.at) / 60;
			a.frames           = fa ? llrint (ma.source (stop + (half + end) * bpm (b.at) / 60)) : a.frames + llrint ((half + end) * ra);
			if (p.files[a.file].frames) {
				a.frames = std::min<int64_t> (a.frames, (int64_t) p.files[a.file].frames - a.start);
			}
			const int64_t more = std::min<int64_t> (b.start, fb ? llrint (-mb.source (-back)) : llrint (half * rb));
			b.at -= back;
			b.start -= more;
			b.frames += more;
			for (auto& x : b.flex) {
				x.at += more;
				x.heard += back;
			}
			b.fade_in = half * 2000;
			b.cross_in = true;
			p.crossfades -= l == &t.regions; /* only those were counted */
		}
	}
}

/** the icons of Logic that have been seen, and the nearest ones here */
char const*
icon_of (int n)
{
	static std::map<int, char const*> const all = {
		{ 0x106d, "percusion" }, { 0x1070, "percusion" }, { 0x1072, "percusion" }, { 0x1073, "percusion" }, { 0x1074, "percusion" }, { 0x1076, "percusion" }, { 0x1077, "percusion" }, { 0x1078, "percusion" },
		{ 0x10c7, "voz" }, { 0x10cc, "voz" }, { 0x10e5, "sinte" }, { 0x10e6, "sinte" }, { 0x10e7, "sinte" }, { 0x1168, "percusion" },
		{ 0x11a8, "bombo" }, { 0x11a9, "bombo" }, { 0x11aa, "bombo" }, { 0x11ab, "caja" }, { 0x11ad, "caja" }, { 0x11ae, "charles" }, { 0x11af, "charles" }, { 0x11b1, "platillo" }, { 0x11b2, "platillo" }, { 0x11b3, "platillo" },
		{ 0x11b4, "percusion" }, { 0x11b5, "percusion" }, { 0x11b6, "percusion" }, { 0x11b7, "percusion" }, { 0x11b8, "percusion" }, { 0x11b9, "percusion" }, { 0x11ba, "percusion" }, { 0x11bb, "percusion" }, { 0x11bc, "percusion" },
		{ 0x11bd, "tom" }, { 0x11be, "tom" }, { 0x11bf, "tom" }, { 0x11d5, "bateria" }, { 0x11d6, "bateria" }, { 0x11da, "bajo" }, { 0x11dc, "cuerdas" }, { 0x11dd, "cuerdas" }, { 0x11de, "cuerdas" },
		{ 0x11e3, "piano" }, { 0x11e4, "piano" }, { 0x11e5, "piano" }, { 0x11e7, "teclas" }, { 0x11e8, "teclas" }, { 0x11f1, "viento" }, { 0x11f2, "viento" }, { 0x11fa, "voz" }, { 0x11ff, "voz" },
		{ 0x1219, "percusion" }, { 0x121b, "bateria" }, { 0x1220, "sinte" }, { 0x1221, "sinte" }, { 0x1223, "audio" },
	};
	auto i = all.find (n);
	return i == all.end () ? 0 : i->second;
}

void
write_timeline (Editor& e, ProjectFile::Project const& p)
{
	/* TempoMapChange would begin a step of its own, and they can not be nested */
	PublicEditor&               pe (e);
	TempoMap::WritableSharedPtr w (pe.begin_tempo_map_edit ());
	XMLNode*                    before = &w->get_state ();
	{
		TempoMap& m = *w;
		for (auto const& i : p.meters) {
			m.set_meter (Temporal::Meter (i.num, i.den), timepos_t (Beats::from_double (std::max (0., i.at))));
		}
		bool first = true;
		for (auto const& i : p.tempos) {
			const double bpm = std::max (5., std::min (990., i.bpm));
			if (first || i.at <= 0) {
				TempoPoint& t = const_cast<TempoPoint&> (m.tempo_at (timepos_t (Beats ())));
				m.change_tempo (t, Temporal::Tempo (bpm, 4));
			} else {
				m.set_tempo (Temporal::Tempo (bpm, 4), timepos_t (Beats::from_double (i.at)));
			}
			first = false;
		}
	}
	e.session ()->add_command (new Temporal::TempoCommand (_("tempo map change"), before, &w->get_state ()));
	pe.commit_tempo_map_edit (w, true);
}

void
write_key (Editor& e, ProjectFile::Project const& p)
{
	const int k = key_number (p.key);
	if (k >= 0) {
		static_cast<PublicEditor&> (e).logic_set_key (key_name (k));
	}
}

struct Loop {
	std::shared_ptr<Region> region;
	timepos_t               end; /* zero: that of the project */
};

/** where the repeats of a region stop */
timepos_t
loop_end (std::vector<ProjectFile::Region> const& all, ProjectFile::Region const& r, std::function<timepos_t (double)> const& place)
{
	double end = r.loop > 0 ? r.at + r.loop : 0;
	for (auto const& o : all) {
		if (o.at > r.at + 1e-4) {
			end = end > 0 ? std::min (end, o.at) : o.at;
			break; /* they are in order */
		}
	}
	return end > 0 ? place (end) : timepos_t (0);
}

std::shared_ptr<Region>
add_midi (Session& s, MidiTimeAxisView& v, ProjectFile::Region const& r)
{
	const Beats                 at = Beats::from_double (r.at);
	std::shared_ptr<MidiRegion> m  = v.add_region (timepos_t (at), timecnt_t (Beats::from_double (r.length), timepos_t (at)), false);
	if (!m || !m->model ()) {
		return std::shared_ptr<Region> ();
	}
	if (m->position () != timepos_t (at)) {
		/* add_region () follows Snap */
		m->clear_changes ();
		m->set_position (timepos_t (at));
		s.add_command (new StatefulDiffCommand (m));
	}
	for (auto const& i : r.controls) {
		const uint8_t kind = i.status & 0xf0;
		if (kind == 0xc0) {
			continue; /* a program of an instrument that is not here */
		}
		const bool    one    = kind == 0xd0;
		uint8_t       b[3]   = { i.status, one ? std::max (i.data1, i.data2) : i.data1, i.data2 };
		const int     size   = one ? 2 : 3;
		const Evoral::Parameter k = midi_parameter (b, size);
		if (k.type () == NullAutomation) {
			continue;
		}
		if (std::shared_ptr<Evoral::Control> c = m->model ()->control (k, true)) {
			const Evoral::Event<samplepos_t> ev (Evoral::MIDI_EVENT, 0, size, b);
			c->list ()->fast_simple_add (timepos_t (Beats::from_double (i.at)), ev.value ());
		}
	}
	MidiModel::NoteDiffCommand* c = m->model ()->new_note_diff_command (_("import project"));
	for (auto const& i : r.notes) {
		c->add (std::shared_ptr<Evoral::Note<Beats>> (new Evoral::Note<Beats> (i.channel, Beats::from_double (i.at), std::max (Beats::ticks (1), Beats::from_double (i.length)), i.pitch, i.velocity)));
	}
	m->model ()->apply_diff_command_as_subcommand (s, c);
	return m;
}

/** Where some quarter notes are, also between two ticks: one is some samples long */
samplepos_t
sample_of (TempoMap const& map, double quarters)
{
	const double      ticks = quarters * ticks_per_beat, whole = floor (ticks);
	const Beats       b     = Beats::ticks ((int64_t) whole);
	const samplepos_t a     = map.sample_at (b), c = map.sample_at (b + Beats::ticks (1));
	return a + llrint ((ticks - whole) * (c - a));
}

std::shared_ptr<Region>
add_audio (Session& s, Playlist& pl, ProjectFile::Region const& r, SourceList const& src, int file_rate, samplepos_t at)
{
	/* the file has been converted to the rate of the project */
	const double      rate   = s.nominal_sample_rate ();
	const double      ratio  = file_rate ? rate / file_rate : 1;
	const samplecnt_t all    = src[0]->length ().samples ();
	const samplepos_t start  = llrint (r.start * ratio);
	const samplecnt_t length = std::min<samplecnt_t> (llrint (r.frames * ratio), all - start);
	if (start < 0 || length < 1) {
		return std::shared_ptr<Region> ();
	}
	PropertyList p;
	p.add (ARDOUR::Properties::start, timepos_t (start));
	p.add (ARDOUR::Properties::length, timecnt_t (length));
	p.add (ARDOUR::Properties::name, r.name.empty () ? std::string (basename_nosuffix (src[0]->name ())) : r.name);
	p.add (ARDOUR::Properties::layer, 0);
	p.add (ARDOUR::Properties::opaque, true);
	p.add (ARDOUR::Properties::whole_file, false);
	p.add (ARDOUR::Properties::external, true);
	std::shared_ptr<Region> g = RegionFactory::create (src, p);
	if (std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (g)) {
		if (r.gain) {
			a->set_scale_amplitude (dB_to_coefficient (r.gain));
		}
		auto fade = [&] (double ms) { return std::min<samplecnt_t> (llrint (ms * rate / 1000), length); };
		if (fade (r.fade_in) > 64) {
			a->set_fade_in (r.cross_in ? FadeConstantPower : FadeLinear, fade (r.fade_in));
		}
		if (fade (r.fade_out) > 64) {
			a->set_fade_out (FadeLinear, fade (r.fade_out));
		}
	}
	pl.add_region (g, timepos_t (at));
	return g;
}

FlexTrack
flex_of (ProjectFile::Track const& t)
{
	FlexTrack f;
	f.on        = true;
	f.automatic = t.flex_automatic;
	switch (t.flex) {
		case ProjectFile::Track::FlexPitch: f.mode = FlexState::Pitch; break;
		case ProjectFile::Track::Monophonic: f.mode = FlexState::Monophonic; break;
		case ProjectFile::Track::Slicing: f.mode = FlexState::Slicing; break;
		case ProjectFile::Track::Rhythmic: f.mode = FlexState::Rhythmic; break;
		case ProjectFile::Track::Polyphonic: f.mode = FlexState::Polyphonic; break;
		case ProjectFile::Track::Speed: f.mode = FlexState::Speed; break;
		case ProjectFile::Track::Tempophone: f.mode = FlexState::Tempophone; break;
		default: f.on = false; break;
	}
	return f;
}

/** The notes and the markers that Logic wrote. @p ratio: samples here for each one of the file */
void
add_flex (AudioRegion& a, ProjectFile::Region const& r, FlexTrack const& t, int const (&v)[3], double ratio, TempoMap::SharedPtr const& map)
{
	FlexState f;
	auto      in_range = [] (int x, int most) { return std::max (0, std::min (most, x)); };
	auto      decay    = [] (int x) { return x > 48 || x < 0 ? 0.f : (float) (.1 * exp (.06115 * x)); };
	switch (t.mode) {
		case FlexState::Pitch:
			f.formant_track = in_range (v[0], 100) / 100.f;
			f.formant_shift = (in_range (v[1], 96) - 48) * 50;
			f.keep_unvoiced = v[2];
			break;
		case FlexState::Monophonic: f.percussive = v[0]; break;
		case FlexState::Polyphonic: f.complex = v[0]; break;
		case FlexState::Slicing:
			f.fill  = v[0];
			f.decay = decay (v[1]);
			f.slice = in_range (v[2], 99) + 1;
			break;
		case FlexState::Rhythmic:
			f.loop   = std::max (1, in_range (v[0], 100));
			f.decay  = decay (v[1]);
			f.offset = 100 - in_range (v[2], 100);
			break;
		case FlexState::Tempophone:
			f.grain = v[0] == 72 ? 49.f : (float) std::min (500., .1 * exp (.08603 * in_range (v[0], 100)));
			f.cross = in_range (v[1], 100);
			break;
		default: break;
	}
	f.mode      = t.mode;
	f.automatic = t.automatic;
	f.lo        = a.start_sample ();
	f.hi        = f.lo + a.length_samples (); /* of the file, still */
	const samplepos_t at = a.position_sample ();
	auto              in    = [&] (int64_t s) { return f.lo + (samplepos_t) llrint (s * ratio); };
	auto              heard = [&] (double q) { return f.lo + sample_of (*map, r.at + q) - at; };
	f.transpose = r.shift * 100;
	if (r.flex.empty ()) {
		a.set_flex (f);
		return;
	}
	const double               rate = a.session ().nominal_sample_rate (); /* a second further on, for the tempo */
	const ProjectFile::FlexMap time (r, (DoubleableBeats (map->quarters_at_sample (at + llrint (rate))).to_double () - r.at) / rate * ratio);
	const samplepos_t          end = heard (time.heard ((f.hi - f.lo) / ratio));
	if (end > f.lo + 64 && llabs (end - f.hi) >= 3) {
		f.extra = end - f.hi;
	}
	/* all of them hold the time, in any mode: the notes, the markers and the edges of the region */
	for (auto const& x : r.flex) {
		if (r.at + x.heard < 0) {
			continue; /* before the project begins */
		}
		const FlexState::Mark m = { in (x.at), heard (x.heard) };
		if (m.from > f.lo && m.from < f.hi && m.to > f.lo && m.to < f.end () && (f.marks.empty () || (m.from > f.marks.back ().from && m.to > f.marks.back ().to))) {
			f.marks.push_back (m);
		}
	}
	if (!f.extra && std::all_of (f.marks.begin (), f.marks.end (), [] (FlexState::Mark const& m) { return llabs (m.to - m.from) < 3; })) {
		f.marks.clear (); /* nothing has been moved */
	}
	for (size_t i = 0; i < r.flex.size (); ++i) {
		ProjectFile::FlexPoint const& x = r.flex[i];
		if (r.at + x.heard < 0 || !x.note || x.pitch <= 0 || x.length < 1) {
			continue;
		}
		/* never over the next one */
		int64_t until = x.at + x.length;
		for (size_t k = i + 1; k < r.flex.size () && r.flex[k].at < until; ++k) {
			if (r.flex[k].note && r.flex[k].at > x.at) {
				until = r.flex[k].at;
			}
		}
		FlexState::Note n;
		n.from  = in (x.at);
		n.until = in (until);
		n.at    = heard (x.heard);
		if (llabs (n.at - n.from) < 3) {
			n.at = n.from; /* less than what a tick can say */
		}
		n.end = heard (time.heard (until)); /* where what is around leaves it */
		if (llabs (n.end - n.until) < 3) {
			n.end = n.until;
		}
		if (n.until <= f.lo || n.from >= f.hi || n.end <= n.at || (!f.notes.empty () && (n.from < f.notes.back ().until || n.at < f.notes.back ().end - 3))) {
			continue;
		}
		const float now = x.pitch + x.change;
		n.pitch         = x.pitch;
		n.key           = (int) rintf (now);
		n.fine          = (now - n.key) * 100;
		n.in            = x.drift_in * 100;
		n.out           = x.drift_out * 100;
		n.vibrato       = 100 + x.vibrato * 100;
		n.formant       = x.formant * 100;
		n.gain          = x.gain;
		for (int k = 0; k < 3; ++k) {
			n.glide[k] = lrint (x.glide[k] * ratio);
		}
		f.notes.push_back (n);
	}
	a.set_flex (f);
}

/* ---- the Mixer ---- */

/** the slot of a plug-in that is not in this computer */
std::shared_ptr<Processor>
absent (Session& s, ProjectFile::Plugin const& p)
{
	XMLNode x ("Processor");
	x.set_property ("type", X_("logic"));
	x.set_property ("name", p.name);
	x.set_property ("active", !p.off);
	x.set_property ("role", p.notes ? X_("midi") : p.instrument ? X_("instrument") : X_("effect"));
	x.set_property ("logic-slot", p.slot);
	/* as Logic wrote it, to give it back */
	gchar* record = g_base64_encode ((guchar const*) p.state.data (), p.state.size ());
	x.set_property ("logic-record", std::string (record));
	g_free (record);
	if (p.instrument) {
		x.add_child_nocopy (*ChanCount (DataType::AUDIO, 2).state (X_("ConfiguredOutput")));
	}
	return std::shared_ptr<Processor> (new UnknownProcessor (s, x, 0)); /* the route becomes its owner */
}

/** a Mac knows it by this, and not all of it is in the VST3 */
void
remember (std::shared_ptr<Processor> q, ProjectFile::Plugin const& p)
{
	const std::string who = p.type + p.maker + p.code;
	if (q && who.size () == 12) {
		ARDOUR_UI::instance ()->gui_object_state->set_property (string_compose ("logic %1", q->id ()), X_("au"), who);
	}
}

/** as Logic wrote it, to give it back */
void
keep_record (std::shared_ptr<Processor> q, ProjectFile::Plugin const& p)
{
	gchar* record = g_base64_encode ((guchar const*) p.state.data (), p.state.size ());
	ARDOUR_UI::instance ()->gui_object_state->set_property (string_compose ("logic %1", q->id ()), X_("record"), std::string (record));
	g_free (record);
}

/** A sampler of Logic has here the one of OpenLogic, with the same sounds */
std::shared_ptr<Processor>
play_samples (std::shared_ptr<Route> r, ProjectFile::Track const& t, ProjectFile::Plugin const& p, Finder& finder)
{
	std::vector<SamplerZone> all;
	for (auto const& z : ProjectFile::zones_of (p, t.note_in >= 0)) {
		const std::string f = finder.sample (z.file);
		if (!f.empty ()) {
			all.push_back ({ f, z.root, z.low, z.high, z.cents, z.gain, z.start, z.end, z.one_shot, z.softest, z.soft, z.hard, z.loop, z.loop_start, z.loop_end });
		}
	}
	return all.empty () ? std::shared_ptr<Processor> () : sampler_with (r, t.name, all);
}

/** Puts the plug-ins of a channel in their order. @p here: those that this computer has too */
void
add_plugins (Session& s, std::shared_ptr<Route> r, ProjectFile::Track const& t, std::vector<std::string>& here, std::vector<std::string>& gone, std::vector<std::string>& alike, std::vector<std::string>& part, Finder& finder, std::vector<std::shared_ptr<Processor>>& placed)
{
	bool instrument = false;
	/* one of Logic that is played by ours */
	auto give = [&] (std::shared_ptr<Processor> q, ProjectFile::Plugin const& p) {
		const StockSettings k = load_stock (std::dynamic_pointer_cast<PluginInsert> (q), p);
		if (k != AllSettings) {
			once (k == SomeSettings ? part : here, p.name);
		}
		keep_record (q, p);
		ARDOUR_UI::instance ()->gui_object_state->set_property (string_compose ("logic %1", q->id ()), X_("stock"), p.name);
	};
	for (auto const& p : t.plugins) {
		placed.push_back (std::shared_ptr<Processor> ());
		std::shared_ptr<Processor> const now = r->the_instrument ();
		if (p.instrument && !instrument) {
			instrument = true;
			/* the track has been made with it, or with one that takes its place */
			if (now && plugin_here (p, true)) {
				placed.back () = now;
				remember (now, p);
				if (p.apple) {
					give (now, p);
				} else if (!load_settings (now, p)) {
					once (here, p.name);
				}
				if (now && p.off) {
					now->enable (false);
				}
			} else if (std::shared_ptr<Processor> own = now && p.apple ? play_samples (r, t, p, finder) : std::shared_ptr<Processor> ()) {
				once (alike, p.name);
				keep_record (own, p);
				ARDOUR_UI::instance ()->gui_object_state->set_property (string_compose ("logic %1", own->id ()), X_("as"), p.name);
				own->enable (!p.off);
			} else if (now) {
				/* the outputs of the track stay as they are */
				r->replace_processor (now, absent (s, p));
				once (gone, p.name);
			}
			continue;
		}
		std::shared_ptr<Processor> q;
		if (!p.notes) {
			if (PluginInfoPtr i = plugin_here (p, false)) {
				if (PluginPtr l = i->load (s)) {
					q.reset (new PluginInsert (s, *r, l));
				}
			}
		}
		bool eq = false;
		if (p.apple && p.name == "Channel EQ") {
			const std::vector<float> v = ProjectFile::settings_of (p);
			if (std::shared_ptr<PluginInsert> e = v.size () > 33 ? new_channel_eq (r) : std::shared_ptr<PluginInsert> ()) {
				q  = e;
				eq = true;
			}
		}
		const bool ours = (bool) q;
		if (!q) {
			q = absent (s, p);
		}
		std::shared_ptr<Processor> const first = now ? now : absent_instrument (r);
		if (p.notes && first ? r->add_processor (q, first) : r->add_processor (q, PreFader)) {
			once (gone, p.name);
			continue;
		}
		if (ours) {
			placed.back () = q;
			remember (q, p);
			q->enable (!p.off);
		}
		if (ours && p.apple && !eq) {
			give (q, p);
		} else if (eq) {
			set_eq_values (std::dynamic_pointer_cast<PluginInsert> (q), ProjectFile::settings_of (p));
			keep_record (q, p);
		} else if (!ours || !load_settings (q, p)) {
			once (ours ? here : gone, p.name);
		}
	}
}

/** The numbers of the buses of the project: the same ones, but where there was
 * already something */
class BusNumbers
{
public:
	BusNumbers (Session& s, ProjectFile::Project const& p) : _s (s)
	{
		for (auto const* l : { &p.tracks, &p.auxes }) {
			for (auto const& t : *l) {
				if (t.bus > 0) {
					_wanted.insert (t.bus);
				}
			}
		}
	}

	/** a number for the Aux of the bus @p n of the project, 0 if it is from no bus or somebody has it */
	int take (int n)
	{
		if (n < 1 || _to.count (n)) {
			for (int k = Buses::count; k > 0; --k) {
				if (!_wanted.count (k) && !Buses::aux (_s, k)) {
					return k;
				}
			}
			return 0;
		}
		return _to[n] = Buses::aux (_s, n) ? Buses::free_number (_s) : n;
	}

	/** @return 0 if nothing listens to it */
	int of (int n) const
	{
		auto i = _to.find (n);
		return i == _to.end () ? 0 : i->second;
	}

private:
	Session&           _s;
	std::set<int>      _wanted;
	std::map<int, int> _to;
};

void
set_strip (std::shared_ptr<Route> r, ProjectFile::Track const& t)
{
	r->gain_control ()->set_value (t.volume < -140 ? 0 : std::min (r->gain_control ()->upper (), (double) dB_to_coefficient (t.volume)), Controllable::NoGroup);
	if (r->pan_azimuth_control () && fabs (t.pan - .5) > .001) {
		r->pan_azimuth_control ()->set_value (t.pan, Controllable::NoGroup);
	}
	if (t.muted) {
		r->mute_control ()->set_value (1, Controllable::NoGroup);
	}
	if (t.solo) {
		r->solo_control ()->set_value (1, Controllable::NoGroup);
	}
}

/* ---- automation ---- */

typedef std::vector<ProjectFile::Automation::Point> Points;

bool
is_level (ProjectFile::Automation const& a)
{
	return a.what == ProjectFile::Automation::Volume || a.what == ProjectFile::Automation::SendLevel;
}

/** the value of a line at @p at. That of a level is straight in what Logic writes, that is not dB */
double
value_at (ProjectFile::Automation const& a, double at)
{
	Points const& p = a.points;
	if (at <= p.front ().at) {
		return p.front ().value;
	}
	for (size_t i = 1; i < p.size (); ++i) {
		if (at < p[i].at) {
			const double f = (at - p[i - 1].at) / (p[i].at - p[i - 1].at), x = p[i - 1].value, y = p[i].value;
			if (a.what == ProjectFile::Automation::Mute || a.what == ProjectFile::Automation::Bypass || a.what == ProjectFile::Automation::SendMute) {
				return x;
			}
			if (!is_level (a)) {
				return x + f * (y - x);
			}
			const double r = pow (10, x / 40) * (1 - f) + pow (10, y / 40) * f;
			return x <= -200 && y <= -200 ? -200 : 40 * log10 (std::max (1e-5, r));
		}
	}
	return p.back ().value;
}

/** The points that are needed for the same line. Those of Logic are always
 * there. The lines of the engine have another curve, so that some more are
 * added where they would be too far */
Points
needed (ProjectFile::Automation const& a, double upper)
{
	Points const& p = a.points;
	Points        out;
	auto gain = [upper] (double db) { return db <= -140 ? 0 : std::min (upper, (double) dB_to_coefficient (db)); };
	std::function<void (double, double, double, double, int)> between = [&] (double t0, double v0, double t1, double v1, int depth) {
		double worst = 0, at = 0;
		for (int i = 1; i < 16; ++i) {
			const double f = i / 16., t = t0 + f * (t1 - t0), v = value_at (a, t);
			double       d;
			if (is_level (a)) {
				const double g = interpolate_gain (gain (v0), gain (v1), f, upper);
				d              = fabs (std::max (-60., v) - std::max (-60., g > 0 ? (double) accurate_coefficient_to_dB (g) : -200.));
			} else {
				d = fabs (v - (v0 + f * (v1 - v0))) * 20;
			}
			if (d > worst) {
				worst = d;
				at    = t;
			}
		}
		if (worst > .4 && depth < 6 && t1 - t0 > .02) {
			const double v = value_at (a, at);
			between (t0, v0, at, v, depth + 1);
			out.push_back ({ at, v, false });
			between (at, v, t1, v1, depth + 1);
		}
	};
	for (size_t i = 0, last = 0; i < p.size (); ++i) {
		if (!p[i].node && i && i + 1 < p.size ()) {
			continue;
		}
		if (i && a.what != ProjectFile::Automation::Mute) {
			between (p[last].at, p[last].value, p[i].at, p[i].value, 0);
		}
		out.push_back (p[i]);
		last = i;
	}
	return out;
}

/** what the regions have of their own takes the place of that of the track */
std::vector<ProjectFile::Automation>
with_regions (ProjectFile::Track const& t, TempoMap const& map)
{
	std::vector<ProjectFile::Automation> all = t.automation;
	for (auto const& r : t.regions) {
		if (r.muted) {
			continue;
		}
		for (auto const& a : r.automation) {
			const double end = r.at + (r.audio && !a.points.empty () ? std::max (a.points.back ().at, r.length) : r.length);
			auto i = std::find_if (all.begin (), all.end (), [&] (ProjectFile::Automation const& o) { return o.what == a.what && o.index == a.index && o.plugin == a.plugin; });
			if (i == all.end ()) {
				all.push_back (a);
				all.back ().points.clear ();
				i = all.end () - 1;
			}
			Points out, in;
			for (auto q : a.points) {
				q.at += r.at;
				in.push_back (q);
			}
			if (!i->points.empty ()) {
				/* it goes back to its line after the region */
				in.push_back ({ end + 1. / 960, value_at (*i, end), true });
				if (i->points.front ().at < r.at) {
					out.push_back ({ r.at - 1. / 960, value_at (*i, r.at), true });
				}
			}
			for (auto const& q : i->points) {
				if (q.at < r.at - 1. / 960 || q.at > end + 1. / 960) {
					out.push_back (q);
				}
			}
			out.insert (out.end (), in.begin (), in.end ());
			std::stable_sort (out.begin (), out.end (), [] (ProjectFile::Automation::Point const& x, ProjectFile::Automation::Point const& y) { return x.at < y.at; });
			i->points = out;
		}
	}
	return all;
}

/** What the number @p n of a plug-in is here. @p to: from 0 to 1, as it is in Logic, to its own value */
std::shared_ptr<AutomationControl>
plugin_value (std::shared_ptr<Processor> p, int n, std::function<double (double)>& to)
{
	std::shared_ptr<PluginInsert> i = std::dynamic_pointer_cast<PluginInsert> (p);
	if (!i) {
		return std::shared_ptr<AutomationControl> ();
	}
	const std::string stock = ARDOUR_UI::instance ()->gui_object_state->get_string (string_compose ("logic %1", p->id ()), X_("stock"));
	if (!stock.empty ()) {
		return stock_control (i, stock, n, to);
	}
	if (is_channel_eq (p)) {
		++n; /* the automation counts from the one after the first */
		std::shared_ptr<AutomationControl> c = eq_control (i, n);
		to = [c, n] (double v) { return std::max (c->lower (), std::min (c->upper (), eq_value (n, eq_from_unit (n, v), false))); };
		return c;
	}
	bool           ok = false;
	const uint32_t k  = i->plugin ()->nth_parameter (n, ok);
	if (!ok || !std::dynamic_pointer_cast<VST3Plugin> (i->plugin ())) {
		return std::shared_ptr<AutomationControl> ();
	}
	std::shared_ptr<AutomationControl> c = i->automation_control (Evoral::Parameter (PluginAutomation, 0, k), true);
	to = [c] (double v) { return c->interface_to_internal (v); };
	return c;
}

/** The switch of a plug-in, if it has one that can move by itself. That of a VST3 is its Bypass, and
 * those of the others say if it is on */
std::shared_ptr<AutomationControl>
plugin_switch (std::shared_ptr<Processor> p, std::function<double (double)>& to)
{
	std::shared_ptr<PluginInsert> i    = std::dynamic_pointer_cast<PluginInsert> (p);
	const uint32_t                port = i ? i->plugin ()->designated_bypass_port () : UINT32_MAX;
	if (port == UINT32_MAX) {
		return std::shared_ptr<AutomationControl> ();
	}
	std::shared_ptr<AutomationControl> c = i->automation_control (Evoral::Parameter (PluginAutomation, 0, port), true);
	if (!c || (c->flags () & Controllable::NotAutomatable)) {
		return std::shared_ptr<AutomationControl> ();
	}
	const bool off = i->type () == ARDOUR::VST3;
	to = [off] (double v) { return (v > .5) == off ? 1. : 0.; };
	return c;
}

/** @p sends: by their number in Logic */
void
write_automation (Session& s, std::shared_ptr<Route> r, std::vector<ProjectFile::Automation> const& lines, std::map<int, std::shared_ptr<Processor>> const& sends, std::vector<std::shared_ptr<Processor>> const& placed, int& lost)
{
	const TempoMap::SharedPtr map (TempoMap::use ());
	for (auto const& a : lines) {
		std::shared_ptr<AutomationControl> c;
		std::function<double (double)>     to;
		switch (a.what) {
			case ProjectFile::Automation::PluginValue:
				if (a.plugin < (int) placed.size ()) {
					c = plugin_value (placed[a.plugin], a.index, to);
				}
				break;
			case ProjectFile::Automation::Bypass:
				if (a.plugin < (int) placed.size ()) {
					c = plugin_switch (placed[a.plugin], to);
				}
				break;
			case ProjectFile::Automation::Volume:
				c = r->gain_control ();
				break;
			case ProjectFile::Automation::Pan:
				c = r->pan_azimuth_control ();
				break;
			case ProjectFile::Automation::Mute:
				c = r->mute_control ();
				break;
			case ProjectFile::Automation::SendLevel: {
				auto i = sends.find (a.index);
				if (i != sends.end ()) {
					c = Buses::level (i->second);
				}
				break;
			}
			case ProjectFile::Automation::SendMute: {
				auto i = sends.find (a.index);
				c      = i != sends.end () ? Buses::sounds (i->second) : std::shared_ptr<AutomationControl> ();
				if (c && !a.points.empty ()) {
					/* it is its line that says if it is heard */
					i->second->enable (true);
				}
				to = [] (double v) { return v > .5 ? 0. : 1.; };
				break;
			}
			default:
				break;
		}
		std::shared_ptr<AutomationList> l = c ? c->alist () : std::shared_ptr<AutomationList> ();
		if (!l || a.points.empty ()) {
			lost += !a.points.empty ();
			continue;
		}
		XMLNode* before = &l->get_state ();
		l->freeze ();
		l->clear ();
		if (a.what == ProjectFile::Automation::Bypass || a.what == ProjectFile::Automation::SendMute) {
			l->set_interpolation (AutomationList::Discrete);
		}
		double last = -1;
		for (auto const& q : to ? a.points : needed (a, c->upper ())) {
			/* two in the same place are a step */
			const double     t  = std::max (std::max (0., q.at), last + 1. / 1920);
			const Beats      b  = Beats::from_double (t);
			const timepos_t  at = l->time_domain () == Temporal::AudioTime ? timepos_t (map->sample_at (b)) : timepos_t (b);
			const double     v  = to ? to (q.value) : !is_level (a) ? q.value : q.value <= -140 ? 0 : std::min (c->upper (), (double) dB_to_coefficient (q.value));
			l->fast_simple_add (at, v);
			last = t;
		}
		l->thaw ();
		s.add_command (new MementoCommand<AutomationList> (*l, before, &l->get_state ()));
		c->set_automation_state (Play);
	}
}

/** "one, two and 3 more" */
std::string
some_of (std::vector<std::string> const& l)
{
	std::string s;
	for (size_t i = 0; i < l.size () && i < 8; ++i) {
		s += (i ? ", " : "") + l[i];
	}
	return l.size () > 8 ? string_compose (_("%1 and %2 more"), s, l.size () - 8) : s;
}

} // namespace

bool
is_logic_project (std::string const& path)
{
	return Glib::file_test (path, Glib::FILE_TEST_IS_DIR) && !ProjectFile::active_alternative (path).empty ();
}

static void lap (char const* what);
static void bring_logic_project (Editor&, std::string const& path, ProjectFile::Project&);

/** Logic has changed the project, and it does not know some of its plug-ins: they are put again in their
 * tracks. @p own: the folder of the project of before */
static void
bring_back (Session& s, std::string const& own)
{
	XMLTree t;
	if (own.empty () || !t.read (Glib::build_filename (own, "logic-kept")) || !t.root ()) {
		return;
	}
	for (auto const* k : t.root ()->children ()) {
		std::string name;
		int         at         = 0;
		bool        instrument = false;
		k->get_property (X_("route"), name);
		k->get_property (X_("at"), at);
		k->get_property (X_("instrument"), instrument);
		std::shared_ptr<Route> r = s.route_by_name (name);
		if (!r || k->children ().empty () || !put_back_plugin (r, *k->children ().front (), at, instrument)) {
			PBD::warning << string_compose (_("A plug-in of %1 could not be put again"), name) << endmsg;
		}
	}
}

/** the project of OpenLogic that was in a .logicx */
static std::string
before_logic (std::string const& path)
{
	bool              same = false;
	const std::string own  = own_project (path, same);
	return own.empty () ? own : Glib::build_filename (path, own);
}

std::string waiting_project;

std::string
logic_project_in (std::vector<std::string> const& all)
{
	for (std::string p : all) {
		while (p.size () > 3 && (p.back () == '/' || p.back () == '\\')) {
			p.erase (p.size () - 1);
		}
		if (is_logic_project (p)) {
			return p;
		}
	}
	return "";
}

bool
place_for (std::string const& path, std::string& dir, std::string& name, bool ours)
{
	bool              same = false;
	const std::string own  = own_project (path, same);
	if (!own.empty () && (same || ours)) {
		name = own;
		dir  = Glib::build_filename (path, own);
		return true;
	}
	/* It is a .logicx too, and another one: that of Logic is never written. If it was made here and Logic
	 * has changed it, it stays where it is, and what was here before is kept beside it */
	const std::string all = Config->get_default_session_parent_dir (), base = legalize_for_universal_path (basename_nosuffix (path));
	std::string       package = own.empty () ? Glib::build_filename (all, base + ".logicx") : path;
	name = base;
	for (int n = 2; Glib::file_test (own.empty () ? package : Glib::build_filename (package, name), Glib::FILE_TEST_EXISTS); ++n) {
		name = string_compose ("%1 %2", base, n);
		if (own.empty ()) {
			package = Glib::build_filename (all, name + ".logicx");
		}
	}
	dir = Glib::build_filename (package, name);
	return false;
}

/** In Logic a project is opened by itself: it is never mixed with the one that was
 * open. Here it gets one with its name, with its own tempo, key and Varispeed */
static void
open_logic_project (std::string const& path)
{
	/* one of OpenLogic has all of it inside, if Logic has not changed it */
	std::string dir, name;
	if (place_for (path, dir, name)) {
		if (!ARDOUR_UI::instance ()->unload_session (false)) {
			ARDOUR_UI::instance ()->load_session (dir, name);
		}
		return;
	}
	/* it is read before the other one is closed */
	std::shared_ptr<ProjectFile::Project> p (new ProjectFile::Project);
	const std::string                     wrong = ProjectFile::read (path, *p);
	if (!wrong.empty ()) {
		notice (wrong);
		return;
	}
	if (!AudioEngine::instance ()->running ()) {
		notice (_("Choose an audio device in Settings before opening this project"));
		return;
	}
	const std::string before = before_logic (path);
	ARDOUR_UI*        ui   = ARDOUR_UI::instance ();
	/* asks about what was not saved */
	if (ui->unload_session (false)) {
		return;
	}
	BusProfile bus;
	bus.master_out_channels = 2;
	importing_project       = true;
	const int failed        = ui->build_session_stage_two (dir, name, "", bus, false, Config->get_preferred_time_domain ());
	importing_project       = false;
	Editor& e = static_cast<Editor&> (PublicEditor::instance ());
	if (failed || !e.session ()) {
		return;
	}
	bring_logic_project (e, path, *p);
	if (e.session ()) {
		lap ("window at the end");
		bring_back (*e.session (), before);
		ui->save_state ("", false);
		lap ("save");
	}
}

/** the project that was made for it is open, and it has nothing yet */
void
fill_waiting ()
{
	const std::string path = waiting_project;
	waiting_project.clear ();
	Editor&              e = static_cast<Editor&> (PublicEditor::instance ());
	ProjectFile::Project p;
	if (path.empty () || !e.session ()) {
		return;
	}
	const std::string wrong = ProjectFile::read (path, p);
	if (!wrong.empty ()) {
		notice (wrong);
		return;
	}
	const std::string before = before_logic (path);
	bring_logic_project (e, path, p);
	lap ("window at the end");
	bring_back (*e.session (), before);
	ARDOUR_UI::instance ()->save_state ("", false);
	lap ("save");
}

void
import_logic_project (Editor& e, std::string path)
{
	Session* s = e.session ();
	if (s && s->actively_recording ()) {
		return;
	}
	if (path.empty ()) {
		/* it is a folder: only a Mac shows it as a file */
		const std::vector<std::string> f = ask_files (ChooseFolder, _("Logic Projects"));
		if (f.empty ()) {
			return;
		}
		path = f.front ();
	}
	while (path.size () > 3 && (path.back () == '/' || path.back () == '\\')) {
		path.erase (path.size () - 1);
	}
	if (!is_logic_project (path)) {
		/* one of OpenLogic has a window of its own */
		try {
			Glib::Dir d (path);
			for (std::string const& n : d) {
				if (Glib::str_has_suffix (n, statefile_suffix)) {
					ActionManager::get_action ("Main", "ImportStrips")->activate ();
					return;
				}
			}
		} catch (Glib::Error const&) {
		}
		/* a folder with the project inside */
		std::vector<std::string> in;
		try {
			Glib::Dir d (path);
			for (std::string const& n : d) {
				const std::string i = Glib::build_filename (path, n);
				if (is_logic_project (i)) {
					in.push_back (i);
				}
			}
		} catch (Glib::Error const&) {
		}
		if (in.size () != 1) {
			notice (in.empty () ? _("This folder is not a project of Logic Pro (.logicx)") : _("There are several projects in this folder: choose one of them"));
			return;
		}
		path = in.front ();
	}

	bool same = false;
	if (s && s->writable () && s->get_tracks ()->empty () && own_project (path, same).empty ()) {
		/* there is nothing yet in this one */
		ProjectFile::Project p;
		const std::string    wrong = ProjectFile::read (path, p);
		if (!wrong.empty ()) {
			notice (wrong);
			return;
		}
		bring_logic_project (e, path, p);
		return;
	}
	/* not from inside of a menu, or of something else of the project that is closed */
	Glib::signal_idle ().connect_once ([path] () { open_logic_project (path); });
}

/** With OPENLOGIC_MEASURE, how long each part takes, in what the program says */
static void
lap (char const* what)
{
	static const bool   on   = g_getenv ("OPENLOGIC_MEASURE");
	static gint64       last = 0;
	const gint64        now  = g_get_monotonic_time ();
	if (on && last) {
		fprintf (stderr, "import: %7.2f s  %s\n", (now - last) / 1e6, what);
		fflush (stderr);
	}
	last = now;
}

static void
bring_logic_project (Editor& e, std::string const& path, ProjectFile::Project& p)
{
	lap ("before");
	/* no windows of the instruments, and nothing is asked */
	PBD::Unwinder<bool> quiet (importing_project, true);
	Session*            s = e.session ();
	move_to_start (p);
	const std::vector<std::string> tuned = correct_pitch (p);
	open_crossfades (p);
	const std::vector<std::string> shared = regions_to_subtracks (p);

	std::vector<std::string> lost, here, gone, alike, part, unheard, outside;
	bool                     tempo_kept = false;
	PublicEditor&            pe (e);

	/* the files first: they are what takes long */
	std::map<int, SourceList> have;
	std::set<int>             used;
	Finder                    finder (path);
	{
		for (auto& t : p.tracks) {
			for (auto const* l : lists (t)) {
				for (auto const& r : *l) {
					if (r.audio) {
						used.insert (r.file);
					}
				}
			}
		}
		Progress progress (_("Importing files…"));
		size_t   n = 0;
		for (int i : used) {
			progress.at (++n, used.size ());
			std::string f = finder.find (p.files[i]);
			SourceList  l;
			if (!f.empty () && bring_in (*s, f, l)) {
				have[i] = l;
			} else {
				once (lost, p.files[i].name);
			}
		}
	}

	lap ("files");
	/* its tempo, only where there was no music yet */
	const bool fresh = s->get_tracks ()->empty ();
	if (!fresh) {
		const TempoMap::SharedPtr m (TempoMap::use ());
		tempo_kept = p.tempos.size () > 1 || p.meters.size () > 1 || fabs (m->tempo_at (timepos_t (0)).quarter_notes_per_minute () - p.tempos.front ().bpm) > .01;
	}
	/* the tracks. They have steps of their own, so they go before that of the regions */
	std::vector<std::pair<ProjectFile::Track const*, std::shared_ptr<Route>>> made;
	{
		Progress progress (_("Importing project…"));
		uint32_t n = 0;
		/* each new track goes below the one before, whatever is selected */
		for (auto const& t : p.tracks) {
			progress.at (++n, p.tracks.size ());
			if (t.kind != ProjectFile::Track::Audio && t.kind != ProjectFile::Track::Instrument) {
				if (t.kind == ProjectFile::Track::Other && t.has_mix && !t.name.empty ()) {
					once (unheard, t.name);
				}
				continue; /* see below */
			}
			const bool    midi = t.kind == ProjectFile::Track::Instrument;
			PluginInfoPtr instrument;
			for (auto const& i : t.plugins) {
				if (midi && i.instrument && !instrument) {
					instrument = plugin_here (i, true);
				}
			}
			std::string const name = t.name.empty () ? std::string (midi ? _("Inst") : _("Audio")) : t.name;
			for (auto const& r : create_tracks (e, midi ? InstrumentTracks : AudioTracks, 1, instrument ? &instrument : 0, name.c_str (), 0, t.stereo ? 2 : 1, made.empty () ? std::shared_ptr<Route> () : made.back ().second)) {
				if (!t.name.empty ()) {
					set_route_name (r, t.name);
				}
				made.push_back ({ &t, r });
			}
		}
	}

	lap ("tracks");
	/* the stacks and the auxiliary channels, those that are inside of another first */
	BusNumbers                                             bus (*s, p);
	std::map<ProjectFile::Track const*, std::shared_ptr<Route>> route;
	for (auto const& i : made) {
		route[i.first] = i.second;
	}
	auto named = [] (std::shared_ptr<Route> r, ProjectFile::Track const& t) {
		if (r && !t.name.empty ()) {
			set_route_name (r, t.name);
		}
	};
	int deepest = 0;
	for (auto const& t : p.tracks) {
		deepest = std::max (deepest, t.depth);
	}
	for (int d = deepest; d >= 0; --d) {
		for (size_t i = 0; i < p.tracks.size (); ++i) {
			ProjectFile::Track const& t = p.tracks[i];
			if (t.depth != d || (t.kind != ProjectFile::Track::Aux && t.kind != ProjectFile::Track::Folder)) {
				continue;
			}
			Stacks::Routes in;
			for (size_t k = i + 1; k < p.tracks.size () && p.tracks[k].depth > d; ++k) {
				if (p.tracks[k].depth == d + 1 && route.count (&p.tracks[k])) {
					in.push_back (route[&p.tracks[k]]);
				}
			}
			std::shared_ptr<Route> r;
			if (t.kind == ProjectFile::Track::Folder) {
				r = Stacks::create (e, Stacks::Folder, in, t.name);
			} else {
				const int n = bus.take (t.bus);
				if (!in.empty ()) {
					if ((r = Stacks::create (e, Stacks::Summing, in, t.name))) {
						Buses::set_number (r, n);
					}
				} else if ((r = Buses::need (*s, n))) {
					Buses::set_only_in_mixer (r, false);
					named (r, t);
				}
			}
			if (r) {
				named (r, t);
				if (std::shared_ptr<MidiTrack> main = Stacks::lead (r)) {
					/* in a kit, each one has its note */
					for (size_t k = i + 1; k < p.tracks.size () && p.tracks[k].depth > d; ++k) {
						std::shared_ptr<MidiTrack> c = route.count (&p.tracks[k]) ? std::dynamic_pointer_cast<MidiTrack> (route[&p.tracks[k]]) : std::shared_ptr<MidiTrack> ();
						if (c && c->logic_lead () == main) {
							c->set_logic_lead (main, p.tracks[k].note_in, p.tracks[k].note_out);
						}
					}
				}
				route[&t] = r;
				made.push_back ({ &t, r });
			}
		}
	}
	for (auto const& t : p.auxes) {
		if (t.bus > 0 && bus.of (t.bus)) {
			once (unheard, t.name); /* another one has its bus */
		} else if (std::shared_ptr<Route> r = Buses::need (*s, bus.take (t.bus))) {
			named (r, t);
			made.push_back ({ &t, r });
		}
	}
	for (auto const& t : p.tracks) {
		if (t.kind == ProjectFile::Track::StereoOut && fresh && s->master_out ()) {
			made.push_back ({ &t, s->master_out () });
			if (s->master_out ()->volume_control ()) {
				s->master_out ()->volume_control ()->set_value (p.master < -140 ? 0 : dB_to_coefficient (p.master), Controllable::NoGroup);
			}
		}
	}

	lap ("stacks and buses");
	/* the routes are put in order once, when all of them have their plug-ins and sends */
	std::unique_ptr<GraphHold> hold (new GraphHold (*s));
	/* now that all of them are there, what each one has and where it goes */
	std::map<Route*, std::map<int, std::shared_ptr<Processor>>> sends;
	std::map<Route*, std::vector<std::shared_ptr<Processor>>>   placed;
	std::map<int, std::shared_ptr<RouteGroup>>                  groups;
	for (auto const& i : made) {
		ProjectFile::Track const& t = *i.first;
		std::shared_ptr<Route>    r = i.second;
		add_plugins (*s, r, t, here, gone, alike, part, finder, placed[r.get ()]);
		if (t.color && !r->is_master ()) {
			r->presentation_info ().set_color (ProjectFile::color_of (t.color) << 8 | 0xff);
		}
		if (t.icon && !r->is_master ()) {
			ARDOUR_UI::instance ()->gui_object_state->set_property (string_compose ("logic %1", r->id ()), X_("icon-of-logic"), string_compose ("%1", t.icon));
		}
		if (char const* i = r->is_master () ? 0 : icon_of (t.icon)) {
			ARDOUR_UI::instance ()->gui_object_state->set_property (string_compose ("logic %1", r->id ()), X_("icon"), std::string (i));
		}
		if (!t.has_mix) {
			continue;
		}
		if (!r->is_master () && t.kind != ProjectFile::Track::Folder) {
			if (t.output == ProjectFile::Track::ToNothing || (t.output > 0 && !bus.of (t.output))) {
				r->output ()->disconnect ();
			} else if (t.output > 0) {
				Buses::output_to (r, bus.of (t.output));
			} else {
				if (t.output == ProjectFile::Track::ToDevice) {
					once (outside, t.name);
				}
				Buses::output_to_master (r);
			}
			for (auto const& q : t.sends) {
				const int n = bus.of (q.bus);
				if (!n) {
					continue; /* nobody would hear it */
				}
				const size_t before = Buses::sends (r).size ();
				bool         twice  = false;
				for (auto const& o : Buses::sends (r)) {
					twice = twice || Buses::number (Buses::target (o)) == n;
				}
				if (twice) {
					continue;
				}
				Buses::send_to (r, std::shared_ptr<Processor> (), n);
				Buses::Sends const all = Buses::sends (r);
				if (all.size () <= before) {
					once (unheard, t.name);
					continue;
				}
				std::shared_ptr<Processor> const o = all.back ();
				Buses::set_mode (r, o, q.mode == ProjectFile::Send::PreFader ? Buses::PreFader : q.mode == ProjectFile::Send::PostFader ? Buses::PostFader : Buses::PostPan, false);
				Buses::level (o)->set_value (q.level <= -140 ? 0 : std::min (Buses::level (o)->upper (), (double) dB_to_coefficient (q.level)), Controllable::NoGroup);
				o->enable (!q.off);
				sends[r.get ()][q.slot] = o;
			}
		}
		set_strip (r, t);
		if (t.group > 0 && !r->is_master ()) {
			std::shared_ptr<RouteGroup>& g = groups[t.group];
			if (!g) {
				/* with the name of another it would be that one */
				size_t n = 1;
				while (std::any_of (s->route_groups ().begin (), s->route_groups ().end (), [&] (std::shared_ptr<RouteGroup> const& o) { return o->name () == string_compose (_("Group %1"), n); })) {
					++n;
				}
				g = s->new_route_group (string_compose (_("Group %1"), n));
				s->add_route_group (g);
				g->set_active (true, 0);
				g->set_gain (true);
				g->set_mute (true);
			}
		}
	}
	for (auto const& i : made) {
		if (i.first->group > 0 && groups[i.first->group] && !i.second->is_master ()) {
			groups[i.first->group]->add (i.second);
		}
	}

	hold.reset ();
	lap ("plug-ins and sends");
	/* one Undo takes back all that follows */
	e.begin_reversible_command (_("Import Logic Project"));
	if (fresh) {
		write_timeline (e, p);
	}
	TempoMap::fetch ();
	const TempoMap::SharedPtr map (TempoMap::use ());
	auto                      place = [&] (double at) { return timepos_t (Beats::from_double (at)); };

	std::vector<Loop> loops;
	samplepos_t       last = 0;
	for (auto const& i : made) {
		ProjectFile::Track const& t    = *i.first;
		const bool                midi = (bool) std::dynamic_pointer_cast<MidiTrack> (i.second);
		MidiTimeAxisView*         view = midi ? dynamic_cast<MidiTimeAxisView*> (pe.time_axis_view_from_stripable (i.second)) : 0;
		std::shared_ptr<Track>    tr   = std::dynamic_pointer_cast<Track> (i.second);
		if (!tr) {
			continue;
		}
		if (t.flex && !midi) {
			set_flex_track (pe, i.second, flex_of (t));
		}
		auto fill = [&] (std::vector<ProjectFile::Region> const& all, bool heard) {
		for (auto const& i : all) {
			std::shared_ptr<Region> g;
			if (i.audio && !midi && have.count (i.file)) {
				tr->playlist ()->clear_changes ();
				g = add_audio (*s, *tr->playlist (), i, have[i.file], p.files[i.file].rate, sample_of (*map, i.at));
				s->add_command (new StatefulDiffCommand (tr->playlist ()));
				if (std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (g)) {
					if (t.flex) {
						const int file_rate = p.files[i.file].rate;
						add_flex (*a, i, flex_of (t), t.flex_values, file_rate ? s->nominal_sample_rate () / (double) file_rate : 1, map);
					}
				}
			} else if (!i.audio && view) {
				g = add_midi (*s, *view, i);
				if (g && !i.name.empty ()) {
					g->set_name (i.name);
				}
				if (g) {
					set_transposition (g, i.shift);
				}
			}
			if (!g) {
				continue;
			}
			if (i.muted) {
				g->set_muted (true);
			}
			last = heard ? std::max (last, g->end_position ().samples ()) : last;
			if (i.looped) {
				loops.push_back ({ g, loop_end (all, i, place) });
			}
		}
		};
		fill (t.regions, true);
		/* the ones that are not heard are filled while the track has them */
		std::shared_ptr<Playlist> const heard = tr->playlist ();
		if (!t.alternatives.empty ()) {
			Takes::set_alternative (heard, t.alternative);
		}
		for (auto const* l : { &t.takes, &t.alternatives }) {
			for (auto const& k : *l) {
				if (std::shared_ptr<Playlist> o = Takes::add (tr, k.name, l == &t.alternatives)) {
					tr->use_playlist (tr->data_type (), o);
					fill (k.regions, false);
					tr->use_playlist (tr->data_type (), heard);
				}
			}
		}
		if (t.takes_open && !t.takes.empty ()) {
			if (RouteTimeAxisView* v = dynamic_cast<RouteTimeAxisView*> (pe.time_axis_view_from_stripable (i.second))) {
				v->logic_show_takes (true);
			}
		}
	}
	lap ("regions");
	for (auto const& l : loops) {
		const timepos_t end = l.end.is_zero () ? timepos_t (last) : l.end;
		if (end > l.region->end_position ()) {
			loop_until (e, l.region, end, false);
		}
	}
	lap ("loops");
	for (auto const& i : made) {
		write_automation (*s, i.second, with_regions (*i.first, *map), sends[i.second.get ()], placed[i.second.get ()], p.automation);
	}
	lap ("automation");
	XMLNode* marks = p.markers.empty () ? 0 : &s->locations ()->get_state ();
	for (auto const& m : p.markers) {
		const timepos_t at (sample_of (*map, m.at));
		s->locations ()->add (new Location (*s, at, at, m.name.empty () ? std::string (_("Marker")) : m.name, Location::IsMark), false);
	}
	if (!p.markers.empty ()) {
		s->add_command (new MementoCommand<Locations> (*s->locations (), marks, &s->locations ()->get_state ()));
	}
	e.commit_reversible_command ();
	if (fresh) {
		write_key (e, p);
		if (p.varispeed || p.speed != 1) {
			Lcd::set_varispeed (*s, p.varispeed, p.speed_mode, std::max (.5, std::min (2., p.speed)));
		}
	}
	s->set_dirty ();

	lap ("markers and commit");
	/* Logic does not write in the song if they were open */
	for (auto const& i : made) {
		if (Stacks::kind (i.second) != Stacks::None) {
			Stacks::set_open (i.second, false);
		}
	}

	/* what Logic wrote, for when all of it can be read */
	try {
		const std::string dir = Glib::build_filename (s->path (), "logic");
		g_mkdir_with_parents (dir.c_str (), 0755);
		const std::string from = Glib::build_filename (ProjectFile::active_alternative (path), "ProjectData");
		std::string       to   = Glib::build_filename (dir, basename_nosuffix (path) + ".ProjectData");
		for (int i = 2; Glib::file_test (to, Glib::FILE_TEST_EXISTS); ++i) {
			to = Glib::build_filename (dir, string_compose ("%1 %2.ProjectData", basename_nosuffix (path), i));
		}
		PBD::copy_file (from, to);
	} catch (...) {
	}

	/* what has not come, so that nobody finds it out later */
	std::string left;
	auto        say = [&] (std::string const& l) { left += (left.empty () ? "" : "\n\n") + l; };
	if (!lost.empty ()) {
		say (string_compose (_("These audio files were not found, and their regions are missing: %1"), some_of (lost)));
	}
	if (!gone.empty ()) {
		say (string_compose (_("These plug-ins are not available. They are in their slots, in grey: %1"), some_of (gone)));
	}
	if (!alike.empty ()) {
		say (string_compose (_("These instruments play the same sounds here, but without their filters, envelopes and modulation: %1"), some_of (alike)));
	}
	if (!here.empty ()) {
		say (string_compose (_("The settings of these plug-ins could not be read. They have the default ones: %1"), some_of (here)));
	}
	if (!part.empty ()) {
		say (string_compose (_("Only some of the settings of these plug-ins could be read: %1"), some_of (part)));
	}
	if (!unheard.empty ()) {
		say (string_compose (_("These channels could not be connected as they were: %1"), some_of (unheard)));
	}
	if (!shared.empty ()) {
		say (string_compose (_("The regions of the main track of these stacks are in each of their subtracks: %1"), some_of (shared)));
	}
	if (!outside.empty ()) {
		say (string_compose (_("These channels used other outputs of the audio device, and go to the Stereo Out: %1"), some_of (outside)));
	}
	const size_t loose = std::count_if (p.files.begin (), p.files.end (), [&] (ProjectFile::File const& f) { return !used.count (&f - p.files.data ()); });
	if (loose) {
		/* cells of Live Loops, or files that are only in the Project Browser */
		say (string_compose (_("Audio files that are not in the Tracks area, as those of Live Loops, were left out (%1)"), loose));
	}
	if (!tuned.empty ()) {
		say (string_compose (_("Pitch Correction is not available yet. Its scale has been given to the notes of Flex Pitch in: %1"), some_of (tuned)));
	}
	if (tempo_kept) {
		say (_("This project already had tracks, so it keeps its own tempo and time signature."));
	}
	if (p.automation || p.crossfades || p.takes > 0 || p.alternatives || p.muted_notes || p.curves || p.adjustments) {
		std::vector<std::string> l;
		auto count = [&] (int n, char const* what) {
			if (n > 0) {
				l.push_back (string_compose ("%1 (%2)", what, n));
			}
		};
		count (p.automation, _("automation of plug-ins and switches"));
		count (p.crossfades, _("crossfades"));
		count (p.takes, _("takes that do not play"));
		count (p.alternatives, _("track alternatives"));
		count (p.muted_notes, _("muted notes"));
		count (p.adjustments, _("MIDI regions with a quantization or a gate that is not known"));
		count (p.curves, _("curves of fades, that are straight here"));
		say (string_compose (_("Not imported: %1"), some_of (l)));
	}
	if (left.empty ()) {
		notice (string_compose (_("%1 has been imported"), basename_nosuffix (path)));
	} else {
		ask_buttons (string_compose (_("%1 has been imported, but not all of it"), basename_nosuffix (path)), left, { _("OK") }, 0);
	}
}

} // namespace Logic
