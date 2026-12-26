/*
 * OpenLogic - menus of glass
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <functional>

#include <cairo.h>

typedef struct _GtkWidget GtkWidget;

namespace Logic {

/** All menus of the program are painted by us: dark glass, light glass for
 * those of the menu bar. To be called once, when GTK is ready. */
void install_menus ();

/** The picture of an alert grows at x, y of the screen until it is at its size,
 * and goes. It returns when it has ended, and then the real one is to be shown. */
void grow_alert (cairo_surface_t*, int x, int y);

/** Files dragged from another program: @p over with the place in @p canvas
 * while they pass above it, @p leave when they go. Windows itself only tells
 * when they are dropped, and that goes the usual way. */
void watch_files (GtkWidget* canvas, std::function<void (int, int)> over, std::function<void ()> leave);

} // namespace Logic
