/*
 * OpenLogic - inspector, editors and Smart Controls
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

#include "gtkmm2ext/actions.h"

#include "ardour/audioregion.h"
#include "ardour/automation_control.h"
#include "ardour/dB.h"
#include "ardour/midi_region.h"
#include "ardour/midi_track.h"
#include "ardour/playlist.h"
#include "ardour/plugin.h"
#include "ardour/plugin_insert.h"
#include "ardour/quantize.h"
#include "ardour/region.h"
#include "ardour/region_factory.h"
#include "ardour/route.h"
#include "ardour/session.h"
#include "ardour/tempo.h"
#include "ardour/transpose.h"

#include "audio_region_view.h"
#include "editor.h"
#include "logic_menus.h"
#include "logic_stacks.h"
#include "logic_dialogs.h"
#include "logic_panels.h"
#include "midi_region_view.h"
#include "region_selection.h"
#include "route_time_axis.h"
#include "selection.h"
#include "timers.h"
#include "ui_config.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

static const Color fg_text = 0xecececff;
static const Color fg_dim  = 0xa3a3a3ff;
static const double panel_min = 180, panel_max = 360;

RouteTimeAxisView*
selected_track (Editor& e)
{
	for (auto const& t : e.get_selection ().tracks) {
		if (RouteTimeAxisView* r = dynamic_cast<RouteTimeAxisView*> (t)) {
			return r;
		}
	}
	for (auto const& t : e.get_track_views ()) {
		RouteTimeAxisView* r = dynamic_cast<RouteTimeAxisView*> (t);
		if (r && !r->hidden ()) {
			return r;
		}
	}
	return 0;
}

std::string
position_text (timepos_t const& p, bool length, timepos_t const& from)
{
	TempoMap::SharedPtr tmap (TempoMap::use ());
	char                buf[64];
	int                 bar, beat, ticks, per_beat = 1920;
	if (length) {
		const Meter& m = tmap->meter_at (from);
		per_beat       = 1920 * 4 / m.note_value ();
		const int64_t t = (p.beats () - from.beats ()).to_ticks ();
		bar            = t / (per_beat * m.divisions_per_bar ());
		beat           = (t / per_beat) % m.divisions_per_bar ();
		ticks          = t % per_beat;
	} else {
		const BBT_Time b = tmap->bbt_at (p);
		per_beat         = 1920 * 4 / tmap->meter_at (p).note_value ();
		bar              = b.bars;
		beat             = b.beats;
		ticks            = b.ticks;
	}
	const int o = length ? 0 : 1, div = std::max (1, per_beat / 4);
	snprintf (buf, sizeof (buf), "%d %d %d %d", bar, beat, ticks / div + o, (ticks % div) * 240 / 480 + o);
	return buf;
}

/* ---- sections ---- */

struct Quant {
	char const* name;
	double      beats;
};

static Quant const quants[] = {
	{ N_("Off"), 0 }, { 0, 0 },
	{ N_("1/4 Note"), 1 }, { N_("1/8 Note"), .5 }, { N_("1/16 Note"), .25 }, { N_("1/32 Note"), .125 }, { 0, 0 },
	{ N_("1/8 Triplet (1/12)"), 1 / 3. }, { N_("1/16 Triplet (1/24)"), 1 / 6. },
};

struct NamedColor {
	char const* name;
	uint32_t    body, icon;
};

/* the palette of the mock-up */
static NamedColor const palette[] = {
	{ N_("Cyan"), 0x167c97ff, 0x2fb5e3ff }, { N_("Amber"), 0xc09a0dff, 0xf2b91dff }, { N_("Purple"), 0x332551ff, 0x6a3bc4ff },
	{ N_("Blue"), 0x3063a1ff, 0x4c9bffff }, { N_("Violet"), 0x6638a7ff, 0x8f5cf0ff }, { N_("Orange"), 0x9d4c18ff, 0xff8a3cff },
	{ N_("Magenta"), 0xa01aa0ff, 0xea4fe0ff }, { N_("Red"), 0xc43c11ff, 0xff6a3dff }, { N_("Green"), 0x2f8f4aff, 0x46d46bff },
};

Sections::Sections (Editor& e)
	: Area (-1, 300)
	, _editor (e)
	, _split (0)
	, _open_region (true)
	, _open_general (false)
	, _open_quantize (true)
	, _open_fades (false)
	, _open_details (false)
	, _open_track (false)
	, _q (0)
	, _swing (50)
	, _hover (-1)
	, _grab (-1)
	, _grab_y (0)
	, _grab_value (0)
	, _now (0)
{
}

RegionSelection const&
Sections::regions () const
{
	return _editor.get_selection ().regions;
}

void
Sections::for_audio (std::string const& what, std::function<void (std::shared_ptr<AudioRegion>)> f)
{
	_editor.begin_reversible_command (what);
	for (auto const& v : regions ()) {
		std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (v->region ());
		if (a) {
			a->clear_changes ();
			f (a);
			_editor.add_command (new StatefulDiffCommand (a));
		}
	}
	_editor.commit_reversible_command ();
}

/** what the repetitions of a loop have, and a copy that was pasted has not */
static char const* const loop_tag = "logic-loop";

/** a length has also its position in it, and that is not what is asked here */
static bool
same_size (std::shared_ptr<Region> const& a, std::shared_ptr<Region> const& b)
{
	return a->start () == b->start () && a->length ().distance () == b->length ().distance ();
}

/** @p o is a repetition of @p r, or of its beginning */
static bool
is_copy (std::shared_ptr<Region> const& o, std::shared_ptr<Region> const& r)
{
	return o->tags () == loop_tag && o->source_equivalent (r) && (same_size (o, r) || (o->start () == r->start () && o->length ().distance () < r->length ().distance ()));
}

