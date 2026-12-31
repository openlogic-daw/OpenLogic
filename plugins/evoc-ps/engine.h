/*
 * OpenLogic - EVOC 20 PolySynth: its sound
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>

#include "../../ardour/libs/plugins/logic-dsp/oscillator.h"
#include "../comun/digital.h"
#include "../comun/fx.h"

namespace EV {

enum Param {
	Mode, Voices, Unison, OscMode, Octave, Wave1, Wave2, FmInt, RatioC, RatioF, Semi, Cents, Balance, NoiseLevel, NoiseColor,
	Cutoff, Resonance, Attack, Release, Tune, Analog, Glide, BendRange,
	Input, SideAttack, SideRelease, Freeze, Bands, LowHz, HighHz, Lowest, Highest, Stretch, Shift, BandReso,
	PitchWave, PitchSync, PitchRate, PitchNote, PitchInt, ShiftWave, ShiftSync, ShiftRate, ShiftNote, ShiftInt,
	Sensitivity, UvMode, UvLevel, Signal, Ensemble, Level, Width, n_params
};
enum { max_bands = 20 };

class Engine
{
public:
	Engine (double rate);
	void   set_params (double const* p) { _p = p; }
	void   note_on (int key, double velocity);
	void   note_off (int key);
	void   pedal (bool);
	void   bend (double v) { _bend = v; }
	void   wheel (double v) { _wheel = v; }
	void   tempo (double v) { _tempo = v > 0 ? v : 120; }
	void   hear (float const* l, float const* r) { _hear_l = l; _hear_r = r; }
	void   silence ();
	void   run (float* l, float* r, uint32_t n);
	double light (int i) const { return i < 8 ? _shown[i] : 0; }

private:
	enum { n_voices = 32, block = 32 };
	struct Voice {
		bool   on = false, down = false, kept = false;
		int    key = 0;
		long   age = 0;
		double glide = 0, side = 0, away = 0, env = 0, p1 = 0, p2 = 0;
		FX::Svf f;
	};
	struct Band {
		FX::Biquad in[2], out[2][2];
		double     e = 0;
	};
	void   start (Voice&, int key, double from, double side);
	double lfo (int wave, double p) const;
	double random ();

	double const* _p;
	double        _rate, _bend = 0, _wheel = 0, _tempo = 120, _last = -1, _lp = 0, _ls = 0, _held_random[2] = {}, _dark = 0, _voiced = 0, _sweep = 0, _shown[8] = {};
	float const  *_hear_l = 0, *_hear_r = 0;
	bool          _pedal = false;
	long          _age = 0;
	uint32_t      _seed = 21;
	Voice         _v[n_voices];
	Band          _b[max_bands];
	double        _tuned[8] = {};
	OL::Digital   _digi;
	FX::Line      _line;
	FX::Biquad    _dc, _hiss, _body;
	double        _hiss_e = 0, _body_e = 0;
};

} // namespace EV
