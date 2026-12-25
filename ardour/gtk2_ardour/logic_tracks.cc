/*
 * OpenLogic - the Tracks area: menu bar, ruler, global tracks and headers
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
#include <cstring>

#include <ytkmm/menu_elems.h>
#include <ytkmm/toggleaction.h>

#include "pbd/convert.h"
#include "pbd/memento_command.h"

#include "gtkmm2ext/actions.h"
#include "gtkmm2ext/keyboard.h"

#include "canvas/canvas.h"

#include "ardour/audio_track.h"
#include "ardour/dB.h"
#include "ardour/gain_control.h"
#include "ardour/location.h"
#include "ardour/meter.h"
#include "ardour/midi_track.h"
#include "ardour/monitor_control.h"
#include "ardour/mute_control.h"
#include "ardour/pannable.h"
#include "ardour/record_enable_control.h"
#include "ardour/route.h"
#include "ardour/session.h"
#include "ardour/solo_control.h"
#include "ardour/tempo.h"

#include "actions.h"
#include "ardour_ui.h"
#include "audio_region_view.h"
#include "automation_time_axis.h"
#include "editor.h"
#include "floating_text_entry.h"
#include "logic_bar.h"
#include "logic_menus.h"
#include "logic_editors.h"
#include "logic_stacks.h"
#include "logic_takes.h"
#include "logic_region.h"
#include "logic_tracks.h"
#include "route_time_axis.h"
#include "selection.h"
#include "tempo_map_change.h"
#include "timers.h"
#include "ui_config.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace Editing;
using namespace PBD;
using namespace Temporal;
using Gtkmm2ext::Keyboard;

namespace Logic {

/* ---- menu bar of the Tracks area ---- */

struct Tool {
	char const* icon;
	char const* label;
	MouseMode   mode;
	bool        smart;
};

/* as in the T menu (editor_openlogic.cc) */
static Tool const tools[] = {
	{ "puntero", N_("Pointer Tool"), MouseObject, true },
	{ "lapiz", N_("Pencil Tool"), MouseDraw, false },
	{ "tijeras", N_("Scissors Tool"), MouseCut, false },
	{ "marquee", N_("Marquee Tool"), MouseRange, false },
	{ "flex", N_("Flex Tool"), MouseTimeFX, false },
	{ "autosel", N_("Automation Select Tool"), MouseContent, false },
};

TracksBar::TracksBar (Editor& e)
	: Bar (40, 12, 12, 9)
	, _editor (e)
	, _smart (true)
	, _tick (0)
{
	set_background (0x222222ff);

	_up = add (new Group (Group::Segments));
	_up->add ("subir", _("Leave Folder"), [this] () { _editor.logic_select_all_none (); });
	_up->set_icon_color (0, 0x666666ff, 0x666666ff);

	_menus = add (new Group (Group::Segments));
	_menus->add_text (_("Edit"), "", sigc::mem_fun (*this, &TracksBar::edit_menu), true);
	_menus->add_text (_("Functions"), "", sigc::mem_fun (*this, &TracksBar::functions_menu), true);
	_menus->add_text (_("View"), "", sigc::mem_fun (*this, &TracksBar::view_menu), true);

	_views = add (new Group (Group::Segments));
	_views->add ("rejilla", _("Live Loops\nShows the grid of cells."), [this] () { _editor.logic_toggle_loops (); });
	_views->add ("pistas", _("Tracks\nShows the Tracks area."), [this] () { _editor.logic_toggle_tracks (); });
	_views->set_active (1, true);

	_auto = add (new Group (Group::Segments));
	_auto->add ("automatizacion", _("Automation\nShows automation curves on the tracks."), [] () { Logic::activate ("Editor", "toggle-all-existing-automation"); });
	_auto->add ("flex", _("Flex\nStretch regions in time by dragging their edges."), [this] () {
		_editor.logic_choose_tool (_editor.current_mouse_mode () == MouseTimeFX ? MouseObject : MouseTimeFX, true);
	});

	_catch = add (new Group (Group::Segments));
	_catch->add ("catch", _("Catch Playhead\nThe view follows the playhead during playback."), [this] () { _editor.toggle_follow_playhead (); });

	add_space ();

	_tools = add (new Group (Group::Segments));
	_tools->add ("puntero", _("Left-click Tool\nPress T to open the Tool menu at the pointer."), sigc::mem_fun (*this, &TracksBar::tool_menu));
	_tools->add ("marquee", _("Ctrl-click Tool\nActive while you hold down Ctrl."), sigc::mem_fun (*this, &TracksBar::second_tool_menu));
	_tools->set_arrow (0, true);
	_tools->set_arrow (1, true);

	add_space ();

	_snap_label = add (new Label (_("Snap:"), 0xa3a3a3ff));
	_snap_label->set_min_bar (960);
	_power = add (new Group (Group::Segments));
	_power->add ("encendido", _("Snap\nItems snap to the grid when they are moved."), [this] () {
		_editor.set_snap_mode (_editor.snap_mode () == SnapOff ? SnapMagnetic : SnapOff);
	});
	_power->set_min_bar (960);
	_snap = add (new Group (Group::Segments));
	_snap->add_text (_("Smart"), _("Snap Mode"), sigc::mem_fun (*this, &TracksBar::snap_menu), true, 150);
	_snap->set_min_bar (960);

	_drag_label = add (new Label (_("Drag:"), 0xa3a3a3ff));
	_drag_label->set_min_bar (1190);
	_drag = add (new Group (Group::Segments));
	_drag->add_text (_("No Overlap"), _("Drag Mode\nWhat happens to a region when another one is dragged over it."), sigc::mem_fun (*this, &TracksBar::drag_menu), true, 158);
	_drag->set_min_bar (1190);

	_wave = add (new Group (Group::Segments));
	_wave->add ("onda", _("Waveform Zoom\nEnlarges waveforms without changing the level."), [this] () {
		AudioRegionView::logic_wave_zoom = AudioRegionView::logic_wave_zoom > 1 ? 1 : 1.9;
		_wave->set_active (0, AudioRegionView::logic_wave_zoom > 1);
		UIConfiguration::instance ().ParameterChanged ("logic-wave-zoom");
	});
	_wave->set_min_bar (1190);

	_fit = add (new Group (Group::Segments));
	_fit->add ("autov", _("Vertical Auto Zoom\nFits all tracks in the height of the window."), [] () { Logic::activate ("Editor", "fit_all_tracks"); });
	_fit->add ("autoh", _("Horizontal Auto Zoom\nFits the selection, or everything, in the width of the window."), [] () { Logic::activate ("Editor", "logic-zoom-toggle"); });
	_fit->set_min_bar (1190);

	_vzoom = add (new Slider (Slider::Zoom, _("Vertical Zoom\nHeight of the tracks."), "flechasv"));
	_vzoom->set_min_bar (760);
	_vzoom->Moved.connect (sigc::mem_fun (*this, &TracksBar::vertical_zoom));
	_hzoom = add (new Slider (Slider::Zoom, _("Horizontal Zoom\nLength of the visible part of the timeline."), "flechash"));
	_hzoom->set_min_bar (760);
	_hzoom->Moved.connect (sigc::mem_fun (*this, &TracksBar::horizontal_zoom));

	_timer = Timers::super_rapid_connect (sigc::mem_fun (*this, &TracksBar::update));
}

TracksBar::~TracksBar ()
{
	_timer.disconnect ();
}

void
TracksBar::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
}

/* tracks are 24 to 220 pixels high, a quarter note 2 to 400 pixels wide */

void
TracksBar::vertical_zoom (double v)
{
	const uint32_t h = px (rint (24 * pow (220. / 24, v)));
	for (auto const& t : _editor.get_track_views ()) {
		t->set_height (h);
	}
}

static double
quarter_samples (Session* s)
{
	const TempoMetric m (TempoMap::use ()->metric_at (timepos_t (s->transport_sample ())));
	return m.tempo ().samples_per_quarter_note (s->nominal_sample_rate ());
}

void
TracksBar::horizontal_zoom (double v)
{
	if (_session) {
		_editor.reset_zoom (std::max<samplecnt_t> (1, llrint (quarter_samples (_session) / (2 * pow (200, v)))));
	}
}

void
TracksBar::smart_grid ()
{
	/* the grid gets finer as one zooms in */
	const double w = quarter_samples (_session) / _editor.get_current_zoom ();
	GridType     g;
	if (w < 7) {
		g = GridTypeBar;
	} else if (w < 48) {
		g = GridTypeBeat;
	} else if (w < 160) {
		g = GridTypeBeatDiv4;
	} else {
		g = GridTypeBeatDiv8;
	}
	if (_editor.grid_type () != g) {
		_editor.set_grid_type (g);
	}
}