/** It is repeated from its end until @p end. The copies play the same source, the
 * MIDI ones too: what is changed in the region is heard in all of them */
static void
repeat (std::shared_ptr<Playlist> pl, std::shared_ptr<Region> r, timepos_t const& end)
{
	timepos_t at = r->end_position ();
	pl->freeze ();
	/* what is left by the rounding is not a copy */
	while (at < end && at.distance (end).samples () > 1 && r->length_samples () > 1) {
		PropertyList plist (r->derive_properties ());
		plist.add (Properties::length, std::min (r->length (), at.distance (end)));
		plist.add (Properties::whole_file, false);
		std::shared_ptr<Region> c = RegionFactory::create (r, plist, true);
		c->set_tags (loop_tag);
		pl->add_region (c, at);
		at += r->length ();
	}
	pl->thaw ();
}

/** the copies that follow a region without a gap */
std::vector<std::shared_ptr<Region> >
copies_after (std::shared_ptr<Region> r)
{
	std::vector<std::shared_ptr<Region> > v;
	std::shared_ptr<Playlist>             pl = r->playlist ();
	if (!pl) {
		return v;
	}
	std::shared_ptr<RegionList> all = pl->region_list ();
	timepos_t                   at  = r->end_position ();
	for (bool found = true; found;) {
		found = false;
		for (auto const& o : *all) {
			if (o != r && o->position ().distance (at).abs ().samples () < 8 && is_copy (o, r) && std::find (v.begin (), v.end (), o) == v.end ()) {
				v.push_back (o);
				at    = o->end_position ();
				/* a shorter one is where the loop stops */
				found = same_size (o, r);
				break;
			}
		}
	}
	return v;
}

std::shared_ptr<Region>
loop_head (std::shared_ptr<Region> r)
{
	std::shared_ptr<Playlist> pl = r->playlist ();
	if (!pl) {
		return r;
	}
	std::shared_ptr<RegionList> all = pl->region_list ();
	for (bool found = true; found;) {
		found = false;
		for (auto const& o : *all) {
			if (o != r && o->position () < r->position () && o->end_position ().distance (r->position ()).abs ().samples () < 8 && is_copy (r, o)) {
				r     = o;
				found = true;
				break;
			}
		}
	}
	return r;
}

bool
is_loop_copy (std::shared_ptr<Region> r)
{
	std::shared_ptr<Playlist> pl = r->playlist ();
	if (!pl) {
		return false;
	}
	/* it is a copy: it has to live as long as the loop */
	std::shared_ptr<RegionList> const all = pl->region_list ();
	for (auto const& o : *all) {
		if (o != r && o->position () < r->position () && o->end_position ().distance (r->position ()).abs ().samples () < 8 && is_copy (r, o)) {
			return true;
		}
	}
	return false;
}

static std::string
transposed_id (std::shared_ptr<Region> r)
{
	/* copies share the source, and so the notes */
	return string_compose ("logic notes %1", r->source (0)->id ());
}

int
transposition (std::shared_ptr<Region> r)
{
	if (std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (r)) {
		return (int) rintf (a->flex ()->transpose / 100);
	}
	return std::dynamic_pointer_cast<MidiRegion> (r) ? atoi (ARDOUR_UI::instance ()->gui_object_state->get_string (transposed_id (r), X_("transpose")).c_str ()) : 0;
}

void
set_transposition (std::shared_ptr<Region> r, int n)
{
	if (std::dynamic_pointer_cast<MidiRegion> (r) && transposition (r) != n) {
		ARDOUR_UI::instance ()->gui_object_state->set_property (transposed_id (r), X_("transpose"), n ? string_compose ("%1", n) : std::string ());
		r->session ().set_dirty ();
	}
}

/** the title goes back with the notes */
class TransposedCommand : public PBD::Command
{
public:
	TransposedCommand (std::shared_ptr<Region> r, int before, int after)
		: _region (r)
		, _before (before)
		, _after (after)
	{
	}
	~TransposedCommand () { drop_references (); }

	void     operator() () { set (_after); }
	void     undo () { set (_before); }
	XMLNode& get_state () const { return *new XMLNode ("LogicTransposedCommand"); }

private:
	void set (int n)
	{
		if (std::shared_ptr<Region> r = _region.lock ()) {
			set_transposition (r, n);
		}
	}
	std::weak_ptr<Region> _region;
	const int             _before, _after;
};

void
Sections::transpose_to (int n)
{
	std::vector<std::shared_ptr<AudioRegion> > audio;
	for (auto const& v : regions ()) {
		std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (v->region ());
		if (a && transposition (a) != n) {
			audio.push_back (a);
			RouteTimeAxisView* t = dynamic_cast<RouteTimeAxisView*> (&v->get_time_axis_view ());
			if (t && !flex_track (t->route ()).on) {
				/* as in Logic, that turns it on by itself */
				FlexTrack f;
				f.on        = true;
				f.automatic = true;
				f.mode      = FlexState::Polyphonic;
				set_flex_track (_editor, t->route (), f);
			}
		}
	}
	if (!audio.empty ()) {
		FlexEdit edit (_editor);
		edit.begin (audio);
		for (auto const& h : edit.held) {
			FlexState f = h.base;
			f.transpose = n * 100;
			h.region->set_flex (f);
		}
		edit.finish (_("Transpose"));
		return;
	}
	bool begun = false;
	for (auto const& mv : _editor.filter_to_unique_midi_region_views (_editor.midiviews_from_region_selection (regions ()))) {
		std::shared_ptr<Region> r   = mv->midi_region ();
		const int               was = transposition (r);
		if (was == n) {
			continue;
		}
		Transpose     op (n - was);
		PBD::Command* c = _editor.apply_midi_note_edit_op_to_region_no_selection (op, *mv);
		if (!c) {
			continue;
		}
		if (!begun) {
			_editor.begin_reversible_command (_("Transpose"));
			begun = true;
		}
		(*c) ();
		_editor.add_command (c);
		PBD::Command* t = new TransposedCommand (r, was, n);
		(*t) ();
		_editor.add_command (t);
	}
	if (begun) {
		_editor.commit_reversible_command ();
	}
}

