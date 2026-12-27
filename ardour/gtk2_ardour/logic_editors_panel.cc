/*
 * OpenLogic - the panel of the editors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "pbd/stateful_diff_command.h"

#include "ardour/audioregion.h"
#include "ardour/automation_control.h"
#include "ardour/dB.h"
#include "ardour/midi_region.h"
#include "ardour/midi_track.h"
#include "ardour/playlist.h"
#include "ardour/plugin.h"
#include "ardour/plugin_insert.h"
#include "ardour/quantize.h"
#include "ardour/region.h"
#include "ardour/route.h"
#include "ardour/session.h"
#include "ardour/tempo.h"
#include "ardour/transpose.h"

#include "audio_region_view.h"
#include "editor.h"
#include "logic_menus.h"
#include "logic_stacks.h"
#include "logic_panels.h"
#include "midi_region_view.h"
#include "region_selection.h"
#include "route_time_axis.h"
#include "selection.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

EditorsPanel::EditorsPanel (Editor& e)
	: _editor (e)
	, _empty (-1, 100, sigc::mem_fun (*this, &EditorsPanel::paint_empty))
	, _flex (e)
	, _file (e)
	, _roll (e)
	, _steps (e)
	, _score (e)
	, _tempo (e)
	, _mode (Empty)
	, _page (Roll)
{
	pack_start (_tabs, false, false);
	pack_start (_empty, true, true);
	Gtk::Widget* const all[] = { &_flex, &_file, &_roll, &_steps, &_score, &_tempo };
	for (Gtk::Widget* w : all) {
		pack_start (*w, true, true);
		w->set_no_show_all ();
	}
	_tabs.Chosen.connect ([this] (int i) { show_page (pages ()[i]); });
	_roll.ToPattern.connect (sigc::mem_fun (*this, &EditorsPanel::to_pattern));
	_roll.grid ().Created.connect ([this] (std::shared_ptr<MidiRegion> r, std::shared_ptr<MidiTrack> t) { show_midi (r, t); });
	_tabs.set_no_show_all ();
	_empty.set_no_show_all ();
	_empty.show ();
	_timer      = Timers::super_rapid_connect (sigc::mem_fun (*this, &EditorsPanel::poll));
}

EditorsPanel::~EditorsPanel ()
{
	_timer.disconnect ();
}

void
EditorsPanel::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
	show_mode (Empty);
	_region.reset ();
	_flex.set_track (std::shared_ptr<Track> (), std::shared_ptr<Region> ());
	_roll.set_region (std::shared_ptr<MidiRegion> (), std::shared_ptr<MidiTrack> ());
	_steps.set_region (std::shared_ptr<MidiRegion> (), std::shared_ptr<MidiTrack> ());
	_score.set_region (std::shared_ptr<MidiRegion> (), std::shared_ptr<MidiTrack> ());
	_tempo.set_region (std::shared_ptr<Region> ());
	_file.set_region (std::shared_ptr<Region> ());
}

std::vector<EditorsPanel::Page>
EditorsPanel::pages () const
{
	switch (_mode) {
		case Midi:
			if (_region.expired ()) {
				return { Roll }; /* a track without regions */
			}
			return { Roll, Notation, Steps, Tempo };
		case Pattern:
			return { Steps, Roll, Notation };
		default:
			break;
	}
	return { Wave, File, Tempo };
}

void
EditorsPanel::show_mode (Mode m, int page)
{
	const bool same = m == _mode;
	_mode           = m;
	if (m == Empty) {
		_empty.show ();
		Gtk::Widget* const all[] = { &_tabs, &_flex, &_file, &_roll, &_steps, &_score, &_tempo };
		for (Gtk::Widget* w : all) {
			w->hide ();
		}
		return;
	}
	_empty.hide ();
	_tabs.show ();
	/* stays in the same tab for the next region */
	const std::vector<Page> p = pages ();
	show_page (page >= 0 ? (Page) page : same && std::find (p.begin (), p.end (), _page) != p.end () ? _page : p[0]);
}

void
EditorsPanel::show_page (Page page)
{
	static char const* const names[] = { N_("Piano Roll"), N_("Step Sequencer"), N_("Score"), N_("Smart Tempo"), N_("Track"), N_("File") };
	std::vector<std::string> tabs;
	int                      on = 0;
	for (Page p : pages ()) {
		if (p == page) {
			on = tabs.size ();
		}
		tabs.push_back (_(names[p]));
	}
	_page = page;
	_tabs.set_tabs (tabs, on);
	auto show = [] (Gtk::Widget& w, bool yn) { yn ? w.show () : w.hide (); };
	show (_roll, page == Roll);
	show (_steps, page == Steps);
	show (_score, page == Notation);
	show (_tempo, page == Tempo);
	show (_flex, page == Wave);
	show (_file, page == File);
}

