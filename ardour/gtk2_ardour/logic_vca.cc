/*
 * OpenLogic - VCA faders
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "ardour/dB.h"
#include "ardour/gain_control.h"
#include "ardour/mute_control.h"
#include "ardour/route.h"
#include "ardour/session.h"
#include "ardour/solo_control.h"
#include "ardour/vca.h"
#include "ardour/vca_manager.h"

#include "logic_menus.h"
#include "logic_strip.h"
#include "logic_vca.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;

namespace Logic {

std::vector<Vcas::One>
Vcas::all (Session& s)
{
	std::vector<One> v;
	for (auto const& i : s.vca_manager ().vcas ()) {
		if (!i->presentation_info ().hidden ()) {
			v.push_back (i);
		}
	}
	std::sort (v.begin (), v.end (), [] (One const& a, One const& b) { return a->number () < b->number (); });
	return v;
}

Vcas::One
Vcas::of (std::shared_ptr<Route> r)
{
	for (auto const& v : all (r->session ())) {
		if (r->slaved_to (v)) {
			return v;
		}
	}
	return One ();
}

void
Vcas::assign (std::shared_ptr<Route> r, One v)
{
	One const now = of (r);
	if (now == v || r->is_singleton ()) {
		return;
	}
	if (now) {
		r->unassign (now);
	}
	if (v) {
		r->assign (v);
	}
	r->session ().set_dirty ();
}

Vcas::One
Vcas::create (Session& s, std::vector<std::shared_ptr<Route> > const& routes)
{
	std::vector<One> const have = all (s);
	std::string            name;
	int                    n = 1;
	do {
		name = string_compose ("VCA %1", n++);
	} while (std::any_of (have.begin (), have.end (), [&] (One const& v) { return v->name () == name; }));
	const VCAList made = s.vca_manager ().create_vca (1, name);
	if (made.empty ()) {
		return One ();
	}
	One v = made.front ();
	v->set_name (name);
	for (auto const& r : routes) {
		assign (r, v);
	}
	/* its slot is seen from now on */
	if (!StripParts::has (StripParts::Vca)) {
		StripParts::toggle (StripParts::Vca);
	}
	s.set_dirty ();
	return v;
}

void
Vcas::remove (Session& s, One v)
{
	for (auto const& r : held (s.get_routes ())) {
		if (r->slaved_to (v)) {
			r->unassign (v);
		}
	}
	s.vca_manager ().remove_vca (v);
	s.set_dirty ();
}

/* ---- its channel strip ---- */

static const double cap = Strip::cap_h, tall = Strip::fader_h;

VcaStrip::VcaStrip ()
	: Area (75, 400)
	, _fader (0)
	, _mute (0)
	, _name (0)
	, _db (0)
	, _hover (Nothing)
	, _grab (Nothing)
	, _grab_y (0)
	, _grab_pos (0)
	, _state (0)
{
	set_background (0x262626ff);
	_timer = Timers::super_rapid_connect ([this] () {
		Vcas::One v = _vca.lock ();
		if (!v) {
			return;
		}
		size_t h = 0;
		mix (h, v->gain_control ()->get_value ());
		mix (h, v->mute_control ()->muted_by_self ());
		mix (h, v->solo_control ()->self_soloed ());
		mix (h, v->name ());
		if (h != _state) {
			_state = h;
			queue_draw ();
		}
	});
}

VcaStrip::~VcaStrip ()
{
	_timer.disconnect ();
}

void
VcaStrip::set (Vcas::One v, double fader, double mute, double name, double end, double db)
{
	_vca   = v;
	_fader = fader;
	_mute  = mute;
	_name  = name;
	_db    = db;
	_state = 0;
	set_design_size (StripParts::wide () ? 104 : 75, end);
	queue_draw ();
}

VcaStrip::Part
VcaStrip::at (double x, double y) const
{
	const double w = design_width () - 1;
	if (y >= _fader && y < _fader + tall && fabs (x - w / 2) < 14) {
		return Fader;
	}
	if (y >= _mute && y < _mute + 21 && fabs (x - w / 2) < 32) {
		return x < w / 2 ? Mute : Solo;
	}
	return y >= _name ? Name : Nothing;
}

