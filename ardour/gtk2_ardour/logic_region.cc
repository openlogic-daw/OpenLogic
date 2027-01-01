/*
 * OpenLogic - how regions and lanes are painted
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include <ydkmm/display.h>
#include <ydkmm/pixbuf.h>

#include "ardour/session.h"
#include "ardour/tempo.h"

#include "canvas/container.h"

#include "editor.h"
#include "logic_region.h"
#include "logic_stacks.h"
#include "logic_widgets.h"
#include "route_time_axis.h"
#include "streamview.h"
#include "time_axis_view_item.h"

using namespace Temporal;

namespace Logic {

double
region_title ()
{
	return px (17);
}

static std::vector<BarLine> bars;

std::vector<BarLine> const&
bar_lines ()
{
	return bars;
}

/* white, and how much of it. Measured in Logic 13: what has a number, the half
 * of it, the beats and what is between them */
static const Color line_full = 0xffffff24, line_half = 0xffffff1a, line_beat = 0xffffff12, line_fine = 0xffffff0a;

BarSteps::BarSteps (double bar, int beats)
	: number (1)
	, line (1)
	, parts (0)
{
	/* 1, 2, 4, 16, 64: Logic has nothing between them */
	while (bar * number < 45 && number < (1 << 20)) {
		number *= number < 4 ? 2 : 4;
	}
	if (bar < 8) {
		while (bar * line < 20 && line * 2 < number) {
			line *= 2;
		}
	}
	const double beat = bar / std::max (1, beats);
	if (beat >= 6) {
		parts = 1;
		while (beat / parts / 2 >= 20 && parts < 64) {
			parts *= 2;
		}
	}
	/* in the tracks, the beats are not seen until they are far from each other */
	beats_in_tracks = beat >= 50;
	half_number     = number == 1 && bar >= 200 && beats % 2 == 0;
}

bool
update_bar_lines (Editor& e)
{
	std::vector<BarLine> v;
	if (e.session ()) {
		TempoMap::SharedPtr map (TempoMap::use ());
		const samplepos_t   from = std::max<samplepos_t> (0, e.leftmost_sample ());
		const samplepos_t   to   = from + e.current_page_samples ();
		const double        end  = e.sample_to_pixel (to);
		auto                x_of = [&] (int bar) { return e.time_to_pixel_unrounded (timepos_t (map->quarters_at (BBT_Argument (bar, 1, 0)))); };
		int                 bar  = std::max (1, map->bbt_at (timepos_t (from)).bars);
		const double        wide = std::max (.01, (x_of (bar + 1) - x_of (bar)) / scale ());
		const BarSteps      s (wide, map->meter_at (BBT_Argument (bar, 1, 0)).divisions_per_bar ());
		for (bar = (bar - 1) / s.line * s.line + 1; v.size () < 4000; bar += s.line) {
			const double x = x_of (bar);
			if (x > end) {
				break;
			}
			v.push_back ({ rint (x), s.number == 2 && bar % 2 == 0 ? line_half : line_full });
			if (!s.beats_in_tracks) {
				continue;
			}
			const int    beats = std::max (1, (int) map->meter_at (BBT_Argument (bar, 1, 0)).divisions_per_bar ()), n = beats * s.parts;
			const double w     = (x_of (bar + 1) - x) / n;
			for (int k = 1; k < n; ++k) {
				v.push_back ({ rint (x + k * w), k * 2 == n && beats % 2 == 0 ? line_half : k % s.parts ? line_fine : line_beat });
			}
		}
	}
	if (v == bars) {
		return false;
	}
	bars.swap (v);
	return true;
}

void
paint_lane (cairo_t* cr, double x0, ArdourCanvas::Rect const& d, double bottom, bool selected, Color stack)
{
	const bool old = logic11 ();
	fill_rect (cr, d.x0, d.y0, d.width (), d.height (), stack ? lane_color (stack) : old ? (selected ? 0x363636ff : 0x2e2e2eff) : selected ? 0x1b1b1bff : 0x141414ff);
	for (BarLine const& b : bars) {
		const double x = b.x + x0;
		if (x >= d.x0 - 1 && x < d.x1) {
			fill_rect (cr, x, d.y0, 1, d.height (), b.color);
		}
	}
	fill_rect (cr, d.x0, bottom - 1, d.width (), 1, old ? 0x262626ff : 0x202020ff);
}

