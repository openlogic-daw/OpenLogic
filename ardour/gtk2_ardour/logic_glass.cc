/*
 * OpenLogic - menus of glass
 *
 * What is below the menu is copied from the screen when it opens, then
 * blurred, bent at the edges (Snell's law, index 1.5) and tinted. The numbers
 * are those of the mock-up (maqueta/menus.js), see docs/animaciones.md.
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

#ifdef PLATFORM_WINDOWS
#include <ydk/gdkwin32.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>
#endif

#include "logic_glass.h"
#include "logic_widgets.h"

namespace Logic {

static const char* const Key = "logic-glass";
static const int         TopWeight = 300;

struct Glass {
	int              w, h;
	cairo_surface_t* s;
	~Glass () { cairo_surface_destroy (s); }
};

/** the menus of the bar at the top are light, and so are their submenus */
static bool
is_light (GtkWidget* menu)
{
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

#ifdef PLATFORM_WINDOWS

/** three box blurs are as good as a gaussian */
static void
blur (std::vector<float>& p, int w, int h, double sigma)
{
	const int          r = std::max (1, (int) floor (sigma * 1.88 + .5) / 2);
	std::vector<float> line (std::max (w, h));
	auto pass = [&] (float* a, int n, int step) {
		float sum = 0;
		for (int i = -r; i <= r; ++i) {
			sum += a[std::min (n - 1, std::max (0, i)) * step];
		}
		for (int i = 0; i < n; ++i) {
			line[i] = sum / (2 * r + 1);
			sum += a[std::min (n - 1, i + r + 1) * step] - a[std::max (0, i - r) * step];
		}
		for (int i = 0; i < n; ++i) {
			a[i * step] = line[i];
		}
	};
	for (int k = 0; k < 3; ++k) {
		for (int c = 0; c < 3; ++c) {
			for (int y = 0; y < h; ++y) {
				pass (&p[(y * w) * 3 + c], w, 3);
			}
			for (int x = 0; x < w; ++x) {
				pass (&p[x * 3 + c], h, w * 3);
			}
		}
	}
}

/** how much the light is bent, 0 at the edge and 1 where the glass is flat */
static double
snell (double t)
{
	const double u = 1 - std::min (1., std::max (1e-3, t));
	const double a = atan (2.5 * u * u * u / pow (std::max (1e-6, 1 - u * u * u * u), .75));
	return std::min (1., tan (a - asin (sin (a) / 1.5)) / 1.117);
}

static Glass*
make_glass (int x0, int y0, int w, int h, bool light)
{
	const double z = scale ();
	const int    m = (int) ceil (42 * z), W = w + 2 * m, H = h + 2 * m;

	HDC        screen = GetDC (0);
	HDC        dc     = CreateCompatibleDC (screen);
	BITMAPINFO bi;
	memset (&bi, 0, sizeof (bi));
	bi.bmiHeader.biSize     = sizeof (bi.bmiHeader);
	bi.bmiHeader.biWidth    = W;
	bi.bmiHeader.biHeight   = -H;
	bi.bmiHeader.biPlanes   = 1;
	bi.bmiHeader.biBitCount = 32;
	void*   bits = 0;
	HBITMAP bmp  = CreateDIBSection (dc, &bi, DIB_RGB_COLORS, &bits, 0, 0);
	if (!bmp) {
		DeleteDC (dc);
		ReleaseDC (0, screen);
		return 0;
	}
	HGDIOBJ old = SelectObject (dc, bmp);
	BitBlt (dc, 0, 0, W, H, screen, x0 - m, y0 - m, SRCCOPY);
	GdiFlush ();

	std::vector<float> src (W * H * 3);
	const uint8_t*     b = (const uint8_t*) bits;
	for (int i = 0; i < W * H; ++i) {
		src[i * 3]     = b[i * 4 + 2];
		src[i * 3 + 1] = b[i * 4 + 1];
		src[i * 3 + 2] = b[i * 4];
	}
	SelectObject (dc, old);
	DeleteObject (bmp);
	DeleteDC (dc);
	ReleaseDC (0, screen);

	std::vector<float> soft (src);
	blur (soft, W, H, 10 * z);

	const double side   = std::min (w, h);
	const double radius = std::min (12 * z, side / 2);
	const double zone   = std::max (4 * z, std::min (20 * z, side * .25));
	const double most   = std::min (side * .8, 60 * z) * .47;
	const double band   = std::max (2 * z, std::min (6 * z, side * .08));
	const double tint   = light ? 206 : 83, alpha = light ? .64 : .60, shine = light ? .65 : .28;

	auto at = [&] (std::vector<float> const& p, double x, double y, int c) {
		x            = std::min (W - 1.001, std::max (0., x + m));
		y            = std::min (H - 1.001, std::max (0., y + m));
		const int    i = (int) x, j = (int) y;
		const double u = x - i, v = y - j;
		const float* q = &p[(j * W + i) * 3 + c];
		return (q[0] * (1 - u) + q[3] * u) * (1 - v) + (q[W * 3] * (1 - u) + q[W * 3 + 3] * u) * v;
	};

	Glass* g = new Glass;
	g->w     = w;
	g->h     = h;
	g->s     = cairo_image_surface_create (CAIRO_FORMAT_RGB24, w, h);
	cairo_surface_flush (g->s);
	uint8_t*  out    = cairo_image_surface_get_data (g->s);
	const int stride = cairo_image_surface_get_stride (g->s);
	uint32_t  seed   = 7;

	for (int y = 0; y < h; ++y) {
		uint32_t* row = (uint32_t*) (out + y * stride);
		for (int x = 0; x < w; ++x) {
			const double px = x + .5 - w / 2., py = y + .5 - h / 2.;
			const double qx = fabs (px) - (w / 2. - radius), qy = fabs (py) - (h / 2. - radius);
			const double depth = radius - hypot (std::max (qx, 0.), std::max (qy, 0.)) - std::min (std::max (qx, qy), 0.);
			double       nx = 0, ny = 0;
			if (qx > 0 && qy > 0) {
				const double l = hypot (qx, qy);
				nx = qx / l;
				ny = qy / l;
			} else if (qx > qy) {
				nx = 1;
			} else {
				ny = 1;
			}
			nx = px < 0 ? -nx : nx;
			ny = py < 0 ? -ny : ny;

			const double f = depth < zone && depth > -1 ? most * snell (depth / zone) : 0;
			double       light_edge = 0;
			if (depth > -1 && depth < band) {
				const double k = std::max (0., depth) / z, dg = -(nx + ny) * M_SQRT1_2;
				const double l = .3 + .5 * pow (std::max (0., dg), 2) + .28 * pow (std::max (0., -dg), 2) + .12 * ny * ny;
				light_edge = std::min (1., (.95 * exp (-k * k / .9) + .16 * pow (std::max (0., 1 - k * z / band), 3)) * l * shine);
			}
			seed               = seed * 1664525 + 1013904223;
			const double noise = (seed >> 24);
			const double cover = std::min (1., std::max (0., depth + .5));
			uint32_t     rgb   = 0;
			for (int c = 0; c < 3; ++c) {
				const double k = c == 0 ? 1.1 : c == 1 ? 1. : .9;
				double       v = at (soft, x - nx * f * k, y - ny * f * k, c);
				v = v * (1 - alpha) + tint * alpha;
				v += (noise - v) * 6 / 255;
				v += (255 - v) * light_edge;
				if (cover < 1) {
					/* the corners show what was there */
					v = v * cover + at (src, x, y, c) * (1 - cover);
				}
				rgb = rgb << 8 | (uint32_t) std::min (255., std::max (0., v + .5));
			}
			row[x] = rgb;
		}
	}
	cairo_surface_mark_dirty (g->s);
	return g;
}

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
		const COLORREF border = RGB (16, 16, 16);
		set (h, 33, &round, sizeof (round));
		set (h, 34, &border, sizeof (border));
	}
}

