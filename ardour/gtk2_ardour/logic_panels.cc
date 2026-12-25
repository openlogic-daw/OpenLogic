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
#include "ardour/route.h"
#include "ardour/session.h"
#include "ardour/tempo.h"
#include "ardour/transpose.h"

#include "audio_region_view.h"
#include "editor.h"
#include "logic_menus.h"
#include "logic_stacks.h"
#include "logic_panels.h"
#include "midi_region_view.h"
#include "region_selection.h"
#include "route_time_axis.h"
#include "selection.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

static const Color fg_text = 0xecececff;
static const Color fg_dim  = 0xa3a3a3ff;
static const double panel_w = 235;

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
	: Area (panel_w, 300)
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

/** the copies that follow a region without a gap */
static std::vector<std::shared_ptr<Region> >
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
			if (o != r && o->position ().distance (at).abs ().samples () < 8 && o->size_equivalent (r) && o->source_equivalent (r) && std::find (v.begin (), v.end (), o) == v.end ()) {
				v.push_back (o);
				at    = o->end_position ();
				found = true;
				break;
			}
		}
	}
	return v;
}

bool
Sections::looped () const
{
	return !regions ().empty () && !copies_after (regions ().front ()->region ()).empty ();
}

void
Sections::toggle_loop ()
{
	if (regions ().empty ()) {
		return;
	}
	const bool                            on = looped ();
	std::vector<std::shared_ptr<Region> > rs;
	for (auto const& v : regions ()) {
		rs.push_back (v->region ());
	}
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
				pl->duplicate (r, at, times);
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
			} else {
				Row& g  = push (Number, 28, _("Transpose"), "0");
				g.lo    = -24;
				g.hi    = 24;
				g.set   = [this] (double v) {
					if (v != 0) {
						Transpose op ((int) v);
						_editor.apply_midi_note_edit_op_no_selection (op, _editor.midiviews_from_region_selection (regions ()));
					}
				};
			}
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
			push (Choice, 28, _("Freeze Mode"), _("Source Only"));
			push (Choice, 28, _("Flex Mode"), _("Off"));
		} else if (t->is_midi_track ()) {
			push (Choice, 28, _("Default Region Type"), _("MIDI"));
			push (Choice, 28, _("MIDI Input"), _("All"));
		} else {
			push (Choice, 28, _("Freeze Mode"), _("Pre Fader"));
		}
		_boxes.push_back ({ top, y - top });
		y += 8;
	}
	y += 1;
	set_design_size (panel_w, y);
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

		text (cr, r.title, 16, yc, 12, fg_text);
		const double right = w - 9 - 8;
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
			const double tw = text_width (r.value, 12);
			if (hv && r.click) {
				fill_rounded (cr, right - 5 - 11 - 5 - tw - 5, yc - 10.5, tw + 26, 21, 4, 0xffffff18);
			}
			icon (cr, "sube_baja", right - 5 - 11, yc - 5.5, 11, hv && r.click ? 0xffffffff : fg_dim, box);
			text (cr, r.value, right - 5 - 11 - 5, yc, 12, hv && r.click ? 0xffffffff : fg_dim, Right);
			break;
		}
		case Fixed:
			text (cr, r.value, right, yc, 12, fg_dim, Right, 300, 0, Tabular);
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
	if (!r || ev->button != 1 || ev->type != GDK_BUTTON_PRESS) {
		return true;
	}
	if (r->open) {
		*r->open = !*r->open;
		poll ();
	} else if (r->click) {
		std::function<void ()> f = r->click; /* rows may be built again meanwhile */
		f ();
		poll ();
	} else if (r->set && (!regions ().empty () || r->title == _("Q-Swing"))) {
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
		_now         = std::min (r.hi, std::max (r.lo, _grab_value + rint ((_grab_y - y) / 4)));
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
	, _help (panel_w, 126, [this] (cairo_t* cr, double w, double h) { paint_help (cr, w, h, _help_text); })
	, _gap (panel_w, 14, [] (cairo_t* cr, double w, double h) { fill_rect (cr, 0, 0, w, h, 0x222222ff); })
	, _sections (e)
	, _left (Strip::Inspector, true)
	, _right (Strip::Inspector)
{
	set_hadjustment (_h);
	set_vadjustment (_v);
	set_shadow_type (Gtk::SHADOW_NONE);
	set_name ("LogicPanel");
	set_size_request (px (panel_w), px (100));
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
	int fx = 2, sends = 1;
	if (r) {
		Strip::count (r, fx, sends);
	}
	if (out && !m) {
		int none = 1;
		Strip::count (out, fx, none);
	}
	_left.set_rows (fx, sends);
	_right.set_rows (fx, sends);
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

/* ---- editors ---- */

EditorsPanel::EditorsPanel (Editor& e)
	: _editor (e)
	, _info (-1, 40, sigc::mem_fun (*this, &EditorsPanel::paint_info))
	, _wave (-1, 100, sigc::mem_fun (*this, &EditorsPanel::paint_wave))
	, _empty (-1, 100, sigc::mem_fun (*this, &EditorsPanel::paint_empty))
	, _roll (e)
	, _steps (e)
	, _score (e)
	, _tempo (e)
	, _mode (Empty)
	, _page (Roll)
	, _state (0)
	, _head (-1)
{
	_wave.signal_button_press_event ().connect (sigc::mem_fun (*this, &EditorsPanel::wave_press), false);
	pack_start (_tabs, false, false);
	pack_start (_info, false, false);
	pack_start (_wave, true, true);
	pack_start (_empty, true, true);
	Gtk::Widget* const all[] = { &_roll, &_steps, &_score, &_tempo };
	for (Gtk::Widget* w : all) {
		pack_start (*w, true, true);
		w->set_no_show_all ();
	}
	_tabs.Chosen.connect ([this] (int i) { show_page (pages ()[i]); });
	_roll.ToPattern.connect (sigc::mem_fun (*this, &EditorsPanel::to_pattern));
	_roll.grid ().Created.connect ([this] (std::shared_ptr<MidiRegion> r, std::shared_ptr<MidiTrack> t) { show_midi (r, t); });
	_tabs.set_no_show_all ();
	_info.set_no_show_all ();
	_wave.set_no_show_all ();
	_empty.set_no_show_all ();
	_empty.show ();
	_timer = Timers::super_rapid_connect (sigc::mem_fun (*this, &EditorsPanel::poll));
}

EditorsPanel::~EditorsPanel ()
{
	_timer.disconnect ();
}

void
EditorsPanel::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
	show_mode (Empty);
	_region.reset ();
	_state = 0;
	_roll.set_region (std::shared_ptr<MidiRegion> (), std::shared_ptr<MidiTrack> ());
	_steps.set_region (std::shared_ptr<MidiRegion> (), std::shared_ptr<MidiTrack> ());
	_score.set_region (std::shared_ptr<MidiRegion> (), std::shared_ptr<MidiTrack> ());
	_tempo.set_region (std::shared_ptr<Region> ());
}

std::vector<EditorsPanel::Page>
EditorsPanel::pages () const
{
	switch (_mode) {
		case Midi:
			if (_region.expired ()) {
				return { Roll }; /* a track without regions */
			}
			return { Roll, Notation, Steps, Tempo };
		case Pattern:
			return { Steps, Roll, Notation };
		default:
			break;
	}
	return { Wave, Tempo };
}

void
EditorsPanel::show_mode (Mode m, int page)
{
	const bool same = m == _mode;
	_mode           = m;
	if (m == Empty) {
		_empty.show ();
		Gtk::Widget* const all[] = { &_tabs, &_info, &_wave, &_roll, &_steps, &_score, &_tempo };
		for (Gtk::Widget* w : all) {
			w->hide ();
		}
		return;
	}
	_empty.hide ();
	_tabs.show ();
	/* stays in the same tab for the next region */
	const std::vector<Page> p = pages ();
	show_page (page >= 0 ? (Page) page : same && std::find (p.begin (), p.end (), _page) != p.end () ? _page : p[0]);
}

void
EditorsPanel::show_page (Page page)
{
	static char const* const names[] = { N_("Piano Roll"), N_("Step Sequencer"), N_("Score"), N_("Smart Tempo"), N_("Track") };
	std::vector<std::string> tabs;
	int                      on = 0;
	for (Page p : pages ()) {
		if (p == page) {
			on = tabs.size ();
		}
		tabs.push_back (_(names[p]));
	}
	_page = page;
	_tabs.set_tabs (tabs, on);
	auto show = [] (Gtk::Widget& w, bool yn) { yn ? w.show () : w.hide (); };
	show (_roll, page == Roll);
	show (_steps, page == Steps);
	show (_score, page == Notation);
	show (_tempo, page == Tempo);
	show (_info, page == Wave);
	show (_wave, page == Wave);
}

/** the region repeats its steps from now on */
void
EditorsPanel::to_pattern ()
{
	std::shared_ptr<MidiRegion> r = std::dynamic_pointer_cast<MidiRegion> (_region.lock ());
	if (r) {
		StepGrid::set_pattern (r, true);
		_region.reset ();
		_page = Steps;
	}
}

/** @p r may be null: the first note makes the region */
void
EditorsPanel::show_midi (std::shared_ptr<MidiRegion> r, std::shared_ptr<MidiTrack> t)
{
	_region = r;
	_track  = t;
	_state  = 0;
	_peaks.clear ();
	_roll.set_region (r, t);
	_steps.set_region (r, t);
	_score.set_region (r, t);
	_tempo.set_region (r);
	show_mode (r && StepGrid::is_pattern (r) ? Pattern : Midi);
}

void
EditorsPanel::poll ()
{
	if (!_session || _session->deletion_in_progress () || !get_mapped ()) {
		return;
	}

	RegionSelection const&  rs = _editor.get_selection ().regions;
	std::shared_ptr<Region> r  = _region.lock ();
	RegionView*             rv = 0;
	if (!rs.empty ()) {
		rv = rs.back ();
	}
	if (r) {
		std::shared_ptr<Playlist> const pl = r->playlist ();
		std::shared_ptr<RegionList> const all = pl ? pl->region_list () : std::shared_ptr<RegionList> ();
		if (!all || std::find (all->begin (), all->end (), r) == all->end ()) {
			/* it was deleted, or its creation was undone */
			r.reset ();
			_region.reset ();
			_track.reset ();
		}
	}

	if (rv && rv->region () != r) {
		r       = rv->region ();
		_region = r;
		_state  = 0;
		_peaks.clear ();
		if (MidiRegionView* m = dynamic_cast<MidiRegionView*> (rv)) {
			std::shared_ptr<MidiTrack>  mt = std::dynamic_pointer_cast<MidiTrack> (m->midi_view ()->track ());
			std::shared_ptr<MidiRegion> mr = std::dynamic_pointer_cast<MidiRegion> (r);
			if (mt && mr) {
				show_midi (mr, mt);
			}
		} else {
			_track.reset ();
			_tempo.set_region (r);
			show_mode (Audio);
		}
	} else if (!rv) {
		/* no region is selected: the MIDI track that is, with the region at the
		 * playhead or the first one. If there is none, an empty Piano Roll */
		RouteTimeAxisView* const   v = _editor.get_selection ().tracks.empty () ? 0 : selected_track (_editor);
		std::shared_ptr<MidiTrack> t = v ? std::dynamic_pointer_cast<MidiTrack> (v->route ()) : std::shared_ptr<MidiTrack> ();
		if (t && t->playlist () && (!r || t != _track.lock ())) {
			std::shared_ptr<MidiRegion> m;
			const timepos_t             now (_session->transport_sample ());
			for (auto const& i : held (t->playlist ()->region_list ())) {
				std::shared_ptr<MidiRegion> k = std::dynamic_pointer_cast<MidiRegion> (i);
				if (k && (!m || k->covers (now) || (!m->covers (now) && k->position () < m->position ()))) {
					m = k;
				}
			}
			if (_mode == Empty || _mode == Audio || t != _track.lock () || m != r) {
				show_midi (m, t);
			}
		} else if (!t && !r && _mode != Empty) {
			show_mode (Empty);
		}
	}

	if (_mode != Empty) {
		switch (_page) {
			case Roll:
				_roll.poll ();
				break;
			case Steps:
				_steps.poll ();
				break;
			case Notation:
				_score.poll ();
				break;
			case Tempo:
				_tempo.poll ();
				break;
			case Wave:
				break;
		}
	}

	if (_mode == Audio && _page == Wave && r) {
		size_t h = 0;
		mix (h, r->name ());
		mix (h, r->start ().samples ());
		mix (h, r->position ().samples ());
		mix (h, r->length_samples ());
		if (rv) {
			mix (h, rv->get_time_axis_view ().color ().gobj ()->red);
		}
		if (h != _state) {
			_state = h;
			_peaks.clear ();
			_info.queue_draw ();
			_wave.queue_draw ();
		}
		const double u = (double) (_session->transport_sample () - r->position ().samples ()) / std::max<samplecnt_t> (1, r->length_samples ());
		const int    x = u < 0 || u > 1 ? -1 : (int) rint (u * (_wave.design_width () - 24));
		if (x != _head) {
			_head = x;
			_wave.queue_draw ();
		}
	}
}

void
EditorsPanel::paint_info (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x222222ff);
	std::shared_ptr<Region> r = _region.lock ();
	if (r) {
		const double tw = text (cr, r->name (), 12, h / 2, 13, 0xbbbbbbff, Left, 400);
		text (cr, " \u00b7 " + position_text (r->end_position (), true, r->position ()), 12 + tw, h / 2, 13, 0xbbbbbbff);
	}
}

