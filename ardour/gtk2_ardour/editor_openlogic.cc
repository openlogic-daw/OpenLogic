/*
 * OpenLogic: mechanics modelled after Logic Pro, built on top of Ardour's Editor.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 */

#include <algorithm>
#include <cstring>

#include <ytkmm/menu.h>
#include <ytkmm/menu_elems.h>
#include <ytkmm/toggleaction.h>

#include "pbd/memento_command.h"
#include "pbd/stateful_diff_command.h"
#include "pbd/unwind.h"

#include "canvas/canvas.h"

#include "temporal/tempo.h"

#include "ardour/audio_track.h"
#include "ardour/audioregion.h"
#include "ardour/location.h"
#include "ardour/playlist.h"
#include "ardour/region.h"
#include "ardour/region_factory.h"
#include "ardour/route.h"
#include "ardour/session.h"

#include "actions.h"
#include "ardour_ui.h"
#include "editor.h"
#include "editor_cursors.h"
#include "editor_drag.h"
#include "logic_browser.h"
#include "logic_library.h"
#include "logic_capture.h"
#include "logic_flex.h"
#include "logic_free_tempo.h"
#include "logic_dialogs.h"
#include "logic_editors.h"
#include "logic_glass.h"
#include "logic_loops.h"
#include "logic_menus.h"
#include "logic_panels.h"
#include "logic_region.h"
#include "logic_stacks.h"
#include "logic_takes.h"
#include "logic_tracks.h"
#include "mixer_ui.h"
#include "mouse_cursors.h"
#include "region_view.h"
#include "route_time_axis.h"
#include "selection.h"
#include "selection_properties_box.h"
#include "tempo_dialog.h"
#include "tempo_map_change.h"
#include "timers.h"
#include "ui_config.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace Editing;
using namespace Temporal;

/* ---- Panels: the inspector on the left, one of three at the bottom ---- */

void
Editor::logic_setup ()
{
	_logic_editors   = new Logic::EditorsPanel (*this);
	_logic_smart     = new Logic::SmartControls (*this);
	_logic_inspector = new Logic::Inspector (*this);

	_logic_mixer_panel = Gtk::manage (new Logic::MixerPanel);
	_logic_mixer_box.add (*_logic_mixer_panel);

	Gtk::Widget* const w[] = { _logic_editors, _logic_smart, &_logic_mixer_box };
	for (Gtk::Widget* i : w) {
		i->set_no_show_all ();
		i->set_size_request (-1, Logic::px (160));
	}
	_bottom_hbox.pack_start (*Gtk::manage (_logic_editors), true, true);
	_bottom_hbox.pack_start (*Gtk::manage (_logic_smart), true, true);
	_bottom_hbox.pack_start (_logic_mixer_box, true, true);
	logic_show_bottom (_logic_bottom);

	/* the control bar and the View menu have these switches */
	content_attachments.set_no_show_all ();
	content_attachments.hide ();
	content_tabbables.set_no_show_all ();
	content_tabbables.hide ();

	/* black lines of 2 at the right of the panels, and below the control bar */
	Gtk::HBox* left = Gtk::manage (new Gtk::HBox);
	left->pack_start (*Gtk::manage (_logic_inspector), true, true);
	left->pack_start (*Gtk::manage (new Logic::PanelEdge (sigc::mem_fun (*_logic_inspector, &Logic::Inspector::width), sigc::mem_fun (*_logic_inspector, &Logic::Inspector::drag_width),
		[this] () { UIConfiguration::instance ().set_logic_inspector_width ((int) _logic_inspector->width ()); })), false, false);
	content_att_left.add (*left);
	left->show_all ();

	Gtk::Widget* line = Gtk::manage (new Logic::Painter (-1, 2, [] (cairo_t* cr, double w, double h) { Logic::fill_rect (cr, 0, 0, w, h, 0x000000ff); }));
	content_header_hbox.get_parent ()->add (*line);
	if (Gtk::Box* b = dynamic_cast<Gtk::Box*> (content_header_hbox.get_parent ())) {
		b->set_child_packing (*line, false, false);
		b->reorder_child (*line, 1);
	}
	line->show ();

	/* the Browser is at the left of everything */
	_logic_browser = Gtk::manage (new Logic::Browser (*this));
	content_hbox.pack_start (*_logic_browser, false, false);
	content_hbox.reorder_child (*_logic_browser, 0);
	_logic_browser->set_no_show_all ();
	_logic_browser->hide ();

	_logic_library = Gtk::manage (new Logic::Library (*this));
	content_hbox.pack_start (*_logic_library, false, false);
	content_hbox.reorder_child (*_logic_library, 0);
	_logic_library->set_no_show_all ();
	_logic_library->hide ();

	_logic_side = Gtk::manage (new Logic::SidePanel (*this));
	_logic_side->show ();

	/* lines of 1 px; the panels have the size of Logic until they are dragged */
	content_right_pane.set_thin ();
	content_bottom_pane.set_thin ();
	content_right_pane.set_absolute_divider (0, ArdourWidgets::Pane::DividerMode::AbsoluteAfter, Logic::px (335));
	content_bottom_pane.set_absolute_divider (0, ArdourWidgets::Pane::DividerMode::AbsoluteAfter, Logic::px (469));

	/* cells between the headers and the Tracks area */
	_logic_loops = Gtk::manage (new Logic::LoopGrid (*this));
	_logic_loops->set_no_show_all ();
	edit_packer.attach (*_logic_loops, 3, 4, 0, 2, Gtk::FILL, Gtk::FILL|Gtk::EXPAND, 0, 0);

	_logic_timer = Timers::rapid_connect (sigc::mem_fun (*this, &Editor::logic_poll));
}

