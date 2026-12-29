/*
 * OpenLogic - channel strip: pointer and menus
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <functional>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

#include "gtkmm2ext/keyboard.h"

#include "ardour/automation_list.h"
#include "ardour/dB.h"
#include "ardour/gain_control.h"
#include "ardour/io.h"
#include "ardour/meter.h"
#include "ardour/monitor_control.h"
#include "ardour/mute_control.h"
#include "ardour/plugin.h"
#include "ardour/plugin_insert.h"
#include "ardour/port_insert.h"
#include "ardour/record_enable_control.h"
#include "ardour/route.h"
#include "ardour/route_group.h"
#include "ardour/selection.h"
#include "ardour/send.h"
#include "ardour/session.h"
#include "ardour/solo_control.h"
#include "ardour/track.h"

#include "logic_bar.h"
#include "logic_buses.h"
#include "editor.h"
#include "logic_dialogs.h"
#include "logic_menus.h"
#include "logic_stacks.h"
#include "logic_strip.h"
#include "mixer_strip.h"
#include "mixer_ui.h"
#include "plugin_selector.h"
#include "processor_box.h"
#include "public_editor.h"
#include "route_group_menu.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;
using Gtkmm2ext::Keyboard;

namespace Logic {

Strip::Hit
Strip::at (double px, double y) const
{
	const Hit              none = { Nothing, 0 };
	std::shared_ptr<Route> r    = _route.lock ();
	if (!r) {
		return none;
	}
	const Rows   rw = rows ();
	const double x  = px - left (), in = inner ();
	const bool   trk = is_strip_track (r), out = r->is_master ();

	if (y >= rw.name) {
		return { Name, 0 };
	}
	if (x < 0 || x >= in) {
		return none;
	}
	auto row = [&] (double top, double h) { return y >= top && y < top + h; };

	if (_where == Mixer && !_master && row (rw.mute + 22, 22) && Stacks::kind (r) != Stacks::None) {
		return { Stack, 0 };
	}

	if (!_master) {
		if (row (rw.device, 20) && x >= in - 20 && trim_control ()) { return { Device, 0 }; }
		if (row (rw.setting, 20)) { return { Setting, 0 }; }
		if (row (rw.eq, 30)) { return { Eq, 0 }; }
		if (row (rw.midi, _count.midi * 21) && (r->presentation_info ().flags () & PresentationInfo::MidiTrack)) {
			const int i = (y - rw.midi) / 21, n = midi_effects ().size ();
			return i < n ? Hit { MidiFx, i } : i == n ? Hit { MidiEmpty, 0 } : none;
		}
		if (row (rw.input, 20)) { return { Input, 0 }; }
		if (row (rw.fx, _count.fx * 21)) {
			const int i = (y - rw.fx) / 21, n = effects ().size ();
			if (i < n && y - rw.fx - 21 * i < 2) {
				return { FxBetween, i };
			}
			return i < n ? Hit { Fx, i } : i == n || (n == 0 && i == 1) ? Hit { FxEmpty, 0 } : none;
		}
		const int all = std::max (1, _count.sends - 1);
		if (row (rw.sends, all * 21 + 10) && !out) {
			const int  i = (y - rw.sends) / 21;
			const auto v = sends ();
			const int  n = v.size ();
			if (i < n) {
				const bool pre = Buses::mode (v[i]) == Buses::PreFader;
				return { (pre ? x < 18 : x >= in - 18) ? SendKnob : SendSlot, i };
			}
			return i == n || i == all ? Hit { SendEmpty, i } : none;
		}
		if (row (rw.output, 20) && !out) { return { Output, 0 }; }
		if (row (rw.group, 20)) { return { GroupSlot, 0 }; }
		if (_where == Mixer && !out && row (rw.vca, 20)) { return { VcaSlot, 0 }; }
		if (row (rw.mode, 20)) { return { Mode, 0 }; }
		if (_where == Mixer && row (rw.icon, 28)) { return { Icon, 0 }; }
		if (row (rw.pan, 42) && fabs (x - in / 2) < 18 && (send_mode () ? send_pan () : r->pan_azimuth_control ())) { return { Pan, 0 }; }
	}
	if (row (rw.db, 21)) { return { x < in / 2 ? Db : Peak, 0 }; }
	if (gain () && row (rw.fader, fader_h) && px >= fader_left () - 3 && px < fader_left () + 26) { return { Fader, 0 }; }
	if (row (rw.rec, 21)) {
		if (trk && fabs (x - in / 2) < 24) { return { x < in / 2 ? Rec : Monitor, 0 }; }
		if (out && !_master && x >= in - 34) { return { Bounce, 0 }; }
	}
	if (row (rw.mute, 21)) { return { x < in / 2 ? Mute : Solo, 0 }; }
	return none;
}

void
Strip::help (Hit const& h) const
{
	char const* s = "";
	switch (h.part) {
		case Device: s = _("Audio Device Controls\nDrag up or down to change the gain of the input. Double-click to reset it."); break;
		case MidiFx: s = _("MIDI Effect slot\nClick the power button to turn it on or off, the middle to open its window and the arrows to choose another plug-in."); break;
		case MidiEmpty: s = _("MIDI Effect slot\nClick to insert a plug-in that changes the notes before the instrument."); break;
		case Setting: s = _("Setting\nChoose, copy or save the settings of the channel strip."); break;
		case Eq: s = _("Channel EQ\nClick to open it."); break;
		case Input: s = _("Input slot\nClick to choose the input or the instrument."); break;
		case Fx: s = _("Audio Effect slot\nClick the power button to turn it on or off, the middle to open its window and the arrows to choose another plug-in. Drag it to change the order. Right-click for more options."); break;
		case FxBetween: s = _("Audio Effect slot\nClick to insert a plug-in between these two."); break;
		case FxEmpty: s = _("Audio Effect slot\nClick to insert a plug-in."); break;
		case SendSlot: s = _("Send slot\nClick the power button to turn it on or off, or the name to choose the bus and the mode of the send."); break;
		case SendKnob: s = _("Send Level\nDrag up or down to change the level sent to the bus."); break;
		case SendEmpty: s = _("Send slot\nClick to send the signal to a bus. A bus that nobody uses gets its auxiliary channel strip."); break;
		case Output: s = _("Output slot\nClick to choose the output."); break;
		case VcaSlot: s = _("VCA slot\nClick to choose the VCA fader that leads this channel strip."); break;
		case GroupSlot: s = _("Group slot\nClick to assign the channel strip to a group."); break;
		case Mode: s = _("Automation Mode\nClick to choose how automation is read or written."); break;
		case Pan: s = _("Pan\nDrag up or down to change the position in the stereo field. Double-click to centre it. Right-click to choose Stereo Pan: drag an end to change the width, Ctrl-click to swap left and right."); break;
		case Db: s = _("Gain\nDouble-click to type a value."); break;
		case Peak: s = _("Peak Level\nClick to reset it."); break;
		case Fader: s = _("Volume fader\nDrag to change the volume. Double-click to reset it to 0 dB."); break;
		case Rec: s = _("Record Enable\nArms the track for recording."); break;
		case Monitor: s = _("Input Monitoring\nLets you hear incoming audio."); break;
		case Stack: s = _("Track Stack\nShows or hides the subtracks."); break;
		case Bounce: s = _("Bounce\nCreates an audio file of the project."); break;
		case Mute: s = _("Mute\nSilences the channel strip."); break;
		case Solo: s = _master ? _("Dim\nLowers the level of the output.") : _("Solo\nSolos the channel strip."); break;
		case Name: s = _("Channel Strip\nClick to select it, double-click the name to rename it."); break;
		default: break;
	}
	std::vector<std::shared_ptr<Processor> > const v = h.part == Fx ? effects () : h.part == MidiFx ? midi_effects () : std::vector<std::shared_ptr<Processor> > ();
	if ((h.index < (int) v.size () && is_absent (v[h.index])) || (h.part == Input && absent_instrument (_route.lock ()))) {
		s = _("Not available\nThis plug-in is not in this computer. It keeps its place, and the sound goes through it without changes. Click to choose another one, right-click for more options.");
	}
	set_help (s);
}

void
Strip::set_db (double db)
{
	if (fabs (db) < .35) {
		db = 0;
	}
	/* several strips keep the difference between them */
	double d = 0;
	for (auto const& g : _grab_db) {
		if (g.first.lock () == _route.lock ()) {
			d = db - g.second;
		}
	}
	for (auto const& g : _grab_db) {
		std::shared_ptr<Route> r = g.first.lock ();
		if (!r) {
			continue;
		}
		std::shared_ptr<GainControl> c = r == _route.lock () ? gain () : send_mode () ? Buses::level (Buses::fader_send (r)) : r->gain_control ();
		if (!c) {
			continue;
		}
		const double                 v = std::min (6., (std::isfinite (g.second) ? g.second : -60.) + (std::isfinite (d) ? d : db + 60));
		c->set_value (v <= -60 ? 0 : dB_to_coefficient (v), _grab_db.size () > 1 ? Controllable::NoGroup : Controllable::UseGroup);
	}
}

