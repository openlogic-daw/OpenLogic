/*
 * OpenLogic - dialogs
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include <glib/gstdio.h>
#include <glibmm/main.h>
#include <glibmm/miscutils.h>
#include <ytkmm/filechooserdialog.h>
#include <ytkmm/stock.h>

#ifdef PLATFORM_WINDOWS
#include <windows.h>
#include <dwmapi.h>
#include <ydk/gdkwin32.h>
#endif

#include "ardour/audio_track.h"
#include "ardour/export_filename.h"
#include "ardour/export_format_manager.h"
#include "ardour/export_format_specification.h"
#include "ardour/export_formats.h"
#include "ardour/export_profile_manager.h"
#include "ardour/export_status.h"
#include "ardour/location.h"
#include "ardour/midi_region.h"
#include "ardour/midi_track.h"
#include "ardour/plugin.h"
#include "ardour/profile.h"
#include "ardour/session.h"
#include "ardour/session_directory.h"
#include "ardour/simple_export.h"

#include "editor.h"
#include "gui_thread.h"
#include "instrument_selector.h"
#include "logic_dialogs.h"
#include "logic_editors.h"
#include "logic_menus.h"
#include "logic_panels.h"
#include "route_time_axis.h"
#include "selection.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

void
plain_window (Gtk::Window& w)
{
	w.set_decorated (false);
#ifdef PLATFORM_WINDOWS
	w.signal_realize ().connect ([&w] () {
		HWND h = (HWND) GDK_WINDOW_HWND (gtk_widget_get_window (GTK_WIDGET (w.gobj ())));
		/* DWMWA_WINDOW_CORNER_PREFERENCE, DWMWCP_ROUND (Windows 11) */
		typedef HRESULT (WINAPI *Set) (HWND, DWORD, LPCVOID, DWORD);
		if (HMODULE m = LoadLibraryW (L"dwmapi.dll")) {
			if (Set f = (Set) (void*) GetProcAddress (m, "DwmSetWindowAttribute")) {
				const DWORD round = 2;
				f (h, 33, &round, sizeof (round));
			}
		}
	});
#endif
}

/* ---- question ---- */

namespace {

/** draws @p s by lines of at most @p max. @return the height; with @p cr 0 it only measures */
double
lines (cairo_t* cr, std::string const& s, double x, double y, double max, double size, double step, Color c, int weight)
{
	std::string line, word;
	double      h     = 0;
	auto        flush = [&] () {
		if (cr) {
			text (cr, line, x, y + h + step / 2, size, c, Left, weight);
		}
		h += step;
		line.clear ();
	};
	for (size_t i = 0; i <= s.size (); ++i) {
		if (i < s.size () && s[i] != ' ') {
			word += s[i];
			continue;
		}
		if (!line.empty () && text_width (line + " " + word, size, weight) > max) {
			flush ();
		}
		line += (line.empty () ? "" : " ") + word;
		word.clear ();
	}
	flush ();
	return h;
}

const double ask_w = 280;

class Question : public Sheet
{
public:
	Question (std::string const& title, std::string const& text, std::vector<std::string> const& buttons)
		: Sheet ("", ask_w, 78 + text_height (title, text) + 14 + buttons.size () * 34 + 10, true)
		, _title (title)
		, _text (text)
	{
		_veiled  = false;
		double y = sheet_height () - 10 - buttons.size () * 34;
		for (size_t i = 0; i < buttons.size (); ++i, y += 34) {
			_buttons.push_back ({ buttons[i], 16, y, ask_w - 32, i == 0, [this, i] () { response (i + 1); }, 28 });
		}
	}

protected:
	void body (cairo_t* cr, double, double)
	{
		fill_rounded (cr, 18, 18, 48, 48, 11, 0x101010ff);
		icon (cr, "logo", 26, 26, 32, 0xffffffff, 0x101010ff);
		const double h = lines (cr, _title, 18, 78, ask_w - 36, 13, 17, 0xffffffff, 600);
		lines (cr, _text, 18, 78 + h + 5, ask_w - 36, 12, 15.5, 0xd8d8d8ff, 400);
	}

private:
	static double text_height (std::string const& a, std::string const& b)
	{
		return lines (0, a, 0, 0, ask_w - 36, 13, 17, 0, 600) + 5 + lines (0, b, 0, 0, ask_w - 36, 12, 15.5, 0, 400);
	}
	std::string _title, _text;
};

} // namespace

int
ask_buttons (std::string const& title, std::string const& text, std::vector<std::string> const& buttons, int cancel)
{
	Question  q (title, text, buttons);
	const int r = q.run ();
	return r > 0 ? r - 1 : cancel;
}

/* ---- notice ---- */

