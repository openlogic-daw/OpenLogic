/*
 * OpenLogic - the ruler and the global tracks
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include <ytkmm/menu_elems.h>
#include <ytkmm/toggleaction.h>

#include "pbd/convert.h"
#include "pbd/memento_command.h"

#include "gtkmm2ext/actions.h"
#include "gtkmm2ext/keyboard.h"

#include "canvas/canvas.h"

#include "ardour/audio_track.h"
#include "ardour/dB.h"
#include "ardour/gain_control.h"
#include "ardour/location.h"
#include "ardour/meter.h"
#include "ardour/midi_track.h"
#include "ardour/monitor_control.h"
#include "ardour/mute_control.h"
#include "ardour/pannable.h"
#include "ardour/record_enable_control.h"
#include "ardour/route.h"
#include "ardour/session.h"
#include "ardour/solo_control.h"
#include "ardour/tempo.h"

#include "actions.h"
#include "ardour_ui.h"
#include "audio_region_view.h"
#include "automation_time_axis.h"
#include "editor.h"
#include "floating_text_entry.h"
#include "logic_bar.h"
#include "logic_menus.h"
#include "logic_editors.h"
#include "logic_stacks.h"
#include "logic_takes.h"
#include "logic_region.h"
#include "logic_tracks.h"
#include "route_time_axis.h"
#include "selection.h"
#include "tempo_map_change.h"
#include "timers.h"
#include "ui_config.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace Editing;
using namespace PBD;
using namespace Temporal;
using Gtkmm2ext::Keyboard;

namespace Logic {

Ruler::Ruler (ArdourCanvas::Item* parent, Editor& e)
	: Item (parent)
	, _editor (e)
	, _globals (true)
	, _hash (0)
	, _grab (None)
	, _moved (false)
	, _grab_x (0)
	, _grab_y (0)
	, _hover_x (-1)
	, _hover_y (-1)
	, _grab_loc (0)
	, _grab_tempo (120)
{
	Event.connect (sigc::mem_fun (*this, &Ruler::event));
}

double
Ruler::height () const
{
	return px (RulerHeight + (_globals ? globals_height () : 0));
}

void
Ruler::set_globals (bool yn)
{
	begin_change ();
	_globals = yn;
	set_bbox_dirty ();
	end_change ();
	redraw ();
}

void
Ruler::compute_bounding_box () const
{
	_bounding_box = ArdourCanvas::Rect (0, 0, ArdourCanvas::COORD_MAX, height ());
	set_bbox_clean ();
}

double
Ruler::x_of (timepos_t const& t) const
{
	return _editor.time_to_pixel_unrounded (t);
}

void
Ruler::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
	_grab = None;
	_chords.clear ();
	load_chords ();
	redraw ();
}

void
Ruler::load_chords ()
{
	XMLNode* n = _session ? _session->extra_xml ("LogicChords") : 0;
	if (!n) {
		return;
	}
	for (auto const& c : n->children ()) {
		ChordMark k;
		if (c->get_property ("name", k.name) && c->get_property ("at", k.at)) {
			_chords.push_back (k);
		}
	}
}

void
Ruler::save_chords ()
{
	std::sort (_chords.begin (), _chords.end (), [] (ChordMark const& a, ChordMark const& b) { return a.at < b.at; });
	XMLNode* n = new XMLNode ("LogicChords");
	for (auto const& c : _chords) {
		XMLNode* k = new XMLNode ("Chord");
		k->set_property ("name", c.name);
		k->set_property ("at", c.at);
		n->add_child_nocopy (*k);
	}
	_session->add_extra_xml (*n);
	_session->set_dirty ();
	redraw ();
}

/** Each one with the next colour, from red on. The six first ones are measured */
static Color
marker_color (int n)
{
	static Color const c[] = { 0x4f2412ff, 0x4d2c13ff, 0x503312ff, 0x4f4415ff, 0x525219ff, 0x3d4f17ff,
	                           0x2a4f17ff, 0x184f1eff, 0x164f34ff, 0x164f49ff, 0x163f4fff, 0x162d4fff,
	                           0x1b1f52ff, 0x2f1b52ff, 0x431952ff, 0x4f174bff, 0x4f1636ff, 0x4f1622ff };
	return c[n % (sizeof (c) / sizeof (c[0]))];
}

