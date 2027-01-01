/*
 * OpenLogic - the menus Edit, Track, Navigate and Record
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <functional>
#include <map>
#include <memory>
#include <set>

#include "temporal/tempo.h"

#include "ardour/automation_list.h"
#include "ardour/gain_control.h"
#include "ardour/location.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/midi_track.h"
#include "ardour/mute_control.h"
#include "ardour/playlist.h"
#include "ardour/region.h"
#include "ardour/region_factory.h"
#include "ardour/route.h"
#include "ardour/session.h"
#include "ardour/session_playlists.h"
#include "ardour/solo_control.h"
#include "ardour/track.h"

#include "pbd/command.h"
#include "pbd/memento_command.h"

#include "editor.h"
#include "logic_buses.h"
#include "logic_dialogs.h"
#include "logic_editors.h"
#include "logic_menu.h"
#include "logic_menus.h"
#include "logic_panels.h"
#include "logic_stacks.h"
#include "logic_strip.h"
#include "logic_takes.h"
#include "logic_tracks.h"
#include "midi_time_axis.h"
#include "region_view.h"
#include "route_time_axis.h"
#include "selection.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

typedef std::shared_ptr<Region>             RegionP;
typedef std::shared_ptr<Route>              RouteP;
typedef std::function<bool (RegionP const&)> RegionTest;
typedef std::function<bool (RouteP const&)>  RouteTest;

static Editor&
ed ()
{
	return static_cast<Editor&> (PublicEditor::instance ());
}

static Gtk::Menu&
part (Gtk::Menu& m, char const* label, bool sensitive = true)
{
	Gtk::Menu* s = submenu (m, label);
	m.items ().back ().set_sensitive (sensitive);
	return *s;
}

/* ---- regions ---- */

static std::vector<RegionP>
chosen_regions ()
{
	std::vector<RegionP> v;
	for (auto const& r : ed ().get_selection ().regions) {
		v.push_back (r->region ());
	}
	return v;
}

static std::vector<std::shared_ptr<MidiRegion>>
chosen_midi ()
{
	std::vector<std::shared_ptr<MidiRegion>> v;
	for (auto const& r : chosen_regions ()) {
		if (std::shared_ptr<MidiRegion> m = std::dynamic_pointer_cast<MidiRegion> (r)) {
			v.push_back (m);
		}
	}
	return v;
}

/** in beats from the beginning of the project */
static Beats
note_at (MidiRegion const& r, std::shared_ptr<Evoral::Note<Beats>> const& n)
{
	return r.position ().beats () + (n->time () - r.start ().beats ());
}

static void
delete_notes (std::function<bool (MidiRegion const&, std::shared_ptr<Evoral::Note<Beats>> const&)> f)
{
	for (auto const& r : chosen_midi ()) {
		std::shared_ptr<MidiModel>    m   = r->model ();
		MidiModel::NoteDiffCommand*   cmd = m->new_note_diff_command (_("delete MIDI events"));
		bool                          any = false;
		{
			MidiModel::ReadLock lock (m->read_lock ());
			for (auto const& n : m->notes ()) {
				if (f (*r, n)) {
					cmd->remove (n);
					any = true;
				}
			}
		}
		if (any) {
			m->apply_diff_command_as_commit (r->session (), cmd);
		} else {
			delete cmd;
		}
	}
}

/** Separating MIDI events is one step: undoing it also takes away the tracks it made */
class SeparateCommand : public PBD::Command
{
public:
	SeparateCommand (std::shared_ptr<MidiRegion> r, RouteP from, int by)
		: PBD::Command (_("separate MIDI events"))
		, _region (r)
		, _from (from)
		, _by (by)
		, _was_muted (r->muted ())
	{
	}
	~SeparateCommand () { drop_references (); }

	void operator() () { make (); }
	void undo ();
	XMLNode& get_state () const { return *new XMLNode ("LogicSeparateCommand"); }

	/** @return how many different pitches or channels there are */
	size_t parts () const
	{
		std::shared_ptr<MidiRegion> r = _region.lock ();
		return r ? keys (*r).size () : 0;
	}
	bool make ();

private:
	int key (Evoral::Note<Beats> const& n) const { return _by == 0 ? (int) n.note () : (int) n.channel (); }

	std::set<int> keys (MidiRegion& r) const
	{
		std::set<int>       all;
		MidiModel::ReadLock lock (r.model ()->read_lock ());
		for (auto const& n : r.model ()->notes ()) {
			all.insert (key (*n));
		}
		return all;
	}
	void take_away ();
	void mute (bool yn)
	{
		if (std::shared_ptr<MidiRegion> r = _region.lock ()) {
			r->set_muted (yn);
			r->clear_changes (); /* not a change of the next command */
		}
	}

	std::weak_ptr<MidiRegion>         _region;
	std::weak_ptr<Route>              _from;
	int                               _by;
	bool                              _was_muted;
	std::vector<std::weak_ptr<Route>> _made;
};