void
Editor::logic_poll ()
{
	if (_session && !_session->deletion_in_progress () && !_session->loading ()) {
		Logic::Stacks::poll (*_session);
		Logic::FreeTempo::poll (*this);
		Logic::Takes::poll (*this);
		Logic::Capture::poll (_session);
		logic_follow_cycle ();
	}
}

void
Editor::logic_set_session ()
{
	_logic_tracks_bar->set_session (_session);
	_logic_editors->set_session (_session);
	_logic_smart->set_session (_session);
	_logic_inspector->set_session (_session);
	_logic_browser->set_session (_session);
	_logic_library->set_session (_session);
	_logic_side->set_session (_session);
	_logic_loops->set_session (_session);
	_logic_mixer_panel->set_session (_session);
	if (_logic_ruler) {
		_logic_ruler->set_session (_session);
	}
}

void
Editor::logic_show_bottom (int which)
{
	_logic_bottom = which;
	which == LogicEditors ? _logic_editors->show () : _logic_editors->hide ();
	which == LogicMixer ? _logic_mixer_box.show () : _logic_mixer_box.hide ();
	which == LogicSmart ? _logic_smart->show () : _logic_smart->hide ();
}

bool
Editor::logic_mixer_shown () const
{
	return _logic_bottom == LogicMixer && _bottom_hbox.get_mapped ();
}

bool
Editor::logic_editors_shown () const
{
	return _logic_bottom == LogicEditors && _bottom_hbox.get_mapped ();
}

bool
Editor::logic_smart_shown () const
{
	return _logic_bottom == LogicSmart && _bottom_hbox.get_mapped ();
}

void
Editor::logic_toggle_bottom (int which)
{
	if (!_session) {
		return;
	}
	const bool was_visible = _logic_bottom == which && _bottom_hbox.get_mapped ();
	make_visible ();
	if (was_visible || !_bottom_hbox.get_mapped ()) {
		/* at once, nothing slides in Logic */
		logic_show_bottom (which);
		show_att_bottom (!was_visible);
	} else {
		logic_show_bottom (which);
	}
}

void
Editor::logic_toggle_mixer ()
{
	Mixer_UI* mixer = Mixer_UI::instance ();

	if (mixer && !mixer->tabbed () && mixer->window_visible ()) {
		/* the user has the Mixer in a window of its own: leave it there */
		mixer->show_window ();
		return;
	}
	logic_toggle_bottom (LogicMixer);
}

void
Editor::logic_toggle_editors ()
{
	logic_toggle_bottom (LogicEditors);
}

void
Editor::logic_toggle_smart ()
{
	logic_toggle_bottom (LogicSmart);
}

void
Editor::logic_toggle_quick_help ()
{
	UIConfiguration::instance ().set_logic_quick_help (!logic_quick_help_shown ());
	if (logic_quick_help_shown () && !att_left_visible ()) {
		showhide_att_left (true);
	}
}

bool
Editor::logic_quick_help_shown () const
{
	return UIConfiguration::instance ().get_logic_quick_help ();
}

void
Editor::logic_note_pad ()
{
	logic_side (Logic::SidePanel::Notes);
}

/* ---- Browser and right panel ---- */

void
Editor::logic_toggle_browser ()
{
	if (_logic_browser->get_visible ()) {
		_logic_browser->hide ();
	} else {
		/* only one of them at the left */
		_logic_library->hide ();
		_logic_browser->show ();
	}
}

void
Editor::logic_toggle_library ()
{
	if (_logic_library->get_visible ()) {
		_logic_library->hide ();
	} else {
		_logic_browser->hide ();
		_logic_library->show ();
	}
}

bool
Editor::logic_library_shown () const
{
	return _logic_library && _logic_library->get_visible ();
}

bool
Editor::logic_browser_shown () const
{
	return _logic_browser && _logic_browser->get_visible ();
}

void
Editor::logic_side (int page)
{
	const bool same = _logic_side->page () == page && show_editor_list_action->get_active ();
	if (!same) {
		_logic_side->set_page ((Logic::SidePanel::Page) page);
	}
	show_editor_list_action->set_active (!same);
}

bool
Editor::logic_side_shown (int page) const
{
	return _logic_side && show_editor_list_action && show_editor_list_action->get_active () && _logic_side->page () == page;
}

