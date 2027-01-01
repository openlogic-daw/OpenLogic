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

/* three buttons, up to the right edge as in Windows, and the title just before them */
static const double button_w = 38, title_x = 12;

Caption::Caption (What w)
	: Area (w == Buttons ? 3 * button_w : w == Title ? 0 : -1, 26)
	, _what (w)
	, _over (-1)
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
		/* only what it needs: the rest of the bar is before it */
		set_design_size (s.empty () ? 0 : title_x + 18 + std::min (max_title, text_width ("*" + s, 13, 500)) + 16, 26);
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
Caption::button_at (double x, double y) const
{
	if (_what == Buttons && x >= 0 && y >= 0 && y < 26 && x < 3 * button_w) {
		return (int) (x / button_w);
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
			icon (cr, "documento", title_x, 16 - 6.5, 13, logic11 () ? 0x5a5a5aff : active ? 0x868686ff : 0x5c5c5cff, bar_color ());
			text (cr, _unsaved ? "*" + _title : _title, title_x + 18, 16, 13, logic11 () ? (active ? 0x303030ff : 0x666666ff) : active ? 0x9d9d9dff : 0x686868ff, Left, 500, max_title);
		}
		return;
	}

	const Color  rest     = logic11 () ? (active ? 0x303030ff : 0x8a8a8aff) : active ? 0xd0d0d0ff : 0x686868ff;
	const WindowButton what[] = { MinimizeButton, win && is_maximized (*win) ? RestoreButton : MaximizeButton, CloseButton };
	for (int i = 0; i < 3; ++i) {
		const bool over = _over == i;
		if (over) {
			fill_rect (cr, i * button_w, 0, button_w, 26, i == 2 ? 0xc42b1cff : logic11 () ? 0x00000018 : 0xffffff1c);
		}
		window_button (cr, what[i], (i + .5) * button_w, 14, over && i == 2 ? 0xffffffff : over && !logic11 () ? 0xffffffff : rest);
	}
}

bool
Caption::on_button_press_event (GdkEventButton* ev)
{
	Gtk::Window* w = window ();
	if (!w || ev->button != 1) {
		return false;
	}
	_pressed = button_at (ev->x / scale (), ev->y / scale ());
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
	const int    i = button_at (ev->x / scale (), ev->y / scale ());
	Gtk::Window* w = window ();
	if (w && i >= 0 && i == _pressed) {
		if (i == 2) {
			/* same path as the button of the system: asks for unsaved changes */
			GdkEvent* e   = gdk_event_new (GDK_DELETE);
			e->any.window = GDK_WINDOW (g_object_ref (gtk_widget_get_window (GTK_WIDGET (w->gobj ()))));
			gtk_main_do_event (e);
			gdk_event_free (e);
		} else if (i == 0) {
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
	const int o = button_at (ev->x / scale (), ev->y / scale ());
	if (o != _over) {
		_over = o;
		queue_draw ();
	}
	return false;
}

bool
Caption::on_leave_notify_event (GdkEventCrossing*)
{
	if (_over >= 0) {
		_over = -1;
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
