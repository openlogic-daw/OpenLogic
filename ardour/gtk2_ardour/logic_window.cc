/*
 * OpenLogic - top bar of the main window, which replaces the caption
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <cmath>

#include <ytkmm/window.h>

#include <windows.h>
#include <ydk/gdkwin32.h>

#include "logic_window.h"
#include "ui_config.h"

#include "pbd/i18n.h"

namespace Logic {

static const double max_title = 420;

bool
is_maximized (Gtk::Window& w)
{
	Glib::RefPtr<Gdk::Window> g = w.get_window ();
	return g && (g->get_state () & Gdk::WINDOW_STATE_MAXIMIZED);
}

/* 10 + three lights of 13 with gaps of 11 + 12 */
Caption::Caption (What w)
	: Area (w == Buttons ? 10 + 61 + 12 : w == Title ? 0 : -1, 26)
	, _what (w)
	, _over (false)
	, _unsaved (false)
	, _pressed (-1)
{
	set_background (bar_color ());
	UIConfiguration::instance ().ParameterChanged.connect (sigc::mem_fun (*this, &Caption::look_changed));
}

void
Caption::look_changed (std::string const& p)
{
	if (p == "logic-look") {
		set_background (bar_color ());
	}
}

Gtk::Window*
Caption::window ()
{
	return dynamic_cast<Gtk::Window*> (get_toplevel ());
}

void
Caption::set_title (std::string const& s)
{
	if (s != _title) {
		_title = s;
		/* only what it needs: the menus come after it */
		set_design_size (s.empty () ? 0 : 18 + std::min (max_title, text_width (s, 13, 500)) + 16, 26);
		queue_draw ();
	}
}

void
Caption::set_unsaved (bool yn)
{
	if (yn != _unsaved) {
		_unsaved = yn;
		queue_draw ();
	}
}

void
Caption::on_realize ()
{
	Area::on_realize ();
	if (Gtk::Window* w = window ()) {
		/* grey while another window has the focus */
		w->property_is_active ().signal_changed ().connect (sigc::mem_fun (*this, &Caption::queue_draw));
	}
}

int
Caption::light_at (double x, double y) const
{
	if (_what == Buttons && y > 5 && y < 26) {
		for (int i = 0; i < 3; ++i) {
			if (fabs (x - (16.5 + i * 24)) < 10) {
				return i;
			}
		}
	}
	return -1;
}

void
Caption::paint (cairo_t* cr, double, double)
{
	Gtk::Window* win    = window ();
	const bool   active = !win || win->property_is_active ();

	if (_what == Space) {
		return;
	}
	if (_what == Title) {
		if (!_title.empty ()) {
			icon (cr, "documento", 0, 16 - 6.5, 13, logic11 () ? 0x5a5a5aff : active ? 0x868686ff : 0x5c5c5cff, bar_color ());
			text (cr, _title, 18, 16, 13, logic11 () ? (active ? 0x303030ff : 0x666666ff) : active ? 0x9d9d9dff : 0x686868ff, Left, 500, max_title);
		}
		return;
	}

	static Color const lights[] = { 0xff5f57ff, 0xfebc2eff, 0x28c840ff };
	for (int i = 0; i < 3; ++i) {
		const double cx = 16.5 + i * 24, cy = 16;
		cairo_arc (cr, cx, cy, 6.5, 0, 2 * M_PI);
		set_color (cr, active || _over ? lights[i] : 0x4b4e4fff);
		cairo_fill (cr);
		cairo_arc (cr, cx, cy, 6.25, 0, 2 * M_PI);
		set_color (cr, 0x00000055);
		cairo_set_line_width (cr, .5);
		cairo_stroke (cr);
		if (i == 0 && _unsaved && !_over) {
			cairo_arc (cr, cx, cy, 2.1, 0, 2 * M_PI);
			set_color (cr, active ? 0x7d1f1aff : 0x202425ff);
			cairo_fill (cr);
		}
		if (_over) {
			set_color (cr, 0x000000a0);
			cairo_set_line_width (cr, 1.3);
			cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
			if (i == 0) {
				cairo_move_to (cr, cx - 2.3, cy - 2.3);
				cairo_line_to (cr, cx + 2.3, cy + 2.3);
				cairo_move_to (cr, cx + 2.3, cy - 2.3);
				cairo_line_to (cr, cx - 2.3, cy + 2.3);
			} else {
				cairo_move_to (cr, cx - 3, cy);
				cairo_line_to (cr, cx + 3, cy);
				if (i == 2) {
					cairo_move_to (cr, cx, cy - 3);
					cairo_line_to (cr, cx, cy + 3);
				}
			}
			cairo_stroke (cr);
		}
	}
}