void
Editor::logic_marker_list ()
{
	_logic_side->set_list (1);
	show_editor_list_action->set_active (true);
}

/* ---- Live Loops ---- */

void
Editor::logic_show_areas (bool loops, bool tracks)
{
	if (!loops && !tracks) {
		tracks = true;
	}
	_logic_tracks_shown = tracks;
	/* the grid takes all the room when it is alone */
	gtk_container_child_set (GTK_CONTAINER (edit_packer.gobj ()), GTK_WIDGET (_logic_loops->gobj ()), "x-options", tracks ? GTK_FILL : GTK_FILL | GTK_EXPAND, NULL);
	loops ? _logic_loops->show () : _logic_loops->hide ();
	tracks ? _track_canvas_viewport->show () : _track_canvas_viewport->hide ();
}

bool
Editor::logic_loops_shown () const
{
	return _logic_loops && _logic_loops->get_visible ();
}

void
Editor::logic_toggle_loops ()
{
	logic_show_areas (!logic_loops_shown (), _logic_tracks_shown);
}

void
Editor::logic_toggle_tracks ()
{
	if (_logic_tracks_shown && !logic_loops_shown ()) {
		return;
	}
	logic_show_areas (logic_loops_shown (), !_logic_tracks_shown);
}

/* ---- Track Stacks and take folders ---- */

static std::shared_ptr<Route>
first_route (Selection& s)
{
	for (auto const& t : s.tracks) {
		if (RouteTimeAxisView* r = dynamic_cast<RouteTimeAxisView*> (t)) {
			return r->route ();
		}
	}
	return std::shared_ptr<Route> ();
}

void
Editor::logic_create_stack ()
{
	Logic::Stacks::create_dialog (*this);
}

void
Editor::logic_flatten_stack ()
{
	if (std::shared_ptr<Route> r = first_route (*selection)) {
		std::shared_ptr<Route> p = Logic::Stacks::parent (r);
		Logic::Stacks::flatten (Logic::Stacks::kind (r) == Logic::Stacks::None && p ? p : r);
	}
}

void
Editor::logic_convert_stack ()
{
	if (std::shared_ptr<Route> r = first_route (*selection)) {
		Logic::Stacks::convert (*this, r);
	}
}

void
Editor::logic_remove_from_stack ()
{
	std::vector<std::shared_ptr<Route> > v;
	for (auto const& t : selection->tracks) {
		RouteTimeAxisView* r = dynamic_cast<RouteTimeAxisView*> (t);
		if (r && Logic::Stacks::parent (r->route ())) {
			v.push_back (r->route ());
		}
	}
	if (v.empty ()) {
		return;
	}
	const Logic::Stacks::Layout was = Logic::Stacks::layout (*_session);
	for (auto const& r : v) {
		Logic::Stacks::remove (r);
	}
	Logic::Stacks::moved (*this, was, _("Remove from Track Stack"));
}

void
Editor::logic_remove_fades ()
{
	bool some = false;
	for (auto const& v : get_regions_from_selection_and_entered ()) {
		std::shared_ptr<AudioRegion> r = std::dynamic_pointer_cast<AudioRegion> (v->region ());
		if (!r || r->locked () || (!r->fade_in_active () && !r->fade_out_active ())) {
			continue;
		}
		if (!some) {
			begin_reversible_command (_("remove fades"));
			some = true;
		}
		r->clear_changes ();
		r->set_fade_in_active (false);
		r->set_fade_out_active (false);
		_session->add_command (new PBD::StatefulDiffCommand (r));
	}
	if (some) {
		commit_reversible_command ();
	}
}

void
Editor::logic_freeze (RouteTimeAxisView& v)
{
	if (!_session || !v.is_audio_track () || _session->actively_recording ()) {
		return;
	}
	RouteTimeAxisView* const before = clicked_routeview;
	clicked_routeview               = &v;
	if (v.track ()->freeze_state () == Track::Frozen) {
		unfreeze_route ();
	} else {
		v.audio_track ()->set_freeze_source_only (Logic::freeze_source_only (v.route ()));
		freeze_route ();
	}
	clicked_routeview = before;
	queue_draw_logic_headers ();
}