bool
SeparateCommand::make ()
{
	std::shared_ptr<MidiRegion> r    = _region.lock ();
	RouteP                      from = _from.lock ();
	if (!r || !from) {
		return false;
	}
	Session&            s   = r->session ();
	const std::set<int> all = keys (*r);
	_made.clear ();
	{
		/* one by one: each has its own instrument, and a big one takes seconds */
		std::unique_ptr<XMLNode> state (&from->get_state ());
		Progress                 wait (_("Separating MIDI events…"));
		for (size_t i = 0; i < all.size (); ++i) {
			wait.at (i + 1, all.size ());
			const RouteList one = s.new_route_from_template (1, from->presentation_info ().order () + 1 + i, *state, std::string (), NewPlaylist);
			if (one.empty ()) {
				break;
			}
			_made.push_back (one.front ());
		}
	}
	if (_made.size () < all.size ()) {
		take_away ();
		return false;
	}
	auto to = _made.begin ();
	for (int k : all) {
		std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> ((to++)->lock ());
		/* its own notes, not those of the original */
		std::shared_ptr<MidiRegion> c = std::dynamic_pointer_cast<MidiRegion> (RegionFactory::create (std::static_pointer_cast<Region> (r), true, true));
		if (!t || !c) {
			continue;
		}
		c->set_muted (_was_muted);
		std::shared_ptr<MidiModel>  m   = c->model ();
		MidiModel::NoteDiffCommand* cmd = m->new_note_diff_command ("");
		{
			MidiModel::ReadLock lock (m->read_lock ());
			for (auto const& n : m->notes ()) {
				if (key (*n) != k) {
					cmd->remove (n);
				}
			}
		}
		m->apply_diff_command_only (cmd);
		delete cmd;
		t->playlist ()->add_region (c, r->position ());
		t->playlist ()->clear_changes ();
		t->playlist ()->clear_owned_changes ();
	}
	mute (true);
	return true;
}

void
SeparateCommand::undo ()
{
	take_away ();
	mute (_was_muted);
}

void
SeparateCommand::take_away ()
{
	std::shared_ptr<RouteList>             gone (new RouteList);
	std::vector<std::shared_ptr<Playlist>> lists;
	for (auto const& w : _made) {
		if (RouteP t = w.lock ()) {
			gone->push_back (t);
			if (std::shared_ptr<Track> k = std::dynamic_pointer_cast<Track> (t)) {
				lists.push_back (k->playlist ());
			}
		}
	}
	_made.clear ();
	if (gone->empty ()) {
		return;
	}
	Session& session = gone->front ()->session ();
	{
		DisplaySuspender ds;
		session.remove_routes (gone);
	}
	/* nobody else has these: they were made for the tracks */
	for (auto const& p : lists) {
		p->drop_references ();
		session.remove_playlist (p);
	}
}

void
Menus::separate_events (int by)
{
	Editor&  e = ed ();
	Session* s = e.session ();
	/* now: the new tracks take the selection */
	std::vector<std::pair<std::shared_ptr<MidiRegion>, RouteP>> chosen;
	for (auto const& r : chosen_midi ()) {
		for (auto const& i : e.get_selection ().regions) {
			MidiTimeAxisView* v = i->region () == r ? dynamic_cast<MidiTimeAxisView*> (&i->get_time_axis_view ()) : 0;
			if (v) {
				chosen.push_back ({ r, v->route () });
			}
		}
	}
	std::vector<PBD::Command*> done;
	for (auto const& c : chosen) {
		std::unique_ptr<SeparateCommand> cmd (new SeparateCommand (c.first, c.second, by));
		if (cmd->parts () < 2) {
			notice (by == 0 ? _("There is only one pitch in the region") : _("There is only one MIDI channel in the region"));
		} else if (!cmd->make ()) {
			notice (_("Some tracks could not be created"));
		} else {
			done.push_back (cmd.release ());
		}
	}
	if (!done.empty ()) {
		e.begin_reversible_command (_("separate MIDI events"));
		s->add_commands (done);
		e.commit_reversible_command ();
	}
}

/** time stretching, so that each region gets a new length */
static void
stretch (std::function<samplecnt_t (RegionP const&)> f)
{
	Editor& e = ed ();
	for (auto const& r : chosen_regions ()) {
		const samplecnt_t to = f (r);
		if (to > 0 && r->length_samples () > 0) {
			e.logic_fit_tempo (r, TempoMap::use ()->tempo_at (r->position ()).quarter_notes_per_minute () * to / r->length_samples ());
		}
	}
}

void
Menus::select_tracks (RouteTest f)
{
	TrackViewList l;
	for (auto const& t : ed ().get_track_views ()) {
		RouteTimeAxisView* v = dynamic_cast<RouteTimeAxisView*> (t);
		if (v && !v->hidden () && !v->route ()->is_singleton () && f (v->route ())) {
			l.push_back (v);
		}
	}
	ed ().get_selection ().set (l);
}

