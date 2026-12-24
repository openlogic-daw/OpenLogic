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
#include <string>
#include <vector>

#include <ytk/ytk.h>
#include <ydk/gdkkeysyms.h>

#ifdef PLATFORM_WINDOWS
#include <ydk/gdkwin32.h>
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

/* ---- closing ---- */

#ifdef PLATFORM_WINDOWS

/** what a menu looked like, it fades once the menu has gone */
struct Trace {
	int              x, y;
	gint64           begin;
	cairo_surface_t* s;
	GtkWidget*       window;
};
static const char* const TraceKey = "logic-trace";
static const double      TraceMs  = 150;

static void
delete_trace (gpointer p)
{
	Trace* t = (Trace*) p;
	if (t->window) {
		gtk_widget_destroy (t->window);
	}
	cairo_surface_destroy (t->s);
	delete t;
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
	HWND      h     = (HWND) GDK_WINDOW_HWND (win);
	POINT     o     = { 0, 0 };
	ClientToScreen (h, &o);
	HDC        screen = GetDC (0), dc = CreateCompatibleDC (screen);
	BITMAPINFO bi;
	memset (&bi, 0, sizeof (bi));
	bi.bmiHeader.biSize     = sizeof (bi.bmiHeader);
	bi.bmiHeader.biWidth    = width;
	bi.bmiHeader.biHeight   = -height;
	bi.bmiHeader.biPlanes   = 1;
	bi.bmiHeader.biBitCount = 32;
	void* bits = 0;
	if (HBITMAP bmp = CreateDIBSection (dc, &bi, DIB_RGB_COLORS, &bits, 0, 0)) {
		HGDIOBJ old = SelectObject (dc, bmp);
		BitBlt (dc, 0, 0, width, height, screen, o.x, o.y, SRCCOPY);
		GdiFlush ();
		Trace* t = new Trace;
		t->window = 0;
		t->begin  = g_get_monotonic_time ();
		gdk_window_get_origin (win, &t->x, &t->y);
		t->s = cairo_image_surface_create (CAIRO_FORMAT_RGB24, width, height);
		cairo_surface_flush (t->s);
		for (int y = 0; y < height; ++y) {
			memcpy (cairo_image_surface_get_data (t->s) + y * cairo_image_surface_get_stride (t->s), (char*) bits + y * width * 4, width * 4);
		}
		cairo_surface_mark_dirty (t->s);
		SelectObject (dc, old);
		DeleteObject (bmp);
		g_object_set_data_full (G_OBJECT (w), TraceKey, t, delete_trace);
	}
	DeleteDC (dc);
	ReleaseDC (0, screen);
}

static gboolean
trace_expose (GtkWidget* w, GdkEventExpose*, gpointer p)
{
	cairo_t* cr = gdk_cairo_create (gtk_widget_get_window (w));
	cairo_set_source_surface (cr, ((Trace*) p)->s, 0, 0);
	cairo_paint (cr);
	cairo_destroy (cr);
	return TRUE;
}

static gboolean
trace_step (gpointer p)
{
	Trace*       t = (Trace*) p;
	const double o = 1 - (g_get_monotonic_time () - t->begin) / (TraceMs * 1000);
	if (o <= 0) {
		delete_trace (t);
		return FALSE;
	}
	gtk_window_set_opacity (GTK_WINDOW (t->window), o);
	return TRUE;
}

static void
menu_unmap (GtkWidget* w)
{
	Trace* t = (Trace*) g_object_get_data (G_OBJECT (w), TraceKey);
	if (t && g_get_monotonic_time () - t->begin < 120000) {
		g_object_steal_data (G_OBJECT (w), TraceKey);
		t->window = gtk_window_new (GTK_WINDOW_POPUP);
		gtk_widget_set_app_paintable (t->window, TRUE);
		g_signal_connect (t->window, "expose-event", G_CALLBACK (trace_expose), t);
		gtk_window_resize (GTK_WINDOW (t->window), cairo_image_surface_get_width (t->s), cairo_image_surface_get_height (t->s));
		gtk_window_move (GTK_WINDOW (t->window), t->x, t->y);
		gtk_widget_realize (t->window);
		prepare_window (gtk_widget_get_window (t->window));
		/* the pointer goes through */
		HWND h = (HWND) GDK_WINDOW_HWND (gtk_widget_get_window (t->window));
		SetWindowLongPtr (h, GWL_EXSTYLE, GetWindowLongPtr (h, GWL_EXSTYLE) | WS_EX_LAYERED | WS_EX_TRANSPARENT | WS_EX_NOACTIVATE);
		gtk_window_set_opacity (GTK_WINDOW (t->window), 1);
		gtk_widget_show (t->window);
		gdk_window_process_updates (gtk_widget_get_window (t->window), TRUE);
		t->begin = g_get_monotonic_time ();
		g_timeout_add (15, trace_step, t);
	}
	menu_unmap_0 (w);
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
	cairo_t*     cr = gdk_cairo_create (ev->window);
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

	if (ev->window == m->bin_window) {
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
		cairo_t* cr = gdk_cairo_create (ev->window);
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
	cairo_t* cr = gdk_cairo_create (ev->window);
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
		fill_rounded (cr, 0, 0, W, H, 6, path ? (light ? 0x00000033 : 0xffffff2b) : 0x2b64f9ff);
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

} // namespace Logic
