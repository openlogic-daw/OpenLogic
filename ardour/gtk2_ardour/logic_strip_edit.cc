/*
 * OpenLogic - channel strip: pointer and menus
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

#include "gtkmm2ext/keyboard.h"

#include "ardour/amp.h"
#include "ardour/automation_list.h"
#include "ardour/dB.h"
#include "ardour/gain_control.h"
#include "ardour/internal_send.h"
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
#include "editor.h"
#include "logic_dialogs.h"
#include "logic_menus.h"
#include "logic_plugins.h"
#include "logic_sends.h"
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
	const Rows   rw = rows (_where, _slots);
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
		if (row (rw.setting, 20)) { return { Setting, 0 }; }
		if (row (rw.eq, 30)) { return { Eq, 0 }; }
		if (row (rw.midi, _slots.midi * 21) && (r->presentation_info ().flags () & PresentationInfo::MidiTrack)) {
			const int i = (y - rw.midi) / 21, n = midi_effects ().size ();
			return i < n ? Hit { MidiFx, i } : i == n ? Hit { MidiFxEmpty, 0 } : none;
		}
		if (row (rw.input, 20)) { return { Input, 0 }; }
		if (row (rw.fx, _slots.fx * 21)) {
			const int i = (y - rw.fx) / 21, n = effects ().size ();
			return i < n ? Hit { Fx, i } : i == n || (n == 0 && i == 1) ? Hit { FxEmpty, 0 } : none;
		}
		if (row (rw.sends, _slots.sends * 21) && !out) {
			const int i = (y - rw.sends) / 21, n = sends ().size ();
			if (i >= n) {
				return i == n && trk ? Hit { SendEmpty, 0 } : none;
			}
			std::shared_ptr<Send> s   = std::dynamic_pointer_cast<Send> (sends ()[i]);
			const bool            pre = s && Sends::tap (r, s) == Sends::PreFader;
			if (pre ? x < 18 : x >= in - 18) {
				return { SendKnob, i };
			}
			return { x - (pre ? 21 : 0) < (in - 21) / 2 ? SendPower : SendSlot, i };
		}
		if (row (rw.output, 20) && !out) { return { Output, 0 }; }
		if (row (rw.group, 20)) { return { GroupSlot, 0 }; }
		if (row (rw.mode, 20)) { return { Mode, 0 }; }
		if (_where == Mixer && row (rw.icon, 28)) { return { Icon, 0 }; }
		if (row (rw.pan, 42) && fabs (x - in / 2) < 18 && (shows_send () ? send_pan () != 0 : r->pan_azimuth_control () != 0)) { return { Pan, 0 }; }
	}
	/* with Sends on Faders, a track without that send has no fader */
	const bool level = gain () != 0;
	if (row (rw.db, 21) && (level || x >= in / 2)) { return { x < in / 2 ? Db : Peak, 0 }; }
	if (level && row (rw.fader, fader_h) && px >= fader_left () - 3 && px < fader_left () + 26) { return { Fader, 0 }; }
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
		case Setting: s = _("Setting\nChoose, copy or save the settings of the channel strip."); break;
		case Eq: s = _("Channel EQ\nClick to open it."); break;
		case MidiFx: s = _("MIDI Effect slot\nThe notes go through it before they get to the instrument. Click to open its window. Alt-click to bypass it. Right-click for more options."); break;
		case MidiFxEmpty: s = _("MIDI Effect slot\nClick to insert a MIDI effect before the instrument."); break;
		case Input: s = _("Input slot\nClick to choose the input or the instrument."); break;
		case Fx: s = _("Audio Effect slot\nClick to open the plug-in window. Alt-click to bypass it. Right-click for more options."); break;
		case FxEmpty: s = _("Audio Effect slot\nClick to insert a plug-in."); break;
		case SendSlot:
		case SendPower: {
			auto v = sends ();
			if (h.index < (int) v.size ()) {
				/* Send 1 > Bus 1 > Aux 3 */
				std::shared_ptr<InternalSend> i = std::dynamic_pointer_cast<InternalSend> (v[h.index]);
				std::string                   t = string_compose (_("Send %1"), h.index + 1) + " \u2192 " + send_name (v[h.index]);
				if (i && i->target_route ()) {
					t += " \u2192 " + i->target_route ()->name ();
				}
				set_help (t + "\n" + (h.part == SendPower ? _("Click to turn the send on or off.") : _("Click to choose where the send goes, and whether it takes the signal before the fader, after it or after the pan.")));
				return;
			}
			break;
		}
		case SendKnob: s = _("Send Level\nDrag up or down to change the level sent to the bus. Alt-click to set it to 0 dB. The ring is green after the pan, blue before the pan or the fader, and yellow with an independent pan."); break;
		case SendEmpty: s = _("Send slot\nClick to send the signal to a bus."); break;
		case Output: s = _("Output slot\nClick to choose the output. It changes for all the selected channel strips."); break;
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
		std::shared_ptr<GainControl> c = r == _route.lock () ? gain () : fader_of (r);
		if (!c) {
			continue;
		}
		const double                 v = std::min (6., (std::isfinite (g.second) ? g.second : -60.) + (std::isfinite (d) ? d : db + 60));
		c->set_value (v <= -60 ? 0 : dB_to_coefficient (v), _grab_db.size () > 1 ? Controllable::NoGroup : Controllable::UseGroup);
	}
}