/** the menu Edit, also that of the Tracks area */
void
Menus::edit (Gtk::Menu& m)
{
	Selection& sel    = ed ().get_selection ();
	const bool region = !sel.regions.empty (), notes = !chosen_midi ().empty ();
	const bool cycle  = ed ().transport_loop_location () != 0;
	auto       only   = [&] (Gtk::Menu& k, bool on) { k.items ().back ().set_sensitive (on); };
	action_item (m, "Editing", "undo", _("Undo"));
	action_item (m, "Editing", "redo", _("Redo"));
	action_item (m, "Editor", "logic-undo-history", _("Undo History\u2026"));
	action_item (m, "Editor", "logic-delete-undo-history", _("Delete Undo History"));
	separator (m);
	action_item (m, "Editing", "editor-cut", _("Cut"));
	only (m, !sel.empty ());
	action_item (m, "Editing", "editor-copy", _("Copy"));
	only (m, !sel.empty ());
	action_item (m, "Editing", "editor-paste", _("Paste"));
	action_item (m, "Editing", "editor-delete", _("Delete"));
	only (m, !sel.empty ());
	separator (m);

	/* what is selected */
	Gtk::Menu& t = part (m, _("Select"));
	auto       regions = [&] (char const* label, bool on, std::function<RegionTest ()> make) {
		item (t, label, [make] () {
			const RegionTest f = make ();
			ed ().logic_select ([f] (RegionP r) { return f (r); }, _("select regions"));
		}, on);
	};
	action_item (t, "Editor", "select-all-objects", _("All"));
	regions (_("All Following"), region, [] () -> RegionTest {
		timepos_t at = timepos_t::max (AudioTime);
		for (auto const& r : chosen_regions ()) {
			at = std::min (at, r->position ());
		}
		return [at] (RegionP const& r) { return r->position () >= at; };
	});
	regions (_("All Following of Same Track"), region, [] () -> RegionTest {
		std::map<std::shared_ptr<Playlist>, timepos_t> at;
		for (auto const& r : chosen_regions ()) {
			auto i = at.find (r->playlist ());
			if (i == at.end () || r->position () < i->second) {
				at[r->playlist ()] = r->position ();
			}
		}
		return [at] (RegionP const& r) {
			auto i = at.find (r->playlist ());
			return i != at.end () && r->position () >= i->second;
		};
	});
	regions (_("All Inside Locators"), cycle, [] () -> RegionTest {
		Location const* c = ed ().transport_loop_location ();
		const timepos_t a = c->start (), b = c->end ();
		return [a, b] (RegionP const& r) { return r->position () >= a && r->position () < b; };
	});
	separator (t);
	action_item (t, "Editor", "logic-select-muted", _("Muted Regions"));
	regions (_("Overlapped Regions"), true, [] () -> RegionTest {
		return [] (RegionP const& r) {
			std::shared_ptr<Playlist> pl = r->playlist ();
			if (!pl) {
				return false;
			}
			std::shared_ptr<RegionList> l = pl->region_list ();
			return std::any_of (l->begin (), l->end (), [&] (RegionP const& o) { return o != r && o->position () < r->end_position () && r->position () < o->end_position (); });
		};
	});
	regions (_("Same-Colored Regions"), region, [] () -> RegionTest {
		/* a region has the colour of its track */
		std::set<std::shared_ptr<Playlist>> same;
		std::set<uint32_t>                  colors;
		std::vector<RouteTimeAxisView*>     all;
		for (auto const& v : ed ().get_track_views ()) {
			if (RouteTimeAxisView* q = dynamic_cast<RouteTimeAxisView*> (v)) {
				all.push_back (q);
			}
		}
		for (auto const& r : chosen_regions ()) {
			for (auto const& q : all) {
				if (q->track () && q->track ()->playlist () == r->playlist ()) {
					colors.insert (q->route ()->presentation_info ().color ());
				}
			}
		}
		for (auto const& q : all) {
			if (q->track () && colors.count (q->route ()->presentation_info ().color ())) {
				same.insert (q->track ()->playlist ());
			}
		}
		return [same] (RegionP const& r) { return same.count (r->playlist ()) > 0; };
	});
	separator (t);
	regions (_("Empty Regions"), true, [] () -> RegionTest {
		return [] (RegionP const& r) {
			std::shared_ptr<MidiRegion> k = std::dynamic_pointer_cast<MidiRegion> (r);
			return k && k->model () && k->model ()->notes ().empty ();
		};
	});
	regions (_("Equal Regions"), region, [] () -> RegionTest {
		const std::vector<RegionP> v = chosen_regions ();
		return [v] (RegionP const& r) {
			return std::any_of (v.begin (), v.end (), [&] (RegionP const& o) { return o == r || (o->source () == r->source () && o->start () == r->start () && o->length_samples () == r->length_samples ()); });
		};
	});
	action_item (t, "Editor", "logic-same-position", _("Equal Subpositions"));
	only (t, region);
	separator (t);
	item (t, _("Deselect All"), [] () { ed ().logic_select ([] (RegionP) { return false; }, _("deselect all")); }, region);
	regions (_("Deselect Outside Locators"), region && cycle, [] () -> RegionTest {
		Location const*            c = ed ().transport_loop_location ();
		const timepos_t            a = c->start (), b = c->end ();
		const std::vector<RegionP> v = chosen_regions ();
		return [a, b, v] (RegionP const& r) { return std::find (v.begin (), v.end (), r) != v.end () && r->position () < b && r->end_position () > a; };
	});
	action_item (t, "Editor", "logic-invert", _("Invert Selection"));

	Gtk::Menu& k = part (m, _("Select Tracks"));
	auto       tracks = [&] (char const* label, RouteTest f, bool on = true) { item (k, label, [f] () { select_tracks (f); }, on); };
	auto       is     = [] (RouteP const& r, PresentationInfo::Flag f) { return (r->presentation_info ().flags () & f) != 0; };
	tracks (_("Select All Tracks"), [] (RouteP const&) { return true; });
	separator (k);
	tracks (_("Select Unused Tracks"), [] (RouteP const& r) {
		std::shared_ptr<Track> q = std::dynamic_pointer_cast<Track> (r);
		return q && q->playlist () && q->playlist ()->n_regions () == 0;
	});
	tracks (_("Select Muted Tracks"), [] (RouteP const& r) { return r->mute_control ()->muted_by_self (); });
	tracks (_("Select Soloed Tracks"), [] (RouteP const& r) { return r->solo_control ()->self_soloed (); });
	std::set<uint32_t> colors;
	for (auto const& v : sel.tracks) {
		if (RouteTimeAxisView* q = dynamic_cast<RouteTimeAxisView*> (v)) {
			colors.insert (q->route ()->presentation_info ().color ());
		}
	}
	tracks (_("Select Same-Colored Tracks"), [colors] (RouteP const& r) { return colors.count (r->presentation_info ().color ()) > 0; }, !colors.empty ());
	separator (k);
	tracks (_("Select Instrument Tracks"), [is] (RouteP const& r) { return is (r, PresentationInfo::MidiTrack) && r->the_instrument (); });
	tracks (_("Select MIDI Tracks"), [is] (RouteP const& r) { return is (r, PresentationInfo::MidiTrack) && !r->the_instrument (); });
	tracks (_("Select Audio Tracks"), [is] (RouteP const& r) { return is (r, PresentationInfo::AudioTrack); });
	tracks (_("Select Aux Tracks"), [] (RouteP const& r) { return !is_strip_track (r) && Stacks::kind (r) == Stacks::None; });
	tracks (_("Select Summing Stack Tracks"), [] (RouteP const& r) { return Stacks::kind (r) == Stacks::Summing; });
	tracks (_("Select Folder Stack Tracks"), [] (RouteP const& r) { return Stacks::kind (r) == Stacks::Folder; });
	separator (m);
	action_item (m, "Editor", "logic-flex", _("Show/Hide Flex Pitch/Time"));
	separator (m);

	Gtk::Menu& rp = part (m, _("Repeat"), region);
	action_item (rp, "Editor", "duplicate", _("Once"));
	action_item (rp, "Editor", "multi-duplicate", _("Multiple…"));
	Gtk::Menu& s = part (m, _("Split"));
	action_item (s, "Editor", "split-region", _("Regions at Playhead"));
	action_item (s, "Editor", "separate-from-loop", _("Regions at Locators"));
	action_item (s, "Region", "split-region-at-transients", _("At Transients"));
	Gtk::Menu& j = part (m, _("Bounce or Join"), region);
	action_item (j, "Region", "bounce-regions-processed", _("Bounce Regions in Place…"));
	action_item (j, "Editor", "logic-join-tracks", _("Join"));
	only (j, sel.regions.size () > 1);
	action_item (j, "Editor", "logic-join", _("Join per Tracks"));
	only (j, sel.regions.size () > 1);
	Gtk::Menu& v = part (m, _("Move"), region);
	action_item (v, "Region", "align-regions-start", _("To Playhead"));
	action_item (v, "Region", "naturalize-region", _("To Recorded Position"));
	action_item (v, "Region", "snap-regions-to-grid", _("To Beat"));
	separator (v);
	action_item (v, "Editor", "logic-shuffle-left", _("Shuffle Left"));
	action_item (v, "Editor", "logic-shuffle-right", _("Shuffle Right"));
	separator (v);
	action_item (v, "Region", "nudge-backward", _("Nudge Left"));
	action_item (v, "Region", "nudge-forward", _("Nudge Right"));
	action_item (v, "Editor", "logic-slip-left", _("Slip Left"));
	action_item (v, "Editor", "logic-slip-right", _("Slip Right"));
	action_item (v, "Editor", "logic-rotate-left", _("Rotate Left"));
	action_item (v, "Editor", "logic-rotate-right", _("Rotate Right"));
	Gtk::Menu& tr = part (m, _("Trim"), region);
	action_item (tr, "Region", "remove-overlap", _("Remove Overlaps"));
	action_item (tr, "Region", "region-fill-track", _("Fill within Locators"));
	only (tr, cycle);
	action_item (tr, "Region", "trim-region-to-loop", _("Crop Outside Locators"));
	only (tr, cycle);
	separator (tr);
	action_item (tr, "Region", "trim-to-previous-region", _("Region Start to Previous Region"));
	action_item (tr, "Region", "trim-front", _("Region Start to Playhead"));
	separator (tr);
	action_item (tr, "Region", "trim-to-next-region", _("Region End to Next Region"));
	action_item (tr, "Region", "trim-back", _("Region End to Playhead"));
	Gtk::Menu& c = part (m, _("Convert"), region);
	action_item (c, "Region", "fork-region", _("Alias to Real Copy"));
	action_item (c, "Editor", "logic-audio-to-midi", _("Create MIDI Track from Audio Region"));
	action_item (c, "Editor", "logic-to-sampler", _("To New Sampler Track…"));
	action_item (c, "Region", "bounce-regions-unprocessed", _("Audio Regions to New Audio Files"));
	Gtk::Menu& ts = part (m, _("Time Stretch"), region);
	item (ts, _("Region Length to Locators"), [] () {
		Location const*   k = ed ().transport_loop_location ();
		const samplecnt_t n = k ? k->end_sample () - k->start_sample () : 0;
		stretch ([n] (RegionP const&) { return n; });
	}, cycle);
	item (ts, _("Region Length to Nearest Bar"), [] () {
		stretch ([] (RegionP const& r) {
			TempoMap::SharedPtr map (TempoMap::use ());
			const double        bar  = map->meter_at (r->position ()).divisions_per_bar () * 4. / map->meter_at (r->position ()).note_value ();
			const double        len  = DoubleableBeats (r->end_position ().beats () - r->position ().beats ()).to_double ();
			const double        want = std::max (1., rint (len / bar)) * bar;
			return timepos_t (r->position ().beats () + Beats::from_double (want)).samples () - r->position_sample ();
		});
	});
	separator (m);

	Gtk::Menu& d = part (m, _("Delete MIDI Events"), notes);
	item (d, _("Duplicates"), [] () {
		std::set<std::tuple<MidiRegion const*, int, int, int64_t>> seen;
		delete_notes ([&seen] (MidiRegion const& r, std::shared_ptr<Evoral::Note<Beats>> const& n) { return !seen.insert (std::make_tuple (&r, (int) n->note (), (int) n->channel (), n->time ().to_ticks ())).second; });
	});
	for (int out = 0; out < 2; ++out) {
		item (d, out ? _("Outside Locators") : _("Inside Locators"), [out] () {
			Location const* k = ed ().transport_loop_location ();
			const Beats     a = k->start ().beats (), b = k->end ().beats ();
			delete_notes ([a, b, out] (MidiRegion const& r, std::shared_ptr<Evoral::Note<Beats>> const& n) {
				const Beats at = note_at (r, n);
				return (at >= a && at < b) != (out == 1);
			});
		}, cycle);
	}
	item (d, _("Outside Region Boundaries"), [] () {
		delete_notes ([] (MidiRegion const& r, std::shared_ptr<Evoral::Note<Beats>> const& n) {
			const Beats at = note_at (r, n);
			return at < r.position ().beats () || at >= r.end_position ().beats ();
		});
	});
	Gtk::Menu& p = part (m, _("Separate MIDI Events"), notes);
	item (p, _("by Note Pitch"), [] () { Glib::signal_idle ().connect_once ([] () { separate_events (0); }); });
	item (p, _("by MIDI Channel"), [] () { Glib::signal_idle ().connect_once ([] () { separate_events (1); }); });
	Gtk::Menu& x = part (m, _("Cut/Insert Time"), cycle);
	action_item (x, "Editor", "logic-cut-section", _("Cut Section Between Locators"));
	action_item (x, "Editor", "logic-copy-section", _("Copy Section Between Locators"));
	action_item (x, "Editor", "logic-insert-section", _("Insert Section at Playhead"));
	action_item (x, "Editor", "logic-insert-silence", _("Insert Silence at Locators"));
	action_item (x, "Editor", "logic-repeat-section", _("Repeat Section Between Locators"));
	Gtk::Menu& te = part (m, _("Tempo"));
	item (te, _("Apply Region Tempo to Project Tempo…"), [] () {
		const RegionP r     = chosen_regions ().front ();
		double        first = 0;
		const double  bpm   = SmartTempo::detect (r, &first);
		if (bpm <= 0) {
			notice (_("No tempo was found in this region"));
			return;
		}
		ed ().logic_set_tempo_at (r->position (), rint (bpm * 100) / 100);
		ed ().logic_align_downbeat (r, first);
	}, region && !notes);
	item (te, _("Apply Project Tempo to Region and Downbeat"), [] () {
		const RegionP r     = chosen_regions ().front ();
		double        first = 0;
		const double  bpm   = SmartTempo::detect (r, &first);
		if (bpm <= 0) {
			notice (_("No tempo was found in this region"));
			return;
		}
		ed ().logic_align_downbeat (r, first);
		ed ().logic_fit_tempo (r, bpm);
	}, region && !notes);
	separator (te);
	item (te, _("Adjust Tempo using Region Length and Locators"), [] () {
		const RegionP   r = chosen_regions ().front ();
		Location const* k = ed ().transport_loop_location ();
		const double    q = DoubleableBeats (k->end ().beats () - k->start ().beats ()).to_double ();
		ed ().logic_set_tempo_at (r->position (), q * 60. * r->session ().sample_rate () / std::max<samplecnt_t> (1, r->length_samples ()));
	}, region && cycle);
	separator (te);
	action_item (te, "Editor", "logic-lists", _("Show Tempo List"));
}

