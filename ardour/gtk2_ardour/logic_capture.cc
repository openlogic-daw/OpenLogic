/*
 * OpenLogic - Capture as Recording, and notes out of an audio region
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <array>
#include <cmath>
#include <map>
#include <set>

#include "temporal/tempo.h"

#include "ardour/audioanalyser.h"
#include "ardour/audioregion.h"
#include "ardour/flex.h"
#include "ardour/location.h"
#include "ardour/midi_model.h"
#include "ardour/midi_playlist.h"
#include "ardour/midi_region.h"
#include "ardour/midi_track.h"
#include "ardour/parameter_types.h"
#include "ardour/session.h"

#include "editor.h"
#include "logic_capture.h"
#include "logic_dialogs.h"
#include "logic_panels.h"
#include "logic_takes.h"
#include "midi_time_axis.h"
#include "mouse_cursors.h"
#include "region_view.h"
#include "selection.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace Temporal;
using namespace Logic::Capture;

typedef std::shared_ptr<MidiRegion> MidiPtr;

namespace {

/** what each track has heard since the transport began to roll */
std::map<PBD::ID, std::vector<Event>> heard;

Beats
beats_at (samplepos_t s)
{
	return timepos_t (s).beats ();
}

/** The cycle goes back: another pass begins there */
std::vector<Pass>
passes_of (std::vector<Event> const& events, Location const* cycle, samplepos_t now)
{
	std::vector<Pass>                                  l (1);
	std::map<std::pair<uint8_t, uint8_t>, size_t>      down;
	samplepos_t                                        last = 0;
	auto close = [&] (samplepos_t at) {
		for (auto const& d : down) {
			Played& n = l.back ().notes[d.second];
			n.to      = std::max (at, n.from + 1);
		}
		down.clear ();
	};
	for (auto const& e : events) {
		if (e.at < last) {
			close (cycle ? cycle->end ().samples () : last);
			l.push_back (Pass ());
		}
		last                     = e.at;
		const uint8_t  kind      = e.data[0] & 0xf0, channel = e.data[0] & 0x0f;
		const auto     key       = std::make_pair (channel, e.data[1]);
		if (kind != MIDI_CMD_NOTE_ON && kind != MIDI_CMD_NOTE_OFF) {
			l.back ().controls.push_back (e);
			continue;
		}
		auto d = down.find (key);
		if (d != down.end ()) {
			l.back ().notes[d->second].to = std::max (e.at, l.back ().notes[d->second].from + 1);
			down.erase (d);
		}
		if (kind == MIDI_CMD_NOTE_ON && e.data[2]) {
			down[key] = l.back ().notes.size ();
			l.back ().notes.push_back ({ e.at, e.at + 1, channel, e.data[1], e.data[2] });
		}
	}
	close (std::max (last, now));
	l.erase (std::remove_if (l.begin (), l.end (), [] (Pass const& p) { return p.notes.empty (); }), l.end ());
	return l;
}

/** Within a command */
MidiPtr
make_region (Session& s, MidiTimeAxisView& v, Beats const& a, Beats const& b, Pass const& p)
{
	MidiPtr r = v.add_region (timepos_t (a), timecnt_t (b - a, timepos_t (a)), false);
	if (!r || !r->model ()) {
		return MidiPtr ();
	}
	std::shared_ptr<MidiModel> m = r->model ();
	for (auto const& e : p.controls) {
		const Evoral::Parameter          k = midi_parameter (e.data.data (), e.size);
		std::shared_ptr<Evoral::Control> c = k.type () == NullAutomation ? std::shared_ptr<Evoral::Control> () : m->control (k, true);
		if (c) {
			const Evoral::Event<samplepos_t> ev (Evoral::MIDI_EVENT, e.at, e.size, const_cast<uint8_t*> (e.data.data ()));
			c->list ()->fast_simple_add (timepos_t (beats_at (e.at) - a), ev.value ());
		}
	}
	MidiModel::NoteDiffCommand* c = m->new_note_diff_command (_("add notes"));
	for (auto const& n : p.notes) {
		const Beats at = beats_at (n.from);
		c->add (std::shared_ptr<Evoral::Note<Beats>> (new Evoral::Note<Beats> (n.channel, at - a, std::max (Beats::ticks (1), beats_at (n.to) - at), n.pitch, n.velocity)));
	}
	m->apply_diff_command_as_subcommand (s, c);
	std::static_pointer_cast<Region> (r)->set_name (v.route ()->name ());
	return r;
}

/** whole bars around these times */
std::pair<Beats, Beats>
bars_around (samplepos_t from, samplepos_t to)
{
	const TempoMap::SharedPtr map (TempoMap::use ());
	const BBT_Time            a = map->bbt_at (timepos_t (from)).round_down_to_bar (), b = map->round_up_to_bar (map->bbt_at (timepos_t (to)));
	return { map->quarters_at (BBT_Argument (a)), map->quarters_at (BBT_Argument (b.bars > a.bars ? b : BBT_Time (a.bars + 1, 1, 0))) };
}

