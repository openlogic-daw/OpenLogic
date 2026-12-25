/*
 * OpenLogic - Piano Roll, Step Sequencer, Score and Smart Tempo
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

#include <ydk/gdkkeysyms.h>

#include "ardour/analyser.h"
#include "ardour/audioregion.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/midi_source.h"
#include "ardour/midi_track.h"
#include "ardour/minibpm.h"
#include "ardour/playlist.h"
#include "ardour/session.h"
#include "ardour/tempo.h"

#include "pbd/stateful_diff_command.h"

#include "editor.h"
#include "logic_editors.h"
#include "logic_menus.h"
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

static const Color fg_text = 0xecececff;
static const Color fg_dim  = 0x999999ff;
static const Color c_on    = 0x025ca1ff;

static char const* const note_names[] = { "C", "C\u266f", "D", "D\u266f", "E", "F", "F\u266f", "G", "G\u266f", "A", "A\u266f", "B" };

static bool
black_key (int n)
{
	n %= 12;
	return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
}

static std::string
note_name (int n)
{
	return string_compose ("%1%2", note_names[n % 12], n / 12 - 2);
}

static double
limit (double v, double lo, double hi)
{
	return std::max (lo, std::min (std::max (lo, hi), v));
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

static Color
blend (Color a, Color b, double t)
{
	Color o = 0xff;
	for (int s = 8; s <= 24; s += 8) {
		o |= (Color) lrint (((a >> s) & 0xff) * t + ((b >> s) & 0xff) * (1 - t)) << s;
	}
	return o;
}

struct Grid {
	char const* name;
	double      beats;
};
static Grid const grids[] = {
	{ N_("Off"), 0 },
	{ "1/1 Note", 4 }, { "1/2 Note", 2 }, { "1/4 Note", 1 }, { "1/8 Note", .5 }, { "1/16 Note", .25 }, { "1/32 Note", .125 }, { "1/64 Note", .0625 },
	{ "1/4 Triplet (1/6)", 2 / 3. }, { "1/8 Triplet (1/12)", 1 / 3. }, { "1/16 Triplet (1/24)", 1 / 6. }, { "1/32 Triplet (1/48)", 1 / 12. }
};
static const int n_grids = sizeof (grids) / sizeof (grids[0]), grid_16 = 5;

/** Key of the project: tonic 0..11 and minor */
static void
read_key (std::string const& k, int& tonic, bool& minor)
{
	static int const letters[] = { 9, 11, 0, 2, 4, 5, 7 };
	tonic = k.empty () || k[0] < 'A' || k[0] > 'G' ? 0 : letters[k[0] - 'A'];
	if (k.find ('#') != std::string::npos || k.find ("\u266f") != std::string::npos) {
		++tonic;
	} else if ((k.size () > 1 && k[1] == 'b') || k.find ("\u266d") != std::string::npos) {
		tonic += 11;
	}
	tonic %= 12;
	minor = k.find ("min") != std::string::npos;
}

/* ---- keys ---- */

static MidiEditor* key_target = 0;

bool
editor_key (GdkEventKey* ev)
{
	return key_target && key_target->get_mapped () && key_target->key (ev);
}

bool
typing (Gtk::Window& w)
{
	Gtk::Widget* f = w.get_focus ();
	return f && (GTK_IS_ENTRY (f->gobj ()) || GTK_IS_TEXT_VIEW (f->gobj ()));
}

void
editor_unfocus ()
{
	key_target = 0;
}

/* ---- common parts ---- */

MidiEditor::MidiEditor (Editor& e)
	: Area (-1, 60)
	, _editor (e)
	, _sounding (-1)
	, _sounding_channel (0)
	, _state (0)
{
}

MidiEditor::~MidiEditor ()
{
	if (key_target == this) {
		key_target = 0;
	}
}

void
MidiEditor::set_region (std::shared_ptr<MidiRegion> r, std::shared_ptr<MidiTrack> t)
{
	stop_audition ();
	_region = r;
	_track  = t;
	_selected.clear ();
	_state = 0;
	Changed ();
	queue_draw ();
}

std::shared_ptr<MidiModel>
MidiEditor::model () const
{
	std::shared_ptr<MidiRegion> r = _region.lock ();
	return r ? r->model () : std::shared_ptr<MidiModel> ();
}

Session*
MidiEditor::session () const
{
	return _editor.session ();
}

double
MidiEditor::at (Note const& n) const
{
	std::shared_ptr<MidiRegion> r = _region.lock ();
	return r ? DoubleableBeats (n->time ()).to_double () - DoubleableBeats (r->start ().beats ()).to_double () : 0;
}

double
MidiEditor::length_of (Note const& n) const
{
	return DoubleableBeats (n->length ()).to_double ();
}

double
MidiEditor::region_length () const
{
	std::shared_ptr<MidiRegion> r = _region.lock ();
	return r ? DoubleableBeats (r->length ().beats ()).to_double () : 0;
}

double
MidiEditor::region_position () const
{
	std::shared_ptr<MidiRegion> r = _region.lock ();
	return r ? DoubleableBeats (r->position ().beats ()).to_double () : 0;
}

