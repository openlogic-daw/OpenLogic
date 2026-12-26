/*
 * OpenLogic - sends and buses of the Mixer
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <ytkmm/menu.h>

namespace ARDOUR {
	class AutomationControl;
	class Processor;
	class Route;
	class Send;
	class Session;
}

namespace Logic {

/** In Logic a bus is a numbered cable, and an Aux is the channel strip that
 * listens to it. Here both are one: a bus of Ardour that keeps its number. */
namespace Buses {

static constexpr int count = 256;

typedef std::map<int, std::shared_ptr<ARDOUR::Route>> Map;

/** the buses in use, by number. Those without a number get one */
Map all (ARDOUR::Session&);
/** 0: it is not a bus */
int         number (std::shared_ptr<ARDOUR::Route>);
std::string name (int);

/** a new Aux that listens to a bus, null if it could not be made */
std::shared_ptr<ARDOUR::Route> create (ARDOUR::Session&, int number);

/** The 256 buses. Those in use say where they go; to choose one that is free
 * creates its Aux.
 * @param now the one with the mark
 * @param usable can this one be chosen? */
void menu (Gtk::Menu&, ARDOUR::Session&, std::shared_ptr<ARDOUR::Route> now, std::function<bool (std::shared_ptr<ARDOUR::Route>)> usable, std::function<void (std::shared_ptr<ARDOUR::Route>)> chosen);

/** @p to is null for No Output */
void set_output (std::vector<std::shared_ptr<ARDOUR::Route>> const&, std::shared_ptr<ARDOUR::Route> to);

} // namespace Buses

namespace Sends {

/** where the signal is taken from */
enum Tap { PostPan, PostFader, PreFader };

Tap  tap (std::shared_ptr<ARDOUR::Route>, std::shared_ptr<ARDOUR::Send>);
/** the send has a Pan of its own */
bool independent (std::shared_ptr<ARDOUR::Send>);
/** Independent Pan excludes Post Pan, which then becomes Post Fader */
void set (std::shared_ptr<ARDOUR::Route>, std::shared_ptr<ARDOUR::Send>, Tap, bool independent);

/** Sends to a bus. The new send takes the mode and the level of @p old, that
 * is removed; without it, it starts Post Pan and silent */
void connect (std::shared_ptr<ARDOUR::Route> from, std::shared_ptr<ARDOUR::Route> bus, std::shared_ptr<ARDOUR::Processor> old);

/** the Pan of a send with Independent Pan, or null */
std::shared_ptr<ARDOUR::AutomationControl> pan (std::shared_ptr<ARDOUR::Send>);
void copy_fader (std::shared_ptr<ARDOUR::Route>, std::shared_ptr<ARDOUR::Send>);
void copy_pan (std::shared_ptr<ARDOUR::Route>, std::shared_ptr<ARDOUR::Send>);

/** green after the pan, blue around the fader, yellow with its own pan */
uint32_t color (Tap, bool independent);

/** Sends on Faders: the bus whose send levels are on the faders of the Mixer */
std::shared_ptr<ARDOUR::Route> on_faders ();
void set_on_faders (std::shared_ptr<ARDOUR::Route>);
/** buses that some track sends to */
Buses::Map used (ARDOUR::Session&);

} // namespace Sends
} // namespace Logic
