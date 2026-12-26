/*
 * OpenLogic - the Mixer
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "ardour/mute_control.h"
#include "ardour/rc_configuration.h"
#include "ardour/route.h"
#include "ardour/selection.h"
#include "ardour/session.h"
#include "ardour/track.h"

#include "editor.h"
#include "logic_dialogs.h"
#include "logic_menus.h"
#include "logic_sends.h"
#include "logic_strip.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

static const double bar_h     = 40;
static const double labels_w  = 84;
static const double channel_w = 75;

static void
paint_labels (cairo_t* cr, double w, double h, Strip::Slots const& n)
{
	const Strip::Rows r = Strip::rows (Strip::Mixer, n);
	fill_rect (cr, 0, 0, w, h, 0x222222ff);
	auto put = [&] (double yc, char const* s) { text (cr, s, w - 9, yc, 11.5, 0x9b9b9bff, Right); };
	put (r.setting + 10, _("Setting"));
	put (r.eq + 15, _("EQ"));
	if (n.midi > 0) {
		put (r.midi + 10, _("MIDI FX"));
	}
	put (r.input + 10, _("Input"));
	put (r.fx + 10, _("Audio FX"));
	put (r.sends + 10, _("Sends"));
	put (r.output + 10, _("Output"));
	put (r.group + 10, _("Group"));
	put (r.mode + 10, _("Automation"));
	put (r.icon + 14, _("Track Icon"));
	put (r.pan + 21, _("Pan"));
	put (r.db + 10.5, _("dB"));
	put (r.mute + 10.5, _("Mute / Solo"));
	put (r.name + 13, _("Name"));
}

class MixerPanel::Overview : public Area
{
public:
	Overview (MixerPanel& p)
		: Area (-1, 34)
		, _p (p)
		, _state (0)
	{
		_timer = Timers::smooth_connect ([this] () {
			if (!get_mapped ()) {
				return;
			}
			size_t h = _p._strips.size ();
			for (Strip* s : _p._strips) {
				mix (h, (int) rint (Strip::meter_pos (std::max (s->_level[0], s->_level[1])) * 26 * scale ()));
				mix (h, s->route () && s->route ()->is_selected ());
			}
			mix (h, _p._hscroll.get_hadjustment ()->get_value ());
			mix (h, _p._hscroll.get_hadjustment ()->get_page_size ());
			if (h != _state) {
				_state = h;
				queue_draw ();
			}
		});
	}
	~Overview () { _timer.disconnect (); }

private:
	double each () const { return std::min (14., (design_width () - 16) / std::max<size_t> (1, _p._strips.size ())); }
	void   paint (cairo_t* cr, double w, double h)
	{
		const double     e = each ();
		Gtk::Adjustment* a = _p._hscroll.get_hadjustment ();
		fill_rect (cr, 0, 0, w, h, 0x1c1c1cff);
		fill_rect (cr, 0, h - 1, w, 1, 0x0a0a0aff);
		if (a->get_upper () > a->get_page_size () + 1) {
			/* what is seen below */
			const double all = e * _p._strips.size ();
			fill_rounded (cr, 8 + a->get_value () / a->get_upper () * all - 1, 2, a->get_page_size () / a->get_upper () * all + 2, h - 5, 4, 0xffffff1c);
		}
		for (size_t i = 0; i < _p._strips.size (); ++i) {
			Strip const* s = _p._strips[i];
			if (!s->route ()) {
				continue;
			}
			const double x = 8 + i * e, b = std::max (1.5, (e - 3) / 2);
			for (int c = 0; c < 2; ++c) {
				const double l = Strip::meter_pos (s->_level[c]) * 26;
				fill_rect (cr, x + c * (b + .5), 4, b, 26, s->route ()->is_selected () ? 0x3d3d3dff : 0x0c0c0cff);
				fill_rect (cr, x + c * (b + .5), 30 - l, b, l, s->_level[c] > 0 ? 0xe5453bff : s->_level[c] > -6 ? 0xe3cf3cff : 0x3fae5fff);
			}
		}
	}
	bool on_button_press_event (GdkEventButton* ev)
	{
		const int        i = (int) floor ((ev->x / scale () - 8) / each ());
		Gtk::Adjustment* a = _p._hscroll.get_hadjustment ();
		if (ev->button == 1 && i >= 0 && i < (int) _p._strips.size ()) {
			const double at = a->get_upper () * (i + .5) / _p._strips.size () - a->get_page_size () / 2;
			a->set_value (std::max (0., std::min (a->get_upper () - a->get_page_size (), at)));
			if (_p._strips[i]->route ()) {
				_p._session->selection ().select_stripable_and_maybe_group (_p._strips[i]->route (), SelectionSet, false, true);
			}
		}
		return true;
	}

	MixerPanel&      _p;
	size_t           _state;
	sigc::connection _timer;
};

