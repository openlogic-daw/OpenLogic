/*
 * OpenLogic - commands of Logic that work on regions, on the cycle area and
 * on the Marquee selection
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <set>

#include "pbd/memento_command.h"
#include "pbd/stateful_diff_command.h"

#include "temporal/tempo.h"

#include "ardour/session_playlists.h"
#include "ardour/automation_control.h"
#include "ardour/automation_list.h"
#include "ardour/location.h"
#include "ardour/playlist.h"
#include "ardour/region.h"
#include "ardour/session.h"
#include "ardour/track.h"

#include "automation_time_axis.h"
#include "editor.h"
#include "keyboard.h"
#include "logic_dialogs.h"
#include "logic_region.h"
#include "logic_notes.h"
#include "logic_panels.h"
#include "region_view.h"
#include "route_time_axis.h"
#include "selection.h"
#include "streamview.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace Editing;
using namespace Temporal;

typedef std::shared_ptr<Region> RegionPtr;

void
Editor::logic_select (std::function<bool (RegionPtr)> const& which, std::string const& name)
{
	RegionSelection rs;
	for (auto const& t : track_views) {
		RouteTimeAxisView* v = dynamic_cast<RouteTimeAxisView*> (t);
		if (v && !v->hidden () && v->view ()) {
			v->view ()->foreach_regionview ([&] (RegionView* r) {
				if (which (r->region ())) {
					rs.add (r);
				}
			});
		}
	}
	begin_reversible_selection_op (name);
	selection->set (rs);
	commit_reversible_selection_op ();
}

/* ---- the section between the locators, in all the tracks ---- */

void
Editor::logic_section (SectionOperation op)
{
	Location const* const cycle = transport_loop_location ();
	if (!_session || _session->actively_recording ()) {
		return;
	}
	if (!cycle) {
		Logic::notice (_("Set a cycle area first"));
		return;
	}
	const timepos_t a = cycle->start (), b = cycle->end ();
	_session->cut_copy_section (a, b, op == CopyPasteSection ? b : a, op);

	/* the copies, or everything that has moved */
	const timepos_t from = op == DeleteSection ? a : b, to = b + a.distance (b);
	logic_select ([&] (RegionPtr r) { return r->position () >= from && (op != CopyPasteSection || r->position () < to); }, _("select section"));
}

void
Editor::logic_copy_section ()
{
	Location const* const cycle = transport_loop_location ();
	if (!_session || !cycle) {
		Logic::notice (_("Set a cycle area first"));
		return;
	}
	static bool told = false;
	if (!told) {
		/* it has regions of the project */
		told = true;
		Logic::project_closing ().connect (sigc::track_obj ([this] () { _logic_section.clear (); }, *this));
	}
	_logic_section.clear ();
	_logic_section_length = cycle->start ().distance (cycle->end ());
	std::vector<std::shared_ptr<Playlist>> all;
	_session->playlists ()->get (all);
	for (auto const& p : all) {
		std::list<TimelineRange> range;
		range.push_back (TimelineRange (cycle->start (), cycle->end (), 0));
		_logic_section[p] = p->copy (range);
	}
}

void
Editor::logic_insert_section ()
{
	if (!_session || _logic_section.empty () || _session->actively_recording ()) {
		return;
	}
	const timepos_t at (TempoMap::use ()->quarters_at_sample (_session->transport_sample ())), to = at + _logic_section_length;
	_session->cut_copy_section (at, to, at, InsertSection, &_logic_section);
	logic_select ([&] (RegionPtr r) { return r->position () >= at && r->position () < to; }, _("select section"));
}

/* ---- the cycle area ---- */

static char const* const skip_name = "Skip Cycle";

Location*
Editor::logic_skip () const
{
	if (_session) {
		for (auto const& l : _session->locations ()->list ()) {
			if (l->is_skip () && l->name () == skip_name) {
				return l;
			}
		}
	}
	return 0;
}

