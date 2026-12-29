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
#include <set>

#include "ardour/io.h"
#include "ardour/mute_control.h"
#include "ardour/panner_shell.h"
#include "ardour/rc_configuration.h"
#include "ardour/route.h"
#include "ardour/route_group.h"
#include "ardour/selection.h"
#include "ardour/session.h"
#include "ardour/track.h"

#include "editor.h"
#include "logic_buses.h"
#include "logic_dialogs.h"
#include "logic_library.h"
#include "logic_menus.h"
#include "logic_stacks.h"
#include "logic_strip.h"
#include "logic_vca.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

static const double bar_h     = 40;
static const double labels_w  = 92;

/** the kinds of channel strips, in the order of the filters */
enum Kind { AudioKind, InstKind, AuxKind, BusKind, InputKind, OutputKind, MasterKind, MidiKind, Kinds };

static Kind
kind_of (std::shared_ptr<Route> r)
{
	if (r->is_master ()) {
		return OutputKind;
	}
	if (!is_strip_track (r)) {
		return AuxKind;
	}
	if (r->presentation_info ().flags () & PresentationInfo::MidiTrack) {
		return r->the_instrument () || r->n_outputs ().n_audio () ? InstKind : MidiKind;
	}
	return AudioKind;
}

static void
paint_labels (cairo_t* cr, double w, double h, Strip::Count const& n)
{
	const Strip::Rows r = Strip::rows (Strip::Mixer, n);
	fill_rect (cr, 0, 0, w, h, 0x222222ff);
	auto put = [&] (double yc, char const* s) { text (cr, s, w - 9, yc, 11.5, 0x9b9b9bff, Right); };
	put (r.device + 10, _("Audio Device"));
	put (r.setting + 10, _("Setting"));
	put (r.reduction + 3, _("Gain Reduction"));
	put (r.eq + 15, _("EQ"));
	put (r.midi + 10, _("MIDI FX"));
	put (r.input + 10, _("Input"));
	put (r.fx + 10, _("Audio FX"));
	put (r.sends + 10, _("Sends"));
	put (r.output + 10, _("Output"));
	put (r.group + 10, _("Group"));
	put (r.mode + 10, _("Automation"));
	put (r.icon + 14, _("Track Icon"));
	put (r.pan + 21, _("Pan"));
	put (r.vca + 10, _("VCA"));
	put (r.db + 10.5, _("dB"));
	put (r.mute + 10.5, _("Mute / Solo"));
	put (r.number + 8, _("Track Number"));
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
	, _labels (labels_w, 100, [this] (cairo_t* cr, double w, double h) { paint_labels (cr, w, h, _count); })
	, _view (Tracks)
	, _shape (0)
	, _bottom (true)
	, _legend (true)
	, _follow (true)
	, _only_sends (false)
	, _folders (true)
{
	_bar.set_background (0x222222ff);
	_bar.set_edges (0x0a0a0aff, 0);
	_menus = _bar.add (new Group (Group::Segments));
	_menus->add_text (_("Edit"), "", sigc::mem_fun (*this, &MixerPanel::edit_menu), true);
	_menus->add_text (_("Options"), "", sigc::mem_fun (*this, &MixerPanel::options_menu), true);
	_menus->add_text (_("View"), "", sigc::mem_fun (*this, &MixerPanel::view_menu), true);
	_bar.add (new Label (_("Sends on Faders:"), 0xa3a3a3ff));
	_sends = _bar.add (new Group (Group::Segments));
	_sends->add ("encendido", _("Sends on Faders\nThe faders show the level of the sends to a bus."), [this] () {
		int bus = 0;
		if (!Buses::on_faders () && _session) {
			const std::vector<int> v = Buses::in_use (*_session);
			bus = Buses::last_on_faders ();
			if (std::find (v.begin (), v.end (), bus) == v.end ()) {
				bus = v.empty () ? 0 : v.front ();
			}
			if (!bus) {
				notice (_("No channel strip has a send yet"));
			}
		}
		Buses::set_on_faders (bus);
		update ();
	});
	_sends->set_on_color (0, 0x9b8007ff);
	_sends->add_text (_("Off"), "", sigc::mem_fun (*this, &MixerPanel::sends_menu), true, 140);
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
	} const f[] = { { _("Audio"), 52.6 }, { _("Inst"), 41.1 }, { _("Aux"), 41.5 }, { _("Bus"), 41.5 }, { _("Input"), 50 }, { _("Output"), 58 }, { _("Master/VCA"), 85 }, { _("MIDI"), 45 } };
	for (int i = 0; i < Kinds; ++i) {
		_filters->add_text (f[i].n, "", [this, i] () {
			if (_view != Single) {
				_filters->set_active (i, !_filters->get_active (i));
				update ();
			}
		}, false, f[i].w);
		_filters->set_on_color (i, 0x025ca1ff);
		_filters->set_active (i, true);
	}
	_widths = _bar.add (new Group (Group::Segments));
	for (int i = 0; i < 2; ++i) {
		_widths->add ("pistas", i ? _("Wide Channel Strips") : _("Narrow Channel Strips"), [this, i] () {
			StripParts::set_wide (i);
			update ();
		});
		_widths->set_on_color (i, 0x025ca1ff);
		/* a window with three strips, or with two */
		_widths->set_painter (i, [i] (cairo_t* cr, double x, double y, double size, Color c) {
			const double w = 14, h = 11, ox = x + (size - w) / 2, oy = y + (size - h) / 2;
			cairo_save (cr);
			rounded (cr, ox, oy, w, h, 2);
			for (int k = 1; k < 3 - i; ++k) {
				const double lx = ox + w * k / (3 - i);
				cairo_move_to (cr, lx, oy);
				cairo_line_to (cr, lx, oy + h);
			}
			set_color (cr, c);
			cairo_set_line_width (cr, 1.2);
			cairo_stroke (cr);
			cairo_restore (cr);
		});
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
	for (int i = 0; i < Kinds; ++i) {
		_filters->set_enabled (i, _view != Single);
	}
	_widths->set_active (0, !StripParts::wide ());
	_widths->set_active (1, StripParts::wide ());
	if (!_session || _session->deletion_in_progress () || !get_mapped ()) {
		return;
	}
	const int bus = Buses::on_faders ();
	std::shared_ptr<Route> aux = bus ? Buses::aux (*_session, bus) : std::shared_ptr<Route> ();
	if (bus && !aux) {
		Buses::set_on_faders (0);
	}
	_sends->set_active (0, (bool) aux);
	_sends->set_text (1, aux ? Buses::long_label (aux) : _("Off"));
	rebuild ();

	/* Autoscroll to Selection */
	if (_follow) {
		for (size_t i = 0; i < _strips.size (); ++i) {
			std::shared_ptr<Route> r = _strips[i]->route ();
			if (!r || !r->is_selected () || _strips[i]->is_master_channel ()) {
				continue;
			}
			const std::string id = r->id ().to_s ();
			if (id != _seen) {
				_seen = id;
				Gtk::Adjustment* a = _hscroll.get_hadjustment ();
				const double     w = px (_strips[i]->strip_width ()), x = i * w;
				a->clamp_page (x, x + w);
			}
			break;
		}
	}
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

	/* Single: the selected ones, and where they go to */
	std::set<std::shared_ptr<Route> > path;
	if (_view == Single) {
		std::vector<std::shared_ptr<Route> > todo;
		for (auto const& r : all) {
			if (r->is_selected () && !r->is_singleton () && path.insert (r).second) {
				todo.push_back (r);
			}
		}
		while (!todo.empty ()) {
			std::shared_ptr<Route> r = todo.back ();
			todo.pop_back ();
			std::vector<std::shared_ptr<Route> > next;
			for (auto const& p : Buses::sends (r)) {
				next.push_back (Buses::target (p));
			}
			for (auto const& o : all) {
				if (o != r && !is_strip_track (o) && r->output ()->connected_to (o->input ())) {
					next.push_back (o);
				}
			}
			for (auto const& o : next) {
				if (o && !o->is_singleton () && path.insert (o).second) {
					todo.push_back (o);
				}
			}
		}
	}
	for (auto const& r : all) {
		if (r->is_singleton () || r->is_auditioner ()) {
			continue;
		}
		if (_view == Single) {
			if (path.empty () || path.count (r)) {
				v.push_back ({ r, false });
			}
			continue;
		}
		if (_view == Tracks && r->presentation_info ().hidden () && !Buses::only_in_mixer (r)) {
			continue;
		}
		if (!_filters->get_active (kind_of (r))) {
			continue;
		}
		if (_only_sends && Buses::sends (r).empty ()) {
			continue;
		}
		if (!_folders && Stacks::kind (r) == Stacks::Folder) {
			continue;
		}
		v.push_back ({ r, false });
	}
	if (out) {
		if (_view == Single || _filters->get_active (OutputKind)) {
			v.push_back ({ out, false });
		}
		if (_view != Single && _filters->get_active (MasterKind) && Config->get_use_master_volume () && out->volume_control ()) {
			v.push_back ({ out, true });
		}
	}

	Strip::Count n;
	n.fx     = 3;
	size_t h = 0;
	for (auto const& c : v) {
		if (!c.master) {
			Strip::count (c.r, n);
		}
		mix (h, c.r->id ().to_s ());
		mix (h, c.master);
	}
	const std::vector<Vcas::One> vcas = _view != Single && _filters->get_active (MasterKind) ? Vcas::all (*_session) : std::vector<Vcas::One> ();
	for (auto const& c : vcas) {
		mix (h, c->number ());
	}
	mix (h, vcas.size ());
	mix (h, n.fx);
	mix (h, n.sends);
	mix (h, n.midi);
	mix (h, StripParts::wide ());
	mix (h, UIConfiguration::instance ().get_logic_strip_parts ());
	mix (h, v.size ());
	if (h == _shape) {
		return;
	}
	_shape = h;
	_count = n;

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
	/* the VCAs go last. They are made again, there are few */
	for (auto const& k : _vcas) {
		_strips_box.remove (*k);
		delete k;
	}
	_vcas.clear ();
	const Strip::Rows rw = Strip::rows (Strip::Mixer, n);
	for (auto const& c : vcas) {
		VcaStrip* k = new VcaStrip;
		k->set (c, rw.fader, rw.mute, rw.name, rw.end, rw.db);
		_strips_box.pack_start (*k, false, false);
		_strips_box.reorder_child (*k, -1);
		k->show ();
		_vcas.push_back (k);
	}
	_labels.set_design_size (labels_w, Strip::height_for (Strip::Mixer, n));
	_labels.queue_draw ();
}

/* ---- the menus ---- */

std::vector<std::shared_ptr<Route> >
MixerPanel::chosen () const
{
	std::vector<std::shared_ptr<Route> > v;
	for (Strip* s : _strips) {
		std::shared_ptr<Route> r = s->route ();
		if (r && !s->is_master_channel () && r->is_selected ()) {
			v.push_back (r);
		}
	}
	return v;
}

/** the channel strips that are seen, and only those */
void
MixerPanel::select (std::function<bool (std::shared_ptr<Route>)> which, bool add)
{
	if (!_session) {
		return;
	}
	/* going to them is not wanted: many are selected */
	_seen.clear ();
	SelectionOperation op = add ? SelectionAdd : SelectionSet;
	std::vector<std::shared_ptr<Route> > l;
	for (Strip* s : _strips) {
		if (s->route () && !s->is_master_channel () && which (s->route ())) {
			l.push_back (s->route ());
		}
	}
	if (l.empty () && !add) {
		_session->selection ().clear_stripables ();
	}
	for (auto const& r : l) {
		if (_seen.empty ()) {
			_seen = r->id ().to_s ();
		}
		_session->selection ().select_stripable_and_maybe_group (r, op, false, true);
		op = SelectionAdd;
	}
}

void
MixerPanel::scroll_to (int kind)
{
	for (size_t i = 0; i < _strips.size (); ++i) {
		std::shared_ptr<Route> r = _strips[i]->route ();
		if (r && (_strips[i]->is_master_channel () ? MasterKind : kind_of (r)) == kind) {
			Gtk::Adjustment* a = _hscroll.get_hadjustment ();
			a->set_value (std::max (0., std::min (a->get_upper () - a->get_page_size (), (double) i * px (_strips[i]->strip_width ()))));
			return;
		}
	}
}

void
MixerPanel::sends_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	check_item (*m, _("Off"), !Buses::on_faders (), [this] () {
		Buses::set_on_faders (0);
		update ();
	});
	if (_session) {
		const std::vector<int> v = Buses::in_use (*_session);
		if (!v.empty ()) {
			separator (*m);
		}
		for (int n : v) {
			std::shared_ptr<Route> r = Buses::aux (*_session, n);
			if (r) {
				check_item (*m, Buses::long_label (r), Buses::on_faders () == n, [this, n] () {
					Buses::set_on_faders (n);
					update ();
				});
			}
		}
	}
	_sends->menu_below (*m, _sends->left_of (1));
}

