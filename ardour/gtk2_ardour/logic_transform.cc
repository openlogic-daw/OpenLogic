/*
 * OpenLogic - MIDI Transform and the commands of Logic for regions with notes,
 * tracks, locators, markers and automation at region borders
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <functional>
#include <map>
#include <set>
#include <tuple>
#include <vector>

#include "pbd/memento_command.h"
#include "pbd/stateful_diff_command.h"

#include "temporal/tempo.h"

#include "ardour/automation_control.h"
#include "ardour/automation_list.h"
#include "ardour/gain_control.h"
#include "ardour/location.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/mute_control.h"
#include "ardour/parameter_descriptor.h"
#include "ardour/region.h"
#include "ardour/route.h"
#include "ardour/selection.h"
#include "ardour/session.h"
#include "ardour/solo_control.h"
#include "ardour/track.h"

#include "editor.h"
#include "logic_capture.h"
#include "logic_dialogs.h"
#include "logic_menus.h"
#include "logic_strip.h"
#include "logic_transform.h"
#include "midi_time_axis.h"
#include "region_view.h"
#include "route_time_axis.h"
#include "selection.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace Temporal;

typedef std::shared_ptr<MidiRegion>          MidiPtr;
typedef std::shared_ptr<Evoral::Note<Beats>> NoteRef;
typedef MidiModel::NoteDiffCommand           Diff;

namespace Logic {

static Location const*
cycle_of (Editor& e)
{
	return e.session () ? e.session ()->locations ()->auto_loop_location () : 0;
}

/* ---- notes ---- */

