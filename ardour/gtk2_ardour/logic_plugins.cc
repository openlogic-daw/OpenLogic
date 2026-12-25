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

	/* the red light of the window */
	cairo_new_path (cr);
	cairo_arc (cr, 17, 16, 6, 0, 2 * M_PI);
	set_color (cr, 0xff5f57ff);
	cairo_fill (cr);
	if (_hover == Close) {
		cairo_move_to (cr, 14.8, 13.8);
		cairo_line_to (cr, 19.2, 18.2);
		cairo_move_to (cr, 19.2, 13.8);
		cairo_line_to (cr, 14.8, 18.2);
		cairo_set_line_width (cr, 1.2);
		set_color (cr, 0x4c0002ff);
		cairo_stroke (cr);
	}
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

typedef std::shared_ptr<AutomationControl> Control;

static std::string
value_text (Control c)
{
	return value_as_string (c->desc (), c->get_value ());
}

class PluginControls::Face : public Area
{
public:
	Face (std::shared_ptr<PlugInsertBase> p, double w, double h) : Area (w, h), _pib (p), _state (0) {}

	void poll ()
	{
		std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (_pib);
		size_t                        h  = pi && pi->enabled ();
		for (auto const& c : _all) {
			mix (h, c->get_value ());
		}
		if (h != _state) {
			_state = h;
			queue_draw ();
		}
	}

protected:
	/** switched off: grey and darker, like .apagado in the mock-up */
	void veil (cairo_t* cr, double w, double h)
	{
		std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (_pib);
		if (pi && !pi->enabled ()) {
			cairo_save (cr);
			cairo_set_operator (cr, CAIRO_OPERATOR_HSL_SATURATION);
			fill_rect (cr, 0, 0, w, h, 0x808080ff);
			cairo_restore (cr);
			fill_rect (cr, 0, 0, w, h, 0x00000066);
		}
	}
	void touch (Control c, bool yn)
	{
		const timepos_t now (c->session ().transport_sample ());
		yn ? c->start_touch (now) : c->stop_touch (now);
	}

	std::shared_ptr<PlugInsertBase> _pib;
	std::vector<Control>            _all;
	size_t                          _state;
};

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

/** Curve with a handle for each band */
class PluginControls::Eq : public PluginControls::Face
{
public:
	static bool suits (std::shared_ptr<PlugInsertBase> p) { return p->plugin ()->unique_id () == "urn:ardour:a-eq"; }

	Eq (std::shared_ptr<PlugInsertBase> p)
		: Face (p, 720, T + H + V + B)
		, _hover (-1)
		, _grab (-1)
		, _sel (3)
		, _field (Point)
		, _x (0)
		, _y (0)
		, _f0 (0)
		, _g0 (0)
		, _insert (std::dynamic_pointer_cast<PluginInsert> (p))
		, _analyzer (false)
		, _waiting (false)
		, _over (false)
		, _asked (0)
	{
		std::shared_ptr<Plugin> g = p->plugin ();
		std::map<std::string, Control> by;
		for (uint32_t i = 0; i < g->parameter_count (); ++i) {
			bool           ok = false;
			const uint32_t n  = g->nth_parameter (i, ok);
			Control        c  = ok ? std::dynamic_pointer_cast<AutomationControl> (p->control (Evoral::Parameter (PluginAutomation, 0, n))) : Control ();
			if (c) {
				by[c->desc ().label] = c;
				_all.push_back (c);
			}
		}
		for (char const* n : { "LC", "L", "1", "2", "3", "4", "H", "HC" }) {
			const std::string k = n;
			Band              b;
			b.cut   = k == "LC" ? -1 : k == "HC" ? 1 : 0;
			b.shelf = k == "L" ? -1 : k == "H" ? 1 : 0;
			b.f     = by["Frequency " + k];
			b.g     = by[(b.cut ? "Order " : "Gain ") + k];
			b.w     = by[(b.cut ? "Q " : "Bandwidth ") + k];
			b.on    = by[b.cut ? (b.cut < 0 ? "Low Cut" : "High Cut") : "Filter " + k];
			if (b.f && b.g) {
				_bands.push_back (b);
			}
		}
		_master = by["Master Gain"] ? by["Master Gain"] : by["Gain"];
		for (float& v : _spectrum) {
			v = -120;
		}
		if (_insert) {
			_insert->AnalysisDataGathered.connect (_connection, invalidator (*this), std::bind (&Eq::gathered, this, std::placeholders::_1, std::placeholders::_2), gui_context ());
		}
		_timer = Timers::super_rapid_connect (sigc::mem_fun (*this, &Eq::analyze));
	}
	~Eq ()
	{
		_timer.disconnect ();
	}

private:
	enum Field { Point, Freq, Gain, Width };
	struct Band {
		Control f, g, w, on;
		int     shelf, cut;
		bool    active () const { return !on || on->get_value () > 0; }
		int     sections () const { return std::max (1, std::min (4, (int) rint (g->get_value ()))); }
		double  db () const { return cut ? 0 : g->get_value (); }
	};
	/* buttons of the bands, graph, values and the foot */
	static constexpr double T = 30, H = 290, V = 58, B = 28, range = 24;
	static constexpr int    points = 180;

