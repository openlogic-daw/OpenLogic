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
#include "logic_flex.h"
#include "logic_menu.h"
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
{
	set_background (0x222222ff);

	_up = add (new Group (Group::Segments));
	_up->add ("subir", _("Leave Folder"), std::function<void ()> ());
	_up->set_enabled (0, false); /* there are no folders to leave */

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
	_auto->add ("flex", _("Show/Hide Flex\nStretch audio in time, or edit the pitch of its notes. The edits are heard all the same while it is hidden."), [this] () { show_flex (_editor, !flex_shown ()); });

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
	_snap_label->set_yield (2);
	_power = add (new Group (Group::Segments));
	_power->add ("encendido", _("Snap\nItems snap to the grid when they are moved."), [this] () {
		_editor.set_snap_mode (_editor.snap_mode () == SnapOff ? SnapMagnetic : SnapOff);
	});
	_power->set_yield (2);
	_snap = add (new Group (Group::Segments));
	_snap->add_text (_("Smart"), _("Snap Mode"), sigc::mem_fun (*this, &TracksBar::snap_menu), true, 150);
	_snap->set_yield (2);

	_drag_label = add (new Label (_("Drag:"), 0xa3a3a3ff));
	_drag_label->set_yield (1);
	_drag = add (new Group (Group::Segments));
	_drag->add_text (_("No Overlap"), _("Drag Mode\nWhat happens to a region when another one is dragged over it."), sigc::mem_fun (*this, &TracksBar::drag_menu), true, 158);
	_drag->set_yield (1);

	_more = add (new Group (Group::Segments));
	_more->add ("", _("More\nShows the options that do not fit in the window."), sigc::mem_fun (*this, &TracksBar::more_menu));
	_more->set_painter (0, [] (cairo_t* cr, double x, double y, double size, Color fg) {
		set_color (cr, fg);
		for (int i = 0; i < 3; ++i) {
			cairo_new_path (cr);
			cairo_arc (cr, x + size * (.2 + .3 * i), y + size / 2, 1.6, 0, 2 * M_PI);
			cairo_fill (cr);
		}
	});

	_wave = add (new Group (Group::Segments));
	_wave->add ("onda", _("Waveform Zoom\nEnlarges waveforms without changing the level."), [this] () {
		AudioRegionView::logic_wave_zoom = AudioRegionView::logic_wave_zoom > 1 ? 1 : 1.9;
		_wave->set_active (0, AudioRegionView::logic_wave_zoom > 1);
		UIConfiguration::instance ().ParameterChanged ("logic-wave-zoom");
	});
	_wave->set_yield (3);

	_fit = add (new Group (Group::Segments));
	_fit->add ("autov", _("Vertical Auto Zoom\nFits all tracks in the height of the window."), [] () { Logic::activate ("Editor", "fit_all_tracks"); });
	_fit->add ("autoh", _("Horizontal Auto Zoom\nFits the selection, or everything, in the width of the window."), [] () { Logic::activate ("Editor", "logic-zoom-toggle"); });
	_fit->set_yield (3);

	_vzoom = add (new Slider (Slider::Zoom, _("Vertical Zoom\nHeight of the tracks."), "flechasv"));
	_vzoom->set_yield (4);
	_vzoom->Moved.connect (sigc::mem_fun (*this, &TracksBar::vertical_zoom));
	_hzoom = add (new Slider (Slider::Zoom, _("Horizontal Zoom\nLength of the visible part of the timeline."), "flechash"));
	_hzoom->set_yield (4);
	_hzoom->Moved.connect (sigc::mem_fun (*this, &TracksBar::horizontal_zoom));

	set_overflow (_more);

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

double
quarter_samples (Session* s)
{
	const TempoMetric m (TempoMap::use ()->metric_at (timepos_t (s->transport_sample ())));
	return m.tempo ().samples_per_quarter_note (s->nominal_sample_rate ());
}

void
TracksBar::horizontal_zoom (double v)
{
	if (_session) {
		_editor.logic_zoom (std::max<samplecnt_t> (1, llrint (quarter_samples (_session) / (2 * pow (200, v)))));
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
	flex_poll (_editor); /* also while the Tracks area is not seen */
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

	if (!_slow ()) {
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

	if (!_editor.drag_active ()) {
		/* it says no during a drag */
		_catch->set_active (0, _editor.follow_playhead ());
	}
	const MouseMode mode = _editor.current_mouse_mode ();
	_auto->set_active (1, flex_shown ());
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
	Gtk::Menu* m = fresh (_menu);
	Menus::edit (*m);
	_menus->menu_below (*m, _menus->left_of (0));
}

void
TracksBar::functions_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	action_item (*m, "Region", "rename-region", _("Rename Region"));
	action_item (*m, "Editor", "logic-name-by-track", _("Name Regions by Track Name"));
	item (*m, _("Name Track by Region Name"), [this] () {
		for (auto const& v : _editor.get_selection ().regions) {
			if (RouteTimeAxisView* t = dynamic_cast<RouteTimeAxisView*> (&v->get_time_axis_view ())) {
				t->route ()->set_name (v->region ()->name ());
			}
		}
	}, !_editor.get_selection ().regions.empty ());
	separator (*m);
	action_item (*m, "Editor", "logic-mute", _("Mute On/Off"));
	action_item (*m, "Region", "loop-region", _("Loop On/Off"));
	separator (*m);
	action_item (*m, "Editor", "logic-remove-silence", _("Remove Silence from Audio Region…"));
	action_item (*m, "Region", "normalize-region", _("Normalize Region Gain…"));
	action_item (*m, "Region", "quantize-region", _("Quantize…"));
	separator (*m);
	const bool some = !_editor.get_selection ().regions.empty ();
	item (*m, _("Remove Fades"), [this] () { _editor.logic_remove_fades (); }, some);
	action_item (*m, "Region", "toggle-region-fades", _("Fades On/Off"));
	action_item (*m, "Region", "toggle-region-video-lock", _("Lock/Unlock SMPTE Position"));
	Gtk::Menu* f = submenu (*m, _("Folder"));
	action_item (*f, "Region", "combine-regions", _("Pack Folder"));
	action_item (*f, "Region", "uncombine-regions", _("Unpack Folder"));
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
TracksBar::more_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	if (_snap->away ()) {
		snap_items (*submenu (*m, _("Snap")));
	}
	if (_drag->away ()) {
		drag_items (*submenu (*m, _("Drag")));
	}
	if (_fit->away ()) {
		separator (*m);
		_wave->menu_items (*m);
		_fit->menu_items (*m);
	}
	_more->menu_below (*m);
}

void
TracksBar::snap_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	snap_items (*m);
	_snap->menu_below (*m);
}

void
TracksBar::snap_items (Gtk::Menu& m)
{
	const GridType g = _editor.grid_type ();
	check_item (m, _("Snap to Grid"), _editor.snap_mode () != SnapOff, [this] () { _editor.set_snap_mode (_editor.snap_mode () == SnapOff ? SnapMagnetic : SnapOff); });
	separator (m);
	check_item (m, _("Smart"), _smart, [this] () { _smart = true; smart_grid (); });
	separator (m);
	auto entry = [&] (char const* label, GridType t, bool on) {
		check_item (m, label, !_smart && on, [this, t] () { _smart = false; _editor.set_grid_type (t); });
	};
	entry (_("Bar"), GridTypeBar, g == GridTypeBar);
	entry (_("Beat"), GridTypeBeat, g == GridTypeBeat);
	entry (_("Division"), GridTypeBeatDiv4, g != GridTypeBar && g != GridTypeBeat && g != GridTypeTimecode);
	entry (_("Frames"), GridTypeTimecode, g == GridTypeTimecode);
}

void
TracksBar::drag_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	drag_items (*m);
	_drag->menu_below (*m);
}

