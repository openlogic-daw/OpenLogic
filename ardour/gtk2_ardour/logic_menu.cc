/*
 * OpenLogic - menus of the menu bar, of the tracks and of the regions
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <functional>
#include <map>
#include <sstream>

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
#include "ardour/route_group.h"
#include "ardour/session.h"
#include "ardour/track.h"

#include "editor.h"
#include "group_tabs.h"
#include "logic_bar.h"
#include "logic_browser.h"
#include "logic_dialogs.h"
#include "logic_editors.h"
#include "logic_flex.h"
#include "logic_menu.h"
#include "logic_menus.h"
#include "logic_samples.h"
#include "logic_movie.h"
#include "ui_config.h"
#include "logic_strip.h"
#include "logic_tracks.h"
#include "logic_update.h"
#include "midi_time_axis.h"
#include "region_view.h"
#include "route_time_axis.h"
#include "selection.h"
#include "time_axis_view_item.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace Gtk::Menu_Helpers;

namespace Logic {

sigc::signal<void>&
project_closing ()
{
	/* never deleted: menus kept until the very end are still connected */
	static sigc::signal<void>* s = new sigc::signal<void>;
	return *s;
}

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
		{ N_("General…"), GeneralPage }, { N_("Audio…"), AudioPage }, { N_("Recording…"), RecordingPage }, { N_("Smart Tempo…"), SmartTempoPage }, { N_("MIDI…"), MidiPage }, { N_("Score…"), ScorePage },
		{ N_("Movie…"), MoviePage }, { N_("Synchronization…"), SyncPage }, { N_("Metronome…"), MetronomePage }, { N_("Tuning…"), TuningPage }, { N_("Assets…"), AssetsPage },
	};
	for (auto const& i : pages) {
		const ProjectPage page = i.page;
		item (p, _(i.name), [page] () { project_settings (ed (), page); });
	}
	separator (p);
	missing (p, _("Import Project Settings…"));
	separator (m);
	missing (m, _("Page Setup…"));
	missing (m, _("Print…"));
	separator (m);
	Gtk::Menu& f = submenu (m, _("Movie"));
	movie_items (f);
	separator (m);
	Gtk::Menu& i = submenu (m, _("Import"));
	item (i, _("Logic Projects…"), [] () { import_logic_project (ed ()); });
	action_item (i, "Common", "addExistingAudioFiles", _("Audio File…"));
	item (i, _("MIDI File…"), [] () { activate ("Common", "addExistingAudioFiles"); }, s != 0);
	item (i, _("MusicXML…"), [] () { import_musicxml (ed ()); }, s != 0);
	separator (i);
	item (i, _("Final Cut Pro XML…"), [] () { import_final_cut (ed ()); }, s != 0);
	item (i, _("AAF…"), [] () { import_aaf (ed ()); }, s != 0);
	Gtk::Menu& x = submenu (m, _("Export"));
	item (x, _("Logic Project…"), [] () { export_logic_project (ed ()); }, s != 0);
	separator (x);
	const RegionSelection& chosen_regions = ed ().get_selection ().regions;
	bool                   notes = false, sound = false, tracks = false;
	for (auto const& i : chosen_regions) {
		(i->region ()->data_type () == DataType::MIDI ? notes : sound) = true;
	}
	for (auto const& i : chosen (ed ())) {
		tracks = tracks || i->is_track ();
	}
	action_item (x, "Region", "export-region", chosen_regions.size () > 1 ? _("Regions as Audio Files…") : _("Region as Audio File…"));
	x.items ().back ().set_sensitive (sound);
	item (x, _("Selection as MIDI File…"), [] () { export_midi (ed (), true); }, notes);
	separator (x);
	item (x, _("Track as Audio File…"), [] () { export_tracks (ed (), true); }, tracks);
	action_item (x, "Main", "StemExport", _("All Tracks as Audio Files…"));
	item (x, _("All MIDI Tracks as MIDI File…"), [] () { export_midi (ed (), false); }, s != 0);
	Gtk::Menu& b = submenu (m, _("Bounce"));
	action_item (b, "Region", "bounce-regions-processed", _("Regions in Place…"));
	action_item (b, "Main", "ExportAudio", _("Project or Section…"));
	Gtk::Menu& h = submenu (m, _("Share"));
	missing (h, _("Song to Music…"));
	missing (h, _("Mail…"));
}