int
Strip::after_midi () const
{
	const auto l     = midi_effects ();
	int        place = 0, n = 0;
	if (std::shared_ptr<Route> r = _route.lock ()) {
		r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
			std::shared_ptr<Processor> p = w.lock ();
			if (!p || !p->display_to_user ()) {
				return;
			}
			++n;
			if (!l.empty () && p == l.back ()) {
				place = n;
			}
		});
	}
	return place;
}

void
Strip::plugin_menu (guint32 time, bool midi)
{
	MixerStrip* b = backend ();
	if (!b) {
		return;
	}
	ProcessorBox& pb = b->processor_box;
	/* after the other effects, but before the fader and what is sent before it */
	int place = 0;
	bool found = false;
	b->route ()->foreach_processor ([&] (std::weak_ptr<Processor> w) {
		std::shared_ptr<Processor> p = w.lock ();
		if (found || !p || !p->display_to_user ()) {
			return;
		}
		if (p == b->route ()->amp () || std::dynamic_pointer_cast<Send> (p)) {
			found = true;
		} else {
			++place;
		}
	});
	pb._placement = midi ? after_midi () : found ? place : -1;

	Gtk::Menu* m = fresh (_menu);
	if (midi) {
		midi_effects_menu (*m, sigc::mem_fun (*this, &Strip::insert_effect));
	} else {
		effects_menu (*m, sigc::mem_fun (*this, &Strip::insert_effect));
	}
	separator (*m);
	/* it is a menu of its own, that has to outlive this one */
	item (*m, _("Other Plug-ins…"), [this] () { Glib::signal_idle ().connect_once (sigc::mem_fun (*this, &Strip::other_plugins)); });
	m->popup (1, time);
}

void
Strip::other_plugins ()
{
	MixerStrip* b = backend ();
	if (!b) {
		return;
	}
	PluginSelector* ps = Mixer_UI::instance ()->plugin_selector ();
	ps->set_interested_object (b->processor_box);
	Gtk::Menu* m = ps->plugin_menu ();
	if (m->get_attach_widget ()) {
		m->detach ();
	}
	m->popup (0, GDK_CURRENT_TIME);
}

/** where _placement says: plugin_menu () has set it */
void
Strip::insert_effect (std::string const& id)
{
	MixerStrip*            b = backend ();
	std::shared_ptr<Route> r = _route.lock ();
	if (!b || !r ) {
		return;
	}
	/* the channels that get there: an instrument makes its own */
	uint32_t  channels = r->input ()->n_ports ().n_audio ();
	const int place    = b->processor_box._placement;
	int       n        = 0;
	r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
		std::shared_ptr<Processor> p = w.lock ();
		if (!p || !p->display_to_user () || (place >= 0 && n >= place)) {
			return;
		}
		++n;
		if (std::dynamic_pointer_cast<PluginInsert> (p)) {
			channels = p->output_streams ().n_audio ();
		}
	});
	PluginPtr p = load_effect (r->session (), id, channels == 1);
	if (!p) {
		notice (_("This effect is not installed"));
		return;
	}
	SelectedPlugins l;
	l.push_back (p);
	b->processor_box.use_plugins (l);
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
	/* it moves among those of its kind */
	auto fx = midi_effects ();
	if (std::find (fx.begin (), fx.end (), p) == fx.end ()) {
		fx = effects ();
	}
	for (size_t i = 0; i < fx.size (); ++i) {
		if (fx[i] != p) {
			continue;
		}
		auto swap = [r, fx] (size_t a, size_t c) {
			Route::ProcessorList order;
			r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
				std::shared_ptr<Processor> q = w.lock ();
				if (q && q->display_to_user ()) {
					order.push_back (q == fx[a] ? fx[c] : q == fx[c] ? fx[a] : q);
				}
			});
			r->reorder_processors (order);
		};
		item (*m, _("Move Up"), [swap, i] () { swap (i - 1, i); }, i > 0);
		item (*m, _("Move Down"), [swap, i] () { swap (i, i + 1); }, i + 1 < fx.size ());
	}
	item (*m, _("Side Chain and Connections…"), [b, p] () { b->processor_box.manage_pins (p); }, std::dynamic_pointer_cast<PluginInsert> (p) != 0);
	separator (*m);
	item (*m, _("No Plug-in"), [r, p] () { r->remove_processor (p); });
	m->popup (3, gtk_get_current_event_time ());
}