std::pair<samplepos_t, samplepos_t>
extent (Pass const& p)
{
	std::pair<samplepos_t, samplepos_t> e (p.notes.front ().from, 0);
	for (auto const& n : p.notes) {
		e.first  = std::min (e.first, n.from);
		e.second = std::max (e.second, n.to);
	}
	return e;
}

class Transcriber : public AudioAnalyser
{
public:
	Transcriber (float rate)
		: AudioAnalyser (rate, "libardourvampplugins:qm-transcription")
	{
	}
	/** times from the beginning of the region */
	std::vector<Played> run (AudioRegion& r)
	{
		analyse ("", &r, 0);
		return _notes;
	}

private:
	int use_features (Vamp::Plugin::FeatureSet& f, std::ostream*)
	{
		for (auto const& i : f[0]) {
			const samplepos_t at = Vamp::RealTime::realTime2Frame (i.timestamp, sample_rate);
			_notes.push_back ({ at, at + Vamp::RealTime::realTime2Frame (i.duration, sample_rate), 0, (uint8_t) i.values[0], 90 });
		}
		return 0;
	}
	std::vector<Played> _notes;
};

} // namespace

void
Logic::Capture::poll (Session* s)
{
	static Session* of      = 0;
	static bool     rolling = false;
	const bool      now     = s && !s->deletion_in_progress () && s->transport_rolling ();
	if (s != of || (now && !rolling)) {
		heard.clear ();
	}
	of      = s;
	rolling = now;
	if (!s || s->deletion_in_progress ()) {
		return;
	}
	for (auto const& r : Logic::held (s->get_tracks ())) {
		std::shared_ptr<MidiTrack> t = std::dynamic_pointer_cast<MidiTrack> (r);
		if (!t || !t->logic_heard ().read_space ()) {
			continue;
		}
		std::vector<Event>& l = heard[t->id ()];
		Event               e;
		Evoral::EventType   type;
		while (t->logic_heard ().read_space () && t->logic_heard ().read_prefix (&e.at, &type, &e.size) && t->logic_heard ().read_contents (e.size, e.data.data ())) {
			l.push_back (e);
		}
	}
}

bool
Logic::Capture::any ()
{
	for (auto const& t : PublicEditor::instance ().get_selection ().tracks) {
		MidiTimeAxisView* m = dynamic_cast<MidiTimeAxisView*> (t);
		if (m && heard.count (m->route ()->id ())) {
			return true;
		}
	}
	return false;
}

void
Editor::logic_capture ()
{
	Logic::Capture::poll (_session);
	MidiTimeAxisView* v = 0;
	for (auto const& t : selection->tracks) {
		MidiTimeAxisView* m = dynamic_cast<MidiTimeAxisView*> (t);
		if (m && !v && heard.count (m->route ()->id ())) {
			v = m;
		}
	}
	Location const* const cycle = _session->get_play_loop () ? transport_loop_location () : 0;
	std::vector<Pass>     l;
	if (v) {
		l = passes_of (heard[v->route ()->id ()], cycle, 0);
	}
	if (l.empty ()) {
		Logic::notice (_("There is nothing to capture"));
		return;
	}
	heard.erase (v->route ()->id ());

	std::set<PBD::ID> old;
	v->track ()->playlist ()->foreach_region ([&] (std::shared_ptr<Region> r) { old.insert (r->id ()); });

	begin_reversible_command (_("capture as recording"));
	for (auto const& p : l) {
		const std::pair<samplepos_t, samplepos_t> e    = extent (p);
		std::pair<Beats, Beats>                   bars = bars_around (e.first, e.second);
		if (cycle && e.first >= cycle->start_sample () && e.second <= cycle->end_sample ()) {
			bars = { cycle->start ().beats (), cycle->end ().beats () };
		}
		make_region (*_session, *v, bars.first, bars.second, p);
	}
	commit_reversible_command ();
	if (l.size () > 1) {
		Logic::Takes::fold (*this, v->track (), old);
	}
	logic_select ([&] (std::shared_ptr<Region> r) { return r->playlist () == v->track ()->playlist () && !old.count (r->id ()); }, _("select captured region"));
}

/** the first one that is selected */
std::shared_ptr<AudioRegion>
Editor::logic_audio_region ()
{
	for (auto const& v : selection->regions) {
		if (std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (v->region ())) {
			return a;
		}
	}
	Logic::notice (_("Select an audio region first"));
	return std::shared_ptr<AudioRegion> ();
}

