/*
 * OpenLogic - Piano Roll: quantize, view and painting
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <map>
#include <sstream>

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

static bool
black_key (int n)
{
	n %= 12;
	return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
}

static Color
hsl (double h, double s, double l, int alpha = 255)
{
	const double c = (1 - fabs (2 * l - 1)) * s, hh = h / 60, x = c * (1 - fabs (fmod (hh, 2) - 1)), m = l - c / 2;
	double       r = 0, g = 0, b = 0;
	if (hh < 1) {
		r = c; g = x;
	} else if (hh < 2) {
		r = x; g = c;
	} else if (hh < 3) {
		g = c; b = x;
	} else if (hh < 4) {
		g = x; b = c;
	} else if (hh < 5) {
		r = x; b = c;
	} else {
		r = c; b = x;
	}
	auto k = [m] (double v) { return (Color) lrint ((v + m) * 255); };
	return k (r) << 24 | k (g) << 16 | k (b) << 8 | alpha;
}

struct Grid {
	char const* name;
	double      beats;
	double      swing = 0; ///< where the second of two falls, in hundredths
	double      other = 0; ///< a second grid: the nearest of both
};
static Grid const grids[] = {
	{ N_("Off"), 0 },
	{ "1/1 Note", 4 }, { "1/2 Note", 2 }, { "1/4 Note", 1 }, { "1/8 Note", .5 }, { "1/16 Note", .25 }, { "1/32 Note", .125 }, { "1/64 Note", .0625 },
	{ "1/4 Triplet (1/6)", 2 / 3. }, { "1/8 Triplet (1/12)", 1 / 3. }, { "1/16 Triplet (1/24)", 1 / 6. }, { "1/32 Triplet (1/48)", 1 / 12. },
	/* the place in the list is saved: the new ones, at the end */
	{ "1/16 Swing A", .25, 53 }, { "1/16 Swing B", .25, 56 }, { "1/16 Swing C", .25, 60 }, { "1/16 Swing D", .25, 64 }, { "1/16 Swing E", .25, 69 }, { "1/16 Swing F", .25, 75 },
	{ "1/8 Swing A", .5, 53 }, { "1/8 Swing B", .5, 56 }, { "1/8 Swing C", .5, 60 }, { "1/8 Swing D", .5, 64 }, { "1/8 Swing E", .5, 69 }, { "1/8 Swing F", .5, 75 },
	{ "5-Tuplet/4", 4 / 5. }, { "5-Tuplet/8", 2 / 5. }, { "7-Tuplet", 2 / 7. }, { "9-Tuplet", 2 / 9. },
	{ "1/16 & 1/16 Triplet", .25, 0, 1 / 6. }, { "1/16 & 1/8 Triplet", .25, 0, 1 / 3. }, { "1/8 & 1/8 Triplet", .5, 0, 1 / 3. }
};
static const int n_grids = sizeof (grids) / sizeof (grids[0]), grid_16 = 5;

/* ---- Piano Roll ---- */

static std::string
chord_name (std::vector<MidiEditor::Note> const& ns)
{
	static const std::map<std::vector<int>, char const*> known = {
		{ { 0, 4, 7 }, "" }, { { 0, 3, 7 }, "m" }, { { 0, 3, 6 }, "dim" }, { { 0, 4, 8 }, "aug" }, { { 0, 5, 7 }, "sus4" }, { { 0, 2, 7 }, "sus2" },
		{ { 0, 4, 7, 11 }, "maj7" }, { { 0, 3, 7, 10 }, "m7" }, { { 0, 4, 7, 10 }, "7" },
		{ { 0, 3, 6, 10 }, "m7b5" }, { { 0, 3, 6, 9 }, "dim7" }, { { 0, 3, 7, 11 }, "m(maj7)" }, { { 0, 4, 8, 10 }, "7#5" }, { { 0, 4, 6, 10 }, "7b5" }, { { 0, 5, 7, 10 }, "7sus4" },
		{ { 0, 4, 7, 9 }, "6" }, { { 0, 3, 7, 9 }, "m6" }, { { 0, 2, 4, 7 }, "add9" }, { { 0, 2, 3, 7 }, "madd9" }, { { 0, 2, 4, 7, 9 }, "6(9)" }
	};
	std::set<int> pc;
	int           low = 127;
	for (auto const& n : ns) {
		pc.insert (n->note () % 12);
		low = std::min<int> (low, n->note ());
	}
	if (pc.size () < 3) {
		return "";
	}
	std::vector<int> roots (1, low % 12);
	roots.insert (roots.end (), pc.begin (), pc.end ());
	for (int root : roots) {
		std::vector<int> k;
		for (int p : pc) {
			k.push_back ((p - root + 12) % 12);
		}
		std::sort (k.begin (), k.end ());
		auto i = known.find (k);
		if (i != known.end ()) {
			return string_compose (" (%1%2)", note_names[root], i->second);
		}
	}
	/* a chord with a seventh, and what there is above it. The fifth may be missing */
	for (int root : roots) {
		std::set<int> k;
		for (int p : pc) {
			k.insert ((p - root + 12) % 12);
		}
		const bool major = k.count (4), minor = !major && k.count (3), natural = k.count (11), flat = k.count (10);
		if ((!major && !minor) || natural == flat) {
			continue;
		}
		const std::string base = major ? natural ? "maj7" : "7" : natural ? "m(maj7)" : "m7";
		std::string       above;
		auto              add  = [&] (int step, char const* name) {
			if (k.count (step)) {
				above += (above.empty () ? "" : ",") + std::string (name);
			}
		};
		add (1, "b9");
		add (2, "9");
		if (major) {
			add (3, "#9");
		}
		add (5, "11");
		add (6, k.count (7) ? "#11" : "b5");
		add (8, k.count (7) ? "b13" : "#5");
		add (9, "13");
		if (!above.empty ()) {
			return string_compose (" (%1%2(%3))", note_names[root], base, above);
		}
	}
	return "";
}