void
loop_until (Editor& e, std::shared_ptr<Region> r, timepos_t const& end, bool own_step)
{
	std::shared_ptr<Playlist> pl = r->playlist ();
	if (!pl || r->length_samples () < 1) {
		return;
	}
	if (own_step) {
		e.begin_reversible_command (_("Loop"));
	}
	pl->clear_changes ();
	pl->clear_owned_changes ();
	for (auto const& c : copies_after (r)) {
		pl->remove_region (c);
	}
	repeat (pl, r, end);
	e.add_command (new StatefulDiffCommand (pl));
	if (own_step) {
		e.commit_reversible_command ();
	}
}

bool
Sections::looped () const
{
	return !regions ().empty () && !copies_after (regions ().front ()->region ()).empty ();
}

void
Sections::toggle_loop ()
{
	toggle_region_loop (_editor);
}

void
toggle_region_loop (Editor& _editor)
{
	std::vector<std::shared_ptr<Region> > rs;
	for (auto const& v : _editor.get_selection ().regions) {
		rs.push_back (v->region ());
	}
	if (rs.empty ()) {
		return;
	}
	const bool on = !copies_after (rs.front ()).empty ();
	_editor.begin_reversible_command (_("Loop"));
	for (auto const& r : rs) {
		std::shared_ptr<Playlist> pl = r->playlist ();
		if (!pl) {
			continue;
		}
		pl->clear_changes ();
		pl->clear_owned_changes ();
		if (on) {
			for (auto const& c : copies_after (r)) {
				pl->remove_region (c);
			}
		} else {
			/* until the next region, or eight bars */
			TempoMap::SharedPtr tmap (TempoMap::use ());
			timepos_t           at   = r->end_position ();
			timepos_t           stop = timepos_t (at.beats () + Beats (8 * tmap->meter_at (at).divisions_per_bar (), 0));
			std::shared_ptr<RegionList> all = pl->region_list ();
			for (auto const& o : *all) {
				if (o != r && o->position () >= at && o->position () < stop) {
					stop = o->position ();
				}
			}
			const double times = floor ((double) at.distance (stop).samples () / std::max<samplecnt_t> (1, r->length_samples ()) + .001);
			if (times >= 1) {
				/* whole ones */
				timepos_t last (at);
				for (int n = 0; n < (int) times; ++n) {
					last += r->length ();
				}
				repeat (pl, r, last);
			}
		}
		_editor.add_command (new StatefulDiffCommand (pl));
	}
	_editor.commit_reversible_command ();
}

void
Sections::quantize ()
{
	const double b = quants[_q].beats;
	if (b <= 0) {
		return;
	}
	const Beats grid = Beats::from_double (b);
	Quantize    op (true, false, grid, grid, 1.f, (float) ((_swing - 50) * 6), Beats ());
	_editor.apply_midi_note_edit_op_no_selection (op, _editor.midiviews_from_region_selection (regions ()));
}

void
Sections::quantize_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	int        n = 0;
	for (Quant const& q : quants) {
		if (!q.name) {
			separator (*m);
		} else {
			check_item (*m, _(q.name), n == _q, [this, n] () {
				_q = n;
				quantize ();
				poll ();
			});
		}
		++n;
	}
	m->popup (1, gtk_get_current_event_time ());
}

void
Sections::color_menu ()
{
	Gtk::Menu*         m = fresh (_menu);
	RouteTimeAxisView* t = selected_track (_editor);
	if (!t) {
		return;
	}
	const uint32_t now = t->route ()->presentation_info ().color () | 0xff;
	for (auto const& c : palette) {
		check_item (*m, _(c.name), c.body == now, [this, c] () {
			for (auto const& v : _editor.get_selection ().tracks) {
				if (RouteTimeAxisView* rv = dynamic_cast<RouteTimeAxisView*> (v)) {
					rv->route ()->presentation_info ().set_color (c.body);
				}
			}
		});
	}
	m->popup (1, gtk_get_current_event_time ());
}

