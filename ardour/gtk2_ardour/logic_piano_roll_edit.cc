/*
 * OpenLogic - Piano Roll: mouse, keys, clipboard and menus
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include <ydk/gdkkeysyms.h>

#include "ardour/audioregion.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/midi_source.h"
#include "ardour/midi_track.h"
#include "ardour/playlist.h"
#include "ardour/session.h"
#include "ardour/tempo.h"

#include "pbd/stateful_diff_command.h"

#include "editor.h"
#include "logic_editors.h"
#include "logic_menus.h"
#include "logic_notes.h"
#include "logic_panels.h"
#include "midi_time_axis.h"
#include "region_selection.h"
#include "region_view.h"
#include "selection.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

void
NoteGrid::slider_to (double x)
{
	const double t = limit ((x - 10) / 209, 0, 1);
	if (_grab == Strength) {
		_strength = rint (t * 100);
	} else if (_grab == Swing) {
		_swing = rint (1 + t * 98);
	} else {
		const int v = (int) rint (1 + t * 126);
		if (_velocities.empty ()) {
			_new_velocity = v;
		} else {
			double a = 0;
			for (auto const& p : _velocities) {
				a += (double) p.second / _velocities.size ();
			}
			_dn = v - (int) rint (a);
		}
	}
	queue_draw ();
}

void
NoteGrid::erase_at (double x, double y)
{
	if (Note n = note_at (x, y)) {
		_selected.clear ();
		_selected.insert (n);
		remove_selected ();
	}
}

void
NoteGrid::paint_at (double x, double y)
{
	const double g = step (), b = floor (beat_at (x) / g) * g;
	const int    p = pitch_at (y);
	if (b < 0 || b >= region_length ()) {
		return;
	}
	for (auto const& i : _painted) {
		if (fabs (i.first - b) < .001) {
			return;
		}
	}
	_painted.push_back ({ b, p });
	queue_draw ();
}

bool
NoteGrid::on_button_press_event (GdkEventButton* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale (), w = design_width (), h = design_height ();
	take_keys ();
	if (ev->type != GDK_BUTTON_PRESS && ev->type != GDK_2BUTTON_PRESS) {
		return true;
	}
	_gx = _x = x;
	_gy = _y = y;
	_sx0     = _sx;
	_sy0     = _sy;
	_db = _dl = 0;
	_dn       = 0;
	_moved = _copy = false;
	/* the second press of a double click comes while the first one still
	 * holds the note */
	_grab = Nothing;
	_held.reset ();

	if (ev->button == 1 && y > h - 11 && x > grid_x () && (high () - low ()) * _z > view_w ()) {
		_grab = HBar;
		return true;
	}
	_in_lane = _lane && y > bottom ();
	if (_lane && ev->button == 1 && fabs (y - bottom ()) < 4) {
		/* its edge changes its height */
		_grab = LaneEdge;
		return true;
	}
	if (_in_lane) {
		press_lane (ev, x, y);
		return true;
	}
	if (x < ins_w) {
		if (ev->button != 1 || y < 51) {
			return true;
		}
		const double y = ev->y / scale () + _iy;
		if (fabs (y - y_quant - 1) < 13) {
			if (x < 184) {
				quantize_menu ();
			} else {
				quantize ();
			}
		} else if (y > y_strength + 4 && y < y_strength + 28) {
			_grab = Strength;
			slider_to (x);
		} else if (y > y_swing + 4 && y < y_swing + 28) {
			_grab = Swing;
			slider_to (x);
		} else if (y > y_velocity + 4 && y < y_velocity + 28) {
			_velocities.clear ();
			for (auto const& n : selected ()) {
				_velocities.push_back ({ n, n->velocity () });
			}
			_grab = VelocitySlider;
			slider_to (x);
		}
		return true;
	}
	double ha, hb;
	if (_handles && ev->button == 1 && y < bottom () && y > grid_y () && handles_at (ha, hb)) {
		const double xa = grid_x () + ha * _z - _sx, xb = grid_x () + hb * _z - _sx;
		if ((x > xa - 9 && x < xa + 1) || (x > xb - 1 && x < xb + 9)) {
			_grab = x < xa + 1 ? HandleLeft : HandleRight;
			return true;
		}
	}
	if (ev->button == 1 && x > w - 11 && y > grid_y ()) {
		_grab = VBar;
		return true;
	}
	if (y < grid_y ()) {
		if (ev->button == 1 && x > grid_x () && session ()) {
			_grab = Locate;
			move_playhead (false);
		}
		return true;
	}
	if (x < grid_x ()) {
		if (ev->button == 1) {
			_grab = Keys;
			/* a key selects its notes, as in Logic, and none if it has none */
			if (!(ev->state & GDK_SHIFT_MASK)) {
				_selected.clear ();
			}
			_key = pitch_at (y);
			add_keys (_key, _key);
		}
		return true;
	}

	bool       edge = false;
	const Note n    = note_at (x, y, &edge);
	if (ev->button == 3 && n) {
		if (!_selected.count (n)) {
			_selected.clear ();
			_selected.insert (n);
			Changed ();
			queue_draw ();
		}
		note_menu (n, ev->time);
		return true;
	}
	if (ev->button == 3) {
		/* where there is no note */
		Gtk::Menu*   m = fresh (_menu);
		const double b = floor (beat_at (x) / step ()) * step ();
		const int    p = pitch_at (y);
		item (*m, _("Create Note"), [this, b, p] () {
			_grab      = Draw;
			_new_at    = std::max (0., b);
			_new_pitch = p;
			commit ();
			_grab = Nothing;
		}, b >= 0 && _track.lock () != 0);
		separator (*m);
		item (*m, _("Paste"), [this] () { paste (); }, can_paste () && model ());
		separator (*m);
		item (*m, _("Select All"), [this] () { select_all (); });
		item (*m, _("Select Overlapped Notes"), [this] () { select_overlapped (); });
		item (*m, _("Deselect All"), [this] () { deselect (); }, any_selected ());
		separator (*m);
		color_items (*m);
		separator (*m);
		check_item (*m, _("Scroll in Play"), _scroll, [this] () { _scroll = !_scroll; });
		m->popup (3, ev->time);
		return true;
	}
	if (ev->button != 1) {
		return true;
	}

	const Tool tool = ev->state & GDK_CONTROL_MASK ? Pencil : _tool;
	if (tool == Eraser) {
		_grab = Erase;
		erase_at (x, y);
		return true;
	}
	if (tool == Zoom) {
		if (ev->type == GDK_2BUTTON_PRESS) {
			fit ();
		} else {
			_grab = ZoomBox;
		}
		return true;
	}
	if (n && (tool == Scissors || tool == Glue || tool == QuantizeTool)) {
		if (ev->type != GDK_BUTTON_PRESS) {
			return true;
		}
		if (!_selected.count (n)) {
			if (tool != Glue) {
				_selected.clear ();
			}
			_selected.insert (n);
		}
		if (tool == Scissors) {
			const double c = snap (beat_at (x));
			split_notes ([c] (double, double) { return std::vector<double> (1, c); });
		} else if (tool == Glue) {
			/* with the next one of its key, if it is alone */
			if (_selected.size () == 1) {
				Note next;
				for (auto const& o : notes ()) {
					if (o->note () == n->note () && at (o) > at (n) && (!next || at (o) < at (next))) {
						next = o;
					}
				}
				if (next) {
					_selected.insert (next);
				}
			}
			join_notes ();
		} else {
			quantize ();
		}
		return true;
	}
	if (tool == Brush) {
		_grab = Paint;
		_painted.clear ();
		_last_x = x;
		_last_y = y;
		paint_at (x, y);
		return true;
	}
	if (n) {
		if (ev->type == GDK_2BUTTON_PRESS) {
			return true;
		}
		if (ev->state & GDK_SHIFT_MASK) {
			if (!_selected.erase (n)) {
				_selected.insert (n);
			}
			Changed ();
			queue_draw ();
			return true;
		}
		if (!_selected.count (n)) {
			_selected.clear ();
			_selected.insert (n);
			Changed ();
		}
		_held         = n;
		_new_len      = length_of (n);
		_new_velocity = n->velocity ();
		_grab         = tool == Velocity ? VelocityTool : edge || tool == Finger ? Resize : Move;
		if (_grab == VelocityTool) {
			_velocities.clear ();
			for (auto const& s : selected ()) {
				_velocities.push_back ({ s, s->velocity () });
			}
		}
		audition (n->note (), n->velocity ());
		queue_draw ();
		return true;
	}
	if ((tool == Pencil || ev->type == GDK_2BUTTON_PRESS) && _track.lock () && beat_at (x) >= (model () ? 0 : low ())) {
		/* like the last note that was edited */
		const double g = grid () > 0 ? std::min (1., grid ()) : 0;
		_grab      = Draw;
		_new_at    = std::max (0., g > 0 ? floor (beat_at (x) / g) * g : beat_at (x));
		_new_pitch = pitch_at (y);
		_dl        = _new_len;
		_selected.clear ();
		audition (_new_pitch, _new_velocity);
		queue_draw ();
		return true;
	}
	_grab = Rubber;
	if (!(ev->state & GDK_SHIFT_MASK)) {
		_selected.clear ();
	}
	_before = _selected;
	Changed ();
	queue_draw ();
	return true;
}