NoteGrid::NoteGrid (Editor& e)
	: MidiEditor (e)
	, _z (96)
	, _sx (0)
	, _sy (0)
	, _tool (Pointer)
	, _catch (true)
	, _in_scale (false)
	, _center (true)
	, _scroll (false)
	, _snap (SnapSmart)
	, _ex ([this] () { queue_draw (); }, 0)
	, _ey ([this] () { queue_draw (); }, 0)
	, _q (0)
	, _strength (100)
	, _swing (50)
	, _grab (Nothing)
	, _gx (0)
	, _gy (0)
	, _sx0 (0)
	, _sy0 (0)
	, _x (-1)
	, _y (-1)
	, _db (0)
	, _dl (0)
	, _dn (0)
	, _moved (false)
	, _copy (false)
	, _new_at (0)
	, _new_len (.5)
	, _new_pitch (60)
	, _new_velocity (80)
{
	set_background (0x171717ff);
}

void
NoteGrid::set_region (std::shared_ptr<MidiRegion> r, std::shared_ptr<MidiTrack> t)
{
	_grab = Nothing;
	_sx   = 0;
	/* the notes, in the middle; it needs to know the height */
	_center = true;
	_ex.reset ();
	_ey.reset ();
	MidiEditor::set_region (r, t);
	load_quantize ();
	refresh_rows ();
	reset_lane ();
}

void
NoteGrid::reveal ()
{
	_sx     = 0;
	_center = true;
	_ex.reset ();
	_ey.reset ();
	queue_draw ();
}

/* ---- quantize ----
 *
 * The position where a note was played is kept: every value of the grid is
 * applied from there, and Off or a Strength of 0 bring it back. When the note
 * is moved by hand, or by Undo, its new position is the one that counts. */

static std::string
quantize_id (std::shared_ptr<MidiRegion> r)
{
	return string_compose ("logic quantize %1", r->midi_source (0)->id ());
}

void
NoteGrid::load_quantize ()
{
	_touched.clear ();
	_q        = 0;
	_strength = 100;
	_swing    = 50;
	std::shared_ptr<MidiRegion> r = _region.lock ();
	if (!r) {
		return;
	}
	GUIObjectState&   g = *ARDOUR_UI::instance ()->gui_object_state;
	const std::string v = g.get_string (quantize_id (r), X_("value"));
	int               q, st, sw;
	if (sscanf (v.c_str (), "%d %d %d", &q, &st, &sw) == 3) {
		_q        = (int) limit (q, 0, n_grids - 1);
		_strength = limit (st, 0, 100);
		_swing    = limit (sw, 1, 99);
	}
	/* id played result result; */
	std::istringstream all (g.get_string (quantize_id (r), X_("played")));
	std::string        one;
	while (std::getline (all, one, ';')) {
		std::istringstream i (one);
		int                id;
		Touched            t;
		int64_t            k;
		if (i >> id >> t.played) {
			while (i >> k) {
				t.results.push_back (k);
			}
			_touched[id] = t;
		}
	}
}

void
NoteGrid::save_quantize ()
{
	std::shared_ptr<MidiRegion> r = _region.lock ();
	if (!r) {
		return;
	}
	std::ostringstream o;
	for (auto const& t : _touched) {
		o << t.first << ' ' << t.second.played;
		for (int64_t k : t.second.results) {
			o << ' ' << k;
		}
		o << ';';
	}
	GUIObjectState& g = *ARDOUR_UI::instance ()->gui_object_state;
	g.set_property (quantize_id (r), X_("value"), string_compose ("%1 %2 %3", _q, (int) _strength, (int) _swing));
	g.set_property (quantize_id (r), X_("played"), o.str ());
	session ()->set_dirty ();
}

/** beats since the start of the region where the note was played */
double
NoteGrid::touched_at (Note const& n) const
{
	auto i = _touched.find (n->id ());
	if (i != _touched.end ()) {
		const int64_t now = n->time ().to_ticks ();
		if (std::find (i->second.results.begin (), i->second.results.end (), now) != i->second.results.end ()) {
			return at (n) + DoubleableBeats (Beats::ticks (i->second.played) - n->time ()).to_double ();
		}
	}
	return at (n);
}

double
NoteGrid::quantized (double b) const
{
	const double s = grids[_q].beats;
	if (s <= 0) {
		return b;
	}
	/* with swing, the nearest of the places where the notes fall */
	const double swing = (grids[_q].swing ? grids[_q].swing : _swing) / 50 - 1;
	double       d     = 1e9;
	for (double k = floor (b / s) - 1; k <= floor (b / s) + 2; ++k) {
		const double p = k * s + (((long) k) % 2 ? s * swing : 0);
		d              = fabs (p - b) < fabs (d - b) ? p : d;
	}
	if (grids[_q].other > 0) {
		const double p = rint (b / grids[_q].other) * grids[_q].other;
		d              = fabs (p - b) < fabs (d - b) ? p : d;
	}
	return std::max (0., b + (d - b) * _strength / 100);
}