void
TracksBar::update ()
{
	if (_views) {
		_views->set_active (0, _editor.logic_loops_shown ());
		_views->set_active (1, _editor.logic_tracks_shown ());
	}
	if (!_session || !get_mapped ()) {
		return;
	}

	if (_editor._logic_ruler) {
		_editor._logic_ruler->poll ();
	}

	if (++_tick % 4) {
		return;
	}

	Color tint = _session->actively_recording () ? 0xff4545ff : _session->soloing () ? 0xe2b322ff : 0xe8e8e8ff;
	_editor.logic_playhead_color (tint);

	if (_smart) {
		smart_grid ();
	}
	std::string snap = _("Smart");
	if (!_smart) {
		switch (_editor.grid_type ()) {
			case GridTypeBar: snap = _("Bar"); break;
			case GridTypeBeat: snap = _("Beat"); break;
			case GridTypeTimecode: snap = _("Frames"); break;
			default: snap = _("Division"); break;
		}
	}
	_snap->set_text (0, snap);
	_power->set_active (0, _editor.snap_mode () != SnapOff);

	static char const* const modes[] = { N_("Overlap"), N_("No Overlap"), N_("X-Fade") };
	_drag->set_text (0, _(modes[_editor.logic_drag_mode ()]));

	_catch->set_active (0, _editor.follow_playhead ());
	const MouseMode mode = _editor.current_mouse_mode ();
	_auto->set_active (1, mode == MouseTimeFX);
	for (auto const& t : tools) {
		if (t.mode == mode) {
			_tools->set_icon (0, t.icon);
		}
	}

	bool   automation = false;
	double height     = 44;
	bool   first      = true;
	for (auto const& t : _editor.get_track_views ()) {
		RouteTimeAxisView* r = dynamic_cast<RouteTimeAxisView*> (t);
		if (!r || r->hidden ()) {
			continue;
		}
		if (first) {
			height = r->current_height () / scale ();
			first  = false;
		}
		for (auto const& c : r->get_child_list ()) {
			/* takes are children too */
			automation = automation || (!c->hidden () && std::dynamic_pointer_cast<AutomationTimeAxisView> (c));
		}
	}
	_auto->set_active (0, automation);

	if (!_vzoom->dragging ()) {
		_vzoom->set_value (std::min (1., std::max (0., log (height / 24) / log (220. / 24))));
	}
	if (!_hzoom->dragging ()) {
		const double w = quarter_samples (_session) / _editor.get_current_zoom ();
		_hzoom->set_value (std::min (1., std::max (0., log (w / 2) / log (200))));
	}
}

void
TracksBar::edit_menu ()
{
	using namespace Gtk::Menu_Helpers;
	Gtk::Menu* m = fresh (_menu);
	action_item (*m, "Editing", "undo", _("Undo"));
	action_item (*m, "Editing", "redo", _("Redo"));
	separator (*m);
	action_item (*m, "Editing", "editor-cut", _("Cut"));
	action_item (*m, "Editing", "editor-copy", _("Copy"));
	action_item (*m, "Editing", "editor-paste", _("Paste"));
	action_item (*m, "Editing", "editor-delete", _("Delete"));
	separator (*m);
	action_item (*m, "Editor", "select-all-objects", _("Select All"));
	separator (*m);
	action_item (*m, "Editor", "duplicate", _("Repeat Once"));
	action_item (*m, "Editor", "multi-duplicate", _("Repeat Multiple…"));
	Gtk::Menu* s = Gtk::manage (new Gtk::Menu);
	s->set_name ("ArdourContextMenu");
	action_item (*s, "Editor", "split-region", _("Regions at Playhead"));
	action_item (*s, "Editor", "separate-from-loop", _("Regions at Locators"));
	m->items ().push_back (MenuElem (_("Split"), *s));
	action_item (*m, "Editor", "editor-consolidate", _("Join Regions"));
	Gtk::Menu* v = Gtk::manage (new Gtk::Menu);
	v->set_name ("ArdourContextMenu");
	action_item (*v, "Region", "align-regions-start", _("To Playhead"));
	action_item (*v, "Region", "naturalize-region", _("To Recorded Position"));
	m->items ().push_back (MenuElem (_("Move"), *v));
	_menus->menu_below (*m, _menus->left_of (0));
}

void
TracksBar::functions_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	action_item (*m, "Editor", "logic-mute", _("Mute On/Off"));
	action_item (*m, "Region", "loop-region", _("Loop On/Off"));
	separator (*m);
	action_item (*m, "Editor", "logic-name-by-track", _("Name Regions by Track Name"));
	action_item (*m, "Editor", "logic-cycle-from-selection", _("Set Locators by Selection and Enable Cycle"));
	separator (*m);
	action_item (*m, "Region", "strip-region-silence", _("Remove Silence from Audio Region…"));
	action_item (*m, "Region", "normalize-region", _("Normalize Region Gain…"));
	action_item (*m, "Region", "quantize-region", _("Quantize…"));
	separator (*m);
	action_item (*m, "Editor", "logic-create-stack", _("Create Track Stack…"));
	action_item (*m, "Editor", "logic-flatten-stack", _("Flatten Stack"));
	separator (*m);
	action_item (*m, "Editor", "logic-take-folder", _("Show/Hide Take Folder"));
	check_item (*m, _("Quick Swipe Comping"), Takes::quick_swipe, [this] () { _editor.logic_quick_swipe (); });
	_menus->menu_below (*m, _menus->left_of (1));
}

void
TracksBar::view_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	action_item (*m, "Editor", "logic-live-loops", _editor.logic_loops_shown () ? _("Hide Live Loops Grid") : _("Show Live Loops Grid"));
	action_item (*m, "Editor", "logic-global-tracks", _editor.logic_globals_shown () ? _("Hide Global Tracks") : _("Show Global Tracks"));
	action_item (*m, "Editor", "toggle-all-existing-automation", _auto->get_active (0) ? _("Hide Automation") : _("Show Automation"));
	separator (*m);
	check_item (*m, _("Catch Playhead"), _editor.follow_playhead (), [this] () { _editor.toggle_follow_playhead (); });
	check_item (*m, _("Scroll in Play"), _editor.stationary_playhead (), [this] () {
		_editor.toggle_stationary_playhead ();
		if (_editor.stationary_playhead () && !_editor.follow_playhead ()) {
			_editor.toggle_follow_playhead ();
		}
	});
	_menus->menu_below (*m, _menus->left_of (2));
}

void
TracksBar::tool_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	for (auto const& t : tools) {
		tool_item (*m, t.icon, _(t.label), _editor.current_mouse_mode () == t.mode, [this, t] () { _editor.logic_choose_tool (t.mode, t.smart); });
	}
	_tools->menu_below (*m);
}

void
TracksBar::second_tool_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	for (size_t i = 0; i < G_N_ELEMENTS (tools); ++i) {
		Tool const& t = tools[i];
		tool_item (*m, t.icon, _(t.label), _editor._logic_second_tool == t.mode, [this, t] () {
			_editor._logic_second_tool = t.mode;
			_tools->set_icon (1, t.icon);
		});
	}
	_tools->menu_below (*m, _tools->left_of (1));
}

void
TracksBar::snap_menu ()
{
	Gtk::Menu*     m = fresh (_menu);
	const GridType g = _editor.grid_type ();
	check_item (*m, _("Smart"), _smart, [this] () { _smart = true; smart_grid (); });
	separator (*m);
	auto entry = [&] (char const* label, GridType t, bool on) {
		check_item (*m, label, !_smart && on, [this, t] () { _smart = false; _editor.set_grid_type (t); });
	};
	entry (_("Bar"), GridTypeBar, g == GridTypeBar);
	entry (_("Beat"), GridTypeBeat, g == GridTypeBeat);
	entry (_("Division"), GridTypeBeatDiv4, g != GridTypeBar && g != GridTypeBeat && g != GridTypeTimecode);
	entry (_("Frames"), GridTypeTimecode, g == GridTypeTimecode);
	_snap->menu_below (*m);
}

void
TracksBar::drag_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	char const* const labels[] = { _("Overlap"), _("No Overlap"), _("X-Fade") };
	for (int i = 0; i < 3; ++i) {
		check_item (*m, labels[i], _editor.logic_drag_mode () == i, [this, i] () { _editor.logic_set_drag_mode (i); });
	}
	_drag->menu_below (*m);
}

/* ---- corner ---- */

HeaderConfig&
HeaderConfig::get ()
{
	static HeaderConfig* c = 0;
	if (!c) {
		const int v = UIConfiguration::instance ().get_logic_track_header ();
		c           = new HeaderConfig { (v & 1) != 0, (v & 2) != 0, (v & 4) != 0, (v & 8) != 0 };
	}
	return *c;
}

void
HeaderConfig::save () const
{
	UIConfiguration::instance ().set_logic_track_header ((volume ? 1 : 0) | (icons ? 2 : 0) | (numbers ? 4 : 0) | (record ? 8 : 0));
}

RulerCorner::RulerCorner (Editor& e)
	: Bar (RulerHeight, 12, 13, 9)
	, _editor (e)
{
	set_background (0x222222ff);
	_left = add (new Group (Group::Tiles));
	_left->add ("mas", _("Create New Track\nChoose the track type and number of tracks."), [] () { Logic::activate ("Main", "AddTrackBus"); });
	_left->add ("duplicar", _("New Track with Duplicate Settings\nCreates a track with the same settings as the selected track."), [] () { Logic::activate ("Main", "duplicate-routes"); });
	_left->add ("pistas", _("Global Tracks\nShows arrangement, markers, tempo, signature, and chords."), [] () { Logic::activate ("Editor", "logic-global-tracks"); });
	add_space ();
	_right = add (new Group (Group::Tiles));
	_right->add ("configurar", _("Configure Track Header"), sigc::mem_fun (*this, &RulerCorner::configure_menu));
}

void
RulerCorner::set_globals (bool yn)
{
	_left->set_active (2, yn);
}

void
RulerCorner::configure_menu ()
{
	Gtk::Menu*    m = fresh (_menu);
	HeaderConfig& c = HeaderConfig::get ();
	auto          entry = [&] (char const* label, bool HeaderConfig::*p) {
		check_item (*m, label, c.*p, [this, p] () {
			HeaderConfig& k = HeaderConfig::get ();
			k.*p            = !(k.*p);
			k.save ();
			_editor.queue_draw_logic_headers ();
		});
	};
	entry (_("Volume"), &HeaderConfig::volume);
	entry (_("Track Icons"), &HeaderConfig::icons);
	entry (_("Track Numbers"), &HeaderConfig::numbers);
	entry (_("Record Enable"), &HeaderConfig::record);
	_right->menu_below (*m);
}

