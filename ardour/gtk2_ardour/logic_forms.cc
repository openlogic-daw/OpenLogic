/*
 * OpenLogic - forms, and how the rest of the windows look
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <ydk/gdkkeysyms.h>
#include <ytkmm/alignment.h>
#include <ytkmm/stock.h>

#include "pbd/compose.h"

#include "ardour_ui.h"
#include "logic_forms.h"
#include "logic_panels.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace Temporal;

namespace Logic {

static const double first_y = 58, row_step = 31;

static Gdk::Color
gdk_color (Color c)
{
	Gdk::Color g;
	g.set_rgb (((c >> 24) & 0xff) * 257, ((c >> 16) & 0xff) * 257, ((c >> 8) & 0xff) * 257);
	return g;
}

void
style_entry (Gtk::Entry& e, double size)
{
	Pango::FontDescription f ("SF Pro Text, Segoe UI");
	f.set_absolute_size (px (size) * PANGO_SCALE);
	e.modify_font (f);
	e.set_has_frame (false);
	for (Gtk::StateType s : { Gtk::STATE_NORMAL, Gtk::STATE_ACTIVE, Gtk::STATE_INSENSITIVE }) {
		e.modify_base (s, gdk_color (0x0f0f0fff));
	}
	e.modify_base (Gtk::STATE_SELECTED, gdk_color (0x2b64f9ff));
	e.modify_base (Gtk::STATE_ACTIVE, gdk_color (0x2b64f9ff));
	e.modify_text (Gtk::STATE_NORMAL, gdk_color (0xffffffff));
	e.modify_text (Gtk::STATE_SELECTED, gdk_color (0xffffffff));
	e.modify_text (Gtk::STATE_ACTIVE, gdk_color (0xffffffff));
	e.modify_text (Gtk::STATE_INSENSITIVE, gdk_color (0x666666ff));
}

/* ---- form ---- */

Form::Form (std::string const& title, std::string const& ok, double width, double field_x)
	: Sheet (title, width, 160)
	, _ok (ok)
	, _x (field_x)
	, _hover (0)
	, _busy (false)
	, _laid (false)
{
	_fixed.set_has_window (false);
	area ().add (_fixed);
	_fixed.show ();
}

Form::~Form ()
{
}

Form::Row&
Form::push (Row::Kind k, std::string const& label)
{
	_rows.push_back (std::unique_ptr<Row> (new Row));
	Row& r  = *_rows.back ();
	r.kind  = k;
	r.label = label;
	if (k == Row::Number || k == Row::Text || k == Row::Position) {
		r.entry.reset (new Gtk::Entry);
		style_entry (*r.entry);
		Row* p = &r;
		r.entry->signal_changed ().connect ([this, p] () {
			if (!_busy && p->kind == Row::Text) {
				commit (*p);
			}
		});
		r.entry->signal_focus_out_event ().connect ([this, p] (GdkEventFocus*) {
			commit (*p);
			return false;
		}, false);
		r.entry->signal_scroll_event ().connect ([this, p] (GdkEventScroll* ev) {
			if (p->kind != Row::Number || !usable (*p)) {
				return false;
			}
			commit (*p);
			*p->number = std::max (p->lo, std::min (p->hi, *p->number + (ev->direction == GDK_SCROLL_UP ? p->step : -p->step)));
			if (p->changed) {
				p->changed ();
			}
			refresh ();
			return true;
		}, false);
	}
	return r;
}

Form::Row&
Form::number (std::string const& label, double* v, double lo, double hi, double step, int digits, std::string const& unit)
{
	Row& r   = push (Row::Number, label);
	r.number = v;
	r.lo     = lo;
	r.hi     = hi;
	r.step   = step;
	r.digits = digits;
	r.unit   = unit;
	r.entry->set_alignment (.5);
	return r;
}

Form::Row&
Form::choice (std::string const& label, std::vector<std::string> const& names, int* v)
{
	Row& r   = push (Row::Choice, label);
	r.names  = names;
	r.choice = v;
	return r;
}

Form::Row&
Form::check (std::string const& label, bool* v)
{
	Row& r = push (Row::Check, label);
	r.on   = v;
	return r;
}

Form::Row&
Form::entry (std::string const& label, std::string* v)
{
	Row& r = push (Row::Text, label);
	r.text = v;
	return r;
}

Form::Row&
Form::folder (std::string const& label, std::string* v)
{
	Row& r = push (Row::Folder, label);
	r.text = v;
	return r;
}

