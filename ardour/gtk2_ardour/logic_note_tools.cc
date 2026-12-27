/*
 * OpenLogic - what the menus of the Piano Roll do to the notes, and its velocity lane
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

#include "ardour/automation_control.h"
#include "ardour/automation_list.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/midi_track.h"
#include "ardour/session.h"
#include "ardour/tempo.h"

#include "editor.h"
#include "logic_dialogs.h"
#include "logic_editors.h"
#include "logic_menus.h"
#include "logic_notes.h"
#include "logic_widgets.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace Temporal;

namespace Logic {

static const double shortest = 1 / 64.;

/** one step to undo. @p f changes the place, the length and the key of each
 * note, and returns false for those that go away. With @p more, new notes */
void
MidiEditor::edit_notes (std::string const& name, bool only_selected, std::function<bool (Note const&, double&, double&, int&)> f, std::vector<Copy> const& more)
{
	std::shared_ptr<MidiModel> m = model ();
	if (!m || !session ()) {
		return;
	}
	typedef MidiModel::NoteDiffCommand Diff;
	const std::vector<Note> s   = only_selected && !_selected.empty () ? selected () : notes ();
	Diff*                   c   = m->new_note_diff_command (name);
	bool                    any = false;
	for (auto const& n : s) {
		const double a0 = at (n), l0 = length_of (n);
		double       a = a0, l = l0;
		int          p = n->note ();
		if (f && !f (n, a, l, p)) {
			c->remove (n);
			_selected.erase (n);
			any = true;
			continue;
		}
		if (fabs (a - a0) > 1e-4) {
			c->change (n, Diff::StartTime, source_beats (a));
			any = true;
		}
		if (fabs (l - l0) > 1e-4) {
			c->change (n, Diff::Length, Beats::from_double (std::max (shortest, l)));
			any = true;
		}
		if (p != n->note ()) {
			c->change (n, Diff::NoteNumber, (uint8_t) limit (p, 0, 127));
			any = true;
		}
	}
	for (Copy const& k : more) {
		Note n (new Evoral::Note<Beats> (k.like->channel (), source_beats (k.at), Beats::from_double (std::max (shortest, k.length)), k.like->note (), k.like->velocity ()));
		c->add (n);
		_selected.insert (n);
		any = true;
	}
	if (any) {
		m->apply_diff_command_as_commit (*session (), c);
	} else {
		delete c;
	}
	Changed ();
	queue_draw ();
}

void
MidiEditor::scale_length (double k)
{
	edit_notes (_("change note length"), true, [k] (Note const&, double&, double& l, int&) {
		l *= k;
		return true;
	});
}

void
MidiEditor::set_length (double beats)
{
	edit_notes (_("change note length"), true, [beats] (Note const&, double&, double& l, int&) {
		l = beats;
		return true;
	});
}

/** the start or the end of the notes goes to the playhead */
void
MidiEditor::trim_to_playhead (bool start)
{
	const double ph = playhead ();
	if (ph < 0) {
		return;
	}
	edit_notes (_("trim notes"), true, [ph, start] (Note const&, double& a, double& l, int&) {
		const double end = a + l;
		if (start ? ph < end - shortest : ph > a + shortest) {
			l = start ? end - ph : ph - a;
			a = start ? ph : a;
		}
		return true;
	});
}

/** each note lasts until the next one. @p overlap: those that are longer stay */
void
MidiEditor::force_legato (bool to_selected, bool overlap)
{
	std::vector<double> starts;
	for (auto const& n : to_selected ? selected () : notes ()) {
		starts.push_back (at (n));
	}
	std::sort (starts.begin (), starts.end ());
	const double end = region_length ();
	edit_notes (_("force legato"), true, [&] (Note const&, double& a, double& l, int&) {
		auto         i    = std::upper_bound (starts.begin (), starts.end (), a + 1e-4);
		const double next = i == starts.end () ? to_selected ? a + l : end : *i;
		l                 = overlap ? std::max (l, next - a) : next - a;
		return true;
	});
}

