/*
 * OpenLogic - MIDI Transform and the commands of Logic for regions with notes,
 * tracks, locators, markers and automation at region borders
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <ytkmm/menu.h>

class Editor;

namespace Logic {

/** What acts on the notes of the selected regions */
namespace Transform {

/** the presets of MIDI Transform */
void presets (Gtk::Menu&, Editor&);
void delete_events (Gtk::Menu&, Editor&);

} // namespace Transform

namespace Commands {

void select_tracks (Gtk::Menu&, Editor&);
/** @param by 1 or -1: the cycle area goes on, or back, as much as it lasts */
void move_locators (Editor&, int by);
void name_tracks_by_region (Editor&);
void markers_from_regions (Editor&);
/** @param end the end of the selection instead of its start */
void go_to_selection (Editor&, bool end);
/** Volume and Pan get 1 or 2 points where the selected regions start and end */
void points_at_borders (Editor&, int points);

} // namespace Commands
} // namespace Logic