Form::Row&
Form::position (std::string const& label, timepos_t* v)
{
	Row& r = push (Row::Position, label);
	r.pos  = v;
	return r;
}

void
Form::note (std::string const& s)
{
	push (Row::Note, s);
}

double
Form::field_w (Row const& r) const
{
	switch (r.kind) {
		case Row::Number:
			return 130;
		case Row::Position:
			return 150;
		default:
			return sheet_width () - _x - 22;
	}
}

std::string
Form::shown (Row const& r) const
{
	char buf[64];
	switch (r.kind) {
		case Row::Number:
			snprintf (buf, sizeof (buf), "%.*f", r.digits, *r.number + 0.);
			return r.unit.empty () ? std::string (buf) : std::string (buf) + " " + r.unit;
		case Row::Position:
			return position_text (*r.pos, false);
		case Row::Text:
			return *r.text;
		default:
			return "";
	}
}

void
Form::set_ok (std::string const& s)
{
	_ok = s;
}

void
Form::lay_out ()
{
	if (!_laid) {
		_laid    = true;
		double y = first_y;
		for (auto const& r : _rows) {
			r->y = y;
			y += r->kind == Row::Note ? 24 : r->kind == Row::Check ? 27 : row_step;
			if (r->entry) {
				const double pad = r->kind == Row::Number ? 24 : 8;
				r->entry->set_size_request (px (field_w (*r) - 2 * pad), px (18));
				_fixed.put (*r->entry, px (_x + pad), px (r->y + 3));
				r->entry->show ();
			}
		}
		resize_sheet (sheet_width (), y + 14 + 26 + 18);
	}
	const double w = sheet_width (), h = sheet_height (), pw = std::max (70., text_width (_ok, 13) + 34), cw = text_width (_("Cancel"), 13) + 34;
	_buttons.clear ();
	_buttons.push_back ({ _("Cancel"), w - 22 - pw - 9 - cw, h - 44, cw, false, [this] () { response (Gtk::RESPONSE_CANCEL); } });
	_buttons.push_back ({ _ok, w - 22 - pw, h - 44, pw, true, [this] () { accept (); } });
}

int
Form::run ()
{
	lay_out ();
	refresh ();
	for (auto const& r : _rows) {
		if (r->entry && usable (*r)) {
			r->entry->grab_focus ();
			r->entry->select_region (0, -1);
			break;
		}
	}
	return Sheet::run ();
}

void
Form::accept ()
{
	for (auto const& r : _rows) {
		commit (*r);
	}
	update ();
	if (_why.empty ()) {
		response (Gtk::RESPONSE_ACCEPT);
	} else {
		gdk_beep ();
	}
}

void
Form::update ()
{
	_why = problem ? problem () : std::string ();
	for (auto const& r : _rows) {
		if (r->entry) {
			r->entry->set_sensitive (usable (*r));
		}
	}
	redraw ();
}

void
Form::refresh ()
{
	_busy = true;
	for (auto const& r : _rows) {
		if (r->entry && r->entry->get_text () != shown (*r)) {
			r->entry->set_text (shown (*r));
		}
	}
	_busy = false;
	update ();
}

void
Form::commit (Row& r)
{
	if (!r.entry || _busy) {
		return;
	}
	const std::string s = r.entry->get_text ();
	if (s == shown (r)) {
		return;
	}
	if (r.kind == Row::Text) {
		*r.text = s;
	} else if (r.kind == Row::Number) {
		std::string t (s);
		std::replace (t.begin (), t.end (), ',', '.');
		char*        end = 0;
		const double v   = g_ascii_strtod (t.c_str (), &end);
		if (end != t.c_str ()) {
			*r.number = std::max (r.lo, std::min (r.hi, v));
		}
	} else {
		int bar = 1, beat = 1, div = 1, tick = 1;
		if (sscanf (s.c_str (), "%d%*[^0-9]%d%*[^0-9]%d%*[^0-9]%d", &bar, &beat, &div, &tick) >= 1 && bar >= 1) {
			const TempoMap::SharedPtr map (TempoMap::use ());
			beat   = std::max (1, std::min (beat, map->meter_at (BBT_Argument (bar, 1, 0)).divisions_per_bar ()));
			*r.pos = timepos_t (map->quarters_at (BBT_Argument (bar, beat, std::max (0, std::min (1919, (div - 1) * 480 + (tick - 1) * 2)))));
		}
	}
	if (r.changed) {
		r.changed ();
	}
	if (r.kind == Row::Text) {
		update ();
	} else {
		refresh ();
	}
}

