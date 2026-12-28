/*
 * OpenLogic - Customize Control Bar and Display
 *
 * The places and what comes chosen are those of Logic Pro 13 on a screen of
 * 1920 x 1080. What is seen there and does nothing here is shown switched off.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <set>
#include <sstream>

#include <ytkmm/window.h>
#include <ydk/gdkkeysyms.h>

#include <windows.h>

#include "ardour_ui.h"
#include "logic_bar.h"
#include "logic_lens.h"
#include "logic_menus.h"
#include "logic_widgets.h"
#include "ui_config.h"

#include "pbd/i18n.h"

namespace Logic {

/* ---- what there is ---- */

enum Column { Views, Transport, Screen, Modes };

std::vector<BarItems::Item> const&
BarItems::all ()
{
	static const std::vector<Item> v = {
		{ "browser", N_("Browser"), Views, 0, true, true },
		{ "inspector", N_("Inspector"), Views, 1, true, true },
		{ "help", N_("Quick Help"), Views, 2, true, true },
		{ "toolbar", N_("Toolbar"), Views, 3, true, true },
		{ "editors", N_("Editors"), Views, 4, true, true },
		{ "smart", N_("Smart Controls"), Views, 5, true, true },
		{ "mixer", N_("Mixer"), Views, 6, true, true },
		{ "lists", N_("List Editors"), Views, 8, true, true },
		{ "notes", N_("Note Pad"), Views, 9, true, true },
		{ "files", N_("Project Files"), Views, 10, true, true },

		{ "beginning", N_("Go to Beginning"), Transport, 0, true, false },
		{ "position", N_("Go to Position"), Transport, 1, true, false },
		{ "left-locator", N_("Go to Left Locator"), Transport, 2, true, false },
		{ "right-locator", N_("Go to Right Locator"), Transport, 3, true, false },
		{ "selection", N_("Go to Selection Start"), Transport, 4, true, false },
		{ "play-beginning", N_("Play from Beginning"), Transport, 5, true, false },
		{ "play-window", N_("Play from Left Window Edge"), Transport, 6, true, false },
		{ "play-left", N_("Play from Left Locator"), Transport, 7, true, false },
		{ "play-right", N_("Play from Right Locator"), Transport, 8, true, false },
		{ "play-selection", N_("Play from Selection"), Transport, 9, true, false },
		{ "rewind", N_("Rewind/Fast Rewind"), Transport, 10, true, false },
		{ "forward", N_("Forward/Fast Forward"), Transport, 11, true, false },
		{ "stop", N_("Stop"), Transport, 12, true, true },
		{ "play", N_("Play"), Transport, 13, true, true },
		{ "pause", N_("Pause"), Transport, 14, true, false },
		{ "record", N_("Record"), Transport, 15, true, true },
		{ "free-tempo", N_("Free Tempo Recording"), Transport, 16, true, false },
		{ "flashback", N_("Flashback Capture"), Transport, 17, true, true },
		{ "skip-cycle", N_("Skip Cycle"), Transport, 18, false, false },
		{ "cycle", N_("Cycle"), Transport, 19, true, true },

		/* the modes of the LCD have always the same; Varispeed has its button */
		{ "lcd-positions", N_("Positions"), Screen, 1, false, true },
		{ "lcd-locators", N_("Locators"), Screen, 2, false, true },
		{ "lcd-rate", N_("Sample Rate"), Screen, 5, false, false },
		{ "varispeed", N_("Varispeed"), Screen, 6, true, false },
		{ "lcd-tempo", N_("Tempo"), Screen, 7, false, true },
		{ "lcd-meter", N_("Time Signature/Division"), Screen, 8, false, true },
		{ "lcd-key", N_("Key Signature/Project End"), Screen, 9, false, false },
		{ "lcd-midi", N_("MIDI Activity"), Screen, 10, false, true },
		{ "lcd-load", N_("Load Meters"), Screen, 11, false, true },

		{ "sync", N_("Sync"), Modes, 0, true, false },
		{ "replace", N_("Replace"), Modes, 1, true, false },
		{ "autopunch", N_("Autopunch"), Modes, 2, true, false },
		{ "punch-playhead", N_("Set Punch In/Out Locator by Playhead"), Modes, 3, false, false },
		{ "software-monitoring", N_("Software Monitoring"), Modes, 4, false, false },
		{ "auto-input", N_("Auto Input Monitoring"), Modes, 5, true, false },
		{ "pre-fader", N_("Pre-Fader Metering"), Modes, 6, false, false },
		{ "low-latency", N_("Low Latency Monitoring Mode"), Modes, 7, false, false },
		{ "locators-playhead", N_("Set Left/Right Locator by Playhead"), Modes, 8, true, false },
		{ "locators-number", N_("Set Left/Right Locator Numerically"), Modes, 9, false, false },
		{ "move-locators", N_("Move Locators by Cycle Length"), Modes, 10, true, false },
		{ "tuner", N_("Tuner"), Modes, 12, false, false },
		{ "solo", N_("Solo"), Modes, 13, true, false },
		{ "count-in", N_("Count In"), Modes, 15, true, true },
		{ "metronome", N_("Metronome Click"), Modes, 16, true, true },
		{ "output", "", Modes, 19, true, true },
	};
	return v;
}

