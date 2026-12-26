/*
 * OpenLogic - Score
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <map>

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

static const double space = 9; /* between two lines of a staff */

Score::Score (Editor& e)
	: MidiEditor (e)
	, _z (72)
	, _sx (0)
	, _grab_y (0)
	, _dn (0)
{
}

void
Score::set_region (std::shared_ptr<MidiRegion> r, std::shared_ptr<MidiTrack> t)
{
	_sx = 0;
	_held.reset ();
	MidiEditor::set_region (r, t);
}

double
Score::playhead_x () const
{
	const double ph = playhead ();
	return ph < 0 ? -10 : rint (x_of (ph) * scale ()) / scale ();
}

/** sharps of the key signature, negative: flats */
int
Score::sharps () const
{
	int  tonic;
	bool minor;
	read_key (_editor.logic_key (), tonic, minor);
	const int s = ((minor ? tonic + 3 : tonic) * 7) % 12;
	return s > 6 ? s - 12 : s;
}

/** the bars have some room after their line */
double
Score::x_of (double b) const
{
	const int    bpb = beats_per_bar ();
	const double bar = floor (b / bpb + 1e-6);
	return 118 + abs (sharps ()) * 9 + bar * (bpb * _z + 22) + (b - bar * bpb) * _z - _sx;
}

static int const step_sharp[] = { 0, 0, 1, 1, 2, 3, 3, 4, 4, 5, 5, 6 }, step_flat[] = { 0, 1, 1, 2, 2, 3, 4, 4, 5, 5, 6, 6 };
static int const natural[]    = { 0, 2, 4, 5, 7, 9, 11 };

/** degree in the staff counted from C-2, and the alteration */
static void
spell (int pitch, int sharps, int& step, int& alter)
{
	const int  pc   = pitch % 12;
	int        s    = (sharps < 0 ? step_flat : step_sharp)[pc], o = pitch / 12;
	if (sharps >= 6 && pc == 5) {
		s = 2; /* E sharp */
	} else if (sharps <= -6 && pc == 11) {
		s = 0; /* C flat */
		++o;
	}
	alter = pitch - (o * 12 + natural[s]);
	step  = o * 7 + s;
}

static int
in_signature (int step, int sharps)
{
	static int const order_sharp[] = { 3, 0, 4, 1, 5, 2, 6 }, order_flat[] = { 6, 2, 5, 1, 4, 0, 3 };
	for (int i = 0; i < abs (sharps); ++i) {
		if ((sharps > 0 ? order_sharp : order_flat)[i] == step % 7) {
			return sharps > 0 ? 1 : -1;
		}
	}
	return 0;
}

static void
accidental (cairo_t* cr, int a, double x, double y, Color c)
{
	set_color (cr, c);
	cairo_set_line_width (cr, 1.1);
	if (a > 0) {
		for (int i = 0; i < 2; ++i) {
			cairo_move_to (cr, x - 1.6 + i * 3.4, y - 11 - i);
			cairo_line_to (cr, x - 1.6 + i * 3.4, y + 12 - i);
		}
		cairo_stroke (cr);
		cairo_set_line_width (cr, 2.6);
		for (int i = -1; i < 2; i += 2) {
			cairo_move_to (cr, x - 4, y + i * 4 + 1.4);
			cairo_line_to (cr, x + 4, y + i * 4 - 1.4);
		}
		cairo_stroke (cr);
	} else if (a < 0) {
		cairo_move_to (cr, x - 3, y - 17);
		cairo_line_to (cr, x - 3, y + 6);
		cairo_curve_to (cr, x + 2, y + 3, x + 4, y - 1, x + 2.6, y - 3.4);
		cairo_curve_to (cr, x + 1.2, y - 5.4, x - 1.6, y - 4, x - 3, y - 1.6);
		cairo_stroke (cr);
	} else {
		cairo_move_to (cr, x - 2.4, y - 13);
		cairo_line_to (cr, x - 2.4, y + 4.6);
		cairo_move_to (cr, x + 2.4, y - 4.6);
		cairo_line_to (cr, x + 2.4, y + 13);
		cairo_stroke (cr);
		cairo_set_line_width (cr, 2.4);
		for (int i = -1; i < 2; i += 2) {
			cairo_move_to (cr, x - 2.4, y + i * 4 + .8);
			cairo_line_to (cr, x + 2.4, y + i * 4 - .8);
		}
		cairo_stroke (cr);
	}
}