void
EditorsPanel::paint_empty (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x222222ff);
	fill_rect (cr, 0, 0, w, 1, 0x0a0a0aff);
	icon (cr, "lapiz", w / 2 - 17, h / 2 - 32, 34, 0x7d7d7dff);
	text (cr, _("Select an instrument track, or double-click a region to edit it here"), w / 2, h / 2 + 24, 14, 0x7d7d7dff, Center);
}

void
EditorsPanel::paint_wave (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x222222ff);
	std::shared_ptr<AudioRegion> r = std::dynamic_pointer_cast<AudioRegion> (_region.lock ());
	if (!r || w < 40 || h < 40) {
		return;
	}
	RegionSelection const& rs = _editor.get_selection ().regions;
	static Color           last = 0x3063a1ff;
	if (!rs.empty ()) {
		if (RouteTimeAxisView* t = dynamic_cast<RouteTimeAxisView*> (&rs.back ()->get_time_axis_view ())) {
			last = (Color) t->route ()->presentation_info ().color () | 0xff;
		}
	}
	const Tones t = tones (last);
	auto        c = [&] (int s) { return (Color) (((t.body >> s) & 0xff) * .55 + 0x11 * .45) << s; };

	const double x0 = 12, y0 = 12, ww = w - 24, hh = h - 24;
	cairo_save (cr);
	rounded (cr, x0, y0, ww, hh, 6);
	cairo_clip (cr);
	fill_rect (cr, x0, y0, ww, hh, c (24) | c (16) | c (8) | 0xff);

	const int      n     = std::max (1, (int) floor (ww * scale ()));
	const uint32_t chans = std::max<uint32_t> (1, r->n_channels ());
	if (_peaks.size () != chans || _peaks[0].size () != (size_t) n * 2) {
		_peaks.assign (chans, std::vector<float> (n * 2, 0.f));
		const double           spp = (double) r->length_samples () / n;
		std::vector<PeakData>  p (n);
		for (uint32_t k = 0; k < chans; ++k) {
			const samplecnt_t got = r->read_peaks (&p[0], n, 0, r->length_samples (), k, spp);
			for (samplecnt_t i = 0; i < std::min<samplecnt_t> (got, n); ++i) {
				_peaks[k][2 * i]     = p[i].min;
				_peaks[k][2 * i + 1] = p[i].max;
			}
		}
	}
	const double lane = hh / chans, g = r->scale_amplitude ();
	set_color (cr, t.content);
	for (uint32_t k = 0; k < chans; ++k) {
		const double mid = y0 + lane * (k + .5), amp = lane * .46;
		auto         v   = [&] (float s) { return std::min (1., std::max (-1., s * g)) * amp; };
		for (int i = 0; i < n; ++i) {
			const double x = x0 + i / scale ();
			i ? cairo_line_to (cr, x, mid - v (_peaks[k][2 * i + 1]) - .4) : cairo_move_to (cr, x, mid - v (_peaks[k][1]) - .4);
		}
		for (int i = n - 1; i >= 0; --i) {
			cairo_line_to (cr, x0 + i / scale (), mid - v (_peaks[k][2 * i]) + .4);
		}
		cairo_close_path (cr);
		cairo_fill (cr);
	}
	if (_head >= 0) {
		fill_rect (cr, x0 + _head, y0, 1, hh, 0xe8e8e8ff);
	}
	cairo_restore (cr);
}

