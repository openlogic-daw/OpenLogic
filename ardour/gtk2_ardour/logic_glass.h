/*
 * OpenLogic - menus of glass
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

namespace Logic {

/** All menus of the program are painted by us: dark glass, light glass for
 * those of the menu bar. To be called once, when GTK is ready. */
void install_menus ();

} // namespace Logic
