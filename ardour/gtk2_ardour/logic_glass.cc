/*
 * OpenLogic - menus of glass
 *
 * What is below the menu is copied from the screen when it opens, then
 * blurred, bent at the edges (Snell's law, index 1.5) and tinted. The numbers
 * were measured in recordings of Logic, see docs/animaciones.md.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include <ytk/ytk.h>
#include <ydk/gdkkeysyms.h>

#include <ydk/gdkwin32.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>

#include "logic_glass.h"
#include "ui_config.h"
#include "logic_lens.h"
#include "logic_widgets.h"
#include "timers.h"

namespace Logic {

static const char* const Key = "logic-glass";
static const int         TopWeight = 300;

/** the menus of the bar at the top are light, and so are their submenus */
static bool
is_light (GtkWidget* menu)
{
	if (logic11 ()) {
		return false;
	}
	while (menu && GTK_IS_MENU (menu)) {
		GtkWidget* a = gtk_menu_get_attach_widget (GTK_MENU (menu));
		if (!a || !GTK_IS_MENU_ITEM (a)) {
			return false;
		}
		menu = gtk_widget_get_parent (a);
		if (menu && GTK_IS_MENU_BAR (menu)) {
			return true;
		}
	}
	return false;
}

/* ---- glass ---- */

/** round corners and shadow by the system */
static void
prepare_window (GdkWindow* w)
{
	HWND h = (HWND) GDK_WINDOW_HWND (w);
	if (!h) {
		return;
	}
	typedef HRESULT (WINAPI * Set) (HWND, DWORD, LPCVOID, DWORD);
	static HMODULE lib = LoadLibraryA ("dwmapi.dll");
	static Set     set = lib ? (Set) (void*) GetProcAddress (lib, "DwmSetWindowAttribute") : 0;
	if (set) {
		const DWORD    round  = 2;
		const COLORREF border = logic11 () ? 0x5c5a58 : 0xfffffffe; /* DWMWA_COLOR_NONE: Logic 13 has no line around */
		set (h, 33, &round, sizeof (round));
		set (h, 34, &border, sizeof (border));
	}
}

static void
delete_glass (gpointer p)
{
	delete (Glass*) p;
}

/* ---- menu ---- */

static void (*menu_map_0) (GtkWidget*)                          = 0;
static void (*menu_unmap_0) (GtkWidget*)                        = 0;
static gboolean (*menu_press_0) (GtkWidget*, GdkEventButton*)   = 0;
static gboolean (*menu_release_0) (GtkWidget*, GdkEventButton*) = 0;
static gboolean (*menu_key_0) (GtkWidget*, GdkEventKey*)        = 0;

/** the menus can also be painted in a picture, for the animations */
static cairo_surface_t* paint_to   = 0;
static GdkWindow*       paint_base = 0;
static GdkWindow*       paint_view = 0;

static cairo_t*
open_cairo (GdkEventExpose* ev)
{
	if (!paint_to) {
		return gdk_cairo_create (ev->window);
	}
	int      bx = 0, by = 0, vx = 0, vy = 0, x = 0, y = 0;
	cairo_t* cr = cairo_create (paint_to);
	gdk_window_get_origin (paint_base, &bx, &by);
	gdk_window_get_origin (paint_view, &vx, &vy);
	gdk_window_get_origin (ev->window, &x, &y);
	cairo_rectangle (cr, vx - bx, vy - by, gdk_window_get_width (paint_view), gdk_window_get_height (paint_view));
	cairo_clip (cr);
	cairo_translate (cr, x - bx, y - by);
	return cr;
}

/* ---- the marked item ---- */

/** the picture of a menu for the blink has no mark */
static bool paint_plain = false;

/** the item whose submenu has the pointer is grey, not blue */
static bool
on_the_way (GtkWidget* item)
{
	GtkWidget* sub = gtk_menu_item_get_submenu (GTK_MENU_ITEM (item));
	return sub && gtk_widget_get_visible (sub) && GTK_MENU_SHELL (sub)->active_menu_item;
}

/** below the items; it jumps from one to the next, as in Logic */
static void
mark_paint (GtkWidget* menu, cairo_t* cr, bool light)
{
	GtkWidget* i = GTK_MENU_SHELL (menu)->active_menu_item;
	if (paint_plain || !i || !gtk_widget_is_sensitive (i) || !gtk_bin_get_child (GTK_BIN (i)) || gtk_widget_get_state (i) != GTK_STATE_PRELIGHT) {
		return;
	}
	const double  s = scale ();
	GtkAllocation a;
	gtk_widget_get_allocation (i, &a);
	cairo_save (cr);
	cairo_scale (cr, s, s);
	fill_rounded (cr, a.x / s, a.y / s, a.width / s, a.height / s, 6, on_the_way (i) ? (light ? 0x00000033 : 0xffffff2b) : logic11 () ? 0x1464cfff : 0x2b64f9ff);
	cairo_restore (cr);
}

