/*
 * OpenLogic - Bounce Regions in Place
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <map>
#include <set>

#include "ardour/amp.h"
#include "ardour/audioregion.h"
#include "ardour/automation_list.h"
#include "ardour/gain_control.h"
#include "ardour/interthread_info.h"
#include "ardour/midi_playlist.h"
#include "ardour/midi_track.h"
#include "ardour/playlist.h"
#include "ardour/plugin_insert.h"
#include "ardour/region.h"
#include "ardour/region_factory.h"
#include "ardour/session.h"
#include "ardour/track.h"

#include "editor.h"
#include "logic_dialogs.h"
#include "logic_menus.h"
#include "region_view.h"
#include "route_time_axis.h"
#include "selection.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

namespace {

enum { NewTrack, SelectedTrack };
enum { OneFile, FilePerRegion };
enum { Leave, Mute, Delete };
enum { NormalizeOff, OverloadOnly, NormalizeOn };

struct Place {
	int  destination    = NewTrack;
	int  files          = OneFile;
	int  source         = Mute;
	bool dry            = false;
	bool second         = false; ///< Bounce Second Loop Pass
	bool tail_in_file   = true;
	bool tail_in_region = false;
	bool automation     = true;
	int  normalize      = OverloadOnly;
} now;

double const wide = 430, label_x = 128, field_x = 138, field_w = 270;

class PlaceSheet : public Sheet
{
public:
	/** @p midi: a track of instruments can not hold the sound. @p looped: there is a second pass */
	PlaceSheet (std::string const& n, bool many, bool midi, bool looped)
		: Sheet (_("Bounce Regions in Place"), wide, title_h + 432, true)
		, name (n)
		, _many (many)
		, _midi (midi)
		, _looped (looped)
	{
		const double y = sheet_height () - 44, ok = text_width (_("OK"), 13) + 40, no = text_width (_("Cancel"), 13) + 34;
		_buttons.push_back ({ _("Restore Defaults"), 22, y, text_width (_("Restore Defaults"), 13) + 28, false, [this] () { now = Place (); redraw (); } });
		_buttons.push_back ({ _("Cancel"), wide - 22 - ok - 9 - no, y, no, false, [this] () { response (Gtk::RESPONSE_CANCEL); } });
		_buttons.push_back ({ _("OK"), wide - 22 - ok, y, ok, true, [this] () { response (Gtk::RESPONSE_OK); } });
		if (_midi) {
			now.destination = NewTrack;
		}
	}

	std::string name;

