/*
 * OpenLogic - dialogs
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include <glib/gstdio.h>
#include <glibmm/main.h>
#include <glibmm/miscutils.h>
#include <ytkmm/filechooserdialog.h>
#include <ytkmm/stock.h>

#include <windows.h>
#include <dwmapi.h>
#include <ydk/gdkwin32.h>

#include "ardour/audio_track.h"
#include "ardour/audioengine.h"
#include "ardour/location.h"
#include "ardour/midi_region.h"
#include "ardour/midi_track.h"
#include "ardour/plugin.h"
#include "ardour/port.h"
#include "ardour/profile.h"
#include "ardour/session.h"

#include "editor.h"
#include "gui_thread.h"
#include "instrument_selector.h"
#include "logic_dialogs.h"
#include "logic_editors.h"
#include "logic_glass.h"
#include "logic_menus.h"
#include "logic_panels.h"
#include "logic_remote.h"
#include "route_time_axis.h"
#include "selection.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

void
plain_window (Gtk::Window& w)
{
	w.set_decorated (false);
	w.signal_realize ().connect ([&w] () {
		HWND h = (HWND) GDK_WINDOW_HWND (gtk_widget_get_window (GTK_WIDGET (w.gobj ())));
		/* DWMWA_WINDOW_CORNER_PREFERENCE, DWMWCP_ROUND (Windows 11) */
		typedef HRESULT (WINAPI *Set) (HWND, DWORD, LPCVOID, DWORD);
		if (HMODULE m = LoadLibraryW (L"dwmapi.dll")) {
			if (Set f = (Set) (void*) GetProcAddress (m, "DwmSetWindowAttribute")) {
				const DWORD round = 2;
				f (h, 33, &round, sizeof (round));
				/* DWMWA_TRANSITIONS_FORCEDISABLED: it is there at once, Windows does not make it grow */
				const BOOL still = TRUE;
				f (h, 3, &still, sizeof (still));
			}
		}
	});
}

void
edge_window (Gtk::Window& w, bool white)
{
	GdkWindow* g = gtk_widget_get_window (GTK_WIDGET (w.gobj ()));
	typedef HRESULT (WINAPI *Set) (HWND, DWORD, LPCVOID, DWORD);
	if (HMODULE m = g ? GetModuleHandleW (L"dwmapi.dll") : 0) {
		if (Set f = (Set) (void*) GetProcAddress (m, "DwmSetWindowAttribute")) {
			/* DWMWA_BORDER_COLOR */
			const COLORREF c = white ? RGB (255, 255, 255) : RGB (70, 70, 70);
			f ((HWND) GDK_WINDOW_HWND (g), 34, &c, sizeof (c));
		}
	}
}

/* ---- question ---- */

namespace {

/** draws @p s by lines of at most @p max. @return the height; with @p cr 0 it only measures */
double
lines (cairo_t* cr, std::string const& s, double x, double y, double max, double size, double step, Color c, int weight)
{
	std::string line, word;
	double      h     = 0;
	auto        flush = [&] () {
		if (cr) {
			text (cr, line, x, y + h + step / 2, size, c, Left, weight);
		}
		h += step;
		line.clear ();
	};
	for (size_t i = 0; i <= s.size (); ++i) {
		if (i < s.size () && s[i] != ' ' && s[i] != '\n') {
			word += s[i];
			continue;
		}
		if (!line.empty () && text_width (line + " " + word, size, weight) > max) {
			flush ();
		}
		line += (line.empty () ? "" : " ") + word;
		word.clear ();
		if (i < s.size () && s[i] == '\n') {
			flush ();
		}
	}
	flush ();
	return h;
}

const double ask_w = 280;

class Question : public Sheet
{
public:
	Question (std::string const& title, std::string const& text, std::vector<std::string> const& buttons, bool* dont_ask)
		: Sheet ("", ask_w, 78 + text_height (title, text) + 14 + buttons.size () * 34 + 10 + (dont_ask ? 26 : 0), true)
		, _dont_ask (dont_ask)
		, _title (title)
		, _text (text)
	{
		_veiled  = false;
		_grows   = true;
		double y = sheet_height () - 10 - buttons.size () * 34;
		_check   = y - 18;
		for (size_t i = 0; i < buttons.size (); ++i, y += 34) {
			_buttons.push_back ({ buttons[i], 16, y, ask_w - 32, i == 0, [this, i] () { response (i + 1); }, 28 });
		}
	}

protected:
	void body (cairo_t* cr, double, double)
	{
		app_icon (cr, 18, 18, 48);
		const double h = lines (cr, _title, 18, 78, ask_w - 36, 13, 17, 0xffffffff, 600);
		lines (cr, _text, 18, 78 + h + 5, ask_w - 36, 12, 15.5, 0xd8d8d8ff, 400);
		if (_dont_ask) {
			fill_rounded (cr, 18, _check - 7, 14, 14, 3.5, *_dont_ask ? 0x2b64f9ff : 0x4a4a4aff);
			if (*_dont_ask) {
				set_color (cr, 0xffffffff);
				cairo_set_line_width (cr, 1.8);
				cairo_move_to (cr, 21.5, _check);
				cairo_line_to (cr, 24, _check + 3);
				cairo_line_to (cr, 28.5, _check - 3.5);
				cairo_stroke (cr);
			}
			text (cr, _("Don't ask again"), 39, _check, 12, 0xd8d8d8ff);
		}
	}
	void body_press (double x, double y)
	{
		if (_dont_ask && fabs (y - _check) < 11 && x > 14 && x < 180) {
			*_dont_ask = !*_dont_ask;
			redraw ();
		}
	}

private:
	static double text_height (std::string const& a, std::string const& b)
	{
		return lines (0, a, 0, 0, ask_w - 36, 13, 17, 0, 600) + 5 + lines (0, b, 0, 0, ask_w - 36, 12, 15.5, 0, 400);
	}
	std::string _title, _text;
	bool*       _dont_ask;
	double      _check;
};

} // namespace

