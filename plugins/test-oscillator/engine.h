/*
 * OpenLogic - Test Oscillator: tones, noises and sweeps to test with
 *
 * Measured against Logic Pro 13: see docs/test-oscillator.md
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>

namespace TO {

enum Param { Wave /* sine, white, pink, square, needle */, AntiAlias, Frequency, SweepOn, SweepTime, SweepStart, SweepEnd, SweepTrigger, SweepRepeat /* single, continuous */, SweepMode /* linear, logarithmic */, Level, Dim, Decorrelated, n_params };

class Engine
{
public:
	Engine (double rate);
	void set_params (double const* p);
	void note_on (int key); ///< a note gives its frequency
	void silence ();
	void run (float* left, float* right, uint32_t n);
	double frequency () const { return _hz; } ///< the one that sounds
	double sweep () const { return _sweeps ? _now : 0; } ///< where the sweep is, or 0

private:
	double noise ();
	double pink (int side);

	double   _rate, _p[n_params] = {}, _hz = 1000, _phase = 0, _gain = 0, _at = 0, _now = 0;
	bool     _sweeps = false, _first = true;
	uint32_t _seed = 22222;
	double   _k[2][7] = {};
	double   _tail[2][16] = {}; ///< what the edges have still to give
	int      _t = 0;
};

} // namespace TO