void
MixerPanel::edit_menu ()
{
	Gtk::Menu*                             m = fresh (_menu);
	const std::vector<std::shared_ptr<Route> > v = chosen ();
	std::shared_ptr<Route>                 one = v.empty () ? std::shared_ptr<Route> () : v.front ();

	action_item (*m, "Editing", "undo", _("Undo"));
	action_item (*m, "Editing", "redo", _("Redo"));
	separator (*m);
	item (*m, _("Copy"), [one] () { Settings::copy (one); }, (bool) one);
	item (*m, _("Paste"), [v] () {
		for (auto const& r : v) {
			Settings::paste (r, Settings::All);
		}
	}, one && Settings::can_paste ());
	std::shared_ptr<RouteList> gone (new RouteList);
	for (auto const& r : v) {
		/* a stack takes its subtracks with it: Flatten Stack comes before */
		if (!r->is_singleton () && Stacks::kind (r) == Stacks::None) {
			gone->push_back (r);
		}
	}
	item (*m, _("Delete"), [this, gone] () {
		const std::string what = gone->size () == 1 ? string_compose (_("Delete \u201c%1\u201d?"), gone->front ()->name ()) : string_compose (_("Delete %1 channel strips?"), gone->size ());
		if (ask_buttons (what, _("The channel strips and what their tracks contain are removed from the project. This can\u2019t be undone."), { _("Delete"), _("Cancel") }, 1) == 0) {
			/* not from inside of the click: the strips go away */
			Glib::signal_idle ().connect_once ([this, gone] () {
				if (_session) {
					_session->remove_routes (gone);
				}
			});
		}
	}, !gone->empty ());
	separator (*m);

	item (*m, _("Select All"), [this] () { select ([] (std::shared_ptr<Route>) { return true; }); });
	item (*m, _("Deselect All"), [this] () { select ([] (std::shared_ptr<Route>) { return false; }); });
	item (*m, _("Invert Selection"), [this] () {
		std::set<std::shared_ptr<Route> > was;
		for (auto const& r : chosen ()) {
			was.insert (r);
		}
		select ([was] (std::shared_ptr<Route> r) { return !was.count (r); });
	});
	auto kind = [this, m] (char const* label, int k) {
		item (*m, label, [this, k] () { select ([k] (std::shared_ptr<Route> r) { return kind_of (r) == k; }); });
	};
	kind (_("Select Audio Channel Strips"), AudioKind);
	kind (_("Select Instrument Channel Strips"), InstKind);
	item (*m, _("Select Summing Stack Channel Strips"), [this] () { select ([] (std::shared_ptr<Route> r) { return Stacks::kind (r) == Stacks::Summing; }); });
	kind (_("Select Auxiliary Channel Strips"), AuxKind);
	kind (_("Select Output Channel Strips"), OutputKind);
	kind (_("Select MIDI Channel Strips"), MidiKind);
	separator (*m);
	item (*m, _("Select Same-Colored Channel Strips"), [this, v] () {
		std::set<uint32_t> c;
		for (auto const& r : v) {
			c.insert (r->presentation_info ().color ());
		}
		select ([c] (std::shared_ptr<Route> r) { return c.count (r->presentation_info ().color ()) > 0; });
	}, (bool) one);
	item (*m, _("Select Muted Channel Strips"), [this] () { select ([] (std::shared_ptr<Route> r) { return r->mute_control ()->muted_by_self (); }); });
	item (*m, _("Select Channel Strips with Same Panner Type"), [this, v] () {
		auto type = [] (std::shared_ptr<Route> r) { return r->panner_shell () && !r->panner_shell ()->bypassed () ? r->panner_shell ()->current_panner_uri () : std::string (); };
		std::set<std::string> t;
		for (auto const& r : v) {
			t.insert (type (r));
		}
		select ([t, type] (std::shared_ptr<Route> r) { return t.count (type (r)) > 0; });
	}, (bool) one);
	_menus->menu_below (*m);
}

