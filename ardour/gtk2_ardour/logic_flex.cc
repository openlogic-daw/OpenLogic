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
	if (f.hi <= f.lo || (f.marks.empty () && f.notes.empty ())) {
		f.lo = a;
		f.hi = b;
		return f;
	}
	/* it is longer now: what was at the ends stays where it was */
	if (a < f.lo) {
		if (!f.marks.empty ()) {
			f.marks.insert (f.marks.begin (), { f.lo, f.lo });
		}
		f.lo = a;
	}
	if (b > f.hi) {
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
			for (FlexState::Note const& n : a->notes) {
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
		if (edited && ask_buttons (_("Do you want to suspend all Flex Pitch edits?"), _("They come back when you switch to Flex Pitch again."), { _("Suspend"), _("Cancel") }, 1) != 0) {
			return;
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
	std::shared_ptr<FlexState const> like;
	for (auto const& a : all) {
		if (!like && a->flex ()->hi > a->flex ()->lo) {
			like = a->flex ();
		}
	}
	for (auto const& a : all) {
		if (like && a->flex ()->hi <= a->flex ()->lo) {
			/* a new one gets the parameters of the others */
			FlexState f     = flex_state (a);
			f.mode          = t.mode;
			f.fill          = like->fill;
			f.decay         = like->decay;
			f.slice         = like->slice;
			f.formant_track = like->formant_track;
			f.formant_shift = like->formant_shift;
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
flex_menu (Gtk::Menu& m, PublicEditor& e, std::shared_ptr<Route> r)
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
			}
		});
	};
	add (_(modes[FlexState::Pitch]), FlexState::Pitch, false);
	separator (m);
	item (m, _("Flex Time"), [] () {}, false);
	add (_("Automatic"), now.on && now.mode != FlexState::Pitch ? now.mode : FlexState::Polyphonic, true);
	for (int i = FlexState::Monophonic; i <= FlexState::Tempophone; ++i) {
		add (_(modes[i]), (FlexState::Mode) i, false);
	}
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
	if (yn) {
		/* the menu with the mode needs a place in the header */
		const uint32_t least = px (76);
		for (auto const& v : e.get_track_views ()) {
			RouteTimeAxisView* t = dynamic_cast<RouteTimeAxisView*> (v);
			if (t && !t->hidden () && t->is_audio_track () && t->current_height () < least) {
				t->set_height (least);
			}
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
		const std::vector<std::shared_ptr<AudioRegion> > all = flex_regions (r);
		if (all.empty ()) {
			continue;
		}
		FlexTrack t = flex_track (r);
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
		const int64_t more = std::min<int64_t> (4000, i1 - i0);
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
	if (!f.time () || heard <= f.lo || heard >= f.hi) {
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
	const FlexState::Mark  n = _mark + 1 < (int) f.marks.size () ? f.marks[_mark + 1] : FlexState::Mark { f.hi, f.hi };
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
		if (shown && flex_track (t->route ()).on) {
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
	look.plain   = _kind == Plain ? _color : 0x3a6ea5ff;
	look.marked  = _kind == Time;

	if (_kind == New) {
		fill_rect (cr, d.x0, d.y0, d.width (), d.height (), 0x2c4463ff);
	} else {
		if (_kind != Plain) {
			fill_rect (cr, d.x0, d.y0, d.width (), d.height (), _kind == Time ? 0x151e28ff : 0x1c2024ff);
		}
		if (_kind == Pitch) {
			look.plain = 0x2b3a4cff;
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
		for (FlexState::Note const& n : a ? a->notes : f->notes) {
			const double x0 = self.x0 + (n.at - start) / _spp, x1 = self.x0 + (n.end - start) / _spp;
			if (x1 < d.x0 || x0 > d.x1) {
				continue;
			}
			const double up = std::max (-1.f, std::min (1.f, n.fine / 50)) * amp, y0 = std::min (mid, mid - up), y1 = std::max (mid, mid - up);
			fill_rect (cr, std::max (x0, d.x0 - 2), y0 - 1.5 * s, std::max (s, std::min (x1, d.x1 + 2) - std::max (x0, d.x0 - 2) - s), y1 - y0 + 3 * s, 0x5aa5faff);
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