void
Strip::send_menu (std::shared_ptr<Processor> p)
{
	MixerStrip*            b = backend ();
	std::shared_ptr<Route> r = _route.lock ();
	if (!b || !r) {
		return;
	}
	Gtk::Menu*                    m   = fresh (_menu);
	std::shared_ptr<Send>         s   = std::dynamic_pointer_cast<Send> (p);
	std::shared_ptr<InternalSend> in  = std::dynamic_pointer_cast<InternalSend> (p);
	std::shared_ptr<Route>        to  = in ? in->target_route () : std::shared_ptr<Route> ();
	const bool                    own = s && Sends::independent (s);
	const Sends::Tap              now = s ? Sends::tap (r, s) : Sends::PostPan;

	/* the menu lives until the next one opens: it must not keep what was deleted */
	std::weak_ptr<Route>     wr (r), wt (to);
	std::weak_ptr<Send>      ws (s);
	std::weak_ptr<Processor> wp (p);
	auto with = [wr, ws] (std::function<void (std::shared_ptr<Route>, std::shared_ptr<Send>)> f) {
		return [wr, ws, f] () {
			std::shared_ptr<Route> r = wr.lock ();
			std::shared_ptr<Send>  s = ws.lock ();
			if (r && s) {
				f (r, s);
			}
		};
	};

	if (p) {
		check_item (*m, send_name (p), true, [] () {});
		separator (*m);
	}
	auto mode = [&] (char const* label, Sends::Tap t, bool sensitive) {
		check_item (*m, label, s && t == now, with ([t, own] (std::shared_ptr<Route> r, std::shared_ptr<Send> s) { Sends::set (r, s, t, own); }));
		m->items ().back ().set_sensitive (sensitive);
	};
	check_item (*m, _("Independent Pan"), own, with ([now, own] (std::shared_ptr<Route> r, std::shared_ptr<Send> s) { Sends::set (r, s, own && now == Sends::PostFader ? Sends::PostPan : now, !own); }));
	m->items ().back ().set_sensitive (s && s->has_panner ());
	separator (*m);
	mode (_("Post Pan"), Sends::PostPan, s && !own);
	mode (_("Post Fader"), Sends::PostFader, s != 0);
	mode (_("Pre Fader"), Sends::PreFader, s != 0);
	separator (*m);
	check_item (*m, _("No Send"), !p, [wr, wp] () {
		std::shared_ptr<Route>     r = wr.lock ();
		std::shared_ptr<Processor> p = wp.lock ();
		if (r && p) {
			r->remove_processor (p);
		}
	});
	Gtk::Menu* sub = submenu (*m, _("Bus"));
	Buses::menu (*sub, r->session (), to, [r] (std::shared_ptr<Route> o) { return o != r && !o->feeds (r) && !r->internal_send_for (o); },
	             [wr, wp] (std::shared_ptr<Route> o) {
		if (std::shared_ptr<Route> r = wr.lock ()) {
			Sends::connect (r, o, wp.lock ());
		}
	});
	separator (*m);
	item (*m, _("Copy Fader to Send"), with (&Sends::copy_fader), s != 0);
	item (*m, _("Copy Pan to Send"), with (&Sends::copy_pan), s && Sends::pan (s));
	const bool shown = to && Sends::on_faders () == to;
	check_item (*m, _("Sends on Faders"), shown, [wt, shown] () { Sends::set_on_faders (shown ? std::shared_ptr<Route> () : wt.lock ()); });
	m->items ().back ().set_sensitive (to != 0);
	separator (*m);
	item (*m, _("External Send…"), [b] () {
		b->processor_box._placement = -1;
		b->processor_box.choose_send ();
	});
	m->popup (1, gtk_get_current_event_time ());
}