/** the item that opened this menu changes its colour when the pointer comes here */
static void
tell_parent (GtkWidget* menu)
{
	static const char* const WayKey = "logic-way";
	GtkWidget*               i      = gtk_menu_get_attach_widget (GTK_MENU (menu));
	if (!i || !GTK_IS_MENU_ITEM (i)) {
		return;
	}
	gpointer way = GINT_TO_POINTER (on_the_way (i) ? 1 : 0);
	if (way != g_object_get_data (G_OBJECT (i), WayKey)) {
		g_object_set_data (G_OBJECT (i), WayKey, way);
		gtk_widget_queue_draw (i);
	}
}

/* ---- opening and closing ---- */

/** a window that only shows a picture with transparency, and lets clicks pass */
struct Layer {
	HWND             hwnd;
	HDC              dc;
	HBITMAP          bmp;
	HGDIOBJ          old;
	cairo_surface_t* to;
	int              x, y, w, h;

	Layer (int x0, int y0, int w0, int h0)
		: hwnd (0)
		, dc (0)
		, bmp (0)
		, old (0)
		, to (0)
		, x (x0)
		, y (y0)
		, w (w0)
		, h (h0)
	{
		static bool known = false;
		if (!known) {
			WNDCLASSA k;
			memset (&k, 0, sizeof (k));
			k.lpfnWndProc   = DefWindowProcA;
			k.hInstance     = GetModuleHandle (0);
			k.lpszClassName = "OpenLogicLayer";
			RegisterClassA (&k);
			known = true;
		}
		hwnd = CreateWindowExA (WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE | WS_EX_TOPMOST | WS_EX_TOOLWINDOW, "OpenLogicLayer", "", WS_POPUP, x, y, w, h, 0, 0, GetModuleHandle (0), 0);
		HDC        screen = GetDC (0);
		BITMAPINFO bi;
		memset (&bi, 0, sizeof (bi));
		bi.bmiHeader.biSize     = sizeof (bi.bmiHeader);
		bi.bmiHeader.biWidth    = w;
		bi.bmiHeader.biHeight   = -h;
		bi.bmiHeader.biPlanes   = 1;
		bi.bmiHeader.biBitCount = 32;
		void* bits = 0;
		dc         = CreateCompatibleDC (screen);
		bmp        = CreateDIBSection (dc, &bi, DIB_RGB_COLORS, &bits, 0, 0);
		ReleaseDC (0, screen);
		if (hwnd && bmp) {
			old = SelectObject (dc, bmp);
			to  = cairo_image_surface_create_for_data ((unsigned char*) bits, CAIRO_FORMAT_ARGB32, w, h, w * 4);
		}
	}
	~Layer ()
	{
		if (hwnd) {
			DestroyWindow (hwnd);
		}
		if (to) {
			cairo_surface_destroy (to);
			SelectObject (dc, old);
		}
		if (bmp) {
			DeleteObject (bmp);
		}
		DeleteDC (dc);
	}
	bool ok () const { return to; }
	void present (double alpha)
	{
		cairo_surface_flush (to);
		POINT         at = { x, y }, zero = { 0, 0 };
		SIZE          sz = { w, h };
		BLENDFUNCTION bf = { AC_SRC_OVER, 0, (BYTE) rint (255 * std::min (1., std::max (0., alpha))), AC_SRC_ALPHA };
		UpdateLayeredWindow (hwnd, 0, &at, &sz, dc, &zero, 0, &bf, ULW_ALPHA);
	}
	void show () { ShowWindow (hwnd, SW_SHOWNOACTIVATE); }
};

/** what is on the screen now, or in a window that may be covered */
static cairo_surface_t*
screen_picture (int x, int y, int width, int height, HWND of = 0)
{
	if (of) {
		POINT o = { 0, 0 };
		ClientToScreen (of, &o);
		x -= o.x;
		y -= o.y;
	}
	if (width < 1 || height < 1) {
		return 0;
	}
	HDC        screen = GetDC (of), dc = CreateCompatibleDC (screen);
	BITMAPINFO bi;
	memset (&bi, 0, sizeof (bi));
	bi.bmiHeader.biSize     = sizeof (bi.bmiHeader);
	bi.bmiHeader.biWidth    = width;
	bi.bmiHeader.biHeight   = -height;
	bi.bmiHeader.biPlanes   = 1;
	bi.bmiHeader.biBitCount = 32;
	void*            bits = 0;
	cairo_surface_t* s    = 0;
	if (HBITMAP bmp = CreateDIBSection (dc, &bi, DIB_RGB_COLORS, &bits, 0, 0)) {
		HGDIOBJ old = SelectObject (dc, bmp);
		BitBlt (dc, 0, 0, width, height, screen, x, y, SRCCOPY);
		GdiFlush ();
		s = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, width, height);
		cairo_surface_flush (s);
		for (int j = 0; j < height; ++j) {
			uint32_t*       q = (uint32_t*) (cairo_image_surface_get_data (s) + j * cairo_image_surface_get_stride (s));
			const uint32_t* b = (const uint32_t*) bits + j * width;
			for (int i = 0; i < width; ++i) {
				q[i] = b[i] | 0xff000000;
			}
		}
		cairo_surface_mark_dirty (s);
		SelectObject (dc, old);
		DeleteObject (bmp);
	}
	DeleteDC (dc);
	ReleaseDC (of, screen);
	return s;
}