void
Editor::logic_toggle_skip ()
{
	if (Location* l = logic_skip ()) {
		_session->locations ()->remove (l);
		return;
	}
	Location const* const cycle = transport_loop_location ();
	if (!_session || !cycle) {
		Logic::notice (_("Set a cycle area first"));
		return;
	}
	_session->request_play_loop (false, false);
	_session->locations ()->add (new Location (*_session, cycle->start (), cycle->end (), skip_name, Location::Flags (Location::IsRangeMarker | Location::IsSkip | Location::IsSkipping | Location::IsHidden)), false);
}

/** it goes where the cycle area goes, and Cycle turns it off */
void
Editor::logic_follow_cycle ()
{
	Location* l = logic_skip ();
	if (!l) {
		return;
	}
	Location const* const cycle = transport_loop_location ();
	if (!cycle || _session->get_play_loop ()) {
		_session->locations ()->remove (l);
	} else if (l->start () != cycle->start () || l->end () != cycle->end ()) {
		l->set (cycle->start (), cycle->end ());
	}
}

/** the first region of each track in the cycle area, in the first scene without anything */
void
Editor::logic_cycle_to_scene ()
{
	Location const* const cycle = transport_loop_location ();
	if (!_session || !cycle) {
		return;
	}
	std::vector<std::pair<std::shared_ptr<TriggerBox>, RegionPtr>> v;
	std::vector<std::shared_ptr<TriggerBox>>                        boxes;
	for (auto const& t : track_views) {
		RouteTimeAxisView*     w = dynamic_cast<RouteTimeAxisView*> (t);
		std::shared_ptr<Track> k = w ? w->track () : std::shared_ptr<Track> ();
		if (!k || !k->triggerbox () || !k->playlist ()) {
			continue;
		}
		boxes.push_back (k->triggerbox ());
		RegionPtr first;
		const std::shared_ptr<RegionList> l = k->playlist ()->region_list ();
		for (auto const& r : *l) {
			if (r->position () >= cycle->start () && r->position () < cycle->end () && (!first || r->position () < first->position ())) {
				first = r;
			}
		}
		if (first) {
			v.push_back ({ k->triggerbox (), first });
		}
	}
	for (int n = 0; n < 16 && !v.empty (); ++n) {
		if (std::any_of (boxes.begin (), boxes.end (), [n] (std::shared_ptr<TriggerBox> const& b) { TriggerPtr t = b->trigger (n); return t && t->the_region (); })) {
			continue;
		}
		for (auto const& i : v) {
			i.first->set_from_selection (n, i.second);
		}
		Logic::notice (string_compose (_("Copied to scene %1"), n + 1));
		return;
	}
	Logic::notice (v.empty () ? _("There are no regions in the cycle area") : _("There is no empty scene"));
}

/* ---- regions ---- */

void
Editor::logic_invert ()
{
	const RegionList         l = selection->regions.regionlist ();
	const std::set<RegionPtr> now (l.begin (), l.end ());
	logic_select ([&] (RegionPtr r) { return !now.count (r); }, _("invert selection"));
}

int64_t
Logic::place_in_bar (timepos_t const& t)
{
	const BBT_Time b = TempoMap::use ()->bbt_at (t);
	return (int64_t) b.beats * ticks_per_beat + b.ticks;
}

void
Editor::logic_select_same_position ()
{
	std::set<int64_t> places;
	for (auto const& v : selection->regions) {
		places.insert (Logic::place_in_bar (v->region ()->position ()));
	}
	if (!places.empty ()) {
		logic_select ([&] (RegionPtr r) { return places.count (Logic::place_in_bar (r->position ())) > 0; }, _("select equal subpositions"));
	}
}