void
Strip::plugin_menu (guint32 time, bool instruments)
{
	MixerStrip* b = backend ();
	if (!b) {
		return;
	}
	PluginSelector* ps = Mixer_UI::instance ()->plugin_selector ();
	ProcessorBox&   pb = b->processor_box;
	pb._placement      = -1;
	ps->set_interested_object (pb);
	if (instruments) {
		_menu.reset (ps->instrument_menu ());
		_menu->popup (1, time);
		return;
	}
	Gtk::Menu* m = ps->plugin_menu ();
	if (m->get_attach_widget ()) {
		m->detach ();
	}
	m->popup (1, time);
}

namespace {
/** a plug-in that has been chosen, for the slot that asked for it */
class SlotPlugin : public PluginInterestedObject
{
public:
	SlotPlugin (std::function<bool (SelectedPlugins const&)> f) : _f (f) {}
	bool use_plugins (const SelectedPlugins& p) { return _f (p); }

private:
	std::function<bool (SelectedPlugins const&)> _f;
};

/** the effects go in the places where there were effects */
void
put_in_order (std::shared_ptr<Route> r, std::vector<std::shared_ptr<Processor> > const& fx)
{
	Route::ProcessorList order;
	size_t               n = 0;
	r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
		std::shared_ptr<Processor> q = w.lock ();
		if (!q || !q->display_to_user ()) {
			return;
		}
		order.push_back (n < fx.size () && std::find (fx.begin (), fx.end (), q) != fx.end () ? fx[n++] : q);
	});
	r->reorder_processors (order);
}
} // namespace

