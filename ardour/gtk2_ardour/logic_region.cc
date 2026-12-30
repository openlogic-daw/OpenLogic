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

static std::vector<double> bars;

std::vector<double> const&
bar_lines ()
{
	return bars;
}

bool
update_bar_lines (Editor& e)
{
	std::vector<double> v;
	if (e.session ()) {
		TempoMap::SharedPtr map (TempoMap::use ());
		const samplepos_t   from = std::max<samplepos_t> (0, e.leftmost_sample ());
		const samplepos_t   to   = from + e.current_page_samples ();
		const double        end  = e.sample_to_pixel (to);
		auto                x_of = [&] (int bar) { return e.time_to_pixel_unrounded (timepos_t (map->quarters_at (BBT_Argument (bar, 1, 0)))); };
		int                 bar  = std::max (1, map->bbt_at (timepos_t (from)).bars);
		/* at least 20 px between them. Very far away that is each 32 bars, half
		 * of what the ruler numbers, as in Logic */
		const double        wide = std::max (.05, (x_of (bar + 1) - x_of (bar)) / scale ());
		int                 step = 1;
		while (wide * step < 20) {
			step *= 2;
		}
		for (bar = (bar - 1) / step * step + 1; v.size () < 4000; bar += step) {
			const double x = rint (x_of (bar));
			if (x > end) {
				break;
			}
			v.push_back (x);
		}
	}
	if (v == bars) {
		return false;
	}
	bars.swap (v);
	return true;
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
	for (double b : bars) {
		const double x = b + origin;
		if (x >= L && x < R) {
			fill_rect (cr, (x - L) / s, 0, 1, h, 0x00000033);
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
	const bool old = logic11 ();
	set_color (cr, _stack ? lane_color (_stack) : old ? (sel ? 0x363636ff : 0x2e2e2eff) : sel ? 0x303030ff : 0x2a2a2aff);
	cairo_paint (cr);
	for (double b : bars) {
		const double x = b + self.x0;
		if (x >= d.x0 - 1 && x < d.x1) {
			fill_rect (cr, x, d.y0, 1, d.height (), old ? 0x393939ff : 0x0a0a0aff);
		}
	}
	fill_rect (cr, d.x0, self.y1 - 1, d.width (), 1, old ? 0x262626ff : 0x1d1d1dff);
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

Gdk::Cursor*
loop_cursor ()
{
	static Gdk::Cursor* c = 0;
	if (c) {
		return c;
	}
	const int        n = 26;
	cairo_surface_t* s = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, n, n);
	cairo_t*         cr = cairo_create (s);
	cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
	for (int pass = 0; pass < 2; ++pass) {
		/* white around, to be seen over any colour */
		set_color (cr, pass ? 0x000000ff : 0xffffffff);
		cairo_set_line_width (cr, pass ? 1.8 : 4.6);
		cairo_move_to (cr, 15, 4);
		cairo_line_to (cr, 20, 4);
		cairo_line_to (cr, 20, 22);
		cairo_line_to (cr, 15, 22);
		cairo_stroke (cr);
		cairo_arc (cr, 9, 13, 5, -.35 * M_PI, 1.35 * M_PI);
		cairo_stroke (cr);
		cairo_move_to (cr, 9.6, 5.2);
		cairo_line_to (cr, 12, 8.4);
		cairo_line_to (cr, 8.4, 10);
		cairo_stroke (cr);
	}
	cairo_destroy (cr);
	cairo_surface_flush (s);
	Glib::RefPtr<Gdk::Pixbuf> p = Gdk::Pixbuf::create (Gdk::COLORSPACE_RGB, true, 8, n, n);
	for (int y = 0; y < n; ++y) {
		uint32_t const* from = (uint32_t const*) (cairo_image_surface_get_data (s) + y * cairo_image_surface_get_stride (s));
		guint8*         to   = p->get_pixels () + y * p->get_rowstride ();
		for (int x = 0; x < n; ++x, to += 4) {
			const uint32_t v = from[x], a = v >> 24;
			for (int k = 0; k < 3; ++k) {
				to[k] = a ? std::min<uint32_t> (255, ((v >> (16 - 8 * k)) & 255) * 255 / a) : 0;
			}
			to[3] = a;
		}
	}
	cairo_surface_destroy (s);
	c = new Gdk::Cursor (Gdk::Display::get_default (), p, 20, 13);
	return c;
}

} // namespace Logic
