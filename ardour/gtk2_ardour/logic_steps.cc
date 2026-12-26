/*
 * OpenLogic - Step Sequencer
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>

#include <ydk/gdkkeysyms.h>

#include "ardour/audioregion.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/midi_source.h"
#include "ardour/midi_track.h"
#include "ardour/session.h"
#include "ardour/tempo.h"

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

static Color
blend (Color a, Color b, double t)
{
	Color o = 0xff;
	for (int s = 8; s <= 24; s += 8) {
		o |= (Color) lrint (((a >> s) & 0xff) * t + ((b >> s) & 0xff) * (1 - t)) << s;
	}
	return o;
}

struct Drum {
	int         pitch;
	char const *name, *icon;
	Color       color;
};
static Drum const drums[] = {
	{ 36, "Kick", "bombo", 0xd63fd0ff },      { 38, "Snare", "caja", 0xef8a35ff },     { 42, "Hi-Hat", "charles", 0x2fbfc7ff },    { 45, "Tom", "tom", 0x4bc46aff },
	{ 70, "Shaker", "percusion", 0x7a5cf0ff }, { 49, "Crash", "platillo", 0x2fbfc7ff }, { 37, "Rim", "caja", 0xef8a35ff },          { 39, "Clap", "caja", 0xef8a35ff },
	{ 46, "Open Hi-Hat", "charles", 0x2fbfc7ff }, { 41, "Low Tom", "tom", 0x4bc46aff }, { 50, "High Tom", "tom", 0x4bc46aff },       { 51, "Ride", "platillo", 0x2fbfc7ff },
	{ 54, "Tambourine", "percusion", 0x7a5cf0ff }, { 56, "Cowbell", "percusion", 0x7a5cf0ff }
};
static const int default_rows = 6, n_drums = sizeof (drums) / sizeof (drums[0]);

static const double row_h = 46, row_gap = 4, step_pad = 12, head_w = 224;

static std::string
pattern_id (std::shared_ptr<MidiRegion> r)
{
	/* copies of a region share the source, and so the rows */
	return string_compose ("logic pattern %1", r->midi_source (0)->id ());
}

bool
StepGrid::is_pattern (std::shared_ptr<MidiRegion> r)
{
	return r && !ARDOUR_UI::instance ()->gui_object_state->get_string (pattern_id (r), X_("steps")).empty ();
}

void
StepGrid::set_pattern (std::shared_ptr<MidiRegion> r, bool yn)
{
	if (r) {
		ARDOUR_UI::instance ()->gui_object_state->set_property (pattern_id (r), X_("steps"), yn ? std::string ("16") : std::string ());
	}
}

StepGrid::StepGrid (Editor& e)
	: MidiEditor (e)
	, _mode (0)
	, _steps (16)
	, _sy (0)
	, _grab_row (-1)
	, _grab_step (-1)
	, _hover_row (-1)
	, _hover_part (-1)
	, _grab_on (false)
	, _grab_y (0)
	, _grab_v (0)
{
}

void
StepGrid::set_region (std::shared_ptr<MidiRegion> r, std::shared_ptr<MidiTrack> t)
{
	_rows.clear ();
	_picked.clear ();
	_sy = 0;
	MidiEditor::set_region (r, t);
	_steps = 16;
	if (r) {
		GUIObjectState* gui = ARDOUR_UI::instance ()->gui_object_state;
		const int       s   = atoi (gui->get_string (pattern_id (r), X_("steps")).c_str ());
		if (s > 0) {
			_steps = (int) limit (s, 16, 64);
		} else {
			_steps = (int) limit (ceil (region_length () / 4 - .001) * 16, 16, 64);
		}
		const std::string rows = gui->get_string (pattern_id (r), X_("rows"));
		if (rows.empty ()) {
			for (int i = 0; i < default_rows; ++i) {
				add_row (drums[i].pitch);
			}
		} else {
			for (size_t a = 0; a < rows.size ();) {
				add_row (atoi (rows.c_str () + a));
				const size_t b = rows.find (' ', a);
				a              = b == std::string::npos ? rows.size () : b + 1;
			}
		}
	}
	load ();
}