void
Strip::plugin_menu_at (guint32 time, std::shared_ptr<Processor> at, bool instead_of)
{
	MixerStrip*            b = backend ();
	std::shared_ptr<Route> r = _route.lock ();
	if (!b || !r) {
		return;
	}
	PluginSelector*          ps = Mixer_UI::instance ()->plugin_selector ();
	std::weak_ptr<Route>     wr (r);
	std::weak_ptr<Processor> wp (at);
	_replacer.reset (new SlotPlugin ([this, wr, wp, instead_of] (SelectedPlugins const& v) {
		std::shared_ptr<Route>     r = wr.lock ();
		std::shared_ptr<Processor> p = wp.lock ();
		MixerStrip*                b = backend ();
		if (!r || !b || r != _route.lock ()) {
			return true;
		}
		int  place = -1, n = 0;
		auto count = [&] () {
			n = 0;
			r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
				std::shared_ptr<Processor> q = w.lock ();
				if (q && q->display_to_user ()) {
					if (q == p) {
						place = n;
					}
					++n;
				}
			});
			return n;
		};
		const int before = count ();
		ProcessorBox& pb = b->processor_box;
		pb._placement    = place;
		const bool bad   = static_cast<PluginInterestedObject&> (pb).use_plugins (v);
		if (instead_of && p && count () > before) {
			r->remove_processor (p);
		}
		return bad;
	}));
	ps->set_interested_object (*_replacer);
	Gtk::Menu* m = ps->plugin_menu ();
	if (instead_of) {
		m->items ().push_front (Gtk::Menu_Helpers::SeparatorElem ());
		(*m->items ().begin ()).set_data (Glib::Quark ("logic-slot"), this);
		m->items ().push_front (Gtk::Menu_Helpers::MenuElem (_("No Plug-in"), [wr, wp] () {
			std::shared_ptr<Route>     r = wr.lock ();
			std::shared_ptr<Processor> p = wp.lock ();
			if (r && p) {
				r->remove_processor (p);
			}
		}));
		(*m->items ().begin ()).set_data (Glib::Quark ("logic-slot"), this);
		m->show_all ();
	}
	m->popup (1, time);
}