private:
	/** from the top of the sheet to the middle of the row */
	enum Row { Name, New, Selected, Files, SourceLeave, SourceMute, SourceDelete, Outputs, Dry, Second, TailFile, TailRegion, Automation, Norm, Rows };
	static double middle (int r)
	{
		static double const y[] = { 14, 48, 70, 100, 134, 156, 178, 200, 222, 244, 266, 288, 310, 348 };
		return title_h + 8 + y[r];
	}
	bool same () const { return now.destination == SelectedTrack; }
	bool dead (int r) const
	{
		switch (r) {
			case Selected: return _midi;
			case Files: return !_many;
			case Outputs: return true;
			case Dry: return same (); /* they would sound twice */
			case Second: return !_looped;
			case TailRegion: return !now.tail_in_file;
			default: return false;
		}
	}
	static std::vector<std::string> files () { return { _("One File"), _("One File per Region") }; }
	static std::vector<std::string> levels () { return { _("Off"), _("Overload Protection Only"), _("On") }; }

	void label (cairo_t* cr, int r, char const* s) { text (cr, s, label_x, middle (r), 13, 0xffffffff, Right); }

	void field (cairo_t* cr, int r, std::string const& value)
	{
		const Color a = dead (r) ? 0x66 : 0xff;
		fill_rounded (cr, field_x, middle (r) - 12, field_w, 24, 5, 0x3a3d3f00 | a);
		text (cr, value, field_x + 10, middle (r), 13, 0xffffff00 | a);
		icon (cr, "sube_baja", field_x + field_w - 20, middle (r) - 6, 12, 0xffffff00 | a);
	}

	void radio (cairo_t* cr, int r, char const* s, bool on)
	{
		const double y = middle (r);
		const Color  a = dead (r) ? 0x55 : 0xff;
		fill_rounded (cr, field_x, y - 7.5, 15, 15, 7.5, (on ? 0x0a7affff : 0x4c5052ff) & (0xffffff00 | a));
		if (on) {
			fill_rounded (cr, field_x + 4.5, y - 3, 6, 6, 3, 0xffffffff);
		}
		text (cr, s, field_x + 21, y, 13, 0xffffff00 | a);
	}

	void check (cairo_t* cr, int r, char const* s, bool on, double dx = 0)
	{
		const double y = middle (r);
		cairo_push_group (cr);
		check_box (cr, field_x + dx, y - 8, on);
		text (cr, s, field_x + dx + 23, y, 13, 0xffffffff);
		cairo_pop_group_to_source (cr);
		cairo_paint_with_alpha (cr, dead (r) ? .35 : 1);
	}

	void body (cairo_t* cr, double, double)
	{
		label (cr, Name, _("Name:"));
		fill_rounded (cr, field_x, middle (Name) - 12, field_w, 24, 5, 0x0f1011ff);
		text (cr, name, field_x + 8, middle (Name), 13, 0xffffffff, Left, 300, field_w - 16);

		label (cr, New, _("Destination:"));
		radio (cr, New, _("New Track"), now.destination == NewTrack);
		radio (cr, Selected, _("Selected Track"), now.destination == SelectedTrack);
		field (cr, Files, files ()[_many ? now.files : OneFile]);

		label (cr, SourceLeave, _("Source:"));
		radio (cr, SourceLeave, _("Leave"), now.source == Leave);
		radio (cr, SourceMute, _("Mute"), now.source == Mute);
		radio (cr, SourceDelete, _("Delete"), now.source == Delete);

		check (cr, Outputs, _("Include Instrument Multi-Outputs"), false);
		check (cr, Dry, _("Bypass Effect Plug-ins"), now.dry || same ());
		check (cr, Second, _("Bounce Second Loop Pass"), now.second && _looped);
		check (cr, TailFile, _("Include Audio Tail in File"), now.tail_in_file);
		check (cr, TailRegion, _("Include Audio Tail in Region"), now.tail_in_region && now.tail_in_file, 20);
		check (cr, Automation, _("Include Volume/Pan Automation"), now.automation);

		label (cr, Norm, _("Normalize:"));
		field (cr, Norm, levels ()[now.normalize]);
	}

	void body_press (double x, double y)
	{
		if (x < field_x || x > field_x + field_w) {
			return;
		}
		int r = 0;
		while (r < Rows && fabs (y - middle (r)) > (r == Name || r == Files || r == Norm ? 12 : 10)) {
			++r;
		}
		if (r == Rows || dead (r)) {
			return;
		}
		switch (r) {
			case Name:
				ask (area (), _("Name"), name, [this] (std::string const& s) {
					if (!s.empty ()) {
						name = s;
						redraw ();
					}
				});
				break;
			case New: now.destination = NewTrack; break;
			case Selected: now.destination = SelectedTrack; break;
			case Files: popup_over (files (), now.files, field_x, middle (r), field_w, {}, [this] (int n) { now.files = n; }); break;
			case SourceLeave: now.source = Leave; break;
			case SourceMute: now.source = Mute; break;
			case SourceDelete: now.source = Delete; break;
			case Dry: now.dry = !now.dry; break;
			case Second: now.second = !now.second; break;
			case TailFile: now.tail_in_file = !now.tail_in_file; break;
			case TailRegion: now.tail_in_region = !now.tail_in_region; break;
			case Automation: now.automation = !now.automation; break;
			case Norm: popup_over (levels (), now.normalize, field_x, middle (r), field_w, {}, [this] (int n) { now.normalize = n; }); break;
		}
		redraw ();
	}

	bool _many, _midi, _looped;
};

typedef std::vector<std::shared_ptr<Region>> Regions;

void
render (std::shared_ptr<Playlist> pl)
{
	if (std::shared_ptr<MidiPlaylist> m = std::dynamic_pointer_cast<MidiPlaylist> (pl)) {
		m->render (0);
	}
}

/** Only some regions of a track are heard while this exists */
class Alone
{
public:
	Alone (std::shared_ptr<Playlist> pl, std::set<std::shared_ptr<Region>> const& keep, samplepos_t from, samplepos_t to)
		: _pl (pl)
	{
		std::shared_ptr<RegionList> all = pl->region_list ();
		for (auto const& r : *all) {
			if (!keep.count (r) && !r->muted () && r->position_sample () < to && r->position_sample () + r->length_samples () > from) {
				r->set_muted (true);
				_off.push_back (r);
			}
		}
		if (!_off.empty ()) {
			render (_pl);
		}
	}
	~Alone ()
	{
		for (auto const& r : _off) {
			r->set_muted (false);
			/* it is not a change of the project */
			r->clear_changes ();
		}
		if (!_off.empty ()) {
			render (_pl);
		}
	}

private:
	std::shared_ptr<Playlist> _pl;
	Regions                   _off;
};

