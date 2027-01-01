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
#include "ardour/audioengine.h"
#include "ardour/amp.h"
#include "ardour/io.h"
#include "ardour/port_set.h"
#include "ardour/route.h"
#include "ardour/send.h"
#include "ardour/sidechain.h"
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
#include "processor_box.h"
#include "timers.h"
#include "ui_config.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

/* the title and two rows, measured in Logic 13 */
static const double row_1 = 38, row_2 = 71, row_h = 24;
/* each of these needs a window that is wide enough. Logic leaves them out too */
static const double copy_w = 451, undo_w = 525, view_w = 348, view_text_w = 620, chain_w = 402;

PluginHeader::Values PluginHeader::_clipboard;
std::string          PluginHeader::_clipboard_id;

PluginHeader::PluginHeader (Gtk::Window& w, PlugUIBase& ui, std::shared_ptr<PlugInsertBase> p)
	: Area (-1, height)
	, _window (w)
	, _ui (ui)
	, _pib (p)
	, _pi (std::dynamic_pointer_cast<PluginInsert> (p))
	, _hover (Nothing)
	, _comparing (false)
	, _changed (false)
	, _still (0)
	, _front (-1)
	, _state (0)
{
	set_size_request (px (min_width), px (height));
	_original = _now = _steady = values ();
	_timer    = Timers::rapid_connect ([this] () {
		remember ();
		size_t h = _pi && _pi->enabled ();
		mix (h, _past.size ());
		mix (h, _future.size ());
		mix (h, _changed);
		mix (h, _clipboard_id == _pib->plugin ()->unique_id ());
		mix (h, UIConfiguration::instance ().get_one_plugin_window_only ());
		mix (h, chain_name ());
		mix (h, _pib->plugin ()->last_preset ().label);
		mix (h, _pib->plugin ()->parameter_changed_since_last_preset ());
		const int front = gtk_window_has_toplevel_focus (_window.gobj ());
		mix (h, front);
		if (front != _front && _window.get_mapped ()) {
			_front = front;
			edge_window (_window, front);
		}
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

/** where each part is. Empty if there is no room for it */
PluginHeader::Box
PluginHeader::box (Part p) const
{
	const double w = design_width ();
	switch (p) {
		case Close:
			return { w - 26, 6, 18, 18 };
		case Power:
			return { 10, 39, 32, 32 };
		case Setting:
			return { 51, row_1, std::max (60., std::min (334., chain () ? w - 231 : w - 18) - 51), row_h };
		case SideChain:
			return chain () ? Box { w - 141, row_1, 123, row_h } : Box ();
		case Before:
			return { 51, row_2, 34, row_h };
		case After:
			return { 85, row_2, 33, row_h };
		case Compare:
			return { 126, row_2, 73, row_h };
		case Copy:
			return w < copy_w ? Box () : Box { 207, row_2, 50, row_h };
		case Paste:
			return w < copy_w ? Box () : Box { 257, row_2, 45, row_h };
		case Undo:
			return w < undo_w ? Box () : Box { 311, row_2, 33, row_h };
		case Redo:
			return w < undo_w ? Box () : Box { 344, row_2, 32, row_h };
		case View:
			return w < view_w ? Box () : Box { w - 141, row_2, 84, row_h };
		case Link:
			return { w - 48, row_2, 30, row_h };
		default:
			return Box ();
	}
}

/** it has an input for another signal, and there is room to choose it */
bool
PluginHeader::chain () const
{
	return design_width () >= chain_w && _pi && _pi->owner () && (_pi->has_sidechain () || _pi->sidechain_input_pins ().n_audio () > 0);
}

/** what is sent from @p r to the Side Chain of this plug-in */
static std::shared_ptr<IOProcessor>
chain_send (std::shared_ptr<Route> r, std::shared_ptr<PluginInsert> to)
{
	std::shared_ptr<Processor> p;
	for (uint32_t i = 0; to->sidechain_input () && (p = r->nth_send (i)); ++i) {
		std::shared_ptr<IOProcessor> s = std::dynamic_pointer_cast<IOProcessor> (p);
		if (s && s->output () && s->output ()->connected_to (to->sidechain_input ())) {
			return s;
		}
	}
	return std::shared_ptr<IOProcessor> ();
}

std::string
PluginHeader::chain_name () const
{
	Route* own = _pi && _pi->has_sidechain () ? dynamic_cast<Route*> (_pi->owner ()) : 0;
	if (own) {
		std::shared_ptr<RouteList const> all = own->session ().get_routes ();
		for (auto const& r : *all) {
			if (chain_send (r, _pi)) {
				return r->name ();
			}
		}
	}
	return _("None");
}

void
PluginHeader::set_chain (std::shared_ptr<Route> from)
{
	Route* own = dynamic_cast<Route*> (_pi->owner ());
	if (!own || own->session ().actively_recording ()) {
		return;
	}
	Session&                         s   = own->session ();
	std::shared_ptr<RouteList const> all = s.get_routes ();
	for (auto const& r : *all) {
		if (std::shared_ptr<IOProcessor> old = chain_send (r, _pi)) {
			r->remove_processor (old);
		}
	}
	std::shared_ptr<Processor> me = _pi;
	if (!own->add_remove_sidechain (me, (bool) from) || !from || !_pi->sidechain_input ()) {
		return;
	}
	std::shared_ptr<Send> send (new Send (s, from->pannable (), from->mute_master ()));
	try {
		PBD::Mutex::Lock lm (AudioEngine::instance ()->process_lock ());
		send->output ()->ensure_io (from->amp ()->input_streams (), false);
	} catch (AudioEngine::PortRegistrationFailure&) {
		notice (_("The Side Chain could not be connected"));
		return;
	}
	send->output ()->set_pretty_name (string_compose ("Side Chain %1", from->name ()));
	std::shared_ptr<PortSet const> to = _pi->sidechain_input ()->ports (), out = send->output ()->ports ();
	const uint32_t                 n = out->num_ports (DataType::AUDIO), m = to->num_ports (DataType::AUDIO);
	for (uint32_t i = 0; n && m && i < std::max (n, m); ++i) {
		to->port (DataType::AUDIO, i % m)->connect (&*out->port (DataType::AUDIO, i % n));
	}
	send->set_remove_on_disconnect (true);
	from->add_processor (send, PreFader);
}

void
PluginHeader::chain_menu ()
{
	Gtk::Menu*                       m   = fresh (_menu);
	Route*                           own = dynamic_cast<Route*> (_pi->owner ());
	const std::string                now = chain_name ();
	std::shared_ptr<RouteList const> all = own->session ().get_routes ();
	RouteList                        list (*all);
	list.sort (Stripable::Sorter (true));
	check_item (*m, _("None"), !_pi->has_sidechain () || now == _("None"), [this] () { set_chain (std::shared_ptr<Route> ()); });
	separator (*m);
	for (auto const& r : list) {
		if (&*r == own || r->is_master () || r->is_monitor () || r->is_auditioner () || !r->amp ()->input_streams ().n_audio () || own->feeds (r)) {
			continue;
		}
		check_item (*m, r->name (), r->name () == now, [this, r] () { set_chain (r); });
	}
	const Box b = box (SideChain);
	popup_below (*m, *this, b.x, b.y + b.h);
}

/** a movement of a control that has ended is a step that Undo takes back */
void
PluginHeader::remember ()
{
	if (!get_mapped ()) {
		return;
	}
	const Values v = values ();
	_changed       = v != _original;
	if (v != _now) {
		_now   = v;
		_still = 0;
	} else if (_now != _steady && ++_still >= 3) {
		_past.push_back (_steady);
		if (_past.size () > 100) {
			_past.erase (_past.begin ());
		}
		_future.clear ();
		_steady = _now;
	}
}

void
PluginHeader::undo (bool forward)
{
	std::vector<Values>&from = forward ? _future : _past, &to = forward ? _past : _future;
	if (from.empty ()) {
		return;
	}
	to.push_back (_steady);
	const Values v = from.back ();
	from.pop_back ();
	apply (v);
	_now = _steady = values ();
}

/** the name that Logic gives to it */
static char const* const default_name = "#default";

bool
load_default (std::shared_ptr<PlugInsertBase> p)
{
	const Plugin::PresetRecord* r = p && p->plugin () ? p->plugin ()->preset_by_label (default_name) : 0;
	return r && r->user && p->load_preset (*r);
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
	for (int p = Close; p <= Link; ++p) {
		const Box b = box ((Part) p);
		if (b.w > 0 && x >= b.x && x < b.x + b.w && y >= b.y && y < b.y + b.h) {
			return (Part) p;
		}
	}
	return Nothing;
}

void
PluginHeader::paint (cairo_t* cr, double w, double h)
{
	const Color back = 0x1f1f1fff, own = 0x333333ff, hot = 0x404040ff, blue = 0x0a62d8ff, dim = 0x666666ff;
	fill_rect (cr, 0, 0, w, h, back);
	fill_rect (cr, 0, h - 1, w, 1, 0x000000ff);

	close_light (cr, w - 17, 15, _hover == Close);
	std::string name = _pib->plugin ()->name ();
	if (_pi && _pi->owner ()) {
		if (Route* r = dynamic_cast<Route*> (_pi->owner ())) {
			name = r->is_master () && r->name () == "Master" ? "Stereo Out" : r->name ();
		}
	}
	text (cr, name, w / 2, 15, 13, 0xffffffff, Center, 600, w - 80);

	const bool on = !_pi || _pi->enabled ();
	cairo_new_path (cr);
	cairo_arc (cr, 26, 55, 16, 0, 2 * M_PI);
	set_color (cr, on ? blue : _hover == Power ? hot : own);
	cairo_fill (cr);
	icon (cr, "encendido", 16.5, 45.5, 19, 0xffffffff, on ? blue : own);

	/* its corners are round only where nothing is joined to it */
	auto face = [&] (Part p, bool first, bool last, bool lit, bool works) {
		const Box   b = box (p);
		const Color c = lit ? 0x0a7affff : _hover == p && works ? hot : own;
		if (b.w <= 0) {
			return b;
		}
		fill_rounded (cr, b.x, b.y, b.w, b.h, 5, c);
		if (!first) {
			fill_rect (cr, b.x, b.y, 6, b.h, c);
			fill_rect (cr, b.x, b.y + 5, 1, b.h - 10, 0x4a4a4aff);
		}
		if (!last) {
			fill_rect (cr, b.x + b.w - 6, b.y, 6, b.h, c);
		}
		return b;
	};
	auto line = [&] (double x, double y, double dx, double dy, Color c) {
		cairo_new_path (cr);
		cairo_move_to (cr, x - dx, y - dy);
		dx < dy ? cairo_line_to (cr, x + dx, y) : cairo_line_to (cr, x, y + dy);
		dx < dy ? cairo_line_to (cr, x - dx, y + dy) : cairo_line_to (cr, x + dx, y - dy);
		cairo_set_line_width (cr, 1.5);
		cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
		cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
		set_color (cr, c);
		cairo_stroke (cr);
	};
	auto button = [&] (Part p, std::string const& s, bool first, bool last, bool lit, bool works) {
		const Box b = face (p, first, last, lit, works);
		if (b.w > 0) {
			text (cr, s, b.x + b.w / 2, b.y + 12, 13, works ? 0xffffffff : dim, Center, 400, b.w - 8);
		}
	};

	std::string set = _pib->plugin ()->last_preset ().label;
	const bool  any = !set.empty ();
	if (!any) {
		set = _("Manual");
	} else if (_pib->plugin ()->parameter_changed_since_last_preset ()) {
		set += "*";
	}
	Box b = face (Setting, true, true, false, true);
	text (cr, set, b.x + 7, b.y + 12, 13, any ? 0xecececff : dim, Left, 400, b.w - 32);
	line (b.x + b.w - 9, b.y + 12, 3.5, 1.8, any ? 0xbbbbbbff : dim);

	b = face (SideChain, true, true, false, true);
	if (b.w > 0) {
		text (cr, _("Side Chain:"), b.x - 5, b.y + 12, 13, 0xb4b4b4ff, Right, 400);
		text (cr, chain_name (), b.x + 12, b.y + 12, 13, 0xffffffff, Left, 400, b.w - 36);
		icon (cr, "sube_baja", b.x + b.w - 17, b.y + 5, 14, 0xffffffff);
	}

	b = face (Before, true, false, false, true);
	line (b.x + b.w / 2, b.y + 12, -2.5, 5, 0xffffffff);
	b = face (After, false, true, false, true);
	line (b.x + b.w / 2, b.y + 12, 2.5, 5, 0xffffffff);
	button (Compare, _("Compare"), true, true, _changed, _changed || _comparing);
	button (Copy, _("Copy"), true, false, false, true);
	button (Paste, _("Paste"), false, true, false, _clipboard_id == _pib->plugin ()->unique_id ());
	b = face (Undo, true, false, false, !_past.empty ());
	if (b.w > 0) {
		icon (cr, "deshacer", b.x + 9, b.y + 5, 14, _past.empty () ? dim : 0xffffffff, own);
	}
	b = face (Redo, false, true, false, !_future.empty ());
	if (b.w > 0) {
		icon (cr, "rehacer", b.x + 9, b.y + 5, 14, _future.empty () ? dim : 0xffffffff, own);
	}

	b = face (View, true, true, false, true);
	if (b.w > 0) {
		if (w >= view_text_w) {
			text (cr, _("View:"), b.x - 5, b.y + 12, 13, 0xb4b4b4ff, Right, 400);
		}
		text (cr, own_face () ? _("Editor") : _("Controls"), b.x + 12, b.y + 12, 13, 0xffffffff, Left, 400, b.w - 30);
		line (b.x + b.w - 13, b.y + 12, 3.5, 1.8, 0xffffffff);
	}
	b = face (Link, true, true, UIConfiguration::instance ().get_one_plugin_window_only (), true);
	icon (cr, "enlace", b.x + 8, b.y + 5, 14, 0xffffffff, own);
}

/** it is seen as its maker drew it, and not with the knobs of this program */
bool
PluginHeader::own_face () const
{
	const std::string id = _pib->plugin ()->unique_id ();
	return !dynamic_cast<PluginControls*> (&_ui) || id == "urn:ardour:a-eq" || id == "urn:openlogic:quicksampler";
}

/** Controls, or Editor */
void
PluginHeader::view_menu ()
{
	Gtk::Menu* m      = fresh (_menu);
	const bool editor = _pib->plugin ()->has_editor ();
	auto       change = [this] (bool e) {
		std::shared_ptr<PluginInsert> p = _pi;
		if (!p) {
			return;
		}
		/* this window goes away, and another one takes its place */
		Glib::signal_idle ().connect_once ([p, e] () {
			ProcessorWindowProxy* w = dynamic_cast<ProcessorWindowProxy*> (p->window_proxy ());
			if (w) {
				w->set_custom_ui_mode (e);
				w->show_the_right_window ();
			}
		});
	};
	if (editor || !own_face ()) {
		check_item (*m, _("Controls"), !own_face (), [change] () { change (false); });
	}
	if (editor || own_face ()) {
		check_item (*m, _("Editor"), own_face (), [change] () { change (true); });
	}
	separator (*m);
	if (_pi) {
		item (*m, _("Inputs and Outputs\u2026"), [this] () { _ui.manage_pins (); });
		item (*m, _("Latency\u2026"), [this] () { _ui.latency_button_clicked (); });
	}
	if (_ui.non_gtk_gui ()) {
		item (*m, _("Send Keyboard to Plug-in"), [this] () { _ui.KeyboardFocused (true); });
	}
	const Box b = box (View);
	popup_below (*m, *this, b.x, b.y + b.h);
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

	item (*m, _("Undo"), [this] () { undo (false); }, !_past.empty ());
	item (*m, _("Redo"), [this] () { undo (true); }, !_future.empty ());
	separator (*m);
	item (*m, _("Next"), [this] () { step (1); }, !all.empty ());
	item (*m, _("Previous"), [this] () { step (-1); }, !all.empty ());
	separator (*m);
	item (*m, _("Copy"), [this] () { copy (); });
	item (*m, _("Paste"), [this] () { paste (); }, _clipboard_id == _pib->plugin ()->unique_id ());
	separator (*m);
	item (*m, _("Save"), [this] () { _ui.save_plugin_setting (); }, own);
	item (*m, _("Save As\u2026"), [this] () { _ui.add_plugin_setting (); });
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
	item (*m, _("Delete"), [this] () { _ui.delete_plugin_setting (); }, own);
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
	popup_below (*m, *this, 51, row_1 + row_h);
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
			if (ev->y / scale () < height) {
				_window.begin_move_drag (ev->button, (int) ev->x_root, (int) ev->y_root, ev->time);
			}
			break;
		case Close:
			_window.hide ();
			return true;
		case Link:
			/* the next one that is opened takes the place of this one */
			UIConfiguration::instance ().set_one_plugin_window_only (!UIConfiguration::instance ().get_one_plugin_window_only ());
			break;
		case SideChain:
			chain_menu ();
			break;
		case View:
			view_menu ();
			break;
		case Undo:
			undo (false);
			break;
		case Redo:
			undo (true);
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
			} else if (!_changed) {
				return true;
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
	: Area (-1, height)
	, _window (w)
	, _name (effect_name (n))
	, _resizable (r)
{
}

void
PluginFooter::paint (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x1f1f1fff);
	text (cr, _name, w / 2, h / 2, 18, 0xe6e6e6ff, Center, 400, w - 60);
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
	const std::string id = p->plugin ()->unique_id ();
	const bool        qs = id == "urn:openlogic:quicksampler";
	_face = id == "urn:ardour:a-eq" ? channel_eq (p) : qs ? quick_sampler (p) : new Knobs (p);
	const double max_h = 560;
	int          rw = 0, rh = 0;
	_face->get_size_request (rw, rh);
	if (rh > px (max_h) && !qs) {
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