void
Editor::logic_drop_in_stack (RouteTimeAxisView& v, double y)
{
	using namespace Logic;
	std::shared_ptr<Route> r = v.route ();
	/* what is above and below it now, and what is under the pointer */
	std::shared_ptr<Route> above, below, under;
	bool                   seen = false;
	for (auto const& t : track_views) {
		RouteTimeAxisView* q = dynamic_cast<RouteTimeAxisView*> (t);
		if (!q || !q->marked_for_display ()) {
			continue;
		}
		if (q != &v && y >= q->y_position () && y < q->y_position () + q->effective_height ()) {
			under = q->route ();
		}
		if (q == &v) {
			seen = true;
		} else if (!q->selected () && !seen) {
			above = q->route ();
		} else if (!q->selected () && !below) {
			below = q->route ();
		}
	}
	const std::shared_ptr<Route> now = Stacks::parent (r);
	std::shared_ptr<Route>       to;
	if (under && Stacks::kind (under) != Stacks::None) {
		to = under;
	} else if (above && Stacks::kind (above) != Stacks::None && Stacks::open (above)) {
		to = above;
	} else if (above && Stacks::parent (above) && (Stacks::parent (above) == now || (below && Stacks::parent (below) == Stacks::parent (above)))) {
		to = Stacks::parent (above);
	}
	/* never into itself, or into what it has inside */
	for (std::shared_ptr<Route> p = to; p; p = Stacks::parent (p)) {
		if (p == r) {
			return;
		}
	}
	if (to == now) {
		return;
	}
	/* first the list: adding a track to a stack may hide it */
	std::vector<std::shared_ptr<Route>> all;
	for (auto const& t : selection->tracks) {
		RouteTimeAxisView* q = dynamic_cast<RouteTimeAxisView*> (t);
		if (q && q->route () != to && Stacks::kind (q->route ()) == Stacks::None) {
			all.push_back (q->route ());
		}
	}
	if (std::find (all.begin (), all.end (), r) == all.end ()) {
		all.push_back (r);
	}
	for (auto const& t : all) {
		if (to) {
			Stacks::add (to, t);
		} else {
			Stacks::remove (t);
		}
	}
}

void
Editor::logic_toggle_takes ()
{
	for (auto const& t : selection->tracks) {
		if (RouteTimeAxisView* r = dynamic_cast<RouteTimeAxisView*> (t)) {
			r->logic_show_takes (!r->logic_takes_shown ());
		}
	}
}

void
Editor::logic_quick_swipe ()
{
	Logic::Takes::quick_swipe = !Logic::Takes::quick_swipe;
	Logic::notice (Logic::Takes::quick_swipe ? _("Quick Swipe Comping is on") : _("Quick Swipe Comping is off"));
}

/* ---- Smart Tempo ---- */

bool
Editor::logic_tempo_adapts () const
{
	return !ARDOUR_UI::instance ()->gui_object_state->get_string (X_("logic project"), X_("adapt")).empty ();
}

void
Editor::logic_set_tempo_adapts (bool yn)
{
	ARDOUR_UI::instance ()->gui_object_state->set_property (X_("logic project"), X_("adapt"), std::string (yn ? "1" : ""));
	if (_session) {
		_session->set_dirty ();
	}
}

/** after a recording, in Adapt mode the project takes its tempo */
void
Editor::logic_recorded (std::shared_ptr<Region> r, std::set<PBD::ID> const& made)
{
	if (!made.empty ()) {
		logic_select ([&] (std::shared_ptr<Region> x) { return made.count (x->id ()) > 0; }, _("select recorded regions"));
	}
	if (Logic::FreeTempo::recorded (*this, r)) {
		return;
	}
	if (!r || !logic_tempo_adapts () || r->data_type () != DataType::AUDIO) {
		return;
	}
	double       first = 0;
	const double bpm   = Logic::SmartTempo::detect (r, &first);
	if (bpm > 0) {
		logic_set_tempo_at (r->position (), rint (bpm * 10) / 10);
		Logic::notice (string_compose (_("Project tempo: %1"), rint (bpm * 10) / 10));
	}
}

/** stretches a region that has @p bpm so that it follows the project */
void
Editor::logic_fit_tempo (std::shared_ptr<Region> r, double bpm)
{
	if (!r || !_session || bpm <= 0) {
		return;
	}
	RegionView* rv = regionview_from_region (r);
	if (!rv) {
		return;
	}
	const double project = TempoMap::use ()->tempo_at (r->position ()).quarter_notes_per_minute ();
	if (project <= 0 || fabs (project - bpm) < .01) {
		return;
	}
	RegionSelection rs;
	rs.add (rv);
	time_stretch (rs, Temporal::ratio_t ((int64_t) rint (bpm * 100000), (int64_t) rint (project * 100000)), false);
}

void
Editor::logic_stretch (RegionSelection const& regions, Temporal::ratio_t const& ratio, bool fixed_end)
{
	std::vector<std::shared_ptr<AudioRegion> > flexed;
	RegionSelection                            rest;
	for (auto const& v : regions) {
		RouteTimeAxisView*           t = dynamic_cast<RouteTimeAxisView*> (&v->get_time_axis_view ());
		std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (v->region ());
		if (v->region ()->locked ()) {
			continue;
		}
		const Logic::FlexTrack f = a && t ? Logic::flex_track (t->route ()) : Logic::FlexTrack ();
		if (f.on && a->flex ()->enabled) {
			if (a->flex ()->mode == FlexState::Off) {
				/* it has just been dropped in the track */
				Logic::set_flex_track (*this, t->route (), f);
			}
			flexed.push_back (a);
		} else {
			rest.add (v);
		}
	}
	Logic::flex_stretch (*this, flexed, ratio.to_double (), fixed_end);
	if (!rest.empty ()) {
		time_stretch (rest, ratio, fixed_end, false);
	}
}