void
TracksBar::drag_items (Gtk::Menu& m)
{
	char const* const labels[] = { _("Overlap"), _("No Overlap"), _("X-Fade") };
	for (int i = 0; i < 3; ++i) {
		check_item (m, labels[i], _editor.logic_drag_mode () == i, [this, i] () { _editor.logic_set_drag_mode (i); });
	}
}

/* ---- corner ---- */

HeaderConfig&
HeaderConfig::get ()
{
	static HeaderConfig* c = 0;
	if (!c) {
		const int v = UIConfiguration::instance ().get_logic_track_header ();
		c           = new HeaderConfig { (v & 1) != 0, (v & 2) != 0, (v & 4) != 0, (v & 8) != 0, (v & 16) != 0, (v & 32) != 0, (v & 64) != 0 };
	}
	return *c;
}

void
HeaderConfig::save () const
{
	UIConfiguration::instance ().set_logic_track_header ((volume ? 1 : 0) | (icons ? 2 : 0) | (numbers ? 4 : 0) | (record ? 8 : 0) | (freeze ? 16 : 0) | (alternatives ? 32 : 0) | (colors ? 64 : 0));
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
	entry (_("Color Bars"), &HeaderConfig::colors);
	entry (_("Record Enable"), &HeaderConfig::record);
	entry (_("Freeze"), &HeaderConfig::freeze);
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

MovieHead::MovieHead ()
	: Area (HeaderWidth, -1)
{
	set_background (0x222222ff);
	set_tip (_("Movie Track\nShows the pictures of the movie of the project."));
}

void
MovieHead::paint (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w - 1, 1, 0x333333ff);
	text (cr, _("Movie"), 18, 1 + (h - 1) * .5, 13, 0xecececff);
	fill_rect (cr, w - 1, 0, 1, h, 0x0c0c0cff);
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

} // namespace Logic
