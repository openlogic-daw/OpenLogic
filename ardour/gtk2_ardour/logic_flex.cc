/*
 * OpenLogic - Flex in the tracks and in their regions
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "pbd/stateful_diff_command.h"

#include "ardour/audio_track.h"
#include "ardour/audioregion.h"
#include "ardour/playlist.h"
#include "ardour/session.h"

#include "audio_region_view.h"
#include "public_editor.h"
#include "editor_drag.h"
#include "logic_dialogs.h"
#include "logic_flex.h"
#include "logic_menus.h"
#include "logic_notes.h"
#include "route_time_axis.h"
#include "selection.h"
#include "ui_config.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;

namespace Logic {

/* ---- tracks ---- */

static char const* const modes[] = { N_("Off"), N_("Flex Pitch"), N_("Monophonic"), N_("Slicing"), N_("Rhythmic"), N_("Polyphonic"), N_("Speed (FX)"), N_("Tempophone (FX)") };

std::string
FlexTrack::name () const
{
	if (!on) {
		return _("Off");
	}
	return automatic ? string_compose (_("%1 (automatic)"), _(modes[mode])) : std::string (_(modes[mode]));
}

std::string
FlexTrack::header_name () const
{
	return on ? name () : std::string (_(modes[automatic ? FlexState::Monophonic : mode]));
}

std::string
FlexTrack::long_name () const
{
	return mode == FlexState::Pitch ? std::string (_(modes[mode])) : "Flex Time - " + std::string (_(modes[mode]));
}

static std::string
state_id (std::shared_ptr<Route> r)
{
	return string_compose ("logic %1", r->id ());
}

FlexTrack
flex_track (std::shared_ptr<Route> r)
{
	FlexTrack t;
	if (!std::dynamic_pointer_cast<AudioTrack> (r)) {
		return t;
	}
	int               on = 0, automatic = 1, mode = FlexState::Polyphonic;
	const std::string s  = ARDOUR_UI::instance ()->gui_object_state->get_string (state_id (r), "flex");
	if (sscanf (s.c_str (), "%d %d %d", &on, &automatic, &mode) == 3 && mode > FlexState::Off && mode <= FlexState::Tempophone) {
		t.on        = on;
		t.automatic = automatic;
		t.mode      = (FlexState::Mode) mode;
	}
	return t;
}

static void
keep (std::shared_ptr<Route> r, FlexTrack const& t)
{
	ARDOUR_UI::instance ()->gui_object_state->set_property (state_id (r), "flex", string_compose ("%1 %2 %3", (int) t.on, (int) t.automatic, (int) t.mode));
	r->session ().set_dirty ();
}

bool
freeze_source_only (std::shared_ptr<Route> r)
{
	const std::string s = ARDOUR_UI::instance ()->gui_object_state->get_string (state_id (r), "freeze");
	return s.empty () ? flex_track (r).on : s == "source";
}

void
set_freeze_source_only (std::shared_ptr<Route> r, bool yn)
{
	ARDOUR_UI::instance ()->gui_object_state->set_property (state_id (r), "freeze", std::string (yn ? "source" : "fader"));
	r->session ().set_dirty ();
}

std::vector<std::shared_ptr<AudioRegion> >
flex_regions (std::shared_ptr<Route> r, bool all)
{
	std::vector<std::shared_ptr<AudioRegion> > v;
	std::shared_ptr<Track>                     t = std::dynamic_pointer_cast<Track> (r);
	if (t && t->playlist ()) {
		for (auto const& i : held (t->playlist ()->region_list ())) {
			std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (i);
			if (a && (all || a->flex ()->hi > a->flex ()->lo)) {
				v.push_back (a);
			}
		}
		std::sort (v.begin (), v.end (), [] (std::shared_ptr<AudioRegion> const& a, std::shared_ptr<AudioRegion> const& b) { return a->position () < b->position (); });
	}
	return v;
}

FlexState
flex_state (std::shared_ptr<AudioRegion> r)
{
	FlexState         f = *r->flex ();
	const samplepos_t a = r->start ().samples (), b = a + r->length_samples ();
	if (f.hi <= f.lo || (f.marks.empty () && f.notes.empty () && !f.extra)) {
		f.lo = a;
		f.hi = b;
		return f;
	}
	/* it is longer now: what was at the ends stays where it was */
	if (a < f.lo) {
		if (!f.marks.empty () || f.extra) {
			f.marks.insert (f.marks.begin (), { f.lo, f.lo });
		}
		f.lo = a;
	}
	/* a stretched one never goes further than its end */
	if (b > f.hi && !f.extra) {
		if (!f.marks.empty ()) {
			f.marks.push_back ({ f.hi, f.hi });
		}
		f.hi = b;
	}
	return f;
}

/** The regions do what their track says. This is not something to undo: Undo
 * brings back the edits, and the mode is still that of the track */
static void
fit (std::shared_ptr<AudioRegion> r, FlexTrack const& t)
{
	const FlexState::Mode            mode = t.on ? t.mode : FlexState::Off;
	std::shared_ptr<FlexState const> now  = r->flex ();
	FlexState                        f    = flex_state (r);
	bool                             same = now->mode == mode && now->automatic == t.automatic && now->lo == f.lo && now->hi == f.hi;
	f.mode                                = mode;
	f.automatic                           = t.automatic;
	if (t.pitch () && !f.notes.empty ()) {
		/* the notes of the part that has been uncovered */
		std::shared_ptr<FlexAnalysis const> a = Flex::analysis (r);
		if (a && a->from <= f.lo && a->until >= f.hi) {
			std::vector<FlexState::Note> before, after;
			for (FlexState::Note const& n : f.rested (a->notes)) {
				if (n.until <= std::min (f.notes.front ().from, f.notes.front ().at)) {
					before.push_back (n);
				} else if (n.from >= std::max (f.notes.back ().until, f.notes.back ().end)) {
					after.push_back (n);
				}
			}
			same = same && before.empty () && after.empty ();
			f.notes.insert (f.notes.begin (), before.begin (), before.end ());
			f.notes.insert (f.notes.end (), after.begin (), after.end ());
		}
	}
	if (!same) {
		r->set_flex (f);
		r->clear_changes ();
	}
}

