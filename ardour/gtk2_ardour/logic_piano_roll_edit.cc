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
	_held.reset ();

	if (x < ins_w) {
		if (ev->button != 1) {
			return true;
		}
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
	if (ev->button == 1 && y > h - 11 && x > grid_x () && (high () - low ()) * _z > view_w ()) {
		_grab = HBar;
		return true;
	}
	if (ev->button == 1 && x > w - 11 && y > grid_y ()) {
		_grab = VBar;
		return true;
	}
	if (y < grid_y ()) {
		if (ev->button == 1 && x > grid_x () && session ()) {
			_grab = Locate;
			session ()->request_locate (timepos_t (Beats::from_double (region_position () + std::max (low (), snap (beat_at (x))))).samples ());
		}
		return true;
	}
	if (x < grid_x ()) {
		if (ev->button == 1) {
			_grab = Keys;
			const int p = pitch_at (y);
			audition (p, 100);
			/* a key selects its notes, as in Logic */
			if (!(ev->state & GDK_SHIFT_MASK)) {
				_selected.clear ();
			}
			for (auto const& n : notes ()) {
				if (n->note () == p) {
					_selected.insert (n);
				}
			}
			Changed ();
			queue_draw ();
		}
		return true;
	}

	bool       edge = false;
	const Note n    = note_at (x, y, &edge);
	if (ev->button == 3) {
		if (n && !_selected.count (n)) {
			_selected.clear ();
			_selected.insert (n);
			queue_draw ();
		}
		Gtk::Menu* m = fresh (_menu);
		item (*m, _("Select All"), [this] () { select_all (); });
		separator (*m);
		item (*m, _("Cut"), [this] () { cut_selected (); }, any_selected ());
		item (*m, _("Copy"), [this] () { copy_selected (); }, any_selected ());
		item (*m, _("Paste"), [this] () { paste (); }, can_paste () && model ());
		separator (*m);
		item (*m, _("Quantize"), [this] () { quantize (); });
		item (*m, _("Humanize"), [this] () { humanize (); });
		item (*m, _("Transpose Up 1 Octave"), [this] () { transpose (12); }, any_selected ());
		item (*m, _("Transpose Down 1 Octave"), [this] () { transpose (-12); }, any_selected ());
		separator (*m);
		item (*m, _("Delete"), [this] () { remove_selected (); }, any_selected ());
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
	if (tool == Brush) {
		_grab = Paint;
		_painted.clear ();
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
		_grab         = tool == Velocity ? VelocityTool : edge ? Resize : Move;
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
		if (x > grid_x () && y > grid_y ()) {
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
	if (_moved || hypot (x - _gx, y - _gy) >= 3) {
		_copy = _grab == Move && (ev->state & GDK_MOD1_MASK);
		drag ();
	}
	return true;
}

/** what is grabbed goes to the pointer */
void
NoteGrid::drag ()
{
	const double x = _x, y = _y;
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
			_db         = std::max (snap ((x - _gx) / _z), -low);
			const int d = (int) limit (-rint ((y - _gy) / key_h), -bottom, 127 - top);
			if (d != _dn) {
				_dn = d;
				audition (_held->note () + _dn, _held->velocity ());
			}
			break;
		}
		case Resize:
			_moved = true;
			_dl    = snap ((x - _gx) / _z);
			break;
		case Draw:
			_moved   = true;
			_new_len = std::max (grid () > 0 ? std::min (1., grid ()) : .0625, snap (_dl + (x - _gx) / _z));
			break;
		case Rubber: {
			_moved    = true;
			_selected = _before;
			const double a = std::min (_gx, x), b = std::max (_gx, x), t = std::min (_gy, y), u = std::max (_gy, y);
			for (auto const& n : notes ()) {
				const double nx = at (n) * _z - _sx + grid_x (), ny = (127 - n->note ()) * key_h - _sy + grid_y ();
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
			_sy    = _sy0 + (y - _gy) * 128 * key_h / view_h ();
			break;
		case Keys:
			if (pitch_at (y) != _sounding) {
				audition (pitch_at (y), 100);
			}
			break;
		case Erase:
			erase_at (x, y);
			break;
		case Paint:
			paint_at (x, y);
			break;
		case Locate:
			session ()->request_locate (timepos_t (Beats::from_double (region_position () + std::max (low (), snap (beat_at (x))))).samples ());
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
	} else if ((_grab == VelocitySlider || _grab == VelocityTool) && _dn && !_velocities.empty ()) {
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

/** at the playhead */
void
NoteGrid::paste ()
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
	commit ();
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
	if ((alt && shift) || ctrl) {
		/* zoom around the pointer */
		const double x = ev->x / scale () - grid_x (), b = (x + _sx) / _z;
		_z  = limit (_z * (d < 0 ? 1.12 : 1 / 1.12), 24, 260);
		_sx = b * _z - x;
		Changed ();
	} else if (shift || ev->direction == GDK_SCROLL_LEFT || ev->direction == GDK_SCROLL_RIGHT) {
		_ex.scroll (_sx, d * 60, low () * _z, high () * _z - view_w ());
	} else {
		_ey.scroll (_sy, d * 48, 0, 128 * key_h - view_h ());
	}
	clamp ();
	queue_draw ();
	return true;
}

bool
NoteGrid::key (GdkEventKey* ev)
{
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
	_snap = _bar.add (new Group (Group::Segments));
	_snap->add_text (_("Smart"), _("Snap Mode"), sigc::mem_fun (*this, &PianoRoll::snap_menu), true, 110);
	_zoom = _bar.add (new Slider (Slider::Zoom, _("Horizontal Zoom"), "flechash"));
	_zoom->set_value ((_grid.zoom () - 24) / 236);
	_zoom->Moved.connect ([this] (double v) { _grid.set_zoom (24 + 236 * v); });
	_grid.Changed.connect (sigc::track_obj ([this] () { _zoom->set_value ((_grid.zoom () - 24) / 236); }, *this));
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
	item (*m, _("Delete"), [this] () { _grid.remove_selected (); }, _grid.any_selected ());
	separator (*m);
	item (*m, _("Select All"), [this] () { _grid.select_all (); });
	item (*m, _("Invert Selection"), [this] () { _grid.invert_selection (); });
	item (*m, _("Select Equal Subpositions"), [this] () { _grid.select_same_position (); }, _grid.any_selected ());
	_menus->menu_below (*m);
}

void
PianoRoll::functions_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	item (*m, _("Quantize"), [this] () { _grid.quantize (); });
	check_item (*m, _("Scale Quantize"), _grid.scale_quantize (), [this] () { _grid.set_scale_quantize (!_grid.scale_quantize ()); });
	separator (*m);
	item (*m, _("Humanize"), [this] () { _grid.humanize (); });
	item (*m, _("Transpose Up 1 Octave"), [this] () { _grid.transpose (12); }, _grid.any_selected ());
	item (*m, _("Transpose Down 1 Octave"), [this] () { _grid.transpose (-12); }, _grid.any_selected ());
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
	_menus->menu_below (*m, _menus->left_of (2));
}

static char const* const snaps[] = { N_("Smart"), N_("Bar"), N_("Beat"), N_("Division"), N_("Off") };

void
PianoRoll::snap_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	for (int i = 0; i < 5; ++i) {
		if (i == 1 || i == 4) {
			separator (*m);
		}
		check_item (*m, _(snaps[i]), _grid.snap_to () == i, [this, i] () {
			_grid.set_snap ((NoteGrid::Snap) i);
			_snap->set_text (0, _(snaps[i]));
		});
	}
	_snap->menu_below (*m);
}

void
PianoRoll::tool_menu ()
{
	struct {
		char const *icon, *name;
	} static const tools[] = {
		{ "puntero", N_("Pointer Tool") }, { "lapiz", N_("Pencil Tool") }, { "borrador", N_("Eraser Tool") }, { "mas", N_("Brush Tool") }, { "ganancia", N_("Velocity Tool") }
	};
	Gtk::Menu* m = fresh (_menu);
	for (int i = 0; i < 5; ++i) {
		char const* ic = tools[i].icon;
		tool_item (*m, ic, _(tools[i].name), _grid.tool () == i, [this, i, ic] () {
			_grid.set_tool ((NoteGrid::Tool) i);
			_tools->set_icon (0, ic);
		});
	}
	_tools->menu_below (*m);
}

} // namespace Logic