void
Strip::redraw_fx ()
{
	/* what is dragged may be a little beyond the slots */
	const Rows   rw = rows ();
	const double z  = scale ();
	const Gtk::Allocation a = get_allocation ();
	queue_draw_area (a.get_x (), a.get_y () + floor ((rw.fx - 24) * z), a.get_width (), ceil ((_count.fx * 21 + 48) * z));
}

void
Strip::drag_fx (double x, double y)
{
	const int n = effects ().size ();
	if (_grab.index >= n) {
		return;
	}
	const Rows   rw = rows ();
	const double f  = (y - rw.fx) / 21, i = floor (f);
	_moving         = true;
	_move_x         = x;
	_move_y         = std::max (rw.fx - 12, std::min (rw.fx + n * 21 + 12, y));
	_drop_over      = i >= 0 && i < n && f - i > .28 && f - i < .72;
	_drop           = std::max (0, std::min (n, (int) (_drop_over ? i : rint (f))));
	redraw_fx ();
}

void
Strip::drop_fx ()
{
	std::shared_ptr<Route> r  = _route.lock ();
	auto                   fx = effects ();
	const int              a  = _grab.index;
	_moving                   = false;
	if (!r || a >= (int) fx.size ()) {
		return;
	}
	auto order = fx;
	if (_drop_over) {
		std::swap (order[a], order[std::min<int> (_drop, fx.size () - 1)]);
	} else {
		std::shared_ptr<Processor> p = order[a];
		order.erase (order.begin () + a);
		order.insert (order.begin () + (_drop > a ? _drop - 1 : _drop), p);
	}
	if (order != fx) {
		put_in_order (r, order);
	}
}

void
Strip::fx_menu (std::shared_ptr<Processor> p)
{
	MixerStrip*            b = backend ();
	std::shared_ptr<Route> r = _route.lock ();
	if (!b || !r) {
		return;
	}
	Gtk::Menu* m = fresh (_menu);
	item (*m, _("Open"), [b, p] () { b->processor_box.edit_processor (p); });
	item (*m, _("Controls"), [b, p] () { b->processor_box.generic_edit_processor (p); });
	item (*m, p->enabled () ? _("Bypass") : _("Turn On"), [p] () { p->enable (!p->enabled ()); });
	separator (*m);
	if (r->the_instrument () == p) {
		/* at once: this menu is still being closed */
		item (*m, _("Change Instrument…"), [this] () { Glib::signal_idle ().connect_once (sigc::bind (sigc::mem_fun (*this, &Strip::plugin_menu), 0, true)); });
	}
	auto fx = effects ();
	for (size_t i = 0; i < fx.size (); ++i) {
		if (fx[i] != p) {
			continue;
		}
		auto swap = [r, fx] (size_t a, size_t c) {
			auto order = fx;
			std::swap (order[a], order[c]);
			put_in_order (r, order);
		};
		item (*m, _("Move Up"), [swap, i] () { swap (i - 1, i); }, i > 0);
		item (*m, _("Move Down"), [swap, i] () { swap (i, i + 1); }, i + 1 < fx.size ());
	}
	item (*m, _("Side Chain and Connections…"), [b, p] () { b->processor_box.manage_pins (p); }, std::dynamic_pointer_cast<PluginInsert> (p) != 0);
	separator (*m);
	item (*m, _("No Plug-in"), [r, p] () { r->remove_processor (p); });
	m->popup (3, gtk_get_current_event_time ());
}

