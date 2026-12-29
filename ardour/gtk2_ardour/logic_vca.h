/*
 * OpenLogic - VCA faders
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <memory>
#include <string>
#include <vector>

#include "ardour/vca.h"

#include "logic_widgets.h"

namespace ARDOUR {
	class Route;
	class Session;
}

namespace Logic {

/** A fader without sound that leads those of other channel strips. The folder
 * stacks have one of their own, which is hidden and is not one of these */
namespace Vcas {

typedef std::shared_ptr<ARDOUR::VCA> One;

std::vector<One> all (ARDOUR::Session&);
One              of (std::shared_ptr<ARDOUR::Route>);
/** @p v can be nothing */
void             assign (std::shared_ptr<ARDOUR::Route>, One v);
One              create (ARDOUR::Session&, std::vector<std::shared_ptr<ARDOUR::Route> > const&);
void             remove (ARDOUR::Session&, One);

} // namespace Vcas

class VcaStrip : public Area
{
public:
	VcaStrip ();
	~VcaStrip ();
	void set (Vcas::One, double fader, double mute, double name, double end, double db);
	Vcas::One vca () const { return _vca.lock (); }

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_button_release_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);
	bool on_scroll_event (GdkEventScroll*);

private:
	enum Part { Nothing, Fader, Mute, Solo, Name };
	Part at (double x, double y) const;
	void set_db (double);

	std::weak_ptr<ARDOUR::VCA> _vca;
	double                     _fader, _mute, _name, _db;
	Part                       _hover, _grab;
	double                     _grab_y, _grab_pos;
	size_t                     _state;
	std::unique_ptr<Gtk::Menu> _menu;
	sigc::connection           _timer;
};

} // namespace Logic