namespace {
class Notice : public Gtk::Window
{
public:
	Notice ()
		: Gtk::Window (Gtk::WINDOW_POPUP)
		, _face (100, 38, [this] (cairo_t* cr, double w, double h) {
			fill_rect (cr, 0, 0, w, h, 0x2c2c2cff);
			text (cr, _text, w / 2, h / 2, 13, 0xffffffff, Center);
		})
	{
		plain_window (*this);
		add (_face);
		_face.show ();
	}

	void say (std::string const& s)
	{
		Gtk::Window& main = ARDOUR_UI::instance ()->main_window ();
		int          x, y, w, h;
		_text = s;
		_face.set_design_size (text_width (s, 13) + 36, 38);
		main.get_position (x, y);
		main.get_size (w, h);
		set_transient_for (main);
		const int own = px (text_width (s, 13) + 36);
		resize (own, px (38));
		move (x + (w - own) / 2, y + h - px (54 + 38));
		show ();
		_face.queue_draw ();
		_timer.disconnect ();
		_timer = Glib::signal_timeout ().connect ([this] () {
			hide ();
			return false;
		}, 2200);
	}

private:
	std::string      _text;
	Painter          _face;
	sigc::connection _timer;
};
} // namespace

void
notice (std::string const& s)
{
	static Notice* n = 0;
	if (!n) {
		n = new Notice;
	}
	n->say (s);
}

/* ---- sheet ---- */

static const double title_h = 40;

Sheet::Face::Face (Sheet& s, double w, double h)
	: Area (w, h)
	, _s (s)
	, _hover (-1)
{
}

void
Sheet::Face::paint (cairo_t* cr, double w, double h)
{
	if (_s._flat) {
		fill_rect (cr, 0, 0, w, h, 0x2a2a2aff);
		text (cr, _s._title, w / 2, 12.5, 13, 0xffffffff, Center, 600);
	} else {
		fill_rect (cr, 0, 0, w, h, 0x1b1b1bff);
		fill_rect (cr, 0, 0, w, title_h, 0x212121ff);
		fill_rect (cr, 0, 0, w, 1, 0x333333ff);
		text (cr, _s._title, w / 2, title_h / 2, 13.5, 0xffffffff, Center, 400);
	}
	_s.body (cr, w, h);
	for (size_t i = 0; i < _s._buttons.size (); ++i) {
		Button const& b   = _s._buttons[i];
		const bool    hot = _hover == (int) i;
		if (_s._flat) {
			const bool round = b.label == "?";
			fill_rounded (cr, b.x, b.y, b.w, b.h, round ? b.w / 2 : 5, b.primary ? (hot ? 0x4a89ffff : 0x3077feff) : hot ? 0x444444ff : 0x383838ff);
			text (cr, b.label, b.x + b.w / 2, b.y + b.h / 2, 13, 0xf4f4f4ff, Center, 400);
			continue;
		}
		if (b.primary) {
			/* it has the focus */
			fill_rounded (cr, b.x - 3, b.y - 3, b.w + 6, b.h + 6, 8, 0x5b8dffff);
			fill_rounded (cr, b.x - 1, b.y - 1, b.w + 2, b.h + 2, 6, 0x1b1b1bff);
		}
		fill_rounded (cr, b.x, b.y, b.w, b.h, 5, b.primary ? (hot ? 0x4577ffff : 0x2b64f9ff) : b.small ? (hot ? 0x404040ff : 0x333333ff) : hot ? 0x474747ff : 0x3a3a3aff);
		text (cr, b.label, b.x + b.w / 2, b.y + b.h / 2, 13, 0xecececff, Center);
	}
}

int
Sheet::Face::at (double x, double y) const
{
	for (size_t i = 0; i < _s._buttons.size (); ++i) {
		Button const& b = _s._buttons[i];
		if (x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) {
			return i;
		}
	}
	return -1;
}

bool
Sheet::Face::on_button_press_event (GdkEventButton* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	const int    i = at (x, y);
	if (ev->button != 1 || (ev->type != GDK_BUTTON_PRESS && ev->type != GDK_2BUTTON_PRESS)) {
		return true;
	}
	if (i >= 0 && ev->type == GDK_BUTTON_PRESS) {
		const std::function<void ()> f = _s._buttons[i].run;
		f ();
	} else if (y < title_h) {
		_s.begin_move_drag (ev->button, (int) ev->x_root, (int) ev->y_root, ev->time);
	} else if (i < 0 && ev->type == GDK_BUTTON_PRESS) {
		_s.body_press (x, y);
	}
	return ev->type == GDK_BUTTON_PRESS;
}

bool
Sheet::Face::on_motion_notify_event (GdkEventMotion* ev)
{
	const int i = at (ev->x / scale (), ev->y / scale ());
	if (i != _hover) {
		_hover = i;
		queue_draw ();
	}
	_s.body_motion (ev->x / scale (), ev->y / scale ());
	return false;
}