void
StepGrid::add_row (int pitch)
{
	for (auto const& r : _rows) {
		if (r.pitch == pitch) {
			return;
		}
	}
	Row r = { pitch, note_name (pitch), "midi", 0x7a5cf0ff, std::vector<int> (64, 0), std::vector<int> (64, 0) };
	for (int i = 0; i < n_drums; ++i) {
		if (drums[i].pitch == pitch) {
			r.name  = drums[i].name;
			r.icon  = drums[i].icon;
			r.color = drums[i].color;
		}
	}
	_rows.push_back (r);
}

/** the steps, from the notes */
void
StepGrid::load ()
{
	for (auto& r : _rows) {
		std::fill (r.steps.begin (), r.steps.end (), 0);
		std::fill (r.ties.begin (), r.ties.end (), 0);
	}
	const double len = _steps / 4.;
	for (auto const& n : notes ()) {
		const int k = (int) rint (at (n) * 4);
		if (at (n) >= len || k >= _steps) {
			continue;
		}
		add_row (n->note ());
		for (auto& r : _rows) {
			if (r.pitch == n->note ()) {
				r.steps[k] = n->velocity ();
				for (int j = k; j < _steps - 1 && length_of (n) * 4 > j - k + 1.05; ++j) {
					r.ties[j] = 1;
				}
			}
		}
	}
}

void
StepGrid::sync ()
{
	if (_grab_row < 0) {
		load ();
	}
}

void
StepGrid::follow ()
{
	const double ph  = playhead ();
	const int    now = ph < 0 ? -1 : (int) (ph * 4) % _steps;
	if (now != _now) {
		_now = now;
		queue_draw ();
	}
}

/** remembers the rows, also those that are empty */
void
StepGrid::save ()
{
	std::shared_ptr<MidiRegion> r = _region.lock ();
	if (!r) {
		return;
	}
	std::string s;
	for (auto const& i : _rows) {
		s += string_compose ("%1%2", s.empty () ? "" : " ", i.pitch);
	}
	ARDOUR_UI::instance ()->gui_object_state->set_property (pattern_id (r), X_("rows"), s);
}

void
StepGrid::set_steps (int n)
{
	_steps = (int) limit (n, 16, 64);
	std::shared_ptr<MidiRegion> r = _region.lock ();
	if (is_pattern (r)) {
		ARDOUR_UI::instance ()->gui_object_state->set_property (pattern_id (r), X_("steps"), string_compose ("%1", _steps));
		load ();
		store (_rows);
	}
	load ();
	queue_draw ();
}

/** the notes of some rows, from their steps: one step to undo. A copy, because
 * the steps are loaded again when the notes change */
void
StepGrid::store (std::vector<Row> rows)
{
	std::shared_ptr<MidiModel>  m = model ();
	std::shared_ptr<MidiRegion> r = _region.lock ();
	if (!m || !r || !session ()) {
		return;
	}
	const double len     = _steps / 4., all = region_length ();
	const bool   pattern = is_pattern (r);
	MidiModel::NoteDiffCommand* c = m->new_note_diff_command (_("edit steps"));
	const std::vector<Note> old = notes ();
	for (auto const& row : rows) {
		for (auto const& n : old) {
			if (n->note () == row.pitch && (pattern || at (n) < len)) {
				c->remove (n);
			}
		}
		for (double off = 0; off < (pattern ? all : 1e-6); off += len) {
			for (int k = 0; k < _steps; ++k) {
				const double b = off + k / 4.;
				if (!row.steps[k] || b >= all) {
					continue;
				}
				int e = k;
				while (e < _steps - 1 && row.ties[e] && !row.steps[e + 1]) {
					++e;
				}
				c->add (Note (new Evoral::Note<Beats> (0, source_beats (b), Beats::from_double (std::min (all - b, (e - k + 1) / 4.)), row.pitch, row.steps[k])));
			}
		}
	}
	m->apply_diff_command_as_commit (*session (), c);
	save ();
	queue_draw ();
}

std::vector<StepGrid::Row>
StepGrid::some (std::set<int> const& which) const
{
	std::vector<Row> v;
	for (int i : which) {
		v.push_back (_rows[i]);
	}
	return v;
}

double
StepGrid::cell_w () const
{
	return (design_width () - 2 * step_pad - head_w - 4 - 3 * (_steps - 1)) / _steps;
}

double
StepGrid::cell_x (int k) const
{
	return step_pad + head_w + 4 + k * (cell_w () + 3);
}