/** of a plug-in that is not in this computer: it can be moved, changed for
 * another one or removed */
void
Strip::absent_menu (std::shared_ptr<Processor> p)
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return;
	}
	Gtk::Menu* m = fresh (_menu);
	item (*m, string_compose (_("%1 is not available"), p->display_name ()), [] () {}, false);
	separator (*m);
	auto fx = effects ();
	for (size_t i = 0; i < fx.size (); ++i) {
		if (fx[i] != p) {
			continue;
		}
		auto swap = [r, fx] (size_t a, size_t c) {
			auto order = fx;
			std::swap (order[a], order[c]);
			put_in_order (r, order);
		};
		item (*m, _("Move Up"), [swap, i] () { swap (i - 1, i); }, i > 0);
		item (*m, _("Move Down"), [swap, i] () { swap (i, i + 1); }, i + 1 < fx.size ());
		separator (*m);
	}
	item (*m, _("No Plug-in"), [r, p] () { r->remove_processor (p); });
	m->popup (3, gtk_get_current_event_time ());
}

bool
Strip::on_button_press_event (GdkEventButton* ev)
{
	std::shared_ptr<Route> r = _route.lock ();
	MixerStrip*            b = backend ();
	if (!r || !b) {
		return false;
	}
	const double x = ev->x / scale (), y = ev->y / scale ();
	const Hit    h     = at (x, y);
	const bool   twice = ev->type == GDK_2BUTTON_PRESS;
	const bool   right = Keyboard::is_context_menu_event (ev);
	const bool   alt   = ev->state & GDK_MOD1_MASK;

	if (ev->type == GDK_3BUTTON_PRESS) {
		return true;
	}

	switch (h.part) {
	case Stack:
		if (!twice) {
			Stacks::set_open (r, !Stacks::open (r));
		}
		return true;
	case Setting:
		if (!twice) {
			right ? strip_menu () : setting_menu ();
		}
		return true;
	case MidiFx: {
		auto fx = midi_effects ();
		if (twice || h.index >= (int) fx.size ()) {
			return true;
		}
		std::shared_ptr<Processor> p = fx[h.index];
		if (is_absent (p)) {
			right ? absent_menu (p) : midi_menu (ev->time, p);
		} else if (right) {
			fx_menu (p);
		} else if (alt || slot_zone (x) == 0) {
			p->enable (!p->enabled ());
			queue_draw ();
		} else if (slot_zone (x) == 2) {
			midi_menu (ev->time, p);
		} else {
			b->processor_box.edit_processor (p);
		}
		return true;
	}
	case MidiEmpty:
		if (!twice) {
			midi_menu (ev->time, std::shared_ptr<Processor> ());
		}
		return true;
	case Device: {
		std::shared_ptr<GainControl> g = trim_control ();
		if (!g || ev->button != 1) {
			return true;
		}
		if (twice || alt) {
			_grab = { Nothing, 0 };
			g->set_value (1, Controllable::NoGroup);
			return true;
		}
		_grab       = h;
		_grab_y     = y;
		_grab_value = control_db (g);
		queue_draw ();
		return true;
	}
	case Eq:
		if (!twice) {
			if (std::shared_ptr<Processor> p = equalizer ()) {
				right ? fx_menu (p) : b->processor_box.edit_processor (p);
			} else {
				open_channel_eq (r);
			}
		}
		return true;
	case Input:
		if (twice) {
			return true;
		}
		if (r->presentation_info ().flags () & PresentationInfo::MidiTrack) {
			std::shared_ptr<Processor> i = r->the_instrument ();
			if (!i && right && absent_instrument (r)) {
				absent_menu (absent_instrument (r));
			} else if (i && right) {
				fx_menu (i);
			} else if (i && (alt || slot_zone (x) == 0)) {
				i->enable (!i->enabled ());
				queue_draw ();
			} else if (i && slot_zone (x) == 2) {
				plugin_menu (ev->time, true);
			} else if (i) {
				b->processor_box.edit_processor (i);
			} else {
				plugin_menu (ev->time, true);
			}
		} else if (Buses::number (r)) {
			aux_input_menu ();
		} else {
			b->input_button.button_press (ev);
		}
		return true;
	case Fx: {
		auto fx = effects ();
		if (twice || h.index >= (int) fx.size ()) {
			return true;
		}
		std::shared_ptr<Processor> p = fx[h.index];
		if (right) {
			is_absent (p) ? absent_menu (p) : fx_menu (p);
		} else if (alt && !is_absent (p)) {
			p->enable (!p->enabled ());
		} else if (ev->button == 1) {
			/* it is a click if it is not dragged: see the release */
			_grab    = h;
			_press_x = x;
			_grab_y  = y;
		}
		return true;
	}
	case FxBetween: {
		auto fx = effects ();
		if (!twice && h.index < (int) fx.size ()) {
			plugin_menu_at (ev->time, fx[h.index], false);
		}
		return true;
	}
	case FxEmpty:
		if (!twice) {
			plugin_menu (ev->time);
		}
		return true;
	case SendSlot:
	case SendEmpty: {
		if (twice) {
			return true;
		}
		auto                       v = sends ();
		std::shared_ptr<Processor> p = h.part == SendSlot && h.index < (int) v.size () ? v[h.index] : std::shared_ptr<Processor> ();
		const bool on_off = x - left () - (p && Buses::mode (p) == Buses::PreFader ? 21 : 0) < 17;
		if (p && (alt || (!right && on_off))) {
			p->enable (!p->enabled ());
			queue_draw ();
		} else {
			send_menu (p);
		}
		return true;
	}
	case Output:
		if (!twice && r->n_outputs ().n_audio ()) {
			output_menu ();
		} else if (!twice) {
			b->output_button.button_press (ev);
		}
		return true;
	case GroupSlot:
		if (!twice) {
			group_menu ();
		}
		return true;
	case VcaSlot:
		if (!twice) {
			vca_menu ();
		}
		return true;
	case Mode:
		if (!twice) {
			mode_menu ();
		}
		return true;
	case Icon:
		if (twice) {
			PublicEditor::instance ().logic_choose_icon (r, *this);
			return true;
		}
		break;
	case Peak:
		_peak = -200;
		queue_draw ();
		return true;
	case Db:
		if (twice && gain ()) {
			ask (*this, _("Gain (dB)"), db_text (control_db (gain ())), [this] (std::string const& s) {
				double v;
				if (sscanf (s.c_str (), "%lf", &v) == 1) {
					_grab_db.assign (1, std::make_pair (_route, control_db (gain ())));
					set_db (std::min (6., v));
				}
			});
		}
		return true;
	case Rec:
		return twice ? true : (b->rec_enable_press (ev), true);
	case Monitor:
		if (!twice) {
			std::shared_ptr<Track> t  = std::dynamic_pointer_cast<Track> (r);
			const bool             in = t->monitoring_control ()->monitoring_choice () & MonitorInput;
			t->monitoring_control ()->set_value (in ? MonitorAuto : MonitorInput, Controllable::UseGroup);
		}
		return true;
	case Bounce:
		if (!twice) {
			PublicEditor::instance ().logic_bounce ();
		}
		return true;
	case Mute:
		return twice ? true : (b->mute_press (ev), true);
	case Solo:
		if (_master) {
			Logic::activate ("Monitor Section", "monitor-dim-all");
			return true;
		}
		return twice || r->is_master () ? true : (b->solo_press (ev), true);
	case Pan:
		if (send_mode ()) {
			std::shared_ptr<AutomationControl> c = send_pan ();
			if (!c || ev->button != 1) {
				return true;
			}
			if (twice || alt) {
				_grab = { Nothing, 0 };
				c->set_value (.5, Controllable::NoGroup);
			} else {
				_grab       = h;
				_grab_y     = y;
				_grab_value = c->get_value ();
			}
			queue_draw ();
			return true;
		}
		_pan.press (r, ev, x - left () - inner () / 2, y - rows ().pan - 21, 33);
		queue_draw ();
		return true;
	case SendKnob:
	case Fader: {
		if (ev->button != 1) {
			return true;
		}
		std::shared_ptr<AutomationControl> c = h.part == Fader ? std::shared_ptr<AutomationControl> (gain ()) : send_level (h.index);
		if (!c) {
			return true;
		}
		if (twice || alt) {
			_grab = { Nothing, 0 };
			c->set_value (1., Controllable::UseGroup);
			return true;
		}
		_grab       = h;
		_grab_y     = y;
		_grab_value = db_to_pos (control_db (c));
		_grab_db.clear ();
		if (h.part == Fader) {
			if (r->is_selected () && !_master) {
				std::shared_ptr<RouteList const> all = r->session ().get_routes ();
				for (auto const& o : *all) {
					if (!o->is_selected ()) {
						continue;
					}
					if (!send_mode ()) {
						_grab_db.push_back (std::make_pair (std::weak_ptr<Route> (o), control_db (o->gain_control ())));
					} else if (std::shared_ptr<Processor> p = Buses::fader_send (o)) {
						_grab_db.push_back (std::make_pair (std::weak_ptr<Route> (o), control_db (Buses::level (p))));
					}
				}
			} else {
				_grab_db.push_back (std::make_pair (_route, control_db (gain ())));
			}
		}
		if (h.part == Fader && trim_mode (r) && !send_mode ()) {
			start_trim ();
		}
		c->start_touch (timepos_t (r->session ().transport_sample ()));
		queue_draw ();
		return true;
	}
	default:
		break;
	}

	/* name or background */
	if (right) {
		strip_menu ();
		return true;
	}
	if (twice && h.part == Name && !_master) {
		b->route_rename ();
		return true;
	}
	if (!twice && ev->button == 1 && _where == Mixer && !_master) {
		const SelectionOperation op = ev->state & GDK_SHIFT_MASK ? SelectionExtend : ev->state & GDK_CONTROL_MASK ? SelectionToggle : SelectionSet;
		r->session ().selection ().select_stripable_and_maybe_group (r, op, true, true);
	}
	return true;
}

