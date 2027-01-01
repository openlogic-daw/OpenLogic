/*
 * OpenLogic - icons, text, values and colours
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

#include <pango/pangocairo.h>

#include <ytkmm/entry.h>
#include <ytkmm/label.h>
#include <ytkmm/box.h>
#include <ytkmm/toggleaction.h>
#include <ytkmm/window.h>

#include "ardour/filesystem_paths.h"
#include "gtkmm2ext/keyboard.h"
#include "pbd/file_utils.h"
#include "pbd/search_path.h"
#include "pbd/strsplit.h"

#include "logic_widgets.h"
#include "timers.h"
#include "ui_config.h"

#include "pbd/i18n.h"

namespace Logic {

sigc::signal<void, std::string> HelpChanged;

void
set_help (std::string const& s)
{
	HelpChanged (s); /* EMIT SIGNAL */
}

struct IconPath {
	char const* icon;
	char        mode; /* f fill, e fill even-odd, s stroke, h hole, H stroked hole */
	float       width;
	char const* path;
};

static IconPath const icon_paths[] = {
#include "logic_icons_data.h"
};

double
scale ()
{
	return std::max (1.f, UIConfiguration::instance ().get_ui_scale ());
}

int
px (double v)
{
	return (int) rint (v * scale ());
}

/* ---- Logic Pro 11: lighter greys, measured in captures ---- */

static Skin the_skin = NoSkin;

Skin
set_skin (Skin s)
{
	const Skin before = the_skin;
	the_skin          = s;
	return before;
}

static Color
skinned (Color c)
{
	const int r = (c >> 24) & 255, g = (c >> 16) & 255, b = (c >> 8) & 255;
	/* the blue of what is on, and what is not */
	switch (c >> 8) {
		case 0x0d5295: return 0x276cba00 | (c & 255);
		case 0x2a69a6: return 0x3f7fca00 | (c & 255);
		case 0x2c3540: return 0x66666600 | (c & 255);
		case 0x7c8894: return 0xb8b8b800 | (c & 255);
		default: break;
	}
	if (abs (r - g) > 3 || abs (g - b) > 5 || (c & 255) < 0x80) {
		return c;
	}
	/* from the greys of 13 to those of 11 */
	static const int panel[][2] = { { 0, 0 }, { 0x14, 0x34 }, { 0x1c, 0x48 }, { 0x22, 0x55 }, { 0x26, 0x57 }, { 0x32, 0x67 }, { 0x41, 0x73 }, { 0x5e, 0x98 }, { 0x85, 0xb4 }, { 0xff, 0xff } };
	static const int tools[][2] = { { 0, 0 }, { 0x14, 0x30 }, { 0x22, 0x47 }, { 0x33, 0x57 }, { 0x41, 0x69 }, { 0x5e, 0x8c }, { 0x85, 0xb0 }, { 0xff, 0xff } };
	const int (*t)[2]           = the_skin == ToolSkin ? tools : panel;
	while (t[1][0] < g) {
		++t;
	}
	const int v = t[0][1] + (g - t[0][0]) * (t[1][1] - t[0][1]) / (t[1][0] - t[0][0]);
	return ((Color) v << 24) | (v << 16) | (v << 8) | (c & 255);
}

Color
panel_color (Color c)
{
	const Skin before = set_skin (logic11 () ? PanelSkin : NoSkin);
	const Color r     = the_skin == NoSkin ? c : skinned (c);
	set_skin (before);
	return r;
}

void
set_color (cairo_t* cr, Color c)
{
	if (the_skin != NoSkin) {
		c = skinned (c);
	}
	cairo_set_source_rgba (cr, ((c >> 24) & 255) / 255., ((c >> 16) & 255) / 255., ((c >> 8) & 255) / 255., (c & 255) / 255.);
}

void
fill_rect (cairo_t* cr, double x, double y, double w, double h, Color c)
{
	set_color (cr, c);
	cairo_rectangle (cr, x, y, w, h);
	cairo_fill (cr);
}

