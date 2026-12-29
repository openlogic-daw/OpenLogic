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
/* below this there is no room for Copy and Paste, and Logic leaves them out */
static const double narrow_w = 420;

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
	set_size_request (px (min_width), px (top_h + bar_h));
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
			return w < narrow_w ? right (More) : right (More) - 8 - 48;
		case Copy:
			return w < narrow_w ? right (More) : right (Paste) - 46;
		case Compare:
			return right (Copy) - 8 - 72;
		default:
			return w;
	}
}

/** the name that Logic gives to it */
static char const* const default_name = "#default";

bool
load_default (std::shared_ptr<PlugInsertBase> p)
{
	const Plugin::PresetRecord* r = p && p->plugin () ? p->plugin ()->preset_by_label (default_name) : 0;
	return r && r->user && p->load_preset (*r);
}

double
PluginHeader::setting_width () const
{
	return std::min (150., right (Compare) - 8 - 43);
}

bool
PluginHeader::arrows () const
{
	return right (Compare) >= 193 + 8 + 46 + 8;
}

std::vector<Plugin::PresetRecord>
PluginHeader::settings () const
{
	std::vector<Plugin::PresetRecord> v;
	const std::vector<Plugin::PresetRecord> all = _pib->plugin ()->get_presets ();
	for (int user = 1; user >= 0; --user) {
		for (auto const& r : all) {
			if (r.valid && r.user == (user == 1) && r.label != default_name) {
				v.push_back (r);
			}
		}
	}
	return v;
}

void
PluginHeader::step (int d)
{
	const std::vector<Plugin::PresetRecord> all = settings ();
	const std::string                       now = _pib->plugin ()->last_preset ().uri;
	if (all.empty ()) {
		notice (_("This plug-in has no settings"));
		return;
	}
	const int n = all.size ();
	int       i = d > 0 ? -1 : n;
	for (int k = 0; k < n && !now.empty (); ++k) {
		if (all[k].uri == now) {
			i = k;
		}
	}
	i = (i + d + n) % n;
	_pib->load_preset (all[i]);
	_original  = values ();
	_comparing = false;
	queue_draw ();
}

void
PluginHeader::copy ()
{
	_clipboard    = values ();
	_clipboard_id = _pib->plugin ()->unique_id ();
	notice (_("Setting copied"));
}