/** @p what 0: with the selected ones, 1: with the next one, 2: only with the same key */
void
MidiEditor::remove_overlaps (int what)
{
	const std::vector<Note> all = what == 0 ? selected () : notes ();
	edit_notes (_("remove overlaps"), what != 0, [&] (Note const& n, double& a, double& l, int& p) {
		for (auto const& o : all) {
			if (o != n && (what != 2 || o->note () == p) && at (o) > a + 1e-4 && at (o) < a + l) {
				l = at (o) - a;
			}
		}
		return true;
	});
}

void
MidiEditor::split_notes (std::function<std::vector<double> (double a, double l)> where)
{
	std::vector<Copy> more;
	const std::vector<Note> s = _selected.empty () ? notes () : selected ();
	for (auto const& n : s) {
		std::vector<double> cuts;
		const double        a = at (n), end = a + length_of (n);
		for (double c : where (a, end - a)) {
			if (c > a + shortest && c < end - shortest) {
				cuts.push_back (c);
			}
		}
		std::sort (cuts.begin (), cuts.end ());
		for (size_t i = 0; i < cuts.size (); ++i) {
			more.push_back ({ n, cuts[i], (i + 1 < cuts.size () ? cuts[i + 1] : end) - cuts[i] });
		}
	}
	if (more.empty ()) {
		return;
	}
	edit_notes (_("split notes"), true, [&] (Note const& n, double& a, double& l, int&) {
		for (Copy const& k : more) {
			if (k.like == n) {
				l = std::min (l, k.at - a);
			}
		}
		return true;
	}, more);
}

void
MidiEditor::split_at_playhead ()
{
	const double ph = playhead ();
	split_notes ([ph] (double, double) { return std::vector<double> (1, ph); });
}

void
MidiEditor::split_in (int parts)
{
	split_notes ([parts] (double a, double l) {
		std::vector<double> v;
		for (int i = 1; i < parts; ++i) {
			v.push_back (a + l * i / parts);
		}
		return v;
	});
}

/** the selected notes of each key become one */
void
MidiEditor::join_notes ()
{
	const std::vector<Note> s = selected ();
	edit_notes (_("join notes"), true, [&] (Note const& n, double& a, double& l, int& p) {
		double end = a + l;
		for (auto const& o : s) {
			if (o == n || o->note () != p) {
				continue;
			}
			if (at (o) < a - 1e-6 || (fabs (at (o) - a) <= 1e-6 && o < n)) {
				return false; /* that one has it all */
			}
			end = std::max (end, at (o) + length_of (o));
		}
		l = end - a;
		return true;
	});
}

/** the selected notes again, after them */
void
MidiEditor::repeat_notes (int times)
{
	const std::vector<Note> s = selected ();
	if (s.empty ()) {
		return;
	}
	double a = 1e9, b = 0;
	for (auto const& n : s) {
		a = std::min (a, at (n));
		b = std::max (b, at (n) + length_of (n));
	}
	/* until a whole division, so that they go on in time */
	const double      every = std::max (.25, ceil ((b - a) * 4 - 1e-3) / 4), end = region_length ();
	std::vector<Copy> more;
	for (int t = 1; t <= times; ++t) {
		for (auto const& n : s) {
			if (at (n) + t * every < end - 1e-4) {
				more.push_back ({ n, at (n) + t * every, length_of (n) });
			}
		}
	}
	_selected.clear ();
	edit_notes (_("repeat notes"), false, 0, more);
}

void
MidiEditor::move_to_playhead ()
{
	const double ph = head ();
	double       a  = 1e9;
	for (auto const& n : selected ()) {
		a = std::min (a, at (n));
	}
	if (a < 1e9 && ph >= 0) {
		nudge_notes (ph - a);
	}
}

