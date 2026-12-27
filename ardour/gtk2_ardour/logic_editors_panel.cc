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

/** row of the anchor, below the waveform */
static const double anchor_h = 20;

EditorsPanel::EditorsPanel (Editor& e)
	: _editor (e)
	, _info (-1, 40, sigc::mem_fun (*this, &EditorsPanel::paint_info))
	, _wave (-1, 100, sigc::mem_fun (*this, &EditorsPanel::paint_wave))
	, _empty (-1, 100, sigc::mem_fun (*this, &EditorsPanel::paint_empty))
	, _flex (e)
	, _roll (e)
	, _steps (e)
	, _score (e)
	, _tempo (e)
	, _mode (Empty)
	, _page (Roll)
	, _state (0)
	, _head (-1)
{
	_wave.signal_button_press_event ().connect (sigc::mem_fun (*this, &EditorsPanel::wave_press), false);
	_wave.signal_motion_notify_event ().connect (sigc::mem_fun (*this, &EditorsPanel::wave_move), false);
	_wave.signal_button_release_event ().connect (sigc::mem_fun (*this, &EditorsPanel::wave_release), false);
	pack_start (_tabs, false, false);
	pack_start (_flex, true, true);
	pack_start (_info, false, false);
	pack_start (_wave, true, true);
	pack_start (_empty, true, true);
	_flex.set_no_show_all ();
	_flex.Switched.connect ([this] () {
		if (_mode == Audio) {
			show_page (_page);
		}
	});
	Gtk::Widget* const all[] = { &_roll, &_steps, &_score, &_tempo };
	for (Gtk::Widget* w : all) {
		pack_start (*w, true, true);
		w->set_no_show_all ();
	}
	_tabs.Chosen.connect ([this] (int i) { show_page (pages ()[i]); });
	_roll.ToPattern.connect (sigc::mem_fun (*this, &EditorsPanel::to_pattern));
	_roll.grid ().Created.connect ([this] (std::shared_ptr<MidiRegion> r, std::shared_ptr<MidiTrack> t) { show_midi (r, t); });
	_tabs.set_no_show_all ();
	_info.set_no_show_all ();
	_wave.set_no_show_all ();
	_empty.set_no_show_all ();
	_empty.show ();
	_timer      = Timers::super_rapid_connect (sigc::mem_fun (*this, &EditorsPanel::poll));
	_wave_timer = Timers::smooth_connect (sigc::mem_fun (*this, &EditorsPanel::follow_wave));
}

EditorsPanel::~EditorsPanel ()
{
	_timer.disconnect ();
	_wave_timer.disconnect ();
}

void
EditorsPanel::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
	show_mode (Empty);
	_region.reset ();
	_state = 0;
	_flex.set_track (std::shared_ptr<Track> (), std::shared_ptr<Region> ());
	_roll.set_region (std::shared_ptr<MidiRegion> (), std::shared_ptr<MidiTrack> ());
	_steps.set_region (std::shared_ptr<MidiRegion> (), std::shared_ptr<MidiTrack> ());
	_score.set_region (std::shared_ptr<MidiRegion> (), std::shared_ptr<MidiTrack> ());
	_tempo.set_region (std::shared_ptr<Region> ());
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
	return { Wave, Tempo };
}