void
rounded (cairo_t* cr, double x, double y, double w, double h, double r)
{
	r = std::max (0., std::min (r, std::min (w, h) * .5));
	cairo_new_sub_path (cr);
	cairo_arc (cr, x + w - r, y + r, r, -M_PI_2, 0);
	cairo_arc (cr, x + w - r, y + h - r, r, 0, M_PI_2);
	cairo_arc (cr, x + r, y + h - r, r, M_PI_2, M_PI);
	cairo_arc (cr, x + r, y + r, r, M_PI, 3 * M_PI_2);
	cairo_close_path (cr);
}

void
fill_rounded (cairo_t* cr, double x, double y, double w, double h, double r, Color c)
{
	rounded (cr, x, y, w, h, r);
	set_color (cr, c);
	cairo_fill (cr);
}

static void
run_path (cairo_t* cr, char const* s)
{
	while (*s) {
		const char op = *s++;
		double     v[6];
		const int  n = op == 'C' ? 6 : op == 'Z' ? 0 : 2;
		for (int i = 0; i < n; ++i) {
			char* end;
			v[i] = g_ascii_strtod (s, &end);
			if (end == s) {
				return;
			}
			s = end;
		}
		switch (op) {
			case 'M': cairo_move_to (cr, v[0], v[1]); break;
			case 'L': cairo_line_to (cr, v[0], v[1]); break;
			case 'C': cairo_curve_to (cr, v[0], v[1], v[2], v[3], v[4], v[5]); break;
			case 'Z': cairo_close_path (cr); break;
			case ' ': break;
			default: return;
		}
	}
}

/** a part of an icon that has already been read */
struct Stroke {
	char          mode;
	float         width;
	cairo_path_t* path;
};

/** all the parts of an icon. They are read once: reading the numbers again each
 * time was most of what it took to paint a track or a channel strip */
static std::vector<Stroke> const*
strokes (char const* name)
{
	static std::unordered_map<std::string, std::vector<Stroke>> all;
	if (all.empty ()) {
		cairo_surface_t* s  = cairo_image_surface_create (CAIRO_FORMAT_A8, 1, 1);
		cairo_t*         cr = cairo_create (s);
		/* cairo keeps the points in 256ths of a pixel */
		cairo_scale (cr, 64, 64);
		for (auto const& p : icon_paths) {
			cairo_new_path (cr);
			run_path (cr, p.path);
			all[p.icon].push_back (Stroke { p.mode, p.width, cairo_copy_path (cr) });
		}
		cairo_destroy (cr);
		cairo_surface_destroy (s);
	}
	auto i = all.find (name);
	return i == all.end () ? 0 : &i->second;
}

bool
have_icon (char const* name)
{
	return strokes (name) != 0;
}

void
check_box (cairo_t* cr, double x, double y, bool on)
{
	fill_rounded (cr, x, y, 16, 16, 4, on ? 0x2b64f9ff : 0x3a3a3aff);
	if (on) {
		cairo_move_to (cr, x + 4, y + 8.2);
		cairo_line_to (cr, x + 7, y + 11.2);
		cairo_line_to (cr, x + 12, y + 4.8);
		set_color (cr, 0xffffffff);
		cairo_set_line_width (cr, 1.8);
		cairo_stroke (cr);
	}
}

void
icon (cairo_t* cr, char const* name, double x, double y, double size, Color fg, Color hole, double stroke, double degrees)
{
	std::vector<Stroke> const* parts = strokes (name);
	if (!parts) {
		return;
	}
	cairo_save (cr);
	cairo_translate (cr, x, y);
	if (degrees != 0) {
		cairo_translate (cr, size * .5, size * .5);
		cairo_rotate (cr, degrees * M_PI / 180.);
		cairo_translate (cr, -size * .5, -size * .5);
	}
	cairo_scale (cr, size / 24., size / 24.);
	cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
	for (auto const& p : *parts) {
		cairo_new_path (cr);
		cairo_append_path (cr, p.path);
		set_color (cr, (p.mode == 'h' || p.mode == 'H') ? hole : fg);
		if (p.mode == 's' || p.mode == 'H') {
			/* 1.7 is what an icon has when it says nothing */
			const double w = p.width > 0 ? p.width : 1.7;
			cairo_set_line_width (cr, (stroke > 0 && fabs (w - 1.7) < .01) ? stroke : w);
			cairo_stroke (cr);
		} else {
			cairo_set_fill_rule (cr, p.mode == 'e' ? CAIRO_FILL_RULE_EVEN_ODD : CAIRO_FILL_RULE_WINDING);
			cairo_fill (cr);
		}
	}
	cairo_restore (cr);
}

