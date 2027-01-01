/*
 * OpenLogic - top bar of the main window, which replaces the caption
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <string>

#include "logic_widgets.h"

namespace Gtk {
	class Window;
}

namespace Logic {

bool is_maximized (Gtk::Window&);

/** Part of the top bar that is not a menu: moves the window when dragged, and
 * has the buttons of the window, the name of the project before them, or nothing */
class Caption : public Area
{
public:
	Skin skin () const { return NoSkin; }
	enum What { Buttons, Title, Space };
	Caption (What);
	void set_title (std::string const&);
	/** an asterisk before the name, as in Windows */
	void set_unsaved (bool);

protected:
	void on_realize ();
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_button_release_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);

private:
	int button_at (double x, double y) const;
	Gtk::Window* window ();
	void look_changed (std::string const&);

	What        _what;
	std::string _title;
	int         _over; ///< which button, or -1
	bool        _unsaved;
	int         _pressed;
};

/** Remove the caption of the system; the borders keep working */
void remove_caption (Gtk::Window&);
/** its height, that is now part of the window */
int removed_caption (Gtk::Window&);

} // namespace Logic
