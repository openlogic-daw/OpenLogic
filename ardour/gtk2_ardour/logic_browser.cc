/*
 * OpenLogic - Browser, lists, notes and project files
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include "pbd/controllable.h"

#include "ardour/audiofilesource.h"
#include "ardour/audioregion.h"
#include "ardour/audiosource.h"
#include "ardour/file_source.h"
#include "ardour/location.h"
#include "ardour/midi_model.h"
#include "ardour/monitor_control.h"
#include "ardour/record_enable_control.h"
#include "ardour/midi_region.h"
#include "ardour/playlist.h"
#include "ardour/plugin_insert.h"
#include "ardour/plugin_manager.h"
#include "ardour/region_factory.h"
#include "ardour/session.h"
#include "ardour/smf_source.h"
#include "ardour/source_factory.h"
#include "ardour/srcfilesource.h"

#include "editor.h"
#include "gui_thread.h"
#include "logic_browser.h"
#include "logic_dialogs.h"
#include "logic_editors.h"
#include "logic_menus.h"
#include "logic_samples.h"
#include "logic_track_drop.h"
#include "region_view.h"
#include "route_time_axis.h"
#include "selection.h"
#include "tempo_map_change.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

/* ---- list ---- */

RowList::RowList (double rh)
	: Area (-1, 60)
	, _rh (rh)
	, _top (0)
	, _count (0)
	, _hover (-1)
	, _end ([this] () { queue_draw (); })
{
}

void
RowList::set_count (int n)
{
	_count = n;
	queue_draw ();
}

void
RowList::clamp (double h)
{
	_top = std::max (0., std::min (_count * _rh - h, _top));
}

void
RowList::show_row (int i)
{
	const double h = design_height ();
	if (i * _rh < _top) {
		_top = i * _rh;
	} else if ((i + 1) * _rh > _top + h) {
		_top = (i + 1) * _rh - h;
	}
	queue_draw ();
}

void
RowList::paint (cairo_t* cr, double w, double h)
{
	clamp (h);
	if (!_count) {
		text (cr, _message, w / 2, 32, 13, 0x7d7d7dff, Center);
		return;
	}
	const double keep = _top;
	_top += _end.value ();
	for (int i = std::max (0, (int) (_top / _rh)); i < _count && i * _rh < _top + h; ++i) {
		cairo_save (cr);
		cairo_rectangle (cr, 0, i * _rh - _top, w, _rh);
		cairo_clip (cr);
		paint_row (cr, i, i * _rh - _top, w, i == _hover);
		cairo_restore (cr);
	}
	_top = keep;
	if (_count * _rh > h) {
		const double l = std::max (24., h * h / (_count * _rh));
		fill_rounded (cr, w - 14, 2 + (h - 4 - l) * _top / (_count * _rh - h), 10, l, 5, 0x9f9d9eff);
	}
}

bool
RowList::on_button_press_event (GdkEventButton* ev)
{
	const int    i = (int) floor ((ev->y / scale () + _top) / _rh);
	const double h = design_height ();
	editor_unfocus ();
	if (ev->button == 1 && _count * _rh > h && ev->x / scale () > design_width () - 16) {
		_bar = true;
		_top = (ev->y / scale ()) / h * _count * _rh - h / 2;
		clamp (h);
		queue_draw ();
		return true;
	}
	if (ev->button == 1 && ev->type == GDK_BUTTON_PRESS) {
		_pressed = i < _count ? i : -1;
		_px      = ev->x;
		_py      = ev->y;
	}
	if (ev->button == 3 && ev->type == GDK_BUTTON_PRESS) {
		Context (i < _count ? i : -1, ev);
	} else if (ev->button == 1 && ev->type == GDK_BUTTON_PRESS) {
		Clicked (i < _count ? i : -1);
	} else if (ev->button == 1 && ev->type == GDK_2BUTTON_PRESS) {
		Activated (i < _count ? i : -1);
	}
	return true;
}

bool
RowList::on_button_release_event (GdkEventButton* ev)
{
	if (_carried) {
		_carried = false;
		Carried ((int) ev->x_root, (int) ev->y_root, true); /* EMIT SIGNAL */
	}
	_pressed = -1;
	_bar     = false;
	return true;
}

bool
RowList::on_motion_notify_event (GdkEventMotion* ev)
{
	if (_carried) {
		Carried ((int) ev->x_root, (int) ev->y_root, false); /* EMIT SIGNAL */
		return true;
	}
	if (_bar) {
		const double h = design_height ();
		_top           = (ev->y / scale ()) / h * _count * _rh - h / 2;
		clamp (h);
		queue_draw ();
		return true;
	}
	if (_pressed >= 0 && (ev->state & GDK_BUTTON1_MASK) && hypot (ev->x - _px, ev->y - _py) > 6) {
		const int p = _pressed;
		_pressed    = -1;
		Dragged (p, ev);
		return true;
	}
	const int i = (int) floor ((ev->y / scale () + _top) / _rh);
	if (i != _hover) {
		_hover = i;
		queue_draw ();
	}
	return false;
}

bool
RowList::on_leave_notify_event (GdkEventCrossing*)
{
	_hover = -1;
	queue_draw ();
	return false;
}

bool
RowList::on_scroll_event (GdkEventScroll* ev)
{
	_end.scroll (_top, (ev->direction == GDK_SCROLL_UP ? -1 : ev->direction == GDK_SCROLL_DOWN ? 1 : 0) * 60, 0, _count * _rh - design_height ());
	clamp (design_height ());
	queue_draw ();
	return true;
}

/* ---- browser ---- */

static char const* const kind_all = N_("All");
static char const* const kind_samples = N_("Loops and One-Shots");
static char const* const kind_library = N_("Sound Library");