#endif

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

/* ---- the marked item and the light of the pointer ---- */

/** the mark slides from one item to the next, and the glass lights up below the
 * pointer while the button is pressed (docs/logic-ipad.md) */
struct Mark {
	GtkWidget* menu;
	bool       shown;
	double     y, h, from_y, from_h, to_y, to_h;
	gint64     begin;
	double     glow, gx, gy;
	bool       pressed;
	guint      timer;
};
static const char* const MarkKey  = "logic-mark";
static const double      MarkMs   = 80;
static const double      GlowSize = 62;

static void
delete_mark (gpointer p)
{
	Mark* k = (Mark*) p;
	if (k->timer) {
		g_source_remove (k->timer);
	}
	delete k;
}

static Mark*
mark_of (GtkWidget* menu)
{
	Mark* k = (Mark*) g_object_get_data (G_OBJECT (menu), MarkKey);
	if (!k) {
		k       = new Mark ();
		k->menu = menu;
		g_object_set_data_full (G_OBJECT (menu), MarkKey, k, delete_mark);
	}
	return k;
}

static void
mark_redraw (Mark* k, double y0, double y1)
{
	GdkWindow* w = GTK_MENU (k->menu)->bin_window;
	if (w && gtk_widget_get_mapped (k->menu)) {
		GdkRectangle r = { 0, (int) floor (y0) - 1, gdk_window_get_width (w), (int) ceil (y1 - y0) + 3 };
		gdk_window_invalidate_rect (w, &r, FALSE);
	}
}

