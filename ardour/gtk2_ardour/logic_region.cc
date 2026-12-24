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

#include "ardour/session.h"
#include "ardour/tempo.h"

#include "canvas/container.h"

#include "editor.h"
#include "logic_region.h"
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
		int                 bar  = std::max (1, map->bbt_at (timepos_t (from)).bars);
		const double        end  = e.sample_to_pixel (to);
		int                 step = 1;
		while (v.size () < 4000) {
			const double x = rint (e.time_to_pixel_unrounded (timepos_t (map->quarters_at (BBT_Argument (bar, 1, 0)))));
			if (x > end) {
				break;
			}
			v.push_back (x);
			if (v.size () == 2 && v[1] - v[0] < 4) {
				/* the lines would fill the lane */
				step = std::max (2, (int) ceil (4 / std::max (.05, v[1] - v[0])));
				v.pop_back ();
				bar = ((bar - 1) / step) * step + 1;
				v.clear ();
				while (v.size () < 4000) {
					const double y = rint (e.time_to_pixel_unrounded (timepos_t (map->quarters_at (BBT_Argument (bar, 1, 0)))));
					if (y > end) {
						break;
					}
					v.push_back (y);
					bar += step;
				}
				break;
			}
			bar += step;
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

	/* the name stays visible while the start is scrolled out */
	const double tx  = (std::max (self.x0, 0.) - L) / s + 5;
	const double max = w - tx - 5 - (look.icon ? 20 : 0);
	if (max > 6 && h >= 12) {
		const std::string name = (look.recording ? "*" : "") + look.name;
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
	set_color (cr, sel ? 0x303030ff : 0x2a2a2aff);
	cairo_paint (cr);
	for (double b : bars) {
		const double x = b + self.x0;
		if (x >= d.x0 - 1 && x < d.x1) {
			fill_rect (cr, x, d.y0, 1, d.height (), 0x0a0a0aff);
		}
	}
	fill_rect (cr, d.x0, self.y1 - 1, d.width (), 1, 0x1d1d1dff);
	cairo_restore (cr);
	render_children (area, ctx);
}

} // namespace Logic