namespace Transform {

/** the notes that a region plays, from the first to the last */
static std::vector<NoteRef>
notes_of (MidiPtr r)
{
	std::vector<NoteRef> v;
	const Beats       a = r->start ().beats (), b = a + r->length ().beats ();
	MidiModel::ReadLock lock (r->model ()->read_lock ());
	for (auto const& n : r->model ()->notes ()) {
		if (n->time () >= a && n->time () < b) {
			v.push_back (n);
		}
	}
	return v;
}

static std::vector<MidiPtr>
regions (Editor& e)
{
	std::vector<MidiPtr> v;
	for (auto const& r : e.get_selection ().regions) {
		MidiPtr m = std::dynamic_pointer_cast<MidiRegion> (r->region ());
		if (m && m->model ()) {
			v.push_back (m);
		}
	}
	return v;
}

/** One command for all the selected regions. Regions that are copies of each
 * other have the same notes: these change once */
static void
run (Editor& e, char const* name, std::function<void (Diff&, MidiPtr, std::vector<NoteRef> const&)> f)
{
	const std::vector<MidiPtr> l = regions (e);
	if (!e.session () || l.empty ()) {
		return;
	}
	std::set<NoteRef> seen;
	e.begin_reversible_command (name);
	for (auto const& r : l) {
		std::vector<NoteRef> v;
		for (auto const& n : notes_of (r)) {
			if (seen.insert (n).second) {
				v.push_back (n);
			}
		}
		if (v.empty ()) {
			continue;
		}
		Diff* c = r->model ()->new_note_diff_command (name);
		f (*c, r, v);
		r->model ()->apply_diff_command_as_subcommand (*e.session (), c);
	}
	e.commit_reversible_command ();
}

static uint8_t
within (double v, int low)
{
	return (uint8_t) std::min (127., std::max ((double) low, rint (v)));
}

static void
velocity (Diff& c, NoteRef const& n, double v)
{
	c.change (n, Diff::Velocity, within (v, 1));
}

static void
pitch (Diff& c, NoteRef const& n, double v)
{
	c.change (n, Diff::NoteNumber, within (v, 0));
}

static void
length (Diff& c, NoteRef const& n, double ticks)
{
	c.change (n, Diff::Length, Beats::ticks (std::max<int64_t> (1, llrint (ticks))));
}

/** @param ticks from the start of the region */
static void
place (Diff& c, MidiPtr r, NoteRef const& n, double ticks)
{
	c.change (n, Diff::StartTime, r->start ().beats () + Beats::ticks (std::max<int64_t> (0, llrint (ticks))));
}

static double
place_of (MidiPtr r, NoteRef const& n)
{
	return n->time ().to_ticks () - r->start ().beats ().to_ticks ();
}

/** -1 to 1 */
static double
any ()
{
	return rand () / (double) RAND_MAX * 2 - 1;
}

/** a preset that changes each note on its own */
static void
each (Gtk::Menu& m, Editor& e, char const* name, std::function<void (Diff&, MidiPtr, NoteRef const&)> f)
{
	item (m, name, [&e, name, f] () {
		run (e, name, [f] (Diff& c, MidiPtr r, std::vector<NoteRef> const& v) {
			for (auto const& n : v) {
				f (c, r, n);
			}
		});
	});
}

/** the same, with a number that is asked for */
static void
each_with (Gtk::Menu& m, Editor& e, char const* name, char const* what, int now, std::function<void (Diff&, NoteRef const&, double)> f)
{
	item (m, string_compose ("%1\u2026", name), [&e, name, what, now, f] () {
		Gtk::Window* w = e.current_toplevel ();
		if (!w) {
			return;
		}
		ask (*w, what, string_compose ("%1", now), [&e, name, f] (std::string const& s) {
			char*        end = 0;
			const double x   = strtod (s.c_str (), &end);
			if (end == s.c_str () || !std::isfinite (x)) {
				return;
			}
			run (e, name, [f, x] (Diff& c, MidiPtr, std::vector<NoteRef> const& v) {
				for (auto const& n : v) {
					f (c, n, x);
				}
			});
		});
	});
}

void
presets (Gtk::Menu& m, Editor& e)
{
	static const double sixteenth = ticks_per_beat / 4.;

	each_with (m, e, _("Fixed Velocity"), _("Velocity"), 80, [] (Diff& c, NoteRef const& n, double x) { velocity (c, n, x); });
	each (m, e, _("Random Pitch"), [] (Diff& c, MidiPtr, NoteRef const& n) { pitch (c, n, n->note () + any () * 12); });
	each (m, e, _("Random Velocity"), [] (Diff& c, MidiPtr, NoteRef const& n) { velocity (c, n, 64 + any () * 63); });
	each (m, e, _("Random Pitch, Velocity, Length"), [] (Diff& c, MidiPtr, NoteRef const& n) {
		pitch (c, n, n->note () + any () * 12);
		velocity (c, n, 64 + any () * 63);
		length (c, n, n->length ().to_ticks () * pow (2, any ()));
	});
	item (m, _("Crescendo"), [&e] () {
		run (e, _("Crescendo"), [] (Diff& c, MidiPtr r, std::vector<NoteRef> const& v) {
			/* from the velocity of the first note to the loudest, by position */
			const double a = place_of (r, v.front ()), b = place_of (r, v.back ()), from = v.front ()->velocity ();
			for (auto const& n : v) {
				velocity (c, n, b > a ? from + (127 - from) * (place_of (r, n) - a) / (b - a) : from);
			}
		});
	});
	separator (m);
	each (m, e, _("Double Speed"), [] (Diff& c, MidiPtr r, NoteRef const& n) {
		place (c, r, n, place_of (r, n) / 2);
		length (c, n, n->length ().to_ticks () / 2.);
	});
	each (m, e, _("Half Speed"), [] (Diff& c, MidiPtr r, NoteRef const& n) {
		place (c, r, n, place_of (r, n) * 2);
		length (c, n, n->length ().to_ticks () * 2.);
	});
	each (m, e, _("Humanize"), [] (Diff& c, MidiPtr r, NoteRef const& n) {
		place (c, r, n, place_of (r, n) + any () * ticks_per_beat * .03);
		velocity (c, n, n->velocity () + any () * 12);
		length (c, n, n->length ().to_ticks () + any () * ticks_per_beat * .03);
	});
	separator (m);
	each (m, e, _("Reverse Position"), [] (Diff& c, MidiPtr r, NoteRef const& n) {
		place (c, r, n, r->length ().beats ().to_ticks () - place_of (r, n) - n->length ().to_ticks ());
	});
	/* around C3 */
	each (m, e, _("Reverse Pitch"), [] (Diff& c, MidiPtr, NoteRef const& n) { pitch (c, n, 120 - n->note ()); });
	each_with (m, e, _("Transposition"), _("Semitones"), 12, [] (Diff& c, NoteRef const& n, double x) { pitch (c, n, n->note () + x); });
	separator (m);
	each (m, e, _("Exponential Velocity"), [] (Diff& c, MidiPtr, NoteRef const& n) { velocity (c, n, 127 * pow (n->velocity () / 127., 2)); });
	each_with (m, e, _("Velocity Limiter"), _("Maximum Velocity"), 100, [] (Diff& c, NoteRef const& n, double x) { velocity (c, n, std::min<double> (n->velocity (), x)); });
	separator (m);
	each_with (m, e, _("Fixed Note Length"), _("Length (1/16 notes)"), 1, [] (Diff& c, NoteRef const& n, double x) {
		if (x > 0) {
			length (c, n, x * sixteenth);
		}
	});
	each_with (m, e, _("Maximum Note Length"), _("Length (1/16 notes)"), 4, [] (Diff& c, NoteRef const& n, double x) {
		if (x > 0) {
			length (c, n, std::min<double> (n->length ().to_ticks (), x * sixteenth));
		}
	});
	each_with (m, e, _("Minimum Note Length"), _("Length (1/16 notes)"), 1, [] (Diff& c, NoteRef const& n, double x) {
		if (x > 0) {
			length (c, n, std::max<double> (n->length ().to_ticks (), x * sixteenth));
		}
	});
	each_with (m, e, _("Quantize Note Length"), _("Length (1/16 notes)"), 1, [] (Diff& c, NoteRef const& n, double x) {
		if (x > 0) {
			const double g = x * sixteenth;
			length (c, n, std::max (1., rint (n->length ().to_ticks () / g)) * g);
		}
	});
}

void
delete_events (Gtk::Menu& m, Editor& e)
{
	item (m, _("Duplicates"), [&e] () {
		run (e, _("delete duplicate notes"), [] (Diff& c, MidiPtr, std::vector<NoteRef> const& v) {
			std::set<std::tuple<int64_t, int, int>> seen;
			for (auto const& n : v) {
				if (!seen.insert (std::make_tuple ((int64_t) n->time ().to_ticks (), (int) n->note (), (int) n->channel ())).second) {
					c.remove (n);
				}
			}
		});
	});
	auto locators = [&] (char const* label, bool inside) {
		item (m, label, [&e, inside] () {
			Location const* const cycle = cycle_of (e);
			if (!cycle) {
				notice (_("Set a cycle area first"));
				return;
			}
			const double a = cycle->start ().beats ().to_ticks (), b = cycle->end ().beats ().to_ticks ();
			run (e, _("delete notes"), [a, b, inside] (Diff& c, MidiPtr r, std::vector<NoteRef> const& v) {
				const double at = r->position ().beats ().to_ticks ();
				for (auto const& n : v) {
					const double t = at + place_of (r, n);
					if ((t >= a && t < b) == inside) {
						c.remove (n);
					}
				}
			});
		}, cycle_of (e) != 0);
	};
	locators (_("Inside Locators"), true);
	locators (_("Outside Locators"), false);
}

} // namespace Transform