/* ---- tracks ---- */

void
Menus::hide_unselected ()
{
	Editor&             e   = ed ();
	const TrackViewList all = e.get_track_views ();
	for (auto const& t : all) {
		if (dynamic_cast<RouteTimeAxisView*> (t) && !e.get_selection ().selected (t)) {
			e.hide_track_in_display (t);
		}
	}
}

/** a track that the user hid, and not a bus that is only in the Mixer or a closed stack */
static bool
put_away (TimeAxisView* t)
{
	RouteTimeAxisView* q = dynamic_cast<RouteTimeAxisView*> (t);
	if (!q || q->route ()->is_master () || q->marked_for_display () || Buses::only_in_mixer (q->route ())) {
		return false;
	}
	const RouteP p = Stacks::parent (q->route ());
	return !p || Stacks::open (p);
}

bool
Menus::any_hidden ()
{
	for (auto const& t : ed ().get_track_views ()) {
		if (put_away (t)) {
			return true;
		}
	}
	return false;
}

void
Menus::unhide_all ()
{
	const TrackViewList all = ed ().get_track_views ();
	for (auto const& t : all) {
		if (put_away (t)) {
			ed ().show_track_in_display (t);
		}
	}
}

/** the subtracks go with their stack */
static void
sort_tracks (std::function<bool (RouteP const&, RouteP const&)> before)
{
	Session* s = ed ().session ();
	if (!s) {
		return;
	}
	const Stacks::Layout was = Stacks::layout (*s);
	std::vector<RouteP>  main;
	RouteList            all = *s->get_routes ();
	all.sort (Stripable::Sorter (true));
	for (auto const& r : all) {
		if (!r->is_singleton () && !r->is_auditioner () && !Stacks::parent (r)) {
			main.push_back (r);
		}
	}
	std::stable_sort (main.begin (), main.end (), before);
	std::unique_ptr<PresentationInfo::ChangeSuspender> cs (new PresentationInfo::ChangeSuspender);
	PresentationInfo::order_t                          n = 0;
	std::function<void (RouteP const&)> put = [&] (RouteP const& r) {
		r->set_presentation_order (n++);
		Stacks::Routes kids = Stacks::children (r);
		std::stable_sort (kids.begin (), kids.end (), [] (RouteP const& a, RouteP const& b) { return a->presentation_info ().order () < b->presentation_info ().order (); });
		for (auto const& c : kids) {
			put (c);
		}
	};
	for (auto const& r : main) {
		put (r);
	}
	cs.reset ();
	Stacks::moved (ed (), was, _("Sort Tracks"));
	s->set_dirty ();
}