class Browser::Categories : public Area
{
public:
	Categories (Browser& b) : Area (200, 100), _b (b), _hover (-1) {}
	/** only the pictures, in a small window */
	void set_narrow (bool yn)
	{
		if (yn != _narrow) {
			_narrow = yn;
			set_design_size (yn ? 50 : 200, 100);
			queue_draw ();
		}
	}

private:
	struct Row {
		char const* name;
		char const* icon; /* null: a line, empty: a space */
	};
	static std::vector<Row> const& rows ()
	{
		static const std::vector<Row> v = {
			{ kind_all, "cuadros" }, { "", "" }, { kind_samples, "onda" }, { N_("Instruments"), "teclas" }, { N_("Effects"), "perilla" }, { "", 0 }, { N_("Plug-in Presets"), "ajustes" }, { "", 0 },
			{ kind_library, "archivos" },
		};
		return v;
	}
	static double height_of (Row const& r) { return !r.icon ? 19 : !*r.icon ? 10 : 26; }

	int at (double yy) const
	{
		double y = 8;
		int    i = 0;
		for (auto const& r : rows ()) {
			if (yy >= y && yy < y + height_of (r)) {
				return r.icon && *r.icon ? i : -1;
			}
			y += height_of (r);
			++i;
		}
		return -1;
	}

	void paint (cairo_t* cr, double w, double h)
	{
		double y = 8;
		int    i = 0;
		fill_rect (cr, 0, 0, w, h, 0x262626ff);
		for (auto const& r : rows ()) {
			if (!r.icon) {
				fill_rect (cr, 8, y + 9, w - 16, 1, 0x5e5e5eff);
			} else if (*r.icon) {
				const bool on = _b._cat == r.name;
				if (on || _hover == i) {
					fill_rounded (cr, 8, y, w - 16, 25, 6, on ? 0x363636ff : 0xffffff0d);
				}
				icon (cr, r.icon, 17.5, y + 5, 15, 0xecececff, 0x262626ff);
				if (!_narrow) {
					text (cr, _(r.name), 41, y + 12.5, 13, 0xecececff, Left, 600, w - 50);
				}
			}
			y += height_of (r);
			++i;
		}
	}
	bool on_button_press_event (GdkEventButton* ev)
	{
		const int i = at (ev->y / scale ());
		if (i >= 0) {
			_b.choose (rows ()[i].name);
			queue_draw ();
		}
		return true;
	}
	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		const int i = at (ev->y / scale ());
		if (i != _hover) {
			_hover = i;
			queue_draw ();
		}
		return false;
	}
	bool on_leave_notify_event (GdkEventCrossing*)
	{
		_hover = -1;
		queue_draw ();
		return false;
	}

	Browser& _b;
	int      _hover;
	bool     _narrow = false;
};

class Browser::Tags : public Area
{
public:
	Tags (Browser& b) : Area (-1, 1), _b (b), _hover (-1) {}
	void again () { set (std::vector<std::string> (_names)); }

	void set (std::vector<std::string> const& v)
	{
		_names = v;
		_hover = -1;
		const double room = std::max (180., _b._list.design_width ());
		double x = 8, y = 8;
		_boxes.clear ();
		for (auto const& n : _names) {
			const double w = text_width (n, 11.5) + 14;
			if (x > 8 && x + w > room - 8) {
				x = 8;
				y += 24;
			}
			_boxes.push_back ({ x, y, w });
			x += w + 4;
		}
		if (_b._with_tags && _names.size () > 1) {
			set_design_size (-1, y + 28);
			show ();
		} else {
			hide ();
		}
		queue_draw ();
	}

private:
	struct Box {
		double x, y, w;
	};
	int at (double x, double y) const
	{
		for (size_t i = 0; i < _boxes.size (); ++i) {
			if (x >= _boxes[i].x && x < _boxes[i].x + _boxes[i].w && y >= _boxes[i].y && y < _boxes[i].y + 20) {
				return i;
			}
		}
		return -1;
	}
	void paint (cairo_t* cr, double w, double h)
	{
		static Color const cols[] = { 0xc85a12ff, 0x8b35b8ff, 0x1f8a57ff, 0x2a68c8ff, 0xb02c6dff, 0x8a7412ff, 0x3c7f8fff, 0x6d5ad0ff };
		fill_rect (cr, 0, 0, w, h, 0x1b1b1bff);
		for (size_t i = 0; i < _boxes.size (); ++i) {
			const Color c  = cols[i % 8];
			const bool  on = _b._on.count (_names[i]);
			Color       fg = 0xff;
			for (int s = 8; s <= 24; s += 8) {
				fg |= (Color) rint (((c >> s) & 255) * .65 + 255 * .35) << s;
			}
			fill_rounded (cr, _boxes[i].x, _boxes[i].y, _boxes[i].w, 20, 4.5, on ? c : _hover == (int) i ? 0x2a2a2aff : 0x0f0f0fff);
			text (cr, _names[i], _boxes[i].x + 7, _boxes[i].y + 10, 11.5, on ? 0xffffffff : fg);
		}
	}
	bool on_button_press_event (GdkEventButton* ev)
	{
		const int i = at (ev->x / scale (), ev->y / scale ());
		if (i >= 0) {
			if (!_b._on.erase (_names[i])) {
				_b._on.insert (_names[i]);
			}
			_b.filter ();
			queue_draw ();
		}
		return true;
	}
	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		const int i = at (ev->x / scale (), ev->y / scale ());
		if (i != _hover) {
			_hover = i;
			queue_draw ();
		}
		return false;
	}
	bool on_leave_notify_event (GdkEventCrossing*)
	{
		_hover = -1;
		queue_draw ();
		return false;
	}

	Browser&                 _b;
	std::vector<std::string> _names;
	std::vector<Box>         _boxes;
	int                      _hover;
};

static void
dark_entry (Gtk::Entry& e, char const* bg)
{
	e.set_has_frame (false);
	e.modify_base (Gtk::STATE_NORMAL, Gdk::Color (bg));
	e.modify_base (Gtk::STATE_SELECTED, Gdk::Color ("#1451bd"));
	e.modify_base (Gtk::STATE_ACTIVE, Gdk::Color ("#1451bd"));
	e.modify_text (Gtk::STATE_NORMAL, Gdk::Color ("#ffffff"));
}