void
VcaStrip::paint (cairo_t* cr, double w, double)
{
	Vcas::One v = _vca.lock ();
	if (!v) {
		return;
	}
	const double c  = (w - 1) / 2;
	const double db = accurate_coefficient_to_dB (v->gain_control ()->get_value ());
	fill_rect (cr, w - 1, 0, 1, _name + 26, 0x141414ff);
	fill_rounded (cr, 5, _db + .5, w - 11, 20, 4, 0x141414ff);
	text (cr, db_text (db), c, _db + 10.5, 11.5, 0xe6e6e6ff, Center, 300, w - 12, Tabular);

	fill_rounded (cr, c - 1.5, _fader, 3, tall, 1.5, 0x0c0c0cff);
	for (double t = _fader + 17; t < _fader + tall - 17; t += 8) {
		fill_rect (cr, c - 13, t, 9, 1, 0x5b5b5bff);
	}
	const double cy = _fader + (1 - db_to_pos (db)) * (tall - cap), cx = c - 8.5;
	const bool   lit = _hover == Fader || _grab == Fader;
	for (int i = 5; i > 0; --i) {
		fill_rounded (cr, cx - i * .6, cy + 2 - i * .6, 17 + i * 1.2, cap + i * 1.2, 4 + i * .6, 0x00000020);
	}
	fill_rounded (cr, cx, cy, 17, cap, 4, lit ? 0x989898ff : 0x888888ff);
	for (double t = 3; t < cap; t += 4) {
		fill_rect (cr, cx, cy + t, 17, 1, 0x00000033);
	}
	fill_rect (cr, cx - 2, cy + 17, 21, 2, 0xffffffff);

	const bool m = v->mute_control ()->muted_by_self (), s = v->solo_control ()->self_soloed ();
	auto       button = [&] (double x, char const* t, Color fill, Part p) {
		fill_rounded (cr, x, _mute + .5, 30, 20, 4, fill);
		if (_hover == p) {
			fill_rounded (cr, x, _mute + .5, 30, 20, 4, 0xffffff1f);
		}
		text (cr, t, x + 15, _mute + 10.5, 12, 0xe6e6e6ff, Center, 400);
	};
	button (c - 31.5, "M", m ? 0x157183ff : 0x333333ff, Mute);
	button (c + 1.5, "S", s ? 0x947108ff : 0x333333ff, Solo);
	fill_rect (cr, 0, _name, w - 1, 26, 0x6b36b0ff);
	text (cr, v->name (), c, _name + 13, 12, 0xffffffff, Center, 300, w - 7);
}

void
VcaStrip::set_db (double db)
{
	if (Vcas::One v = _vca.lock ()) {
		v->gain_control ()->set_value (db <= -60 ? 0 : dB_to_coefficient (std::min (6., db)), Controllable::NoGroup);
	}
}

bool
VcaStrip::on_button_press_event (GdkEventButton* ev)
{
	Vcas::One v = _vca.lock ();
	if (!v) {
		return true;
	}
	const Part p = at (ev->x / scale (), ev->y / scale ());
	if (ev->button == 3) {
		Gtk::Menu* m = fresh (_menu);
		item (*m, _("Rename\u2026"), [this, v] () {
			ask (*this, _("Channel Strip Name"), v->name (), [v] (std::string const& n) {
				if (!n.empty ()) {
					v->set_name (n);
				}
			});
		});
		item (*m, _("Delete"), [v] () { Vcas::remove (v->session (), v); });
		m->popup (ev->button, ev->time);
		return true;
	}
	if (ev->button != 1) {
		return true;
	}
	if (ev->type == GDK_2BUTTON_PRESS) {
		if (p == Fader) {
			_grab = Nothing;
			set_db (0);
		} else if (p == Name) {
			ask (*this, _("Channel Strip Name"), v->name (), [v] (std::string const& n) {
				if (!n.empty ()) {
					v->set_name (n);
				}
			});
		}
		return true;
	}
	if (ev->type != GDK_BUTTON_PRESS) {
		return true;
	}
	if (p == Mute) {
		v->mute_control ()->set_value (v->mute_control ()->muted_by_self () ? 0 : 1, Controllable::NoGroup);
	} else if (p == Solo) {
		v->solo_control ()->set_value (v->solo_control ()->self_soloed () ? 0 : 1, Controllable::NoGroup);
	} else if (p == Fader) {
		_grab     = Fader;
		_grab_y   = ev->y / scale ();
		_grab_pos = db_to_pos (accurate_coefficient_to_dB (v->gain_control ()->get_value ()));
		v->gain_control ()->start_touch (Temporal::timepos_t (v->session ().transport_sample ()));
	}
	return true;
}

bool
VcaStrip::on_button_release_event (GdkEventButton*)
{
	Vcas::One v = _vca.lock ();
	if (_grab == Fader && v) {
		v->gain_control ()->stop_touch (Temporal::timepos_t (v->session ().transport_sample ()));
	}
	_grab = Nothing;
	queue_draw ();
	return true;
}

bool
VcaStrip::on_motion_notify_event (GdkEventMotion* ev)
{
	const double y = ev->y / scale ();
	if (_grab == Fader) {
		const double pos = std::max (0., std::min (1., _grab_pos - (y - _grab_y) / (tall - cap)));
		set_db (pos <= 0 ? -200 : pos_to_db (pos));
		return true;
	}
	const Part p = at (ev->x / scale (), y);
	if (p != _hover) {
		_hover = p;
		queue_draw ();
	}
	return false;
}

bool
VcaStrip::on_leave_notify_event (GdkEventCrossing*)
{
	_hover = Nothing;
	queue_draw ();
	return false;
}

bool
VcaStrip::on_scroll_event (GdkEventScroll*)
{
	return false; /* the Mixer scrolls */
}

} // namespace Logic