/** the first beat of the region, @p first seconds after its start, goes to
 * the nearest bar */
void
Editor::logic_align_downbeat (std::shared_ptr<Region> r, double first)
{
	if (!r || !_session) {
		return;
	}
	const samplecnt_t         off = (samplecnt_t) rint (first * _session->nominal_sample_rate ());
	const TempoMap::SharedPtr map (TempoMap::use ());
	const samplepos_t         now = r->position_sample () + off;
	const BBT_Time            b0  = map->bbt_at (timepos_t (now)).round_down_to_bar ();
	const samplepos_t         a   = timepos_t (map->quarters_at (BBT_Argument (b0))).samples ();
	const samplepos_t         b   = timepos_t (map->quarters_at (BBT_Argument (b0.bars + 1, 1, 0))).samples ();
	const samplepos_t         to  = (now - a < b - now ? a : b) - off;
	begin_reversible_command (_("align downbeat"));
	r->clear_changes ();
	if (to >= 0) {
		r->set_position (timepos_t (to));
	} else {
		/* what comes before the beginning of the project is cut */
		r->trim_front (timepos_t (r->position_sample () - to));
		r->set_position (timepos_t (0));
	}
	add_command (new PBD::StatefulDiffCommand (r));
	commit_reversible_command ();
}

/* ---- dialogs ---- */

void
Editor::logic_bounce ()
{
	Logic::bounce_dialog (*this);
}

void
Editor::logic_new_tracks ()
{
	Logic::new_track_dialog (*this);
}

void
Editor::logic_metronome_settings ()
{
	Logic::project_settings (*this, Logic::MetronomePage);
}

/* ---- Tempo, time signature and key ---- */

void
Editor::logic_set_tempo (double bpm)
{
	if (_session) {
		logic_set_tempo_at (timepos_t (_session->transport_sample ()), bpm);
	}
}

/** Change the tempo that is in force at @p where */
void
Editor::logic_set_tempo_at (timepos_t const& where, double bpm)
{
	if (!_session || bpm < 5 || bpm > 990) {
		return;
	}
	TempoMapChange tmc (*this, _("set tempo"));
	TempoPoint&    p = const_cast<TempoPoint&> (tmc.map ().tempo_at (where));
	tmc.map ().change_tempo (p, Tempo (bpm, p.note_type ()));
}

void
Editor::logic_set_meter (int n, int d)
{
	if (!_session) {
		return;
	}
	TempoMapChange tmc (*this, _("set time signature"));
	const timepos_t where (tmc.map ().meter_at (timepos_t (_session->transport_sample ())).beats ());
	tmc.map ().set_meter (Meter (n, d), where);
}

void
Editor::logic_signature_dialog ()
{
	if (_session) {
		TempoMap::SharedPtr tmap (TempoMap::use ());
		edit_meter_section (const_cast<Temporal::MeterPoint&> (tmap->meter_at (timepos_t (_session->transport_sample ()))));
	}
}

std::string
Editor::logic_key () const
{
	const std::string k = ARDOUR_UI::instance ()->gui_object_state->get_string (X_("logic project"), X_("key"));
	return k.empty () ? "Cmaj" : k;
}

void
Editor::logic_set_key (std::string const& k)
{
	ARDOUR_UI::instance ()->gui_object_state->set_property (X_("logic project"), X_("key"), k);
	if (_session) {
		_session->set_dirty ();
	}
	if (_logic_ruler) {
		_logic_ruler->redraw ();
	}
}

/* ---- Tracks ---- */

void
Logic::icon_items (Gtk::Menu& m, std::string const& now, std::function<void (std::string const&)> set)
{
	struct Icon {
		char const* icon;
		char const* name;
	};
	static struct {
		char const*       name;
		std::vector<Icon> icons;
	} const groups[] = {
		{ N_("Keyboards"), { { "piano", N_("Piano") }, { "organo", N_("Organ") }, { "sinte", N_("Synth") }, { "teclas", N_("Keys") } } },
		{ N_("Drums"), { { "bateria", N_("Drum Kit") }, { "bombo", N_("Kick") }, { "caja", N_("Snare") }, { "charles", N_("Hi-Hat") }, { "tom", N_("Tom") }, { "platillo", N_("Cymbal") }, { "percusion", N_("Percussion") } } },
		{ N_("Guitars & Strings"), { { "bajo", N_("Guitar / Bass") }, { "cuerdas", N_("Strings") } } },
		{ N_("Winds"), { { "viento", N_("Brass") } } },
		{ N_("Vocals"), { { "voz", N_("Vocals") } } },
		{ N_("Other"), { { "audio", N_("Audio") }, { "midi", N_("MIDI") }, { "disco", N_("Record") }, { "altavoz", N_("Speaker") }, { "estrella", N_("Effects") } } },
	};
	item (m, _("Automatic"), [set] () { set (""); });
	separator (m);
	for (auto const& g : groups) {
		Gtk::Menu* s = submenu (m, _(g.name));
		for (auto const& i : g.icons) {
			const std::string name = i.icon;
			if (have_icon (i.icon)) {
				tool_item (*s, i.icon, _(i.name), now == name, [set, name] () { set (name); });
			}
		}
	}
}

