/*
 * OpenLogic - menus of the menu bar, of the tracks and of the regions
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <map>

#include <glibmm/miscutils.h>

#include "temporal/tempo.h"

#include "ardour/automation_list.h"
#include "ardour/location.h"
#include "ardour/midi_region.h"
#include "ardour/midi_track.h"
#include "ardour/playlist.h"
#include "ardour/quantize.h"
#include "ardour/rc_configuration.h"
#include "ardour/recent_sessions.h"
#include "ardour/region.h"
#include "ardour/route.h"
#include "ardour/session.h"
#include "ardour/track.h"

#include "editor.h"
#include "group_tabs.h"
#include "logic_bar.h"
#include "logic_browser.h"
#include "logic_dialogs.h"
#include "logic_editors.h"
#include "logic_menu.h"
#include "logic_menus.h"
#include "logic_strip.h"
#include "logic_tracks.h"
#include "logic_transform.h"
#include "midi_time_axis.h"
#include "region_view.h"
#include "route_time_axis.h"
#include "selection.h"
#include "time_axis_view_item.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace Gtk::Menu_Helpers;

namespace Logic {

static Editor&
ed ()
{
	return static_cast<Editor&> (PublicEditor::instance ());
}

static Gtk::Menu&
submenu (Gtk::Menu& m, char const* label, bool sensitive = true)
{
	Gtk::Menu* s = Gtk::manage (new Gtk::Menu);
	s->set_name ("ArdourContextMenu");
	m.items ().push_back (MenuElem (label, *s));
	m.items ().back ().set_sensitive (sensitive);
	return *s;
}

/** something of Logic that this program does not have */
static void
missing (Gtk::Menu& m, char const* label)
{
	item (m, label, [] () {}, false);
}

static std::vector<RouteTimeAxisView*>
chosen (Editor& e)
{
	std::vector<RouteTimeAxisView*> r;
	for (auto const& t : e.get_selection ().tracks) {
		if (RouteTimeAxisView* v = dynamic_cast<RouteTimeAxisView*> (t)) {
			r.push_back (v);
		}
	}
	return r;
}

/** when the menu has gone */
static void
load (std::string const& path, std::string const& name)
{
	Glib::signal_idle ().connect_once ([path, name] () { ARDOUR_UI::instance ()->load_session (path, name); });
}

/* ---- actions ---- */

void
Menus::rename_track (Editor& e)
{
	const auto t = chosen (e);
	if (!t.empty ()) {
		t.front ()->logic_rename ();
	}
}

void
Menus::duplicate_tracks (Editor& e, bool content)
{
	Session* s = e.session ();
	if (!s || s->actively_recording ()) {
		return;
	}
	for (auto const& t : chosen (e)) {
		std::shared_ptr<Route> r = t->route ();
		if (r->is_singleton ()) {
			continue;
		}
		XMLNode& state (r->get_state ());
		s->new_route_from_template (1, r->presentation_info ().order () + 1, state, std::string (), content ? CopyPlaylist : NewPlaylist);
		delete &state;
	}
}

void
Menus::select_and_remove_unused (Editor& e)
{
	TrackViewList l;
	for (auto const& t : e.get_track_views ()) {
		RouteTimeAxisView* v = dynamic_cast<RouteTimeAxisView*> (t);
		if (v && v->track () && v->track ()->playlist () && v->track ()->playlist ()->n_regions () == 0) {
			l.push_back (v);
		}
	}
	if (l.empty ()) {
		notice (_("There are no unused tracks"));
		return;
	}
	e.get_selection ().set (l);
	e.remove_tracks ();
}

/* ---- menus ---- */

