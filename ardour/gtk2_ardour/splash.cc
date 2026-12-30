/*
 * Copyright (C) 2008-2012 David Robillard <d@drobilla.net>
 * Copyright (C) 2008-2016 Paul Davis <paul@linuxaudiosystems.com>
 * Copyright (C) 2009-2012 Carl Hetherington <carl@carlh.net>
 * Copyright (C) 2012-2014 Tim Mayberry <mojofunk@gmail.com>
 * Copyright (C) 2012-2017 Robin Gareus <robin@gareus.org>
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
#include <cmath>
#include <string>

#include <glibmm/fileutils.h>

#include "pbd/compose.h"

#include "ardour/ardour.h"

#include "gtkmm2ext/utils.h"

#ifdef check
#undef check
#endif

#include "gtk2ardour-version.h"
#include "gui_thread.h"
#include "logic_dialogs.h"
#include "logic_widgets.h"
#include "opts.h"
#include "splash.h"
#include "logic_version.h"
#include "ui_config.h"

#include "pbd/i18n.h"

using namespace Gtk;
using namespace Glib;
using namespace PBD;
using namespace std;
using namespace ARDOUR;

Splash* Splash::the_splash = 0;

Splash*
Splash::instance()
{
	if (!the_splash) {
		the_splash = new Splash;
	}
	return the_splash;
}

bool
Splash::exists ()
{
	return the_splash;
}

void
Splash::drop ()
{
	delete the_splash;
	the_splash = 0;
}

/* docs/pantalla-de-carga.md: the card of Logic in dark mode and the small window
 * with the bar, in design pixels */
static const double card_w = 541, card_h = 301;
static const double load_w = 402, load_h = 101;

/** What is being done, in the words of Logic. The project window writes nothing
 * but the names of what it loads */
static std::string
in_logic_words (std::string const& s)
{
	static struct {
		char const* from;
		char const* to;
	} const words[] = {
		{ "Loading configuration", "Loading Preferences" },
		{ "Discovering Plugins", "Searching for plug-ins" },
		{ "Plugin Scan Complete...", "Updating information about plug-ins" },
		{ "Indexing Plugins...", "Updating information about plug-ins" },
		{ "Starting Audio/MIDI Engine", "Initializing Audio Engine" },
		{ "Detecting Audio/MIDI Devices...", "Searching for audio and MIDI devices" },
		{ "Continuing Startup...", "Initializing Sequencer Engine" },
		{ "Connect to engine", "Initializing Sequencer Engine" },
		{ "Set block size and sample rate", "Initializing Sequencer Engine" },
		{ "Using configuration", "Initializing Sequencer Engine" },
		{ "Set up LTC", "Initializing Synchronization" },
		{ "Set up Click", "Initializing Metronome" },
		{ "Set up standard connections", "Connecting inputs and outputs" },
		{ "Reset Remote Controls", "Initializing Control Surfaces" },
		{ "Setup Editor", "Initializing Tracks Area" },
		{ "Setting up Editor Canvas", "Initializing Tracks Area" },
		{ "Setup Mixer", "Initializing Mixer" },
		{ "Setting up GUI", "Initializing Main Window" },
		{ "Detecting video tools", "Searching for video tools" },
	};
	for (auto const& w : words) {
		if (s == w.from) {
			return w.to;
		}
	}
	/* "Scanning VST3 Plugins": looks for new ones. "Discovering...": reads what is known */
	const std::string end = " Plugins";
	if (s.size () > end.size () && s.compare (s.size () - end.size (), end.size (), end) == 0) {
		const std::string scan = "Scanning ", know = "Discovering ";
		if (s.compare (0, scan.size (), scan) == 0) {
			return "Searching for " + s.substr (scan.size (), s.size () - scan.size () - end.size ()) + " plug-ins";
		}
		if (s.compare (0, know.size (), know) == 0) {
			return "Updating information about " + s.substr (know.size (), s.size () - know.size () - end.size ()) + " plug-ins";
		}
	}
	return s;
}