void
MidiEditor::nudge_notes (double d)
{
	double a = 1e9;
	for (auto const& n : _selected.empty () ? notes () : selected ()) {
		a = std::min (a, at (n));
	}
	d = std::max (d, -a);
	edit_notes (_("move notes"), true, [d] (Note const&, double& p, double&, int&) {
		p += d;
		return true;
	});
}

/** their ends */
void
MidiEditor::nudge_length (double d)
{
	edit_notes (_("change note length"), true, [d] (Note const&, double&, double& l, int&) {
		l = std::max (std::min (l, shortest), l + d);
		return true;
	});
}

/** all the notes inside the region, which stays. What goes out comes in by the other end */
void
MidiEditor::rotate_notes (double d)
{
	const double len = region_length ();
	edit_notes (_("rotate notes"), false, [d, len] (Note const&, double& a, double&, int&) {
		a = fmod (a + d + 4 * len, len);
		return true;
	});
}

/** the time between the two ends of the selection */
void
MidiEditor::stretch_notes (double from, double to, double new_from, double new_to)
{
	const double k = (new_to - new_from) / std::max (1e-6, to - from);
	edit_notes (_("stretch notes"), true, [=] (Note const&, double& a, double& l, int&) {
		a = std::max (0., new_from + (a - from) * k);
		l *= k;
		return true;
	});
}

/** @p what 0: repeated, 1: out of the region, 2: not selected */
void
MidiEditor::delete_events (int what)
{
	const std::vector<Note> all = notes ();
	const double            end = region_length ();
	edit_notes (_("delete notes"), false, [&] (Note const& n, double& a, double& l, int& p) {
		if (what == 2) {
			return _selected.count (n) > 0;
		}
		if (what == 1) {
			l = std::min (l, end - a);
			return true;
		}
		for (auto const& o : all) {
			if (o == n) {
				return true;
			}
			if (o->note () == p && fabs (at (o) - a) < 1e-3) {
				return false;
			}
		}
		return true;
	});
}

/** each note lasts what the pedal holds it */
void
MidiEditor::pedal_to_length ()
{
	std::shared_ptr<MidiModel> m = model ();
	std::shared_ptr<MidiRegion> r = _region.lock ();
	if (!m || !r) {
		return;
	}
	const double                                   end = region_length ();
	std::map<int, std::shared_ptr<Evoral::ControlList> > pedals;
	for (int ch = 0; ch < 16; ++ch) {
		std::shared_ptr<Evoral::Control> c = m->control (Evoral::Parameter (MidiCCAutomation, ch, 64), false);
		if (c && c->list () && !c->list ()->empty ()) {
			pedals[ch] = c->list ();
		}
	}
	if (pedals.empty ()) {
		notice (_("There are no sustain pedal events in the region"));
		return;
	}
	edit_notes (_("pedal to note length"), true, [&] (Note const& n, double& a, double& l, int&) {
		auto i = pedals.find (n->channel ());
		if (i != pedals.end ()) {
			double e = a + l;
			while (e < end && i->second->eval (timepos_t (source_beats (e))) >= 64) {
				e += 1 / 32.;
			}
			l = std::min (end, e) - a;
		}
		return true;
	});
}

void
MidiEditor::select_overlapped ()
{
	const std::vector<Note> all = notes ();
	select ([&] (Note const& n) {
		for (auto const& o : all) {
			if (o != n && at (o) < at (n) + length_of (n) - 1e-4 && at (n) < at (o) + length_of (o) - 1e-4 && o->note () == n->note ()) {
				return true;
			}
		}
		return false;
	});
}