int
ask_buttons (std::string const& title, std::string const& text, std::vector<std::string> const& buttons, int cancel, bool* dont_ask)
{
	Question  q (title, text, buttons, dont_ask);
	const int r = q.run ();
	return r > 0 ? r - 1 : cancel;
}

/* ---- notice ---- */

namespace {
class Notice : public Gtk::Window
{
public:
	Notice ()
		: Gtk::Window (Gtk::WINDOW_POPUP)
		, _face (100, 38, [this] (cairo_t* cr, double w, double h) {
			fill_rect (cr, 0, 0, w, h, 0x2c2c2cff);
			text (cr, _text, w / 2, h / 2, 13, 0xffffffff, Center);
		})
	{
		plain_window (*this);
		add (_face);
		_face.show ();
	}

	void say (std::string const& s)
	{
		Gtk::Window& main = ARDOUR_UI::instance ()->main_window ();
		int          x, y, w, h;
		_text = s;
		_face.set_design_size (text_width (s, 13) + 36, 38);
		main.get_position (x, y);
		main.get_size (w, h);
		set_transient_for (main);
		const int own = px (text_width (s, 13) + 36);
		resize (own, px (38));
		move (x + (w - own) / 2, y + h - px (54 + 38));
		show ();
		_face.queue_draw ();
		_timer.disconnect ();
		_timer = Glib::signal_timeout ().connect ([this] () {
			hide ();
			return false;
		}, 2200);
	}

private:
	std::string      _text;
	Painter          _face;
	sigc::connection _timer;
};
} // namespace

void
notice (std::string const& s)
{
	static Notice* n = 0;
	if (!n) {
		n = new Notice;
	}
	n->say (s);
}

Progress::Progress (std::string const& what)
	: _what (what)
	, _part (0)
{
}

Progress::~Progress ()
{
}

void
Progress::at (uint32_t n, uint32_t of)
{
	if (of < 2) {
		return;
	}
	show ((n - 1) / (double) of, string_compose (_("%1 of %2"), n, of));
}

void
Progress::show (double part, std::string const& count)
{
	_count = count;
	_part  = part;
	if (!_window) {
		Gtk::Window& main = ARDOUR_UI::instance ()->main_window ();
		_window.reset (new Gtk::Window (Gtk::WINDOW_POPUP));
		plain_window (*_window);
		Painter* p = Gtk::manage (new Painter (420, 96, [this] (cairo_t* cr, double w, double h) {
			fill_rect (cr, 0, 0, w, h, 0x2c2c2cff);
			text (cr, _what, 24, 28, 13, 0xffffffff, Left, 600);
			text (cr, _count, w - 24, 28, 13, 0xaaaaaaff, Right, 300, 0, Tabular);
			fill_rounded (cr, 24, 54, w - 48, 5, 2.5, 0x4a4a4aff);
			fill_rounded (cr, 24, 54, std::max (5., (w - 48) * _part), 5, 2.5, 0x3b7cf5ff);
		}));
		_window->add (*p);
		p->show ();
		int x, y, w, h;
		main.get_position (x, y);
		main.get_size (w, h);
		_window->set_transient_for (main);
		_window->resize (px (420), px (96));
		_window->move (x + (w - px (420)) / 2, y + (h - px (96)) / 2);
		_window->show ();
	}
	/* now: nothing else is painted until it is done */
	_window->get_child ()->queue_draw ();
	gdk_window_process_all_updates ();
	gdk_flush ();
}

