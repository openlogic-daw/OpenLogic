/*
 * OpenLogic - menus of the menu bar, of the tracks and of the regions
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <functional>
#include <memory>
#include <vector>

#include <ytkmm/menu.h>
#include <ytkmm/menubar.h>

namespace ARDOUR {
	class Route;
}

class Editor;
class RouteTimeAxisView;

namespace Logic {

/** The menus have the items of Logic with its names. What Ardour can do
 * besides is in a submenu "More" at the end. */
class Menus
{
public:
	/** a menu bar that takes the menus of @p ardour as its "More" submenus */
	static Gtk::MenuBar* bar (Gtk::MenuBar& ardour);

	/** @p more is the original menu, without owner */
	static void track (Editor&, RouteTimeAxisView&, Gtk::Menu* more);
	static void region (Editor&, Gtk::Menu* more);
	/** where a track has no region */
	static void empty (Editor&, Gtk::Menu* more);
	/** below the last header */
	static void below_headers (Editor&);

	static void rename_track (Editor&);
	static void screenset (int);
	static void duplicate_tracks (Editor&, bool content);

	static void edit (Gtk::Menu&);
	static void count_in_items (Gtk::Menu&);

private:
	static void select_tracks (std::function<bool (std::shared_ptr<ARDOUR::Route> const&)>);
	static void separate_events (int by);
	static void hide_unselected ();
	static bool any_hidden ();
	static void unhide_all ();
	static void move_locators (int by);
	static void automation_items (Gtk::Menu&);
	static void remove_redundant_points ();
	static void file (Gtk::Menu&);
	static void tracks (Gtk::Menu&);
	static void navigate (Gtk::Menu&);
	static void record (Gtk::Menu&);
	static void mix (Gtk::Menu&);
	static void view (Gtk::Menu&);
	static void window (Gtk::Menu&);
	static void screensets (Gtk::Menu&);
	static void help (Gtk::Menu&);
	static void create_items (Gtk::Menu&);
	static void select_and_remove_unused (Editor&);
};

} // namespace Logic