/** one step of Undo for what @p f does to the playlist of the track */
static void
change_alternative (std::shared_ptr<Track> t, std::string const& name, std::function<void ()> f)
{
	Session& s = t->session ();
	if (t->freeze_state () == Track::Frozen || s.actively_recording ()) {
		return;
	}
	XMLNode* before = &t->playlist_state ();
	f ();
	s.begin_reversible_command (name);
	s.commit_reversible_command (new MementoCommand<Track> (*t, before, &t->playlist_state ()));
}

static void
new_alternative (std::shared_ptr<Track> t, std::string const& name, std::function<void ()> f)
{
	const std::shared_ptr<Playlist> before = t->playlist ();
	change_alternative (t, name, f);
	if (t->playlist () != before) {
		Takes::alternative_from (t, before);
	}
}

void
Menus::use_alternative (std::shared_ptr<Track> t, std::shared_ptr<Playlist> p)
{
	if (p != t->playlist ()) {
		change_alternative (t, _("select track alternative"), [&] () { t->use_playlist (t->data_type (), p); });
	}
}

void
Menus::alternatives (Gtk::Menu& m, RouteTimeAxisView& v)
{
	std::shared_ptr<Track>   t     = v.track ();
	RouteTimeAxisView* const view  = &v;
	const bool               ok    = t->freeze_state () != Track::Frozen;
	const Takes::List        all   = Takes::alternatives (t);
	const bool               other = all.size () > 1;
	if (other) {
		for (auto const& p : all) {
			std::weak_ptr<Playlist> w = p;
			check_item (m, Takes::alternative_name (t, p), p == t->playlist (), [t, w] () {
				if (std::shared_ptr<Playlist> p = w.lock ()) {
					use_alternative (t, p);
				}
			});
			m.items ().back ().set_sensitive (ok);
		}
		separator (m);
	}
	item (m, _("New"), [t] () { new_alternative (t, _("new track alternative"), [&] () { t->use_new_playlist (t->data_type ()); }); }, ok);
	item (m, _("Duplicate"), [t] () { new_alternative (t, _("duplicate track alternative"), [&] () { t->use_copy_playlist (); }); }, ok);
	item (m, _("Rename"), [t] () {
		std::weak_ptr<Playlist> w = t->playlist ();
		ask (ARDOUR_UI::instance ()->main_window (), _("Track Alternative Name"), Takes::alternative_name (t, t->playlist ()), [w] (std::string const& n) {
			std::shared_ptr<Playlist> p = w.lock ();
			if (p && !n.empty ()) {
				Takes::rename_alternative (p, n);
			}
		});
	}, ok);
	const RegionSelection& rs = ed ().get_selection ().regions;
	item (m, _("Rename by Region"), [t] () {
		const RegionSelection& rs = ed ().get_selection ().regions;
		if (!rs.empty ()) {
			Takes::rename_alternative (t->playlist (), rs.front ()->region ()->name ());
		}
	}, ok && other && !rs.empty () && rs.front ()->region ()->playlist () == t->playlist ());
	item (m, _("Delete Inactive"), [t] () { Takes::delete_inactive (t); }, ok && other);
	separator (m);
	check_item (m, _("Show Inactive"), v.logic_alternatives_shown (), [view] () { view->logic_show_alternatives (!view->logic_alternatives_shown ()); });
	m.items ().back ().set_sensitive (other);
}

