/*
 * OpenLogic - buses and sends
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <set>

#include "pbd/unwind.h"

#include "ardour/amp.h"
#include "ardour/automation_control.h"
#include "ardour/automation_list.h"
#include "ardour/gain_control.h"
#include "ardour/internal_send.h"
#include "ardour/io.h"
#include "ardour/pannable.h"
#include "ardour/panner_shell.h"
#include "ardour/port.h"
#include "ardour/audio_port.h"
#include "ardour/route.h"
#include "ardour/session.h"
#include "ardour/track.h"

#include "logic_buses.h"
#include "logic_dialogs.h"
#include "logic_menus.h"
#include "logic_stacks.h"
#include "logic_strip.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;

namespace Logic {
namespace Buses {

static std::string
prop (PBD::ID const& id, char const* name)
{
	return ARDOUR_UI::instance ()->gui_object_state->get_string (string_compose ("logic %1", id), name);
}

static void
set_prop (PBD::ID const& id, char const* name, std::string const& v)
{
	ARDOUR_UI::instance ()->gui_object_state->set_property (string_compose ("logic %1", id), name, v);
}

/* ---- numbers ---- */

/** a folder stack has no signal, so it does not listen to anything */
static bool
can_have_bus (std::shared_ptr<Route> r)
{
	return r && !r->is_singleton () && !r->is_auditioner () && !is_strip_track (r) && Stacks::kind (r) != Stacks::Folder;
}

static int
stored (std::shared_ptr<Route> r)
{
	const int n = atoi (prop (r->id (), X_("bus")).c_str ());
	return n >= 1 && n <= count ? n : 0;
}

static int
first_free (Session& s)
{
	std::set<int> used;
	for (auto const& r : held (s.get_routes ())) {
		if (can_have_bus (r)) {
			used.insert (stored (r));
		}
	}
	int n = 1;
	while (used.count (n)) {
		++n;
	}
	return n <= count ? n : 0;
}

int
free_number (Session& s)
{
	for (auto const& r : held (s.get_routes ())) {
		number (r);
	}
	return first_free (s);
}

void
set_number (std::shared_ptr<Route> r, int bus)
{
	set_prop (r->id (), X_("bus"), string_compose ("%1", bus));
}

int
number (std::shared_ptr<Route> r)
{
	if (!can_have_bus (r)) {
		return 0;
	}
	int n = stored (r);
	if (n) {
		return n;
	}
	/* a channel of an older project: the number of its name if it is free */
	Session& s = r->session ();
	int      k = 0;
	if (sscanf (r->name ().c_str (), "Aux %d", &k) != 1) {
		if (sscanf (r->name ().c_str (), "Bus %d", &k) != 1) {
			k = 0;
		}
	}
	if (k >= 1 && k <= count) {
		n = k;
		for (auto const& o : held (s.get_routes ())) {
			if (o != r && can_have_bus (o) && stored (o) == k) {
				n = 0;
			}
		}
	}
	if (!n) {
		n = first_free (s);
	}
	if (n) {
		set_prop (r->id (), X_("bus"), string_compose ("%1", n));
	}
	return n;
}

std::shared_ptr<Route>
aux (Session& s, int bus)
{
	for (auto const& r : held (s.get_routes ())) {
		if (bus > 0 && number (r) == bus) {
			return r;
		}
	}
	return std::shared_ptr<Route> ();
}

static bool _making = false;

bool
making ()
{
	return _making;
}

std::shared_ptr<Route>
need (Session& s, int bus)
{
	if (std::shared_ptr<Route> r = aux (s, bus)) {
		return r;
	}
	if (bus < 1 || bus > count || !s.writable () || s.actively_recording ()) {
		return std::shared_ptr<Route> ();
	}
	/* the selected channel strip stays the selected one */
	PBD::Unwinder<bool> uw (_making, true);
	RouteList made = s.new_audio_route (2, 2, std::shared_ptr<RouteGroup> (), 1, string_compose (_("Aux %1"), bus), PresentationInfo::AudioBus, PresentationInfo::max_order);
	if (made.empty ()) {
		return std::shared_ptr<Route> ();
	}
	std::shared_ptr<Route> r = made.front ();
	set_prop (r->id (), X_("bus"), string_compose ("%1", bus));
	set_prop (r->id (), X_("icon"), X_("perilla"));
	r->presentation_info ().set_color (0xa3a30fff);
	set_only_in_mixer (r, true);
	s.set_dirty ();
	return r;
}

