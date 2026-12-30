/*
 * OpenLogic - Klopfgeist: a knock, the click of the metronome
 *
 * Measured against Logic Pro 13: see docs/klopfgeist.md
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>

namespace KG {

enum Param { Mode /* 0 mono, 1 poly */, Semitone, Detune, Tonality, Damp, Level, LevelMin, n_params };

class Engine
{
public:
	Engine (double rate);
	void set_params (double const* p);
	void note_on (int key, double velocity);
	void note_off (int key);
	void bend (double v) { _bend = v; }
	void silence ();
	void run (float* left, float* right, uint32_t n);

private:
	enum { n_voices = 32 };
	struct Voice {
		int    key = -1;
		bool   on = false, held = false;
		double low = 0, band = 0;
		long   age = 0;
	};
	double _rate, _p[n_params] = {}, _bend = 0;
	long   _age = 0;
	Voice  _v[n_voices];
};

} // namespace KG
