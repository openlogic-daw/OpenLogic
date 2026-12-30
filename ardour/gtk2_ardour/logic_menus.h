/*
 * OpenLogic - helpers shared by the parts of the interface
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <functional>
#include <memory>
#include <string>

#include <ytkmm/accelmap.h>
#include <ytkmm/menu.h>
#include <ytkmm/menu_elems.h>

#include "gtkmm2ext/actions.h"

#include "pbd/compose.h"

#include "ardour/meter.h"
#include "ardour/presentation_info.h"
#include "ardour/route.h"

#include "actions.h"
#include "ardour_ui.h"
#include "gui_object.h"
#include "logic_dialogs.h"
#include "logic_widgets.h"

namespace Logic {

template<typename T>
inline void
mix (size_t& h, T const& v)
{
	h ^= std::hash<T> () (v) + 0x9e3779b9 + (h << 6) + (h >> 2);
}

/** menu item that runs an action and shows its shortcut */
inline void
action_item (Gtk::Menu& m, char const* group, char const* name, char const* label)
{
	using namespace Gtk::Menu_Helpers;
	Glib::RefPtr<Gtk::Action> a = ActionManager::get_action (group, name, false);
	if (!a) {
		return;
	}
	m.items ().push_back (MenuElem (label, [a] () { a->activate (); }));
	m.items ().back ().set_sensitive (a->get_sensitive ());
	/* only shown: the key itself is not of the menu (logic_glass.cc paints it) */
	Gtk::AccelKey key;
	if (Gtk::AccelMap::lookup_entry (a->get_accel_path (), key) && key.get_key ()) {
		const Gdk::ModifierType mod = key.get_mod ();
		std::string             s;
		s += mod & Gdk::SHIFT_MASK ? "Shift " : "";
		s += mod & Gdk::MOD1_MASK ? "Alt " : "";
		s += mod & Gdk::CONTROL_MASK ? "Ctrl " : "";
		s += Gtk::AccelGroup::get_label (key.get_key (), Gdk::ModifierType (0));
		g_object_set_data_full (G_OBJECT (m.items ().back ().gobj ()), "logic-keys", g_strdup (s.c_str ()), g_free);
	}
}

inline void
separator (Gtk::Menu& m)
{
	m.items ().push_back (Gtk::Menu_Helpers::SeparatorElem ());
}

/** names are shown as they are: for GTK a "_" is the letter of the keyboard that chooses it */
inline std::string
as_it_is (std::string const& s)
{
	std::string t;
	for (char c : s) {
		t += c;
		if (c == '_') {
			t += c;
		}
	}
	return t;
}

inline void
check_item (Gtk::Menu& m, std::string const& label, bool on, std::function<void ()> f)
{
	m.items ().push_back (Gtk::Menu_Helpers::CheckMenuElem (as_it_is (label)));
	Gtk::CheckMenuItem* i = dynamic_cast<Gtk::CheckMenuItem*> (&m.items ().back ());
	i->set_active (on);
	i->signal_activate ().connect (f);
}

/** entry of a menu of tools: with a picture, and a bit taller. @p icon is a static string */
inline void
tool_item (Gtk::Menu& m, char const* icon, std::string const& label, bool on, std::function<void ()> f)
{
	check_item (m, label, on, f);
	GObject* o = G_OBJECT (m.items ().back ().gobj ());
	g_object_set_data (o, "logic-icon", (gpointer) icon);
	g_object_set_data (o, "logic-tall", (gpointer) icon);
}

inline void
item (Gtk::Menu& m, std::string const& label, std::function<void ()> f, bool sensitive = true)
{
	m.items ().push_back (Gtk::Menu_Helpers::MenuElem (as_it_is (label), f));
	m.items ().back ().set_sensitive (sensitive);
}

inline Gtk::Menu*
fresh (std::unique_ptr<Gtk::Menu>& m)
{
	m.reset (new Gtk::Menu);
	m->set_name ("ArdourContextMenu");
	/* its orders hold tracks and regions, and none can outlive the project */
	Gtk::Menu* p = m.get ();
	project_closing ().connect (sigc::track_obj ([p] () { p->items ().clear (); }, *p));
	return m.get ();
}

/** level of an input of the meter in dB. That of MIDI is a velocity, 0 to 1. */
inline double
meter_db (std::shared_ptr<ARDOUR::Route> r, uint32_t i)
{
	const double v = r->peak_meter ()->meter_level (i, ARDOUR::MeterPeak);
	if (i < r->peak_meter ()->input_streams ().n_midi ()) {
		return v <= .001 ? -200 : 20 * log10 (v);
	}
	return v;
}

/** The main output is called "Stereo Out" in Logic */
inline std::string
route_name (std::shared_ptr<ARDOUR::Route> r)
{
	const std::string n = r->name ();
	if (r->is_master () && n == "Master") {
		return "Stereo Out";
	}
	/* two tracks can be called the same in Logic, but not in the engine */
	GUIObjectState&   g  = *ARDOUR_UI::instance ()->gui_object_state;
	const std::string id = string_compose ("logic %1", r->id ()), t = g.get_string (id, "title");
	return !t.empty () && g.get_string (id, "title-of") == n ? t : n;
}

/** any name, also that of another track or with a slash */
void set_route_name (std::shared_ptr<ARDOUR::Route>, std::string const&);


/** entry that opens another menu, returns that menu */
/** the icons for a track, by kind */
void icon_items (Gtk::Menu&, std::string const& now, std::function<void (std::string const&)> set);

inline Gtk::Menu*
submenu (Gtk::Menu& m, std::string const& label)
{
	Gtk::Menu* s = Gtk::manage (new Gtk::Menu);
	s->set_name ("ArdourContextMenu");
	m.items ().push_back (Gtk::Menu_Helpers::MenuElem (label, *s));
	dynamic_cast<Gtk::MenuItem&> (m.items ().back ()).set_use_underline (false);
	return s;
}

/** The effects that come with the program, with short names like those of Logic */
inline std::string
effect_name (std::string n)
{
	if (n.compare (0, 4, "ACE ") == 0) {
		n.erase (0, 4);
		if (n == "EQ") {
			return "Channel EQ";
		}
	}
	return n;
}

/** Icon chosen by the user for a track, or the one that suits its name */
inline std::string
route_icon (std::shared_ptr<ARDOUR::Route> r)
{
	const std::string own = ARDOUR_UI::instance ()->gui_object_state->get_string (string_compose ("logic %1", r->id ()), "icon");
	if (!own.empty () && have_icon (own.c_str ())) {
		return own;
	}
	return track_icon (r->name (), r->presentation_info ().flags () & ARDOUR::PresentationInfo::MidiTrack,
	                   !(r->presentation_info ().flags () & (ARDOUR::PresentationInfo::AudioTrack | ARDOUR::PresentationInfo::MidiTrack)), r->is_master ());
}

} // namespace Logic