std::shared_ptr<Route>
create (Session& s)
{
	/* those without a number take theirs first */
	for (auto const& r : held (s.get_routes ())) {
		number (r);
	}
	return need (s, first_free (s));
}

std::string
label (std::shared_ptr<Route> r)
{
	const int n = number (r);
	return n ? string_compose (_("Bus %1"), n) : r ? r->name () : std::string ();
}

std::string
long_label (std::shared_ptr<Route> r)
{
	return label (r) + " \u2192 " + r->name ();
}

bool
only_in_mixer (std::shared_ptr<Route> r)
{
	return r && !prop (r->id (), X_("mixer")).empty ();
}

void
set_only_in_mixer (std::shared_ptr<Route> r, bool yn)
{
	set_prop (r->id (), X_("mixer"), yn ? "1" : "");
	r->presentation_info ().set_hidden (yn);
}

void
menu (Gtk::Menu& m, std::shared_ptr<Route> from, std::shared_ptr<Route> now, std::function<void (int)> chosen)
{
	Session&                              s = from->session ();
	std::map<int, std::shared_ptr<Route>> taken;
	for (auto const& r : held (s.get_routes ())) {
		if (const int n = number (r)) {
			taken[n] = r;
		}
	}
	auto entry = [&] (Gtk::Menu& k, int n) {
		auto       i  = taken.find (n);
		const bool is = i != taken.end ();
		check_item (k, is ? long_label (i->second) : string_compose (_("Bus %1"), n), is && i->second == now, [chosen, n] () { chosen (n); });
		if (is && i->second != now && (i->second == from || i->second->feeds (from))) {
			k.items ().back ().set_sensitive (false);
		}
	};

	/* those that a stack uses are below its name */
	std::map<std::shared_ptr<Route>, std::vector<int>> stacks;
	std::set<int>                                      inside;
	for (auto const& t : taken) {
		std::shared_ptr<Route> p = Stacks::parent (t.second);
		std::shared_ptr<Route> k = Stacks::kind (t.second) == Stacks::Summing ? t.second : p;
		if (k) {
			stacks[k].push_back (t.first);
			inside.insert (t.first);
		}
	}
	for (auto const& k : stacks) {
		Gtk::Menu* sub = submenu (m, k.first->name ());
		for (int n : k.second) {
			entry (*sub, n);
		}
	}
	for (int n = 1; n <= 32; ++n) {
		if (!inside.count (n)) {
			entry (m, n);
		}
	}
	separator (m);
	for (int a = 33; a <= count; a += 32) {
		Gtk::Menu* sub = submenu (m, string_compose ("%1 - %2", a, a + 31));
		for (int n = a; n < a + 32; ++n) {
			if (!inside.count (n)) {
				entry (*sub, n);
			}
		}
	}
}

void
output_to (std::shared_ptr<Route> r, int bus)
{
	std::shared_ptr<Route> to = need (r->session (), bus);
	if (!to || to == r || to->feeds (r)) {
		return;
	}
	std::shared_ptr<IO> out = r->output (), in = to->input ();
	const uint32_t      n = in->n_ports ().n_audio (), have = out->n_ports ().n_audio ();
	if (!n || !have) {
		return;
	}
	out->disconnect ();
	for (uint32_t i = 0; i < std::max (n, have); ++i) {
		out->connect (out->audio (std::min (i, have - 1)), in->audio (std::min (i, n - 1))->name ());
	}
	r->session ().set_dirty ();
}

void
output_to_master (std::shared_ptr<Route> r)
{
	std::shared_ptr<Route> m = r->session ().master_out ();
	std::shared_ptr<IO>    o = r->output ();
	if (!m || m == r) {
		return;
	}
	o->disconnect ();
	const uint32_t n = m->input ()->n_ports ().n_audio (), have = o->n_ports ().n_audio ();
	for (uint32_t i = 0; n && have && i < std::max (n, have); ++i) {
		o->connect (o->audio (std::min (i, have - 1)), m->input ()->audio (std::min (i, n - 1))->name ());
	}
	r->session ().set_dirty ();
}

/* ---- sends ---- */

static int
slot (std::shared_ptr<Processor> p)
{
	const std::string s = prop (p->id (), X_("slot"));
	return s.empty () ? 1000 : atoi (s.c_str ());
}