/** the regions that are being looked at since Flex was turned on, and what
 * their track had before */
static std::vector<std::weak_ptr<AudioRegion> > analysing;
static std::weak_ptr<Route>                     analysed_track;
static FlexTrack                                analysed_before;

static void stop_analysis ();

/** "Analyzing transients...", and for Flex Pitch the material and its file */
class AnalysisWindow
{
public:
	AnalysisWindow (bool pitch)
		: _pitch (pitch)
		, _face (412, pitch ? 184 : 107, [this] (cairo_t* cr, double w, double h) { paint (cr, w, h); })
	{
		Gtk::Window& main = ARDOUR_UI::instance ()->main_window ();
		plain_window (_window);
		_window.add (_face);
		_face.show ();
		_face.add_events (Gdk::BUTTON_PRESS_MASK);
		_face.signal_button_press_event ().connect ([this] (GdkEventButton* ev) {
			const double x = ev->x / scale () - 386, y = ev->y / scale () - bar ();
			if (ev->button == 1 && x * x + y * y < 81) {
				later ();
			}
			return true;
		}, false);
		_key = main.signal_key_press_event ().connect ([this] (GdkEventKey* ev) {
			if (ev->keyval == GDK_period && (ev->state & GDK_CONTROL_MASK)) {
				later ();
				return true;
			}
			return false;
		}, false);
		int x, y, w, h;
		main.get_position (x, y);
		main.get_size (w, h);
		_window.set_transient_for (main);
		_window.resize (px (412), px (pitch ? 184 : 107));
		_window.move (x + (w - px (412)) / 2, y + h / 5);
		_window.show ();
	}
	~AnalysisWindow () { _key.disconnect (); }

	void show (double part, std::string const& file)
	{
		_part = part;
		_file = file;
		_face.queue_draw ();
	}

private:
	double bar () const { return _pitch ? 148 : 70; }
	/* this window can not go away in its own signal */
	void later () { Glib::signal_idle ().connect_once (sigc::ptr_fun (&stop_analysis)); }

	void paint (cairo_t* cr, double w, double h)
	{
		fill_rect (cr, 0, 0, w, h, 0x1f1f1fff);
		text (cr, "OpenLogic", 20, 17, 13, 0x8f8f8fff, Left, 600);
		fill_rect (cr, 0, 31, w, 1, 0x282828ff);
		double y = 52;
		if (_pitch) {
			/* it only says that something is being done */
			const double at = fmod (g_get_monotonic_time () / 1.6e6, 1.);
			text (cr, _("Analyze Audio Material"), 22, 51, 13, 0xecececff, Left, 600);
			fill_rounded (cr, 20, 66, w - 40, 6, 3, 0x303030ff);
			const double a = 20 + std::max (0., at * 1.4 - .4) * (w - 40), b = 20 + std::min (1., at * 1.4) * (w - 40);
			if (b - a > 6) {
				cairo_pattern_t* p = cairo_pattern_create_linear (a, 0, b, 0);
				cairo_pattern_add_color_stop_rgba (p, 0, 0, .48, 1, 0);
				cairo_pattern_add_color_stop_rgba (p, .7, 0, .48, 1, 1);
				cairo_set_source (cr, p);
				cairo_rectangle (cr, a, 66, b - a, 6);
				cairo_fill (cr);
				cairo_pattern_destroy (p);
			}
			fill_rect (cr, 0, 109, w, 1, 0x4a4a4aff);
			y = 129;
		}
		text (cr, _pitch ? string_compose (_("Analyzing: %1"), _file) : std::string (_("Analyzing transients\u2026")), 22, y, 13, 0xecececff, Left, 600, w - 44);
		fill_rounded (cr, 20, bar () - 3, 350, 6, 3, 0x303030ff);
		fill_rounded (cr, 20, bar () - 3, std::max (6., 350 * _part), 6, 3, 0x007affff);
		cairo_new_path (cr);
		cairo_arc (cr, 386, bar (), 6.5, 0, 2 * M_PI);
		set_color (cr, 0xa0a0a0ff);
		cairo_fill (cr);
		cairo_move_to (cr, 383.7, bar () - 2.3);
		cairo_line_to (cr, 388.3, bar () + 2.3);
		cairo_move_to (cr, 388.3, bar () - 2.3);
		cairo_line_to (cr, 383.7, bar () + 2.3);
		set_color (cr, 0x1f1f1fff);
		cairo_set_line_width (cr, 1.3);
		cairo_stroke (cr);
		text (cr, _pitch ? _("Pitch Analysis") : _("To cancel, press Ctrl-period (Ctrl+.)"), 22, bar () + 17, 11, 0xecececff, Left, 600);
	}

	bool             _pitch;
	double           _part = 0;
	std::string      _file;
	Gtk::Window      _window { Gtk::WINDOW_POPUP };
	Painter          _face;
	sigc::connection _key;
};

static std::unique_ptr<AnalysisWindow> analysis_window;

static void
show_analysis ()
{
	size_t      left = 0;
	std::string file;
	for (auto const& w : analysing) {
		std::shared_ptr<AudioRegion> a = w.lock ();
		if (a && !Flex::analysis (a)) {
			if (!left) {
				file = a->source ()->name ();
			}
			++left;
		}
	}
	std::shared_ptr<Route> r = analysed_track.lock ();
	if (!left || !Flex::busy () || !r) {
		analysing.clear ();
		analysis_window.reset ();
		return;
	}
	if (!analysis_window) {
		analysis_window.reset (new AnalysisWindow (flex_track (r).pitch ()));
	}
	analysis_window->show ((analysing.size () - left + .5) / analysing.size (), file);
}