/** the notes follow Strength and Swing while they are dragged */
double
NoteGrid::shown_at (Note const& n) const
{
	if ((_grab == Strength || _grab == Swing) && _q && (_selected.empty () || _selected.count (n))) {
		return quantized (touched_at (n));
	}
	return at (n);
}

/** with 1/16 notes if there was no grid */
void
NoteGrid::quantize ()
{
	_q = _q ? _q : grid_16;
	run_quantize ();
}

void
NoteGrid::run_quantize ()
{
	std::shared_ptr<MidiModel> m = model ();
	if (!m || !session ()) {
		return;
	}
	const std::vector<Note>     s = _selected.empty () ? notes () : selected ();
	MidiModel::NoteDiffCommand* c = m->new_note_diff_command (_("quantize"));
	bool                        any = false;
	for (auto const& n : s) {
		const Beats   t   = source_beats (std::max (0., quantized (touched_at (n))));
		const int64_t now = n->time ().to_ticks (), to = t.to_ticks ();
		if (now == to) {
			continue;
		}
		Touched&   k     = _touched[n->id ()];
		const bool known = std::find (k.results.begin (), k.results.end (), now) != k.results.end ();
		if (!known) {
			k.played = now;
			k.results.clear ();
		}
		if (to != k.played && std::find (k.results.begin (), k.results.end (), to) == k.results.end ()) {
			k.results.push_back (to);
			if (k.results.size () > 40) {
				k.results.erase (k.results.begin ());
			}
		}
		c->change (n, MidiModel::NoteDiffCommand::StartTime, t);
		any = true;
	}
	if (any) {
		m->apply_diff_command_as_commit (*session (), c);
	} else {
		delete c;
	}
	save_quantize ();
	if (_in_scale) {
		snap_to_scale ();
	}
	queue_draw ();
}

/** length of the steps of the brush and of the keys */
double
NoteGrid::step () const
{
	return _q ? grids[_q].beats : .25;
}

/* ---- view ---- */

/** the whole project can be seen: beats from the start of the region */
double
NoteGrid::low () const
{
	return -region_position ();
}

double
NoteGrid::high () const
{
	const double bar = beats_per_bar ();
	double       end = 32 * bar;
	if (session ()) {
		end = std::max (end, DoubleableBeats (timepos_t (session ()->current_end_sample ()).beats ()).to_double () + 4 * bar);
	}
	return std::max (region_length () + 4 * bar, end - region_position ());
}

double
NoteGrid::view_w () const
{
	return std::max (1., design_width () - grid_x ());
}

double
NoteGrid::view_h () const
{
	return std::max (1., bottom () - grid_y ());
}

void
NoteGrid::clamp ()
{
	_sx = limit (_sx, low () * _z, high () * _z - view_w ());
	_sy = limit (_sy, 0, n_rows () * key_h - view_h ());
}

void
NoteGrid::set_zoom (double z)
{
	const double ph = head (), px = ph * _z - _sx, mid = px >= 0 && px <= view_w () ? ph : (_sx + view_w () / 2) / _z, x = mid * _z - _sx;
	_z  = limit (z, 24, 260);
	_sx = mid * _z - x;
	clamp ();
	queue_draw ();
}

void
NoteGrid::set_tool (Tool t)
{
	_tool = t;
	queue_draw ();
}

/** the view goes with what is dragged, or with the playhead (Catch) */
void
NoteGrid::follow ()
{
	const double lap = _clock.lap (), step = rint (480 * lap * scale ()) / scale ();
	ins_w = _inspector ? 230 : 0;
	if (_grab != Keys && _key_dot > 0) {
		/* the dot of the key that was pressed goes out */
		_key_dot = std::max (0., _key_dot - lap / .25);
		draw_part (ins_w, 46);
	}
	if (_grab == Nothing && _tag_alpha > 0) {
		_tag_alpha = std::max (0., _tag_alpha - lap / .2);
		draw_part (_tag_x - 4, tag_w + 8);
	}
	if (_grab == Move || _grab == Rubber || _grab == Draw || _grab == Resize) {
		/* scrolls while the pointer is out of the grid */
		const double x = _sx, y = _sy;
		_sx += _x > design_width () - 12 ? step : _x < grid_x () ? -step : 0;
		_sy += _y > bottom () - 6 ? step : _y < grid_y () ? -step : 0;
		clamp ();
		if (_moved && (_sx != x || _sy != y)) {
			_gx -= _sx - x;
			_gy -= _sy - y;
			drag ();
		} else {
			_sx = x;
			_sy = y;
		}
		return;
	}
	if (_grab == Locate) {
		/* further than what is seen */
		const double was = _sx;
		_sx += _x > design_width () - 4 ? step : _x < grid_x () ? -step : 0;
		clamp ();
		if (_sx != was) {
			_editor.logic_drag_playhead (playhead_target (), false);
			queue_draw ();
		}
		return;
	}
	if (!_catch || _grab != Nothing || !session ()->transport_rolling ()) {
		return;
	}
	const double was = _sx, ph = head () * _z, x = ph - _sx;
	if (_scroll) {
		/* the playhead stays at a third, and the notes pass below it */
		_sx = rint ((ph - view_w () / 3) * scale ()) / scale ();
	} else if (x < 0 || x > view_w () - 20) {
		_sx = ph;
	}
	clamp ();
	if (_sx != was) {
		draw_part (ins_w);
	}
}

/** on a whole pixel of the screen, or the line would tremble */
double
NoteGrid::playhead_x () const
{
	return rint ((grid_x () + head () * _z - _sx) * scale ()) / scale ();
}

