/*
 * OpenLogic - widgets drawn with the measures of the design mock-up (maqueta/)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <unordered_map>

#include <windows.h>
#undef Rectangle
#include <pango/pangocairo.h>

#include <ytkmm/entry.h>
#include <ytkmm/label.h>
#include <ytkmm/box.h>
#include <ytkmm/toggleaction.h>
#include <ytkmm/window.h>

#include "ardour/filesystem_paths.h"
#include "gtkmm2ext/keyboard.h"
#include "gtkmm2ext/painting.h"
#include "pbd/file_utils.h"
#include "pbd/search_path.h"
#include "pbd/strsplit.h"

#include "logic_forms.h"
#include "logic_widgets.h"
#include "timers.h"
#include "ui_config.h"

#include "pbd/i18n.h"

namespace Logic {

bool
logic11 ()
{
	return UIConfiguration::instance ().get_logic_look () == 1;
}

Color
bar_color ()
{
	return logic11 () ? 0xa0a0a0ff : 0x202425ff;
}

double
meter_fall ()
{
	return UIConfiguration::instance ().get_logic_meter_fall ();
}

double
meter_hold ()
{
	return UIConfiguration::instance ().get_logic_meter_hold ();
}

/* ---- area ---- */

Area::Area (double w, double h)
	: _bg (0)
{
	set_visible_window (false);
	add_events (Gdk::BUTTON_PRESS_MASK | Gdk::BUTTON_RELEASE_MASK | Gdk::POINTER_MOTION_MASK | Gdk::SCROLL_MASK | Gdk::ENTER_NOTIFY_MASK | Gdk::LEAVE_NOTIFY_MASK);
	set_design_size (w, h);
}

void
Area::set_design_size (double w, double h)
{
	set_size_request (w < 0 ? -1 : (int) ceil (w * scale () - .01), h < 0 ? -1 : (int) ceil (h * scale () - .01));
}

void
Area::draw_part (double x, double w)
{
	const Gtk::Allocation a = get_allocation ();
	const double          s = scale ();
	const int             l = std::max (0, (int) floor (x * s)), e = (int) std::min<double> (a.get_width (), ceil ((x + w) * s));
	if (e > l) {
		queue_draw_area (a.get_x () + l, a.get_y (), e - l, a.get_height ());
	}
}

double
Area::design_width () const
{
	return get_allocation ().get_width () / scale ();
}

double
Area::design_height () const
{
	return get_allocation ().get_height () / scale ();
}

void
Area::set_tip (std::string const& t)
{
	if (t != _tip) {
		_tip = t;
		/* only the first line: the title, as in Logic's tool tips */
		set_tooltip_text (t.substr (0, t.find ('\n')));
		set_help (t);
	}
}

bool
Area::on_expose_event (GdkEventExpose* ev)
{
	const Gtk::Allocation a  = get_allocation ();
	/* without a colour of its own, what is under it stays */
	std::unique_ptr<Gtkmm2ext::Painting> memory (_bg ? new Gtkmm2ext::Painting (get_window ()->gobj (), ev->region) : 0);
	cairo_t*                             cr = memory ? cairo_reference (memory->cr ()) : gdk_cairo_create (get_window ()->gobj ());

	if (!memory) {
		gdk_cairo_region (cr, ev->region);
		cairo_clip (cr);
	}
	if (!get_visible_window ()) {
		cairo_translate (cr, a.get_x (), a.get_y ());
	}
	cairo_rectangle (cr, 0, 0, a.get_width (), a.get_height ());
	cairo_clip (cr);
	/* the control bar has its own colours already */
	const Skin before = set_skin (logic11 () && _bg != bar_color () ? skin () : NoSkin);
	if (_bg) {
		set_color (cr, _bg);
		cairo_paint (cr);
	}
	const double s = scale ();
	cairo_scale (cr, s, s);
	paint (cr, a.get_width () / s, a.get_height () / s);
	set_skin (before);
	cairo_destroy (cr);
	memory.reset ();
	return Gtk::EventBox::on_expose_event (ev);
}

/* ---- edge of a panel ---- */

static const double edge_reach = 3;

PanelEdge::PanelEdge (std::function<double ()> width, std::function<bool (double)> move, std::function<void ()> done)
	: Area (2, -1)
	, _width (width)
	, _move (move)
	, _done (done)
{
}

PanelEdge::~PanelEdge ()
{
	if (_reach) {
		gdk_window_set_user_data (_reach, 0);
		gdk_window_destroy (_reach);
	}
}

void
PanelEdge::paint (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x000000ff);
}