/* ---- heads of the global tracks ---- */

static Ruler::Row const global_rows[] = { Ruler::Arrangement, Ruler::Marker, Ruler::TempoRow, Ruler::Signature, Ruler::Chord };

double
Ruler::row_top (Row r)
{
	switch (r) {
		case Cycle: return 0;
		case Numbers: return 20;
		case Arrangement: return 41;
		case Marker: return 68;
		case TempoRow: return 95;
		case Signature: return 136;
		case Chord: return 163;
	}
	return 0;
}

double
Ruler::row_height (Row r)
{
	return r == Cycle ? 20 : r == Numbers ? 21 : r == TempoRow ? 41 : 27;
}

double
Ruler::globals_height ()
{
	return row_top (Chord) + row_height (Chord) - RulerHeight;
}

GlobalHeads::GlobalHeads (Editor& e)
	: Area (HeaderWidth, Ruler::globals_height ())
	, _editor (e)
	, _hover (-1)
{
	set_background (0x222222ff);
	set_tip (_("Global Tracks\nInformation that applies to the whole project: arrangement, markers, tempo, signature, and chords."));
}

void
GlobalHeads::paint (cairo_t* cr, double w, double)
{
	static char const* const names[] = { N_("Arrangement"), N_("Marker"), N_("Tempo"), N_("Signature"), N_("Chord") };
	for (int i = 0; i < 5; ++i) {
		const double y = Ruler::row_top (global_rows[i]) - RulerHeight;
		const double h = Ruler::row_height (global_rows[i]);
		const double c = y + 1 + (h - 1) * .5;
		fill_rect (cr, 0, y, w - 1, 1, 0x333333ff);
		text (cr, _(names[i]), 18, c, 13, 0xecececff);
		if (global_rows[i] == Ruler::TempoRow) {
			text (cr, "170", w - 8, c - 10.5, 9, 0x999999ff, Right);
			text (cr, "110", w - 8, c, 9, 0x999999ff, Right);
			text (cr, "60", w - 8, c + 10.5, 9, 0x999999ff, Right);
		} else {
			const double r = _hover == i ? 7.8 : 6.5;
			cairo_arc (cr, w - 12.5, c, r, 0, 2 * M_PI);
			set_color (cr, 0xf0f0f0ff);
			cairo_fill (cr);
			fill_rect (cr, w - 12.5 - 3.2, c - .7, 6.4, 1.4, 0x111111ff);
			fill_rect (cr, w - 12.5 - .7, c - 3.2, 1.4, 6.4, 0x111111ff);
		}
	}
	fill_rect (cr, w - 1, 0, 1, Ruler::globals_height (), 0x0c0c0cff);
}

int
GlobalHeads::add_at (double x, double y) const
{
	if (x < design_width () - 22) {
		return -1;
	}
	for (int i = 0; i < 5; ++i) {
		const double t = Ruler::row_top (global_rows[i]) - RulerHeight;
		if (global_rows[i] != Ruler::TempoRow && y >= t && y < t + Ruler::row_height (global_rows[i])) {
			return i;
		}
	}
	return -1;
}

bool
GlobalHeads::on_button_press_event (GdkEventButton* ev)
{
	const int i = add_at (ev->x / scale (), ev->y / scale ());
	if (ev->type == GDK_BUTTON_PRESS && ev->button == 1 && i >= 0) {
		_editor._logic_ruler->add_to (global_rows[i]);
	}
	return true;
}

bool
GlobalHeads::on_motion_notify_event (GdkEventMotion* ev)
{
	const int i = add_at (ev->x / scale (), ev->y / scale ());
	if (i != _hover) {
		_hover = i;
		queue_draw ();
	}
	return true;
}

bool
GlobalHeads::on_leave_notify_event (GdkEventCrossing*)
{
	if (_hover != -1) {
		_hover = -1;
		queue_draw ();
	}
	return false;
}

/* ---- ruler ---- */

Ruler::Ruler (ArdourCanvas::Item* parent, Editor& e)
	: Item (parent)
	, _editor (e)
	, _globals (true)
	, _hash (0)
	, _grab (None)
	, _moved (false)
	, _grab_x (0)
	, _grab_y (0)
	, _hover_x (-1)
	, _hover_y (-1)
	, _grab_loc (0)
	, _grab_tempo (120)
{
	Event.connect (sigc::mem_fun (*this, &Ruler::event));
}

double
Ruler::height () const
{
	return px (RulerHeight + (_globals ? globals_height () : 0));
}

void
Ruler::set_globals (bool yn)
{
	begin_change ();
	_globals = yn;
	set_bbox_dirty ();
	end_change ();
	redraw ();
}

void
Ruler::compute_bounding_box () const
{
	_bounding_box = ArdourCanvas::Rect (0, 0, ArdourCanvas::COORD_MAX, height ());
	set_bbox_clean ();
}

double
Ruler::x_of (timepos_t const& t) const
{
	return _editor.time_to_pixel_unrounded (t);
}

void
Ruler::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
	_grab = None;
	_chords.clear ();
	load_chords ();
	redraw ();
}

void
Ruler::load_chords ()
{
	XMLNode* n = _session ? _session->extra_xml ("LogicChords") : 0;
	if (!n) {
		return;
	}
	for (auto const& c : n->children ()) {
		ChordMark k;
		if (c->get_property ("name", k.name) && c->get_property ("at", k.at)) {
			_chords.push_back (k);
		}
	}
}

void
Ruler::save_chords ()
{
	std::sort (_chords.begin (), _chords.end (), [] (ChordMark const& a, ChordMark const& b) { return a.at < b.at; });
	XMLNode* n = new XMLNode ("LogicChords");
	for (auto const& c : _chords) {
		XMLNode* k = new XMLNode ("Chord");
		k->set_property ("name", c.name);
		k->set_property ("at", c.at);
		n->add_child_nocopy (*k);
	}
	_session->add_extra_xml (*n);
	_session->set_dirty ();
	redraw ();
}

std::vector<Ruler::Block>
Ruler::blocks (Row r) const
{
	std::vector<Block> v;
	if (!_session) {
		return v;
	}
	if (r == Arrangement || r == Marker) {
		static Color const arrangement[] = { 0x4c5f8fff, 0x3b7a5cff, 0x8d4f86ff, 0x8a6a34ff };
		std::vector<Location*> ls;
		for (auto const& l : _session->locations ()->list ()) {
			if (l->is_mark () && !l->is_hidden () && !l->is_xrun () && l->is_section () == (r == Arrangement)) {
				ls.push_back (l);
			}
		}
		std::sort (ls.begin (), ls.end (), [] (Location* a, Location* b) { return a->start () < b->start (); });
		int n = 0;
		for (auto const& l : ls) {
			v.push_back ({ x_of (l->start ()), 0, l->name (), r == Marker ? 0x3a3f46ff : arrangement[n % 4], l, n });
			++n;
		}
	} else if (r == Chord) {
		int n = 0;
		for (auto const& c : _chords) {
			v.push_back ({ x_of (timepos_t (c.at)), 0, c.name, 0x272727ff, 0, n++ });
		}
	}
	const double end = x_of (timepos_t (_session->current_end_sample ()));
	for (size_t i = 0; i < v.size (); ++i) {
		v[i].x1 = i + 1 < v.size () ? v[i + 1].x0 : std::max (end, v[i].x0 + (text_width (v[i].name, 12) + 14) * scale ());
	}
	return v;
}

/** What is painted depends on this, apart from zoom and scroll, which make
 * the canvas redraw anyway. */
void
Ruler::poll ()
{
	if (!_session) {
		return;
	}
	size_t    h = 0;
	Location* l = _editor.transport_loop_location ();
	if (l) {
		mix (h, l->start_sample ());
		mix (h, l->end_sample ());
	}
	mix (h, _session->get_play_loop ());
	mix (h, (void const*) TempoMap::use ().get ());
	for (auto const& i : _session->locations ()->list ()) {
		if (i->is_mark ()) {
			mix (h, i->start_sample ());
			mix (h, i->name ());
			mix (h, i->is_section ());
		}
	}
	if (h != _hash) {
		_hash = h;
		redraw ();
	}
}