void
Menus::file (Gtk::Menu& m)
{
	Session* s = ed ().session ();
	item (m, _("New"), [] () { activate ("Main", "New"); });
	action_item (m, "Main", "New", _("New from Template…"));
	action_item (m, "Main", "Open", _("Open…"));
	Gtk::Menu&     r = submenu (m, _("Open Recent"));
	RecentSessions rs;
	read_recent_sessions (rs);
	size_t n = 0;
	for (auto const& i : rs) {
		if (++n > 12) {
			break;
		}
		const std::string name = i.first, path = i.second;
		item (r, name, [path, name] () { load (path, name); });
	}
	if (n) {
		separator (r);
	}
	item (r, _("Clear Menu"), [] () {
		RecentSessions none;
		write_recent_sessions (none);
	}, n > 0);
	separator (m);
	action_item (m, "Main", "Close", _("Close"));
	action_item (m, "Main", "Close", _("Close Project"));
	action_item (m, "Common", "Save", _("Save"));
	action_item (m, "Main", "SaveAs", _("Save As…"));
	item (m, _("Save A Copy As…"), [] () { activate ("Main", "Archive"); }, s != 0);
	action_item (m, "Main", "SaveTemplate", _("Save as Template…"));
	Gtk::Menu& v = submenu (m, _("Revert to"), s && s->dirty ());
	item (v, _("Last Saved"), [] () {
		if (Session* s = ed ().session ()) {
			load (s->path (), s->snap_name ());
		}
	});
	separator (m);
	Gtk::Menu& a = submenu (m, _("Project Alternatives"));
	action_item (a, "Main", "SnapshotSwitch", _("New Alternative…"));
	action_item (a, "Main", "SnapshotStay", _("Duplicate Current Alternative…"));
	Gtk::Menu& g = submenu (m, _("Project Management"));
	action_item (g, "Main", "CleanupUnusedSources", _("Clean Up…"));
	action_item (g, "Editor", "bring-into-session", _("Consolidate…"));
	action_item (g, "Main", "Rename", _("Rename…"));
	Gtk::Menu& p = submenu (m, _("Project Settings"), s != 0);
	static struct {
		char const* name;
		ProjectPage page;
	} const pages[] = {
		{ N_("General…"), GeneralPage }, { N_("Smart Tempo…"), SmartTempoPage }, { N_("Recording…"), RecordingPage }, { N_("Audio…"), AudioPage }, { N_("MIDI…"), MidiPage },
	};
	for (auto const& i : pages) {
		const ProjectPage page = i.page;
		item (p, _(i.name), [page] () { project_settings (ed (), page); });
	}
	item (p, _("Metronome…"), [] () { ed ().logic_metronome_settings (); });
	for (char const* const& l : { N_("Synchronization…"), N_("Assets…") }) {
		item (p, _(l), [] () { activate ("Window", "toggle-session-options-editor"); });
	}
	Gtk::Menu& o = submenu (m, _("Settings"));
	action_item (o, "Common", "menu-show-preferences", _("Settings…"));
	action_item (o, "Window", "toggle-key-editor", _("Key Commands…"));
	separator (m);
	missing (m, _("Page Setup…"));
	missing (m, _("Print…"));
	separator (m);
	Gtk::Menu& f = submenu (m, _("Movie"));
	action_item (f, "Main", "OpenVideo", _("Open Movie…"));
	action_item (f, "Main", "CloseVideo", _("Remove Movie"));
	separator (m);
	Gtk::Menu& i = submenu (m, _("Import"));
	action_item (i, "Main", "ImportStrips", _("Logic Projects…"));
	action_item (i, "Common", "addExistingAudioFiles", _("Audio File…"));
	item (i, _("MIDI File…"), [] () { activate ("Common", "addExistingAudioFiles"); }, s != 0);
	Gtk::Menu& x = submenu (m, _("Export"));
	action_item (x, "Region", "export-region", _("Region as Audio File…"));
	action_item (x, "Main", "StemExport", _("All Tracks as Audio Files…"));
	Gtk::Menu& b = submenu (m, _("Bounce"));
	action_item (b, "Region", "bounce-regions-processed", _("Regions in Place…"));
	action_item (b, "Main", "ExportAudio", _("Project or Section…"));
}

/** what acts on the notes of the selected regions */
static void
note_items (Gtk::Menu& m, bool midi)
{
	Transform::delete_events (submenu (m, _("Delete MIDI Events"), midi), ed ());
	Gtk::Menu& s = submenu (m, _("Separate MIDI Events"), midi);
	action_item (s, "Editor", "logic-separate-pitch", _("By Note Pitch"));
	action_item (s, "Editor", "logic-separate-channel", _("By MIDI Channel"));
}

static void
join_items (Gtk::Menu& m, bool several)
{
	Gtk::Menu& j = submenu (m, _("Join"), several);
	action_item (j, "Editor", "logic-join", _("Regions Per Track"));
	action_item (j, "Editor", "logic-join-tracks", _("Regions Across Tracks"));
}