std::vector<Ruler::Block>
Ruler::blocks (Row r) const
{
	std::vector<Block> v;
	if (!_session) {
		return v;
	}
	if (r == Arrangement || r == Marker) {
		static Color const arrangement[] = { 0x4c5f8fff, 0x3b7a5cff, 0x8d4f86ff, 0x8a6a34ff };
		std::vector<Location*> ls;
		for (auto const& l : _session->locations ()->list ()) {
			if (l->is_mark () && !l->is_hidden () && !l->is_xrun () && l->is_section () == (r == Arrangement)) {
				ls.push_back (l);
			}
		}
		std::sort (ls.begin (), ls.end (), [] (Location* a, Location* b) { return a->start () < b->start (); });
		int n = 0;
		for (auto const& l : ls) {
			v.push_back ({ x_of (l->start ()), 0, l->name (), r == Marker ? marker_color (n) : arrangement[n % 4], l, n });
			++n;
		}
	} else if (r == Chord) {
		int n = 0;
		for (auto const& c : _chords) {
			v.push_back ({ x_of (timepos_t (c.at)), 0, c.name, 0x272727ff, 0, n++ });
		}
	}
	/* a marker lasts until the next one, and the last one for ever */
	const double end = r == Marker ? 1e7 : x_of (timepos_t (_session->current_end_sample ()));
	for (size_t i = 0; i < v.size (); ++i) {
		v[i].x1 = i + 1 < v.size () ? v[i + 1].x0 : std::max (end, v[i].x0 + (text_width (v[i].name, 12) + 14) * scale ());
	}
	return v;
}

/** What is painted depends on this, apart from zoom and scroll, which make
 * the canvas redraw anyway. */
void
Ruler::poll ()
{
	if (!_session) {
		return;
	}
	size_t    h = 0;
	Location* l = _editor.transport_loop_location ();
	/* the colour of the playhead */
	mix (h, _session->actively_recording ());
	mix (h, _session->soloing ());
	if (l) {
		mix (h, l->start_sample ());
		mix (h, l->end_sample ());
	}
	mix (h, _session->get_play_loop ());
	mix (h, _editor.logic_skip () != 0);
	mix (h, (void const*) TempoMap::use ().get ());
	for (auto const& i : _session->locations ()->list ()) {
		if (i->is_mark ()) {
			mix (h, i->start_sample ());
			mix (h, i->name ());
			mix (h, i->is_section ());
		}
	}
	if (h != _hash) {
		_hash = h;
		redraw ();
	}
}

void
Ruler::playhead_moves (samplepos_t to)
{
	const double was = _editor.sample_to_pixel (_editor.playhead_cursor_sample ()), is = _editor.sample_to_pixel (to);
	if (was == is) {
		return;
	}
	for (double x : { was, is }) {
		_canvas->request_redraw (item_to_window (ArdourCanvas::Rect (x - px (8), px (20), x + px (8), px (37)), false));
	}
}