std::vector<Sheet::Field>
Form::fields ()
{
	std::vector<Field> v;
	for (auto const& r : _rows) {
		Field f = { r->label, "", {}, usable (*r) };
		switch (r->kind) {
			case Row::Note:
				continue;
			case Row::Choice:
				f.options = r->names;
				f.value   = *r->choice >= 0 && *r->choice < (int) r->names.size () ? r->names[*r->choice] : std::string ();
				break;
			case Row::Check:
				f.options = { "true", "false" };
				f.value   = *r->on ? "true" : "false";
				break;
			case Row::Folder:
				f.value = *r->text;
				break;
			default:
				f.value = r->entry->get_text ();
				break;
		}
		v.push_back (f);
	}
	return v;
}

std::string
Form::set_field (std::string const& label, std::string const& value)
{
	for (auto const& r : _rows) {
		if (r->label != label || r->kind == Row::Note) {
			continue;
		}
		if (!usable (*r)) {
			return "This field is off";
		}
		if (r->entry) {
			r->entry->set_text (value);
			commit (*r);
			return "";
		}
		if (r->kind == Row::Choice) {
			const auto i = std::find (r->names.begin (), r->names.end (), value);
			if (i == r->names.end ()) {
				return "This is not one of its options";
			}
			*r->choice = i - r->names.begin ();
		} else if (r->kind == Row::Check) {
			*r->on = value == "true" || value == "1";
		} else {
			*r->text = value;
		}
		if (r->changed) {
			r->changed ();
		}
		refresh ();
		return "";
	}
	return "There is no field with that name";
}

static void
stepper (cairo_t* cr, double x, double y, int to, Color c)
{
	cairo_move_to (cr, x - 2 * to, y - 4);
	cairo_line_to (cr, x + 2 * to, y);
	cairo_line_to (cr, x - 2 * to, y + 4);
	set_color (cr, c);
	cairo_set_line_width (cr, 1.5);
	cairo_stroke (cr);
}

void
Form::body (cairo_t* cr, double w, double h)
{
	for (auto const& p : _rows) {
		Row const&   r  = *p;
		const Color  a  = usable (r) ? 0xff : 0x55;
		const double yc = r.y + 12, fw = field_w (r);
		if (r.kind == Row::Note) {
			text (cr, r.label, 22, r.y + 8, 11.5, 0x999999ff, Left, 300, w - 44);
			continue;
		}
		if (r.kind == Row::Check) {
			check_box (cr, _x, yc - 8, *r.on);
			if (a != 0xff) {
				fill_rect (cr, _x - 1, yc - 9, 18, 18, 0x1b1b1baa);
			}
			text (cr, r.label, _x + 24, yc, 13, 0xecececff - 0xff + a, Left, 300, w - _x - 40);
			continue;
		}
		text (cr, r.label, _x - 12, yc, 13, 0xbbbbbb00 | a, Right);
		if (r.entry) {
			fill_rounded (cr, _x, r.y, fw, 24, 5, 0x0f0f0fff);
			if (r.kind == Row::Number) {
				stepper (cr, _x + 12, yc, -1, 0xbbbbbb00 | a);
				stepper (cr, _x + fw - 12, yc, 1, 0xbbbbbb00 | a);
			}
			continue;
		}
		fill_rounded (cr, _x, r.y, fw, 24, 5, (_hover == &r ? 0x40404000 : 0x33333300) | a);
		text (cr, r.kind == Row::Folder ? Glib::path_get_basename (*r.text) : r.names[*r.choice], _x + 9, yc, 13, 0xffffff00 | a, Left, 300, fw - 34);
		icon (cr, "sube_baja", _x + fw - 20, r.y + 6, 12, 0xbbbbbb00 | a);
	}
	if (!_why.empty ()) {
		text (cr, _why, 22, h - 31, 11.5, 0xff8f7aff, Left, 300, _buttons.front ().x - 34);
	}
}

Form::Row*
Form::row_at (double x, double y) const
{
	for (auto const& r : _rows) {
		const double fw = r->kind == Row::Check ? 30 + text_width (r->label, 13) : field_w (*r);
		if (r->kind != Row::Note && x >= _x && x < _x + fw && y >= r->y && y < r->y + 24 && usable (*r)) {
			return r.get ();
		}
	}
	return 0;
}