/* only compared, and redrawn while the pointer is on it */
static TimeAxisViewItem const* hovered = 0;
static RegionFrame const*      hovered_frame = 0;

void
set_hovered (TimeAxisViewItem* v)
{
	if (v == hovered) {
		return;
	}
	if (hovered_frame) {
		const_cast<RegionFrame*> (hovered_frame)->redraw ();
	}
	hovered       = v;
	hovered_frame = 0;
	if (v && v->get_canvas_frame ()) {
		v->get_canvas_frame ()->redraw ();
	}
}

RegionFrame::~RegionFrame ()
{
	if (hovered_frame == this) {
		hovered       = 0;
		hovered_frame = 0;
	}
}

void
RegionFrame::render (ArdourCanvas::Rect const& area, Cairo::RefPtr<Cairo::Context> ctx) const
{
	const ArdourCanvas::Rect self = item_to_window (_rect);
	const ArdourCanvas::Rect d    = self.intersection (area);
	if (!d) {
		return;
	}

	cairo_t*     cr = ctx->cobj ();
	const double s  = scale ();

	TimeAxisViewItem::LogicLook look;
	_view.logic_look (look);
	const Tones t = tones (look.color);

	/* 1 px free at the right, 2 px below; far edges are cut, cairo cannot
	 * deal with huge coordinates */
	const double L = std::max (self.x0, area.x0 - 40), R = std::min (self.x1 - s, area.x1 + 40);
	const double w = std::max (2., R - L) / s, h = std::max (4., self.height () - 2 * s) / s;
	const double title = std::min (17., h);

	cairo_save (cr);
	cairo_rectangle (cr, d.x0, d.y0, d.width (), d.height ());
	cairo_clip (cr);
	cairo_translate (cr, L, self.y0);
	cairo_scale (cr, s, s);

	if (look.dragging) {
		cairo_push_group (cr);
	}

	Color body = look.recording ? 0xb3262bff : look.muted ? 0x404040ff : t.body;
	if (look.copy && !look.recording) {
		/* the repetitions of a loop are paler than the region */
		auto m = [&] (int k) { return (Color) rint (((body >> k) & 255) * .7 + 0x2a * .3) << k; };
		body   = m (24) | m (16) | m (8) | 0xff;
	}
	if (hovered == &_view) {
		hovered_frame = this;
		if (!look.selected) {
			auto m = [&] (int k) { return (Color) std::min (255., rint (((body >> k) & 255) * 1.07)) << k; };
			body   = m (24) | m (16) | m (8) | 0xff;
		}
	}
	rounded (cr, 0, 0, w, h, std::min (4.5, w / 2));
	cairo_clip (cr);
	set_color (cr, body);
	cairo_paint (cr);
	fill_rect (cr, 0, 0, w, 1, 0xffffff26);

	Color letter = look.recording ? 0xffffffff : look.muted ? t.icon : 0xf3f6f7ff;
	if (look.selected && !look.recording) {
		Color bg = t.title;
		letter   = 0x101a1cff;
		if (look.muted) {
			/* 70% of the colour with 30% of grey */
			auto m = [&] (int k) { return (Color) rint (((bg >> k) & 255) * .7 + 0x88 * .3) << k; };
			bg     = m (24) | m (16) | m (8) | 0xff;
			letter = 0x111111ff;
		}
		fill_rect (cr, 0, 0, w, title, bg);
		fill_rect (cr, 0, title, w, 1, 0x00000099);
	}

	/* bars, in window coordinates */
	const double origin = self.x0 - look.x;
	const double under = look.selected && !look.recording ? title + 1 : 0;
	for (BarLine const& b : bars) {
		const double x = b.x + origin;
		if (x >= L && x < R) {
			fill_rect (cr, (x - L) / s, under, 1, h - under, b.color);
		}
	}

	if (look.copy && self.x0 >= L - 1) {
		/* half of the notch where it meets the region before */
		set_color (cr, 0x1c1c1cff);
		cairo_move_to (cr, 0, 0);
		cairo_line_to (cr, 5, 0);
		cairo_line_to (cr, 0, 6);
		cairo_close_path (cr);
		cairo_move_to (cr, 0, h);
		cairo_line_to (cr, 5, h);
		cairo_line_to (cr, 0, h - 6);
		cairo_close_path (cr);
		cairo_fill (cr);
	}

	if (look.anchor >= 0) {
		fill_rect (cr, (self.x0 + look.anchor - L) / s, 0, 1, h, 0xffa23aff);
	}

	/* the name stays visible while the start is scrolled out */
	const double tx  = (std::max (self.x0, 0.) - L) / s + 5;
	const double max = w - tx - 5 - (look.icon ? 20 : 0);
	/* the repetitions have no name */
	if (max > 6 && h >= 12 && (!look.copy || look.recording)) {
		const std::string name = (look.recording && !look.name.empty () ? "*" : "") + look.name;
		const double      used = text (cr, name, tx, title / 2, 12, letter, Left, 300, max);
		if (look.icon) {
			icon (cr, look.icon, tx + std::min (used, max) + 6, title / 2 - 7, 14, letter, body, 1.8);
		}
	}

	if (look.selected && !look.recording) {
		cairo_reset_clip (cr);
		cairo_rectangle (cr, (d.x0 - L) / s, (d.y0 - self.y0) / s, d.width () / s, d.height () / s);
		cairo_clip (cr);
		rounded (cr, .5, .5, w - 1, h - 1, std::min (4., w / 2));
		set_color (cr, t.title);
		cairo_set_line_width (cr, 1);
		cairo_stroke (cr);
	}

	if (look.dragging) {
		cairo_pop_group_to_source (cr);
		cairo_paint_with_alpha (cr, .9);
	}
	cairo_restore (cr);
}