/** Flex Mode, and what each mode lets one choose */
void
Sections::flex_rows (std::shared_ptr<Route> r, std::function<Row& (Kind, double, std::string const&, std::string const&)> push)
{
	const FlexTrack t = flex_track (r);
	Row&            m = push (Choice, 28, _("Flex Mode"), t.on && t.automatic ? std::string (_("Automatic")) : t.name ());
	m.click           = [this, r] () {
		Gtk::Menu* menu = fresh (_menu);
		FlexTrack  now  = flex_track (r);
		check_item (*menu, _("Off"), !now.on, [this, r, now] () {
			FlexTrack off = now;
			off.on        = false;
			set_flex_track (_editor, r, off);
		});
		separator (*menu);
		flex_menu (*menu, _editor, r);
		menu->popup (1, gtk_get_current_event_time ());
	};
	const std::vector<std::shared_ptr<AudioRegion> > all = flex_regions (r);
	if (!t.on || all.empty ()) {
		return;
	}
	std::shared_ptr<FlexState const> f = all.front ()->flex ();
	char                             buf[32];
	auto number = [&] (char const* title, char const* unit, double v, double lo, double hi, double step, std::function<void (FlexState&, double)> set) {
		Row& n = push (Number, 28, title, "");
		snprintf (buf, sizeof (buf), "%.0f", v);
		n.value = buf;
		n.unit  = unit;
		n.v     = v;
		n.lo    = lo;
		n.hi    = hi;
		n.track = true;
		n.step  = step;
		n.set   = [this, r, title, set] (double x) { flex_change (_editor, r, title, [set, x] (FlexState& s) { set (s, x); }); };
	};
	auto check = [&] (char const* title, bool now, std::function<void (FlexState&, bool)> set) {
		Row& c  = push (Check, 28, title, "");
		c.on    = now;
		c.click = [this, r, title, now, set] () { flex_change (_editor, r, title, [now, set] (FlexState& s) { set (s, !now); }); };
	};
	auto decay = [&] () {
		/* after the longest one it never ends */
		number (_("Decay"), f->decay > 0 ? "ms" : "", f->decay > 0 ? rint (f->decay * 1000) : 5010, 10, 5010, 10, [] (FlexState& s, double v) { s.decay = v > 5000 ? 0 : v / 1000; });
		if (f->decay <= 0) {
			_rows.back ().value = _("inf");
		}
	};
	if (t.mode == FlexState::Monophonic) {
		check (_("Percussive"), f->percussive, [] (FlexState& s, bool yn) { s.percussive = yn; });
	} else if (t.mode == FlexState::Rhythmic) {
		number (_("Loop Length"), "%", rint (f->loop), 1, 100, 1, [] (FlexState& s, double v) { s.loop = v; });
		decay ();
		number (_("Loop Offset"), "ms", rint (f->offset), 0, 100, 1, [] (FlexState& s, double v) { s.offset = v; });
	} else if (t.mode == FlexState::Slicing) {
		Row&       g  = push (Check, 28, _("Fill Gaps"), "");
		const bool on = f->fill;
		g.on          = on;
		g.click       = [this, r, on] () { flex_change (_editor, r, _("Fill Gaps"), [on] (FlexState& s) { s.fill = !on; }); };
		decay ();
		number (_("Slice Length"), "%", f->slice, 1, 100, 1, [] (FlexState& s, double v) { s.slice = v; });
	} else if (t.mode == FlexState::Polyphonic) {
		Row&       c  = push (Check, 28, _("Complex"), "");
		const bool on = f->complex;
		c.on          = on;
		c.click       = [this, r, on] () { flex_change (_editor, r, _("Complex"), [on] (FlexState& s) { s.complex = !on; }); };
	} else if (t.mode == FlexState::Tempophone) {
		number (_("Grain Size"), "ms", f->grain < 10 ? rint (f->grain * 100) / 100 : rint (f->grain), .1, 500, 1, [] (FlexState& s, double v) { s.grain = v; });
		number (_("Crossfade"), "%", rint (f->cross), 0, 100, 1, [] (FlexState& s, double v) { s.cross = v; });
	} else if (t.mode == FlexState::Pitch) {
		number (_("Formant Track"), "%", rint (f->formant_track * 100), 0, 100, 1, [] (FlexState& s, double v) { s.formant_track = v / 100; });
		number (_("Formant Shift"), "ct", f->formant_shift, -1200, 1200, 10, [] (FlexState& s, double v) { s.formant_shift = v; });
		Row&       k    = push (Choice, 28, _("Formants"), f->keep_unvoiced ? _("Keep Unvoiced Formants") : _("Process always"));
		const bool keep = f->keep_unvoiced;
		k.click         = [this, r, keep] () {
			Gtk::Menu* menu = fresh (_menu);
			for (int i = 0; i < 2; ++i) {
				check_item (*menu, i ? _("Keep Unvoiced Formants") : _("Process always"), keep == (bool) i, [this, r, i] () {
					flex_change (_editor, r, _("Formants"), [i] (FlexState& s) { s.keep_unvoiced = i; });
				});
			}
			menu->popup (1, gtk_get_current_event_time ());
		};
	}
}

/** the "Flex" of the regions. Their track needs it too */
void
Sections::flex_of_regions (bool yn)
{
	std::vector<std::shared_ptr<AudioRegion> > all;
	for (auto const& v : regions ()) {
		RouteTimeAxisView*           t = dynamic_cast<RouteTimeAxisView*> (&v->get_time_axis_view ());
		std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (v->region ());
		if (!a || !t || (yn && !ask_flex (_editor, t->route ()))) {
			continue;
		}
		all.push_back (a);
	}
	if (all.empty ()) {
		return;
	}
	FlexEdit edit (_editor);
	edit.begin (all);
	for (auto const& h : edit.held) {
		FlexState f = h.base;
		f.enabled   = yn;
		h.region->set_flex (f);
	}
	edit.finish (_("Flex"));
}