void
Menus::edit (Gtk::Menu& m)
{
	Selection& sel    = ed ().get_selection ();
	const bool region = !sel.regions.empty ();
	auto       only   = [&] (bool on) { m.items ().back ().set_sensitive (on); };
	action_item (m, "Editing", "undo", _("Undo"));
	action_item (m, "Editing", "redo", _("Redo"));
	separator (m);
	action_item (m, "Editing", "editor-cut", _("Cut"));
	only (!sel.empty ());
	action_item (m, "Editing", "editor-copy", _("Copy"));
	only (!sel.empty ());
	action_item (m, "Editing", "editor-paste", _("Paste"));
	action_item (m, "Editing", "editor-delete", _("Delete"));
	only (!sel.empty ());
	separator (m);
	action_item (m, "Editor", "select-all-objects", _("Select All"));
	Gtk::Menu& t = submenu (m, _("Select"));
	action_item (t, "Editor", "logic-select-following", _("All Following"));
	t.items ().back ().set_sensitive (region);
	action_item (t, "Editor", "logic-select-following-track", _("All Following of Same Track"));
	t.items ().back ().set_sensitive (region);
	action_item (t, "Editor", "logic-select-inside-locators", _("All Inside Locators"));
	t.items ().back ().set_sensitive (ed ().transport_loop_location () != 0);
	separator (t);
	action_item (t, "Editor", "logic-invert", _("Invert Selection"));
	separator (t);
	action_item (t, "Editor", "logic-select-empty", _("Empty Regions"));
	action_item (t, "Editor", "logic-select-overlapped", _("Overlapped Regions"));
	action_item (t, "Editor", "logic-select-muted", _("Muted Regions"));
	action_item (t, "Editor", "logic-same-position", _("Equal Subpositions"));
	t.items ().back ().set_sensitive (region);
	Commands::select_tracks (submenu (m, _("Select Tracks"), ed ().session () != 0), ed ());
	separator (m);
	action_item (m, "Editor", "duplicate", _("Repeat Once"));
	only (region);
	action_item (m, "Editor", "multi-duplicate", _("Repeat Multiple…"));
	only (region);
	Gtk::Menu& s = submenu (m, _("Split"));
	action_item (s, "Editor", "split-region", _("Regions at Playhead"));
	action_item (s, "Editor", "separate-from-loop", _("Regions at Locators"));
	join_items (m, sel.regions.size () > 1);
	Gtk::Menu& c = submenu (m, _("Cut/Insert Time"), ed ().transport_loop_location () != 0);
	action_item (c, "Editor", "logic-repeat-section", _("Repeat Section Between Locators"));
	action_item (c, "Editor", "logic-cut-section", _("Cut Section Between Locators"));
	action_item (c, "Editor", "logic-insert-silence", _("Insert Silence Between Locators"));
	Gtk::Menu& v = submenu (m, _("Move"));
	action_item (v, "Region", "align-regions-start", _("To Playhead"));
	action_item (v, "Region", "naturalize-region", _("To Recorded Position"));
	separator (v);
	action_item (v, "Region", "nudge-backward", _("Nudge Left"));
	action_item (v, "Region", "nudge-forward", _("Nudge Right"));
	Gtk::Menu& x = submenu (m, _("Trim"), region);
	action_item (x, "Region", "trim-to-previous-region", _("Region Start to Previous Region"));
	action_item (x, "Region", "trim-to-next-region", _("Region End to Next Region"));
	action_item (x, "Region", "trim-region-to-loop", _("Crop Regions Outside Locators"));
	bool midi = false;
	for (auto const& r : sel.regions) {
		midi = midi || r->region ()->data_type () == DataType::MIDI;
	}
	note_items (m, midi);
}

void
Menus::create_items (Gtk::Menu& m)
{
	const bool one = !chosen (ed ()).empty ();
	action_item (m, "Editor", "logic-new-audio", _("New Audio Track"));
	action_item (m, "Editor", "logic-new-instrument", _("New Software Instrument Track"));
	action_item (m, "Editor", "logic-new-midi", _("New External MIDI Track"));
	action_item (m, "Main", "duplicate-routes", _("New Track with Duplicate Settings"));
	m.items ().back ().set_sensitive (one);
	action_item (m, "Editor", "logic-duplicate-content", _("New Track with Duplicate Settings and Content"));
	m.items ().back ().set_sensitive (one);
	separator (m);
	action_item (m, "Editor", "logic-rename-track", _("Rename Track"));
	m.items ().back ().set_sensitive (one);
	action_item (m, "Editor", "remove-track", _("Delete Track"));
	m.items ().back ().set_sensitive (one);
	item (m, _("Delete Unused Tracks"), [] () { select_and_remove_unused (ed ()); }, ed ().session () != 0);
	separator (m);
	action_item (m, "Editor", "logic-create-stack", _("Create Track Stack…"));
	action_item (m, "Editor", "logic-flatten-stack", _("Flatten Stack"));
}

void
Menus::tracks (Gtk::Menu& m)
{
	action_item (m, "Main", "AddTrackBus", _("New Tracks…"));
	create_items (m);
	separator (m);
	action_item (m, "Editor", "logic-global-tracks", ed ().logic_globals_shown () ? _("Hide Global Tracks") : _("Show Global Tracks"));
	action_item (m, "Editor", "logic-configure-header", _("Configure Track Header…"));
}

