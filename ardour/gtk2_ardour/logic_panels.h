/*
 * OpenLogic - inspector, editors and Smart Controls
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <ytkmm/adjustment.h>
#include <ytkmm/box.h>
#include <ytkmm/viewport.h>

#include "ardour/session_handle.h"

#include "temporal/timeline.h"

#include "logic_editors.h"
#include "logic_flex.h"
#include "logic_strip.h"
#include "logic_widgets.h"

namespace ARDOUR {
	class AudioRegion;
	class AutomationControl;
	class Region;
	class Route;
}

class Editor;
class RegionSelection;
class RouteTimeAxisView;

namespace Logic {

/** the track that counts as selected */
RouteTimeAxisView* selected_track (Editor&);
/** bars, beats, sixteenths and ticks */
std::string position_text (Temporal::timepos_t const&, bool length, Temporal::timepos_t const& from = Temporal::timepos_t ());

/** Region and Track sections of the inspector */
class Sections : public Area
{
public:
	Sections (Editor&);
	void poll ();

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_button_release_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);

private:
	enum Kind { Main, Sub, Check, Number, Choice, Fixed, IconRow, ColorRow };
	struct Row {
		Kind                         kind;
		double                       y, h;
		std::string                  title, value, unit;
		bool                         on;        ///< checked, or open
		bool*                        open;      ///< headers
		std::function<void ()>       click;     ///< check boxes and menus
		double                       lo, hi, v; ///< numbers
		std::function<void (double)> set;
		bool                         track = false; ///< of the track: no region is needed
		double                       step  = 1;
	};
	struct Box {
		double y, h;
	};

	void        build ();
	Row const*  row_at (double y) const;
	void        quantize_menu ();
	void        color_menu ();
	void        flex_rows (std::shared_ptr<ARDOUR::Route>, std::function<Row& (Kind, double, std::string const&, std::string const&)>);
	void        quantize ();
	void        for_audio (std::string const&, std::function<void (std::shared_ptr<ARDOUR::AudioRegion>)>);
	void        toggle_loop ();
	bool        looped () const;
	RegionSelection const& regions () const;

	Editor&                    _editor;
	std::vector<Row>           _rows;
	std::vector<Box>           _boxes;
	double                     _split; ///< y of the line between Region and Track
	bool                       _open_region, _open_general, _open_quantize, _open_fades, _open_details, _open_track;
	int                        _q;
	double                     _swing;
	int                        _hover, _grab;
	double                     _grab_y, _grab_value, _now;
	std::string                _shown;
	std::unique_ptr<Gtk::Menu> _menu;
};

class Inspector : public Gtk::Viewport, public ARDOUR::SessionHandlePtr
{
public:
	Inspector (Editor&);
	~Inspector ();

	void set_session (ARDOUR::Session*);
	std::shared_ptr<ARDOUR::Route> route () const { return _left.route (); }

private:
	void poll ();
	void show_help (std::string const&);
	bool wheel (GdkEventScroll*);

	Editor&          _editor;
	Gtk::Adjustment  _h, _v;
	Gtk::VBox        _box;
	Gtk::HBox        _channels;
	Painter          _help, _gap;
	Sections         _sections;
	Strip            _left, _right;
	std::string      _help_text;
	sigc::connection _timer;
};

/** Tabs on the top of the panels at the bottom */
class Tabs : public Area
{
public:
	Tabs ();
	void set_tabs (std::vector<std::string> const&, int active);
	int  active () const { return _active; }
	sigc::signal<void, int> Chosen;

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);

private:
	std::vector<double> widths () const;
	int                 at (double x) const;

	std::vector<std::string> _names;
	int                      _active, _hover;
};

/** Editors for the selected region */
class EditorsPanel : public Gtk::VBox, public ARDOUR::SessionHandlePtr
{
public:
	EditorsPanel (Editor&);
	~EditorsPanel ();

	void set_session (ARDOUR::Session*);
	void reveal () { _roll.reveal (); }
	bool in_piano_roll () const { return _mode != Empty && _page == Roll; }
	void show_piano_roll ();

private:
	enum Mode { Empty, Midi, Pattern, Audio };
	enum Page { Roll, Steps, Notation, Tempo, Wave };

	void poll ();
	void follow_wave ();
	void show_mode (Mode, int page = -1);
	void show_page (Page);
	void to_pattern ();
	void show_midi (std::shared_ptr<ARDOUR::MidiRegion>, std::shared_ptr<ARDOUR::MidiTrack>);
	std::vector<Page> pages () const;
	void paint_info (cairo_t*, double, double);
	void paint_wave (cairo_t*, double, double);
	void paint_empty (cairo_t*, double, double);
	bool wave_press (GdkEventButton*);
	bool wave_move (GdkEventMotion*);
	bool wave_release (GdkEventButton*);
	double wave_at (double px) const; ///< 0 to 1 in the region
	void set_anchor (std::shared_ptr<ARDOUR::Region>, double);

	Editor&                               _editor;
	Tabs                                  _tabs;
	Painter                               _info, _wave, _empty;
	FlexEditor                            _flex;
	PianoRoll                             _roll;
	StepSequencer                         _steps;
	Score                                 _score;
	SmartTempo                            _tempo;
	Mode                                  _mode;
	Page                                  _page;
	double                                _anchor = -1; ///< while it is dragged, 0 to 1
	std::weak_ptr<ARDOUR::Region>         _region;
	std::weak_ptr<ARDOUR::MidiTrack>      _track;
	std::vector<std::vector<float> >      _peaks;
	size_t                                _state;
	double                                _head; ///< x of the playhead in the waveform
	sigc::connection                      _timer, _wave_timer;
};

/** Knobs for the first plug-in of the selected track */
class SmartControls : public Gtk::VBox, public ARDOUR::SessionHandlePtr
{
public:
	SmartControls (Editor&);
	~SmartControls ();

	void set_session (ARDOUR::Session*);

private:
	class Knobs;
	Editor&          _editor;
	Tabs             _tabs;
	Knobs*           _knobs;
	sigc::connection _timer;
};

} // namespace Logic