Beats
MidiEditor::source_beats (double b) const
{
	std::shared_ptr<MidiRegion> r = _region.lock ();
	const Beats                 s = Beats::from_double (std::max (0., b));
	return r ? r->start ().beats () + s : s;
}

double
MidiEditor::playhead () const
{
	const double b = head ();
	return b < 0 || b > region_length () ? -1 : b;
}

double
MidiEditor::head () const
{
	return session () ? DoubleableBeats (timepos_t (session ()->transport_sample ()).beats ()).to_double () - region_position () : 0;
}

std::vector<MidiEditor::Note>
MidiEditor::notes () const
{
	std::vector<Note>          v;
	std::shared_ptr<MidiModel> m = model ();
	if (!m) {
		return v;
	}
	const double         len = region_length ();
	MidiModel::ReadLock  lock (m->read_lock ());
	for (auto const& n : m->notes ()) {
		const double a = at (n);
		if (a > -.0005 && a < len) {
			v.push_back (n);
		}
	}
	return v;
}

std::vector<MidiEditor::Note>
MidiEditor::selected () const
{
	std::vector<Note> v;
	for (auto const& n : notes ()) {
		if (_selected.count (n)) {
			v.push_back (n);
		}
	}
	return v;
}

/** forget the notes that are not there any more */
void
MidiEditor::prune ()
{
	std::set<Note> s;
	for (auto const& n : selected ()) {
		s.insert (n);
	}
	_selected.swap (s);
}

Tones
MidiEditor::colors () const
{
	std::shared_ptr<MidiTrack> t = _track.lock ();
	return tones (t ? (Color) t->presentation_info ().color () | 0xff : 0x2f9b5bff);
}

int
MidiEditor::beats_per_bar () const
{
	std::shared_ptr<MidiRegion> r = _region.lock ();
	const Meter& m = TempoMap::use ()->meter_at (r ? r->position () : timepos_t (Beats ()));
	return std::max (1, (int) rint (m.divisions_per_bar () * 4. / m.note_value ()));
}

void
MidiEditor::poll ()
{
	std::shared_ptr<MidiRegion> r = _region.lock ();
	size_t                      h = 1;
	if (session ()) {
		/* the colour of the playhead */
		mix (h, session ()->actively_recording () ? 2 : session ()->soloing () ? 1 : 0);
	}
	if (!r) {
		mix (h, extra_state ());
	} else {
		mix (h, r->name ());
		mix (h, region_length ());
		mix (h, region_position ());
		mix (h, r->start ().beats ().to_ticks ());
		mix (h, colors ().body);
		for (auto const& n : notes ()) {
			mix (h, n->time ().to_ticks ());
			mix (h, n->length ().to_ticks ());
			mix (h, (int) n->note () << 8 | n->velocity ());
		}
		mix (h, _editor.logic_key ());
		mix (h, extra_state ());
	}
	if (h != _state) {
		_state = h;
		prune ();
		Changed ();
		queue_draw ();
	}
}

void
MidiEditor::audition (int pitch, int velocity)
{
	stop_audition ();
	std::shared_ptr<MidiTrack> t = _track.lock ();
	if (!t || pitch < 0 || pitch > 127) {
		return;
	}
	const uint8_t on[3] = { 0x90, (uint8_t) pitch, (uint8_t) limit (velocity, 1, 127) };
	t->write_user_immediate_event (Evoral::MIDI_EVENT, 3, on);
	_sounding = pitch;
}

void
MidiEditor::stop_audition ()
{
	std::shared_ptr<MidiTrack> t = _track.lock ();
	if (t && _sounding >= 0) {
		const uint8_t off[3] = { 0x80, (uint8_t) _sounding, 0x40 };
		t->write_user_immediate_event (Evoral::MIDI_EVENT, 3, off);
	}
	_sounding = -1;
}

void
MidiEditor::take_keys ()
{
	key_target = this;
}

void
MidiEditor::select_all ()
{
	for (auto const& n : notes ()) {
		_selected.insert (n);
	}
	Changed ();
	queue_draw ();
}

void
MidiEditor::remove_selected ()
{
	std::shared_ptr<MidiModel> m = model ();
	const std::vector<Note>    s = selected ();
	if (!m || s.empty () || !session ()) {
		return;
	}
	MidiModel::NoteDiffCommand* c = m->new_note_diff_command (_("delete notes"));
	for (auto const& n : s) {
		c->remove (n);
	}
	_selected.clear ();
	m->apply_diff_command_as_commit (*session (), c);
	Changed ();
	queue_draw ();
}

void
MidiEditor::transpose (int d)
{
	std::shared_ptr<MidiModel> m = model ();
	const std::vector<Note>    s = selected ();
	if (!m || s.empty () || !session ()) {
		return;
	}
	for (auto const& n : s) {
		if (n->note () + d < 0 || n->note () + d > 127) {
			return;
		}
	}
	MidiModel::NoteDiffCommand* c = m->new_note_diff_command (_("transpose"));
	for (auto const& n : s) {
		c->change (n, MidiModel::NoteDiffCommand::NoteNumber, (uint8_t) (n->note () + d));
	}
	m->apply_diff_command_as_commit (*session (), c);
	queue_draw ();
}