void
EditorsPanel::show_piano_roll ()
{
	if (_mode == Midi || _mode == Pattern) {
		show_page (Roll);
	}
}

/** the region repeats its steps from now on */
void
EditorsPanel::to_pattern ()
{
	std::shared_ptr<MidiRegion> r = std::dynamic_pointer_cast<MidiRegion> (_region.lock ());
	if (r) {
		StepGrid::set_pattern (r, true);
		_region.reset ();
		_page = Steps;
	}
}

/** @p r may be null: the first note makes the region */
void
EditorsPanel::show_midi (std::shared_ptr<MidiRegion> r, std::shared_ptr<MidiTrack> t)
{
	_region = r;
	_track  = t;
	_roll.set_region (r, t);
	_steps.set_region (r, t);
	_score.set_region (r, t);
	_tempo.set_region (r);
	show_mode (r && StepGrid::is_pattern (r) ? Pattern : Midi);
}

void
EditorsPanel::poll ()
{
	if (!_session || _session->deletion_in_progress () || !get_mapped ()) {
		return;
	}

	RegionSelection const&  rs = _editor.get_selection ().regions;
	std::shared_ptr<Region> r  = _region.lock ();
	RegionView*             rv = 0;
	if (!rs.empty ()) {
		rv = rs.back ();
	}
	if (r) {
		std::shared_ptr<Playlist> const pl = r->playlist ();
		std::shared_ptr<RegionList> const all = pl ? pl->region_list () : std::shared_ptr<RegionList> ();
		if (!all || std::find (all->begin (), all->end (), r) == all->end ()) {
			/* it was deleted, or its creation was undone */
			r.reset ();
			_region.reset ();
			_track.reset ();
		}
	}

	if (rv && rv->region () != r) {
		r       = rv->region ();
		_region = r;
		if (MidiRegionView* m = dynamic_cast<MidiRegionView*> (rv)) {
			std::shared_ptr<MidiTrack>  mt = std::dynamic_pointer_cast<MidiTrack> (m->midi_view ()->track ());
			std::shared_ptr<MidiRegion> mr = std::dynamic_pointer_cast<MidiRegion> (r);
			if (mt && mr) {
				show_midi (mr, mt);
			}
		} else {
			_track.reset ();
			_tempo.set_region (r);
			_file.set_region (r);
			RouteTimeAxisView* const v = dynamic_cast<RouteTimeAxisView*> (&rv->get_time_axis_view ());
			_flex.set_track (v ? v->track () : std::shared_ptr<Track> (), r);
			show_mode (Audio);
		}
	} else if (!rv) {
		/* no region is selected: the MIDI track that is, with the region at the
		 * playhead or the first one. If there is none, an empty Piano Roll */
		RouteTimeAxisView* const   v = _editor.get_selection ().tracks.empty () ? 0 : selected_track (_editor);
		std::shared_ptr<MidiTrack> t = v ? std::dynamic_pointer_cast<MidiTrack> (v->route ()) : std::shared_ptr<MidiTrack> ();
		if (t && t->playlist () && (!r || t != _track.lock ())) {
			std::shared_ptr<MidiRegion> m;
			const timepos_t             now (_session->transport_sample ());
			for (auto const& i : held (t->playlist ()->region_list ())) {
				std::shared_ptr<MidiRegion> k = std::dynamic_pointer_cast<MidiRegion> (i);
				if (k && (!m || k->covers (now) || (!m->covers (now) && k->position () < m->position ()))) {
					m = k;
				}
			}
			if (_mode == Empty || _mode == Audio || t != _track.lock () || m != r) {
				show_midi (m, t);
			}
		} else if (!t && !r && _mode != Empty) {
			show_mode (Empty);
		}
	}

	if (_mode != Empty) {
		switch (_page) {
			case Roll:
				_roll.poll ();
				break;
			case Steps:
				_steps.poll ();
				break;
			case Notation:
				_score.poll ();
				break;
			case Wave:
				_flex.poll ();
				break;
			case File:
				_file.poll ();
				break;
			case Tempo:
				break;
		}
	}
}

void
EditorsPanel::paint_empty (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x222222ff);
	fill_rect (cr, 0, 0, w, 1, 0x0a0a0aff);
	icon (cr, "lapiz", w / 2 - 17, h / 2 - 32, 34, 0x7d7d7dff);
	text (cr, _("Select an instrument track, or double-click a region to edit it here"), w / 2, h / 2 + 24, 14, 0x7d7d7dff, Center);
}

} // namespace Logic