void
Ruler::render (ArdourCanvas::Rect const& area, Cairo::RefPtr<Cairo::Context> ctx) const
{
	const ArdourCanvas::Rect self (item_to_window (ArdourCanvas::Rect (0, 0, ArdourCanvas::COORD_MAX, height ())));
	const ArdourCanvas::Rect d = self.intersection (area);
	if (!d) {
		return;
	}

	cairo_t*     cr = ctx->cobj ();
	const double s  = scale ();
	cairo_save (cr);
	cairo_rectangle (cr, d.x0, d.y0, d.width (), d.height ());
	cairo_clip (cr);
	cairo_translate (cr, 0, self.y0);
	cairo_scale (cr, s, s);

	/* design pixels, x relative to the window */
	const double a  = d.x0 / s, b = d.x1 / s, w = b - a;
	const double ox = self.x0 / s;

	fill_rect (cr, a, 0, w, 41, 0x161616ff);
	fill_rect (cr, a, 0, w, 20, 0x1f1f1fff);

	Location*  loop = _session ? _editor.transport_loop_location () : 0;
	const bool on   = _session && _session->get_play_loop ();

	if (on) {
		/* 135 degree stripes of 5 px */
		cairo_save (cr);
		cairo_rectangle (cr, a, 0, w, 19);
		cairo_clip (cr);
		set_color (cr, 0x111111ff);
		cairo_paint (cr);
		set_color (cr, 0x232323ff);
		const double p = 10 * M_SQRT2, hp = 5 * M_SQRT2;
		for (double x = ox + floor ((a - ox) / p) * p - 2 * p; x < b + p; x += p) {
			cairo_move_to (cr, x + hp, 0);
			cairo_line_to (cr, x + p, 0);
			cairo_line_to (cr, x + p - 20, 20);
			cairo_line_to (cr, x + hp - 20, 20);
			cairo_close_path (cr);
		}
		cairo_fill (cr);
		cairo_restore (cr);
	}
	fill_rect (cr, a, 19, w, 1, 0x0c0c0cff);

	if (loop) {
		const double x0 = ox + x_of (loop->start ()) / s, x1 = ox + x_of (loop->end ()) / s;
		const double l = std::max (a - 8, x0), r = std::min (b + 8, x1);
		if (r > l) {
			const bool h = _hover_y >= 0 && _hover_y < 20;
			fill_rounded (cr, l, 0, r - l, 19, 2, on ? (h ? 0xa18301ff : 0x907501ff) : (h ? 0x5353538c : 0x4a4a4a8c));
		}
	}

	if (_session) {
		/* one number per bar, two or eight, as space permits */
		TempoMap::SharedPtr map (TempoMap::use ());
		const samplepos_t   first = _editor.pixel_to_sample (std::max (0., (a - ox) * s - 60));
		BBT_Argument        bbt (map->bbt_at (timepos_t (first)));
		const double        q    = quarter_samples (_session) / _editor.get_current_zoom () / s;
		const TempoMetric   m0   = map->metric_at (timepos_t (first));
		const double        barw = std::max (.01, q * m0.meter ().divisions_per_bar () * 4 / m0.meter ().note_value ());
		int                 step = q < 7 ? 8 : q < 14 ? 2 : 1;
		while (barw * step < 26) {
			step *= 2;
		}
		int bar = std::max (1, bbt.bars);
		if (step > 1) {
			bar = ((bar - 1) / step) * step + 1;
		}
		for (int n = 0; n < 4000; ++n, bar += step) {
			const Beats  at = map->quarters_at (BBT_Argument (bar, 1, 0));
			const double x  = ox + rint (x_of (timepos_t (at))) / s;
			if (x > b) {
				break;
			}
			fill_rect (cr, x, 0, 1, 40, 0xffffff55);
			char buf[16];
			snprintf (buf, sizeof (buf), "%d", bar);
			text (cr, buf, x + 6, 11, 13, 0xecececff);
			if (q >= 14) {
				const Meter& me    = map->metric_at (timepos_t (at)).meter ();
				const double beat  = q * 4 / me.note_value ();
				for (int k = 0; k < me.divisions_per_bar () * step; ++k) {
					fill_rect (cr, x + k * beat, 34, 1, 6, 0xffffff48);
				}
			}
		}
	}
	fill_rect (cr, a, 40, w, 1, 0x0a0a0aff);

	/* playhead handle */
	if (_session) {
		const double x = ox + _editor.sample_to_pixel (_editor.playhead_cursor_sample ()) / s;
		if (x > a - 10 && x < b + 10) {
			const Color c = _session->actively_recording () ? 0xff4545ff : _session->soloing () ? 0xe2b322ff : 0xa9a9a9ff;
			cairo_save (cr);
			cairo_translate (cr, x - 7, 21);
			cairo_move_to (cr, 2, 0);
			cairo_line_to (cr, 12, 0);
			cairo_curve_to (cr, 13.33, 0, 14, .67, 14, 2);
			cairo_line_to (cr, 14, 9);
			cairo_line_to (cr, 7, 15);
			cairo_line_to (cr, 0, 9);
			cairo_line_to (cr, 0, 2);
			cairo_curve_to (cr, 0, .67, .67, 0, 2, 0);
			cairo_close_path (cr);
			set_color (cr, c);
			cairo_fill (cr);
			cairo_restore (cr);
		}
	}

	if (_globals) {
		for (auto const& r : global_rows) {
			const double y = row_top (r), h = row_height (r);
			fill_rect (cr, a, y, w, h, r == Signature ? 0x242424ff : 0x0d0d0dff);
			fill_rect (cr, a, y, w, 1, 0x242424ff);

			if (!_session) {
				continue;
			}
			if (r == TempoRow) {
				TempoMap::SharedPtr map (TempoMap::use ());
				auto level = [&] (double bpm) { return y + 1 + (1 - std::min (1., std::max (0., (bpm - 50) / 130))) * (h - 1); };
				auto const& ts = map->tempos ();
				for (auto i = ts.begin (); i != ts.end (); ++i) {
					auto         nx = std::next (i);
					const double x0 = std::max (a - 2, ox + x_of (timepos_t (i->beats ())) / s);
					const double x1 = nx == ts.end () ? b + 2 : std::min (b + 2, ox + x_of (timepos_t (nx->beats ())) / s);
					if (x1 <= x0) {
						continue;
					}
					const double y0 = level (i->note_types_per_minute ()), y1 = level (i->end_note_types_per_minute ());
					cairo_move_to (cr, x0, y + h);
					cairo_line_to (cr, x0, y0);
					cairo_line_to (cr, x1, y1);
					cairo_line_to (cr, x1, y + h);
					cairo_close_path (cr);
					set_color (cr, 0x10233dff);
					cairo_fill (cr);
					cairo_move_to (cr, x0, y0 + .75);
					cairo_line_to (cr, x1, y1 + .75);
					if (nx != ts.end ()) {
						cairo_line_to (cr, x1, level (nx->note_types_per_minute ()) + .75);
					}
					set_color (cr, 0x3b7cf5ff);
					cairo_set_line_width (cr, 1.5);
					cairo_stroke (cr);
				}
			} else if (r == Signature) {
				TempoMap::SharedPtr map (TempoMap::use ());
				bool                f = true;
				for (auto const& m : map->meters ()) {
					char         buf[32];
					const double x = ox + x_of (timepos_t (m.beats ())) / s;
					snprintf (buf, sizeof (buf), "%d/%d", (int) m.divisions_per_bar (), (int) m.note_value ());
					text (cr, std::string (buf) + (f ? " " + _editor.logic_key () : ""), x + 6, y + 13.5, 12, 0xecececff);
					f = false;
				}
			} else {
				for (auto const& k : blocks (r)) {
					const double x0 = ox + k.x0 / s, x1 = ox + k.x1 / s;
					if (x1 < a || x0 > b) {
						continue;
					}
					const bool  over = r == Marker && _hover_y >= y && _hover_y < y + h && _hover_x >= k.x0 && _hover_x < k.x1;
					const double l   = std::max (x0, a - 10);
					fill_rounded (cr, l, y + 2, std::min (x1, b + 10) - 1 - l, h - 3, 3, over ? 0x4a515bff : k.color);
					text (cr, k.name, x0 + 6, y + 13.5, 12, 0xecececff, Left, 300, std::max (1., x1 - x0 - 13));
				}
			}
		}
	}
	cairo_restore (cr);
}

/* ---- pointer in the ruler ---- */

double
Ruler::event_x (GdkEvent* ev) const
{
	double x = 0, y = 0;
	gdk_event_get_coords (ev, &x, &y);
	return canvas_to_item (ArdourCanvas::Duple (x, y)).x;
}

Ruler::Row
Ruler::row_at (double y) const
{
	for (int r = Chord; r > Cycle; --r) {
		if (y >= row_top ((Row) r)) {
			return (Row) r;
		}
	}
	return Cycle;
}

timepos_t
Ruler::time_at (double x, bool snap, guint state) const
{
	timepos_t t (_editor.pixel_to_sample (std::max (0., x)));
	if (snap && !Keyboard::modifier_state_contains (state, Keyboard::TertiaryModifier)) {
		_editor.snap_to (t, Temporal::RoundNearest, ARDOUR::SnapToGrid_Scaled, true);
	}
	return timepos_t (TempoMap::use ()->quarters_at (t));
}

bool
Ruler::event (GdkEvent* ev)
{
	if (!_session) {
		return false;
	}
	double wx = 0, wy = 0;
	gdk_event_get_coords (ev, &wx, &wy);
	const double y = canvas_to_item (ArdourCanvas::Duple (wx, wy)).y / scale ();
	const Row    r = row_at (y);

	if (ev->type == GDK_LEAVE_NOTIFY) {
		_hover_x = _hover_y = -1;
		redraw ();
		if (_grab == None) {
			return _editor.canvas_ruler_event (ev, this, BBTRulerItem);
		}
		return true;
	}
	if (ev->type == GDK_MOTION_NOTIFY && _grab == None) {
		const Row old = _hover_y < 0 ? Numbers : row_at (_hover_y);
		_hover_x      = event_x (ev);
		_hover_y      = y;
		if (old != r || r >= Arrangement) {
			redraw ();
		}
		switch (r) {
			case Cycle: set_help (_("Cycle Area\nDrag to set the part that is repeated. Click it to turn Cycle on or off.")); break;
			case Numbers: set_help (_("Ruler\nClick to move the playhead.")); break;
			default: set_help (_("Global Tracks\nClick an item to go to it, drag to move it, double-click to rename it.")); break;
		}
	}
	if (ev->type == GDK_SCROLL) {
		return _editor.canvas_ruler_event (ev, this, BBTRulerItem);
	}
	if (_grab == MoveBlock || _grab == TempoDrag) {
		return globals_event (ev, r);
	}
	if (_grab != None || r == Cycle) {
		return cycle_event (ev);
	}
	if (r == Numbers) {
		return _editor.canvas_ruler_event (ev, this, BBTRulerItem);
	}
	return globals_event (ev, r);
}

