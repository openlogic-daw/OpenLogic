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
#include "evoral/Parameter.h"

#include "temporal/beats.h"
#include "temporal/timeline.h"

#include "ardour/types.h"

#include "logic_widgets.h"

namespace ARDOUR {
	class AudioRegion;
	class AutomationControl;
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
	Skin skin () const { return NoSkin; }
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

	/* logic_note_tools.cc: on the selected notes, or on all if there are none */
	void scale_length (double);
	void set_length (double beats);
	void trim_to_playhead (bool start);
	void force_legato (bool to_selected, bool overlap);
	void remove_overlaps (int what);
	void split_at_playhead ();
	void split_in (int parts);
	void join_notes ();
	void repeat_notes (int times);
	void move_to_playhead ();
	void nudge_notes (double beats);
	void nudge_length (double beats);
	void rotate_notes (double beats);
	void stretch_notes (double from, double to, double new_from, double new_to);
	void delete_events (int what);
	void pedal_to_length ();
	void select_overlapped ();
	enum Like { SameName, SamePitch, SameChannel, Highest, Lowest, Following, FollowingPitch };
	void select_like (Like);
	/** the note that comes after the last selected one, or before the first */
	void select_beside (int by);
	void voices_to_channels ();
	void deselect () { select ([] (Note const&) { return false; }); }

	sigc::signal<void> Changed;

	virtual bool key (GdkEventKey*);

protected:
	std::shared_ptr<ARDOUR::MidiModel> model () const;
	ARDOUR::Session*                   session () const;
	/** notes that sound in the region */
	std::vector<Note> notes () const;
	std::vector<Note> selected () const;
public:
	void transform (int what);
protected:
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
	struct Copy {
		Note   like;
		double at, length;
	};
	void edit_notes (std::string const& name, bool only_selected, std::function<bool (Note const&, double& at, double& length, int& pitch)>, std::vector<Copy> const& more = std::vector<Copy> ());
	void split_notes (std::function<std::vector<double> (double at, double length)>);
	/** before the notes are compared */
	virtual void sync () {}
	/** what else has to be painted again when it changes */
	virtual void mix_state (size_t&) {}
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

protected:
	void frame ();

private:

	double           _line; ///< the last playhead_x ()
	sigc::connection _frame_timer;
};

/** Keys, grid and note inspector */
class NoteGrid : public MidiEditor
{
public:
	enum Tool { Pointer, Pencil, Eraser, Brush, Velocity, Finger, Scissors, Glue, QuantizeTool, Zoom, AutomationSelect };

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
	enum Snap { SnapSmart, SnapBar, SnapBeat, SnapDivision, SnapNone, SnapTicks, SnapFrames, SnapQuantize, SnapValue };
	void set_snap (Snap s, double value = 0) { _snap = s; _snap_value = value; }
	double snap_value () const { return _snap_value; }
	void set_absolute (bool yn) { _absolute = yn; }
	bool absolute () const { return _absolute; }

	enum NoteColor { RegionColors, VelocityColors, ChannelColors };
	void set_colors (NoteColor c) { _colors = c; queue_draw (); }
	NoteColor note_colors () const { return _colors; }
	void color_items (Gtk::Menu&);
	/** options of the menu View and buttons */
	bool _labels = false, _time_ruler = false, _inspector = true, _handles = false, _lane = false, _auto_zoom = false;
	int  _drums = -1; ///< names of drums on the keys; -1: if the track is of drums
	bool drum_names () const;
	void changed_options () { _center = false; queue_draw (); }
	void show_lane ();
	void fit ();
	double nudge () const { return _nudge; }
	void set_nudge (double b) { _nudge = b; }
	double key_height () const { return key_h; }
	void   set_key_height (double);
	void   reset_zoom () { key_h = 16; _z = 96; _center = true; Changed (); queue_draw (); }
	void   undo_quantize ();
	Snap snap_to () const { return _snap; }
	void set_scroll (bool yn) { _scroll = yn; }
	bool scroll_in_play () const { return _scroll; }
	void copy_selected ();
	void cut_selected ();
	void paste (bool replace = false);
	void nudge_items (Gtk::Menu&);
	static bool can_paste () { return !_clipboard.empty (); }

	/** the first note of an empty track has made a region */
	sigc::signal<void, std::shared_ptr<ARDOUR::MidiRegion>, std::shared_ptr<ARDOUR::MidiTrack> > Created;

	void set_scale_quantize (bool yn) { _in_scale = yn; }
	bool scale_quantize () const { return _in_scale; }