bool
NoteGrid::on_motion_notify_event (GdkEventMotion* ev)
{
	const double x = _x = ev->x / scale (), y = _y = ev->y / scale ();
	if (_grab == Nothing) {
		bool        edge = false;
		const Note  n    = note_at (x, y, &edge);
		GdkCursor*  c    = 0;
		if (_lane && fabs (y - bottom ()) < 4) {
			c = gdk_cursor_new (GDK_SB_V_DOUBLE_ARROW);
		} else if (_lane && y > bottom ()) {
			c = x > grid_x () && _tool == Pencil && (lane_velocity () || lane_has_points ()) ? gdk_cursor_new (GDK_PENCIL) : 0;
		} else if (x > grid_x () && y > grid_y ()) {
			c = n && edge ? gdk_cursor_new (GDK_SB_H_DOUBLE_ARROW) : !n && _tool == Pencil ? gdk_cursor_new (GDK_PENCIL) : 0;
		}
		if (get_window ()) {
			gdk_window_set_cursor (get_window ()->gobj (), c);
		}
		if (c) {
			gdk_cursor_unref (c);
		}
		queue_draw ();
		return false;
	}
	if (_moved || _grab == Keys || _grab == Locate || _grab == LaneValue || hypot (x - _gx, y - _gy) >= 3) {
		_copy = _grab == Move && (ev->state & GDK_MOD1_MASK);
		drag ();
	}
	return true;
}

/** where the line goes with the pointer: from line to line of the grid, as in
 * Logic. With Control and Shift, or without Snap, wherever it is */
samplepos_t
NoteGrid::playhead_target () const
{
	const samplepos_t s = timepos_t (Beats::from_double (std::max (0., region_position () + std::max (low (), beat_at (_x))))).samples ();
	int               x, y;
	Gdk::ModifierType keys = Gdk::ModifierType (0);
	if (Glib::RefPtr<Gdk::Window> w = const_cast<NoteGrid*> (this)->get_window ()) {
		w->get_pointer (x, y, keys);
	}
	const guint free = GDK_CONTROL_MASK | GDK_SHIFT_MASK;
	if (_snap == SnapNone || (guint (keys) & free) == free) {
		return s;
	}
	return _editor.logic_playhead_line (s, _snap == SnapSmart ? -1 : _snap == SnapBar ? 0 : grid (), _z);
}

void
NoteGrid::move_playhead (bool done)
{
	if (session ()) {
		_editor.logic_drag_playhead (playhead_target (), done);
		frame ();
	}
}