double
NoteGrid::snap (double b) const
{
	const double g = grid ();
	return g > 0 ? rint (b / g) * g : b;
}

/** 0: no grid */
double
NoteGrid::grid () const
{
	switch (_snap) {
		case SnapSmart: return _z > 170 ? .0625 : _z > 40 ? .25 : 1;
		case SnapBar: return beats_per_bar ();
		case SnapBeat: return 1;
		case SnapDivision: return .25;
		default: break;
	}
	return snap_beats ();
}

/** what a note that starts at @p from moves: by steps, or to the lines of the grid */
double
NoteGrid::snapped_move (double from, double by) const
{
	return _absolute ? snap (from + by) - from : snap (by);
}

bool
NoteGrid::drum_names () const
{
	if (_drums >= 0) {
		return _drums;
	}
	std::shared_ptr<MidiTrack> t = _track.lock ();
	return t && (route_icon (t) == "bateria" || route_icon (t) == "bombo");
}

/** the notes fill the editor */
void
NoteGrid::fit ()
{
	int    lo = 127, hi = 0;
	double a = 1e9, b = 0;
	for (auto const& n : notes ()) {
		lo = std::min<int> (lo, n->note ());
		hi = std::max<int> (hi, n->note ());
		a  = std::min (a, at (n));
		b  = std::max (b, at (n) + length_of (n));
	}
	if (hi < lo || design_height () < 80) {
		return;
	}
	const int first = row_of (hi), rows = row_of (lo) - first;
	key_h   = rint (limit (view_h () / (rows + 5), 8, 32));
	_z      = limit (view_w () / std::max (1., b - a + .5), 24, 260);
	_sx     = a * _z - 8;
	_sy     = (first - 2) * key_h;
	_center = false;
	clamp ();
	Changed ();
	queue_draw ();
}

Color
NoteGrid::note_color (Note const& n, int vel, bool sel, bool edge, double alpha) const
{
	const int a = (int) (alpha * 255);
	double    hue = 215 - vel / 127. * 215;
	if (_colors == ChannelColors) {
		hue = (n ? n->channel () : 0) * 22.5;
	} else if (_colors == RegionColors) {
		const Color c = colors ().icon;
		const double r = (c >> 24) / 255., g = (c >> 16 & 255) / 255., b = (c >> 8 & 255) / 255., hi = std::max (r, std::max (g, b)), d = hi - std::min (r, std::min (g, b));
		hue = d <= 0 ? 215 : 60 * (hi == r ? fmod ((g - b) / d + 6, 6) : hi == g ? (b - r) / d + 2 : (r - g) / d + 4);
	}
	return sel ? (edge ? hsl (hue, .9, .92, a) : hsl (hue, .85, .82, a)) : edge ? hsl (hue, .45, .26, a) : hsl (hue, .52, .52, a);
}

int
NoteGrid::pitch_at (double y) const
{
	return pitch_of_row ((int) floor ((y - grid_y () + _sy) / key_h));
}

double
NoteGrid::beat_at (double x) const
{
	return (x - grid_x () + _sx) / _z;
}

NoteGrid::Note
NoteGrid::note_at (double x, double y, bool* edge) const
{
	Note found;
	if (x < grid_x () || y < grid_y () || y > bottom () || y - grid_y () + _sy >= n_rows () * key_h) {
		return found;
	}
	const int p = pitch_at (y);
	for (auto const& n : notes ()) {
		const double nx = at (n) * _z - _sx + grid_x (), nw = std::max (4., length_of (n) * _z - 1);
		if (n->note () == p && x >= nx && x < nx + nw) {
			found = n;
			if (edge) {
				*edge = x > nx + nw - std::min (7., nw / 3);
			}
		}
	}
	return found;
}

static void
paint_slider (cairo_t* cr, double x, double y, double w, double p)
{
	p = limit (p, 0, 1);
	fill_rounded (cr, x, y + 7, w, 4, 2, 0x444444ff);
	fill_rounded (cr, x, y + 7, std::max (4., w * p), 4, 2, 0x3b7cf5ff);
	fill_rounded (cr, x + p * (w - 19), y + 3, 19, 14, 7, 0x00000060);
	fill_rounded (cr, x + p * (w - 19), y + 2, 19, 14, 7, 0xf1f1f1ff);
}