Splash::Splash (bool loading)
	: _loading (loading)
	, _done (0)
	, _total (0)
{
	assert (the_splash == 0);

	Logic::plain_window (*this);
	darea.add_events (Gdk::BUTTON_PRESS_MASK|Gdk::BUTTON_RELEASE_MASK);
	darea.show ();
	darea.signal_expose_event().connect (sigc::mem_fun (*this, &Splash::expose));
	add (darea);

	set_title (PROGRAM_NAME);
	set_resizable (false);
	set_type_hint(Gdk::WINDOW_TYPE_HINT_SPLASHSCREEN);
	the_splash = this;

	expose_done = false;
	expose_is_the_one = false;

	place ();
	pop_front ();

	if (!ARDOUR_COMMAND_LINE::no_splash) {
		ARDOUR::BootMessage.connect (msg_connection, invalidator (*this), std::bind (&Splash::boot_message, this, _1), gui_context());
		present ();
	}
}

/** Centred, but high: a quarter of what is free stays above */
void
Splash::place ()
{
	const int w = Logic::px (_loading ? load_w : card_w), h = Logic::px (_loading ? load_h : card_h);
	Gdk::Rectangle m;
	Glib::RefPtr<Gdk::Screen> screen = get_screen ();
	screen->get_monitor_geometry (screen->get_primary_monitor (), m);
	darea.set_size_request (w, h);
	move (m.get_x () + (m.get_width () - w) / 2, m.get_y () + (int) rint ((m.get_height () - h) * .25));
}

void
Splash::set_loading (bool yn)
{
	_done = 0;
	_status.clear ();
	if (yn != _loading) {
		_loading = yn;
		place ();
	}
	darea.queue_draw ();
}

void
Splash::project (std::string const& file)
{
	if (ARDOUR_COMMAND_LINE::no_splash) {
		return;
	}
	/* how many tracks there are, for the bar */
	int         total = 0;
	std::string xml;
	try {
		xml = Glib::file_get_contents (file);
	} catch (...) {
	}
	const std::string tag = "<Route ";
	for (size_t i = xml.find (tag); i != std::string::npos; i = xml.find (tag, i + tag.size ())) {
		++total;
	}
	if (!the_splash) {
		new Splash (true);
	} else {
		the_splash->set_loading (true);
	}
	the_splash->_total = total;
}

Splash::~Splash ()
{
	idle_connection.disconnect ();
	expose_done = true;
	hide ();
	the_splash = 0;
}

void
Splash::pop_back_for (Gtk::Window& win)
{
	set_keep_above (false);
	/* April 2013: window layering on OS X is a bit different to X Window. at present,
	 * the "restack()" functionality in GDK will only operate on windows in the same
	 * "level" (e.g. two normal top level windows, or two utility windows) and will not
	 * work across them. The splashscreen is on its own "StatusWindowLevel" so restacking
	 * is not going to work.
	 *
	 * So for OS X, we just hide ourselves.
	 *
	 * Oct 2014: The Windows situation is similar, although it should be possible
	 * to play tricks with gdk's set_type_hint() or directly hack things using
	 * SetWindowLong() and UpdateLayeredWindow()
	 */
	(void) win;
	hide();
	_window_stack.insert (&win);
}

void
Splash::pop_front_for (Gtk::Window& win)
{
#ifndef NDEBUG
	assert (1 == _window_stack.erase (&win));
#else
	_window_stack.erase (&win);
#endif
	if (_window_stack.empty ()) {
		display ();
	}
}

void
Splash::pop_front ()
{
	if (!_window_stack.empty ()) {
		return;
	}

	if (ARDOUR_COMMAND_LINE::no_splash) {
		return;
	}

	if (get_window()) {
		show ();
		set_keep_above (true);
	}
}

void
Splash::hide ()
{
	Gtk::Window::hide();
}

void
Splash::on_realize ()
{
	Window::on_realize ();
	get_window()->set_decorations (Gdk::WMDecoration(0));
}

bool
Splash::on_button_release_event (GdkEventButton* ev)
{
	RefPtr<Gdk::Window> window = get_window();

	if (!window || ev->window != window->gobj()) {
		return false;
	}

	hide ();
	return true;
}