static gboolean
mark_step (gpointer p)
{
	Mark*      k    = (Mark*) p;
	bool       more = false;
	GdkWindow* w    = GTK_MENU (k->menu)->bin_window;
	if (!w || !gtk_widget_get_mapped (k->menu)) {
		k->timer = 0;
		k->glow  = 0;
		return FALSE;
	}
	if (k->shown && (k->y != k->to_y || k->h != k->to_h)) {
		const double t = std::min (1., (g_get_monotonic_time () - k->begin) / (MarkMs * 1000)), f = 1 - (1 - t) * (1 - t) * (1 - t);
		const double y = k->y, h = k->h;
		k->y = t < 1 ? k->from_y + (k->to_y - k->from_y) * f : k->to_y;
		k->h = t < 1 ? k->from_h + (k->to_h - k->from_h) * f : k->to_h;
		mark_redraw (k, std::min (y, k->y), std::max (y + h, k->y + k->h));
		more = t < 1;
	}
	int             x = 0, y = 0;
	GdkModifierType m;
	gdk_window_get_pointer (w, &x, &y, &m);
	k->pressed = m & GDK_BUTTON1_MASK;
	if (k->pressed || k->glow > 0) {
		const double r = GlowSize * scale (), old = k->gy;
		if (k->pressed) {
			k->gx = x;
			k->gy = y;
		}
		k->glow = k->pressed ? std::min (1., k->glow + 15 / 120.) : std::max (0., k->glow - 15 / 350.);
		mark_redraw (k, std::min (old, k->gy) - r, std::max (old, k->gy) + r);
		more = true;
	}
	if (!more) {
		k->timer = 0;
	}
	return more;
}

static void
mark_run (Mark* k)
{
	if (!k->timer) {
		k->timer = g_timeout_add_full (G_PRIORITY_HIGH, 15, mark_step, k, 0);
	}
}

/** below the items */
static void
mark_paint (GtkWidget* menu, cairo_t* cr, bool light)
{
	Mark*         k = mark_of (menu);
	GtkWidget*    i = GTK_MENU_SHELL (menu)->active_menu_item;
	const double  s = scale ();
	GtkAllocation a;
	const bool    on = i && gtk_widget_is_sensitive (i) && gtk_bin_get_child (GTK_BIN (i)) && gtk_widget_get_state (i) == GTK_STATE_PRELIGHT;
	if (on) {
		gtk_widget_get_allocation (i, &a);
		if (!k->shown) {
			k->y = k->to_y = a.y;
			k->h = k->to_h = a.height;
			k->shown       = true;
		} else if (k->to_y != a.y || k->to_h != a.height) {
			k->from_y = k->y;
			k->from_h = k->h;
			k->to_y   = a.y;
			k->to_h   = a.height;
			k->begin  = g_get_monotonic_time ();
			mark_run (k);
		}
		/* the way to a submenu where the pointer is */
		GtkWidget* sub  = gtk_menu_item_get_submenu (GTK_MENU_ITEM (i));
		const bool path = sub && gtk_widget_get_visible (sub) && GTK_MENU_SHELL (sub)->active_menu_item;
		cairo_save (cr);
		cairo_scale (cr, s, s);
		fill_rounded (cr, a.x / s, k->y / s, a.width / s, k->h / s, 6, path ? (light ? 0x00000033 : 0xffffff2b) : 0x2b64f9ff);
		cairo_restore (cr);
	} else if (k->shown) {
		k->shown = false;
		mark_redraw (k, k->y, k->y + k->h);
	}
	if (k->glow > 0) {
		const double     r = GlowSize * s, o = k->glow * (light ? .55 : .34);
		cairo_pattern_t* g = cairo_pattern_create_radial (k->gx, k->gy, 0, k->gx, k->gy, r);
		cairo_pattern_add_color_stop_rgba (g, 0, 1, 1, 1, o);
		cairo_pattern_add_color_stop_rgba (g, .45, 1, 1, 1, o * .42);
		cairo_pattern_add_color_stop_rgba (g, 1, 1, 1, 1, 0);
		cairo_set_source (cr, g);
		cairo_paint (cr);
		cairo_pattern_destroy (g);
	}
}