void
NoteGrid::paint_inspector (cairo_t* cr, double h)
{
	/* the lane covers its end, and then it scrolls */
	_iy = limit (_iy, 0, 244 - h);
	const double my = _y > 51 && _y < h ? _y + _iy : -1;
	fill_rect (cr, 0, 0, ins_w, h, 0x222222ff);
	fill_rect (cr, ins_w - 1, 0, 1, h, 0x111111ff);

	std::shared_ptr<MidiRegion> r = _region.lock ();
	std::shared_ptr<MidiTrack>  t = _track.lock ();
	const std::vector<Note>     s = selected ();
	std::string                 title = r ? r->name () : t ? route_name (t) : "";
	if (s.size () == 1) {
		title = _("One note selected");
	} else if (!s.empty ()) {
		title = string_compose (_("%1 notes%2"), s.size (), chord_name (s));
	}
	text (cr, title, 10, 17, 13, fg_text, Left, 500, 206);
	if (t) {
		text (cr, string_compose (_("on Track %1"), route_name (t)), 10, 37, 11, fg_dim, Left, 300, 206);
	}

	fill_rect (cr, 10, 50, 209, 1, 0x333333ff);
	cairo_save (cr);
	cairo_rectangle (cr, 0, 51, ins_w - 1, std::max (0., h - 51));
	cairo_clip (cr);
	cairo_translate (cr, 0, -_iy);
	text (cr, _("Time Quantize (classic)"), 10, 68, 11, fg_dim);
	fill_rounded (cr, 10, y_quant - 10, 171, 23, 5, _x > 10 && _x < 181 && my > y_quant - 10 && my < y_quant + 13 ? 0x404040ff : 0x333333ff);
	text (cr, _(grids[_q].name), 18, y_quant + 1.5, 12, fg_text);
	icon (cr, "sube_baja", 162, y_quant - 5, 12, 0xbbbbbbff);
	fill_rounded (cr, 187, y_quant - 10, 32, 23, 5, _x > 187 && _x < 219 && my > y_quant - 10 && my < y_quant + 13 ? 0x404040ff : 0x333333ff);
	text (cr, "Q", 203, y_quant + 1.5, 12, fg_text, Center);

	auto row = [&] (char const* name, double y, double v, double lo, double hi) {
		text (cr, name, 10, y, 12, fg_text);
		text (cr, string_compose ("%1", (int) rint (v)), 219, y, 12, fg_text, Right, 500);
		paint_slider (cr, 10, y + 8, 209, (v - lo) / (hi - lo));
	};
	row (_("Strength"), y_strength, _strength, 0, 100);
	row (_("Swing"), y_swing, _swing, 1, 99);
	fill_rect (cr, 10, 194, 209, 1, 0x333333ff);

	double v = 0;
	if (_grab == VelocitySlider) {
		for (auto const& p : _velocities) {
			v += limit (p.second + _dn, 1, 127) / _velocities.size ();
		}
	}
	if (!v) {
		for (auto const& n : s) {
			v += (double) n->velocity () / s.size ();
		}
	}
	row (_("Velocity"), y_velocity, v > 0 ? v : _new_velocity, 1, 127);
	cairo_restore (cr);
}

void
NoteGrid::paint_keys (cairo_t* cr, double h)
{
	std::set<int> on;
	for (auto const& n : _selected) {
		on.insert (n->note () + (_grab == Move ? _dn : 0));
	}
	if (_sounding >= 0 && _grab != Keys) {
		on.insert (_sounding);
	}
	cairo_save (cr);
	h = bottom ();
	cairo_rectangle (cr, ins_w, grid_y (), 46, h - grid_y ());
	cairo_clip (cr);
	const bool drums = drum_names ();
	if (!_rows.empty ()) {
		/* Collapse Mode: a list with the names of the keys */
		fill_rect (cr, ins_w, grid_y (), 46, h, 0x262626ff);
		for (int r = 0; r < n_rows (); ++r) {
			const int    n = _rows[r];
			const double y = grid_y () + r * key_h - _sy;
			if (y > h || y + key_h < grid_y ()) {
				continue;
			}
			if (on.count (n)) {
				fill_rect (cr, ins_w, y, 46, key_h, 0x2f66b8ff);
			}
			text (cr, drums && *drum_name (n) ? std::string (_(drum_name (n))) : note_name (n), ins_w + 4, y + key_h / 2, drums ? 8.5 : 10.5, 0xddddddff, Left, 400, 41);
			if (n == _key && _key_dot > 0) {
				cairo_new_path (cr);
				cairo_arc (cr, ins_w + 38, y + key_h / 2, 3, 0, 2 * M_PI);
				set_color (cr, 0xd0d0d000 | (int) (_key_dot * 255));
				cairo_fill (cr);
			}
		}
		cairo_restore (cr);
		return;
	}
	fill_rect (cr, ins_w, grid_y (), 46, h, 0xe2e2e2ff);
	const int top = pitch_at (grid_y ()), bottom = pitch_at (h);
	for (int n = top; n >= bottom; --n) {
		const double y = grid_y () + (127 - n) * key_h - _sy;
		const bool   o = on.count (n);
		if (black_key (n)) {
			fill_rounded (cr, ins_w - 3, y, 46 * .62 + 3, key_h, 2, o ? 0x2f66b8ff : 0x161616ff);
		} else {
			if (o) {
				fill_rect (cr, ins_w, y, 46, key_h, 0x5f98e8ff);
			}
			fill_rect (cr, ins_w, y + key_h - 1, 46, 1, 0xbbbbbbff);
			if (n % 12 == 0 && !drums) {
				text (cr, note_name (n), ins_w + 42, y + key_h / 2, 9.5, 0x333333ff, Right, 400);
			}
		}
		if (drums && *drum_name (n) && key_h >= 11) {
			/* over the keys, a list of pieces */
			fill_rect (cr, ins_w, y, 46, key_h - 1, o ? 0x5f98e8ff : 0x2a2a2aff);
			text (cr, _(drum_name (n)), ins_w + 3, y + key_h / 2, 8.5, o ? 0x111111ff : 0xccccccff, Left, 400, 42);
		}
		if (n == _key && _key_dot > 0) {
			/* the pressed one is grey with a dot, always in the same place */
			const bool   black = black_key (n) && !(drums && *drum_name (n) && key_h >= 11);
			const double kw    = black ? 46 * .62 : 46, r = std::min (3.5, key_h / 2 - 1.5);
			if (_grab == Keys) {
				fill_rect (cr, ins_w, y, kw, key_h - 1, black ? 0x5a5a5aff : 0xa8a8a8ff);
			}
			cairo_new_path (cr);
			cairo_arc (cr, ins_w + kw - 9, y + key_h / 2 - .5, r, 0, 2 * M_PI);
			set_color (cr, (black && _grab != Keys ? 0xd0d0d000 : 0x00000000) | (int) (_key_dot * 255));
			cairo_fill (cr);
		}
	}
	cairo_restore (cr);
}

