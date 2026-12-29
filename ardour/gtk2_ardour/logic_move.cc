/*
 * OpenLogic - Shuffle, Slip and Rotate for regions
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <map>
#include <set>
#include <vector>

#include "pbd/stateful_diff_command.h"

#include "ardour/audioregion.h"
#include "ardour/audiosource.h"
#include "ardour/filter.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/playlist.h"
#include "ardour/session.h"
#include "ardour/track.h"

#include "editor.h"
#include "logic_dialogs.h"
#include "region_view.h"
#include "route_time_axis.h"
#include "selection.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace {

typedef std::shared_ptr<Region> RegionP;

/** The sound of a region, turned: what leaves by one side comes in by the other */
class Turn : public Filter
{
public:
	/** @p by: samples to the right, less than the length */
	Turn (Session& s, samplecnt_t by) : Filter (s), _by (by) {}

	int run (RegionP r, PBD::Progress*)
	{
		std::shared_ptr<AudioRegion> region = std::dynamic_pointer_cast<AudioRegion> (r);
		SourceList                   made;
		if (!region || make_new_sources (region, made, "", false)) {
			return -1;
		}
		const samplecnt_t   all = region->length_samples (), block = 65536;
		const samplepos_t   start = region->start_sample ();
		std::vector<Sample> buf (block);
		bool                good = true;
		for (uint32_t n = 0; good && n < region->n_channels (); ++n) {
			std::shared_ptr<AudioSource> out = std::dynamic_pointer_cast<AudioSource> (made[n]);
			for (samplecnt_t at = 0; good && at < all;) {
				const samplecnt_t from = (at + all - _by) % all;
				const samplecnt_t cnt  = std::min (block, std::min (all - at, all - from));
				good = region->audio_source (n)->read (&buf[0], start + from, cnt) == cnt && out && out->write (&buf[0], cnt) == cnt;
				at += cnt;
			}
		}
		if (good && finish (region, made) == 0) {
			return 0;
		}
		for (auto const& s : made) {
			s->mark_for_remove ();
		}
		return -1;
	}

private:
	const samplecnt_t _by;
};

} // namespace

/** Every region goes next to the one before it, or after it, without the gap */
void
Editor::logic_shuffle (int by)
{
	std::map<std::shared_ptr<Playlist>, std::vector<RegionP>> all;
	for (auto const& v : selection->regions) {
		if (RegionP r = v->region ()) {
			if (r->playlist () && !r->locked () && !r->position_locked ()) {
				all[r->playlist ()].push_back (r);
			}
		}
	}
	if (!_session || all.empty ()) {
		return;
	}
	begin_reversible_command (by < 0 ? _("Shuffle Left") : _("Shuffle Right"));
	for (auto& a : all) {
		std::vector<RegionP>& v = a.second;
		std::sort (v.begin (), v.end (), [by] (RegionP const& x, RegionP const& y) { return by < 0 ? x->position () < y->position () : y->position () < x->position (); });
		for (auto const& r : v) {
			timepos_t to;
			bool      found = false;
			a.first->foreach_region ([&] (RegionP o) {
				if (o == r) {
					return;
				}
				if (by < 0 && o->position () < r->position () && (!found || to < o->end_position ())) {
					to    = o->end_position ();
					found = true;
				} else if (by > 0 && r->position () < o->position () && (!found || o->position () < to)) {
					to    = o->position ();
					found = true;
				}
			});
			if (!found) {
				continue;
			}
			if (by > 0) {
				if (to < timepos_t (r->length ())) {
					continue;
				}
				to = to.earlier (r->length ());
			}
			if (to == r->position ()) {
				continue;
			}
			r->clear_changes ();
			r->set_position (to);
			add_command (new StatefulDiffCommand (r));
		}
	}
	commit_reversible_command ();
}

/** The content moves by the nudge value, the borders do not */
void
Editor::logic_slip (int by)
{
	const RegionSelection rs = selection->regions;
	if (!_session || rs.empty ()) {
		return;
	}
	bool some = false;
	begin_reversible_command (by < 0 ? _("Slip Left") : _("Slip Right"));
	for (auto const& v : rs) {
		RegionP   r = v->region ();
		timecnt_t next;
		timecnt_t d = get_nudge_distance (r->position (), next);
		if (r->data_type () == DataType::AUDIO) {
			/* only as far as there is something in the file */
			const samplecnt_t start = r->start_sample (), more = r->source_length (0).samples () - start - r->length_samples ();
			const samplecnt_t want  = std::min (d.samples (), by < 0 ? more : start);
			if (want <= 0) {
				continue;
			}
			d = timecnt_t (want);
		} else {
			const timepos_t start = r->start (), end = r->source_length (0);
			const Beats     n = d.beats (), left = by < 0 ? end.beats () - start.beats () - r->length ().beats () : start.beats ();
			if (left <= Beats ()) {
				continue;
			}
			d = timecnt_t (std::min (n, left));
		}
		r->clear_changes ();
		r->move_start (by < 0 ? d : -d);
		add_command (new StatefulDiffCommand (r));
		some = true;
	}
	commit_reversible_command ();
	if (!some) {
		Logic::notice (_("There is nothing more to show beyond the borders of the region"));
	}
}