/** Loops | One-Shots, over their list. None is as both */
class Browser::Kinds : public Area
{
public:
	Kinds (Browser& b) : Area (-1, 40), _b (b) {}

private:
	double left (double w) const { return rint ((w - 148) / 2); }
	void paint (cairo_t* cr, double w, double h)
	{
		const double x = left (w);
		fill_rect (cr, 0, 0, w, h, 0x1b1b1bff);
		fill_rounded (cr, x, 7, 148, 25, 6, 0x2e2e2eff);
		if (_b._loops) {
			fill_rounded (cr, x, 7, 58, 25, 6, 0x0064b3ff);
		}
		if (_b._shots) {
			fill_rounded (cr, x + 58, 7, 90, 25, 6, 0x0064b3ff);
		}
		text (cr, _("Loops"), x + 29, 19.5, 13, 0xecececff, Center, 600);
		text (cr, _("One-Shots"), x + 103, 19.5, 13, 0xecececff, Center, 600);
	}
	bool on_button_press_event (GdkEventButton* ev)
	{
		const double x = ev->x / scale () - left (design_width ());
		if (ev->button == 1 && ev->type == GDK_BUTTON_PRESS && x >= 0 && x < 148) {
			bool& on = x < 58 ? _b._loops : _b._shots;
			const bool now = !on;
			_b._loops = _b._shots = false;
			on = now;
			_b.filter ();
			queue_draw ();
		}
		return true;
	}

	Browser& _b;
};

/** a lens with lines for a name, a label for the rest */
void
Browser::term_icon (cairo_t* cr, Term::What what, double x, double y, uint32_t color, uint32_t bg)
{
	if (what == Term::Name) {
		icon (cr, "lupa", x, y, 14, color, bg);
		fill_rect (cr, x + 3.6, y + 4.3, 4.6, 1, color);
		fill_rect (cr, x + 3.6, y + 6.6, 4.6, 1, color);
		return;
	}
	cairo_new_path (cr);
	cairo_move_to (cr, x + 1, y + 7.5);
	cairo_line_to (cr, x + 6.5, y + 2);
	cairo_line_to (cr, x + 12, y + 2);
	cairo_line_to (cr, x + 12, y + 7.5);
	cairo_line_to (cr, x + 6.5, y + 13);
	cairo_close_path (cr);
	set_color (cr, color);
	cairo_set_line_width (cr, 1.2);
	cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
	cairo_stroke (cr);
	cairo_arc (cr, x + 9.4, y + 4.7, .9, 0, 2 * M_PI);
	cairo_fill (cr);
}

/** What is being searched for, over the list */
class Browser::Chips : public Area
{
public:
	Chips (Browser& b) : Area (-1, 38), _b (b) {}

private:
	void paint (cairo_t* cr, double w, double h)
	{
		fill_rect (cr, 0, 0, w, h, 0x1b1b1bff);
		cairo_save (cr);
		cairo_rectangle (cr, 0, 0, w - 30, h);
		cairo_clip (cr);
		double x = 10;
		for (auto const& t : _b._terms) {
			const double l = text_width (t.text, 13, 600) + 34;
			fill_rounded (cr, x, 8, l, 22, 5, 0x3d3d3dff);
			term_icon (cr, t.what, x + 7, 12, 0xecececff, 0x3d3d3dff);
			text (cr, t.text, x + 26, 19, 13, 0xecececff, Left, 600);
			x += l + 5;
		}
		cairo_restore (cr);
		cairo_new_path (cr);
		cairo_arc (cr, w - 17, 19, 6.5, 0, 2 * M_PI);
		set_color (cr, 0x9a9a9aff);
		cairo_fill (cr);
		for (int s : { -1, 1 }) {
			cairo_move_to (cr, w - 19.3, 19 - 2.3 * s);
			cairo_line_to (cr, w - 14.7, 19 + 2.3 * s);
		}
		set_color (cr, 0x1b1b1bff);
		cairo_set_line_width (cr, 1.3);
		cairo_stroke (cr);
	}
	bool on_button_press_event (GdkEventButton* ev)
	{
		if (ev->button == 1 && ev->type == GDK_BUTTON_PRESS && ev->x / scale () > design_width () - 28) {
			_b._terms.clear ();
			_b.filter ();
		}
		return true;
	}

	Browser& _b;
};

/** The list under the search field: what the text can mean */
class Browser::Hints
{
public:
	Hints (Browser& b)
		: _b (b)
		, _face (100, 100, [this] (cairo_t* cr, double w, double h) { paint (cr, w, h); })
	{
		plain_window (_window);
		_window.add (_face);
		_face.show ();
		_face.add_events (Gdk::BUTTON_PRESS_MASK | Gdk::POINTER_MOTION_MASK);
		_face.signal_motion_notify_event ().connect ([this] (GdkEventMotion* ev) {
			const int i = at (ev->y / scale ());
			if (i >= 0 && i != _on) {
				_on = i;
				_face.queue_draw ();
			}
			return true;
		}, false);
		_face.signal_button_press_event ().connect ([this] (GdkEventButton* ev) {
			const int i = at (ev->y / scale ());
			if (ev->button == 1 && i >= 0) {
				_on = i;
				take ();
			}
			return true;
		}, false);
	}

	bool shown () const { return _shown; }

	void hide ()
	{
		if (_shown) {
			_shown = false;
			_window.hide ();
		}
	}