void
NoteGrid::paint_ruler (cairo_t* cr, double w)
{
	const double x0 = grid_x (), len = region_length (), pos = region_position ();
	const int    bpb = beats_per_bar ();
	double       cl, cr_, ct, cb;
	cairo_clip_extents (cr, &cl, &ct, &cr_, &cb);
	fill_rect (cr, ins_w, 0, 46, grid_y (), 0x222222ff);
	cairo_save (cr);
	cairo_rectangle (cr, x0, 0, w - x0, grid_y ());
	cairo_clip (cr);
	fill_rect (cr, x0, 0, w - x0, grid_y (), 0x161616ff);
	const int every = _z < 34 ? bpb : 1;
	for (int i = std::max ((int) rint (low ()), (int) floor (_sx / _z)); i * _z - _sx < w; ++i) {
		const int    abs = std::max (0, (int) rint (pos) + i), bar = abs / bpb + 1, beat = abs % bpb;
		const bool   out = len > 0 && (i < 0 || i >= len);
		const double x   = x0 + i * _z - _sx;
		if (beat % every || x < cl - 120 || x > cr_ + 2) {
			continue;
		}
		fill_rect (cr, x, 0, 1, 22, beat ? 0x444444ff : out ? 0x5a5a5aff : 0x777777ff);
		if (_time_ruler && !beat && session ()) {
			const double secs = timepos_t (Beats::from_double (abs)).samples () / (double) session ()->nominal_sample_rate ();
			char         buf[32];
			snprintf (buf, sizeof (buf), "%d:%04.1f", (int) (secs / 60), fmod (secs, 60));
			text (cr, buf, x + 34, 10.5, 9.5, 0x8a8a8aff, Left, 300, 0, Tabular);
		}
		if (beat) {
			text (cr, string_compose ("%1 %2", bar, beat + 1), x + 6, 10, 11, 0x888888ff);
		} else {
			text (cr, string_compose ("%1", bar), x + 6, 10.5, 12, out ? 0x888888ff : fg_text);
		}
	}
	const Tones c = colors ();
	if (len > 0) {
		fill_rounded (cr, x0 - _sx, 22, len * _z, 18, 3, c.icon);
	}
	if (std::shared_ptr<MidiRegion> r = _region.lock ()) {
		text (cr, r->name (), std::max (x0, x0 - _sx) + 7, 31, 11.5, 0x13201aff, Left, 400, std::max (1., len * _z - 14));
	}
	cairo_restore (cr);
}

/** below the note that is moved, stretched or drawn. When it is let go it stays
 * as it was while it goes out */
void
NoteGrid::paint_bubble (cairo_t* cr, double w, double h)
{
	const bool draw = _grab == Draw;
	if (draw || (_moved && _held && (_grab == Move || _grab == Resize))) {
		const bool   len = _grab == Resize;
		const double b   = draw ? _new_at : std::max (0., at (_held) + (len ? 0 : _db)), l = draw ? _new_len : std::max (.0625, length_of (_held) + _dl);
		const int    p   = draw ? _new_pitch : _held->note () + (len ? 0 : _dn);
		const double pos = region_position ();
		/* a length needs a place, as bars can be different */
		auto place = [] (double q) { return timepos_t (Beats::from_double (q)); };
		auto by    = [&] (double from, double to) -> std::string {
			if (fabs (to - from) < 1e-4) {
				return "";
			}
			return to > from ? "+" + position_text (place (to), true, place (from)) : "\u2212" + position_text (place (from), true, place (to));
		};
		_tag[0]    = { _("Position:"), position_text (place (pos + b), false), draw || len ? std::string () : by (pos + at (_held), pos + b), false };
		_tag[1]    = { _("Length:"), position_text (place (pos + b + l), true, place (pos + b)), len ? by (pos + b + length_of (_held), pos + b + l) : std::string (), draw };
		_tag[2]    = { _("Pitch:"), note_name (p), !draw && !len && _dn ? string_compose ("%1%2", _dn > 0 ? "+" : "\u2212", abs (_dn)) : std::string (), false };
		for (TagRow& r : _tag) {
			r.changed = r.changed || !r.by.empty ();
		}
		_tag_alpha = 1;
		_tag_tip   = limit ((b + std::min (l, 24 / _z) / 2) * _z - _sx + grid_x (), grid_x () + 12, w - 16);
		_tag_x     = limit (_tag_tip - 26, 4, w - tag_w - 4);
		_tag_below = (row_of (p) + 1) * key_h - _sy + grid_y ();
	} else if (_tag_alpha <= 0 || _grab != Nothing) {
		_tag_alpha = 0;
		return;
	}
	/* over the note if there is no room below */
	const double bh = 60, x = _tag_x;
	const bool   up = _tag_below + 9 + bh > h - 4;
	const double y  = up ? std::max (4., _tag_below - key_h - 9 - bh) : std::max (4., _tag_below + 9), base = up ? y + bh : y, tip = up ? base + 7 : base - 7;
	cairo_push_group (cr);
	fill_rounded (cr, x - 1, y + 2, tag_w + 2, bh + 2, 6, 0x00000060);
	fill_rounded (cr, x, y, tag_w, bh, 5, 0x373a39ff);
	cairo_new_path (cr);
	cairo_move_to (cr, _tag_tip - 7, base);
	cairo_line_to (cr, _tag_tip, tip);
	cairo_line_to (cr, _tag_tip + 7, base);
	cairo_close_path (cr);
	set_color (cr, 0x373a39ff);
	cairo_fill (cr);
	fill_rounded (cr, x + 1, y + 1, tag_w - 2, bh - 2, 4, 0x141414f5);
	for (int i = 0; i < 3; ++i) {
		const double yy = y + 14 + i * 16;
		text (cr, _tag[i].name, x + 66, yy, 12, 0x9c9c9cff, Right);
		text (cr, _tag[i].value, x + 74, yy, 12, _tag[i].changed ? 0xffffffff : 0xebe3a0ff, Left, 300, 0, Tabular);
		text (cr, _tag[i].by, x + tag_w - 10, yy, 12, 0xebe3a0ff, Right, 300, 0, Tabular);
	}
	cairo_pop_group_to_source (cr);
	cairo_paint_with_alpha (cr, _tag_alpha);
}

