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

#include <pango/pangocairo.h>

#include <ytkmm/entry.h>
#include <ytkmm/label.h>
#include <ytkmm/box.h>
#include <ytkmm/toggleaction.h>
#include <ytkmm/window.h>

#include "gtkmm2ext/keyboard.h"
#include "pbd/strsplit.h"

#include "logic_widgets.h"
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

void
set_color (cairo_t* cr, Color c)
{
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

bool
have_icon (char const* name)
{
	for (auto const& p : icon_paths) {
		if (!strcmp (p.icon, name)) {
			return true;
		}
	}
	return false;
}

void
icon (cairo_t* cr, char const* name, double x, double y, double size, Color fg, Color hole, double stroke, double degrees)
{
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
	bool found = false;
	for (auto const& p : icon_paths) {
		if (strcmp (p.icon, name)) {
			if (found) {
				break;
			}
			continue;
		}
		found = true;
		cairo_new_path (cr);
		run_path (cr, p.path);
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
layout_for (cairo_t* cr, std::string const& str, double size, int weight, unsigned flags)
{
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

double
text (cairo_t* cr, std::string const& str, double x, double yc, double size, Color c, Align align, int weight, double max, unsigned flags)
{
	if (str.empty ()) {
		return 0;
	}
	PangoLayout*   l = layout_for (cr, str, size, weight, flags);
	PangoRectangle r;
	pango_layout_get_extents (l, 0, &r);
	double w = r.width / (double) PANGO_SCALE;
	if (max > 0 && w > max) {
		pango_layout_set_ellipsize (l, PANGO_ELLIPSIZE_END);
		pango_layout_set_width (l, std::max (1., max) * PANGO_SCALE);
		pango_layout_get_extents (l, 0, &r);
		w = r.width / (double) PANGO_SCALE;
	}
	if (align == Center) {
		x -= w * .5;
	} else if (align == Right) {
		x -= w;
	}
	set_color (cr, c);
	cairo_move_to (cr, x - r.x / (double) PANGO_SCALE, yc - r.height * .5 / PANGO_SCALE);
	pango_cairo_show_layout (cr, l);
	g_object_unref (l);
	return w;
}

double
text_width (std::string const& str, double size, int weight, unsigned flags)
{
	static cairo_surface_t* s  = cairo_image_surface_create (CAIRO_FORMAT_A8, 1, 1);
	static cairo_t*         cr = cairo_create (s);
	PangoLayout*            l  = layout_for (cr, str, size, weight, flags);
	PangoRectangle          r;
	pango_layout_get_extents (l, 0, &r);
	g_object_unref (l);
	return r.width / (double) PANGO_SCALE;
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
knob (cairo_t* cr, double x, double y, double size, double v, bool bi, bool hover, std::string const& label)
{
	const double cx = x + size * .5, cy = y + size * .5;
	const double a  = ((bi ? (v - .5) * 2 * 135 : v * 270 - 135) - 90) * M_PI / 180;
	const double a0 = (-135 - 90) * M_PI / 180, a1 = (135 - 90) * M_PI / 180;
	const double r  = size * .5;

	/* sectors, as the conic gradients of the mock-up */
	set_color (cr, 0x0f0f0fff);
	cairo_move_to (cr, cx, cy);
	cairo_arc (cr, cx, cy, r, a0, a1);
	cairo_close_path (cr);
	cairo_fill (cr);
	const double from = bi ? std::min (-M_PI_2, a) : a0;
	const double to   = bi ? std::max (-M_PI_2, a) : a;
	if (to - from > .001) {
		set_color (cr, 0x45c868ff);
		cairo_move_to (cr, cx, cy);
		cairo_arc (cr, cx, cy, r, from, to);
		cairo_close_path (cr);
		cairo_fill (cr);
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
		{ 0x3063a1ff, 0xc3deffff, 0x4c9bffff, 0xc6deffff },
		{ 0x6638a7ff, 0xe2ccffff, 0x8f5cf0ff, 0xdcc6ffff },
		{ 0x9d4c18ff, 0xffd5b8ff, 0xff8a3cff, 0xffd0acff },
		{ 0xa01aa0ff, 0xffc8fbff, 0xea4fe0ff, 0xffc4faff },
		{ 0xc43c11ff, 0xffd0bfff, 0xff6a3dff, 0xffcdb8ff },
		{ 0x2f8f4aff, 0xb9feccff, 0x46d46bff, 0xc3f7d0ff },
	};
	c |= 0xff;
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

/* ------------------------------------------------------------------ */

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
	cairo_t*              cr = gdk_cairo_create (get_window ()->gobj ());

	gdk_cairo_region (cr, ev->region);
	cairo_clip (cr);
	if (!get_visible_window ()) {
		cairo_translate (cr, a.get_x (), a.get_y ());
	}
	cairo_rectangle (cr, 0, 0, a.get_width (), a.get_height ());
	cairo_clip (cr);
	if (_bg) {
		set_color (cr, _bg);
		cairo_paint (cr);
	}
	const double s = scale ();
	cairo_scale (cr, s, s);
	paint (cr, a.get_width () / s, a.get_height () / s);
	cairo_destroy (cr);
	return Gtk::EventBox::on_expose_event (ev);
}

/* ------------------------------------------------------------------ */

void
Piece::redraw ()
{
	if (_bar && _shown) {
		const Gtk::Allocation a = _bar->get_allocation ();
		const double          s = scale ();
		const int ox = _bar->get_visible_window () ? 0 : a.get_x ();
		const int oy = _bar->get_visible_window () ? 0 : a.get_y ();
		if (_bar->get_window ()) {
			gtk_widget_queue_draw_area (GTK_WIDGET (_bar->gobj ()), ox + (int) floor (_x * s) - 3, oy, (int) ceil (_w * s) + 6, a.get_height ());
		}
	}
}

void
Piece::resized ()
{
	if (_bar) {
		_bar->relayout ();
	}
}

void
Piece::set_shown (bool yn)
{
	if (_shown != yn) {
		_shown = yn;
		resized ();
	}
}

void
Piece::menu_below (Gtk::Menu& m, double x)
{
	if (_bar) {
		popup_below (m, *_bar, _x + x, _bar->top_of (this) + height ());
	}
}

/* ------------------------------------------------------------------ */

Group::Group (Look l)
	: _look (l)
	, _hover (-1)
	, _pressed (-1)
{
}

double
Group::height () const
{
	switch (_look) {
		case Capsule: return 36;
		case Segments: return 26;
		default: return 25;
	}
}

double
Group::item_width (size_t n) const
{
	Item const&  i = _items[n];
	const double d = (_look == Segments && n > 0) ? 1 : 0; /* divider */
	if (i.width > 0) {
		return i.width;
	}
	if (_look == Capsule) {
		return 40;
	}
	if (_look == Tiles) {
		return 33 + (n ? 9 : 0);
	}
	if (!i.text.empty ()) {
		return d + 18 + (i.icon.empty () ? 0 : 23) + text_width (i.text, 13) + (i.arrow ? 23 : 0);
	}
	return d + 34 + (i.arrow ? 17 : 0);
}

double
Group::width () const
{
	double w = _look == Capsule ? 6 : 0;
	for (size_t n = 0; n < _items.size (); ++n) {
		w += item_width (n);
	}
	return w;
}

double
Group::left_of (int k) const
{
	double l = _look == Capsule ? 3 : 0;
	for (int n = 0; n < k; ++n) {
		l += item_width (n);
	}
	return l;
}

int
Group::push (Item const& i)
{
	_items.push_back (i);
	resized ();
	return _items.size () - 1;
}

int
Group::add (std::string const& icon, std::string const& tip, std::function<void ()> clicked, Color on, double width)
{
	Item i { icon, "", tip, clicked, {}, {}, on, 0xecececff, 0xecececff, width, false, false, true, {}, {}, {} };
	if (_look == Segments) {
		i.fg_on = 0xffffffff;
	}
	return push (i);
}

int
Group::add (std::string const& icon, std::string const& tip, Glib::RefPtr<Gtk::Action> act, Color on, double width)
{
	const int n = add (icon, tip, std::function<void ()> (), on, width);
	Item&     i = _items[n];
	i.action    = act;
	if (act) {
		i.c1 = act->property_sensitive ().signal_changed ().connect (sigc::mem_fun (*this, &Group::redraw));
	}
	Glib::RefPtr<Gtk::ToggleAction> ta = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic (act);
	if (ta) {
		auto sync = [this, n] () {
			Glib::RefPtr<Gtk::ToggleAction> t = Glib::RefPtr<Gtk::ToggleAction>::cast_dynamic (_items[n].action);
			set_active (n, t->get_active ());
		};
		i.c2 = ta->signal_toggled ().connect (sync);
		sync ();
	}
	return n;
}

int
Group::add_text (std::string const& text, std::string const& tip, std::function<void ()> clicked, bool arrow, double width)
{
	const int n     = add ("", tip, clicked, 0, width);
	_items[n].text  = text;
	_items[n].arrow = arrow;
	resized ();
	return n;
}

void
Group::set_active (int n, bool yn)
{
	if (_items[n].active != yn) {
		_items[n].active = yn;
		redraw ();
	}
}

bool
Group::get_active (int n) const
{
	return _items[n].active;
}

void
Group::set_on_color (int n, Color c)
{
	if (_items[n].on != c) {
		_items[n].on = c;
		redraw ();
	}
}

void
Group::set_icon_color (int n, Color normal, Color active)
{
	if (_items[n].fg != normal || _items[n].fg_on != active) {
		_items[n].fg    = normal;
		_items[n].fg_on = active;
		redraw ();
	}
}

void
Group::set_icon (int n, std::string const& i)
{
	if (_items[n].icon != i) {
		_items[n].icon = i;
		redraw ();
	}
}

void
Group::set_text (int n, std::string const& t)
{
	if (_items[n].text != t) {
		_items[n].text = t;
		resized ();
	}
}

void
Group::set_enabled (int n, bool yn)
{
	if (_items[n].enabled != yn) {
		_items[n].enabled = yn;
		redraw ();
	}
}

void
Group::set_arrow (int n, bool yn)
{
	_items[n].arrow = yn;
	resized ();
}

void
Group::set_context (int n, std::function<void ()> f)
{
	_items[n].context = f;
}

void
Group::set_painter (int n, std::function<void (cairo_t*, double, double, double, Color)> f)
{
	_items[n].painter = f;
}

int
Group::at (double x) const
{
	double l = _look == Capsule ? 3 : 0;
	for (size_t i = 0; i < _items.size (); ++i) {
		const double w = item_width (i);
		if (x >= l && x < l + w) {
			return i;
		}
		l += w;
	}
	return -1;
}

void
Group::paint (cairo_t* cr, double w, double h)
{
	Color hole = 0x2f2f2fff;

	if (_look == Capsule) {
		hole = 0x262a2bff;
		fill_rounded (cr, -1, -1, w + 2, h + 2, h * .5 + 1, 0x131516ff);
		/* inset 1 px edges: lighter above and below, darker at the sides */
		cairo_pattern_t* p = cairo_pattern_create_linear (0, 0, 0, h);
		cairo_pattern_add_color_stop_rgb (p, 0, 0x54 / 255., 0x59 / 255., 0x5a / 255.);
		cairo_pattern_add_color_stop_rgb (p, .25, 0x38 / 255., 0x3d / 255., 0x3e / 255.);
		cairo_pattern_add_color_stop_rgb (p, .75, 0x38 / 255., 0x3d / 255., 0x3e / 255.);
		cairo_pattern_add_color_stop_rgb (p, 1, 0x4a / 255., 0x4f / 255., 0x50 / 255.);
		rounded (cr, 0, 0, w, h, h * .5);
		cairo_set_source (cr, p);
		cairo_fill (cr);
		cairo_pattern_destroy (p);
		fill_rounded (cr, 1, 1, w - 2, h - 2, h * .5 - 1, hole);
	} else if (_look == Segments) {
		cairo_save (cr);
		rounded (cr, 0, 0, w, h, 5);
		cairo_clip (cr);
		fill_rect (cr, 0, 0, w, h, 0x2f2f2fff);
		fill_rect (cr, 0, 0, w, 1, 0x383838ff);
	}

	double l = _look == Capsule ? 3 : 0;

	for (size_t n = 0; n < _items.size (); ++n) {
		Item const& i   = _items[n];
		double      iw  = item_width (n);
		const double next = l + iw;
		const bool  dim = !i.enabled || (i.action && !i.action->get_sensitive ());
		const bool  hov = _hover == (int) n && !dim;
		const bool  prs = _pressed == (int) n;
		Color       bg  = hole;
		Color       fg  = i.active ? i.fg_on : i.fg;
		double      isize = 16;

		if (_look == Capsule) {
			isize = 19;
			l += 1;
			iw -= 2;
			if (i.active) {
				bg = i.on ? i.on : 0x5d6366ff;
				fill_rounded (cr, l, 3, iw, 30, 15, bg);
				cairo_save (cr);
				rounded (cr, l, 3, iw, 30, 15);
				rounded (cr, l, 4, iw, 30, 15);
				cairo_set_fill_rule (cr, CAIRO_FILL_RULE_EVEN_ODD);
				cairo_clip (cr);
				fill_rect (cr, l, 3, iw, 15, 0xffffff2a);
				cairo_restore (cr);
			} else if (hov) {
				fill_rounded (cr, l, 3, iw, 30, 15, (i.on ? (i.on & 0xffffff00) : 0x5d636600) | 0x61);
			}
		} else if (_look == Segments) {
			if (n > 0) {
				fill_rect (cr, l, 0, 1, h, 0x242424ff);
				l += 1;
				iw -= 1;
			}
			if (i.active || hov || prs) {
				bg = i.active ? (hov ? 0x0a6dbbff : (i.on ? i.on : 0x025ca1ff)) : (prs ? 0x4a4a4aff : 0x3d3d3dff);
				fill_rect (cr, l, 0, iw, h, bg);
			}
		} else {
			isize = 15;
			if (n > 0) {
				l += 9;
				iw -= 9;
			}
			bg = i.active ? 0x4f5457ff : prs ? 0x555555ff : hov ? 0x444444ff : 0x333333ff;
			fill_rounded (cr, l, 0, iw, h, 5, bg);
		}

		if (dim) {
			fg = 0x666666ff;
		}
		const double yc = h * .5;

		if (!i.text.empty ()) {
			if (_look == Capsule) {
				/* "1234", tight */
				text (cr, i.text, l + iw * .5, yc, 12, fg, Center, 400);
			} else {
				double x = l + 9;
				if (!i.icon.empty ()) {
					icon (cr, i.icon.c_str (), x, yc - 8, 16, fg, bg);
					x += 23;
				}
				const double tail = i.arrow ? 23 : 0;
				if (i.width > 0 && !i.arrow) {
					text (cr, i.text, l + iw * .5, yc, 13, fg, Center);
				} else {
					text (cr, i.text, x, yc, 13, fg, Left, 300, l + iw - x - 8 - tail);
				}
				if (i.arrow) {
					icon (cr, i.width > 0 ? "sube_baja" : "abajo", l + iw - 25, yc - 8, 16, fg, bg);
				}
			}
		} else {
			const double all = isize + (i.arrow ? 17 : 0);
			const double x   = l + (iw - all) * .5;
			if (i.painter) {
				i.painter (cr, x, yc - isize * .5, isize, fg);
			} else {
				icon (cr, i.icon.c_str (), x, yc - isize * .5, isize, fg, bg);
			}
			if (i.arrow) {
				icon (cr, "abajo", x + isize + 7, yc - 5, 10, fg, bg);
			}
		}
		l = next;
	}

	if (_look == Segments) {
		cairo_restore (cr);
	}
}

bool
Group::press (double x, double, GdkEventButton* ev)
{
	const int n = at (x);
	if (n < 0 || ev->type != GDK_BUTTON_PRESS || !_items[n].enabled) {
		return n >= 0;
	}
	if (ev->button == 3 && _items[n].context) {
		_items[n].context ();
		return false;
	}
	if (ev->button != 1) {
		return false;
	}
	if (_items[n].arrow && _items[n].clicked) { /* menus open on press */
		_items[n].clicked ();
		return false;
	}
	_pressed = n;
	redraw ();
	return true;
}

void
Group::release (double x, double y, GdkEventButton*)
{
	const int n = at (x);
	const int p = _pressed;
	_pressed    = -1;
	redraw ();
	if (n < 0 || n != p || y < -6 || y > height () + 6) {
		return;
	}
	/* copy: the slot may change the items */
	std::function<void ()>    f   = _items[n].clicked;
	Glib::RefPtr<Gtk::Action> act = _items[n].action;
	if (f) {
		f ();
	} else if (act) {
		act->activate ();
	}
}

void
Group::hover (double x, double)
{
	const int n = x < 0 ? -1 : at (x);
	if (n != _hover) {
		_hover = n;
		redraw ();
	}
}

std::string
Group::tip () const
{
	return _hover >= 0 ? _items[_hover].tip : "";
}

/* ------------------------------------------------------------------ */

void
Label::paint (cairo_t* cr, double, double h)
{
	text (cr, _text, 0, h * .5, _size, _color, Left, _weight);
}

/* ------------------------------------------------------------------ */

void
volume_pill (cairo_t* cr, double x, double y, double w, double value, double level, Color body, bool hover, bool drag)
{
	const double H = 19;
	fill_rounded (cr, x, y, w, H, 10, body);
	if (level > .001) {
		cairo_save (cr);
		cairo_rectangle (cr, x + 7, y, (w - 14) * std::min (1., level), H);
		cairo_clip (cr);
		cairo_pattern_t* p = cairo_pattern_create_linear (x + 7, 0, x + w - 7, 0);
		cairo_pattern_add_color_stop_rgb (p, 0, 0x35 / 255., 0xc0 / 255., 0x5c / 255.);
		cairo_pattern_add_color_stop_rgb (p, .72, 0x35 / 255., 0xc0 / 255., 0x5c / 255.);
		cairo_pattern_add_color_stop_rgb (p, .88, 0xd9 / 255., 0xcc / 255., 0x3b / 255.);
		cairo_pattern_add_color_stop_rgb (p, 1, 0xf0 / 255., 0x86 / 255., 0x2e / 255.);
		rounded (cr, x + 7, y + 6.5, w - 14, 6, 3);
		cairo_set_source (cr, p);
		cairo_fill (cr);
		cairo_pattern_destroy (p);
		cairo_restore (cr);
	}
	const double k  = 15;
	const double r  = k * .5 * (drag ? 1.1 : 1);
	const double cx = x + 2 + value * (w - k - 4) + k * .5;
	const double cy = y + H * .5;
	cairo_arc (cr, cx, cy, r + 1, 0, 2 * M_PI);
	set_color (cr, 0x00000066);
	cairo_fill (cr);
	cairo_arc (cr, cx, cy, r, 0, 2 * M_PI);
	set_color (cr, drag ? 0xd0d0d0ff : hover ? 0xa9a9a9ff : 0x8b8b8bff);
	cairo_fill (cr);
	/* 1 px of light at the top edge */
	cairo_save (cr);
	cairo_arc (cr, cx, cy, r, 0, 2 * M_PI);
	cairo_new_sub_path (cr);
	cairo_arc (cr, cx, cy + 1, r, 0, 2 * M_PI);
	cairo_set_fill_rule (cr, CAIRO_FILL_RULE_EVEN_ODD);
	cairo_clip (cr);
	fill_rect (cr, cx - r, cy - r, 2 * r, r, 0xffffff30);
	cairo_restore (cr);
}

Slider::Slider (Look l, std::string const& tip, std::string const& icon)
	: _look (l)
	, _tip (tip)
	, _icon (icon)
	, _value (0)
	, _default (0)
	, _level (0)
	, _drag (false)
	, _hover (false)
	, _grab_x (0)
	, _grab_value (0)
{
}

double
Slider::width () const
{
	return _look == Volume ? 116 : 78;
}

double
Slider::height () const
{
	return _look == Volume ? 19 : 18;
}

double
Slider::left () const
{
	return _look == Volume ? 0 : 20;
}

double
Slider::track_width () const
{
	return _look == Volume ? 116 : 58;
}

double
Slider::knob_width () const
{
	return _look == Volume ? 19 : 19;
}

void
Slider::set_value (double v)
{
	v = std::min (1., std::max (0., v));
	if (fabs (v - _value) > 1e-6) {
		_value = v;
		redraw ();
	}
}

void
Slider::set_level (double v)
{
	v = std::min (1., std::max (0., v));
	if (fabs (v - _level) > .004) {
		_level = v;
		redraw ();
	}
}

void
Slider::paint (cairo_t* cr, double w, double h)
{
	if (_look == Volume) {
		fill_rounded (cr, 0, 1, w, h, 10, 0x343839ff);
		volume_pill (cr, 0, 0, w, _value, _level, 0x0f0f0fff, _hover, _drag);
		return;
	}
	const double tw = track_width (), l = left ();
	icon (cr, _icon.c_str (), 0, h * .5 - 6.5, 13, 0xaaaaaaff);
	fill_rounded (cr, l, 7, tw, 4, 2, 0x444444ff);
	cairo_save (cr);
	cairo_rectangle (cr, l, 0, _value * tw, h);
	cairo_clip (cr);
	fill_rounded (cr, l, 7, tw, 4, 2, 0x3b7cf5ff);
	cairo_restore (cr);
	const double x = l + _value * (tw - 19);
	fill_rounded (cr, x - .5, 2.5, 20, 15, 7.5, 0x00000030);
	fill_rounded (cr, x, 3, 19, 14, 7, 0x00000060);
	fill_rounded (cr, x, 2, 19, 14, 7, 0xf1f1f1ff);
}

void
Slider::move_to (double v)
{
	set_value (v);
	Moved (_value); /* EMIT SIGNAL */
}

bool
Slider::press (double x, double, GdkEventButton* ev)
{
	if (ev->button != 1) {
		return false;
	}
	if (ev->type == GDK_2BUTTON_PRESS || (ev->type == GDK_BUTTON_PRESS && (ev->state & (GDK_MOD1_MASK | GDK_CONTROL_MASK)))) {
		Grabbed ();
		move_to (_default);
		Released ();
		return false;
	}
	if (ev->type != GDK_BUTTON_PRESS) {
		return false;
	}
	const double k = knob_width (), w = track_width ();
	x -= left ();
	Grabbed ();
	if (fabs (x - (k * .5 + _value * (w - k))) > k * .5) {
		move_to ((x - k * .5) / (w - k)); /* the knob jumps to the pointer */
	}
	_drag       = true;
	_grab_x     = x;
	_grab_value = _value;
	redraw ();
	return true;
}

void
Slider::drag (double x, double, GdkEventMotion* ev)
{
	if (_drag) {
		const double fine = (ev->state & GDK_SHIFT_MASK) ? .2 : 1;
		move_to (_grab_value + fine * (x - left () - _grab_x) / (track_width () - knob_width ()));
	}
}

void
Slider::release (double, double, GdkEventButton*)
{
	if (_drag) {
		_drag = false;
		redraw ();
		Released ();
	}
}

void
Slider::hover (double x, double)
{
	if (_hover != (x >= 0)) {
		_hover = x >= 0;
		redraw ();
	}
}

bool
Slider::scroll (double, double, GdkEventScroll* ev)
{
	const bool up = ev->direction == GDK_SCROLL_UP || ev->direction == GDK_SCROLL_RIGHT;
	Grabbed ();
	move_to (_value + (up ? .02 : -.02) * ((ev->state & GDK_SHIFT_MASK) ? .2 : 1));
	Released ();
	return true;
}

/* ------------------------------------------------------------------ */

Bar::Bar (double height, double pad_left, double pad_right, double gap)
	: Area (-1, height)
	, _pad_l (pad_left)
	, _pad_r (pad_right)
	, _gap (gap)
	, _top (0)
	, _bottom (0)
	, _over (0)
	, _grab (0)
{
}

Bar::~Bar ()
{
	for (auto p : _pieces) {
		delete p;
	}
}

void
Bar::push (Piece* p)
{
	p->_bar = this;
	_pieces.push_back (p);
	relayout ();
}

void
Bar::add_space ()
{
	_pieces.push_back (0);
	relayout ();
}

double
Bar::natural_width () const
{
	double w = _pad_l + _pad_r;
	bool   first = true;
	for (auto p : _pieces) {
		if (p && p->_shown) {
			w += p->width () + (first ? 0 : _gap);
			first = false;
		}
	}
	return w;
}

void
Bar::relayout ()
{
	const double W = design_width ();
	double       used = _pad_l + _pad_r;
	int          spaces = 0, n = 0;
	/* a flexible space takes part in the gaps, like any other child */
	for (auto p : _pieces) {
		if (!p) {
			++spaces;
			++n;
		} else if (p->_shown && W >= p->_min) {
			p->_w = p->width ();
			used += p->_w;
			++n;
		} else {
			p->_w = 0;
		}
	}
	used += std::max (0, n - 1) * _gap;
	const double each = spaces ? std::max (0., (W - used) / spaces) : 0;
	double       x    = _pad_l;
	for (auto p : _pieces) {
		if (!p) {
			x += each + _gap;
		} else if (p->_w > 0) {
			p->_x = x;
			x += p->_w + _gap;
		}
	}
	queue_draw ();
}

void
Bar::on_size_allocate (Gtk::Allocation& a)
{
	Area::on_size_allocate (a);
	relayout ();
}

double
Bar::top_of (Piece* p) const
{
	return floor ((design_height () - p->height ()) * .5) + p->_dy;
}

void
Bar::paint (cairo_t* cr, double w, double h)
{
	if (_top) {
		fill_rect (cr, 0, 0, w, 1, _top);
	}
	if (_bottom) {
		fill_rect (cr, 0, h - 1, w, 1, _bottom);
	}
	for (auto p : _pieces) {
		if (p && p->_shown && p->_w > 0) {
			cairo_save (cr);
			cairo_translate (cr, p->_x, top_of (p));
			p->paint (cr, p->_w, p->height ());
			cairo_restore (cr);
		}
	}
}

Piece*
Bar::at (double x)
{
	for (auto p : _pieces) {
		if (p && p->_shown && p->_w > 0 && x >= p->_x && x < p->_x + p->_w) {
			return p;
		}
	}
	return 0;
}

bool
Bar::on_button_press_event (GdkEventButton* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	Piece*       p = at (x);
	if (!p) {
		return false;
	}
	if (p->press (x - p->_x, y - top_of (p), ev)) {
		_grab = p;
	}
	return true;
}

bool
Bar::on_button_release_event (GdkEventButton* ev)
{
	Piece* p = _grab;
	_grab    = 0;
	if (!p) {
		return false;
	}
	p->release (ev->x / scale () - p->_x, ev->y / scale () - top_of (p), ev);
	return true;
}

bool
Bar::on_motion_notify_event (GdkEventMotion* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	if (_grab) {
		_grab->drag (x - _grab->_x, y - top_of (_grab), ev);
		return true;
	}
	Piece* p = at (x);
	if (p != _over && _over) {
		_over->hover (-1, -1);
	}
	_over = p;
	if (p) {
		p->hover (x - p->_x, y - top_of (p));
	}
	set_tip (p ? p->tip () : "");
	return false;
}

bool
Bar::on_leave_notify_event (GdkEventCrossing*)
{
	if (_over && !_grab) {
		_over->hover (-1, -1);
		_over = 0;
	}
	return false;
}

bool
Bar::on_scroll_event (GdkEventScroll* ev)
{
	const double x = ev->x / scale ();
	Piece*       p = at (x);
	return p ? p->scroll (x - p->_x, ev->y / scale () - top_of (p), ev) : false;
}

/* ------------------------------------------------------------------ */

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
		set_border_width (12);
		_box.set_spacing (10);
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
	asker->move (x + a.get_x (), y + a.get_y () + a.get_height ());
	asker->present ();
}

/* ---- elastic ends ---- */

static const double elastic_max = 90, elastic_tau = 62000; /* back in 0.4 s */

Elastic::Elastic (std::function<void ()> redraw)
	: _redraw (redraw)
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
	const double room = 1 - std::min (1., fabs (_v) / elastic_max);
	_v += d * (_v * d >= 0 ? .55 * room : 1);
	_from = _v;
	_t0   = g_get_monotonic_time () + 45000; /* waits for the next turn of the wheel */
	if (!_timer.connected ()) {
		_timer = Glib::signal_timeout ().connect (sigc::mem_fun (*this, &Elastic::step), 15);
	}
	_redraw ();
}

bool
Elastic::step ()
{
	const double t = (g_get_monotonic_time () - _t0) / elastic_tau;
	if (t <= 0) {
		return true;
	}
	/* a spring without oscillation */
	_v              = _from * exp (-t) * (1 + t);
	const bool more = fabs (_v) > .3;
	if (!more) {
		_v = 0;
	}
	_redraw ();
	return more;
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