	static Color color (int i)
	{
		static Color const c[] = { 0xd84c4cff, 0xe07b39ff, 0xd9a934ff, 0x86bd3dff, 0x3cb984ff, 0x3aa5cfff, 0x5a7ce6ff, 0xa164d8ff };
		return c[i % 8];
	}
	static Color faded (Color c, double a) { return (c & 0xffffff00) | (Color) rint (255 * a); }

	static double pos_of (double f) { return log (f / 20) / log (1000.); }
	static double freq_at (double x) { return 20 * pow (1000., x); }
	double        y_of (double db) const { return T + H / 2 - db / range * H / 2; }

	/** gain of a band at a frequency, from the usual second order filters */
	static double gain (Band const& b, double f, double sr)
	{
		if (!b.active ()) {
			return 0;
		}
		if (b.cut) {
			const int    n = b.sections ();
			const double r = tan (M_PI * f / sr) / tan (M_PI * std::min (b.f->get_value (), sr * .49) / sr);
			double       sum = 0;
			for (int i = 0; i < n; ++i) {
				const double               q = 1 / (2 * cos ((2 * i + 1) * M_PI / (4. * n))) * (i == n - 1 && b.w ? b.w->get_value () / .7071068 : 1);
				const std::complex<double> d (1 - r * r, r / q);
				sum += 20 * log10 (std::max (1e-9, (b.cut < 0 ? r * r : 1) / std::abs (d)));
			}
			return sum;
		}
		const double db = b.g->get_value ();
		if (fabs (db) < .01) {
			return 0;
		}
		const double A = pow (10, db / 40), w0 = 2 * M_PI * std::min (b.f->get_value (), sr * .49) / sr, cw = cos (w0), sw = sin (w0);
		double       b0, b1, b2, a0, a1, a2;
		if (b.shelf) {
			const double al = sw / 2 * M_SQRT2, q = 2 * sqrt (A) * al, k = b.shelf < 0 ? 1 : -1;
			b0 = A * ((A + 1) - k * (A - 1) * cw + q);
			b1 = k * 2 * A * ((A - 1) - k * (A + 1) * cw);
			b2 = A * ((A + 1) - k * (A - 1) * cw - q);
			a0 = (A + 1) + k * (A - 1) * cw + q;
			a1 = -k * 2 * ((A - 1) + k * (A + 1) * cw);
			a2 = (A + 1) + k * (A - 1) * cw - q;
		} else {
			const double bw = b.w ? b.w->get_value () : 1, al = sw * sinh (M_LN2 / 2 * bw * w0 / std::max (1e-6, sw));
			b0 = 1 + al * A;
			b1 = a1 = -2 * cw;
			b2 = 1 - al * A;
			a0 = 1 + al / A;
			a2 = 1 - al / A;
		}
		const std::complex<double> z = std::polar (1., -2 * M_PI * f / sr);
		return 20 * log10 (std::max (1e-9, std::abs ((b0 + z * (b1 + z * b2)) / (a0 + z * (a1 + z * a2)))));
	}

