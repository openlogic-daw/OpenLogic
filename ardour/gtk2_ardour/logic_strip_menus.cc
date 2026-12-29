/*
 * OpenLogic - channel strip: the menus of its slots
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <functional>

#include "ardour/audio_port.h"
#include "ardour/audioengine.h"
#include "ardour/automation_list.h"
#include "ardour/bundle.h"
#include "ardour/gain_control.h"
#include "ardour/io.h"
#include "ardour/mute_control.h"
#include "ardour/plugin_insert.h"
#include "ardour/plugin_manager.h"
#include "ardour/route.h"
#include "ardour/route_group.h"
#include "ardour/send.h"
#include "ardour/session.h"

#include "logic_plugins.h"
#include "logic_buses.h"
#include "logic_dialogs.h"
#include "logic_library.h"
#include "logic_menus.h"
#include "logic_stacks.h"
#include "logic_strip.h"
#include "logic_vca.h"
#include "mixer_strip.h"
#include "processor_box.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;

namespace Logic {

/* ---- sends ---- */

void
Strip::send_menu (std::shared_ptr<Processor> p)
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return;
	}
	Gtk::Menu*             m    = fresh (_menu);
	std::shared_ptr<Route> to   = p ? Buses::target (p) : std::shared_ptr<Route> ();
	const Buses::Mode      now  = p ? Buses::mode (p) : Buses::PostPan;
	const bool             own  = p && Buses::independent (p);
	if (p) {
		check_item (*m, to ? Buses::long_label (to) : p->display_name (), true, [] () {});
		separator (*m);
	}
	check_item (*m, _("Independent Pan"), own, [r, p, now, own] () { Buses::set_mode (r, p, now, !own); });
	m->items ().back ().set_sensitive ((bool) p);
	separator (*m);
	static struct {
		char const* name;
		Buses::Mode mode;
	} const modes[] = { { N_("Post Pan"), Buses::PostPan }, { N_("Post Fader"), Buses::PostFader }, { N_("Pre Fader"), Buses::PreFader } };
	for (auto const& k : modes) {
		const Buses::Mode n = k.mode;
		check_item (*m, _(k.name), p && n == now, [r, p, n, own] () { Buses::set_mode (r, p, n, own); });
		m->items ().back ().set_sensitive ((bool) p);
	}
	separator (*m);
	check_item (*m, _("No Send"), !p, [r, p] () {
		if (p) {
			r->remove_processor (p);
		}
	});
	separator (*m);
	Buses::menu (*submenu (*m, _("Bus")), r, to, [r, p] (int n) { Buses::send_to (r, p, n); });
	if (p) {
		separator (*m);
		item (*m, _("Copy Fader to Send"), [r, p] () { Buses::copy_fader (r, p); });
		item (*m, _("Copy Pan to Send"), [r, p] () { Buses::copy_pan (r, p); }, own);
	}
	m->popup (1, gtk_get_current_event_time ());
}

/* ---- inputs and outputs ---- */

/** "out 1+2" is "Output 1-2" in Logic */
static std::string
bundle_name (std::string n)
{
	if (n.find ("system:") == 0) {
		n.erase (0, 7);
	}
	for (auto const& w : { std::make_pair (std::string ("in "), std::string ("Input ")), std::make_pair (std::string ("out "), std::string ("Output ")) }) {
		if (n.find (w.first) == 0) {
			n = w.second + n.substr (w.first.size ());
			std::replace (n.begin (), n.end (), '+', '-');
		}
	}
	return n;
}

static void
leave_device (std::shared_ptr<IO> io)
{
	for (uint32_t i = 0; i < io->n_ports ().n_audio (); ++i) {
		std::shared_ptr<Port>    p = io->audio (i);
		std::vector<std::string> to;
		p->get_connections (to);
		for (auto const& c : to) {
			if (AudioEngine::instance ()->port_is_physical (c)) {
				io->disconnect (p, c);
			}
		}
	}
}

