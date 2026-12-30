/*
 * OpenLogic - the pointers of the Tracks area
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstring>
#include <vector>

#include <cairo/cairo.h>

#include <windows.h>

#include <ydkmm/display.h>
#include <ydkmm/pixbuf.h>

#include "logic_cursors.h"
#include "logic_widgets.h"

namespace Logic {

/* drawing: only cairo */

static const int cursor_size = 32; ///< the point is at the centre, but for the arrow

static void
grey (cairo_t* cr, double v)
{
	cairo_set_source_rgb (cr, v, v, v);
}

/** a triangle that points to @p dx, @p dy, with its tip there */
static void
tip (cairo_t* cr, double x, double y, int dx, int dy)
{
	const double l = 5, h = 3;
	cairo_move_to (cr, x, y);
	cairo_line_to (cr, x - dx * l - dy * h, y - dy * l - dx * h);
	cairo_line_to (cr, x - dx * l + dy * h, y - dy * l + dx * h);
	cairo_close_path (cr);
}

/** @p way: 1, the right edge of a region; -1, the left one */
static void
bracket (cairo_t* cr, double x, int way)
{
	cairo_move_to (cr, x - 2.5 * way, -7);
	cairo_line_to (cr, x, -7);
	cairo_line_to (cr, x, 7);
	cairo_line_to (cr, x - 2.5 * way, 7);
}

static void
draw_shape (cairo_t* cr, CursorShape shape)
{
	cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);

	if (shape == HandCursor) {
		/* the outline of the open hand, and then its inside */
		static const double fingers[5][4] = {
			{ -4.6, 1.5, -6.0, -4.2 },
			{ -1.7, 0, -2.2, -6.9 },
			{ 1.3, 0, 1.6, -6.9 },
			{ 4.1, 1, 5.3, -4.9 },
			{ -4.2, 5, -7.4, 1.6 },
		};
		for (int pass = 0; pass < 2; ++pass) {
			grey (cr, pass);
			cairo_set_line_width (cr, pass ? 2 : 4.2);
			for (auto const& f : fingers) {
				cairo_move_to (cr, f[0], f[1]);
				cairo_line_to (cr, f[2], f[3]);
			}
			cairo_stroke (cr);
			cairo_move_to (cr, -4.4, 1.2);
			cairo_line_to (cr, 4.2, 1.2);
			cairo_curve_to (cr, 4.6, 4.5, 3.8, 6.6, 2.6, 8);
			cairo_line_to (cr, -2, 8);
			cairo_curve_to (cr, -3.4, 7.2, -4.4, 6, -4.6, 4.6);
			cairo_close_path (cr);
			cairo_fill_preserve (cr);
			cairo_stroke (cr);
		}
		return;
	}

	for (int pass = 0; pass < 2; ++pass) {
		/* white around, to be seen over any colour */
		grey (cr, pass ? 0 : 1);
		const double wide = pass ? 0 : 2.4;
		const int    way  = shape == TrimLeftCursor || shape == StretchLeftCursor ? -1 : 1;
		switch (shape) {
			case TrimLeftCursor:
			case TrimRightCursor:
				bracket (cr, way, way);
				cairo_set_line_width (cr, 2 + wide);
				cairo_stroke (cr);
				tip (cr, -10.5, 0, -1, 0);
				tip (cr, 10.5, 0, 1, 0);
				break;
			case LoopCursor:
				bracket (cr, 0, 1);
				cairo_set_line_width (cr, 2 + wide);
				cairo_stroke (cr);
				cairo_arc (cr, 8.2, .4, 4, -.95 * M_PI, .55 * M_PI);
				cairo_stroke (cr);
				cairo_move_to (cr, 9.6, 1.8);
				cairo_line_to (cr, 6.6, 4.4);
				cairo_line_to (cr, 9.8, 7);
				cairo_close_path (cr);
				break;
			case StretchLeftCursor:
			case StretchRightCursor:
				bracket (cr, way, way);
				cairo_set_line_width (cr, 2 + wide);
				cairo_stroke (cr);
				for (int side = -1; side <= 1; side += 2) {
					for (int i = 0; i < 3; ++i) {
						const double x = way + side * (3.5 + i * 2), h = i == 1 ? 3.6 : 2;
						if (side != way && !i) {
							continue; /* the serifs of the bracket are there */
						}
						cairo_move_to (cr, x, -h);
						cairo_line_to (cr, x, h);
					}
				}
				cairo_set_line_width (cr, 1 + wide);
				cairo_stroke (cr);
				break;
			case RowCursor:
				cairo_move_to (cr, -5.5, 0);
				cairo_line_to (cr, 5.5, 0);
				cairo_set_line_width (cr, 2 + wide);
				cairo_stroke (cr);
				tip (cr, 0, -9.5, 0, -1);
				tip (cr, 0, 9.5, 0, 1);
				break;
			case FadeInCursor:
			case FadeOutCursor: {
				/* the curve of the fade, and below it that it goes sideways */
				const int up = shape == FadeInCursor ? 1 : -1;
				cairo_move_to (cr, -6 * up, 2);
				cairo_curve_to (cr, -5 * up, -4, -1 * up, -7, 6 * up, -7);
				cairo_set_line_width (cr, 2 + wide);
				cairo_stroke (cr);
				tip (cr, -8, 7, -1, 0);
				tip (cr, 8, 7, 1, 0);
				break;
			}
			case SidewaysCursor:
				tip (cr, -9, 0, -1, 0);
				tip (cr, 9, 0, 1, 0);
				break;
			default:
				break;
		}
		if (!pass) {
			cairo_set_line_width (cr, wide);
			cairo_fill_preserve (cr);
			cairo_stroke (cr);
		} else {
			cairo_fill (cr);
		}
	}
}