void
app_icon (cairo_t* cr, double x, double y, double size)
{
	static cairo_surface_t* s = 0;
	if (!s) {
		PBD::Searchpath path (ARDOUR::ardour_data_search_path ());
		std::string     file;
		path.add_subdirectory_to_paths ("resources");
		if (PBD::find_file (path, PROGRAM_NAME "-icon_256px.png", file)) {
			s = cairo_image_surface_create_from_png (file.c_str ());
		}
	}
	if (!s || cairo_surface_status (s) != CAIRO_STATUS_SUCCESS) {
		return;
	}
	const double k = size / cairo_image_surface_get_width (s);
	cairo_save (cr);
	cairo_translate (cr, x, y);
	cairo_scale (cr, k, k);
	cairo_set_source_surface (cr, s, 0, 0);
	cairo_pattern_set_filter (cairo_get_source (cr), CAIRO_FILTER_GOOD);
	cairo_paint (cr);
	cairo_restore (cr);
}

void
metronome (cairo_t* cr, double x, double y, double size, Color fg, double fill, double side)
{
	static char const* const body = "M9.2 5.2L4 18.4C3.7 19.3 4.2 20.2 5.2 20.2L18.8 20.2C19.8 20.2 20.3 19.3 20 18.4L14.8 5.2C14.6 4.6 14.1 4.2 13.5 4.2L10.5 4.2C9.9 4.2 9.4 4.6 9.2 5.2Z";
	auto faded = [fg] (double a) { return (fg & 0xffffff00) | (Color) rint ((fg & 0xff) * std::min (1., std::max (0., a))); };
	cairo_save (cr);
	cairo_translate (cr, x, y);
	cairo_scale (cr, size / 24., size / 24.);
	cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
	cairo_set_line_width (cr, 1.7);
	cairo_new_path (cr);
	run_path (cr, body);
	set_color (cr, faded (fill));
	cairo_fill_preserve (cr);
	set_color (cr, fg);
	cairo_stroke (cr);
	run_path (cr, "M5.6 15.4L18.4 15.4");
	cairo_stroke (cr);
	/* the needle does not turn: one fades and the other appears */
	run_path (cr, "M12.6 15L4 6.4");
	set_color (cr, faded (1 - side));
	cairo_stroke (cr);
	run_path (cr, "M11.4 15L20 6.4");
	set_color (cr, faded (side));
	cairo_stroke (cr);
	cairo_restore (cr);
}

void
button_icon (cairo_t* cr, int w, int h, uint32_t color, void* name)
{
	const double s = std::min (w, h) * .82;
	icon (cr, (char const*) name, (w - s) * .5, (h - s) * .5, s, color);
}

/* ---- text ---- */

static double
tracking (double size)
{
	/* the letter-spacing table of SF Pro Text, in em */
	static double const t[][2] = { { 8.5, .018 }, { 9, .017 }, { 9.5, .014 }, { 10.5, .009 }, { 11, .006 }, { 11.5, .003 }, { 12, 0 }, { 12.5, -.003 }, { 13, -.006 }, { 14, -.011 }, { 15, -.016 }, { 16, -.02 } };
	static int const n = sizeof (t) / sizeof (t[0]);
	if (size <= t[0][0]) {
		return t[0][1];
	}
	for (int i = 1; i < n; ++i) {
		if (size <= t[i][0]) {
			const double f = (size - t[i - 1][0]) / (t[i][0] - t[i - 1][0]);
			return t[i - 1][1] + f * (t[i][1] - t[i - 1][1]);
		}
	}
	return t[n - 1][1];
}