bool
Sheet::Face::on_leave_notify_event (GdkEventCrossing*)
{
	_hover = -1;
	_s.body_motion (-1, -1);
	queue_draw ();
	return false;
}

Sheet::Sheet (std::string const& title, double w, double h, bool flat)
	: Gtk::Dialog (title, true)
	, _veiled (true)
	, _w (w)
	, _h (h)
	, _flat (flat)
	, _title (title)
	, _area (*this, w, h)
{
	set_name ("LogicSheet");
	plain_window (*this);
	set_resizable (false);
	set_border_width (0);
	set_has_separator (false);
	get_vbox ()->set_spacing (0);
	get_vbox ()->set_border_width (0);
	get_action_area ()->set_no_show_all ();
	get_action_area ()->hide ();
	get_vbox ()->pack_start (_area, true, true);
	_area.show ();
}

Sheet::~Sheet ()
{
}

/** GDK makes every popup topmost, but not a dialog: without this the veil may
 * end up over its own sheet and take all the clicks. */
static void
veil_below (Gtk::Window& veil, Gtk::Window& sheet)
{
#ifdef PLATFORM_WINDOWS
	HWND       v     = (HWND) GDK_WINDOW_HWND (gtk_widget_get_window (GTK_WIDGET (veil.gobj ())));
	HWND       s     = (HWND) GDK_WINDOW_HWND (gtk_widget_get_window (GTK_WIDGET (sheet.gobj ())));
	const UINT flags = SWP_NOMOVE | SWP_NOSIZE | SWP_NOACTIVATE;
	SetWindowPos (v, HWND_NOTOPMOST, 0, 0, 0, 0, flags);
	SetWindowPos (s, HWND_TOP, 0, 0, 0, 0, flags);
	SetWindowPos (v, s, 0, 0, 0, 0, flags | SWP_NOOWNERZORDER);
#else
	sheet.get_window ()->raise ();
#endif
}

int
Sheet::run ()
{
	Gtk::Window& main = ARDOUR_UI::instance ()->main_window ();
	int          x = 0, y = 0, w, h;
	/* the inside of the window: a maximized one is larger than the screen */
	main.get_window ()->get_origin (x, y);
	main.get_size (w, h);

	_veil.reset (new Gtk::Window (Gtk::WINDOW_POPUP));
	_veil->set_transient_for (main);
	_veil->modify_bg (Gtk::STATE_NORMAL, Gdk::Color ("#171717"));
	_veil->resize (w, h);
	_veil->move (x, y);
	_veil->set_opacity (0);
	_veil->show ();

	set_transient_for (*_veil);
	const int own_w = px (_w), own_h = px (_h);
	set_position (Gtk::WIN_POS_NONE);
	const int at_x = x + (w - own_w) / 2, at_y = y + (h - own_h) / 2;
	move (at_x, at_y);
	set_opacity (0);
	_veil->set_opacity (0);
	show ();
	move (at_x, at_y);
	veil_below (*_veil, *this);
	fade (0, 1, 170);
	/* the main window may have been still settling after loading a project */
	veil_below (*_veil, *this);
	const int r = Gtk::Dialog::run ();
	fade (1, 0, 230);
	hide ();
	_veil.reset ();
	main.present ();
	return r;
}

/** the window and the veil at once; nothing moves nor changes its size */
void
Sheet::fade (double from, double to, int ms)
{
	const gint64 t0 = g_get_monotonic_time ();
	for (double t = 0; t < 1;) {
		t = std::min (1., (g_get_monotonic_time () - t0) / (ms * 1000.));
		const double o = from + (to - from) * t;
		set_opacity (o);
		_veil->set_opacity (_veiled ? .65 * o : 0);
		while (gtk_events_pending ()) {
			gtk_main_iteration ();
		}
		g_usleep (8000);
	}
}

void
Sheet::resize_sheet (double w, double h)
{
	_w = w;
	_h = h;
	_area.set_design_size (w, h);
}

void
Sheet::popup_over (std::vector<std::string> const& names, int now, double x, double yc, double w, std::vector<std::pair<int, std::string>> const& heads, std::function<void (int)> f)
{
	Gtk::Menu* m = fresh (_menu);
	size_t     at = 0;
	for (size_t i = 0; i < names.size (); ++i) {
		for (auto const& h : heads) {
			if (h.first == (int) i) {
				if (i) {
					separator (*m);
				}
				item (*m, h.second, [] () {}, false);
			}
		}
		if ((int) i == now) {
			at = m->items ().size ();
		}
		check_item (*m, names[i], (int) i == now, [f, i, this] () {
			f (i);
			redraw ();
		});
	}
	m->show_all ();
	m->set_size_request (px (w), -1);
	double y = 0;
	size_t n = 0;
	for (auto& i : m->items ()) {
		const double h = i.size_request ().height;
		if (n++ == at) {
			y += h / 2;
			break;
		}
		y += h;
	}
	popup_below (*m, _area, x, std::max (0., yc - (y + 3) / scale () - 6));
}