static void
draw_plus (cairo_t* cr, double x, double y)
{
	cairo_arc (cr, x, y, 7.2, 0, 2 * M_PI);
	cairo_set_source_rgb (cr, .06, .67, .33);
	cairo_fill (cr);
	grey (cr, 1);
	cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_line_width (cr, 1.7);
	cairo_move_to (cr, x - 3.4, y);
	cairo_line_to (cr, x + 3.4, y);
	cairo_move_to (cr, x, y - 3.4);
	cairo_line_to (cr, x, y + 3.4);
	cairo_stroke (cr);
}

/* end of the drawing */

/** the arrow of Windows, whichever it is, at the corner of @p s */
static void
system_arrow (cairo_surface_t* s)
{
	const int  w = cairo_image_surface_get_width (s), h = cairo_image_surface_get_height (s);
	BITMAPINFO i;
	memset (&i, 0, sizeof (i));
	i.bmiHeader.biSize     = sizeof (i.bmiHeader);
	i.bmiHeader.biWidth    = w;
	i.bmiHeader.biHeight   = -h;
	i.bmiHeader.biPlanes   = 1;
	i.bmiHeader.biBitCount = 32;
	void*    bits = 0;
	HDC      dc   = CreateCompatibleDC (0);
	HBITMAP  bmp  = CreateDIBSection (dc, &i, DIB_RGB_COLORS, &bits, 0, 0);
	HGDIOBJ  old  = SelectObject (dc, bmp);
	HCURSOR  c    = LoadCursor (0, IDC_ARROW);
	ICONINFO info;
	int      hx = 0, hy = 0;
	if (GetIconInfo (c, &info)) {
		hx = info.xHotspot;
		hy = info.yHotspot;
		DeleteObject (info.hbmMask);
		if (info.hbmColor) {
			DeleteObject (info.hbmColor);
		}
	}
	/* over black and over white: from both comes how much it covers */
	std::vector<uint32_t> on[2];
	for (int k = 0; k < 2; ++k) {
		std::fill ((uint32_t*) bits, (uint32_t*) bits + w * h, k ? 0xffffff : 0);
		DrawIconEx (dc, 1 - hx, 1 - hy, c, 0, 0, 0, 0, DI_NORMAL);
		GdiFlush ();
		on[k].assign ((uint32_t*) bits, (uint32_t*) bits + w * h);
	}
	SelectObject (dc, old);
	DeleteObject (bmp);
	DeleteDC (dc);

	cairo_surface_flush (s);
	uint8_t* to = cairo_image_surface_get_data (s);
	for (int y = 0; y < h; ++y, to += cairo_image_surface_get_stride (s)) {
		for (int x = 0; x < w; ++x) {
			const uint32_t b = on[0][y * w + x] & 0xffffff, v = on[1][y * w + x] & 0xffffff;
			const int      a = 255 - std::max (0, (int) ((v >> 8) & 255) - (int) ((b >> 8) & 255));
			((uint32_t*) to)[x] = (uint32_t) a << 24 | (a ? b : 0);
		}
	}
	cairo_surface_mark_dirty (s);
}

Gdk::Cursor*
make_cursor (CursorShape shape)
{
	const double     z    = std::max (1., scale ());
	const bool       copy = shape == CopyCursor;
	const int        n    = copy ? std::max<int> (ceil (cursor_size * z), GetSystemMetrics (SM_CYCURSOR) + 16) : ceil (cursor_size * z);
	cairo_surface_t* s    = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, n, n);
	if (copy) {
		system_arrow (s);
	}
	cairo_t* cr = cairo_create (s);
	cairo_scale (cr, z, z);
	if (copy) {
		draw_plus (cr, 11, 26 - 2);
	} else {
		cairo_translate (cr, cursor_size / 2, cursor_size / 2);
		draw_shape (cr, shape);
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
	const int at = copy ? 1 : (int) rint (cursor_size * z / 2);
	return new Gdk::Cursor (Gdk::Display::get_default (), p, at, at);
}

Gdk::Cursor*
cursor (CursorShape shape)
{
	static Gdk::Cursor* all[CursorShapes];
	if (!all[shape]) {
		all[shape] = make_cursor (shape);
	}
	return all[shape];
}

} // namespace Logic
