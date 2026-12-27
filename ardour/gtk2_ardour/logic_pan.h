/*
 * OpenLogic - the Pan knob of channel strips and track headers
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef __gtk_ardour_logic_pan_h__
#define __gtk_ardour_logic_pan_h__

#include <memory>
#include <string>

#include <ytkmm/menu.h>

namespace ARDOUR {
	class AutomationControl;
	class Route;
}

namespace Logic {

/** Balance, or Stereo Pan: two ends to drag, orange if left and right are
 * swapped. Coordinates are design pixels from the centre of the knob. */
class PanKnob
{
public:
	/** what is seen, to know when to paint it again */
	static size_t state (std::shared_ptr<ARDOUR::Route>);

	void paint (cairo_t*, std::shared_ptr<ARDOUR::Route>, double x, double y, double size, bool hover, std::string const& label = "") const;
	void press (std::shared_ptr<ARDOUR::Route>, GdkEventButton*, double x, double y, double size);
	void drag (double x, double y, bool fine);
	void release ();
	/** Stereo Pan or Balance: only what is stereo can choose */
	static bool can_choose (std::shared_ptr<ARDOUR::Route>);
	static void kinds (Gtk::Menu&, std::shared_ptr<ARDOUR::Route>);
	bool grabbed () const { return _control != 0; }

private:
	std::shared_ptr<ARDOUR::Route>             _route;
	std::shared_ptr<ARDOUR::AutomationControl> _control; ///< the one that is dragged
	double                                     _y = 0, _position = .5, _width = 0;
	std::unique_ptr<Gtk::Menu>                 _menu;
};

} // namespace Logic

#endif