/** A picture in a window of its own, over everything: a menu that fades after it
 * has closed, or an alert that grows before it is there. GTK would redraw the
 * window for each step, here the system only gets a picture */
struct Flight {
	void             step ();
	sigc::connection timer;
	Layer*           layer;
	cairo_surface_t* s;
	cairo_surface_t* plain; ///< the menu without its mark, for the blink
	int              w, h, margin;
	gint64           begin;
	double           hold; ///< ms before it fades
	bool             off;  ///< the plain picture is the one that is seen
};
static const char* const TraceKey = "logic-trace";
/** the chosen item goes off and on again, and then all the menus fade at once */
static const double OffMs = 70, BlinkMs = 170, FadeMs = 150;

/** what a menu looked like when it may be about to close */
struct Trace {
	int              x, y;
	gint64           begin;
	cairo_surface_t* s;
	cairo_surface_t* plain; ///< 0 when nothing was chosen here
	double           hold;
};

static void
delete_trace (gpointer p)
{
	Trace* t = (Trace*) p;
	cairo_surface_destroy (t->s);
	if (t->plain) {
		cairo_surface_destroy (t->plain);
	}
	delete t;
}

static bool
animations ()
{
	BOOL yn = TRUE;
	SystemParametersInfo (0x1042 /* SPI_GETCLIENTAREAANIMATION */, 0, &yn, 0);
	return yn && UIConfiguration::instance ().get_logic_animations ();
}

/** the corners that the system cuts */
static void
round_corners (cairo_surface_t* s, int w, int h)
{
	cairo_t* cr = cairo_create (s);
	cairo_set_operator (cr, CAIRO_OPERATOR_DEST_IN);
	rounded (cr, 0, 0, w, h, 8 * scale ());
	cairo_set_source_rgba (cr, 1, 1, 1, 1);
	cairo_fill (cr);
	cairo_destroy (cr);
}

static gboolean menu_expose (GtkWidget*, GdkEventExpose*);

static cairo_surface_t*
picture_of_menu (GtkWidget* w)
{
	GtkMenu*   m   = GTK_MENU (w);
	GdkWindow* win = gtk_widget_get_window (w);
	if (!win || !m->bin_window || !m->view_window || paint_to) {
		return 0;
	}
	const int        width = gdk_window_get_width (win), height = gdk_window_get_height (win);
	cairo_surface_t* s = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, width, height);
	paint_to   = s;
	paint_base = win;
	for (GdkWindow* i : { win, m->bin_window }) {
		paint_view       = i == win ? win : m->view_window;
		GdkEvent* ev     = gdk_event_new (GDK_EXPOSE);
		GdkRectangle all = { 0, 0, gdk_window_get_width (i), gdk_window_get_height (i) };
		ev->expose.window = (GdkWindow*) g_object_ref (i);
		ev->expose.area   = all;
		ev->expose.region = gdk_region_rectangle (&all);
		menu_expose (w, &ev->expose);
		gdk_event_free (ev);
	}
	paint_to = 0;
	round_corners (s, width, height);
	return s;
}

static void
flight_paint (Flight* f, cairo_surface_t* s, double size, double alpha)
{
	cairo_t* cr = cairo_create (f->layer->to);
	cairo_set_operator (cr, CAIRO_OPERATOR_CLEAR);
	cairo_paint (cr);
	cairo_set_operator (cr, CAIRO_OPERATOR_OVER);
	cairo_translate (cr, f->margin + f->w * .5, f->margin + f->h * .5);
	cairo_scale (cr, size, size);
	cairo_translate (cr, -f->w * .5, -f->h * .5);
	/* the shadow is of the system in the real window */
	for (int i = 1; i <= 6; ++i) {
		rounded (cr, -i * 1.5, -i * 1.5 + 4, f->w + i * 3, f->h + i * 3, 8 + i * 1.5);
		cairo_set_source_rgba (cr, 0, 0, 0, .045);
		cairo_fill (cr);
	}
	cairo_set_source_surface (cr, s, 0, 0);
	cairo_pattern_set_filter (cairo_get_source (cr), CAIRO_FILTER_BILINEAR);
	cairo_paint (cr);
	cairo_destroy (cr);
	f->layer->present (alpha);
}

static void
flight_end (Flight* f)
{
	f->timer.disconnect ();
	delete f->layer;
	cairo_surface_destroy (f->s);
	if (f->plain) {
		cairo_surface_destroy (f->plain);
	}
	delete f;
}