void
Lane::set_stack (uint32_t color, std::string const& name)
{
	if (color != _stack || name != _name) {
		_stack = color;
		_name  = name;
		redraw ();
	}
}

void
Lane::render (ArdourCanvas::Rect const& area, Cairo::RefPtr<Cairo::Context> ctx) const
{
	const ArdourCanvas::Rect self = item_to_window (_rect);
	const ArdourCanvas::Rect d    = self.intersection (area);
	if (!d) {
		return;
	}
	cairo_t*   cr  = ctx->cobj ();
	const bool sel = _view.trackview ().stripable () && _view.trackview ().stripable ()->is_selected ();
	cairo_save (cr);
	cairo_rectangle (cr, d.x0, d.y0, d.width (), d.height ());
	cairo_clip (cr);
	paint_lane (cr, self.x0, d, self.y1, sel, _stack);
	if (_stack && !_name.empty ()) {
		lane_title (cr, _name, _stack, self.x0, (self.y0 + self.y1) / 2 - 1, d.x0, d.x1);
	}
	cairo_restore (cr);
	render_children (area, ctx);
}

LiveWave::LiveWave (ArdourCanvas::Item* parent, PublicEditor& e)
	: Item (parent)
	, _editor (e)
	, _from (-1)
	, _height (0)
{
	set_ignore_events (true);
}

void
LiveWave::add (ARDOUR::samplepos_t at, float peak, ARDOUR::samplepos_t done, double height)
{
	if (_from < 0 || (!_peaks.empty () && at < _peaks.back ().first)) {
		/* it begins, or the cycle went back */
		_peaks.clear ();
		_from = done;
	}
	if (_peaks.empty () || at > _peaks.back ().first) {
		_peaks.push_back ({ at, peak });
	}
	while (!_peaks.empty () && _peaks.front ().first <= done) {
		_from = _peaks.front ().first;
		_peaks.pop_front ();
	}
	begin_change ();
	_height = height;
	set_bbox_dirty ();
	end_change ();
	redraw ();
}

void
LiveWave::compute_bounding_box () const
{
	if (_peaks.empty ()) {
		_bounding_box = ArdourCanvas::Rect ();
	} else {
		_bounding_box = ArdourCanvas::Rect (_editor.sample_to_pixel (_from), 0, _editor.sample_to_pixel (_peaks.back ().first) + 1, _height);
	}
	set_bbox_clean ();
}

