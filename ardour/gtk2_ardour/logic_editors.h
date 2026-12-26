/*
 * OpenLogic - Piano Roll, Step Sequencer, Score and Smart Tempo
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <functional>
#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <ytkmm/box.h>
#include <ytkmm/menu.h>
#include <ytkmm/window.h>

#include "evoral/Note.h"

#include "temporal/beats.h"
#include "temporal/timeline.h"

#include "logic_widgets.h"

namespace ARDOUR {
	class AudioRegion;
	class MidiModel;
	class MidiRegion;
	class MidiTrack;
	class Region;
	class Session;
}

class Editor;

namespace Logic {

/** key press for the editor that was clicked last; true when it was used */
bool editor_key (GdkEventKey*);
/** a text field has the keyboard */
bool typing (Gtk::Window&);
/** another part of the window has been clicked */
void editor_unfocus ();

/** Common parts of the editors that work on the notes of a region */
class MidiEditor : public Area
{
public:
	typedef std::shared_ptr<Evoral::Note<Temporal::Beats> > Note;

	MidiEditor (Editor&);
	virtual ~MidiEditor ();

	virtual void set_region (std::shared_ptr<ARDOUR::MidiRegion>, std::shared_ptr<ARDOUR::MidiTrack>);
	/** redraws when the notes have changed */
	void poll ();

	void select_all ();
	void invert_selection ();
	/** the notes at the same place of their bars */
	void select_same_position ();
	void remove_selected ();
	void transpose (int);
	void humanize ();
	void set_velocity (std::vector<std::pair<Note, int> > const&);
	bool any_selected () const { return !_selected.empty (); }

	sigc::signal<void> Changed;

	virtual bool key (GdkEventKey*);

protected:
	std::shared_ptr<ARDOUR::MidiModel> model () const;
	ARDOUR::Session*                   session () const;
	/** notes that sound in the region */
	std::vector<Note> notes () const;
	std::vector<Note> selected () const;
	/** beats since the start of the region */
	double at (Note const&) const;
	double length_of (Note const&) const;
	double region_length () const;
	double region_position () const;
	Temporal::Beats source_beats (double) const;
	/** beats since the start of the region, or -1 */
	double playhead () const;
	/** the same, also out of the region */
	double head () const;
	Tones  colors () const;
	int    beats_per_bar () const;

	void audition (int pitch, int velocity);
	void stop_audition ();
	void take_keys ();
	void prune ();
	void select (std::function<bool (Note const&)> const&);
	/** before the notes are compared */
	virtual void sync () {}
	/** once per frame: what moves with the playhead */
	virtual void follow () {}
	/** where its line is painted, in design pixels; out of the view if there is none */
	virtual double playhead_x () const { return -1; }

	Editor&                            _editor;
	std::weak_ptr<ARDOUR::MidiRegion>  _region;
	std::weak_ptr<ARDOUR::MidiTrack>   _track;
	std::set<Note>                     _selected;
	int                                _sounding, _sounding_channel;
	size_t                             _state;
	std::unique_ptr<Gtk::Menu>         _menu;

private:
	void frame ();

	double           _line; ///< the last playhead_x ()
	sigc::connection _frame_timer;
};

/** Keys, grid and note inspector */
class NoteGrid : public MidiEditor
{
public:
	enum Tool { Pointer, Pencil, Eraser, Brush, Velocity };

	NoteGrid (Editor&);

	void set_region (std::shared_ptr<ARDOUR::MidiRegion>, std::shared_ptr<ARDOUR::MidiTrack>);
	/** scrolls to the notes of the region */
	void reveal ();
	void set_zoom (double); ///< pixels in a quarter note
	double zoom () const { return _z; }
	void set_tool (Tool);
	Tool tool () const { return _tool; }
	void set_catch (bool yn) { _catch = yn; }
	void quantize ();
	enum Snap { SnapSmart, SnapBar, SnapBeat, SnapDivision, SnapNone };
	void set_snap (Snap s) { _snap = s; }
	Snap snap_to () const { return _snap; }
	void set_scroll (bool yn) { _scroll = yn; }
	bool scroll_in_play () const { return _scroll; }
	void copy_selected ();
	void cut_selected ();
	void paste ();
	static bool can_paste () { return !_clipboard.empty (); }