void
Editor::logic_choose_icon (std::shared_ptr<Route> r, Gtk::Widget&)
{
	Gtk::Menu* m = Logic::fresh (_logic_icon_menu);
	Logic::icon_items (*m, Logic::route_icon (r), [this, r] (std::string const& name) {
		ARDOUR_UI::instance ()->gui_object_state->set_property (string_compose ("logic %1", r->id ()), "icon", name);
		_session->set_dirty ();
		queue_draw_logic_headers ();
	});
	m->popup (1, gtk_get_current_event_time ());
}

void
Editor::queue_draw_logic_headers ()
{
	controls_layout.queue_draw ();
}

void
Editor::logic_name_by_track ()
{
	if (selection->regions.empty ()) {
		return;
	}
	begin_reversible_command (_("name regions by track name"));
	for (auto const& v : selection->regions) {
		v->region ()->clear_changes ();
		v->region ()->set_name (v->get_time_axis_view ().name ());
		add_command (new PBD::StatefulDiffCommand (v->region ()));
	}
	commit_reversible_command ();
}

void
Editor::logic_track_color ()
{
	for (auto const& t : selection->tracks) {
		if (RouteUI* r = dynamic_cast<RouteUI*> (t)) {
			r->choose_color (current_toplevel ());
			return;
		}
	}
}

bool
Editor::logic_globals_shown () const
{
	return UIConfiguration::instance ().get_logic_global_tracks ();
}

void
Editor::logic_toggle_globals ()
{
	UIConfiguration::instance ().set_logic_global_tracks (!logic_globals_shown ());
	update_ruler_visibility ();
}

Beats
Editor::logic_grid_line (Beats const& at, double step, double quarter) const
{
	TempoMap::SharedPtr tmap (TempoMap::use ());
	const BBT_Argument  bbt (tmap->bbt_at (timepos_t (std::max (Beats (), at))));
	const TempoMetric   m    = tmap->metric_at (bbt);
	const double        beat = 4. / m.note_value ();
	const double        bar  = beat * m.divisions_per_bar ();
	if (step < 0) {
		/* measured in Logic: the shortest part of a beat that takes 6 pixels */
		step = beat * quarter < 6 ? 0 : beat;
		while (step > 1 / 256. && step / 2 * quarter >= 6) {
			step /= 2;
		}
	}
	/* from its bar on: with 7/8, the bars are not on the quarter notes */
	const double from = DoubleableBeats (tmap->quarters_at (BBT_Argument (bbt.reference (), bbt.bars, 1, 0))).to_double ();
	const double by   = std::max (0., DoubleableBeats (at).to_double () - from);
	const double to   = step > 0 ? std::min (bar, rint (by / step) * step) : by * 2 < bar ? 0 : bar;
	return Beats::from_double (from + to);
}

samplepos_t
Editor::logic_playhead_line (samplepos_t s, double step, double quarter) const
{
	if (!_session || s <= 0) {
		return std::max<samplepos_t> (0, s);
	}
	TempoMap::SharedPtr tmap (TempoMap::use ());
	return std::max<samplepos_t> (0, tmap->sample_at (logic_grid_line (tmap->quarters_at_sample (s), step, quarter)));
}

double
Editor::logic_quarter_width (Beats const& at) const
{
	const TempoMetric m (TempoMap::use ()->metric_at (std::max (Beats (), at)));
	return m.tempo ().samples_per_quarter_note (_session->sample_rate ()) / get_current_zoom () / Logic::scale ();
}

bool
Editor::logic_smart_snap () const
{
	return !_logic_tracks_bar || _logic_tracks_bar->smart_snap ();
}

samplepos_t
Editor::logic_snap_playhead (samplepos_t s) const
{
	s = std::max<samplepos_t> (0, s);
	if (!_session || snap_mode () == SnapOff) {
		return s;
	}
	timepos_t t (s);
	snap_to (t, Temporal::RoundNearest, SnapToGrid_Scaled, true);
	return std::max<samplepos_t> (0, t.samples ());
}

void
Editor::logic_drag_playhead (samplepos_t s, bool done)
{
	if (!_session) {
		return;
	}
	if (!_dragging_playhead && !done) {
		logic_hush ();
	}
	_dragging_playhead = !done;
	_playhead_cursor->set_position (std::max<samplepos_t> (0, s));
	if (done) {
		logic_unhush (_session->transport_rolling ());
	}
}

/** Nothing is heard while the playhead is dragged, as in Logic. A recording
 * goes on */
void
Editor::logic_hush ()
{
	if (_session && _session->transport_rolling () && !_session->actively_recording ()) {
		_logic_hushed = true;
		_session->request_stop ();
	}
}

