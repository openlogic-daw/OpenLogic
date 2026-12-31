/*
 * OpenLogic - Vintage Clav: its sound
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>

#include "../comun/fx.h"

namespace CL {

enum Param {
	Model_, Voices, Tune, Warmth, BendRange, Stretch, Pressure, Damper, WheelDamper, Volume, Curve,
	Shape, Brilliance, ClickIntensity, ClickVelocity, ClickRandom,
	Tension, Damping, Stiffness, Inharmonicity, DecayTime, Release, PitchFall,
	PickupAB, PickupCD, PickupStereo, KeyStereo, LowerLeft, LowerRight, UpperLeft, UpperRight,
	Brilliant, Treble, Medium, Soft,
	FxOn, WahOn, WahMode, WahRange, WahEnvelope, WahPedal, CompOn, CompRatio, DistOn, DistGain, DistTone, ModOn, ModMode, ModIntensity, ModSync, ModRate, ModNote, n_params
};
static const int n_models = 14;
extern char const* const model_names;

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
	void touch (double v) { _touch = v; }
	void tempo (double v) { _tempo = v; }
	void silence ();
	void run (float* l, float* r, uint32_t n);

private:
	enum { n_voices = 32, n_tones = 72, block = 32 };
	struct Voice {
		bool   on = false, down = false, kept = false;
		int    key = 0, tones = 0, model = 0;
		long   age = 0;
		double velocity = 0, away = 0, pull = 0, sag = 0, click = 0, thud = 0;
		/* each tone is a point that goes around: its place, and how it sounds in each pickup */
		double x[n_tones], y[n_tones], c[n_tones], s[n_tones], ratio[n_tones], fall[n_tones], low[n_tones], up[n_tones];
	};
	void           aim (Voice&);
	double const*  _p;
	double         _rate, _bend = 0, _wheel = 0, _touch = 0, _tempo = 120, _env = 0, _gate = 0;
	bool           _pedal = false;
	long           _age = 0;
	uint32_t       _seed = 11;
	Voice          _v[n_voices];
	FX::Biquad     _pass[2], _tone[2], _dc[2];
	double         _dull[2] = {};
	FX::Svf        _wah[2], _wah2[2];
	FX::Squeeze    _squeeze;
	FX::Modulation _mod;
};

} // namespace CL