void
Form::body_press (double x, double y)
{
	Row* r = row_at (x, y);
	if (!r) {
		return;
	}
	for (auto const& o : _rows) {
		commit (*o);
	}
	auto done = [this, r] () {
		if (r->changed) {
			r->changed ();
		}
		refresh ();
	};
	switch (r->kind) {
		case Row::Number:
			if (x < _x + 24 || x > _x + field_w (*r) - 24) {
				*r->number = std::max (r->lo, std::min (r->hi, *r->number + (x < _x + 24 ? -r->step : r->step)));
				done ();
			}
			break;
		case Row::Check:
			*r->on = !*r->on;
			done ();
			break;
		case Row::Choice:
			popup (r->names, *r->choice, _x, r->y + 24, [r, done] (int n) {
				*r->choice = n;
				done ();
			});
			break;
		case Row::Folder: {
			const std::vector<std::string> f = ask_files (ChooseFolder, r->label, "", *r->text);
			if (!f.empty ()) {
				*r->text = f.front ();
				done ();
			}
			break;
		}
		default:
			break;
	}
}

void
Form::body_motion (double x, double y)
{
	Row* r = row_at (x, y);
	if (r != _hover) {
		_hover = r;
		redraw ();
	}
}

/* ---- progress ---- */

ProgressSheet::ProgressSheet (std::string const& title, std::function<double ()> part, std::function<void ()> cancel)
	: Sheet (title, 420, title_h + 18 + 30 + 18 + 26 + 18)
	, _part (part)
{
	const double cw = text_width (_("Cancel"), 13) + 34;
	_buttons.push_back ({ _("Cancel"), 420 - 22 - cw, sheet_height () - 44, cw, false, cancel });
	_timer = Timers::smooth_connect ([this] () { redraw (); });
}

ProgressSheet::~ProgressSheet ()
{
	_timer.disconnect ();
}

void
ProgressSheet::appear ()
{
	set_transient_for (ARDOUR_UI::instance ()->main_window ());
	set_position (Gtk::WIN_POS_CENTER_ON_PARENT);
	show ();
}

void
ProgressSheet::body (cairo_t* cr, double w, double)
{
	const double f = std::max (0., std::min (1., _part ()));
	fill_rounded (cr, 22, title_h + 30, w - 44, 6, 3, 0x0f0f0fff);
	fill_rounded (cr, 22, title_h + 30, std::max (6., (w - 44) * f), 6, 3, 0x2b64f9ff);
}

/* ---- names ---- */

Prompter::Prompter (bool, bool)
	: Form (_("Name"), _("OK"), 400, 120)
	, _empty (false)
{
	_name   = &entry (_("Name"), &_text);
	problem = [this] () { return _empty || _text.find_first_not_of (' ') != std::string::npos ? std::string () : std::string (" "); };
}

void
Prompter::set_title (std::string const& s)
{
	Form::set_title (s);
	rename_sheet (s);
}

void
Prompter::set_prompt (std::string const& s)
{
	_name->label = s;
	if (!s.empty () && s[s.size () - 1] == ':') {
		_name->label.erase (s.size () - 1);
	}
	set_field_x (std::min (230., std::max (90., text_width (_name->label, 13) + 34)));
}

void
Prompter::set_initial_text (std::string const& s, bool)
{
	_text = s;
}

void
Prompter::add_button (std::string const& label, int id)
{
	if (id != Gtk::RESPONSE_ACCEPT) {
		return;
	}
	GtkStockItem item;
	std::string  s (gtk_stock_lookup (label.c_str (), &item) ? item.label : label.c_str ());
	s.erase (std::remove (s.begin (), s.end (), '_'), s.end ());
	set_ok (s);
}

void
Prompter::get_result (std::string& s, bool strip)
{
	s = _text;
	if (strip) {
		const size_t a = s.find_first_not_of (' '), b = s.find_last_not_of (' ');
		s = a == std::string::npos ? std::string () : s.substr (a, b - a + 1);
	}
}

/* ---- windows made of widgets ---- */

namespace {

class Title : public Area
{
public:
	Title (Gtk::Window& w)
		: Area (200, 32)
		, _w (w)
		, _hot (false)
	{
		add_events (Gdk::BUTTON_PRESS_MASK | Gdk::POINTER_MOTION_MASK | Gdk::LEAVE_NOTIFY_MASK);
		w.property_title ().signal_changed ().connect (sigc::mem_fun (*this, &Gtk::Widget::queue_draw));
	}

private:
	Skin skin () const { return NoSkin; }

	void paint (cairo_t* cr, double w, double h)
	{
		fill_rect (cr, 0, 0, w, h, 0x212121ff);
		fill_rect (cr, 0, 0, w, 1, 0x333333ff);
		close_light (cr, w - 18, h / 2, _hot);
		text (cr, _w.get_title (), w / 2, h / 2, 13, 0xffffffff, Center, 400, w - 80);
	}
	bool over (double x) const { return x > get_width () - 32 * scale (); }