/** the ones that are written in @p s, or those that come with the program */
static std::set<std::string>
read (std::string const& s)
{
	std::set<std::string> v;
	if (s.empty ()) {
		for (auto const& i : BarItems::all ()) {
			if (i.usual) {
				v.insert (i.key);
			}
		}
		return v;
	}
	std::istringstream in (s);
	for (std::string k; in >> k;) {
		v.insert (k);
	}
	return v;
}

bool
BarItems::shown (std::string const& key)
{
	/* it is asked for all of them at a time */
	static std::string           text = "?";
	static std::set<std::string> now;
	const std::string            s = UIConfiguration::instance ().get_logic_control_bar ();
	if (s != text) {
		text = s;
		now  = read (s);
	}
	return now.count (key);
}

void
BarItems::show (std::string const& key, bool yn)
{
	std::set<std::string> v = read (UIConfiguration::instance ().get_logic_control_bar ());
	yn ? (void) v.insert (key) : (void) v.erase (key);
	std::string s = "-"; /* none at all is not the same as what comes */
	for (auto const& k : v) {
		if (k != "-") {
			s += " " + k;
		}
	}
	UIConfiguration::instance ().set_logic_control_bar (s);
}

void
BarItems::apply_defaults ()
{
	UIConfiguration::instance ().set_logic_control_bar (UIConfiguration::instance ().get_logic_control_bar_defaults ());
}

void
BarItems::save_defaults ()
{
	UIConfiguration::instance ().set_logic_control_bar_defaults (UIConfiguration::instance ().get_logic_control_bar ());
}

/* ---- the panel ---- */

namespace {

const double wide = 1534, high = 640, peak = 13, foot = 574, first = 53, step = 26;
const double column_x[] = { 19, 382, 750, 1069 };

class BarPanel : public Gtk::Window
{
public:
	BarPanel ()
		: Gtk::Window (Gtk::WINDOW_POPUP)
		, _face (10, 10, [this] (cairo_t* cr, double w, double h) { paint (cr, w, h); })
		, _before (UIConfiguration::instance ().get_logic_control_bar ())
	{
		add (_face);
		_face.show ();
		add_events (Gdk::BUTTON_PRESS_MASK | Gdk::POINTER_MOTION_MASK);

		Gtk::Window& main = ARDOUR_UI::instance ()->main_window ();
		int          x, y, w, h;
		main.get_position (x, y);
		main.get_size (w, h);
		set_transient_for (main);
		/* in a small window all of it is smaller */
		_k = std::min (1., (w / scale () - 16) / wide);
		const double lcd = ControlBar::lcd_centre ();
		const int    pw = px (wide * _k), ph = px ((high + peak) * _k);
		int          px_ = x + (w - pw) / 2, py_ = y + px (74);
		_tip = ((lcd < 0 ? x + w / 2 : lcd) - px_) / scale () / _k;
		if (int below = ControlBar::lcd_bottom ()) {
			py_ = below;
		}
		_face.set_size_request (pw, ph);
		resize (pw, ph);
		move (px_, py_);
		take_screen (px_, py_, pw, ph);
		_away = main.signal_focus_out_event ().connect ([this] (GdkEventFocus*) { close (); return false; });
		show ();
		gtk_grab_add (GTK_WIDGET (gobj ()));
	}