bool
Sheet::on_key_press_event (GdkEventKey* ev)
{
	if (ev->keyval == GDK_Escape) {
		response (Gtk::RESPONSE_CANCEL);
		return true;
	}
	if (ev->keyval == GDK_Return || ev->keyval == GDK_KP_Enter) {
		for (auto const& b : _buttons) {
			if (b.primary) {
				const std::function<void ()> f = b.run;
				f ();
				return true;
			}
		}
	}
	return Gtk::Dialog::on_key_press_event (ev);
}

void
Sheet::popup (std::vector<std::string> const& names, int now, double x, double y, std::function<void (int)> f)
{
	Gtk::Menu* m = fresh (_menu);
	for (size_t i = 0; i < names.size (); ++i) {
		check_item (*m, names[i], (int) i == now, [f, i, this] () {
			f (i);
			redraw ();
		});
	}
	popup_below (*m, _area, x, y);
}

/* ---- cards ---- */

static const double card_w = 176, card_h = 142.4;

CardDialog::CardDialog (std::string const& title, std::vector<Card> const& c, int chosen, bool count, std::string const& ok)
	: Sheet (title, std::max (460., 44 + c.size () * card_w + (c.size () - 1) * 12), title_h + 18 + card_h + 18 + (count ? 31 : 0) + 22 + 26 + 18)
	, _cards (c)
	, _chosen (chosen)
	, _hover (-1)
	, _count (1)
	, _with_count (count)
{
	const double w = sheet_width (), h = sheet_height (), pw = text_width (ok, 13) + 34, cw = text_width (_("Cancel"), 13) + 34;
	_buttons.push_back ({ _("Cancel"), w - 22 - pw - 9 - cw, h - 44, cw, false, [this] () { response (Gtk::RESPONSE_CANCEL); } });
	_buttons.push_back ({ ok, w - 22 - pw, h - 44, pw, true, [this] () { response (Gtk::RESPONSE_OK); } });
	if (count) {
		const double y = title_h + 18 + card_h + 18 + 4, x = 22 + 118 + 10;
		_buttons.push_back ({ "\u2212", x, y, 25, false, [this] () { _count = std::max (1, _count - 1); redraw (); }, 23, true });
		_buttons.push_back ({ "+", x + 53, y, 25, false, [this] () { _count = std::min (64, _count + 1); redraw (); }, 23, true });
	}
}

int
CardDialog::card_at (double x, double y) const
{
	const double x0 = (area_width () - (_cards.size () * card_w + (_cards.size () - 1) * 12)) / 2;
	for (size_t i = 0; i < _cards.size (); ++i) {
		const double cx = x0 + i * (card_w + 12);
		if (x >= cx && x < cx + card_w && y >= title_h + 18 && y < title_h + 18 + card_h) {
			return i;
		}
	}
	return -1;
}

void
CardDialog::body (cairo_t* cr, double w, double)
{
	const double x0 = (w - (_cards.size () * card_w + (_cards.size () - 1) * 12)) / 2, y = title_h + 18;
	for (size_t i = 0; i < _cards.size (); ++i) {
		Card const&  c  = _cards[i];
		const double x  = x0 + i * (card_w + 12), cx = x + card_w / 2;
		const bool   on = _chosen == (int) i;
		if (on) {
			Color m = 0xff;
			for (int s = 8; s <= 24; s += 8) {
				m |= (Color) rint (((c.color >> s) & 255) * .12 + 0x25 * .88) << s;
			}
			fill_rounded (cr, x - 2.5, y - 2.5, card_w + 5, card_h + 5, 13.5, c.color);
			fill_rounded (cr, x, y, card_w, card_h, 11, m);
		} else {
			fill_rounded (cr, x - 1, y - 1, card_w + 2, card_h + 2, 12, 0x333333ff);
			fill_rounded (cr, x, y, card_w, card_h, 11, _hover == (int) i ? 0x2c2c2cff : 0x252525ff);
		}
		const double r = 29 * (on ? 1.07 : 1), is = 30 * (on ? 1.07 : 1);
		cairo_new_path (cr);
		cairo_arc (cr, cx, y + 49, r, 0, 2 * M_PI);
		set_color (cr, c.color);
		cairo_fill (cr);
		icon (cr, c.icon, cx - is / 2, y + 49 - is / 2, is, 0xffffffff, c.color);
		text (cr, c.name, cx, y + 98, 13, 0xffffffff, Center, 400);
		text (cr, c.text, cx, y + 119.5, 11.5, 0x999999ff, Center, 300, card_w - 12);
	}
	if (_with_count) {
		const double yc = y + card_h + 18 + 15.5;
		text (cr, _("Number of tracks"), 140, yc - 8, 13, 0xbbbbbbff, Right);
		text (cr, _("to create:"), 140, yc + 8, 13, 0xbbbbbbff, Right);
		text (cr, string_compose ("%1", _count), 150 + 39, yc, 13, 0xecececff, Center, 400, 0, Tabular);
	}
}

