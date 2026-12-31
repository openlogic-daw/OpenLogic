/*
 * OpenLogic - what can be ordered from the MCP server
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <functional>
#include <locale>
#include <map>
#include <set>
#include <sstream>
#include <stdexcept>

#include <boost/property_tree/json_parser.hpp>
#include <boost/property_tree/ptree.hpp>

#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>
#include <ytkmm/menu.h>
#include <ytkmm/toggleaction.h>
#include <ytkmm/window.h>

#include "pbd/id.h"

#include "ardour/audio_track.h"
#include "ardour/audioregion.h"
#include "ardour/flex.h"
#include "ardour/playlist.h"
#include "ardour/region_factory.h"
#include "ardour/remote.h"
#include "ardour/session.h"
#include "ardour/smf_source.h"
#include "ardour/track.h"

#include "actions.h"
#include "editor.h"
#include "instrument_selector.h"
#include "logic_dialogs.h"
#include "logic_flex.h"
#include "logic_menu.h"
#include "logic_notes.h"
#include "logic_movie.h"
#include "logic_remote.h"
#include "video_timeline.h"
#include "region_view.h"
#include "selection.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

typedef boost::property_tree::ptree            Tree;
typedef std::shared_ptr<RemoteJob>             Job;
typedef std::shared_ptr<AudioRegion>           Audio;

/** the orders that have begun and have not ended: one inside another if the
 * first one has a window open */
static std::vector<Job> doing;
/** files are being read or written: the project cannot change */
static bool moving_files = false;
/** an order of a menu has not ended, and its menu has to stay */
static bool in_menu = false;

static std::vector<std::string> given;
static gint64                   given_until = 0;