	~BarPanel ()
	{
		_away.disconnect ();
		if (_behind) {
			cairo_surface_destroy (_behind);
		}
	}

	bool shown () const { return !_closed; }

	void close ()
	{
		if (!_closed) {
			_closed = true;
			gtk_grab_remove (GTK_WIDGET (gobj ()));
			hide ();
		}
	}

private:
	enum Zone { None, Check, ModeMenu, OutputMenu, Defaults, Save, Restore };
	struct Hit {
		Zone                  zone;
		BarItems::Item const* item;
		bool operator== (Hit const& o) const { return zone == o.zone && item == o.item; }
	};

	/** The window has a peak and round corners: outside of them there is what was there */
	void take_screen (int x, int y, int w, int h)
	{
		x += GetSystemMetrics (SM_XVIRTUALSCREEN);
		y += GetSystemMetrics (SM_YVIRTUALSCREEN);
		if (!logic11 ()) {
			_glass.reset (make_glass (x, y, w, h, false));
		}
		_behind = cairo_image_surface_create (CAIRO_FORMAT_RGB24, w, h);
		HDC        screen = GetDC (0), dc = CreateCompatibleDC (screen);
		BITMAPINFO bi;
		memset (&bi, 0, sizeof (bi));
		bi.bmiHeader.biSize     = sizeof (bi.bmiHeader);
		bi.bmiHeader.biWidth    = w;
		bi.bmiHeader.biHeight   = -h;
		bi.bmiHeader.biPlanes   = 1;
		bi.bmiHeader.biBitCount = 32;
		void* bits = 0;
		if (HBITMAP bmp = CreateDIBSection (dc, &bi, DIB_RGB_COLORS, &bits, 0, 0)) {
			HGDIOBJ old = SelectObject (dc, bmp);
			BitBlt (dc, 0, 0, w, h, screen, x, y, SRCCOPY);
			GdiFlush ();
			cairo_surface_flush (_behind);
			uint8_t*  out    = cairo_image_surface_get_data (_behind);
			const int stride = cairo_image_surface_get_stride (_behind);
			for (int i = 0; i < h; ++i) {
				memcpy (out + i * stride, (uint8_t const*) bits + i * w * 4, w * 4);
			}
			cairo_surface_mark_dirty (_behind);
			SelectObject (dc, old);
			DeleteObject (bmp);
		}
		DeleteDC (dc);
		ReleaseDC (0, screen);
	}

	/** the outline, from the peak below the LCD */
	void outline (cairo_t* cr, double in) const
	{
		const double r = 18 - in, l = in, t = peak + in, e = wide - in, b = peak + high - in, x = std::max (40., std::min (wide - 40, _tip));
		cairo_new_path (cr);
		cairo_move_to (cr, x + 15, t);
		cairo_arc (cr, e - r, t + r, r, -M_PI / 2, 0);
		cairo_arc (cr, e - r, b - r, r, 0, M_PI / 2);
		cairo_arc (cr, l + r, b - r, r, M_PI / 2, M_PI);
		cairo_arc (cr, l + r, t + r, r, M_PI, 1.5 * M_PI);
		cairo_line_to (cr, x - 15, t);
		cairo_curve_to (cr, x - 9, t, x - 4, in + 1, x, in + 1);
		cairo_curve_to (cr, x + 4, in + 1, x + 9, t, x + 15, t);
		cairo_close_path (cr);
	}