MixerPanel::MixerPanel ()
	: _bar (bar_h, 12, 12, 9)
	, _labels (labels_w, 100, [this] (cairo_t* cr, double w, double h) { paint_labels (cr, w, h, _slots); })
	, _slots ({ 0, 3, 2 })
	, _view (All)
	, _shape (0)
	, _bottom (true)
{
	_bar.set_background (0x222222ff);
	_bar.set_edges (0x0a0a0aff, 0);
	_menus = _bar.add (new Group (Group::Segments));
	_menus->add_text (_("Edit"), "", sigc::mem_fun (*this, &MixerPanel::edit_menu), true);
	_menus->add_text (_("Options"), "", sigc::mem_fun (*this, &MixerPanel::options_menu), true);
	_menus->add_text (_("View"), "", sigc::mem_fun (*this, &MixerPanel::view_menu), true);
	_sends = _bar.add (new Group (Group::Segments));
	_sends->add ("encendido", _("Sends on Faders\nThe faders show the level of a send. Tracks without that send have no fader."), [this] () {
		if (Sends::on_faders ()) {
			Sends::set_on_faders (std::shared_ptr<Route> ());
		} else if (_session) {
			const Buses::Map       used = Sends::used (*_session);
			std::shared_ptr<Route> last = _last_send.lock ();
			for (auto const& b : used) {
				if (!Sends::on_faders () || b.second == last) {
					Sends::set_on_faders (b.second);
				}
			}
		}
		update ();
	}, 0xa07c1eff);
	_sends->add_text (_("Sends on Faders"), "", sigc::mem_fun (*this, &MixerPanel::sends_menu), true);
	_sends->set_min_bar (900);
	_bar.add_space ();
	_view_group = _bar.add (new Group (Group::Segments));
	char const* const views[] = { _("Single"), _("Tracks"), _("All") };
	for (int i = 0; i < 3; ++i) {
		_view_group->add_text (views[i], "", [this, i] () {
			_view = (View) i;
			update ();
		}, false, 74);
		_view_group->set_on_color (i, 0x025ca1ff);
	}
	_bar.add_space ();
	_filters = _bar.add (new Group (Group::Segments));
	struct {
		char const* n;
		double      w;
	} const f[] = { { _("Audio"), 52.6 }, { _("Inst"), 41.1 }, { _("Aux"), 41.5 }, { _("Output"), 61.1 }, { _("Master/VCA"), 90.1 } };
	for (int i = 0; i < 5; ++i) {
		_filters->add_text (f[i].n, "", [this, i] () {
			_filters->set_active (i, !_filters->get_active (i));
			update ();
		}, false, f[i].w);
		_filters->set_on_color (i, 0x025ca1ff);
		_filters->set_active (i, true);
	}

	_hscroll.set_policy (Gtk::POLICY_AUTOMATIC, Gtk::POLICY_NEVER);
	_hscroll.set_shadow_type (Gtk::SHADOW_NONE);
	_hscroll.add (_strips_box);
	if (Gtk::Viewport* v = dynamic_cast<Gtk::Viewport*> (_hscroll.get_child ())) {
		v->set_shadow_type (Gtk::SHADOW_NONE);
		v->set_name ("LogicPanel");
	}
	_row.pack_start (_labels, false, false);
	_row.pack_start (_hscroll, true, true);
	_vscroll.set_policy (Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
	_vscroll.set_shadow_type (Gtk::SHADOW_NONE);
	_vscroll.add (_row);
	if (Gtk::Viewport* v = dynamic_cast<Gtk::Viewport*> (_vscroll.get_child ())) {
		v->set_shadow_type (Gtk::SHADOW_NONE);
		v->set_name ("LogicPanel");
	}
	_hscroll.add_events (Gdk::SCROLL_MASK);
	_hscroll.signal_scroll_event ().connect (sigc::mem_fun (*this, &MixerPanel::wheel), false);
	/* starts at the bottom, where the faders are, and stays there */
	_vscroll.get_vadjustment ()->signal_changed ().connect (sigc::track_obj ([this] () {
		if (_bottom) {
			Gtk::Adjustment* a = _vscroll.get_vadjustment ();
			a->set_value (std::max (0., a->get_upper () - a->get_page_size ()));
		}
	}, *this));
	_vscroll.get_vadjustment ()->signal_value_changed ().connect (sigc::track_obj ([this] () {
		Gtk::Adjustment* a = _vscroll.get_vadjustment ();
		if (_vscroll.get_mapped ()) {
			_bottom = a->get_value () >= a->get_upper () - a->get_page_size () - 2;
		}
	}, *this));

	_overview = Gtk::manage (new Overview (*this));
	pack_start (_bar, false, false);
	pack_start (*_overview, false, false);
	pack_start (_vscroll, true, true);
	show_all ();
	_timer = Timers::rapid_connect (sigc::mem_fun (*this, &MixerPanel::update));
}

MixerPanel::~MixerPanel ()
{
	_timer.disconnect ();
}

void
MixerPanel::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
	_shape = 0;
	Sends::set_on_faders (std::shared_ptr<Route> ());
	if (!s) {
		for (Strip* k : _strips) {
			k->set_route (std::shared_ptr<Route> ());
		}
	}
}