/** The menu with the name of the program, which macOS puts before File */
void
Menus::application (Gtk::Menu& m)
{
	action_item (m, "Window", "toggle-about", _("About OpenLogic"));
	item (m, _("Check for Updates…"), [] () { check_for_updates (); });
	separator (m);
	Gtk::Menu& o = submenu (m, _("Settings"));
	for (int i = 0; settings_pages[i]; ++i) {
		item (o, _(settings_pages[i]), [i] () { settings_dialog (i); });
	}
	separator (o);
	item (o, _("Plug-in Manager…"), [] () { plugin_manager (); });
	Gtk::Menu& k = submenu (m, _("Key Commands"));
	action_item (k, "Common", "logic-key-commands", _("Edit Assignments…"));
	separator (m);
	item (m, _("Sound Library…"), [] () { sound_library (ed (), [] () {}); }, ed ().session () != 0);
	separator (m);
	action_item (m, "Common", "Quit", _("Quit OpenLogic"));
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
	automation_items (m);
	Gtk::Menu& d = submenu (m, _("Delete Automation"), s != 0);
	item (d, _("Delete Redundant Points"), [] () { remove_redundant_points (); }, !ed ().get_selection ().tracks.empty ());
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
	item (m, _("Automation Settings…"), [] () { settings_dialog (AutomationSettings); });
	separator (m);
	bool any = false, on = false;
	if (s) {
		for (auto const& g : s->route_groups ()) {
			any = true;
			on  = on || g->is_active ();
		}
	}
	check_item (m, _("Groups Active"), on, [on] () {
		if (Session* s = ed ().session ()) {
			for (auto const& g : s->route_groups ()) {
				g->set_active (!on, 0);
			}
		}
	});
	m.items ().back ().set_sensitive (any);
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
	entry (e.logic_library_shown (), _("Library"), "Editor", "logic-library");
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
	item (m, movie_window_shown () ? _("Hide Movie Window") : _("Show Movie Window"), [] () { toggle_movie_window (); }, movie_open ());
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
	item (m, _("Open Smart Controls"), [] () {
		if (!ed ().logic_smart_shown ()) {
			ed ().logic_toggle_smart ();
		}
	});
	action_item (m, "Editor", "logic-piano-roll", _("Open Piano Roll"));
	separator (m);
	action_item (m, "Editor", "logic-lists", _("Open Event List"));
	action_item (m, "Editor", "logic-files", _("Open Project Audio"));
	separator (m);
	action_item (m, "Window", "toggle-virtual-keyboard", _("Musical Typing"));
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
	action_item (m, "Common", "logic-key-commands", _("Keyboard Shortcuts"));
}

/* ---- menu bar ---- */

namespace {

struct Top {
	char const* name;
	void (*fill) (Gtk::Menu&);
};

struct Holder {
	Gtk::Menu* menu;
	void       (*fill) (Gtk::Menu&);

	void show ()
	{
		menu->items ().clear ();
		fill (*menu);
		menu->show_all_children ();
	}
};

static std::vector<std::pair<std::string, Holder*> > holders;

} // namespace

void
Menus::every (std::function<void (std::string const&, Gtk::Menu&)> f)
{
	for (auto const& h : holders) {
		if (!h.second->menu->is_visible ()) { /* it is open: its orders must not go */
			h.second->show ();
		}
		f (h.first, *h.second->menu);
	}
}

Gtk::MenuBar*
Menus::bar ()
{
	static Top const tops[] = {
		{ PROGRAM_NAME, &Menus::application },
		{ N_("File"), &Menus::file },
		{ N_("Edit"), &Menus::edit },
		{ N_("Track"), &Menus::tracks },
		{ N_("Navigate"), &Menus::navigate },
		{ N_("Record"), &Menus::record },
		{ N_("Mix"), &Menus::mix },
		{ N_("View"), &Menus::view },
		{ N_("Window"), &Menus::window },
		{ "1", &Menus::screensets },
		{ N_("Help"), &Menus::help },
	};
	Gtk::MenuBar* b = Gtk::manage (new Gtk::MenuBar);
	b->set_name ("MainMenuBar");
	for (auto const& t : tops) {
		Holder* h = new Holder; /* as long as the program */
		h->fill   = t.fill;
		h->menu   = Gtk::manage (new Gtk::Menu);
		h->menu->set_name ("ArdourContextMenu");
		h->menu->signal_show ().connect (sigc::mem_fun (*h, &Holder::show));
		b->items ().push_back (MenuElem (t.fill == &Menus::screensets ? t.name : _(t.name), *h->menu));
		if (t.fill == &Menus::screensets) {
			_set_item = &b->items ().back ();
		}
		h->menu->items ().push_back (SeparatorElem ());
		holders.push_back (std::make_pair (t.fill == &Menus::screensets ? std::string ("Screensets") : std::string (_(t.name)), h));
	}
	b->show_all ();
	return b;
}