void
PluginHeader::paste ()
{
	if (_clipboard_id == _pib->plugin ()->unique_id ()) {
		apply (_clipboard);
	} else {
		notice (_("The copied setting belongs to another plug-in"));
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
	if (arrows () && x >= 201 && x < 247) {
		return x < 224 ? Before : After;
	}
	return x >= 11 && x < 35 ? Power : x >= 43 && x < 43 + setting_width () ? Setting : x >= right (More) ? (x < design_width () - 11 ? More : Nothing) : x >= right (Paste) ? (x < right (More) - 8 ? Paste : Nothing) : x >= right (Copy) ? Copy : x >= right (Compare) && x < right (Copy) - 8 ? Compare : Nothing;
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

	const double sw = setting_width ();
	fill_rounded (cr, 43, y, sw, 24, 5, _hover == Setting ? 0x404040ff : 0x333333ff);
	std::string set = _pib->plugin ()->last_preset ().label;
	if (set.empty ()) {
		set = _("Manual");
	} else if (_pib->plugin ()->parameter_changed_since_last_preset ()) {
		set += "*";
	}
	text (cr, set, 51, y + 12, 13, 0xecececff, Left, 300, sw - 30);
	icon (cr, "sube_baja", 43 + sw - 20, y + 6, 12, 0xbbbbbbff);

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
	if (arrows ()) {
		button (Before, "\u2039", 201, 23, true, false, false);
		button (After, "\u203a", 224, 23, false, true, false);
	}
	button (Compare, _("Compare"), right (Compare), 72, true, true, _comparing);
	if (w >= narrow_w) {
		button (Copy, _("Copy"), right (Copy), 46, true, false, false);
		button (Paste, _("Paste"), right (Paste), 48, false, true, false);
		fill_rect (cr, right (Paste), y + 5, 1, 14, 0x222222ff);
	}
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
	const Plugin::PresetRecord              last = _pib->plugin ()->last_preset ();
	const std::vector<Plugin::PresetRecord> all  = settings ();
	const bool                              own  = last.user && !last.uri.empty ();

	item (*m, _("Next"), [this] () { step (1); }, !all.empty ());
	item (*m, _("Previous"), [this] () { step (-1); }, !all.empty ());
	separator (*m);
	item (*m, _("Copy"), [this] () { copy (); });
	item (*m, _("Paste"), [this] () { paste (); }, _clipboard_id == _pib->plugin ()->unique_id ());
	separator (*m);
	item (*m, _("Save Setting"), [this] () { _ui.save_plugin_setting (); }, own);
	item (*m, _("Save Setting As\u2026"), [this] () { _ui.add_plugin_setting (); });
	item (*m, _("Save As Default"), [this] () {
		if (_pib->plugin ()->save_preset (default_name).uri.empty ()) {
			notice (_("The setting could not be saved"));
		}
	});
	item (*m, _("Recall Default"), [this] () {
		if (!load_default (_pib)) {
			_ui.reset_plugin_parameters ();
		}
		_original  = values ();
		_comparing = false;
	});
	item (*m, _("Delete Setting"), [this] () { _ui.delete_plugin_setting (); }, own);
	separator (*m);
	item (*m, _("Reset Setting"), [this] () { _ui.reset_plugin_parameters (); }, _pib->can_reset_all_parameters ());
	for (size_t i = 0; i < all.size (); ++i) {
		Plugin::PresetRecord const& r = all[i];
		if (!i || all[i - 1].user != r.user) {
			separator (*m);
		}
		check_item (*m, r.label, r.uri == last.uri, [this, r] () {
			_pib->load_preset (r);
			_original  = values ();
			_comparing = false;
		});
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
			copy ();
			break;
		case Paste:
			paste ();
			break;
		case Before:
			step (-1);
			break;
		case After:
			step (1);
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

/** six in each row, with their value and name below */
class PluginControls::Knobs : public PluginControls::Face
{
public:
	Knobs (std::shared_ptr<PlugInsertBase> p)
		: Face (p, 520, 100)
		, _hover (-1)
		, _grab (-1)
		, _y (0)
		, _v (0)
	{
		std::shared_ptr<Plugin> g = p->plugin ();
		for (uint32_t i = 0; i < g->parameter_count (); ++i) {
			bool           ok = false;
			const uint32_t n  = g->nth_parameter (i, ok);
			if (!ok || !g->parameter_is_control (n) || !g->parameter_is_input (n)) {
				continue;
			}
			Control c = std::dynamic_pointer_cast<AutomationControl> (p->control (Evoral::Parameter (PluginAutomation, 0, n)));
			if (c && !(c->flags () & Controllable::HiddenControl)) {
				_all.push_back (c);
			}
		}
		const int rows = std::max<int> (1, (_all.size () + 5) / 6);
		set_design_size (520, 68 + rows * row_h - 24);
	}

private:
	static constexpr double row_h = 128;
	static constexpr double col_w = 496 / 6.;

	double x_of (int i) const { return 12 + (i % 6) * col_w; }
	double y_of (int i) const { return 34 + (i / 6) * row_h; }
	int    at (double x, double y) const
	{
		for (size_t i = 0; i < _all.size (); ++i) {
			if (x >= x_of (i) && x < x_of (i) + col_w && y >= y_of (i) && y < y_of (i) + 104) {
				return i;
			}
		}
		return -1;
	}
	static bool choice (Control c) { return c->desc ().toggled || c->desc ().enumeration || (c->desc ().scale_points && !c->desc ().scale_points->empty ()); }

	void paint (cairo_t* cr, double w, double h)
	{
		cairo_pattern_t* p = cairo_pattern_create_radial (0, 0, 0, 0, 0, 1);
		cairo_pattern_add_color_stop_rgb (p, 0, 0x2d / 255., 0x31 / 255., 0x38 / 255.);
		cairo_pattern_add_color_stop_rgb (p, 1, 0x17 / 255., 0x19 / 255., 0x1d / 255.);
		cairo_save (cr);
		cairo_translate (cr, w / 2, h / 2);
		cairo_scale (cr, w / M_SQRT2, h / M_SQRT2);
		cairo_set_source (cr, p);
		cairo_paint (cr);
		cairo_restore (cr);
		cairo_pattern_destroy (p);

		if (_all.empty ()) {
			text (cr, _("This plug-in has no controls"), w / 2, h / 2, 13, 0x8a8a8aff, Center);
		}
		for (size_t i = 0; i < _all.size (); ++i) {
			Control      c  = _all[i];
			const double cx = x_of (i) + col_w / 2, y = y_of (i), v = c->internal_to_interface (c->get_value ());
			const bool   hot = _hover == (int) i || _grab == (int) i;
			if (c->desc ().toggled) {
				const bool on = c->get_value () > (c->lower () + c->upper ()) / 2;
				fill_rounded (cr, cx - 19, y + 18, 38, 22, 11, on ? 0x2b64f9ff : hot ? 0x4a4a4aff : 0x3a3a3aff);
				cairo_new_path (cr);
				cairo_arc (cr, on ? cx + 8 : cx - 8, y + 29, 9, 0, 2 * M_PI);
				set_color (cr, 0xf2f2f2ff);
				cairo_fill (cr);
				text (cr, on ? _("On") : _("Off"), cx, y + 73, 13, 0xecececff, Center, 400);
			} else if (choice (c)) {
				fill_rounded (cr, cx - 38, y + 17, 76, 24, 5, hot ? 0x474747ff : 0x3a3a3aff);
				text (cr, value_text (c), cx - 32, y + 29, 12, 0xecececff, Left, 300, 50);
				icon (cr, "sube_baja", cx + 22, y + 23, 12, 0xbbbbbbff);
			} else {
				knob (cr, cx - 29, y, 58, v, c->lower () < 0 && c->upper () > 0 && fabs (c->lower () + c->upper ()) < 1e-3, hot);
				text (cr, value_text (c), cx, y + 73, 13, 0xecececff, Center, 400, col_w - 2, Tabular);
			}
			text (cr, c->desc ().label, cx, y + 96, 12, 0xbbbbbbff, Center, 300, col_w - 4);
		}
		veil (cr, w, h);
	}

	bool on_button_press_event (GdkEventButton* ev)
	{
		const int i = at (ev->x / scale (), ev->y / scale ());
		if (i < 0) {
			return true;
		}
		Control c = _all[i];
		if (ev->button == 3) {
			ask (*this, c->desc ().label, value_text (c), [c] (std::string const& s) {
				if (!s.empty ()) {
					c->set_value (std::max (c->lower (), std::min (c->upper (), atof (s.c_str ()))), Controllable::NoGroup);
				}
			});
		} else if (ev->button != 1) {
			return true;
		} else if (c->desc ().toggled) {
			if (ev->type == GDK_BUTTON_PRESS) {
				c->set_value (c->get_value () > (c->lower () + c->upper ()) / 2 ? c->lower () : c->upper (), Controllable::NoGroup);
			}
		} else if (choice (c)) {
			if (ev->type == GDK_BUTTON_PRESS && c->desc ().scale_points) {
				Gtk::Menu* m = fresh (_menu);
				for (auto const& s : *c->desc ().scale_points) {
					const double v = s.second;
					check_item (*m, s.first, fabs (c->get_value () - v) < 1e-6, [c, v] () { c->set_value (v, Controllable::NoGroup); });
				}
				popup_below (*m, *this, x_of (i) + col_w / 2 - 38, y_of (i) + 41);
			}
		} else if (ev->type == GDK_2BUTTON_PRESS || (ev->state & GDK_MOD1_MASK)) {
			c->set_value (c->normal (), Controllable::NoGroup);
			_grab = -1;
		} else if (ev->type == GDK_BUTTON_PRESS) {
			_grab = i;
			_y    = ev->y / scale ();
			_v    = c->internal_to_interface (c->get_value ());
			touch (c, true);
		}
		return true;
	}
	bool on_button_release_event (GdkEventButton*)
	{
		if (_grab >= 0) {
			touch (_all[_grab], false);
			_grab = -1;
		}
		return true;
	}
	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		const double y = ev->y / scale ();
		if (_grab >= 0) {
			Control c = _all[_grab];
			c->set_value (c->interface_to_internal (std::max (0., std::min (1., _v + (_y - y) * .8 / 127 * (ev->state & GDK_SHIFT_MASK ? .15 : 1)))), Controllable::NoGroup);
			return true;
		}
		const int i = at (ev->x / scale (), y);
		if (i != _hover) {
			_hover = i;
			queue_draw ();
		}
		return false;
	}
	bool on_leave_notify_event (GdkEventCrossing*)
	{
		_hover = -1;
		queue_draw ();
		return false;
	}

	int                        _hover, _grab;
	double                     _y, _v;
	std::unique_ptr<Gtk::Menu> _menu;
};

PluginControls::PluginControls (std::shared_ptr<PlugInsertBase> p)
	: PlugUIBase (p)
	, _face (0)
{
	_face = p->plugin ()->unique_id () == "urn:ardour:a-eq" ? channel_eq (p) : new Knobs (p);
	const double max_h = 560;
	int          rw = 0, rh = 0;
	_face->get_size_request (rw, rh);
	if (rh > px (max_h)) {
		Gtk::ScrolledWindow* s = Gtk::manage (new Gtk::ScrolledWindow);
		s->set_policy (Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
		s->add (*Gtk::manage (_face));
		s->set_size_request (px (536), px (max_h));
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