/** One region per track, or @p across: a single one in the first track */
void
Editor::logic_join (bool across)
{
	std::vector<std::pair<std::shared_ptr<Track>, RegionList>> rows;
	RegionList                                                 all;
	bool                                                       midi = true;
	for (auto const& t : track_views) {
		RouteTimeAxisView* v = dynamic_cast<RouteTimeAxisView*> (t);
		RegionList         l;
		for (auto const& r : selection->regions) {
			if (v && v->track () && &r->get_time_axis_view () == v) {
				l.push_back (r->region ());
				midi = midi && r->region ()->data_type () == DataType::MIDI;
			}
		}
		if (!l.empty ()) {
			all.insert (all.end (), l.begin (), l.end ());
			rows.push_back ({ v->track (), l });
		}
	}
	if (all.size () < 2) {
		return;
	}
	across = across && rows.size () > 1;
	if (across && !midi) {
		Logic::notice (_("Only MIDI regions can be joined across tracks"));
		return;
	}

	std::set<RegionPtr> joined;
	auto change = [&] (std::shared_ptr<Track> t, std::function<void (std::shared_ptr<Playlist>)> f) {
		std::shared_ptr<Playlist> pl = t->playlist ();
		pl->clear_changes ();
		f (pl);
		add_command (new PBD::StatefulDiffCommand (pl));
	};

	begin_reversible_command (_("join regions"));
	if (across) {
		for (size_t i = 1; i < rows.size (); ++i) {
			change (rows[i].first, [&] (std::shared_ptr<Playlist> pl) {
				for (auto const& r : rows[i].second) {
					pl->remove_region (r);
				}
			});
		}
		rows.resize (1);
		rows[0].second = all;
	}
	for (auto const& row : rows) {
		if (row.second.size () > 1) {
			change (row.first, [&] (std::shared_ptr<Playlist> pl) { joined.insert (pl->combine (row.second, row.first)); });
		} else {
			joined.insert (row.second.front ());
		}
	}
	commit_reversible_command ();
	logic_select ([&] (RegionPtr r) { return joined.count (r) > 0; }, _("select joined regions"));
}

/* ---- tools ---- */

/** @return true when it has changed */
bool
Editor::logic_hold_tool (guint state)
{
	const bool was   = _logic_held_tool;
	_logic_held_tool = current_mouse_mode () == MouseObject && Gtkmm2ext::Keyboard::modifier_state_equals (state, Gtkmm2ext::Keyboard::PrimaryModifier);
	return _logic_held_tool != was;
}

void
Editor::logic_flex ()
{
	Logic::show_flex (*this, !Logic::flex_shown ());
}

void
Editor::logic_piano_roll ()
{
	const bool here = logic_editors_shown () && _logic_editors->in_piano_roll ();
	if (here || !logic_editors_shown ()) {
		logic_toggle_bottom (LogicEditors);
	}
	if (!here) {
		_logic_editors->show_piano_roll ();
	}
}

/* ---- Marquee and automation ---- */

/** Two points at each end of the selection, so that what is between them can be
 * moved. In the track at @p y and, if it is selected, in the others that are. */
bool
Editor::logic_marquee_points (double y)
{
	RouteTimeAxisView* const own = dynamic_cast<RouteTimeAxisView*> (trackview_by_y_position (y, false).first);
	if (!own || !own->logic_curve () || selection->time.empty ()) {
		return false;
	}
	const bool all = selection->selected (own);
	begin_reversible_command (_("add automation points"));
	for (auto const& t : track_views) {
		RouteTimeAxisView*                      v = dynamic_cast<RouteTimeAxisView*> (t);
		std::shared_ptr<AutomationTimeAxisView> c = v && (v == own || (all && selection->selected (v))) ? v->logic_curve () : std::shared_ptr<AutomationTimeAxisView> ();
		if (!c || !c->control () || !c->control ()->alist ()) {
			continue;
		}
		std::shared_ptr<AutomationList>           l = c->control ()->alist ();
		std::vector<std::pair<timepos_t, double>> points;
		for (auto const& r : selection->time) {
			const samplepos_t a = r.start ().samples (), b = r.end ().samples (), gap = std::min<samplepos_t> (64, (b - a) / 3);
			for (samplepos_t s : { a, a + gap, b - gap, b }) {
				timepos_t p (s);
				p.set_time_domain (l->time_domain ());
				points.push_back ({ p, l->empty () ? c->control ()->get_value () : l->eval (p) });
			}
		}
		XMLNode& before = l->get_state ();
		for (auto const& p : points) {
			l->editor_add (p.first, p.second, false);
		}
		if (c->control ()->automation_state () == ARDOUR::Off) {
			c->set_automation_state (ARDOUR::Play);
		}
		add_command (new MementoCommand<AutomationList> (*l, &before, &l->get_state ()));
	}
	commit_reversible_command ();
	selection->clear_time ();
	return true;
}