/* ---- opening and closing ---- */

#ifdef PLATFORM_WINDOWS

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

/** A picture of the menu that flies in a window of its own: it grows from the
 * pointer and goes a little too far, or shrinks and fades. GTK would redraw the
 * menu for each step, here the system only gets a picture */
struct Flight {
	Layer*           layer;
	cairo_surface_t* s; ///< the menu
	int              w, h, margin;
	double           px, py; ///< the point that does not move
	gint64           begin;
	bool             closing;
	int              left;
	GtkWidget*       menu; ///< only while it opens
	GtkWidget*       item;
	guint            timer;
};
static const char* const TraceKey  = "logic-trace";
static const char* const FlightKey = "logic-flight";
static const double      OpenMs = 290, CloseMs = 110;

/** what a menu looked like when it may be about to close */
struct Trace {
	int              x, y;
	gint64           begin;
	cairo_surface_t* s;
};

static void
delete_trace (gpointer p)
{
	Trace* t = (Trace*) p;
	cairo_surface_destroy (t->s);
	delete t;
}

static bool
animations ()
{
	BOOL yn = TRUE;
	SystemParametersInfo (0x1042 /* SPI_GETCLIENTAREAANIMATION */, 0, &yn, 0);
	return yn;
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
flight_paint (Flight* f, double size, double alpha)
{
	cairo_t* cr = cairo_create (f->layer->to);
	cairo_set_operator (cr, CAIRO_OPERATOR_CLEAR);
	cairo_paint (cr);
	cairo_set_operator (cr, CAIRO_OPERATOR_OVER);
	cairo_translate (cr, f->margin + f->px, f->margin + f->py);
	cairo_scale (cr, size, size);
	cairo_translate (cr, -f->px, -f->py);
	/* the shadow is of the system in the real window */
	for (int i = 1; i <= 6; ++i) {
		rounded (cr, -i * 1.5, -i * 1.5 + 4, f->w + i * 3, f->h + i * 3, 8 + i * 1.5);
		cairo_set_source_rgba (cr, 0, 0, 0, .045);
		cairo_fill (cr);
	}
	cairo_set_source_surface (cr, f->s, 0, 0);
	cairo_pattern_set_filter (cairo_get_source (cr), CAIRO_FILTER_BILINEAR);
	cairo_paint (cr);
	cairo_destroy (cr);
	f->layer->present (alpha);
}

static void
flight_end (Flight* f)
{
	if (f->timer) {
		g_source_remove (f->timer);
	}
	if (f->menu) {
		g_object_set_data (G_OBJECT (f->menu), FlightKey, 0);
		g_object_remove_weak_pointer (G_OBJECT (f->menu), (gpointer*) &f->menu);
	}
	delete f->layer;
	cairo_surface_destroy (f->s);
	delete f;
}

static void
menu_opacity (GtkWidget* menu, double o)
{
	gtk_window_set_opacity (GTK_WINDOW (gtk_widget_get_toplevel (menu)), o);
}

static gboolean
flight_step (gpointer p)
{
	Flight*      f = (Flight*) p;
	const double t = (g_get_monotonic_time () - f->begin) / 1000.;
	if (f->closing) {
		const double k = std::min (1., t / CloseMs);
		if (k >= 1) {
			f->timer = 0;
			flight_end (f);
			return FALSE;
		}
		flight_paint (f, 1 - .16 * k * k, 1 - k * k);
		return TRUE;
	}
	if (!f->menu) {
		f->timer = 0;
		flight_end (f);
		return FALSE;
	}
	if (t >= OpenMs) {
		/* the real one appears below, and then the picture goes */
		if (f->left == 3) {
			menu_opacity (f->menu, 1);
			gtk_widget_queue_draw (f->menu);
		}
		if (--f->left == 0) {
			f->timer = 0;
			flight_end (f);
			return FALSE;
		}
		return TRUE;
	}
	GtkWidget* i = GTK_MENU_SHELL (f->menu)->active_menu_item;
	if (i != f->item) {
		f->item = i;
		if (cairo_surface_t* s = picture_of_menu (f->menu)) {
			cairo_surface_destroy (f->s);
			f->s = s;
		}
	}
	/* a spring: at its size in 160 ms, 1.5 % too far at 200 */
	const double spring = 1 - exp (-.021 * t) * (cos (.0157 * t) + 1.337 * sin (.0157 * t));
	flight_paint (f, .3 + .7 * spring, .35 + .65 * std::min (1., t / 90));
	return TRUE;
}

/** takes @p s */
static Flight*
fly (cairo_surface_t* s, int x, int y, double px, double py, bool closing)
{
	Flight* f  = new Flight ();
	f->s       = s;
	f->w       = cairo_image_surface_get_width (s);
	f->h       = cairo_image_surface_get_height (s);
	f->margin  = 16 + (int) ceil (std::max (f->w, f->h) * .02);
	f->px      = px;
	f->py      = py;
	f->closing = closing;
	f->left    = 3;
	f->layer   = new Layer (x - f->margin, y - f->margin, f->w + 2 * f->margin, f->h + 2 * f->margin);
	if (!f->layer->ok ()) {
		delete f->layer;
		cairo_surface_destroy (s);
		delete f;
		return 0;
	}
	f->begin = g_get_monotonic_time ();
	if (closing) {
		flight_paint (f, 1, 1);
	} else {
		flight_paint (f, .3, .35);
	}
	f->layer->show ();
	if (closing) {
		/* it must be on the screen before the real one goes */
		typedef HRESULT (WINAPI * Flush) ();
		static HMODULE lib   = LoadLibraryA ("dwmapi.dll");
		static Flush   flush = lib ? (Flush) (void*) GetProcAddress (lib, "DwmFlush") : 0;
		if (flush) {
			flush ();
		}
	}
	f->timer = g_timeout_add_full (G_PRIORITY_HIGH, 10, flight_step, f, 0);
	return f;
}

/** the menu as it is on the screen now, it may be about to close */
static void
take_trace (GtkWidget* w)
{
	GdkWindow* win = gtk_widget_get_window (gtk_widget_get_toplevel (w));
	if (!win || !gtk_widget_get_mapped (w)) {
		return;
	}
	const int width = gdk_window_get_width (win), height = gdk_window_get_height (win);
	POINT     o     = { 0, 0 };
	ClientToScreen ((HWND) GDK_WINDOW_HWND (win), &o);
	cairo_surface_t* s = 0;
	if (Flight* f = (Flight*) g_object_get_data (G_OBJECT (w), FlightKey)) {
		/* it was still opening */
		s = cairo_surface_reference (f->s);
	} else {
		s = screen_picture (o.x, o.y, width, height);
		if (s) {
			round_corners (s, width, height);
		}
	}
	if (s) {
		Trace* t = new Trace;
		t->begin = g_get_monotonic_time ();
		t->x     = o.x;
		t->y     = o.y;
		t->s     = s;
		g_object_set_data_full (G_OBJECT (w), TraceKey, t, delete_trace);
	}
}

static void
close_flight (GtkWidget* w)
{
	if (Flight* f = (Flight*) g_object_get_data (G_OBJECT (w), FlightKey)) {
		flight_end (f);
	}
	Trace* t = (Trace*) g_object_get_data (G_OBJECT (w), TraceKey);
	if (t && g_get_monotonic_time () - t->begin < 120000 && animations ()) {
		fly (cairo_surface_reference (t->s), t->x, t->y, cairo_image_surface_get_width (t->s) / 2., cairo_image_surface_get_height (t->s) / 2., true);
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
	if (GTK_IS_WINDOW (gtk_widget_get_toplevel (w))) {
		menu_opacity (w, 1);
	}
}

/** all the open menus of a chain close at once */
static void
take_traces (GtkWidget* w)
{
	while (w && GTK_IS_MENU (w)) {
		take_trace (w);
		w = GTK_MENU_SHELL (w)->parent_menu_shell;
	}
}

static gboolean
menu_press (GtkWidget* w, GdkEventButton* ev)
{
	take_traces (w);
	mark_run (mark_of (w));
	return menu_press_0 ? menu_press_0 (w, ev) : FALSE;
}

static gboolean
menu_release (GtkWidget* w, GdkEventButton* ev)
{
	take_traces (w);
	return menu_release_0 ? menu_release_0 (w, ev) : FALSE;
}

static gboolean
menu_key (GtkWidget* w, GdkEventKey* ev)
{
	if (ev->keyval == GDK_Return || ev->keyval == GDK_KP_Enter || ev->keyval == GDK_Escape || ev->keyval == GDK_space) {
		take_traces (w);
	}
	return menu_key_0 ? menu_key_0 (w, ev) : FALSE;
}

#endif

static gboolean (*item_expose_0) (GtkWidget*, GdkEventExpose*)  = 0;
static gboolean (*check_expose_0) (GtkWidget*, GdkEventExpose*) = 0;
static gboolean (*sep_expose_0) (GtkWidget*, GdkEventExpose*)   = 0;
static void (*item_size_0) (GtkWidget*, GtkRequisition*)        = 0;
static void (*check_size_0) (GtkWidget*, GtkRequisition*)       = 0;
static void (*image_size_0) (GtkWidget*, GtkRequisition*)       = 0;

static void
menu_map (GtkWidget* w)
{
#ifdef PLATFORM_WINDOWS
	GtkWidget* top = gtk_widget_get_toplevel (w);
	GdkWindow* win = gtk_widget_get_window (w);
	GtkAllocation a;
	gtk_widget_get_allocation (w, &a);
	if (win && top && a.width > 8 && a.height > 8) {
		int x = 0, y = 0;
		gdk_window_get_origin (win, &x, &y);
		if (Glass* g = make_glass (x + GetSystemMetrics (SM_XVIRTUALSCREEN), y + GetSystemMetrics (SM_YVIRTUALSCREEN), a.width, a.height, is_light (w))) {
			g_object_set_data_full (G_OBJECT (w), Key, g, delete_glass);
		}
		prepare_window (gtk_widget_get_window (top));
		menu_map_0 (w);
		mark_of (w)->shown = false;
		mark_run (mark_of (w));
		if (animations ()) {
			if (cairo_surface_t* s = picture_of_menu (w)) {
				/* it can already be used, but it is not seen yet */
				menu_opacity (w, 1.5 / 255);
				POINT o = { x + GetSystemMetrics (SM_XVIRTUALSCREEN), y + GetSystemMetrics (SM_YVIRTUALSCREEN) }, m = o;
				GetCursorPos (&m);
				Flight* f = fly (s, o.x, o.y, std::min<double> (a.width, std::max<double> (0, m.x - o.x)), std::min<double> (a.height, std::max<double> (0, m.y - o.y)), false);
				if (f) {
					f->menu = w;
					g_object_add_weak_pointer (G_OBJECT (w), (gpointer*) &f->menu);
					g_object_set_data (G_OBJECT (w), FlightKey, f);
				} else {
					menu_opacity (w, 1);
				}
			}
		}
		return;
	}
#endif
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
		set_color (cr, light ? 0x909090ff : 0x3b3b3bff);
		cairo_paint (cr);
	}
	if (ev->window == m->bin_window) {
		mark_paint (w, cr, light);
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
			fill_rounded (cr, 0, H / 2 - 12, W, 24, 6, 0xffffff24);
		}
		text (cr, gtk_label_get_text (GTK_LABEL (l)), W / 2, H / 2, 13, 0xecececff, Center, TopWeight);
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
		/* the way to the submenu where the pointer is */
		const bool path = sub && gtk_widget_get_visible (sub) && GTK_MENU_SHELL (sub)->active_menu_item;
		/* the mark is painted by the menu */
		hot = !path;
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

void
install_menus ()
{
	if (menu_map_0) {
		return;
	}
	auto klass = [] (GType t) { return GTK_WIDGET_CLASS (g_type_class_ref (t)); };

	GtkWidgetClass* m = klass (GTK_TYPE_MENU);
	menu_map_0        = m->map;
	m->map            = menu_map;
#ifdef PLATFORM_WINDOWS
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
#endif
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

/* ---- panels ---- */

#ifdef PLATFORM_WINDOWS

/** a panel goes down and what it covered is below, or it comes up over that */
struct Slide {
	Layer*           layer;
	cairo_surface_t* s;
	cairo_surface_t* in;    ///< the panel that comes
	GtkWidget*       panel; ///< while its size is not known
	int              x, y, top;
	gint64           begin;
};
static Slide*       sliding = 0;
static guint        slide_timer = 0;
static const double SlideMs = 250;

static void
slide_end ()
{
	if (slide_timer) {
		g_source_remove (slide_timer);
		slide_timer = 0;
	}
	if (sliding) {
		if (sliding->panel) {
			g_object_remove_weak_pointer (G_OBJECT (sliding->panel), (gpointer*) &sliding->panel);
		}
		delete sliding->layer;
		cairo_surface_destroy (sliding->s);
		if (sliding->in) {
			cairo_surface_destroy (sliding->in);
		}
		delete sliding;
		sliding = 0;
	}
}

static bool
place_of (GtkWidget* w, RECT& r)
{
	GdkWindow* win = gtk_widget_get_window (w);
	if (!win || !gtk_widget_get_mapped (w)) {
		return false;
	}
	GtkAllocation a = { 0, 0, 0, 0 };
	gtk_widget_get_allocation (w, &a);
	POINT o = { 0, 0 };
	/* the window of GDK may have no handle of its own */
	int x = 0, y = 0;
	gdk_window_get_origin (win, &x, &y);
	o.x = x + GetSystemMetrics (SM_XVIRTUALSCREEN);
	o.y = y + GetSystemMetrics (SM_YVIRTUALSCREEN);
	if (!gtk_widget_get_has_window (w)) {
		o.x += a.x;
		o.y += a.y;
	}
	r.left   = o.x;
	r.top    = o.y;
	r.right  = o.x + a.width;
	r.bottom = o.y + a.height;
	return a.width > 1 && a.height > 1;
}

static void
slide_paint (double k)
{
	Layer*   l  = sliding->layer;
	cairo_t* cr = cairo_create (l->to);
	cairo_set_operator (cr, CAIRO_OPERATOR_SOURCE);
	cairo_set_source_rgba (cr, 0, 0, 0, 0);
	cairo_paint (cr);
	if (sliding->in) {
		cairo_set_source_surface (cr, sliding->s, 0, 0);
		cairo_paint (cr);
		cairo_set_operator (cr, CAIRO_OPERATOR_OVER); /* or it would clear the rest */
		cairo_set_source_surface (cr, sliding->in, 0, rint (sliding->top + (l->h - sliding->top) * (1 - k)));
	} else {
		cairo_set_source_surface (cr, sliding->s, 0, rint (l->h * k));
	}
	cairo_paint (cr);
	cairo_destroy (cr);
	l->present (1);
}

static gboolean
slide_step (gpointer)
{
	const double t = std::min (1., (g_get_monotonic_time () - sliding->begin) / (SlideMs * 1000));
	if (t >= 1) {
		slide_timer = 0;
		slide_end ();
		return FALSE;
	}
	slide_paint (1 - pow (1 - t, 3));
	return TRUE;
}

/** after the window has been laid out and painted again */
static gboolean
slide_begin (gpointer)
{
	RECT r;
	slide_timer = 0;
	if (sliding->panel) {
		if (!place_of (sliding->panel, r) || r.top <= sliding->y) {
			slide_end ();
			return FALSE;
		}
		sliding->top = r.top - sliding->y;
		sliding->in  = screen_picture (r.left, r.top, r.right - r.left, r.bottom - r.top, (HWND) GDK_WINDOW_HWND (gtk_widget_get_window (gtk_widget_get_toplevel (sliding->panel))));
		if (!sliding->in) {
			slide_end ();
			return FALSE;
		}
	}
	sliding->begin = g_get_monotonic_time ();
	slide_timer    = g_timeout_add_full (G_PRIORITY_HIGH, 10, slide_step, 0, 0);
	return FALSE;
}

#endif

void
slide_panel (GtkWidget* panel, GtkWidget* all, bool open, std::function<void ()> change)
{
#ifdef PLATFORM_WINDOWS
	slide_end ();
	RECT r;
	if (animations () && place_of (open ? all : panel, r)) {
		cairo_surface_t* s = screen_picture (r.left, r.top, r.right - r.left, r.bottom - r.top);
		Layer*           l = s ? new Layer (r.left, r.top, r.right - r.left, r.bottom - r.top) : 0;
		if (l && l->ok ()) {
			sliding    = new Slide ();
			sliding->s = s;
			sliding->y = r.top;
			sliding->layer = l;
			if (open) {
				sliding->panel = panel;
				g_object_add_weak_pointer (G_OBJECT (panel), (gpointer*) &sliding->panel);
			}
			slide_paint (0);
			l->show ();
			change ();
			slide_timer = g_idle_add_full (G_PRIORITY_DEFAULT_IDLE, slide_begin, 0, 0);
			return;
		}
		delete l;
		if (s) {
			cairo_surface_destroy (s);
		}
	}
#endif
	change ();
}

/* ---- files from other programs ---- */

#ifdef PLATFORM_WINDOWS

class Files : public IDropTarget
{
public:
	Files (HWND w, GtkWidget* c, std::function<void (int, int)> o, std::function<void ()> l)
	        : _window (w), _canvas (c), _over (o), _leave (l) {}

	STDMETHODIMP QueryInterface (REFIID id, void** p)
	{
		if (IsEqualIID (id, IID_IUnknown) || IsEqualIID (id, IID_IDropTarget)) {
			*p = static_cast<IDropTarget*> (this);
			return S_OK;
		}
		*p = nullptr;
		return E_NOINTERFACE;
	}

	/* it lives as long as the program */
	STDMETHODIMP_(ULONG) AddRef () { return 1; }
	STDMETHODIMP_(ULONG) Release () { return 1; }

	STDMETHODIMP DragEnter (IDataObject* d, DWORD k, POINTL p, DWORD* e)
	{
		FORMATETC f = format ();
		_files      = d->QueryGetData (&f) == S_OK;
		return DragOver (k, p, e);
	}

	STDMETHODIMP DragOver (DWORD, POINTL p, DWORD* e)
	{
		*e = _files ? *e & DROPEFFECT_COPY : DROPEFFECT_NONE;
		if (!_files) {
			return S_OK;
		}
		POINT        q = { p.x, p.y };
		GdkWindow*   w = gtk_widget_get_window (_canvas);
		GtkAllocation a;
		gtk_widget_get_allocation (_canvas, &a);
		if (w && gtk_widget_get_mapped (_canvas) && ScreenToClient ((HWND) GDK_WINDOW_HWND (w), &q) && q.x >= 0 && q.y >= 0 && q.x < a.width && q.y < a.height) {
			_in = true;
			_over (q.x, q.y);
		} else {
			out ();
		}
		return S_OK;
	}

	STDMETHODIMP DragLeave ()
	{
		out ();
		return S_OK;
	}

	STDMETHODIMP Drop (IDataObject* d, DWORD, POINTL p, DWORD* e)
	{
		out ();
		FORMATETC f = format ();
		STGMEDIUM m;
		if (!_files || d->GetData (&f, &m) != S_OK) {
			*e = DROPEFFECT_NONE;
			return S_OK;
		}
		/* GDK takes it from here, as if Windows had sent it */
		const SIZE_T n    = GlobalSize (m.hGlobal);
		HGLOBAL      copy = GlobalAlloc (GMEM_MOVEABLE, n);
		void*        from = GlobalLock (m.hGlobal);
		DROPFILES*   to   = copy ? (DROPFILES*) GlobalLock (copy) : nullptr;
		if (from && to) {
			memcpy (to, from, n);
			to->pt.x = p.x;
			to->pt.y = p.y;
			to->fNC  = FALSE;
			ScreenToClient (_window, &to->pt);
			GlobalUnlock (copy);
			if (!PostMessage (_window, WM_DROPFILES, (WPARAM) copy, 0)) {
				GlobalFree (copy);
			}
		} else if (copy) {
			GlobalFree (copy);
		}
		if (from) {
			GlobalUnlock (m.hGlobal);
		}
		ReleaseStgMedium (&m);
		*e &= DROPEFFECT_COPY;
		return S_OK;
	}

private:
	static FORMATETC format ()
	{
		FORMATETC f = { CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
		return f;
	}

	void out ()
	{
		if (_in) {
			_in = false;
			_leave ();
		}
	}

	HWND                            _window;
	GtkWidget*                      _canvas;
	std::function<void (int, int)>  _over;
	std::function<void ()>          _leave;
	bool                            _files = false;
	bool                            _in    = false;
};

#endif

void
watch_files (GtkWidget* canvas, std::function<void (int, int)> over, std::function<void ()> leave)
{
#ifdef PLATFORM_WINDOWS
	GdkWindow* w = gtk_widget_get_window (gtk_widget_get_toplevel (canvas));
	if (!w || FAILED (OleInitialize (nullptr))) {
		return;
	}
	HWND   h = (HWND) GDK_WINDOW_HWND (w);
	Files* f = new Files (h, canvas, over, leave);
	if (FAILED (RegisterDragDrop (h, f))) {
		delete f; // files are still taken when dropped
	}
#endif
}

} // namespace Logic