static void
treble_clef (cairo_t* cr, double x, double g, Color c)
{
	/* g: height of the G line, which the spiral goes around */
	set_color (cr, c);
	cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
	cairo_set_line_width (cr, 2);
	cairo_move_to (cr, x + 1, g + 4);
	cairo_curve_to (cr, x - 6, g + 1, x - 4, g - 8, x + 3, g - 8);
	cairo_curve_to (cr, x + 12, g - 8, x + 12, g + 9, x + 1, g + 9);
	cairo_curve_to (cr, x - 13, g + 9, x - 14, g - 8, x - 4, g - 18);
	cairo_curve_to (cr, x + 4, g - 26, x + 8, g - 32, x + 6, g - 40);
	cairo_curve_to (cr, x + 4, g - 47, x - 2, g - 40, x - 2, g - 32);
	cairo_curve_to (cr, x - 1, g - 18, x + 5, g + 8, x + 5, g + 17);
	cairo_curve_to (cr, x + 5, g + 25, x - 5, g + 25, x - 5, g + 19);
	cairo_stroke (cr);
	cairo_arc (cr, x - 3, g + 18.5, 2.8, 0, 2 * M_PI);
	cairo_fill (cr);
	cairo_set_line_cap (cr, CAIRO_LINE_CAP_BUTT);
}

static void
bass_clef (cairo_t* cr, double x, double f, Color c)
{
	set_color (cr, c);
	cairo_arc (cr, x - 6, f, 3.4, 0, 2 * M_PI);
	cairo_fill (cr);
	cairo_move_to (cr, x - 9, f - 1);
	cairo_curve_to (cr, x - 8, f - 12, x + 8, f - 12, x + 7, f + 2);
	cairo_curve_to (cr, x + 6, f + 13, x - 2, f + 20, x - 10, f + 24);
	cairo_curve_to (cr, x - 1, f + 17, x + 3, f + 10, x + 3, f + 1);
	cairo_curve_to (cr, x + 3, f - 8, x - 4, f - 10, x - 9, f - 1);
	cairo_fill (cr);
	for (int i = -1; i < 2; i += 2) {
		cairo_arc (cr, x + 12, f + i * space / 2, 1.8, 0, 2 * M_PI);
		cairo_fill (cr);
	}
}

/** @p top is the first line of the staff */
static void
rest (cairo_t* cr, double value, double x, double top, Color c)
{
	const double m = top + 2 * space;
	set_color (cr, c);
	if (value >= 4) {
		fill_rect (cr, x - 6, top + space, 13, space / 2, c);
	} else if (value >= 2) {
		fill_rect (cr, x - 6, m - space / 2, 13, space / 2, c);
	} else if (value >= 1) {
		cairo_set_line_width (cr, 2.4);
		cairo_move_to (cr, x - 2, m - 13);
		cairo_line_to (cr, x + 4, m - 5);
		cairo_line_to (cr, x - 2, m + 1);
		cairo_line_to (cr, x + 4, m + 8);
		cairo_curve_to (cr, x - 3, m + 5, x - 4, m + 10, x + 1, m + 14);
		cairo_stroke (cr);
	} else {
		cairo_set_line_width (cr, 1.4);
		const int hooks = value >= .5 ? 1 : 2;
		cairo_move_to (cr, x + 5, m - 5);
		cairo_line_to (cr, x - 1, m + 4 + hooks * 5);
		cairo_stroke (cr);
		for (int i = 0; i < hooks; ++i) {
			const double y = m - 4 + i * space, xx = x - i * 3;
			cairo_move_to (cr, xx + 4.4, y);
			cairo_curve_to (cr, xx + 1, y + 3.6, xx - 2, y + 3, xx - 3, y);
			cairo_stroke (cr);
			cairo_arc (cr, xx - 2.6, y - .6, 2.2, 0, 2 * M_PI);
			cairo_fill (cr);
		}
	}
	if (value == 3 || value == 1.5 || value == .75) {
		cairo_arc (cr, x + 11, m - space / 2, 1.7, 0, 2 * M_PI);
		cairo_fill (cr);
	}
}

/** the longest value that fits */
static double
note_value (double l)
{
	static double const values[] = { 4, 3, 2, 1.5, 1, .75, .5, .25 };
	for (double v : values) {
		if (l >= v - .01) {
			return v;
		}
	}
	return .25;
}

