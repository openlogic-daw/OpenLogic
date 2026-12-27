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
#include <fstream>
#include <sstream>

#include <glib/gstdio.h>
#include <glibmm/miscutils.h>

#include <ydk/gdkkeysyms.h>

#include "ardour/audioregion.h"
#include "ardour/filesystem_paths.h"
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

static const double row_gap = 4, step_pad = 12, head_w = 306, lane_h = 30;

StepGrid::LaneInfo const StepGrid::lanes[] = {
	{ N_("Velocity / Value"), 1, 127, 96, 1 },
	{ N_("Gate"), 5, 100, 100, .6 },
	{ N_("Tie"), 0, 1, 0, 0 },
	{ N_("Note"), -12, 12, 0, .12 },
	{ N_("Octave"), -3, 3, 0, .05 },
	{ N_("Loop"), 0, 0, 0, 0 },
	{ N_("Repeat"), 1, 16, 1, .1 },
	{ N_("Chance"), 0, 100, 100, .6 },
	{ N_("Offset"), -50, 50, 0, .5 },
	{ N_("Step Rate"), -1, n_rates - 1, -1, .1 },
	{ N_("Skip"), 0, 1, 0, 0 }
};

static const int usual_rate = 6; /* /16 */

char const*
StepGrid::rate_name (int i)
{
	static char const* const names[] = { "4", "2", "1", "/2", "/4", "/8", "/16", "/32", "/64", "4T", "2T", "1T", "/2T", "/4T", "/8T", "/16T", "/32T", "/64T",
		                                 "4D", "2D", "1D", "/2D", "/4D", "/8D", "/16D", "/32D", "/64D" };
	return i < 0 || i >= n_rates ? "" : names[i];
}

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
	, _rate (usual_rate)
	, _sy (0)
	, _row_h (46)
	, _focus (0)
	, _hash (0)
	, _part (-1)
	, _grab_on (false)
	, _grab_y (0)
{
}

void
StepGrid::set_mode (int m)
{
	_mode = m;
	Setup ();
	queue_draw ();
}

/** in a region that is not a pattern there are only notes */
bool
StepGrid::can_use (Lane l) const
{
	return l == Vel || l == Gate || l == Tie || is_pattern (_region.lock ());
}