bool
StepGrid::cell_at (double x, double y, int& row, int& step) const
{
	const double yy = y - 8 + _sy;
	row  = (int) floor (yy / (row_h + row_gap));
	step = x < cell_x (0) ? -1 : (int) limit (floor ((x - cell_x (0)) / (cell_w () + 3)), 0, _steps - 1);
	return yy >= 0 && row < (int) _rows.size () && fmod (yy, row_h + row_gap) < row_h;
}

void
StepGrid::paint (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x151515ff);
	_sy = limit (_sy, 0, _rows.size () * (row_h + row_gap) + 16 - h);
	const double cw = cell_w ();
	double       y  = 8 - _sy;
	for (size_t i = 0; i < _rows.size (); ++i, y += row_h + row_gap) {
		Row const& r = _rows[i];
		if (y > h || y + row_h < 0) {
			continue;
		}
		fill_rounded (cr, step_pad, y, head_w, row_h, 5, 0x242424ff);
		fill_rect (cr, step_pad + head_w - 5, y, 5, row_h, 0x242424ff);
		fill_rounded (cr, step_pad, y, 8, row_h, 4, r.color);
		fill_rect (cr, step_pad + 4, y, 5, row_h, 0x242424ff);
		icon (cr, r.icon, step_pad + 12, y + 11.5, 23, r.color, 0x242424ff);
		text (cr, r.name, step_pad + 41, y + row_h / 2, 13, fg_text, Left, 300, 96);
		for (int b = 0; b < 3; ++b) {
			const double bx  = step_pad + 142 + b * 26;
			const bool   hot = _hover_row == (int) i && _hover_part == b;
			if (hot) {
				fill_rounded (cr, bx, y + 12, 22, 22, 4, 0x3a3a3aff);
			}
			icon (cr, b == 2 ? "borrador" : "derecha", bx + 5, y + 17, 12, hot ? 0xffffffff : 0xaaaaaaff, 0x242424ff, 0, b == 0 ? 180 : 0);
		}
		for (int k = 0; k < _steps; ++k) {
			const double x    = cell_x (k);
			const int    v    = r.steps[k];
			const bool   alt  = k % 8 >= 4, live = _now == k && v;
			Color        off  = alt ? blend (r.color, 0x131313ff, .11) : blend (r.color, 0x161616ff, .17);
			bool         held = false; /* a tie from before */
			for (int j = k - 1; j >= 0 && r.ties[j]; --j) {
				held = r.steps[j];
				if (held) {
					break;
				}
			}
			if (_hover_row == (int) i && _hover_part == 100 + k) {
				off = blend (0xffffffff, off, .08);
			}
			if (v && _mode == 1) {
				fill_rounded (cr, x, y, cw, row_h, 4.5, blend (r.color, 0x161616ff, .28));
				cairo_save (cr);
				cairo_rectangle (cr, x, y + row_h * (1 - v / 127.), cw, row_h * v / 127.);
				cairo_clip (cr);
				fill_rounded (cr, x, y, cw, row_h, 4.5, r.color);
				cairo_restore (cr);
				if (cw > 22) {
					text (cr, string_compose ("%1", v), x + cw / 2, y + row_h / 2, 12, 0xffffffff, Center, 400);
				}
			} else {
				fill_rounded (cr, x, y, cw, row_h, 4.5, v ? (live ? blend (0xffffffff, r.color, .3) : r.color) : held ? blend (r.color, 0x161616ff, .6) : off);
			}
			if (k < _steps - 1 && r.ties[k] && (v || held) && !r.steps[k + 1]) {
				fill_rect (cr, x + cw - 4, y, 11, row_h, blend (r.color, 0x161616ff, v ? .8 : .6));
			}
			if (live || _picked.count ({ (int) i, k })) {
				rounded (cr, x + .5, y + .5, cw - 1, row_h - 1, 4.5);
				set_color (cr, live ? 0xffffff88 : 0xffffffdd);
				cairo_set_line_width (cr, live ? 1 : 1.5);
				cairo_stroke (cr);
			}
		}
	}
}

void
StepGrid::add_row_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	for (int i = 0; i < n_drums; ++i) {
		const int  p     = drums[i].pitch;
		const bool there = std::any_of (_rows.begin (), _rows.end (), [p] (Row const& r) { return r.pitch == p; });
		item (*m, drums[i].name, [this, p] () {
			add_row (p);
			save ();
			queue_draw ();
		}, !there);
	}
	separator (*m);
	item (*m, _("Note\u2026"), [this] () {
		ask (*this, _("Note number"), "60", [this] (std::string const& s) {
			add_row ((int) limit (atoi (s.c_str ()), 0, 127));
			save ();
			queue_draw ();
		});
	});
	m->popup (1, gtk_get_current_event_time ());
}