	bool key (GdkEventKey*);

	/** Collapse Mode: only the keys that have notes */
	void set_collapse (bool);
	bool collapsed () const { return _collapse; }

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_button_release_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);
	bool on_scroll_event (GdkEventScroll*);
	void mix_state (size_t&);
	void   follow ();
	double playhead_x () const;

private:
	enum Grab { Nothing, Move, Resize, Draw, Rubber, Strength, Swing, VelocitySlider, VelocityTool, HBar, VBar, Keys, Erase, Paint, Locate, HandleLeft, HandleRight, VelocityLane, ZoomBox, VelocityLine, LanePoints, LanePencil, LaneErase, LaneRubber, LaneEdge, LaneValue };
	double _last_x = 0, _last_y = 0; ///< of the brush

	double key_h = 16, ins_w = 230;
	/* rows of the note inspector */
	static constexpr double y_quant = 90, y_strength = 123, y_swing = 162, y_velocity = 213;

	void   run_quantize ();
	double grid_x () const { return ins_w + 46; }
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
	void   move_playhead (bool done);
	samplepos_t playhead_target () const;
	void   commit ();
	void   quantize_menu ();
	void   erase_at (double x, double y);
	void   paint_at (double x, double y);
	void   snap_to_scale ();
	void   add_keys (int low, int high);
	void   note_menu (Note const&, guint32 time);
	void   select_same_color ();
	double velocity_y (int) const;
	Note   velocity_at (double x, double y) const;
	bool   handles_at (double& a, double& b) const;
	void   paint_handles (cairo_t*, double h);
	double snap_beats () const;
	double bottom () const { return design_height () - lane_height (); }
	Color  note_color (Note const&, int velocity, bool selected, bool edge, double alpha = 1) const;
	double snapped_move (double from, double by) const;

	double _z, _sx, _sy;
	Tool   _tool;
	bool   _catch, _in_scale, _center, _scroll;
	bool   _absolute = false;
	double _snap_value = 0, _nudge = .25;
	NoteColor _colors = VelocityColors;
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

	int    _key     = -1; ///< the last one that was pressed
	double _key_dot = 0;  ///< how much its dot is seen
	/** the tag of the note that is dragged */
	struct TagRow {
		std::string name, value, by;
		bool        changed;
	};
	static constexpr double tag_w = 208;
	TagRow _tag[3];
	double _tag_alpha = 0, _tag_x = 0, _tag_tip = 0, _tag_below = 0;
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

	/* logic_lane.cc: Automation/MIDI, below the notes */
	struct LanePoint {
		double at, value; ///< beats from the start of the region
		bool   selected = false;
		int    bank     = 0; ///< of a program change
		LanePoint (double a = 0, double v = 0) : at (a), value (v) {}
	};
	struct TrackParam {
		std::string                                group, name;
		std::shared_ptr<ARDOUR::AutomationControl> control;
	};
	/** another parameter of the region, behind the one that is edited */
	struct Ghost {
		Color                                   color;
		bool                                    stepped;
		std::vector<std::pair<double, double> > points; ///< the height is from 0 to 1
	};
	enum LanePart { PartNone, PartPower, PartMode, PartNext, PartParam, PartValue };

	double            lane_height () const;
	int               lane_channel () const;
	Evoral::Parameter lane_param () const;
	bool              lane_velocity () const;
	bool              lane_has_points () const;
	std::shared_ptr<ARDOUR::AutomationControl> lane_control (bool create = false) const;
	Color             lane_color () const;
	std::string       lane_name () const;
	bool              in_lane (Note const&) const;
	double            lane_place (double value) const;
	double            lane_value (double place) const;
	double            lane_top () const;
	double            lane_y (double place) const;
	double            lane_place_at (double y) const;
	std::string       lane_text (double value, bool full) const;
	double            lane_origin () const;
	bool              in_region (double) const;
	double            lane_beat (double) const;
	std::vector<LanePoint>         read_points () const;
	std::vector<Evoral::Parameter> used_midi () const;
	std::vector<TrackParam>        track_params () const;
	size_t read_lane ();
	void   reset_lane ();
	void   write_points (std::string const& name);
	void   add_anchor ();
	bool   bypassed () const;
	void   toggle_bypass ();
	void   paint_lane (cairo_t*, double w);
	void   paint_lane_panel (cairo_t*);
	void   paint_points (cairo_t*, double w);
	void   paint_lane_tag (cairo_t*, double w);
	int    lane_part (double x, double y) const;
	void   show_midi_param (int type, int id, int channel);
	void   show_track_param (std::string const& name, std::shared_ptr<ARDOUR::AutomationControl>);
	void   lane_menu ();
	void   lane_context (guint32 time);
	void   next_param ();
	bool   lane_grabbed () const;
	int    shown_velocity (Note const&) const;
	int    point_at (double x, double y) const;
	int    segment_at (double x, double y) const;
	double line_place (double beat) const;
	void   tag_lane (double beat, std::string const& value, Note const& = Note ());
	void   press_lane (GdkEventButton*, double x, double y);
	void   drag_lane ();
	void   release_lane ();
	bool   any_point () const;
	void   delete_points ();
	void   copy_points ();
	void   paste_points (bool replace, bool in_place);
	void   select_all_points (double from, double to);
	bool   lane_key (GdkEventKey*);

	double _lane_h       = 190;
	bool   _on_track     = false; ///< the automation of the track, not that of the region
	bool   _in_lane      = false; ///< the last click was there
	int    _lane_type    = ARDOUR::MidiVelocityAutomation, _lane_id = 0; ///< 0: Display Off
	int    _lane_channel = 0; ///< -1: any
	std::weak_ptr<ARDOUR::AutomationControl> _track_control;
	std::weak_ptr<ARDOUR::MidiTrack>         _lane_track; ///< that of _track_control
	std::string                              _track_name;
	std::vector<LanePoint>                   _points, _before_points;
	std::vector<Ghost>                       _ghosts;
	std::vector<std::pair<double, double> >  _stroke; ///< of the pencil: beats, and 0 to 1
	std::vector<TagRow>                      _lane_tag;
	double                                   _tag_line   = -1;
	int                                      _held_point = -1; ///< -1: a piece of the line
	bool                                     _loose      = false; ///< what is moved was not selected before
	static std::vector<LanePoint>            _point_clipboard;
	static double                            _point_clipboard_at;

	/* Collapse Mode */
	void refresh_rows ();
	int  n_rows () const;
	int  row_of (int pitch) const;
	int  pitch_of_row (int) const;
	bool             _collapse     = false;
	double           _key_h_before = 16;
	std::vector<int> _rows; ///< its keys, from the highest. Empty: all
	double           _iy = 0; ///< how far the inspector is scrolled
};