void
StepGrid::set_region (std::shared_ptr<MidiRegion> r, std::shared_ptr<MidiTrack> t)
{
	_rows.clear ();
	_picked.clear ();
	_sy    = 0;
	_focus = 0;
	_grab  = Place ();
	_hash  = 0;
	_steps = 16;
	_rate  = usual_rate;
	_root  = -1;
	MidiEditor::set_region (r, t);
	if (r) {
		GUIObjectState* gui = ARDOUR_UI::instance ()->gui_object_state;
		const int       s   = atoi (gui->get_string (pattern_id (r), X_("steps")).c_str ());
		if (s > 0) {
			_steps = (int) limit (s, 1, 64);
		} else {
			_steps = (int) limit (ceil (region_length () / 4 - .001) * 16, 16, 64);
		}
		const std::string rows = gui->get_string (pattern_id (r), X_("rows"));
		if (rows.empty ()) {
			/* a new one, as the template is */
			std::string own;
			if (s > 0 && notes ().empty ()) {
				std::ifstream f (template_file ().c_str ());
				std::getline (f, own);
			}
			if (own.empty () || !from_text (own)) {
				for (int i = 0; i < default_rows; ++i) {
					add_row (drums[i].pitch);
				}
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
	Setup ();
}

void
StepGrid::clear_lanes (Row& r) const
{
	for (int l = 0; l < n_lanes; ++l) {
		r.v[l].assign (64, l == Vel ? 0 : lanes[l].usual);
	}
}

void
StepGrid::add_row (int pitch)
{
	for (auto const& r : _rows) {
		if (r.pitch == pitch) {
			return;
		}
	}
	Row r;
	r.pitch = pitch;
	r.name  = note_name (pitch);
	r.icon  = "midi";
	r.color = 0x7a5cf0ff;
	clear_lanes (r);
	for (int i = 0; i < n_drums; ++i) {
		if (drums[i].pitch == pitch) {
			r.name  = drums[i].name;
			r.icon  = drums[i].icon;
			r.color = drums[i].color;
		}
	}
	_rows.push_back (r);
}

/* ---- time ---- */

/** quarter notes that a step of this rate lasts */
double
StepGrid::beats (int i) const
{
	static double const kinds[] = { 1, 2 / 3., 1.5 };
	i = i < 0 ? _rate : i;
	return 16 / (double) (1 << (i % 9)) * kinds[i / 9];
}

double
StepGrid::step_beats (Row const& r, int k) const
{
	return beats (r.v[Rate][k] >= 0 ? r.v[Rate][k] : r.rate);
}

int
StepGrid::row_length (Row const& r) const
{
	return (int) limit (r.length ? r.length : _steps - r.start, 1, 64 - r.start);
}

int
StepGrid::step_now (Row const& r, double at) const
{
	const int n   = row_length (r);
	double    all = 0;
	for (int i = 0; i < n; ++i) {
		all += r.v[Skip][r.start + i] ? 0 : step_beats (r, r.start + i);
	}
	if (all <= 0 || at < 0) {
		return -1;
	}
	at = fmod (at, all);
	for (int i = 0; i < n; ++i) {
		const double d = r.v[Skip][r.start + i] ? 0 : step_beats (r, r.start + i);
		if (at < d) {
			return r.start + i;
		}
		at -= d;
	}
	return -1;
}

/** always the same for the same step of the same turn */
static int
dice (int pitch, int step, int turn)
{
	uint32_t h = pitch * 73856093u ^ step * 19349663u ^ turn * 83492791u;
	h ^= h >> 13;
	h *= 0x5bd1e995u;
	h ^= h >> 15;
	return h % 100;
}

/** the notes of a row, from the beginning of the region to @p end */
std::vector<StepGrid::Sound>
StepGrid::sounds (Row const& r, double end) const
{
	std::vector<Sound> out;
	const int          n  = row_length (r);
	auto               at = [&] (int i) { return r.start + i % n; };
	auto               lasts = [&] (int i) { return r.v[Skip][at (i)] ? 0. : step_beats (r, at (i)); };
	double             all = 0;
	for (int i = 0; i < n; ++i) {
		all += lasts (i);
	}
	if (all <= 0) {
		return out;
	}
	double t = 0;
	for (int i = 0; t < end - 1e-6; ++i) {
		const int    k = at (i);
		const double d = lasts (i), from = t;
		t += d;
		if (d <= 0 || !r.v[Vel][k] || dice (r.pitch, k, i / n) >= r.v[Chance][k]) {
			continue;
		}
		double length = d;
		bool   tied   = false;
		for (int j = i; r.v[Tie][at (j)] && at (j) < r.start + n - 1; ++j) {
			tied = true;
			if (r.v[Vel][at (j + 1)]) {
				break;
			}
			length += lasts (j + 1);
		}
		const double gate  = tied ? 1 : r.v[Gate][k] / 100.;
		const int    times = std::max (1, r.v[Repeat][k]), pitch = fit_scale ((int) limit (r.pitch + r.v[Pitch][k] + 12 * r.v[Octave][k], 0, 127), _root, _scale);
		const double b     = std::max (0., from + d * r.v[Offset][k] / 100.);
		for (int q = 0; q < times; ++q) {
			const double a = b + q * d / times, l = times == 1 ? length * gate : q == times - 1 && tied ? length - q * d / times : d / times * gate;
			if (a < end - 1e-6) {
				out.push_back ({ a, std::max (1 / 480., std::min (end - a, l)), pitch, r.v[Vel][k] });
			}
		}
	}
	/* the same key does not sound twice at the same time */
	std::stable_sort (out.begin (), out.end (), [] (Sound const& a, Sound const& b) { return a.at < b.at; });
	for (size_t i = 0; i < out.size (); ++i) {
		for (size_t j = i + 1; j < out.size () && out[j].at < out[i].at + out[i].length; ++j) {
			if (out[j].pitch == out[i].pitch) {
				out[i].length = out[j].at - out[i].at;
				break;
			}
		}
	}
	out.erase (std::remove_if (out.begin (), out.end (), [] (Sound const& s) { return s.length < 1e-3; }), out.end ());
	return out;
}

bool
StepGrid::heard (Row const& r) const
{
	if (std::any_of (_rows.begin (), _rows.end (), [] (Row const& o) { return o.solo; })) {
		return r.solo;
	}
	return !r.mute;
}

/* ---- to and from the region ---- */

size_t
StepGrid::notes_hash () const
{
	size_t all = 7;
	for (auto const& n : notes ()) {
		size_t h = 1;
		mix (h, (int64_t) rint (at (n) * 960));
		mix (h, (int64_t) rint (length_of (n) * 960));
		mix (h, (int) n->note () << 8 | n->velocity ());
		all += h; /* in any order */
	}
	return all;
}

/** rows and their values, in one line */
std::string
StepGrid::as_text () const
{
	std::ostringstream o;
	o << _steps << ' ' << _rate << ' ' << _root << ' ' << _scale << ' ' << _rows.size ();
	for (Row const& r : _rows) {
		o << ' ' << r.pitch << ' ' << r.mute << ' ' << r.solo << ' ' << r.open << ' ' << r.rate << ' ' << r.start << ' ' << r.length << ' ' << r.shown.size ();
		for (int l : r.shown) {
			o << ' ' << l;
		}
		/* only what is not as usual */
		for (int l = 0; l < n_lanes; ++l) {
			const int usual = l == Vel ? 0 : lanes[l].usual;
			o << ' ' << 64 - std::count (r.v[l].begin (), r.v[l].end (), usual);
			for (int k = 0; k < 64; ++k) {
				if (r.v[l][k] != usual) {
					o << ' ' << k << ' ' << r.v[l][k];
				}
			}
		}
	}
	return o.str ();
}

bool
StepGrid::from_text (std::string const& s)
{
	std::istringstream i (s);
	int                steps, rate, root, scale;
	size_t             n;
	if (!(i >> steps >> rate >> root >> scale >> n) || n > 128) {
		return false;
	}
	const std::vector<Row> before = _rows;
	_rows.clear ();
	auto whole = [] (int v, int lo, int hi) { return std::max (lo, std::min (hi, v)); };
	for (size_t q = 0; q < n; ++q) {
		int    pitch;
		size_t shown;
		if (!(i >> pitch)) {
			break;
		}
		pitch = whole (pitch, 0, 127);
		add_row (pitch);
		Row& r = _rows.back ();
		i >> r.mute >> r.solo >> r.open >> r.rate >> r.start >> r.length >> shown;
		if (!i || shown > n_lanes) {
			break;
		}
		r.rate   = whole (r.rate, -1, n_rates - 1);
		r.start  = whole (r.start, 0, 63);
		r.length = whole (r.length, 0, 64 - r.start);
		r.shown.clear ();
		for (size_t k = 0; k < shown; ++k) {
			int l = 0;
			i >> l;
			r.shown.push_back (whole (l, 0, n_lanes - 1));
		}
		for (int l = 0; l < n_lanes; ++l) {
			int many = 0;
			i >> many;
			for (int k = 0; k < many && i; ++k) {
				int step = 0, v = 0;
				i >> step >> v;
				r.v[l][whole (step, 0, 63)] = whole (v, l == Vel ? 0 : lanes[l].lo, lanes[l].hi);
			}
		}
	}
	if (!i) {
		_rows = before;
		return false;
	}
	_steps = whole (steps, 1, 64);
	_rate  = whole (rate, 0, n_rates - 1);
	_root  = whole (root, -1, 11);
	_scale = whole (scale, 0, n_note_scales - 1);
	return true;
}

/* what each group of notes came from: so Undo gives back the values too */
static std::map<std::string, std::map<size_t, std::string> > past;

void
StepGrid::load ()
{
	std::shared_ptr<MidiRegion> r = _region.lock ();
	if (!r) {
		return;
	}
	_hash = notes_hash ();
	if (is_pattern (r)) {
		GUIObjectState*   gui = ARDOUR_UI::instance ()->gui_object_state;
		const std::string id  = pattern_id (r), saved = gui->get_string (id, X_("values"));
		const size_t      sp  = saved.find (' ');
		if (sp != std::string::npos && strtoull (saved.c_str (), 0, 10) == _hash && from_text (saved.substr (sp + 1))) {
			past[id][_hash] = saved.substr (sp + 1);
			return;
		}
		auto const p = past.find (id);
		if (p != past.end () && p->second.count (_hash) && from_text (p->second[_hash])) {
			return;
		}
	}
	from_notes ();
}

/** the steps, from notes that did not come from here */
void
StepGrid::from_notes ()
{
	for (auto& r : _rows) {
		clear_lanes (r);
		r.start = r.length = 0;
		r.rate             = -1;
		r.mute = r.solo = false;
	}
	const double one = beats (_rate), len = _steps * one;
	for (auto const& n : notes ()) {
		const int k = (int) rint (at (n) / one);
		if (at (n) >= len - 1e-6 || k >= _steps) {
			continue;
		}
		add_row (n->note ());
		for (auto& r : _rows) {
			if (r.pitch == n->note ()) {
				const double l = length_of (n) / one;
				r.v[Vel][k]    = n->velocity ();
				for (int j = k; j < _steps - 1 && l > j - k + 1.05; ++j) {
					r.v[Tie][j] = 1;
				}
				if (l < .97) {
					r.v[Gate][k] = (int) limit (rint (l * 100), lanes[Gate].lo, 100);
				}
			}
		}
	}
}

void
StepGrid::sync ()
{
	if (_grab.row < 0 && notes_hash () != _hash) {
		const int s = _steps, q = _rate;
		load ();
		_picked.clear ();
		_focus = (int) limit (_focus, 0, (int) _rows.size () - 1);
		if (s != _steps || q != _rate) {
			Setup ();
		}
		queue_draw ();
	}
}

void
StepGrid::follow ()
{
	const double ph    = playhead ();
	bool         other = false;
	for (auto& r : _rows) {
		const int now = ph < 0 ? -1 : step_now (r, ph);
		other |= now != r.now;
		r.now = now;
	}
	if (other) {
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
	GUIObjectState*   gui = ARDOUR_UI::instance ()->gui_object_state;
	const std::string id  = pattern_id (r);
	gui->set_property (id, X_("rows"), s);
	if (is_pattern (r)) {
		const std::string t = as_text ();
		gui->set_property (id, X_("steps"), string_compose ("%1", _steps));
		gui->set_property (id, X_("values"), string_compose ("%1 %2", (uint64_t) _hash, t));
		past[id][_hash] = t;
	}
}

/** the notes of the region, from the steps: one step to undo */
void
StepGrid::store ()
{
	std::shared_ptr<MidiModel>  m = model ();
	std::shared_ptr<MidiRegion> r = _region.lock ();
	if (!m || !r || !session ()) {
		return;
	}
	const bool   pattern = is_pattern (r);
	const double end     = pattern ? region_length () : std::min (region_length (), _steps * beats (_rate));

	MidiModel::NoteDiffCommand* c = m->new_note_diff_command (_("edit steps"));
	for (auto const& n : notes ()) {
		if (pattern || (at (n) < end && std::any_of (_rows.begin (), _rows.end (), [&n] (Row const& w) { return w.pitch == n->note (); }))) {
			c->remove (n);
		}
	}
	for (auto const& row : _rows) {
		if (!heard (row)) {
			continue;
		}
		for (Sound const& s : sounds (row, end)) {
			c->add (Note (new Evoral::Note<Beats> (0, source_beats (s.at), Beats::from_double (s.length), s.pitch, s.velocity)));
		}
	}
	const std::string id = pattern_id (r);
	if (pattern && !past[id].count (_hash)) {
		past[id][_hash] = ARDOUR_UI::instance ()->gui_object_state->get_string (id, X_("values"));
		const size_t sp = past[id][_hash].find (' ');
		past[id][_hash].erase (0, sp == std::string::npos ? std::string::npos : sp + 1);
	}
	/* sync () has to see the rows as they are now */
	const Place was = _grab;
	_grab.row       = 0;
	m->apply_diff_command_as_commit (*session (), c);
	_grab = was;
	_hash = notes_hash ();
	save ();
	queue_draw ();
}

void
StepGrid::set_steps (int n)
{
	_steps = (int) limit (n, 1, 64);
	if (is_pattern (_region.lock ())) {
		store ();
	} else {
		from_notes ();
	}
	Setup ();
	queue_draw ();
}

void
StepGrid::set_rate (int i)
{
	_rate = (int) limit (i, 0, n_rates - 1);
	if (is_pattern (_region.lock ())) {
		store ();
	} else {
		from_notes ();
	}
	Setup ();
	queue_draw ();
}

/* ---- places ---- */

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

double
StepGrid::row_height (Row const& r) const
{
	return _row_h + (r.open ? r.shown.size () * (lane_h + 2) : 0);
}

double
StepGrid::row_y (int i) const
{
	double y = 8 - _sy;
	for (int k = 0; k < i; ++k) {
		y += row_height (_rows[k]) + row_gap;
	}
	return y;
}

double
StepGrid::all_height () const
{
	return row_y (_rows.size ()) + _sy + 8;
}

bool
StepGrid::place_at (double x, double y, Place& p) const
{
	double top = 8 - _sy;
	for (size_t i = 0; i < _rows.size (); ++i) {
		const double h = row_height (_rows[i]);
		if (y >= top && y < top + h) {
			p.row  = i;
			p.lane = y < top + _row_h ? -1 : (int) limit (floor ((y - top - _row_h) / (lane_h + 2)), 0, (int) _rows[i].shown.size () - 1);
			p.step = x < cell_x (0) ? -1 : (int) limit (floor ((x - cell_x (0)) / (cell_w () + 3)), 0, _steps - 1);
			return true;
		}
		top += h + row_gap;
	}
	return false;
}

/* parts of the head of a row: triangle, icon and name, M, S, rate, rotate and move */
enum Part { Open, Name, Mute, Solo, RowRate, RotateL, RotateR, Lower, Higher, n_parts };
static double const part_x[] = { 10, 24, 128, 150, 174, 212, 234, 256, 278, 300 };

int
StepGrid::part_at (double x) const
{
	for (int i = 0; i < n_parts; ++i) {
		if (x >= step_pad + part_x[i] && x < step_pad + part_x[i + 1]) {
			return i;
		}
	}
	return -1;
}

/* ---- painting ---- */

void
StepGrid::paint_head (cairo_t* cr, int i, double y)
{
	Row const&   r    = _rows[i];
	const double h    = row_height (r), yc = y + _row_h / 2;
	const Color  back = i == _focus ? 0x343434ff : 0x242424ff;
	fill_rounded (cr, step_pad, y, head_w, h, 5, back);
	fill_rect (cr, step_pad + head_w - 5, y, 5, h, back);
	fill_rounded (cr, step_pad, y, 8, h, 4, r.color);
	fill_rect (cr, step_pad + 4, y, 5, h, back);

	const bool   low = _row_h < 38; /* a single small line */
	const double ic  = low ? 16 : 23;
	auto         x   = [] (int p) { return step_pad + part_x[p]; };
	auto         hot = [&] (int p) { return _hover.row == i && _hover.lane < 0 && _part == p; };
	icon (cr, "derecha", x (Open) + 1, yc - 5, 10, hot (Open) ? 0xffffffff : 0x999999ff, back, 0, r.open ? 90 : 0);
	icon (cr, r.icon, x (Name), yc - ic / 2, ic, heard (r) ? r.color : 0x666666ff, back);
	const bool vel = _mode == 1 + Vel;
	text (cr, vel && i == _focus ? _("Velocity") : _(r.name.c_str ()), x (Name) + ic + 5, yc, low ? 11 : 12.5, heard (r) ? fg_text : fg_dim, Left, 300, 100 - ic - 7);
	const double b = std::min (18., _row_h - 6);
	for (int p : { (int) Mute, (int) Solo }) {
		const bool on = p == Mute ? r.mute : r.solo;
		fill_rounded (cr, x (p), yc - b / 2, 19, b, 4, on ? (p == Mute ? 0x1f9fb8ff : 0xd3a51aff) : hot (p) ? 0x555555ff : 0x424242ff);
		text (cr, p == Mute ? "M" : "S", x (p) + 9.5, yc, 11, on ? 0x111111ff : 0xccccccff, Center, 600);
	}
	text (cr, rate_name (r.rate < 0 ? _rate : r.rate), x (RowRate) + 17, yc, 11, hot (RowRate) ? 0xffffffff : r.rate < 0 ? 0x999999ff : fg_text, Center, 400, 0, Tabular);
	for (int p = RotateL; p <= Higher; ++p) {
		if (hot (p)) {
			fill_rounded (cr, x (p), yc - b / 2 - 1, 20, b + 2, 4, 0x4a4a4aff);
		}
		icon (cr, "derecha", x (p) + 4, yc - 6, 12, hot (p) ? 0xffffffff : 0xaaaaaaff, back, 0, p == RotateL ? 180 : p == RotateR ? 0 : p == Lower ? 90 : -90);
	}
	if (!r.open) {
		return;
	}
	double ly = y + _row_h;
	for (size_t l = 0; l < r.shown.size (); ++l, ly += lane_h + 2) {
		const bool over = _hover.row == i && _hover.lane == (int) l && _hover.step < 0;
		text (cr, r.shown[l] == Vel ? _("Velocity") : _(lanes[r.shown[l]].name), x (Mute) - 6, ly + lane_h / 2, 11.5, over ? fg_text : 0xbbbbbbff, Right);
		if (over) {
			icon (cr, "mas", step_pad + 34, ly + lane_h / 2 - 6, 12, _part == Name ? 0xffffffff : 0xaaaaaaff, back, 0, 0);
			icon (cr, "mas", step_pad + 14, ly + lane_h / 2 - 6, 12, _part == Open ? 0xffffffff : 0xaaaaaaff, back, 0, 45);
		}
		for (int p = RotateL; p <= Higher; ++p) {
			const bool on = over && _part == p;
			icon (cr, "derecha", x (p) + 5, ly + lane_h / 2 - 5, 10, on ? 0xffffffff : 0x888888ff, back, 0, p == RotateL ? 180 : p == RotateR ? 0 : p == Lower ? 90 : -90);
		}
	}
}

std::string
StepGrid::value_text (Row const& r, int lane, int k) const
{
	const int v = r.v[lane][k];
	switch (lane) {
		case Gate:
		case Chance:
			return string_compose ("%1%%", v);
		case Offset:
			return string_compose ("%1%2%%", v > 0 ? "+" : "", v);
		case Pitch:
			return note_name (fit_scale ((int) limit (r.pitch + v, 0, 127), _root, _scale));
		case Octave:
			return string_compose ("%1%2", v > 0 ? "+" : "", v);
		case Rate:
			return rate_name (v >= 0 ? v : r.rate >= 0 ? r.rate : _rate);
		case Tie:
		case Skip:
		case Loop:
			return "";
	}
	return string_compose ("%1", v);
}

/** @p lane -1: on or off, without values */
void
StepGrid::paint_step (cairo_t* cr, Row const& r, int row, int lane, int k, double y, double h)
{
	const double x = cell_x (k), cw = cell_w ();
	const bool   in  = k >= r.start && k < r.start + row_length (r) && !r.v[Skip][k];
	const int    vel = r.v[Vel][k];
	const Color  own = _by_region ? colors ().body : _row_colors ? r.color : 0x4a90d9ff;
	const bool   main = _hover.lane < 0 ? h == _row_h : false;
	const Color  dark = 0x161616ff;
	Color        off  = k % 8 >= 4 ? blend (own, 0x131313ff, .11) : blend (own, dark, .17);
	bool         held = false; /* a tie from before */
	for (int j = k - 1; j >= r.start && r.v[Tie][j]; --j) {
		if ((held = r.v[Vel][j])) {
			break;
		}
	}
	if (_hover.row == row && _hover.step == k && main) {
		off = blend (0xffffffff, off, .08);
	}
	const bool  sounds = vel && in && heard (r), live = r.now == k && sounds;
	const Color full   = sounds ? own : blend (own, dark, .4);

	if (lane == Loop) {
		fill_rounded (cr, x, y, cw, h, 4.5, in ? blend (own, dark, .55) : off);
		if (k == r.start || k == r.start + row_length (r) - 1) {
			fill_rounded (cr, k == r.start ? x : x + cw - 5, y, 5, h, 2.5, 0xf2c94cff);
		}
	} else if (lane == Skip) {
		fill_rounded (cr, x, y, cw, h, 4.5, r.v[Skip][k] ? 0x2a2a2aff : vel ? full : off);
		if (r.v[Skip][k]) {
			icon (cr, "mas", x + cw / 2 - 6, y + h / 2 - 6, 12, 0x999999ff, 0x2a2a2aff, 0, 45);
		}
	} else if (lane < 0 || lane == Tie || (!vel && lane == Vel)) {
		fill_rounded (cr, x, y, cw, h, 4.5, vel ? (live ? blend (0xffffffff, full, .3) : full) : held && in ? blend (own, dark, .6) : off);
	} else {
		/* a light line at the height of the value */
		LaneInfo const& l = lanes[lane];
		const double    f = (r.v[lane][k] - l.lo) / (double) (l.hi - l.lo), yl = y + 2 + (h - 4) * (1 - f);
		const bool      usual = lane != Vel && r.v[lane][k] == l.usual;
		fill_rounded (cr, x, y, cw, h, 4.5, vel ? blend (full, dark, .62) : off);
		if (vel) {
			cairo_save (cr);
			cairo_rectangle (cr, x, yl, cw, y + h - yl);
			cairo_clip (cr);
			fill_rounded (cr, x, y, cw, h, 4.5, full);
			cairo_restore (cr);
		}
		if (lane == Repeat && cw > 14 && r.v[Repeat][k] <= 8) {
			const int n = r.v[Repeat][k];
			for (int d = 0; d < n; ++d) {
				cairo_arc (cr, x + cw / 2 + (d - (n - 1) / 2.) * std::min (6., (cw - 6) / n), y + h - 6, 1.6, 0, 2 * M_PI);
			}
			set_color (cr, vel ? 0xffffffdd : 0xffffff55);
			cairo_fill (cr);
		} else if (vel) {
			fill_rect (cr, x + 2, limit (yl - .75, y + 1, y + h - 2.5), cw - 4, 1.5, 0xffffffcc);
		}
		if (cw > 24) {
			text (cr, value_text (r, lane, k), x + cw / 2, y + h / 2 - (lane == Repeat ? 3 : 0), 11.5, usual ? 0xffffff66 : vel ? 0xffffffff : 0xffffff77, Center, 400, cw - 2, Tabular);
		}
	}
	if (k < _steps - 1 && r.v[Tie][k] && (vel || held) && !r.v[Vel][k + 1] && (lane < 0 || lane == Tie)) {
		fill_rect (cr, x + cw - 4, y, 11, h, blend (own, dark, vel ? .8 : .6));
	}
	if (r.now == k) {
		rounded (cr, x + .5, y + .5, cw - 1, h - 1, 4.5);
		set_color (cr, live ? 0xffffffbb : 0xffffff44);
		cairo_set_line_width (cr, 1);
		cairo_stroke (cr);
	}
	if (main && _picked.count ({ row, k })) {
		rounded (cr, x + .75, y + .75, cw - 1.5, h - 1.5, 4.5);
		set_color (cr, 0xffffffdd);
		cairo_set_line_width (cr, 1.5);
		cairo_stroke (cr);
	}
}

void
StepGrid::paint (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x151515ff);
	_sy = limit (_sy, 0, all_height () - h);
	double y = 8 - _sy;
	for (size_t i = 0; i < _rows.size (); ++i) {
		Row const&   r  = _rows[i];
		const double rh = row_height (r);
		if (y < h && y + rh > 0) {
			paint_head (cr, i, y);
			for (int k = 0; k < _steps; ++k) {
				paint_step (cr, r, i, _mode - 1, k, y, _row_h);
			}
			for (size_t l = 0; r.open && l < r.shown.size (); ++l) {
				for (int k = 0; k < _steps; ++k) {
					paint_step (cr, r, i, r.shown[l], k, y + _row_h + l * (lane_h + 2), lane_h);
				}
			}
		}
		y += rh + row_gap;
	}
}

/* ---- changes ---- */

void
StepGrid::change_row (std::function<void (Row&)> f)
{
	if (_focus >= 0 && _focus < (int) _rows.size ()) {
		f (_rows[_focus]);
		store ();
	}
}

void
StepGrid::change_all (std::function<void (Row&)> f)
{
	for (auto& r : _rows) {
		f (r);
	}
	store ();
}

void
StepGrid::reset (Row& r, int lane)
{
	if (lane == Loop) {
		r.start = r.length = 0;
		return;
	}
	for (int k = 0; k < 64; ++k) {
		if (lane != Vel || r.v[Vel][k]) {
			r.v[lane][k] = lanes[lane].usual;
		}
	}
}

/** without a lane: which steps are on */
void
StepGrid::randomize (Row& r, int lane)
{
	for (int k = 0; k < _steps; ++k) {
		if (lane < 0) {
			r.v[Vel][k] = rand () % 3 ? 0 : 60 + rand () % 60;
			r.v[Tie][k] = 0;
		} else if (lane == Rate) {
			static int const some[] = { -1, 5, 6, 6, 7 };
			r.v[lane][k]            = some[rand () % 5];
		} else if (lane == Repeat) {
			r.v[lane][k] = rand () % 3 ? 1 : 2 + rand () % 3;
		} else if (lane == Tie || lane == Skip) {
			r.v[lane][k] = rand () % 4 == 0;
		} else if (lane != Loop && (lane != Vel || r.v[Vel][k])) {
			r.v[lane][k] = lanes[lane].lo + rand () % (lanes[lane].hi - lanes[lane].lo + 1);
		}
	}
	if (lane == Loop) {
		r.start  = 0;
		r.length = 2 + rand () % std::max (1, _steps - 1);
	}
}

void
StepGrid::copy_steps ()
{
	_step_clipboard.clear ();
	if (_picked.empty ()) {
		return;
	}
	int r0 = 1000, k0 = 1000;
	for (Cell const& c : _picked) {
		r0 = std::min (r0, c.first);
		k0 = std::min (k0, c.second);
	}
	for (Cell const& c : _picked) {
		std::vector<int> v;
		for (int l = 0; l < n_lanes; ++l) {
			v.push_back (_rows[c.first].v[l][c.second]);
		}
		_step_clipboard.push_back ({ { c.first - r0, c.second - k0 }, v });
	}
}

/** at the first selected step, or at the beginning of the row */
void
StepGrid::paste_steps ()
{
	int r0 = _focus, k0 = 0;
	if (!_picked.empty ()) {
		r0 = _picked.begin ()->first;
		k0 = _picked.begin ()->second;
	}
	_picked.clear ();
	for (auto const& c : _step_clipboard) {
		const int r = r0 + c.first.first, k = k0 + c.first.second;
		if (r < (int) _rows.size () && k < _steps) {
			for (int l = 0; l < n_lanes; ++l) {
				_rows[r].v[l][k] = c.second[l];
			}
			_picked.insert ({ r, k });
		}
	}
	store ();
}

void
StepGrid::clear_picked ()
{
	for (Cell const& c : _picked) {
		for (int l = 0; l < n_lanes; ++l) {
			_rows[c.first].v[l][c.second] = l == Vel ? 0 : lanes[l].usual;
		}
	}
	store ();
}

/** the selected ones again, after the last of them */
void
StepGrid::repeat_step ()
{
	copy_steps ();
	int r0 = 1000, last = -1;
	for (Cell const& c : _picked) {
		r0   = std::min (r0, c.first);
		last = std::max (last, c.second);
	}
	if (last < 0 || last + 1 >= _steps) {
		return;
	}
	_picked.clear ();
	_picked.insert ({ r0, last + 1 });
	paste_steps ();
}

/** to the next free key */
void
StepGrid::duplicate_row ()
{
	if (_focus >= (int) _rows.size ()) {
		return;
	}
	Row r = _rows[_focus];
	int p = r.pitch;
	do {
		p = (p + 1) % 128;
	} while (p != r.pitch && std::any_of (_rows.begin (), _rows.end (), [p] (Row const& o) { return o.pitch == p; }));
	const size_t n = _rows.size ();
	add_row (p);
	if (_rows.size () == n) {
		return;
	}
	Row& to  = _rows.back ();
	r.pitch  = to.pitch;
	r.name   = to.name;
	r.icon   = to.icon;
	r.color  = to.color;
	to       = r;
	std::rotate (_rows.begin () + _focus + 1, _rows.end () - 1, _rows.end ());
	++_focus;
	_picked.clear ();
	store ();
}

void
StepGrid::sort_rows (int by)
{
	_sorted = by;
	auto place = [] (Row const& r) {
		for (int i = 0; i < n_drums; ++i) {
			if (std::string (drums[i].icon) == r.icon) {
				return i;
			}
		}
		return n_drums;
	};
	std::stable_sort (_rows.begin (), _rows.end (), [&] (Row const& a, Row const& b) {
		const int ka = place (a), kb = place (b);
		if (ka != kb) {
			return _falling ? kb < ka : ka < kb;
		}
		if (by == 1) {
			return _falling ? b.pitch < a.pitch : a.pitch < b.pitch;
		}
		return by == 2 && (_falling ? b.name < a.name : a.name < b.name);
	});
	_picked.clear ();
	save ();
	queue_draw ();
}

std::string
StepGrid::template_file ()
{
	return Glib::build_filename (user_config_directory (), "logic_pattern");
}

void
StepGrid::save_template ()
{
	std::ofstream f (template_file ().c_str (), std::ios::trunc);
	f << as_text () << '\n';
}

/* ---- menus ---- */

void
StepGrid::values_menu (Gtk::Menu& m, std::function<void (int)> f)
{
	for (int l = 0; l < n_lanes; ++l) {
		if (can_use (Lane (l))) {
			item (m, _(lanes[l].name), [f, l] () { f (l); });
		}
	}
}

void
StepGrid::rate_menu (Gtk::Menu& m, int now, bool pattern_too, std::function<void (int)> f)
{
	if (pattern_too) {
		check_item (m, _("Pattern Step Rate"), now < 0, [f] () { f (-1); });
		separator (m);
	}
	for (int i = 0; i < n_rates; ++i) {
		if (i && i % 9 == 0) {
			separator (m);
		}
		check_item (m, rate_name (i), i == now, [f, i] () { f (i); });
	}
}

std::string
StepGrid::scale_text () const
{
	return _root < 0 ? std::string (_("Scale: Off")) : string_compose ("%1 %2", note_names[_root], _(note_scales[_scale].name));
}

void
StepGrid::scale_menu (Gtk::Menu& m)
{
	auto set = [this] (int root, int scale) {
		_root  = root;
		_scale = scale;
		store ();
		Setup ();
	};
	check_item (m, _("Off"), _root < 0, [set, this] () { set (-1, _scale); });
	Gtk::Menu* k = submenu (m, _("Key"));
	for (int i = 0; i < 12; ++i) {
		check_item (*k, note_names[i], _root == i, [set, this, i] () { set (i, _scale); });
	}
	separator (m);
	for (int i = 0; i < n_note_scales; ++i) {
		check_item (m, _(note_scales[i].name), _root >= 0 && _scale == i, [set, this, i] () { set (std::max (0, _root), i); });
	}
}

void
StepGrid::edit_menu (Gtk::Menu& m)
{
	const bool some = !_picked.empty (), row = _focus < (int) _rows.size ();
	action_item (m, "Editing", "undo", _("Undo"));
	action_item (m, "Editing", "redo", _("Redo"));
	separator (m);
	item (m, _("Cut"), [this] () { copy_steps (); clear_picked (); }, some);
	item (m, _("Copy"), [this] () { copy_steps (); }, some);
	item (m, _("Paste"), [this] () { paste_steps (); }, !_step_clipboard.empty ());
	item (m, _("Delete"), [this] () { clear_picked (); }, some);
	item (m, _("Repeat Step"), [this] () { repeat_step (); }, some);
	separator (m);
	item (m, _("Copy Row"), [this] () { _clipboard.assign (1, _rows[_focus]); }, row);
	item (m, _("Paste Row"), [this] () {
		change_row ([this] (Row& r) {
			Row n   = _clipboard[0];
			n.pitch = r.pitch;
			n.name  = r.name;
			n.icon  = r.icon;
			n.color = r.color;
			r       = n;
		});
	}, row && !_clipboard.empty ());
	item (m, _("Paste Steps"), [this] () {
		change_row ([this] (Row& r) {
			for (int l = 0; l < n_lanes; ++l) {
				r.v[l] = _clipboard[0].v[l];
			}
		});
	}, row && !_clipboard.empty ());
	item (m, _("Paste Row Settings"), [this] () {
		change_row ([this] (Row& r) {
			Row const& c = _clipboard[0];
			r.rate       = c.rate;
			r.start      = c.start;
			r.length     = c.length;
			r.mute       = c.mute;
			r.solo       = c.solo;
		});
	}, row && !_clipboard.empty ());
	item (m, _("Paste to New Row"), [this] () {
		const Row keep = _rows[_focus];
		Row       n    = _clipboard[0];
		n.pitch = keep.pitch;
		_rows[_focus] = n;
		_rows[_focus].name  = keep.name;
		_rows[_focus].icon  = keep.icon;
		_rows[_focus].color = keep.color;
		duplicate_row (); /* the copy keeps what was pasted */
		_rows[_focus - 1] = keep;
		store ();
	}, row && !_clipboard.empty ());
	item (m, _("Duplicate Row"), [this] () { duplicate_row (); }, row);
	item (m, _("Delete Row"), [this] () {
		change_row ([this] (Row& r) { std::fill (r.v[Vel].begin (), r.v[Vel].end (), 0); });
		_rows.erase (_rows.begin () + _focus);
		_focus = (int) limit (_focus, 0, (int) _rows.size () - 1);
		_picked.clear ();
		save ();
		queue_draw ();
	}, row);
	item (m, _("Delete Unused Rows"), [this] () {
		_rows.erase (std::remove_if (_rows.begin (), _rows.end (), [] (Row const& r) { return std::count (r.v[Vel].begin (), r.v[Vel].end (), 0) == 64; }), _rows.end ());
		_focus = 0;
		_picked.clear ();
		save ();
		queue_draw ();
	});
}

void
StepGrid::functions_menu (Gtk::Menu& m)
{
	const bool row = _focus < (int) _rows.size (), pattern = can_use (Pitch);
	auto       up  = [this] (int d) {
		change_all ([d] (Row& r) {
			for (int& v : r.v[Pitch]) {
				v = (int) limit (v + d, -12, 12);
			}
		});
	};
	auto oct = [this] (int d) {
		change_all ([d] (Row& r) {
			for (int& v : r.v[Octave]) {
				v = (int) limit (v + d, -3, 3);
			}
		});
	};
	item (m, _("Transpose +1 Semitone"), [up] () { up (1); }, pattern);
	item (m, _("Transpose -1 Semitone"), [up] () { up (-1); }, pattern);
	item (m, _("Transpose +1 Octave"), [oct] () { oct (1); }, pattern);
	item (m, _("Transpose -1 Octave"), [oct] () { oct (-1); }, pattern);
	item (m, _("Transpose to Project Key"), [this] () {
		int  tonic;
		bool minor;
		read_key (_editor.logic_key (), tonic, minor);
		_root  = tonic;
		_scale = minor ? 1 : 0;
		store ();
		Setup ();
	}, pattern);
	separator (m);
	item (m, _("Clear Step"), [this] () { clear_picked (); }, !_picked.empty ());
	item (m, _("Clear Row"), [this] () { change_row ([this] (Row& r) { clear_lanes (r); }); }, row);
	values_menu (*submenu (m, _("Clear Row Values")), [this] (int l) { change_row ([this, l] (Row& r) { reset (r, l); }); });
	values_menu (*submenu (m, _("Clear All Row Values")), [this] (int l) { change_all ([this, l] (Row& r) { reset (r, l); }); });
	item (m, _("Clear Pattern"), [this] () { change_all ([this] (Row& r) { clear_lanes (r); }); });
	separator (m);
	item (m, _("Randomize Row"), [this] () { change_row ([this] (Row& r) { randomize (r, -1); }); }, row);
	values_menu (*submenu (m, _("Randomize Row Values")), [this] (int l) { change_row ([this, l] (Row& r) { randomize (r, l); }); });
	values_menu (*submenu (m, _("Randomize All Row Values")), [this] (int l) { change_all ([this, l] (Row& r) { randomize (r, l); }); });
	separator (m);
	item (m, _("Save as Default Pattern Template"), [this] () { save_template (); }, pattern);
	item (m, _("Revert to Default Pattern Template"), [] () { ::g_unlink (template_file ().c_str ()); }, Glib::file_test (template_file (), Glib::FILE_TEST_EXISTS));
}

void
StepGrid::view_menu (Gtk::Menu& m)
{
	item (m, _("Zoom Focused Row"), [this] () {
		for (int i = 0; i < (int) _rows.size (); ++i) {
			_rows[i].open = i == _focus && !_rows[i].open;
		}
		_sy += row_y (_focus) - 8;
		save ();
		queue_draw ();
	});
	Gtk::Menu* e = submenu (m, _("Set Edit Mode To"));
	check_item (*e, _("On/Off"), !_mode, [this] () { set_mode (0); });
	for (int l = 0; l < n_lanes; ++l) {
		check_item (*e, _(lanes[l].name), _mode == 1 + l, [this, l] () { set_mode (1 + l); });
		e->items ().back ().set_sensitive (can_use (Lane (l)));
	}
	Gtk::Menu* s = submenu (m, _("Row Height"));
	static struct { char const* name; double h; } const sizes[] = { { N_("Small"), 26 }, { N_("Medium"), 46 }, { N_("Large"), 72 } };
	for (auto const& z : sizes) {
		const double h = z.h;
		check_item (*s, _(z.name), _row_h == h, [this, h] () {
			_row_h = h;
			queue_draw ();
		});
	}
	separator (m);
	check_item (m, _("Show Row Colors"), _row_colors && !_by_region, [this] () {
		_row_colors = !_row_colors || _by_region;
		_by_region  = false;
		queue_draw ();
	});
	Gtk::Menu* c = submenu (m, _("Set Step Color"));
	check_item (*c, _("By Region"), _by_region, [this] () { _by_region = true; queue_draw (); });
	check_item (*c, _("By Row"), !_by_region, [this] () { _by_region = false; queue_draw (); });
	separator (m);
	Gtk::Menu* o = submenu (m, _("Sort Rows"));
	static char const* const kinds[] = { N_("By Kind"), N_("By Kind and Note"), N_("By Kind and Name") };
	for (int i = 0; i < 3; ++i) {
		check_item (*o, _(kinds[i]), _sorted == i, [this, i] () { sort_rows (i); });
	}
	separator (*o);
	for (int i = 0; i < 2; ++i) {
		check_item (*o, i ? _("Descending") : _("Ascending"), _falling == (bool) i, [this, i] () {
			_falling = i;
			sort_rows (std::max (0, _sorted));
		});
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

/** right button on a row */
void
StepGrid::row_menu (int row)
{
	_focus       = row;
	Gtk::Menu* m = fresh (_menu);
	edit_menu (*m);
	separator (*m);
	Row const& r = _rows[row];
	if (can_use (Loop)) {
		Gtk::Menu* l = submenu (*m, _("Row Length"));
		check_item (*l, _("Pattern Length"), !r.length, [this] () { change_row ([] (Row& o) { o.length = 0; }); });
		for (int n : { 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15, 16, 24, 32, 48, 64 }) {
			check_item (*l, string_compose (_("%1 Steps"), n), r.length == n, [this, n] () { change_row ([n] (Row& o) { o.start = std::min (o.start, 64 - n); o.length = n; }); });
		}
	}
	m->popup (3, gtk_get_current_event_time ());
}

/** @p lane is the place among those that are shown */
void
StepGrid::lane_menu (int row, int lane)
{
	Gtk::Menu* m = fresh (_menu);
	for (int l = 0; l < n_lanes; ++l) {
		auto const& s = _rows[row].shown;
		if (l == Loop || std::find (s.begin (), s.end (), l) != s.end ()) {
			continue;
		}
		item (*m, _(lanes[l].name), [this, row, lane, l] () {
			_rows[row].shown.insert (_rows[row].shown.begin () + lane + 1, l);
			save ();
			queue_draw ();
		}, can_use (Lane (l)));
	}
	m->popup (1, gtk_get_current_event_time ());
}

/* ---- mouse ---- */

bool
StepGrid::on_button_press_event (GdkEventButton* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	Place        p;
	take_keys ();
	if (!place_at (x, y, p)) {
		if (ev->button == 3) {
			add_row_menu ();
		}
		_picked.clear ();
		queue_draw ();
		return true;
	}
	Row& r = _rows[p.row];
	if (ev->button == 3) {
		if (ev->type == GDK_BUTTON_PRESS) {
			row_menu (p.row);
		}
		return true;
	}
	if (ev->type == GDK_2BUTTON_PRESS && p.step >= 0) {
		/* a value goes back to the usual one */
		const int l = p.lane < 0 ? _mode - 1 : r.shown[p.lane];
		if (l >= 0 && l != Tie && l != Skip && l != Loop) {
			r.v[l][p.step] = lanes[l].usual;
			store ();
		}
		return true;
	}
	if (ev->type != GDK_BUTTON_PRESS) {
		return true;
	}
	_focus = p.row;
	if (p.step < 0) {
		const int part = part_at (x);
		if (p.lane >= 0) {
			std::vector<int>& v = r.v[r.shown[p.lane]];
			const int         n = row_length (r), a = r.start, l = r.shown[p.lane];
			if (part == Open) {
				r.shown.erase (r.shown.begin () + p.lane);
				save ();
			} else if (part == Name && x < step_pad + 50) {
				lane_menu (p.row, p.lane);
			} else if (l != Loop && (part == RotateL || part == RotateR)) {
				std::rotate (v.begin () + a, v.begin () + a + (part == RotateL ? 1 : n - 1), v.begin () + a + n);
				store ();
			} else if (l != Loop && (part == Lower || part == Higher)) {
				for (int k = a; k < a + n; ++k) {
					if (l != Vel || v[k]) {
						v[k] = (int) limit (v[k] + (part == Higher ? 1 : -1) * (lanes[l].hi > 40 ? 5 : 1), lanes[l].lo, lanes[l].hi);
					}
				}
				store ();
			}
			queue_draw ();
			return true;
		}
		const int n = row_length (r), a = r.start;
		switch (part) {
			case Open:
				if (r.shown.empty ()) {
					r.shown = { Vel, Repeat, Pitch, Octave };
				}
				r.open = !r.open;
				save ();
				break;
			case Mute:
				r.mute = !r.mute;
				store ();
				break;
			case Solo:
				r.solo = !r.solo;
				store ();
				break;
			case RowRate:
				if (can_use (Rate)) {
					Gtk::Menu* m = fresh (_menu);
					rate_menu (*m, r.rate, true, [this] (int i) { change_row ([i] (Row& o) { o.rate = i; }); });
					m->popup (1, ev->time);
				}
				break;
			case RotateL:
			case RotateR:
				for (int l = 0; l < n_lanes; ++l) {
					std::rotate (r.v[l].begin () + a, r.v[l].begin () + a + (part == RotateL ? 1 : n - 1), r.v[l].begin () + a + n);
				}
				store ();
				break;
			case Lower:
			case Higher:
				/* the value of the edit mode, for all the row */
				{
					const int l = _mode > 1 && _mode - 1 != Loop ? _mode - 1 : (int) Vel;
					for (int k = a; k < a + n; ++k) {
						if (l != Vel || r.v[Vel][k]) {
							r.v[l][k] = (int) limit (r.v[l][k] + (part == Higher ? 1 : -1) * (lanes[l].hi > 40 ? 5 : 1), lanes[l].lo, lanes[l].hi);
						}
					}
				}
				store ();
				break;
			default:
				audition (r.pitch, 100);
				break;
		}
		queue_draw ();
		return true;
	}

	const Cell c (p.row, p.step);
	if ((ev->state & GDK_SHIFT_MASK) && p.lane < 0) {
		if (!_picked.erase (c)) {
			_picked.insert (c);
		}
		queue_draw ();
		return true;
	}
	const int l = p.lane < 0 ? _mode - 1 : r.shown[p.lane];
	_grab      = p;
	_grab_last = p.step;
	_grab_y    = y;
	_grab_all.clear ();
	if (l < 0) {
		_picked.clear ();
		_picked.insert (c);
		_grab_on           = !r.v[Vel][p.step];
		r.v[Vel][p.step]   = _grab_on ? lanes[Vel].usual : 0;
		if (_grab_on) {
			audition (r.pitch, lanes[Vel].usual);
		} else {
			r.v[Tie][p.step] = 0;
		}
	} else if (l == Tie || l == Skip) {
		_grab_on       = !r.v[l][p.step];
		r.v[l][p.step] = _grab_on;
	} else if (l == Loop) {
		/* the end that is nearest goes to the pointer */
		const int end = r.start + row_length (r) - 1;
		_grab_on      = abs (p.step - r.start) < abs (p.step - end);
	} else {
		if (!_picked.count (c) || p.lane >= 0) {
			_picked.clear ();
			_picked.insert (c);
		}
		for (Cell const& i : _picked) {
			_grab_all.push_back ({ i, _rows[i.first].v[l][i.second] });
		}
	}
	queue_draw ();
	return true;
}

bool
StepGrid::on_motion_notify_event (GdkEventMotion* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	Place        p;
	if (_grab.row >= 0) {
		Row&      r = _rows[_grab.row];
		const int l = _grab.lane < 0 ? _mode - 1 : r.shown[_grab.lane];
		const int k = (int) limit (floor ((x - cell_x (0)) / (cell_w () + 3)), 0, _steps - 1);
		/* a quick pointer jumps over some steps */
		const int from = std::min (k, _grab_last), to = std::max (k, _grab_last);
		_grab_last     = k;
		if (l < 0) {
			for (int i = from; i <= to; ++i) {
				if (_grab_on && !r.v[Vel][i]) {
					r.v[Vel][i] = lanes[Vel].usual;
				} else if (!_grab_on) {
					r.v[Vel][i] = r.v[Tie][i] = 0;
				}
			}
		} else if (l == Tie || l == Skip) {
			for (int i = from; i <= to; ++i) {
				r.v[l][i] = _grab_on;
			}
		} else if (l == Loop) {
			const int end = r.start + row_length (r) - 1;
			if (_grab_on) {
				r.start = std::min (k, end);
			}
			r.length = (_grab_on ? end : std::max (k, r.start)) - r.start + 1;
		} else {
			for (auto const& c : _grab_all) {
				if (l != Vel || c.second) {
					_rows[c.first.first].v[l][c.first.second] = (int) limit (rint (c.second + (_grab_y - y) * lanes[l].per_pixel), lanes[l].lo, lanes[l].hi);
				}
			}
		}
		queue_draw ();
		return true;
	}
	const bool in   = place_at (x, y, p);
	const int  part = in && p.step < 0 ? part_at (x) : -1;
	if (!(p == _hover) || part != _part) {
		_hover = p;
		_part  = part;
		static char const* const tips[] = { N_("Show or hide the values of the row"), "", N_("Mute"), N_("Solo"), N_("Step Rate"), N_("Rotate Left"), N_("Rotate Right"), N_("Decrement Value"), N_("Increment Value") };
		std::string t = part < 0 ? "" : p.lane < 0 || part > Solo ? _(tips[part]) : part == Open ? _("Remove Subrow") : part == Name ? _("Add Subrow") : "";
		if (in && p.step >= 0) {
			Row const& r = _rows[p.row];
			const int  l = p.lane < 0 ? _mode - 1 : r.shown[p.lane];
			t            = l >= 0 && l != Loop && l != Tie && l != Skip && (l != Vel || r.v[Vel][p.step]) ? string_compose ("%1: %2", _(lanes[l].name), value_text (r, l, p.step)) : "";
		}
		set_tip (t);
		queue_draw ();
	}
	return false;
}

bool
StepGrid::on_button_release_event (GdkEventButton*)
{
	stop_audition ();
	if (_grab.row >= 0) {
		const int row = _grab.row, l = _grab.lane < 0 ? _mode - 1 : _rows[row].shown[_grab.lane];
		/* without moving: the step goes on or off, as in Logic */
		if (l == Vel) {
			int& v = _rows[row].v[Vel][_grab.step];
			if (_grab_all.size () == 1 && v == _grab_all[0].second) {
				v = v ? 0 : lanes[Vel].usual;
			}
		}
		_grab = Place ();
		store ();
	}
	return true;
}

bool
StepGrid::on_leave_notify_event (GdkEventCrossing*)
{
	_hover = Place ();
	_part  = -1;
	queue_draw ();
	return false;
}

bool
StepGrid::on_scroll_event (GdkEventScroll* ev)
{
	const bool up = ev->direction == GDK_SCROLL_UP;
	if (ev->state & GDK_CONTROL_MASK) {
		_row_h = limit (_row_h + (up ? 4 : -4), 24, 90);
	} else {
		_sy += up ? -50 : 50;
	}
	queue_draw ();
	return true;
}

bool
StepGrid::key (GdkEventKey* ev)
{
	const bool ctrl = ev->state & GDK_CONTROL_MASK, alt = ev->state & GDK_MOD1_MASK, shift = ev->state & GDK_SHIFT_MASK;
	switch (ev->keyval) {
		case GDK_Delete:
		case GDK_BackSpace:
			if (_picked.empty ()) {
				return false;
			}
			clear_picked ();
			return true;
		case GDK_c:
		case GDK_x:
			if (!ctrl || _picked.empty ()) {
				return false;
			}
			copy_steps ();
			if (ev->keyval == GDK_x) {
				clear_picked ();
			}
			return true;
		case GDK_v:
			if (!ctrl || _step_clipboard.empty ()) {
				return false;
			}
			paste_steps ();
			return true;
		case GDK_r:
			if (!ctrl || _picked.empty ()) {
				return false;
			}
			repeat_step ();
			return true;
		case GDK_d:
			if (!ctrl) {
				return false;
			}
			duplicate_row ();
			return true;
		case GDK_a:
			if (!ctrl) {
				return false;
			}
			for (int i = 0; i < (int) _rows.size (); ++i) {
				for (int k = 0; k < _steps; ++k) {
					if (_rows[i].v[Vel][k]) {
						_picked.insert ({ i, k });
					}
				}
			}
			queue_draw ();
			return true;
		case GDK_Up:
		case GDK_Down:
			if (!alt || !can_use (Pitch)) {
				return false;
			}
			{
				const int l = shift ? Octave : Pitch, d = ev->keyval == GDK_Up ? 1 : -1;
				change_row ([l, d] (Row& r) {
					for (int& v : r.v[l]) {
						v = (int) limit (v + d, lanes[l].lo, lanes[l].hi);
					}
				});
			}
			return true;
	}
	return false;
}

/* ---- the bar ---- */

class StepSequencer::Info : public Piece
{
public:
	Info (StepGrid& g) : _grid (g) {}
	void   set (std::string const& n)
	{
		_name = n;
		resized ();
	}
	double width () const { return std::min (240., text_width (_name, 13, 500) + text_width (tail (), 13)); }
	double height () const { return 26; }
	void   paint (cairo_t* cr, double w, double h)
	{
		const double t = text_width (tail (), 13), x = text (cr, _name, 0, h / 2, 13, 0xbbbbbbff, Left, 500, w - t);
		text (cr, tail (), x, h / 2, 13, 0xbbbbbbff);
	}

private:
	std::string tail () const { return string_compose (_(" \u00b7 %1 Steps"), _grid.steps ()); }
	StepGrid&   _grid;
	std::string _name;
};

StepSequencer::StepSequencer (Editor& e)
	: _bar (40, 12, 12, 9)
	, _grid (e)
{
	_bar.set_background (0x222222ff);
	_menus = _bar.add (new Group (Group::Segments));
	static char const* const names[] = { N_("Edit"), N_("Functions"), N_("View") };
	for (int i = 0; i < 3; ++i) {
		_menus->add_text (_(names[i]), "", [this, i] () {
			Gtk::Menu* m = fresh (_menu);
			i == 0 ? _grid.edit_menu (*m) : i == 1 ? _grid.functions_menu (*m) : _grid.view_menu (*m);
			_menus->menu_below (*m, _menus->left_of (i));
		}, true);
	}
	_info = _bar.add (new Info (_grid));
	_info->set_min_bar (900);
	_bar.add_space ();
	_modes = _bar.add (new Group (Group::Segments));
	_modes->add_text (_("On/Off"), "", [this] () { _grid.set_mode (0); }, false, 66);
	_modes->add_text (_("Velocity / Value"), _("Edit Mode\nChooses what is changed in each step."), [this] () {
		Gtk::Menu* m = fresh (_menu);
		for (int l = 0; l < StepGrid::n_lanes; ++l) {
			check_item (*m, _(StepGrid::lanes[l].name), _grid.mode () == 1 + l, [this, l] () { _grid.set_mode (1 + l); });
			m->items ().back ().set_sensitive (_grid.can_use (StepGrid::Lane (l)));
		}
		_modes->menu_below (*m, _modes->left_of (1));
	}, true, 140);
	for (int i = 0; i < 2; ++i) {
		_modes->set_on_color (i, c_on);
	}
	_bar.add_space ();
	_scale = _bar.add (new Group (Group::Segments));
	_scale->add_text (_("Scale: Off"), _("Scale Quantize\nThe notes of the steps go to those of a scale."), [this] () {
		Gtk::Menu* m = fresh (_menu);
		_grid.scale_menu (*m);
		_scale->menu_below (*m);
	}, true);
	_scale->set_min_bar (1000);
	_length = _bar.add (new Group (Group::Segments));
	_length->add_text ("/16", _("Step Rate\nLength of the steps of the pattern."), [this] () {
		Gtk::Menu* m = fresh (_menu);
		_grid.rate_menu (*m, _grid.rate (), false, [this] (int i) { _grid.set_rate (i); });
		_length->menu_below (*m);
	}, true);
	_length->add_text (_("Pattern Length"), "", [this] () {
		Gtk::Menu* m = fresh (_menu);
		for (int n : { 12, 16, 24, 32, 36, 48, 64 }) {
			check_item (*m, string_compose (_("%1 Steps"), n), _grid.steps () == n, [this, n] () { _grid.set_steps (n); });
		}
		_length->menu_below (*m, _length->left_of (1));
	}, true);
	_add = _bar.add (new Group (Group::Segments));
	_add->add ("mas", _("Add Row"), [this] () { _grid.add_row_menu (); });
	pack_start (_bar, false, false);
	pack_start (_grid, true, true);
	_bar.show ();
	_grid.show ();
	_grid.Setup.connect ([this] () { setup (); });
	setup ();
}

void
StepSequencer::setup ()
{
	const int m = _grid.mode ();
	_modes->set_active (0, !m);
	_modes->set_active (1, m);
	_modes->set_text (1, _(StepGrid::lanes[m ? m - 1 : 0].name));
	_scale->set_text (0, _grid.scale_text ());
	_length->set_text (0, StepGrid::rate_name (_grid.rate ()));
	_bar.relayout ();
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