void
MidiEditor::select_like (Like what)
{
	const std::vector<Note> all = notes (), some = selected ();
	std::set<int>           keys;
	for (auto const& n : some) {
		keys.insert (what == SameName ? n->note () % 12 : what == SamePitch ? n->note () : n->channel ());
	}
	double first = 1e9;
	for (auto const& n : some) {
		first = std::min (first, at (n));
	}
	if (what == FollowingPitch) {
		keys.clear ();
		for (auto const& n : some) {
			keys.insert (n->note ());
		}
	}
	select ([&] (Note const& n) {
		if (what == Following || what == FollowingPitch) {
			return at (n) > first - 1e-4 && (what == Following || keys.count (n->note ()) > 0);
		}
		if (what == Highest || what == Lowest) {
			/* of those that begin together */
			for (auto const& o : all) {
				if (fabs (at (o) - at (n)) < 1e-3 && (what == Highest ? o->note () > n->note () : o->note () < n->note ())) {
					return false;
				}
			}
			return true;
		}
		return keys.count (what == SameName ? n->note () % 12 : what == SamePitch ? n->note () : n->channel ()) > 0;
	});
}

void
MidiEditor::select_beside (int by)
{
	std::vector<Note> all = notes ();
	std::sort (all.begin (), all.end (), [this] (Note const& a, Note const& b) { return at (a) != at (b) ? at (a) < at (b) : a->note () < b->note (); });
	int to = -1;
	for (int i = 0; i < (int) all.size (); ++i) {
		if (_selected.count (all[i]) && (to < 0 || by > 0)) {
			to = i;
		}
	}
	if (all.empty ()) {
		return;
	}
	to           = std::max (0, std::min ((int) all.size () - 1, to < 0 ? 0 : to + by));
	const Note n = all[to];
	select ([n] (Note const& o) { return o == n; });
	audition (n->note (), n->velocity ());
}

/** in each chord the highest note has the channel 1, the next one the 2 */
void
MidiEditor::voices_to_channels ()
{
	std::shared_ptr<MidiModel> m = model ();
	if (!m) {
		return;
	}
	const std::vector<Note>     all = _selected.empty () ? notes () : selected ();
	MidiModel::NoteDiffCommand* cmd = m->new_note_diff_command (_("set MIDI channel to voice number"));
	for (auto const& n : all) {
		int voice = 0;
		for (auto const& o : all) {
			voice += fabs (at (o) - at (n)) < 1e-3 && o->note () > n->note ();
		}
		cmd->change (n, MidiModel::NoteDiffCommand::Channel, (uint8_t) std::min (15, voice));
	}
	m->apply_diff_command_as_commit (*session (), cmd);
	queue_draw ();
}

/* ---- names ---- */

char const*
drum_name (int pitch)
{
	static char const* const names[] = {
		"Kick 2", "Kick", "Rim", "Snare", "Clap", "Snare 2", "Low Tom", "Hi-Hat", "Low Tom 2", "Pedal Hi-Hat", "Tom", "Open Hi-Hat", "Mid Tom", "High Tom 2", "Crash", "High Tom",
		"Ride", "China", "Ride Bell", "Tambourine", "Splash", "Cowbell", "Crash 2", "Vibraslap", "Ride 2", "High Bongo", "Low Bongo", "Mute Conga", "High Conga", "Low Conga",
		"High Timbale", "Low Timbale", "High Agogo", "Low Agogo", "Cabasa", "Shaker", "Short Whistle", "Long Whistle", "Short Guiro", "Long Guiro", "Claves", "High Block", "Low Block",
		"Mute Cuica", "Open Cuica", "Mute Triangle", "Open Triangle"
	};
	return pitch >= 35 && pitch <= 81 ? names[pitch - 35] : "";
}

/* ---- the lane with the velocities ---- */