	double column () const { return design_width () / std::max<size_t> (1, _bands.size ()); }

	/** the band at a place and what of it */
	int at (double x, double y, Field& f) const
	{
		const double w = design_width ();
		f              = Point;
		if (y < T || (y >= T + H && y < T + H + V)) {
			f = y < T ? Point : y < T + H + 21 ? Freq : y < T + H + 38 ? Gain : Width;
			return std::max (0, std::min<int> (_bands.size () - 1, x / column ()));
		}
		if (y >= T + H) {
			return -1;
		}
		int    best = -1;
		double d    = 16;
		for (int i = 0; i < (int) _bands.size (); ++i) {
			const double k = hypot (x - pos_of (_bands[i].f->get_value ()) * w, y - y_of (_bands[i].db ()));
			if (_bands[i].active () && k < d) {
				d    = k;
				best = i;
			}
		}
		return best;
	}

	void curve (cairo_t* cr, double w, std::function<double (double)> f) const
	{
		cairo_new_path (cr);
		for (int i = 0; i <= 240; ++i) {
			cairo_line_to (cr, i / 240. * w, std::max (T - 4., std::min (T + H + 4, y_of (f (freq_at (i / 240.))))));
		}
	}

	/** its shape, on the button above */
	void shape (cairo_t* cr, Band const& b, double x, double y, Color c) const
	{
		cairo_new_path (cr);
		if (b.cut || b.shelf) {
			const double k = b.cut ? b.cut : b.shelf, l = b.cut ? 5 : 4;
			cairo_move_to (cr, x + k * 10, y + (b.cut ? l : -l));
			cairo_curve_to (cr, x + k * 3, y + (b.cut ? -l : -l), x + k * 2, y + (b.cut ? -l : l), x - k * 10, y + (b.cut ? -l : l));
		} else {
			cairo_move_to (cr, x - 10, y + 4);
			cairo_curve_to (cr, x - 3, y + 4, x - 4, y - 5, x, y - 5);
			cairo_curve_to (cr, x + 4, y - 5, x + 3, y + 4, x + 10, y + 4);
		}
		set_color (cr, c);
		cairo_set_line_width (cr, 1.6);
		cairo_stroke (cr);
	}