/** Humanize, Reversed, Crescendo... of the menu MIDI Transform */
void midi_transform_items (Gtk::Menu&, MidiEditor&);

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
	void snap_items (Gtk::Menu&);

	Editor&                    _editor;
	Bar                        _bar;
	NoteGrid                   _grid;
	Group *                    _menus, *_lanes, *_catch, *_tools, *_snap, *_view, *_more;
	Slider*                    _vzoom;
	Slider*                    _zoom;
	std::unique_ptr<Gtk::Menu> _menu;
};

/** Rows of steps, stored as the notes of the region. What a note can not say
 * (repeats, chance, the length of each row...) is kept beside, see _hash */
class StepGrid : public MidiEditor
{
public:
	StepGrid (Editor&);

	/** what can be set for each step */
	enum Lane { Vel, Gate, Tie, Pitch, Octave, Loop, Repeat, Chance, Offset, Rate, Skip, n_lanes };
	struct LaneInfo {
		char const* name;
		int         lo, hi, usual;
		double      per_pixel;
	};
	static LaneInfo const lanes[];
	static char const*    rate_name (int);
	static const int      n_rates = 27;

	void set_region (std::shared_ptr<ARDOUR::MidiRegion>, std::shared_ptr<ARDOUR::MidiTrack>);
	void set_mode (int m); ///< 0: on/off, or 1 + Lane
	int  mode () const { return _mode; }
	void set_steps (int);
	int  steps () const { return _steps; }
	void set_rate (int);
	int  rate () const { return _rate; }
	void add_row (int pitch);
	void add_row_menu ();
	void rate_menu (Gtk::Menu&, int now, bool pattern_too, std::function<void (int)>);
	void scale_menu (Gtk::Menu&);
	std::string scale_text () const;

	void edit_menu (Gtk::Menu&);
	void functions_menu (Gtk::Menu&);
	void view_menu (Gtk::Menu&);
	bool can_use (Lane) const;

	/** patterns repeat their steps along the region */
	static bool is_pattern (std::shared_ptr<ARDOUR::MidiRegion>);
	static void set_pattern (std::shared_ptr<ARDOUR::MidiRegion>, bool);

	bool key (GdkEventKey*);

