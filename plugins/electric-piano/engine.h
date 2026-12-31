/*
 * OpenLogic - Vintage Electric Piano: its sound
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>

#include "../comun/fx.h"

namespace EP {

enum Param {
	Model_, Decay, Release, Bell, Damper, StretchLow, StretchHigh, Stereo, Voices, Tune, Warmth,
	EqOn, Treble, Bass, DriveOn, DriveType, DriveGain, DriveTone,
	PhaserOn, PhaserSync, PhaserRate, PhaserNote, PhaserColor, PhaserStereo,
	TremoloOn, TremoloSync, TremoloRate, TremoloNote, TremoloDepth, TremoloStereo,
	ChorusOn, ChorusRate, ChorusIntensity, Volume, BassBoost, BendDown, BendUp, WheelTremolo, n_params
};

class Engine
{
public:
	Engine (double rate);
	void set_params (double const* p) { _p = p; }
	void note_on (int key, double velocity);
	void note_off (int key);
	void pedal (bool);
	void bend (double v) { _bend = v; }
	void wheel (double v) { _wheel = v; }
	void tempo (double v) { _tempo = v; }
	void silence ();
	void run (float* l, float* r, uint32_t n);

private:
	enum { n_voices = 88, block = 32 };
	struct Voice {
		bool   on = false, down = false, kept = false;
		int    key = 0, model = 0;
		long   age = 0;
		double phase = 0, swing = 0, loud = 0, out = 1, off_by = 0, bell = 0, pb[2] = {}, pole = 0, knock = 0, away = 0, left = 1, right = 1;
	};
	double const*  _p;
	double         _rate, _bend = 0, _wheel = 0, _tempo = 120;
	bool           _pedal = false;
	long           _age = 0;
	uint32_t       _seed = 7;
	Voice          _v[n_voices];
	FX::Biquad     _flat[3][2], _bass[2], _treble[2], _tone[2], _boost[2], _dc[2];
	FX::Modulation _phaser, _tremolo, _chorus;
};

} // namespace EP