/** A new instrument track with a region that plays @p p, shown in the Piano Roll */
MidiTimeAxisView*
Editor::logic_track_from (AudioRegion const& a, Pass const& p, PluginInfoPtr const* instrument, std::string const& command, std::function<void ()> also)
{
	auto              made = Logic::create_tracks (*this, Logic::InstrumentTracks, 1, instrument, a.name ().c_str ());
	MidiTimeAxisView* v    = made.empty () ? 0 : dynamic_cast<MidiTimeAxisView*> (time_axis_view_from_stripable (made.front ()));
	if (!v) {
		return 0;
	}
	const std::pair<samplepos_t, samplepos_t> e    = extent (p);
	const std::pair<Beats, Beats>             bars = bars_around (std::min (e.first, a.position_sample ()), e.second);
	begin_reversible_command (command);
	MidiPtr r = make_region (*_session, *v, bars.first, bars.second, p);
	if (also) {
		also ();
	}
	commit_reversible_command ();
	logic_select ([&] (std::shared_ptr<Region> x) { return x == r; }, _("select region"));
	if (!logic_editors_shown () || !_logic_editors->in_piano_roll ()) {
		logic_piano_roll ();
	}
	return v;
}

/** The notes as they are in the editor, with what was changed in them. The
 * region has the place and the name of the audio */
void
Editor::logic_flex_to_midi ()
{
	std::shared_ptr<AudioRegion> a = logic_audio_region ();
	if (!a) {
		return;
	}
	std::shared_ptr<FlexAnalysis const> k = Flex::analysis (a);
	std::shared_ptr<FlexState const>    f = a->flex ();
	if (!k) {
		Logic::notice (_("The region is still being analyzed"));
		return;
	}
	const samplepos_t start = a->start ().samples (), length = a->length_samples ();
	Pass              p;
	std::vector<float> loud;
	for (FlexState::Note const& n : f->notes.empty () ? f->rested (k->notes) : f->notes) {
		const samplepos_t from = std::max<samplepos_t> (0, n.at - start), to = std::min<samplepos_t> (length, n.end - start);
		if (to <= from) {
			continue;
		}
		/* its loudness, with the gain it was given */
		double sum = 0;
		int    count = 0;
		for (samplepos_t s = n.from - k->from; s < n.until - k->from; s += k->track.hop) {
			const size_t i = std::max<samplepos_t> (0, s) / k->track.hop;
			if (i < k->track.level.size ()) {
				sum += pow (10, k->track.level[i] / 10);
				++count;
			}
		}
		loud.push_back (10 * log10 (count ? sum / count + 1e-12 : 1e-12) + n.gain);
		p.notes.push_back ({ a->position_sample () + from, a->position_sample () + to, 0, (uint8_t) n.key, 100 });
	}
	if (p.notes.empty ()) {
		Logic::notice (_("No notes were found in this region"));
		return;
	}
	/* measured in Logic: the loudest one has 127, and 36 dB less is 1 */
	const float top = *std::max_element (loud.begin (), loud.end ());
	for (size_t i = 0; i < loud.size (); ++i) {
		p.notes[i].velocity = (uint8_t) std::max (1., std::min (127., rint (127 + (loud[i] - top) * 3.5)));
	}
	auto              made = Logic::create_tracks (*this, Logic::InstrumentTracks, 1, 0, a->name ().c_str ());
	MidiTimeAxisView* v    = made.empty () ? 0 : dynamic_cast<MidiTimeAxisView*> (time_axis_view_from_stripable (made.front ()));
	if (!v) {
		return;
	}
	begin_reversible_command (_("create MIDI track from Flex Pitch data"));
	MidiPtr r = make_region (*_session, *v, beats_at (a->position_sample ()), beats_at (a->position_sample () + length), p);
	if (r) {
		std::static_pointer_cast<Region> (r)->set_name (a->name ());
	}
	commit_reversible_command ();
	logic_select ([&] (std::shared_ptr<Region> x) { return x == r; }, _("select region"));
	if (!logic_editors_shown () || !_logic_editors->in_piano_roll ()) {
		logic_piano_roll ();
	}
}

void
Editor::logic_audio_to_midi ()
{
	std::shared_ptr<AudioRegion> a = logic_audio_region ();
	if (!a) {
		return;
	}
	Pass p;
	try {
		CursorRAII  wait (*this, _cursors->wait);
		Transcriber t (_session->sample_rate ());
		p.notes = t.run (*a);
	} catch (failed_constructor const&) {
		Logic::notice (_("The notes could not be analyzed"));
		return;
	}
	if (p.notes.empty ()) {
		Logic::notice (_("No notes were found in this region"));
		return;
	}
	for (auto& n : p.notes) {
		n.from += a->position_sample ();
		n.to   += a->position_sample ();
	}
	logic_track_from (*a, p, 0, _("create MIDI track from audio region"));
}