	void paint (cairo_t* cr, double w, double h)
	{
		const double sr = _all.empty () ? 48000 : _all[0]->session ().nominal_sample_rate ();
		const double cw = column ();
		fill_rect (cr, 0, 0, w, h, 0x121212ff);
		cairo_pattern_t* p = cairo_pattern_create_linear (0, T, 0, T + H);
		cairo_pattern_add_color_stop_rgb (p, 0, 0x0e / 255., 0x1a / 255., 0x2c / 255.);
		cairo_pattern_add_color_stop_rgb (p, 1, 0x0a / 255., 0x11 / 255., 0x1c / 255.);
		cairo_rectangle (cr, 0, T, w, H);
		cairo_set_source (cr, p);
		cairo_fill (cr);
		cairo_pattern_destroy (p);

		cairo_save (cr);
		cairo_rectangle (cr, 0, T, w, H);
		cairo_clip (cr);
		if (_analyzer) {
			cairo_new_path (cr);
			cairo_move_to (cr, 0, T + H);
			for (int i = 0; i < points; ++i) {
				cairo_line_to (cr, i / (points - 1.) * w, T + H - std::max (0., std::min (1., (_spectrum[i] + 84) / 90.)) * H);
			}
			cairo_line_to (cr, w, T + H);
			cairo_close_path (cr);
			set_color (cr, 0x5fd0b02e);
			cairo_fill_preserve (cr);
			set_color (cr, 0x7fe3c78c);
			cairo_set_line_width (cr, 1);
			cairo_stroke (cr);
		}
		for (double f : { 50., 100., 200., 500., 1000., 2000., 5000., 10000. }) {
			char b[16];
			snprintf (b, sizeof (b), f >= 1000 ? "%gk" : "%g", f >= 1000 ? f / 1000 : f);
			fill_rect (cr, rint (pos_of (f) * w), T, 1, H, 0xffffff14);
			text (cr, b, pos_of (f) * w + 4, T + H - 9, 10.5, 0x8093adff);
		}
		for (int g : { -18, -12, -6, 0, 6, 12, 18 }) {
			fill_rect (cr, 0, rint (y_of (g)), w, 1, g ? 0xffffff14 : 0xffffff3a);
			text (cr, g > 0 ? string_compose ("+%1", g) : g < 0 ? string_compose ("\u2212%1", -g) : std::string ("0"), w - 8, y_of (g) - 7, 10.5, 0x8093adff, Right);
		}

		/* what the band under the pointer does alone, in its colour */
		const int lit = _grab >= 0 ? _grab : _hover >= 0 ? _hover : _sel;
		if (lit >= 0 && lit < (int) _bands.size () && _bands[lit].active ()) {
			Band const& b = _bands[lit];
			const Color c = color (lit);
			curve (cr, w, [&] (double f) { return gain (b, std::min (f, sr * .49), sr); });
			cairo_line_to (cr, w, y_of (0));
			cairo_line_to (cr, 0, y_of (0));
			cairo_close_path (cr);
			set_color (cr, faded (c, .30));
			cairo_fill (cr);
			const double     x = pos_of (b.f->get_value ()) * w;
			cairo_pattern_t* s = cairo_pattern_create_linear (x - 26, 0, x + 26, 0);
			for (int k = 0; k < 3; ++k) {
				cairo_pattern_add_color_stop_rgba (s, k / 2., (c >> 24) / 255., ((c >> 16) & 0xff) / 255., ((c >> 8) & 0xff) / 255., k == 1 ? .26 : 0);
			}
			cairo_rectangle (cr, x - 26, T, 52, H);
			cairo_set_source (cr, s);
			cairo_fill (cr);
			cairo_pattern_destroy (s);
		}

		curve (cr, w, [&] (double f) {
			double g = 0;
			for (auto const& b : _bands) {
				g += gain (b, std::min (f, sr * .49), sr);
			}
			return g;
		});
		cairo_path_t* line = cairo_copy_path (cr);
		cairo_line_to (cr, w, y_of (0));
		cairo_line_to (cr, 0, y_of (0));
		cairo_close_path (cr);
		set_color (cr, 0x4a94f52c);
		cairo_fill (cr);
		cairo_append_path (cr, line);
		cairo_path_destroy (line);
		set_color (cr, 0xcfe4ffff);
		cairo_set_line_width (cr, 2);
		cairo_stroke (cr);

		for (size_t i = 0; i < _bands.size (); ++i) {
			Band const& b = _bands[i];
			if (!b.active ()) {
				continue;
			}
			const double x = pos_of (b.f->get_value ()) * w, y = y_of (b.db ());
			const bool   on = (int) i == lit;
			if (on) {
				cairo_new_path (cr);
				cairo_arc (cr, x, y, 14, 0, 2 * M_PI);
				set_color (cr, faded (color (i), .35));
				cairo_fill (cr);
			}
			cairo_new_path (cr);
			cairo_arc (cr, x, y, on ? 7.5 : 6, 0, 2 * M_PI);
			set_color (cr, on ? 0xffffffff : color (i));
			cairo_fill_preserve (cr);
			set_color (cr, on ? color (i) : 0x00000080);
			cairo_set_line_width (cr, on ? 3 : 1);
			cairo_stroke (cr);
		}
		cairo_restore (cr);

		for (size_t i = 0; i < _bands.size (); ++i) {
			Band const&  b  = _bands[i];
			const bool   on = b.active (), sel = (int) i == lit;
			const Color  c  = color (i);
			const double x = i * cw, cx = x + cw / 2, f = b.f->get_value ();
			fill_rounded (cr, cx - 19, 5, 38, 20, 5, on ? faded (c, .85) : 0x2c2c2cff);
			shape (cr, b, cx, 15, on ? 0xffffffff : 0x8a8a8aff);
			if (sel) {
				fill_rect (cr, x + 2, T + H, cw - 4, V, faded (c, .16));
			}
			char s[32];
			snprintf (s, sizeof (s), f >= 1000 ? "%.2f kHz" : "%.1f Hz", f >= 1000 ? f / 1000 : f);
			text (cr, s, cx, T + H + 12, 11, on ? c : 0x6a6a6aff, Center, 400);
			if (b.cut) {
				snprintf (s, sizeof (s), "%d dB/Oct", 12 * b.sections ());
			} else {
				snprintf (s, sizeof (s), "%+.1f dB", b.g->get_value ());
			}
			text (cr, s, cx, T + H + 29, 11, on ? 0xdcdcdcff : 0x6a6a6aff, Center);
			if (b.w) {
				const double v = b.w->get_value (), q = b.cut ? v : sqrt (pow (2, v)) / (pow (2, v) - 1);
				snprintf (s, sizeof (s), "%.2f", q);
				text (cr, s, cx, T + H + 46, 11, on ? 0xbbbbbbff : 0x6a6a6aff, Center);
			}
		}

		fill_rounded (cr, 8, h - B + 4, 74, 20, 5, _analyzer ? 0x025ca1ff : _over ? 0x3d3d3dff : 0x2c2c2cff);
		text (cr, _("Analyzer"), 45, h - B + 14, 11.5, 0xecececff, Center);
		text (cr, _("Frequency, Gain / Slope and Q: drag up or down"), w - 10, h - B + 14, 11, 0x7d7d7dff, Right);
		veil (cr, w, h);
	}