/** what the device has, for as many channels as @p io */
static bool
device_items (Gtk::Menu& m, Session& s, std::shared_ptr<IO> io, bool input)
{
	bool             any = false;
	const BundleList now = io->bundles_connected ();
	for (auto const& b : *s.bundles ()) {
		if (b->ports_are_outputs () != input || b->nchannels ().n_audio () != io->n_ports ().n_audio () || !b->nchannels ().n_audio ()) {
			continue;
		}
		const bool on = std::find (now.begin (), now.end (), b) != now.end ();
		check_item (m, bundle_name (b->name ()), on, [io, b, input] () {
			if (input) {
				/* what the bus brings stays connected */
				leave_device (io);
				io->connect_ports_to_bundle (b, false);
			} else {
				io->connect_ports_to_bundle (b, true, true);
			}
		});
		any = true;
	}
	if (!any) {
		item (m, input ? _("No Inputs") : _("No Outputs"), [] () {}, false);
	}
	return any;
}

void
Strip::output_menu ()
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return;
	}
	Session&               s      = r->session ();
	std::shared_ptr<Route> master = s.master_out (), to;
	std::shared_ptr<IO>    out    = r->output ();
	for (auto const& o : held (s.get_routes ())) {
		if (Buses::number (o) && out->connected_to (o->input ())) {
			to = o;
		}
	}
	Gtk::Menu* m = fresh (_menu);
	if (master && master != r) {
		check_item (*m, _("Stereo Output"), out->connected_to (master->input ()), [r, master] () {
			r->output ()->disconnect ();
			const uint32_t n = master->input ()->n_ports ().n_audio (), have = r->output ()->n_ports ().n_audio ();
			for (uint32_t i = 0; n && have && i < std::max (n, have); ++i) {
				r->output ()->connect (r->output ()->audio (std::min (i, have - 1)), master->input ()->audio (std::min (i, n - 1))->name ());
			}
			r->session ().set_dirty ();
		});
	}
	check_item (*m, _("No Output"), !out->connected (), [r] () { r->output ()->disconnect (); });
	separator (*m);
	device_items (*submenu (*m, _("Output")), s, out, false);
	Buses::menu (*submenu (*m, _("Bus")), r, to, [r] (int n) { Buses::output_to (r, n); });
	if (PanKnob::can_choose (r)) {
		separator (*m);
		PanKnob::kinds (*m, r);
	}
	m->popup (1, gtk_get_current_event_time ());
}

void
Strip::aux_input_menu ()
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return;
	}
	Session&          s      = r->session ();
	const bool        device = r->input ()->physically_connected ();
	const std::string own    = Buses::label (r);
	/* it always listens to its bus; a device can be added to it */
	std::string from;
	for (auto const& o : held (s.get_routes ())) {
		bool sends = o->output ()->connected_to (r->input ());
		for (auto const& p : Buses::sends (o)) {
			sends = sends || Buses::target (p) == r;
		}
		if (sends && o != r) {
			from += (from.empty () ? "" : ", ") + o->name ();
		}
	}
	Gtk::Menu* m = fresh (_menu);
	check_item (*m, from.empty () ? own : own + " \u2190 " + from, !device, [r] () { leave_device (r->input ()); });
	separator (*m);
	device_items (*submenu (*m, _("Input")), s, r->input (), true);
	m->popup (1, gtk_get_current_event_time ());
}

/* ---- effects on the notes ---- */