/** The playhead has been left where it is: it plays on from there if it did,
 * or if @p roll */
void
Editor::logic_unhush (bool roll)
{
	if (!_session) {
		_logic_hushed = false;
		return;
	}
	/* a recording goes on, and nobody would answer */
	_pending_locate_request = !_session->actively_recording ();
	_pending_locate_since   = g_get_monotonic_time ();
	_session->request_locate (_playhead_cursor->current_sample (), false, _logic_hushed || roll ? MustRoll : RollIfAppropriate);
	if (_logic_hushed) {
		/* Play stays lit until it is heard again */
		Glib::signal_timeout ().connect_once ([this] () { _logic_hushed = _logic_hushed && _dragging_playhead; }, 250);
	}
}

/** The view has moved below something that is being dragged: it goes on below
 * the pointer, which has not moved. @p zoom: pixels of now for each one of before */
void
Editor::logic_drag_follows (double zoom)
{
	if (_logic_drag_following || !_drags->active () || _drags->ending () || !_track_canvas) {
		return;
	}
	PBD::Unwinder<bool> once (_logic_drag_following, true);
	if (zoom != 1) {
		_drags->zoomed (zoom);
	}
	if (autoscroll_active ()) {
		/* it sends its own */
		return;
	}
	int               x, y;
	Gdk::ModifierType mask;
	_track_canvas->get_window ()->get_pointer (x, y, mask);
	const ArdourCanvas::Duple d = _track_canvas->window_to_canvas (ArdourCanvas::Duple (x, y));
	GdkEventMotion            ev;
	memset (&ev, 0, sizeof (ev));
	ev.type  = GDK_MOTION_NOTIFY;
	ev.x     = d.x;
	ev.y     = d.y;
	ev.state = mask;
	motion_handler (0, (GdkEvent*) &ev, false);
}

void
Editor::logic_playhead_color (uint32_t c)
{
	if (c != _logic_playhead_tint && _playhead_cursor) {
		_logic_playhead_tint = c;
		_playhead_cursor->set_color (c);
		if (_logic_ruler) {
			_logic_ruler->redraw ();
		}
	}
}

void
Editor::logic_ruler_cursor (bool edge)
{
	set_canvas_cursor (edge ? _cursors->expand_left_right : _cursors->timebar);
}

/** The grid of the Tracks area is painted by its lanes */
void
Editor::logic_bars_changed ()
{
	if (Logic::update_bar_lines (*this) && _track_canvas) {
		_track_canvas->queue_draw ();
	}
}

/* ---- Drag modes ---- */

int
Editor::logic_drag_mode () const
{
	return UIConfiguration::instance ().get_logic_drag_mode ();
}

void
Editor::logic_set_drag_mode (int m)
{
	UIConfiguration::instance ().set_logic_drag_mode (m);
}

/** After regions have been moved or copied: No Overlap cuts whatever lies
 * below them, X-Fade crossfades. Part of the undo step of the drag, which
 * records the changes of the playlists. */
void
Editor::logic_resolve_overlaps (std::vector<std::shared_ptr<Region> > const& moved)
{
	const int mode = logic_drag_mode ();
	if (mode != 1 && mode != 2) {
		return;
	}

	auto change = [this] (std::shared_ptr<Region> r, std::function<void ()> f) {
		r->clear_changes ();
		f ();
		add_command (new PBD::StatefulDiffCommand (r));
	};

	for (auto const& r : moved) {
		std::shared_ptr<Playlist> pl = r->playlist ();
		if (!pl) {
			continue;
		}
		const timepos_t             start = r->position (), end = r->end_position ();
		std::shared_ptr<RegionList> now   = pl->region_list ();
		const RegionList            all (*now);
		for (auto const& o : all) {
			if (std::find (moved.begin (), moved.end (), o) != moved.end ()) {
				continue;
			}
			const timepos_t os = o->position (), oe = o->end_position ();
			if (oe <= start || os >= end) {
				continue;
			}
			if (mode == 1) {
				if (os >= start && oe <= end) {
					pl->remove_region (o);
				} else if (os < start && oe > end) {
					std::shared_ptr<Region> tail = RegionFactory::create (std::shared_ptr<Region const> (o), true);
					pl->add_region (tail, os);
					tail->trim_front (end);
					change (o, [&] () { o->trim_end (start.decrement ()); });
				} else if (os < start) {
					change (o, [&] () { o->trim_end (start.decrement ()); });
				} else {
					change (o, [&] () { o->trim_front (end); });
				}
			} else {
				std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (r);
				std::shared_ptr<AudioRegion> b = std::dynamic_pointer_cast<AudioRegion> (o);
				if (!a || !b || (os >= start && oe <= end)) {
					continue;
				}
				const bool        after = os < start; /* the moved one follows */
				const samplecnt_t n     = after ? start.distance (std::min (oe, end)).samples () : os.distance (end).samples ();
				if (n < 64) {
					continue;
				}
				change (a, [&] () { after ? a->set_fade_in_length (n) : a->set_fade_out_length (n); });
				if (!(os < start && oe > end)) {
					change (b, [&] () { after ? b->set_fade_out_length (n) : b->set_fade_in_length (n); });
				}
			}
		}
	}
}