Sends
sends (std::shared_ptr<Route> r)
{
	Sends v;
	for (uint32_t n = 0; r; ++n) {
		std::shared_ptr<Processor> p = r->nth_send (n);
		if (!p) {
			break;
		}
		v.push_back (p);
	}
	if (v.size () > 1) {
		std::stable_sort (v.begin (), v.end (), [] (std::shared_ptr<Processor> const& a, std::shared_ptr<Processor> const& b) { return slot (a) < slot (b); });
	}
	return v;
}

std::shared_ptr<Route>
target (std::shared_ptr<Processor> p)
{
	std::shared_ptr<InternalSend> i = std::dynamic_pointer_cast<InternalSend> (p);
	return i ? i->target_route () : std::shared_ptr<Route> ();
}

std::string
name (std::shared_ptr<Processor> p)
{
	std::shared_ptr<Route> t = target (p);
	return t ? label (t) : p->display_name ();
}

std::shared_ptr<GainControl>
level (std::shared_ptr<Processor> p)
{
	std::shared_ptr<Send> s = std::dynamic_pointer_cast<Send> (p);
	return s ? s->gain_control () : std::shared_ptr<GainControl> ();
}

std::shared_ptr<AutomationControl>
sounds (std::shared_ptr<Processor> p)
{
	std::shared_ptr<Send> s = std::dynamic_pointer_cast<Send> (p);
	return s ? s->enable_control () : std::shared_ptr<AutomationControl> ();
}

bool
is_on (std::shared_ptr<Processor> p)
{
	std::shared_ptr<Send> s = std::dynamic_pointer_cast<Send> (p);
	return p->enabled () && !(s && s->switched_off ());
}

bool
independent (std::shared_ptr<Processor> p)
{
	std::shared_ptr<Send> s = std::dynamic_pointer_cast<Send> (p);
	if (!s || !s->panner_shell ()) {
		return false;
	}
	/* the panner of a mono send may be its own only to stay in the centre */
	return prop (p->id (), X_("send")).empty () ? !s->panner_linked_to_route () : prop (p->id (), X_("own-pan")) == "1";
}

Mode
mode (std::shared_ptr<Processor> p)
{
	if (p->get_pre_fader ()) {
		return PreFader;
	}
	const std::string     m = prop (p->id (), X_("send"));
	std::shared_ptr<Send> s = std::dynamic_pointer_cast<Send> (p);
	/* one that comes from a patch does not have it written */
	return m == X_("fader") || (m.empty () && s && s->panner_shell () && s->panner_shell ()->bypassed ()) ? PostFader : PostPan;
}

std::shared_ptr<AutomationControl>
pan (std::shared_ptr<Processor> p)
{
	std::shared_ptr<Send> s = std::dynamic_pointer_cast<Send> (p);
	if (!independent (p) || !s->panner_shell ()->pannable ()) {
		return std::shared_ptr<AutomationControl> ();
	}
	return s->panner_shell ()->pannable ()->pan_azimuth_control;
}

/** before the fader, or after it and what is there */
static void
place (std::shared_ptr<Route> r, std::shared_ptr<Processor> p, bool pre)
{
	if (p->get_pre_fader () == pre) {
		return;
	}
	Route::ProcessorList order;
	r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
		std::shared_ptr<Processor> q = w.lock ();
		if (!q || !q->display_to_user () || q == p) {
			return;
		}
		if (pre && q == r->amp ()) {
			order.push_back (p);
		}
		order.push_back (q);
	});
	if (!pre) {
		order.push_back (p);
	}
	r->reorder_processors (order);
}

void
set_mode (std::shared_ptr<Route> r, std::shared_ptr<Processor> p, Mode m, bool own)
{
	std::shared_ptr<Send> s = std::dynamic_pointer_cast<Send> (p);
	if (!r || !s) {
		return;
	}
	const bool had = independent (p);
	place (r, p, m == PreFader);
	set_prop (p->id (), X_("send"), m == PreFader ? X_("pre") : m == PostFader ? X_("fader") : X_("pan"));
	set_prop (p->id (), X_("own-pan"), own ? "1" : "");

	std::shared_ptr<PannerShell> shell = s->panner_shell ();
	if (shell) {
		/* Post Pan goes with the Pan of the channel, the others are before it.
		 * A stereo signal passes as it is, and a mono one has to go to both
		 * sides: a panner of its own in the centre does that. */
		const bool with_channel = m == PostPan && !own;
		const bool as_it_is     = !own && !with_channel && s->input_streams ().n_audio () >= 2;
		s->set_panner_linked_to_route (with_channel);
		shell->set_bypassed (as_it_is);
		if (!with_channel && !(own && had) && shell->pannable ()) {
			std::shared_ptr<AutomationControl> c = shell->pannable ()->pan_azimuth_control;
			std::shared_ptr<AutomationControl> t = r->pan_azimuth_control ();
			if (c) {
				c->set_value (own && t ? t->get_value () : .5, Controllable::NoGroup);
			}
		}
	}
	r->session ().set_dirty ();
}

