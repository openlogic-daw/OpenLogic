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

typedef std::vector<std::string> Paths;
/** Files dragged from another program: @p over with the place in @p canvas, or
 * in @p side if the third is true, while they pass above them; @p leave when
 * they go. Windows itself only tells when they are dropped. What is dropped on
 * the canvas goes the usual way, and on the side to @p side_drop. */
void watch_files (GtkWidget* canvas, GtkWidget* side, std::function<void (int, int, bool, Paths const&)> over, std::function<void ()> leave, std::function<void (int, int, Paths const&)> side_drop);

} // namespace Logic