void
Ruler::render (ArdourCanvas::Rect const& area, Cairo::RefPtr<Cairo::Context> ctx) const
{
	const ArdourCanvas::Rect self (item_to_window (ArdourCanvas::Rect (0, 0, ArdourCanvas::COORD_MAX, height ())));
	const ArdourCanvas::Rect d = self.intersection (area);
	if (!d) {
		return;
	}

	cairo_t*     cr = ctx->cobj ();
	const double s  = scale ();
	cairo_save (cr);
	cairo_rectangle (cr, d.x0, d.y0, d.width (), d.height ());
	cairo_clip (cr);
	cairo_translate (cr, 0, self.y0);
	cairo_scale (cr, s, s);

	/* design pixels, x relative to the window */
	const double a  = d.x0 / s, b = d.x1 / s, w = b - a;
	const double ox = self.x0 / s;

	const bool old = logic11 ();
	fill_rect (cr, a, 0, w, 41, old ? 0x161616ff : 0x141414ff);
	if (old) {
		fill_rect (cr, a, 0, w, 20, 0x1f1f1fff);
	}

	Location*  loop = _session ? _editor.transport_loop_location () : 0;
	const bool on   = _session && _session->get_play_loop ();

	if (on) {
		/* 135 degree stripes of 5 px */
		cairo_save (cr);
		cairo_rectangle (cr, a, 0, w, 19);
		cairo_clip (cr);
		set_color (cr, 0x111111ff);
		cairo_paint (cr);
		set_color (cr, 0x232323ff);
		const double p = 10 * M_SQRT2, hp = 5 * M_SQRT2;
		for (double x = ox + floor ((a - ox) / p) * p - 2 * p; x < b + p; x += p) {
			cairo_move_to (cr, x + hp, 0);
			cairo_line_to (cr, x + p, 0);
			cairo_line_to (cr, x + p - 20, 20);
			cairo_line_to (cr, x + hp - 20, 20);
			cairo_close_path (cr);
		}
		cairo_fill (cr);
		cairo_restore (cr);
	}
	fill_rect (cr, a, 19, w, 1, 0x0c0c0cff);

	if (loop) {
		const double x0 = ox + x_of (loop->start ()) / s, x1 = ox + x_of (loop->end ()) / s;
		const double l = std::max (a - 8, x0), r = std::min (b + 8, x1);
		if (r > l) {
			const bool h = _hover_y >= 0 && _hover_y < 20;
			if (_editor.logic_skip ()) {
				/* what is not played: thin, and with stripes */
				cairo_save (cr);
				cairo_rectangle (cr, l, 11, r - l, 8);
				cairo_clip (cr);
				fill_rect (cr, l, 11, r - l, 8, 0x4b3d01ff);
				set_color (cr, 0xa18301ff);
				for (double x = floor (l / 8) * 8 - 8; x < r + 8; x += 8) {
					cairo_move_to (cr, x + 4, 11);
					cairo_line_to (cr, x + 8, 11);
					cairo_line_to (cr, x, 19);
					cairo_line_to (cr, x - 4, 19);
					cairo_close_path (cr);
				}
				cairo_fill (cr);
				cairo_restore (cr);
			} else
			fill_rounded (cr, l, 0, r - l, 19, 2, on ? (h ? 0xa18301ff : 0x907501ff) : (h ? 0x5353538c : 0x4a4a4a8c));
		}
	}

	if (_session) {
		/* without the global tracks the markers are here, under the lines */
		if (!_globals) {
			for (auto const& k : blocks (Marker)) {
				const double x0 = ox + k.x0 / s, x1 = ox + k.x1 / s;
				if (x1 >= a && x0 <= b) {
					paint_marker (cr, k, x0, x1, a, b, 20, 20, false);
				}
			}
		}
		TempoMap::SharedPtr map (TempoMap::use ());
		const samplepos_t   first = _editor.pixel_to_sample (std::max (0., (a - ox) * s - 60));
		int                 bar   = std::max (1, map->bbt_at (timepos_t (first)).bars);
		auto                x_bar = [&] (int n) { return ox + x_of (timepos_t (map->quarters_at (BBT_Argument (n, 1, 0)))) / s; };
		const BarSteps      step (std::max (.01, x_bar (bar + 1) - x_bar (bar)), map->meter_at (BBT_Argument (bar, 1, 0)).divisions_per_bar ());
		const Color         ink = 0xffffff46, letter = old ? 0xecececff : 0xd0d0d0ff;
		for (bar = (bar - 1) / step.number * step.number + 1; bar < (1 << 24); bar += step.line) {
			const double x = x_bar (bar), px = ox + rint ((x - ox) * s) / s;
			if (x > b) {
				break;
			}
			if ((bar - 1) % step.number == 0) {
				char buf[16];
				snprintf (buf, sizeof (buf), "%d", bar);
				fill_rect (cr, px, 2, 1, 38, ink);
				text (cr, buf, px + 6, 11, 13, letter);
			} else {
				fill_rect (cr, px, 20, 1, 20, ink);
			}
			if (!step.parts) {
				continue;
			}
			const int    beats = std::max (1, (int) map->meter_at (BBT_Argument (bar, 1, 0)).divisions_per_bar ()), n = beats * step.parts;
			const double one   = (x_bar (bar + 1) - x) / n;
			for (int k = 1; k < n; ++k) {
				const bool half = k * 2 == n && beats % 2 == 0;
				fill_rect (cr, ox + rint ((x + k * one - ox) * s) / s, half && step.half_number ? 28 : 32, 1, half && step.half_number ? 12 : 8, ink);
				if (half && step.half_number) {
					char buf[24];
					snprintf (buf, sizeof (buf), "%d %d", bar, beats / 2 + 1);
					text (cr, buf, x + k * one + 6, 11, 13, letter);
				}
			}
		}
	}
	fill_rect (cr, a, 40, w, 1, 0x0a0a0aff);

	/* playhead handle */
	if (_session) {
		const double x = ox + _editor.sample_to_pixel (_editor.playhead_cursor_sample ()) / s;
		if (x > a - 10 && x < b + 10) {
			const Color c = _session->actively_recording () ? 0xff4545ff : _session->soloing () ? 0xe2b322ff : 0xa9a9a9ff;
			cairo_save (cr);
			cairo_translate (cr, x - 7, 21);
			cairo_move_to (cr, 2, 0);
			cairo_line_to (cr, 12, 0);
			cairo_curve_to (cr, 13.33, 0, 14, .67, 14, 2);
			cairo_line_to (cr, 14, 9);
			cairo_line_to (cr, 7, 15);
			cairo_line_to (cr, 0, 9);
			cairo_line_to (cr, 0, 2);
			cairo_curve_to (cr, 0, .67, .67, 0, 2, 0);
			cairo_close_path (cr);
			set_color (cr, c);
			cairo_fill (cr);
			cairo_restore (cr);
		}
	}

	if (_globals) {
		for (int i = Arrangement; i <= Chord; ++i) {
			const Row    r = (Row) i;
			const double y = row_top (r), h = row_height (r);
			if (self.y0 + y * s >= d.y1 || self.y0 + (y + h) * s <= d.y0) {
				continue;
			}
			fill_rect (cr, a, y, w, h, r == Signature ? 0x242424ff : 0x0d0d0dff);
			fill_rect (cr, a, y, w, 1, 0x242424ff);

			if (!_session) {
				continue;
			}
			if (r == TempoRow) {
				TempoMap::SharedPtr map (TempoMap::use ());
				auto level = [&] (double bpm) { return y + 1 + (1 - std::min (1., std::max (0., (bpm - 50) / 130))) * (h - 1); };
				auto const& ts = map->tempos ();
				for (auto i = ts.begin (); i != ts.end (); ++i) {
					auto         nx = std::next (i);
					const double x0 = std::max (a - 2, ox + x_of (timepos_t (i->beats ())) / s);
					const double x1 = nx == ts.end () ? b + 2 : std::min (b + 2, ox + x_of (timepos_t (nx->beats ())) / s);
					if (x1 <= x0) {
						continue;
					}
					const double y0 = level (i->note_types_per_minute ()), y1 = level (i->end_note_types_per_minute ());
					cairo_move_to (cr, x0, y + h);
					cairo_line_to (cr, x0, y0);
					cairo_line_to (cr, x1, y1);
					cairo_line_to (cr, x1, y + h);
					cairo_close_path (cr);
					set_color (cr, 0x10233dff);
					cairo_fill (cr);
					cairo_move_to (cr, x0, y0 + .75);
					cairo_line_to (cr, x1, y1 + .75);
					if (nx != ts.end ()) {
						cairo_line_to (cr, x1, level (nx->note_types_per_minute ()) + .75);
					}
					set_color (cr, 0x3b7cf5ff);
					cairo_set_line_width (cr, 1.5);
					cairo_stroke (cr);
				}
			} else if (r == Signature) {
				TempoMap::SharedPtr map (TempoMap::use ());
				bool                f = true;
				for (auto const& m : map->meters ()) {
					char         buf[32];
					const double x = ox + x_of (timepos_t (m.beats ())) / s;
					snprintf (buf, sizeof (buf), "%d/%d", (int) m.divisions_per_bar (), (int) m.note_value ());
					text (cr, std::string (buf) + (f ? " " + _editor.logic_key () : ""), x + 6, y + 13.5, 12, 0xecececff);
					f = false;
				}
			} else {
				for (auto const& k : blocks (r)) {
					const double x0 = ox + k.x0 / s, x1 = ox + k.x1 / s;
					if (x1 < a || x0 > b) {
						continue;
					}
					const bool  over = r == Marker && _hover_y >= y && _hover_y < y + h && _hover_x >= k.x0 && _hover_x < k.x1;
					if (r == Marker) {
						paint_marker (cr, k, x0, x1, a, b, y + 1, h - 1, over);
						continue;
					}
					const double l   = std::max (x0, a - 10);
					fill_rounded (cr, l, y + 2, std::min (x1, b + 10) - 1 - l, h - 3, 3, k.color);
					text (cr, k.name, x0 + 6, y + 13.5, 12, 0xecececff, Left, 300, std::max (1., x1 - x0 - 13));
				}
			}
		}
	}
	cairo_restore (cr);
}