bool
StepGrid::on_button_press_event (GdkEventButton* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	int          row, step;
	take_keys ();
	if (!cell_at (x, y, row, step)) {
		if (ev->button == 3) {
			add_row_menu ();
		}
		_picked.clear ();
		queue_draw ();
		return true;
	}
	if (ev->type != GDK_BUTTON_PRESS) {
		return true;
	}
	Row& r = _rows[row];
	if (ev->button == 3) {
		Gtk::Menu* m = fresh (_menu);
		item (*m, _("Copy Row"), [this, row] () { _clipboard.assign (1, _rows[row]); });
		item (*m, _("Paste Row"), [this, row] () {
			_rows[row].steps = _clipboard[0].steps;
			_rows[row].ties  = _clipboard[0].ties;
			store ({ _rows[row] });
		}, !_clipboard.empty ());
		separator (*m);
		item (*m, _("Randomize"), [this, row] () {
			for (int k = 0; k < _steps; ++k) {
				_rows[row].steps[k] = rand () % 3 ? 0 : 60 + rand () % 60;
				_rows[row].ties[k]  = 0;
			}
			store ({ _rows[row] });
		});
		item (*m, _("Delete Row"), [this, row] () {
			std::fill (_rows[row].steps.begin (), _rows[row].steps.end (), 0);
			store ({ _rows[row] });
			_rows.erase (_rows.begin () + row);
			save ();
			queue_draw ();
		});
		m->popup (3, ev->time);
		return true;
	}
	if (step < 0) {
		const int b = (int) floor ((x - step_pad - 142) / 26);
		if (x < step_pad + 142) {
			audition (r.pitch, 100);
			return true;
		}
		if (b == 0) {
			std::rotate (r.steps.begin (), r.steps.begin () + 1, r.steps.begin () + _steps);
			std::rotate (r.ties.begin (), r.ties.begin () + 1, r.ties.begin () + _steps);
		} else if (b == 1) {
			std::rotate (r.steps.begin (), r.steps.begin () + _steps - 1, r.steps.begin () + _steps);
			std::rotate (r.ties.begin (), r.ties.begin () + _steps - 1, r.ties.begin () + _steps);
		} else {
			std::fill (r.steps.begin (), r.steps.end (), 0);
			std::fill (r.ties.begin (), r.ties.end (), 0);
		}
		store ({ r });
		return true;
	}

	if (ev->state & GDK_SHIFT_MASK) {
		if (!_picked.erase ({ row, step })) {
			_picked.insert ({ row, step });
		}
		queue_draw ();
		return true;
	}
	_grab_row  = row;
	_grab_step = step;
	_grab_y    = y;
	_grab_v    = r.steps[step];
	_grab_all.clear ();
	if (_mode == 0) {
		_picked.clear ();
		_grab_on      = !r.steps[step];
		r.steps[step] = _grab_on ? 96 : 0;
		if (_grab_on) {
			audition (r.pitch, 96);
		} else {
			r.ties[step] = 0;
		}
	} else if (_mode == 1) {
		if (!_picked.count ({ row, step })) {
			_picked.clear ();
			_grab_all.push_back ({ { row, step }, _grab_v });
		}
		for (auto const& p : _picked) {
			_grab_all.push_back ({ p, _rows[p.first].steps[p.second] });
		}
	} else {
		_grab_on     = !r.ties[step];
		r.ties[step] = _grab_on;
	}
	queue_draw ();
	return true;
}