bool
EditorsPanel::wave_press (GdkEventButton* ev)
{
	std::shared_ptr<Region> r = _region.lock ();
	if (r && _session && ev->button == 1) {
		const double u = (ev->x / scale () - 12) / std::max (1., _wave.design_width () - 24);
		_session->request_locate (r->position ().samples () + (samplepos_t) (std::min (1., std::max (0., u)) * r->length_samples ()));
	}
	return true;
}

/* ---- Smart Controls ---- */

class SmartControls::Knobs : public Area
{
public:
	Knobs (Editor& e) : Area (-1, 100), _editor (e), _hover (-1), _grab (-1), _grab_y (0), _grab_value (0), _state (0) {}

	void poll ()
	{
		if (_grab < 0) {
			_controls.clear ();
			RouteTimeAxisView* t = selected_track (_editor);
			if (t) {
				collect (t->route ());
			}
		}
		size_t h = 0;
		if (RouteTimeAxisView* t = selected_track (_editor)) {
			mix (h, route_name (t->route ()));
			mix (h, route_icon (t->route ()));
			mix (h, t->route ()->presentation_info ().color ());
		}
		for (auto const& c : _controls) {
			mix (h, c.name);
			mix (h, rint (value (c) * 1000));
		}
		if (h != _state) {
			_state = h;
			queue_draw ();
		}
	}

