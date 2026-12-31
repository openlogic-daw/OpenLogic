/*
 * OpenLogic - Vintage B3: its sound
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>

#include "../comun/fx.h"

namespace B3 {

enum Param {
	Upper, Lower = Upper + 9, Pedals = Lower + 9, BassFilter = Pedals + 2, VibUpper, VibLower, VibType, VibDepth, VibRate,
	UpSustain, LowSustain, PedSustain,
	Perc, PercAlways, PercSoft, PercFast, PercThird, PercMode, PercTimeFast, PercTimeSlow, PercLevelSoft, PercLevelNormal, PercUpper, PercVelocity,
	FxOn, EqOn, EqLow, EqMid, EqHigh, EqLevel, WahOn, WahMode, WahRange, WahBite, WahPedal, DistOn, DistType, DistDrive, DistTone, RevOn, RevMode, RevLevel, RevPost, PedalFx,
	Rotor, RotorSpeed, RotorBy, RotorFast, RotorHaste, HornWidth, DrumWidth, Balance, DryLevel,
	Leak, Crosstalk, Tonal, Age, StretchUp, StretchLow, Warmth, Shape, RandomFm, ClickOn, ClickOff, ClickMin, ClickMax, ClickColor, PedalClick, ClickVelocity,
	Tune, Expression, Volume, LowerVolume, PedalVolume, BendUp, Split, SplitPedal, SplitLower, TransUpper, TransLower, TransPedal, n_params
};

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
	void   silence ();
	void   run (float* l, float* r, uint32_t n);
	double turn () const { return _turn; }

private:
	enum { n_keys = 32, first = 24, last = 114, n_wheels = last - first + 1, block = 32 };
	struct Key {
		bool   on = false, down = false, kept = false;
		int    key = 0, board = 0; ///< 0 upper, 1 lower, 2 pedals
		long   age = 0;
		double wait[9], level[9], sung = 0, click = 0;
		int    wheel[9];
	};
	double const* _p;
	double        _rate, _bend = 0, _wheel = 0, _turn = 0;
	bool          _pedal = false;
	long          _age = 0;
	uint32_t      _seed = 5;
	Key           _k[n_keys];
	double        _x[n_wheels], _y[n_wheels], _off[n_wheels];
	double        _perc = 0, _perc_wheel = 0, _scan = 0, _bass = 0, _drift = 0, _was = 1;
	FX::Line      _line[2];
	FX::Biquad    _color, _low[2], _mid[2], _high[2], _tone[2], _dc[2];
	FX::Svf       _wah[2];
	FX::Rotor     _rotor;
	FX::Room      _room;
};

} // namespace B3