void
Menus::navigate (Gtk::Menu& m)
{
	Session* s = ed ().session ();
	check_item (m, _("Cycle Mode"), s && s->get_play_loop (), [] () { activate ("Transport", "Loop"); });
	const bool cycle = s && s->locations ()->auto_loop_location (), region = !ed ().get_selection ().regions.empty ();
	action_item (m, "Editor", "logic-cycle-from-selection", _("Set Locators by Selection and Enable Cycle"));
	action_item (m, "Editor", "logic-locators-forward", _("Move Locators Forward by Cycle Length"));
	m.items ().back ().set_sensitive (cycle);
	action_item (m, "Editor", "logic-locators-back", _("Move Locators Backwards by Cycle Length"));
	m.items ().back ().set_sensitive (cycle);
	separator (m);
	Gtk::Menu& g = submenu (m, _("Go To"), s != 0);
	action_item (g, "Transport", "GotoZero", _("Beginning"));
	action_item (g, "Transport", "focus-on-clock", _("Position…"));
	action_item (g, "Common", "jump-to-loop-start", _("Left Locator"));
	g.items ().back ().set_sensitive (cycle);
	action_item (g, "Common", "jump-to-loop-end", _("Right Locator"));
	g.items ().back ().set_sensitive (cycle);
	action_item (g, "Editor", "logic-selection-start", _("Selection Start"));
	g.items ().back ().set_sensitive (region);
	action_item (g, "Editor", "logic-selection-end", _("Selection End"));
	g.items ().back ().set_sensitive (region);
	action_item (g, "Common", "jump-backward-to-location-mark", _("Previous Marker"));
	action_item (g, "Common", "jump-forward-to-location-mark", _("Next Marker"));
	if (s) {
		std::vector<std::pair<timepos_t, std::string>> marks;
		for (auto const& l : s->locations ()->list ()) {
			if (l->is_mark () && !l->is_hidden () && !l->is_session_range ()) {
				marks.push_back ({ l->start (), l->name () });
			}
		}
		std::sort (marks.begin (), marks.end (), [] (auto const& a, auto const& b) { return a.first < b.first; });
		if (!marks.empty ()) {
			separator (g);
		}
		for (auto const& k : marks) {
			const samplepos_t w = k.first.samples ();
			item (g, k.second, [w] () {
				if (Session* s = ed ().session ()) {
					s->request_locate (w);
				}
			});
		}
	}
	separator (m);
	action_item (m, "Common", "add-location-from-playhead", _("Create Marker"));
	action_item (m, "Editor", "logic-markers-from-regions", _("Create Markers for Selected Regions"));
	m.items ().back ().set_sensitive (region);
	action_item (m, "Common", "remove-location-from-playhead", _("Delete Marker at Playhead"));
	action_item (m, "Editor", "logic-marker-list", _("Open Marker List"));
}

void
Menus::record (Gtk::Menu& m)
{
	Session* s = ed ().session ();
	action_item (m, "Transport", "record-roll", _("Record"));
	action_item (m, "Editor", "logic-capture", _("Capture as Recording"));
	separator (m);
	check_item (m, _("Replace"), s && s->config.get_record_mode () == RecNonLayered, [] () {
		if (Session* s = ed ().session ()) {
			s->config.set_record_mode (s->config.get_record_mode () == RecNonLayered ? RecLayered : RecNonLayered);
		}
	});
	Glib::RefPtr<Gtk::ToggleAction> low = ActionManager::get_toggle_action ("Main", "ToggleLatencyCompensation", false);
	check_item (m, _("Low Latency Mode"), low && low->get_active (), [] () { activate ("Main", "ToggleLatencyCompensation"); });
	separator (m);
	check_item (m, _("Count-in"), s && s->config.get_count_in (), [] () {
		if (Session* s = ed ().session ()) {
			s->config.set_count_in (!s->config.get_count_in ());
		}
	});
	check_item (m, _("Metronome Click"), Config->get_clicking (), [] () { activate ("Transport", "ToggleClick"); });
	separator (m);
	item (m, _("Metronome Settings…"), [] () { ed ().logic_metronome_settings (); });
	item (m, _("Recording Settings…"), [] () { project_settings (ed (), RecordingPage); }, s != 0);
}

/** all the automation of these tracks is removed */
static void
clear_automation (std::vector<std::shared_ptr<Route>> const& l)
{
	Editor& e = ed ();
	e.begin_reversible_command (_("delete automation"));
	for (auto const& r : l) {
		auto clear = [&] (std::shared_ptr<AutomationControl> c) {
			if (c && c->alist () && !c->alist ()->empty ()) {
				XMLNode& before = c->alist ()->get_state ();
				c->alist ()->clear ();
				e.add_command (new MementoCommand<AutomationList> (*c->alist (), &before, &c->alist ()->get_state ()));
			}
		};
		auto all = [&] (Automatable& a) {
			for (auto const& p : a.what_can_be_automated ()) {
				clear (a.automation_control (p));
			}
		};
		all (*r);
		clear (r->gain_control ());
		clear (r->pan_azimuth_control ());
		clear (r->pan_width_control ());
		clear (r->mute_control ());
		r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
			if (std::shared_ptr<Processor> p = w.lock ()) {
				all (*p);
			}
		});
	}
	e.commit_reversible_command ();
}

