/*
 * OpenLogic - Flex: analysis and resynthesis of a voice. Nothing of Ardour here
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>
#include <functional>
#include <vector>

#include "ardour/libardour_visibility.h"

namespace ARDOUR { namespace FlexDSP {

/** The pitch along the time */
struct LIBARDOUR_API Track {
	double             rate = 48000;
	int                hop  = 240;
	std::vector<float> pitch; ///< MIDI notes with decimals, 0 where there is none
	std::vector<float> level; ///< dB

	/** at a sample; 0 where there is none */
	float at (double sample) const;
};

struct Found {
	int64_t from, to;
	float   pitch;
};

Track                follow (float const* x, int64_t n, double rate);
std::vector<Found>   notes (Track const&, int64_t n);
std::vector<int64_t> onsets (float const* x, int64_t n, double rate);

/** One mark in each period of the wave, and each 5 ms where it has none */
struct Epochs {
	std::vector<int64_t> at;
	std::vector<char>    voiced;
};
Epochs epochs (float const* x, int64_t n, Track const&);

struct Shape {
	float ratio   = 1; ///< of the pitch
	float formant = 1;
	float gain    = 1;
};

/** Pitch-synchronous overlap and add. Where nothing changes, the output is
 * the input. @p warp says which sample of the input is heard at one of the output */
void psola (std::vector<float const*> const& in, int64_t n, Epochs const&, std::function<double (double)> const& warp,
            std::function<Shape (double)> const& shape, int64_t out_n, std::vector<std::vector<float> >& out);

/** value between samples, zero out of the buffer */
float between (float const* x, int64_t n, double at);

} } // namespace ARDOUR::FlexDSP