/* ---- a long import ---- */

LongImport::LongImport ()
	: _began (g_get_monotonic_time ())
{
}

LongImport::~LongImport ()
{
}

void
LongImport::show (double part)
{
	static const double wide = 415, high = 187;
	_part = std::max (_part, std::min (1., part));
	if (!_window) {
		_window.reset (new Gtk::Window (Gtk::WINDOW_POPUP));
		plain_window (*_window);
		Painter* p = Gtk::manage (new Painter (wide, high, [this] (cairo_t* cr, double w, double h) {
			const Color bg = 0x1e1e1eff, track = 0x2e2e2eff, blue = 0x0a7affff;
			fill_rect (cr, 0, 0, w, h, bg);
			fill_rect (cr, 0, 0, w, 31, 0x222428ff);
			text (cr, PROGRAM_NAME, 22, 16, 13, 0x9a9a9aff, Left, 600);

			text (cr, _("Importing large audio file."), 22, 51, 13, 0xececf0ff, Left, 600);
			fill_rounded (cr, 20, 67, w - 40, 6, 3, track);
			/* it goes and comes back, with a tail that fades behind it */
			const double t     = fmod ((g_get_monotonic_time () - _began) / 1e6 / 1.6, 2);
			const bool   back  = t > 1;
			const double f     = back ? 2 - t : t, s = f * f * (3 - 2 * f), len = (w - 40) * .5;
			const double x     = 20 + (w - 40 - len) * s;
			cairo_pattern_t* g = cairo_pattern_create_linear (x, 0, x + len, 0);
			cairo_pattern_add_color_stop_rgba (g, back ? 0 : 1, 10 / 255., 122 / 255., 1, 1);
			cairo_pattern_add_color_stop_rgba (g, back ? .45 : .55, 10 / 255., 122 / 255., 1, 1);
			cairo_pattern_add_color_stop_rgba (g, back ? 1 : 0, 10 / 255., 122 / 255., 1, 0);
			rounded (cr, x, 67, len, 6, 3);
			cairo_set_source (cr, g);
			cairo_fill (cr);
			cairo_pattern_destroy (g);

			fill_rect (cr, 0, 109, w, 1, 0x4a4a4aff);
			text (cr, _("Converting…"), 22, 129, 13, 0xececf0ff, Left, 600);
			fill_rounded (cr, 20, 145, w - 40, 6, 3, track);
			fill_rounded (cr, 20, 145, std::max (6., (w - 40) * _part), 6, 3, blue);
		}));
		_window->add (*p);
		p->show ();
		Gtk::Window& main = ARDOUR_UI::instance ()->main_window ();
		int          x, y, w, h;
		main.get_position (x, y);
		main.get_size (w, h);
		_window->set_transient_for (main);
		_window->resize (px (wide), px (high));
		/* in the middle, and rather high, where the system puts its alerts */
		_window->move (x + (w - px (wide)) / 2, y + (h - px (high)) / 4);
		_window->show ();
	}
	_window->get_child ()->queue_draw ();
}

/* ---- sheet ---- */


Sheet::Face::Face (Sheet& s, double w, double h)
	: Area (w, h)
	, _s (s)
	, _hover (-1)
{
}