/* ---- context menus ---- */

static std::unique_ptr<Gtk::Menu> _context;

static void
show (Gtk::Menu& m)
{
	m.popup (3, gtk_get_current_event_time ());
}

static void
header_items (Editor& e, Gtk::Menu& m)
{
	HeaderConfig& h    = HeaderConfig::get ();
	Gtk::Menu&    p    = submenu (m, _("Track Header Components"));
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
	part (_("Show Color Bars"), &HeaderConfig::colors);
	part (_("Show Freeze Buttons"), &HeaderConfig::freeze);
	action_item (m, "Editor", "logic-configure-header", _("Configure Track Header…"));
}

void
Menus::track (Editor& e, RouteTimeAxisView& v)
{
	Gtk::Menu*             m = fresh (_context);
	std::shared_ptr<Route> r = v.route ();
	create_items (*m);
	action_item (*m, "Editor", "logic-convert-stack", _("Convert Folder Stack to Summing Stack"));
	separator (*m);
	item (*m, _("Hide Selected Track"), [&e, &v] () { e.hide_track_in_display (&v, true); });
	item (*m, _("Hide Unselected Tracks"), [] () { hide_unselected (); });
	item (*m, _("Unhide All"), [] () { unhide_all (); }, any_hidden ());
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
	header_items (e, *m);
	show (*m);
}

/** where there are no more tracks, below the headers */
void
Menus::below_headers (Editor& e)
{
	Gtk::Menu* m = fresh (_context);
	action_item (*m, "Editor", "logic-new-audio", _("New Audio Track"));
	action_item (*m, "Editor", "logic-new-instrument", _("New Software Instrument Track"));
	action_item (*m, "Editor", "logic-new-midi", _("New External MIDI Track"));
	separator (*m);
	item (*m, _("Delete Unused Tracks"), [&e] () { select_and_remove_unused (e); }, e.session () != 0);
	separator (*m);
	item (*m, _("Unhide All"), [] () { unhide_all (); }, any_hidden ());
	separator (*m);
	header_items (e, *m);
	show (*m);
}

/** move the notes of the selected regions to the grid */
static void
quantize (Editor& e, double quarters)
{
	const Temporal::Beats g = Temporal::Beats::ticks (rint (quarters * Temporal::ticks_per_beat));
	Quantize              q (true, false, g, g, 1, 0, Temporal::Beats ());
	e.apply_midi_note_edit_op (q, e.get_selection ().regions);
}

/** the last five commands of a menu go before the others. @p usual: what is there
 * while nothing has been used. A command is the names of its menus with / between */
static void
recent_commands (Gtk::Menu& m, std::vector<std::string> const& usual)
{
	std::map<std::string, Gtk::MenuItem*>                   all;
	std::function<void (Gtk::Menu&, std::string const&)> walk = [&] (Gtk::Menu& k, std::string const& path) {
		for (auto& i : k.items ()) {
			if (GTK_IS_SEPARATOR_MENU_ITEM (i.gobj ())) {
				continue; /* to ask for its label would give it one */
			}
			const std::string name = i.get_label ();
			if (name.empty ()) {
				continue;
			}
			if (Gtk::Menu* s = i.get_submenu ()) {
				walk (*s, path + name + "/");
				continue;
			}
			const std::string id = path + name;
			all[id]              = &i;
			i.signal_activate ().connect ([id] () {
				std::vector<std::string> l (1, id);
				std::istringstream       old (UIConfiguration::instance ().get_logic_recent_commands ());
				std::string              one;
				while (std::getline (old, one, '|') && l.size () < 5) {
					if (one != id && !one.empty ()) {
						l.push_back (one);
					}
				}
				std::string s;
				for (auto const& i : l) {
					s += i + "|";
				}
				UIConfiguration::instance ().set_logic_recent_commands (s);
			});
		}
	};
	walk (m, "");

	std::vector<std::string> l;
	std::istringstream       old (UIConfiguration::instance ().get_logic_recent_commands ());
	std::string              one;
	while (std::getline (old, one, '|')) {
		l.push_back (one);
	}
	l.insert (l.end (), usual.begin (), usual.end ());
	size_t n = 0;
	for (size_t i = 0; i < l.size () && n < 5; ++i) {
		auto k = all.find (l[i]);
		if (k == all.end () || std::find (l.begin (), l.begin () + i, l[i]) != l.begin () + i) {
			continue;
		}
		Gtk::MenuItem* to = k->second;
		m.items ().insert (std::next (m.items ().begin (), n), MenuElem (to->get_label (), [to] () { to->activate (); }));
		Gtk::MenuItem& neu = *std::next (m.items ().begin (), n);
		neu.set_sensitive (to->get_sensitive ());
		if (void* keys = g_object_get_data (G_OBJECT (to->gobj ()), "logic-keys")) {
			g_object_set_data_full (G_OBJECT (neu.gobj ()), "logic-keys", g_strdup ((char const*) keys), g_free);
		}
		++n;
	}
	if (n) {
		m.items ().insert (std::next (m.items ().begin (), n), SeparatorElem ());
	}
}

