/*
 * OpenLogic - new versions
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <string>

namespace Logic {

/** The program is ready: from here on it looks once a day for a new version, if
 * it was installed and it is on in Settings */
void begin_updates ();

/** Check for Updates: now, and it says what it finds */
void check_for_updates ();

/** The last thing that the program does: if Restart and Update was chosen, the
 * installer starts */
void install_update ();

/** a project comes from another OpenLogic that was started with it */
void listen_for_projects ();
/** @return true if the window belongs to an OpenLogic and got the path */
bool send_project (void* window, std::string const& path);

} // namespace Logic