void
EditorsPanel::show_mode (Mode m, int page)
{
	const bool same = m == _mode;
	_mode           = m;
	if (m == Empty) {
		_empty.show ();
		Gtk::Widget* const all[] = { &_tabs, &_info, &_wave, &_flex, &_roll, &_steps, &_score, &_tempo };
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
	static char const* const names[] = { N_("Piano Roll"), N_("Step Sequencer"), N_("Score"), N_("Smart Tempo"), N_("Track") };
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
	/* its bar is always there; its view, instead of the waveform */
	set_child_packing (_flex, _flex.showing (), _flex.showing ());
	show (_flex, page == Wave);
	show (_info, page == Wave && !_flex.showing ());
	show (_wave, page == Wave && !_flex.showing ());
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
	_state  = 0;
	_peaks.clear ();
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
		_state  = 0;
		_peaks.clear ();
		if (MidiRegionView* m = dynamic_cast<MidiRegionView*> (rv)) {
			std::shared_ptr<MidiTrack>  mt = std::dynamic_pointer_cast<MidiTrack> (m->midi_view ()->track ());
			std::shared_ptr<MidiRegion> mr = std::dynamic_pointer_cast<MidiRegion> (r);
			if (mt && mr) {
				show_midi (mr, mt);
			}
		} else {
			_track.reset ();
			_tempo.set_region (r);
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
			case Tempo:
				break;
		}
	}

	if (_mode == Audio && _page == Wave && r) {
		size_t h = 0;
		mix (h, r->name ());
		mix (h, r->start ().samples ());
		mix (h, r->position ().samples ());
		mix (h, r->length_samples ());
		mix (h, r->sync_position ().samples ());
		if (rv) {
			mix (h, rv->get_time_axis_view ().color ().gobj ()->red);
		}
		if (h != _state && !_flex.showing ()) {
			_state = h;
			_peaks.clear ();
			_info.queue_draw ();
			_wave.queue_draw ();
		}
	}
}

/** the playhead in the waveform, with each frame */
void
EditorsPanel::follow_wave ()
{
	std::shared_ptr<Region> r = _region.lock ();
	if (!r || !_session || _session->deletion_in_progress () || !_wave.get_mapped ()) {
		return;
	}
	const double u = (double) (_editor.playhead_cursor_sample () - r->position ().samples ()) / std::max<samplecnt_t> (1, r->length_samples ());
	const double x = u < 0 || u > 1 ? -10 : rint ((12 + u * (_wave.design_width () - 24)) * scale ()) / scale ();
	if (x != _head) {
		_wave.draw_part (_head - 2, 5);
		_wave.draw_part (x - 2, 5);
		_head = x;
	}
}

void
EditorsPanel::paint_info (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x222222ff);
	std::shared_ptr<Region> r = _region.lock ();
	if (r) {
		const double tw = text (cr, r->name (), 12, h / 2, 13, 0xbbbbbbff, Left, 400);
		text (cr, " \u00b7 " + position_text (r->end_position (), true, r->position ()), 12 + tw, h / 2, 13, 0xbbbbbbff);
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

void
EditorsPanel::paint_wave (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x222222ff);
	std::shared_ptr<AudioRegion> r = std::dynamic_pointer_cast<AudioRegion> (_region.lock ());
	if (!r || w < 40 || h < 40 + anchor_h) {
		return;
	}
	RegionSelection const& rs = _editor.get_selection ().regions;
	static Color           last = 0x3063a1ff;
	if (!rs.empty ()) {
		if (RouteTimeAxisView* t = dynamic_cast<RouteTimeAxisView*> (&rs.back ()->get_time_axis_view ())) {
			last = (Color) t->route ()->presentation_info ().color () | 0xff;
		}
	}
	const Tones t = tones (last);
	auto        c = [&] (int s) { return (Color) (((t.body >> s) & 0xff) * .55 + 0x11 * .45) << s; };

	const double x0 = 12, y0 = 12, ww = w - 24, hh = h - 24 - anchor_h;
	cairo_save (cr);
	rounded (cr, x0, y0, ww, hh, 6);
	cairo_clip (cr);
	fill_rect (cr, x0, y0, ww, hh, c (24) | c (16) | c (8) | 0xff);

	const int      n     = std::max (1, (int) floor (ww * scale ()));
	const uint32_t chans = std::max<uint32_t> (1, r->n_channels ());
	if (_peaks.size () != chans || _peaks[0].size () != (size_t) n * 2) {
		_peaks.assign (chans, std::vector<float> (n * 2, 0.f));
		const double           spp = (double) r->length_samples () / n;
		std::vector<PeakData>  p (n);
		for (uint32_t k = 0; k < chans; ++k) {
			const samplecnt_t got = r->read_peaks (&p[0], n, 0, r->length_samples (), k, spp);
			for (samplecnt_t i = 0; i < std::min<samplecnt_t> (got, n); ++i) {
				_peaks[k][2 * i]     = p[i].min;
				_peaks[k][2 * i + 1] = p[i].max;
			}
		}
	}
	const double lane = hh / chans, g = r->scale_amplitude ();
	set_color (cr, t.content);
	for (uint32_t k = 0; k < chans; ++k) {
		const double mid = y0 + lane * (k + .5), amp = lane * .46;
		auto         v   = [&] (float s) { return std::min (1., std::max (-1., s * g)) * amp; };
		for (int i = 0; i < n; ++i) {
			const double x = x0 + i / scale ();
			i ? cairo_line_to (cr, x, mid - v (_peaks[k][2 * i + 1]) - .4) : cairo_move_to (cr, x, mid - v (_peaks[k][1]) - .4);
		}
		for (int i = n - 1; i >= 0; --i) {
			cairo_line_to (cr, x0 + i / scale (), mid - v (_peaks[k][2 * i]) + .4);
		}
		cairo_close_path (cr);
		cairo_fill (cr);
	}
	fill_rect (cr, _head, y0, 1, hh, 0xe8e8e8ff);
	cairo_restore (cr);

	const double u  = _anchor >= 0 ? _anchor : (double) (r->sync_position ().samples () - r->position ().samples ()) / std::max<samplecnt_t> (1, r->length_samples ());
	const double ax = rint (x0 + std::min (1., std::max (0., u)) * ww), ay = y0 + hh + 4;
	fill_rounded (cr, x0, ay, ww, anchor_h - 4, 4, 0x191919ff);
	fill_rect (cr, ax, y0, 1, hh + 4, 0xffa23aff);
	cairo_move_to (cr, ax - 5.5, ay + 13);
	cairo_line_to (cr, ax + .5, ay + 2);
	cairo_line_to (cr, ax + 6.5, ay + 13);
	cairo_close_path (cr);
	set_color (cr, 0xffa23aff);
	cairo_fill (cr);
	const bool left = ax > x0 + ww - 60;
	text (cr, _("Anchor"), left ? ax - 10 : ax + 11, ay + 8, 11, 0xbbbbbbff, left ? Right : Left);
}