	/** the first note of an empty track has made a region */
	sigc::signal<void, std::shared_ptr<ARDOUR::MidiRegion>, std::shared_ptr<ARDOUR::MidiTrack> > Created;

	void set_scale_quantize (bool yn) { _in_scale = yn; }
	bool scale_quantize () const { return _in_scale; }

	bool key (GdkEventKey*);

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_button_release_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);
	bool on_scroll_event (GdkEventScroll*);
	void   follow ();
	double playhead_x () const;

private:
	enum Grab { Nothing, Move, Resize, Draw, Rubber, Strength, Swing, VelocitySlider, VelocityTool, HBar, VBar, Keys, Erase, Paint, Locate };

	static constexpr double key_h = 16, ins_w = 230;
	/* rows of the note inspector */
	static constexpr double y_quant = 90, y_strength = 123, y_swing = 162, y_velocity = 213;

	void   run_quantize ();
	double grid_x () const { return 276; }
	double grid_y () const { return 40; }
	double view_w () const;
	double view_h () const;
	double low () const;
	double high () const;
	void   clamp ();
	double step () const;
	double grid () const;
	double shown_at (Note const&) const;
	double touched_at (Note const&) const;
	double quantized (double b) const;
	void   load_quantize ();
	void   save_quantize ();
	std::shared_ptr<ARDOUR::MidiRegion> make_room (double at, double end, bool& created);
	void   paint_inspector (cairo_t*, double h);
	void   paint_keys (cairo_t*, double h);
	void   paint_ruler (cairo_t*, double w);
	void   paint_bubble (cairo_t*, double w, double h);
	double snap (double) const;
	int    pitch_at (double y) const;
	double beat_at (double x) const;
	Note   note_at (double x, double y, bool* edge = 0) const;
	void   slider_to (double x);
	void   drag ();
	void   commit ();
	void   quantize_menu ();
	void   erase_at (double x, double y);
	void   paint_at (double x, double y);
	void   snap_to_scale ();

	double _z, _sx, _sy;
	Tool   _tool;
	bool   _catch, _in_scale, _center, _scroll;
	Snap   _snap;
	Elastic _ex, _ey;
	Stopwatch _clock;
	int    _q;
	double _strength, _swing;

	Grab   _grab;
	double _gx, _gy, _sx0, _sy0, _x, _y;
	double _db, _dl;
	int    _dn;
	bool   _moved, _copy;
	Note   _held;
	std::set<Note>                     _before;
	std::vector<std::pair<Note, int> > _velocities;
	double                             _new_at, _new_len;
	int                                _new_pitch, _new_velocity;
	std::vector<std::pair<double, int> > _painted;

	/** where a note was played, and where quantizing has put it */
	struct Touched {
		int64_t           played;
		std::vector<int64_t> results;
	};
	std::map<int, Touched> _touched;

	struct Copied {
		double at, length;
		int    pitch, velocity, channel;
	};
	static std::vector<Copied> _clipboard;
	static double              _clipboard_at;
};

class PianoRoll : public Gtk::VBox
{
public:
	PianoRoll (Editor&);
	void set_region (std::shared_ptr<ARDOUR::MidiRegion>, std::shared_ptr<ARDOUR::MidiTrack>);
	void reveal () { _grid.reveal (); }
	void poll ();

	sigc::signal<void> ToPattern;
	NoteGrid& grid () { return _grid; }

private:
	void edit_menu ();
	void functions_menu ();
	void view_menu ();
	void tool_menu ();
	void snap_menu ();

	Editor&                    _editor;
	Bar                        _bar;
	NoteGrid                   _grid;
	Group *                    _menus, *_catch, *_tools, *_snap;
	Slider*                    _zoom;
	std::unique_ptr<Gtk::Menu> _menu;
};

