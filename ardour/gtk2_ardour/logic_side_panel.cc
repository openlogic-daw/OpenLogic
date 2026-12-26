/*
 * OpenLogic - the panel at the right
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include "pbd/controllable.h"

#include "ardour/audiofilesource.h"
#include "ardour/audioregion.h"
#include "ardour/audiosource.h"
#include "ardour/file_source.h"
#include "ardour/location.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/playlist.h"
#include "ardour/plugin_insert.h"
#include "ardour/plugin_manager.h"
#include "ardour/region_factory.h"
#include "ardour/session.h"
#include "ardour/smf_source.h"
#include "ardour/source_factory.h"
#include "ardour/srcfilesource.h"

#include "editor.h"
#include "gui_thread.h"
#include "logic_browser.h"
#include "logic_dialogs.h"
#include "logic_editors.h"
#include "logic_menus.h"
#include "region_view.h"
#include "route_time_axis.h"
#include "selection.h"
#include "tempo_map_change.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

SidePanel::SidePanel (Editor& e)
	: _editor (e)
	, _page (Lists)
	, _tab (0)
	, _notes_tab (0)
	, _edge (1, 10, [] (cairo_t* cr, double w, double h) { fill_rect (cr, 0, 0, w, h, 0x0a0a0aff); })
	, _columns (-1, 24, [this] (cairo_t* cr, double w, double h) {
		static char const* const heads[] = { N_("Position"), N_("Name"), N_("Track"), N_("Length") };
		static char const* const notes[] = { N_("Position"), N_("Note"), N_("Vel"), N_("Length") };
		const bool in  = _tab == 0 && _inside.lock ();
		fill_rect (cr, 0, 0, w, h, 0x222222ff);
		fill_rect (cr, 0, h - 1, w, 1, 0x111111ff);
		const double x[] = { 10, 90, w - 120, w - 76 };
		for (int i = 0; i < 4; ++i) {
			char const* n = in ? notes[i] : heads[i];
			if (_tab == 2 && i == 1) {
				n = N_("Tempo");
			} else if (_tab == 3 && i == 1) {
				n = N_("Signature");
			}
			if (_tab != 0 && i > 1 && !(_tab == 1 && i == 3)) {
				continue;
			}
			text (cr, _(n), x[i], 11.5, 12, 0x999999ff);
		}
		icon (cr, "mas", w - 24, 5, 13, 0xbbbbbbff);
	})
	, _list (23)
	, _files (42)
	, _state (0)
	, _filling (false)
{
	set_size_request (px (336), -1);

	_list.set_background (0x222222ff);
	_files.set_background (0x222222ff);
	_list.set_message (_("Nothing here yet"));
	_files.set_message (_("No audio files"));

	_list.paint_row = [this] (cairo_t* cr, int i, double y, double w, bool hover) {
		Event const& v = _events[i];
		fill_rect (cr, 0, y, w, 23, v.selected ? 0x1451bdff : hover ? 0x2e2e2eff : i % 2 ? 0x222222ff : 0x1b1b1bff);
		const double yc = y + 11.5;
		text (cr, position_text (v.at, false), 10, yc, 12, 0xecececff, Left, 300, 74, Tabular);
		text (cr, v.name, 90, yc, 12, 0xecececff, Left, 300, w - 120 - 90 - 6, Tabular);
		text (cr, v.third, w - 120, yc, 12, 0xecececff, Left, 300, 38, Tabular);
		if (v.end > v.at) {
			text (cr, position_text (v.end, true, v.at), w - 76, yc, 12, 0xecececff, Left, 300, 66, Tabular);
		}
	};

	_files.paint_row = [this] (cairo_t* cr, int i, double y, double w, bool hover) {
		Event const& v = _events[i];
		fill_rect (cr, 0, y, w, 42, v.selected ? 0x1451bdff : hover ? 0x2e2e2eff : i % 2 ? 0x222222ff : 0x1b1b1bff);
		fill_rounded (cr, 10, y + 6, 74, 30, 4, 0x0e0e0eff);
		std::vector<float>& p = _peaks[v.source->id ()];
		if (p.empty ()) {
			std::shared_ptr<AudioSource> a = std::dynamic_pointer_cast<AudioSource> (v.source);
			const samplecnt_t            n = v.source->length ().samples ();
			std::vector<PeakData>        d (74);
			p.assign (74, 0);
			if (a && n > 74 && a->read_peaks (&d[0], 74, 0, n, n / 74.) == 0) {
				for (int k = 0; k < 74; ++k) {
					p[k] = std::min (1.f, std::max (d[k].max, -d[k].min));
				}
			}
		}
		set_color (cr, v.color);
		for (int k = 0; k < 74; ++k) {
			const double a = std::max (.5, p[k] * 13.);
			cairo_rectangle (cr, 10 + k, y + 21 - a, 1, 2 * a);
		}
		cairo_fill (cr);
		text (cr, v.name, 94, y + 14, 13, 0xecececff, Left, 300, w - 104);
		text (cr, v.third, 94, y + 30, 11, v.selected ? 0xdce6ffff : 0x888888ff, Left, 300, w - 104);
	};
	for (RowList* l : { &_list, &_files }) {
		l->Clicked.connect (sigc::mem_fun (*this, &SidePanel::clicked));
		l->Activated.connect (sigc::mem_fun (*this, &SidePanel::activated));
		l->Context.connect (sigc::mem_fun (*this, &SidePanel::context));
	}
	_columns.add_events (Gdk::BUTTON_PRESS_MASK);
	_columns.signal_button_press_event ().connect ([this] (GdkEventButton* ev) {
		if (ev->x / scale () > _columns.design_width () - 30) {
			add_event ();
		}
		return true;
	}, false);

	_text.set_wrap_mode (Gtk::WRAP_WORD_CHAR);
	_text.modify_base (Gtk::STATE_NORMAL, Gdk::Color ("#161616"));
	_text.modify_base (Gtk::STATE_SELECTED, Gdk::Color ("#1451bd"));
	_text.modify_base (Gtk::STATE_ACTIVE, Gdk::Color ("#1451bd"));
	_text.modify_text (Gtk::STATE_NORMAL, Gdk::Color ("#ffffff"));
	_text.set_left_margin (px (12));
	_text.set_right_margin (px (12));
	_text.set_pixels_above_lines (px (4));
	_text.get_buffer ()->signal_changed ().connect (sigc::mem_fun (*this, &SidePanel::store_notes));
	_scroll.set_policy (Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
	_scroll.set_shadow_type (Gtk::SHADOW_NONE);
	_scroll.add (_text);
	Gtk::Alignment* a = Gtk::manage (new Gtk::Alignment (0, 0, 1, 1));
	a->set_padding (px (10), px (10), px (10), px (10));
	a->add (_scroll);
	_note_box.modify_bg (Gtk::STATE_NORMAL, Gdk::Color ("#222222"));
	_note_box.add (*a);
	a->show_all ();

	_box.pack_start (_tabs, false, false);
	_box.pack_start (_columns, false, false);
	_box.pack_start (_list, true, true);
	_box.pack_start (_files, true, true);
	_box.pack_start (_note_box, true, true);
	pack_start (_edge, false, false);
	pack_start (_box, true, true);
	_box.show ();
	_edge.show ();
	_tabs.show ();
	_tabs.Chosen.connect (sigc::mem_fun (*this, &SidePanel::tab));

	set_page (Lists);
	_timer = Timers::rapid_connect (sigc::mem_fun (*this, &SidePanel::poll));
}

SidePanel::~SidePanel ()
{
	_timer.disconnect ();
}

void
SidePanel::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
	_events.clear ();
	_peaks.clear ();
	_noted.reset ();
	_inside.reset ();
	_state = 0;
	_list.set_count (0);
	_files.set_count (0);
	show_notes ();
}

void
SidePanel::set_page (Page p)
{
	_page = p;
	p == Lists ? _columns.show () : _columns.hide ();
	p == Lists ? _list.show () : _list.hide ();
	p == Files ? _files.show () : _files.hide ();
	p == Notes ? _note_box.show () : _note_box.hide ();
	tab (p == Lists ? _tab : p == Notes ? _notes_tab : _files_tab);
}

void
SidePanel::set_list (int i)
{
	_tab = i;
	set_page (Lists);
}

void
SidePanel::tab (int i)
{
	switch (_page) {
		case Lists:
			_tab = i;
			_tabs.set_tabs ({ _("Event"), _("Marker"), _("Tempo"), _("Signature") }, i);
			break;
		case Notes:
			_notes_tab = i;
			_tabs.set_tabs ({ _("Project"), _("Track") }, i);
			_noted.reset ();
			show_notes ();
			break;
		case Files:
			_files_tab = i;
			_tabs.set_tabs ({ _("Project"), _("All") }, i);
			break;
	}
	_state = 0;
	_events.clear ();
	_list.set_count (0);
	_files.set_count (0);
	_columns.queue_draw ();
	poll ();
}

void
SidePanel::show_notes ()
{
	std::string s;
	if (_session) {
		if (_notes_tab == 0) {
			s = ARDOUR_UI::instance ()->gui_object_state->get_string (X_("logic project"), X_("notes"));
		} else if (RouteTimeAxisView* t = selected_track (_editor)) {
			_noted = t->route ();
			s      = t->route ()->comment ();
		}
	}
	_filling = true;
	_text.get_buffer ()->set_text (s);
	_text.set_sensitive (_session != 0);
	_filling = false;
}

void
SidePanel::store_notes ()
{
	if (_filling || !_session) {
		return;
	}
	const std::string s = _text.get_buffer ()->get_text ();
	if (_notes_tab == 0) {
		ARDOUR_UI::instance ()->gui_object_state->set_property (X_("logic project"), X_("notes"), s);
		_session->set_dirty ();
	} else if (std::shared_ptr<Route> r = _noted.lock ()) {
		r->set_comment (s, this);
	}
}

static std::string
tempo_text (double bpm)
{
	char b[32];
	snprintf (b, sizeof (b), "%.4f", bpm);
	return b;
}

/** the regions that no other one hides, by position */
static std::vector<std::shared_ptr<Region> >
heard (std::shared_ptr<Playlist> pl)
{
	std::vector<std::shared_ptr<Region> > all, v, over;
	pl->foreach_region ([&all] (std::shared_ptr<Region> r) { all.push_back (r); });
	std::sort (all.begin (), all.end (), [] (std::shared_ptr<Region> const& a, std::shared_ptr<Region> const& b) { return a->position () < b->position (); });
	size_t next = 0;
	for (auto const& r : all) {
		/* the ones that started and have not ended yet */
		for (; next < all.size () && all[next]->position () <= r->position (); ++next) {
			if (all[next]->opaque () && !all[next]->muted ()) {
				over.push_back (all[next]);
			}
		}
		over.erase (std::remove_if (over.begin (), over.end (), [&r] (std::shared_ptr<Region> const& o) { return o->end_position () <= r->position (); }), over.end ());
		if (std::none_of (over.begin (), over.end (), [&r] (std::shared_ptr<Region> const& o) { return o->layer () > r->layer () && o->end_position () >= r->end_position (); })) {
			v.push_back (r);
		}
	}
	return v;
}