void
Strip::output_menu ()
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return;
	}
	Session&                            ses = r->session ();
	std::vector<std::shared_ptr<Route>> l;
	if (r->is_selected ()) {
		for (auto const& o : held (ses.get_routes ())) {
			if (o->is_selected () && !o->is_singleton () && o->output ()->n_ports ().n_audio ()) {
				l.push_back (o);
			}
		}
	} else {
		l.push_back (r);
	}
	std::shared_ptr<Route> now, out = ses.master_out ();
	for (auto const& b : Buses::all (ses)) {
		if (r->output ()->connected_to (b.second->input ())) {
			now = b.second;
		}
	}
	/* the menu lives until the next one opens: it must not keep what was deleted */
	std::weak_ptr<Route>                    wo (out);
	const std::vector<std::weak_ptr<Route>> wl (l.begin (), l.end ());
	auto                                    send_to = [wl] (std::shared_ptr<Route> to) {
		std::vector<std::shared_ptr<Route>> v;
		for (auto const& w : wl) {
			if (std::shared_ptr<Route> x = w.lock ()) {
				v.push_back (x);
			}
		}
		Buses::set_output (v, to);
	};
	Gtk::Menu* m = fresh (_menu);
	if (out) {
		check_item (*m, route_name (out), r->output ()->connected_to (out->input ()), [send_to, wo] () {
			if (std::shared_ptr<Route> to = wo.lock ()) {
				send_to (to);
			}
		});
	}
	check_item (*m, _("No Output"), !r->output ()->connected (), [send_to] () { send_to (std::shared_ptr<Route> ()); });
	separator (*m);
	Buses::menu (*submenu (*m, _("Bus")), ses, now, [l] (std::shared_ptr<Route> o) {
		/* never in a circle */
		return std::none_of (l.begin (), l.end (), [&] (std::shared_ptr<Route> const& x) { return x == o || o->feeds (x); });
	}, send_to);
	separator (*m);
	/* the outputs of the audio device are chosen in the routing grid of Ardour */
	std::weak_ptr<Route> w (r);
	item (*m, _("Other Outputs…"), [w] () {
		Glib::signal_idle ().connect_once ([w] () {
			std::shared_ptr<Route> r = w.lock ();
			MixerStrip*            b = r && Mixer_UI::instance () ? Mixer_UI::instance ()->strip_by_route (r) : 0;
			if (b) {
				b->edit_output_configuration ();
			}
		});
	});
	popup_below (*m, *this, left (), rows (_where, _slots).output + 20);
}