	void update ()
	{
		_terms = _b.suggestions ();
		_on    = 0;
		if (_terms.empty () || !_b._entry.has_focus ()) {
			hide ();
			return;
		}
		double w = 160, h = 8;
		_rows.clear ();
		for (size_t i = 0; i < _terms.size (); ++i) {
			if (!i || _terms[i].what != _terms[i - 1].what) {
				h += (i ? 10 : 0) + 24;
			}
			_rows.push_back (h);
			h += 23;
			w = std::max (w, text_width (label (_terms[i]), 13, 600) + 62);
		}
		h += 8;
		_w = std::min (w, 420.);
		int x, y;
		_b._search_box.get_window ()->get_origin (x, y);
		_face.set_size_request (px (_w), px (h));
		_window.resize (px (_w), px (h));
		_window.move (x + px (10), y + px (35));
		if (!_shown) {
			_shown = true;
			_window.set_transient_for (ARDOUR_UI::instance ()->main_window ());
			_window.show ();
		}
		_face.queue_draw ();
	}

	void step (int d)
	{
		_on = std::max (0, std::min ((int) _terms.size () - 1, _on + d));
		_face.queue_draw ();
	}

	void take ()
	{
		if (_on >= 0 && _on < (int) _terms.size ()) {
			const Term t = _terms[_on];
			hide ();
			_b.add_term (t);
		}
	}

private:
	static std::string label (Term const& t) { return t.what == Term::Name ? string_compose (_("Name contains \"%1\""), t.text) : t.text; }
	int at (double y) const
	{
		for (size_t i = 0; i < _rows.size (); ++i) {
			if (y >= _rows[i] && y < _rows[i] + 23) {
				return i;
			}
		}
		return -1;
	}
	void paint (cairo_t* cr, double w, double h)
	{
		static char const* const heads[] = { N_("Search"), N_("Properties"), N_("Sound Packs") };
		fill_rect (cr, 0, 0, w, h, 0x2a2a2aff);
		for (size_t i = 0; i < _terms.size (); ++i) {
			const double y = _rows[i];
			if (!i || _terms[i].what != _terms[i - 1].what) {
				if (i) {
					fill_rect (cr, 14, y - 29, w - 28, 1, 0x5a5a5aff);
				}
				text (cr, _(heads[_terms[i].what]), 14, y - 11, 13, 0x7c7c7cff, Left, 600);
			}
			const bool  on = (int) i == _on;
			const Color bg = on ? 0x0058d0ff : 0x2a2a2aff;
			if (on) {
				fill_rounded (cr, 7, y, w - 14, 22, 5, bg);
			}
			term_icon (cr, _terms[i].what, 17, y + 4, 0xecececff, bg);
			text (cr, label (_terms[i]), 40, y + 11, 13, 0xffffffff, Left, 600, w - 54);
		}
	}

	Browser&            _b;
	Gtk::Window         _window { Gtk::WINDOW_POPUP };
	Painter             _face;
	std::vector<Term>   _terms;
	std::vector<double> _rows;
	double              _w     = 160;
	int                 _on    = 0;
	bool                _shown = false;
};

/** What each thing is, in a square of 17 */
static void
kind_icon (cairo_t* cr, int kind, double x, double y)
{
	const bool sound = kind == 3 || kind == 4;
	fill_rounded (cr, x, y, 17, 17, 4, sound ? 0x0064b3ff : 0x363537ff);
	cairo_new_path (cr);
	switch (kind) {
		case 0:
			fill_rounded (cr, x + 3, y + 4, 11, 9, 1.5, 0x18c541ff);
			for (double k : { 5.2, 8., 10.8 }) {
				fill_rect (cr, x + k, y + 4, 1.2, 5, 0x0c6b22ff);
			}
			break;
		case 1:
			cairo_arc (cr, x + 8.5, y + 8.5, 5.5, 0, 2 * M_PI);
			set_color (cr, 0x0a84ffff);
			cairo_fill (cr);
			fill_rect (cr, x + 7.8, y + 3, 1.4, 4.5, 0x0a4a90ff);
			break;
		case 2:
			icon (cr, "ajustes", x + 2.5, y + 2.5, 12, 0xd0d0d0ff, 0x363537ff);
			break;
		case 3:
			cairo_set_line_width (cr, 1.4);
			set_color (cr, 0x9fd0f8ff);
			cairo_arc (cr, x + 8.5, y + 7.7, 4.1, .72 * M_PI, 2.28 * M_PI);
			cairo_stroke (cr);
			fill_rect (cr, x + 3.4, y + 12, 3.6, 1.4, 0x9fd0f8ff);
			fill_rect (cr, x + 10, y + 12, 3.6, 1.4, 0x9fd0f8ff);
			break;
		default:
			/* it begins loud and fades */
			cairo_move_to (cr, x + 3, y + 3);
			cairo_curve_to (cr, x + 6, y + 7, x + 10, y + 8, x + 14.5, y + 8.5);
			cairo_curve_to (cr, x + 10, y + 9, x + 6, y + 10, x + 3, y + 14);
			cairo_close_path (cr);
			set_color (cr, 0x8fc4f0ff);
			cairo_fill (cr);
			break;
	}
}

