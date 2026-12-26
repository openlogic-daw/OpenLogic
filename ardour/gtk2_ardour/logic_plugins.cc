/*
 * OpenLogic - plug-in windows
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <complex>

#include "ardour/automation_control.h"
#include "ardour/plug_insert_base.h"
#include "ardour/plugin.h"
#include "ardour/plugin_insert.h"
#include "ardour/route.h"
#include "ardour/session.h"
#include "ardour/value_as_string.h"

#include "ardour/audio_buffer.h"
#include "ardour/buffer_set.h"

#include "fft.h"
#include "gui_thread.h"
#include "logic_dialogs.h"
#include "logic_menus.h"
#include "logic_plugin_face.h"
#include "logic_plugins.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

static const double top_h = 32, bar_h = 38, foot_h = 27;

PluginHeader::Values PluginHeader::_clipboard;
std::string          PluginHeader::_clipboard_id;

PluginHeader::PluginHeader (Gtk::Window& w, PlugUIBase& ui, std::shared_ptr<PlugInsertBase> p)
	: Area (-1, top_h + bar_h)
	, _window (w)
	, _ui (ui)
	, _pib (p)
	, _pi (std::dynamic_pointer_cast<PluginInsert> (p))
	, _hover (Nothing)
	, _comparing (false)
	, _state (0)
{
	set_size_request (px (420), px (top_h + bar_h));
	_original = values ();
	_timer    = Timers::rapid_connect ([this] () {
		size_t h = _pi && _pi->enabled ();
		mix (h, _pib->plugin ()->last_preset ().label);
		mix (h, _pib->plugin ()->parameter_changed_since_last_preset ());
		mix (h, (bool) gtk_window_has_toplevel_focus (_window.gobj ()));
		if (_pi && _pi->owner ()) {
			mix (h, dynamic_cast<SessionObject*> (_pi->owner ())->name ());
		}
		if (h != _state) {
			_state = h;
			queue_draw ();
		}
	});
}

PluginHeader::~PluginHeader ()
{
	_timer.disconnect ();
}

double
PluginHeader::right (Part p) const
{
	const double w = design_width ();
	switch (p) {
		case More:
			return w - 11 - 28;
		case Paste:
			return right (More) - 8 - 48;
		case Copy:
			return right (Paste) - 46;
		case Compare:
			return right (Copy) - 8 - 72;
		default:
			return w;
	}
}

PluginHeader::Part
PluginHeader::part_at (double x, double y) const
{
	if (y < top_h) {
		return x >= 8 && x < 28 ? Close : x > design_width () - 32 ? Link : Nothing;
	}
	y -= top_h;
	if (y < 7 || y > 31) {
		return Nothing;
	}
	return x >= 11 && x < 35 ? Power : x >= 43 && x < 193 ? Setting : x >= right (More) ? (x < design_width () - 11 ? More : Nothing) : x >= right (Paste) ? (x < right (More) - 8 ? Paste : Nothing) : x >= right (Copy) ? Copy : x >= right (Compare) && x < right (Copy) - 8 ? Compare : Nothing;
}

void
PluginHeader::paint (cairo_t* cr, double w, double)
{
	fill_rect (cr, 0, 0, w, top_h, 0x262626ff);
	fill_rect (cr, 0, top_h, w, bar_h, 0x212121ff);
	fill_rect (cr, 0, top_h + bar_h - 1, w, 1, 0x0e0e0eff);

	close_light (cr, 17, 16, _hover == Close);
	std::string name = _pib->plugin ()->name ();
	if (_pi && _pi->owner ()) {
		if (Route* r = dynamic_cast<Route*> (_pi->owner ())) {
			name = r->is_master () && r->name () == "Master" ? "Stereo Out" : r->name ();
		}
	}
	text (cr, name, w / 2, 16, 13, 0xffffffff, Center, 400, w - 80);
	icon (cr, "enlace", w - 11 - 14, 9, 14, _hover == Link ? 0xffffffff : 0xbbbbbbff, 0x262626ff);

	const double y  = top_h + 7;
	const bool   on = !_pi || _pi->enabled ();
	cairo_new_path (cr);
	cairo_arc (cr, 23, y + 12, 12, 0, 2 * M_PI);
	set_color (cr, on ? 0x2b64f9ff : _hover == Power ? 0x404040ff : 0x333333ff);
	cairo_fill (cr);
	icon (cr, "encendido", 16, y + 5, 14, 0xffffffff, 0x333333ff);

	fill_rounded (cr, 43, y, 150, 24, 5, _hover == Setting ? 0x404040ff : 0x333333ff);
	std::string set = _pib->plugin ()->last_preset ().label;
	if (set.empty ()) {
		set = _("Manual");
	} else if (_pib->plugin ()->parameter_changed_since_last_preset ()) {
		set += "*";
	}
	text (cr, set, 51, y + 12, 13, 0xecececff, Left, 300, 120);
	icon (cr, "sube_baja", 43 + 150 - 20, y + 6, 12, 0xbbbbbbff);

	auto button = [&] (Part p, std::string const& s, double x, double bw, bool first, bool last, bool lit) {
		const Color c = lit ? 0x2b64f9ff : _hover == p ? 0x404040ff : 0x333333ff;
		fill_rounded (cr, x, y, bw, 24, 5, c);
		if (!first) {
			fill_rect (cr, x, y, 6, 24, c);
		}
		if (!last) {
			fill_rect (cr, x + bw - 6, y, 6, 24, c);
		}
		text (cr, s, x + bw / 2, y + 12, 13, 0xecececff, Center);
	};
	button (Compare, _("Compare"), right (Compare), 72, true, true, _comparing);
	button (Copy, _("Copy"), right (Copy), 46, true, false, false);
	button (Paste, _("Paste"), right (Paste), 48, false, true, false);
	fill_rect (cr, right (Paste), y + 5, 1, 14, 0x222222ff);
	fill_rounded (cr, right (More), y, 28, 24, 5, _hover == More ? 0x404040ff : 0x333333ff);
	icon (cr, "ajustes", right (More) + 7, y + 5, 14, 0xecececff, 0x333333ff);
}

PluginHeader::Values
PluginHeader::values () const
{
	Values v;
	for (auto const& c : _pib->controls ()) {
		std::shared_ptr<AutomationControl> a = std::dynamic_pointer_cast<AutomationControl> (c.second);
		if (a && c.first.type () == PluginAutomation) {
			v[c.first.id ()] = a->get_value ();
		}
	}
	return v;
}

void
PluginHeader::apply (Values const& v)
{
	for (auto const& c : _pib->controls ()) {
		std::shared_ptr<AutomationControl> a = std::dynamic_pointer_cast<AutomationControl> (c.second);
		Values::const_iterator             i = v.find (c.first.id ());
		if (a && c.first.type () == PluginAutomation && i != v.end () && !(a->flags () & Controllable::HiddenControl) && a->get_value () != i->second) {
			a->set_value (i->second, Controllable::NoGroup);
		}
	}
}

void
PluginHeader::settings_menu ()
{
	Gtk::Menu*                              m    = fresh (_menu);
	std::shared_ptr<Plugin>                 p    = _pib->plugin ();
	const Plugin::PresetRecord              last = p->last_preset ();
	const std::vector<Plugin::PresetRecord> all  = p->get_presets ();
	const bool                              own  = last.user && !last.uri.empty ();

	item (*m, _("Save Setting"), [this] () { _ui.save_plugin_setting (); }, own);
	item (*m, _("Save Setting As\u2026"), [this] () { _ui.add_plugin_setting (); });
	item (*m, _("Delete Setting"), [this] () { _ui.delete_plugin_setting (); }, own);
	separator (*m);
	item (*m, _("Reset Setting"), [this] () { _ui.reset_plugin_parameters (); }, _pib->can_reset_all_parameters ());
	for (int user = 1; user >= 0; --user) {
		bool first = true;
		for (auto const& r : all) {
			if (r.user != (user == 1) || !r.valid) {
				continue;
			}
			if (first) {
				separator (*m);
				first = false;
			}
			check_item (*m, r.label, r.uri == last.uri, [this, r] () {
				_pib->load_preset (r);
				_original  = values ();
				_comparing = false;
			});
		}
	}
	popup_below (*m, *this, 43, top_h + 31);
}

void
PluginHeader::more_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	if (_pi) {
		item (*m, _("Inputs and Outputs\u2026"), [this] () { _ui.manage_pins (); });
		item (*m, _("Latency\u2026"), [this] () { _ui.latency_button_clicked (); });
	}
	if (_ui.non_gtk_gui ()) {
		item (*m, _("Send Keyboard to Plug-in"), [this] () { _ui.KeyboardFocused (true); });
	}
	popup_below (*m, *this, right (More), top_h + 31);
}

bool
PluginHeader::on_button_press_event (GdkEventButton* ev)
{
	const Part p = part_at (ev->x / scale (), ev->y / scale ());
	if (ev->button != 1 || ev->type != GDK_BUTTON_PRESS) {
		return true;
	}
	switch (p) {
		case Nothing:
			if (ev->y / scale () < top_h) {
				_window.begin_move_drag (ev->button, (int) ev->x_root, (int) ev->y_root, ev->time);
			}
			break;
		case Close:
			_window.hide ();
			return true;
		case Link:
			break;
		case Power:
			if (_pi) {
				_pi->enable (!_pi->enabled ());
			}
			break;
		case Setting:
			settings_menu ();
			break;
		case Compare:
			if (_comparing) {
				apply (_edited);
			} else {
				_edited = values ();
				apply (_original);
			}
			_comparing = !_comparing;
			break;
		case Copy:
			_clipboard    = values ();
			_clipboard_id = _pib->plugin ()->unique_id ();
			notice (_("Setting copied"));
			break;
		case Paste:
			if (_clipboard_id == _pib->plugin ()->unique_id ()) {
				apply (_clipboard);
			} else {
				notice (_("The copied setting belongs to another plug-in"));
			}
			break;
		case More:
			more_menu ();
			break;
	}
	queue_draw ();
	return true;
}

bool
PluginHeader::on_motion_notify_event (GdkEventMotion* ev)
{
	const Part p = part_at (ev->x / scale (), ev->y / scale ());
	if (p != _hover) {
		_hover = p;
		queue_draw ();
	}
	return false;
}

bool
PluginHeader::on_leave_notify_event (GdkEventCrossing*)
{
	_hover = Nothing;
	queue_draw ();
	return false;
}

/* ---- footer ---- */