/** what is grabbed goes to the pointer */
void
NoteGrid::drag ()
{
	const double x = _x, y = _y;
	if (lane_grabbed () || _grab == LaneEdge || _grab == LaneValue) {
		drag_lane ();
		return;
	}
	if ((_grab == Move || _grab == Resize) && !_held) {
		return;
	}
	switch (_grab) {
		case Nothing:
			return;
		case Move: {
			_moved = true;
			double low = 1e9;
			int    top = 0, bottom = 127;
			for (auto const& n : _selected) {
				low    = std::min (low, at (n));
				top    = std::max<int> (top, n->note ());
				bottom = std::min<int> (bottom, n->note ());
			}
			_db         = std::max (snapped_move (at (_held), (x - _gx) / _z), -low);
			/* by rows: in Collapse Mode, to the next key that is used */
			const int row = row_of (_held->note ()) + (int) rint ((y - _gy) / key_h);
			const int to  = _rows.empty () ? 127 - row : pitch_of_row (row);
			const int d   = (int) limit (to - _held->note (), -bottom, 127 - top);
			if (d != _dn) {
				_dn = d;
				audition (_held->note () + _dn, _held->velocity ());
			}
			break;
		}
		case Resize:
			_moved = true;
			_dl    = std::max (snapped_move (at (_held) + length_of (_held), (x - _gx) / _z), .0625 - length_of (_held));
			break;
		case Draw:
			_moved   = true;
			_new_len = std::max (grid () > 0 ? std::min (1., grid ()) : .0625, snap (_dl + (x - _gx) / _z));
			break;
		case HandleLeft:
		case HandleRight: {
			double a, b;
			if (handles_at (a, b)) {
				_moved = true;
				_db    = snapped_move (_grab == HandleLeft ? a : b, (x - _gx) / _z);
				_db    = _grab == HandleLeft ? limit (_db, -a, b - a - .0625) : std::max (_db, a - b + .0625);
			}
			break;
		}
		case ZoomBox:
			_moved = true;
			break;
		case Rubber: {
			_moved    = true;
			_selected = _before;
			const double a = std::min (_gx, x), b = std::max (_gx, x), t = std::min (_gy, y), u = std::max (_gy, y);
			for (auto const& n : notes ()) {
				const double nx = at (n) * _z - _sx + grid_x (), ny = row_of (n->note ()) * key_h - _sy + grid_y ();
				if (nx < b && nx + length_of (n) * _z > a && ny < u && ny + key_h > t) {
					_selected.insert (n);
				}
			}
			break;
		}
		case Strength:
		case Swing:
		case VelocitySlider:
			_moved = true;
			slider_to (x);
			break;
		case VelocityTool:
			_moved = true;
			_dn    = (int) rint (_gy - y);
			break;
		case HBar:
			_moved = true;
			_sx    = _sx0 + (x - _gx) * (high () - low ()) * _z / view_w ();
			break;
		case VBar:
			_moved = true;
			_sy    = _sy0 + (y - _gy) * n_rows () * key_h / view_h ();
			break;
		case Keys:
			if (pitch_at (y) != _key) {
				/* a quick pointer jumps over some keys */
				const int was = _key;
				_key          = pitch_at (y);
				add_keys (was < _key ? was + 1 : _key, was < _key ? _key : was - 1);
			}
			return;
		case Erase:
			erase_at (x, y);
			break;
		case Paint: {
			/* a quick pointer jumps over some cells */
			const double from = _last_x, up = _last_y;
			const int    n    = std::max (1, (int) ceil (std::max (fabs (x - from), fabs (y - up)) / 4));
			for (int i = 1; i <= n; ++i) {
				paint_at (from + (x - from) * i / n, up + (y - up) * i / n);
			}
			_last_x = x;
			_last_y = y;
		}
			break;
		case Locate:
			move_playhead (false);
			return;
		default:
			break;
	}
	queue_draw ();
}

void
NoteGrid::commit ()
{
	std::shared_ptr<MidiModel> m = model ();
	if (!session ()) {
		return;
	}
	typedef MidiModel::NoteDiffCommand Diff;

	if (_grab == Draw && (!m || _new_at + _new_len > region_length () + .001)) {
		/* the region appears, or gets longer, with the note: one step to undo */
		bool   created = false;
		double b       = _new_at;
		_editor.begin_reversible_command (_("add note"));
		std::shared_ptr<MidiRegion> r = make_room (b, b + _new_len, created);
		if (r && r->model ()) {
			m           = r->model ();
			const double p = region_position ();
			if (created) {
				b -= DoubleableBeats (r->position ().beats ()).to_double () - p;
			}
			Diff* c = m->new_note_diff_command (_("add note"));
			Note  n (new Evoral::Note<Beats> (0, r->start ().beats () + Beats::from_double (std::max (0., b)), Beats::from_double (_new_len), _new_pitch, _new_velocity));
			c->add (n);
			m->apply_diff_command_as_subcommand (*session (), c);
			_editor.commit_reversible_command ();
			if (created) {
				const double x = _sx, y = _sy;
				Created (r, _track.lock ()); /* EMIT SIGNAL */
				_sx     = x - (region_position () - p) * _z;
				_sy     = y;
				_center = false;
			}
			_selected.clear ();
			_selected.insert (n);
		} else {
			_editor.abort_reversible_command ();
		}
		return;
	}
	if (!m) {
		return;
	}
	const std::vector<Note> s = selected ();

	if (_grab == ZoomBox) {
		if (_moved && fabs (_x - _gx) > 8 && fabs (_y - _gy) > 8) {
			const double a = beat_at (std::min (_x, _gx)), b = beat_at (std::max (_x, _gx));
			const int    hi = pitch_at (std::min (_y, _gy)), lo = pitch_at (std::max (_y, _gy));
			_z    = limit (view_w () / std::max (.1, b - a), 24, 260);
			key_h = rint (limit (view_h () / (row_of (lo) - row_of (hi) + 1), 8, 32));
			_sx   = a * _z;
			_sy   = row_of (hi) * key_h;
			clamp ();
		}
		return;
	}
	if ((_grab == HandleLeft || _grab == HandleRight) && _moved && _db) {
		double a, b;
		if (handles_at (a, b)) {
			stretch_notes (a, b, a + (_grab == HandleLeft ? _db : 0), b + (_grab == HandleRight ? _db : 0));
		}
		return;
	}
	if (_grab == Strength || _grab == Swing) {
		if (_q) {
			run_quantize ();
		} else {
			save_quantize ();
		}
	} else if (_grab == Draw || !_painted.empty ()) {
		if (_grab != Draw) {
			for (auto const& n : notes ()) {
				for (auto const& p : _painted) {
					if (n->note () == p.second && fabs (at (n) - p.first) < .001) {
						_painted.erase (std::find (_painted.begin (), _painted.end (), p));
						break;
					}
				}
			}
		} else {
			_painted.assign (1, { _new_at, _new_pitch });
		}
		Diff* c = m->new_note_diff_command (_("add note"));
		_selected.clear ();
		for (auto const& p : _painted) {
			Note n (new Evoral::Note<Beats> (0, source_beats (p.first), Beats::from_double (_grab == Draw ? _new_len : step ()), p.second, _new_velocity));
			c->add (n);
			_selected.insert (n);
		}
		_painted.clear ();
		m->apply_diff_command_as_commit (*session (), c);
	} else if (_grab == Move && _moved && (_db || _dn)) {
		Diff* c = m->new_note_diff_command (_copy ? _("copy notes") : _("move notes"));
		if (_copy) {
			_selected.clear ();
		}
		for (auto const& n : s) {
			const Beats t = source_beats (at (n) + _db);
			if (_copy) {
				Note k (new Evoral::Note<Beats> (n->channel (), t, n->length (), n->note () + _dn, n->velocity ()));
				c->add (k);
				_selected.insert (k);
			} else {
				if (_db) {
					c->change (n, Diff::StartTime, t);
				}
				if (_dn) {
					c->change (n, Diff::NoteNumber, (uint8_t) (n->note () + _dn));
				}
			}
		}
		m->apply_diff_command_as_commit (*session (), c);
	} else if (_grab == Resize && _moved && _dl) {
		Diff* c = m->new_note_diff_command (_("change note length"));
		for (auto const& n : s) {
			c->change (n, Diff::Length, Beats::from_double (std::max (.0625, length_of (n) + _dl)));
		}
		_new_len = std::max (.0625, length_of (_held) + _dl);
		m->apply_diff_command_as_commit (*session (), c);
	} else if ((_grab == VelocitySlider || _grab == VelocityTool || _grab == VelocityLane) && _dn && !_velocities.empty ()) {
		for (auto& p : _velocities) {
			p.second += _dn;
		}
		set_velocity (_velocities);
	}
}

