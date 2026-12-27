/*
 * OpenLogic - control bar with the LCD, and the toolbar below it
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <string>
#include <tuple>

#include <ytkmm/box.h>

#include "ardour/session_handle.h"

#include "logic_widgets.h"

namespace Logic {

class Lcd : public Piece, public ARDOUR::SessionHandlePtr
{
public:
	Lcd ();

	enum Mode { Custom, BeatsProjectLarge, BeatsTime, BeatsTimeLarge, Beats, Time, BeatsProject };

	void   update ();
	double width () const { return _mode == BeatsProject ? 262 : 597; }
	double height () const { return 50; }
	void   paint (cairo_t*, double, double);
	bool   press (double, double, GdkEventButton*);
	void   drag (double, double, GdkEventMotion*);
	void   release (double, double, GdkEventButton*);
	void   hover (double, double);
	std::string tip () const;

	void ask_position ();

	/** Varispeed: kept with the project */
	static void load_varispeed (ARDOUR::Session*);
	static void set_varispeed (ARDOUR::Session&, bool on, int mode, double ratio);

private:
	void        varispeed_menu (double x);
	void        paint_varispeed (cairo_t*, double xc, double yc);
	double      varispeed_shown () const { return _grab == 7 ? _grab_ratio : _s.ratio; }
	struct Part {
		std::string s;
		bool        dim;
	};
	typedef std::vector<Part> Parts;

	static Parts split (std::string const&);
	void         line (cairo_t*, Parts const&, double right, double yc, double size) const;
	std::string  bbt (Temporal::timepos_t const&) const;
	int          zone (double x, double y) const;
	void         paint_small (cairo_t*, double w, double h);
	void         key_menu ();
	void         choose_mode (Mode);
	void         set_position (std::string const&);
	void         signature_menu ();

	static Mode                 _mode;
	static sigc::signal<void>   ModeChanged;
	/** All that the LCD shows: it is painted again when any of it changes. What
	 * the current mode does not show stays as it is */
	struct Shown {
		std::string smpte = "|00:|00:00:00.00", pos = "|000|1 1 1 |00|1", left = pos, right = pos, meter = "4/4", key = "Cmaj";
		int         bar = 1, beat = 1;
		bool        keep = true, solo = false, midi = false, free = false;
		double      tempo = 120, cpu = 0, hd = 0, progress = 0;
		Color       state = 0x3f7fd8ff;
		bool        vari = false; double ratio = 1; int vari_mode = 1;
		auto        all () const { return std::tie (free, vari, ratio, vari_mode, smpte, pos, left, right, meter, key, bar, beat, keep, solo, midi, tempo, cpu, hd, progress, state); }
	};
	Shown                       _s;
	Every                       _tenth { .1 };
	double                      _shown_tempo; ///< while it is dragged
	double                      _hx, _hy;
	int                         _grab; /* 1 tempo, 2 position, 7 varispeed */
	double                      _grab_ratio = 1;
	double                      _grab_y;
	std::unique_ptr<Gtk::Menu>  _menu, _meter_menu, _key_menu;
};

/** The buttons, LCD and master volume of Logic's control bar */
class ControlBar : public Gtk::VBox, public ARDOUR::SessionHandlePtr
{
public:
	ControlBar ();
	~ControlBar ();

	void set_session (ARDOUR::Session*);
	void actions_ready ();
	void ask_position () { _lcd->ask_position (); }
	static bool toolbar_shown ();
	static void toggle_toolbar ();

private:
	class Tools;

	void update ();
	void step (int bars);
	void master_moved (double);
	void metronome_menu ();
	void more_menu ();
	void free_menu ();

	Bar     _bar;
	Tools*  _tools;
	Group * _panels, *_bottom, *_transport, *_modes, *_count, *_right, *_more;
	Lcd*    _lcd;
	Slider* _master;
	bool    _have_actions;
	Stopwatch _clock;
	double  _level;
	int     _look       = -1;
	void    set_look ();
	double  _beat_light = 0, _needle = 0;

	sigc::connection           _timer;
	std::unique_ptr<Gtk::Menu> _metro_menu;
};

void activate (char const* group, char const* action);

/** a window with the position alone, in figures as large as the window */
void giant_display (bool time);

} // namespace Logic