void
PanelEdge::on_realize ()
{
	Area::on_realize ();
	GdkWindowAttr a;
	memset (&a, 0, sizeof (a));
	a.window_type = GDK_WINDOW_CHILD;
	a.wclass      = GDK_INPUT_ONLY;
	a.width       = a.height = 1;
	a.event_mask  = GDK_BUTTON_PRESS_MASK | GDK_BUTTON_RELEASE_MASK | GDK_POINTER_MOTION_MASK;
	a.cursor      = gdk_cursor_new (GDK_SB_H_DOUBLE_ARROW);
	_reach        = gdk_window_new (get_window ()->gobj (), &a, GDK_WA_X | GDK_WA_Y | GDK_WA_CURSOR);
	gdk_cursor_unref (a.cursor);
	gdk_window_set_user_data (_reach, gobj ());
	place ();
}

void
PanelEdge::on_unrealize ()
{
	if (_reach) {
		gdk_window_set_user_data (_reach, 0);
		gdk_window_destroy (_reach);
		_reach = 0;
	}
	Area::on_unrealize ();
}

void
PanelEdge::on_map ()
{
	Area::on_map ();
	if (_reach) {
		gdk_window_show (_reach);
	}
}

void
PanelEdge::on_unmap ()
{
	_held = false;
	if (_reach) {
		gdk_window_hide (_reach);
	}
	Area::on_unmap ();
}

void
PanelEdge::place ()
{
	if (_reach) {
		const Gtk::Allocation a = get_allocation ();
		const int             r = px (edge_reach);
		gdk_window_move_resize (_reach, a.get_x () - r, a.get_y (), a.get_width () + 2 * r, std::max (1, a.get_height ()));
		gdk_window_raise (_reach);
	}
}

void
PanelEdge::on_size_allocate (Gtk::Allocation& a)
{
	Area::on_size_allocate (a);
	place ();
}

bool
PanelEdge::on_button_press_event (GdkEventButton* ev)
{
	if (ev->button == 1 && ev->type == GDK_BUTTON_PRESS) {
		_held = true;
		_x    = ev->x_root;
		_from = _width ();
	}
	return true;
}

bool
PanelEdge::on_motion_notify_event (GdkEventMotion* ev)
{
	if (_held && _move (_from + (ev->x_root - _x) / scale ())) {
		_held = false;
	}
	return true;
}

bool
PanelEdge::on_button_release_event (GdkEventButton*)
{
	if (_held) {
		_held = false;
		_done ();
	}
	return true;
}

/* ---- menus and questions ---- */

struct MenuPlace {
	int x, y;
};

static void
position_menu (GtkMenu* menu, gint* x, gint* y, gboolean* push_in, gpointer data)
{
	MenuPlace* p = (MenuPlace*) data;
	*x           = p->x;
	*y           = p->y;
	GtkRequisition r;
	gtk_widget_size_request (GTK_WIDGET (menu), &r);
	GdkScreen*   scr = gtk_widget_get_screen (GTK_WIDGET (menu));
	GdkRectangle m;
	gdk_screen_get_monitor_geometry (scr, gdk_screen_get_monitor_at_point (scr, p->x, p->y), &m);
	/* not under the taskbar */
	MONITORINFO info;
	info.cbSize       = sizeof (info);
	const POINT middle = { m.x + m.width / 2 + GetSystemMetrics (SM_XVIRTUALSCREEN), m.y + m.height / 2 + GetSystemMetrics (SM_YVIRTUALSCREEN) };
	if (GetMonitorInfoW (MonitorFromPoint (middle, MONITOR_DEFAULTTONEAREST), &info)) {
		m.height = info.rcWork.bottom - info.rcMonitor.top;
	}
	if (*y + r.height > m.y + m.height) {
		*y = std::max (m.y, m.y + m.height - r.height);
	}
	if (*x + r.width > m.x + m.width) {
		*x = std::max (m.x, m.x + m.width - r.width);
	}
	*push_in = FALSE;
}

void
popup_below (Gtk::Menu& m, Gtk::Widget& w, double dx, double bottom)
{
	static MenuPlace p;
	GtkWidget*       g = w.gobj ();
	GtkAllocation    a;
	gdk_window_get_origin (gtk_widget_get_window (g), &p.x, &p.y);
	gtk_widget_get_allocation (g, &a);
	Gtk::EventBox* eb = dynamic_cast<Gtk::EventBox*> (&w);
	if (!gtk_widget_get_has_window (g) || (eb && !eb->get_visible_window ())) {
		p.x += a.x;
		p.y += a.y;
	}
	p.x += px (dx);
	p.y += (bottom < 0 ? a.height : px (bottom)) + 3;
	gtk_menu_popup (m.gobj (), 0, 0, &position_menu, &p, 1, gtk_get_current_event_time ());
}

/* ------------------------------------------------------------------ */