void
Sections::build ()
{
	_rows.clear ();
	_boxes.clear ();

	double                       y  = 0;
	RegionSelection const&       rs = regions ();
	std::shared_ptr<Region>      r  = rs.empty () ? std::shared_ptr<Region> () : rs.front ()->region ();
	std::shared_ptr<AudioRegion> ar = std::dynamic_pointer_cast<AudioRegion> (r);
	RouteTimeAxisView*           t  = selected_track (_editor);
	const bool                   midi = r ? !ar : t && t->is_midi_track ();
	char                         buf[64];

	auto push = [&] (Kind k, double h, std::string const& title, std::string const& value) -> Row& {
		Row w = { k, y, h, title, value, "", false, 0, std::function<void ()> (), 0, 0, 0, std::function<void (double)> () };
		_rows.push_back (w);
		y += h;
		return _rows.back ();
	};
	auto header = [&] (Kind k, std::string const& title, std::string const& value, bool& open) {
		Row& w = push (k, k == Main ? 38 : 32, title, value);
		w.on   = open;
		w.open = &open;
		return open;
	};

	auto freeze = [&] (std::shared_ptr<Route> r) {
		Row& z  = push (Choice, 28, _("Freeze Mode"), freeze_source_only (r) ? _("Source Only") : _("Pre Fader"));
		z.click = [this, r] () {
			Gtk::Menu* menu = fresh (_menu);
			for (int i = 0; i < 2; ++i) {
				check_item (*menu, i ? _("Pre Fader") : _("Source Only"), freeze_source_only (r) == !i, [this, r, i] () {
					set_freeze_source_only (r, !i);
					build ();
					queue_draw ();
				});
			}
			menu->popup (1, gtk_get_current_event_time ());
		};
	};

	/* region */
	std::string name;
	if (rs.size () > 1) {
		snprintf (buf, sizeof (buf), _("%d selected"), (int) rs.size ());
		name = buf;
	} else {
		name = r ? r->name () : midi ? _("MIDI") : _("Audio");
	}
	if (header (Main, r ? _("Region:") : _("Region Defaults:"), name, _open_region)) {
		y += 2;
		const double top = y;

		if (header (Sub, _("General"), "", _open_general)) {
			Row& m  = push (Check, 28, _("Mute"), "");
			m.on    = r && r->muted ();
			m.click = [this] () { if (!regions ().empty ()) { _editor.toggle_region_mute (); } };
			Row& l  = push (Check, 28, _("Loop"), "");
			l.on    = r && looped ();
			l.click = [this] () { toggle_loop (); };
			if (!midi) {
				Row& g = push (Number, 28, _("Gain"), "");
				g.unit = "dB";
				g.v    = ar ? rint (accurate_coefficient_to_dB (std::max (1e-6f, ar->scale_amplitude ())) * 10) / 10 : 0;
				g.lo   = -24;
				g.hi   = 18;
				g.set  = [this] (double v) { for_audio (_("Gain"), [v] (std::shared_ptr<AudioRegion> a) { a->set_scale_amplitude (dB_to_coefficient (v)); }); };
				snprintf (buf, sizeof (buf), g.v == rint (g.v) ? "%.0f" : "%.1f", g.v);
				g.value = buf;
				const bool flexed = ar && t && flex_track (t->route ()).on && ar->flex ()->enabled;
				Row&       x      = push (Check, 28, _("Flex"), "");
				x.on              = flexed;
				x.click           = [this, flexed] () { flex_of_regions (!flexed); };
			}
			const int now = r ? transposition (r) : 0;
			Row&      g   = push (Number, 28, _("Transpose"), now > 0 ? string_compose ("+%1", now) : string_compose ("%1", now));
			g.v           = now;
			g.lo          = midi ? -96 : -36;
			g.hi          = midi ? 96 : 36;
			g.set         = [this] (double v) { transpose_to ((int) rint (v)); };
		}
		y += 1;
		if (header (Sub, _("Quantize"), "", _open_quantize)) {
			Row& q  = push (Choice, 28, _("Quantize"), _(quants[_q].name));
			q.click = [this] () { quantize_menu (); };
			Row& s  = push (Number, 28, _("Q-Swing"), "");
			s.unit  = "%";
			s.v     = _swing;
			s.lo    = 50;
			s.hi    = 75;
			s.set   = [this] (double v) { _swing = v; };
			snprintf (buf, sizeof (buf), "%.0f", _swing);
			s.value = buf;
		}
		if (!midi) {
			y += 1;
			if (header (Sub, _("Fades"), "", _open_fades)) {
				const double spb = ar ? (double) std::max<samplecnt_t> (1, ar->position ().distance (timepos_t (ar->position ().beats () + Beats (1, 0))).samples ()) : 1;
				for (int k = 0; k < 2; ++k) {
					Row& f = push (Number, 28, k ? _("Fade Out") : _("Fade In"), "");
					f.unit = "t";
					f.v    = ar ? (k ? ar->fade_out () : ar->fade_in ())->when (false).samples () / spb : 0;
					if (f.v < .05) {
						f.v = 0;
					}
					f.lo  = 0;
					f.hi  = 16;
					f.set = [this, k, spb] (double v) {
						for_audio (k ? _("Fade Out") : _("Fade In"), [k, spb, v] (std::shared_ptr<AudioRegion> a) {
							const samplecnt_t n = std::min<samplecnt_t> (a->length_samples () - 1, std::max<samplecnt_t> (64, v * spb));
							k ? a->set_fade_out_length (n) : a->set_fade_in_length (n);
						});
					};
					snprintf (buf, sizeof (buf), "%.1f", f.v);
					f.value = buf;
				}
			}
		}
		y += 1;
		if (header (Sub, _("Details"), "", _open_details)) {
			push (Fixed, 28, _("Position"), r ? position_text (r->position (), false) : "\u2013");
			push (Fixed, 28, _("Length"), r ? position_text (r->end_position (), true, r->position ()) : "\u2013");
		}
		_boxes.push_back ({ top, y - top });
		y += 8;
	}
	_split = y;
	y += 1;

	/* track */
	const size_t n = _editor.get_selection ().tracks.size ();
	if (n > 1) {
		snprintf (buf, sizeof (buf), _("%d selected"), (int) n);
		name = buf;
	} else {
		name = t ? route_name (t->route ()) : "\u2013";
	}
	if (header (Main, _("Track:"), name, _open_track) && t) {
		y += 2;
		const double top = y;
		Row&         i   = push (IconRow, 28, _("Icon"), route_icon (t->route ()));
		i.click          = [this, t] () { _editor.logic_choose_icon (t->route (), *this); };
		Row& c           = push (ColorRow, 28, _("Color"), "");
		c.click          = [this] () { color_menu (); };
		if (t->is_audio_track ()) {
			freeze (t->route ());
			flex_rows (t->route (), push);
		} else if (t->is_midi_track ()) {
			push (Choice, 28, _("Default Region Type"), _("MIDI"));
			push (Choice, 28, _("MIDI Input"), _("All"));
		} else {
			freeze (t->route ());
		}
		_boxes.push_back ({ top, y - top });
		y += 8;
	}
	y += 1;
	set_design_size (-1, y);
}