Browser::Browser (Editor& e)
	: _editor (e)
	, _head (-1, 38, [] (cairo_t* cr, double w, double h) {
		fill_rect (cr, 0, 0, w, h, 0x262626ff);
		fill_rect (cr, 0, h - 1, w, 1, 0x151515ff);
		text (cr, _("Browser"), w / 2, h / 2, 13, 0xffffffff, Center, 600);
	})
	, _glass (27, 26, [] (cairo_t* cr, double, double) {
		fill_rounded (cr, 0, 0, 40, 26, 6, 0x1e1e1eff);
		icon (cr, "lupa", 8, 6, 14, 0x999999ff, 0x1e1e1eff);
	})
	, _cats (0)
	, _tags (0)
	, _kinds (0)
	, _edge (0)
	, _chips (0)
	, _list (24)
	, _filter (40, 26, [this] (cairo_t* cr, double, double) {
		fill_rounded (cr, 6, 0, 34, 26, 6, _with_tags ? 0x0064b3ff : 0x363636ff);
		icon (cr, "filtro", 15.5, 5.5, 15, 0xffffffff, _with_tags ? 0x0064b3ff : 0x363636ff);
	})
	, _foot (-1, 40, [this] (cairo_t* cr, double w, double h) {
		fill_rect (cr, 0, 0, w, h, 0x262626ff);
		const double x = text (cr, _("Sort by:"), 11, 13, 11, 0x9a9a9aff, Left, 400);
		text (cr, _by_kind ? _("Relevance") : _("Name"), 11 + x + 4, 13, 11, 0xecececff, Left, 600);
		text (cr, _shown.size () == 1 ? std::string (_("1 item")) : string_compose (_("%1 items"), _shown.size ()), 11, 27, 11, 0x7a7a7aff, Left, 400);
		fill_rounded (cr, w - 80, 7, 34, 26, 6, _listen ? 0x0064b3ff : 0x363636ff);
		icon (cr, "altavoz", w - 70.5, 12.5, 15, 0xffffffff, _listen ? 0x0064b3ff : 0x363636ff);
		fill_rounded (cr, w - 42, 7, 34, 26, 6, 0x363636ff);
		text (cr, "\u2022\u2022\u2022", w - 25, 20, 9, 0xffffffff, Center, 600);
	})
	, _plus (-1, 40, [this] (cairo_t* cr, double w, double h) {
		fill_rect (cr, 0, 0, w, h, 0x262626ff);
		fill_rounded (cr, 8, 7, 34, 26, 6, 0x363636ff);
		icon (cr, "mas", 18, 13, 14, 0xffffffff, 0x363636ff);
	})
	, _cat (kind_all)
	, _selected (-1)
	, _loaded (false)
{
	_cats  = new Categories (*this);
	_tags  = new Tags (*this);
	_kinds = new Kinds (*this);
	_edge  = new PanelEdge ([this] () { return get_width () / scale (); }, [this] (double w) {
		/* beyond the narrowest one, it goes */
		if (w < 320 - hide_beyond) {
			hide ();
			return true;
		}
		set_width (w);
		return false;
	}, [this] () { UIConfiguration::instance ().set_logic_browser_width ((int) rint (_width)); });
	_chips = new Chips (*this);
	_hints.reset (new Hints (*this));
	_width = std::max (320, UIConfiguration::instance ().get_logic_browser_width ());
	_narrow = _width < 505;

	dark_entry (_entry, "#1e1e1e");
	/* nothing is searched for until one of the suggestions is taken */
	_entry.signal_changed ().connect ([this] () { _hints->update (); });
	_entry.signal_focus_in_event ().connect ([this] (GdkEventFocus*) { _search_box.queue_draw (); _hints->update (); return false; });
	_entry.signal_focus_out_event ().connect ([this] (GdkEventFocus*) {
		_hints->hide ();
		_search_box.queue_draw ();
		return false;
	});
	_entry.signal_key_press_event ().connect ([this] (GdkEventKey* ev) {
		if (!_hints->shown ()) {
			return false;
		}
		switch (ev->keyval) {
			case GDK_Down:     _hints->step (1); return true;
			case GDK_Up:       _hints->step (-1); return true;
			case GDK_Return:
			case GDK_KP_Enter: _hints->take (); return true;
			case GDK_Escape:   _hints->hide (); return true;
			default:           return false;
		}
	}, false);
	_entry.signal_expose_event ().connect ([this] (GdkEventExpose* ev) {
		if (_entry.get_text_length () == 0) {
			cairo_t* cr = gdk_cairo_create (ev->window);
			cairo_scale (cr, scale (), scale ());
			text (cr, _("Search"), 3, gdk_window_get_height (ev->window) / scale () / 2, 13, 0x8c8c8cff, Left, 600);
			cairo_destroy (cr);
		}
		return false;
	});
	_search_box.signal_expose_event ().connect ([this] (GdkEventExpose* ev) {
		if (_entry.has_focus ()) {
			const Gtk::Allocation g = _glass.get_allocation (), f = _filter.get_allocation ();
			cairo_t*              cr = gdk_cairo_create (ev->window);
			rounded (cr, g.get_x () - px (1.5), g.get_y () - px (1.5), f.get_x () - g.get_x () + px (3), g.get_height () + px (3), px (7));
			set_color (cr, 0x1f6a94ff);
			cairo_set_line_width (cr, px (3));
			cairo_stroke (cr);
			cairo_destroy (cr);
		}
		return false;
	});
	_search.pack_start (_glass, false, false);
	_search.pack_start (_entry, true, true);
	_search.pack_start (*Gtk::manage (new Painter (13, 26, [] (cairo_t* cr, double w, double) { fill_rounded (cr, w - 40, 0, 40, 26, 6, 0x1e1e1eff); })), false, false);
	_search.pack_start (_filter, false, false);
	_filter.set_background (0x262626ff);
	_filter.signal_button_press_event ().connect ([this] (GdkEventButton* ev) {
		if (ev->button == 1 && ev->type == GDK_BUTTON_PRESS) {
			_with_tags = !_with_tags;
			if (!_with_tags && !_on.empty ()) {
				_on.clear ();
				filter ();
			}
			_tags->again ();
			_filter.queue_draw ();
		}
		return true;
	}, false);
	_glass.set_background (0x262626ff);
	Gtk::Alignment* a = Gtk::manage (new Gtk::Alignment (0, 0, 1, 1));
	a->set_padding (px (7), px (7), px (8), px (5));
	a->add (_search);
	_search_box.modify_bg (Gtk::STATE_NORMAL, Gdk::Color ("#262626"));
	_search_box.add (*a);

	_foot.signal_button_press_event ().connect ([this] (GdkEventButton* ev) {
		const double x = _foot.design_width () - ev->x / scale ();
		if (ev->button == 1 && ev->type == GDK_BUTTON_PRESS) {
			if (x > 8 && x < 42) {
				more_menu ();
			} else if (x > 46 && x < 80) {
				_listen = !_listen;
				if (!_listen && _editor.session () && _editor.session ()->is_auditioning ()) {
					_editor.session ()->cancel_audition ();
				}
				_foot.queue_draw ();
			}
		}
		return true;
	}, false);
	_plus.signal_button_press_event ().connect ([this] (GdkEventButton* ev) {
		if (ev->button == 1 && ev->type == GDK_BUTTON_PRESS) {
			folder_menu ();
		}
		return true;
	}, false);

	_list.set_background (0x131313ff);
	_list.paint_row = [this] (cairo_t* cr, int i, double y, double w, bool hover) {
		Entry const& x = _shown[i];
		fill_rect (cr, 0, y, w, 24, i == _selected ? 0x003a62ff : hover ? 0x2a2a2aff : i % 2 ? 0x131313ff : 0x181818ff);
		kind_icon (cr, x.kind, 11, y + 3.5);
		text (cr, x.name, 38, y + 12, 13, 0xecececff, Left, 600, w - 56);
	};
	_list.Clicked.connect ([this] (int i) {
		_selected = i;
		_list.queue_draw ();
		if (i >= 0 && _shown[i].kind >= 3 && _listen) {
			audition_file (_editor, _shown[i].path);
		} else if (_editor.session () && _editor.session ()->is_auditioning ()) {
			_editor.session ()->cancel_audition ();
		}
	});
	_list.Activated.connect (sigc::mem_fun (*this, &Browser::put));
	_list.Dragged.connect ([this] (int i, GdkEventMotion* ev) {
		if (_shown[i].kind < 3) {
			/* an instrument, or one of its sounds */
			if (_shown[i].info && _shown[i].info->is_instrument () && _editor._logic_drop && _editor.session ()) {
				_instrument = i;
				_list.carry ();
				_editor._logic_drop->carry ((int) ev->x_root, (int) ev->y_root, _shown[i].name, [kind = _shown[i].kind] (cairo_t* cr, double x, double y) { kind_icon (cr, kind, x, y); });
			}
			return;
		}
		_dragged = _shown[i].path;
		std::vector<Gtk::TargetEntry> t (1, Gtk::TargetEntry ("text/uri-list"));
		_list.drag_begin (Gtk::TargetList::create (t), Gdk::ACTION_COPY, 1, (GdkEvent*) ev);
	});
	_list.Carried.connect ([this] (int x, int y, bool done) {
		const int i = _instrument;
		if (!_editor._logic_drop || i < 0 || i >= (int) _shown.size ()) {
			return;
		}
		if (!done) {
			_editor._logic_drop->carry_to (x, y);
			return;
		}
		_instrument = -1;
		if (_editor._logic_drop->let_go (x, y)) {
			/* not from inside of the release: some instruments take seconds */
			const Entry e = _shown[i];
			Glib::signal_idle ().connect_once ([this, e] () { put_in_new_track (e); });
		}
	});
	_list.signal_drag_data_get ().connect ([this] (Glib::RefPtr<Gdk::DragContext> const&, Gtk::SelectionData& d, guint, guint) {
		if (!_dragged.empty ()) {
			d.set_uris (std::vector<std::string> (1, Glib::filename_to_uri (_dragged)));
		}
	});
	_list.signal_drag_end ().connect ([this] (Glib::RefPtr<Gdk::DragContext> const&) { _dragged.clear (); });

	Gtk::VBox* left = Gtk::manage (new Gtk::VBox);
	left->pack_start (*Gtk::manage (_cats), true, true);
	left->pack_start (_plus, false, false);
	_right.pack_start (*Gtk::manage (_chips), false, false);
	_right.pack_start (*Gtk::manage (_kinds), false, false);
	_right.pack_start (*Gtk::manage (_tags), false, false);
	_right.pack_start (_list, true, true);
	_right.pack_start (_foot, false, false);
	_columns.pack_start (*left, false, false);
	_columns.pack_start (_right, true, true);
	_box.pack_start (_head, false, false);
	_box.pack_start (_search_box, false, false);
	_box.pack_start (_columns, true, true);
	pack_start (_box, true, true);
	pack_start (*Gtk::manage (_edge), false, false);
	_box.show_all ();
	_edge->show ();
	_chips->set_no_show_all ();
	_chips->hide ();
	_kinds->set_no_show_all ();
	_kinds->hide ();
	_tags->set_no_show_all ();
	_tags->hide ();
	fit_window ();

	ARDOUR_UI::instance ()->main_window ().signal_size_allocate ().connect (sigc::mem_fun (*this, &Browser::window_size));

	signal_map ().connect ([this] () {
		if (!_loaded) {
			_loaded = true;
			load ();
		}
	});
}