	/* ---- analyzer ---- */

	void analyze ()
	{
		if (!_analyzer || !_insert || !get_mapped ()) {
			return;
		}
		const gint64 now = g_get_monotonic_time ();
		if (!_waiting) {
			_waiting = true;
			_asked   = now;
			_insert->collect_signal_for_analysis (4096);
		} else if (now - _asked > 400000) {
			/* the engine is not running */
			for (float& v : _spectrum) {
				v = std::max (-120.f, v - 3);
			}
			queue_draw ();
		}
	}
	void gathered (BufferSet*, BufferSet* out)
	{
		_waiting = false;
		if (!_analyzer || !_insert) {
			return;
		}
		GTKArdour::FFT& t = *_fft;
		t.reset ();
		for (uint32_t i = 0; i < _insert->output_streams ().n_audio (); ++i) {
			t.analyze (out->get_audio (i).data (), GTKArdour::FFT::HANN);
		}
		t.calculate ();
		const double hz = _insert->session ().nominal_sample_rate () / 4096.;
		for (int i = 0; i < points; ++i) {
			const int a = std::max (1, (int) rint (freq_at ((i - .5) / (points - 1)) / hz)), b = std::min<int> (t.bins () - 2, std::max<int> (a, rint (freq_at ((i + .5) / (points - 1)) / hz)));
			float     m = 1e-12;
			for (int k = a; k <= b; ++k) {
				m = std::max (m, t.power_at_bin (k));
			}
			/* treble has less energy: 3 dB for each octave, as usual */
			const float v = 10 * log10f (m) + 6 + 3 * log2 (freq_at (i / (points - 1.)) / 1000);
			_spectrum[i]  = v > _spectrum[i] ? v : std::max (v, _spectrum[i] - 2.2f);
		}
		queue_draw ();
	}

	/* ---- mouse ---- */

	static void put (Control c, double v) { c->set_value (std::max (c->lower (), std::min (c->upper (), v)), Controllable::NoGroup); }