void
MidiEditor::humanize ()
{
	std::shared_ptr<MidiModel> m = model ();
	const std::vector<Note>    s = _selected.empty () ? notes () : selected ();
	if (!m || s.empty () || !session ()) {
		return;
	}
	auto                        any = [] () { return rand () / (double) RAND_MAX - .5; };
	MidiModel::NoteDiffCommand* c   = m->new_note_diff_command (_("humanize"));
	for (auto const& n : s) {
		c->change (n, MidiModel::NoteDiffCommand::StartTime, source_beats (at (n) + any () * .06));
		c->change (n, MidiModel::NoteDiffCommand::Velocity, (uint8_t) limit (rint (n->velocity () + any () * 24), 1, 127));
	}
	m->apply_diff_command_as_commit (*session (), c);
	queue_draw ();
}

void
MidiEditor::set_velocity (std::vector<std::pair<Note, int> > const& v)
{
	std::shared_ptr<MidiModel> m = model ();
	if (!m || v.empty () || !session ()) {
		return;
	}
	MidiModel::NoteDiffCommand* c = m->new_note_diff_command (_("change velocity"));
	for (auto const& p : v) {
		c->change (p.first, MidiModel::NoteDiffCommand::Velocity, (uint8_t) limit (p.second, 1, 127));
	}
	m->apply_diff_command_as_commit (*session (), c);
	queue_draw ();
}

bool
MidiEditor::key (GdkEventKey* ev)
{
	const bool ctrl = ev->state & GDK_CONTROL_MASK, shift = ev->state & GDK_SHIFT_MASK, alt = ev->state & GDK_MOD1_MASK;
	switch (ev->keyval) {
		case GDK_Delete:
		case GDK_BackSpace:
			if (ctrl || _selected.empty ()) {
				return false;
			}
			remove_selected ();
			return true;
		case GDK_a:
		case GDK_A:
			if (!ctrl) {
				return false;
			}
			select_all ();
			return true;
		case GDK_Escape:
			if (_selected.empty ()) {
				return false;
			}
			_selected.clear ();
			Changed ();
			queue_draw ();
			return true;
		case GDK_Up:
		case GDK_Down:
			if (!alt || _selected.empty ()) {
				return false;
			}
			transpose ((shift ? 12 : 1) * (ev->keyval == GDK_Up ? 1 : -1));
			return true;
		default:
			break;
	}
	return false;
}

/* ---- Piano Roll ---- */

static const double key_h = 16, ins_w = 230;