	void reset ()
	{
		_controls.clear ();
		_grab = -1;
	}

protected:
	struct Control {
		std::string                        name;
		std::shared_ptr<AutomationControl> c;
	};

	static double value (Control const& c) { return std::min (1., std::max (0., c.c->internal_to_interface (c.c->get_value ()))); }

	/** the first eight continuous parameters of the instrument, or else of the first effect */
	void collect (std::shared_ptr<Route> r)
	{
		std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (r->the_instrument ());
		if (!pi) {
			pi = std::dynamic_pointer_cast<PluginInsert> (r->nth_plugin (0));
		}
		if (!pi) {
			return;
		}
		for (auto const& p : pi->what_can_be_automated ()) {
			if (p.type () != PluginAutomation) {
				continue;
			}
			std::shared_ptr<AutomationControl> c = pi->automation_control (p, true);
			if (c && !c->desc ().toggled && !c->desc ().enumeration) {
				_controls.push_back ({ c->desc ().label.empty () ? pi->describe_parameter (p) : c->desc ().label, c });
			}
			if (_controls.size () == 8) {
				break;
			}
		}
	}

	/* a tray with columns of 104 and a gap of 10 */
	static constexpr double col = 104, gap = 10, tray_h = 26 + 58 + 7 + 16 + 7 + 16 + 26;