static void
repaint ()
{
	UIConfiguration::instance ().ParameterChanged ("logic-flex");
}

void
set_flex_track (PublicEditor& e, std::shared_ptr<Route> r, FlexTrack t)
{
	if (!r || !std::dynamic_pointer_cast<AudioTrack> (r)) {
		return;
	}
	const FlexTrack                                  was = flex_track (r);
	const std::vector<std::shared_ptr<AudioRegion> > all = flex_regions (r, true);
	if (was.pitch () && t.on && t.mode != FlexState::Pitch) {
		const bool edited = std::any_of (all.begin (), all.end (), [] (std::shared_ptr<AudioRegion> const& a) { return !a->flex ()->notes.empty () && !a->flex ()->neutral (); });
		static bool quiet = false;
		if (edited && !quiet) {
			bool again = false;
			if (ask_buttons (_("Do you want to suspend all Flex Pitch edits?"), _("Switching to Flex Time mode will suspend all your pitch edits until you return to Flex Pitch mode."), { _("OK"), _("Cancel") }, 1, &again) != 0) {
				return;
			}
			quiet = again;
		}
	}
	if (t.automatic) {
		for (auto const& a : all) {
			if (std::shared_ptr<FlexAnalysis const> k = Flex::analysis (a)) {
				t.mode = k->best;
				break;
			}
		}
	}
	keep (r, t);
	if (t.on != was.on) {
		set_freeze_source_only (r, t.on);
	}
	std::shared_ptr<FlexState const> like;
	for (auto const& a : all) {
		if (!like && a->flex ()->hi > a->flex ()->lo) {
			like = a->flex ();
		}
	}
	analysing.clear ();
	analysis_window.reset ();
	analysed_track  = r;
	analysed_before = was;
	for (auto const& a : all) {
		if (t.on && !Flex::analysis (a)) {
			analysing.push_back (a);
		}
		if (like && a->flex ()->hi <= a->flex ()->lo) {
			/* a new one gets the parameters of the others */
			FlexState f     = flex_state (a);
			f.mode          = t.mode;
			f.fill          = like->fill;
			f.decay         = like->decay;
			f.slice         = like->slice;
			f.formant_track = like->formant_track;
			f.formant_shift = like->formant_shift;
			f.grain         = like->grain;
			f.cross         = like->cross;
			f.complex       = like->complex;
			f.percussive    = like->percussive;
			f.loop          = like->loop;
			f.offset        = like->offset;
			f.keep_unvoiced = like->keep_unvoiced;
			a->set_flex (f);
		}
		fit (a, t);
	}
	repaint ();
}

void
flex_change (PublicEditor& e, std::shared_ptr<Route> r, std::string const& name, std::function<void (FlexState&)> what)
{
	FlexEdit edit (e);
	edit.begin (flex_regions (r));
	for (auto const& h : edit.held) {
		FlexState f = h.base;
		what (f);
		h.region->set_flex (f);
	}
	edit.finish (name);
}

/** the track goes back to what it had */
static void
stop_analysis ()
{
	std::shared_ptr<Route> r = analysed_track.lock ();
	const FlexTrack        t = analysed_before;
	const bool             any = !analysing.empty ();
	analysing.clear ();
	analysis_window.reset ();
	if (r && any) {
		set_flex_track (PublicEditor::instance (), r, t);
		analysing.clear ();
	}
}

bool
ask_flex (PublicEditor& e, std::shared_ptr<Route> r)
{
	FlexTrack t = flex_track (r);
	if (t.on) {
		return true;
	}
	if (ask_buttons (string_compose (_("Do you want to turn on Flex for track \u201c%1\u201d?"), r->name ()), _("This is needed to access Flex editing."), { _("Turn on Flex"), _("Cancel") }, 1) != 0) {
		return false;
	}
	t.on = true;
	set_flex_track (e, r, t);
	show_flex (e, true);
	return true;
}

void
flex_menu (Gtk::Menu& m, PublicEditor& e, std::shared_ptr<Route> r, bool in_editor)
{
	const FlexTrack now = flex_track (r);
	auto            add = [&] (std::string const& label, FlexState::Mode mode, bool automatic) {
		const bool same = now.on && now.automatic == automatic && (automatic || now.mode == mode);
		check_item (m, label, same, [&e, r, mode, automatic, same] () {
			if (!same) {
				FlexTrack t;
				t.on        = true;
				t.automatic = automatic;
				t.mode      = mode;
				set_flex_track (e, r, t);
				show_flex (e, true);
			}
		});
	};
	add (_(modes[FlexState::Pitch]), FlexState::Pitch, false);
	separator (m);
	const FlexState::Mode best = now.mode != FlexState::Pitch && now.mode != FlexState::Off ? now.mode : FlexState::Polyphonic;
	const std::string     found = now.on && now.automatic ? string_compose (" (%1)", _(modes[best])) : "";
	if (in_editor) {
		add (_("Flex Time - Automatic") + found, best, true);
	} else {
		item (m, _("Flex Time"), [] () {}, false);
		add (_("Automatic") + found, best, true);
	}
	for (int i = FlexState::Monophonic; i <= FlexState::Tempophone; ++i) {
		add ((in_editor ? "Flex Time - " : "") + std::string (_(modes[i])), (FlexState::Mode) i, false);
	}
}

typedef std::vector<std::shared_ptr<AudioRegion> > FlexRegions;

