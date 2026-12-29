/*
 * OpenLogic - common parts of the editors that work on notes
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
#include "timers.h"

#include "ui_config.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

char const* const note_names[] = { "C", "C\u266f", "D", "D\u266f", "E", "F", "F\u266f", "G", "G\u266f", "A", "A\u266f", "B" };

NoteScale const note_scales[] = {
	{ N_("Major"), 0xab5 }, { N_("Natural Minor"), 0x5ad }, { N_("Harmonic Minor"), 0x9ad }, { N_("Melodic Minor"), 0xaad },
	{ N_("Major Pentatonic"), 0x295 }, { N_("Minor Pentatonic"), 0x4a9 }, { N_("Major Blues"), 0x29d }, { N_("Minor Blues"), 0x4e9 },
	{ N_("Dorian"), 0x6ad }, { N_("Phrygian"), 0x5ab }, { N_("Lydian"), 0xad5 }, { N_("Mixolydian"), 0x6b5 }, { N_("Locrian"), 0x56b }
};
int const n_note_scales = sizeof (note_scales) / sizeof (note_scales[0]);

int
fit_scale (int note, int root, int scale)
{
	if (root < 0) {
		return note;
	}
	for (int d = 0; d < 12; ++d) {
		for (int k : { note - d, note + d }) {
			if (k >= 0 && k <= 127 && note_scales[scale].degrees >> ((k - root + 120) % 12) & 1) {
				return k;
			}
		}
	}
	return note;
}

std::string
note_name (int n)
{
	return string_compose ("%1%2", note_names[n % 12], n / 12 - (UIConfiguration::instance ().get_logic_middle_c () ? 1 : 2));
}

void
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
	, _line (-1)
{
	_frame_timer = Timers::smooth_connect (sigc::mem_fun (*this, &MidiEditor::frame));
}

MidiEditor::~MidiEditor ()
{
	_frame_timer.disconnect ();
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
	/* the one of the Tracks area: the engine only advances with each buffer */
	return session () ? DoubleableBeats (timepos_t (_editor.playhead_cursor_sample ()).beats ()).to_double () - region_position () : 0;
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
	if (r) {
		sync ();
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
	}
	mix_state (h);
	if (h != _state) {
		_state = h;
		prune ();
		Changed ();
		queue_draw ();
	}
}

void
MidiEditor::frame ()
{
	if (!session () || session ()->deletion_in_progress () || !get_mapped ()) {
		return;
	}
	follow ();
	const double x = playhead_x ();
	if (x != _line) {
		draw_part (_line - 2, 6);
		draw_part (x - 2, 6);
		_line = x;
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
MidiEditor::select (std::function<bool (Note const&)> const& which)
{
	std::set<Note> s;
	for (auto const& n : notes ()) {
		if (which (n)) {
			s.insert (n);
		}
	}
	_selected.swap (s);
	Changed ();
	queue_draw ();
}

void
MidiEditor::select_all ()
{
	select ([] (Note const&) { return true; });
}

void
MidiEditor::invert_selection ()
{
	const std::set<Note> now = _selected;
	select ([&] (Note const& n) { return !now.count (n); });
}

void
MidiEditor::select_same_position ()
{
	auto place = [this] (Note const& n) { return place_in_bar (timepos_t (Beats::from_double (region_position () + at (n)))); };
	std::set<int64_t> places;
	for (auto const& n : selected ()) {
		places.insert (place (n));
	}
	select ([&] (Note const& n) { return places.count (place (n)) > 0; });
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
		case GDK_i:
		case GDK_I:
			if (!shift || ctrl || alt) {
				return false;
			}
			invert_selection ();
			return true;
		case GDK_p:
		case GDK_P:
			if (!shift || ctrl || alt || _selected.empty ()) {
				return false;
			}
			select_same_position ();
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

} // namespace Logic