void
Score::staff (cairo_t* cr, std::vector<Note> const& ns, bool bass, double top, double w)
{
	const Color ink = 0x1b1b1bff, blue = 0x1a62e0ff;
	const int   bpb = beats_per_bar (), sh = sharps ();
	const double len = ceil (region_length () / bpb - .001) * bpb, bottom = top + 4 * space;
	const int    low = bass ? 4 * 7 + 4 : 5 * 7 + 2; /* the last line: G2 or E4 with C-2 as 0 */
	auto         y_of = [&] (int step) { return bottom - (step - low) * space / 2; };

	for (int i = 0; i < 5; ++i) {
		fill_rect (cr, 14, rint (top + i * space), std::min (w, x_of (len) - 12) - 14, 1, 0x555555ff);
	}
	bass ? bass_clef (cr, 34 - _sx, top + space, ink) : treble_clef (cr, 34 - _sx, top + 3 * space, ink);
	static int const sharp_at[] = { 8, 5, 9, 6, 3, 7, 4 }, flat_at[] = { 4, 7, 3, 6, 2, 5, 1 };
	for (int i = 0; i < abs (sh); ++i) {
		const int s = (sh > 0 ? sharp_at : flat_at)[i] - (bass ? 2 : 0);
		accidental (cr, sh, 60 + i * 9 - _sx, bottom - s * space / 2, ink);
	}
	const double tx = 72 + abs (sh) * 9 - _sx;
	const Meter& mt = TempoMap::use ()->meter_at (timepos_t (Beats::from_double (region_position ())));
	text (cr, string_compose ("%1", (int) mt.divisions_per_bar ()), tx, top + space, 23, ink, Center, 700, 0, Display);
	text (cr, string_compose ("%1", (int) mt.note_value ()), tx, top + 3 * space, 23, ink, Center, 700, 0, Display);
	for (double b = bpb; b <= len; b += bpb) {
		fill_rect (cr, rint (x_of (b) - 14), top, b == len ? 3 : 1, 4 * space, 0x333333ff);
	}

	/* chords, on a grid of sixteenths */
	std::map<int, std::vector<Note> > by_time;
	for (auto const& n : ns) {
		by_time[(int) rint (at (n) * 4)].push_back (n);
	}
	std::vector<Chord> chords;
	auto fill = [&] (double a, double b, std::vector<Note> const& notes) {
		while (b - a > .01) {
			const double room = std::min (b - a, (floor (a / bpb + 1e-6) + 1) * bpb - a);
			double       v    = note_value (room);
			/* inside of a beat, up to the next one */
			const double in = a - floor (a + 1e-6);
			if (in > .01 && v > 1 - in + .01) {
				v = note_value (1 - in);
			}
			chords.push_back ({ a, v, notes, !notes.empty () && b - a - v > .01 });
			a += v;
		}
	};
	double now = 0;
	for (auto i = by_time.begin (); i != by_time.end (); ++i) {
		const double a = i->first / 4.;
		auto         nx = std::next (i);
		double       l  = .25;
		for (auto const& n : i->second) {
			l = std::max (l, rint (length_of (n) * 4) / 4);
		}
		const double lim_end = nx == by_time.end () ? len : nx->first / 4.;
		double       end     = std::min (a + l, lim_end);
		if (lim_end - end < .26 && lim_end - a <= 4) {
			end = lim_end; /* small gaps are the player's touch, not rests */
		}
		if (a > now + .01) {
			fill (now, a, std::vector<Note> ());
		}
		fill (a, end, i->second);
		now = end;
	}
	if (now < len) {
		fill (now, len, std::vector<Note> ());
	}

	/* drawing */
	std::map<int, int> altered; /* accidentals that hold in the bar */
	int                bar = -1;
	struct Stem {
		double at, x, y, tip, value;
		bool   up;
	};
	std::vector<Stem> stems;
	for (auto const& c : chords) {
		const double x = x_of (c.at) + 8;
		if ((int) floor (c.at / bpb + 1e-6) != bar) {
			bar = (int) floor (c.at / bpb + 1e-6);
			altered.clear ();
		}
		if (c.notes.empty ()) {
			if (x > 60 && x < w) {
				rest (cr, c.value, c.value >= 4 ? x + bpb * _z / 2 - 8 : x, top, ink);
			}
			continue;
		}
		int    lo = 1000, hi = -1000, prev = -1000;
		bool   shifted = false;
		std::vector<Note> sorted (c.notes);
		std::sort (sorted.begin (), sorted.end (), [] (Note const& a, Note const& b) { return a->note () < b->note (); });
		for (auto const& n : sorted) {
			int step, alter;
			spell ((int) limit (n->note () + (_held && _selected.count (n) ? _dn : 0), 0, 127), sh, step, alter);
			lo = std::min (lo, step);
			hi = std::max (hi, step);
			const double y   = y_of (step);
			const Color  col = _selected.count (n) ? blue : ink;
			shifted          = step - prev == 1 && !shifted;
			prev             = step;
			const double hx  = x + (shifted ? 11 : 0);
			auto         k   = altered.find (step);
			if (alter != (k == altered.end () ? in_signature (step, sh) : k->second)) {
				accidental (cr, alter, x - 13, y, col);
				altered[step] = alter;
			}
			for (int s = low - 2; s >= step; s -= 2) {
				fill_rect (cr, x - 9, rint (y_of (s)), 18, 1, 0x555555ff);
			}
			for (int s = low + 10; s <= step; s += 2) {
				fill_rect (cr, x - 9, rint (y_of (s)), 18, 1, 0x555555ff);
			}
			cairo_save (cr);
			cairo_translate (cr, hx, y);
			cairo_rotate (cr, -.35);
			cairo_scale (cr, c.value >= 4 ? 7 : 6, 4.1);
			cairo_arc (cr, 0, 0, 1, 0, 2 * M_PI);
			cairo_restore (cr);
			set_color (cr, col);
			if (c.value >= 2) {
				cairo_set_line_width (cr, 1.8);
				cairo_stroke (cr);
			} else {
				cairo_fill (cr);
			}
			if (c.value == 3 || c.value == 1.5 || c.value == .75) {
				cairo_arc (cr, hx + 11, y - ((step - low) % 2 == 0 ? space / 2 : 0), 1.7, 0, 2 * M_PI);
				cairo_fill (cr);
			}
			if (c.tied) {
				const double x2 = x_of (c.at + c.value) + 8;
				cairo_set_line_width (cr, 1.4);
				cairo_move_to (cr, hx + 7, y + 6);
				cairo_curve_to (cr, hx + 12, y + 12, x2 - 12, y + 12, x2 - 7, y + 6);
				cairo_stroke (cr);
			}
			_heads.push_back ({ hx, y, n });
		}
		if (c.value < 4) {
			const bool up = (lo + hi) / 2. < low + 4;
			stems.push_back ({ c.at, up ? x + 5.6 : x - 5.6, y_of (up ? lo : hi), y_of (up ? hi : lo) + (up ? -31 : 31), c.value, up });
		}
	}
	/* stems; short notes of a beat share their beam */
	for (size_t i = 0; i < stems.size ();) {
		size_t j = i + 1;
		if (stems[i].value < 1) {
			while (j < stems.size () && stems[j].value < 1 && floor (stems[j].at + 1e-6) == floor (stems[i].at + 1e-6)) {
				++j;
			}
		}
		set_color (cr, ink);
		if (j - i > 1) {
			int ups = 0;
			for (size_t k = i; k < j; ++k) {
				ups += stems[k].up ? 1 : -1;
			}
			const bool up  = ups >= 0;
			double     tip = up ? 1e9 : -1e9;
			for (size_t k = i; k < j; ++k) {
				Stem& s = stems[k];
				if (s.up != up) {
					s.x += up ? 11.2 : -11.2;
					const double head = s.tip + (s.up ? 31 : -31);
					s.tip             = s.y + (up ? -31 : 31);
					s.y               = head;
					s.up              = up;
				}
				tip = up ? std::min (tip, s.tip) : std::max (tip, s.tip);
			}
			const double x1 = stems[i].x, x2 = stems[j - 1].x;
			fill_rect (cr, x1 - .7, up ? tip : tip - 4.5, x2 - x1 + 1.4, 4.5, ink);
			for (size_t k = i; k < j; ++k) {
				fill_rect (cr, stems[k].x - .7, std::min (tip, stems[k].y), 1.4, fabs (stems[k].y - tip), ink);
				if (stems[k].value < .5) {
					const bool   next = k + 1 < j && stems[k + 1].value < .5, before = k > i && stems[k - 1].value < .5;
					const double a = stems[k].x, b = next ? stems[k + 1].x : before ? a : k + 1 < j ? a + 8 : a - 8;
					fill_rect (cr, std::min (a, b), up ? tip + 7 : tip - 11.5, fabs (b - a), 4.5, ink);
				}
			}
		} else {
			Stem const& s = stems[i];
			fill_rect (cr, s.x - .7, std::min (s.tip, s.y), 1.4, fabs (s.y - s.tip), ink);
			for (int f = 0; f < (s.value < .5 ? 2 : s.value < 1 ? 1 : 0); ++f) {
				const double d = s.up ? 1 : -1, y = s.tip + d * f * 7;
				cairo_move_to (cr, s.x, y);
				cairo_curve_to (cr, s.x + 1, y + d * 8, s.x + 11, y + d * 9, s.x + 7, y + d * 20);
				cairo_curve_to (cr, s.x + 9, y + d * 12, s.x + 3, y + d * 9, s.x, y + d * 7);
				cairo_close_path (cr);
				set_color (cr, ink);
				cairo_fill (cr);
			}
		}
		i = j;
	}
}