void
flex_reset (PublicEditor& e, FlexRegions const& all, bool both)
{
	FlexEdit edit (e);
	edit.begin (all);
	for (auto const& h : edit.held) {
		FlexState f = h.base;
		if (f.extra) {
			/* back to the length of its audio */
			f.stretch ((double) (f.hi - f.lo) / (f.end () - f.lo));
			f.extra = 0;
		}
		f.marks.clear (); /* they hold the time in Flex Pitch too */
		if (both || !f.time ()) {
			f.notes.clear ();
		}
		h.region->set_flex (f);
	}
	edit.finish (both ? _("Reset All Flex Edits") : _("Reset Manual Flex Edits"));
}

/** where they are heard in the timeline */
static AnalysisFeatureList
flex_cuts (std::shared_ptr<AudioRegion> r, bool transients)
{
	AnalysisFeatureList                l;
	const FlexState                    f   = flex_state (r);
	const std::vector<FlexState::Mark> map = f.map ();
	auto                               add = [&] (double heard) {
		const double in = heard - r->start ().samples ();
		if (in > 64 && in < r->length_samples () - 64) {
			l.push_back (r->position_sample () + (samplepos_t) rint (in));
		}
	};
	if (!transients) {
		for (FlexState::Mark const& m : f.marks) {
			add (m.to);
		}
	} else if (std::shared_ptr<FlexAnalysis const> a = Flex::analysis (r)) {
		for (samplepos_t t : a->transients) {
			add (map.empty () ? t : FlexState::heard_of (map, t));
		}
	}
	return l;
}

static void
flex_slice (PublicEditor& e, FlexRegions const& all, bool transients)
{
	std::vector<std::pair<std::shared_ptr<AudioRegion>, AnalysisFeatureList> > cuts;
	for (auto const& r : all) {
		const AnalysisFeatureList l = flex_cuts (r, transients);
		if (!l.empty ()) {
			cuts.push_back (std::make_pair (r, l));
		}
	}
	if (cuts.empty ()) {
		notice (transients ? _("No transients have been found yet") : _("There are no flex markers"));
		return;
	}
	e.begin_reversible_command (transients ? _("Slice at Transient Markers") : _("Slice at Flex Markers"));
	for (auto& c : cuts) {
		e.split_region_at_points (c.first, c.second, false);
	}
	e.commit_reversible_command ();
}

bool
flex_region_items (Gtk::Menu& m, PublicEditor& e)
{
	FlexRegions all;
	bool        time = false;
	if (!flex_shown ()) {
		return false;
	}
	for (auto const& v : e.get_selection ().regions) {
		std::shared_ptr<AudioRegion> r = std::dynamic_pointer_cast<AudioRegion> (v->region ());
		if (r && r->flex ()->mode != FlexState::Off) {
			all.push_back (r);
			time = time || r->flex ()->time ();
		}
	}
	if (all.empty ()) {
		return false;
	}
	item (m, _("Reset Manual Flex Edits"), [&e, all] () { flex_reset (e, all, false); });
	item (m, _("Reset All Flex Edits"), [&e, all] () { flex_reset (e, all, true); });
	item (m, _("Slice at Flex Markers"), [&e, all] () { flex_slice (e, all, false); }, time);
	item (m, _("Slice at Transient Markers"), [&e, all] () { flex_slice (e, all, true); });
	separator (m);
	return true;
}

/* ---- Show/Hide Flex ---- */

static bool shown = false;

bool
flex_shown ()
{
	return shown;
}

void
show_flex (PublicEditor& e, bool yn)
{
	if (shown == yn) {
		return;
	}
	shown = yn;
	/* the menu with the mode needs a place in the header. Without Flex they
	 * have again the height they had, unless it has been changed meanwhile */
	const uint32_t least = px (76);
	for (auto const& v : e.get_track_views ()) {
		RouteTimeAxisView* t = dynamic_cast<RouteTimeAxisView*> (v);
		if (!t || !t->is_audio_track ()) {
			continue;
		}
		uint32_t before = 0;
		if (yn) {
			if (!t->hidden () && t->current_height () < least) {
				t->set_gui_property ("logic-flex-height", t->current_height ());
				t->set_height (least);
			}
		} else if (t->get_gui_property ("logic-flex-height", before) && before) {
			if (t->current_height () == least) {
				t->set_height (before);
			}
			t->set_gui_property ("logic-flex-height", 0);
		}
	}
	repaint ();
}

void
flex_poll (PublicEditor& e)
{
	if (!e.session () || e.session ()->deletion_in_progress ()) {
		return;
	}
	if (Flex::deliver ()) {
		repaint ();
	}
	if (!analysing.empty ()) {
		show_analysis ();
	}
	static Every slow (.3);
	if (!slow () || FlexEdit::any () || e.drags ()->active () || e.session ()->actively_recording ()) {
		return;
	}
	for (auto const& v : e.get_track_views ()) {
		RouteTimeAxisView* tv = dynamic_cast<RouteTimeAxisView*> (v);
		if (!tv || !tv->is_audio_track ()) {
			continue;
		}
		std::shared_ptr<Route>                           r   = tv->route ();
		FlexTrack                                        t   = flex_track (r);
		if (t.on) {
			/* Flex belongs to the track: what is recorded or dropped in it gets it too */
			const std::vector<std::shared_ptr<AudioRegion> > in = flex_regions (r, true);
			if (std::any_of (in.begin (), in.end (), [] (std::shared_ptr<AudioRegion> const& a) { return a->flex ()->mode == FlexState::Off; })) {
				set_flex_track (e, r, t);
			}
		}
		const std::vector<std::shared_ptr<AudioRegion> > all = flex_regions (r);
		if (all.empty ()) {
			continue;
		}
		if (t.on && t.automatic) {
			std::shared_ptr<FlexAnalysis const> k = Flex::analysis (all.front ());
			if (k && k->best != t.mode) {
				t.mode = k->best;
				keep (r, t);
			}
		}
		for (auto const& a : all) {
			fit (a, t);
		}
	}
}