bool
Caption::on_button_press_event (GdkEventButton* ev)
{
	Gtk::Window* w = window ();
	if (!w || ev->button != 1) {
		return false;
	}
	_pressed = light_at (ev->x / scale (), ev->y / scale ());
	if (_pressed >= 0) {
		return true;
	}
	if (ev->type == GDK_2BUTTON_PRESS) {
		is_maximized (*w) ? w->unmaximize () : w->maximize ();
	} else if (ev->type == GDK_BUTTON_PRESS) {
		/* the system moves the window, with its snapping */
		HWND h = (HWND) GDK_WINDOW_HWND (gtk_widget_get_window (GTK_WIDGET (w->gobj ())));
		gdk_pointer_ungrab (ev->time);
		ReleaseCapture ();
		PostMessage (h, WM_SYSCOMMAND, SC_MOVE | HTCAPTION, 0);
	}
	return true;
}

bool
Caption::on_button_release_event (GdkEventButton* ev)
{
	const int    i = light_at (ev->x / scale (), ev->y / scale ());
	Gtk::Window* w = window ();
	if (w && i >= 0 && i == _pressed) {
		if (i == 0) {
			/* same path as the button of the system: asks for unsaved changes */
			GdkEvent* e   = gdk_event_new (GDK_DELETE);
			e->any.window = GDK_WINDOW (g_object_ref (gtk_widget_get_window (GTK_WIDGET (w->gobj ()))));
			gtk_main_do_event (e);
			gdk_event_free (e);
		} else if (i == 1) {
			w->iconify ();
		} else {
			is_maximized (*w) ? w->unmaximize () : w->maximize ();
		}
	}
	_pressed = -1;
	return true;
}

bool
Caption::on_motion_notify_event (GdkEventMotion* ev)
{
	const bool o = light_at (ev->x / scale (), ev->y / scale ()) >= 0;
	if (o != _over) {
		_over = o;
		queue_draw ();
	}
	return false;
}

bool
Caption::on_leave_notify_event (GdkEventCrossing*)
{
	if (_over) {
		_over = false;
		queue_draw ();
	}
	return false;
}

static WNDPROC old_proc = 0;

static LRESULT CALLBACK
caption_proc (HWND h, UINT msg, WPARAM wp, LPARAM lp)
{
	if (msg == WM_NCCALCSIZE && wp) {
		NCCALCSIZE_PARAMS* p   = (NCCALCSIZE_PARAMS*) lp;
		const LONG         top = p->rgrc[0].top;
		const LRESULT      r   = DefWindowProcW (h, msg, wp, lp);
		p->rgrc[0].top         = top;
		if (IsZoomed (h)) {
			/* a maximized window is larger than the screen by its borders */
			p->rgrc[0].top += GetSystemMetrics (SM_CYSIZEFRAME) + GetSystemMetrics (SM_CXPADDEDBORDER);
		}
		return r;
	}
	return CallWindowProcW (old_proc, h, msg, wp, lp);
}

void
remove_caption (Gtk::Window& w)
{
	HWND h = (HWND) GDK_WINDOW_HWND (gtk_widget_get_window (GTK_WIDGET (w.gobj ())));
	if (!h || old_proc) {
		return;
	}
	old_proc = (WNDPROC) SetWindowLongPtrW (h, GWLP_WNDPROC, (LONG_PTR) caption_proc);
	SetWindowPos (h, 0, 0, 0, 0, 0, SWP_FRAMECHANGED | SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
}

int
removed_caption (Gtk::Window& w)
{
	GdkWindow* g = gtk_widget_get_window (GTK_WIDGET (w.gobj ()));
	if (!g || !old_proc || is_maximized (w)) {
		return 0;
	}
	HWND h = (HWND) GDK_WINDOW_HWND (g);
	RECT r = { 0, 0, 0, 0 };
	/* as GDK does */
	AdjustWindowRectEx (&r, GetWindowLong (h, GWL_STYLE), FALSE, GetWindowLong (h, GWL_EXSTYLE));
	return -r.top;
}

} // namespace Logic