double
EditorsPanel::wave_at (double px) const
{
	return std::min (1., std::max (0., (px / scale () - 12) / std::max (1., _wave.design_width () - 24)));
}

bool
EditorsPanel::wave_press (GdkEventButton* ev)
{
	std::shared_ptr<Region> r = _region.lock ();
	if (!r || !_session || ev->button != 1) {
		return true;
	}
	if (ev->y / scale () < _wave.design_height () - 12 - anchor_h) {
		_session->request_locate (r->position ().samples () + (samplepos_t) (wave_at (ev->x) * r->length_samples ()));
	} else if (ev->type == GDK_2BUTTON_PRESS) {
		_anchor = -1;
		set_anchor (r, 0);
	} else if (ev->type == GDK_BUTTON_PRESS) {
		_anchor = wave_at (ev->x);
		_wave.queue_draw ();
	}
	return true;
}

bool
EditorsPanel::wave_move (GdkEventMotion* ev)
{
	if (_anchor >= 0) {
		_anchor = wave_at (ev->x);
		_wave.queue_draw ();
	}
	gdk_event_request_motions (ev);
	return true;
}

bool
EditorsPanel::wave_release (GdkEventButton*)
{
	std::shared_ptr<Region> r = _region.lock ();
	const double            u = _anchor;
	_anchor                   = -1;
	if (r && u >= 0) {
		set_anchor (r, u);
	}
	return true;
}

/** The anchor is the sync position of Ardour: what snaps when the region moves */
void
EditorsPanel::set_anchor (std::shared_ptr<Region> r, double u)
{
	_editor.begin_reversible_command (_("Anchor"));
	r->clear_changes ();
	if (u > 0) {
		r->set_sync_position (r->position () + timecnt_t ((samplecnt_t) (u * r->length_samples ())));
	} else {
		r->clear_sync_position ();
	}
	_session->add_command (new StatefulDiffCommand (r));
	_editor.commit_reversible_command ();
	_wave.queue_draw ();
}

} // namespace Logic