Browser::~Browser ()
{
}

void
Browser::window_size (Gtk::Allocation& a)
{
	if (a.get_width () != _window) {
		_window = a.get_width ();
		/* nothing can change its size while the window is given its own */
		Glib::signal_idle ().connect_once (sigc::mem_fun (*this, &Browser::fit_window));
	}
}

/** the texts of the categories go when there is no room, and the pictures stay */
void
Browser::fit_window ()
{
	/* the tracks need some of the window */
	const double room = _window > 0 ? std::max (320., _window / scale () - 700) : 900, w = std::min (_width, room);
	_narrow           = w < 505;
	_cats->set_narrow (_narrow);
	const int now = px (w);
	int       old, any;
	get_size_request (old, any);
	if (now != old) {
		set_size_request (now, -1);
		_tags->again ();
	}
}

void
Browser::set_width (double w)
{
	_width = std::max (320., std::min (900., w));
	fit_window ();
}

void
Browser::folder_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	item (*m, _("Add Folder to Browser\u2026"), [this] () {
		if (ask_sample_folder ()) {
			choose (kind_samples);
		}
	});
	const std::vector<std::string> all = sample_folders ();
	if (!all.empty ()) {
		Gtk::Menu* s = submenu (*m, _("Remove Folder from Browser"));
		for (auto const& f : all) {
			item (*s, f, [this, f] () {
				remove_sample_folder (f);
				samples (true);
				load ();
			});
		}
	}
	popup_below (*m, _plus, 8);
}