/** Rows of sixteen steps, stored as the notes of the region */
class StepGrid : public MidiEditor
{
public:
	StepGrid (Editor&);

	void set_region (std::shared_ptr<ARDOUR::MidiRegion>, std::shared_ptr<ARDOUR::MidiTrack>);
	void set_mode (int m) { _mode = m; queue_draw (); } ///< 0: on/off, 1: velocity, 2: tie
	void set_steps (int);
	int  steps () const { return _steps; }
	void add_row (int pitch);
	void add_row_menu ();

	/** patterns repeat their steps along the region */
	static bool is_pattern (std::shared_ptr<ARDOUR::MidiRegion>);
	static void set_pattern (std::shared_ptr<ARDOUR::MidiRegion>, bool);

	bool key (GdkEventKey*);

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_button_release_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);
	bool on_scroll_event (GdkEventScroll*);
	void sync ();
	void follow ();

private:
	struct Row {
		int              pitch;
		std::string      name;
		char const*      icon;
		Color            color;
		std::vector<int> steps; ///< velocities
		std::vector<int> ties;  ///< the note goes on in the next step
	};

	void   load ();
	void   save ();
	void   store (std::vector<Row>);
	std::vector<Row> some (std::set<int> const& which) const;
	bool   cell_at (double x, double y, int& row, int& step) const;
	double cell_x (int) const;
	double cell_w () const;

	std::vector<Row> _rows;
	int              _mode, _steps;
	int              _now = -1; ///< the step that sounds
	double           _sy;
	int              _grab_row, _grab_step, _hover_row, _hover_part;
	bool             _grab_on;
	double           _grab_y;
	int              _grab_v;
	std::set<std::pair<int, int> >                 _picked; ///< steps that change together
	std::vector<std::pair<std::pair<int, int>, int> > _grab_all;
	std::vector<Row>                               _clipboard;
};

class StepSequencer : public Gtk::VBox
{
public:
	StepSequencer (Editor&);
	void set_region (std::shared_ptr<ARDOUR::MidiRegion>, std::shared_ptr<ARDOUR::MidiTrack>);
	void poll ();

private:
	class Info;
	Bar                            _bar;
	StepGrid                       _grid;
	Info*                          _info;
	Group *                        _modes, *_length, *_add;
	std::unique_ptr<Gtk::Menu>     _menu;
};

/** Staves with the notes of the region */
class Score : public MidiEditor
{
public:
	Score (Editor&);
	void set_region (std::shared_ptr<ARDOUR::MidiRegion>, std::shared_ptr<ARDOUR::MidiTrack>);

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_button_release_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_scroll_event (GdkEventScroll*);
	double playhead_x () const;

private:
	struct Head {
		double x, y;
		Note   note;
	};
	struct Chord {
		double            at, value;
		std::vector<Note> notes;
		bool              tied;
	};

	int  sharps () const;
	void staff (cairo_t*, std::vector<Note> const&, bool bass, double y, double w);
	double x_of (double beat) const;

	double            _z, _sx;
	std::vector<Head> _heads;
	Note              _held;
	double            _grab_y;
	int               _dn;
};

/** Tempo that is heard in the region */
class SmartTempo : public Area
{
public:
	SmartTempo (Editor&);
	~SmartTempo ();
	void set_region (std::shared_ptr<ARDOUR::Region>);

	/** beats per minute of an audio region, 0 when there is none. @p first is the
	 * time in seconds of the first strong beat */
	static double detect (std::shared_ptr<ARDOUR::Region>, double* first = 0);

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);

private:
	void follow ();
	struct Button {
		std::string            text;
		double                 x, w;
		std::function<void ()> run;
	};
	void analyse ();

	Editor&                       _editor;
	std::weak_ptr<ARDOUR::Region> _region;
	double                        _bpm, _first;
	bool                          _analysed;
	std::vector<double>           _onsets; ///< seconds
	std::vector<float>            _peaks;
	std::vector<Button>           _buttons;
	int                           _hover;
	double                        _head; ///< x of the playhead
	sigc::connection              _timer;
};

} // namespace Logic