void
Sheet::Face::paint (cairo_t* cr, double w, double h)
{
	if (_s._mac > 0) {
		fill_rect (cr, 0, 0, w, h, mac_back);
		text (cr, _s._title, _s._mac, 16, 13, 0x9fa3a5ff, Left, 600, w - _s._mac - 20);
	} else if (_s._flat) {
		fill_rect (cr, 0, 0, w, h, 0x2a2a2aff);
		text (cr, _s._title, w / 2, 12.5, 13, 0xffffffff, Center, 600);
	} else {
		fill_rect (cr, 0, 0, w, h, 0x1b1b1bff);
		fill_rect (cr, 0, 0, w, title_h, 0x212121ff);
		fill_rect (cr, 0, 0, w, 1, 0x333333ff);
		text (cr, _s._title, w / 2, title_h / 2, 13.5, 0xffffffff, Center, 400);
	}
	_s.body (cr, w, h);
	for (size_t i = 0; i < _s._buttons.size (); ++i) {
		Button const& b   = _s._buttons[i];
		const bool    hot = _hover == (int) i;
		if (b.label.empty ()) {
			continue; /* the body has painted it */
		}
		if (_s._mac > 0) {
			fill_rounded (cr, b.x, b.y, b.w, b.h, 6, b.primary ? (hot ? 0x2b8fffff : mac_blue) : hot ? 0x454a4dff : mac_field);
			text (cr, b.label, b.x + b.w / 2, b.y + b.h / 2, 13, 0xffffffff, Center, 500);
			continue;
		}
		if (_s._flat) {
			const bool round = b.label == "?";
			fill_rounded (cr, b.x, b.y, b.w, b.h, round ? b.w / 2 : 5, b.primary ? (hot ? 0x4a89ffff : 0x3077feff) : hot ? 0x444444ff : 0x383838ff);
			text (cr, b.label, b.x + b.w / 2, b.y + b.h / 2, 13, 0xf4f4f4ff, Center, 400);
			continue;
		}
		if (b.primary) {
			/* it has the focus */
			fill_rounded (cr, b.x - 3, b.y - 3, b.w + 6, b.h + 6, 8, 0x5b8dffff);
			fill_rounded (cr, b.x - 1, b.y - 1, b.w + 2, b.h + 2, 6, 0x1b1b1bff);
		}
		fill_rounded (cr, b.x, b.y, b.w, b.h, 5, b.primary ? (hot ? 0x4577ffff : 0x2b64f9ff) : b.small ? (hot ? 0x404040ff : 0x333333ff) : hot ? 0x474747ff : 0x3a3a3aff);
		text (cr, b.label, b.x + b.w / 2, b.y + b.h / 2, 13, 0xecececff, Center);
	}
}

/** 24 high */
void
Sheet::mac_choice (cairo_t* cr, double x, double y, double w, std::string const& s, bool usable, bool hover)
{
	const Color a = usable ? 0xff : 0x66;
	fill_rounded (cr, x, y, w, 24, 6, ((hover && usable ? 0x3e4447ff : mac_field) & 0xffffff00) | a);
	text (cr, s, x + 12, y + 12, 13, 0xececec00 | a, Left, 500, w - 40);
	icon (cr, "sube_baja", x + w - 20, y + 6, 12, 0xd0d0d000 | a);
}

void
Sheet::mac_check (cairo_t* cr, double x, double yc, bool on, std::string const& s, bool usable, bool round)
{
	const Color a = usable ? 0xff : 0x55;
	fill_rounded (cr, x, yc - 8, 16, 16, round ? 8 : 4, ((on ? mac_blue : 0x42474aff) & 0xffffff00) | a);
	if (on && round) {
		fill_rounded (cr, x + 5, yc - 3, 6, 6, 3, 0xffffff00 | a);
	} else if (on) {
		cairo_new_path (cr);
		cairo_move_to (cr, x + 4, yc + .2);
		cairo_line_to (cr, x + 7, yc + 3.4);
		cairo_line_to (cr, x + 12, yc - 3.6);
		set_color (cr, 0xffffff00 | a);
		cairo_set_line_width (cr, 1.9);
		cairo_stroke (cr);
	}
	text (cr, s, x + 22, yc, 13, 0xdcddde00 | a, Left, 500);
}

cairo_surface_t*
Sheet::Face::picture (int w, int h)
{
	cairo_surface_t* s  = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, w, h);
	cairo_t*         cr = cairo_create (s);
	cairo_scale (cr, scale (), scale ());
	paint (cr, w / scale (), h / scale ());
	cairo_destroy (cr);
	return s;
}

int
Sheet::Face::at (double x, double y) const
{
	for (size_t i = 0; i < _s._buttons.size (); ++i) {
		Button const& b = _s._buttons[i];
		if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) {
			return i;
		}
	}
	return -1;
}