PluginFooter::PluginFooter (Gtk::Window& w, std::string const& n, bool r)
	: Area (-1, foot_h)
	, _window (w)
	, _name (effect_name (n))
	, _resizable (r)
{
}

void
PluginFooter::paint (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x212121ff);
	fill_rect (cr, 0, 0, w, 1, 0x0e0e0eff);
	text (cr, _name, w / 2, h / 2, 12, 0xaaaaaaff, Center, 300, w - 60);
	if (_resizable) {
		set_color (cr, 0x777777ff);
		cairo_set_line_width (cr, 1);
		for (int i = 0; i < 3; ++i) {
			cairo_move_to (cr, w - 5 - i * 4, h - 4);
			cairo_line_to (cr, w - 4, h - 5 - i * 4);
		}
		cairo_stroke (cr);
	}
}

bool
PluginFooter::on_button_press_event (GdkEventButton* ev)
{
	if (ev->button == 1 && ev->type == GDK_BUTTON_PRESS) {
		if (_resizable && ev->x / scale () > design_width () - 20) {
			_window.begin_resize_drag (Gdk::WINDOW_EDGE_SOUTH_EAST, ev->button, (int) ev->x_root, (int) ev->y_root, ev->time);
		} else {
			_window.begin_move_drag (ev->button, (int) ev->x_root, (int) ev->y_root, ev->time);
		}
	}
	return true;
}

