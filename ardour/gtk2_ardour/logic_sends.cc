/*
 * OpenLogic - sends and buses of the Mixer
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cstdlib>
#include <set>

#include "ardour/amp.h"
#include "ardour/automation_control.h"
#include "ardour/gain_control.h"
#include "ardour/internal_send.h"
#include "ardour/io.h"
#include "ardour/pannable.h"
#include "ardour/panner_shell.h"
#include "ardour/route.h"
#include "ardour/send.h"
#include "ardour/session.h"
#include "ardour/track.h"

#include "logic_menus.h"
#include "logic_sends.h"
#include "logic_stacks.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;

namespace Logic {

/* ---- buses ---- */

namespace Buses {

static std::string
key (std::shared_ptr<Route> r)
{
	return string_compose ("logic %1", r->id ());
}

/** a folder stack has no signal */
static bool
is_bus (std::shared_ptr<Route> r)
{
	return !std::dynamic_pointer_cast<Track> (r) && !r->is_singleton () && !r->is_auditioner () && !r->is_foldbackbus () && Stacks::kind (r) != Stacks::Folder;
}

static int
stored (std::shared_ptr<Route> r)
{
	const int n = atoi (ARDOUR_UI::instance ()->gui_object_state->get_string (key (r), X_("bus")).c_str ());
	return n > 0 && n <= count ? n : 0;
}

Map
all (Session& s)
{
	Map                                 m;
	std::vector<std::shared_ptr<Route>> rest;
	for (auto const& r : held (s.get_routes ())) {
		if (!is_bus (r)) {
			continue;
		}
		const int n = stored (r);
		if (!n || !m.insert (std::make_pair (n, r)).second) {
			rest.push_back (r);
		}
	}
	/* in the order they were made, so that it is the same every time */
	std::sort (rest.begin (), rest.end (), [] (std::shared_ptr<Route> const& a, std::shared_ptr<Route> const& b) { return a->id () < b->id (); });
	int n = 1;
	for (auto const& r : rest) {
		while (m.count (n)) {
			++n;
		}
		if (n > count) {
			break;
		}
		m[n] = r;
		ARDOUR_UI::instance ()->gui_object_state->set_property (key (r), X_("bus"), string_compose ("%1", n));
	}
	return m;
}

int
number (std::shared_ptr<Route> r)
{
	if (!r || !is_bus (r)) {
		return 0;
	}
	if (const int n = stored (r)) {
		return n;
	}
	all (r->session ());
	return stored (r);
}

std::string
name (int n)
{
	return string_compose (_("Bus %1"), n);
}

std::shared_ptr<Route>
create (Session& s, int number)
{
	if (!s.writable () || s.actively_recording ()) {
		return std::shared_ptr<Route> ();
	}
	int n = 1;
	while (s.route_by_name (string_compose (_("Aux %1"), n))) {
		++n;
	}
	RouteList made = s.new_audio_route (2, 2, std::shared_ptr<RouteGroup> (), 1, string_compose (_("Aux %1"), n), PresentationInfo::AudioBus, PresentationInfo::max_order);
	if (made.empty ()) {
		return std::shared_ptr<Route> ();
	}
	std::shared_ptr<Route> r = made.front ();
	r->presentation_info ().set_color (0xe6a02eff);
	ARDOUR_UI::instance ()->gui_object_state->set_property (key (r), X_("bus"), string_compose ("%1", number));
	s.set_dirty ();
	return r;
}

/** the names of the user can have underscores */
static void
literal (Gtk::Menu& m)
{
	if (Gtk::MenuItem* i = dynamic_cast<Gtk::MenuItem*> (&m.items ().back ())) {
		i->set_use_underline (false);
	}
}

void
menu (Gtk::Menu& m, Session& s, std::shared_ptr<Route> now, std::function<bool (std::shared_ptr<Route>)> usable, std::function<void (std::shared_ptr<Route>)> chosen)
{
	const Map  used = all (s);
	const bool can  = s.writable () && !s.actively_recording ();
	Session*   sp   = &s;
	auto       put  = [&] (Gtk::Menu& to, int n) {
		Map::const_iterator i = used.find (n);
		if (i == used.end ()) {
			item (to, name (n), [sp, n, chosen] () {
				if (std::shared_ptr<Route> r = create (*sp, n)) {
					chosen (r);
				}
			}, can);
			return;
		}
		std::weak_ptr<Route> w (i->second);
		const bool           on = i->second == now;
		check_item (to, name (n) + " \u2192 " + i->second->name (), on, [w, chosen, on] () {
			std::shared_ptr<Route> r = w.lock ();
			if (r && !on) {
				chosen (r);
			}
		});
		literal (to);
		to.items ().back ().set_sensitive (on || usable (i->second));
	};
	for (int n = 1; n <= 32; ++n) {
		put (m, n);
	}
	separator (m);
	for (int from = 33; from <= count; from += 32) {
		Gtk::Menu* g = submenu (m, string_compose ("%1 \u2013 %2", from, from + 31));
		for (int n = from; n < from + 32; ++n) {
			put (*g, n);
		}
	}
}

void
set_output (std::vector<std::shared_ptr<Route>> const& l, std::shared_ptr<Route> to)
{
	for (auto const& r : l) {
		if (r == to || r->is_singleton () || (to && to->feeds (r))) {
			continue;
		}
		/* a subtrack of a summing stack plays through it: with another output it leaves */
		std::shared_ptr<Route> stack = Stacks::parent (r);
		if (stack && stack != to && Stacks::kind (stack) == Stacks::Summing) {
			Stacks::remove (r);
		}
		if (to) {
			Stacks::route_into (r, to);
		} else {
			r->output ()->disconnect ();
		}
		r->session ().set_dirty ();
	}
}

} // namespace Buses