void
LiveWave::render (ArdourCanvas::Rect const& area, Cairo::RefPtr<Cairo::Context> ctx) const
{
	if (_peaks.empty () || _height < 6) {
		return;
	}
	const ArdourCanvas::Rect self = item_to_window (ArdourCanvas::Rect (0, 0, ArdourCanvas::COORD_MAX, _height));
	const ArdourCanvas::Rect d    = self.intersection (area);
	if (!d) {
		return;
	}
	cairo_t*     cr  = ctx->cobj ();
	/* the body of the region, below its title */
	const double top = _height > 2 * region_title () ? region_title () : 0, mid = self.y0 + (top + _height) / 2, amp = (_height - top) * .46;
	cairo_save (cr);
	cairo_rectangle (cr, d.x0, d.y0, d.width (), d.height ());
	cairo_clip (cr);
	set_color (cr, 0xffd0ccff);
	double x = self.x0 + _editor.sample_to_pixel (_from);
	for (auto const& p : _peaks) {
		const double to = self.x0 + _editor.sample_to_pixel (p.first), h = std::max (.5, std::min (1.f, p.second) * amp);
		if (to >= d.x0 && x <= d.x1) {
			cairo_rectangle (cr, x, mid - h, std::max (1., to - x), 2 * h);
		}
		x = to;
	}
	cairo_fill (cr);
	cairo_restore (cr);
}

/* ---- repeating a region by its edge ---- */

LoopGhost::LoopGhost (ArdourCanvas::Item* parent, PublicEditor& e, uint32_t color, double height)
	: Item (parent)
	, _editor (e)
	, _color (color)
	, _height (height)
	, _there (0)
	, _end (0)
{
	set_ignore_events (true);
}

void
LoopGhost::set (std::vector<ARDOUR::samplepos_t> const& joints, ARDOUR::samplepos_t there, ARDOUR::samplepos_t end)
{
	begin_change ();
	_joints = joints;
	_there  = there;
	_end    = end;
	set_bbox_dirty ();
	end_change ();
	redraw ();
}

void
LoopGhost::compute_bounding_box () const
{
	if (_joints.empty ()) {
		_bounding_box = ArdourCanvas::Rect ();
	} else {
		_bounding_box = ArdourCanvas::Rect (_editor.sample_to_pixel (_joints.front ()) - 1, 0, _editor.sample_to_pixel (std::max (_there, _end)) + 2, _height);
	}
	set_bbox_clean ();
}

void
LoopGhost::render (ArdourCanvas::Rect const& area, Cairo::RefPtr<Cairo::Context> ctx) const
{
	if (_joints.empty ()) {
		return;
	}
	const ArdourCanvas::Rect self = item_to_window (ArdourCanvas::Rect (0, 0, ArdourCanvas::COORD_MAX, _height));
	const ArdourCanvas::Rect d    = self.intersection (area);
	if (!d) {
		return;
	}
	cairo_t* cr = ctx->cobj ();
	auto     px_of = [&] (ARDOUR::samplepos_t s) { return self.x0 + _editor.sample_to_pixel (s); };
	cairo_save (cr);
	cairo_rectangle (cr, d.x0, d.y0, d.width (), d.height ());
	cairo_clip (cr);
	const double title = _height > 2 * region_title () ? region_title () : 0;
	for (size_t i = 0; i < _joints.size (); ++i) {
		const ARDOUR::samplepos_t a = std::max (_joints[i], _there), b = std::min (i + 1 < _joints.size () ? _joints[i + 1] : _end, _end);
		if (b <= a) {
			continue;
		}
		const double x = px_of (a), w = std::max (1., px_of (b) - x);
		fill_rounded (cr, x, self.y0, w, _height, 4, (_color & 0xffffff00) | 0x90);
		if (title > 0) {
			fill_rounded (cr, x, self.y0, w, title, 4, (_color & 0xffffff00) | 0xb0);
		}
	}
	if (_end < _there) {
		/* what goes away */
		fill_rect (cr, px_of (_end), self.y0, px_of (_there) - px_of (_end), _height, 0x1c1c1ce0);
	}
	/* a notch above and below where they meet */
	set_color (cr, 0x1c1c1cff);
	for (auto const& j : _joints) {
		if (j < _end) {
			const double x = px_of (j);
			cairo_move_to (cr, x - 4, self.y0);
			cairo_line_to (cr, x + 4, self.y0);
			cairo_line_to (cr, x, self.y0 + 5);
			cairo_close_path (cr);
			cairo_move_to (cr, x - 4, self.y0 + _height);
			cairo_line_to (cr, x + 4, self.y0 + _height);
			cairo_line_to (cr, x, self.y0 + _height - 5);
			cairo_close_path (cr);
		}
	}
	cairo_fill (cr);
	fill_rect (cr, px_of (_end), self.y0, 1, _height, 0xffffffff);
	cairo_restore (cr);
}

} // namespace Logic
