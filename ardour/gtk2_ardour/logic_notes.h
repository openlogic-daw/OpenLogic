/*
 * OpenLogic - what the editors of notes share
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <algorithm>
#include <string>

#include "temporal/timeline.h"

#include "logic_widgets.h"

namespace Logic {

static const Color fg_text = 0xecececff;
static const Color fg_dim  = 0x999999ff;
static const Color c_on    = 0x025ca1ff;

extern char const* const note_names[]; ///< C, C sharp... B
/** 60 is C3, as in Logic */
std::string note_name (int);

/** ticks since the beginning of its bar */
int64_t place_in_bar (Temporal::timepos_t const&);

/** Key of the project: tonic 0..11 and minor */
void read_key (std::string const&, int& tonic, bool& minor);

inline double
limit (double v, double lo, double hi)
{
	return std::max (lo, std::min (std::max (lo, hi), v));
}

} // namespace Logic