void
Strip::midi_menu (guint32 time, std::shared_ptr<Processor> old)
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return;
	}
	PluginManager&           pm = PluginManager::instance ();
	std::vector<PluginInfoPtr> all;
	for (PluginInfoList const* l : { &pm.lua_plugin_info (), &pm.lv2_plugin_info (), &pm.vst3_plugin_info (), &pm.windows_vst_plugin_info () }) {
		for (auto const& i : *l) {
			const PluginManager::PluginStatusType st = pm.get_status (i);
			if (i->is_instrument () || i->is_internal () || st == PluginManager::Hidden || st == PluginManager::Concealed) {
				continue;
			}
			/* a script does not tell what it takes: those are the ones of the program */
			static char const* const scripts[] = { "Arpeggiator", "Arpeggiator (Barlow)", "Arpeggiator (Raptor)", "MIDI Note Mapper", "ACE MIDI Monitor" };
			const bool ours  = i->type == ARDOUR::Lua && std::any_of (std::begin (scripts), std::end (scripts), [&] (char const* n) { return i->name == n; });
			const bool notes = i->type != ARDOUR::Lua && i->n_inputs.n_midi () && i->n_outputs.n_midi () && !i->n_outputs.n_audio ();
			if (ours || notes) {
				all.push_back (i);
			}
		}
	}
	std::sort (all.begin (), all.end (), [] (PluginInfoPtr const& a, PluginInfoPtr const& b) { return a->name < b->name; });

	Gtk::Menu* m = fresh (_menu);
	if (old) {
		item (*m, _("No Plug-in"), [r, old] () { r->remove_processor (old); });
		separator (*m);
	}
	for (auto const& i : all) {
		check_item (*m, i->name, old && old->display_name () == i->name, [this, r, old, i] () {
			PluginPtr p = i->load (r->session ());
			if (!p) {
				notice (_("This plug-in could not be opened"));
				return;
			}
			std::shared_ptr<PluginInsert> pi (new PluginInsert (r->session (), *r, p));
			load_default (pi);
			std::shared_ptr<Processor>    at = old ? old : r->the_instrument ();
			if (at ? r->add_processor (pi, at) : r->add_processor_by_index (pi, 0)) {
				notice (_("This plug-in can\u2019t be used here"));
				return;
			}
			if (old) {
				r->remove_processor (old);
			}
		});
	}
	if (all.empty ()) {
		item (*m, _("No MIDI Effects"), [] () {}, false);
	}
	m->popup (1, time);
}

/* ---- automation ---- */

static void
set_automation (std::shared_ptr<Route> r, AutoState s)
{
	/* one of the two curves of the volume is written and the other one is read */
	const bool relative = r->relative_control () && ARDOUR_UI::instance ()->gui_object_state->get_string (string_compose ("logic %1", r->id ()), X_("relative")) == "1";
	if (r->relative_control ()) {
		r->relative_control ()->set_automation_state (relative ? s : Play);
	}
	r->gain_control ()->set_automation_state (relative ? Play : s);
	for (std::shared_ptr<AutomationControl> c : { r->pan_azimuth_control (), std::shared_ptr<AutomationControl> (r->mute_control ()) }) {
		if (c) {
			c->set_automation_state (s);
		}
	}
	r->foreach_processor ([s] (std::weak_ptr<Processor> w) {
		std::shared_ptr<Processor> q = w.lock ();
		if (std::shared_ptr<Send> d = std::dynamic_pointer_cast<Send> (q)) {
			if (d->gain_control ()) {
				d->gain_control ()->set_automation_state (s);
			}
			return;
		}
		std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (q);
		if (!pi) {
			return;
		}
		for (auto const& p : pi->what_can_be_automated ()) {
			std::shared_ptr<AutomationControl> c = pi->automation_control (p);
			if (c && c->alist () && !c->alist ()->empty ()) {
				c->set_automation_state (s);
			}
		}
	});
}

void
Strip::mode_menu ()
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return;
	}
	Gtk::Menu*      m   = fresh (_menu);
	const AutoState now = automation_mode (r);
	struct {
		char const* n;
		AutoState   s;
	} const modes[] = { { _("Read"), Play }, { _("Touch"), Touch }, { _("Latch"), Latch }, { _("Write"), Write } };
	for (auto const& k : modes) {
		const AutoState s = k.s;
		check_item (*m, k.n, s == now, [r, s] () { set_automation (r, s); });
	}
	separator (*m);
	/* it goes together with Touch or Latch */
	const bool trim = trim_mode (r);
	check_item (*m, _("Trim"), trim, [r, trim] () {
		ARDOUR_UI::instance ()->gui_object_state->set_property (string_compose ("logic %1", r->id ()), X_("trim"), std::string (trim ? "" : "1"));
	});
	m->items ().back ().set_sensitive (now == Touch || now == Latch);
	const bool relative = relative_mode (r);
	check_item (*m, _("Relative"), relative, [r, relative, now] () {
		ARDOUR_UI::instance ()->gui_object_state->set_property (string_compose ("logic %1", r->id ()), X_("relative"), std::string (relative ? "" : "1"));
		set_automation (r, now);
	});
	m->items ().back ().set_sensitive (r->relative_control () && (now == Touch || now == Latch || now == Write));
	popup_below (*m, *this, left (), rows ().mode + 20);
}

