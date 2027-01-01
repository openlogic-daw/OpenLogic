/*
 * OpenLogic - the Tracks area: menu bar, ruler, global tracks and headers
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <string>
#include <vector>

#include "ardour/session_handle.h"
#include "ardour/types.h"

#include "canvas/item.h"
#include "temporal/timeline.h"

#include "logic_pan.h"
#include "logic_widgets.h"

namespace ARDOUR {
	class Location;
	class Route;
}

class Editor;
class RouteTimeAxisView;
namespace Logic {
	class StackLane;
}
class AutomationTimeAxisView;

namespace Logic {

/* widths and heights of the design, in pixels */
static const double HeaderWidth = 325;
static const double RulerHeight = 41;

/** Edit, Functions and View menus, tools, snap, drag and zoom */
class TracksBar : public Bar, public ARDOUR::SessionHandlePtr
{
public:
	TracksBar (Editor&);
	~TracksBar ();

	void set_session (ARDOUR::Session*);
	bool smart_snap () const { return _smart; }

private:
	void update ();
	void edit_menu ();
	void functions_menu ();
	void view_menu ();
	void tool_menu ();
	void second_tool_menu ();
	void snap_menu ();
	void snap_items (Gtk::Menu&);
	void drag_menu ();
	void drag_items (Gtk::Menu&);
	void more_menu ();
	void smart_grid ();
	void vertical_zoom (double);
	void horizontal_zoom (double);

	Editor& _editor;
	Group * _up, *_menus, *_views, *_auto, *_catch, *_tools, *_power, *_snap, *_drag, *_wave, *_fit, *_more;
	Label * _snap_label, *_drag_label;
	Slider* _vzoom, *_hzoom;
	bool    _smart;
	Every   _slow { .12 };
	sigc::connection           _timer;
	std::unique_ptr<Gtk::Menu> _menu;
};

/** Buttons at the left of the ruler */
class RulerCorner : public Bar
{
public:
	RulerCorner (Editor&);
	void configure_menu ();
	void set_globals (bool);

private:

	Editor&                    _editor;
	Group*                     _left;
	Group*                     _right;
	std::unique_ptr<Gtk::Menu> _menu;
};

/** What the track headers show ("Configure Track Header") */
struct HeaderConfig {
	bool volume, icons, numbers, record, freeze, alternatives, colors;
	static HeaderConfig& get ();
	void save () const;
};

/** Heads of the global tracks */
class GlobalHeads : public Area
{
public:
	GlobalHeads (Editor&);

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);

private:
	int     add_at (double, double) const;
	Editor& _editor;
	int     _hover;
};

/** Head of the movie track */
class MovieHead : public Area
{
public:
	MovieHead ();

protected:
	void paint (cairo_t*, double, double);
};

/** Ruler with the cycle strip, and the global tracks below it */
class Ruler : public ArdourCanvas::Item, public ARDOUR::SessionHandlePtr
{
public:
	Ruler (ArdourCanvas::Item* parent, Editor&);

	enum Row { Cycle, Numbers, Arrangement, Marker, TempoRow, Signature, Chord };

	static double row_top (Row);
	static double row_height (Row);
	static double globals_height ();

	void   set_globals (bool);
	bool   globals () const { return _globals; }
	double height () const;

	void render (ArdourCanvas::Rect const&, Cairo::RefPtr<Cairo::Context>) const;
	void compute_bounding_box () const;

	void set_session (ARDOUR::Session*);
	void add_to (Row);
	/** redraws when something that is shown has changed */
	void poll ();
	/** redraws the handle, there and where it was. Before the playhead moves */
	void playhead_moves (samplepos_t to);

private:
	struct Block {
		double            x0, x1; /* timeline pixels */
		std::string       name;
		Color             color;
		ARDOUR::Location* loc;
		int               index;
	};

	bool   event (GdkEvent*);
	bool   cycle_event (GdkEvent*);
	bool   globals_event (GdkEvent*, Row);
	double x_of (Temporal::timepos_t const&) const;
	Row    row_at (double y) const;
	std::vector<Block> blocks (Row) const;
	Temporal::timepos_t time_at (double x, bool snap, guint state) const;
	double event_x (GdkEvent*) const;
	void   rename (Block const&, Row, GdkEvent*);
	void   paint_marker (cairo_t*, Block const&, double x0, double x1, double a, double b, double y, double h, bool over) const;
	bool   strip_event (GdkEvent*);
	void   context (Block const*, Row, Temporal::timepos_t const&);
	void   load_chords ();
	void   save_chords ();

	struct ChordMark {
		Temporal::Beats at;
		std::string     name;
	};

	Editor&                _editor;
	bool                   _globals;
	std::vector<ChordMark> _chords;
	size_t                 _hash;

	/* drag */
	enum { None, Create, Move, Start, End, MoveBlock, TempoDrag } _grab;
	bool                   _moved;
	double                 _grab_x, _grab_y;
	double                 _hover_x, _hover_y;
	Temporal::timepos_t    _from, _loop_a, _loop_b;
	ARDOUR::Location*      _grab_loc;
	double                 _grab_tempo;

	std::unique_ptr<Gtk::Menu> _menu;
};

/** Header of a track, bus or master */
class Header : public Area
{
public:
	Header (RouteTimeAxisView&);
	~Header ();
	void rename ();
	/** it is somewhere else, below the pointer: its place is empty */
	void set_away (bool);
	void paint_away (cairo_t* cr, double w, double h) { paint_all (cr, w, h); }

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_button_release_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);
	bool on_scroll_event (GdkEventScroll*);

private:
	enum Part { Nothing, Arrow, Icon, Mute, Solo, Rec, Input, AutoTrack, Name, Volume, Pan, AutoMode, AutoParam, Flex, FlexMode, Freeze, Alternatives };
	struct Box {
		double x, y, w, h;
		bool   has (double px, double py) const { return w > 0 && px >= x && px < x + w && py >= y && py < y + h; }
	};
	struct Layout {
		Box    number, arrow, icon, mute, solo, rec, input, name, volume, pan, track, mode, param, flex, flex_mode, freeze, alternatives;
		double icon_size, text_size;
	};

	void   paint_all (cairo_t*, double, double);
	Layout layout (double w, double h) const;
	Part   part_at (double x, double y) const;
	void   update ();
	int    place () const;
	void   update_meter ();
	void   set_volume (double);

	RouteTimeAxisView& _view;
	Part               _hover, _grab;
	PanKnob            _pan;
	double             _grab_x, _grab_value;
	int                _number;
	bool                _first = false; ///< the first track inside of its stack
	Every              _slow { .25 };
	Stopwatch          _clock;
	double             _level;
	size_t             _state;
	bool               _inside;
	bool               _has_takes, _restored;
	bool               _silent = false;
	bool               _away = false;
	bool               _auto = false; ///< the automation is shown
	bool               _flex = false; ///< Flex is shown, and it is an audio track
	StackLane*         _lane; ///< belongs to the canvas
	sigc::connection   _timer, _meter_timer;
};

/** Header of an automation lane */
class AutomationHeader : public Area
{
public:
	AutomationHeader (AutomationTimeAxisView&);
	~AutomationHeader ();

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);

private:
	void update ();

	AutomationTimeAxisView& _view;
	int                     _hover;
	std::string             _shown;
	sigc::connection        _timer;
};

/** samples in a quarter note at the playhead */
double quarter_samples (ARDOUR::Session*);

} // namespace Logic