/* ---- tracks, locators, markers ---- */

namespace Commands {

static std::vector<std::shared_ptr<Route>>
visible_tracks (Editor& e)
{
	std::vector<std::shared_ptr<Route>> l;
	for (auto const& t : e.get_track_views ()) {
		RouteTimeAxisView* v = dynamic_cast<RouteTimeAxisView*> (t);
		if (v && !v->hidden () && !v->route ()->is_singleton ()) {
			l.push_back (v->route ());
		}
	}
	return l;
}

static void
select (Editor& e, std::function<bool (std::shared_ptr<Route>)> f)
{
	Session* s = e.session ();
	if (!s) {
		return;
	}
	/* first the list: the selection changes what is asked for */
	std::vector<std::shared_ptr<Route>> l;
	for (auto const& r : visible_tracks (e)) {
		if (f (r)) {
			l.push_back (r);
		}
	}
	s->selection ().clear_stripables ();
	for (auto const& r : l) {
		s->selection ().select_stripable_and_maybe_group (r, SelectionAdd, false, true);
	}
}

void
select_tracks (Gtk::Menu& m, Editor& e)
{
	auto flag = [] (std::shared_ptr<Route> r, PresentationInfo::Flag f) { return (r->presentation_info ().flags () & f) != 0; };
	item (m, _("All"), [&e] () { select (e, [] (std::shared_ptr<Route>) { return true; }); });
	separator (m);
	item (m, _("Muted"), [&e] () { select (e, [] (std::shared_ptr<Route> r) { return r->mute_control ()->muted_by_self (); }); });
	item (m, _("Soloed"), [&e] () { select (e, [] (std::shared_ptr<Route> r) { return r->solo_control ()->self_soloed (); }); });
	item (m, _("Equal Colored"), [&e] () {
		std::set<uint32_t> colors;
		for (auto const& r : visible_tracks (e)) {
			if (r->is_selected ()) {
				colors.insert (r->presentation_info ().color ());
			}
		}
		select (e, [colors] (std::shared_ptr<Route> r) { return colors.count (r->presentation_info ().color ()) > 0; });
	});
	separator (m);
	item (m, _("Audio"), [&e, flag] () { select (e, [flag] (std::shared_ptr<Route> r) { return flag (r, PresentationInfo::AudioTrack); }); });
	item (m, _("Instrument"), [&e, flag] () { select (e, [flag] (std::shared_ptr<Route> r) { return flag (r, PresentationInfo::MidiTrack); }); });
	item (m, _("Aux"), [&e] () { select (e, [] (std::shared_ptr<Route> r) { return !is_strip_track (r); }); });
}

void
move_locators (Editor& e, int by)
{
	Location const* const cycle = cycle_of (e);
	if (!cycle) {
		notice (_("Set a cycle area first"));
		return;
	}
	const Beats a = cycle->start ().beats (), b = cycle->end ().beats (), len = b - a;
	if (by < 0 && a < len) {
		return; /* it would start before the project */
	}
	static_cast<PublicEditor&> (e).set_loop_range (timepos_t (by < 0 ? a - len : b), timepos_t (by < 0 ? a : b + len), _("move locators"));
}

void
name_tracks_by_region (Editor& e)
{
	std::set<std::shared_ptr<Route>> done;
	for (auto const& v : e.get_selection ().regions) {
		RouteTimeAxisView* t = dynamic_cast<RouteTimeAxisView*> (&v->get_time_axis_view ());
		/* the first region of each track */
		if (t && done.insert (t->route ()).second) {
			t->route ()->set_name (v->region ()->name ());
		}
	}
}

void
markers_from_regions (Editor& e)
{
	Session* s = e.session ();
	if (!s || e.get_selection ().regions.empty ()) {
		return;
	}
	XMLNode& before = s->locations ()->get_state ();
	for (auto const& v : e.get_selection ().regions) {
		std::shared_ptr<Region> r = v->region ();
		s->locations ()->add (new Location (*s, r->position (), r->position (), r->name (), Location::IsMark));
	}
	e.begin_reversible_command (_("create markers for regions"));
	e.add_command (new MementoCommand<Locations> (*s->locations (), &before, &s->locations ()->get_state ()));
	e.commit_reversible_command ();
}

void
go_to_selection (Editor& e, bool end)
{
	timepos_t a, b;
	if (e.session () && e.get_selection_extents (a, b)) {
		e.session ()->request_locate ((end ? b : a).samples ());
	}
}

void
points_at_borders (Editor& e, int points)
{
	Session* s = e.session ();
	if (!s) {
		return;
	}
	/* where the points go in each track */
	std::map<std::shared_ptr<Route>, std::set<samplepos_t>> places;
	const samplecnt_t                                       gap = s->sample_rate () / 100;
	for (auto const& v : e.get_selection ().regions) {
		RouteTimeAxisView* t = dynamic_cast<RouteTimeAxisView*> (&v->get_time_axis_view ());
		if (!t) {
			continue;
		}
		const samplepos_t      a = v->region ()->position_sample (), b = a + v->region ()->length_samples ();
		std::set<samplepos_t>& p = places[t->route ()];
		p.insert (a);
		p.insert (b);
		if (points > 1) {
			p.insert (std::max<samplepos_t> (0, a - gap));
			p.insert (b + gap);
		}
	}
	if (places.empty ()) {
		return;
	}
	e.begin_reversible_command (_("create automation points"));
	for (auto const& t : places) {
		for (std::shared_ptr<AutomationControl> c : { std::shared_ptr<AutomationControl> (t.first->gain_control ()), t.first->pan_azimuth_control () }) {
			if (!c || !c->alist ()) {
				continue;
			}
			std::shared_ptr<AutomationList> l = c->alist ();
			/* the curve stays as it is: first all its values, then the points */
			std::vector<std::pair<timepos_t, double>> v;
			for (samplepos_t at : t.second) {
				timepos_t p (at);
				p.set_time_domain (l->time_domain ());
				v.push_back (std::make_pair (p, l->empty () ? c->get_value () : l->eval (p)));
			}
			XMLNode& before = l->get_state ();
			for (auto const& p : v) {
				l->editor_add (p.first, p.second, false);
			}
			e.add_command (new MementoCommand<AutomationList> (*l, &before, &l->get_state ()));
			if (c->automation_state () == ARDOUR::Off) {
				c->set_automation_state (Play);
			}
		}
	}
	e.commit_reversible_command ();
	s->set_dirty ();
}

} // namespace Commands
} // namespace Logic

