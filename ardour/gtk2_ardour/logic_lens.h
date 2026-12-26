/*
 * OpenLogic - the picture of a piece of glass
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cairo.h>

namespace Logic {

struct Glass {
	int              w, h;
	cairo_surface_t* s;
	~Glass () { cairo_surface_destroy (s); }
};

/** what is on the screen, seen through glass */
Glass* make_glass (int x, int y, int w, int h, bool light);

} // namespace Logic
