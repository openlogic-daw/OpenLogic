/*
 * OpenLogic - Key Commands: every command, its key and how to change it
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <map>
#include <string>
#include <vector>

#include <glibmm/main.h>
#include <ydk/gdkkeysyms.h>

#include "gtkmm2ext/actions.h"
#include "gtkmm2ext/bindings.h"
#include "gtkmm2ext/keyboard.h"

#include "logic_dialogs.h"
#include "logic_menus.h"

#include "pbd/i18n.h"

using namespace Gtkmm2ext;

namespace Logic {

namespace {

const double wide = 820, high = 640, row_h = 24, top_y = 40 + 46, list_y = top_y + row_h, foot_h = 62, key_x = 560;

bool
ends_in_menu (std::string const& s)
{
	return s.size () >= 4 && (s.substr (s.size () - 4) == "Menu" || s.substr (s.size () - 4) == "menu");
}

class KeySheet : public Sheet
{
public:
	KeySheet ()
		: Sheet (_("Key Commands"), wide, high)
		, _chosen (-1)
		, _learn (false)
		, _pressed (0)
		, _top (0)
	{
		const double y = high - 44;
		double       x = 20;
		auto add = [this, y, &x] (std::string const& label, std::function<void ()> f) {
			const double w = text_width (label, 13) + 30;
			_buttons.push_back ({ label, x, y, w, false, f });
			x += w + 10;
		};
		add (_("Learn by Key Label"), [this] () {
			_learn = !_learn && _chosen >= 0;
			redraw ();
		});
		add (_("Delete Assignment"), [this] () {
			if (Entry* e = chosen ()) {
				e->keys->remove (Bindings::Press, e->path, true);
				load ();
			}
		});
		const double w = text_width (_("Done"), 13) + 34;
		_buttons.push_back ({ _("Done"), wide - 20 - w, y, w, true, [this] () { response (Gtk::RESPONSE_OK); } });
		area ().add_events (Gdk::SCROLL_MASK);
		area ().signal_scroll_event ().connect (sigc::mem_fun (*this, &KeySheet::scrolled));
		load ();
	}

private:
	struct Entry {
		std::string name, group, key, path;
		Bindings*   keys;
	};

	Entry* chosen () { return _chosen >= 0 && _chosen < (int) _shown.size () ? &_all[_shown[_chosen]] : 0; }

	void load ()
	{
		_all.clear ();
		for (Bindings* b : Bindings::bindings) {
			std::vector<std::string>                 paths, labels, tips, keys;
			std::vector<Glib::RefPtr<Gtk::Action> > actions;
			b->get_all_actions (paths, labels, tips, keys, actions);
			for (size_t i = 0; i < paths.size (); ++i) {
				/* "<Actions>/Group/name" */
				const size_t      p2 = paths[i].rfind ('/'), p1 = p2 == std::string::npos || !p2 ? p2 : paths[i].rfind ('/', p2 - 1);
				if (p1 == std::string::npos || p2 == std::string::npos) {
					continue;
				}
				const std::string group = paths[i].substr (p1 + 1, p2 - p1 - 1), action = paths[i].substr (p2 + 1), name = labels[i].empty () ? tips[i] : labels[i];
				if (name.empty () || action.empty () || ends_in_menu (group) || ends_in_menu (action)) {
					continue;
				}
				_all.push_back ({ name, Bindings::bindings.size () > 1 ? b->name () : group, keys[i] == ActionManager::unbound_string ? std::string () : keys[i], group + "/" + action, b });
			}
		}
		std::stable_sort (_all.begin (), _all.end (), [] (Entry const& a, Entry const& b) { return g_utf8_collate (a.name.c_str (), b.name.c_str ()) < 0; });
		/* the same command for several windows of Ardour is one here: all of
		 * those with a key, or a single one without */
		std::map<std::string, int> with_key, seen;
		for (Entry const& e : _all) {
			with_key[e.name] += !e.key.empty ();
		}
		_all.erase (std::remove_if (_all.begin (), _all.end (), [&] (Entry const& e) {
			return e.key.empty () ? (with_key[e.name] > 0 || seen[e.name]++ > 0) : seen[e.name + "\n" + e.key]++ > 0;
		}), _all.end ());
		filter (false);
	}

	void filter (bool start = true)
	{
		const std::string q = Glib::ustring (_find).casefold ();
		_shown.clear ();
		for (size_t i = 0; i < _all.size (); ++i) {
			if (q.empty () || Glib::ustring (_all[i].name + " " + _all[i].key).casefold ().find (q) != std::string::npos) {
				_shown.push_back (i);
			}
		}
		if (start) {
			_top    = 0;
			_chosen = -1;
			_learn  = false;
		}
		redraw ();
	}

	double view_h () const { return high - foot_h - list_y; }

	bool scrolled (GdkEventScroll* ev)
	{
		const double d = ev->direction == GDK_SCROLL_UP ? -72 : ev->direction == GDK_SCROLL_DOWN ? 72 : 0;
		_top           = std::max (0., std::min (_top + d, _shown.size () * row_h - view_h ()));
		redraw ();
		return true;
	}

	/** the next key is for the chosen command; the command that had it loses it */
	void assign (guint state)
	{
		Entry* e = chosen ();
		_learn   = false;
		if (!e || !_pressed) {
			return;
		}
		const KeyboardKey k (Keyboard::RelevantModifierKeyMask & state, gdk_keyval_to_lower (_pressed));
		_pressed = 0;
		std::string old;
		if (e->keys->is_bound (k, Bindings::Press, &old) && old != e->path) {
			const std::string name = e->keys->bound_name (k, Bindings::Press);
			if (ask_buttons (_("Key Already in Use"), string_compose (_("This key is assigned to “%1”."), name), { _("Replace"), _("Cancel") }, 1) != 0) {
				redraw ();
				return;
			}
			e->keys->remove (Bindings::Press, old, false);
		}
		e->keys->replace (k, Bindings::Press, e->path);
		load ();
	}

	bool on_key_press_event (GdkEventKey* ev)
	{
		if (_learn) {
			if (!ev->is_modifier) {
				_pressed = ev->keyval;
				const guint state = ev->state;
				Glib::signal_idle ().connect_once ([this, state] () { assign (state); });
			}
			return true;
		}
		const guint32 u = gdk_keyval_to_unicode (ev->keyval);
		if (ev->keyval == GDK_BackSpace && !_find.empty ()) {
			_find.erase (_find.size () - 1);
			filter ();
			return true;
		}
		if (ev->keyval == GDK_Escape && !_find.empty ()) {
			_find.clear ();
			filter ();
			return true;
		}
		if (u >= 32 && u != 127 && !(ev->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK))) {
			_find += (gunichar) u;
			filter ();
			return true;
		}
		return Sheet::on_key_press_event (ev);
	}

	void body (cairo_t* cr, double w, double h)
	{
		fill_rounded (cr, w - 260, 51, 240, 24, 6, 0x111111ff);
		text (cr, _find.empty () ? std::string (_("Search")) : _find.raw () + "|", w - 250, 63, 13, _find.empty () ? 0x7a7a7aff : 0xffffffff, Left, 300, 220);
		text (cr, _learn ? std::string (_("Press the new key")) : string_compose (_("%1 commands"), _shown.size ()), 20, 63, 12.5, _learn ? 0x7db6ffff : 0x999999ff);

		fill_rect (cr, 0, top_y, w, row_h, 0x2b2b2bff);
		text (cr, _("Command"), 20, top_y + row_h / 2, 11.5, 0xbbbbbbff);
		text (cr, _("Key"), key_x, top_y + row_h / 2, 11.5, 0xbbbbbbff);
		cairo_save (cr);
		cairo_rectangle (cr, 0, list_y, w, view_h ());
		cairo_clip (cr);
		for (size_t i = std::max (0., floor (_top / row_h)); i < _shown.size () && i * row_h - _top < view_h (); ++i) {
			const double y = list_y + i * row_h - _top, yc = y + row_h / 2;
			Entry const& e = _all[_shown[i]];
			fill_rect (cr, 0, y, w, row_h, (int) i == _chosen ? 0x2b64f9ff : i % 2 ? 0x222222ff : 0x1b1b1bff);
			text (cr, e.name, 20, yc, 13, 0xecececff, Left, 300, key_x - 40);
			text (cr, _learn && (int) i == _chosen ? std::string ("…") : e.key, key_x, yc, 13, 0xecececff, Left, 300, w - key_x - 16);
		}
		cairo_restore (cr);
		const double all = _shown.size () * row_h;
		if (all > view_h ()) {
			fill_rounded (cr, w - 8, list_y + _top / all * view_h () + 2, 5, std::max (24., view_h () * view_h () / all - 4), 2.5, 0xffffff40);
		}
		fill_rect (cr, 0, h - foot_h, w, 1, 0x333333ff);
	}

	void body_press (double, double y)
	{
		if (y < list_y || y > high - foot_h) {
			return;
		}
		const int i = floor ((y - list_y + _top) / row_h);
		if (i < (int) _shown.size ()) {
			_chosen = i;
			_learn  = false;
			redraw ();
		}
	}

	std::vector<Entry>  _all;
	std::vector<size_t> _shown;
	int                 _chosen;
	bool                _learn;
	guint               _pressed;
	Glib::ustring       _find;
	double              _top;
};

} // namespace

void
key_commands ()
{
	KeySheet ().run ();
	Keyboard::save_keybindings ();
}

} // namespace Logic