/* ---- groups ---- */

void
Strip::vca_menu ()
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return;
	}
	/* those that are selected go together with this one */
	std::vector<std::shared_ptr<Route> > all (1, r);
	if (r->is_selected ()) {
		for (auto const& o : held (r->session ().get_routes ())) {
			if (o != r && o->is_selected () && !o->is_singleton ()) {
				all.push_back (o);
			}
		}
	}
	auto set = [all] (Vcas::One v) {
		for (auto const& o : all) {
			Vcas::assign (o, v);
		}
	};
	Gtk::Menu*                   m    = fresh (_menu);
	const Vcas::One              now  = Vcas::of (r);
	const std::vector<Vcas::One> have = Vcas::all (r->session ());
	check_item (*m, _("No VCA"), !now, [set] () { set (Vcas::One ()); });
	if (!have.empty ()) {
		separator (*m);
	}
	for (auto const& v : have) {
		check_item (*m, v->name (), v == now, [set, v] () { set (v); });
	}
	separator (*m);
	item (*m, _("New VCA"), [r, all] () { Vcas::create (r->session (), all); });
	popup_below (*m, *this, left (), rows ().vca + 20);
}

void
Strip::group_menu ()
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return;
	}
	Session*                    s   = &r->session ();
	std::shared_ptr<RouteGroup> now = r->route_group ();
	Gtk::Menu*                  m   = fresh (_menu);
	if (now) {
		/* what the channels of a group share */
		Gtk::Menu* g = submenu (*m, _("Group Settings"));
		auto       shares = [&] (char const* label, bool on, void (RouteGroup::*set) (bool)) {
			check_item (*g, label, on, [now, on, set] () { ((*now).*set) (!on); });
		};
		item (*g, _("Rename…"), [this, now] () {
			ask (*this, _("Group Name"), now->name (), [now] (std::string const& n) {
				if (!n.empty ()) {
					now->set_name (n);
				}
			});
		});
		separator (*g);
		shares (_("Volume"), now->is_gain (), &RouteGroup::set_gain);
		shares (_("Mute"), now->is_mute (), &RouteGroup::set_mute);
		shares (_("Solo"), now->is_solo (), &RouteGroup::set_solo);
		shares (_("Record Enable"), now->is_recenable (), &RouteGroup::set_recenable);
		shares (_("Input Monitoring"), now->is_monitoring (), &RouteGroup::set_monitoring);
		shares (_("Editing (Selection)"), now->is_select (), &RouteGroup::set_select);
		shares (_("Color"), now->is_color (), &RouteGroup::set_color);
		separator (*m);
	}
	check_item (*m, _("No Group"), !now, [r, now] () {
		if (now) {
			now->remove (r);
		}
	});
	/* those that are selected go together with this one */
	std::vector<std::shared_ptr<Route> > all (1, r);
	if (r->is_selected ()) {
		for (auto const& o : held (s->get_routes ())) {
			if (o != r && o->is_selected () && !o->is_singleton ()) {
				all.push_back (o);
			}
		}
	}
	auto join = [all] (std::shared_ptr<RouteGroup> g) {
		for (auto const& o : all) {
			g->add (o);
		}
	};
	int n = 0;
	for (auto const& g : s->route_groups ()) {
		std::shared_ptr<RouteGroup> k = g;
		++n;
		check_item (*m, string_compose (_("Group %1: %2"), n, g->name ()), g == now, [join, k] () { join (k); });
	}
	item (*m, string_compose (_("Group %1: (new)"), n + 1), [s, n, join] () {
		std::shared_ptr<RouteGroup> g = s->new_route_group (string_compose (_("Group %1"), n + 1));
		if (g) {
			if (std::find (s->route_groups ().begin (), s->route_groups ().end (), g) == s->route_groups ().end ()) {
				s->add_route_group (g); /* without this it is not saved */
			}
			g->set_active (true, 0);
			g->set_gain (true);
			g->set_mute (true);
			g->set_solo (true);
			join (g);
		}
	});
	popup_below (*m, *this, left (), rows ().group + 20);
}