	void paint (cairo_t* cr, double, double)
	{
		const double s = scale ();
		if (_behind) {
			cairo_save (cr);
			cairo_scale (cr, 1 / s, 1 / s);
			cairo_set_source_surface (cr, _behind, 0, 0);
			cairo_paint (cr);
			cairo_restore (cr);
		}
		cairo_scale (cr, _k, _k);
		cairo_save (cr);
		outline (cr, 0);
		cairo_clip (cr);
		if (_glass) {
			cairo_save (cr);
			cairo_scale (cr, 1 / (s * _k), 1 / (s * _k));
			cairo_set_source_surface (cr, _glass->s, 0, 0);
			cairo_paint (cr);
			cairo_restore (cr);
			fill_rect (cr, 0, 0, wide, high + peak, 0x14161788);
		} else {
			fill_rect (cr, 0, 0, wide, high + peak, 0x323534ff);
		}
		cairo_restore (cr);
		outline (cr, .5);
		set_color (cr, 0xffffff38);
		cairo_set_line_width (cr, 1);
		cairo_stroke (cr);

		cairo_translate (cr, 0, peak);
		for (double x : { 361., 729., 1048. }) {
			fill_rect (cr, x, 0, 1, foot, 0xffffff1c);
		}
		fill_rect (cr, 0, foot, wide, 1, 0xffffff1c);

		static char const* const heads[] = { N_("Views"), N_("Transport"), N_("LCD"), N_("Modes and Functions") };
		for (int i = 0; i < 4; ++i) {
			text (cr, _(heads[i]), column_x[i], 25, 13, 0xf0f0f0ff, Left, 600);
		}
		for (auto const& i : BarItems::all ()) {
			const double x = column_x[i.column], y = first + step * i.row;
			box (cr, x, y, i.works ? BarItems::shown (i.key) : i.usual, i.works);
			text (cr, *i.name ? _(i.name) : "", x + 22, y, 13, i.works ? 0xe8e8e8ff : 0x747474ff, Left, 500);
		}
		/* which of the two pairs of locators */
		static char const* const pairs[] = { N_("Left/Right"), N_("Left/Length") };
		for (int i = 0; i < 2; ++i) {
			const double x = column_x[Screen] + 20, y = first + step * (3 + i);
			fill_rounded (cr, x, y - 8, 16, 16, 8, i ? 0xffffff14 : 0x1d4a7cff);
			if (!i) {
				fill_rounded (cr, x + 5, y - 3, 6, 6, 3, 0xa8a8a8ff);
			}
			text (cr, _(pairs[i]), x + 22, y, 13, 0x747474ff, Left, 500);
		}
		std::string mode;
		for (int i = 0; i < Lcd::n_modes; ++i) {
			if (Lcd::modes[i].mode == Lcd::mode ()) {
				mode = _(Lcd::modes[i].name);
			}
		}
		field (cr, 750, first, 278, mode, true, _over.zone == ModeMenu);
		field (cr, 1093, first + step * 19, 421, _("Output Meter"), false, false);
		button (cr, 19, 188, _("Apply Defaults"), _over.zone == Defaults);
		button (cr, 219, 225, _("Save As Defaults"), _over.zone == Save);
		button (cr, 1431, 83, _("Restore"), _over.zone == Restore);
	}

	static void box (cairo_t* cr, double x, double y, bool on, bool works)
	{
		fill_rounded (cr, x, y - 8, 16, 16, 4, on ? (works ? 0x0a7affff : 0x1d4a7cff) : works ? 0xffffff2a : 0xffffff14);
		if (on) {
			cairo_new_path (cr);
			cairo_move_to (cr, x + 4, y + .4);
			cairo_line_to (cr, x + 7, y + 3.6);
			cairo_line_to (cr, x + 12, y - 3.6);
			set_color (cr, works ? 0xffffffff : 0xa8a8a8ff);
			cairo_set_line_width (cr, 1.9);
			cairo_stroke (cr);
		}
	}
	static void field (cairo_t* cr, double x, double y, double w, std::string const& s, bool works, bool over)
	{
		fill_rounded (cr, x, y - 12, w, 24, 6, over ? 0xffffff2c : 0xffffff1c);
		text (cr, s, x + 12, y, 13, works ? 0xf0f0f0ff : 0x8a8a8aff, Left, 500);
		icon (cr, "sube_baja", x + w - 20, y - 6, 12, works ? 0xf0f0f0ff : 0x747474ff);
	}
	static void button (cairo_t* cr, double x, double w, std::string const& s, bool over)
	{
		fill_rounded (cr, x, 595, w, 24, 6, over ? 0xffffff36 : 0xffffff22);
		text (cr, s, x + w / 2, 607, 13, 0xf0f0f0ff, Center, 500);
	}