/** the region for a note between two places in beats: the one that is there made
 * longer, or a new one from the start of the bar */
std::shared_ptr<MidiRegion>
NoteGrid::make_room (double at, double end, bool& created)
{
	std::shared_ptr<MidiRegion> r   = _region.lock ();
	std::shared_ptr<MidiTrack>  t   = _track.lock ();
	const double                pos = region_position (), bar = beats_per_bar ();
	if (!t || !t->playlist ()) {
		return r;
	}
	const double first = floor ((pos + at) / bar) * bar, last = ceil ((pos + end) / bar - 1e-6) * bar;
	if (r) {
		/* not over the next region */
		for (auto const& o : held (t->playlist ()->region_list ())) {
			const double p = DoubleableBeats (o->position ().beats ()).to_double ();
			if (o != r && p >= pos + region_length () - .001 && p < last) {
				if (p <= pos + at) {
					return std::shared_ptr<MidiRegion> ();
				}
			}
		}
		r->clear_changes ();
		r->set_length (timecnt_t (Beats::from_double (last - pos), r->position ()));
		session ()->add_command (new StatefulDiffCommand (r));
		return r;
	}
	MidiTimeAxisView* v = dynamic_cast<MidiTimeAxisView*> (_editor.time_axis_view_from_stripable (t));
	if (!v) {
		return r;
	}
	const timepos_t p (Beats::from_double (first));
	r       = v->add_region (p, timecnt_t (Beats::from_double (std::max (bar, last - first)), p), false);
	created = r != 0;
	if (r) {
		std::static_pointer_cast<Region> (r)->set_name (t->name ());
	}
	if (r && !r->model ()) {
		Source::WriterLock lm (r->midi_source (0)->mutex ());
		r->midi_source (0)->load_model (lm);
	}
	return r;
}

/** the notes of these keys are added to the selection, and the last key sounds */
void
NoteGrid::add_keys (int low, int high)
{
	_key_dot = 1;
	audition (_key, 100);
	for (auto const& n : notes ()) {
		if (n->note () >= low && n->note () <= high) {
			_selected.insert (n);
		}
	}
	Changed ();
	queue_draw ();
}

/* ---- the menu of a note ---- */

void
NoteGrid::nudge_items (Gtk::Menu& m)
{
	static struct { char const* name; double beats; } const all[] = { { "1/1 Note", 4 }, { "1/2 Note", 2 }, { "1/4 Note", 1 }, { "1/8 Note", .5 }, { "1/16 Note", .25 }, { "1/32 Note", .125 }, { "1/64 Note", .0625 } };
	check_item (m, _("Tick"), _nudge < .01, [this] () { set_nudge (1 / 960.); });
	for (auto const& i : all) {
		const double b = i.beats;
		check_item (m, _(i.name), _nudge == b, [this, b] () { set_nudge (b); });
	}
}

void
NoteGrid::note_menu (Note const& n, guint32 time)
{
	Gtk::Menu* m = fresh (_menu);
	item (*m, _("Define as Default Note"), [this, n] () {
		_new_len      = length_of (n);
		_new_velocity = n->velocity ();
		queue_draw ();
	});
	separator (*m);
	item (*m, _("Cut"), [this] () { cut_selected (); });
	item (*m, _("Copy"), [this] () { copy_selected (); });
	item (*m, _("Paste"), [this] () { paste (); }, can_paste ());
	item (*m, _("Paste and Replace"), [this] () { paste (true); }, can_paste ());
	item (*m, _("Delete"), [this] () { remove_selected (); });
	separator (*m);
	item (*m, _("Invert Selection"), [this] () { invert_selection (); });
	item (*m, _("Select All Following"), [this] () { select_like (Following); });
	item (*m, _("Select All Following of Same Pitch"), [this] () { select_like (FollowingPitch); });
	item (*m, _("Select Equal Subpositions"), [this] () { select_same_position (); });
	item (*m, _("Select Same Pitch"), [this] () { select_like (SamePitch); });
	item (*m, _("Select Same Note Name"), [this] () { select_like (SameName); });
	item (*m, _("Select Same Color"), [this] () { select_same_color (); });
	separator (*m);
	item (*m, _("Trim Note Overlaps to Selected"), [this] () { remove_overlaps (0); });
	item (*m, _("Trim Note Overlaps to Following Notes"), [this] () { remove_overlaps (1); });
	item (*m, _("Trim Note Overlaps to Repeated Notes"), [this] () { remove_overlaps (2); });
	item (*m, _("Trim Note End to Selected (Force Legato)"), [this] () { force_legato (true, false); });
	item (*m, _("Trim Note End to Following Notes (Force Legato)"), [this] () { force_legato (false, false); });
	item (*m, _("Trim Note End to Following Notes (Keep Overlap)"), [this] () { force_legato (false, true); });
	separator (*m);
	item (*m, _("Nudge Position Left"), [this] () { nudge_notes (-_nudge); });
	item (*m, _("Nudge Position Right"), [this] () { nudge_notes (_nudge); });
	item (*m, _("Nudge Length Left"), [this] () { nudge_length (-_nudge); });
	item (*m, _("Nudge Length Right"), [this] () { nudge_length (_nudge); });
	nudge_items (*submenu (*m, _("Set Nudge Value To")));
	separator (*m);
	static struct { char const* name; int by; } const steps[] = { { N_("Transpose +12 Semitones"), 12 }, { N_("Transpose +1 Semitone"), 1 }, { N_("Transpose -1 Semitone"), -1 }, { N_("Transpose -12 Semitones"), -12 } };
	for (auto const& i : steps) {
		const int by = i.by;
		item (*m, _(i.name), [this, by] () { transpose (by); });
	}
	item (*m, _("Quantize Notes"), [this] () { quantize (); });
	item (*m, _("Humanize"), [this] () { humanize (); });
	separator (*m);
	color_items (*m);
	m->popup (3, time);
}