void
Strip::mode_menu ()
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return;
	}
	Gtk::Menu*      m   = fresh (_menu);
	const AutoState now = r->gain_control ()->automation_state ();
	struct {
		char const* n;
		AutoState   s;
	} const modes[] = { { _("Off"), ARDOUR::Off }, { _("Read"), Play }, { _("Touch"), Touch }, { _("Latch"), Latch }, { _("Write"), Write } };
	for (auto const& k : modes) {
		const AutoState s = k.s;
		check_item (*m, k.n, s == now, [r, s] () {
			for (std::shared_ptr<AutomationControl> c : { std::shared_ptr<AutomationControl> (r->gain_control ()), r->pan_azimuth_control (), std::shared_ptr<AutomationControl> (r->mute_control ()) }) {
				if (c) {
					c->set_automation_state (s);
				}
			}
			r->foreach_processor ([s] (std::weak_ptr<Processor> w) {
				std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (w.lock ());
				if (!pi) {
					return;
				}
				for (auto const& p : pi->what_can_be_automated ()) {
					std::shared_ptr<AutomationControl> c = pi->automation_control (p);
					if (c && c->alist () && !c->alist ()->empty ()) {
						c->set_automation_state (s);
					}
				}
			});
		});
	}
	popup_below (*m, *this, left (), rows (_where, _slots).mode + 20);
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
			b->list_route_operations ();
			b->route_ops_menu->popup (ev->button, ev->time);
		}
		return true;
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
			if (i && right) {
				fx_menu (i);
			} else if (i) {
				b->processor_box.edit_processor (i);
			} else {
				/* only the MIDI effects go before the instrument */
				b->processor_box._placement = after_midi ();
				other_plugins ();
			}
		} else {
			b->input_button.button_press (ev);
		}
		return true;
	case MidiFx:
	case Fx: {
		auto fx = h.part == MidiFx ? midi_effects () : effects ();
		if (twice || h.index >= (int) fx.size ()) {
			return true;
		}
		std::shared_ptr<Processor> p = fx[h.index];
		if (right) {
			fx_menu (p);
		} else if (alt) {
			p->enable (!p->enabled ());
		} else {
			b->processor_box.edit_processor (p);
		}
		return true;
	}
	case MidiFxEmpty:
	case FxEmpty:
		if (!twice) {
			plugin_menu (ev->time, h.part == MidiFxEmpty);
		}
		return true;
	case SendSlot:
	case SendPower:
	case SendEmpty: {
		if (twice) {
			return true;
		}
		auto                       v = sends ();
		std::shared_ptr<Processor> p = h.part != SendEmpty && h.index < (int) v.size () ? v[h.index] : std::shared_ptr<Processor> ();
		if (p && !right && (alt || h.part == SendPower)) {
			p->enable (!p->enabled ());
		} else {
			send_menu (p);
		}
		return true;
	}
	case Output:
		if (!twice) {
			/* an external instrument has no audio to send to a bus */
			if (r->output ()->n_ports ().n_audio ()) {
				output_menu ();
			} else {
				b->output_button.button_press (ev);
			}
		}
		return true;
	case GroupSlot:
		if (!twice) {
			b->select_route_group (ev);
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
		if (twice) {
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
		if (std::shared_ptr<AutomationControl> c = send_pan ()) {
			if (ev->button != 1) {
				return true;
			}
			if (twice || alt) {
				_grab = { Nothing, 0 };
				c->set_value (.5, Controllable::NoGroup);
				return true;
			}
			_grab         = h;
			_grab_y       = y;
			_grab_value   = c->get_value ();
			_grab_control = c;
			c->start_touch (timepos_t (r->session ().transport_sample ()));
			queue_draw ();
			return true;
		}
		_pan.press (r, ev, x - left () - inner () / 2, y - rows (_where, _slots).pan - 21, 33);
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
		_grab         = h;
		_grab_y       = y;
		_grab_value   = db_to_pos (control_db (c));
		_grab_control = c;
		_grab_db.clear ();
		if (h.part == Fader) {
			if (r->is_selected () && !_master) {
				std::shared_ptr<RouteList const> all = r->session ().get_routes ();
				for (auto const& o : *all) {
					/* with Sends on Faders the tracks show a send and an Aux its own level: they do not move together */
					const bool                   same = !Sends::on_faders () || is_strip_track (o) == is_strip_track (r);
					std::shared_ptr<GainControl> g    = o->is_selected () && same ? fader_of (o) : std::shared_ptr<GainControl> ();
					if (g) {
						_grab_db.push_back (std::make_pair (std::weak_ptr<Route> (o), control_db (g)));
					}
				}
			} else {
				_grab_db.push_back (std::make_pair (_route, control_db (gain ())));
			}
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
		b->list_route_operations ();
		b->route_ops_menu->popup (ev->button, ev->time);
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
	/* a double click has no part any more, but its first press began a touch */
	if (_grab_control || _grab.part != Nothing) {
		if (_grab_control) {
			_grab_control->stop_touch (timepos_t (r->session ().transport_sample ()));
			_grab_control.reset ();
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
		_pan.drag (x - left () - inner () / 2, y - rows (_where, _slots).pan - 21, ev->state & GDK_SHIFT_MASK);
		return true;
	}
	switch (_grab.part) {
	case Fader: {
		const double v = _grab_value + (_grab_y - y) / (fader_h - cap_h) * fine;
		set_db (v <= 0 ? -60 : pos_to_db (std::min (1., v)));
		return true;
	}
	case Pan:
		if (_grab_control) {
			_grab_control->set_value (std::min (1., std::max (0., _grab_value + (_grab_y - y) / 160 * fine)), Controllable::NoGroup);
		}
		return true;
	case SendKnob:
		if (_grab_control) {
			const double v = std::min (1., std::max (0., _grab_value + (_grab_y - y) * .8 / 127 * fine));
			_grab_control->set_value (v <= 0 ? 0 : dB_to_coefficient (pos_to_db (v)), Controllable::NoGroup);
		}
		return true;
	default:
		break;
	}
	const Hit h = at (x, y);
	if (!(h == _hover)) {
		_hover = h;
		help (h);
		queue_draw ();
	}
	return false;
}

bool
Strip::on_leave_notify_event (GdkEventCrossing*)
{
	if (_hover.part != Nothing) {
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
	if (h.part == Fader) {
		_grab_db.assign (1, std::make_pair (_route, control_db (gain ())));
		const double now = control_db (gain ());
		std::shared_ptr<GainControl> g = gain ();
		const double v = std::min (6., (std::isfinite (now) ? now : -60) + d * .5);
		g->set_value (v <= -60 ? 0 : dB_to_coefficient (v), Controllable::UseGroup);
		return true;
	}
	if (h.part == Pan) {
		std::shared_ptr<AutomationControl> c = shows_send () ? send_pan () : r->pan_azimuth_control ();
		if (!c) {
			return true;
		}
		c->set_value (std::min (1., std::max (0., c->get_value () + d / 64)), Controllable::UseGroup);
		return true;
	}
	return false;
}

} // namespace Logic