/* ---- to new tracks ---- */

/** Each pitch, or each MIDI channel, of the selected regions in a track of its own. They stay, muted */
void
Editor::logic_separate_notes (bool by_pitch)
{
	if (!_session || _session->actively_recording ()) {
		return;
	}
	std::map<int, Logic::Capture::Pass> parts;
	const std::vector<MidiPtr>          l = Logic::Transform::regions (*this);
	for (auto const& r : l) {
		const Beats offset = r->position ().beats () - r->start ().beats ();
		for (auto const& n : Logic::Transform::notes_of (r)) {
			const Beats at = n->time () + offset;
			parts[by_pitch ? n->note () : n->channel ()].notes.push_back ({ timepos_t (at).samples (), timepos_t (at + n->length ()).samples (), n->channel (), n->note (), n->velocity () });
		}
	}
	if (parts.size () < 2) {
		Logic::notice (by_pitch ? _("All the notes have the same pitch") : _("All the notes have the same MIDI channel"));
		return;
	}
	if (parts.size () > 32) {
		Logic::notice (_("There are too many different pitches: 32 at most"));
		return;
	}
	const std::string name = l.front ()->name ();
	size_t            k    = 0;
	for (auto const& p : parts) {
		const bool        last = ++k == parts.size ();
		MidiTimeAxisView* v    = logic_track_from (*l.front (), p.second, 0, _("separate MIDI events"), [this, last, &l] () {
			if (!last) {
				return;
			}
			for (auto const& r : l) {
				r->clear_changes ();
				r->set_muted (true);
				add_command (new PBD::StatefulDiffCommand (r));
			}
		});
		if (v) {
			v->route ()->set_name (by_pitch ? string_compose ("%1 %2", name, ParameterDescriptor::midi_note_name (p.first)) : string_compose (_("%1 channel %2"), name, p.first + 1));
		}
	}
}