/** those that are painted like the selected ones */
void
NoteGrid::select_same_color ()
{
	if (_colors == RegionColors) {
		select_all ();
		return;
	}
	auto          of = [this] (Note const& n) { return _colors == ChannelColors ? (int) n->channel () : (int) n->velocity (); };
	std::set<int> all;
	for (auto const& n : selected ()) {
		all.insert (of (n));
	}
	select ([&] (Note const& n) { return all.count (of (n)) > 0; });
}

/* ---- clipboard ---- */

std::vector<NoteGrid::Copied> NoteGrid::_clipboard;
double                        NoteGrid::_clipboard_at = 0;

void
NoteGrid::copy_selected ()
{
	const std::vector<Note> s = selected ();
	if (s.empty ()) {
		return;
	}
	_clipboard.clear ();
	double first = 1e9;
	for (auto const& n : s) {
		first = std::min (first, at (n));
	}
	/* keeps its place in the beat */
	_clipboard_at = first - floor (first);
	for (auto const& n : s) {
		_clipboard.push_back ({ at (n) - first, length_of (n), n->note (), n->velocity (), n->channel () });
	}
}

void
NoteGrid::cut_selected ()
{
	copy_selected ();
	remove_selected ();
}

/** at the playhead. @p replace: the notes that begin where it goes are deleted */
void
NoteGrid::paste (bool replace)
{
	std::shared_ptr<MidiModel> m = model ();
	if (!m || _clipboard.empty () || !session ()) {
		return;
	}
	double b = head ();
	b        = b < 0 ? _clipboard_at : snap (b);

	double end = 0;
	for (auto const& k : _clipboard) {
		end = std::max (end, b + k.at + k.length);
	}
	_editor.begin_reversible_command (_("paste"));
	if (end > region_length () + .001) {
		/* the region gets longer, as when a note is drawn */
		bool created = false;
		if (!make_room (b, end, created)) {
			_editor.abort_reversible_command ();
			return;
		}
	}

	MidiModel::NoteDiffCommand* c = m->new_note_diff_command (_("paste"));
	std::set<Note>              s;
	if (replace) {
		for (auto const& n : notes ()) {
			if (at (n) > b - 1e-4 && at (n) < end - 1e-4) {
				c->remove (n);
			}
		}
	}
	for (auto const& k : _clipboard) {
		Note n (new Evoral::Note<Beats> (k.channel, source_beats (b + k.at), Beats::from_double (k.length), k.pitch, k.velocity));
		c->add (n);
		s.insert (n);
	}
	m->apply_diff_command_as_subcommand (*session (), c);
	_editor.commit_reversible_command ();
	_selected = s;
	Changed ();
	queue_draw ();
}

bool
NoteGrid::on_button_release_event (GdkEventButton*)
{
	if (_grab == Locate) {
		move_playhead (true);
	}
	commit ();
	release_lane ();
	stop_audition ();
	_grab  = Nothing;
	_moved = false;
	_velocities.clear ();
	_held.reset ();
	Changed ();
	queue_draw ();
	return true;
}

bool
NoteGrid::on_leave_notify_event (GdkEventCrossing*)
{
	if (_grab == Nothing) {
		_x = _y = -1;
		queue_draw ();
	}
	return false;
}

bool
NoteGrid::on_scroll_event (GdkEventScroll* ev)
{
	const bool alt = ev->state & GDK_MOD1_MASK, shift = ev->state & GDK_SHIFT_MASK, ctrl = ev->state & GDK_CONTROL_MASK;
	const int  d   = ev->direction == GDK_SCROLL_UP || ev->direction == GDK_SCROLL_LEFT ? -1 : 1;
	if (ev->x / scale () < ins_w && ev->y / scale () < bottom () && !alt && !ctrl && !shift) {
		/* what the lane covers of the inspector */
		_iy = limit (_iy + d * 24, 0, 244 - bottom ());
		queue_draw ();
		return true;
	}
	if ((alt && shift) || ctrl) {
		/* zoom around the pointer */
		const double x = ev->x / scale () - grid_x (), b = (x + _sx) / _z;
		_z  = limit (_z * (d < 0 ? 1.12 : 1 / 1.12), 24, 260);
		_sx = b * _z - x;
		Changed ();
	} else if (shift || ev->direction == GDK_SCROLL_LEFT || ev->direction == GDK_SCROLL_RIGHT) {
		_ex.scroll (_sx, d * 60, low () * _z, high () * _z - view_w ());
	} else {
		_ey.scroll (_sy, d * 48, 0, std::max (0., n_rows () * key_h - view_h ()));
	}
	clamp ();
	queue_draw ();
	return true;
}