/** takes both pictures. @return 0 when there is no window for it */
static Flight*
flight_new (cairo_surface_t* s, cairo_surface_t* plain, int x, int y, double hold, double room = .03)
{
	Flight* f = new Flight ();
	f->s      = s;
	f->plain  = plain;
	f->w      = cairo_image_surface_get_width (s);
	f->h      = cairo_image_surface_get_height (s);
	f->margin = 16 + (int) ceil (std::max (f->w, f->h) * room);
	f->hold   = hold;
	f->layer  = new Layer (x - f->margin, y - f->margin, f->w + 2 * f->margin, f->h + 2 * f->margin);
	if (!f->layer->ok ()) {
		flight_end (f);
		return 0;
	}
	f->begin = g_get_monotonic_time ();
	return f;
}

void
Flight::step ()
{
	const double t = (g_get_monotonic_time () - begin) / 1000.;
	const double k = (t - hold) / FadeMs;
	if (k >= 1) {
		flight_end (this);
		return;
	}
	const bool blink = plain && t < OffMs;
	if (blink != off) {
		off = blink;
		flight_paint (this, off ? plain : s, 1, 1);
	} else if (k > 0) {
		/* only the opacity changes */
		layer->present (1 - k * k * (3 - 2 * k));
	}
}

/** the menu as it is on the screen now, it may be about to close */
static void
take_trace (GtkWidget* w, bool plain, double hold)
{
	GdkWindow* win = gtk_widget_get_window (gtk_widget_get_toplevel (w));
	if (!win || !gtk_widget_get_mapped (w)) {
		return;
	}
	const int width = gdk_window_get_width (win), height = gdk_window_get_height (win);
	POINT     o     = { 0, 0 };
	ClientToScreen ((HWND) GDK_WINDOW_HWND (win), &o);
	if (cairo_surface_t* s = screen_picture (o.x, o.y, width, height)) {
		round_corners (s, width, height);
		Trace* t = new Trace;
		t->begin = g_get_monotonic_time ();
		t->x     = o.x;
		t->y     = o.y;
		t->s     = s;
		t->hold  = hold;
		t->plain = 0;
		if (plain) {
			paint_plain = true;
			t->plain    = picture_of_menu (w);
			paint_plain = false;
		}
		g_object_set_data_full (G_OBJECT (w), TraceKey, t, delete_trace);
	}
}

static void
close_flight (GtkWidget* w)
{
	Trace* t = (Trace*) g_object_get_data (G_OBJECT (w), TraceKey);
	if (t && g_get_monotonic_time () - t->begin < 120000 && animations ()) {
		cairo_surface_t* plain = t->plain ? cairo_surface_reference (t->plain) : 0;
		if (Flight* f = flight_new (cairo_surface_reference (t->s), plain, t->x, t->y, t->hold)) {
			flight_paint (f, f->s, 1, 1);
			f->layer->show ();
			Timers::wait_for_screen (); /* it must be seen before the real one goes */
			f->timer = Timers::smooth_connect (sigc::mem_fun (*f, &Flight::step));
		}
	}
	g_object_set_data (G_OBJECT (w), TraceKey, 0);
}

static void (*menu_deactivate_0) (GtkMenuShell*) = 0;

/** before the window goes */
static void
menu_deactivate (GtkMenuShell* m)
{
	if (gtk_widget_get_mapped (GTK_WIDGET (m))) {
		close_flight (GTK_WIDGET (m));
	}
	menu_deactivate_0 (m);
}

static void
menu_unmap (GtkWidget* w)
{
	close_flight (w);
	menu_unmap_0 (w);
}

/** all the open menus of a chain close at once. @p choose: the marked item may
 * be about to run, and then it blinks */
static void
take_traces (GtkWidget* w, bool choose)
{
	GtkWidget* i = GTK_IS_MENU (w) ? GTK_MENU_SHELL (w)->active_menu_item : 0;
	choose       = choose && i && gtk_widget_is_sensitive (i) && gtk_bin_get_child (GTK_BIN (i)) && !gtk_menu_item_get_submenu (GTK_MENU_ITEM (i));
	for (bool leaf = true; w && GTK_IS_MENU (w); w = GTK_MENU_SHELL (w)->parent_menu_shell, leaf = false) {
		take_trace (w, choose && leaf, choose ? BlinkMs : 0);
	}
}

static gboolean
menu_press (GtkWidget* w, GdkEventButton* ev)
{
	take_traces (w, false);
	return menu_press_0 ? menu_press_0 (w, ev) : FALSE;
}

static gboolean
menu_release (GtkWidget* w, GdkEventButton* ev)
{
	take_traces (w, true);
	return menu_release_0 ? menu_release_0 (w, ev) : FALSE;
}

static gboolean
menu_key (GtkWidget* w, GdkEventKey* ev)
{
	if (ev->keyval == GDK_Return || ev->keyval == GDK_KP_Enter || ev->keyval == GDK_Escape || ev->keyval == GDK_space) {
		take_traces (w, ev->keyval != GDK_Escape);
	}
	return menu_key_0 ? menu_key_0 (w, ev) : FALSE;
}