/** the corner where it begins is cut, as in a folder */
void
Ruler::paint_marker (cairo_t* cr, Block const& k, double x0, double x1, double a, double b, double y, double h, bool over) const
{
	const double l = std::max (x0, a - 10), r = std::min (x1, b + 10), cut = x0 >= a - 10 ? 7 : 0;
	cairo_new_path (cr);
	cairo_move_to (cr, l, y + cut);
	cairo_line_to (cr, l + cut, y);
	cairo_line_to (cr, r, y);
	cairo_line_to (cr, r, y + h);
	cairo_line_to (cr, l, y + h);
	cairo_close_path (cr);
	set_color (cr, k.color);
	cairo_fill (cr);
	if (over) {
		fill_rect (cr, l, y, r - l, h, 0xffffff12);
	}
	fill_rect (cr, x0, y, 1, h, 0x000000c0);
	text (cr, k.name, x0 + 8, y + h / 2 + .5, 12, 0xf0f0f0ff, Left, 500, std::max (1., std::min (x1 - x0 - 11, 400.)));
}

/* ---- pointer in the ruler ---- */

double
Ruler::event_x (GdkEvent* ev) const
{
	double x = 0, y = 0;
	gdk_event_get_coords (ev, &x, &y);
	return canvas_to_item (ArdourCanvas::Duple (x, y)).x;
}