void
Menus::tracks (Gtk::Menu& m)
{
	action_item (m, "Main", "AddTrackBus", _("New Tracks…"));
	create_items (m);
	action_item (m, "Editor", "logic-convert-stack", _("Convert Folder Stack to Summing Stack"));
	separator (m);
	action_item (m, "Editor", "logic-global-tracks", ed ().logic_globals_shown () ? _("Hide Global Tracks") : _("Show Global Tracks"));
	separator (m);
	check_item (m, _("Show Track Alternatives"), HeaderConfig::get ().alternatives, [] () {
		HeaderConfig& c = HeaderConfig::get ();
		c.alternatives  = !c.alternatives;
		c.save ();
		ed ().queue_draw_logic_headers ();
	});
	separator (m);
	action_item (m, "Editor", "logic-to-sampler", _("Convert Regions to New Sampler Track…"));
	separator (m);
	action_item (m, "Editor", "find-and-display-stripable", _("Search and Select Track…"));
	const bool one = !ed ().get_selection ().tracks.empty ();
	item (m, _("Hide Selected Track"), [] () {
		const TrackViewList l = ed ().get_selection ().tracks;
		for (auto const& t : l) {
			ed ().hide_track_in_display (t);
		}
	}, one);
	item (m, _("Hide Unselected Tracks"), [] () { hide_unselected (); }, one);
	item (m, _("Unhide All"), [] () { unhide_all (); }, any_hidden ());
	separator (m);
	Gtk::Menu& s = part (m, _("Sort Tracks by"), ed ().session () != 0);
	auto       used = [] (RouteP const& r) {
		std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (r);
		return !t || !t->playlist () || t->playlist ()->n_regions () > 0;
	};
	item (s, _("Instrument Name"), [] () {
		auto name = [] (RouteP const& r) {
			std::shared_ptr<Processor> p = r->the_instrument ();
			/* those without one go last */
			return p ? "0" + p->display_name () : std::string ("1");
		};
		sort_tracks ([name] (RouteP const& a, RouteP const& b) { return name (a) < name (b); });
	});
	item (s, _("Track Name"), [] () { sort_tracks ([] (RouteP const& a, RouteP const& b) { return g_utf8_collate (a->name ().c_str (), b->name ().c_str ()) < 0; }); });
	item (s, _("Used/Unused"), [used] () { sort_tracks ([used] (RouteP const& a, RouteP const& b) { return used (a) && !used (b); }); });
	item (s, _("Creation Date"), [] () { sort_tracks ([] (RouteP const& a, RouteP const& b) { return a->id () < b->id (); }); });
	separator (m);
	action_item (m, "Editor", "logic-track-color", _("Assign Track Color…"));
	action_item (m, "Editor", "logic-configure-header", _("Configure Track Header…"));
}

/* ---- navigate ---- */

static void
go (timepos_t const& t)
{
	if (Session* s = ed ().session ()) {
		s->request_locate (std::max<samplepos_t> (0, t.samples ()));
	}
}

/** the locators go ahead or back by what there is between them */
void
Menus::move_locators (int by)
{
	Location const* c = ed ().transport_loop_location ();
	if (!c) {
		return;
	}
	const Beats a = c->start ().beats (), b = c->end ().beats (), len = b - a;
	if (by < 0 && a < len) {
		return;
	}
	ed ().set_loop_range (timepos_t (by < 0 ? a - len : b), timepos_t (by < 0 ? a : b + len), _("move locators"));
}