static gboolean (*item_expose_0) (GtkWidget*, GdkEventExpose*)  = 0;
static gboolean (*check_expose_0) (GtkWidget*, GdkEventExpose*) = 0;
static gboolean (*sep_expose_0) (GtkWidget*, GdkEventExpose*)   = 0;
static void (*item_size_0) (GtkWidget*, GtkRequisition*)        = 0;
static void (*check_size_0) (GtkWidget*, GtkRequisition*)       = 0;
static void (*image_size_0) (GtkWidget*, GtkRequisition*)       = 0;

static const char* const HiddenKey = "logic-hidden";

static void
menu_opacity (GtkWidget* menu, double o)
{
	gtk_window_set_opacity (GTK_WINDOW (gtk_widget_get_toplevel (menu)), o);
}

static gboolean
reveal (gpointer p)
{
	if (g_object_get_data (G_OBJECT (p), HiddenKey)) {
		g_object_set_data (G_OBJECT (p), HiddenKey, 0);
		menu_opacity (GTK_WIDGET (p), 1);
	}
	return FALSE;
}

static void
menu_map (GtkWidget* w)
{
	GtkWidget* top = gtk_widget_get_toplevel (w);
	GdkWindow* win = gtk_widget_get_window (w);
	GtkAllocation a;
	gtk_widget_get_allocation (w, &a);
	if (win && top && a.width > 8 && a.height > 8) {
		int x = 0, y = 0;
		gdk_window_get_origin (win, &x, &y);
		/* there is no glass in Logic Pro 11 */
		if (logic11 ()) {
			g_object_set_data (G_OBJECT (w), Key, 0);
		} else if (Glass* g = make_glass (x + GetSystemMetrics (SM_XVIRTUALSCREEN), y + GetSystemMetrics (SM_YVIRTUALSCREEN), a.width, a.height, is_light (w))) {
			g_object_set_data_full (G_OBJECT (w), Key, g, delete_glass);
		}
		prepare_window (gtk_widget_get_window (top));
		menu_map_0 (w);
		/* it opens at once, but not before it has been painted */
		menu_opacity (w, 1.5 / 255);
		g_object_set_data (G_OBJECT (w), HiddenKey, GINT_TO_POINTER (1));
		g_timeout_add_full (G_PRIORITY_DEFAULT, 100, reveal, g_object_ref (w), g_object_unref);
		return;
	}
	menu_map_0 (w);
}

static gboolean
menu_expose (GtkWidget* w, GdkEventExpose* ev)
{
	if (!gtk_widget_is_drawable (w)) {
		return FALSE;
	}
	GtkMenu* m = GTK_MENU (w);
	if (ev->window != gtk_widget_get_window (w) && ev->window != m->bin_window) {
		return FALSE;
	}
	int ox = 0, oy = 0, x = 0, y = 0;
	gdk_window_get_origin (gtk_widget_get_window (w), &ox, &oy);
	gdk_window_get_origin (ev->window, &x, &y);

	GtkAllocation a;
	gtk_widget_get_allocation (w, &a);
	Glass const* g  = (Glass const*) g_object_get_data (G_OBJECT (w), Key);
	cairo_t*     cr = open_cairo (ev);
	gdk_cairo_rectangle (cr, &ev->area);
	cairo_clip (cr);
	const bool light = is_light (w);
	if (g && g->w == a.width && g->h == a.height) {
		cairo_set_source_surface (cr, g->s, ox - x, oy - y);
		cairo_paint (cr);
	} else {
		set_color (cr, light ? 0x909090ff : logic11 () ? 0x323534ff : 0x3b3b3bff);
		cairo_paint (cr);
	}
	if (ev->window == m->bin_window) {
		mark_paint (w, cr, light);
		if (!paint_to) {
			tell_parent (w);
			if (g_object_get_data (G_OBJECT (w), HiddenKey)) {
				/* when this has reached the screen */
				g_timeout_add_full (G_PRIORITY_HIGH, 0, reveal, g_object_ref (w), g_object_unref);
			}
		}
	}
	if (ev->window == gtk_widget_get_window (w)) {
		const double s = scale ();
		cairo_scale (cr, s, s);
		const Color c = light ? 0x141414ff : 0xffffffff;
		if (m->upper_arrow_visible) {
			icon (cr, "arriba", a.width / s / 2 - 5, 3, 10, c);
		}
		if (m->lower_arrow_visible) {
			icon (cr, "abajo", a.width / s / 2 - 5, a.height / s - 13, 10, c);
		}
	}
	cairo_destroy (cr);

	if (ev->window == m->bin_window && paint_to) {
		/* GTK sends no expose events while the window is not seen */
		for (GList* l = GTK_MENU_SHELL (w)->children; l; l = l->next) {
			GtkWidget* i = GTK_WIDGET (l->data);
			if (gtk_widget_get_visible (i) && gtk_widget_get_window (i) == ev->window) {
				GTK_WIDGET_GET_CLASS (i)->expose_event (i, ev);
			}
		}
	} else if (ev->window == m->bin_window) {
		GtkWidgetClass* k = GTK_WIDGET_CLASS (g_type_class_peek (GTK_TYPE_CONTAINER));
		k->expose_event (w, ev);
	}
	return FALSE;
}