/* ---- controls ---- */

std::string
PluginControls::value_text (Control c)
{
	return value_as_string (c->desc (), c->get_value ());
}

PluginControls::PluginControls (std::shared_ptr<PlugInsertBase> p)
	: PlugUIBase (p)
	, _face (0)
{
	_face = p->plugin ()->unique_id () == "urn:ardour:a-eq" ? channel_eq (p) : knobs (p);
	const double max_h = 560;
	int          rw = 0, rh = 0;
	_face->get_size_request (rw, rh);
	if (rh > px (max_h)) {
		Gtk::ScrolledWindow* s = Gtk::manage (new Gtk::ScrolledWindow);
		s->set_policy (Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
		s->add (*Gtk::manage (_face));
		s->set_size_request (rw + px (16), px (max_h));
		pack_start (*s, true, true);
	} else {
		pack_start (*Gtk::manage (_face), true, true);
	}
	show_all ();
	_timer = Timers::super_rapid_connect ([this] () {
		if (get_mapped ()) {
			_face->poll ();
		}
	});
}

PluginControls::~PluginControls ()
{
	_timer.disconnect ();
}

gint
PluginControls::get_preferred_height ()
{
	return size_request ().height;
}

gint
PluginControls::get_preferred_width ()
{
	return size_request ().width;
}

} // namespace Logic