void
Menus::region (Editor& e)
{
	Gtk::Menu*       m  = fresh (_context);
	RegionSelection& rs = e.get_selection ().regions;
	bool             muted = !rs.empty (), midi = false, audio = false;
	for (auto const& v : rs) {
		muted = muted && v->region ()->muted ();
		midi  = midi || v->region ()->data_type () == DataType::MIDI;
		audio = audio || v->region ()->data_type () == DataType::AUDIO;
	}
	flex_region_items (*m, e);
	/* the order of Logic; what was used last goes before all */
	Gtk::Menu& ed = submenu (*m, _("Edit"));
	action_item (ed, "Editing", "undo", _("Undo"));
	action_item (ed, "Editing", "redo", _("Redo"));
	separator (ed);
	action_item (ed, "Editing", "editor-cut", _("Cut"));
	action_item (ed, "Editing", "editor-copy", _("Copy"));
	action_item (ed, "Editing", "editor-paste", _("Paste"));
	action_item (ed, "Editing", "editor-delete", _("Delete"));
	separator (ed);
	action_item (ed, "Editor", "duplicate", _("Repeat Once"));
	action_item (ed, "Editor", "multi-duplicate", _("Repeat Multiple…"));
	Gtk::Menu& sel = submenu (*m, _("Select"));
	action_item (sel, "Editor", "select-all-objects", _("All"));
	action_item (sel, "Editor", "logic-invert", _("Invert Selection"));
	action_item (sel, "Editor", "logic-select-muted", _("Muted Regions"));
	action_item (sel, "Editor", "logic-same-position", _("Equal Subpositions"));
	Gtk::Menu& pb = submenu (*m, _("Playback"));
	check_item (pb, _("Mute On/Off"), muted, [&e] () { e.logic_mute (); });
	action_item (pb, "Region", "loop-region", _("Loop On/Off"));
	action_item (pb, "Region", "play-selected-regions", _("Play from Selection"));
	action_item (pb, "Region", "toggle-region-fades", _("Fades On/Off"));
	Gtk::Menu& fo = submenu (*m, _("Folder"));
	action_item (fo, "Editor", "logic-take-folder", _("Show/Hide Take Folder"));
	action_item (fo, "Region", "combine-regions", _("Pack Folder"));
	action_item (fo, "Region", "uncombine-regions", _("Unpack Folder"));
	Gtk::Menu& n = submenu (*m, _("Name and Color"));
	action_item (n, "Region", "rename-region", _("Rename Regions"));
	action_item (n, "Editor", "logic-name-by-track", _("Name Regions by Track Name"));
	action_item (n, "Editor", "logic-track-color", _("Color of the Track…"));
	separator (*m);
	Gtk::Menu& mv = submenu (*m, _("Move"));
	action_item (mv, "Region", "nudge-backward", _("Nudge Left"));
	action_item (mv, "Region", "nudge-forward", _("Nudge Right"));
	action_item (mv, "Editor", "logic-slip-left", _("Slip Left"));
	action_item (mv, "Editor", "logic-slip-right", _("Slip Right"));
	action_item (mv, "Editor", "logic-rotate-left", _("Rotate Left"));
	action_item (mv, "Editor", "logic-rotate-right", _("Rotate Right"));
	action_item (mv, "Editor", "logic-shuffle-left", _("Shuffle Left"));
	action_item (mv, "Editor", "logic-shuffle-right", _("Shuffle Right"));
	action_item (mv, "Region", "naturalize-region", _("To Recorded Position"));
	action_item (mv, "Region", "snap-regions-to-grid", _("To Nearest Grid Position"));
	Gtk::Menu& tr = submenu (*m, _("Trim"));
	action_item (tr, "Region", "trim-front", _("Region Start to Playhead"));
	action_item (tr, "Region", "trim-back", _("Region End to Playhead"));
	action_item (tr, "Region", "trim-region-to-loop", _("Regions to Locators"));
	action_item (tr, "Region", "trim-to-next-region", _("Region End to Following Region"));
	action_item (tr, "Region", "trim-to-previous-region", _("Region Start to Previous Region"));
	action_item (tr, "Region", "remove-overlap", _("Remove Overlaps"));
	Gtk::Menu& s = submenu (*m, _("Split"));
	action_item (s, "Editor", "split-region", _("Regions at Playhead"));
	action_item (s, "Editor", "separate-from-loop", _("Regions at Locators"));
	if (audio) {
		action_item (s, "Region", "split-region-at-transients", _("At Transients"));
		action_item (s, "Editor", "logic-remove-silence", _("Remove Silence from Audio Region…"));
	}
	Gtk::Menu& bj = submenu (*m, _("Bounce and Join"));
	action_item (bj, "Region", "bounce-regions-processed", _("Bounce in Place…"));
	separator (bj);
	action_item (bj, "Editor", "logic-join", _("Join Regions Per Track"));
	bj.items ().back ().set_sensitive (rs.size () > 1);
	action_item (bj, "Editor", "logic-join-tracks", _("Join Regions Across Tracks"));
	bj.items ().back ().set_sensitive (rs.size () > 1);
	Gtk::Menu& co = submenu (*m, _("Convert"));
	if (audio) {
		action_item (co, "Editor", "logic-audio-to-midi", _("Create MIDI Track from Audio Region"));
		action_item (co, "Editor", "logic-to-sampler", _("To New Sampler Track"));
		action_item (co, "Region", "split-multichannel-region", _("To Mono Regions"));
	}
	action_item (co, "Region", "fork-region", _("Alias to Real Copy"));
	separator (*m);
	Gtk::Menu& pr = submenu (*m, _("Processing"), audio);
	action_item (pr, "Region", "normalize-region", _("Normalize…"));
	action_item (pr, "Region", "reverse-region", _("Reverse"));
	action_item (pr, "Region", "toggle-region-polarity", _("Invert Polarity"));
	action_item (pr, "Region", "pitch-shift-region", _("Pitch Shift…"));
	separator (pr);
	action_item (pr, "Region", "boost-region-gain", _("Gain +"));
	action_item (pr, "Region", "cut-region-gain", _("Gain −"));
	action_item (pr, "Region", "reset-region-gain", _("Reset Gain"));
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
	Gtk::Menu& mt = submenu (*m, _("MIDI Transform"), midi);
	action_item (mt, "Region", "transpose-region", _("Transposition…"));
	action_item (mt, "Region", "legatize-region", _("Force Legato"));
	action_item (mt, "Region", "transform-region", _("MIDI Transform…"));
	Gtk::Menu& te = submenu (*m, _("Tempo"));
	action_item (te, "Region", "set-tempo-from-region", _("Region Length Is One Bar"));
	action_item (te, "Region", "set-loop-from-region", _("Set Locators by Region"));
	Gtk::Menu& ex = submenu (*m, _("Export"));
	action_item (ex, "Region", "export-region", audio ? _("Region as Audio File…") : _("Selection as MIDI File…"));
	action_item (*m, "Common", "logic-toggle-editors", _("Open Editor"));
	recent_commands (*m, { string_compose ("%1/%2", _("Playback"), _("Mute On/Off")), string_compose ("%1/%2", _("Playback"), _("Loop On/Off")), string_compose ("%1/%2", _("Bounce and Join"), _("Bounce in Place…")) });
	show (*m);
}