void
Menus::mix (Gtk::Menu& m)
{
	Session* s = ed ().session ();
	action_item (m, "Editor", "toggle-all-existing-automation", _("Show Automation"));
	Gtk::Menu& p = submenu (m, _("Create Track Automation"), !ed ().get_selection ().regions.empty ());
	action_item (p, "Editor", "logic-automation-1-point", _("1 Point at Region Borders"));
	action_item (p, "Editor", "logic-automation-2-points", _("2 Points at Region Borders"));
	Gtk::Menu& d = submenu (m, _("Delete Automation"), s != 0);
	item (d, _("Delete All Automation on Selected Track"), [] () {
		std::vector<std::shared_ptr<Route>> l;
		for (auto const& t : chosen (ed ())) {
			l.push_back (t->route ());
		}
		clear_automation (l);
	});
	item (d, _("Delete All Track Automation"), [] () {
		if (Session* s = ed ().session ()) {
			std::vector<std::shared_ptr<Route>> l;
			for (auto const& r : held (s->get_routes ())) {
				l.push_back (r);
			}
			clear_automation (l);
		}
	});
	separator (m);
	Gtk::Menu& f = submenu (m, _("Move Track Automation with Regions"));
	check_item (f, _("Never"), !Config->get_automation_follows_regions (), [] () { Config->set_automation_follows_regions (false); });
	check_item (f, _("Always"), Config->get_automation_follows_regions (), [] () { Config->set_automation_follows_regions (true); });
	item (m, _("Automation Settings…"), [] () { activate ("Common", "menu-show-preferences"); });
	separator (m);
	action_item (m, "Window", "toggle-bundle-manager", _("I/O Labels…"));
	action_item (m, "Window", "toggle-audio-connection-manager", _("I/O Assignments…"));
	bool pre = s != 0;
	if (s) {
		for (auto const& r : held (s->get_tracks ())) {
			pre = pre && r->meter_point () == MeterPreFader;
		}
	}
	check_item (m, _("Pre-Fader Metering"), pre, [pre] () {
		if (Session* s = ed ().session ()) {
			for (auto const& r : held (s->get_routes ())) {
				if (!r->is_singleton ()) {
					r->set_meter_point (pre ? MeterPostFader : MeterPreFader);
				}
			}
		}
	});
}

void
Menus::view (Gtk::Menu& m)
{
	Editor& e = ed ();
	auto entry = [&] (bool shown, char const* name, char const* g, char const* a) {
		action_item (m, g, a, string_compose (shown ? _("Hide %1") : _("Show %1"), name).c_str ());
	};
	entry (e.logic_browser_shown (), _("Browser"), "Editor", "logic-browser");
	Glib::RefPtr<Gtk::ToggleAction> i = ActionManager::get_toggle_action ("Editor", "show-editor-mixer", false);
	entry (i && i->get_active (), _("Inspector"), "Editor", "show-editor-mixer");
	item (m, e.logic_quick_help_shown () ? _("Hide Quick Help") : _("Show Quick Help"), [] () { ed ().logic_toggle_quick_help (); });
	item (m, ControlBar::toolbar_shown () ? _("Hide Toolbar") : _("Show Toolbar"), [] () { ControlBar::toggle_toolbar (); });
	separator (m);
	entry (e.logic_smart_shown (), _("Smart Controls"), "Common", "logic-toggle-smart");
	entry (e.logic_mixer_shown (), _("Mixer"), "Common", "logic-toggle-mixer");
	entry (e.logic_editors_shown (), _("Editors"), "Common", "logic-toggle-editors");
	separator (m);
	entry (e.logic_side_shown (0), _("List Editors"), "Editor", "logic-lists");
	entry (e.logic_side_shown (1), _("Note Pad"), "Editor", "logic-notes");
	entry (e.logic_side_shown (2), _("Project Files"), "Editor", "logic-files");
	separator (m);
	item (m, _("Enter Full Screen"), [] () {
		Gtk::Window& w = ARDOUR_UI::instance ()->main_window ();
		static bool  full = false;
		full              = !full;
		full ? w.fullscreen () : w.unfullscreen ();
	});
}

void
Menus::window (Gtk::Menu& m)
{
	action_item (m, "Common", "logic-toggle-plugin-windows", _("Show/Hide All Plug-in Windows"));
	item (m, _("Open Mixer"), [] () {
		if (!ed ().logic_mixer_shown ()) {
			ed ().logic_toggle_mixer ();
		}
	});
}

/* ---- screensets ---- */

static int                        _set = 1;
static std::map<int, std::string> _sets { { 1, "" } };
static bool                       _locked = false;
static Gtk::MenuItem*             _set_item = 0;