Ruler::Row
Ruler::row_at (double y) const
{
	for (int r = Chord; r > Cycle; --r) {
		if (y >= row_top ((Row) r)) {
			return (Row) r;
		}
	}
	return Cycle;
}

timepos_t
Ruler::time_at (double x, bool snap, guint state) const
{
	timepos_t t (_editor.pixel_to_sample (std::max (0., x)));
	if (snap && !Keyboard::modifier_state_contains (state, Keyboard::TertiaryModifier)) {
		_editor.snap_to (t, Temporal::RoundNearest, ARDOUR::SnapToGrid_Scaled, true);
	}
	return timepos_t (TempoMap::use ()->quarters_at (t));
}

bool
Ruler::event (GdkEvent* ev)
{
	if (!_session) {
		return false;
	}
	double wx = 0, wy = 0;
	gdk_event_get_coords (ev, &wx, &wy);
	const double y = canvas_to_item (ArdourCanvas::Duple (wx, wy)).y / scale ();
	const Row    r = row_at (y);

	if (ev->type == GDK_LEAVE_NOTIFY) {
		_hover_x = _hover_y = -1;
		_editor.logic_ruler_cursor (false);
		redraw ();
		if (_grab == None) {
			return _editor.canvas_ruler_event (ev, this, BBTRulerItem);
		}
		return true;
	}
	if (ev->type == GDK_MOTION_NOTIFY && _grab == None) {
		const Row old = _hover_y < 0 ? Numbers : row_at (_hover_y);
		_hover_x      = event_x (ev);
		_hover_y      = y;
		if (old != r || r >= Arrangement) {
			redraw ();
		}
		if (r != Cycle && !_editor.drag_active ()) {
			/* where the playhead is moved */
			_editor.logic_ruler_cursor (r == Numbers);
		}
		switch (r) {
			case Cycle: set_help (_("Cycle Area\nDrag to set the part that is repeated. Click it to turn Cycle on or off.")); break;
			case Numbers: set_help (_("Ruler\nClick to move the playhead.")); break;
			default: set_help (_("Global Tracks\nClick an item to go to it, drag to move it, double-click to rename it.")); break;
		}
	}
	if (ev->type == GDK_SCROLL) {
		return _editor.canvas_ruler_event (ev, this, BBTRulerItem);
	}
	if (_grab == MoveBlock || _grab == TempoDrag) {
		return globals_event (ev, r);
	}
	if (_grab != None || r == Cycle) {
		return cycle_event (ev);
	}
	if (r == Numbers && strip_event (ev)) {
		return true;
	}
	if (r == Numbers) {
		return _editor.canvas_ruler_event (ev, this, BBTRulerItem);
	}
	return globals_event (ev, r);
}