void
Score::paint (cairo_t* cr, double w, double h)
{
	const int    bpb = beats_per_bar ();
	const double len = ceil (region_length () / bpb - .001) * bpb;
	_sx = limit (_sx, 0, x_of (len) + _sx - w + 20);
	fill_rect (cr, 0, 0, w, h, 0x171717ff);
	fill_rounded (cr, 0, 0, std::min (w, x_of (len) + 4), h, 0, 0xf4f3efff);
	_heads.clear ();
	std::vector<Note> high, low;
	for (auto const& n : notes ()) {
		(n->note () < 60 ? low : high).push_back (n);
	}
	if (std::shared_ptr<MidiRegion> r = _region.lock ()) {
		text (cr, r->name (), 16, 16, 13, 0x333333ff, Left, 500, w - 32);
	}
	if (!low.empty () && !high.empty ()) {
		const double gap = 4 * space + 58, y = std::max (56., h / 2 - gap / 2 - 2 * space);
		staff (cr, high, false, y, w);
		staff (cr, low, true, y + gap, w);
		fill_rect (cr, 14 - _sx, y, 1.4, gap + 4 * space, 0x222222ff);
		cairo_set_line_width (cr, 2.4);
		set_color (cr, 0x222222ff);
		const double t = y, b = y + gap + 4 * space, m = (t + b) / 2;
		cairo_move_to (cr, 11 - _sx, t);
		cairo_curve_to (cr, 2 - _sx, t + 20, 12 - _sx, m - 16, 4 - _sx, m);
		cairo_curve_to (cr, 12 - _sx, m + 16, 2 - _sx, b - 20, 11 - _sx, b);
		cairo_stroke (cr);
	} else {
		staff (cr, low.empty () ? high : low, !low.empty (), std::max (56., h / 2 - 2 * space), w);
	}
	fill_rect (cr, playhead_x (), 0, 1.5, h, 0x1a62e0ff);
}