void
Splash::paint_card (cairo_t* cr)
{
	using namespace Logic;
	fill_rect (cr, 0, 0, card_w, card_h, 0x262422ff);
	app_icon (cr, 55, 54, 137);
	text (cr, PROGRAM_NAME, 249, 114, 27, 0xfefcfbff, Left, 700, 0, Display);
	text (cr, "Version " OPENLOGIC_VERSION " " OPENLOGIC_STAGE, 250, 150, 11.5, 0xbdbbb9ff);
	text (cr, "Developed by Edowave", 250, 168, 11.5, 0xfefcfbff, Left, 500);
	text (cr, _status, 250, 207, 11.5, 0xcbc9c7ff, Left, 300, card_w - 250 - 20);
	text (cr, "Based on Ardour, \u00a9 Paul Davis and others.", 249, 233, 11.5, 0xd1cecfff);
	text (cr, "Free software under the GNU General Public", 249, 248, 11.5, 0xd1cecfff);
	text (cr, "License, version 2 or later. No warranty.", 249, 263, 11.5, 0xd1cecfff);
}

void
Splash::paint_progress (cairo_t* cr)
{
	using namespace Logic;
	const double w = load_w - 40;
	const double f = _total > 0 ? std::min (1., _done / (double) _total) : 0;
	fill_rect (cr, 0, 0, load_w, load_h, 0x262422ff);
	text (cr, PROGRAM_NAME, load_w / 2, 13.5, 12, 0xd8d6d4ff, Center, 600);
	fill_rect (cr, 0, 26, load_w, 1, 0x141312ff);
	fill_rounded (cr, 20, 59, w, 4, 2, 0x45423fff);
	if (f > 0) {
		fill_rounded (cr, 20, 59, std::max (4., w * f), 4, 2, 0x0a84ffff);
	}
	text (cr, _status, 20, 79, 11.5, 0xcbc9c7ff, Left, 300, w);
}

bool
Splash::expose (GdkEventExpose* ev)
{
	const double s = Logic::scale ();
	cairo_t*    cr = gdk_cairo_create (darea.get_window ()->gobj ());
	gdk_cairo_region (cr, ev->region);
	cairo_clip (cr);
	cairo_save (cr);
	cairo_scale (cr, s, s);
	_loading ? paint_progress (cr) : paint_card (cr);
	cairo_restore (cr);

	/* a light line inside; Windows cuts the corners with a radius of 8 */
	Logic::rounded (cr, .5, .5, darea.get_width () - 1, darea.get_height () - 1, 7.5);
	Logic::set_color (cr, 0x575350ff);
	cairo_set_line_width (cr, 1);
	cairo_stroke (cr);
	cairo_destroy (cr);

	/* this must execute AFTER the GDK idle update mechanism
	 */

	if (expose_is_the_one) {
		idle_connection = Glib::signal_idle().connect (
				sigc::mem_fun (*this, &Splash::idle_after_expose),
				GDK_PRIORITY_REDRAW+2);
	}

	return true;
}

void
Splash::boot_message (std::string msg)
{
	if (!get_visible() && _window_stack.empty ()) {
		display ();
	}
	message (msg);
}

bool
Splash::idle_after_expose ()
{
	expose_done = true;
	return false;
}

void
Splash::display ()
{
	bool was_mapped = get_mapped ();

	if (ARDOUR_COMMAND_LINE::no_splash) {
		return;
	}

	if (!was_mapped) {
		expose_done = false;
		expose_is_the_one = false;
	}

	pop_front ();
	present ();

	if (!was_mapped) {
		int timeout = 50;
		darea.queue_draw ();
		while (!expose_done && --timeout) {
			gtk_main_iteration ();
		}
		gdk_display_flush (gdk_display_get_default());
	}
}

void
Splash::message (const string& msg)
{
	std::string const loaded = "Loaded track/bus ";
	std::string       status;
	if (msg.compare (0, loaded.size (), loaded) == 0) {
		++_done;
		status = "\"" + msg.substr (loaded.size ()) + "\"";
	} else if (!_loading) {
		status = in_logic_words (msg);
	}
	_status = status;

	Glib::RefPtr<Gdk::Window> win = darea.get_window();

	if (win) {
		if (win->is_visible ()) {
			/* the line of the state, and the bar */
			const int top = Logic::px (_loading ? 50 : 196);
			win->invalidate_rect (Gdk::Rectangle (0, top, darea.get_width (), Logic::px (_loading ? load_h : 220) - top), true);
		} else {
			darea.queue_draw ();
		}
		if (expose_done) {
			ARDOUR::GUIIdle ();
		}
	}
}

bool
Splash::on_map_event (GdkEventAny* ev)
{
	expose_is_the_one = true;
	return Window::on_map_event (ev);
}