/* ---- undo ---- */

int FlexEdit::_count = 0;

FlexEdit::~FlexEdit ()
{
	if (active ()) {
		--_count;
	}
}

void
FlexEdit::begin (std::vector<std::shared_ptr<AudioRegion> > const& all)
{
	if (active ()) {
		finish (_("Flex"));
	}
	for (auto const& r : all) {
		r->clear_changes ();
		held.push_back ({ r, flex_state (r) });
	}
	if (active ()) {
		++_count;
	}
}

void
FlexEdit::finish (std::string const& name)
{
	if (!active ()) {
		return;
	}
	--_count;
	std::vector<Held> all;
	all.swap (held);
	all.erase (std::remove_if (all.begin (), all.end (), [] (Held const& h) { return h.region->flex ()->to_string () == h.base.to_string (); }), all.end ());
	if (all.empty ()) {
		return;
	}
	_editor.begin_reversible_command (name);
	for (Held const& h : all) {
		_editor.add_command (new StatefulDiffCommand (h.region));
	}
	_editor.commit_reversible_command ();
}

/* ---- the length of a region ---- */

bool
flex_stretch (PublicEditor& e, FlexRegions const& all, double ratio, bool fixed_end)
{
	if (all.empty () || !(ratio > 0)) {
		return false;
	}
	bool     some = false;
	FlexEdit edit (e);
	edit.begin (all);
	for (auto const& h : edit.held) {
		AudioRegion& r = *h.region;
		FlexState    f = h.base;
		if (r.locked () || f.mode == FlexState::Off || !f.enabled || f.hi <= f.lo) {
			continue;
		}
		/* from a tenth to ten times what it is in the file */
		const double      now = (double) (f.end () - f.lo) / (f.hi - f.lo), k = std::max (.1, std::min (10., now * ratio)) / now;
		const samplepos_t a = r.start_sample (), b = a + r.length_samples (), stop = r.position_sample () + r.length_samples ();
		f.stretch (k);
		/* all that there is from lo on moves, also what was cut and is not heard */
		const samplepos_t start = f.lo + (samplepos_t) llrint ((a - f.lo) * k);
		const samplecnt_t length = std::min<samplepos_t> (f.lo + (samplepos_t) llrint ((b - f.lo) * k), f.end ()) - start;
		if (length < 64 || (fixed_end && length > stop)) {
			continue;
		}
		r.set_flex (f, start, length);
		if (fixed_end) {
			r.set_position (timepos_t (stop - length));
		}
		some = true;
	}
	edit.finish (_("Time Stretch"));
	return some;
}

/* ---- waveform ---- */

void
FlexWave::paint (cairo_t* cr, std::shared_ptr<AudioRegion> r, double x0, double a, double b, double spp, double unit, Look const& look)
{
	const double   start = r->start ().samples (), each = spp / unit;
	const int64_t  last  = (int64_t) ceil (r->length_samples () / each);
	const int64_t  i0    = std::max<int64_t> (0, (int64_t) floor ((a - x0) * unit) - 1);
	const int64_t  i1    = std::min<int64_t> (last, (int64_t) ceil ((b - x0) * unit) + 2);
	const uint32_t chans = r->n_channels ();
	if (i1 <= i0 || !chans || look.h < 2) {
		return;
	}
	std::string                        state;
	std::shared_ptr<FlexSound const>   sound;
	const std::vector<FlexState::Mark> map = r->flex (state, sound)->map ();

	const std::string key = string_compose ("%1|%2|%3|%4|", each, start, r->scale_amplitude (), r->length_samples ()) + state;
	if (key != _key || i0 < _a || i1 > _b) {
		/* a bit more, so that it is not read again at once when it is scrolled */
		const int64_t more = std::min<int64_t> (500, i1 - i0);
		_a                 = std::max<int64_t> (0, i0 - more);
		_b                 = std::min (last, i1 + more);
		_peaks.resize (chans);
		bool any = false;
		for (uint32_t c = 0; c < chans; ++c) {
			Flex::peaks (r, map, c, start + _a * each, each, (int) (_b - _a), _peaks[c]);
			any = any || std::any_of (_peaks[c].begin (), _peaks[c].end (), [] (PeakData const& p) { return p.min != 0 || p.max != 0; });
		}
		/* maybe it is not silence: the peaks of the file are still being made */
		_key = any ? key : "";
	}

	const double lane = look.stacked ? look.h : look.h / chans;
	auto         part = [&] (int64_t from, int64_t to, Color color) {
		from = std::max (from, i0);
		to   = std::min (to, i1);
		if (to <= from) {
			return;
		}
		set_color (cr, color);
		for (uint32_t c = 0; c < chans; ++c) {
			const double                 mid = look.y + lane * (look.stacked ? .5 : c + .5), amp = lane * .46 * look.zoom, top = lane / 2, thin = .5 / unit;
			std::vector<PeakData> const& p   = _peaks[c];
			auto                         v   = [&] (float s) { return std::min (top, std::max (-top, s * amp)); };
			/* until the next part, without a gap */
			const int64_t end = std::min (to, i1 - 1);
			cairo_move_to (cr, x0 + from / unit, mid - v (p[from - _a].max) - thin);
			for (int64_t i = from + 1; i <= end; ++i) {
				cairo_line_to (cr, x0 + i / unit, mid - v (p[i - _a].max) - thin);
			}
			for (int64_t i = end; i >= from; --i) {
				cairo_line_to (cr, x0 + i / unit, mid - v (p[i - _a].min) + thin);
			}
			cairo_close_path (cr);
			cairo_fill (cr);
		}
	};
	auto    pixel = [&] (samplepos_t s) { return (int64_t) rint ((s - start) / each); };
	int64_t done  = 0;
	if (look.marked) {
		for (size_t i = 1; i < map.size (); ++i) {
			const samplecnt_t from = map[i].from - map[i - 1].from, to = map[i].to - map[i - 1].to;
			const int64_t     p = pixel (map[i - 1].to), q = pixel (map[i].to);
			if (llabs (from - to) < 2) {
				continue;
			}
			part (done, p, look.plain);
			part (std::max (p, done), q, to < from ? 0xf2f2f2ff : 0xa0a0a0ff);
			done = std::max (done, q);
		}
	}
	part (done, last, look.plain);
}