bool
NoteGrid::key (GdkEventKey* ev)
{
	if (lane_key (ev)) {
		return true;
	}
	if (MidiEditor::key (ev)) {
		return true;
	}
	if ((ev->state & GDK_CONTROL_MASK) && !(ev->state & GDK_MOD1_MASK)) {
		switch (gdk_keyval_to_lower (ev->keyval)) {
			case GDK_c:
			case GDK_x:
				if (!any_selected ()) {
					return false;
				}
				gdk_keyval_to_lower (ev->keyval) == GDK_c ? copy_selected () : cut_selected ();
				return true;
			case GDK_v:
				if (!can_paste () || !model ()) {
					return false;
				}
				paste ();
				return true;
			default:
				break;
		}
	}
	const bool ctrl = ev->state & GDK_CONTROL_MASK, shift = ev->state & GDK_SHIFT_MASK;
	switch (ev->keyval) {
		case GDK_backslash:
		case GDK_bar:
			shift ? force_legato (false, false) : remove_overlaps (1);
			return true;
		case GDK_bracketleft:
		case GDK_bracketright:
			if (ctrl) {
				trim_to_playhead (ev->keyval == GDK_bracketleft);
				return true;
			}
			break;
	}
	if ((ev->keyval == GDK_q || ev->keyval == GDK_Q) && !(ev->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK))) {
		quantize ();
		return true;
	}
	if ((ev->keyval == GDK_Left || ev->keyval == GDK_Right) && (ev->state & GDK_MOD1_MASK) && any_selected ()) {
		_grab  = Move;
		_moved = true;
		_db    = step () * (ev->keyval == GDK_Left ? -1 : 1);
		_dn    = 0;
		_copy  = false;
		commit ();
		_grab  = Nothing;
		_moved = false;
		return true;
	}
	return false;
}

/* the bar over the grid */

PianoRoll::PianoRoll (Editor& e)
	: _editor (e)
	, _bar (40, 12, 12, 9)
	, _grid (e)
{
	_bar.set_background (0x222222ff);
	_menus = _bar.add (new Group (Group::Segments));
	_menus->add_text (_("Edit"), "", sigc::mem_fun (*this, &PianoRoll::edit_menu), true);
	_menus->add_text (_("Functions"), "", sigc::mem_fun (*this, &PianoRoll::functions_menu), true);
	_menus->add_text (_("View"), "", sigc::mem_fun (*this, &PianoRoll::view_menu), true);
	_lanes = _bar.add (new Group (Group::Segments));
	_lanes->add ("", _("Collapse Mode\nShows only the keys that have notes."), [this] () {
		_grid.set_collapse (!_grid.collapsed ());
		_lanes->set_active (0, _grid.collapsed ());
	}, 0xc96a12ff);
	_lanes->set_painter (0, [] (cairo_t* cr, double x, double y, double size, Color fg) {
		/* two arrows that go to a line */
		const double m = x + size / 2, c = y + size / 2, a = size * .17;
		set_color (cr, fg);
		cairo_set_line_width (cr, 1.3);
		cairo_new_path (cr);
		cairo_move_to (cr, x + size * .12, c);
		cairo_line_to (cr, x + size * .88, c);
		for (int s : { -1, 1 }) {
			cairo_move_to (cr, m - a, c + s * size * .4);
			cairo_line_to (cr, m, c + s * size * .2);
			cairo_line_to (cr, m + a, c + s * size * .4);
		}
		cairo_stroke (cr);
	});
	_lanes->add ("automatizacion", _("Automation/MIDI\nShows and edits the velocities, the controllers and the automation below the notes."), [this] () {
		_grid._lane = !_grid._lane;
		_lanes->set_active (1, _grid._lane);
		_grid.show_lane ();
	}, c_on);
	_catch = _bar.add (new Group (Group::Segments));
	_catch->add ("catch", _("Catch Playhead"), [this] () {
		_catch->set_active (0, !_catch->get_active (0));
		_grid.set_catch (_catch->get_active (0));
	}, c_on);
	_catch->set_active (0, true);
	_bar.add_space ();
	_tools = _bar.add (new Group (Group::Segments));
	_tools->add ("puntero", _("Left-click Tool|Pointer, Pencil, or Eraser."), sigc::mem_fun (*this, &PianoRoll::tool_menu));
	_tools->set_arrow (0, true);
	_bar.add_space ();
	_view = _bar.add (new Group (Group::Segments));
	_view->add ("autoh", _("Auto Zoom\nThe notes of the region fill the editor."), [this] () {
		_grid._auto_zoom = !_grid._auto_zoom;
		_view->set_active (0, _grid._auto_zoom);
		_grid._auto_zoom ? _grid.fit () : _grid.reset_zoom ();
	}, c_on);
	_snap = _bar.add (new Group (Group::Segments));
	_snap->add_text (_("Smart"), _("Snap Mode"), sigc::mem_fun (*this, &PianoRoll::snap_menu), true, 110);
	_snap->set_yield (1);
	_more = _bar.add (new Group (Group::Segments));
	_more->add ("", _("Snap Mode"), [this] () {
		Gtk::Menu* m = fresh (_menu);
		snap_items (*submenu (*m, _("Snap")));
		_more->menu_below (*m);
	});
	_more->set_painter (0, [] (cairo_t* cr, double x, double y, double size, Color fg) {
		set_color (cr, fg);
		for (int i = 0; i < 3; ++i) {
			cairo_new_path (cr);
			cairo_arc (cr, x + size * (.2 + .3 * i), y + size / 2, 1.6, 0, 2 * M_PI);
			cairo_fill (cr);
		}
	});
	_vzoom = _bar.add (new Slider (Slider::Zoom, _("Vertical Zoom"), "flechasv"));
	_vzoom->set_value ((_grid.key_height () - 8) / 24);
	_vzoom->Moved.connect ([this] (double v) { _grid.set_key_height (8 + rint (24 * v)); });
	_vzoom->set_yield (2);
	_zoom = _bar.add (new Slider (Slider::Zoom, _("Horizontal Zoom"), "flechash"));
	_zoom->set_value ((_grid.zoom () - 24) / 236);
	_zoom->Moved.connect ([this] (double v) { _grid.set_zoom (24 + 236 * v); });
	_bar.set_overflow (_more);
	_grid.Changed.connect (sigc::track_obj ([this] () { _zoom->set_value ((_grid.zoom () - 24) / 236); _vzoom->set_value ((_grid.key_height () - 8) / 24); }, *this));
	pack_start (_bar, false, false);
	pack_start (_grid, true, true);
	_bar.show ();
	_grid.show ();
}