/* ---- items ---- */

static bool
in_menu (GtkWidget* w)
{
	GtkWidget* p = gtk_widget_get_parent (w);
	return p && GTK_IS_MENU (p);
}

static GtkWidget*
label_of (GtkWidget* item)
{
	GtkWidget* c = gtk_bin_get_child (GTK_BIN (item));
	return c && GTK_IS_LABEL (c) ? c : 0;
}

static std::string
keys_of (GtkWidget* label)
{
	if (char const* k = (char const*) g_object_get_data (G_OBJECT (gtk_widget_get_parent (label)), "logic-keys")) {
		return k;
	}
	if (!GTK_IS_ACCEL_LABEL (label)) {
		return "";
	}
	/* refetch would ask for another resize, for ever */
	const char* a = GTK_ACCEL_LABEL (label)->accel_string;
	std::string s (a ? a : "");
	/* "Ctrl+Z" is "Ctrl Z", but the key can be + */
	for (size_t i = 1; i + 1 < s.length (); ++i) {
		if (s[i] == '+' && s[i - 1] != ' ' && s[i - 1] != '+') {
			s[i] = ' ';
		}
	}
	while (!s.empty () && s[0] == ' ') {
		s.erase (0, 1);
	}
	return s;
}

/** room for the colour or the picture of an item */
static double
picture (GtkWidget* item)
{
	return g_object_get_data (G_OBJECT (item), "logic-dot") ? 21 : g_object_get_data (G_OBJECT (item), "logic-icon") ? 25 : 0;
}

/** width of the column at the left, for the marks */
static double
column (GtkWidget* menu)
{
	double r = 0;
	for (GList* l = GTK_MENU_SHELL (menu)->children; l; l = l->next) {
		if (GTK_IS_CHECK_MENU_ITEM (l->data)) {
			r = std::max (r, 17.);
		}
	}
	return r;
}

static void
item_size (GtkWidget* w, GtkRequisition* q, void (*orig) (GtkWidget*, GtkRequisition*))
{
	orig (w, q);
	if (!in_menu (w)) {
		if (GtkWidget* l = label_of (w)) {
			q->width = (int) rint ((text_width (gtk_label_get_text (GTK_LABEL (l)), 13, TopWeight) + 20) * scale ());
		}
		return;
	}
	const double s     = scale ();
	GtkMenuItem* i     = GTK_MENU_ITEM (w);
	i->accelerator_width = 0;
	GtkWidget* child = gtk_bin_get_child (GTK_BIN (w));
	if (!child) {
		q->width  = (int) (60 * s);
		q->height = (int) (11 * s);
		return;
	}
	double inner;
	if (GtkWidget* l = label_of (w)) {
		const std::string k = keys_of (l);
		inner = picture (w) + text_width (gtk_label_get_text (GTK_LABEL (l)), 13) + (k.empty () ? 0 : 28 + text_width (k, 12));
	} else {
		GtkRequisition c;
		gtk_widget_size_request (child, &c);
		inner     = c.width / s;
		q->height = std::max ((int) (22 * s), c.height);
		q->width  = (int) ceil ((19 + column (gtk_widget_get_parent (w)) + inner) * s);
		return;
	}
	if (gtk_menu_item_get_submenu (i)) {
		inner += 26;
	}
	q->width  = std::max ((int) (142 * s), (int) ceil ((19 + column (gtk_widget_get_parent (w)) + inner) * s));
	q->height = (int) rint ((g_object_get_data (G_OBJECT (w), "logic-tall") ? 24 : 22) * s);
}

static void item_size_1 (GtkWidget* w, GtkRequisition* q) { item_size (w, q, item_size_0); }
static void check_size_1 (GtkWidget* w, GtkRequisition* q) { item_size (w, q, check_size_0); }
static void image_size_1 (GtkWidget* w, GtkRequisition* q) { item_size (w, q, image_size_0); }