/* ---- markers ---- */

FlexMarks::Spot
FlexMarks::spot (std::shared_ptr<AudioRegion> r, double heard, double reach, bool lower)
{
	Spot            s;
	const FlexState f = flex_state (r);
	if (!f.time () || heard <= f.lo || heard >= f.end ()) {
		return s;
	}
	double best = reach;
	for (size_t i = 0; i < f.marks.size (); ++i) {
		const double d = fabs (f.marks[i].to - heard);
		if (d <= best) {
			best   = d;
			s.what = Marker;
			s.mark = i;
			s.at   = f.marks[i].to;
		}
	}
	if (s.what == Marker) {
		return s;
	}
	const std::vector<FlexState::Mark>  map = f.map ();
	std::shared_ptr<FlexAnalysis const> a   = Flex::analysis (r);
	FlexState::Mark                     m   = { (samplepos_t) rint (FlexState::source_of (map, heard)), (samplepos_t) rint (heard) };
	if (a) {
		for (samplepos_t t : a->transients) {
			const double h = FlexState::heard_of (map, t), d = fabs (h - heard);
			if (d <= best && t > f.lo && t < f.hi) {
				best = d;
				m    = { t, (samplepos_t) rint (h) };
			}
		}
	}
	s.what = One;
	s.at   = m.to;
	s.made.push_back (m);
	if (lower && a) {
		/* the transients of each side hold the rest */
		auto next = std::upper_bound (a->transients.begin (), a->transients.end (), m.from + (samplepos_t) reach);
		auto prev = std::lower_bound (a->transients.begin (), a->transients.end (), m.from - (samplepos_t) reach);
		auto add  = [&] (samplepos_t t) {
			if (t > f.lo && t < f.hi) {
				s.what = Three;
				s.made.push_back ({ t, (samplepos_t) rint (FlexState::heard_of (map, t)) });
			}
		};
		if (prev != a->transients.begin ()) {
			add (*(prev - 1));
		}
		if (next != a->transients.end ()) {
			add (*next);
		}
	}
	return s;
}

void
FlexMarks::press (std::shared_ptr<AudioRegion> r, Spot const& s)
{
	if (s.what == Nothing) {
		return;
	}
	_edit.begin ({ r });
	_state = _edit.held.front ().base;
	_mark  = s.mark;
	_made  = s.what != Marker;
	if (!_made) {
		return;
	}
	for (FlexState::Mark const& m : s.made) {
		auto i = std::lower_bound (_state.marks.begin (), _state.marks.end (), m, [] (FlexState::Mark const& a, FlexState::Mark const& b) { return a.to < b.to; });
		const bool free = (i == _state.marks.end () || (i->to - m.to > 64 && i->from - m.from > 64)) && (i == _state.marks.begin () || (m.to - (i - 1)->to > 64 && m.from - (i - 1)->from > 64));
		if (free) {
			_state.marks.insert (i, m);
		}
	}
	_mark = -1;
	for (size_t i = 0; i < _state.marks.size (); ++i) {
		if (_state.marks[i].to == s.at) {
			_mark = i;
		}
	}
	r->set_flex (_state);
}

void
FlexMarks::drag (double samples)
{
	if (!active () || _mark < 0 || _mark >= (int) _state.marks.size ()) {
		return;
	}
	FlexState              f = _state;
	FlexState::Mark&       m = f.marks[_mark];
	const FlexState::Mark  p = _mark > 0 ? f.marks[_mark - 1] : FlexState::Mark { f.lo, f.lo };
	const FlexState::Mark  n = _mark + 1 < (int) f.marks.size () ? f.marks[_mark + 1] : FlexState::Mark { f.hi, f.end () };
	/* only what is between its neighbours, and never flat */
	const samplepos_t a = p.to + std::max<samplepos_t> (64, (m.from - p.from) / 20), b = n.to - std::max<samplepos_t> (64, (n.from - m.from) / 20);
	if (a < b) {
		m.to = std::max (a, std::min (b, (samplepos_t) rint (_state.marks[_mark].to + samples)));
		_edit.held.front ().region->set_flex (f);
	}
}

void
FlexMarks::release ()
{
	_edit.finish (_made ? _("Create Flex Marker") : _("Move Flex Marker"));
	_mark = -1;
}

void
FlexMarks::erase (std::shared_ptr<AudioRegion> r, int mark)
{
	_edit.begin ({ r });
	FlexState f = _edit.held.front ().base;
	if (mark >= 0 && mark < (int) f.marks.size ()) {
		f.marks.erase (f.marks.begin () + mark);
		r->set_flex (f);
	}
	_edit.finish (_("Delete Flex Marker"));
	_mark = -1;
}

int
FlexMarks::held (std::shared_ptr<AudioRegion> r) const
{
	return active () && _edit.held.front ().region == r ? _mark : -1;
}