namespace {

/** puts a variable back as it was */
struct While {
	While (bool& v) : value (v), before (v) { v = true; }
	~While () { value = before; }
	bool& value;
	bool  before;
};

/* ---- JSON ---- */

std::string
quoted (std::string const& s)
{
	std::string r = "\"";
	for (unsigned char c : s) {
		char buf[8];
		if (c == '"' || c == '\\') {
			r += '\\';
			r += c;
		} else if (c < 0x20) {
			snprintf (buf, sizeof (buf), "\\u%04x", c);
			r += buf;
		} else {
			r += c;
		}
	}
	return r + "\"";
}

/** { ... } or [ ... ] */
class Json
{
public:
	Json (char open = '{') : _close (open == '{' ? '}' : ']'), _first (true)
	{
		_s.imbue (std::locale::classic ());
		_s << open;
	}
	Json& text (char const* k, std::string const& v) { key (k); _s << quoted (v); return *this; }
	Json& yes (char const* k, bool v) { key (k); _s << (v ? "true" : "false"); return *this; }
	Json& number (char const* k, double v) { key (k); _s.precision (10); _s << (std::isfinite (v) ? v : 0); return *this; }
	Json& sample (char const* k, samplepos_t v) { key (k); _s << v; return *this; }
	Json& raw (char const* k, std::string const& v) { key (k); _s << v; return *this; }
	/* for a list */
	Json& add (std::string const& json) { return raw (0, json); }
	std::string str () const { return _s.str () + _close; }

private:
	void key (char const* k)
	{
		if (!_first) {
			_s << ',';
		}
		_first = false;
		if (k) {
			_s << quoted (k) << ':';
		}
	}
	std::ostringstream _s;
	char               _close;
	bool               _first;
};

std::string
list_of (std::vector<std::string> const& v)
{
	Json l ('[');
	for (auto const& s : v) {
		l.add (quoted (s));
	}
	return l.str ();
}

/* ---- what is asked for ---- */

void
wrong (std::string const& what)
{
	throw std::runtime_error (what);
}

std::string
word (Tree const& a, char const* name, bool needed = true)
{
	const std::string s = a.get<std::string> (name, "");
	if (needed && s.empty ()) {
		wrong (std::string ("Missing ") + name);
	}
	return s;
}

/** a number, if it is there, within its limits */
bool
number (Tree const& a, char const* name, double lo, double hi, double& v)
{
	if (!a.get_child_optional (name)) {
		return false;
	}
	const boost::optional<double> n = a.get_optional<double> (name);
	if (!n || !(*n >= lo && *n <= hi)) {
		wrong (string_compose ("%1 must be a number from %2 to %3", name, lo, hi));
	}
	v = *n;
	return true;
}

/** the place of a word in a list */
int
one_of (Tree const& a, char const* name, std::vector<std::string> const& names, int otherwise)
{
	const std::string s = word (a, name, false);
	if (s.empty ()) {
		return otherwise;
	}
	for (size_t i = 0; i < names.size (); ++i) {
		if (!g_ascii_strcasecmp (names[i].c_str (), s.c_str ())) {
			return i;
		}
	}
	std::string all;
	for (auto const& n : names) {
		all += (all.empty () ? "" : ", ") + n;
	}
	wrong (std::string (name) + " must be one of: " + all);
	return otherwise;
}

std::vector<std::string>
words (Tree const& a, char const* name)
{
	std::vector<std::string> v;
	if (boost::optional<Tree const&> l = a.get_child_optional (name)) {
		for (auto const& i : *l) {
			v.push_back (i.second.get_value<std::string> ());
		}
		if (v.empty () && !l->data ().empty ()) {
			v.push_back (l->data ()); /* one alone, without a list */
		}
	}
	return v;
}

Editor&
ed ()
{
	return static_cast<Editor&> (PublicEditor::instance ());
}

Session&
project ()
{
	Session* s = ed ().session ();
	if (!s || s->deletion_in_progress ()) {
		wrong ("There is no project open");
	}
	return *s;
}

PBD::ID
number_id (std::string const& s)
{
	if (s.empty () || s.find_first_not_of ("0123456789") != std::string::npos) {
		wrong ("An id is a number: " + s);
	}
	return PBD::ID (s);
}

std::shared_ptr<Route>
route_of (std::string const& id)
{
	std::shared_ptr<Route> r = project ().route_by_id (number_id (id));
	if (!r) {
		wrong ("Track not found: " + id);
	}
	return r;
}

std::shared_ptr<AudioTrack>
audio_track (std::string const& id)
{
	std::shared_ptr<AudioTrack> t = std::dynamic_pointer_cast<AudioTrack> (route_of (id));
	if (!t) {
		wrong ("This is not an audio track: " + id);
	}
	return t;
}

/** every region of the tracks, with its track */
std::vector<std::pair<std::shared_ptr<Region>, std::shared_ptr<Route> > >
all_regions (Session& s)
{
	std::vector<std::pair<std::shared_ptr<Region>, std::shared_ptr<Route> > > v;
	for (auto const& r : held (s.get_tracks ())) {
		std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (r);
		if (t && t->playlist ()) {
			for (auto const& i : held (t->playlist ()->region_list ())) {
				v.push_back (std::make_pair (i, r));
			}
		}
	}
	return v;
}

std::pair<std::shared_ptr<Region>, std::shared_ptr<Route> >
region_of (std::string const& id)
{
	const PBD::ID want = number_id (id);
	for (auto const& i : all_regions (project ())) {
		if (i.first->id () == want) {
			return i;
		}
	}
	wrong ("Region not found: " + id);
	return std::pair<std::shared_ptr<Region>, std::shared_ptr<Route> > ();
}

/** "startSample", or "startBar" and "startBeat" for @p name start. @return false if there is none */
bool
place (Tree const& a, std::string const& name, timepos_t& at)
{
	const std::string sample = name.empty () ? "sample" : name + "Sample", bar = name.empty () ? "bar" : name + "Bar", beat = name.empty () ? "beat" : name + "Beat";
	double            v = 0, b = 1;
	if (number (a, sample.c_str (), 0, 1e15, v)) {
		at = timepos_t ((samplepos_t) v);
		return true;
	}
	if (!number (a, bar.c_str (), 1, 1e6, v)) {
		return false;
	}
	number (a, beat.c_str (), 1, 1000, b);
	const TempoMap::SharedPtr map (TempoMap::use ());
	b  = std::min (b, map->meter_at (BBT_Argument ((int) v, 1, 0)).divisions_per_bar () + .999);
	at = timepos_t (map->quarters_at (BBT_Argument ((int) v, (int) b, std::min (1919, (int) rint ((b - floor (b)) * 1920)))));
	return true;
}

std::string
region_json (std::shared_ptr<Region> r, std::shared_ptr<Route> t)
{
	return Json ().text ("regionId", r->id ().to_s ()).text ("name", r->name ()).text ("trackId", t->id ().to_s ())
	    .sample ("positionSample", r->position_sample ()).sample ("startSample", r->start ().samples ()).sample ("lengthSamples", r->length_samples ()).str ();
}

/* ---- actions ---- */

std::string
action_list (Tree const& a)
{
	const Glib::ustring              filter = Glib::ustring (word (a, "filter", false)).lowercase ();
	std::vector<std::string>         paths, labels, tips, keys;
	std::vector<Glib::RefPtr<Gtk::Action> > acts;
	ActionManager::get_all_actions (paths, labels, tips, keys, acts);
	Json l ('[');
	for (size_t i = 0; i < paths.size (); ++i) {
		if (Glib::ustring (paths[i] + " " + labels[i]).lowercase ().find (filter) == Glib::ustring::npos) {
			continue;
		}
		Json j;
		j.text ("path", paths[i]).text ("label", labels[i]).yes ("enabled", acts[i]->is_sensitive ());
		if (Glib::RefPtr<Gtk::ToggleAction> t = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic (acts[i])) {
			j.yes ("active", t->get_active ());
		}
		l.add (j.str ());
	}
	return Json ().raw ("actions", l.str ()).str ();
}

std::string
action_run (Tree const& a)
{
	const std::string path  = word (a, "path");
	const size_t      slash = path.find ('/');
	if (slash == std::string::npos) {
		wrong ("The path is Group/name, as in action_list");
	}
	Glib::RefPtr<Gtk::Action> act = ActionManager::get_action (path.substr (0, slash).c_str (), path.substr (slash + 1).c_str (), false);
	if (!act) {
		wrong ("There is no action " + path);
	}
	if (!act->is_sensitive ()) {
		wrong ("This action is off now: " + path);
	}
	act->activate ();
	return Json ().text ("ran", path).str ();
}

/* ---- menus ---- */

/** "Export…" is the same as "Export" */
std::string
bare (std::string s)
{
	for (char const* end : { "\u2026", "..." }) {
		if (Glib::str_has_suffix (s, end)) {
			s.resize (s.size () - strlen (end));
		}
	}
	return Glib::ustring (s).lowercase ();
}

std::string
label_of (Gtk::Widget& w)
{
	Gtk::MenuItem* i = dynamic_cast<Gtk::MenuItem*> (&w);
	return i ? std::string (i->get_label ()) : std::string ();
}

std::string
menu_json (Gtk::Menu& m)
{
	Json l ('[');
	for (Gtk::Widget* w : m.get_children ()) {
		const std::string label = label_of (*w);
		if (label.empty ()) {
			continue;
		}
		Gtk::MenuItem* i = dynamic_cast<Gtk::MenuItem*> (w);
		Json           j;
		j.text ("label", label).yes ("enabled", i->is_sensitive ());
		if (Gtk::CheckMenuItem* c = dynamic_cast<Gtk::CheckMenuItem*> (w)) {
			j.yes ("checked", c->get_active ());
		}
		if (Gtk::Menu* s = i->get_submenu ()) {
			j.raw ("items", menu_json (*s));
		}
		l.add (j.str ());
	}
	return l.str ();
}

void
menus_free ()
{
	if (in_menu) {
		wrong ("The last order of a menu has not ended: there is a window open. See dialog_get");
	}
}

std::string
menu_list (Tree const& a)
{
	menus_free ();
	const std::string        want = bare (word (a, "menu", false));
	std::vector<std::string> names;
	std::string              found;
	Menus::every ([&] (std::string const& name, Gtk::Menu& m) {
		names.push_back (name);
		if (!want.empty () && bare (name) == want) {
			found = menu_json (m);
		}
	});
	if (want.empty ()) {
		return Json ().raw ("menus", list_of (names)).str ();
	}
	if (found.empty ()) {
		wrong ("There is no menu with that name");
	}
	return Json ().raw ("items", found).str ();
}

std::string
menu_run (Tree const& a)
{
	menus_free ();
	const std::vector<std::string> path = words (a, "path");
	if (path.size () < 2) {
		wrong ("The path is a list: the menu, its submenus and the order");
	}
	Gtk::Menu* at = 0;
	Menus::every ([&] (std::string const& name, Gtk::Menu& m) {
		if (bare (name) == bare (path[0])) {
			at = &m;
		}
	});
	Gtk::MenuItem* item = 0;
	for (size_t k = 1; k < path.size (); ++k) {
		item = 0;
		if (at) {
			for (Gtk::Widget* w : at->get_children ()) {
				if (!item && bare (label_of (*w)) == bare (path[k])) {
					item = dynamic_cast<Gtk::MenuItem*> (w);
				}
			}
		}
		if (!item) {
			wrong ("Not found in the menu: " + path[k]);
		}
		if (!item->is_sensitive ()) {
			wrong ("It is off now: " + path[k]);
		}
		at = item->get_submenu ();
	}
	if (at) {
		wrong ("This is a submenu: " + path.back ());
	}
	While w (in_menu);
	item->activate ();
	return Json ().raw ("ran", list_of (path)).str ();
}

/* ---- dialogs ---- */

/** those that can be seen, the newest first */
std::vector<Sheet*>
sheets ()
{
	std::vector<Sheet*> v;
	for (Gtk::Window* w : Gtk::Window::list_toplevels ()) {
		Sheet* s = dynamic_cast<Sheet*> (w);
		if (s && s->is_visible ()) {
			v.push_back (s);
		}
	}
	return v;
}

Sheet&
sheet (Tree const& a)
{
	const std::string title = word (a, "title", false);
	for (Sheet* s : sheets ()) {
		if (title.empty () || s->sheet_title () == title) {
			return *s;
		}
	}
	wrong (title.empty () ? "There is no dialog open" : "There is no dialog with that title");
	return *sheets ().front (); /* not reached */
}

std::string
dialog_get (Tree const&)
{
	Json l ('[');
	for (Sheet* s : sheets ()) {
		Json fields ('[');
		for (auto const& f : s->fields ()) {
			Json j;
			j.text ("label", f.label).text ("value", f.value).yes ("enabled", f.usable);
			if (!f.options.empty ()) {
				j.raw ("options", list_of (f.options));
			}
			fields.add (j.str ());
		}
		l.add (Json ().text ("title", s->sheet_title ()).raw ("buttons", list_of (s->button_labels ())).raw ("fields", fields.str ()).str ());
	}
	return Json ().raw ("dialogs", l.str ()).str ();
}

std::string
dialog_set (Tree const& a)
{
	const std::string label = word (a, "label"), value = word (a, "value", false);
	const std::string why   = sheet (a).set_field (label, value);
	if (!why.empty ()) {
		wrong (why);
	}
	return dialog_get (a);
}

std::string
dialog_press (Tree const& a)
{
	const std::string button = word (a, "button");
	if (!sheet (a).press_button (button)) {
		wrong ("There is no button with that name");
	}
	return Json ().text ("pressed", button).str ();
}

void
give_files (std::vector<std::string> const& files)
{
	given       = files;
	given_until = g_get_monotonic_time () + 60 * G_USEC_PER_SEC;
}

std::string
files_next (Tree const& a)
{
	const std::vector<std::string> files = words (a, "paths");
	for (auto const& f : files) {
		if (!Glib::path_is_absolute (f)) {
			wrong ("The path must be absolute: " + f);
		}
	}
	give_files (files);
	return Json ().number ("files", files.size ()).number ("seconds", files.empty () ? 0 : 60).str ();
}

/* ---- regions ---- */

std::string
region_select (Tree const& a)
{
	std::vector<RegionView*> views;
	for (auto const& id : words (a, "regionIds")) {
		RegionView* v = PublicEditor::instance ().regionview_from_region (region_of (id).first);
		if (!v) {
			wrong ("This region is not in the Tracks area: " + id);
		}
		views.push_back (v);
	}
	ed ().get_selection ().set (views);
	return Json ().number ("selected", views.size ()).str ();
}

/* ---- Flex ---- */

/* in the order of FlexState::Mode */
std::vector<std::string> const mode_names = { "off", "pitch", "monophonic", "slicing", "rhythmic", "polyphonic", "speed", "tempophone" };

Audio
flex_region (Tree const& a, std::shared_ptr<Route>& track)
{
	auto  found = region_of (word (a, "regionId"));
	Audio r     = std::dynamic_pointer_cast<AudioRegion> (found.first);
	if (!r) {
		wrong ("This is not an audio region");
	}
	track = found.second;
	return r;
}

/** it has to be in Flex Pitch, or in one of Flex Time */
void
need_mode (std::shared_ptr<Route> track, bool pitch)
{
	const FlexTrack t = flex_track (track);
	if (!t.on || t.pitch () != pitch) {
		wrong (pitch ? "Flex Pitch is not on in this track. See flex_set_track" : "Flex Time is not on in this track. See flex_set_track");
	}
}

std::string
flex_json (Audio r, std::shared_ptr<Route> track, bool details)
{
	const FlexState                     f = flex_state (r);
	std::shared_ptr<FlexAnalysis const> k = Flex::analysis (r);
	Json                                j;
	j.raw ("region", region_json (r, track)).text ("mode", mode_names[f.mode]).yes ("enabled", f.enabled).yes ("edited", !f.neutral ()).yes ("analysed", k != 0)
	    .sample ("lowestSource", f.lo).sample ("highestSource", f.hi).sample ("highestHeard", f.end ());
	j.raw ("options", Json ().yes ("fillGaps", f.fill).number ("decayMs", f.decay * 1000).number ("sliceLength", f.slice).yes ("percussive", f.percussive)
	    .number ("loopLength", f.loop).number ("loopOffsetMs", f.offset).yes ("complex", f.complex).number ("grainSizeMs", f.grain).number ("crossfade", f.cross)
	    .number ("formantTrack", f.formant_track * 100).number ("formantShift", f.formant_shift).yes ("keepUnvoicedFormants", f.keep_unvoiced).str ());
	if (!details) {
		return j.number ("markerCount", f.marks.size ()).number ("noteCount", f.notes.empty () && k ? k->notes.size () : f.notes.size ()).str ();
	}
	Json marks ('['), notes ('['), transients ('[');
	for (auto const& m : f.marks) {
		marks.add (Json ().sample ("from", m.from).sample ("to", m.to).str ());
	}
	if (k) {
		for (samplepos_t t : k->transients) {
			if (t > f.lo && t < f.hi) {
				transients.add (std::to_string (t));
			}
		}
	}
	std::vector<FlexState::Note> const all = f.notes.empty () && k ? f.rested (k->notes) : f.notes;
	for (size_t i = 0; i < all.size (); ++i) {
		FlexState::Note const& n = all[i];
		notes.add (Json ().number ("index", i).number ("key", n.key).text ("name", note_name (n.key)).number ("sungPitch", n.pitch).sample ("from", n.from).sample ("until", n.until)
		    .sample ("at", n.at).sample ("end", n.end).number ("fine", n.fine).number ("driftIn", n.in).number ("driftOut", n.out).number ("vibrato", n.vibrato)
		    .number ("gain", n.gain).number ("formant", n.formant).number ("correction", n.correct).str ());
	}
	return j.raw ("markers", marks.str ()).raw ("transients", transients.str ()).raw ("notes", notes.str ()).str ();
}

std::string
flex_get (Tree const& a)
{
	std::shared_ptr<Route> track;
	std::vector<Audio>     regions;
	const bool             one = !word (a, "regionId", false).empty ();
	if (one) {
		regions.push_back (flex_region (a, track));
	} else {
		track   = audio_track (word (a, "trackId"));
		regions = flex_regions (track, true);
	}
	const FlexTrack t = flex_track (track);
	Json            l ('[');
	for (auto const& r : regions) {
		l.add (flex_json (r, track, a.get<bool> ("details", one)));
	}
	return Json ().text ("trackId", track->id ().to_s ()).yes ("on", t.on).yes ("automatic", t.automatic).text ("mode", mode_names[t.mode]).yes ("working", Flex::busy ()).raw ("regions", l.str ()).str ();
}

std::string
flex_set_track_tool (Tree const& a)
{
	std::shared_ptr<Route> r = audio_track (word (a, "trackId"));
	FlexTrack              t = flex_track (r);
	std::vector<std::string> names = mode_names;
	names[0] = "automatic";
	const int mode = one_of (a, "mode", names, -1);
	if (mode == 0) {
		t.automatic = true;
		t.mode      = t.mode == FlexState::Pitch ? FlexState::Polyphonic : t.mode;
	} else if (mode > 0) {
		t.automatic = false;
		t.mode      = (FlexState::Mode) mode;
	}
	t.on = a.get<bool> ("on", true);
	set_flex_track (ed (), r, t);
	if (t.on) {
		show_flex (ed (), true);
	}
	return flex_get (a);
}

std::string
flex_set_options (Tree const& a)
{
	std::shared_ptr<Route> r = audio_track (word (a, "trackId"));
	if (flex_regions (r).empty ()) {
		wrong ("Flex has not been on in this track. See flex_set_track");
	}
	std::vector<std::function<void (FlexState&)> > all;
	auto num = [&] (char const* name, double lo, double hi, std::function<void (FlexState&, double)> f) {
		double v = 0;
		if (number (a, name, lo, hi, v)) {
			all.push_back ([f, v] (FlexState& s) { f (s, v); });
		}
	};
	auto yes = [&] (char const* name, bool FlexState::*what) {
		if (const boost::optional<bool> v = a.get_optional<bool> (name)) {
			const bool on = *v;
			all.push_back ([what, on] (FlexState& s) { s.*what = on; });
		}
	};
	/* the limits are those of the inspector, in logic_panels.cc */
	num ("decayMs", 0, 5000, [] (FlexState& s, double v) { s.decay = v / 1000; });
	num ("sliceLength", 1, 100, [] (FlexState& s, double v) { s.slice = v; });
	num ("loopLength", 1, 100, [] (FlexState& s, double v) { s.loop = v; });
	num ("loopOffsetMs", 0, 100, [] (FlexState& s, double v) { s.offset = v; });
	num ("grainSizeMs", .1, 500, [] (FlexState& s, double v) { s.grain = v; });
	num ("crossfade", 0, 100, [] (FlexState& s, double v) { s.cross = v; });
	num ("formantTrack", 0, 100, [] (FlexState& s, double v) { s.formant_track = v / 100; });
	num ("formantShift", -1200, 1200, [] (FlexState& s, double v) { s.formant_shift = v; });
	yes ("fillGaps", &FlexState::fill);
	yes ("percussive", &FlexState::percussive);
	yes ("complex", &FlexState::complex);
	yes ("keepUnvoicedFormants", &FlexState::keep_unvoiced);
	if (all.empty ()) {
		wrong ("There is no option to change");
	}
	flex_change (ed (), r, _("Flex"), [&all] (FlexState& s) {
		for (auto const& f : all) {
			f (s);
		}
	});
	return flex_get (a);
}

std::string
flex_set_markers (Tree const& a)
{
	std::shared_ptr<Route> track;
	Audio                  r = flex_region (a, track);
	need_mode (track, false);
	FlexState                         f = flex_state (r);
	const boost::optional<Tree const&> l = a.get_child_optional ("markers");
	if (!l) {
		wrong ("Missing markers");
	}
	f.marks.clear ();
	for (auto const& i : *l) {
		double from = 0, to = 0;
		if (!number (i.second, "from", f.lo, f.hi, from)) {
			wrong ("Every marker needs from");
		}
		to = from;
		number (i.second, "to", f.lo, f.end (), to);
		f.marks.push_back ({ (samplepos_t) from, (samplepos_t) to });
	}
	/* as when they are dragged: in order, and nothing is left flat */
	FlexState::Mark before = { f.lo, f.lo };
	for (size_t i = 0; i <= f.marks.size (); ++i) {
		const FlexState::Mark m = i < f.marks.size () ? f.marks[i] : FlexState::Mark { f.hi, f.end () };
		if (m.from - before.from < 64 || m.to - before.to < std::max<samplepos_t> (64, (m.from - before.from) / 20)) {
			wrong (string_compose ("Marker %1 is not in order, or it is too near the one before or the end", i));
		}
		before = m;
	}
	FlexEdit edit (ed ());
	edit.begin ({ r });
	r->set_flex (f);
	edit.finish (_("Move Flex Marker"));
	return Json ().raw ("flex", flex_json (r, track, true)).str ();
}

typedef std::function<void (FlexState&, std::vector<int> const&)> NoteChange;

/** changes some notes of a region, or all that are heard */
std::string
change_notes (Tree const& a, std::string const& name, char const* which_name, NoteChange const& what)
{
	std::shared_ptr<Route> track;
	Audio                  r = flex_region (a, track);
	need_mode (track, true);
	FlexState f = flex_state (r);
	if (f.notes.empty ()) {
		std::shared_ptr<FlexAnalysis const> k = Flex::analysis (r);
		if (!k) {
			wrong ("Its notes are still being looked for. Try again when flex_get says analysed");
		}
		f.notes = f.rested (k->notes);
	}
	std::vector<int> which;
	if (which_name) {
		for (auto const& s : words (a, which_name)) {
			char*      end = 0;
			const long i   = strtol (s.c_str (), &end, 10);
			if (s.empty () || *end || i < 0 || i >= (long) f.notes.size ()) {
				wrong ("There is no note " + s);
			}
			which.push_back (i);
		}
	}
	if (which.empty ()) {
		const samplepos_t from = r->start ().samples (), until = from + r->length_samples ();
		for (size_t i = 0; i < f.notes.size (); ++i) {
			if (f.notes[i].end > from && f.notes[i].at < until) {
				which.push_back (i);
			}
		}
	}
	if (which.empty ()) {
		wrong ("There are no notes");
	}
	what (f, which);
	FlexEdit edit (ed ());
	edit.begin ({ r });
	r->set_flex (f);
	edit.finish (name);
	return Json ().raw ("flex", flex_json (r, track, true)).str ();
}

std::string
flex_set_notes (Tree const& a)
{
	const boost::optional<Tree const&> l = a.get_child_optional ("notes");
	if (!l || l->empty ()) {
		wrong ("Missing notes");
	}
	return change_notes (a, _("Flex Pitch"), 0, [&l] (FlexState& f, std::vector<int> const&) {
		for (auto const& i : *l) {
			Tree const& t = i.second;
			double      v = 0;
			if (!number (t, "index", 0, f.notes.size () - 1., v)) {
				wrong ("Every note needs index");
			}
			FlexState::Note& n = f.notes[(size_t) v];
			/* the limits are those of its handles, in logic_flex_editor.cc */
			if (number (t, "key", 0, 127, v)) {
				n.key = (int) rint (v);
			}
			if (number (t, "correction", 0, 100, v)) {
				n.correct = v;
				n.fine    = n.sung () * (1 - v / 100);
			}
			if (number (t, "fine", -50, 50, v)) {
				n.fine = v;
			}
			if (number (t, "driftIn", -2400, 2400, v)) {
				n.in = v;
			}
			if (number (t, "driftOut", -2400, 2400, v)) {
				n.out = v;
			}
			if (number (t, "vibrato", -400, 600, v)) {
				n.vibrato = v;
			}
			if (number (t, "gain", -30, 30, v)) {
				n.gain = v;
			}
			if (number (t, "formant", -1200, 1200, v)) {
				n.formant = v;
			}
		}
	});
}

std::string
flex_quantize_tool (Tree const& a)
{
	double grid = .25, strength = 100;
	number (a, "grid", 0, 4, grid);
	number (a, "strength", 0, 100, strength);
	std::shared_ptr<Route> track;
	Audio                  r = flex_region (a, track);
	return change_notes (a, _("Time Quantize"), "notes", [&] (FlexState& f, std::vector<int> const& which) { flex_quantize (f, which, r, grid, strength / 100); });
}

std::string
flex_scale_quantize (Tree const& a)
{
	std::vector<std::string> names;
	for (int i = 0; i < n_note_scales; ++i) {
		names.push_back (note_scales[i].name);
	}
	double    root  = -1;
	const int scale = one_of (a, "scale", names, 0);
	number (a, "root", -1, 11, root);
	return change_notes (a, _("Scale Quantize"), "notes", [&] (FlexState& f, std::vector<int> const& which) {
		for (int i : which) {
			f.notes[i].key = flex_nearest (f.notes[i].pitch, (int) root, scale);
		}
	});
}

std::string
flex_reset_tool (Tree const& a)
{
	std::shared_ptr<Route> track;
	std::vector<Audio>     all;
	if (!word (a, "regionId", false).empty ()) {
		all.push_back (flex_region (a, track));
	} else {
		all = flex_regions (audio_track (word (a, "trackId")));
	}
	flex_reset (ed (), all, a.get<bool> ("everything", false));
	return flex_get (a);
}

/* ---- import ---- */

std::string
import_files (Tree const& a)
{
	Session&                       s     = project ();
	const std::vector<std::string> paths = words (a, "paths");
	if (paths.empty ()) {
		wrong ("Missing paths");
	}
	if (!s.writable () || s.actively_recording ()) {
		wrong ("The project cannot be changed now");
	}
	std::vector<std::string> files[2];
	for (auto const& p : paths) {
		if (!Glib::path_is_absolute (p) || !Glib::file_test (p, Glib::FILE_TEST_IS_REGULAR)) {
			wrong ("There is no file " + p);
		}
		files[SMFSource::safe_midi_file_extension (p) ? 1 : 0].push_back (p);
	}
	std::shared_ptr<Track> to;
	const std::string      id = word (a, "trackId", false);
	if (!id.empty ()) {
		to = std::dynamic_pointer_cast<Track> (route_of (id));
		if (!to || !files[to->data_type () == DataType::MIDI ? 0 : 1].empty ()) {
			wrong ("These files are of another kind than the track");
		}
	}
	timepos_t start (s.transport_sample ());
	place (a, "", start);

	std::set<PBD::ID> tracks, regions;
	for (auto const& r : held (s.get_tracks ())) {
		tracks.insert (r->id ());
	}
	for (auto const& r : all_regions (s)) {
		regions.insert (r.first->id ());
	}

	While w (moving_files);
	for (int midi = 0; midi < 2; ++midi) {
		if (files[midi].empty ()) {
			continue;
		}
		timepos_t     at = start;
		PluginInfoPtr instrument;
		if (midi && !to) {
			InstrumentSelector is (InstrumentSelector::ForTrackDefault);
			instrument = is.selected_instrument ();
		}
		/* one after another in the track that was said, or each on a new one */
		PublicEditor::instance ().do_import (files[midi], to ? Editing::ImportSerializeFiles : Editing::ImportDistinctFiles, to ? Editing::ImportToTrack : Editing::ImportAsTrack,
		                                      SrcBest, SMFFileAndTrackName, SMFTempoIgnore, at, instrument, to);
	}

	Json new_tracks ('['), new_regions ('[');
	bool any = false;
	for (auto const& r : held (s.get_tracks ())) {
		if (!tracks.count (r->id ())) {
			new_tracks.add (Json ().text ("id", r->id ().to_s ()).text ("name", r->name ()).str ());
		}
	}
	for (auto const& r : all_regions (s)) {
		if (!regions.count (r.first->id ())) {
			new_regions.add (region_json (r.first, r.second));
			any = true;
		}
	}
	if (!any) {
		wrong ("Nothing was imported");
	}
	return Json ().raw ("tracks", new_tracks.str ()).raw ("regions", new_regions.str ()).str ();
}

std::string
import_project (Tree const& a)
{
	Session&          s    = project ();
	const std::string path = word (a, "path");
	const int         kind = one_of (a, "kind", { "musicxml", "finalcut", "aaf", "logic" }, -1);
	if (kind < 0) {
		wrong ("Missing kind");
	}
	if (!Glib::path_is_absolute (path) || !Glib::file_test (path, Glib::FILE_TEST_EXISTS)) {
		wrong ("There is no file " + path);
	}
	if (kind == 2 && !Glib::str_has_suffix (Glib::ustring (path).lowercase ().raw (), ".aaf")) {
		wrong ("This is not an .aaf file");
	}
	const size_t before = s.get_tracks ()->size ();
	While        w (moving_files);
	give_files ({ path });
	if (kind == 2) {
		/* this project is closed later: nothing of it can be used from here on */
		import_aaf (ed ());
		return Json ().yes ("opening", true).str ();
	}
	if (kind == 3) {
		const bool opens = before > 0;
		import_logic_project (ed ());
		if (opens) {
			/* it is opened by itself, and this one is closed */
			given.clear ();
			return Json ().yes ("opening", true).str ();
		}
	} else {
		kind ? import_final_cut (ed ()) : import_musicxml (ed ());
	}
	given.clear ();
	const size_t now = s.get_tracks ()->size ();
	if (now <= before) {
		wrong ("Nothing was imported");
	}
	return Json ().number ("newTracks", now - before).str ();
}

/* ---- export ---- */

ExportOrder
export_order (Tree const& a)
{
	ExportOrder o;
	o.path      = word (a, "path");
	o.format    = one_of (a, "format", { "wave", "aiff", "mp3", "flac" }, 0);
	o.depth     = one_of (a, "bitDepth", { "24", "16", "32float" }, 0);
	o.rate      = one_of (a, "sampleRate", { "44100", "48000", "88200", "96000", "192000" }, -1);
	o.normalize = one_of (a, "normalize", { "overload", "on", "off" }, 0);
	o.dither    = one_of (a, "dither", { "none", "triangular", "noise shaping" }, 0);
	o.realtime  = a.get<bool> ("realtime", false);
	o.bypass    = a.get<bool> ("bypassEffects", false);
	o.replace   = a.get<bool> ("replace", false);
	timepos_t at;
	if (place (a, "start", at)) {
		o.start = at.samples ();
	}
	if (place (a, "end", at)) {
		o.end = at.samples ();
	}
	return o;
}

std::string
exported (ExportOrder const& o, std::string const& why)
{
	if (!why.empty ()) {
		wrong (why);
	}
	return Json ().raw ("files", list_of (o.made)).sample ("startSample", o.start).sample ("endSample", o.end).str ();
}

std::string
export_project (Tree const& a)
{
	Session&    s = project ();
	ExportOrder o = export_order (a);
	While       w (moving_files);
	const std::string why = remote_bounce (s, o);
	return exported (o, why);
}

std::string
movie_tool (Tree const& a)
{
	Session&          s    = project ();
	const std::string open = a.get<std::string> ("open", ""), to = a.get<std::string> ("export", "");
	if (!open.empty () && !ARDOUR_UI::instance ()->video_timeline->open (open)) {
		wrong ("The movie can not be opened");
	}
	if (!to.empty ()) {
		While             w (moving_files);
		const std::string why = movie_from_project (s, to);
		if (!why.empty ()) {
			wrong (why);
		}
	}
	return Json ().text ("open", open).text ("made", to).str ();
}

std::string
export_logic (Tree const& a)
{
	const std::string path = word (a, "path");
	if (!Glib::path_is_absolute (path) || !Glib::str_has_suffix (path, ".logicx")) {
		wrong ("The path must be absolute, and end with .logicx");
	}
	project ();
	While       w (moving_files);
	std::string said;
	if (!write_logic_project (ed (), path, said)) {
		wrong (said.empty () ? "It can not be written now" : said);
	}
	return Json ().text ("path", path).text ("notWritten", said).str ();
}

std::string
export_tracks_tool (Tree const& a)
{
	Session&    s = project ();
	ExportOrder o = export_order (a);
	for (auto const& id : words (a, "trackIds")) {
		o.tracks.push_back (route_of (id));
	}
	While             w (moving_files);
	const std::string why = remote_export_tracks (s, o);
	return exported (o, why);
}

std::string
export_region_tool (Tree const& a)
{
	Session&          s = project ();
	ExportOrder       o = export_order (a);
	const auto        r = region_of (word (a, "regionId"));
	While             w (moving_files);
	const std::string why = remote_export_region (s, o, r.second, r.first);
	return exported (o, why);
}

/* ---- */

struct Tool {
	std::string (*run) (Tree const&);
	bool always; ///< also while files are being read or written
};

std::map<std::string, Tool> const tools = {
	{ "action_list", { action_list, true } },
	{ "action_run", { action_run, false } },
	{ "menu_list", { menu_list, false } },
	{ "menu_run", { menu_run, false } },
	{ "dialog_get", { dialog_get, true } },
	{ "dialog_set", { dialog_set, true } },
	{ "dialog_press", { dialog_press, true } },
	{ "files_next", { files_next, false } },
	{ "region_select", { region_select, false } },
	{ "flex_get", { flex_get, true } },
	{ "flex_set_track", { flex_set_track_tool, false } },
	{ "flex_set_options", { flex_set_options, false } },
	{ "flex_set_markers", { flex_set_markers, false } },
	{ "flex_set_notes", { flex_set_notes, false } },
	{ "flex_quantize", { flex_quantize_tool, false } },
	{ "flex_scale_quantize", { flex_scale_quantize, false } },
	{ "flex_reset", { flex_reset_tool, false } },
	{ "import_files", { import_files, false } },
	{ "import_project", { import_project, false } },
	{ "export_project", { export_project, false } },
	{ "movie", { movie_tool, false } },
	{ "export_logic", { export_logic, false } },
	{ "export_tracks", { export_tracks_tool, false } },
	{ "export_region", { export_region_tool, false } },
};

/** in the thread of the interface */
gboolean
work (gpointer p)
{
	if (Sheet::fading ()) {
		g_timeout_add (20, work, p);
		return G_SOURCE_REMOVE;
	}
	const Job job = *static_cast<Job*> (p);
	delete static_cast<Job*> (p);

	const auto t = tools.find (job->tool);
	if (t == tools.end ()) {
		job->answer ("Unknown tool name", true);
		return G_SOURCE_REMOVE;
	}
	if (moving_files && !t->second.always) {
		job->answer ("Files are being imported or exported. Try again when that job has finished", true);
		return G_SOURCE_REMOVE;
	}
	doing.push_back (job);
	try {
		Tree               a;
		std::istringstream s (job->arguments);
		boost::property_tree::read_json (s, a);
		job->answer (t->second.run (a));
	} catch (std::exception const& e) {
		job->answer (e.what (), true);
	} catch (Glib::Exception const& e) {
		job->answer (e.what (), true);
	}
	doing.pop_back ();
	return G_SOURCE_REMOVE;
}

} // namespace

void
remote_start ()
{
	Remote::set_handler ([] (Job job) {
		/* this can be called from any thread, and it also runs while a dialog is open */
		g_idle_add_full (G_PRIORITY_DEFAULT, work, new Job (job), 0);
	});
}

void
remote_waits (std::string const& what)
{
	if (!doing.empty ()) {
		doing.back ()->answer (Json ().text ("waitingFor", what).str ());
	}
}

bool
remote_files (std::vector<std::string>& files)
{
	if (given.empty () || g_get_monotonic_time () > given_until) {
		given.clear ();
		return false;
	}
	files.swap (given);
	given.clear ();
	return true;
}

} // namespace Logic