void
NoteGrid::paint_velocities (cairo_t* cr, double w, double h)
{
	const double x0 = grid_x (), y0 = h - lane_h;
	cairo_save (cr);
	cairo_rectangle (cr, ins_w, y0, w - ins_w, lane_h);
	cairo_clip (cr);
	fill_rect (cr, ins_w, y0, w - ins_w, lane_h, 0x1a1a1aff);
	fill_rect (cr, ins_w, y0, w - ins_w, 1, 0x000000ff);
	text (cr, "127", x0 - 6, y0 + 10, 9.5, 0x888888ff, Right);
	text (cr, "0", x0 - 6, h - 8, 9.5, 0x888888ff, Right);
	cairo_rectangle (cr, x0, y0, w - x0, lane_h);
	cairo_clip (cr);
	text (cr, _("Note Velocity"), x0 + 8, y0 + 11, 10.5, 0x777777ff);
	fill_rect (cr, x0, y0 + lane_h / 2, w - x0, 1, 0xffffff10);
	for (int pass = 0; pass < 2; ++pass) {
		for (auto const& n : notes ()) {
			const bool sel = _selected.count (n);
			if (sel != (pass == 1)) {
				continue;
			}
			int v = n->velocity ();
			for (auto const& p : _velocities) {
				if (p.first == n && (_grab == VelocitySlider || _grab == VelocityTool || _grab == VelocityLane)) {
					v = (int) limit (p.second + _dn, 1, 127);
				}
			}
			const double x = x0 + at (n) * _z - _sx, y = velocity_y (v);
			if (x < x0 - 6 || x > w + 6) {
				continue;
			}
			const Color c = note_color (n, v, sel, false);
			fill_rect (cr, x - .75, y, 1.5, h - y, c);
			fill_rect (cr, x, y - .5, std::max (3., length_of (n) * _z - 1), 1, (c & 0xffffff00) | 0x60);
			cairo_arc (cr, x, y, sel ? 4.5 : 3.8, 0, 2 * M_PI);
			set_color (cr, c);
			cairo_fill (cr);
		}
	}
	cairo_restore (cr);
}

double
NoteGrid::velocity_y (int v) const
{
	return design_height () - 5 - (lane_h - 14) * v / 127.;
}

NoteGrid::Note
NoteGrid::velocity_at (double x, double y) const
{
	Note   found;
	double best = 7;
	for (auto const& n : notes ()) {
		const double dx = fabs (grid_x () + at (n) * _z - _sx - x), top = velocity_y (n->velocity ());
		const double d = y >= top - 6 ? dx + (y < top + 6 ? 0 : 2) : 99;
		if (d < best || (d == best && _selected.count (n))) {
			best  = d;
			found = n;
		}
	}
	return found;
}

/* ---- time handles ---- */

/** the ends of the selected notes, or of all */
bool
NoteGrid::handles_at (double& a, double& b) const
{
	a = 1e9;
	b = -1;
	for (auto const& n : _selected.empty () ? notes () : selected ()) {
		a = std::min (a, at (n));
		b = std::max (b, at (n) + length_of (n));
	}
	return b > a;
}

void
NoteGrid::paint_handles (cairo_t* cr, double h)
{
	double a, b;
	if (!_handles || !handles_at (a, b)) {
		return;
	}
	a += _grab == HandleLeft ? _db : 0;
	b += _grab == HandleRight ? _db : 0;
	for (int i = 0; i < 2; ++i) {
		const double x = grid_x () + (i ? b : a) * _z - _sx;
		fill_rect (cr, i ? x : x - 1, grid_y (), 1, h - grid_y (), 0xf2c94cff);
		fill_rounded (cr, i ? x : x - 8, grid_y () + 4, 8, 26, 3, 0xf2c94cff);
	}
}

/* ---- length of a step of the grid ---- */

double
NoteGrid::snap_beats () const
{
	switch (_snap) {
		case SnapValue:
			return _snap_value;
		case SnapTicks:
			return 1 / 960.;
		case SnapFrames:
			if (session ()) {
				const double bpm = TempoMap::use ()->metric_at (timepos_t (Beats::from_double (std::max (0., region_position ())))).tempo ().quarter_notes_per_minute ();
				return bpm / 60 / session ()->timecode_frames_per_second ();
			}
			break;
		case SnapQuantize:
			return step ();
		default:
			break;
	}
	return 0;
}

