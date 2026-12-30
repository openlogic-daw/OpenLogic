/*
 * OpenLogic - the sound of ES M: a bass synth of one voice
 *
 * From what was measured in Logic Pro 13, docs/es-m.md
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>
#include <vector>

#include "../../ardour/libs/plugins/logic-dsp/oscillator.h"

namespace ESM {

enum Param { Glide, Octave, Mix, Cutoff, Resonance, FilterDecay, FilterDepth, FilterVelo, VolumeDecay, VolumeVelo, Overdrive, Volume, BendUp, BendDown, Tune, n_params };

class Engine
{
public:
	Engine (double rate);
	/** in the units of the table of plugin.cc; they are read while run () works */
	void set_params (double const* p) { _p = p; }
	void note_on (int key, double velocity); ///< 0..1
	void note_off (int key);
	void all_off ();
	void bend (double v) { _bend = v; } ///< -1..1
	void silence ();
	void run (float* l, float* r, uint32_t n);

private:
	double ladder (double x, double g, double k);

	double const*       _p;
	double              _rate;
	std::vector<int>    _keys; ///< that are down, the last one sounds
	bool                _on, _held;
	double              _velocity, _note, _target, _bend;
	double              _phase, _sub;
	double              _attack, _env, _filter_env, _release;
	double              _s[4], _hp_x, _hp_y;
	LogicDSP::HalfBand  _half;
};

} // namespace ESM