bool
Ruler::cycle_event (GdkEvent* ev)
{
	const double x   = event_x (ev);
	const double tol = 7 * scale ();
	Location*    l   = _editor.transport_loop_location ();

	switch (ev->type) {
	case GDK_BUTTON_PRESS:
		if (ev->button.button == 3) {
			_editor.popup_ruler_menu (time_at (x, true, 0), RangeMarkerBarItem);
			return true;
		}
		if (ev->button.button != 1) {
			return false;
		}
		_grab_x = x;
		_moved  = false;
		_from   = time_at (x, true, ev->button.state);
		_grab   = Create;
		if (l) {
			_loop_a          = timepos_t (TempoMap::use ()->quarters_at (l->start ()));
			_loop_b          = timepos_t (TempoMap::use ()->quarters_at (l->end ()));
			const double x0  = x_of (_loop_a), x1 = x_of (_loop_b);
			if (fabs (x - x0) < tol) {
				_grab = Start;
			} else if (fabs (x - x1) < tol) {
				_grab = End;
			} else if (x > x0 && x < x1) {
				_grab = Move;
			}
		}
		grab ();
		return true;

	case GDK_MOTION_NOTIFY: {
		if (_grab == None) {
			bool edge = l && (fabs (x - x_of (l->start ())) < tol || fabs (x - x_of (l->end ())) < tol);
			_editor.logic_ruler_cursor (edge);
			return true;
		}
		if (!_moved && fabs (x - _grab_x) < 3) {
			return true;
		}
		_moved = true;
		const Beats at = time_at (x, true, ev->motion.state).beats ();
		Beats       a = _loop_a.beats (), b = _loop_b.beats ();
		const Beats least (0, Temporal::ticks_per_beat / 4);
		switch (_grab) {
			case Create:
				a = std::min (_from.beats (), at);
				b = std::max (_from.beats (), at);
				break;
			case Start: a = std::min (at, b - least); break;
			case End: b = std::max (at, a + least); break;
			case Move: {
				const Beats d = time_at (std::max (0., x_of (_loop_a) + x - _grab_x), true, ev->motion.state).beats () - a;
				a += d;
				b += d;
				break;
			}
			default: break;
		}
		if (b > a) {
			_editor.set_loop_range (timepos_t (a), timepos_t (b), _("set cycle area"));
			if (_grab == Create && !_session->get_play_loop ()) {
				_session->request_play_loop (true, false);
			}
		}
		return true;
	}

	case GDK_BUTTON_RELEASE:
		if (_grab == None) {
			return false;
		}
		ungrab ();
		if (!_moved) {
			_editor.logic_ensure_cycle ();
			_session->request_play_loop (!_session->get_play_loop (), false);
		}
		_grab = None;
		return true;

	default:
		break;
	}
	return false;
}

void
Ruler::add_to (Row r)
{
	if (!_session) {
		return;
	}
	timepos_t t (_editor.playhead_cursor_sample ());
	_editor.snap_to (t, Temporal::RoundNearest, ARDOUR::SnapToGrid_Scaled, true);
	t = timepos_t (TempoMap::use ()->quarters_at (t));
	switch (r) {
		case Arrangement:
			_editor.add_location_mark_with_flag (t, Location::Flags (Location::IsMark | Location::IsSection), 0);
			break;
		case Marker:
			_editor.add_location_mark_with_flag (t, Location::IsMark, 0);
			break;
		case Signature:
			_editor.logic_signature_dialog ();
			break;
		case Chord: {
			auto i = std::find_if (_chords.begin (), _chords.end (), [&] (ChordMark const& c) { return c.at == t.beats (); });
			if (i == _chords.end ()) {
				_chords.push_back ({ t.beats (), "C" });
				save_chords ();
			}
			break;
		}
		default:
			break;
	}
}

void
Ruler::rename (Block const& k, Row r, GdkEvent* ev)
{
	FloatingTextEntry* e = new FloatingTextEntry (ARDOUR_UI::instance ()->main_window ().get_visible () ? &ARDOUR_UI::instance ()->main_window () : 0, k.name);
	Location*          l = k.loc;
	const int          n = k.index;
	e->use_text.connect ([this, l, n, r] (std::string const& s, int) {
		if (s.empty () || !_session) {
			return;
		}
		if (r == Chord) {
			if (n < (int) _chords.size ()) {
				_chords[n].name = s;
				save_chords ();
			}
			return;
		}
		auto const& ls = _session->locations ()->list ();
		if (std::find (ls.begin (), ls.end (), l) != ls.end ()) {
			_editor.begin_reversible_command (_("rename marker"));
			XMLNode& before = l->get_state ();
			l->set_name (s);
			XMLNode& after = l->get_state ();
			_session->add_command (new MementoCommand<Location> (*l, &before, &after));
			_editor.commit_reversible_command ();
		}
	});
	e->move ((int) ev->button.x_root - 10, (int) ev->button.y_root - 10);
	e->present ();
}

void
Ruler::context (Block const* k, Row r, timepos_t const& at)
{
	if (r == TempoRow || r == Signature) {
		_editor.popup_ruler_menu (at, r == TempoRow ? TempoBarItem : MeterBarItem);
		return;
	}
	using namespace Gtk::Menu_Helpers;
	Gtk::Menu* m = fresh (_menu);
	m->items ().push_back (MenuElem (r == Marker ? _("Create Marker") : r == Chord ? _("Create Chord") : _("Create Arrangement Marker"), [this, r] () { add_to (r); }));
	if (k) {
		Location* l = k->loc;
		const int n = k->index;
		m->items ().push_back (MenuElem (_("Delete"), [this, l, n, r] () {
			if (r == Chord) {
				_chords.erase (_chords.begin () + n);
				save_chords ();
				return;
			}
			_editor.begin_reversible_command (_("remove marker"));
			XMLNode& before = _session->locations ()->get_state ();
			_session->locations ()->remove (l);
			XMLNode& after = _session->locations ()->get_state ();
			_session->add_command (new MementoCommand<Locations> (*_session->locations (), &before, &after));
			_editor.commit_reversible_command ();
		}));
	}
	m->popup (3, gtk_get_current_event_time ());
}

bool
Ruler::globals_event (GdkEvent* ev, Row r)
{
	const double x = event_x (ev);

	switch (ev->type) {
	case GDK_2BUTTON_PRESS:
	case GDK_BUTTON_PRESS: {
		if (r == TempoRow) {
			if (ev->button.button == 3) {
				context (0, r, time_at (x, true, 0));
			} else if (ev->type == GDK_BUTTON_PRESS && ev->button.button == 1) {
				_grab       = TempoDrag;
				_moved      = false;
				_grab_y     = ev->button.y;
				_from       = time_at (x, false, 0);
				_grab_tempo = TempoMap::use ()->metric_at (_from).tempo ().note_types_per_minute ();
				grab ();
			}
			return true;
		}
		if (r == Signature) {
			if (ev->button.button == 3) {
				context (0, r, time_at (x, true, 0));
			} else if (ev->type == GDK_2BUTTON_PRESS) {
				_editor.edit_meter_section (const_cast<Temporal::MeterPoint&> (TempoMap::use ()->metric_at (time_at (x, false, 0)).meter ()));
			}
			return true;
		}
		std::vector<Block> v = blocks (r);
		Block const*       k = 0;
		for (auto const& b : v) {
			if (x >= b.x0 && x < b.x1) {
				k = &b;
			}
		}
		if (ev->button.button == 3) {
			context (k, r, time_at (x, true, 0));
		} else if (ev->button.button == 1 && k) {
			if (ev->type == GDK_2BUTTON_PRESS) {
				if (_grab != None) {
					ungrab ();
					_grab = None;
				}
				rename (*k, r, ev);
			} else if (k->loc) {
				_grab     = MoveBlock;
				_grab_loc = k->loc;
				_grab_x   = x;
				_from     = timepos_t (TempoMap::use ()->quarters_at (k->loc->start ()));
				_moved    = false;
				grab ();
			} else {
				_session->request_locate (_editor.pixel_to_sample (k->x0));
			}
		}
		return true;
	}

	case GDK_MOTION_NOTIFY:
		if (_grab == MoveBlock) {
			if (!_moved && fabs (x - _grab_x) < 3) {
				return true;
			}
			auto const& ls = _session->locations ()->list ();
			if (std::find (ls.begin (), ls.end (), _grab_loc) == ls.end ()) {
				return true;
			}
			if (!_moved) {
				_editor.begin_reversible_command (_("move marker"));
				_session->add_command (new MementoCommand<Location> (*_grab_loc, &_grab_loc->get_state (), 0));
			}
			_moved = true;
			_grab_loc->move_to (time_at (std::max (0., x_of (_from) + x - _grab_x), true, ev->motion.state));
		} else if (_grab == TempoDrag) {
			const double d = (_grab_y - ev->motion.y) / scale ();
			if (!_moved && fabs (d) < 3) {
				return true;
			}
			_moved = true;
			_editor.logic_set_tempo_at (_from, std::min (500., std::max (10., rint (_grab_tempo + d * 130 / 40))));
		}
		return true;

	case GDK_BUTTON_RELEASE:
		if (_grab == MoveBlock) {
			ungrab ();
			_grab          = None;
			auto const& ls = _session->locations ()->list ();
			if (std::find (ls.begin (), ls.end (), _grab_loc) != ls.end ()) {
				if (_moved) {
					_session->add_command (new MementoCommand<Location> (*_grab_loc, 0, &_grab_loc->get_state ()));
					_editor.commit_reversible_command ();
				} else {
					_session->request_locate (_grab_loc->start_sample ());
				}
			}
		} else if (_grab == TempoDrag) {
			ungrab ();
			_grab = None;
		}
		return true;

	default:
		break;
	}
	return false;
}