void
Sections::poll ()
{
	if (_grab >= 0) {
		return;
	}
	build ();
	std::string s;
	for (auto const& r : _rows) {
		s += r.title + '\t' + r.value + (r.on ? "+" : "-");
	}
	if (RouteTimeAxisView* t = selected_track (_editor)) {
		s += std::to_string (t->route ()->presentation_info ().color ());
	}
	if (s != _shown) {
		_shown = s;
		queue_draw ();
	}
}

void
Sections::paint (cairo_t* cr, double w, double h)
{
	const Color bg = 0x222222ff, box = 0x1a1a1aff;
	fill_rect (cr, 0, 0, w, h, bg);

	for (Box const& b : _boxes) {
		fill_rounded (cr, 8, b.y, w - 17, b.h, 8, box);
	}

	RouteTimeAxisView* t = selected_track (_editor);
	for (size_t i = 0; i < _rows.size (); ++i) {
		Row const&   r  = _rows[i];
		const double yc = r.y + r.h / 2;
		const bool   hv = _hover == (int) i;

		if (r.kind == Main) {
			const double tw = text (cr, r.title, 12, yc, 13, fg_text, Left, 400);
			text (cr, r.value, 12 + tw + 5, yc, 13, fg_dim, Left, 300, w - 14 - 11 - 5 - (12 + tw + 5));
			icon (cr, "derecha", w - 14 - 11, yc - 5.5, 11, 0xbbbbbbff, bg, 0, r.on ? 90 : 0);
			continue;
		}
		if (r.kind == Sub) {
			if (hv) {
				fill_rect (cr, 8, r.y, w - 17, r.h, 0xffffff0a);
			}
			if (i > 0 && _rows[i - 1].kind != Main) {
				fill_rect (cr, 8, r.y - 1, w - 17, 1, 0x2a2a2aff);
			}
			text (cr, r.title, 15, yc, 12, fg_dim, Left, 300);
			icon (cr, "derecha", w - 9 - 10 - 11, yc - 5.5, 11, 0xbbbbbbff, box, 0, r.on ? 90 : 0);
			continue;
		}

		const double right = w - 9 - 8;
		/* narrow: a long name gives way to its value, and then the other way round */
		const double named = text (cr, r.title, 16, yc, 12, fg_text, Left, 300, right - 16 - (r.kind == Choice ? 62 : r.kind == Number ? 66 : 28));
		switch (r.kind) {
		case Check:
			fill_rounded (cr, right - 15, yc - 7.5, 15, 15, 4, r.on ? 0x3b7cf5ff : 0x333333ff);
			if (r.on) {
				icon (cr, "marca", right - 13, yc - 5.5, 11, fg_text, 0x3b7cf5ff, 3.2);
			}
			break;
		case Number: {
			const double uw = r.unit.empty () ? 0 : text_width (" " + r.unit, 12);
			char         buf[32];
			std::string  v = r.value;
			if (_grab == (int) i) {
				snprintf (buf, sizeof (buf), _now == rint (_now) && r.unit != "t" ? "%.0f" : "%.1f", _now);
				v = buf;
			}
			const double bw = std::max (62., 16 + uw + text_width (v, 12));
			if (_grab == (int) i) {
				fill_rounded (cr, right - bw - 1.5, yc - 12, bw + 3, 24, 5.5, 0x3b7cf5ff);
			}
			fill_rounded (cr, right - bw, yc - 10.5, bw, 21, 4, 0x0f0f0fff);
			if (!r.unit.empty ()) {
				text (cr, r.unit, right - 8, yc, 12, fg_dim, Right);
			}
			text (cr, v, right - 8 - uw, yc, 12, fg_text, Right);
			break;
		}
		case Choice: {
			const double room = right - 21 - 16 - named - 6;
			const double tw = std::min (room, text_width (r.value, 12));
			if (hv && r.click) {
				fill_rounded (cr, right - 5 - 11 - 5 - tw - 5, yc - 10.5, tw + 26, 21, 4, 0xffffff18);
			}
			icon (cr, "sube_baja", right - 5 - 11, yc - 5.5, 11, hv && r.click ? 0xffffffff : fg_dim, box);
			text (cr, r.value, right - 5 - 11 - 5, yc, 12, hv && r.click ? 0xffffffff : fg_dim, Right, 300, room);
			break;
		}
		case Fixed:
			text (cr, r.value, right, yc, 12, fg_dim, Right, 300, right - 16 - named - 6, Tabular);
			break;
		case IconRow:
			icon (cr, r.value.c_str (), right - 24, yc - 12, 24, tones ((Color) t->route ()->presentation_info ().color () | 0xff).icon, box);
			break;
		case ColorRow:
			fill_rounded (cr, right - 38, yc - 7.5, 38, 15, 4, tones ((Color) t->route ()->presentation_info ().color () | 0xff).icon);
			break;
		default:
			break;
		}
	}
	fill_rect (cr, 0, _split, w, 1, 0x111111ff);
	fill_rect (cr, 0, h - 1, w, 1, 0x111111ff);
}

