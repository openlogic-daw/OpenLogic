/*
 * OpenLogic - the Pan knob of channel strips and track headers
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "gtkmm2ext/keyboard.h"

#include "ardour/automation_control.h"
#include "ardour/panner.h"
#include "ardour/panner_shell.h"
#include "ardour/route.h"
#include "ardour/session.h"

#include "logic_menus.h"
#include "logic_pan.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;
using Gtkmm2ext::Keyboard;

namespace Logic {

static char const* const balance    = "http://ardour.org/plugin/panner_balance";
static char const* const stereo_pan = "http://ardour.org/plugin/panner_2in2out";

static bool
is_stereo_pan (std::shared_ptr<Route> r)
{
	return r->panner_shell () && r->panner_shell ()->current_panner_uri () == stereo_pan && r->pan_width_control ();
}

/** Both ends have to stay inside, and the panner refuses what does not: the
 * width gives way to the position, and it is set in an order that is always valid */
static void
set_stereo (std::shared_ptr<Route> r, double position, double width)
{
	const double p    = std::min (1., std::max (0., position));
	const double room = std::max (0., 2 * std::min (p, 1 - p) - 1e-4);
	const double w    = std::copysign (std::min (fabs (width), room), width);

	std::shared_ptr<AutomationControl> c = r->pan_width_control ();
	if (fabs (w) < fabs (c->get_value ())) {
		c->set_value (w, Controllable::NoGroup);
	}
	r->pan_azimuth_control ()->set_value (p, Controllable::UseGroup);
	c->set_value (w, Controllable::NoGroup);
}

static void
set_position (std::shared_ptr<Route> r, double position, double width)
{
	if (is_stereo_pan (r)) {
		set_stereo (r, position, width);
	} else {
		r->pan_azimuth_control ()->set_value (std::min (1., std::max (0., position)), Controllable::UseGroup);
	}
}

/** the ring goes from -135 to 135 degrees, 0 is up */
static double
angle (double v)
{
	return (v - .5) * 1.5 * M_PI;
}

size_t
PanKnob::state (std::shared_ptr<Route> r)
{
	size_t h = 0;
	if (r->pan_azimuth_control ()) {
		const bool stereo = is_stereo_pan (r);
		mix (h, r->pan_azimuth_control ()->get_value ());
		mix (h, stereo);
		mix (h, stereo ? r->pan_width_control ()->get_value () : 0.);
	}
	return h;
}

void
PanKnob::paint (cairo_t* cr, std::shared_ptr<Route> r, double x, double y, double size, bool hover, std::string const& label) const
{
	const double v = r->pan_azimuth_control ()->get_value ();
	if (!is_stereo_pan (r)) {
		knob (cr, x, y, size, v, true, hover, label);
		return;
	}
	const double w = r->pan_width_control ()->get_value (), half = fabs (w) / 2;
	dial (cr, x, y, size, v, v - half, v + half, w < 0 ? 0xff9500ff : 0x45c868ff, hover, label);
	set_color (cr, 0xf2f2f2ff);
	cairo_set_line_width (cr, 2);
	for (double end : { v - half, v + half }) {
		const double a = angle (end), s = sin (a), c = -cos (a), m = size / 2;
		cairo_move_to (cr, x + m + s * m * .8, y + m + c * m * .8);
		cairo_line_to (cr, x + m + s * m, y + m + c * m);
		cairo_stroke (cr);
	}
}

bool
PanKnob::can_choose (std::shared_ptr<Route> r)
{
	std::shared_ptr<Panner> p = r->panner ();
	return p && p->in ().n_audio () == 2 && p->out ().n_audio () == 2;
}

void
PanKnob::kinds (Gtk::Menu& m, std::shared_ptr<Route> r)
{
	const bool stereo = is_stereo_pan (r);
	check_item (m, _("Stereo Pan"), stereo, [r] () {
		r->panner_shell ()->select_panner_by_uri (stereo_pan);
		if (is_stereo_pan (r)) {
			set_stereo (r, r->pan_azimuth_control ()->get_value (), 1);
		}
	});
	check_item (m, _("Balance"), !stereo, [r] () { r->panner_shell ()->select_panner_by_uri (balance); });
}

void
PanKnob::press (std::shared_ptr<Route> r, GdkEventButton* ev, double x, double y, double size)
{
	const bool stereo = is_stereo_pan (r);
	const double position = r->pan_azimuth_control ()->get_value ();
	const double width    = stereo ? r->pan_width_control ()->get_value () : 0;

	if (Keyboard::is_context_menu_event (ev)) {
		if (!can_choose (r)) {
			return;
		}
		Gtk::Menu* m = fresh (_menu);
		kinds (*m, r);
		m->popup (ev->button, ev->time);
		return;
	}
	if (ev->button != 1) {
		return;
	}
	if (ev->type == GDK_2BUTTON_PRESS || (ev->state & GDK_MOD1_MASK)) {
		release ();
		set_position (r, .5, width);
		return;
	}
	if (Keyboard::modifier_state_equals (ev->state, Keyboard::PrimaryModifier)) {
		if (stereo) {
			r->pan_width_control ()->set_value (-width, Controllable::NoGroup);
		}
		return;
	}

	_route    = r;
	_y        = y;
	_position = position;
	_width    = width;
	_control  = r->pan_azimuth_control ();
	if (stereo) {
		for (double end : { position - fabs (width) / 2, position + fabs (width) / 2 }) {
			const double a = angle (end), m = size * .45;
			if (hypot (x - sin (a) * m, y + cos (a) * m) < size * .16) {
				_control = r->pan_width_control ();
			}
		}
	}
	_control->start_touch (timepos_t (r->session ().transport_sample ()));
}

void
PanKnob::drag (double x, double y, bool fine)
{
	if (_control == _route->pan_width_control ()) {
		const double v = .5 + atan2 (x, -y) / (1.5 * M_PI);
		set_stereo (_route, _position, std::copysign (2 * fabs (std::min (1., std::max (0., v)) - _position), _width));
	} else {
		set_position (_route, _position + (_y - y) / 160 * (fine ? .15 : 1), _width);
	}
}

void
PanKnob::release ()
{
	if (_control) {
		_control->stop_touch (timepos_t (_route->session ().transport_sample ()));
	}
	_control.reset ();
	_route.reset ();
}

} // namespace Logic