static void
ask_meter (Gtk::Widget& w, std::string const& now, std::function<void (Meter const&)> done)
{
	ask (w, _("Signature"), now, [done] (std::string const& s) {
		int n = 0, d = 0;
		if (sscanf (s.c_str (), "%d/%d", &n, &d) == 2 && n > 0 && n < 33 && (d == 1 || d == 2 || d == 4 || d == 8 || d == 16)) {
			done (Meter (n, d));
		}
	});
}

void
SidePanel::collect (std::vector<Event>& v) const
{
	auto row = [&v] (timepos_t const& at, std::string const& name, std::string const& third = "", timepos_t const& end = timepos_t ()) -> Event& {
		v.push_back ({ at, end, name, third, false, std::shared_ptr<Region> (), 0, std::shared_ptr<Source> (), 0, 0x8fb4ffff });
		return v.back ();
	};
	if (_page == Files) {
		/* Project: what the regions of the tracks use, with the colour of the track. All: everything that was recorded or imported */
		std::set<std::string>           seen;
		std::map<std::string, uint32_t> used;
		for (auto const& t : _editor.get_track_views ()) {
			RouteTimeAxisView* r = dynamic_cast<RouteTimeAxisView*> (t);
			if (!r || !r->track () || !r->track ()->playlist ()) {
				continue;
			}
			const uint32_t c = tones ((Color) r->route ()->presentation_info ().color () | 0xff).icon;
			r->track ()->playlist ()->foreach_region ([&] (std::shared_ptr<Region> x) {
				for (auto const& s : x->sources ()) {
					if (std::shared_ptr<FileSource> f = std::dynamic_pointer_cast<FileSource> (s)) {
						used.insert ({ f->path (), c });
					}
				}
			});
		}
		char                  rate[16];
		_session->foreach_source ([&] (std::shared_ptr<Source> s) {
			std::shared_ptr<AudioFileSource> f = std::dynamic_pointer_cast<AudioFileSource> (s);
			if (!f || f->empty () || f->path ().empty () || !seen.insert (f->path ()).second) {
				return;
			}
			auto u = used.find (f->path ());
			if (u == used.end () && _files_tab == 0) {
				return;
			}
			snprintf (rate, sizeof (rate), "%g kHz", rint (f->sample_rate () / 100.) / 10);
			/* this is asked several times a second, the file is read once */
			static std::map<std::string, std::string> bits;
			auto                                      b = bits.find (f->path ());
			if (b == bits.end ()) {
				SoundFileInfo info;
				std::string   err, n;
				if (AudioFileSource::get_soundfile_info (f->path (), info, err)) {
					n = info.format_name.find ("24") != std::string::npos ? " \u00b7 24 bits"
					  : info.format_name.find ("16") != std::string::npos ? " \u00b7 16 bits"
					  : info.format_name.find ("loat") != std::string::npos ? " \u00b7 32 bits float" : "";
				}
				b = bits.insert ({ f->path (), n }).first;
			}
			std::string sub = rate + b->second;
			char bpm[24];
			snprintf (bpm, sizeof (bpm), " \u00b7 %g BPM", rint (TempoMap::use ()->tempo_at (timepos_t ()).note_types_per_minute () * 100) / 100);
			Event& e = row (timepos_t (), Glib::path_get_basename (f->path ()), sub + bpm);
			e.source = s;
			if (u != used.end ()) {
				e.color = u->second;
			}
		});
		std::sort (v.begin (), v.end (), [] (Event const& a, Event const& b) { return a.name < b.name; });
		return;
	}
	if (_tab == 0) {
		if (std::shared_ptr<MidiRegion> m = std::dynamic_pointer_cast<MidiRegion> (_inside.lock ())) {
			static char const* const names[] = { "C", "C\u266f", "D", "D\u266f", "E", "F", "F\u266f", "G", "G\u266f", "A", "A\u266f", "B" };
			MidiModel::ReadLock lock (m->model ()->read_lock ());
			for (auto const& n : m->model ()->notes ()) {
				const Beats at = m->position ().beats () + (n->time () - m->start ().beats ());
				if (n->time () < m->start ().beats () || n->time () >= m->start ().beats () + m->length ().beats ()) {
					continue;
				}
				row (timepos_t (at), names[n->note () % 12] + std::to_string (n->note () / 12 - 2), std::to_string (n->velocity ()), timepos_t (at + n->length ()));
			}
			return;
		}
		std::set<Region const*> selected;
		for (auto const& s : _editor.get_selection ().regions) {
			selected.insert (s->region ().get ());
		}
		int n = 0;
		for (auto const& t : _editor.get_track_views ()) {
			RouteTimeAxisView* r = dynamic_cast<RouteTimeAxisView*> (t);
			if (!r) {
				continue;
			}
			++n;
			if (!r->track () || !r->track ()->playlist ()) {
				continue;
			}
			for (auto const& x : heard (r->track ()->playlist ())) {
				Event& e   = row (x->position (), x->name (), std::to_string (n), x->end_position ());
				e.region   = x;
				e.selected = selected.count (x.get ());
			}
		}
	} else if (_tab == 1) {
		for (auto const& l : _session->locations ()->list ()) {
			if (l->is_hidden () || l->is_session_range () || l->is_auto_loop () || l->is_auto_punch () || l->is_section () || l->is_clock_origin () || l->is_xrun ()) {
				continue;
			}
			if (l->is_mark () || l->is_range_marker ()) {
				row (l->start (), l->name (), "", l->end ()).loc = l;
			}
		}
	} else {
		TempoMap::SharedPtr map (TempoMap::use ());
		TempoMap::Metrics   m;
		map->get_metrics (m);
		for (auto const& p : m) {
			Temporal::TempoPoint const* t = dynamic_cast<Temporal::TempoPoint const*> (p);
			Temporal::MeterPoint const* q = dynamic_cast<Temporal::MeterPoint const*> (p);
			if (_tab == 2 && t) {
				row (timepos_t (t->beats ()), tempo_text (t->note_types_per_minute ())).point = t;
			} else if (_tab == 3 && q) {
				row (timepos_t (q->beats ()), string_compose ("%1/%2", (int) q->divisions_per_bar (), (int) q->note_value ())).point = q;
			}
		}
		if (_tab == 3) {
			row (timepos_t (Beats ()), string_compose (_("Key: %1"), _editor.logic_key ()));
		}
	}
	std::stable_sort (v.begin (), v.end (), [] (Event const& a, Event const& b) { return a.at < b.at; });
}