static PangoLayout*
new_layout (cairo_t* cr, std::string const& str, double size, int weight, unsigned flags)
{
	/* the text of macOS is as dense as Medium is here: measured in Logic on this
	 * same screen. Large figures stay thin. */
	if (weight < 500 && size < 18 && !(flags & Display)) {
		weight = 500;
	}
	PangoLayout*          l  = pango_cairo_create_layout (cr);
	PangoFontDescription* fd = pango_font_description_new ();
	pango_font_description_set_family (fd, (flags & Display) ? "SF Pro Display,SF Pro Text,Segoe UI" : "SF Pro Text,Segoe UI");
	pango_font_description_set_absolute_size (fd, size * PANGO_SCALE);
	pango_font_description_set_weight (fd, (PangoWeight) weight);
	pango_layout_set_font_description (l, fd);
	pango_font_description_free (fd);

	PangoAttrList* al = pango_attr_list_new ();
	if (!(flags & Display)) {
		pango_attr_list_insert (al, pango_attr_letter_spacing_new (rint (tracking (size) * size * PANGO_SCALE)));
	}
	if (flags & Tabular) {
		pango_attr_list_insert (al, pango_attr_font_features_new ("tnum=1"));
	}
	if (flags & Strike) {
		pango_attr_list_insert (al, pango_attr_strikethrough_new (TRUE));
	}
	pango_layout_set_attributes (l, al);
	pango_attr_list_unref (al);

	/* place the glyphs at fractions of a pixel, as browsers do */
	PangoContext*         pc = pango_layout_get_context (l);
	cairo_font_options_t* fo = cairo_font_options_create ();
	cairo_font_options_set_hint_metrics (fo, CAIRO_HINT_METRICS_OFF);
	cairo_font_options_set_hint_style (fo, CAIRO_HINT_STYLE_NONE);
	cairo_font_options_set_antialias (fo, CAIRO_ANTIALIAS_GRAY);
	pango_cairo_context_set_font_options (pc, fo);
	cairo_font_options_destroy (fo);
	pango_layout_context_changed (l);

	pango_layout_set_text (l, str.c_str (), -1);
	return l;
}

/** what makes a text different from another */
static std::string
text_key (std::string const& str, double size, int weight, unsigned flags, double max)
{
	char buf[48];
	snprintf (buf, sizeof (buf), "%d %d %u %d|", (int) rint (size * 100), weight, flags, (int) ceil (max * 4));
	return buf + str;
}

namespace {

/** Words that have been drawn already. Nearly everything is painted again with
 * the same ones, and to draw them is what takes the time in each frame */
struct Words {
	struct Mask {
		cairo_surface_t* s;
		int              x, y; ///< of its corner, from that of the text
	};
	PangoLayout*                       layout;
	double                             w, h, x;
	std::unordered_map<unsigned, Mask> masks; ///< for each part of a pixel and each scale
};

} // namespace

/** @p max not 0: cut to that width */
static Words&
words (cairo_t* cr, std::string const& str, double size, int weight, unsigned flags, double max = 0)
{
	static std::unordered_map<std::string, Words> known;
	const std::string                             key = text_key (str, size, weight, flags, max);
	auto                                          i   = known.find (key);
	if (i != known.end ()) {
		return i->second;
	}
	if (known.size () > 2000) {
		/* counters and such: begin again */
		for (auto const& k : known) {
			g_object_unref (k.second.layout);
			for (auto const& m : k.second.masks) {
				cairo_surface_destroy (m.second.s);
			}
		}
		known.clear ();
	}
	Words& t = known[key];
	t.layout = new_layout (cr, str, size, weight, flags);
	if (max > 0) {
		pango_layout_set_ellipsize (t.layout, PANGO_ELLIPSIZE_END);
		pango_layout_set_width (t.layout, std::max (1., max) * PANGO_SCALE);
	}
	PangoRectangle r;
	pango_layout_get_extents (t.layout, 0, &r);
	t.w = r.width / (double) PANGO_SCALE;
	t.h = r.height / (double) PANGO_SCALE;
	t.x = r.x / (double) PANGO_SCALE;
	return t;
}