void
MixerPanel::options_menu ()
{
	Gtk::Menu*                             m = fresh (_menu);
	const std::vector<std::shared_ptr<Route> > v = chosen ();
	Editor&                                e = static_cast<Editor&> (PublicEditor::instance ());

	item (*m, _("Create New Auxiliary Channel Strip"), [this] () {
		if (std::shared_ptr<Route> r = Buses::create (*_session)) {
			_session->selection ().select_stripable_and_maybe_group (r, SelectionSet, false, true);
		}
	}, _session != 0);
	const bool some = std::any_of (v.begin (), v.end (), [] (std::shared_ptr<Route> const& r) { return !r->is_singleton (); });
	item (*m, _("Create New VCA for Selected Channel Strips"), [this, v] () { Vcas::create (*_session, v); }, some);
	const bool aside = std::any_of (v.begin (), v.end (), [] (std::shared_ptr<Route> const& r) { return Buses::only_in_mixer (r); });
	item (*m, _("Create Tracks for Selected Channel Strips"), [v] () {
		for (auto const& r : v) {
			if (Buses::only_in_mixer (r)) {
				Buses::set_only_in_mixer (r, false);
			}
		}
	}, aside);
	const bool plain = std::any_of (v.begin (), v.end (), [] (std::shared_ptr<Route> const& r) { return !r->is_singleton (); });
	item (*m, _("Create Track Stack for Selected Channel Strips…"), [&e] () { Stacks::create_dialog (e); }, plain);
	std::shared_ptr<Route> stack;
	for (auto const& r : v) {
		if (Stacks::kind (r) != Stacks::None) {
			stack = r;
		}
	}
	item (*m, _("Flatten Stack"), [stack] () { Stacks::flatten (stack); }, (bool) stack);
	separator (*m);
	bool any = false, on = false;
	if (_session) {
		for (auto const& g : _session->route_groups ()) {
			any = true;
			on  = on || g->is_active ();
		}
	}
	check_item (*m, _("Enable Groups"), on || !any, [this, on] () {
		for (auto const& g : _session->route_groups ()) {
			g->set_active (!on, this);
		}
	});
	m->items ().back ().set_sensitive (any);
	_menus->menu_below (*m, _menus->left_of (1));
}

