/*
 * OpenLogic - the sound of ES E: an ensemble synth of eight voices
 *
 * From what was measured in Logic Pro 13, docs/es-e.md
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>
#include <vector>

#include "../../ardour/libs/plugins/logic-dsp/filter.h"
#include "../../ardour/libs/plugins/logic-dsp/oscillator.h"

namespace ESE {

enum Param {
	Octave, Wave, Cutoff, Resonance, FilterDepth, FilterVel, VolumeVel, Attack, Release, Modulation, Volume, Speed, VibPwm, BendUp, BendDown, Tune, n_params
};

class Engine
{
public:
	Engine (double rate);
	/** in the units of the table of plugin.cc; they are read while run () works */
	void set_params (double const* p) { _p = p; }
	void note_on (int key, double velocity); ///< 0..1
	void note_off (int key);
	void pedal (bool);
	void bend (double v) { _bend = v; } ///< -1..1
	void silence ();
	void run (float* l, float* r, uint32_t n);

private:
	enum { n_voices = 8, block = 16 };

	struct Voice {
		bool             on = false, held = false, kept = false, rising = false;
		int              key = 0;
		uint32_t         age = 0;
		double           velocity = 0, env = 0, was = 0; ///< was: the loudness at the end of the last block
		double           phase = 0, wide = -1, next = 0; ///< of the pulse: how wide it is, and will be
		bool             low = false;
		LogicDSP::Filter filter;
	};

	void   block_of (float* mono, uint32_t n);
	void   voice (Voice&, double* two, uint32_t n);
	double lfo () const;

	double const*      _p;
	double             _rate, _bend, _lfo;
	bool               _pedal;
	uint32_t           _clock;
	Voice              _v[n_voices];
	LogicDSP::HalfBand _half;
	std::vector<float> _line; ///< of the chorus
	size_t             _at;
	double             _sweep, _hp_x, _hp_y;
	double             _back[2]; ///< how much later each side is now, in ms
};

} // namespace ESE