	bool on_button_press_event (GdkEventButton* ev)
	{
		if (ev->button != 1) {
			return true;
		}
		if (over (ev->x)) {
			/* as the cross of a caption */
			GdkEvent* e = gdk_event_new (GDK_DELETE);
			e->any.window     = (GdkWindow*) g_object_ref (gtk_widget_get_window (GTK_WIDGET (_w.gobj ())));
			e->any.send_event = TRUE;
			gdk_event_put (e);
			gdk_event_free (e);
		} else if (ev->type == GDK_BUTTON_PRESS) {
			_w.begin_move_drag (ev->button, (int) ev->x_root, (int) ev->y_root, ev->time);
		}
		return true;
	}
	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		if (over (ev->x) != _hot) {
			_hot = !_hot;
			queue_draw ();
		}
		return false;
	}
	bool on_leave_notify_event (GdkEventCrossing*)
	{
		_hot = false;
		queue_draw ();
		return false;
	}

	Gtk::Window& _w;
	bool         _hot;
};

class Grip : public Area
{
public:
	Grip (Gtk::Window& w)
		: Area (14, 12)
		, _w (w)
	{
		add_events (Gdk::BUTTON_PRESS_MASK);
	}

private:
	Skin skin () const { return NoSkin; }
	void paint (cairo_t* cr, double w, double h)
	{
		cairo_set_line_width (cr, 1);
		set_color (cr, 0x777777ff);
		for (double d : { 4., 8. }) {
			cairo_move_to (cr, w - 2 - d, h - 2);
			cairo_line_to (cr, w - 2, h - 2 - d);
		}
		cairo_stroke (cr);
	}
	bool on_button_press_event (GdkEventButton* ev)
	{
		_w.begin_resize_drag (Gdk::WINDOW_EDGE_SOUTH_EAST, ev->button, (int) ev->x_root, (int) ev->y_root, ev->time);
		return true;
	}
	Gtk::Window& _w;
};

} // namespace

void
dress (Gtk::Window& w)
{
	static const GQuark done = g_quark_from_static_string ("logic-dressed");
	GObject*            o    = G_OBJECT (w.gobj ());
	if (g_object_get_qdata (o, done) || !w.get_decorated () || gtk_window_get_window_type (w.gobj ()) != GTK_WINDOW_TOPLEVEL) {
		return;
	}
	GtkWidget* child = gtk_bin_get_child (GTK_BIN (w.gobj ()));
	if (!child || gtk_widget_get_realized (GTK_WIDGET (w.gobj ()))) {
		return;
	}
	g_object_set_qdata (o, done, o);
	plain_window (w);

	const int margin = w.get_border_width ();
	w.set_border_width (0);
	g_object_ref (child);
	gtk_container_remove (GTK_CONTAINER (w.gobj ()), child);
	Gtk::VBox*      all   = Gtk::manage (new Gtk::VBox);
	Gtk::Alignment* space = Gtk::manage (new Gtk::Alignment (0, 0, 1, 1));
	space->set_padding (margin ? px (12) : 0, margin ? px (12) : 0, margin ? px (14) : 0, margin ? px (14) : 0);
	gtk_container_add (GTK_CONTAINER (space->gobj ()), child);
	g_object_unref (child);
	Title* bar = Gtk::manage (new Title (w));
	all->pack_start (*bar, false, false);
	all->pack_start (*space, true, true);
	if (w.get_resizable () && !GTK_IS_DIALOG (w.gobj ())) {
		Gtk::HBox* foot = Gtk::manage (new Gtk::HBox);
		foot->pack_end (*Gtk::manage (new Grip (w)), false, false);
		all->pack_start (*foot, false, false);
		foot->show_all ();
	}
	bar->show ();
	space->show ();
	all->show ();
	gtk_container_add (GTK_CONTAINER (w.gobj ()), GTK_WIDGET (all->gobj ()));

	/* what Return does is blue */
	GtkWidget* b = gtk_window_get_default_widget (w.gobj ());
	if (b && GTK_IS_BUTTON (b)) {
		const Gdk::Color c = gdk_color (0x2b64f9ff), h = gdk_color (0x4577ffff);
		gtk_widget_modify_bg (b, GTK_STATE_NORMAL, c.gobj ());
		gtk_widget_modify_bg (b, GTK_STATE_PRELIGHT, h.gobj ());
	}
}

} // namespace Logic
