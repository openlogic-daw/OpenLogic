/*
 * OpenLogic - Smart Controls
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

	/** the first eight continuous parameters of the instrument, or else of the first effect that has some */
	void collect (std::shared_ptr<Route> r)
	{
		std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (r->the_instrument ());
		if (pi) {
			collect (*pi);
		}
		for (uint32_t i = 0; _controls.empty () && (pi = std::dynamic_pointer_cast<PluginInsert> (r->nth_plugin (i))); ++i) {
			collect (*pi);
		}
	}

	void collect (PluginInsert& pi)
	{
		for (auto const& p : pi.what_can_be_automated ()) {
			if (p.type () != PluginAutomation) {
				continue;
			}
			std::shared_ptr<AutomationControl> c = pi.automation_control (p, true);
			if (c && !c->desc ().toggled && !c->desc ().enumeration) {
				_controls.push_back ({ c->desc ().label.empty () ? pi.describe_parameter (p) : c->desc ().label, c });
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
			text (cr, t->route ()->nth_plugin (0) ? _("The plug-ins of this track have no parameters to show") : _("Insert a plug-in to control it here"), w / 2, y + 38 + 26 + tray_h / 2, 14, 0x7d7d7dff, Center);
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