void
paint_flex_marks (cairo_t* cr, std::shared_ptr<AudioRegion> r, double x0, double a, double b, double y, double h, double spp, double size, int held, FlexMarks::Spot const& hover)
{
	const FlexState                     f     = *r->flex ();
	const std::vector<FlexState::Mark>  map   = f.map ();
	const double                        start = r->start ().samples ();
	auto                                x_of  = [&] (double heard) { return rint (x0 + (heard - start) / spp); };
	auto                                dash  = [&] (double x, Color c) {
		const double d[] = { 3 * size, 3 * size };
		cairo_save (cr);
		cairo_set_dash (cr, d, 2, 0);
		cairo_set_line_width (cr, size);
		set_color (cr, c);
		cairo_move_to (cr, x + size / 2, y);
		cairo_line_to (cr, x + size / 2, y + h);
		cairo_stroke (cr);
		cairo_restore (cr);
	};

	if (std::shared_ptr<FlexAnalysis const> k = Flex::analysis (r)) {
		double last = -1e9;
		for (samplepos_t t : k->transients) {
			const double x = x_of (FlexState::heard_of (map, t));
			/* too close they would only be a stain */
			if (x >= a && x <= b && x - last >= 4 * size) {
				dash (x, 0xffffff38);
				last = x;
			}
		}
	}
	for (size_t i = 0; i < f.marks.size (); ++i) {
		const double x  = x_of (f.marks[i].to);
		const bool   on = (int) i == held, over = on || (hover.what == FlexMarks::Marker && hover.mark == (int) i);
		if (x < a - 8 * size || x > b + 8 * size) {
			continue;
		}
		const Color c = over ? 0xf4f9ffff : 0x9fd0ffff;
		fill_rect (cr, x, y, size, h, c);
		/* a shield: straight, and with its point below */
		const double w = 4.5 * size, m = x + size / 2;
		cairo_move_to (cr, m - w, y);
		cairo_line_to (cr, m + w, y);
		cairo_line_to (cr, m + w, y + 6 * size);
		cairo_line_to (cr, m, y + 11 * size);
		cairo_line_to (cr, m - w, y + 6 * size);
		cairo_close_path (cr);
		set_color (cr, c);
		cairo_fill (cr);
	}
	if (held < 0 && (hover.what == FlexMarks::One || hover.what == FlexMarks::Three)) {
		for (FlexState::Mark const& m : hover.made) {
			dash (x_of (m.to), 0xffffffb0);
		}
		const double x = x_of (hover.at) + 7 * size, yc = y + h * (hover.what == FlexMarks::Three ? .75 : .25);
		fill_rect (cr, x - 3 * size, yc - size / 2, 7 * size, size, 0xffffffff);
		fill_rect (cr, x, yc - 3.5 * size, size, 7 * size, 0xffffffff);
	}
}

/* ---- regions of the Tracks area ---- */

FlexItem::FlexItem (ArdourCanvas::Item* parent, AudioRegionView& v, PublicEditor& e)
	: Item (parent)
	, _view (v)
	, _editor (e)
	, _marks (e)
{
	Event.connect (sigc::mem_fun (*this, &FlexItem::event));
	set_ignore_events (true);
}

void
FlexItem::compute_bounding_box () const
{
	_bounding_box = _kind == Hidden || _w <= 0 ? ArdourCanvas::Rect () : ArdourCanvas::Rect (0, 0, _w, _h);
	set_bbox_clean ();
}

bool
FlexItem::update (double w, double h, double spp, bool stacked, Color wave)
{
	std::shared_ptr<AudioRegion> r    = _view.audio_region ();
	RouteTimeAxisView*           t    = dynamic_cast<RouteTimeAxisView*> (&_view.get_time_axis_view ());
	Kind                         kind = Hidden;
	if (r && t) {
		std::shared_ptr<FlexState const>   f   = r->flex ();
		const std::vector<FlexState::Mark> map = f->map ();
		if (!f->enabled) {
			/* the region without Flex */
		} else if (shown && flex_track (t->route ()).on) {
			kind = f->mode == FlexState::Off ? New : f->time () ? Time : Pitch;
		} else if (std::any_of (map.begin (), map.end (), [] (FlexState::Mark const& m) { return m.from != m.to; })) {
			kind = Plain;
		}
	}
	begin_change ();
	_kind    = kind;
	_w       = w;
	_h       = h;
	_spp     = spp;
	_stacked = stacked;
	_color   = wave;
	set_bbox_dirty ();
	end_change ();
	set_ignore_events (_kind != Time);
	redraw ();
	return _kind != Hidden;
}