void
MixerPanel::view_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	item (*m, _legend ? _("Hide Legend") : _("Show Legend"), [this] () {
		_legend = !_legend;
		_legend ? _labels.show () : _labels.hide ();
	});
	check_item (*m, _("Autoscroll to Selection"), _follow, [this] () {
		_follow = !_follow;
		_seen.clear ();
	});
	Gtk::Menu* to = submenu (*m, _("Scroll To"));
	char const* const names[] = { _("Audio Channel Strips"), _("Instrument Channel Strips"), _("Auxiliary Channel Strips"), 0, 0, _("Output Channel Strips"), _("Master/VCA Channel Strips"), _("MIDI Channel Strips") };
	for (int i = 0; i < Kinds; ++i) {
		if (!names[i]) {
			continue;
		}
		const bool have = std::any_of (_strips.begin (), _strips.end (), [i] (Strip* s) { return s->route () && (s->is_master_channel () ? MasterKind : kind_of (s->route ())) == i; });
		item (*to, names[i], [this, i] () { scroll_to (i); }, have);
	}
	separator (*m);
	check_item (*m, _("Channels with Sends Only"), _only_sends, [this] () {
		_only_sends = !_only_sends;
		update ();
	});
	check_item (*m, _("Folder Tracks"), _folders, [this] () {
		_folders = !_folders;
		update ();
	});
	separator (*m);
	StripParts::menu (*submenu (*m, _("Channel Strip Components")));
	_menus->menu_below (*m, _menus->left_of (2));
}

} // namespace Logic