void
NoteGrid::set_key_height (double k)
{
	/* the key in the middle stays there */
	const double mid = (_sy + view_h () / 2) / key_h;
	key_h            = limit (k, 8, 32);
	_sy              = mid * key_h - view_h () / 2;
	clamp ();
	queue_draw ();
}

/** the notes go back to where they were played */
void
NoteGrid::undo_quantize ()
{
	const int q = _q;
	_q          = 0;
	if (q) {
		run_quantize ();
	}
}

/* ---- MIDI Transform ---- */

static char const* const transforms[] = {
	N_("Fixed Note Length"), N_("Maximum Note Length"), N_("Minimum Note Length"), N_("Random Pitch"), N_("Random Velocity"), N_("Crescendo"), N_("Scale Velocity"),
	N_("Fixed Velocity"), N_("Velocity Limiter"), N_("Humanize"), N_("Reverse Position"), N_("Reverse Pitch"), N_("Exact Quantize"), N_("Double Speed"), N_("Half Speed")
};

void
midi_transform_items (Gtk::Menu& m, MidiEditor& e)
{
	for (int i = 0; i < (int) (sizeof (transforms) / sizeof (transforms[0])); ++i) {
		item (m, _(transforms[i]), [&e, i] () { e.transform (i); });
	}
}

/** the presets of the window MIDI Transform, with the values that they bring */
void
MidiEditor::transform (int what)
{
	const std::vector<Note> s = _selected.empty () ? notes () : selected ();
	if (s.empty ()) {
		return;
	}
	const char* const name = _(transforms[what]);
	double            a = 1e9, b = 0;
	int               lo = 127, hi = 0;
	for (auto const& n : s) {
		a  = std::min (a, at (n));
		b  = std::max (b, at (n) + length_of (n));
		lo = std::min<int> (lo, n->note ());
		hi = std::max<int> (hi, n->note ());
	}
	auto velocities = [&] (std::function<double (Note const&)> f) {
		std::vector<std::pair<Note, int> > v;
		for (auto const& n : s) {
			v.push_back ({ n, (int) limit (rint (f (n)), 1, 127) });
		}
		set_velocity (v);
	};
	auto lengths = [&] (std::function<double (double)> f) {
		edit_notes (name, true, [&] (Note const&, double&, double& l, int&) {
			l = f (l);
			return true;
		});
	};
	switch (what) {
		case 0:
			lengths ([] (double) { return .25; });
			break;
		case 1:
			lengths ([] (double l) { return std::min (l, .25); });
			break;
		case 2:
			lengths ([] (double l) { return std::max (l, .25); });
			break;
		case 3:
			edit_notes (name, true, [&] (Note const&, double&, double&, int& p) {
				p = lo + rand () % (hi - lo + 1);
				return true;
			});
			break;
		case 4:
			velocities ([] (Note const&) { return 1. + rand () % 127; });
			break;
		case 5:
			velocities ([&] (Note const& n) { return 20 + 100 * (at (n) - a) / std::max (1e-6, b - a); });
			break;
		case 6:
			velocities ([] (Note const& n) { return n->velocity () * 1.2; });
			break;
		case 7:
			velocities ([] (Note const&) { return 80.; });
			break;
		case 8:
			velocities ([] (Note const& n) { return limit (n->velocity (), 20, 100); });
			break;
		case 9:
			humanize ();
			break;
		case 10:
			edit_notes (name, true, [&] (Note const&, double& t, double& l, int&) {
				t = a + b - t - l;
				return true;
			});
			break;
		case 11:
			edit_notes (name, true, [&] (Note const&, double&, double&, int& p) {
				p = lo + hi - p;
				return true;
			});
			break;
		case 12:
			edit_notes (name, true, [] (Note const&, double& t, double&, int&) {
				t = rint (t * 4) / 4;
				return true;
			});
			break;
		case 13:
			stretch_notes (a, b, a, (a + b) / 2);
			break;
		case 14:
			stretch_notes (a, b, a, 2 * b - a);
			break;
	}
}

} // namespace Logic