double
CardDialog::area_width () const
{
	return std::max (460., 44 + _cards.size () * card_w + (_cards.size () - 1) * 12);
}

void
CardDialog::body_press (double x, double y)
{
	const int i = card_at (x, y);
	if (i >= 0) {
		_chosen = i;
		redraw ();
	}
}

void
CardDialog::body_motion (double x, double y)
{
	const int i = card_at (x, y);
	if (i != _hover) {
		_hover = i;
		redraw ();
	}
}

/* ---- new tracks ---- */

std::vector<std::shared_ptr<Route>>
create_tracks (Editor& e, TrackKind kind, uint32_t n, PluginInfoPtr const* instrument, char const* name, Color color, int inputs)
{
	std::vector<std::shared_ptr<Route>> all;
	Session* s = e.session ();
	if (!s || !s->writable () || s->actively_recording ()) {
		return all;
	}
	auto named = [&] (std::string const& usual, uint32_t i) {
		return !name ? usual : n == 1 ? std::string (name) : string_compose ("%1 %2", name, i + 1);
	};

	/* below the selected track */
	PresentationInfo::order_t order = PresentationInfo::max_order;
	if (RouteTimeAxisView* t = selected_track (e)) {
		if (!t->route ()->is_singleton ()) {
			order = t->route ()->presentation_info ().order () + 1;
		}
	}
	int inst = 0, audio = 0, bus = 0;
	for (auto const& r : held (s->get_routes ())) {
		std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (r);
		if (!t) {
			bus += !r->is_singleton ();
		} else if (t->data_type () == DataType::MIDI) {
			++inst;
		} else {
			++audio;
		}
	}
	if (kind == InstrumentTracks || kind == PatternTracks || kind == MidiTracks) {
		const ChanCount in (DataType::MIDI, 1), out (DataType::MIDI, 1);
		InstrumentSelector sel (InstrumentSelector::ForTrackDefault);
		PluginInfoPtr      pi = kind == MidiTracks ? PluginInfoPtr () : instrument ? *instrument : sel.selected_instrument ();
		for (uint32_t i = 0; i < n; ++i) {
			auto made = s->new_midi_track (in, out, true, pi, 0, std::shared_ptr<RouteGroup> (), 1, named (string_compose (kind == MidiTracks ? _("MIDI %1") : _("Inst %1"), inst + i + 1), i), order == PresentationInfo::max_order ? order : order + i, Normal, true);
			if (made.empty ()) {
				break;
			}
			std::shared_ptr<MidiTrack> t = made.front ();
			t->presentation_info ().set_color (color ? color : 0x35c04fff);
			all.push_back (t);
			if (kind == PatternTracks) {
				/* a pattern of one bar at the playhead's bar */
				const TempoMap::SharedPtr map (TempoMap::use ());
				const BBT_Time            b0  = map->bbt_at (timepos_t (s->transport_sample ())).round_down_to_bar ();
				RouteTimeAxisView*        rtv = dynamic_cast<RouteTimeAxisView*> (static_cast<PublicEditor&> (e).time_axis_view_from_stripable (t));
				MidiTimeAxisView*         mtv = dynamic_cast<MidiTimeAxisView*> (rtv);
				if (mtv) {
					const Beats             a (map->quarters_at (BBT_Argument (b0))), b (map->quarters_at (BBT_Argument (b0.bars + 1, 1, 0)));
					std::shared_ptr<Region> r = mtv->add_region (timepos_t (a), timecnt_t (b - a, timepos_t (a)), true);
					if (std::shared_ptr<MidiRegion> mr = std::dynamic_pointer_cast<MidiRegion> (r)) {
						StepGrid::set_pattern (mr, true);
						r->set_name (t->name ());
					}
				}
			}
		}
	} else if (kind == AudioTracks) {
		auto made = s->new_audio_track (inputs, 2, std::shared_ptr<RouteGroup> (), n, n == 1 ? named (string_compose (_("Audio %1"), audio + 1), 0) : std::string (name ? name : _("Audio")), order);
		for (auto const& t : made) {
			t->presentation_info ().set_color (color ? color : 0x3063e8ff);
			all.push_back (t);
		}
	} else {
		RouteList made = s->new_audio_route (2, 2, std::shared_ptr<RouteGroup> (), n, n == 1 ? string_compose (_("Bus %1"), bus + 1) : std::string (_("Bus")), PresentationInfo::AudioBus, order);
		for (auto const& r : made) {
			r->presentation_info ().set_color (0xe6a02eff);
			all.push_back (r);
		}
	}
	return all;
}

/* ---- bounce ---- */