	/** the mode, the length or the rate are others */
	sigc::signal<void> Setup;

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
		bool             mute = false, solo = false, open = false;
		int              rate = -1, start = 0, length = 0; ///< -1 and 0: those of the pattern
		std::vector<int> v[n_lanes];                       ///< Vel 0 is a step that is off
		std::vector<int> shown { Vel, Repeat, Pitch, Octave };
		int              now = -1; ///< the step that sounds
	};
	struct Place {
		int row = -1, lane = -1 /* the main one */, step = -1;
		bool operator== (Place const& o) const { return row == o.row && lane == o.lane && step == o.step; }
	};
	struct Sound {
		double at, length;
		int    pitch, velocity;
	};
	typedef std::pair<int, int> Cell; ///< row and step

	void   load ();
	void   from_notes ();
	size_t notes_hash () const;
	std::string as_text () const;
	bool   from_text (std::string const&);
	void   save ();
	void   store ();
	std::vector<Sound> sounds (Row const&, double end) const;
	double beats (int rate) const;
	double step_beats (Row const&, int step) const;
	int    row_length (Row const&) const;
	int    step_now (Row const&, double at) const;
	void   clear_lanes (Row&) const;
	bool   heard (Row const&) const;

	bool   place_at (double x, double y, Place&) const;
	double row_y (int) const;
	double row_height (Row const&) const;
	double all_height () const;
	double cell_x (int) const;
	double cell_w () const;
	void   paint_head (cairo_t*, int row, double y);
	void   paint_step (cairo_t*, Row const&, int row, int lane, int step, double y, double h);
	std::string value_text (Row const&, int lane, int step) const;
	int    part_at (double x) const;
	void   row_menu (int);
	void   lane_menu (int row, int lane);
	void   values_menu (Gtk::Menu&, std::function<void (int)>);
	void   randomize (Row&, int lane);
	void   reset (Row&, int lane);
	void   copy_steps ();
	void   paste_steps ();
	void   clear_picked ();
	void   repeat_step ();
	void   duplicate_row ();
	void   sort_rows (int by);
	void   change_row (std::function<void (Row&)>);
	void   change_all (std::function<void (Row&)>);
	void   save_template ();
	static std::string template_file ();

	std::vector<Row> _rows;
	int              _mode, _steps, _rate;
	int              _root = -1, _scale = 0;
	double           _sy, _row_h;
	int              _focus; ///< the row of the last click
	size_t           _hash;  ///< of the notes that the rows have made
	bool             _row_colors = true, _by_region = false, _falling = false;
	int              _sorted = -1;
	Place            _hover, _grab;
	int              _part; ///< of the head, below the pointer
	bool             _grab_on;
	int              _grab_last = 0;
	double           _grab_y;
	std::set<Cell>   _picked; ///< steps that change together
	std::vector<std::pair<Cell, int> > _grab_all;
	std::vector<Row> _clipboard;
	std::vector<std::pair<Cell, std::vector<int> > > _step_clipboard;
};

class StepSequencer : public Gtk::VBox
{
public:
	StepSequencer (Editor&);
	void set_region (std::shared_ptr<ARDOUR::MidiRegion>, std::shared_ptr<ARDOUR::MidiTrack>);
	void poll ();

private:
	class Info;
	void setup ();

	Bar                            _bar;
	StepGrid                       _grid;
	Info*                          _info;
	Group *                        _menus, *_modes, *_scale, *_length, *_add;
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
	Skin skin () const { return NoSkin; }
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
		std::function<void ()> run;  ///< empty: it is off
		int                    half; ///< -1: all of the height

		Button (std::string const& t, double x_, double w_, std::function<void ()> f, int h = -1) : text (t), x (x_), w (w_), run (f), half (h) {}
	};
	void analyse ();
	void save ();
	void change_tempo (double);
	void edit_menu ();
	void view_menu ();
	void signature_menu ();
	bool over (Button const&, double x, double y) const;

	Editor&                       _editor;
	std::weak_ptr<ARDOUR::Region> _region;
	double                        _bpm, _first;
	bool                          _analysed;
	std::vector<double>           _onsets; ///< seconds
	std::vector<float>            _peaks;
	std::vector<Button>           _buttons;
	int                           _hover;
	double                        _head; ///< x of the playhead
	double                        _tempo_x = 0;
	int                           _per_bar = 4, _note = 4;
	bool                          _changed = false, _transients = true, _grid = true;
	std::unique_ptr<Gtk::Menu>    _menu;
	sigc::connection              _timer;
};

} // namespace Logic
