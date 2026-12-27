/*
 * OpenLogic - painting in memory
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cairo.h>
#include <ydk/gdk.h>

#include "gtkmm2ext/visibility.h"

namespace Gtkmm2ext {

/** What an expose event draws, done in memory and given to the window at once
 * when it ends. Each shape and each word drawn straight on a window of Windows
 * is a trip to the system, and hundreds of them do not fit in a frame.
 *
 * It covers everything that is exposed: what is under it is not kept. */
class LIBGTKMM2EXT_API Painting
{
public:
	Painting (GdkWindow*, GdkRegion const*);
	~Painting ();

	/** with the coordinates of the window, clipped to what is exposed */
	cairo_t* cr () const { return _cr; }

private:
	Painting (Painting const&);
	GdkWindow*       _window;
	GdkRegion const* _region;
	GdkRectangle     _area;
	cairo_t*         _cr;
	bool             _direct;
};

} // namespace Gtkmm2ext