Sections::Row const*
Sections::row_at (double y) const
{
	for (auto const& r : _rows) {
		if (y >= r.y && y < r.y + r.h) {
			return &r;
		}
	}
	return 0;
}

bool
Sections::on_button_press_event (GdkEventButton* ev)
{
	const double y = ev->y / scale ();
	Row const*   r = row_at (y);
	if (!r || ev->button != 1) {
		return true;
	}
	const bool can_set = r->set && (!regions ().empty () || r->track || r->title == _("Q-Swing"));
	if (ev->type == GDK_2BUTTON_PRESS && can_set) {
		/* it is typed */
		_grab             = -1;
		Row const   n     = *r; /* rows may be built again meanwhile */
		std::string shown = n.value;
		queue_draw ();
		ask (*this, n.unit.empty () ? n.title : n.title + " (" + n.unit + ")", shown, [this, n] (std::string s) {
			std::replace (s.begin (), s.end (), ',', '.');
			gchar*       end = 0;
			const double v   = g_ascii_strtod (s.c_str (), &end);
			if (end == s.c_str () || !std::isfinite (v)) {
				return; /* this is not a number */
			}
			const double to = std::min (n.hi, std::max (n.lo, v));
			if (to != n.v) {
				n.set (to);
			}
			poll ();
			queue_draw ();
		});
		return true;
	}
	if (ev->type != GDK_BUTTON_PRESS) {
		return true;
	}
	if (r->open) {
		*r->open = !*r->open;
		poll ();
	} else if (r->click) {
		std::function<void ()> f = r->click; /* rows may be built again meanwhile */
		f ();
		poll ();
	} else if (can_set) {
		_grab       = r - &_rows[0];
		_grab_y     = y;
		_grab_value = _now = r->v;
		queue_draw ();
	}
	return true;
}

bool
Sections::on_button_release_event (GdkEventButton*)
{
	if (_grab >= 0) {
		Row const    r = _rows[_grab];
		const double v = _now;
		_grab          = -1;
		if (v != r.v) {
			r.set (v);
		}
		poll ();
		queue_draw ();
	}
	return true;
}

bool
Sections::on_motion_notify_event (GdkEventMotion* ev)
{
	const double y = ev->y / scale ();
	if (_grab >= 0) {
		Row const& r = _rows[_grab];
		_now         = std::min (r.hi, std::max (r.lo, _grab_value + rint ((_grab_y - y) / 4) * r.step));
		queue_draw ();
		return true;
	}
	Row const* r = row_at (y);
	const int  n = r ? r - &_rows[0] : -1;
	if (n != _hover) {
		_hover = n;
		queue_draw ();
		if (r) {
			set_help (r->open ? _("Inspector\nClick to show or hide this section.") : r->title);
		}
	}
	return false;
}

bool
Sections::on_leave_notify_event (GdkEventCrossing*)
{
	_hover = -1;
	queue_draw ();
	return false;
}

/* ---- inspector ---- */

static void
paint_help (cairo_t* cr, double w, double h, std::string const& s)
{
	fill_rect (cr, 0, 0, w, h, 0x222222ff);
	fill_rounded (cr, 8, 8, w - 16, h - 16, 8, 0x1a1a1aff);
	std::string title = _("Quick Help"), body = _("Move the pointer over an item to show its name and function.");
	if (!s.empty ()) {
		const std::string::size_type nl = s.find ('\n');
		title = s.substr (0, nl);
		body  = nl == std::string::npos ? "" : s.substr (nl + 1);
	}
	text (cr, title, 20, 28, 13, fg_text, Left, 400, w - 40);
	/* wrapped by words */
	double      y = 51;
	std::string line, word;
	auto        flush = [&] () {
		if (!line.empty ()) {
			text (cr, line, 20, y, 13, fg_dim);
			y += 17.5;
			line.clear ();
		}
	};
	for (size_t i = 0; i <= body.size (); ++i) {
		if (i < body.size () && body[i] != ' ') {
			word += body[i];
			continue;
		}
		if (!line.empty () && text_width (line + " " + word, 13) > w - 40) {
			flush ();
		}
		line += (line.empty () ? "" : " ") + word;
		word.clear ();
	}
	flush ();
}

Inspector::Inspector (Editor& e)
	: Gtk::Viewport (*Gtk::manage (new Gtk::Adjustment (0, 0, 0)), *Gtk::manage (new Gtk::Adjustment (0, 0, 0))) /* its own ones do not exist yet */
	, _editor (e)
	, _h (0, 0, 0)
	, _v (0, 0, 0)
	, _help (-1, 126, [this] (cairo_t* cr, double w, double h) { paint_help (cr, w, h, _help_text); })
	, _gap (-1, 14, [] (cairo_t* cr, double w, double h) { fill_rect (cr, 0, 0, w, h, 0x222222ff); })
	, _sections (e)
	, _left (Strip::Inspector, true)
	, _right (Strip::Inspector)
{
	set_hadjustment (_h);
	set_vadjustment (_v);
	set_shadow_type (Gtk::SHADOW_NONE);
	set_name ("LogicPanel");
	set_width (UIConfiguration::instance ().get_logic_inspector_width ());
	_channels.pack_start (_left, false, false);
	_channels.pack_start (_right, false, false);
	_box.pack_start (_help, false, false);
	_box.pack_start (_sections, false, false);
	_box.pack_end (_channels, false, false);
	_box.pack_end (_gap, true, true);
	add (_box);
	_box.show_all ();
	_help.set_no_show_all ();
	_help.hide ();
	add_events (Gdk::SCROLL_MASK);
	signal_scroll_event ().connect (sigc::mem_fun (*this, &Inspector::wheel));
	HelpChanged.connect (sigc::mem_fun (*this, &Inspector::show_help));
	_timer = Timers::rapid_connect (sigc::mem_fun (*this, &Inspector::poll));
}