	bool on_button_press_event (GdkEventButton* ev)
	{
		const double x = ev->x / scale (), y = ev->y / scale (), h = T + H + V + B;
		Field        f;
		const int    i = at (x, y, f);
		if (ev->button != 1) {
			return true;
		}
		if (y > h - B) {
			if (ev->type == GDK_BUTTON_PRESS && x > 8 && x < 82) {
				_analyzer = !_analyzer;
				if (_analyzer && !_fft) {
					_fft.reset (new GTKArdour::FFT (4096));
				}
				for (float& v : _spectrum) {
					v = -120;
				}
				queue_draw ();
			}
			return true;
		}
		if (i < 0) {
			return true;
		}
		Band& b = _bands[i];
		_sel    = i;
		if (y < T) {
			if (ev->type == GDK_BUTTON_PRESS && b.on) {
				put (b.on, b.active () ? 0 : 1);
			}
		} else if (ev->type == GDK_2BUTTON_PRESS) {
			release ();
			Control c = f == Freq ? b.f : f == Width ? b.w : b.cut && f == Point ? Control () : b.g;
			if (c) {
				put (c, c->normal ());
			}
		} else if (ev->type == GDK_BUTTON_PRESS) {
			_grab  = i;
			_field = f;
			_x     = x;
			_y     = y;
			_f0    = pos_of (b.f->get_value ());
			_g0    = f == Width && b.w ? b.w->get_value () : b.g->get_value ();
			for (Control c : used (b)) {
				touch (c, true);
			}
		}
		queue_draw ();
		return true;
	}
	/** the controls that move */
	std::vector<Control> used (Band const& b) const
	{
		if (_field == Point) {
			return b.cut ? std::vector<Control> { b.f } : std::vector<Control> { b.f, b.g };
		}
		Control c = _field == Freq ? b.f : _field == Gain ? b.g : b.w;
		return c ? std::vector<Control> { c } : std::vector<Control> ();
	}
	void release ()
	{
		if (_grab >= 0) {
			for (Control c : used (_bands[_grab])) {
				touch (c, false);
			}
			_grab = -1;
		}
	}
	bool on_button_release_event (GdkEventButton*)
	{
		release ();
		queue_draw ();
		return true;
	}
	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		const double x = ev->x / scale (), y = ev->y / scale ();
		if (_grab >= 0) {
			Band&        b  = _bands[_grab];
			const double k  = ev->state & GDK_SHIFT_MASK ? .15 : 1, up = (_y - y) * k;
			switch (_field) {
				case Point:
					put (b.f, freq_at (_f0 + (x - _x) * k / design_width ()));
					if (!b.cut) {
						put (b.g, _g0 + up / (H / 2) * range);
					}
					break;
				case Freq:
					put (b.f, freq_at (_f0 + up / 300));
					break;
				case Gain:
					put (b.g, b.cut ? rint (_g0 + up / 24) : _g0 + up * .1);
					break;
				case Width:
					if (b.w) {
						/* up is narrower: more Q */
						put (b.w, _g0 * pow (2, (b.cut ? up : -up) / 50));
					}
					break;
			}
			return true;
		}
		Field      f;
		const int  i    = at (x, y, f);
		const bool over = y > T + H + V && x > 8 && x < 82;
		if (i != _hover || over != _over) {
			_hover = i;
			_over  = over;
			queue_draw ();
		}
		return false;
	}
	bool on_leave_notify_event (GdkEventCrossing*)
	{
		_hover = -1;
		_over  = false;
		queue_draw ();
		return false;
	}
	/** width of the band */
	bool on_scroll_event (GdkEventScroll* ev)
	{
		Field     f;
		const int i = _grab >= 0 ? _grab : at (ev->x / scale (), ev->y / scale (), f);
		if (i >= 0 && _bands[i].w) {
			const bool up = ev->direction == GDK_SCROLL_UP;
			put (_bands[i].w, _bands[i].w->get_value () * (up != (bool) _bands[i].cut ? 1.1 : 1 / 1.1));
		}
		return true;
	}

	std::vector<Band>               _bands;
	Control                         _master;
	int                             _hover, _grab, _sel;
	Field                           _field;
	double                          _x, _y, _f0, _g0;
	std::shared_ptr<PluginInsert>   _insert;
	std::unique_ptr<GTKArdour::FFT> _fft;
	PBD::ScopedConnection           _connection;
	sigc::connection                _timer;
	bool                            _analyzer, _waiting, _over;
	gint64                          _asked;
	float                           _spectrum[points];
};

PluginControls::PluginControls (std::shared_ptr<PlugInsertBase> p)
	: PlugUIBase (p)
	, _face (0)
{
	if (Eq::suits (p)) {
		_face = new Eq (p);
	} else {
		_face = new Knobs (p);
	}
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