bool
Sheet::Face::on_button_press_event (GdkEventButton* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	const int    i = at (x, y);
	if (ev->button != 1 || (ev->type != GDK_BUTTON_PRESS && ev->type != GDK_2BUTTON_PRESS)) {
		return true;
	}
	if (i >= 0 && ev->type == GDK_BUTTON_PRESS) {
		const std::function<void ()> f = _s._buttons[i].run;
		f ();
	} else if (y < title_h) {
		_s.begin_move_drag (ev->button, (int) ev->x_root, (int) ev->y_root, ev->time);
	} else if (i < 0 && ev->type == GDK_BUTTON_PRESS) {
		_s.body_press (x, y);
	}
	return ev->type == GDK_BUTTON_PRESS;
}

bool
Sheet::Face::on_motion_notify_event (GdkEventMotion* ev)
{
	const int i = at (ev->x / scale (), ev->y / scale ());
	if (i != _hover) {
		_hover = i;
		queue_draw ();
	}
	_s.body_motion (ev->x / scale (), ev->y / scale ());
	return false;
}

bool
Sheet::Face::on_leave_notify_event (GdkEventCrossing*)
{
	_hover = -1;
	_s.body_motion (-1, -1);
	queue_draw ();
	return false;
}

Sheet::Sheet (std::string const& title, double w, double h, bool flat)
	: Gtk::Dialog (title, true)
	, _veiled (true)
	, _grows (false)
	, _w (w)
	, _h (h)
	, _flat (flat)
	, _title (title)
	, _area (*this, w, h)
{
	set_name ("LogicSheet");
	plain_window (*this);
	set_resizable (false);
	set_border_width (0);
	set_has_separator (false);
	get_vbox ()->set_spacing (0);
	get_vbox ()->set_border_width (0);
	get_action_area ()->set_no_show_all ();
	get_action_area ()->hide ();
	get_vbox ()->pack_start (_area, true, true);
	_area.show ();
}

Sheet::~Sheet ()
{
}

/** GDK makes every popup topmost, but not a dialog: without this the veil may
 * end up over its own sheet and take all the clicks. */
static void
veil_below (Gtk::Window& veil, Gtk::Window& sheet)
{
	HWND       v     = (HWND) GDK_WINDOW_HWND (gtk_widget_get_window (GTK_WIDGET (veil.gobj ())));
	HWND       s     = (HWND) GDK_WINDOW_HWND (gtk_widget_get_window (GTK_WIDGET (sheet.gobj ())));
	const UINT flags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE;
	SetWindowPos (v, HWND_NOTOPMOST, 0, 0, 0, 0, flags);
	SetWindowPos (s, HWND_TOP, 0, 0, 0, 0, flags);
	SetWindowPos (v, s, 0, 0, 0, 0, flags | SWP_NOOWNERZORDER);
}

void
Sheet::open_window ()
{
	if (is_visible ()) {
		present ();
		return;
	}
	Gtk::Window& main = ARDOUR_UI::instance ()->main_window ();
	int          x = 0, y = 0, w = px (_w), h = px (_h);
	if (main.get_mapped ()) {
		main.get_window ()->get_origin (x, y);
		main.get_size (w, h);
	}
	set_modal (false);
	set_transient_for (main);
	set_position (Gtk::WIN_POS_NONE);
	x += (w - px (_w)) / 2;
	y += (h - px (_h)) / 2;
	move (x, y);
	show ();
	move (x, y);
	set_opacity (1);
}

std::vector<std::string>
Sheet::button_labels () const
{
	std::vector<std::string> v;
	for (Button const& b : _buttons) {
		v.push_back (b.label);
	}
	return v;
}

bool
Sheet::press_button (std::string const& label)
{
	for (Button const& b : _buttons) {
		if (b.label == label) {
			const std::function<void ()> f = b.run;
			f ();
			return true;
		}
	}
	return false;
}

std::string
Sheet::set_field (std::string const&, std::string const&)
{
	return "This dialog has no fields that can be set from here";
}

bool Sheet::_fading = false;