/** The strip with the playhead: the menu of the cycle area, and the markers if they are there.
 * @return false if it is for the playhead */
bool
Ruler::strip_event (GdkEvent* ev)
{
	if (ev->type != GDK_BUTTON_PRESS && ev->type != GDK_2BUTTON_PRESS) {
		return false;
	}
	const double x = event_x (ev);
	if (!_globals) {
		for (auto const& k : blocks (Marker)) {
			if (x < k.x0 || x >= k.x1) {
				continue;
			}
			/* the last one goes on for ever: only its name is for these */
			const bool name = x < k.x0 + (text_width (k.name, 12, 500) + 14) * scale ();
			if (ev->button.button == 3 && name) {
				context (&k, Marker, time_at (x, true, 0));
				return true;
			}
			if (ev->button.button == 1 && name && ev->type == GDK_2BUTTON_PRESS) {
				rename (k, Marker, ev);
				return true;
			}
			if (ev->button.button == 1 && (ev->button.state & GDK_MOD1_MASK)) {
				_session->request_locate (k.loc->start_sample ());
				return true;
			}
		}
	}
	if (ev->button.button == 3) {
		_editor.popup_ruler_menu (time_at (x, true, 0), RangeMarkerBarItem);
		return true;
	}
	return false;
}

bool
Ruler::cycle_event (GdkEvent* ev)
{
	const double x   = event_x (ev);
	const double tol = 7 * scale ();
	Location*    l   = _editor.transport_loop_location ();

	switch (ev->type) {
	case GDK_BUTTON_PRESS:
		if (ev->button.button == 3) {
			_editor.popup_ruler_menu (time_at (x, true, 0), RangeMarkerBarItem);
			return true;
		}
		if (ev->button.button != 1) {
			return false;
		}
		_grab_x = x;
		_moved  = false;
		_from   = time_at (x, true, ev->button.state);
		_grab   = Create;
		if (l) {
			_loop_a          = timepos_t (TempoMap::use ()->quarters_at (l->start ()));
			_loop_b          = timepos_t (TempoMap::use ()->quarters_at (l->end ()));
			const double x0  = x_of (_loop_a), x1 = x_of (_loop_b);
			if (fabs (x - x0) < tol) {
				_grab = Start;
			} else if (fabs (x - x1) < tol) {
				_grab = End;
			} else if (x > x0 && x < x1) {
				_grab = Move;
			}
		}
		grab ();
		return true;

	case GDK_MOTION_NOTIFY: {
		if (_grab == None) {
			bool edge = l && (fabs (x - x_of (l->start ())) < tol || fabs (x - x_of (l->end ())) < tol);
			_editor.logic_ruler_cursor (edge);
			return true;
		}
		if (!_moved && fabs (x - _grab_x) < 3) {
			return true;
		}
		_moved = true;
		const Beats at = time_at (x, true, ev->motion.state).beats ();
		Beats       a = _loop_a.beats (), b = _loop_b.beats ();
		const Beats least (0, Temporal::ticks_per_beat / 4);
		switch (_grab) {
			case Create:
				a = std::min (_from.beats (), at);
				b = std::max (_from.beats (), at);
				break;
			case Start: a = std::min (at, b - least); break;
			case End: b = std::max (at, a + least); break;
			case Move: {
				const Beats d = time_at (std::max (0., x_of (_loop_a) + x - _grab_x), true, ev->motion.state).beats () - a;
				a += d;
				b += d;
				break;
			}
			default: break;
		}
		if (b > a) {
			_editor.set_loop_range (timepos_t (a), timepos_t (b), _("set cycle area"));
			if (_grab == Create && !_session->get_play_loop ()) {
				_session->request_play_loop (true, false);
			}
		}
		return true;
	}

	case GDK_BUTTON_RELEASE:
		if (_grab == None) {
			return false;
		}
		ungrab ();
		if (!_moved) {
			_editor.logic_ensure_cycle ();
			_session->request_play_loop (!_session->get_play_loop (), false);
		}
		_grab = None;
		return true;

	default:
		break;
	}
	return false;
}