	double tray_w () const { return _controls.size () * (col + gap) - gap + 36; }
	double top () const { return (design_height () - (38 + 26 + tray_h)) / 2; }
	double knob_x (int i) const { return (design_width () - tray_w ()) / 2 + 18 + i * (col + gap) + (col - 58) / 2; }
	double knob_y () const { return top () + 38 + 26 + 26; }

	int at (double x, double y) const
	{
		for (size_t i = 0; i < _controls.size (); ++i) {
			if (hypot (x - knob_x (i) - 29, y - knob_y () - 29) < 30) {
				return i;
			}
		}
		return -1;
	}

	void paint (cairo_t* cr, double w, double h)
	{
		RouteTimeAxisView* t = selected_track (_editor);
		const Tones        c = tones (t ? (Color) t->route ()->presentation_info ().color () | 0xff : 0x3063a1ff);

		/* light of the track's colour from above */
		fill_rect (cr, 0, 0, w, h, 0x171717ff);
		cairo_save (cr);
		cairo_translate (cr, w / 2, -.2 * h);
		cairo_scale (cr, .9 * w, 1.3 * h);
		cairo_pattern_t* p = cairo_pattern_create_radial (0, 0, 0, 0, 0, 1);
		auto             m = [&] (int s) { return (((c.body >> s) & 0xff) * .34 + 0x1b * .66) / 255.; };
		cairo_pattern_add_color_stop_rgb (p, 0, m (24), m (16), m (8));
		cairo_pattern_add_color_stop_rgb (p, 1, 0x17 / 255., 0x17 / 255., 0x17 / 255.);
		cairo_set_source (cr, p);
		cairo_paint (cr);
		cairo_pattern_destroy (p);
		cairo_restore (cr);

		if (!t) {
			return;
		}
		const std::string name = route_name (t->route ());
		const double      nw   = text_width (name, 17, 400), x = (w - 50 - nw) / 2, y = top ();
		icon (cr, route_icon (t->route ()).c_str (), x, y, 38, c.icon, 0x222222ff);
		text (cr, name, x + 50, y + 19, 17, fg_text, Left, 400);

		if (_controls.empty ()) {
			text (cr, _("Insert a plug-in to control it here"), w / 2, y + 38 + 26 + tray_h / 2, 14, 0x7d7d7dff, Center);
			return;
		}
		const double tw = tray_w (), tx = (w - tw) / 2, ty = y + 64;
		fill_rounded (cr, tx - 1, ty - 1, tw + 2, tray_h + 2, 15, 0x00000066);
		fill_rounded (cr, tx, ty, tw, tray_h, 14, 0x00000044);
		fill_rect (cr, tx + 14, ty, tw - 28, 1, 0xffffff14);
		for (size_t i = 0; i < _controls.size (); ++i) {
			const double v  = value (_controls[i]);
			const double cx = knob_x (i) + 29;
			char         buf[8];
			snprintf (buf, sizeof (buf), "%d", (int) rint (v * 127));
			knob (cr, knob_x (i), knob_y (), 58, v, false, _hover == (int) i || _grab == (int) i);
			text (cr, buf, cx, knob_y () + 58 + 7 + 8, 13, fg_text, Center, 400, 0, Tabular);
			text (cr, _controls[i].name, cx, knob_y () + 58 + 7 + 16 + 7 + 8, 12, 0xbbbbbbff, Center, 300, col);
		}
	}