int
Sheet::run ()
{
	_fading = true;
	remote_waits (_title);
	Gtk::Window& main = ARDOUR_UI::instance ()->main_window ();
	int          x = 0, y = 0, w, h;
	const bool   over = main.get_mapped ();
	if (over) {
		/* the inside of the window: a maximized one is larger than the screen */
		main.get_window ()->get_origin (x, y);
		main.get_size (w, h);
	} else {
		/* a project that is being opened may ask before there is a window */
		Gdk::Rectangle r;
		get_screen ()->get_monitor_geometry (get_screen ()->get_primary_monitor (), r);
		w = px (_w);
		h = px (_h);
		x = r.get_x () + (r.get_width () - w) / 2;
		y = r.get_y () + (r.get_height () - h) / 2;
	}

	_veil.reset (new Gtk::Window (Gtk::WINDOW_POPUP));
	if (over) {
		_veil->set_transient_for (main);
	}
	_veil->modify_bg (Gtk::STATE_NORMAL, Gdk::Color ("#171717"));
	_veil->resize (w, h);
	_veil->move (x, y);
	_veil->set_opacity (0);
	_veil->show ();

	set_transient_for (*_veil);
	const int own_w = px (_w), own_h = px (_h);
	set_position (Gtk::WIN_POS_NONE);
	const int at_x = x + (w - own_w) / 2, at_y = y + (h - own_h) / 2;
	move (at_x, at_y);
	set_opacity (0);
	_veil->set_opacity (0);
	show ();
	move (at_x, at_y);
	veil_below (*_veil, *this);
	if (_grows) {
		cairo_surface_t* s = _area.picture (own_w, own_h);
		grow_alert (s, at_x, at_y);
		cairo_surface_destroy (s);
		set_opacity (1);
	} else {
		fade (0, 1, 170);
	}
	/* the main window may have been still settling after loading a project */
	veil_below (*_veil, *this);
	_fading     = false;
	const int r = Gtk::Dialog::run ();
	_fading     = true;
	if (!_grows) {
		fade (1, 0, 230);
	}
	hide ();
	_fading = false;
	_veil.reset ();
	if (over) {
		main.present ();
	}
	return r;
}

/** the window and the veil at once; nothing moves nor changes its size */
void
Sheet::fade (double from, double to, int ms)
{
	const gint64 t0 = g_get_monotonic_time ();
	for (double t = 0; t < 1;) {
		t = std::min (1., (g_get_monotonic_time () - t0) / (ms * 1000.));
		const double o = from + (to - from) * t;
		set_opacity (o);
		_veil->set_opacity (_veiled ? .65 * o : 0);
		while (gtk_events_pending ()) {
			gtk_main_iteration ();
		}
		Timers::wait_for_screen ();
	}
}

void
Sheet::resize_sheet (double w, double h)
{
	_w = w;
	_h = h;
	_area.set_design_size (w, h);
}

void
Sheet::popup_over (std::vector<std::string> const& names, int now, double x, double yc, double w, std::vector<std::pair<int, std::string>> const& heads, std::function<void (int)> f)
{
	Gtk::Menu* m = fresh (_menu);
	size_t     at = 0;
	for (size_t i = 0; i < names.size (); ++i) {
		for (auto const& h : heads) {
			if (h.first == (int) i) {
				if (i) {
					separator (*m);
				}
				item (*m, h.second, [] () {}, false);
			}
		}
		if ((int) i == now) {
			at = m->items ().size ();
		}
		check_item (*m, names[i], (int) i == now, [f, i, this] () {
			f (i);
			redraw ();
		});
	}
	m->show_all ();
	m->set_size_request (px (w), -1);
	double y = 0;
	size_t n = 0;
	for (auto& i : m->items ()) {
		const double h = i.size_request ().height;
		if (n++ == at) {
			y += h / 2;
			break;
		}
		y += h;
	}
	popup_below (*m, _area, x, std::max (0., yc - (y + 3) / scale () - 6));
}

bool
Sheet::on_key_press_event (GdkEventKey* ev)
{
	if (ev->keyval == GDK_Escape) {
		response (Gtk::RESPONSE_CANCEL);
		return true;
	}
	if (ev->keyval == GDK_Return || ev->keyval == GDK_KP_Enter) {
		for (auto const& b : _buttons) {
			if (b.primary) {
				const std::function<void ()> f = b.run;
				f ();
				return true;
			}
		}
	}
	return Gtk::Dialog::on_key_press_event (ev);
}

void
Sheet::popup (std::vector<std::string> const& names, int now, double x, double y, std::function<void (int)> f)
{
	Gtk::Menu* m = fresh (_menu);
	for (size_t i = 0; i < names.size (); ++i) {
		check_item (*m, names[i], (int) i == now, [f, i, this] () {
			f (i);
			redraw ();
		});
	}
	popup_below (*m, _area, x, y);
}

/* ---- cards ---- */

static const double card_w = 176, card_h = 142.4;