/* ---- track headers ---- */

Header::Header (RouteTimeAxisView& v)
	: Area (HeaderWidth, 20)
	, _view (v)
	, _hover (Nothing)
	, _grab (Nothing)
	, _grab_x (0)
	, _grab_y (0)
	, _grab_value (0)
	, _number (0)
	, _tick (rand () % 8)
	, _level (0)
	, _state (0)
	, _inside (false)
	, _has_takes (false)
	, _restored (false)
	, _lane (0)
{
	set_size_request (px (HeaderWidth), -1);
	_timer = Timers::super_rapid_connect (sigc::mem_fun (*this, &Header::update));
}

Header::~Header ()
{
	_timer.disconnect ();
}

static std::string
state_name (AutoState s)
{
	switch (s) {
		case Write: return _("Write");
		case Touch: return _("Touch");
		case Latch: return _("Latch");
		case Play: return _("Read");
		default: return _("Off");
	}
}

static bool
curve_has_points (RouteTimeAxisView const& v)
{
	std::shared_ptr<AutomationTimeAxisView> c = v.logic_curve ();
	return c && c->control () && c->control ()->list () && !c->control ()->list ()->empty ();
}

/** Mode of the curve over the track. Read is what Logic says while there is nothing to read */
static std::string
curve_state (RouteTimeAxisView const& v)
{
	std::shared_ptr<AutomationTimeAxisView> c = v.logic_curve ();
	if (!c || !c->control ()) {
		return _("Read");
	}
	const AutoState s = c->control ()->automation_state ();
	return s == Off && !curve_has_points (v) ? _("Read") : state_name (s);
}

static std::string
curve_value (AutomationTimeAxisView& c)
{
	if (c.parameter ().type () != GainAutomation) {
		return c.control ()->get_user_string ();
	}
	const double g = c.control ()->get_value ();
	char         b[24];
	snprintf (b, sizeof (b), "%.1f dB", g > 0 ? accurate_coefficient_to_dB (g) : -INFINITY);
	return g > 0 ? b : "\u2212\u221e dB";
}

static void
state_menu (Gtk::Menu& m, AutomationTimeAxisView& v)
{
	const AutoState now = v.control ()->automation_state ();
	for (AutoState s : { Off, Play, Touch, Latch, Write }) {
		check_item (m, state_name (s), s == now, [&v, s] () { v.set_automation_state (s); });
	}
}

Header::Layout
Header::layout (double w, double h) const
{
	/* the grid of the mock-up: number, arrow, icon, buttons, rest */
	Layout     l;
	const bool min  = h < 32;
	const bool au   = _auto && !min;
	const bool tall = h >= 110 && !au;
	const bool two  = tall || au || h >= 54 || w < 430;
	const double in = w - 1; /* border */
	const Box  none = { 0, 0, 0, 0 };

	l.volume = l.pan = l.track = l.mode = l.param = none;
	l.number         = { 0, 0, 24, h };
	l.text_size      = min ? 11.5 : 13;

	double by, bh = min ? 15 : 20, bx;
	if (min) {
		l.arrow     = { 31, (h - 22) / 2, 18, 22 };
		l.icon      = { 56, 0, 24, h };
		l.icon_size = 16;
		bx          = 87;
		by          = (h - 1 - bh) / 2;
	} else if (tall) {
		l.arrow     = { 31, 7, 18, 22 };
		l.icon_size = h - 78;
		l.icon      = { 31, 56, in - 11 - 31, h - 56 };
		bx          = 56;
		by          = 32;
	} else {
		l.arrow     = { 31, (h - 1 - 22) / 2, 18, 22 };
		l.icon      = { 56, 0, 48, h - 1 };
		l.icon_size = 31;
		bx          = 111;
		by          = au ? floor ((h - 1 - 24) / 2) + 2 : two ? floor (h * .5) + 2 : 12 + (h - 44) / 2;
	}
	l.mute  = { bx, by, 20, bh };
	l.solo  = { bx + 20, by, 20, bh };
	l.rec   = { bx + 46, by, 20, bh };
	l.input = { bx + 66, by, 20, bh };

	const double right = in - 11;
	if (min) {
		l.name = { bx + 93, 0, right - bx - 93, h - 1 };
	} else if (two) {
		const double ny = tall ? 6 : std::max (0., floor (h * .5) - 19);
		l.name          = { bx, ny, right - bx, tall ? 22. : 17. };
		l.pan           = { right - 24, by, 20, 20 };
		l.volume        = { bx + 93, by + .5, right - 24 - 7 - bx - 93, 19 };
		if (au) {
			const double r = (h - 1 - 24) / 2;
			l.name   = { bx, floor ((r - 17) / 2), right - bx, 17 };
			l.track  = { bx + 92, by, text_width (_("Track"), 12.5) + 16, 20 };
			l.volume = { l.track.x + l.track.w + 7, by + .5, right - 24 - 7 - l.track.x - l.track.w - 7, 19 };
			const double ay = floor (h - 1 - r + (r - 17) / 2);
			l.mode   = { bx, ay, text_width (curve_state (_view), 12) + 18, 17 };
			l.param  = { bx + l.mode.w + 9, ay, right - 70 - bx - l.mode.w - 9, 17 };
		}
	} else {
		l.volume = { right - 127, 12.5 + (h - 44) / 2, 127, 19 };
		l.name   = { bx + 93, 0, right - 127 - 7 - bx - 93, h - 1 };
	}
	if (!HeaderConfig::get ().volume) {
		l.volume = none;
	}
	if (!HeaderConfig::get ().record || !_view.is_track ()) {
		l.rec = l.input = none;
	}
	return l;
}

Header::Part
Header::part_at (double x, double y) const
{
	const Layout l = layout (design_width (), design_height ());
	if (l.arrow.has (x, y)) { return Arrow; }
	if (l.mute.has (x, y)) { return Mute; }
	if (l.solo.has (x, y)) { return Solo; }
	if (l.rec.has (x, y)) { return Rec; }
	if (l.input.has (x, y)) { return Input; }
	if (l.track.has (x, y)) { return AutoTrack; }
	if (l.mode.has (x, y)) { return AutoMode; }
	if (l.param.has (x, y)) { return AutoParam; }
	if (l.volume.has (x, y)) { return Volume; }
	if (l.pan.has (x, y)) { return Pan; }
	if (l.name.has (x, y) && fabs (y - l.name.y - l.name.h / 2) < 12) { return Name; }
	if (l.icon.has (x, y)) { return Icon; }
	return Nothing;
}

static double
gain_position (std::shared_ptr<Route> r)
{
	const double g = r->gain_control ()->get_value ();
	return g > 0 ? db_to_pos (accurate_coefficient_to_dB (g)) : 0;
}

static bool
implicitly_muted (std::shared_ptr<Route> r)
{
	return !r->mute_control ()->muted () && r->muted_by_others_soloing ();
}

static bool
blink_on (double period)
{
	return fmod (g_get_monotonic_time () / 1e6, period) < period / 2;
}

void
Header::update ()
{
	std::shared_ptr<Route> r = _view.route ();
	if (!r || !get_mapped ()) {
		return;
	}

	const Stacks::Kind stack = Stacks::kind (r);
	if (stack != Stacks::None && !_lane) {
		_lane = new StackLane (_view.canvas_display (), _view);
	} else if (stack == Stacks::None && _lane) {
		delete _lane;
		_lane = 0;
	}

	if (_number == 0 || ++_tick % 8 == 0) {
		if (_lane) {
			_lane->poll ();
		}
		_has_takes = _view.is_track () && (_view.logic_takes_shown () || !Takes::of (_view.track ()).empty ());
		if (!_restored) {
			_restored = true;
			_view.logic_restore_takes ();
		}
		_view.logic_poll_takes ();
		int n = 0;
		for (auto const& t : _view._editor.get_track_views ()) {
			if (t->hidden () || !dynamic_cast<RouteTimeAxisView*> (t)) {
				continue;
			}
			++n;
			if (t == &_view) {
				break;
			}
		}
		_number = n;
	}

	std::shared_ptr<AutomationTimeAxisView> curve = _view.logic_curve ();
	_auto = curve != 0;
	if (curve) {
		curve->logic_poll ();
	}

	double db = -200;
	for (uint32_t i = 0; i < r->peak_meter ()->input_streams ().n_total (); ++i) {
		db = std::max<double> (db, meter_db (r, i));
	}
	const double l = db <= -60 ? 0 : std::min (1., (db + 60) / 60);
	_level         = std::max (l, _level - .02);

	/* the regions are grey while they are not heard */
	const bool silent = r->mute_control ()->muted () || r->muted_by_others_soloing () || (r->triggerbox () && r->triggerbox ()->currently_playing ());
	if (silent != _silent) {
		_silent = silent;
		if (_view.view ()) {
			_view.view ()->foreach_regionview ([this] (RegionView* v) {
				v->set_color (Gtkmm2ext::gdk_color_to_rgba (_view.color ()));
				if (v->get_canvas_frame ()) {
					v->get_canvas_frame ()->redraw ();
				}
			});
		}
	}

	const bool rolling = r->session ().actively_recording ();
	size_t     h       = 0;
	mix (h, _number);
	mix (h, (int) stack);
	mix (h, stack != Stacks::None && Stacks::open (r));
	mix (h, Stacks::parent (r) != 0);
	mix (h, _has_takes);
	mix (h, _view.logic_takes_shown ());
	mix (h, (int) (_level * 110));
	mix (h, _auto);
	if (curve && curve->control ()) {
		mix (h, curve->name ());
		mix (h, curve_state (_view));
		mix (h, curve_has_points (_view));
		mix (h, curve->control ()->get_user_string ());
	}
	mix (h, r->name ());
	mix (h, route_icon (r));
	mix (h, r->presentation_info ().color ());
	mix (h, r->is_selected ());
	mix (h, r->active ());
	mix (h, r->mute_control ()->muted ());
	mix (h, r->solo_control ()->soloed ());
	mix (h, gain_position (r));
	mix (h, implicitly_muted (r) && blink_on (1.1));
	if (r->pan_azimuth_control ()) {
		mix (h, r->pan_azimuth_control ()->get_value ());
	}
	if (_view.is_track ()) {
		const bool armed = _view.track ()->rec_enable_control ()->get_value () > 0;
		mix (h, armed);
		mix (h, armed && rolling);
		mix (h, armed && rolling && blink_on (1));
		mix (h, (int) _view.track ()->monitoring_control ()->monitoring_choice ());
	}
	for (auto const& c : _view.get_child_list ()) {
		mix (h, c->hidden ());
	}
	if (h != _state) {
		_state = h;
		queue_draw ();
	}
}