void
send_to (std::shared_ptr<Route> r, std::shared_ptr<Processor> old, int bus)
{
	std::shared_ptr<Route> to = need (r->session (), bus);
	if (!to || to == r || (old && target (old) == to)) {
		return;
	}
	const Sends before = sends (r);
	for (auto const& p : before) {
		if (target (p) == to) {
			notice (string_compose (_("This channel strip already sends to %1"), label (to)));
			return;
		}
	}
	/* every slot has its number, so that the new one goes where it was asked */
	int at = 0, next = 0;
	for (size_t i = 0; i < before.size (); ++i) {
		set_prop (before[i]->id (), X_("slot"), string_compose ("%1", i));
		at   = before[i] == old ? i : at;
		next = i + 1;
	}

	r->session ().add_internal_send (to, r->before_processor_for_placement (ARDOUR::PostFader), r);
	std::shared_ptr<Processor> p;
	for (auto const& q : sends (r)) {
		if (target (q) == to) {
			p = q;
		}
	}
	if (!p) {
		return;
	}
	set_prop (p->id (), X_("slot"), string_compose ("%1", old ? at : next));
	if (!old) {
		set_mode (r, p, PostPan, false);
		return;
	}
	const Mode                         m = mode (old);
	const bool                         o = independent (old);
	std::shared_ptr<AutomationControl> was = pan (old);
	const double                       v = was ? was->get_value () : .5;
	set_mode (r, p, m, o);
	if (std::shared_ptr<AutomationControl> c = pan (p)) {
		c->set_value (v, Controllable::NoGroup);
	}
	if (level (old)) {
		if (level (old)->alist () && !level (old)->alist ()->empty ()) {
			*level (p)->alist () = *level (old)->alist ();
		}
		level (p)->set_value (level (old)->get_value (), Controllable::NoGroup);
	}
	p->enable (old->enabled ());
	r->remove_processor (old);
}

void
copy_fader (std::shared_ptr<Route> r, std::shared_ptr<Processor> p)
{
	if (std::shared_ptr<GainControl> g = level (p)) {
		g->set_value (std::min (g->upper (), r->gain_control ()->get_value ()), Controllable::NoGroup);
	}
}

void
copy_pan (std::shared_ptr<Route> r, std::shared_ptr<Processor> p)
{
	std::shared_ptr<AutomationControl> c = pan (p), t = r->pan_azimuth_control ();
	if (c && t) {
		c->set_value (t->get_value (), Controllable::NoGroup);
	}
}

/* ---- Sends on Faders ---- */

static int _on_faders = 0, _last_on_faders = 0;

int
on_faders ()
{
	return _on_faders;
}

int
last_on_faders ()
{
	return _last_on_faders;
}

void
set_on_faders (int bus)
{
	_on_faders = bus;
	if (bus) {
		_last_on_faders = bus;
	}
}

bool
shows_send (std::shared_ptr<Route> r)
{
	return _on_faders && r && !r->is_singleton () && (is_strip_track (r) || Stacks::kind (r) != Stacks::None);
}

std::shared_ptr<Processor>
fader_send (std::shared_ptr<Route> r)
{
	if (shows_send (r)) {
		for (auto const& p : sends (r)) {
			std::shared_ptr<Route> t = target (p);
			if (t && number (t) == _on_faders) {
				return p;
			}
		}
	}
	return std::shared_ptr<Processor> ();
}

std::vector<int>
in_use (Session& s)
{
	std::set<int> v;
	for (auto const& r : held (s.get_routes ())) {
		for (auto const& p : sends (r)) {
			if (const int n = number (target (p))) {
				v.insert (n);
			}
		}
	}
	return std::vector<int> (v.begin (), v.end ());
}

} // namespace Buses
} // namespace Logic