CardDialog::CardDialog (std::string const& title, std::vector<Card> const& c, int chosen, bool count, std::string const& ok)
	: Sheet (title, std::max (460., 44 + c.size () * card_w + (c.size () - 1) * 12), title_h + 18 + card_h + 18 + (count ? 31 : 0) + 22 + 26 + 18)
	, _cards (c)
	, _chosen (chosen)
	, _hover (-1)
	, _count (1)
	, _with_count (count)
{
	const double w = sheet_width (), h = sheet_height (), pw = text_width (ok, 13) + 34, cw = text_width (_("Cancel"), 13) + 34;
	_buttons.push_back ({ _("Cancel"), w - 22 - pw - 9 - cw, h - 44, cw, false, [this] () { response (Gtk::RESPONSE_CANCEL); } });
	_buttons.push_back ({ ok, w - 22 - pw, h - 44, pw, true, [this] () { response (Gtk::RESPONSE_OK); } });
	if (count) {
		const double y = title_h + 18 + card_h + 18 + 4, x = 22 + 118 + 10;
		_buttons.push_back ({ "\u2212", x, y, 25, false, [this] () { _count = std::max (1, _count - 1); redraw (); }, 23, true });
		_buttons.push_back ({ "+", x + 53, y, 25, false, [this] () { _count = std::min (64, _count + 1); redraw (); }, 23, true });
	}
}

int
CardDialog::card_at (double x, double y) const
{
	const double x0 = (area_width () - (_cards.size () * card_w + (_cards.size () - 1) * 12)) / 2;
	for (size_t i = 0; i < _cards.size (); ++i) {
		const double cx = x0 + i * (card_w + 12);
		if (x >= cx && x < cx + card_w && y >= title_h + 18 && y < title_h + 18 + card_h) {
			return i;
		}
	}
	return -1;
}

void
CardDialog::body (cairo_t* cr, double w, double)
{
	const double x0 = (w - (_cards.size () * card_w + (_cards.size () - 1) * 12)) / 2, y = title_h + 18;
	for (size_t i = 0; i < _cards.size (); ++i) {
		Card const&  c  = _cards[i];
		const double x  = x0 + i * (card_w + 12), cx = x + card_w / 2;
		const bool   on = _chosen == (int) i;
		if (on) {
			Color m = 0xff;
			for (int s = 8; s <= 24; s += 8) {
				m |= (Color) rint (((c.color >> s) & 255) * .12 + 0x25 * .88) << s;
			}
			fill_rounded (cr, x - 2.5, y - 2.5, card_w + 5, card_h + 5, 13.5, c.color);
			fill_rounded (cr, x, y, card_w, card_h, 11, m);
		} else {
			fill_rounded (cr, x - 1, y - 1, card_w + 2, card_h + 2, 12, 0x333333ff);
			fill_rounded (cr, x, y, card_w, card_h, 11, _hover == (int) i ? 0x2c2c2cff : 0x252525ff);
		}
		const double r = 29 * (on ? 1.07 : 1), is = 30 * (on ? 1.07 : 1);
		cairo_new_path (cr);
		cairo_arc (cr, cx, y + 49, r, 0, 2 * M_PI);
		set_color (cr, c.color);
		cairo_fill (cr);
		icon (cr, c.icon, cx - is / 2, y + 49 - is / 2, is, 0xffffffff, c.color);
		text (cr, c.name, cx, y + 98, 13, 0xffffffff, Center, 400);
		text (cr, c.text, cx, y + 119.5, 11.5, 0x999999ff, Center, 300, card_w - 12);
	}
	if (_with_count) {
		const double yc = y + card_h + 18 + 15.5;
		text (cr, _("Number of tracks"), 140, yc - 8, 13, 0xbbbbbbff, Right);
		text (cr, _("to create:"), 140, yc + 8, 13, 0xbbbbbbff, Right);
		text (cr, string_compose ("%1", _count), 150 + 39, yc, 13, 0xecececff, Center, 400, 0, Tabular);
	}
}

double
CardDialog::area_width () const
{
	return std::max (460., 44 + _cards.size () * card_w + (_cards.size () - 1) * 12);
}

void
CardDialog::body_press (double x, double y)
{
	const int i = card_at (x, y);
	if (i >= 0) {
		_chosen = i;
		redraw ();
	}
}

void
CardDialog::body_motion (double x, double y)
{
	const int i = card_at (x, y);
	if (i != _hover) {
		_hover = i;
		redraw ();
	}
}

/* ---- new tracks ---- */