/** The same, but what goes out by one side comes in by the other */
void
Editor::logic_rotate (int by)
{
	const RegionSelection rs = selection->regions;
	if (!_session || rs.empty ()) {
		return;
	}
	std::vector<RegionP> all;
	for (auto const& v : rs) {
		all.push_back (v->region ());
	}
	std::vector<RegionP> made;
	begin_reversible_command (by < 0 ? _("Rotate Left") : _("Rotate Right"));
	for (auto const& r : all) {
		timecnt_t       next;
		const timecnt_t d = get_nudge_distance (r->position (), next);
		if (std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (r)) {
			const samplecnt_t len = a->length_samples (), n = len > 0 ? d.samples () % len : 0;
			if (!n) {
				continue;
			}
			Turn                      turn (*_session, by < 0 ? len - n : n);
			std::shared_ptr<Playlist> pl = r->playlist ();
			if (!pl || r->apply (turn, 0) || turn.results.empty ()) {
				continue;
			}
			pl->clear_changes ();
			pl->clear_owned_changes ();
			std::shared_ptr<Region> n2 = turn.results.front ();
			n2->set_name (r->name ());
			pl->replace_region (r, n2, r->position ());
			pl->rdiff_and_add_command (_session);
			made.push_back (n2);
		} else if (std::shared_ptr<MidiRegion> m = std::dynamic_pointer_cast<MidiRegion> (r)) {
			const int64_t start = m->start ().beats ().to_ticks (), len = m->length ().beats ().to_ticks (), n = len > 0 ? d.beats ().to_ticks () % len : 0;
			if (!n) {
				continue;
			}
			std::shared_ptr<MidiModel>  k   = m->model ();
			MidiModel::NoteDiffCommand* cmd = k->new_note_diff_command (by < 0 ? _("Rotate Left") : _("Rotate Right"));
			bool                        any = false;
			{
				MidiModel::ReadLock lock (k->read_lock ());
				for (auto const& e : k->notes ()) {
					const int64_t t = e->time ().to_ticks () - start;
					if (t >= 0 && t < len) {
						cmd->change (e, MidiModel::NoteDiffCommand::StartTime, Beats::ticks (start + (t + (by < 0 ? len - n : n)) % len));
						any = true;
					}
				}
			}
			if (any) {
				k->apply_diff_command_as_subcommand (*_session, cmd);
			} else {
				delete cmd;
			}
			made.push_back (r);
		}
	}
	commit_reversible_command ();
	if (!made.empty ()) {
		logic_select ([&] (RegionP x) { return std::find (made.begin (), made.end (), x) != made.end (); }, _("select region"));
	}
}

/* ---- Marquee ---- */

/** What is inside of the selection becomes regions, and those are selected */
bool
Editor::logic_marquee_regions ()
{
	if (!_session || selection->time.empty ()) {
		return false;
	}
	const timepos_t                      a = selection->time.start_time (), b = selection->time.end_time ();
	std::set<std::shared_ptr<Playlist> > lists;
	for (auto const& t : selection->tracks) {
		RouteTimeAxisView* v = dynamic_cast<RouteTimeAxisView*> (t);
		if (v && v->track ()) {
			lists.insert (v->track ()->playlist ());
		}
	}
	separate_region_from_selection ();
	bool some = false;
	logic_select ([&] (RegionP r) {
		const bool in = lists.count (r->playlist ()) && r->position () >= a && r->end_position () <= b;
		some          = some || in;
		return in;
	}, _("select region"));
	return some;
}

void
Editor::logic_marquee_edge (bool end, bool forward)
{
	if (!_session || selection->time.empty ()) {
		return;
	}
	timepos_t         a = selection->time.start_time (), b = selection->time.end_time ();
	const timepos_t   from = end ? b : a;
	samplepos_t       best = -1;
	for (auto const& t : selection->tracks) {
		RouteTimeAxisView* v = dynamic_cast<RouteTimeAxisView*> (t);
		if (!v || !v->track () || !v->track ()->playlist ()) {
			continue;
		}
		const samplepos_t p = v->track ()->playlist ()->find_next_transient (from, forward ? 1 : -1);
		if (p >= 0 && (best < 0 || (forward ? p < best : p > best))) {
			best = p;
		}
	}
	if (best < 0) {
		return;
	}
	(end ? b : a) = timepos_t (best);
	if (a < b) {
		selection->set (a, b);
	}
}