void
NoteGrid::paint (cairo_t* cr, double w, double h)
{
	double left, top, right, bottom_;
	cairo_clip_extents (cr, &left, &top, &right, &bottom_);
	if (!_center && left >= ins_w && right <= grid_x ()) {
		/* sliding over the keys: nothing else changes */
		fill_rect (cr, left, bottom (), right - left, h - bottom (), 0x171717ff);
		paint_ruler (cr, w);
		paint_keys (cr, bottom ());
		if (_lane) {
			paint_lane (cr, w);
		}
		return;
	}
	const std::vector<Note> all = notes ();
	const double whole = h;
	h                  = bottom ();
	if (_center && _auto_zoom && h > 80) {
		fit ();
	}
	if (_center && h > 80) {
		double m = 0;
		for (auto const& n : all) {
			m += (double) n->note () / all.size ();
		}
		_sy     = _rows.empty () ? (127 - (all.empty () ? 62 : m)) * key_h - view_h () / 2 + 40 : 0;
		_center = false;
	}
	clamp ();

	/* stretched beyond an end: only what is seen moves */
	const double keep_x = _sx, keep_y = _sy;
	_sx += _ex.value ();
	_sy += _ey.value ();

	const double x0 = grid_x (), y0 = grid_y (), len = region_length (), end = x0 + len * _z - _sx;
	const int    bpb = beats_per_bar ();

	fill_rect (cr, 0, 0, w, h, 0x171717ff);
	cairo_save (cr);
	cairo_rectangle (cr, x0, y0, w - x0, h - y0);
	cairo_clip (cr);
	for (int r = std::max (0, (int) floor (_sy / key_h)); r < n_rows () && r * key_h - _sy < h - y0; ++r) {
		const int    n    = pitch_of_row (r);
		const double y    = y0 + r * key_h - _sy;
		const bool   dark = _rows.empty () ? black_key (n) : r % 2;
		fill_rect (cr, x0, y, w - x0, key_h, dark ? 0x1c1c1cff : 0x292929ff);
		if (_rows.empty () && n % 12 == 0) {
			fill_rect (cr, x0, y + key_h - 1, w - x0, 1, 0x101010ff);
		}
	}
	if ((_grab == Move && _moved) || _grab == Draw) {
		const int n = _grab == Draw ? _new_pitch : _held->note () + _dn;
		fill_rect (cr, x0, y0 + row_of (n) * key_h - _sy, w - x0, key_h, 0xffffff1c);
	}
	const int offset = (int) rint (region_position ());
	for (int i = std::max (-offset * 4, (int) floor (_sx / _z * 4)); i * _z / 4 - _sx < w - x0; ++i) {
		const bool beat = i % 4 == 0, bar = beat && (i / 4 + offset) % bpb == 0;
		if (!beat && _z < 40) {
			continue;
		}
		if (x0 + i * _z / 4 - _sx < left - 1 || x0 + i * _z / 4 - _sx > right) {
			continue;
		}
		fill_rect (cr, x0 + i * _z / 4 - _sx, y0, 1, h - y0, bar ? 0xffffff30 : beat ? 0xffffff17 : 0xffffff0b);
	}

	Note like;
	auto draw = [&] (double b, double l, int pitch, int vel, bool sel, double alpha) {
		const double x = x0 + b * _z - _sx, y = y0 + row_of (pitch) * key_h - _sy, nw = std::max (4., l * _z - 1);
		if (x > w || x + nw < x0 || y > h || y + key_h < y0 || x > right || x + nw < left) {
			return;
		}
		fill_rounded (cr, x, y, nw, key_h - 1, 3, note_color (like, vel, sel, true, alpha));
		fill_rounded (cr, x + 1, y + 1, std::max (1., nw - 2), key_h - 3, 2, note_color (like, vel, sel, false, alpha));
		if (_labels && nw > 22 && key_h >= 12) {
			text (cr, note_name (pitch), x + 4, y + key_h / 2 - .5, 9.5, 0x000000cc, Left, 500, nw - 6);
		} else if (nw > 8) {
			fill_rect (cr, x + 3, y + key_h / 2 - 1, (nw - 6) * vel / 127., 1.5, 0x00000099);
		}
	};
	const bool moving = _moved && (_grab == Move || _grab == Resize);
	for (int pass = 0; pass < 2; ++pass) {
		for (auto const& n : all) {
			const bool sel = _selected.count (n);
			if (sel != (pass == 1)) {
				continue;
			}
			const int v = shown_velocity (n);
			like        = n;
			double ha, hb;
			if (_moved && (_grab == HandleLeft || _grab == HandleRight) && (sel || _selected.empty ()) && handles_at (ha, hb)) {
				const double na = ha + (_grab == HandleLeft ? _db : 0), k = (hb + (_grab == HandleRight ? _db : 0) - na) / (hb - ha);
				draw (na + (at (n) - ha) * k, length_of (n) * k, n->note (), v, sel, 1);
			} else if (sel && moving) {
				if (_grab == Move) {
					draw (at (n), length_of (n), n->note (), v, _copy, _copy ? 1 : .35);
				}
				draw (at (n) + _db, std::max (.0625, length_of (n) + _dl), n->note () + _dn, v, true, 1);
			} else {
				draw (shown_at (n), length_of (n), n->note (), v, sel, 1);
			}
		}
	}
	like.reset ();
	if (_grab == Draw) {
		draw (_new_at, _new_len, _new_pitch, _new_velocity, true, 1);
	}
	for (auto const& p : _painted) {
		draw (p.first, step (), p.second, _new_velocity, true, 1);
	}
	paint_handles (cr, h);
	if ((_grab == Rubber || _grab == ZoomBox) && _moved) {
		const double a = std::min (_gx, _x), b = std::min (_gy, _y), rw = fabs (_x - _gx), rh = fabs (_y - _gy);
		fill_rect (cr, a, b, rw, rh, 0xffffff22);
		set_color (cr, 0xffffff88);
		cairo_set_line_width (cr, 1);
		cairo_rectangle (cr, a + .5, b + .5, rw, rh);
		cairo_stroke (cr);
	}
	if (len > 0) {
		/* the rest of the project is darker */
		if (end < w) {
			fill_rect (cr, std::max (x0, end), y0, w - std::max (x0, end), h - y0, 0x00000090);
			fill_rect (cr, end, y0, 2, h - y0, colors ().icon);
		}
		if (_sx < 0) {
			fill_rect (cr, x0, y0, -_sx, h - y0, 0x00000090);
			fill_rect (cr, x0 - _sx - 2, y0, 2, h - y0, colors ().icon);
		}
	}
	if ((_grab == Move || _grab == Resize) && _moved && _held) {
		/* where the note starts now, or where it ends if it is stretched */
		const double line = _grab == Move ? at (_held) + _db : at (_held) + std::max (.0625, length_of (_held) + _dl);
		fill_rect (cr, x0 + line * _z - _sx, y0, 1, h - y0, 0xffffff70);
	}
	if (session ()) {
		const Color c = session ()->actively_recording () ? 0xff4545ff : session ()->soloing () ? 0xe2b322ff : 0xe8e8e8ff;
		fill_rect (cr, playhead_x (), y0, 1, h - y0, c);
	}
	cairo_restore (cr);

	paint_ruler (cr, w);
	if (left < x0) {
		paint_keys (cr, h);
	}
	if (_lane) {
		paint_lane (cr, w);
	}
	_sx = keep_x;
	_sy = keep_y;

	/* scroll bars */
	const double cw = (high () - low ()) * _z, ch = n_rows () * key_h;
	if (cw > view_w ()) {
		fill_rounded (cr, x0 + (_sx - low () * _z) / cw * view_w () + 3, whole - 8, std::max (24., view_w () * view_w () / cw - 6), 5, 2.5, _grab == HBar || _y > whole - 11 ? 0xffffff60 : 0xffffff30);
	}
	if (ch > view_h ()) {
		fill_rounded (cr, w - 8, y0 + _sy / ch * view_h () + 3, 5, std::max (24., view_h () * view_h () / ch - 6), 2.5, _grab == VBar || _x > w - 11 ? 0xffffff60 : 0xffffff30);
	}

	if (left < ins_w) {
		paint_inspector (cr, h);
		if (_lane) {
			paint_lane_panel (cr);
		}
	}
	paint_bubble (cr, w, h);
	paint_lane_tag (cr, w);
}