static gboolean
item_expose (GtkWidget* w, GdkEventExpose* ev, gboolean (*orig) (GtkWidget*, GdkEventExpose*))
{
	if (!in_menu (w)) {
		/* menu bar: a grey tile below the open one */
		GtkWidget* l = label_of (w);
		if (!l || !gtk_widget_is_drawable (w)) {
			return orig (w, ev);
		}
		const double  s = scale ();
		GtkAllocation a;
		gtk_widget_get_allocation (w, &a);
		cairo_t* cr = open_cairo (ev);
		gdk_cairo_rectangle (cr, &ev->area);
		cairo_clip (cr);
		cairo_translate (cr, a.x, a.y);
		cairo_scale (cr, s, s);
		const double W = a.width / s, H = a.height / s;
		if (gtk_widget_get_state (w) == GTK_STATE_PRELIGHT) {
			fill_rounded (cr, 0, H / 2 - 12, W, 24, 6, logic11 () ? 0x00000024 : 0xffffff24);
		}
		text (cr, gtk_label_get_text (GTK_LABEL (l)), W / 2, H / 2, 13, logic11 () ? 0x1c1c1cff : 0xecececff, Center, TopWeight);
		cairo_destroy (cr);
		return FALSE;
	}
	if (!gtk_widget_is_drawable (w)) {
		return FALSE;
	}
	GtkWidget* menu = gtk_widget_get_parent (w);
	const bool light = is_light (menu);
	const double  s = scale ();
	GtkAllocation a;
	gtk_widget_get_allocation (w, &a);
	cairo_t* cr = open_cairo (ev);
	gdk_cairo_rectangle (cr, &ev->area);
	cairo_clip (cr);
	cairo_translate (cr, a.x, a.y);
	cairo_scale (cr, s, s);
	const double W = a.width / s, H = a.height / s;

	GtkWidget* child = gtk_bin_get_child (GTK_BIN (w));
	if (!child) {
		fill_rect (cr, 10, floor (H / 2), W - 20, 1, light ? 0x00000033 : 0xffffff26);
		cairo_destroy (cr);
		return FALSE;
	}

	GtkWidget* sub  = gtk_menu_item_get_submenu (GTK_MENU_ITEM (w));
	const bool off  = !gtk_widget_is_sensitive (w);
	bool       hot  = !off && gtk_widget_get_state (w) == GTK_STATE_PRELIGHT;
	if (hot) {
		/* the mark is painted by the menu */
		hot = !paint_plain && !on_the_way (w);
	}
	const Color fg  = off ? (light ? 0x00000085 : 0xffffff91) : hot || !light ? 0xffffffff : 0x141414ff;
	const Color fgk = off ? fg : hot ? 0xffffffff : light ? 0x0000009e : 0xc2c2c2ff;
	const double col = column (menu);

	if (GTK_IS_CHECK_MENU_ITEM (w) && gtk_check_menu_item_get_active (GTK_CHECK_MENU_ITEM (w))) {
		icon (cr, "marca", 9, H / 2 - 5.5, 11, fg, 0, 3);
	}
	if (GtkWidget* l = label_of (w)) {
		if (gpointer dot = g_object_get_data (G_OBJECT (w), "logic-dot")) {
			fill_rounded (cr, 9 + col, H / 2 - 6, 12, 12, 3.5, GPOINTER_TO_UINT (dot));
		} else if (gpointer name = g_object_get_data (G_OBJECT (w), "logic-icon")) {
			icon (cr, (char const*) name, 9 + col, H / 2 - 8, 16, fg, 0x333333ff);
		}
		if (g_object_get_data (G_OBJECT (w), "logic-heading")) {
			/* the name of a part of the menu */
			text (cr, gtk_label_get_text (GTK_LABEL (l)), 10, H / 2 + 1, 11, light ? 0x00000070 : 0xffffff70, Left, 600);
			cairo_destroy (cr);
			return FALSE;
		}
		text (cr, gtk_label_get_text (GTK_LABEL (l)), 9 + col + picture (w), H / 2, 13, fg);
		const std::string k = keys_of (l);
		if (!k.empty ()) {
			text (cr, k, W - 10, H / 2, 12, fgk, Right);
		}
	}
	if (sub) {
		icon (cr, "derecha", W - 20, H / 2 - 5, 10, fg, 0, 2.6);
	}
	cairo_destroy (cr);

	if (!label_of (w)) {
		gtk_container_propagate_expose (GTK_CONTAINER (w), child, ev);
	}
	return FALSE;
}

static gboolean item_expose_1 (GtkWidget* w, GdkEventExpose* e) { return item_expose (w, e, item_expose_0); }
static gboolean check_expose_1 (GtkWidget* w, GdkEventExpose* e) { return item_expose (w, e, check_expose_0); }
static gboolean sep_expose_1 (GtkWidget* w, GdkEventExpose* e) { return item_expose (w, e, sep_expose_0); }

/** there is no room for pictures, the marks are in our own column */
static void (*item_toggle_0) (GtkMenuItem*, gint*) = 0;

static void
toggle_size (GtkMenuItem* i, gint* q)
{
	*q = 0;
	if (!in_menu (GTK_WIDGET (i))) {
		item_toggle_0 (i, q);
	}
}

