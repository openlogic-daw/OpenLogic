/*
 * OpenLogic - track headers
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
#include "logic_flex.h"
#include "logic_menu.h"
#include "logic_stacks.h"
#include "logic_strip.h"
#include "logic_takes.h"
#include "logic_region.h"
#include "logic_tracks.h"
#include "route_time_axis.h"
#include "selection.h"
#include "streamview.h"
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

Header::Header (RouteTimeAxisView& v)
	: Area (HeaderWidth, 20)
	, _view (v)
	, _hover (Nothing)
	, _grab (Nothing)
	, _grab_x (0)
	, _grab_value (0)
	, _number (0)
	, _level (0)
	, _state (0)
	, _inside (false)
	, _has_takes (false)
	, _restored (false)
	, _lane (0)
{
	set_background (0x222222ff); // painted in memory: they move with the tracks
	set_size_request (px (HeaderWidth), -1);
	_timer       = Timers::super_rapid_connect (sigc::mem_fun (*this, &Header::update));
	_meter_timer = Timers::smooth_connect (sigc::mem_fun (*this, &Header::update_meter));
}

Header::~Header ()
{
	_timer.disconnect ();
	_meter_timer.disconnect ();
}

/** with the letter of its alternative, if the track has several */
static std::string
header_title (RouteTimeAxisView const& v)
{
	const std::string n = route_name (v.route ());
	if (!HeaderConfig::get ().alternatives || !v.is_track () || !v.track ()->playlist () || Takes::alternatives (v.track ()).size () < 2) {
		return n;
	}
	return n + " | " + Takes::alternative_name (v.track (), v.track ()->playlist ());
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
	if (c->parameter ().type () == GainAutomation && v.route () && trim_mode (v.route ())) {
		return _("Trim");
	}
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

static const double NumberWidth = 20;

/** the first track that is seen of its stack */
static bool
first_inside (std::shared_ptr<Route> r)
{
	std::shared_ptr<Route> p = Stacks::parent (r);
	return p && Stacks::children (p).front () == r;
}

Header::Layout
Header::layout (double w, double h) const
{
	/* the grid of the mock-up: number, arrow, icon, buttons, rest */
	Layout     l;
	const bool min  = h < 32;
	const bool au   = _auto && !min;
	const bool fx   = _flex && !min && !au;
	const bool menu = fx && h >= 66;
	/* places measured in Logic at 1920 x 1080 */
	const bool tall = h >= 150 && !au && !fx;
	const bool two  = tall || au || fx || h >= 54;
	const double in = w - 1; /* border */
	const Box  none = { 0, 0, 0, 0 };

	l.volume = l.pan = l.track = l.mode = l.param = l.flex = l.flex_mode = l.freeze = l.alternatives = none;
	l.number         = { 0, 0, NumberWidth, h };
	l.text_size      = min ? 11.5 : 13;

	const double bx = 71, bh = min ? 15 : 20, right = in - 11;
	double       by;
	l.arrow     = { NumberWidth, (h - 1 - 22) / 2, 14, 22 };
	l.icon      = { 32, 0, 28, h - 1 };
	l.icon_size = min ? 16 : 28;
	if (min) {
		by = (h - 1 - bh) / 2;
	} else if (tall) {
		l.arrow.y   = 1;
		l.icon_size = std::min (h - 92, 120.);
		l.icon      = { NumberWidth, 54, in - NumberWidth, h - 58 };
		by          = 26;
	} else {
		by = au || menu ? floor ((h - 1 - 24) / 2) + 2 : two ? floor (h * .5) + 2 : floor ((h - 1 - bh) / 2);
	}
	l.mute  = { bx, by, 20, bh };
	l.solo  = { bx + 20, by, 20, bh };
	l.rec   = { bx + 47, by, 20, bh };
	l.input = { bx + 67, by, 20, bh };

	/* only audio tracks: the engine cannot freeze an instrument */
	const double fz = HeaderConfig::get ().freeze && _view.is_audio_track () ? 26 : 0;
	if (fz) {
		l.freeze = { bx + 93, by, 20, bh };
	}

	const double x = bx + 94 + fz; /* what comes after the buttons */
	if (!two) {
		/* a small volume, of which there is little more than its knob */
		l.volume = { right - 40, (h - 1 - (min ? 15 : 19)) / 2, 40, min ? 15. : 19. };
		l.name   = { x + 3, 0, l.volume.x - 6 - x - 3, h - 1 };
	} else {
		const double ny = tall ? 3 : std::max (0., floor (h * .5) - 21);
		l.name          = { bx - 1, ny, right - bx, 19 };
		l.pan           = { right - 25, by - 2, 24, 24 };
		l.volume        = { x, by + .5, l.pan.x - 8 - x, 19 };
		if (au) {
			const double r = (h - 1 - 24) / 2;
			l.name   = { bx - 1, floor ((r - 17) / 2), right - bx, 17 };
			l.track  = { x - 1, by, text_width (_("Track"), 12.5) + 14, 20 };
			l.volume = { l.track.x + l.track.w + 6, by + .5, l.pan.x - 8 - l.track.x - l.track.w - 6, 19 };
			const double ay = floor (h - 1 - r + (r - 17) / 2);
			l.mode   = { bx, ay, text_width (curve_state (_view), 12) + 18, 17 };
			l.param  = { bx + l.mode.w + 9, ay, right - 66 - bx - l.mode.w - 9, 17 };
		}
		if (fx) {
			const double r = (h - 1 - 24) / 2;
			l.flex   = { x - 1, by, 24, 20 };
			l.volume = { x + 29, by + .5, l.pan.x - 8 - x - 29, 19 };
			if (menu) {
				l.name      = { bx - 1, floor ((r - 17) / 2), right - bx, 17 };
				l.flex_mode = { bx, floor (h - 1 - r + (r - 17) / 2), std::min (190., right - bx), 17 };
			}
		}
	}
	if (!HeaderConfig::get ().volume) {
		l.volume = none;
	}
	if (!HeaderConfig::get ().record || !_view.is_track ()) {
		l.rec = l.input = none;
	}
	if (HeaderConfig::get ().alternatives && _view.is_track () && l.name.w > 40) {
		l.name.w -= 18;
		/* right after the name */
		l.alternatives = { l.name.x + std::min (l.name.w, text_width (header_title (_view), l.text_size)) + 2, l.name.y + l.name.h / 2 - 9, 16, 18 };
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
	if (l.flex.has (x, y)) { return Flex; }
	if (l.flex_mode.has (x, y)) { return FlexMode; }
	if (l.freeze.has (x, y)) { return Freeze; }
	if (l.alternatives.has (x, y)) { return Alternatives; }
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

void
Header::update_meter ()
{
	std::shared_ptr<Route> r = _view.route ();
	if (!r || !get_mapped ()) {
		_level = 0; /* it does not fall from an old level when it is seen again */
		return;
	}
	double db = -200;
	for (uint32_t i = 0; i < r->peak_meter ()->input_streams ().n_total (); ++i) {
		db = std::max<double> (db, meter_db (r, i));
	}
	const double          s      = scale ();
	const Gtk::Allocation a      = get_allocation ();
	const double          before = _level;
	_level = std::max (std::min (1., std::max (0., (db + 60) / 60)), _level - meter_fall () / 60 * _clock.lap ());
	if (_level == before) {
		return;
	}
	const Box v = layout (a.get_width () / s, a.get_height () / s).volume;
	if (v.w > 0 && (int) (_level * v.w * s) != (int) (before * v.w * s)) {
		/* only the meter, not the whole header */
		const bool own = get_visible_window ();
		queue_draw_area ((own ? 0 : a.get_x ()) + (int) floor (v.x * s) - 2, (own ? 0 : a.get_y ()) + (int) floor (v.y * s) - 2, (int) ceil (v.w * s) + 4, (int) ceil (v.h * s) + 4);
	}
}

/** its number: which one it is, without those that have been hidden */
int
Header::place () const
{
	int n = 0;
	for (auto const& t : _view._editor.get_track_views ()) {
		RouteTimeAxisView* v = dynamic_cast<RouteTimeAxisView*> (t);
		if (!v || (t->hidden () && !Stacks::folded (v->route ()))) {
			continue; /* those of a closed stack keep their numbers */
		}
		++n;
		if (t == &_view) {
			break;
		}
	}
	return n;
}

void
Header::update ()
{
	std::shared_ptr<Route> r = _view.route ();
	if (!r || !get_mapped ()) {
		return;
	}

	const Stacks::Kind stack = Stacks::kind (r);
	if (stack != Stacks::None && !Stacks::lead (r) && !_lane) {
		_lane = new StackLane (_view.canvas_display (), _view);
	} else if (stack == Stacks::None && _lane) {
		delete _lane;
		_lane = 0;
	}

	if (_slow ()) {
		if (_lane) {
			_lane->poll ();
		}
		_has_takes = _view.is_track () && (_view.logic_takes_shown () || !Takes::of (_view.track ()).empty ());
		if (!_restored) {
			_restored = true;
			_view.logic_restore_takes ();
		}
		_view.logic_poll_takes ();
		_number = place ();
		_first  = first_inside (r);
	}

	if (_view.view ()) {
		if (Lane* l = dynamic_cast<Lane*> (_view.view ()->logic_lane ())) {
			std::shared_ptr<Route> const p = Stacks::kind (r) != Stacks::None && Stacks::open (r) ? r : Stacks::parent (r);
			l->set_stack (p ? (uint32_t) p->presentation_info ().color () | 0xff : 0, p == r ? route_name (r) : std::string ());
		}
	}

	std::shared_ptr<AutomationTimeAxisView> curve = _view.logic_curve ();
	_auto = curve != 0;
	_flex = flex_shown () && _view.is_audio_track ();
	if (curve) {
		curve->logic_poll ();
	}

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
	mix (h, _first);
	mix (h, _has_takes);
	mix (h, _view.logic_takes_shown ());
	mix (h, header_title (_view));
	mix (h, _auto);
	mix (h, _flex);
	if (_flex) {
		mix (h, flex_track (r).header_name ());
	}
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
	mix (h, r->mute_control ()->muted_by_self ());
	mix (h, Stacks::implicitly_muted (r) && blink_on (mute_period));
	mix (h, PanKnob::state (r));
	if (_view.is_track ()) {
		const bool armed = _view.track ()->rec_enable_control ()->get_value () > 0;
		mix (h, armed);
		mix (h, armed && rolling);
		mix (h, (int) _view.track ()->monitoring_control ()->monitoring_choice ());
		mix (h, (int) _view.track ()->freeze_state ());
		mix (h, freeze_source_only (r));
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
Header::set_away (bool yn)
{
	_away = yn;
	queue_draw ();
}

void
Header::paint (cairo_t* cr, double w, double h)
{
	if (_away) {
		fill_rect (cr, 0, 0, w, h, 0x1c1c1cff);
		fill_rect (cr, w - 1, 0, 1, h, 0x0c0c0cff);
		return;
	}
	paint_all (cr, w, h);
}

void
Header::paint_all (cairo_t* cr, double w, double h)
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
	if (l.volume.w > 20) {
		Box const& v = l.volume;
		if (sel) {
			fill_rounded (cr, v.x - 1, v.y - 1, v.w + 2, v.h + 2, 10.5, 0x474747ff);
		}
		volume_pill (cr, v.x, v.y, v.w, gain_position (r), _level, sel ? 0x242424ff : 0x121212ff, _hover == Volume, _grab == Volume);

		double x0, y0, x1, y1;
		cairo_clip_extents (cr, &x0, &y0, &x1, &y1);
		if (x0 >= v.x - 3 && y0 >= v.y - 3 && x1 <= v.x + v.w + 3 && y1 <= v.y + v.h + 3) {
			return; /* only its level has moved */
		}
	}
	fill_rect (cr, 0, h - 1, w, 1, 0x353535ff);
	fill_rect (cr, w - 1, 0, 1, h, 0x0c0c0cff);

	if (cfg.colors) {
		fill_rect (cr, 0, 0, NumberWidth, h, t.body);
		fill_rect (cr, 0, h - 1, NumberWidth, 1, 0x00000066);
	} else {
		fill_rect (cr, NumberWidth, 0, 1, h - 1, sel ? 0x5c5c5cff : 0x3c3c3cff);
	}
	if (cfg.numbers) {
		if (!_number) {
			/* it is painted before the first look at what there is */
			_number = place ();
		}
		char buf[16];
		snprintf (buf, sizeof (buf), "%d", _number);
		if (_number) {
			text (cr, buf, NumberWidth / 2, h / 2 - .5, 12.5, 0xecececff, Center, 500);
		}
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
		fill_rect (cr, NumberWidth, 0, 8, h, 0x333333ff);
		if (_first) {
			/* the corner of what is inside of the stack */
			fill_rect (cr, NumberWidth + 8, 0, 6, 6, 0x333333ff);
			cairo_save (cr);
			cairo_rectangle (cr, NumberWidth + 8, 0, w - NumberWidth - 9, 12);
			cairo_clip (cr);
			fill_rounded (cr, NumberWidth + 8, 0, w, h + 12, 6, bg);
			cairo_restore (cr);
		}
	}
	if (cfg.icons && stack != Stacks::None && h < 150) {
		/* the arrow and the icon are one button */
		const double bh = std::min (38., h - 5);
		fill_rounded (cr, NumberWidth + 2, (h - 1 - bh) / 2, 43, bh, 6, 0xffffff14);
	}
	if (lanes) {
		icon (cr, "derecha", l.arrow.x + (stack != Stacks::None ? 4 : 1.5), l.arrow.y + 5.5, 11, _hover == Arrow ? 0xffffffff : 0xecececff, bg, 0, open ? 90 : 0);
	}

	if (cfg.icons) {
		icon (cr, route_icon (r).c_str (), l.icon.x + (stack != Stacks::None ? 2 : 0) + (l.icon.w - l.icon_size) / 2, l.icon.y + (l.icon.h - l.icon_size) / 2, l.icon_size, t.icon, bg, 1.4);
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
	const bool muted    = r->mute_control ()->muted_by_self ();
	pair (l.mute, l.solo, has_solo);
	button (l.mute, true, !has_solo, "M", muted ? 0x157183ff : 0, (Stacks::implicitly_muted (r) && blink_on (mute_period)) ? 0x35b6cfff : fg, Mute);
	if (has_solo) {
		button (l.solo, false, true, "S", r->solo_control ()->soloed () ? 0x947108ff : 0, fg, Solo);
	}
	if (l.rec.w > 0) {
		const bool armed = _view.track ()->rec_enable_control ()->get_value () > 0;
		const bool live  = armed && r->session ().actively_recording ();
		const bool input = _view.track ()->monitoring_control ()->monitoring_choice () & MonitorInput;
		pair (l.rec, l.input, true);
		button (l.rec, true, false, "R", live ? 0xcc2222ff : 0, live ? 0xffffffff : armed ? 0xff5a5aff : fg, Rec);
		button (l.input, false, true, "I", 0, input ? 0xffa23aff : fg, Input);
	}

	if (l.freeze.w > 0) {
		const bool  on   = _view.track ()->freeze_state () == Track::Frozen;
		const Color fill = !on ? (sel ? 0x474747ff : 0x333333ff) : freeze_source_only (r) ? 0x007136ff : 0x025ca1ff;
		Box const&  b    = l.freeze;
		fill_rounded (cr, b.x, b.y, b.w, b.h, 4.5, fill);
		if (_hover == Freeze) {
			fill_rounded (cr, b.x, b.y, b.w, b.h, 4.5, 0xffffff1f);
		}
		icon (cr, "congelar", b.x + 3.5, b.y + (b.h - 13) / 2, 13, fg, fill);
	}
	if (l.alternatives.w > 0) {
		icon (cr, "sube_baja", l.alternatives.x + 3, l.alternatives.y + 4, 10, _hover == Alternatives ? 0xffffffff : 0x999999ff, bg);
	}

	text (cr, header_title (_view), l.name.x, l.name.y + l.name.h / 2, l.text_size, fg, Left, 300, l.name.w);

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

	if (l.flex.w > 0) {
		const FlexTrack f = flex_track (r);
		fill_rounded (cr, l.flex.x, l.flex.y, l.flex.w, l.flex.h, 4.5, f.on ? 0x025ca1ff : sel ? 0x474747ff : 0x333333ff);
		if (_hover == Flex) {
			fill_rounded (cr, l.flex.x, l.flex.y, l.flex.w, l.flex.h, 4.5, 0xffffff1f);
		}
		icon (cr, "flex", l.flex.x + 5, l.flex.y + 3, 14, fg, f.on ? 0x025ca1ff : 0x333333ff);
		if (l.flex_mode.w > 0) {
			Box const&   b  = l.flex_mode;
			const double yc = b.y + b.h / 2;
			fill_rounded (cr, b.x, b.y, b.w, b.h, 4, _hover == FlexMode ? 0x4a4a4aff : sel ? 0x474747ff : 0x333333ff);
			text (cr, f.header_name (), b.x + 7, yc, 12, f.on ? fg : 0x999999ff, Left, 300, b.w - 26);
			icon (cr, "sube_baja", b.x + b.w - 14, yc - 5, 10, 0x999999ff, 0x333333ff);
		}
	}

	if (l.pan.w > 0 && r->pan_azimuth_control ()) {
		_pan.paint (cr, r, l.pan.x, l.pan.y, l.pan.w, _hover == Pan || _pan.grabbed ());
	}
}

void
Header::set_volume (double v)
{
	std::shared_ptr<GainControl> g = _view.route ()->gain_control ();
	g->set_value (v <= 0 ? 0 : dB_to_coefficient (pos_to_db (std::min (1., v))), Controllable::UseGroup);
}

void
Header::rename ()
{
	if (!_view.can_edit_name ()) {
		return;
	}
	Gtk::Window*       top = dynamic_cast<Gtk::Window*> (get_toplevel ());
	FloatingTextEntry* e   = new FloatingTextEntry (top, route_name (_view.route ()));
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
	case Flex:
		if (!twice && ev->button == 1) {
			FlexTrack t = flex_track (r);
			t.on        = !t.on;
			set_flex_track (_view._editor, r, t);
			queue_draw ();
		}
		return true;
	case FlexMode:
		if (!twice && ev->button == 1) {
			static std::unique_ptr<Gtk::Menu> modes;
			Gtk::Menu* m = fresh (modes);
			flex_menu (*m, _view._editor, r);
			const Box b = layout (design_width (), design_height ()).flex_mode;
			popup_below (*m, *this, b.x, b.y + b.h);
		}
		return true;
	case Freeze:
		if (!twice && ev->button == 1) {
			RouteTimeAxisView* v = &_view;
			Glib::signal_idle ().connect_once ([v] () { static_cast<Editor&> (v->editor ()).logic_freeze (*v); });
		}
		return true;
	case Alternatives:
		if (!twice && ev->button == 1) {
			static std::unique_ptr<Gtk::Menu> list;
			Gtk::Menu* m = fresh (list);
			Menus::alternatives (*m, _view);
			const Box b = layout (design_width (), design_height ()).alternatives;
			popup_below (*m, *this, b.x, b.y + b.h);
		}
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
	case Pan:
		if (r->pan_azimuth_control ()) {
			const Box b = layout (design_width (), design_height ()).pan;
			_pan.press (r, ev, x - b.x - b.w / 2, y - b.y - b.h / 2, b.w);
			queue_draw ();
		}
		return true;
	case Volume:
		if (ev->button != 1) {
			return true;
		}
		if (twice) {
			_grab = Nothing;
			set_volume (db_to_pos (0));
			return true;
		}
		_grab       = p;
		_grab_x     = x;
		_grab_value = gain_position (r);
		r->gain_control ()->start_touch (timepos_t (r->session ().transport_sample ()));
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
	if (!twice && ev->button == 1 && !(ev->state & (GDK_SHIFT_MASK | GDK_CONTROL_MASK)) && UIConfiguration::instance ().get_logic_track_selects_regions () && _view.track ()) {
		/* once the track has been selected */
		Editor*                                 e = &static_cast<Editor&> (_view.editor ());
		std::weak_ptr<ARDOUR::Playlist> const pl = _view.track ()->playlist ();
		Glib::signal_idle ().connect_once ([e, pl] () {
			std::shared_ptr<ARDOUR::Playlist> p = pl.lock ();
			if (p && e->session ()) {
				e->logic_select ([p] (std::shared_ptr<ARDOUR::Region> x) { return x->playlist () == p; }, _("select region"));
			}
		});
	}
	return false;
}

bool
Header::on_button_release_event (GdkEventButton* ev)
{
	std::shared_ptr<Route> r = _view.route ();
	if (_grab == Volume || _pan.grabbed ()) {
		if (_grab == Volume) {
			r->gain_control ()->stop_touch (timepos_t (r->session ().transport_sample ()));
		}
		_pan.release ();
		_grab = Nothing;
		queue_draw ();
		return true;
	}
	switch (part_at (ev->x / scale (), ev->y / scale ())) {
		case Mute: _view.mute_release (ev); return true;
		case Solo: _view.solo_release (ev); return true;
		case Rec: _view.rec_enable_release (ev); return true;
		case Input:
		case Flex:
		case FlexMode:
		case Freeze:
		case Alternatives: return true;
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
	if (_pan.grabbed ()) {
		const Box b = layout (design_width (), design_height ()).pan;
		_pan.drag (x - b.x - b.w / 2, y - b.y - b.h / 2, Keyboard::modifier_state_contains (ev->state, Keyboard::TertiaryModifier));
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
			case Flex: set_help (_("Flex\nTurns on Flex for the track.")); break;
			case FlexMode: set_help (_("Flex Mode\nChooses how the audio of the track is stretched, or Flex Pitch.")); break;
			case Freeze: set_help (_("Freeze\nRenders the track with its effects, to free processing power. It cannot be edited until you click again.")); break;
			case Alternatives: set_help (_("Track Alternatives\nSwitches between different versions of the regions of the track.")); break;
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
	fill_rect (cr, NumberWidth, 0, 8, h, 0x333333ff);

	std::shared_ptr<AutomationControl> c  = _view.control ();
	const double                       yc = floor (h / 2);
	double                             x  = 34;
	if (c) {
		const AutoState   st = c->automation_state ();
		const std::string s  = state_name (st);
		const double      pw = text_width (s, 12) + 20;
		fill_rounded (cr, x, yc - 10, pw, 20, 4.5, st == Off ? 0x333333ff : st == Play ? 0x007136ff : 0x947108ff);
		text (cr, s, x + pw / 2, yc, 12, _hover == 1 ? 0xffffffff : 0xecececff, Center);
	}
	x = 100;
	text (cr, _view.name (), x, yc, 12, 0xecececff, Left, 300, 118);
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