/** at quarters of a pixel, so that a text that moves does not jump */
static void
draw_words (cairo_t* cr, Words& t, double x, double y)
{
	cairo_matrix_t m;
	cairo_get_matrix (cr, &m);
	if (m.xy != 0 || m.yx != 0 || m.xx != m.yy || m.xx <= 0 || m.xx > 8) {
		cairo_move_to (cr, x, y);
		pango_cairo_update_layout (cr, t.layout);
		pango_cairo_show_layout (cr, t.layout);
		return;
	}
	const int qx = (int) floor ((x * m.xx + m.x0) * 4 + .5), qy = (int) floor ((y * m.yy + m.y0) * 4 + .5);
	const int fx = qx & 3, fy = qy & 3, px = (qx - fx) / 4, py = (qy - fy) / 4;
	const unsigned key = (unsigned) rint (m.xx * 10000) * 16 + fx * 4 + fy;
	auto           i   = t.masks.find (key);
	if (i == t.masks.end ()) {
		if (t.masks.size () > 32) {
			/* something is changing its size */
			for (auto const& k : t.masks) {
				cairo_surface_destroy (k.second.s);
			}
			t.masks.clear ();
		}
		PangoRectangle ink;
		pango_layout_get_extents (t.layout, &ink, 0);
		const double     k  = m.xx / PANGO_SCALE;
		const int        x0 = (int) floor (ink.x * k) - 2, y0 = (int) floor (ink.y * k) - 2;
		const int        w  = (int) ceil ((ink.x + ink.width) * k) + 3 - x0, h = (int) ceil ((ink.y + ink.height) * k) + 3 - y0;
		cairo_surface_t* s  = cairo_image_surface_create (CAIRO_FORMAT_A8, std::max (1, w), std::max (1, h));
		cairo_t*         c  = cairo_create (s);
		cairo_translate (c, fx / 4. - x0, fy / 4. - y0);
		cairo_scale (c, m.xx, m.yy);
		pango_cairo_update_layout (c, t.layout);
		pango_cairo_show_layout (c, t.layout);
		cairo_destroy (c);
		i = t.masks.insert ({ key, { s, x0, y0 } }).first;
	}
	cairo_save (cr);
	cairo_identity_matrix (cr);
	cairo_mask_surface (cr, i->second.s, px + i->second.x, py + i->second.y);
	cairo_restore (cr);
}

double
text (cairo_t* cr, std::string const& str, double x, double yc, double size, Color c, Align align, int weight, double max, unsigned flags)
{
	if (str.empty ()) {
		return 0;
	}
	Words* t = &words (cr, str, size, weight, flags);
	if (max > 0 && t->w > max) {
		t = &words (cr, str, size, weight, flags, max);
	}
	if (align == Center) {
		x -= t->w * .5;
	} else if (align == Right) {
		x -= t->w;
	}
	set_color (cr, c);
	draw_words (cr, *t, x - t->x, yc - t->h * .5);
	return t->w;
}

double
text_width (std::string const& str, double size, int weight, unsigned flags)
{
	static std::unordered_map<std::string, double> known;
	const std::string                              key = text_key (str, size, weight, flags, 0);
	auto                                           i   = known.find (key);
	if (i != known.end ()) {
		return i->second;
	}
	if (known.size () > 5000) {
		known.clear ();
	}
	static cairo_surface_t* s  = cairo_image_surface_create (CAIRO_FORMAT_A8, 1, 1);
	static cairo_t*         cr = cairo_create (s);
	PangoLayout*            l  = new_layout (cr, str, size, weight, flags);
	PangoRectangle          r;
	pango_layout_get_extents (l, 0, &r);
	g_object_unref (l);
	return known[key] = r.width / (double) PANGO_SCALE;
}

/* ---- values ---- */

double
db_to_pos (double d)
{
	return d <= -60 ? 0 : std::min (1., pow ((d + 60) / 66, 2.3));
}

double
pos_to_db (double p)
{
	if (p <= 0) {
		return -INFINITY;
	}
	return std::min (6., 66 * pow (p, 1 / 2.3) - 60);
}