void
SidePanel::poll ()
{
	if (!_session || _session->deletion_in_progress () || !get_mapped ()) {
		return;
	}
	if (_page == Notes) {
		RouteTimeAxisView* t = selected_track (_editor);
		if (_notes_tab == 1 && t && t->route () != _noted.lock ()) {
			show_notes ();
		}
		return;
	}
	std::vector<Event> v;
	collect (v);
	size_t h = v.size () + 1;
	mix (h, TempoMap::use ().get ()); /* the positions are written with it */
	for (auto const& e : v) {
		mix (h, e.at.samples ());
		mix (h, e.name);
		mix (h, e.third);
		mix (h, e.end.samples ());
		mix (h, e.selected);
	}
	if (h == _state) {
		return;
	}
	if (_page == Files) {
		for (size_t i = 0; i < v.size () && i < _events.size (); ++i) {
			v[i].selected = _events[i].source == v[i].source && _events[i].selected;
		}
	}
	_state = h;
	_events.swap (v);
	(_page == Files ? _files : _list).set_count (_events.size ());
	_columns.queue_draw ();
}

void
SidePanel::clicked (int i)
{
	if (i < 0 || !_session) {
		return;
	}
	Event const e = _events[i];
	if (_page == Files) {
		for (size_t k = 0; k < _events.size (); ++k) {
			_events[k].selected = (int) k == i;
		}
		_files.queue_draw ();
		return;
	}
	if (!_session->actively_recording ()) {
		_session->request_locate (e.at.samples (), false);
	}
	if (e.region) {
		if (RegionView* rv = _editor.regionview_from_region (e.region)) {
			_editor.get_selection ().set (rv);
		}
	}
}