/** the arrangement of the window is saved in the one that is left */
void
Menus::screenset (int n)
{
	if (n == _set) {
		return;
	}
	if (!_locked) {
		activate ("Editor", string_compose ("save-visual-state-%1", _set).c_str ());
	}
	const bool known = _sets.count (n);
	_set             = n;
	if (known) {
		activate ("Editor", string_compose ("goto-visual-state-%1", n).c_str ());
	} else {
		_sets[n] = "";
		activate ("Editor", string_compose ("save-visual-state-%1", n).c_str ());
	}
	if (_set_item) {
		_set_item->set_label (string_compose ("%1", n));
	}
}

void
Menus::screensets (Gtk::Menu& m)
{
	int next = 1;
	while (_sets.count (next)) {
		++next;
	}
	const bool ok = ed ().session () != 0;
	check_item (m, _("Lock"), _locked, [] () { _locked = !_locked; });
	item (m, _("Duplicate…"), [next] () { screenset (next); }, ok && next <= 9);
	item (m, _("Delete"), [] () {
		const int old = _set;
		screenset (_sets.begin ()->first == old ? std::next (_sets.begin ())->first : _sets.begin ()->first);
		_sets.erase (old);
	}, ok && _sets.size () > 1);
	separator (m);
	for (auto const& i : _sets) {
		const int n = i.first;
		check_item (m, string_compose (_("%1  Screenset"), n), n == _set, [n] () { screenset (n); });
	}
}

void
Menus::help (Gtk::Menu& m)
{
	check_item (m, _("Quick Help"), ed ().logic_quick_help_shown (), [] () { ed ().logic_toggle_quick_help (); });
	action_item (m, "Window", "toggle-key-editor", _("Keyboard Shortcuts"));
}

/* ---- menu bar ---- */

namespace {

struct Top {
	char const* name;
	void (*fill) (Gtk::Menu&);
	char const* ardour[2]; ///< names of the original menus
};

struct Holder {
	Gtk::Menu*              menu;
	void                    (*fill) (Gtk::Menu&);
	std::vector<Gtk::Menu*> more;
	std::vector<std::string> names;

	void show ()
	{
		/* the menus that are not ours must survive */
		for (auto const& i : more) {
			if (i->get_attach_widget ()) {
				i->detach ();
			}
		}
		menu->items ().clear ();
		fill (*menu);
		if (!more.empty ()) {
			separator (*menu);
		}
		for (size_t i = 0; i < more.size (); ++i) {
			menu->items ().push_back (MenuElem (names[i], *more[i]));
		}
		menu->show_all_children ();
	}
};

} // namespace

Gtk::MenuBar*
Menus::bar (Gtk::MenuBar& old)
{
	static Top const tops[] = {
		{ N_("File"), &Menus::file, { "Session", 0 } },
		{ N_("Edit"), &Menus::edit, { "Edit", "RegionMenu" } },
		{ N_("Track"), &Menus::tracks, { "TrackMenu", 0 } },
		{ N_("Navigate"), &Menus::navigate, { "Transport", 0 } },
		{ N_("Record"), &Menus::record, { 0, 0 } },
		{ N_("Mix"), &Menus::mix, { 0, 0 } },
		{ N_("View"), &Menus::view, { "View", 0 } },
		{ N_("Window"), &Menus::window, { "WindowMenu", 0 } },
		{ "1", &Menus::screensets, { 0, 0 } },
		{ N_("Help"), &Menus::help, { "Help", 0 } },
	};
	Gtk::MenuBar* b = Gtk::manage (new Gtk::MenuBar);
	b->set_name ("MainMenuBar");
	for (auto const& t : tops) {
		Holder* h = new Holder; /* as long as the program */
		h->fill   = t.fill;
		h->menu   = Gtk::manage (new Gtk::Menu);
		h->menu->set_name ("ArdourContextMenu");
		for (char const* a : t.ardour) {
			Gtk::MenuItem* i = 0;
			for (auto const& c : old.get_children ()) {
				if (a && (c->get_name () == a)) {
					i = dynamic_cast<Gtk::MenuItem*> (c);
				}
			}
			if (Gtk::Menu* s = i ? i->get_submenu () : 0) {
				s->reference ();
				i->remove_submenu ();
				h->names.push_back (h->more.empty () ? _("More") : _("Region"));
				h->more.push_back (s);
			}
		}
		h->menu->signal_show ().connect (sigc::mem_fun (*h, &Holder::show));
		b->items ().push_back (MenuElem (t.fill == &Menus::screensets ? t.name : _(t.name), *h->menu));
		if (t.fill == &Menus::screensets) {
			_set_item = &b->items ().back ();
		}
		h->menu->items ().push_back (SeparatorElem ());
	}
	b->show_all ();
	return b;
}

/* ---- context menus ---- */

static std::unique_ptr<Gtk::Menu> _context;