void
Browser::more_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	item (*m, _("Sort by"), [] () {}, false);
	for (bool yn : { true, false }) {
		check_item (*m, yn ? _("Relevance") : _("Name"), _by_kind == yn, [this, yn] () {
			if (_by_kind != yn) {
				_by_kind = yn;
				load ();
			}
		});
	}
	separator (*m);
	item (*m, _("Refresh"), [this] () {
		samples (true);
		load ();
	});
	popup_below (*m, _foot, _foot.design_width () - 42);
}

void
Browser::choose (std::string const& c)
{
	if (c == kind_library) {
		sound_library (_editor, [this] () { load (); });
		return;
	}
	_cat = c;
	_on.clear ();
	_loops = _shots = false;
	_cats->queue_draw ();
	load ();
}

void
Browser::load ()
{
	_all.clear ();
	const bool all = _cat == kind_all, snd = _cat == kind_samples, ins = _cat == "Instruments", fx = _cat == "Effects", pre = _cat == "Plug-in Presets";
	snd ? _kinds->show () : _kinds->hide ();
	if (all || snd) {
		std::map<std::string, std::string> from;
		_pack_names.clear ();
		for (auto const& p : packs ()) {
			_pack_names.push_back (p.name);
			for (auto const& f : p.files) {
				from[f] = p.name;
			}
		}
		for (auto const& s : samples ()) {
			_all.push_back ({ s.name, Glib::path_get_basename (s.folder), s.loop ? 3 : 4, PluginInfoPtr (), Plugin::PresetRecord (), s.path, from[s.path] });
		}
	} else {
		_pack_names.clear ();
	}
	if (!snd) {
		PluginManager& m = PluginManager::instance ();
		PluginInfoList l;
		for (PluginInfoList const* p : { &m.windows_vst_plugin_info (), &m.lxvst_plugin_info (), &m.vst3_plugin_info (), &m.lv2_plugin_info (), &m.lua_plugin_info (), &m.ladspa_plugin_info () }) {
			l.insert (l.end (), p->begin (), p->end ());
		}
		for (auto const& i : l) {
			const PluginManager::PluginStatusType st = m.get_status (i);
			if (st == PluginManager::Hidden || st == PluginManager::Concealed || i->is_internal ()) {
				continue;
			}
			const int   k = i->is_instrument () ? 0 : 1;
			std::string t = i->type == ARDOUR::Windows_VST || i->type == ARDOUR::LXVST ? "VST" : i->type == ARDOUR::VST3 ? "VST3" : k == 0 ? _("Synthesizer") : i->category.empty () || i->category == "Unknown" ? std::string (_("Other")) : i->category;
			if (all || (ins && k == 0) || (fx && k == 1)) {
				_all.push_back ({ i->name, t, k, i, Plugin::PresetRecord (), "", "" });
			}
			/* VSTs would have to be loaded to know theirs */
			if ((all || pre) && t != "VST" && t != "VST3") {
				for (auto const& p : i->get_presets (true)) {
					if (p.valid || !p.uri.empty ()) {
						_all.push_back ({ p.label, i->name, 2, i, p, "", "" });
					}
				}
			}
		}
	}
	const bool kinds = _by_kind;
	std::stable_sort (_all.begin (), _all.end (), [kinds] (Entry const& a, Entry const& b) {
		const int ka = std::min (a.kind, 3), kb = std::min (b.kind, 3);
		return kinds && ka != kb ? ka < kb : g_ascii_strcasecmp (a.name.c_str (), b.name.c_str ()) < 0;
	});

	std::vector<std::string> tags;
	for (auto const& e : _all) {
		if (e.kind != 2 && (e.kind < 3 || snd) && !e.tag.empty () && std::find (tags.begin (), tags.end (), e.tag) == tags.end ()) {
			tags.push_back (e.tag);
		}
	}
	/* those of the samples are their folders, and there may be hundreds */
	if (tags.size () > 40) {
		tags.resize (40);
	}
	_tags->set (tags);
	filter ();
}

void
Browser::filter ()
{
	_terms.empty () ? _chips->hide () : _chips->show ();
	_chips->queue_draw ();
	_shown.clear ();
	for (auto const& e : _all) {
		if ((_loops && e.kind != 3) || (_shots && e.kind != 4) || (!_on.empty () && !_on.count (e.tag))) {
			continue;
		}
		/* all of them, and the text of a name as it was written */
		if (!std::all_of (_terms.begin (), _terms.end (), [&e] (Term const& t) {
			    const std::string k = Glib::ustring (t.text).casefold ();
			    switch (t.what) {
				    case Term::Name:     return Glib::ustring (e.name).casefold ().raw ().find (k) != std::string::npos;
				    case Term::Property: return e.tag == t.text;
				    default:             return e.pack == t.text;
			    }
		    })) {
			continue;
		}
		_shown.push_back (e);
	}
	_selected = -1;
	_list.set_message (!_terms.empty () ? _("No Results") : _cat == kind_samples ? _("Add a folder with the + below") : _("Empty Folder"));
	_list.set_count (_shown.size ());
	_foot.queue_draw ();
}

void
Browser::add_term (Term const& t)
{
	_terms.push_back (t);
	_entry.set_text ("");
	filter ();
}

/** what the text of the search field can be */
std::vector<Browser::Term>
Browser::suggestions () const
{
	std::vector<Term> v;
	const std::string s = _entry.get_text ();
	if (s.empty ()) {
		return v;
	}
	v.push_back ({ Term::Name, s });
	const std::string k    = Glib::ustring (s).casefold ();
	auto              with = [&] (Term::What what, std::set<std::string> const& names) {
		int n = 0;
		for (auto const& i : names) {
			if (!i.empty () && Glib::ustring (i).casefold ().raw ().find (k) != std::string::npos && n++ < 8) {
				v.push_back ({ what, i });
			}
		}
	};
	std::set<std::string> tags;
	for (auto const& e : _all) {
		if (e.kind != 2) {
			tags.insert (e.tag);
		}
	}
	with (Term::Property, tags);
	with (Term::SoundPack, std::set<std::string> (_pack_names.begin (), _pack_names.end ()));
	return v;
}