static Location*
marker_at_playhead ()
{
	Session*  s    = ed ().session ();
	Location* best = 0;
	if (s) {
		const timepos_t now (s->transport_sample ());
		for (auto const& l : s->locations ()->list ()) {
			if (l->is_mark () && !l->is_hidden () && !l->is_session_range () && l->start_sample () <= now.samples () && (!best || l->start () > best->start ())) {
				best = l;
			}
		}
	}
	return best;
}

void
Menus::navigate (Gtk::Menu& m)
{
	Session*   s     = ed ().session ();
	const bool cycle = ed ().transport_loop_location () != 0;
	check_item (m, _("Cycle Mode"), s && s->get_play_loop (), [] () { activate ("Transport", "Loop"); });
	separator (m);
	Gtk::Menu& g = part (m, _("Go To"), s != 0);
	action_item (g, "Transport", "GotoZero", _("Beginning"));
	action_item (g, "Transport", "focus-on-clock", _("Position…"));
	separator (g);
	item (g, _("Left Locator"), [] () { go (ed ().transport_loop_location ()->start ()); }, cycle);
	item (g, _("Right Locator"), [] () { go (ed ().transport_loop_location ()->end ()); }, cycle);
	separator (g);
	timepos_t  a, b;
	const bool some = !ed ().get_selection ().regions.empty () && ed ().get_selection_extents (a, b);
	item (g, _("Selection Start"), [a] () { go (a); }, some);
	item (g, _("Selection End"), [b] () { go (b); }, some);
	separator (g);
	action_item (g, "Common", "jump-forward-to-mark", _("Next Marker"));
	action_item (g, "Common", "jump-backward-to-mark", _("Previous Marker"));
	if (s) {
		std::vector<std::pair<timepos_t, std::string>> marks;
		for (auto const& l : s->locations ()->list ()) {
			if (l->is_mark () && !l->is_hidden () && !l->is_session_range ()) {
				marks.push_back ({ l->start (), l->name () });
			}
		}
		std::sort (marks.begin (), marks.end (), [] (auto const& x, auto const& y) { return x.first < y.first; });
		if (!marks.empty ()) {
			separator (g);
		}
		for (auto const& k : marks) {
			const timepos_t w = k.first;
			item (g, k.second, [w] () { go (w); });
		}
	}
	action_item (m, "Editor", "logic-cycle-exact", _("Set Locators by Selection and Enable Cycle"));
	action_item (m, "Editor", "logic-cycle-from-selection", _("Set Rounded Locators by Selection and Enable Cycle"));
	separator (m);
	action_item (m, "Editor", "logic-locators-forward", _("Move Locators Forward by Cycle Length"));
	action_item (m, "Editor", "logic-locators-back", _("Move Locators Backwards by Cycle Length"));
	separator (m);
	action_item (m, "Common", "add-location-from-playhead", _("Create Marker"));
	Gtk::Menu& o = part (m, _("Other"), some);
	item (o, _("Create Marker for Region Selection"), [a] () {
		if (Session* s = ed ().session ()) {
			std::string name;
			s->locations ()->next_available_name (name, "mark");
			s->begin_reversible_command (_("add marker"));
			XMLNode& before = s->locations ()->get_state ();
			s->locations ()->add (new Location (*s, a, a, name, Location::IsMark), true);
			s->add_command (new MementoCommand<Locations> (*s->locations (), &before, &s->locations ()->get_state ()));
			s->commit_reversible_command ();
		}
	}, some);
	Location* here = marker_at_playhead ();
	item (m, _("Rename Marker"), [] () {
		if (Location* l = marker_at_playhead ()) {
			const PBD::ID id = l->id ();
			ask (ARDOUR_UI::instance ()->main_window (), _("Marker Name"), l->name (), [id] (std::string const& n) {
				Location* k = ed ().session () ? ed ().session ()->locations ()->get_location_by_id (id) : 0;
				if (k && !n.empty ()) {
					k->set_name (n);
					ed ().session ()->set_dirty ();
				}
			});
		}
	}, here != 0);
	item (m, _("Delete Marker at Playhead"), [] () {
		if (Location* l = marker_at_playhead ()) {
			ed ().session ()->locations ()->remove (l);
		}
	}, here != 0);
	separator (m);
	action_item (m, "Editor", "logic-marker-list", _("Open Marker List"));
}

/* ---- record ---- */

void
Menus::count_in_items (Gtk::Menu& m)
{
	Session* s = ed ().session ();
	if (!s) {
		return;
	}
	const bool on    = s->config.get_count_in ();
	const int  bars  = s->config.get_count_in_bars ();
	const int  beats = s->config.get_count_in_beats ();
	auto       set   = [] (bool yn, int b, int q) {
		return [yn, b, q] () {
			if (Session* s = ed ().session ()) {
				s->config.set_count_in_bars (b);
				s->config.set_count_in_beats (q);
				s->config.set_count_in (yn);
			}
		};
	};
	check_item (m, _("None"), !on, set (false, bars, beats));
	for (int i = 1; i <= 6; ++i) {
		check_item (m, i == 1 ? _("1 Bar") : string_compose (_("%1 Bars"), i), on && !beats && bars == i, set (true, i, 0));
	}
	separator (m);
	for (int i = 1; i <= 9; ++i) {
		check_item (m, string_compose ("%1/4", i), on && beats == i, set (true, bars, i));
	}
}