static Gtk::Menu*
context (Gtk::Menu* more)
{
	/* the last menu is about to go, but not what it has below "More" */
	if (_context) {
		for (auto& i : _context->items ()) {
			if (g_object_get_data (G_OBJECT (i.gobj ()), "logic-more")) {
				i.remove_submenu ();
			}
		}
	}
	if (more && more->get_attach_widget ()) {
		more->detach ();
	}
	return fresh (_context);
}

/** the original menu goes below "More" */
static void
show (Gtk::Menu& m, Gtk::Menu* more)
{
	if (more) {
		separator (m);
		m.items ().push_back (MenuElem (_("More"), *more));
		g_object_set_data (G_OBJECT (m.items ().back ().gobj ()), "logic-more", more);
	}
	m.popup (3, gtk_get_current_event_time ());
}

void
Menus::track (Editor& e, RouteTimeAxisView& v, Gtk::Menu* more)
{
	Gtk::Menu*             m = context (more);
	std::shared_ptr<Route> r = v.route ();
	create_items (*m);
	action_item (*m, "Editor", "logic-convert-stack", _("Convert Folder Stack to Summing Stack"));
	separator (*m);
	item (*m, _("Hide Selected Track"), [&e, &v] () { e.hide_track_in_display (&v, true); });
	item (*m, _("Hide Unselected Track"), [&e] () {
		const TrackViewList all = e.get_track_views ();
		for (auto const& t : all) {
			if (dynamic_cast<RouteTimeAxisView*> (t) && !e.get_selection ().selected (t)) {
				e.hide_track_in_display (t);
			}
		}
	});
	bool hidden = false;
	for (auto const& t : e.get_track_views ()) {
		RouteTimeAxisView* q = dynamic_cast<RouteTimeAxisView*> (t);
		hidden               = hidden || (q && !q->route ()->is_master () && !q->marked_for_display ());
	}
	item (*m, _("Unhide All Tracks"), [&e] () {
		const TrackViewList all = e.get_track_views ();
		for (auto const& t : all) {
			RouteTimeAxisView* q = dynamic_cast<RouteTimeAxisView*> (t);
			if (q && !q->route ()->is_master () && !q->marked_for_display ()) {
				e.show_track_in_display (t);
			}
		}
	}, hidden);
	separator (*m);

	/* the colours of the mock-up */
	static struct {
		char const* name;
		Color       body, dot;
	} const colors[] = {
		{ N_("Cyan"), 0x167c97ff, 0x2fb5e3ff }, { N_("Amber"), 0xc09a0dff, 0xf2b91dff }, { N_("Purple"), 0x332551ff, 0x6a3bc4ff }, { N_("Blue"), 0x3063a1ff, 0x4c9bffff },
		{ N_("Violet"), 0x6638a7ff, 0x8f5cf0ff }, { N_("Orange"), 0x9d4c18ff, 0xff8a3cff }, { N_("Magenta"), 0xa01aa0ff, 0xea4fe0ff }, { N_("Red"), 0xc43c11ff, 0xff6a3dff }, { N_("Green"), 0x2f8f4aff, 0x46d46bff },
	};
	Gtk::Menu& c = submenu (*m, _("Assign Track Color…"));
	for (auto const& i : colors) {
		const Color k = i.body;
		check_item (c, _(i.name), r->presentation_info ().color () == k, [&e, k] () {
			for (auto const& t : chosen (e)) {
				t->route ()->presentation_info ().set_color (k);
			}
		});
		g_object_set_data (G_OBJECT (c.items ().back ().gobj ()), "logic-dot", GUINT_TO_POINTER (i.dot));
	}
	separator (c);
	action_item (c, "Editor", "logic-track-color", _("Other…"));

	icon_items (submenu (*m, _("Assign Track Icon…")), route_icon (r), [&e] (std::string const& name) {
		for (auto const& t : chosen (e)) {
			ARDOUR_UI::instance ()->gui_object_state->set_property (string_compose ("logic %1", t->route ()->id ()), "icon", name);
		}
		e.session ()->set_dirty ();
		e.queue_draw_logic_headers ();
	});
	separator (*m);
	HeaderConfig& h = HeaderConfig::get ();
	Gtk::Menu&    p = submenu (*m, _("Track Header Components"));
	auto          part = [&] (char const* label, bool HeaderConfig::*f) {
		check_item (p, label, h.*f, [&e, f] () {
			HeaderConfig& k = HeaderConfig::get ();
			k.*f            = !(k.*f);
			k.save ();
			e.queue_draw_logic_headers ();
		});
	};
	part (_("Show Record Enable Buttons"), &HeaderConfig::record);
	part (_("Show Volume Control"), &HeaderConfig::volume);
	part (_("Show Track Icons"), &HeaderConfig::icons);
	part (_("Show Track Numbers"), &HeaderConfig::numbers);
	action_item (*m, "Editor", "logic-configure-header", _("Configure Track Header…"));
	show (*m, more);
}