void
PianoRoll::set_region (std::shared_ptr<MidiRegion> r, std::shared_ptr<MidiTrack> t)
{
	_grid.set_region (r, t);
}

void
PianoRoll::poll ()
{
	_grid.poll ();
}

void
PianoRoll::edit_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	action_item (*m, "Editing", "undo", _("Undo"));
	action_item (*m, "Editing", "redo", _("Redo"));
	separator (*m);
	item (*m, _("Cut"), [this] () { _grid.cut_selected (); }, _grid.any_selected ());
	item (*m, _("Copy"), [this] () { _grid.copy_selected (); }, _grid.any_selected ());
	item (*m, _("Paste"), [this] () { _grid.paste (); }, NoteGrid::can_paste ());
	item (*m, _("Paste and Replace"), [this] () { _grid.paste (true); }, NoteGrid::can_paste ());
	const bool some = _grid.any_selected ();
	item (*m, _("Delete"), [this] () { _grid.remove_selected (); }, some);
	separator (*m);
	Gtk::Menu* s = submenu (*m, _("Select"));
	item (*s, _("All"), [this] () { _grid.select_all (); });
	item (*s, _("Invert Selection"), [this] () { _grid.invert_selection (); });
	item (*s, _("All Following"), [this] () { _grid.select_like (MidiEditor::Following); }, some);
	item (*s, _("All Following of Same Pitch"), [this] () { _grid.select_like (MidiEditor::FollowingPitch); }, some);
	item (*s, _("Equal Subpositions"), [this] () { _grid.select_same_position (); }, some);
	item (*s, _("Overlapped Notes"), [this] () { _grid.select_overlapped (); });
	separator (*s);
	item (*s, _("Same Note Name"), [this] () { _grid.select_like (MidiEditor::SameName); }, some);
	item (*s, _("Same Pitch"), [this] () { _grid.select_like (MidiEditor::SamePitch); }, some);
	item (*s, _("Same MIDI Channel"), [this] () { _grid.select_like (MidiEditor::SameChannel); }, some);
	item (*s, _("Highest Notes"), [this] () { _grid.select_like (MidiEditor::Highest); });
	item (*s, _("Lowest Notes"), [this] () { _grid.select_like (MidiEditor::Lowest); });
	separator (*s);
	item (*s, _("Next Event"), [this] () { _grid.select_beside (1); });
	item (*s, _("Previous Event"), [this] () { _grid.select_beside (-1); });
	separator (*s);
	item (*s, _("Deselect All"), [this] () { _grid.deselect (); }, some);
	Gtk::Menu* r = submenu (*m, _("Repeat"));
	item (*r, _("Once"), [this] () { _grid.repeat_notes (1); }, some);
	item (*r, _("Multiple…"), [this] () {
		ask (_bar, _("Number of copies"), "4", [this] (std::string const& v) { _grid.repeat_notes ((int) limit (atoi (v.c_str ()), 1, 200)); });
	}, some);
	Gtk::Menu* l = submenu (*m, _("Length"));
	item (*l, _("Double"), [this] () { _grid.scale_length (2); });
	item (*l, _("Halve"), [this] () { _grid.scale_length (.5); });
	Gtk::Menu* c = submenu (*l, _("Change"));
	static struct { char const* name; double beats; } const lengths[] = { { "1/1 Note", 4 }, { "1/2 Note", 2 }, { "1/4 Note", 1 }, { "1/8 Note", .5 }, { "1/16 Note", .25 }, { "1/32 Note", .125 }, { "1/64 Note", .0625 } };
	for (auto const& i : lengths) {
		const double b = i.beats;
		item (*c, _(i.name), [this, b] () { _grid.set_length (b); });
	}
	Gtk::Menu* p = submenu (*m, _("Split"));
	item (*p, _("At Playhead"), [this] () { _grid.split_at_playhead (); });
	for (int n = 2; n <= 8; n = n < 4 ? n + 1 : n * 2) {
		item (*p, string_compose (_("Into %1 Notes"), n), [this, n] () { _grid.split_in (n); }, some);
	}
	item (*m, _("Join Notes"), [this] () { _grid.join_notes (); }, some);
	Gtk::Menu* v = submenu (*m, _("Move"));
	item (*v, _("To Playhead"), [this] () { _grid.move_to_playhead (); }, some);
	item (*v, _("Nudge Left"), [this] () { _grid.nudge_notes (-_grid.nudge ()); });
	item (*v, _("Nudge Right"), [this] () { _grid.nudge_notes (_grid.nudge ()); });
	item (*v, _("Rotate Left"), [this] () { _grid.rotate_notes (-_grid.nudge ()); });
	item (*v, _("Rotate Right"), [this] () { _grid.rotate_notes (_grid.nudge ()); });
	Gtk::Menu* u = submenu (*v, _("Set Nudge Value To"));
	_grid.nudge_items (*u);
	Gtk::Menu* t = submenu (*m, _("Trim"));
	item (*t, _("Note Overlaps to Selected"), [this] () { _grid.remove_overlaps (0); }, some);
	item (*t, _("Note Overlaps to Following Notes"), [this] () { _grid.remove_overlaps (1); });
	item (*t, _("Note Overlaps to Repeated Notes"), [this] () { _grid.remove_overlaps (2); });
	separator (*t);
	item (*t, _("Note Start to Playhead"), [this] () { _grid.trim_to_playhead (true); });
	item (*t, _("Note End to Playhead"), [this] () { _grid.trim_to_playhead (false); });
	separator (*t);
	item (*t, _("Note End to Selected (Force Legato)"), [this] () { _grid.force_legato (true, false); }, some);
	item (*t, _("Note End to Following Notes (Force Legato)"), [this] () { _grid.force_legato (false, false); });
	item (*t, _("Note End to Following Notes (Keep Overlap)"), [this] () { _grid.force_legato (false, true); });
	Gtk::Menu* o = submenu (*m, _("Transpose"));
	static struct { char const* name; int by; } const steps[] = { { N_("+1 Semitone"), 1 }, { N_("-1 Semitone"), -1 }, { N_("+12 Semitones"), 12 }, { N_("-12 Semitones"), -12 } };
	for (auto const& i : steps) {
		const int by = i.by;
		item (*o, _(i.name), [this, by] () { _grid.transpose (by); }, some);
	}
	separator (*m);
	Gtk::Menu* d = submenu (*m, _("Delete MIDI Events"));
	item (*d, _("Duplicates"), [this] () { _grid.delete_events (0); });
	item (*d, _("Outside Region Boundaries"), [this] () { _grid.delete_events (1); });
	item (*d, _("Unselected Within Region"), [this] () { _grid.delete_events (2); }, some);
	_menus->menu_below (*m);
}