namespace {

struct BounceSettings {
	int  destination, mode, normalize, type, depth, rate, dither;
	bool tail;
	BounceSettings () : destination (0), mode (0), normalize (0), type (0), depth (0), rate (0), dither (0), tail (true) {}
};
BounceSettings bounce_now;

class Bouncer : public ARDOUR::SimpleExport
{
public:
	bool configure (BounceSettings const& b)
	{
		if (!_manager || _manager->get_formats ().empty ()) {
			return false;
		}
		ExportFormatSpecPtr f = _manager->get_formats ().front ()->format;
		f->set_name ("OpenLogic");
		if (b.destination == 1) {
			f->set_format_id (ExportFormatBase::F_MPEG);
			f->set_type (ExportFormatBase::T_Sndfile);
			f->set_sample_format (ExportFormatBase::SF_MPEG_LAYER_III);
			f->set_format (std::shared_ptr<ExportFormat> (new ExportFormatMPEG ("MP3", "mp3")));
			f->set_extension ("mp3");
			f->set_codec_quality (320);
		} else if (b.destination == 2) {
			f->set_format (std::shared_ptr<ExportFormat> (new ExportFormatFLAC));
			f->set_format_id (ExportFormatBase::F_FLAC);
			f->set_extension ("flac");
			f->set_sample_format (b.depth == 1 ? ExportFormatBase::SF_16 : ExportFormatBase::SF_24);
		} else {
			f->set_format (std::shared_ptr<ExportFormat> (new ExportFormatLinear (b.type ? "AIFF" : "WAV", b.type ? ExportFormatBase::F_AIFF : ExportFormatBase::F_WAV)));
			f->set_format_id (b.type ? ExportFormatBase::F_AIFF : ExportFormatBase::F_WAV);
			f->set_type (ExportFormatBase::T_Sndfile);
			f->set_extension (b.type ? "aiff" : "wav");
			f->set_endianness (ExportFormatBase::E_FileDefault);
			f->set_sample_format (b.depth == 0 ? ExportFormatBase::SF_24 : b.depth == 1 ? ExportFormatBase::SF_16 : ExportFormatBase::SF_Float);
		}
		static ExportFormatBase::SampleRate const rates[] = { ExportFormatBase::SR_44_1, ExportFormatBase::SR_48, ExportFormatBase::SR_88_2, ExportFormatBase::SR_96, ExportFormatBase::SR_192 };
		f->set_sample_rate (rates[b.rate]);
		f->set_src_quality (ExportFormatBase::SRC_SincBest);
		f->set_dither_type (b.dither == 0 ? ExportFormatBase::D_None : b.dither == 1 ? ExportFormatBase::D_Tri : ExportFormatBase::D_Shaped);
		/* Overload Protection Only: turns the peaks down, never up */
		f->set_normalize (b.normalize != 2);
		f->set_normalize_loudness (false);
		f->set_use_tp_limiter (false);
		f->set_normalize_dbfs (0);
		f->set_trim_beginning (false);
		f->set_trim_end (false);
		f->set_analyse (false);
		f->set_reimport (false);
		f->set_soundcloud_upload (false);
		f->set_command ("");
		f->set_tag (true);
		f->set_only_reduce (b.normalize == 0);
		for (auto const& fn : _manager->get_filenames ()) {
			/* the name that was typed, and nothing else */
			fn->filename->include_label      = false;
			fn->filename->include_session    = false;
			fn->filename->include_revision   = false;
			fn->filename->include_channel_config = false;
			fn->filename->include_format_name = false;
			fn->filename->include_channel    = false;
			fn->filename->include_timespan   = true;
			fn->filename->include_time       = false;
			fn->filename->include_date       = false;
		}
		return true;
	}

	std::shared_ptr<ExportStatus> status () const { return _status; }
};

static const double sheet_w = 683.4;

class BounceSheet : public Sheet
{
public:
	BounceSheet (Session& s, std::string const& name, timepos_t const& a, timepos_t const& b)
		: Sheet (string_compose (_("Bounce \u201c%1\u201d"), name), sheet_w, title_h + 18 + 5 * 31 + 22 + 26 + 18)
		, start (a)
		, end (b)
		, _s (s)
		, _hover (-1)
	{
		const double w = sheet_w, h = sheet_height (), pw = text_width (_("OK"), 13) + 34, cw = text_width (_("Cancel"), 13) + 34;
		_buttons.push_back ({ _("Cancel"), w - 22 - pw - 9 - cw, h - 44, cw, false, [this] () { response (Gtk::RESPONSE_CANCEL); } });
		_buttons.push_back ({ _("OK"), w - 22 - pw, h - 44, pw, true, [this] () { response (Gtk::RESPONSE_OK); } });
		_rows = {
			{ 0, 0, _("Destination"), { _("Uncompressed"), "MP3", "FLAC" }, &bounce_now.destination },
			{ 0, 1, _("Start"), {}, 0 },
			{ 0, 2, _("End"), {}, 0 },
			{ 0, 3, _("Mode"), { _("Offline"), _("Realtime") }, &bounce_now.mode },
			{ 0, 4, _("Normalize"), { _("Overload Protection Only"), _("On"), _("Off") }, &bounce_now.normalize },
			{ 1, 0, _("File Type"), { "WAVE", "AIFF" }, &bounce_now.type },
			{ 1, 1, _("Bit Depth"), { "24-bit", "16-bit", "32-bit float" }, &bounce_now.depth },
			{ 1, 2, _("Sample Rate"), { "44.1 kHz", "48 kHz", "88.2 kHz", "96 kHz", "192 kHz" }, &bounce_now.rate },
			{ 1, 3, _("Dithering"), { _("None"), _("Triangular"), _("Noise Shaping") }, &bounce_now.dither },
		};
	}