void
Header::paint (cairo_t* cr, double w, double h)
{
	std::shared_ptr<Route> r = _view.route ();
	if (!r) {
		return;
	}
	HeaderConfig const& cfg   = HeaderConfig::get ();
	const Layout        l     = layout (w, h);
	const bool          sel   = r->is_selected ();
	const Color         color = (Color) r->presentation_info ().color () | 0xff;
	const Tones         t     = tones (color);
	const Color         bg    = sel ? 0x383838ff : _inside ? 0x272727ff : 0x222222ff;
	const Color         fg    = r->active () ? 0xecececff : 0x777777ff;

	fill_rect (cr, 0, 0, w, h, bg);
	fill_rect (cr, 0, h - 1, w, 1, 0x353535ff);
	fill_rect (cr, w - 1, 0, 1, h, 0x0c0c0cff);

	fill_rect (cr, 0, 0, 24, h, t.body);
	fill_rect (cr, 0, h - 1, 24, 1, 0x00000066);
	if (cfg.numbers) {
		char buf[16];
		snprintf (buf, sizeof (buf), "%d", _number);
		text (cr, buf, 12, h / 2, 12.5, 0xecececff, Center, 400);
	}

	/* a stack or a take folder has an arrow, and so have the automation
	 * lanes when they are shown */
	const Stacks::Kind stack = Stacks::kind (r);
	bool               lanes = false, open = false;
	for (auto const& c : _view.get_child_list ()) {
		lanes = lanes || (!c->hidden () && !c->logic_over_parent ());
	}
	if (stack != Stacks::None) {
		lanes = true;
		open  = Stacks::open (r);
	} else if (_has_takes) {
		lanes = true;
		open  = _view.logic_takes_shown ();
	} else {
		open = lanes;
	}
	const bool child = Stacks::parent (r) != 0;
	if (child) {
		fill_rect (cr, 24, 0, 11, h, 0x333333ff);
	}
	if (lanes) {
		icon (cr, "derecha", l.arrow.x + 3.5 + (child ? 4 : 0), l.arrow.y + 5.5, 11, _hover == Arrow ? 0xffffffff : 0xecececff, bg, 0, open ? 90 : 0);
	}
	if (cfg.icons && stack != Stacks::None && h >= 32 && h < 110) {
		fill_rounded (cr, l.icon.x + 3, l.icon.y + (l.icon.h - 38) / 2, l.icon.w - 6, 38, 6, 0xffffff12);
	}

	if (cfg.icons) {
		icon (cr, route_icon (r).c_str (), l.icon.x + (child ? 4 : 0) + (l.icon.w - l.icon_size) / 2, l.icon.y + (l.icon.h - l.icon_size) / 2, l.icon_size, t.icon, bg, 1.4);
	}

	/* pairs of buttons */
	auto pair = [&] (Box const& a, Box const& b, bool second) {
		fill_rounded (cr, a.x, a.y, second ? a.w + b.w : a.w, a.h, 4.5, sel ? 0x474747ff : 0x333333ff);
	};
	auto button = [&] (Box const& b, bool first, bool last, char const* s, Color fill, Color letter, Part p) {
		Color over = _hover == p ? 0xffffff1f : 0;
		for (Color c : { fill, over }) {
			if (!c) {
				continue;
			}
			cairo_save (cr);
			cairo_rectangle (cr, b.x, b.y, b.w, b.h);
			cairo_clip (cr);
			fill_rounded (cr, first ? b.x : b.x - 10, b.y, b.w + (first ? 0 : 10) + (last ? 0 : 10), b.h, 4.5, c);
			cairo_restore (cr);
		}
		if (!first) {
			fill_rect (cr, b.x, b.y + 4, 1, b.h - 8, 0xffffff20);
		}
		text (cr, s, b.x + b.w / 2, b.y + b.h / 2, h < 32 ? 11.5 : 12.5, letter, Center, 400);
	};

	const bool has_solo = !r->is_master ();
	const bool muted    = r->mute_control ()->muted ();
	pair (l.mute, l.solo, has_solo);
	button (l.mute, true, !has_solo, "M", muted ? 0x157183ff : 0, (implicitly_muted (r) && blink_on (1.1)) ? 0x35b6cfff : fg, Mute);
	if (has_solo) {
		button (l.solo, false, true, "S", r->solo_control ()->soloed () ? 0x947108ff : 0, fg, Solo);
	}
	if (l.rec.w > 0) {
		const bool armed = _view.track ()->rec_enable_control ()->get_value () > 0;
		const bool live  = armed && r->session ().actively_recording ();
		const bool input = _view.track ()->monitoring_control ()->monitoring_choice () & MonitorInput;
		pair (l.rec, l.input, true);
		button (l.rec, true, false, "R", live ? (blink_on (1) ? 0xcc2222ff : 0x661111ff) : 0, live ? 0xffffffff : armed ? 0xff5a5aff : fg, Rec);
		button (l.input, false, true, "I", 0, input ? 0xffa23aff : fg, Input);
	}

	text (cr, route_name (r), l.name.x, l.name.y + l.name.h / 2, l.text_size, fg, Left, 300, l.name.w);

	if (l.track.w > 0) {
		fill_rounded (cr, l.track.x, l.track.y, l.track.w, l.track.h, 4.5, 0x025ca1ff);
		text (cr, _("Track"), l.track.x + l.track.w / 2, l.track.y + 10, 12.5, fg, Center, 400);
	}
	if (l.mode.w > 0) {
		std::shared_ptr<AutomationTimeAxisView> c = _view.logic_curve ();
		const bool                              written = curve_has_points (_view);
		const double                            yc      = l.mode.y + l.mode.h / 2;
		fill_rounded (cr, l.mode.x, l.mode.y, l.mode.w, l.mode.h, 4, written ? 0x007136ff : 0x333333ff);
		text (cr, curve_state (_view), l.mode.x + l.mode.w / 2, yc, 12, written ? 0xffffffff : 0x41c96bff, Center);
		if (c && c->control ()) {
			text (cr, c->parameter ().type () == GainAutomation ? _("Volume") : c->parameter ().type () == PanAzimuthAutomation ? _("Pan") : c->name (), l.param.x, yc, 12, _hover == AutoParam ? 0xffffffff : fg, Left, 300, l.param.w);
			text (cr, curve_value (*c), w - 12, yc, 12, 0xe4d86aff, Right, 300, 0, Tabular);
		}
	}

	if (l.volume.w > 20) {
		if (sel) {
			fill_rounded (cr, l.volume.x - 1, l.volume.y - 1, l.volume.w + 2, l.volume.h + 2, 10.5, 0x474747ff);
		}
		volume_pill (cr, l.volume.x, l.volume.y, l.volume.w, gain_position (r), _level, sel ? 0x242424ff : 0x121212ff, _hover == Volume, _grab == Volume);
	}
	if (l.pan.w > 0 && r->pan_azimuth_control ()) {
		knob (cr, l.pan.x, l.pan.y, 20, r->pan_azimuth_control ()->get_value (), true, _hover == Pan || _grab == Pan);
	}
}

void
Header::set_volume (double v)
{
	std::shared_ptr<GainControl> g = _view.route ()->gain_control ();
	g->set_value (v <= 0 ? 0 : dB_to_coefficient (pos_to_db (std::min (1., v))), Controllable::UseGroup);
}

void
Header::set_pan (double v)
{
	std::shared_ptr<AutomationControl> p = _view.route ()->pan_azimuth_control ();
	if (p) {
		p->set_value (std::min (1., std::max (0., v)), Controllable::NoGroup);
	}
}