void
PianoRoll::functions_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	check_item (*m, _("Time Handles"), _grid._handles, [this] () {
		_grid._handles = !_grid._handles;
		_grid.changed_options ();
	});
	separator (*m);
	item (*m, _("Quantize Notes"), [this] () { _grid.quantize (); });
	item (*m, _("Dequantize"), [this] () { _grid.undo_quantize (); });
	check_item (*m, _("Scale Quantize"), _grid.scale_quantize (), [this] () { _grid.set_scale_quantize (!_grid.scale_quantize ()); });
	separator (*m);
	item (*m, _("Convert Sustain Pedal to Note Length"), [this] () { _grid.pedal_to_length (); });
	item (*m, _("Set MIDI Channel to Voice Number"), [this] () { _grid.voices_to_channels (); });
	separator (*m);
	midi_transform_items (*submenu (*m, _("MIDI Transform")), _grid);
	separator (*m);
	item (*m, _("Convert to Pattern Region"), [this] () { ToPattern (); });
	_menus->menu_below (*m, _menus->left_of (1));
}

void
PianoRoll::view_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	check_item (*m, _("Catch Playhead"), _catch->get_active (0), [this] () {
		_catch->set_active (0, !_catch->get_active (0));
		_grid.set_catch (_catch->get_active (0));
	});
	check_item (*m, _("Scroll in Play"), _grid.scroll_in_play (), [this] () {
		_grid.set_scroll (!_grid.scroll_in_play ());
		if (_grid.scroll_in_play ()) {
			_catch->set_active (0, true);
			_grid.set_catch (true);
		}
	});
	separator (*m);
	auto option = [&] (char const* name, bool on, std::function<void ()> f) {
		check_item (*m, name, on, [this, f] () {
			f ();
			_grid.changed_options ();
		});
	};
	option (_("Local Inspector"), _grid._inspector, [this] () { _grid._inspector = !_grid._inspector; });
	option (_("Drum Names"), _grid.drum_names (), [this] () { _grid._drums = !_grid.drum_names (); });
	option (_("Note Labels"), _grid._labels, [this] () { _grid._labels = !_grid._labels; });
	_grid.color_items (*submenu (*m, _("Set Note Color")));
	option (_("Secondary Ruler"), _grid._time_ruler, [this] () { _grid._time_ruler = !_grid._time_ruler; });
	_menus->menu_below (*m, _menus->left_of (2));
}

static char const* const snaps[] = { N_("Smart"), N_("Bar"), N_("Beat"), N_("Division"), N_("Off") };

void
PianoRoll::snap_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	snap_items (*m);
	_snap->menu_below (*m);
}

void
PianoRoll::snap_items (Gtk::Menu& m)
{
	auto add = [&] (char const* name, NoteGrid::Snap s, double v = 0) {
		check_item (m, _(name), _grid.snap_to () == s && _grid.snap_value () == v, [this, name, s, v] () {
			_grid.set_snap (s, v);
			_snap->set_text (0, _(name));
		});
	};
	for (int i = 0; i < 4; ++i) {
		add (snaps[i], (NoteGrid::Snap) i);
	}
	add (N_("Ticks"), NoteGrid::SnapTicks);
	add (N_("Frames"), NoteGrid::SnapFrames);
	separator (m);
	static struct { char const* name; double beats; } const values[] = {
		{ "1/1 Note", 4 }, { "1/2 Note", 2 }, { "1/4 Note", 1 }, { "1/8 Note", .5 }, { "1/16 Note", .25 }, { "1/32 Note", .125 }, { "1/64 Note", .0625 },
		{ "1/4 Triplet", 2 / 3. }, { "1/8 Triplet", 1 / 3. }, { "1/16 Triplet", 1 / 6. }, { "1/32 Triplet", 1 / 12. }
	};
	for (auto const& v : values) {
		add (v.name, NoteGrid::SnapValue, v.beats);
	}
	separator (m);
	add (N_("Same as Time Quantize"), NoteGrid::SnapQuantize);
	add (snaps[4], NoteGrid::SnapNone);
	separator (m);
	check_item (m, _("Snap to Absolute Value"), _grid.absolute (), [this] () { _grid.set_absolute (true); });
	check_item (m, _("Snap to Relative Value"), !_grid.absolute (), [this] () { _grid.set_absolute (false); });
}

void
PianoRoll::tool_menu ()
{
	struct {
		char const *icon, *name;
	} static const tools[] = {
		{ "puntero", N_("Pointer Tool") }, { "lapiz", N_("Pencil Tool") }, { "borrador", N_("Eraser Tool") }, { "mas", N_("Brush Tool") }, { "ganancia", N_("Velocity Tool") },
		{ "deslizar", N_("Finger Tool") }, { "tijeras", N_("Scissors Tool") }, { "unir", N_("Glue Tool") }, { "rejilla", N_("Quantize Tool") }, { "lupa", N_("Zoom Tool") }, { "autosel", N_("Automation Select Tool") }
	};
	Gtk::Menu* m = fresh (_menu);
	for (int i = 0; i < 11; ++i) {
		char const* ic = tools[i].icon;
		tool_item (*m, ic, _(tools[i].name), _grid.tool () == i, [this, i, ic] () {
			_grid.set_tool ((NoteGrid::Tool) i);
			_tools->set_icon (0, ic);
		});
	}
	_tools->menu_below (*m);
}

void
NoteGrid::color_items (Gtk::Menu& m)
{
	static char const* const names[] = { N_("Region Colors"), N_("Velocity Colors"), N_("MIDI Channel Colors") };
	for (int i = 0; i < 3; ++i) {
		check_item (m, _(names[i]), _colors == i, [this, i] () { set_colors ((NoteColor) i); });
	}
}

} // namespace Logic
