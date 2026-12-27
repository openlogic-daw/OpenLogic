/*
 * OpenLogic - Free Tempo Recording
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <memory>
#include <string>
#include <vector>

namespace ARDOUR {
	class Region;
}

class Editor;

namespace Logic {

/** The selected track records alone and without a metronome. When it stops, the
 * tempo of the region and that of the project are put in agreement */
namespace FreeTempo {

/** from the click on the button until the recording ends */
bool on ();
void toggle (Editor&);
/** sees when the recording begins and ends */
void poll (Editor&);
/** @return true if @p r was recorded this way: the rest is done here */
bool recorded (Editor&, std::shared_ptr<ARDOUR::Region> r);

/** what is done at the end */
std::vector<std::string> choices ();
/** -1: it is asked each time */
int  choice ();
void set_choice (int);

} // namespace FreeTempo
} // namespace Logic