bool
Strip::on_button_release_event (GdkEventButton* ev)
{
	std::shared_ptr<Route> r = _route.lock ();
	MixerStrip*            b = backend ();
	if (!r || !b) {
		return false;
	}
	if (_pan.grabbed ()) {
		_pan.release ();
		queue_draw ();
		return true;
	}
	if (_grab.part == Fx) {
		const Hit h     = _grab;
		auto      fx    = effects ();
		if (_moving) {
			drop_fx ();
		} else if (h.index < (int) fx.size ()) {
			std::shared_ptr<Processor> p = fx[h.index];
			switch (is_absent (p) ? 2 : slot_zone (_press_x)) {
				case 0: p->enable (!p->enabled ()); break;
				case 1: b->processor_box.edit_processor (p); break;
				default: plugin_menu_at (ev->time, p, true); break;
			}
		}
		_grab  = { Nothing, 0 };
		_hover = at (ev->x / scale (), ev->y / scale ());
		queue_draw ();
		return true;
	}
	if (_grab.part == Device || _grab.part == Pan) {
		_grab = { Nothing, 0 };
		queue_draw ();
		return true;
	}
	if (_grab.part != Nothing) {
		if (_trim_list && r->gain_control ()->automation_state () != Latch) {
			stop_trim ();
		}
		std::shared_ptr<AutomationControl> c = _grab.part == Fader ? std::shared_ptr<AutomationControl> (gain ()) : send_level (_grab.index);
		if (c) {
			c->stop_touch (timepos_t (r->session ().transport_sample ()));
		}
		_grab = { Nothing, 0 };
		queue_draw ();
		return true;
	}
	switch (at (ev->x / scale (), ev->y / scale ()).part) {
		case Rec: b->rec_enable_release (ev); break;
		case Mute: b->mute_release (ev); break;
		case Solo: if (!_master && !r->is_master ()) { b->solo_release (ev); } break;
		default: break;
	}
	return true;
}