void
MixerPanel::on_map ()
{
	Gtk::VBox::on_map ();
	update ();
}

bool
MixerPanel::wheel (GdkEventScroll* ev)
{
	Gtk::Adjustment* a = 0;
	double           d = 0;
	if (ev->direction == GDK_SCROLL_LEFT || ev->direction == GDK_SCROLL_RIGHT || (ev->state & GDK_SHIFT_MASK)) {
		a = _hscroll.get_hadjustment ();
		d = ev->direction == GDK_SCROLL_LEFT || ev->direction == GDK_SCROLL_UP ? -1 : 1;
	} else {
		a = _vscroll.get_vadjustment ();
		d = ev->direction == GDK_SCROLL_UP ? -1 : 1;
	}
	a->set_value (std::min (a->get_upper () - a->get_page_size (), std::max (a->get_lower (), a->get_value () + d * px (60))));
	return true;
}

void
MixerPanel::update ()
{
	for (int i = 0; i < 3; ++i) {
		_view_group->set_active (i, _view == i);
	}
	std::shared_ptr<Route> to = Sends::on_faders ();
	if (to && to != _last_send.lock ()) {
		_last_send = to;
	}
	_sends->set_active (0, to != 0);
	_sends->set_text (1, to ? Buses::name (Buses::number (to)) : std::string (_("Sends on Faders")));
	if (!_session || _session->deletion_in_progress () || !get_mapped ()) {
		return;
	}
	rebuild ();
}

void
MixerPanel::rebuild ()
{
	struct Channel {
		std::shared_ptr<Route> r;
		bool                   master;
	};
	std::vector<Channel> v;

	RouteList all = *_session->get_routes ();
	all.sort (Stripable::Sorter (true));
	std::shared_ptr<Route> out = _session->master_out ();

	bool selected = false;
	for (auto const& r : all) {
		selected = selected || (r->is_selected () && !r->is_singleton ());
	}
	for (auto const& r : all) {
		if (r->is_singleton () || r->is_auditioner ()) {
			continue;
		}
		const bool midi = r->presentation_info ().flags () & PresentationInfo::MidiTrack;
		const bool bus  = !is_strip_track (r);
		if (_view == Single && selected && !r->is_selected ()) {
			continue;
		}
		if (_view != All && r->presentation_info ().hidden ()) {
			continue;
		}
		if (!_filters->get_active (bus ? 2 : midi ? 1 : 0)) {
			continue;
		}
		v.push_back ({ r, false });
	}
	if (out) {
		if (_filters->get_active (3)) {
			v.push_back ({ out, false });
		}
		if (_filters->get_active (4) && _view != Single && Config->get_use_master_volume () && out->volume_control ()) {
			v.push_back ({ out, true });
		}
	}

	Strip::Slots n = { 0, 3, 2 };
	size_t       h = 0;
	for (auto const& c : v) {
		if (!c.master) {
			Strip::count (c.r, n);
		}
		mix (h, c.r->id ().to_s ());
		mix (h, c.master);
	}
	mix (h, n.midi);
	mix (h, n.fx);
	mix (h, n.sends);
	mix (h, v.size ());
	if (h == _shape) {
		return;
	}
	_shape = h;
	_slots = n;

	while (_strips.size () > v.size ()) {
		_strips_box.remove (*_strips.back ());
		delete _strips.back ();
		_strips.pop_back ();
	}
	while (_strips.size () < v.size ()) {
		Strip* s = new Strip (Strip::Mixer);
		_strips_box.pack_start (*s, false, false);
		s->show ();
		_strips.push_back (s);
	}
	for (size_t i = 0; i < v.size (); ++i) {
		_strips[i]->set_rows (n);
		_strips[i]->set_route (v[i].r, v[i].master);
	}
	_labels.set_design_size (labels_w, Strip::height_for (Strip::Mixer, n));
	_labels.queue_draw ();
}