void
Header::rename ()
{
	if (!_view.can_edit_name ()) {
		return;
	}
	Gtk::Window*       top = dynamic_cast<Gtk::Window*> (get_toplevel ());
	FloatingTextEntry* e   = new FloatingTextEntry (top, _view.name ());
	e->set_name ("TrackNameEditor");
	e->use_text.connect (sigc::mem_fun (_view, &RouteTimeAxisView::end_name_edit));
	const Layout l = layout (design_width (), design_height ());
	int          x, y, wx, wy;
	translate_coordinates (*top, px (l.name.x) - 4, px (l.name.y + l.name.h / 2) - 11, x, y);
	top->get_window ()->get_origin (wx, wy);
	e->move (wx + x, wy + y);
	e->present ();
}

bool
Header::on_button_press_event (GdkEventButton* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	const Part   p = part_at (x, y);
	std::shared_ptr<Route> r = _view.route ();

	editor_unfocus ();
	if (Keyboard::is_context_menu_event (ev) && p != Mute && p != Solo && p != Rec) {
		return false; /* the menu of the track */
	}

	const bool twice = ev->type == GDK_2BUTTON_PRESS;

	switch (p) {
	case Mute:
		return twice ? true : _view.mute_press (ev), true;
	case Solo:
		return twice ? true : _view.solo_press (ev), true;
	case Rec:
		return twice ? true : _view.rec_enable_press (ev), true;
	case Input:
		if (!twice && ev->button == 1) {
			const bool in = _view.track ()->monitoring_control ()->monitoring_choice () & MonitorInput;
			_view.track ()->monitoring_control ()->set_value (in ? MonitorAuto : MonitorInput, Controllable::UseGroup);
		}
		return true;
	case Arrow: {
		if (Stacks::kind (r) != Stacks::None) {
			if (!twice) {
				Stacks::set_open (r, !Stacks::open (r));
				queue_draw ();
			}
			return true;
		}
		if (_has_takes) {
			if (!twice) {
				_view.logic_show_takes (!_view.logic_takes_shown ());
			}
			return true;
		}
		bool open = false;
		for (auto const& c : _view.get_child_list ()) {
			open = open || (!c->hidden () && !c->logic_over_parent ());
		}
		if (open) {
			if (!twice) {
				_view.hide_all_automation ();
			}
			return true;
		}
		break;
	}
	case AutoTrack:
		return true;
	case AutoMode:
	case AutoParam: {
		std::shared_ptr<AutomationTimeAxisView> c = _view.logic_curve ();
		if (twice || ev->button != 1 || !c || !c->control ()) {
			return true;
		}
		static std::unique_ptr<Gtk::Menu> menu;
		Gtk::Menu*   m = fresh (menu);
		const Layout l = layout (design_width (), design_height ());
		if (p == AutoMode) {
			state_menu (*m, *c);
		} else {
			_view.logic_automation_menu (*m);
		}
		const Box& b = p == AutoMode ? l.mode : l.param;
		popup_below (*m, *this, b.x, b.y + b.h);
		return true;
	}
	case Volume:
	case Pan:
		if (ev->button != 1) {
			return true;
		}
		if (twice) {
			_grab = Nothing;
			if (p == Volume) {
				set_volume (db_to_pos (0));
			} else {
				set_pan (.5);
			}
			return true;
		}
		_grab       = p;
		_grab_x     = x;
		_grab_y     = y;
		_grab_value = p == Volume ? gain_position (r) : r->pan_azimuth_control () ? r->pan_azimuth_control ()->get_value () : .5;
		if (p == Volume) {
			r->gain_control ()->start_touch (timepos_t (r->session ().transport_sample ()));
		} else if (r->pan_azimuth_control ()) {
			r->pan_azimuth_control ()->start_touch (timepos_t (r->session ().transport_sample ()));
		}
		queue_draw ();
		return true;
	case Name:
		if (twice) {
			_view._editor.end_track_drag ();
			_view._ebox_release_can_act = false;
			rename ();
			return true;
		}
		break;
	case Icon:
		if (twice) {
			_view._editor.end_track_drag ();
			_view._ebox_release_can_act = false;
			_view._editor.logic_choose_icon (_view.route (), *this);
			return true;
		}
		break;
	default:
		break;
	}
	return false;
}

bool
Header::on_button_release_event (GdkEventButton* ev)
{
	std::shared_ptr<Route> r = _view.route ();
	if (_grab != Nothing) {
		const timepos_t now (r->session ().transport_sample ());
		if (_grab == Volume) {
			r->gain_control ()->stop_touch (now);
		} else if (r->pan_azimuth_control ()) {
			r->pan_azimuth_control ()->stop_touch (now);
		}
		_grab = Nothing;
		queue_draw ();
		return true;
	}
	switch (part_at (ev->x / scale (), ev->y / scale ())) {
		case Mute: _view.mute_release (ev); return true;
		case Solo: _view.solo_release (ev); return true;
		case Rec: _view.rec_enable_release (ev); return true;
		case Input: return true;
		default: break;
	}
	return false;
}

bool
Header::on_motion_notify_event (GdkEventMotion* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	if (_grab == Volume) {
		const Layout l    = layout (design_width (), design_height ());
		const double fine = Keyboard::modifier_state_contains (ev->state, Keyboard::TertiaryModifier) ? .15 : 1;
		set_volume (std::max (0., _grab_value + (x - _grab_x) / (l.volume.w - 19) * fine));
		gdk_event_request_motions (ev);
		return true;
	}
	if (_grab == Pan) {
		set_pan (_grab_value + (_grab_y - y) / 150);
		gdk_event_request_motions (ev);
		return true;
	}
	const Part p = part_at (x, y);
	if (p != _hover || !_inside) {
		_hover  = p;
		_inside = true;
		switch (p) {
			case Mute: set_help (_("Mute\nSilences the track.")); break;
			case Solo: set_help (_("Solo\nSolos the track. The Mute buttons of all other tracks flash.")); break;
			case Rec: set_help (_("Record Enable\nArms the track for recording.")); break;
			case Input: set_help (_("Input Monitoring\nLets you hear incoming audio.")); break;
			case Volume: set_help (_("Volume\nDrag to change the volume. Double-click to reset it to 0 dB.")); break;
			case Pan: set_help (_("Pan\nDrag up or down to change the position in the stereo field.")); break;
			default: set_help (_("Track Header\nClick to select the track, drag to move it, double-click the name to rename it.")); break;
		}
		queue_draw ();
	}
	return false;
}

bool
Header::on_leave_notify_event (GdkEventCrossing*)
{
	_inside = false;
	_hover  = Nothing;
	queue_draw ();
	return false;
}

bool
Header::on_scroll_event (GdkEventScroll*)
{
	return false;
}

/* ---- automation lanes ---- */

AutomationHeader::AutomationHeader (AutomationTimeAxisView& v)
	: Area (HeaderWidth, 20)
	, _view (v)
	, _hover (0)
{
	set_size_request (px (HeaderWidth), -1);
	_timer = Timers::rapid_connect (sigc::mem_fun (*this, &AutomationHeader::update));
}

AutomationHeader::~AutomationHeader ()
{
	_timer.disconnect ();
}

void
AutomationHeader::update ()
{
	if (!get_mapped ()) {
		return;
	}
	std::shared_ptr<AutomationControl> c = _view.control ();
	std::string s = _view.name ();
	if (c) {
		s += "|" + state_name (c->automation_state ()) + "|" + c->get_user_string ();
	}
	if (s != _shown) {
		_shown = s;
		queue_draw ();
	}
}

void
AutomationHeader::paint (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x1e1e1eff);
	fill_rect (cr, 0, h - 1, w, 1, 0x353535ff);
	fill_rect (cr, w - 1, 0, 1, h, 0x0c0c0cff);
	fill_rect (cr, 24, 0, 11, h, 0x333333ff);

	std::shared_ptr<AutomationControl> c  = _view.control ();
	const double                       yc = floor (h / 2);
	double                             x  = 56;
	if (c) {
		const AutoState   st = c->automation_state ();
		const std::string s  = state_name (st);
		const double      pw = text_width (s, 12) + 20;
		fill_rounded (cr, x, yc - 10, pw, 20, 4.5, st == Off ? 0x333333ff : st == Play ? 0x007136ff : 0x947108ff);
		text (cr, s, x + pw / 2, yc, 12, _hover == 1 ? 0xffffffff : 0xecececff, Center);
	}
	x = 124;
	text (cr, _view.name (), x, yc, 12, 0xecececff, Left, 300, 210);
	if (c) {
		text (cr, c->get_user_string (), w - 40, yc, 12, 0xe4d86aff, Right, 300, 0, Tabular);
	}
	text (cr, "×", w - 18, yc, 14, _hover == 2 ? 0xffffffff : 0x999999ff, Center);
}

bool
AutomationHeader::on_button_press_event (GdkEventButton* ev)
{
	const double x = ev->x / scale ();
	if (ev->button != 1 || ev->type != GDK_BUTTON_PRESS) {
		return false;
	}
	if (x >= 56 && x < 118 && _view.control ()) {
		static std::unique_ptr<Gtk::Menu> menu;
		Gtk::Menu*      m   = fresh (menu);
		state_menu (*m, _view);
		popup_below (*m, *this, 56);
		return true;
	}
	if (x > design_width () - 28) {
		_view.hide_clicked ();
		return true;
	}
	return false;
}

bool
AutomationHeader::on_motion_notify_event (GdkEventMotion* ev)
{
	const double x = ev->x / scale ();
	const int    p = x >= 56 && x < 118 ? 1 : x > design_width () - 28 ? 2 : 0;
	if (p != _hover) {
		_hover = p;
		queue_draw ();
	}
	return false;
}

bool
AutomationHeader::on_leave_notify_event (GdkEventCrossing*)
{
	_hover = 0;
	queue_draw ();
	return false;
}

} // namespace Logic