void
Ruler::add_to (Row r)
{
	if (!_session) {
		return;
	}
	timepos_t t (_editor.playhead_cursor_sample ());
	_editor.snap_to (t, Temporal::RoundNearest, ARDOUR::SnapToGrid_Scaled, true);
	t = timepos_t (TempoMap::use ()->quarters_at (t));
	switch (r) {
		case Arrangement:
			_editor.add_location_mark_with_flag (t, Location::Flags (Location::IsMark | Location::IsSection), 0);
			break;
		case Marker:
			_editor.add_location_mark_with_flag (t, Location::IsMark, 0);
			break;
		case Signature:
			_editor.logic_signature_dialog ();
			break;
		case Chord: {
			auto i = std::find_if (_chords.begin (), _chords.end (), [&] (ChordMark const& c) { return c.at == t.beats (); });
			if (i == _chords.end ()) {
				_chords.push_back ({ t.beats (), "C" });
				save_chords ();
			}
			break;
		}
		default:
			break;
	}
}

void
Ruler::rename (Block const& k, Row r, GdkEvent* ev)
{
	FloatingTextEntry* e = new FloatingTextEntry (ARDOUR_UI::instance ()->main_window ().get_visible () ? &ARDOUR_UI::instance ()->main_window () : 0, k.name);
	Location*          l = k.loc;
	const int          n = k.index;
	e->use_text.connect ([this, l, n, r] (std::string const& s, int) {
		if (s.empty () || !_session) {
			return;
		}
		if (r == Chord) {
			if (n < (int) _chords.size ()) {
				_chords[n].name = s;
				save_chords ();
			}
			return;
		}
		auto const& ls = _session->locations ()->list ();
		if (std::find (ls.begin (), ls.end (), l) != ls.end ()) {
			_editor.begin_reversible_command (_("rename marker"));
			XMLNode& before = l->get_state ();
			l->set_name (s);
			XMLNode& after = l->get_state ();
			_session->add_command (new MementoCommand<Location> (*l, &before, &after));
			_editor.commit_reversible_command ();
		}
	});
	e->move ((int) ev->button.x_root - 10, (int) ev->button.y_root - 10);
	e->present ();
}

void
Ruler::context (Block const* k, Row r, timepos_t const& at)
{
	if (r == TempoRow || r == Signature) {
		_editor.popup_ruler_menu (at, r == TempoRow ? TempoBarItem : MeterBarItem);
		return;
	}
	using namespace Gtk::Menu_Helpers;
	Gtk::Menu* m = fresh (_menu);
	m->items ().push_back (MenuElem (r == Marker ? _("Create Marker") : r == Chord ? _("Create Chord") : _("Create Arrangement Marker"), [this, r] () { add_to (r); }));
	if (k) {
		Location* l = k->loc;
		const int n = k->index;
		m->items ().push_back (MenuElem (_("Delete"), [this, l, n, r] () {
			if (r == Chord) {
				_chords.erase (_chords.begin () + n);
				save_chords ();
				return;
			}
			_editor.begin_reversible_command (_("remove marker"));
			XMLNode& before = _session->locations ()->get_state ();
			_session->locations ()->remove (l);
			XMLNode& after = _session->locations ()->get_state ();
			_session->add_command (new MementoCommand<Locations> (*_session->locations (), &before, &after));
			_editor.commit_reversible_command ();
		}));
	}
	m->popup (3, gtk_get_current_event_time ());
}