bool
Strip::on_motion_notify_event (GdkEventMotion* ev)
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return false;
	}
	const double x = ev->x / scale (), y = ev->y / scale ();
	const double fine = ev->state & GDK_SHIFT_MASK ? .15 : 1;
	gdk_event_request_motions (ev);
	if (_pan.grabbed ()) {
		_pan.drag (x - left () - inner () / 2, y - rows ().pan - 21, ev->state & GDK_SHIFT_MASK);
		return true;
	}
	switch (_grab.part) {
	case Fx:
		if (_moving || hypot (x - _press_x, y - _grab_y) > 4) {
			drag_fx (x, y);
		}
		return true;
	case Fader: {
		const double v = _grab_value + (_grab_y - y) / (fader_h - cap_h) * fine;
		if (_trim_list) {
			_trim_by = pos_to_db (std::min (1., std::max (.001, v))) - pos_to_db (_grab_value);
			return true;
		}
		set_db (v <= 0 ? -60 : pos_to_db (std::min (1., v)));
		return true;
	}
	case Device:
		if (std::shared_ptr<GainControl> g = trim_control ()) {
			g->set_value (dB_to_coefficient (rint (std::max (-20., std::min (20., _grab_value + (_grab_y - y) / 4 * fine)))), Controllable::NoGroup);
		}
		return true;
	case Pan:
		if (std::shared_ptr<AutomationControl> c = send_pan ()) {
			c->set_value (std::min (1., std::max (0., _grab_value + (_grab_y - y) / 160 * fine)), Controllable::NoGroup);
		}
		return true;
	case SendKnob:
		if (std::shared_ptr<AutomationControl> c = send_level (_grab.index)) {
			const double v = std::min (1., std::max (0., _grab_value + (_grab_y - y) * .8 / 127 * fine));
			c->set_value (v <= 0 ? 0 : dB_to_coefficient (pos_to_db (v)), Controllable::NoGroup);
		}
		return true;
	default:
		break;
	}
	const Hit h    = at (x, y);
	int       zone = h.part == Fx || h.part == Input || h.part == MidiFx ? slot_zone (x) : 0;
	if (h.part == SendSlot) {
		/* on and off at the left, the menu in the rest */
		const auto v   = sends ();
		const bool pre = h.index < (int) v.size () && Buses::mode (v[h.index]) == Buses::PreFader;
		zone           = x - left () - (pre ? 21 : 0) < 17 ? 0 : 1;
	}
	if (!(h == _hover) || zone != _zone) {
		_hover = h;
		_zone  = zone;
		help (h);
		queue_draw ();
	}
	return false;
}