/* ---- Tool menu at the pointer: T, then the letter of the tool ---- */

void
Editor::logic_choose_tool (MouseMode m, bool smart)
{
	set_mouse_mode (m, true);
	smart_mode_action->set_active (smart);
}

void
Editor::logic_tool_menu ()
{
	using namespace Gtk::Menu_Helpers;

	if (!_logic_tool_menu) {
		_logic_tool_menu.reset (new Gtk::Menu);
		_logic_tool_menu->set_name ("ArdourContextMenu");
		MenuList& items = _logic_tool_menu->items ();

		/* Logic's Pointer turns into a Marquee on the lower half of a
		 * region, that is what Ardour calls Smart Mode.
		 */
		items.push_back (MenuElem (_("Poin_ter Tool"), sigc::bind (sigc::mem_fun (*this, &Editor::logic_choose_tool), MouseObject, true)));
		items.push_back (MenuElem (_("_Pencil Tool"), sigc::bind (sigc::mem_fun (*this, &Editor::logic_choose_tool), MouseDraw, false)));
		items.push_back (MenuElem (_("Sc_issors Tool"), sigc::bind (sigc::mem_fun (*this, &Editor::logic_choose_tool), MouseCut, false)));
		items.push_back (MenuElem (_("Ma_rquee Tool"), sigc::bind (sigc::mem_fun (*this, &Editor::logic_choose_tool), MouseRange, false)));
		items.push_back (MenuElem (_("Fle_x Tool"), sigc::bind (sigc::mem_fun (*this, &Editor::logic_choose_tool), MouseTimeFX, false)));
		items.push_back (MenuElem (_("A_utomation Select Tool"), sigc::bind (sigc::mem_fun (*this, &Editor::logic_choose_tool), MouseContent, false)));

		static char const* const icons[] = { "puntero", "lapiz", "tijeras", "marquee", "flex", "autosel" };
		size_t n = 0;
		for (auto& i : items) {
			g_object_set_data (G_OBJECT (i.gobj ()), "logic-icon", (gpointer) icons[n]);
			g_object_set_data (G_OBJECT (i.gobj ()), "logic-tall", (gpointer) icons[n++]);
		}
	}

	_logic_tool_menu->popup (0, gtk_get_current_event_time ());
}

/* ---- Cycle ---- */

void
Editor::logic_ensure_cycle ()
{
	if (!_session || transport_loop_location ()) {
		return;
	}

	/* same default as an empty Logic project: the first four bars */
	TempoMap::SharedPtr tmap (TempoMap::use ());
	set_loop_range (timepos_t (Beats ()), timepos_t (tmap->quarters_at (BBT_Argument (5, 1, 0))), _("create cycle area"));
}

void
Editor::logic_cycle_from_selection (bool rounded, bool quiet)
{
	timepos_t start, end;

	if (!_session || !get_selection_extents (start, end)) {
		return;
	}

	if (quiet) {
		/* Auto Set Locators: it is not a step to undo, and it does not turn Cycle on */
		if (Location* l = transport_loop_location ()) {
			l->set (start, end);
		}
		return;
	}
	if (!rounded) {
		set_loop_range (start, end, _("set cycle by selection"));
		_session->request_play_loop (true, false);
		return;
	}

	/* rounded outwards to whole bars */
	TempoMap::SharedPtr tmap (TempoMap::use ());
	const BBT_Argument  s (tmap->bbt_at (start));
	const BBT_Argument  first (s.reference (), s.round_down_to_bar ());
	const BBT_Argument  last (tmap->round_up_to_bar (tmap->bbt_at (end)));

	set_loop_range (timepos_t (tmap->quarters_at (first)), timepos_t (tmap->quarters_at (last)), _("set cycle by selection"));
	_session->request_play_loop (true, false);
}

/* ---- Z: zoom to the selection, or to everything, and back ---- */

void
Editor::logic_zoom_toggle ()
{
	if (!_session) {
		return;
	}

	if (_logic_zoomed) {
		_logic_zoomed = false;
		undo_visual_state ();
		return;
	}

	if (selection->regions.empty () && selection->time.empty ()) {
		temporal_zoom_session ();
	} else {
		/* unlike Ardour's own command, keep what is selected */
		timepos_t start, end;
		if (!get_selection_extents (start, end)) {
			return;
		}
		samplepos_t s = start.samples ();
		samplepos_t e = end.samples ();
		calc_extra_zoom_edges (s, e);
		temporal_zoom_by_sample (s, e);
	}
	_logic_zoomed = true;
}

/* ---- M: the selected regions, or else the selected tracks ---- */

void
Editor::logic_mute ()
{
	if (selection->regions.empty ()) {
		toggle_mute ();
	} else {
		toggle_region_mute ();
	}
}
