/*
 * OpenLogic - ES2: its sound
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
#include "../comun/digital.h"
#include "../comun/fx.h"

namespace ES2 {

enum { n_routes = 10 };
enum RoutePart { Target, Via, Source, Low, High, Inverse, Off, route_size };
enum Param {
	Tune, Analog, Cbd, Glide, BendUp, BendDown, Mode, Voices, Unison, OscStart, FilterReset,
	Osc1, Osc2 = Osc1 + 5, Osc3 = Osc2 + 5, /* semitones, cents, wave, shape, on */
	MixX = Osc3 + 5, MixY, Blend, Series, Cut1, Res1, Drive, Kind1, Cut2, Res2, Fm2, Kind2,
	Volume, SineLevel, DistKind, Dist, DistTone, FxKind, FxIntensity, FxSpeed, SquareX, SquareY,
	Lfo1Eg, Lfo1Rate, Lfo1Wave, Lfo2Rate, Lfo2Sync, Lfo2Note, Lfo2Wave,
	E1Attack, E1Decay, E1Vel, E2Attack, E2Decay, E2Sustain, E2Time, E2Release, E2Vel, E3Attack, E3Decay, E3Sustain, E3Time, E3Release, E3Vel,
	MacroDetune, MacroWave, MacroCutoff, MacroReso, MacroMod, MacroAttack, MacroDecay, MacroSustain, MacroRelease, MacroVolume,
	Routes, n_params = Routes + n_routes * route_size
};
enum Goal {
	G_None, G_Pitch123, G_Pitch1, G_Pitch2, G_Pitch3, G_Detune, G_OscWaves, G_Osc1Wave, G_Osc2Wave, G_Osc3Wave, G_SineLevel, G_Osc1Level, G_Osc2Level, G_Osc3Level,
	G_Cut12, G_Cut1Inv2, G_Cut1, G_Cut2, G_Res1, G_Res2, G_Drive, G_Fm, G_Blend, G_Amp, G_Pan, G_Lfo1Rate, n_goals
};
enum From { F_None, F_Lfo1, F_Lfo2, F_Env1, F_Env2, F_Env3, F_PadX, F_PadY, F_Kybd, F_Velo, F_Bender, F_ModWhl, F_Touch, F_WhlTouch, F_Random1, F_Random2, n_froms };
enum { Sine, Triangle, Saw, Square, Pulse, Special1, Special2, Special3, Digi }; ///< the special ones are not the same in each oscillator
extern char const *const goal_names, *const from_names, *const lfo_names, *const notes;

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
	void tempo (double v) { _tempo = v > 0 ? v : 120; }
	void silence ();
	void run (float* l, float* r, uint32_t n);

private:
	enum { n_voices = 32, block = 16 };
	struct Env {
		int    stage = 0; ///< 0 nothing, 1 up, 2 down, 3 stays, 4 out
		double v     = 0;
	};
	struct Ladder {
		double s[4] = {};
		double run (double x, double g, double k, int tap);
	};
	struct Voice {
		bool       on = false, down = false, kept = false;
		int        key = 0;
		long       age = 0;
		double     velocity = 0, glide = 0, side = 0, away = 0, r1 = 0, r2 = 0, since = 0;
		double     phase[3] = {}, sine = 0, was = 0, lfo = 0, lfo_a = 0, lfo_b = 0, gl = -1, gr = -1;
		Env        e1, e2, e3;
		FX::Svf    f1;
		Ladder     f2;
		LogicDSP::HalfBand half;
	};
	void   start (Voice&, int key, double velocity, double from, double side, bool fresh);
	void   voice (Voice&, float* l, float* r, uint32_t n);
	double wave (int osc, int kind, double shape, double phase, double inc) const;
	double random ();
	double lfo_value (int kind, double phase, double& a, double& b);

	double const*  _p;
	double         _rate, _bend = 0, _wheel = 0, _touch = 0, _tempo = 120, _lfo2 = 0, _lfo2_a = 0, _lfo2_b = 0, _lfo2_v = 0, _last = -1;
	bool           _pedal = false;
	long           _age = 0;
	uint32_t       _seed = 9;
	int            _held[32], _n_held = 0;
	Voice          _v[n_voices];
	OL::Digital    _digi;
	FX::Modulation _mod;
	FX::Biquad     _tone[2], _dc[2];
};

} // namespace ES2