std::string
db_text (double d)
{
	if (!(d > -60)) {
		return "-\u221e";
	}
	char buf[16];
	snprintf (buf, sizeof (buf), "%.1f", fabs (d) < .05 ? 0. : d);
	return buf;
}

void
window_button (cairo_t* cr, WindowButton b, double x, double y, Color c, double size)
{
	const double r = size / 2;
	cairo_save (cr);
	cairo_new_path (cr);
	set_color (cr, c);
	cairo_set_line_width (cr, 1);
	cairo_set_line_cap (cr, CAIRO_LINE_CAP_BUTT);
	cairo_set_line_join (cr, CAIRO_LINE_JOIN_MITER);
	switch (b) {
		case MinimizeButton:
			cairo_move_to (cr, x - r, y + .5);
			cairo_line_to (cr, x + r, y + .5);
			break;
		case MaximizeButton:
			cairo_rectangle (cr, x - r + .5, y - r + .5, size - 1, size - 1);
			break;
		case RestoreButton:
			cairo_rectangle (cr, x - r + .5, y - r + 2.5, size - 3, size - 3);
			cairo_move_to (cr, x - r + 2.5, y - r + 2.5);
			cairo_line_to (cr, x - r + 2.5, y - r + .5);
			cairo_line_to (cr, x + r - .5, y - r + .5);
			cairo_line_to (cr, x + r - .5, y + r - 2.5);
			cairo_line_to (cr, x + r - 2.5, y + r - 2.5);
			break;
		case CloseButton:
			cairo_move_to (cr, x - r, y - r);
			cairo_line_to (cr, x + r, y + r);
			cairo_move_to (cr, x + r, y - r);
			cairo_line_to (cr, x - r, y + r);
			break;
	}
	cairo_stroke (cr);
	cairo_restore (cr);
}

void
close_light (cairo_t* cr, double x, double y, bool hover)
{
	if (hover) {
		fill_rounded (cr, x - 10, y - 10, 20, 20, 4, 0xc42b1cff);
	}
	window_button (cr, CloseButton, x, y, hover ? 0xffffffff : 0xc8c8c8ff);
}

void
knob (cairo_t* cr, double x, double y, double size, double v, bool bi, bool hover, std::string const& label)
{
	const double from = bi ? .5 : 0;
	dial (cr, x, y, size, v, std::min (from, v), std::max (from, v), 0x45c868ff, hover, label);
}

void
dial (cairo_t* cr, double x, double y, double size, double v, double from, double to, Color arc, bool hover, std::string const& label)
{
	const double cx = x + size * .5, cy = y + size * .5, r = size * .5;
	auto         angle = [] (double u) { return (u * 270 - 225) * M_PI / 180; };
	const double a = angle (v);

	/* sectors, as the conic gradients of the mock-up */
	auto sector = [&] (double u0, double u1, Color c) {
		set_color (cr, c);
		cairo_move_to (cr, cx, cy);
		cairo_arc (cr, cx, cy, r, angle (u0), angle (u1));
		cairo_close_path (cr);
		cairo_fill (cr);
	};
	sector (0, 1, 0x0f0f0fff);
	if (to - from > .0003) {
		sector (from, to, arc);
	}
	const double cap = size * .78 * .5;
	cairo_arc (cr, cx, cy, cap + 1, 0, 2 * M_PI);
	set_color (cr, 0x0f0f0fff);
	cairo_fill (cr);
	cairo_arc (cr, cx, cy, cap, 0, 2 * M_PI);
	set_color (cr, hover ? 0x898989ff : 0x747474ff);
	cairo_fill (cr);

	cairo_save (cr);
	cairo_translate (cr, cx, cy);
	cairo_rotate (cr, a + M_PI_2);
	fill_rounded (cr, -1, -cap, 2, cap * 2 * .32, 1, 0xf2f2f2ff);
	cairo_restore (cr);

	if (!label.empty ()) {
		text (cr, label, cx, cy + 1, 10.5, 0x000000aa, Center, 400);
		text (cr, label, cx, cy, 10.5, 0xecececff, Center, 400);
	}
}

