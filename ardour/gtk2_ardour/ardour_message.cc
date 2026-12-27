/*
 * Copyright (C) 2019 Robin Gareus <robin@gareus.org>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc.,
 * 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */

#include <algorithm>

#include "ardour_message.h"
#include "ardour_ui.h"
#include "logic_dialogs.h"
#include "splash.h"
#include "ui_config.h"

using namespace Gtk;

ArdourMessageDialog::ArdourMessageDialog (const Glib::ustring& message,
	                                        bool use_markup,
	                                        Gtk::MessageType type,
	                                        Gtk::ButtonsType buttons,
	                                        bool modal)
	: Gtk::MessageDialog (message, use_markup, type, buttons, modal)
	, _splash_pushed (false)
{
	set_position (UIConfiguration::instance().get_default_window_position());
	set_keep_above (true);
}

ArdourMessageDialog::ArdourMessageDialog (Gtk::Window& parent,
	                                        const Glib::ustring& message,
	                                        bool use_markup,
	                                        Gtk::MessageType type,
	                                        Gtk::ButtonsType buttons,
	                                        bool modal)
	: Gtk::MessageDialog (parent, message, use_markup, type, buttons, modal)
	, _splash_pushed (false)
{
	set_transient_for (parent);
	set_position (UIConfiguration::instance().get_default_window_position());
}

ArdourMessageDialog::ArdourMessageDialog (Gtk::Window* parent,
	                                        const Glib::ustring& message,
	                                        bool use_markup,
	                                        Gtk::MessageType type,
	                                        Gtk::ButtonsType buttons,
	                                        bool modal)
	: Gtk::MessageDialog (message, use_markup, type, buttons, modal)
	, _splash_pushed (false)
{
	if (parent) {
		set_transient_for (*parent);
	}
	set_position (UIConfiguration::instance().get_default_window_position());
}

ArdourMessageDialog::~ArdourMessageDialog ()
{
	pop_splash ();
}

/** without the marks of Pango nor the empty lines at the ends */
static std::string
plain_text (char* s, bool markup)
{
	std::string r (s ? s : "");
	char*       t = 0;
	if (markup && s && pango_parse_markup (s, -1, 0, 0, &t, 0, 0)) {
		r = t;
		g_free (t);
	}
	g_free (s);
	const size_t a = r.find_first_not_of (" \n"), b = r.find_last_not_of (" \n");
	return a == std::string::npos ? std::string () : r.substr (a, b - a + 1);
}

/** OpenLogic: asked as Logic does. @return whether it could be; not if there
 * is something else in the dialog than text and buttons */
static bool
ask_as_logic (Gtk::MessageDialog& d, int& answer)
{
	if (!ARDOUR_UI::instance () || d.get_vbox ()->get_children ().size () > 2) {
		return false;
	}
	std::vector<std::string> names;
	std::vector<int>         ids;
	GList*                   l = gtk_container_get_children (GTK_CONTAINER (gtk_dialog_get_action_area (GTK_DIALOG (d.gobj ()))));
	for (GList* i = l; i; i = i->next) {
		if (!GTK_IS_BUTTON (i->data) || !gtk_widget_get_visible (GTK_WIDGET (i->data))) {
			continue;
		}
		char const*  name = gtk_button_get_label (GTK_BUTTON (i->data));
		std::string  s (name ? name : "");
		GtkStockItem stock;
		if (gtk_button_get_use_stock (GTK_BUTTON (i->data)) && gtk_stock_lookup (s.c_str (), &stock)) {
			s = stock.label;
		}
		s.erase (std::remove (s.begin (), s.end (), '_'), s.end ());
		names.push_back (s);
		ids.push_back (gtk_dialog_get_response_for_widget (GTK_DIALOG (d.gobj ()), GTK_WIDGET (i->data)));
	}
	g_list_free (l);
	if (names.empty ()) {
		return false;
	}
	/* what is proposed goes first; Cancel, last */
	std::reverse (names.begin (), names.end ());
	std::reverse (ids.begin (), ids.end ());

	char *   text = 0, *more = 0;
	gboolean marks = FALSE, more_marks = FALSE;
	g_object_get (d.gobj (), "text", &text, "use-markup", &marks, "secondary-text", &more, "secondary-use-markup", &more_marks, NULL);
	std::string a = plain_text (text, marks), b = plain_text (more, more_marks);
	if (b.empty ()) {
		const size_t n = a.find ('\n');
		if (n != std::string::npos) {
			b = a.substr (a.find_first_not_of (" \n", n));
			a.erase (n);
		} else if (a.size () > 70) {
			b.swap (a);
		}
	}
	const int r = Logic::ask_buttons (a, b, names, -1);
	answer      = r < 0 ? (int) Gtk::RESPONSE_DELETE_EVENT : ids[r];
	return true;
}

int
ArdourMessageDialog::run ()
{
	int answer;
	if (ask_as_logic (*this, answer)) {
		return answer;
	}
	push_splash ();
	int rv = Gtk::MessageDialog::run ();
	pop_splash ();
	return rv;
}

void
ArdourMessageDialog::show ()
{
	push_splash ();
	Gtk::MessageDialog::show ();
}

void
ArdourMessageDialog::hide ()
{
	Gtk::MessageDialog::hide ();
	pop_splash ();
}

void
ArdourMessageDialog::pop_splash ()
{
	if (_splash_pushed) {
		Splash* spl = Splash::exists () ? Splash::instance() : NULL;
		if (spl) {
			spl->pop_front_for (*this);
		}
		_splash_pushed = false;
	}
}

void
ArdourMessageDialog::push_splash ()
{
	if (Splash::exists()) {
		Splash* spl = Splash::instance();
		if (spl->get_visible()) {
			spl->pop_back_for (*this);
			_splash_pushed = true;
		}
	}
}
