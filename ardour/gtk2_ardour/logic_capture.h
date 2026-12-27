/*
 * OpenLogic - Capture as Recording
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <array>
#include <vector>

#include "ardour/types.h"

namespace ARDOUR {
	class Session;
}

namespace Logic {
namespace Capture {

struct Event {
	ARDOUR::samplepos_t    at;
	uint32_t               size;
	std::array<uint8_t, 3> data;
};

struct Played {
	ARDOUR::samplepos_t from, to;
	uint8_t             channel, pitch, velocity;
};

struct Pass {
	std::vector<Played> notes;
	std::vector<Event>  controls;
};

/** takes what the tracks have heard out of their buffers */
void poll (ARDOUR::Session*);
/** the selected track has heard something */
bool any ();

} // namespace Capture
} // namespace Logic