void
Menus::marquee (Editor& e)
{
	Gtk::Menu* m     = fresh (_context);
	auto       order = [&] (Gtk::Menu& to, char const* name, char const* group, char const* action) {
		item (to, name, [&e, group, action] () {
			if (e.logic_marquee_regions ()) {
				activate (group, action);
			}
		});
	};
	order (*m, _("Mute"), "Editor", "logic-mute-regions");
	Gtk::Menu& s = submenu (*m, _("Select"));
	item (s, _("Set Marquee Start to Previous Transient"), [&e] () { e.logic_marquee_edge (false, false); });
	item (s, _("Set Marquee Start to Next Transient"), [&e] () { e.logic_marquee_edge (false, true); });
	item (s, _("Set Marquee End to Previous Transient"), [&e] () { e.logic_marquee_edge (true, false); });
	item (s, _("Set Marquee End to Next Transient"), [&e] () { e.logic_marquee_edge (true, true); });
	item (*m, _("Crop Regions"), [&e] () { e.crop_region_to_selection (); });
	order (*m, _("Join per Tracks"), "Editor", "logic-join");
	separator (*m);
	order (*m, _("Bounce in Place…"), "Region", "bounce-regions-processed");
	show (*m);
}

void
Menus::empty (Editor& e)
{
	Gtk::Menu*        m = fresh (_context);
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
	show (*m);
}

} // namespace Logic