void
FlexItem::render (ArdourCanvas::Rect const& area, Cairo::RefPtr<Cairo::Context> ctx) const
{
	if (_kind == Hidden || _w <= 0) {
		return;
	}
	const ArdourCanvas::Rect     self = item_to_window (ArdourCanvas::Rect (0, 0, _w, _h));
	const ArdourCanvas::Rect     d    = self.intersection (area);
	std::shared_ptr<AudioRegion> r    = _view.audio_region ();
	if (!d || !r) {
		return;
	}
	cairo_t*     cr = ctx->cobj ();
	const double s  = scale (), right = std::min (self.x1 - s, d.x1);
	if (right <= d.x0) {
		return;
	}
	cairo_save (cr);
	cairo_rectangle (cr, d.x0, d.y0, right - d.x0, d.height ());
	cairo_clip (cr);

	FlexWave::Look look;
	look.y       = self.y0;
	look.h       = self.height ();
	look.zoom    = AudioRegionView::logic_wave_zoom;
	look.stacked = _stacked;
	look.plain   = _kind == Plain ? _color : 0x326093ff;
	look.marked  = _kind == Time;

	if (_kind == New) {
		fill_rect (cr, d.x0, d.y0, d.width (), d.height (), 0x2c4463ff);
	} else {
		if (_kind != Plain) {
			fill_rect (cr, d.x0, d.y0, d.width (), d.height (), 0x142130ff);
		}
		if (_kind == Pitch) {
			look.plain = 0x1f3a58ff;
		}
		_wave.paint (cr, r, self.x0, d.x0, d.x1, _spp, 1, look);
	}
	if (_kind == Time) {
		paint_flex_marks (cr, r, self.x0, d.x0, d.x1, self.y0, self.height (), _spp, s, _marks.held (r), _hover);
		const int k = _marks.held (r) >= 0 ? _marks.held (r) : _hover.what == FlexMarks::Marker ? _hover.mark : -1;
		std::shared_ptr<FlexState const> f = r->flex ();
		if (k >= 0 && k < (int) f->marks.size ()) {
			/* the cross that deletes it */
			const double x = self.x0 + (f->marks[k].to - r->start ().samples ()) / _spp + 14 * s, y = self.y0 + 8 * s;
			fill_rounded (cr, x - 6.5 * s, y - 6.5 * s, 13 * s, 13 * s, 6.5 * s, 0xf2f2f2ff);
			text (cr, "\u00d7", x, y, 12 * s, 0x151e28ff, Center, 500);
		}
	} else if (_kind == Pitch) {
		/* the height says how far each note is from its key */
		std::shared_ptr<FlexState const>    f     = r->flex ();
		std::shared_ptr<FlexAnalysis const> a     = f->notes.empty () ? Flex::analysis (r) : std::shared_ptr<FlexAnalysis const> ();
		const double                        mid   = rint (self.y0 + self.height () / 2), amp = std::max (2., self.height () / 2 - 5 * s), start = r->start ().samples ();
		for (FlexState::Note const& n : a ? f->rested (a->notes) : f->notes) {
			const double x0 = self.x0 + (n.at - start) / _spp, x1 = self.x0 + (n.end - start) / _spp;
			if (x1 < d.x0 || x0 > d.x1) {
				continue;
			}
			const double up = std::max (-1.f, std::min (1.f, n.fine / 50)) * amp, y0 = std::min (mid, mid - up), y1 = std::max (mid, mid - up);
			const double l = std::max (x0, d.x0 - 2), w = std::max (s, std::min (x1, d.x1 + 2) - l - s);
			fill_rect (cr, l, y0, w, y1 - y0, 0x3f6087b0);
			/* a bright line where it ends */
			fill_rect (cr, l, up > 0 ? y0 - .75 * s : y1 - .75 * s, w, 1.5 * s, 0x5aa5faff);
		}
		fill_rect (cr, d.x0, mid, d.width (), 1, 0xffffff30);
	}
	cairo_restore (cr);
}

bool
FlexItem::event (GdkEvent* ev)
{
	std::shared_ptr<AudioRegion> r = _view.audio_region ();
	if (!r || _kind != Time) {
		return false;
	}
	double x = 0, y = 0;
	if (ev->type != GDK_ENTER_NOTIFY && ev->type != GDK_LEAVE_NOTIFY) {
		gdk_event_get_coords (ev, &x, &y);
		const ArdourCanvas::Duple p = canvas_to_item (ArdourCanvas::Duple (x, y));
		x = p.x;
		y = p.y;
	}
	const double heard   = r->start ().samples () + x * _spp;
	auto         look_at = [&] (FlexMarks::Spot const& s) {
		if (!(s == _hover)) {
			_hover = s;
			redraw ();
		}
	};
	auto on_cross = [&] () {
		std::shared_ptr<FlexState const> f = r->flex ();
		if (_hover.what != FlexMarks::Marker || _hover.mark >= (int) f->marks.size ()) {
			return false;
		}
		const double cx = (f->marks[_hover.mark].to - r->start ().samples ()) / _spp + 14 * scale (), cy = 8 * scale ();
		return fabs (x - cx) <= 8 * scale () && fabs (y - cy) <= 8 * scale ();
	};
	/* the other tools do what they always do */
	const bool pointer = _editor.current_mouse_mode () == Editing::MouseObject;

	switch (ev->type) {
		case GDK_ENTER_NOTIFY:
			return _editor.canvas_wave_view_event (ev, this, &_view);
		case GDK_LEAVE_NOTIFY:
			if (!_marks.active ()) {
				look_at (FlexMarks::Spot ());
			}
			return false;
		case GDK_MOTION_NOTIFY:
			if (_marks.active ()) {
				_moved = _moved || fabs (x - _grab_x) > 2 * scale ();
				if (_moved) {
					_marks.drag ((x - _grab_x) * _spp);
				}
				return true;
			}
			if (!pointer || (ev->motion.state & (GDK_CONTROL_MASK | GDK_BUTTON1_MASK | GDK_BUTTON3_MASK))) {
				look_at (FlexMarks::Spot ());
				return false;
			}
			if (!on_cross ()) {
				look_at (FlexMarks::spot (r, heard, 5 * scale () * _spp, y > _h / 2));
			}
			return false;
		case GDK_BUTTON_PRESS:
			if (!pointer || ev->button.button != 1 || (ev->button.state & (GDK_CONTROL_MASK | GDK_SHIFT_MASK | GDK_MOD1_MASK))) {
				return false;
			}
			if (on_cross ()) {
				_marks.erase (r, _hover.mark);
				look_at (FlexMarks::Spot ());
				return true;
			}
			_hover = FlexMarks::spot (r, heard, 5 * scale () * _spp, y > _h / 2);
			if (_hover.what == FlexMarks::Nothing) {
				return false;
			}
			_grab_x = x;
			_moved  = false;
			grab ();
			_marks.press (r, _hover);
			_hover = FlexMarks::Spot ();
			redraw ();
			return true;
		case GDK_2BUTTON_PRESS:
		case GDK_3BUTTON_PRESS:
			return pointer && ev->button.button == 1; /* not two markers, nor the editor */
		case GDK_BUTTON_RELEASE:
			if (_marks.active ()) {
				ungrab ();
				_marks.release ();
				redraw ();
				return true;
			}
			return false;
		default:
			break;
	}
	return false;
}

} // namespace Logic
