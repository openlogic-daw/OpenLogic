/*
 * OpenLogic - buses and sends
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <ytkmm/menu.h>

namespace ARDOUR {
	class AutomationControl;
	class GainControl;
	class InternalSend;
	class Processor;
	class Route;
	class Session;
}

namespace Logic {

/** Logic has 256 numbered buses. In the engine a bus is the auxiliary channel
 * that listens to it: the channel remembers its number, and choosing a number
 * that nobody has creates the channel. */
namespace Buses {

static const int count = 256;

/** number of the bus a channel listens to, 0 if it does not have one */
int number (std::shared_ptr<ARDOUR::Route>);
/** the first number that no channel has, 0 if there is none */
int free_number (ARDOUR::Session&);
void set_number (std::shared_ptr<ARDOUR::Route>, int bus);
/** the channel that listens to a bus, if there is one */
std::shared_ptr<ARDOUR::Route> aux (ARDOUR::Session&, int bus);
/** the same, creating it if it does not exist */
std::shared_ptr<ARDOUR::Route> need (ARDOUR::Session&, int bus);
/** true while need() creates one, so that nothing selects it */
bool making ();
/** a new auxiliary channel with the first free bus */
std::shared_ptr<ARDOUR::Route> create (ARDOUR::Session&);
/** "Bus 4", whatever the name of the channel is */
std::string label (std::shared_ptr<ARDOUR::Route>);
/** "Bus 4 → Aux 4" */
std::string long_label (std::shared_ptr<ARDOUR::Route>);
/** it is only seen in the Mixer, not among the tracks */
bool only_in_mixer (std::shared_ptr<ARDOUR::Route>);
void set_only_in_mixer (std::shared_ptr<ARDOUR::Route>, bool);

/** the 256 buses. Those that would feed back to @p from are disabled */
void menu (Gtk::Menu&, std::shared_ptr<ARDOUR::Route> from, std::shared_ptr<ARDOUR::Route> now, std::function<void (int)> chosen);

/** the output of a channel goes to a bus, which gets its channel if needed */
void output_to (std::shared_ptr<ARDOUR::Route>, int bus);

/** the output of a channel goes to the Stereo Out, or nowhere */
void output_to_master (std::shared_ptr<ARDOUR::Route>);

/* ---- sends ---- */

enum Mode { PostPan, PostFader, PreFader };

typedef std::vector<std::shared_ptr<ARDOUR::Processor> > Sends;

/** in the order of their slots, that does not change with the mode */
Sends sends (std::shared_ptr<ARDOUR::Route>);
/** what the slot says */
std::string name (std::shared_ptr<ARDOUR::Processor>);
std::shared_ptr<ARDOUR::Route>       target (std::shared_ptr<ARDOUR::Processor>);
std::shared_ptr<ARDOUR::GainControl> level (std::shared_ptr<ARDOUR::Processor>);
/** its own position, only with Independent Pan */
std::shared_ptr<ARDOUR::AutomationControl> pan (std::shared_ptr<ARDOUR::Processor>);

Mode mode (std::shared_ptr<ARDOUR::Processor>);
bool independent (std::shared_ptr<ARDOUR::Processor>);
/** what automates if a send is heard: 1 is on */
std::shared_ptr<ARDOUR::AutomationControl> sounds (std::shared_ptr<ARDOUR::Processor>);
/** it is on, and its automation does not silence it now */
bool is_on (std::shared_ptr<ARDOUR::Processor>);
void set_mode (std::shared_ptr<ARDOUR::Route>, std::shared_ptr<ARDOUR::Processor>, Mode, bool independent);

/** @p old: the send whose slot is used, that keeps its level and mode */
void send_to (std::shared_ptr<ARDOUR::Route>, std::shared_ptr<ARDOUR::Processor> old, int bus);
void copy_fader (std::shared_ptr<ARDOUR::Route>, std::shared_ptr<ARDOUR::Processor>);
void copy_pan (std::shared_ptr<ARDOUR::Route>, std::shared_ptr<ARDOUR::Processor>);

/* ---- Sends on Faders ---- */

/** the bus whose sends are on the faders, 0: none */
int  on_faders ();
/** the last one that was chosen, for the power button */
int  last_on_faders ();
void set_on_faders (int bus);
/** the fader of this channel is a send now, if it has one */
bool shows_send (std::shared_ptr<ARDOUR::Route>);
std::shared_ptr<ARDOUR::Processor> fader_send (std::shared_ptr<ARDOUR::Route>);
/** the buses that some channel sends to */
std::vector<int> in_use (ARDOUR::Session&);

} // namespace Buses
} // namespace Logic
