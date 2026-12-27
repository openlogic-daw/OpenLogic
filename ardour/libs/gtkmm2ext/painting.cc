/*
 * OpenLogic - painting in memory
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>

#include <windows.h>
#include <cairo-win32.h>

#include "gtkmm2ext/painting.h"

using namespace Gtkmm2ext;

/* one for everybody, that only grows: to make one takes longer than to use it */
static cairo_surface_t* memory = 0;
static int              memory_w = 0;
static int              memory_h = 0;
static bool             in_use   = false;

Painting::Painting (GdkWindow* w, GdkRegion const* r)
	: _window (w)
	, _region (r)
	, _cr (0)
	, _direct (in_use)
{
	gdk_region_get_clipbox (_region, &_area);

	if (!_direct && (_area.width > memory_w || _area.height > memory_h)) {
		if (memory) {
			cairo_surface_destroy (memory);
		}
		memory_w = std::max (memory_w, (_area.width + 255) & ~255);
		memory_h = std::max (memory_h, (_area.height + 255) & ~255);
		memory   = cairo_win32_surface_create_with_dib (CAIRO_FORMAT_RGB24, memory_w, memory_h);
		if (cairo_surface_status (memory) != CAIRO_STATUS_SUCCESS) {
			cairo_surface_destroy (memory);
			memory   = 0;
			memory_w = memory_h = 0;
		}
	}
	cairo_surface_t* image = memory && !_direct ? cairo_win32_surface_get_image (memory) : 0;
	if (image) {
		in_use = true;
		/* the last one may be on its way to the window yet */
		GdiFlush ();
		_cr = cairo_create (image);
		cairo_translate (_cr, -_area.x, -_area.y);
	} else {
		_direct = true;
		_cr     = gdk_cairo_create (_window);
	}
	gdk_cairo_region (_cr, _region);
	cairo_clip (_cr);
}

Painting::~Painting ()
{
	cairo_destroy (_cr);
	if (_direct) {
		return;
	}
	cairo_surface_mark_dirty (memory);
	cairo_t* to = gdk_cairo_create (_window);
	gdk_cairo_region (to, _region);
	cairo_clip (to);
	cairo_set_operator (to, CAIRO_OPERATOR_SOURCE);
	cairo_set_source_surface (to, memory, _area.x, _area.y);
	cairo_pattern_set_filter (cairo_get_source (to), CAIRO_FILTER_NEAREST);
	cairo_paint (to);
	cairo_destroy (to);
	in_use = false;
}