	timepos_t start, end;

private:
	struct Row {
		int                      col, row;
		std::string              label;
		std::vector<std::string> names;
		int*                     value;
	};

	double box_x (Row const& r) const { return 22 + r.col * 330.7 + 118 + 10; }
	double box_w (Row const& r) const { return r.value == &bounce_now.normalize ? std::max (148., text_width (r.names[*r.value], 13) + 32) : 148; }
	double box_y (Row const& r) const { return title_h + 18 + r.row * 31 + 3.5; }
	bool   dead (Row const& r) const { return (r.value == &bounce_now.type && bounce_now.destination) || (r.value == &bounce_now.depth && bounce_now.destination == 1) || (r.value == &bounce_now.dither && (bounce_now.destination == 1 || bounce_now.depth == 2)); }
	int    row_at (double x, double y) const
	{
		for (size_t i = 0; i < _rows.size (); ++i) {
			const double bx = box_x (_rows[i]), by = box_y (_rows[i]);
			if (x >= bx && x < bx + box_w (_rows[i]) && y >= by && y < by + 24 && !dead (_rows[i])) {
				return i;
			}
		}
		return -1;
	}

	void body (cairo_t* cr, double, double h)
	{
		for (size_t i = 0; i < _rows.size (); ++i) {
			Row const&   r = _rows[i];
			const double x = box_x (r), y = box_y (r);
			const Color  a = dead (r) ? 0x66 : 0xff;
			text (cr, r.label, x - 10, y + 12, 13, 0xbbbbbb00 | a, Right);
			if (r.value) {
				fill_rounded (cr, x, y, box_w (r), 24, 5, (_hover == (int) i ? 0x40404000 : 0x33333300) | a);
				text (cr, r.names[*r.value], x + 8, y + 12, 13, 0xffffff00 | a, Left, 300, box_w (r) - 30);
				icon (cr, "sube_baja", x + box_w (r) - 20, y + 6, 12, 0xbbbbbb00 | a);
			} else {
				fill_rounded (cr, x, y, 148, 24, 4, 0x0f0f0fff);
				text (cr, position_text (r.row == 1 ? start : end, false), x + 9, y + 12, 13, 0xffffffff, Left, 300, 0, Tabular);
			}
		}
		char buf[32];
		snprintf (buf, sizeof (buf), "%.1f", start.distance (end).samples () / (double) _s.nominal_sample_rate ());
		text (cr, string_compose (_("Time %1 s"), buf), 22, h - 31, 11.5, 0x999999ff);
	}

	void body_press (double x, double y)
	{
		const int i = row_at (x, y);
		if (i < 0) {
			return;
		}
		Row const& r = _rows[i];
		if (r.value) {
			int* v = r.value;
			popup (r.names, *v, box_x (r), box_y (r) + 24, [v] (int n) { *v = n; });
			return;
		}
		const bool first = r.row == 1;
		ask (area (), first ? _("Start") : _("End"), position_text (first ? start : end, false), [this, first] (std::string const& s) {
			int b = 1, t = 1, d = 1;
			if (sscanf (s.c_str (), "%d%*[^0-9]%d%*[^0-9]%d", &b, &t, &d) < 1 || b < 1) {
				return;
			}
			const TempoMap::SharedPtr map (TempoMap::use ());
			const timepos_t           p (map->quarters_at (BBT_Argument (b, std::max (1, std::min (t, map->meter_at (BBT_Argument (b, 1, 0)).divisions_per_bar ())), 0)));
			(first ? start : end) = p;
			if (end <= start) {
				end = timepos_t (map->quarters_at (BBT_Argument (map->bbt_at (start).bars + 1, 1, 0)));
			}
			redraw ();
		});
	}

	void body_motion (double x, double y)
	{
		const int i = row_at (x, y);
		if (i != _hover) {
			_hover = i;
			redraw ();
		}
	}