/** move the notes of the selected regions to the grid */
static void
quantize (Editor& e, double quarters)
{
	const Temporal::Beats g = Temporal::Beats::ticks (rint (quarters * Temporal::ticks_per_beat));
	Quantize              q (true, false, g, g, 1, 0, Temporal::Beats ());
	e.apply_midi_note_edit_op (q, e.get_selection ().regions);
}

void
Menus::region (Editor& e, Gtk::Menu* more)
{
	Gtk::Menu*       m  = context (more);
	RegionSelection& rs = e.get_selection ().regions;
	bool             muted = !rs.empty (), midi = false, audio = false;
	for (auto const& v : rs) {
		muted = muted && v->region ()->muted ();
		midi  = midi || v->region ()->data_type () == DataType::MIDI;
		audio = audio || v->region ()->data_type () == DataType::AUDIO;
	}
	action_item (*m, "Editing", "editor-cut", _("Cut"));
	action_item (*m, "Editing", "editor-copy", _("Copy"));
	action_item (*m, "Editing", "editor-delete", _("Delete"));
	separator (*m);
	check_item (*m, _("Mute On/Off"), muted, [&e] () { e.logic_mute (); });
	action_item (*m, "Region", "loop-region", _("Loop On/Off"));
	action_item (*m, "Editor", "duplicate", _("Repeat Once"));
	separator (*m);
	Gtk::Menu& s = submenu (*m, _("Split"));
	action_item (s, "Editor", "split-region", _("Regions at Playhead"));
	action_item (s, "Editor", "separate-from-loop", _("Regions at Locators"));
	join_items (*m, rs.size () > 1);
	if (audio) {
		action_item (*m, "Editor", "logic-remove-silence", _("Remove Silence from Audio Region…"));
		action_item (*m, "Editor", "logic-audio-to-midi", _("Create MIDI Track from Audio Region"));
		action_item (*m, "Editor", "logic-to-sampler", _("Convert to New Sampler Track"));
	}
	Gtk::Menu& q = submenu (*m, _("Quantize"), midi);
	static struct {
		char const* name;
		double      quarters;
	} const values[] = {
		{ N_("1/4 Note"), 1 }, { N_("1/8 Note"), .5 }, { N_("1/16 Note"), .25 }, { N_("1/32 Note"), .125 }, { N_("1/8 Triplet (1/12)"), 1 / 3. }, { N_("1/16 Triplet (1/24)"), 1 / 6. },
	};
	for (auto const& v : values) {
		const double g = v.quarters;
		item (q, _(v.name), [&e, g] () { quantize (e, g); });
	}
	Transform::presets (submenu (*m, _("MIDI Transform"), midi), e);
	note_items (*m, midi);
	separator (*m);
	Gtk::Menu& n = submenu (*m, _("Name and Color"));
	action_item (n, "Region", "rename-region", _("Rename Regions"));
	action_item (n, "Editor", "logic-name-by-track", _("Name Regions by Track Name"));
	action_item (n, "Editor", "logic-name-track-by-region", _("Name Tracks by Region Name"));
	action_item (*m, "Common", "logic-toggle-editors", _("Open Editor"));
	separator (*m);
	action_item (*m, "Region", "bounce-regions-processed", _("Bounce in Place…"));
	show (*m, more);
}

void
Menus::empty (Editor& e, Gtk::Menu* more)
{
	Gtk::Menu*        m = context (more);
	MidiTimeAxisView* v = dynamic_cast<MidiTimeAxisView*> (e.clicked_routeview);
	samplepos_t       at;
	bool              inside;
	if (v && e.mouse_sample (at, inside)) {
		auto create = [&e, v, at] (bool pattern) {
			/* one bar, the one that was clicked */
			const Temporal::TempoMap::SharedPtr map (Temporal::TempoMap::use ());
			const Temporal::BBT_Time            b = map->bbt_at (Temporal::timepos_t (at)).round_down_to_bar ();
			const Temporal::timepos_t           from (map->quarters_at (Temporal::BBT_Argument (b))), to (map->quarters_at (Temporal::BBT_Argument (b.bars + 1, 1, 0)));
			if (std::shared_ptr<MidiRegion> r = v->add_region (from, from.distance (to), true)) {
				StepGrid::set_pattern (r, pattern);
				std::static_pointer_cast<Region> (r)->set_name (v->route ()->name ());
				e.logic_select ([r] (std::shared_ptr<Region> x) { return x == r; }, _("select region"));
			}
		};
		item (*m, _("Create Empty MIDI Region"), [create] () { create (false); });
		item (*m, _("Create Pattern Region"), [create] () { create (true); });
	} else {
		action_item (*m, "Common", "addExistingAudioFiles", _("Add Audio File…"));
	}
	separator (*m);
	action_item (*m, "Editing", "editor-paste", _("Paste"));
	action_item (*m, "Editor", "select-all-objects", _("Select All"));
	show (*m, more);
}

} // namespace Logic