Tones
tones (Color c)
{
	/* the palette of the mock-up: body, selected title, icon, content */
	static Tones const known[] = {
		{ 0x167c97ff, 0xb7f2feff, 0x2fb5e3ff, 0xb4ecfaff },
		{ 0xc09a0dff, 0xffe98aff, 0xf2b91dff, 0xfff0b0ff },
		{ 0x332551ff, 0xd9c8ffff, 0x6a3bc4ff, 0xa68be0ff },
		{ 0x366eabff, 0xc9e1feff, 0x58a7feff, 0xcbe4feff }, /* measured in Logic 13, the one of new audio tracks */
		{ 0x3063a1ff, 0xc3deffff, 0x4c9bffff, 0xc6deffff },
		{ 0x6638a7ff, 0xe2ccffff, 0x8f5cf0ff, 0xdcc6ffff },
		{ 0x9d4c18ff, 0xffd5b8ff, 0xff8a3cff, 0xffd0acff },
		{ 0xa01aa0ff, 0xffc8fbff, 0xea4fe0ff, 0xffc4faff },
		{ 0xc43c11ff, 0xffd0bfff, 0xff6a3dff, 0xffcdb8ff },
		{ 0x2f8f4aff, 0xb9feccff, 0x46d46bff, 0xc3f7d0ff },
	};
	c |= 0xff;
	if (c == 0x3063e8ff) {
		c = 0x366eabff; /* the audio tracks of the projects made before it was measured */
	}
	for (auto const& t : known) {
		int d = 0;
		for (int s = 8; s < 32; s += 8) {
			d = std::max (d, abs ((int) ((t.body >> s) & 255) - (int) ((c >> s) & 255)));
		}
		if (d <= 3) {
			return t;
		}
	}
	/* any other colour: same relations, by hue */
	double h, s, v, a;
	Gtkmm2ext::color_to_hsva (c, h, s, v, a);
	Tones t;
	t.body    = c;
	t.title   = Gtkmm2ext::hsva_to_color (h, s * .28, 1, 1);
	t.icon    = Gtkmm2ext::hsva_to_color (h, std::min (1., s * .95), std::min (1., std::max (.75, v * 1.45)), 1);
	t.content = Gtkmm2ext::hsva_to_color (h, s * .30, .99, 1);
	return t;
}

char const*
track_icon (std::string const& name, bool midi, bool bus, bool master)
{
	gchar*            low = g_utf8_strdown (name.c_str (), -1);
	const std::string n (low);
	g_free (low);

	static char const* const words[][2] = {
		{ "piano", "piano" }, { "keys", "piano" }, { "rhodes", "piano" }, { "organ", "piano" }, { "keyboard", "piano" },
		{ "bass", "bajo" }, { "bajo", "bajo" }, { "guit", "bajo" }, { "gtr", "bajo" },
		{ "kick", "bombo" }, { "bombo", "bombo" }, { "bd", "bombo" },
		{ "snare", "caja" }, { "caja", "caja" }, { "hat", "charles" }, { "tom", "tom" },
		{ "crash", "platillo" }, { "ride", "platillo" }, { "cym", "platillo" }, { "overhead", "platillo" },
		{ "perc", "percusion" }, { "shaker", "percusion" }, { "tamb", "percusion" },
		{ "drum", "bateria" }, { "bater", "bateria" },
		{ "vocal", "voz" }, { "vox", "voz" }, { "voz", "voz" }, { "voice", "voz" }, { "sing", "voz" }, { "choir", "voz" },
		{ "synth", "sinte" }, { "arp", "sinte" }, { "seq", "sinte" }, { "lead", "sinte" }, { "string", "sinte" }, { "pad", "sinte" },
	};
	if (!master && !bus) {
		for (auto const& w : words) {
			if (n.find (w[0]) != std::string::npos && have_icon (w[1])) {
				return w[1];
			}
		}
	}
	return (midi && have_icon ("notas")) ? "sinte" : "audio";
}

} // namespace Logic