bool
Strip::on_leave_notify_event (GdkEventCrossing*)
{
	if (_hover.part != Nothing && !_moving) {
		_hover = { Nothing, 0 };
		queue_draw ();
	}
	return false;
}

bool
Strip::on_scroll_event (GdkEventScroll* ev)
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r || (ev->direction != GDK_SCROLL_UP && ev->direction != GDK_SCROLL_DOWN)) {
		return false;
	}
	const Hit    h = at (ev->x / scale (), ev->y / scale ());
	const double d = (ev->direction == GDK_SCROLL_UP ? 1 : -1) * (ev->state & GDK_SHIFT_MASK ? .1 : 1);
	if (h.part == Fader && gain ()) {
		_grab_db.assign (1, std::make_pair (_route, control_db (gain ())));
		const double now = control_db (gain ());
		std::shared_ptr<GainControl> g = gain ();
		const double v = std::min (6., (std::isfinite (now) ? now : -60) + d * .5);
		g->set_value (v <= -60 ? 0 : dB_to_coefficient (v), Controllable::UseGroup);
		return true;
	}
	if (h.part == Pan) {
		std::shared_ptr<AutomationControl> c = send_mode () ? send_pan () : r->pan_azimuth_control ();
		if (!c) {
			return true;
		}
		c->set_value (std::min (1., std::max (0., c->get_value () + d / 64)), Controllable::UseGroup);
		return true;
	}
	return false;
}

} // namespace Logic