	/** @p rx, @p ry are of the screen: while it is open the events are all for it */
	bool inside (double rx, double ry, double& x, double& y)
	{
		int ox = 0, oy = 0;
		get_window ()->get_origin (ox, oy);
		x = (rx - ox) / scale () / _k;
		y = (ry - oy) / scale () / _k - peak;
		return x >= 0 && x < wide && y >= 0 && y < high;
	}

	Hit at (double x, double y) const
	{
		if (y >= 595 && y < 619) {
			return { x >= 19 && x < 207 ? Defaults : x >= 219 && x < 444 ? Save : x >= 1431 && x < 1514 ? Restore : None, 0 };
		}
		if (x >= 750 && x < 1028 && fabs (y - first) < 12) {
			return { ModeMenu, 0 };
		}
		for (auto const& i : BarItems::all ()) {
			const double l = column_x[i.column], w = 22 + (*i.name ? text_width (_(i.name), 13, 500) : 0);
			if (i.works && fabs (y - first - step * i.row) < step / 2 && x >= l && x < l + w) {
				return { Check, &i };
			}
		}
		return { None, 0 };
	}

	bool on_button_press_event (GdkEventButton* ev)
	{
		double x, y;
		if (!inside (ev->x_root, ev->y_root, x, y)) {
			close ();
			return true;
		}
		if (ev->button != 1 || ev->type != GDK_BUTTON_PRESS) {
			return true;
		}
		const Hit h = at (x, y);
		switch (h.zone) {
			case Check:
				BarItems::show (h.item->key, !BarItems::shown (h.item->key));
				break;
			case ModeMenu: {
				Gtk::Menu* m = fresh (_menu);
				for (int i = 0; i < Lcd::n_modes; ++i) {
					const Lcd::Mode k = Lcd::modes[i].mode;
					check_item (*m, _(Lcd::modes[i].name), k == Lcd::mode (), [this, k] () {
						Lcd::choose_mode (k);
						_face.queue_draw ();
					});
				}
				popup_below (*m, _face, 750 * _k, (first + 12 + peak) * _k);
				break;
			}
			case Defaults: BarItems::apply_defaults (); break;
			case Save: BarItems::save_defaults (); break;
			case Restore: UIConfiguration::instance ().set_logic_control_bar (_before); break;
			default: break;
		}
		_face.queue_draw ();
		return true;
	}

	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		double    x, y;
		const Hit h = inside (ev->x_root, ev->y_root, x, y) ? at (x, y) : Hit { None, 0 };
		if (!(h == _over)) {
			_over = h;
			_face.queue_draw ();
		}
		return true;
	}

	bool on_key_press_event (GdkEventKey* ev)
	{
		if (ev->keyval == GDK_Escape || ev->keyval == GDK_Return) {
			close ();
		}
		return true;
	}

	Painter                    _face;
	std::string                _before; ///< for Restore
	std::unique_ptr<Glass>     _glass;
	cairo_surface_t*           _behind = 0;
	double                     _k = 1, _tip = 0;
	bool                       _closed = false;
	Hit                        _over = { None, 0 };
	std::unique_ptr<Gtk::Menu> _menu;
	sigc::connection           _away;
};

std::unique_ptr<BarPanel> panel;

} // namespace

void
customize_bar ()
{
	if (panel && panel->shown ()) {
		return;
	}
	/* the menu it comes from has to be gone, and it takes 320 ms: what is behind is
	 * seen through the glass */
	Glib::signal_timeout ().connect_once ([] () { panel.reset (new BarPanel); }, 360);
}

} // namespace Logic