/* ---- Setting, and the strip itself ---- */

void
Strip::setting_menu ()
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return;
	}
	Gtk::Menu* m     = fresh (_menu);
	auto       fx    = effects ();
	auto       notes = midi_effects ();
	auto       to    = sends ();
	fx.insert (fx.end (), notes.begin (), notes.end ());
	auto some = [] (std::vector<std::shared_ptr<Processor> > const& v, bool on) {
		return std::any_of (v.begin (), v.end (), [on] (std::shared_ptr<Processor> const& p) { return !is_absent (p) && p->enabled () == on; });
	};
	auto take = [r] (std::vector<std::shared_ptr<Processor> > const& v, bool only_off) {
		return [r, v, only_off] () {
			Settings::change (r, [&] () {
				for (auto const& p : v) {
					if (!only_off || (!is_absent (p) && !p->enabled ())) {
						r->remove_processor (p);
					}
				}
			});
		};
	};
	item (*m, _("Next Channel Strip Setting"), [r] () { Settings::step (r, 1); });
	item (*m, _("Previous Channel Strip Setting"), [r] () { Settings::step (r, -1); });
	separator (*m);
	item (*m, _("Copy Channel Strip Setting"), [r] () { Settings::copy (r); });
	item (*m, _("Paste Channel Strip Setting"), [r] () { Settings::paste (r, Settings::All); }, Settings::can_paste ());
	item (*m, _("Paste Plug-ins Only"), [r] () { Settings::paste (r, Settings::Plugins); }, Settings::can_paste ());
	item (*m, _("Paste Sends Only"), [r] () { Settings::paste (r, Settings::Sends); }, Settings::can_paste ());
	separator (*m);
	item (*m, _("Bypass All Effect Plug-ins"), [fx] () {
		for (auto const& p : fx) {
			if (!is_absent (p)) {
				p->enable (false);
			}
		}
	}, some (fx, true));
	item (*m, _("Remove Bypassed Plug-ins"), take (fx, true), some (fx, false));
	item (*m, _("Remove All Effect Plug-ins"), take (fx, false), !fx.empty ());
	item (*m, _("Remove Bypassed Sends"), take (to, true), some (to, false));
	item (*m, _("Remove All Sends"), take (to, false), !to.empty ());
	auto all = fx;
	all.insert (all.end (), to.begin (), to.end ());
	item (*m, _("Reset Channel Strip"), take (all, false), !all.empty ());
	separator (*m);
	item (*m, _("Save Channel Strip Setting as…"), [this, r] () { Settings::save (*this, r); });
	item (*m, _("Delete Channel Strip Setting"), [r] () { Settings::remove (r); }, Settings::can_remove (r));
	popup_below (*m, *this, left (), rows ().setting + 20);
}

void
Strip::strip_menu ()
{
	MixerStrip*            b = backend ();
	std::shared_ptr<Route> r = _route.lock ();
	if (!b || !r) {
		return;
	}
	Gtk::Menu* m = fresh (_menu);
	item (*m, _("Rename…"), [b] () { b->route_rename (); }, !r->is_master ());
	if (!r->is_singleton ()) {
		item (*m, _("Create New VCA"), [r] () { Vcas::create (r->session (), { r }); });
	}
	item (*m, _("Assign Channel Strip Color…"), [this, b] () { b->choose_color (dynamic_cast<Gtk::Window*> (get_toplevel ())); });
	if (Buses::only_in_mixer (r)) {
		item (*m, _("Create Track"), [r] () { Buses::set_only_in_mixer (r, false); });
	}
	if (_where == Mixer) {
		separator (*m);
		StripParts::menu (*submenu (*m, _("Channel Strip Components")));
	}
	m->popup (3, gtk_get_current_event_time ());
}

} // namespace Logic
