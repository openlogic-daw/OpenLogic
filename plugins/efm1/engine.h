/*
 * OpenLogic - EFM1: two operators of FM
 *
 * Measured against Logic Pro 13: see docs/efm1.md
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>

namespace EF {

enum Param {
	Voices /* 0 legato, 1 mono, 2..16 */, Unison, Transpose, Tune, MainLevel, Velocity, Glide,
	CarrierHarmonic, CarrierFine, Fm, StereoDetune, CarrierFixed,
	ModHarmonic, ModFine, ModWave, SubLevel,
	ModAttack, ModDecay, ModSustain, ModRelease, ModFm, ModPitch,
	VolAttack, VolDecay, VolSustain, VolRelease,
	LfoRate, LfoAmount /* -1 vibrato .. 1 fm */,
	WheelFm, TouchVibrato, Bend, n_params
};
extern char const* const wave_names;

class Engine
{
public:
	Engine (double rate);
	void set_params (double const* p);
	void note_on (int key, double velocity);
	void note_off (int key);
	void bend (double v) { _bend = v; }
	void wheel (double v) { _wheel = v; }
	void touch (double v) { _touch = v; }
	void pedal (bool);
	void silence ();
	void run (float* left, float* right, uint32_t n);

private:
	enum { n_voices = 32, table = 2048, n_waves = 10, max_held = 32 };
	/** towards 1.1 up to 1, and then 20 dB in each time */
	struct Env {
		int    stage = 0; ///< 0 nothing, 1 attack, 2 decay, 3 release
		double v     = 0;
	};
	struct Voice {
		int    key = -1, side = 0;
		bool   on = false, held = false, down = false;
		double velocity = 0, glide = 0, p_c[2] = {}, p_m = 0, p_s = 0, lfo = 0;
		Env    vol, mod;
		long   age = 0;
	};
	void   start (Voice&, int key, double velocity, double from, int side);
	void   release (Voice&);
	double _rate, _p[n_params] = {}, _bend = 0, _wheel = 0, _touch = 0, _last = -1;
	bool   _pedal = false;
	long   _age = 0;
	int    _held[max_held], _n_held = 0;
	double _strength[128] = {};
	float  _wave[n_waves][table + 1];
	Voice  _v[n_voices];
};

} // namespace EF