void
NoteGrid::quantize_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	for (int i = 0; i < n_grids; ++i) {
		if (i == 1 || i == 8 || i == 12 || i == 18 || i == 24 || i == 28) {
			separator (*m);
		}
		check_item (*m, _(grids[i].name), i == _q, [this, i] () {
			if (i != _q) {
				_q = i;
				run_quantize ();
			}
		});
	}
	popup_below (*m, *this, 10, y_quant + 13);
}

/** moves the notes outside of the key of the project to the nearest degree */
void
NoteGrid::snap_to_scale ()
{
	std::shared_ptr<MidiModel> m = model ();
	if (!m || !session ()) {
		return;
	}
	int  tonic;
	bool minor;
	read_key (_editor.logic_key (), tonic, minor);
	MidiModel::NoteDiffCommand* c       = m->new_note_diff_command (_("scale quantize"));
	bool                        any     = false;
	for (auto const& n : _selected.empty () ? notes () : selected ()) {
		const int p = fit_scale (n->note (), tonic, minor ? 1 : 0);
		if (p != n->note ()) {
			c->change (n, MidiModel::NoteDiffCommand::NoteNumber, (uint8_t) p);
			any = true;
		}
	}
	if (any) {
		m->apply_diff_command_as_commit (*session (), c);
	} else {
		delete c;
	}
}

} // namespace Logic