void
Menus::record (Gtk::Menu& m)
{
	Session* s = ed ().session ();
	action_item (m, "Transport", "record-roll", _("Record"));
	action_item (m, "Editor", "logic-capture", _("Flashback Capture"));
	separator (m);
	count_in_items (part (m, _("Count-in"), s != 0));
	check_item (m, _("Metronome Click"), Config->get_clicking (), [] () { activate ("Transport", "ToggleClick"); });
	item (m, _("Metronome Settings…"), [] () { ed ().logic_metronome_settings (); });
	separator (m);
	check_item (m, _("Auto Input Monitoring"), s && s->config.get_auto_input (), [] () {
		if (Session* s = ed ().session ()) {
			s->config.set_auto_input (!s->config.get_auto_input ());
		}
	});
	Glib::RefPtr<Gtk::ToggleAction> low = ActionManager::get_toggle_action ("Main", "ToggleLatencyCompensation", false);
	check_item (m, _("Low Latency Monitoring Mode"), low && low->get_active (), [] () { activate ("Main", "ToggleLatencyCompensation"); });
	separator (m);
	check_item (m, _("Replace"), s && s->config.get_record_mode () == RecNonLayered, [] () {
		if (Session* s = ed ().session ()) {
			s->config.set_record_mode (s->config.get_record_mode () == RecNonLayered ? RecLayered : RecNonLayered);
		}
	});
	separator (m);
	item (m, _("Recording Settings…"), [] () { project_settings (ed (), RecordingPage); }, s != 0);
}

/* ---- automation ---- */

static std::vector<std::shared_ptr<AutomationControl>>
automated (RouteP const& r)
{
	std::vector<std::shared_ptr<AutomationControl>> v;
	std::set<std::shared_ptr<AutomationControl>>    seen;
	auto add = [&] (std::shared_ptr<AutomationControl> c) {
		if (c && c->alist () && !c->alist ()->empty () && seen.insert (c).second) {
			v.push_back (c);
		}
	};
	auto all = [&] (Automatable& a) {
		for (auto const& p : a.what_can_be_automated ()) {
			add (a.automation_control (p));
		}
	};
	all (*r);
	add (r->gain_control ());
	add (r->pan_azimuth_control ());
	r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
		if (std::shared_ptr<Processor> p = w.lock ()) {
			all (*p);
		}
	});
	return v;
}

/** one step of Undo for some lists of points */
static void
change_lists (std::string const& name, std::vector<std::shared_ptr<AutomationControl>> const& l, std::function<void (AutomationControl&)> f)
{
	Editor& e = ed ();
	e.begin_reversible_command (name);
	for (auto const& c : l) {
		XMLNode& before = c->alist ()->get_state ();
		f (*c);
		e.add_command (new MementoCommand<AutomationList> (*c->alist (), &before, &c->alist ()->get_state ()));
	}
	e.commit_reversible_command ();
}

/** @p points 1 or 2 at every border of the selected regions */
static void
points_at_borders (int points, std::function<std::shared_ptr<AutomationControl> (RouteP const&)> which)
{
	std::map<std::shared_ptr<AutomationControl>, std::set<timepos_t>> at;
	for (auto const& v : ed ().get_selection ().regions) {
		RouteTimeAxisView*                 t = dynamic_cast<RouteTimeAxisView*> (&v->get_time_axis_view ());
		std::shared_ptr<AutomationControl> c = t ? which (t->route ()) : std::shared_ptr<AutomationControl> ();
		if (!c || !c->alist ()) {
			continue;
		}
		/* two of them, so that what is inside can go up without the outside */
		const samplecnt_t aside = v->region ()->session ().sample_rate () / 100;
		for (timepos_t const& p : { v->region ()->position (), v->region ()->end_position () }) {
			at[c].insert (p);
			if (points == 2) {
				const samplepos_t s = p.samples (), o = p == v->region ()->position () ? s - aside : s + aside;
				if (o >= 0) {
					at[c].insert (timepos_t (o));
				}
			}
		}
	}
	std::vector<std::shared_ptr<AutomationControl>> l;
	for (auto const& i : at) {
		l.push_back (i.first);
	}
	change_lists (_("create automation points"), l, [&] (AutomationControl& c) {
		const double                          now = c.get_value ();
		std::vector<std::pair<timepos_t, double>> add;
		for (auto const& i : at) {
			if (i.first.get () == &c) {
				for (auto const& p : i.second) {
					add.push_back ({ p, c.alist ()->empty () ? now : c.alist ()->eval (p) });
				}
			}
		}
		for (auto const& p : add) {
			c.alist ()->editor_add (p.first, p.second, false);
		}
		if (c.alist ()->automation_state () == ARDOUR::Off) {
			c.set_automation_state (Play);
		}
	});
}

void
Menus::automation_items (Gtk::Menu& m)
{
	const bool region = !ed ().get_selection ().regions.empty ();
	Gtk::Menu& c      = part (m, _("Create Track Automation"), region);
	static struct {
		char const* name;
		int         what;
	} const kinds[] = { { N_("Volume"), 0 }, { N_("Pan"), 1 } };
	for (auto const& k : kinds) {
		const int what = k.what;
		for (int n = 1; n <= 2; ++n) {
			item (c, string_compose (n == 1 ? _("Create 1 %1 Point at Region Borders") : _("Create 2 %1 Points at Region Borders"), _(k.name)), [n, what] () {
				points_at_borders (n, [what] (RouteP const& r) { return what ? r->pan_azimuth_control () : std::shared_ptr<AutomationControl> (r->gain_control ()); });
			});
		}
	}
}

void
Menus::remove_redundant_points ()
{
	std::vector<std::shared_ptr<AutomationControl>> l;
	for (auto const& t : ed ().get_selection ().tracks) {
		if (RouteTimeAxisView* v = dynamic_cast<RouteTimeAxisView*> (t)) {
			for (auto const& c : automated (v->route ())) {
				l.push_back (c);
			}
		}
	}
	change_lists (_("delete redundant points"), l, [] (AutomationControl& c) { c.alist ()->thin (20); });
}

} // namespace Logic