bool
StepGrid::on_motion_notify_event (GdkEventMotion* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	int          row, step;
	if (_grab_row >= 0) {
		if (_mode == 1) {
			for (auto const& p : _grab_all) {
				if (p.second) {
					_rows[p.first.first].steps[p.first.second] = (int) limit (rint (p.second + _grab_y - y), 1, 127);
				}
			}
		} else {
			cell_at (std::max (x, cell_x (0)), y, row, step);
			Row& r = _rows[_grab_row];
			if (_mode == 2) {
				r.ties[step] = _grab_on;
			} else if (_grab_on && !r.steps[step]) {
				r.steps[step] = 96;
			} else if (!_grab_on) {
				r.steps[step] = r.ties[step] = 0;
			}
		}
		queue_draw ();
		return true;
	}
	int hr = -1, hp = -1;
	if (cell_at (x, y, row, step)) {
		hr = row;
		hp = step >= 0 ? 100 + step : x >= step_pad + 142 ? (int) floor ((x - step_pad - 142) / 26) : -1;
	}
	if (hr != _hover_row || hp != _hover_part) {
		_hover_row  = hr;
		_hover_part = hp;
		set_tip (hp == 0 ? _("Rotate Left") : hp == 1 ? _("Rotate Right") : hp == 2 ? _("Clear Row") : "");
		queue_draw ();
	}
	return false;
}

bool
StepGrid::on_button_release_event (GdkEventButton*)
{
	stop_audition ();
	if (_grab_row >= 0) {
		std::set<int> rows = { _grab_row };
		for (auto const& p : _grab_all) {
			rows.insert (p.first.first);
		}
		store (some (rows));
		_grab_row = -1;
	}
	return true;
}

bool
StepGrid::on_leave_notify_event (GdkEventCrossing*)
{
	_hover_row = _hover_part = -1;
	queue_draw ();
	return false;
}

bool
StepGrid::on_scroll_event (GdkEventScroll* ev)
{
	_sy += ev->direction == GDK_SCROLL_UP ? -50 : 50;
	queue_draw ();
	return true;
}

bool
StepGrid::key (GdkEventKey* ev)
{
	if (ev->keyval == GDK_Delete && !_picked.empty ()) {
		std::set<int> rows;
		for (auto const& p : _picked) {
			_rows[p.first].steps[p.second] = 0;
			rows.insert (p.first);
		}
		store (some (rows));
		_picked.clear ();
		return true;
	}
	return false;
}

class StepSequencer::Info : public Piece
{
public:
	Info (StepGrid& g) : _grid (g) {}
	void   set (std::string const& n)
	{
		_name = n;
		resized ();
	}
	double width () const { return text_width (_name, 13, 500) + text_width (tail (), 13); }
	double height () const { return 26; }
	void   paint (cairo_t* cr, double, double h)
	{
		const double x = text (cr, _name, 0, h / 2, 13, 0xbbbbbbff, Left, 500);
		text (cr, tail (), x, h / 2, 13, 0xbbbbbbff);
	}

private:
	std::string tail () const { return string_compose (_(" \u00b7 %1 Steps \u00b7 /16"), _grid.steps ()); }
	StepGrid&   _grid;
	std::string _name;
};

StepSequencer::StepSequencer (Editor& e)
	: _bar (40, 12, 12, 9)
	, _grid (e)
{
	_bar.set_background (0x222222ff);
	_info = _bar.add (new Info (_grid));
	_bar.add_space ();
	_modes = _bar.add (new Group (Group::Segments));
	char const* const names[] = { _("On/Off"), _("Velocity / Value"), _("Tie") };
	for (int i = 0; i < 3; ++i) {
		_modes->add_text (names[i], "", [this, i] () {
			for (int k = 0; k < 3; ++k) {
				_modes->set_active (k, k == i);
			}
			_grid.set_mode (i);
		}, false, i == 1 ? 118 : 74);
		_modes->set_on_color (i, c_on);
	}
	_modes->set_active (0, true);
	_bar.add_space ();
	_length = _bar.add (new Group (Group::Segments));
	_length->add_text (_("Pattern Length"), "", [this] () {
		Gtk::Menu* m = fresh (_menu);
		for (int n = 16; n <= 64; n += 16) {
			check_item (*m, string_compose (_("%1 Steps"), n), _grid.steps () == n, [this, n] () {
				_grid.set_steps (n);
				_bar.relayout ();
			});
		}
		_length->menu_below (*m);
	}, true);
	_add = _bar.add (new Group (Group::Segments));
	_add->add ("mas", _("Add Row"), [this] () { _grid.add_row_menu (); });
	pack_start (_bar, false, false);
	pack_start (_grid, true, true);
	_bar.show ();
	_grid.show ();
}

void
StepSequencer::set_region (std::shared_ptr<MidiRegion> r, std::shared_ptr<MidiTrack> t)
{
	_grid.set_region (r, t);
	_info->set (r ? r->name () : "");
}

void
StepSequencer::poll ()
{
	_grid.poll ();
}

} // namespace Logic