/** every window: no growing nor fading of Windows, and a title as dark as the program */
static gboolean
window_realized (GSignalInvocationHint*, guint, const GValue* v, gpointer)
{
	GtkWidget* w = GTK_WIDGET (g_value_get_object (v));
	if (!GTK_IS_WINDOW (w) || !gtk_widget_get_window (w)) {
		return TRUE;
	}
	typedef HRESULT (WINAPI * Set) (HWND, DWORD, LPCVOID, DWORD);
	static HMODULE lib = LoadLibraryA ("dwmapi.dll");
	static Set     set = lib ? (Set) (void*) GetProcAddress (lib, "DwmSetWindowAttribute") : 0;
	HWND           h   = (HWND) GDK_WINDOW_HWND (gtk_widget_get_window (w));
	if (set && h) {
		const BOOL     yes     = TRUE;
		const COLORREF caption = logic11 () ? 0x474747 : 0x212121, ink = 0xe6e6e6;
		set (h, 3, &yes, sizeof (yes));          /* DWMWA_TRANSITIONS_FORCEDISABLED */
		set (h, 20, &yes, sizeof (yes));         /* DWMWA_USE_IMMERSIVE_DARK_MODE */
		set (h, 35, &caption, sizeof (caption)); /* DWMWA_CAPTION_COLOR */
		set (h, 36, &ink, sizeof (ink));         /* DWMWA_TEXT_COLOR */
	}
	return TRUE;
}

void
install_menus ()
{
	if (menu_map_0) {
		return;
	}
	g_type_class_ref (GTK_TYPE_WINDOW);
	g_signal_add_emission_hook (g_signal_lookup ("realize", GTK_TYPE_WIDGET), 0, window_realized, 0, 0);
	auto klass = [] (GType t) { return GTK_WIDGET_CLASS (g_type_class_ref (t)); };

	GtkWidgetClass* m = klass (GTK_TYPE_MENU);
	menu_map_0        = m->map;
	m->map            = menu_map;
	menu_unmap_0            = m->unmap;
	menu_press_0            = m->button_press_event;
	menu_release_0          = m->button_release_event;
	menu_key_0              = m->key_press_event;
	m->unmap                = menu_unmap;
	menu_deactivate_0       = GTK_MENU_SHELL_CLASS (m)->deactivate;
	GTK_MENU_SHELL_CLASS (m)->deactivate = menu_deactivate;
	m->button_press_event   = menu_press;
	m->button_release_event = menu_release;
	m->key_press_event      = menu_key;
	m->expose_event   = menu_expose;

	/* every class has a copy of the functions of its parent */
	GtkWidgetClass* i = klass (GTK_TYPE_MENU_ITEM);
	GtkWidgetClass* c = klass (GTK_TYPE_CHECK_MENU_ITEM);
	GtkWidgetClass* r = klass (GTK_TYPE_RADIO_MENU_ITEM);
	GtkWidgetClass* s = klass (GTK_TYPE_SEPARATOR_MENU_ITEM);
	GtkWidgetClass* p = klass (GTK_TYPE_IMAGE_MENU_ITEM);

	item_expose_0  = i->expose_event;
	check_expose_0 = c->expose_event;
	sep_expose_0   = s->expose_event;
	item_size_0    = i->size_request;
	check_size_0   = c->size_request;
	image_size_0   = p->size_request;
	item_toggle_0  = GTK_MENU_ITEM_CLASS (i)->toggle_size_request;

	i->expose_event = p->expose_event = item_expose_1;
	c->expose_event = r->expose_event = check_expose_1;
	s->expose_event = sep_expose_1;
	i->size_request = s->size_request = item_size_1;
	c->size_request = r->size_request = check_size_1;
	p->size_request = image_size_1;
	for (GtkWidgetClass* k : { i, c, r, s, p }) {
		GTK_MENU_ITEM_CLASS (k)->toggle_size_request = toggle_size;
	}
}

/* ---- alerts ---- */

void
grow_alert (cairo_surface_t* s, int x, int y)
{
	if (!animations ()) {
		return;
	}
	round_corners (s, cairo_image_surface_get_width (s), cairo_image_surface_get_height (s));
	Flight* f = flight_new (cairo_surface_reference (s), 0, x + GetSystemMetrics (SM_XVIRTUALSCREEN), y + GetSystemMetrics (SM_YVIRTUALSCREEN), 0, .08);
	if (!f) {
		return;
	}
	for (double t = 0; t < 300; t = (g_get_monotonic_time () - f->begin) / 1000.) {
		/* from a quarter: at its size in 75 ms, 14 % too large at 124, and it
		 * settles. Measured in Logic, docs/videos-logic11.md */
		const double k    = std::max (0., (t - 124) / 176);
		const double size = t < 124 ? 1 - .77 * exp (-.0125 * t) * cos (.0209 * t) : 1 + .14 * (1 - k * k * (3 - 2 * k));
		flight_paint (f, f->s, size, std::min (1., t / 250));
		if (t == 0) {
			f->layer->show ();
		}
		while (gtk_events_pending ()) {
			gtk_main_iteration ();
		}
		Timers::wait_for_screen ();
	}
	flight_end (f);
}

} // namespace Logic