void
SidePanel::activated (int i)
{
	if (!_session) {
		return;
	}
	if (i < 0) {
		_inside.reset ();
		_state = 0;
		poll ();
		return;
	}
	Event const e = _events[i];
	Gtk::Widget& w = _page == Files ? _files : _list;
	if (_page == Files) {
		/* the whole file at the playhead of the selected track */
		RouteTimeAxisView* t = selected_track (_editor);
		if (!t || !t->track () || t->track ()->data_type () != DataType::AUDIO) {
			notice (_("Choose an audio track"));
			return;
		}
		PropertyList p;
		p.add (Properties::start, timepos_t (0));
		p.add (Properties::length, e.source->length ());
		p.add (Properties::name, Glib::path_get_basename (e.name));
		std::shared_ptr<Playlist> pl = t->track ()->playlist ();
		_editor.begin_reversible_command (_("add audio file"));
		pl->clear_changes ();
		pl->add_region (RegionFactory::create (e.source, p, true), timepos_t (_session->transport_sample ()));
		_editor.add_command (new StatefulDiffCommand (pl));
		_editor.commit_reversible_command ();
	} else if (_tab == 0 && _inside.lock ()) {
		_inside.reset ();
		_state = 0;
		poll ();
	} else if (_tab == 0) {
		if (std::dynamic_pointer_cast<MidiRegion> (e.region)) {
			_inside = e.region;
			_state  = 0;
			poll ();
		}
	} else if (_tab == 1) {
		Location* l = e.loc;
		ask (w, _("Marker Name"), l->name (), [this, l] (std::string const& s) {
			Locations::LocationList const& all = _session->locations ()->list ();
			if (std::find (all.begin (), all.end (), l) != all.end ()) {
				l->set_name (s);
			}
		});
	} else if (_tab == 2) {
		const timepos_t at = e.at;
		ask (w, _("Tempo"), e.name, [this, at] (std::string const& s) { _editor.logic_set_tempo_at (at, atof (s.c_str ())); });
	} else if (e.point) {
		const timepos_t at = e.at;
		ask_meter (w, e.name, [this, at] (Meter const& m) {
			TempoMapChange tmc (_editor, _("set time signature"));
			tmc.map ().set_meter (m, at);
		});
	}
}