	bool on_button_press_event (GdkEventButton* ev)
	{
		const int i = at (ev->x / scale (), ev->y / scale ());
		if (i < 0 || ev->button != 1) {
			return true;
		}
		std::shared_ptr<AutomationControl> c = _controls[i].c;
		if (ev->type == GDK_2BUTTON_PRESS) {
			_grab = -1;
			c->set_value (c->normal (), Controllable::NoGroup);
		} else if (ev->type == GDK_BUTTON_PRESS) {
			_grab       = i;
			_grab_y     = ev->y / scale ();
			_grab_value = value (_controls[i]);
			c->start_touch (timepos_t (c->session ().transport_sample ()));
		}
		return true;
	}

	bool on_button_release_event (GdkEventButton*)
	{
		if (_grab >= 0 && _grab < (int) _controls.size ()) {
			std::shared_ptr<AutomationControl> c = _controls[_grab].c;
			c->stop_touch (timepos_t (c->session ().transport_sample ()));
		}
		_grab = -1;
		return true;
	}

	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		const double y = ev->y / scale ();
		if (_grab >= 0 && _grab < (int) _controls.size ()) {
			std::shared_ptr<AutomationControl> c = _controls[_grab].c;
			const double v = std::min (1., std::max (0., _grab_value + (_grab_y - y) * .8 / 127 * (ev->state & GDK_SHIFT_MASK ? .15 : 1)));
			c->set_value (c->interface_to_internal (v), Controllable::NoGroup);
			return true;
		}
		const int n = at (ev->x / scale (), y);
		if (n != _hover) {
			_hover = n;
			queue_draw ();
		}
		return false;
	}

private:
	Editor&              _editor;
	std::vector<Control> _controls;
	int                  _hover, _grab;
	double               _grab_y, _grab_value;
	size_t               _state;
};

SmartControls::SmartControls (Editor& e)
	: _editor (e)
	, _knobs (new Knobs (e))
{
	_tabs.set_tabs ({ _("Controls"), _("Channel EQ") }, 0);
	_tabs.Chosen.connect ([this] (int i) {
		if (i == 1) {
			_tabs.set_tabs ({ _("Controls"), _("Channel EQ") }, 0);
			for (auto const& t : _editor.get_selection ().tracks) {
				if (RouteTimeAxisView* v = dynamic_cast<RouteTimeAxisView*> (t)) {
					Strip::open_channel_eq (v->route ());
					return;
				}
			}
		}
	});
	pack_start (_tabs, false, false);
	pack_start (*Gtk::manage (_knobs), true, true);
	_tabs.show ();
	_knobs->show ();
	_timer = Timers::super_rapid_connect ([this] () {
		if (_session && !_session->deletion_in_progress () && get_mapped ()) {
			_knobs->poll ();
		}
	});
}

SmartControls::~SmartControls ()
{
	_timer.disconnect ();
}

void
SmartControls::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
	_knobs->reset ();
}

} // namespace Logic