static std::string
chord_name (std::vector<MidiEditor::Note> const& ns)
{
	static const std::map<std::vector<int>, char const*> known = {
		{ { 0, 4, 7 }, "" }, { { 0, 3, 7 }, "m" }, { { 0, 3, 6 }, "dim" }, { { 0, 4, 8 }, "aug" }, { { 0, 5, 7 }, "sus4" }, { { 0, 2, 7 }, "sus2" },
		{ { 0, 4, 7, 11 }, "maj7" }, { { 0, 3, 7, 10 }, "m7" }, { { 0, 4, 7, 10 }, "7" }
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
	, _ex ([this] () { queue_draw (); })
	, _ey ([this] () { queue_draw (); })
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
	const double k = rint (b / s);
	double       d = k * s;
	if (((long) k) % 2) {
		d += s * (_swing - 50) / 50;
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
	return std::max (1., design_height () - grid_y ());
}

void
NoteGrid::clamp ()
{
	_sx = limit (_sx, low () * _z, high () * _z - view_w ());
	_sy = limit (_sy, 0, 128 * key_h - view_h ());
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

size_t
NoteGrid::extra_state () const
{
	const double ph = head ();
	NoteGrid*    me = const_cast<NoteGrid*> (this);
	if (_catch && _grab == Nothing && session () && session ()->transport_rolling ()) {
		const double x = ph * _z - _sx;
		if (_scroll) {
			/* the playhead stays at a third, and the notes pass below it */
			me->_sx = rint ((ph * _z - view_w () / 3) * scale ()) / scale ();
			me->clamp ();
		} else if (x < 0 || x > view_w () - 20) {
			me->_sx = ph * _z;
			me->clamp ();
		}
	}
	return (size_t) (ph * _z * scale () + 2);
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
	return 0;
}

int
NoteGrid::pitch_at (double y) const
{
	return (int) limit (127 - floor ((y - grid_y () + _sy) / key_h), 0, 127);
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
	if (x < grid_x () || y < grid_y ()) {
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

/* the note inspector: rows at fixed places */
static const double y_quant = 90, y_strength = 123, y_swing = 162, y_velocity = 213;

void
NoteGrid::paint_inspector (cairo_t* cr, double h)
{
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
	text (cr, _("Time Quantize (classic)"), 10, 68, 11, fg_dim);
	fill_rounded (cr, 10, y_quant - 10, 171, 23, 5, _x > 10 && _x < 181 && _y > y_quant - 10 && _y < y_quant + 13 ? 0x404040ff : 0x333333ff);
	text (cr, _(grids[_q].name), 18, y_quant + 1.5, 12, fg_text);
	icon (cr, "sube_baja", 162, y_quant - 5, 12, 0xbbbbbbff);
	fill_rounded (cr, 187, y_quant - 10, 32, 23, 5, _x > 187 && _x < 219 && _y > y_quant - 10 && _y < y_quant + 13 ? 0x404040ff : 0x333333ff);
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
}

void
NoteGrid::paint_keys (cairo_t* cr, double h)
{
	std::set<int> on;
	for (auto const& n : _selected) {
		on.insert (n->note () + (_grab == Move ? _dn : 0));
	}
	if (_sounding >= 0) {
		on.insert (_sounding);
	}
	cairo_save (cr);
	cairo_rectangle (cr, ins_w, grid_y (), 46, h - grid_y ());
	cairo_clip (cr);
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
			if (n % 12 == 0) {
				text (cr, note_name (n), ins_w + 42, y + key_h / 2, 9.5, 0x333333ff, Right, 400);
			}
		}
	}
	cairo_restore (cr);
}

void
NoteGrid::paint_ruler (cairo_t* cr, double w)
{
	const double x0 = grid_x (), len = region_length (), pos = region_position ();
	const int    bpb = beats_per_bar ();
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
		if (beat % every) {
			continue;
		}
		fill_rect (cr, x, 0, 1, 22, beat ? 0x444444ff : out ? 0x5a5a5aff : 0x777777ff);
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

void
NoteGrid::paint_bubble (cairo_t* cr, double w, double h)
{
	if (!_moved || !_held || (_grab != Move && _grab != Resize)) {
		return;
	}
	const bool   len  = _grab == Resize;
	const double b    = std::max (0., at (_held) + (len ? 0 : _db)), l = std::max (.0625, length_of (_held) + _dl);
	const int    p    = _held->note () + (len ? 0 : _dn);
	const double pos  = region_position ();
	struct {
		std::string k, v, d;
		bool        strong;
	} rows[3] = {
		{ _("Position"), position_text (timepos_t (Beats::from_double (pos + b)), false), "", false },
		{ _("Length"), position_text (timepos_t (Beats::from_double (pos + l)), true, timepos_t (Beats::from_double (pos))), "", len },
		{ _("Note"), note_name (p), !len && _dn ? string_compose ("%1%2", _dn > 0 ? "+" : "\u2212", abs (_dn)) : std::string (), !len },
	};
	const double bw = 190, bh = 76;
	const double x = limit ((b + l) * _z - _sx + grid_x () + 12, 4, w - bw - 4), y = limit ((128 - p) * key_h - _sy + grid_y () + 10, 4, h - bh - 4);
	fill_rounded (cr, x - 1, y + 2, bw + 2, bh + 2, 6, 0x00000060);
	fill_rounded (cr, x, y, bw, bh, 5, 0x373a39ff);
	fill_rounded (cr, x + 1, y + 1, bw - 2, bh - 2, 4, 0x141414f5);
	text (cr, len ? _("Change Length:") : _copy ? _("Copy Note:") : _("Move Note:"), x + 10, y + 14, 12, 0xffffffff, Left, 400);
	for (int i = 0; i < 3; ++i) {
		const double yy = y + 31 + i * 16;
		text (cr, rows[i].k, x + 66, yy, 12, 0x9c9c9cff, Right);
		text (cr, rows[i].v, x + 74, yy, 12, rows[i].strong ? 0xffffffff : 0xebe3a0ff, Left, 300, 0, Tabular);
		text (cr, rows[i].d, x + bw - 10, yy, 12, 0xebe3a0ff, Right);
	}
}

void
NoteGrid::paint (cairo_t* cr, double w, double h)
{
	const std::vector<Note> all = notes ();
	if (_center && h > 80) {
		double m = 0;
		for (auto const& n : all) {
			m += (double) n->note () / all.size ();
		}
		_sy     = (127 - (all.empty () ? 62 : m)) * key_h - view_h () / 2 + 40;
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
	for (int n = pitch_at (y0); n >= pitch_at (h); --n) {
		const double y = y0 + (127 - n) * key_h - _sy;
		fill_rect (cr, x0, y, w - x0, key_h, black_key (n) ? 0x1c1c1cff : 0x292929ff);
		if (n % 12 == 0) {
			fill_rect (cr, x0, y + key_h - 1, w - x0, 1, 0x101010ff);
		}
	}
	if ((_grab == Move && _moved) || _grab == Draw) {
		const int n = _grab == Draw ? _new_pitch : _held->note () + _dn;
		fill_rect (cr, x0, y0 + (127 - n) * key_h - _sy, w - x0, key_h, 0xffffff1c);
	}
	const int offset = (int) rint (region_position ());
	for (int i = std::max (-offset * 4, (int) floor (_sx / _z * 4)); i * _z / 4 - _sx < w - x0; ++i) {
		const bool beat = i % 4 == 0, bar = beat && (i / 4 + offset) % bpb == 0;
		if (!beat && _z < 40) {
			continue;
		}
		fill_rect (cr, x0 + i * _z / 4 - _sx, y0, 1, h - y0, bar ? 0xffffff30 : beat ? 0xffffff17 : 0xffffff0b);
	}

	auto draw = [&] (double b, double l, int pitch, int vel, bool sel, double alpha) {
		const double x = x0 + b * _z - _sx, y = y0 + (127 - pitch) * key_h - _sy, nw = std::max (4., l * _z - 1);
		if (x > w || x + nw < x0 || y > h || y + key_h < y0) {
			return;
		}
		const double hue = 215 - vel / 127. * 215;
		const int    a   = (int) (alpha * 255);
		fill_rounded (cr, x, y, nw, 15, 3, sel ? hsl (hue, .9, .92, a) : hsl (hue, .45, .26, a));
		fill_rounded (cr, x + 1, y + 1, std::max (1., nw - 2), 13, 2, sel ? hsl (hue, .85, .82, a) : hsl (hue, .52, .52, a));
		if (nw > 8) {
			fill_rect (cr, x + 3, y + 7, (nw - 6) * vel / 127., 1.5, 0x00000099);
		}
	};
	const bool moving = _moved && (_grab == Move || _grab == Resize);
	for (int pass = 0; pass < 2; ++pass) {
		for (auto const& n : all) {
			const bool sel = _selected.count (n);
			if (sel != (pass == 1)) {
				continue;
			}
			int v = n->velocity ();
			if (_grab == VelocitySlider || _grab == VelocityTool) {
				for (auto const& p : _velocities) {
					if (p.first == n) {
						v = (int) limit (p.second + _dn, 1, 127);
					}
				}
			}
			if (sel && moving) {
				if (_grab == Move) {
					draw (at (n), length_of (n), n->note (), v, _copy, _copy ? 1 : .35);
				}
				draw (at (n) + _db, std::max (.0625, length_of (n) + _dl), n->note () + _dn, v, true, 1);
			} else {
				draw (shown_at (n), length_of (n), n->note (), v, sel, 1);
			}
		}
	}
	if (_grab == Draw) {
		draw (_new_at, _new_len, _new_pitch, _new_velocity, true, 1);
	}
	for (auto const& p : _painted) {
		draw (p.first, step (), p.second, _new_velocity, true, 1);
	}
	if (_grab == Rubber && _moved) {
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
	if (_grab == Move && _moved && _held) {
		/* where the note starts now */
		fill_rect (cr, x0 + (at (_held) + _db) * _z - _sx, y0, 1, h - y0, 0xffffff70);
	}
	if (session ()) {
		const Color c = session ()->actively_recording () ? 0xff4545ff : session ()->soloing () ? 0xe2b322ff : 0xe8e8e8ff;
		fill_rect (cr, x0 + head () * _z - _sx, y0, 1, h - y0, c);
	}
	cairo_restore (cr);

	paint_ruler (cr, w);
	paint_keys (cr, h);
	_sx = keep_x;
	_sy = keep_y;

	/* scroll bars */
	const double cw = (high () - low ()) * _z, ch = 128 * key_h;
	if (cw > view_w ()) {
		fill_rounded (cr, x0 + (_sx - low () * _z) / cw * view_w () + 3, h - 8, std::max (24., view_w () * view_w () / cw - 6), 5, 2.5, _grab == HBar || _y > h - 11 ? 0xffffff60 : 0xffffff30);
	}
	if (ch > view_h ()) {
		fill_rounded (cr, w - 8, y0 + _sy / ch * view_h () + 3, 5, std::max (24., view_h () * view_h () / ch - 6), 2.5, _grab == VBar || _x > w - 11 ? 0xffffff60 : 0xffffff30);
	}

	paint_inspector (cr, h);
	paint_bubble (cr, w, h);
}

void
NoteGrid::quantize_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	for (int i = 0; i < n_grids; ++i) {
		if (i == 1 || i == 8) {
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
	static bool const           major_scale[] = { 1, 0, 1, 0, 1, 1, 0, 1, 0, 1, 0, 1 }, minor_scale[] = { 1, 0, 1, 1, 0, 1, 0, 1, 1, 0, 1, 0 };
	bool const* const           degrees = minor ? minor_scale : major_scale;
	MidiModel::NoteDiffCommand* c       = m->new_note_diff_command (_("scale quantize"));
	for (auto const& n : _selected.empty () ? notes () : selected ()) {
		if (!degrees[(n->note () - tonic + 12) % 12] && n->note () > 0) {
			c->change (n, MidiModel::NoteDiffCommand::NoteNumber, (uint8_t) (n->note () - 1));
		}
	}
	m->apply_diff_command_as_commit (*session (), c);
}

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
				_q = _q ? _q : grid_16;
				run_quantize ();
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
		item (*m, _("Quantize"), [this] () {
			_q = _q ? _q : grid_16;
			run_quantize ();
		});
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
	const double x = ev->x / scale (), y = ev->y / scale (), w = design_width (), h = design_height ();
	_x = x;
	_y = y;
	if (_grab != Nothing && !_moved && hypot (x - _gx, y - _gy) < 3) {
		return true;
	}
	switch (_grab) {
		case Nothing: {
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
		case Move: {
			_moved = true;
			_copy  = ev->state & GDK_MOD1_MASK;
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
	/* scrolls when the pointer leaves the grid */
	if (_grab == Move || _grab == Rubber || _grab == Draw || _grab == Resize) {
		const double dx = x > w - 12 ? 8 : x < grid_x () ? -8 : 0, dy = y > h - 6 ? 8 : y < grid_y () ? -8 : 0, ox = _sx, oy = _sy;
		_sx += dx;
		_sy += dy;
		clamp ();
		_gx -= _sx - ox;
		_gy -= _sy - oy;
	}
	queue_draw ();
	return true;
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
		_q = _q ? _q : grid_16;
		run_quantize ();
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
	_menus->menu_below (*m);
}

void
PianoRoll::functions_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	item (*m, _("Quantize"), [this] () { _grid.run_quantize (); });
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

/* ---- Step Sequencer ---- */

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

size_t
StepGrid::extra_state () const
{
	StepGrid* me = const_cast<StepGrid*> (this);
	if (_grab_row < 0) {
		me->load ();
	}
	const double ph = playhead ();
	return ph < 0 ? 0 : 1 + (int) (ph * 4) % _steps;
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
		for (auto const& i : _rows) {
			store (i);
		}
	}
	load ();
	queue_draw ();
}

/** the notes of a row, from its steps */
void
StepGrid::store (Row const& row)
{
	std::shared_ptr<MidiModel>  m = model ();
	std::shared_ptr<MidiRegion> r = _region.lock ();
	if (!m || !r || !session ()) {
		return;
	}
	const double len     = _steps / 4., all = region_length ();
	const bool   pattern = is_pattern (r);
	MidiModel::NoteDiffCommand* c = m->new_note_diff_command (_("edit steps"));
	for (auto const& n : notes ()) {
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
	m->apply_diff_command_as_commit (*session (), c);
	save ();
	queue_draw ();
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
	const double ph  = playhead (), cw = cell_w ();
	const int    now = ph < 0 ? -1 : (int) (ph * 4) % _steps;
	double       y   = 8 - _sy;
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
			const bool   alt  = k % 8 >= 4, live = now == k && v;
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
			store (_rows[row]);
		}, !_clipboard.empty ());
		separator (*m);
		item (*m, _("Randomize"), [this, row] () {
			for (int k = 0; k < _steps; ++k) {
				_rows[row].steps[k] = rand () % 3 ? 0 : 60 + rand () % 60;
				_rows[row].ties[k]  = 0;
			}
			store (_rows[row]);
		});
		item (*m, _("Delete Row"), [this, row] () {
			std::fill (_rows[row].steps.begin (), _rows[row].steps.end (), 0);
			store (_rows[row]);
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
		store (r);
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
		std::set<int> rows;
		rows.insert (_grab_row);
		for (auto const& p : _grab_all) {
			rows.insert (p.first.first);
		}
		const std::vector<Row> now (_rows);
		for (int i : rows) {
			store (now[i]);
		}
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
		const std::vector<Row> now (_rows);
		for (int i : rows) {
			store (now[i]);
		}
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

/* ---- Score ---- */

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

size_t
Score::extra_state () const
{
	return (size_t) (playhead () * _z * scale () + 2);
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
		const bool moved = _held && _dn && _selected.count (n);
		(void) moved;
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
				cairo_arc (cr, hx + 11, y - (step - low) % 2 * 0 - ((step - low) % 2 == 0 ? space / 2 : 0), 1.7, 0, 2 * M_PI);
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
	const double ph = playhead ();
	if (ph >= 0) {
		fill_rect (cr, x_of (ph), 0, 1.5, h, 0x1a62e0ff);
	}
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

/* ---- Smart Tempo ---- */

SmartTempo::SmartTempo (Editor& e)
	: Area (-1, 60)
	, _editor (e)
	, _bpm (0)
	, _first (0)
	, _analysed (false)
	, _hover (-1)
	, _head (-1)
{
}

void
SmartTempo::set_region (std::shared_ptr<Region> r)
{
	_region   = r;
	_analysed = false;
	_bpm      = 0;
	_onsets.clear ();
	_peaks.clear ();
	queue_draw ();
}

/** the period that fits most of the distances between onsets */
static double
tempo_of_onsets (std::vector<double> const& t)
{
	if (t.size () < 4) {
		return 0;
	}
	double best = 0, top = -1;
	for (double bpm = 60; bpm <= 200; bpm += .25) {
		const double step = 60 / bpm / 4;
		double       sum  = 0;
		for (size_t i = 1; i < t.size (); ++i) {
			const double u = (t[i] - t[0]) / step, e = fabs (u - rint (u));
			sum += 1 - 4 * e * e;
			const double q = (t[i] - t[i - 1]) / (step * 4);
			sum += fabs (q - rint (q)) < .06 ? .6 : 0;
		}
		sum -= fabs (log2 (bpm / 115)) * t.size () * .12;
		if (sum > top) {
			top  = sum;
			best = bpm;
		}
	}
	return best;
}

double
SmartTempo::detect (std::shared_ptr<Region> region, double* first)
{
	std::shared_ptr<AudioRegion> r = std::dynamic_pointer_cast<AudioRegion> (region);
	if (!r) {
		return 0;
	}
	const double     rate = r->session ().sample_rate ();
	const samplecnt_t len = std::min<samplecnt_t> (r->length_samples (), (samplecnt_t) (rate * 240)), block = 65536;
	if (len < rate * 2) {
		return 0;
	}
	breakfastquay::MiniBPM bpm (rate);
	bpm.setBPMRange (60, 190);
	std::vector<Sample> buf (block), mixdown (block), gain (block);
	double              strongest = 0;
	bool                started   = false;
	for (samplepos_t p = 0; p < len; p += block) {
		const samplecnt_t n = std::min (block, len - p);
		std::fill (mixdown.begin (), mixdown.end (), 0.f);
		for (uint32_t c = 0; c < std::max<uint32_t> (1, r->n_channels ()); ++c) {
			r->read_at (&buf[0], &gain[0], &gain[0], r->position_sample () + p, n, c);
			for (samplecnt_t i = 0; i < n; ++i) {
				mixdown[i] += buf[i];
			}
		}
		for (samplecnt_t i = 0; i < n && !started; ++i) {
			strongest = std::max<double> (strongest, fabs (mixdown[i]));
			if (fabs (mixdown[i]) > .08) {
				started = true;
				if (first) {
					*first = (p + i) / rate;
				}
			}
		}
		bpm.process (&mixdown[0], n);
	}
	return bpm.estimateTempo ();
}

void
SmartTempo::analyse ()
{
	std::shared_ptr<Region> r = _region.lock ();
	_analysed                 = true;
	if (!r) {
		return;
	}
	if (std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (r)) {
		_bpm = detect (r, &_first);
		AnalysisFeatureList f;
		a->get_transients (f);
		for (samplepos_t s : f) {
			_onsets.push_back ((double) (s - a->position_sample ()) / a->session ().sample_rate ());
		}
	} else if (std::shared_ptr<MidiRegion> m = std::dynamic_pointer_cast<MidiRegion> (r)) {
		const double        rate = m->session ().sample_rate ();
		std::set<int64_t>   when;
		{
			MidiModel::ReadLock lock (m->model ()->read_lock ());
			for (auto const& n : m->model ()->notes ()) {
				const Beats b = n->time () - m->start ().beats ();
				if (b >= Beats () && b < m->length ().beats ()) {
					when.insert (timepos_t (m->position ().beats () + b).samples () - m->position_sample ());
				}
			}
		}
		for (int64_t s : when) {
			_onsets.push_back (s / rate);
		}
		_bpm   = tempo_of_onsets (_onsets);
		/* most MIDI was made with the grid of the project */
		size_t fits = 0;
		for (int64_t s : when) {
			const double u = DoubleableBeats (timepos_t ((samplepos_t) (m->position_sample () + s)).beats ()).to_double () * 12;
			fits += fabs (u - rint (u)) < .08;
		}
		if (!when.empty () && fits >= when.size () * .85) {
			_bpm = TempoMap::use ()->tempo_at (m->position ()).quarter_notes_per_minute ();
		}
		_first = _onsets.empty () ? 0 : _onsets[0];
	}
}

void
SmartTempo::poll ()
{
	std::shared_ptr<Region> r = _region.lock ();
	if (!r || !_editor.session ()) {
		return;
	}
	const double u = (double) (_editor.session ()->transport_sample () - r->position_sample ()) / std::max<samplecnt_t> (1, r->length_samples ());
	const int    x = u < 0 || u > 1 ? -1 : (int) (u * (design_width () - 24));
	if (x != _head) {
		_head = x;
		queue_draw ();
	}
}

void
SmartTempo::paint (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x222222ff);
	std::shared_ptr<Region> r = _region.lock ();
	if (!r || w < 60) {
		return;
	}
	if (!_analysed) {
		analyse ();
	}
	const double rate = r->session ().sample_rate (), secs = std::max (.01, r->length_samples () / rate), x0 = 12, ww = w - 24, y0 = 74, hh = h - y0 - 12;
	char         buf[64];

	text (cr, r->name (), 12, 20, 13, 0xbbbbbbff, Left, 500, 260);
	double x = 290;
	if (_bpm > 0) {
		snprintf (buf, sizeof (buf), "%.2f", _bpm);
	} else {
		snprintf (buf, sizeof (buf), "%s", _("No tempo found"));
	}
	text (cr, _("Region Tempo"), x, 20, 11.5, fg_dim);
	text (cr, buf, x + 84, 20, 15, fg_text, Left, 500, 0, Tabular);
	x += 200;
	snprintf (buf, sizeof (buf), "%.2f", TempoMap::use ()->tempo_at (r->position ()).quarter_notes_per_minute ());
	text (cr, _("Project Tempo"), x, 20, 11.5, fg_dim);
	text (cr, buf, x + 88, 20, 15, fg_text, Left, 500, 0, Tabular);

	/* buttons */
	_buttons.clear ();
	double bx  = 12;
	auto   add = [&] (std::string const& t, std::function<void ()> f) {
		const double bw = text_width (t, 12) + 20;
		_buttons.push_back ({ t, bx, bw, f });
		bx += bw + 6;
	};
	if (_bpm > 0) {
		add ("\u00f7 2", [this] () { _bpm /= 2; queue_draw (); });
		add ("\u00d7 2", [this] () { _bpm *= 2; queue_draw (); });
		add (_("Apply Region Tempo to Project"), [this] () {
			if (std::shared_ptr<Region> q = _region.lock ()) {
				_editor.logic_set_tempo_at (q->position (), _bpm);
				queue_draw ();
			}
		});
		if (std::dynamic_pointer_cast<AudioRegion> (r)) {
			add (_("Apply Project Tempo to Region"), [this] () { _editor.logic_fit_tempo (_region.lock (), _bpm); });
		}
		add (_("Align Downbeat to Project"), [this] () { _editor.logic_align_downbeat (_region.lock (), _first); });
	}
	add (_("Analyze Again"), [this] () { set_region (_region.lock ()); });
	for (size_t i = 0; i < _buttons.size (); ++i) {
		fill_rounded (cr, _buttons[i].x, 40, _buttons[i].w, 24, 5, _hover == (int) i ? 0x404040ff : 0x333333ff);
		text (cr, _buttons[i].text, _buttons[i].x + _buttons[i].w / 2, 52, 12, fg_text, Center);
	}

	cairo_save (cr);
	rounded (cr, x0, y0, ww, hh, 6);
	cairo_clip (cr);
	fill_rect (cr, x0, y0, ww, hh, 0x101b16ff);
	/* beats of the region */
	if (_bpm > 0) {
		const double beat = 60 / _bpm;
		int          k    = 0;
		for (double t = _first; t < secs; t += beat, ++k) {
			const double bxx = x0 + t / secs * ww;
			fill_rect (cr, bxx, y0, 1, k % 4 ? 12 : hh, k % 4 ? 0xffffff50 : 0x3b7cf5b0);
			if (k % 4 == 0 && beat * 4 / secs * ww > 24) {
				text (cr, string_compose ("%1", k / 4 + 1), bxx + 4, y0 + 8, 10.5, 0xb8cdf2ff);
			}
		}
	}
	if (std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (r)) {
		const int n = std::max (1, (int) ww);
		if ((int) _peaks.size () != 2 * n) {
			_peaks.assign (2 * n, 0);
			std::vector<PeakData> p (n);
			for (uint32_t c = 0; c < std::max<uint32_t> (1, a->n_channels ()); ++c) {
				const samplecnt_t got = a->read_peaks (&p[0], n, 0, a->length_samples (), c, (double) a->length_samples () / n);
				for (samplecnt_t i = 0; i < std::min<samplecnt_t> (got, n); ++i) {
					_peaks[2 * i]     = std::min (_peaks[2 * i], p[i].min);
					_peaks[2 * i + 1] = std::max (_peaks[2 * i + 1], p[i].max);
				}
			}
		}
		const double mid = y0 + hh / 2 + 6, amp = (hh - 24) * .48;
		for (int i = 0; i < n; ++i) {
			const double t = std::min (1.f, _peaks[2 * i + 1]) * amp, b = std::max (-1.f, _peaks[2 * i]) * amp;
			fill_rect (cr, x0 + i, mid - t, 1, std::max (1., t - b), 0x58c98cff);
		}
	}
	for (double t : _onsets) {
		fill_rect (cr, x0 + t / secs * ww, y0 + hh - 16, 1, 16, 0xffd24aff);
	}
	if (_head >= 0) {
		fill_rect (cr, x0 + _head, y0, 1, hh, 0xe8e8e8ff);
	}
	cairo_restore (cr);
}

bool
SmartTempo::on_button_press_event (GdkEventButton* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	editor_unfocus ();
	if (ev->type != GDK_BUTTON_PRESS || ev->button != 1) {
		return true;
	}
	if (y > 40 && y < 64) {
		for (auto const& b : _buttons) {
			if (x >= b.x && x < b.x + b.w) {
				const std::function<void ()> run = b.run;
				run ();
				break;
			}
		}
		return true;
	}
	std::shared_ptr<Region> r = _region.lock ();
	if (r && y > 74 && _editor.session ()) {
		const double u = limit ((x - 12) / std::max (1., design_width () - 24), 0, 1);
		if (ev->state & GDK_MOD1_MASK) {
			_first = u * r->length_samples () / r->session ().sample_rate (); /* set the downbeat */
			queue_draw ();
		} else {
			_editor.session ()->request_locate (r->position_sample () + (samplepos_t) (u * r->length_samples ()));
		}
	}
	return true;
}

bool
SmartTempo::on_motion_notify_event (GdkEventMotion* ev)
{
	int n = -1;
	if (ev->y / scale () > 40 && ev->y / scale () < 64) {
		for (size_t i = 0; i < _buttons.size (); ++i) {
			if (ev->x / scale () >= _buttons[i].x && ev->x / scale () < _buttons[i].x + _buttons[i].w) {
				n = i;
			}
		}
	}
	if (n != _hover) {
		_hover = n;
		queue_draw ();
	}
	return false;
}

bool
SmartTempo::on_leave_notify_event (GdkEventCrossing*)
{
	_hover = -1;
	queue_draw ();
	return false;
}

} // namespace Logic