Inspector::~Inspector ()
{
	_timer.disconnect ();
}

void
Inspector::set_width (double w)
{
	_width = std::max (panel_min, std::min (panel_max, rint (w)));
	/* the black line at its right is part of it */
	const double in = _width - 2, half = floor (in / 2);
	set_size_request (px (in), px (100));
	_left.set_panel_width (half);
	_right.set_panel_width (in - half);
}

/** its right edge is dragged there. Beyond the narrowest one, it goes */
bool
Inspector::drag_width (double w)
{
	if (w < panel_min - hide_beyond) {
		ActionManager::uncheck_toggleaction ("Editor/show-editor-mixer");
		return true;
	}
	set_width (w);
	return false;
}

void
Inspector::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
	_left.set_route (std::shared_ptr<Route> ());
	_right.set_route (std::shared_ptr<Route> ());
}

bool
Inspector::wheel (GdkEventScroll* ev)
{
	const double d = ev->direction == GDK_SCROLL_UP ? -60 : ev->direction == GDK_SCROLL_DOWN ? 60 : 0;
	_v.set_value (std::max (0., std::min (_v.get_upper () - _v.get_page_size (), _v.get_value () + d * scale ())));
	return true;
}

void
Inspector::show_help (std::string const& s)
{
	if (s != _help_text) {
		_help_text = s;
		_help.queue_draw ();
	}
}

void
Inspector::poll ()
{
	const bool help = _editor.logic_quick_help_shown ();
	if (help != _help.get_visible ()) {
		help ? _help.show () : _help.hide ();
	}
	if (!_session || _session->deletion_in_progress () || !get_mapped ()) {
		return;
	}
	_sections.poll ();

	RouteTimeAxisView*     t   = selected_track (_editor);
	std::shared_ptr<Route> out = _session->master_out ();
	std::shared_ptr<Route> r   = t ? t->route () : out;
	if (Stacks::kind (Stacks::parent (r)) == Stacks::Summing) {
		out = Stacks::parent (r); /* the track plays through its stack */
	}
	const bool             m   = r == out && out && out->volume_control ();
	_left.set_route (r);
	_right.set_route (out, m);
	Strip::Count n;
	if (r) {
		Strip::count (r, n);
	}
	if (out && !m) {
		Strip::Count o;
		Strip::count (out, o);
		n.fx   = std::max (n.fx, o.fx);
		n.midi = std::max (n.midi, o.midi);
	}
	_left.set_rows (n);
	_right.set_rows (n);
}

/* ---- tabs ---- */

Tabs::Tabs ()
	: Area (-1, 34)
	, _active (0)
	, _hover (-1)
{
}

void
Tabs::set_tabs (std::vector<std::string> const& n, int a)
{
	if (n != _names || a != _active) {
		_names  = n;
		_active = a;
		queue_draw ();
	}
}

std::vector<double>
Tabs::widths () const
{
	std::vector<double> v;
	for (size_t i = 0; i < _names.size (); ++i) {
		v.push_back (std::max (82., text_width (_names[i], 12.5) + 18 + (i ? 1 : 0)));
	}
	return v;
}

int
Tabs::at (double x) const
{
	std::vector<double> v   = widths ();
	double              all = 0;
	for (double d : v) {
		all += d;
	}
	double l = (design_width () - all) / 2;
	for (size_t i = 0; i < v.size (); ++i) {
		if (x >= l && x < l + v[i]) {
			return i;
		}
		l += v[i];
	}
	return -1;
}

void
Tabs::paint (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x222222ff);
	fill_rect (cr, 0, 0, w, 1, 0x0a0a0aff);
	fill_rect (cr, 0, h - 1, w, 1, 0x1a1a1aff);
	std::vector<double> v   = widths ();
	double              all = 0;
	for (double d : v) {
		all += d;
	}
	double       l = (w - all) / 2;
	const double y = 6;
	cairo_save (cr);
	rounded (cr, l, y, all, 22, 5);
	cairo_clip (cr);
	fill_rect (cr, l, y, all, 22, 0x2f2f2fff);
	fill_rect (cr, l, y, all, 1, 0x383838ff);
	for (size_t i = 0; i < v.size (); ++i) {
		const bool on = _active == (int) i, hv = _hover == (int) i;
		if (on || hv) {
			fill_rect (cr, l, y, v[i], 22, on ? (hv ? 0x0a6dbbff : 0x025ca1ff) : 0x3d3d3dff);
		}
		if (i) {
			fill_rect (cr, l, y, 1, 22, 0x242424ff);
		}
		text (cr, _names[i], l + v[i] / 2, y + 11, 12.5, on ? 0xffffffff : fg_text, Center);
		l += v[i];
	}
	cairo_restore (cr);
}

bool
Tabs::on_button_press_event (GdkEventButton* ev)
{
	const int n = at (ev->x / scale ());
	if (ev->button == 1 && ev->type == GDK_BUTTON_PRESS && n >= 0) {
		Chosen (n); /* EMIT SIGNAL */
	}
	return true;
}

bool
Tabs::on_motion_notify_event (GdkEventMotion* ev)
{
	const int n = at (ev->x / scale ());
	if (n != _hover) {
		_hover = n;
		queue_draw ();
	}
	return false;
}

bool
Tabs::on_leave_notify_event (GdkEventCrossing*)
{
	_hover = -1;
	queue_draw ();
	return false;
}

} // namespace Logic