/** where the sound ends, from the start of the region */
samplecnt_t
sound_end (std::shared_ptr<AudioRegion> a)
{
	const samplecnt_t   all = a->length_samples (), chunk = 8192;
	std::vector<Sample> b (chunk);
	for (samplecnt_t end = all; end > 0; end -= chunk) {
		const samplepos_t from = std::max<samplecnt_t> (0, end - chunk);
		for (uint32_t c = 0; c < a->n_channels (); ++c) {
			const samplecnt_t n = a->read (b.data (), from, end - from, c);
			for (samplecnt_t i = n - 1; i >= 0; --i) {
				if (fabsf (b[i]) > .0001f) { /* -80 dB */
					return end;
				}
			}
		}
	}
	return 0;
}

} // namespace

void
bounce_in_place (Editor& e)
{
	Session*                                  s = e.session ();
	std::map<std::shared_ptr<Track>, Regions> per_track;
	std::vector<std::shared_ptr<Track>>       tracks; /* in the order they are seen */
	bool                                      midi = false, looped = false;
	size_t                                    count = 0;
	std::shared_ptr<Region>                   first;
	for (auto const& v : e.get_selection ().regions) {
		RouteTimeAxisView* rtv = dynamic_cast<RouteTimeAxisView*> (&v->get_time_axis_view ());
		if (!rtv || !rtv->track ()) {
			continue;
		}
		if (!per_track.count (rtv->track ())) {
			tracks.push_back (rtv->track ());
		}
		per_track[rtv->track ()].push_back (v->region ());
		midi |= (bool) std::dynamic_pointer_cast<MidiTrack> (rtv->track ());
		looped |= !copies_after (v->region ()).empty ();
		if (!first || v->region ()->position () < first->position ()) {
			first = v->region ();
		}
		++count;
	}
	if (!s || tracks.empty ()) {
		return;
	}

	PlaceSheet d (first->name () + "_bip", count > tracks.size (), midi, looped);
	if (d.run () != Gtk::RESPONSE_OK) {
		return;
	}
	d.hide ();

	const bool same = now.destination == SelectedTrack;
	const bool dry  = now.dry || same;

	struct Done {
		std::shared_ptr<Track>  track;
		Regions                 from;
		std::shared_ptr<Region> to;
		timepos_t               at;
	};
	std::vector<Done> todo, done;
	for (auto const& t : tracks) {
		Regions& v = per_track[t];
		std::sort (v.begin (), v.end (), [] (auto const& a, auto const& b) { return a->position () < b->position (); });
		if (now.files == OneFile) {
			todo.push_back ({ t, v, std::shared_ptr<Region> (), v.front ()->position () });
		} else {
			for (auto const& r : v) {
				todo.push_back ({ t, { r }, std::shared_ptr<Region> (), r->position () });
			}
		}
	}
	{
		Progress progress (_("Bouncing…"));
		uint32_t n = 0;
		for (auto& t : todo) {
			progress.at (++n, todo.size ());

			/* up to where: the effects may be off, and the fader left out */
			std::shared_ptr<Track>                  tr = t.track;
			std::shared_ptr<Processor>              last;
			bool                                    with = false, sounds = false;
			std::vector<std::shared_ptr<Processor>> off;
			std::shared_ptr<Processor>              instrument = tr->the_instrument ();
			tr->foreach_processor ([&] (std::weak_ptr<Processor> w) {
				std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (w.lock ());
				if (!pi || !pi->enabled ()) {
					return;
				}
				if (pi == instrument) {
					sounds = true;
				} else if (!dry) {
					sounds = true;
				} else if (!pi->input_streams ().n_midi ()) {
					off.push_back (pi);
				}
			});
			for (auto const& p : off) {
				p->enable (false);
			}
			/* on the same track the fader is still there */
			last = now.automation && !same ? std::shared_ptr<Processor> (tr->main_outs ()) : std::shared_ptr<Processor> (tr->amp ());

			samplepos_t from = t.from.front ()->position_sample (), to = from;
			for (auto const& r : t.from) {
				to = std::max (to, r->position_sample () + r->length_samples ());
			}
			std::set<std::shared_ptr<Region>> keep (t.from.begin (), t.from.end ());
			samplecnt_t                       skip = 0;
			if (now.second && t.from.size () == 1) {
				const Regions copies = copies_after (t.from.front ());
				if (!copies.empty ()) {
					/* what is left of the first pass is heard in the second one */
					keep.insert (copies.front ());
					skip = to - from;
					to += skip;
				}
			}
			const samplecnt_t len  = to - from - skip;
			const samplecnt_t tail = now.tail_in_file && sounds ? 8 * s->sample_rate () : 0;

			std::shared_ptr<Region> r;
			{
				Alone           alone (tr->playlist (), keep, from, to + tail);
				InterThreadInfo itt;
				r = tr->bounce_range (from, to + tail, itt, last, with, d.name);
			}
			for (auto const& p : off) {
				p->enable (true);
			}
			if (!r) {
				continue;
			}
			std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (r);
			if (skip || tail) {
				samplecnt_t l = len;
				if (now.tail_in_region && a) {
					l = std::max (len, sound_end (a) - skip);
				}
				PropertyList pl;
				pl.add (Properties::length, timecnt_t (l, timepos_t (Temporal::AudioTime)));
				pl.add (Properties::name, d.name);
				pl.add (Properties::whole_file, false);
				r = RegionFactory::create (r, timecnt_t (skip, timepos_t (Temporal::AudioTime)), pl, true);
				a = std::dynamic_pointer_cast<AudioRegion> (r);
			}
			if (a && now.normalize != NormalizeOff) {
				const double peak = a->maximum_amplitude ();
				if (peak > 1 || (now.normalize == NormalizeOn && peak > 0)) {
					a->set_scale_amplitude (1 / peak);
				}
			}
			t.to = r;
			done.push_back (t);
		}
	}
	if (done.empty ()) {
		ask_buttons (_("The region could not be bounced"), _("Nothing has been changed."), { _("OK") }, 0);
		return;
	}

	/* all the regions of a track go to the same new one */
	std::map<std::shared_ptr<Track>, std::shared_ptr<Track>> where;
	for (auto const& i : done) {
		if (same) {
			where[i.track] = i.track;
		} else if (!where.count (i.track)) {
			std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (i.to);
			for (auto const& r : create_tracks (e, AudioTracks, 1, 0, d.name.c_str (), 0, a ? std::max<int> (1, std::min<int> (2, a->n_channels ())) : 2)) {
				where[i.track] = std::dynamic_pointer_cast<Track> (r);
				/* what is not in the sound goes with the channel strip */
				auto copy = [] (std::shared_ptr<AutomationControl> from, std::shared_ptr<AutomationControl> to) {
					if (!from || !to) {
						return;
					}
					to->set_value (from->get_value (), Controllable::NoGroup);
					if (from->alist () && to->alist () && !from->alist ()->empty ()) {
						*to->alist () = *from->alist ();
						to->set_automation_state (from->automation_state ());
					}
				};
				if (!now.automation) {
					copy (i.track->gain_control (), r->gain_control ());
				}
				copy (i.track->pan_azimuth_control (), r->pan_azimuth_control ());
			}
		}
	}

	e.begin_reversible_command (_("Bounce Regions in Place"));
	for (auto const& i : done) {
		for (auto const& f : i.from) {
			std::shared_ptr<Playlist> from = f->playlist ();
			if (from && (now.source == Delete || same)) {
				from->clear_changes ();
				from->clear_owned_changes ();
				from->remove_region (f);
				if (same && now.source != Delete) {
					/* it can only stay below the new one, in silence */
					f->set_muted (true);
					from->add_region (f, f->position ());
				}
				e.add_command (new StatefulDiffCommand (from));
			} else if (now.source == Mute) {
				f->clear_changes ();
				f->set_muted (true);
				e.add_command (new StatefulDiffCommand (f));
			}
		}
		std::shared_ptr<Track> t = where[i.track];
		if (!t) {
			continue;
		}
		std::shared_ptr<Playlist> pl = t->playlist ();
		pl->clear_changes ();
		pl->clear_owned_changes ();
		pl->add_region (i.to, i.at);
		e.add_command (new StatefulDiffCommand (pl));
	}
	e.commit_reversible_command ();
}

} // namespace Logic