void
MixerPanel::edit_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	action_item (*m, "Editing", "undo", _("Undo"));
	action_item (*m, "Editing", "redo", _("Redo"));
	separator (*m);
	item (*m, _("Select All Channel Strips"), [this] () {
		if (_session) {
			for (Strip* s : _strips) {
				if (s->route () && !s->is_master_channel ()) {
					_session->selection ().select_stripable_and_maybe_group (s->route (), SelectionAdd, false, true);
				}
			}
		}
	});
	item (*m, _("Deselect All"), [this] () {
		if (_session) {
			_session->selection ().clear_stripables ();
		}
	});
	item (*m, _("Invert Selection"), [this] () { select ([] (std::shared_ptr<Route> r) { return !r->is_selected (); }); });
	separator (*m);
	auto flag = [] (PresentationInfo::Flag f) { return [f] (std::shared_ptr<Route> r) { return (r->presentation_info ().flags () & f) != 0; }; };
	item (*m, _("Select Audio Channel Strips"), [this, flag] () { select (flag (PresentationInfo::AudioTrack)); });
	item (*m, _("Select Instrument Channel Strips"), [this, flag] () { select (flag (PresentationInfo::MidiTrack)); });
	item (*m, _("Select Auxiliary Channel Strips"), [this] () { select ([] (std::shared_ptr<Route> r) { return !is_strip_track (r) && !r->is_master (); }); });
	item (*m, _("Select Output Channel Strips"), [this] () { select ([] (std::shared_ptr<Route> r) { return r->is_master (); }); });
	item (*m, _("Select Equal-Colored Channel Strips"), [this] () {
		std::vector<uint32_t> colors;
		for (Strip* s : _strips) {
			if (s->route () && s->route ()->is_selected ()) {
				colors.push_back (s->route ()->presentation_info ().color ());
			}
		}
		select ([colors] (std::shared_ptr<Route> r) { return std::find (colors.begin (), colors.end (), r->presentation_info ().color ()) != colors.end (); });
	});
	item (*m, _("Select Muted Channel Strips"), [this] () { select ([] (std::shared_ptr<Route> r) { return r->mute_control ()->muted_by_self (); }); });
	separator (*m);
	item (*m, _("Clear Overload Flag"), [] () { Strip::reset_peaks (); });
	_menus->menu_below (*m);
}

void
MixerPanel::options_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	item (*m, _("Create New Auxiliary Channel Strip"), [this] () {
		if (!_session) {
			return;
		}
		/* it listens to the first bus that is free */
		const Buses::Map used = Buses::all (*_session);
		int              n    = 1;
		while (used.count (n)) {
			++n;
		}
		if (n <= Buses::count) {
			Buses::create (*_session, n);
		}
	}, _session != 0);
	action_item (*m, "Editor", "logic-create-stack", _("Create Track Stack for Selected Channel Strips…"));
	separator (*m);
	action_item (*m, "Window", "toggle-bundle-manager", _("I/O Labels…"));
	action_item (*m, "Main", "cancel-solo", _("Solo Off"));
	action_item (*m, "Window", "toggle-audio-midi-setup", _("Audio/MIDI Setup…"));
	_menus->menu_below (*m, _menus->left_of (1));
}

void
MixerPanel::select (std::function<bool (std::shared_ptr<Route>)> f)
{
	if (!_session) {
		return;
	}
	/* first the list: the selection changes what is asked for */
	std::vector<std::shared_ptr<Route>> l;
	for (Strip* s : _strips) {
		if (s->route () && !s->is_master_channel () && f (s->route ())) {
			l.push_back (s->route ());
		}
	}
	_session->selection ().clear_stripables ();
	for (auto const& r : l) {
		_session->selection ().select_stripable_and_maybe_group (r, SelectionAdd, false, true);
	}
}

void
MixerPanel::sends_menu ()
{
	Gtk::Menu*             m   = fresh (_menu);
	std::shared_ptr<Route> now = Sends::on_faders ();
	check_item (*m, _("Off"), !now, [this] () {
		Sends::set_on_faders (std::shared_ptr<Route> ());
		update ();
	});
	separator (*m);
	const Buses::Map used = _session ? Sends::used (*_session) : Buses::Map ();
	for (auto const& b : used) {
		std::weak_ptr<Route> w (b.second);
		check_item (*m, Buses::name (b.first) + " \u2192 " + b.second->name (), b.second == now, [this, w] () {
			Sends::set_on_faders (w.lock ());
			update ();
		});
		dynamic_cast<Gtk::MenuItem&> (m->items ().back ()).set_use_underline (false);
	}
	if (used.empty ()) {
		item (*m, _("No sends"), [] () {}, false);
	}
	_sends->menu_below (*m, _sends->left_of (1));
}

void
MixerPanel::view_menu ()
{
	Gtk::Menu*        m       = fresh (_menu);
	char const* const views[] = { _("Single"), _("Tracks"), _("All") };
	for (int i = 0; i < 3; ++i) {
		check_item (*m, views[i], _view == i, [this, i] () {
			_view = (View) i;
			update ();
		});
	}
	separator (*m);
	check_item (*m, _("Level Overview"), _overview->get_visible (), [this] () { _overview->get_visible () ? _overview->hide () : _overview->show (); });
	_menus->menu_below (*m, _menus->left_of (2));
}

} // namespace Logic