/* ---- sends ---- */

namespace Sends {

static bool
before_fader (std::shared_ptr<Route> r, std::shared_ptr<Processor> p)
{
	bool fader = false, before = false;
	r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
		std::shared_ptr<Processor> q = w.lock ();
		if (q == r->amp ()) {
			fader = true;
		} else if (q == p) {
			before = !fader;
		}
	});
	return before;
}

bool
independent (std::shared_ptr<Send> s)
{
	return s->panner_shell () && !s->panner_linked_to_route ();
}

Tap
tap (std::shared_ptr<Route> r, std::shared_ptr<Send> s)
{
	if (before_fader (r, s)) {
		return PreFader;
	}
	return independent (s) || (s->panner_shell () && s->panner_shell ()->bypassed ()) ? PostFader : PostPan;
}

void
set (std::shared_ptr<Route> r, std::shared_ptr<Send> s, Tap t, bool own)
{
	if (own && t == PostPan) {
		t = PostFader;
	}
	if (s->panner_shell ()) {
		s->set_panner_linked_to_route (!own);
		s->panner_shell ()->set_bypassed (!own && t != PostPan);
	}

	const bool pre = t == PreFader;
	if (pre != before_fader (r, s)) {
		/* only what the user can see goes in the list, the rest follows */
		Route::ProcessorList order;
		r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
			std::shared_ptr<Processor> p = w.lock ();
			if (!p || !p->display_to_user () || p == s) {
				return;
			}
			if (pre && p == r->amp ()) {
				order.push_back (s);
			}
			order.push_back (p);
		});
		if (!pre) {
			order.push_back (s);
		}
		r->reorder_processors (order);
	}
	r->session ().set_dirty ();
}

void
connect (std::shared_ptr<Route> from, std::shared_ptr<Route> bus, std::shared_ptr<Processor> old)
{
	if (from == bus || from->internal_send_for (bus)) {
		return; /* Ardour has one send per bus */
	}
	Tap    t     = PostPan;
	bool   own   = false, on = true;
	double level = 0;
	if (std::shared_ptr<Send> o = std::dynamic_pointer_cast<Send> (old)) {
		t     = tap (from, o);
		own   = independent (o);
		on    = o->enabled ();
		level = o->gain_control ()->get_value ();
	}
	if (old) {
		from->remove_processor (old);
	}
	from->session ().add_internal_send (bus, std::shared_ptr<Processor> (), from);
	std::shared_ptr<Send> s = from->internal_send_for (bus);
	if (!s) {
		return;
	}
	set (from, s, t, own);
	s->gain_control ()->set_value (level, Controllable::NoGroup);
	if (!on) {
		s->enable (false);
	}
}

std::shared_ptr<AutomationControl>
pan (std::shared_ptr<Send> s)
{
	if (!s || !independent (s) || !s->panner_shell ()->panner () || !s->panner_shell ()->unlinked_pannable ()) {
		return std::shared_ptr<AutomationControl> ();
	}
	return s->panner_shell ()->unlinked_pannable ()->pan_azimuth_control;
}

void
copy_fader (std::shared_ptr<Route> r, std::shared_ptr<Send> s)
{
	s->gain_control ()->set_value (r->gain_control ()->get_value (), Controllable::NoGroup);
}

void
copy_pan (std::shared_ptr<Route> r, std::shared_ptr<Send> s)
{
	std::shared_ptr<AutomationControl> to = pan (s);
	if (to && r->pan_azimuth_control ()) {
		to->set_value (r->pan_azimuth_control ()->get_value (), Controllable::NoGroup);
	}
}

uint32_t
color (Tap t, bool own)
{
	return own ? 0xe8c33aff : t == PostPan ? 0x45c868ff : 0x3d9bf0ff;
}

/* ---- sends on faders ---- */

static std::weak_ptr<Route> _on_faders;

std::shared_ptr<Route>
on_faders ()
{
	return _on_faders.lock ();
}

void
set_on_faders (std::shared_ptr<Route> r)
{
	_on_faders = r;
}

Buses::Map
used (Session& s)
{
	std::set<std::shared_ptr<Route>> to;
	for (auto const& r : held (s.get_tracks ())) {
		for (uint32_t n = 0;; ++n) {
			std::shared_ptr<Processor> p = r->nth_send (n);
			if (!p) {
				break;
			}
			if (std::shared_ptr<InternalSend> i = std::dynamic_pointer_cast<InternalSend> (p)) {
				to.insert (i->target_route ());
			}
		}
	}
	Buses::Map m;
	for (auto const& b : Buses::all (s)) {
		if (to.count (b.second)) {
			m.insert (b);
		}
	}
	return m;
}

} // namespace Sends
} // namespace Logic