bool
Score::on_button_press_event (GdkEventButton* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	take_keys ();
	if (ev->type != GDK_BUTTON_PRESS || ev->button != 1) {
		return true;
	}
	double best = 9;
	_held.reset ();
	for (auto const& i : _heads) {
		const double d = hypot (i.x - x, i.y - y);
		if (d < best) {
			best  = d;
			_held = i.note;
		}
	}
	if (!_held || (!(ev->state & GDK_SHIFT_MASK) && !_selected.count (_held))) {
		_selected.clear ();
	}
	if (_held) {
		_selected.insert (_held);
		audition (_held->note (), _held->velocity ());
	}
	_grab_y = y;
	_dn     = 0;
	Changed ();
	queue_draw ();
	return true;
}

bool
Score::on_motion_notify_event (GdkEventMotion* ev)
{
	if (!_held) {
		return false;
	}
	const int d = (int) rint ((_grab_y - ev->y / scale ()) / (space / 3.5));
	if (d != _dn) {
		_dn = d;
		audition ((int) limit (_held->note () + d, 0, 127), _held->velocity ());
		queue_draw ();
	}
	return true;
}

bool
Score::on_button_release_event (GdkEventButton*)
{
	stop_audition ();
	const int d = _dn;
	_held.reset ();
	_dn = 0;
	if (d) {
		transpose (d);
	}
	return true;
}

bool
Score::on_scroll_event (GdkEventScroll* ev)
{
	const int d = ev->direction == GDK_SCROLL_UP || ev->direction == GDK_SCROLL_LEFT ? -1 : 1;
	if (ev->state & GDK_CONTROL_MASK) {
		_z = limit (_z * (d < 0 ? 1.1 : 1 / 1.1), 40, 200);
	} else {
		_sx += d * 60;
	}
	queue_draw ();
	return true;
}

} // namespace Logic