namespace {
class Asker : public Gtk::Window
{
public:
	Asker (std::string const& title, std::string const& value, std::function<void (std::string const&)> f)
		: _slot (f)
	{
		set_title (title);
		set_type_hint (Gdk::WINDOW_TYPE_HINT_DIALOG);
		set_resizable (false);
		plain_window (*this);
		modify_bg (Gtk::STATE_NORMAL, Gdk::Color ("#2a2a2a"));
		_label.modify_fg (Gtk::STATE_NORMAL, Gdk::Color ("#bbbbbb"));
		style_entry (_entry);
		set_border_width (px (12));
		_box.set_spacing (px (10));
		_label.set_text (title);
		_box.pack_start (_label, false, false);
		_box.pack_start (_entry, true, true);
		_entry.set_text (value);
		_entry.set_width_chars (18);
		_entry.signal_activate ().connect (sigc::mem_fun (*this, &Asker::done));
		add (_box);
		show_all_children ();
	}

private:
	void done ()
	{
		_slot (_entry.get_text ());
		hide ();
	}
	bool on_key_press_event (GdkEventKey* ev)
	{
		if (ev->keyval == GDK_Escape) {
			hide ();
			return true;
		}
		return gtk_window_propagate_key_event (gobj (), ev) || Gtk::Window::on_key_press_event (ev);
	}
	bool on_focus_out_event (GdkEventFocus* ev)
	{
		hide ();
		return Gtk::Window::on_focus_out_event (ev);
	}

	std::function<void (std::string const&)> _slot;
	Gtk::HBox                                _box;
	Gtk::Label                               _label;
	Gtk::Entry                               _entry;
};
} // namespace

void
ask (Gtk::Widget& w, std::string const& title, std::string const& value, std::function<void (std::string const&)> f)
{
	static std::unique_ptr<Asker> asker;
	asker.reset (new Asker (title, value, f));
	Gtk::Window* top = dynamic_cast<Gtk::Window*> (w.get_toplevel ());
	if (top) {
		asker->set_transient_for (*top);
	}
	int x, y;
	Gtk::Allocation a = w.get_allocation ();
	w.get_window ()->get_origin (x, y);
	x += a.get_x ();
	y += a.get_y ();
	/* in a large one, beside what was clicked */
	int px_, py_;
	gdk_display_get_pointer (gdk_display_get_default (), 0, &px_, &py_, 0);
	if ((a.get_width () > px (240) || a.get_height () > px (80)) && px_ >= x && px_ < x + a.get_width () && py_ >= y && py_ < y + a.get_height ()) {
		const Gtk::Requisition r = asker->size_request ();
		x = std::max (x, std::min (px_ - r.width / 2, x + a.get_width () - r.width));
		y = std::min (py_ + px (14), y + a.get_height ());
	} else {
		y += a.get_height ();
	}
	asker->move (x, y);
	asker->present ();
}

/* ---- time ---- */

double
Stopwatch::lap ()
{
	const gint64 now    = g_get_monotonic_time ();
	const double passed = _last ? std::min (.1, (now - _last) / 1e6) : 0;
	_last               = now;
	return passed;
}

bool
Every::operator() ()
{
	const gint64 now = g_get_monotonic_time ();
	if (now < _next) {
		return false;
	}
	_next = now + _period;
	return true;
}

bool
blink_on (double period)
{
	return fmod (g_get_monotonic_time () / 1e6, period) < period / 2;
}

/* ---- elastic ends ---- */

static const double elastic_tau = 40000; /* back in a quarter of a second */

Elastic::Elastic (std::function<void ()> redraw, double max)
	: _redraw (redraw)
	, _max (max)
	, _v (0)
	, _from (0)
	, _t0 (0)
{
}

Elastic::~Elastic ()
{
	_timer.disconnect ();
}

void
Elastic::reset ()
{
	_timer.disconnect ();
	_v = 0;
}

void
Elastic::push (double d)
{
	if (_max <= 0) {
		return;
	}
	const double room = 1 - std::min (1., fabs (_v) / _max);
	_v += d * (_v * d >= 0 ? .55 * room : 1);
	_from = _v;
	_t0   = g_get_monotonic_time () + 45000; /* waits for the next turn of the wheel */
	if (!_timer.connected ()) {
		_timer = Timers::smooth_connect (sigc::mem_fun (*this, &Elastic::step));
	}
	_redraw ();
}

void
Elastic::step ()
{
	const double t = (g_get_monotonic_time () - _t0) / elastic_tau;
	if (t <= 0) {
		return;
	}
	/* a spring without oscillation */
	_v = _from * exp (-t) * (1 + t);
	if (fabs (_v) <= .3) {
		reset ();
	}
	_redraw ();
}

void
Elastic::scroll (double& pos, double d, double lo, double hi)
{
	hi = std::max (lo, hi);
	if (_v * d < 0) {
		/* first it gives back what it was stretched */
		const double back = std::min (fabs (_v), fabs (d)) * (d < 0 ? -1 : 1);
		push (back);
		d -= back;
	}
	const double to = pos + d;
	pos             = std::min (hi, std::max (lo, to));
	if (fabs (to - pos) > .01) {
		push (to - pos);
	}
}

} // namespace Logic