	Session&         _s;
	std::vector<Row> _rows;
	int              _hover;
};

class BounceProgress : public Sheet
{
public:
	BounceProgress (std::shared_ptr<ExportStatus> st)
		: Sheet (_("Bouncing\u2026"), 420, title_h + 18 + 30 + 18 + 26 + 18)
		, _st (st)
	{
		const double cw = text_width (_("Cancel"), 13) + 34;
		_buttons.push_back ({ _("Cancel"), 420 - 22 - cw, sheet_height () - 44, cw, false, [this] () { _st->abort (); } });
		_timer = Glib::signal_timeout ().connect ([this] () {
			redraw ();
			return true;
		}, 60);
	}
	~BounceProgress () { _timer.disconnect (); }

private:
	void body (cairo_t* cr, double w, double)
	{
		double f = 0;
		if (_st->active_job == ExportStatus::Normalizing) {
			f = _st->total_postprocessing_cycles ? (double) _st->current_postprocessing_cycle / _st->total_postprocessing_cycles : 0;
		} else if (_st->total_samples) {
			f = (double) _st->processed_samples / _st->total_samples;
		}
		fill_rounded (cr, 22, title_h + 30, w - 44, 6, 3, 0x0f0f0fff);
		fill_rounded (cr, 22, title_h + 30, std::max (6., (w - 44) * std::min (1., f)), 6, 3, 0x2b64f9ff);
	}

	std::shared_ptr<ExportStatus> _st;
	sigc::connection              _timer;
};

} // namespace

void
bounce_dialog (Editor& e)
{
	Session* s = e.session ();
	if (!s || s->actively_recording ()) {
		return;
	}
	/* the cycle area, or everything */
	timepos_t a = timepos_t (Beats ()), b;
	Location* loop = s->locations ()->auto_loop_location ();
	if (loop && s->get_play_loop ()) {
		a = loop->start ();
		b = loop->end ();
	} else {
		samplepos_t last = 0;
		for (auto const& r : held (s->get_tracks ())) {
			if (std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (r)) {
				if (t->playlist () && !t->playlist ()->empty ()) {
					last = std::max (last, t->playlist ()->get_extent ().second.samples ());
				}
			}
		}
		if (!last) {
			notice (_("There is nothing to bounce"));
			return;
		}
		const TempoMap::SharedPtr map (TempoMap::use ());
		BBT_Time                  end (map->bbt_at (timepos_t (last)));
		if (end.beats != 1 || end.ticks) {
			end = BBT_Time (end.bars + 1, 1, 0);
		}
		b = timepos_t (map->quarters_at (BBT_Argument (end)));
	}
	static bool first = true;
	if (first) {
		static int const rates[] = { 44100, 48000, 88200, 96000, 192000 };
		for (int i = 0; i < 5; ++i) {
			if (s->nominal_sample_rate () == rates[i]) {
				bounce_now.rate = i;
			}
		}
		first = false;
	}
	BounceSheet d (*s, s->snap_name (), a, b);
	if (d.run () != Gtk::RESPONSE_OK) {
		return;
	}

	Gtk::FileChooserDialog save (_("Bounce"), Gtk::FILE_CHOOSER_ACTION_SAVE);
	save.add_button (Gtk::Stock::CANCEL, Gtk::RESPONSE_CANCEL);
	save.add_button (_("Bounce"), Gtk::RESPONSE_OK);
	save.set_default_response (Gtk::RESPONSE_OK);
	save.set_current_folder (s->session_directory ().export_path ());
	save.set_current_name (s->snap_name ());
	save.set_do_overwrite_confirmation (true);
	if (save.run () != Gtk::RESPONSE_OK) {
		return;
	}
	save.hide ();
	std::string       name = Glib::path_get_basename (save.get_filename ());
	std::string const dir  = Glib::path_get_dirname (save.get_filename ());
	for (char const* x : { ".wav", ".aiff", ".mp3", ".flac" }) {
		const size_t l = strlen (x);
		if (name.size () > l && !g_ascii_strcasecmp (name.c_str () + name.size () - l, x)) {
			name.resize (name.size () - l);
		}
	}

	Bouncer x;
	x.set_session (s);
	x.set_name (name);
	x.set_folder (dir);
	x.set_range (d.start.samples (), d.end.samples ());
	x.set_realtime (bounce_now.mode == 1);
	if (!x.configure (bounce_now)) {
		notice (_("The project could not be bounced"));
		return;
	}
	BounceProgress p (x.status ());
	p.set_transient_for (ARDOUR_UI::instance ()->main_window ());
	p.set_position (Gtk::WIN_POS_CENTER_ON_PARENT);
	p.show ();
	const bool ok      = x.run_export ();
	const bool aborted = x.status ()->aborted ();
	p.hide ();
	notice (ok ? string_compose (_("Bounced \u201c%1\u201d"), name) : aborted ? std::string (_("Bounce canceled")) : std::string (_("The project could not be bounced")));
}

} // namespace Logic