void
audition_file (Editor& editor, std::string const& path)
{
	Session* s = editor.session ();
	if (!s || !AudioFileSource::safe_audio_file_extension (path)) {
		return;
	}
	SoundFileInfo info;
	std::string   err;
	if (!AudioFileSource::get_soundfile_info (path, info, err)) {
		notice (_("This file could not be read"));
		return;
	}
	SourceList src;
	const bool old = AudioSource::get_build_peakfiles ();
	AudioSource::set_build_peakfiles (false);
	try {
		for (int n = 0; n < info.channels; ++n) {
			std::shared_ptr<AudioFileSource> a = std::dynamic_pointer_cast<AudioFileSource> (SourceFactory::createExternal (DataType::AUDIO, *s, path, n, Source::Flag (AudioFileSource::NoPeakFile), false));
			if (a->sample_rate () != s->nominal_sample_rate ()) {
				src.push_back (std::shared_ptr<Source> (new SrcFileSource (*s, a, SrcGood)));
			} else {
				src.push_back (a);
			}
		}
	} catch (failed_constructor&) {
		src.clear ();
	}
	AudioSource::set_build_peakfiles (old);
	if (src.empty ()) {
		return;
	}
	PropertyList p;
	p.add (Properties::start, timepos_t (0));
	p.add (Properties::length, src[0]->length ());
	p.add (Properties::name, Glib::path_get_basename (path));
	p.add (Properties::layer, 0);
	std::shared_ptr<AudioRegion> r = std::dynamic_pointer_cast<AudioRegion> (RegionFactory::create (src, p, false));
	if (r) {
		r->set_scale_amplitude (1);
		r->set_position (timepos_t (0));
		s->audition_region (r);
	}
}

/** The last track, with this instrument, its name and ready to be played */
void
Browser::put_in_new_track (Entry const& e)
{
	if (!_editor.session ()) {
		return;
	}
	/* a new one goes below the selected one, and this goes at the end */
	TimeAxisView* last = 0;
	for (auto const& t : _editor.get_track_views ()) {
		if (!t->hidden () && dynamic_cast<RouteTimeAxisView*> (t)) {
			last = t;
		}
	}
	if (last) {
		_editor.get_selection ().set (last);
	}
	for (auto const& r : create_tracks (_editor, InstrumentTracks, 1, &e.info, e.name.c_str ())) {
		if (e.kind == 2) {
			if (std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (r->the_instrument ())) {
				pi->load_preset (e.preset);
			}
		}
		if (std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (r)) {
			t->rec_enable_control ()->set_value (1, Controllable::NoGroup);
			t->monitoring_control ()->set_value (MonitorInput, Controllable::NoGroup);
		}
		if (TimeAxisView* v = static_cast<PublicEditor&> (_editor).time_axis_view_from_stripable (r)) {
			_editor.get_selection ().set (v);
			_editor.ensure_time_axis_view_is_visible (*v, false);
		}
	}
}

/** the plug-in goes to the selected track, a file to the playhead */
void
Browser::put (int i)
{
	Session* s = _editor.session ();
	if (i < 0 || !s) {
		return;
	}
	const Entry e = _shown[i];
	if (s->is_auditioning ()) {
		s->cancel_audition ();
	}
	RouteTimeAxisView* t = selected_track (_editor);
	if (e.kind >= 3) {
		timepos_t                at (s->transport_sample ());
		std::vector<std::string> paths (1, e.path);
		std::shared_ptr<Track>   to = t ? t->track () : std::shared_ptr<Track> ();
		const bool               midi = SMFSource::safe_midi_file_extension (e.path);
		if (to && (to->data_type () == DataType::MIDI) != midi) {
			to.reset ();
		}
		_editor.do_import (paths, Editing::ImportDistinctFiles, to ? Editing::ImportToTrack : Editing::ImportAsTrack, SrcBest, SMFFileAndTrackName, SMFTempoIgnore, at, PluginInfoPtr (), to);
		return;
	}
	std::shared_ptr<Route> r = t ? t->route () : s->master_out ();
	if (!r) {
		return;
	}
	const bool inst = e.info->is_instrument ();
	if (inst && !(r->presentation_info ().flags () & PresentationInfo::MidiTrack)) {
		notice (_("Choose a software instrument track"));
		return;
	}
	if (e.kind == 2) {
		/* the plug-in may be there already */
		for (uint32_t n = 0; ; ++n) {
			std::shared_ptr<Processor> p = r->nth_plugin (n);
			if (!p) {
				break;
			}
			std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (p);
			if (pi && pi->plugin ()->get_info ()->unique_id == e.info->unique_id) {
				pi->load_preset (e.preset);
				notice (string_compose ("%1 \u2192 %2", e.name, r->name ()));
				return;
			}
		}
	}
	PluginPtr p = e.info->load (*s);
	if (!p) {
		notice (_("The plug-in could not be loaded"));
		return;
	}
	std::shared_ptr<Processor> now = r->the_instrument (), neu (new PluginInsert (*s, *r, p));
	int                        err = 0;
	if (inst && now) {
		err = r->replace_processor (now, neu);
	} else {
		err = r->add_processor (neu, PreFader);
	}
	if (err) {
		notice (_("The plug-in does not fit in this channel strip"));
		return;
	}
	if (e.kind == 2) {
		std::dynamic_pointer_cast<PluginInsert> (neu)->load_preset (e.preset);
	}
	notice (string_compose ("%1 \u2192 %2", e.name, r->name ()));
}

} // namespace Logic
