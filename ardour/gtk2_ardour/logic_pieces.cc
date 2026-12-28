/*
 * OpenLogic - the pieces of a bar: groups of buttons, labels and sliders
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

#include "logic_menus.h"
#include "logic_widgets.h"
#include "timers.h"
#include "ui_config.h"

#include "pbd/i18n.h"

namespace Logic {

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
	if (i.hidden) {
		return 0;
	}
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

bool
Group::any_visible () const
{
	return std::any_of (_items.begin (), _items.end (), [] (Item const& i) { return !i.hidden; });
}

void
Group::set_visible (int n, bool yn)
{
	if (_items[n].hidden == yn) {
		_items[n].hidden = !yn;
		resized ();
	}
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

void
Group::menu_items (Gtk::Menu& m) const
{
	for (Item const& i : _items) {
		if (i.hidden) {
			continue;
		}
		const std::function<void ()>    f   = i.clicked;
		const Glib::RefPtr<Gtk::Action> act = i.action;
		check_item (m, i.tip.substr (0, i.tip.find ('\n')), i.active, [f, act] () {
			if (f) {
				f ();
			} else if (act) {
				act->activate ();
			}
		});
		m.items ().back ().set_sensitive (i.enabled && (!act || act->get_sensitive ()));
	}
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

	const bool old = _look == Capsule && logic11 ();
	if (old) {
		/* no capsules: dark icons over the grey, darker where one is on */
		hole = bar_color ();
	} else if (_look == Capsule) {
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
		if (i.hidden) {
			continue;
		}
		const double next = l + iw;
		const bool  dim = !i.enabled || (i.action && !i.action->get_sensitive ());
		const bool  hov = _hover == (int) n && !dim;
		const bool  prs = _pressed == (int) n;
		Color       bg  = hole;
		Color       fg  = i.active ? i.fg_on : i.fg;
		double      isize = 16;

		if (old) {
			l += 3;
			iw -= 6;
			if (!i.active) {
				/* those that have a colour of their own keep it: Record */
				fg = i.fg == Color (0xff3b3bff) ? Color (0xb4141aff) : Color (0x363636ff);
			}
			if (i.active || hov) {
				bg = i.active ? (i.on ? i.on : 0x5a5a5aff) : 0x909090ff;
				fill_rounded (cr, l, 6, iw, 24, 5, bg);
			}
		} else if (_look == Capsule) {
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
			fg = old ? 0x7c7c7cff : 0x666666ff;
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
		if (p && p->_shown && p != _more) {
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
	bool         some = false;
	auto         seen = [&] (Piece* p) { return p->_shown && !p->_away && W >= p->_min && (p != _more || some); };
	for (auto p : _pieces) {
		if (p) {
			p->_away = false;
		}
	}
	/* before it has a size there is nothing to take away */
	for (int turn = 1; _more && W > 20 && turn < 10; ++turn) {
		double need = _pad_l + _pad_r - _gap;
		for (auto p : _pieces) {
			need += p ? (seen (p) ? p->width () + _gap : 0) : _gap;
		}
		if (need <= W) {
			break;
		}
		for (auto p : _pieces) {
			if (p && p->_yield == turn && p->_shown) {
				p->_away = some = true;
			}
		}
	}
	/* a flexible space takes part in the gaps, like any other child */
	for (auto p : _pieces) {
		if (!p) {
			++spaces;
			++n;
		} else if (seen (p)) {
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
	if (_middle && _middle->_w > 0) {
		centre ();
	}
	queue_draw ();
}

/** The middle piece and its neighbours up to the next spaces move together.
 * What is beyond stays at its side, and the free room there is shared again. */
void
Bar::centre ()
{
	const double W  = design_width ();
	const size_t at = std::find (_pieces.begin (), _pieces.end (), _middle) - _pieces.begin ();
	size_t       a  = at, b = at + 1;
	while (a > 0 && _pieces[a - 1]) {
		--a;
	}
	while (b < _pieces.size () && _pieces[b]) {
		++b;
	}
	auto wide = [this] (size_t from, size_t to) {
		double w = 0;
		for (size_t i = from; i < to; ++i) {
			w += _pieces[i] && _pieces[i]->_w > 0 ? _pieces[i]->_w + _gap : 0;
		}
		return w;
	};
	const double before = wide (a, at), after = wide (at + 1, b), rest = wide (b, _pieces.size ()), left = _pad_l + wide (0, a);
	double       x = (W - _middle->_w) / 2;
	x              = std::min (x, W - _pad_r - rest - after - _middle->_w);
	x              = std::max (x, left + before);

	auto place = [this] (size_t from, size_t to, double x, double space) {
		for (size_t i = from; i < to; ++i) {
			if (!_pieces[i]) {
				x += space;
			} else if (_pieces[i]->_w > 0) {
				_pieces[i]->_x = x;
				x += _pieces[i]->_w + _gap;
			}
		}
	};
	place (a, b, x - before, 0);
	const double end    = x + _middle->_w + _gap + after;
	const int    spaces = std::count (_pieces.begin () + b, _pieces.end (), (Piece*) 0);
	place (b, _pieces.size (), end, spaces ? std::max (0., (W - _pad_r + _gap - end - rest) / spaces) : 0);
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
	/* while it plays only the display changes */
	double x0, y0, x1, y1;
	cairo_clip_extents (cr, &x0, &y0, &x1, &y1);
	for (auto p : _pieces) {
		if (p && p->_shown && p->_w > 0 && p->_x - 8 < x1 && p->_x + p->_w + 8 > x0) {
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

} // namespace Logic