std::vector<std::shared_ptr<Route>>
create_tracks (Editor& e, TrackKind kind, uint32_t n, PluginInfoPtr const* instrument, char const* name, Color color, int inputs, std::shared_ptr<Route> after)
{
	std::vector<std::shared_ptr<Route>> all;
	Session* s = e.session ();
	if (!s || !s->writable () || s->actively_recording ()) {
		return all;
	}
	auto named = [&] (std::string const& usual, uint32_t i) {
		return !name ? usual : n == 1 ? std::string (name) : string_compose ("%1 %2", name, i + 1);
	};

	/* below the selected track */
	PresentationInfo::order_t order = PresentationInfo::max_order;
	if (after) {
		order = after->presentation_info ().order () + 1;
	} else if (RouteTimeAxisView* t = selected_track (e)) {
		if (!t->route ()->is_singleton ()) {
			order = t->route ()->presentation_info ().order () + 1;
		}
	}
	int inst = 0, audio = 0, bus = 0;
	for (auto const& r : held (s->get_routes ())) {
		std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (r);
		if (!t) {
			bus += !r->is_singleton ();
		} else if (t->data_type () == DataType::MIDI) {
			++inst;
		} else {
			++audio;
		}
	}
	if (kind == InstrumentTracks || kind == PatternTracks || kind == MidiTracks) {
		const ChanCount in (DataType::MIDI, 1), out (DataType::MIDI, 1);
		InstrumentSelector sel (InstrumentSelector::ForTrackDefault);
		PluginInfoPtr      pi = kind == MidiTracks ? PluginInfoPtr () : instrument ? *instrument : sel.selected_instrument ();
		Progress           progress (_("Creating tracks…"));
		for (uint32_t i = 0; i < n; ++i) {
			progress.at (i + 1, n);
			auto made = s->new_midi_track (in, out, true, pi, 0, std::shared_ptr<RouteGroup> (), 1, named (string_compose (kind == MidiTracks ? _("MIDI %1") : _("Inst %1"), inst + i + 1), i), order == PresentationInfo::max_order ? order : order + i, Normal, true);
			if (made.empty ()) {
				break;
			}
			std::shared_ptr<MidiTrack> t = made.front ();
			t->presentation_info ().set_color (color ? color : 0x35c04fff);
			all.push_back (t);
			if (kind == PatternTracks) {
				/* a pattern of one bar at the playhead's bar */
				const TempoMap::SharedPtr map (TempoMap::use ());
				const BBT_Time            b0  = map->bbt_at (timepos_t (s->transport_sample ())).round_down_to_bar ();
				RouteTimeAxisView*        rtv = dynamic_cast<RouteTimeAxisView*> (static_cast<PublicEditor&> (e).time_axis_view_from_stripable (t));
				MidiTimeAxisView*         mtv = dynamic_cast<MidiTimeAxisView*> (rtv);
				if (mtv) {
					const Beats             a (map->quarters_at (BBT_Argument (b0))), b (map->quarters_at (BBT_Argument (b0.bars + 1, 1, 0)));
					std::shared_ptr<Region> r = mtv->add_region (timepos_t (a), timecnt_t (b - a, timepos_t (a)), true);
					if (std::shared_ptr<MidiRegion> mr = std::dynamic_pointer_cast<MidiRegion> (r)) {
						StepGrid::set_pattern (mr, true);
						r->set_name (t->name ());
					}
				}
			}
		}
	} else if (kind == AudioTracks) {
		auto made = s->new_audio_track (inputs, 2, std::shared_ptr<RouteGroup> (), n, n == 1 ? named (string_compose (_("Audio %1"), audio + 1), 0) : std::string (name ? name : _("Audio")), order, Normal, false);
		/* all of them hear the first input. Ardour would give each one the next, and a
		 * microphone that is only in the first was not heard in the second track */
		std::vector<std::string> in;
		AudioEngine::instance ()->get_physical_inputs (DataType::AUDIO, in);
		for (auto const& t : made) {
			for (int c = 0; c < inputs && c < (int) in.size (); ++c) {
				if (std::shared_ptr<Port> p = t->input ()->nth (c)) {
					t->input ()->connect (p, in[c]);
				}
			}
			t->presentation_info ().set_color (color ? color : 0x366eabff);
			all.push_back (t);
		}
	} else {
		RouteList made = s->new_audio_route (2, 2, std::shared_ptr<RouteGroup> (), n, n == 1 ? string_compose (_("Bus %1"), bus + 1) : std::string (_("Bus")), PresentationInfo::AudioBus, order);
		for (auto const& r : made) {
			r->presentation_info ().set_color (0xe6a02eff);
			all.push_back (r);
		}
	}
	return all;
}

} // namespace Logic