void
SidePanel::add_event ()
{
	if (!_session) {
		return;
	}
	const timepos_t now (_session->transport_sample ());
	if (_tab == 1) {
		ActionManager::do_action ("Common", "add-location-from-playhead");
	} else if (_tab == 2) {
		ask (_list, _("Tempo"), tempo_text (TempoMap::use ()->tempo_at (now).note_types_per_minute ()), [this, now] (std::string const& s) {
			const double bpm = atof (s.c_str ());
			if (bpm >= 5 && bpm <= 990) {
				TempoMapChange tmc (_editor, _("add tempo"));
				tmc.map ().set_tempo (Tempo (bpm, tmc.map ().tempo_at (now).note_type ()), timepos_t (now.beats ().round_to_beat ()));
			}
		});
	} else if (_tab == 3) {
		ask_meter (_list, "3/4", [this, now] (Meter const& m) {
			TempoMapChange tmc (_editor, _("add time signature"));
			const BBT_Time b = tmc.map ().bbt_at (now).round_down_to_bar ();
			tmc.map ().set_meter (m, timepos_t (tmc.map ().quarters_at (BBT_Argument (b))));
		});
	}
}

void
SidePanel::context (int i, GdkEventButton* ev)
{
	Gtk::Menu* m = fresh (_menu);
	if (i < 0 || !_session) {
		if (_page == Lists && _tab) {
			item (*m, _("Create"), [this] () { add_event (); });
			m->popup (ev->button, ev->time);
		}
		return;
	}
	Event const e = _events[i];
	clicked (i);
	if (_page == Files) {
		item (*m, _("Play"), [this, e] () {
			PropertyList p;
			p.add (Properties::start, timepos_t (0));
			p.add (Properties::length, e.source->length ());
			p.add (Properties::name, e.name);
			_session->audition_region (RegionFactory::create (e.source, p, false));
		});
		item (*m, _("Stop"), [this] () { _session->cancel_audition (); });
		item (*m, _("Add to Tracks at Playhead"), [this, i] () { activated (i); });
		separator (*m);
		action_item (*m, "Main", "CleanupUnusedSources", _("Delete Unused Files\u2026"));
	} else if (_tab == 0) {
		if (e.region) {
			item (*m, _("Open Notes"), [this, i] () { activated (i); }, std::dynamic_pointer_cast<MidiRegion> (e.region) != 0);
			action_item (*m, "Editing", "editor-delete", _("Delete"));
		}
	} else {
		item (*m, _tab == 1 ? _("Rename\u2026") : _("Edit\u2026"), [this, i] () { activated (i); });
		if (_tab == 1) {
			item (*m, _("Delete"), [this, e] () { _session->locations ()->remove (e.loc); });
		} else if (e.point) {
			const int  tab  = _tab;
			const bool keep = i == 0 || e.at.beats () == Beats ();
			item (*m, _("Delete"), [this, tab, e] () {
				TempoMapChange tmc (_editor, tab == 2 ? _("remove tempo") : _("remove time signature"));
				if (tab == 2) {
					tmc.map ().remove_tempo (tmc.map ().tempo_at (e.at));
				} else {
					tmc.map ().remove_meter (tmc.map ().meter_at (e.at));
				}
			}, !keep);
		}
	}
	m->popup (ev->button, ev->time);
}

} // namespace Logic