bool
Ruler::globals_event (GdkEvent* ev, Row r)
{
	const double x = event_x (ev);

	switch (ev->type) {
	case GDK_2BUTTON_PRESS:
	case GDK_BUTTON_PRESS: {
		if (r == TempoRow) {
			if (ev->button.button == 3) {
				context (0, r, time_at (x, true, 0));
			} else if (ev->type == GDK_BUTTON_PRESS && ev->button.button == 1) {
				_grab       = TempoDrag;
				_moved      = false;
				_grab_y     = ev->button.y;
				_from       = time_at (x, false, 0);
				_grab_tempo = TempoMap::use ()->metric_at (_from).tempo ().note_types_per_minute ();
				grab ();
			}
			return true;
		}
		if (r == Signature) {
			if (ev->button.button == 3) {
				context (0, r, time_at (x, true, 0));
			} else if (ev->type == GDK_2BUTTON_PRESS) {
				_editor.edit_meter_section (const_cast<Temporal::MeterPoint&> (TempoMap::use ()->metric_at (time_at (x, false, 0)).meter ()));
			}
			return true;
		}
		std::vector<Block> v = blocks (r);
		Block const*       k = 0;
		for (auto const& b : v) {
			if (x >= b.x0 && x < b.x1) {
				k = &b;
			}
		}
		if (ev->button.button == 3) {
			context (k, r, time_at (x, true, 0));
		} else if (ev->button.button == 1 && k) {
			if (ev->type == GDK_2BUTTON_PRESS) {
				if (_grab != None) {
					ungrab ();
					_grab = None;
				}
				rename (*k, r, ev);
			} else if (k->loc) {
				_grab     = MoveBlock;
				_grab_loc = k->loc;
				_grab_x   = x;
				_from     = timepos_t (TempoMap::use ()->quarters_at (k->loc->start ()));
				_moved    = false;
				grab ();
			} else {
				_session->request_locate (_editor.pixel_to_sample (k->x0));
			}
		}
		return true;
	}

	case GDK_MOTION_NOTIFY:
		if (_grab == MoveBlock) {
			if (!_moved && fabs (x - _grab_x) < 3) {
				return true;
			}
			auto const& ls = _session->locations ()->list ();
			if (std::find (ls.begin (), ls.end (), _grab_loc) == ls.end ()) {
				return true;
			}
			if (!_moved) {
				_editor.begin_reversible_command (_("move marker"));
				_session->add_command (new MementoCommand<Location> (*_grab_loc, &_grab_loc->get_state (), 0));
			}
			_moved = true;
			_grab_loc->move_to (time_at (std::max (0., x_of (_from) + x - _grab_x), true, ev->motion.state));
		} else if (_grab == TempoDrag) {
			const double d = (_grab_y - ev->motion.y) / scale ();
			if (!_moved && fabs (d) < 3) {
				return true;
			}
			_moved = true;
			_editor.logic_set_tempo_at (_from, std::min (500., std::max (10., rint (_grab_tempo + d * 130 / 40))));
		}
		return true;

	case GDK_BUTTON_RELEASE:
		if (_grab == MoveBlock) {
			ungrab ();
			_grab          = None;
			auto const& ls = _session->locations ()->list ();
			if (std::find (ls.begin (), ls.end (), _grab_loc) != ls.end ()) {
				if (_moved) {
					_session->add_command (new MementoCommand<Location> (*_grab_loc, 0, &_grab_loc->get_state ()));
					_editor.commit_reversible_command ();
				} else {
					_session->request_locate (_grab_loc->start_sample ());
				}
			}
		} else if (_grab == TempoDrag) {
			ungrab ();
			_grab = None;
		}
		return true;

	default:
		break;
	}
	return false;
}

} // namespace Logic
