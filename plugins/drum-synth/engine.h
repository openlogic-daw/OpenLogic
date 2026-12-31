/*
 * OpenLogic - Drum Synth: its sound
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>

#include "../comun/fx.h"

namespace DS {

enum Param {
	Family, Kick, Snare, Percussion, Hat,
	KickPitch, KickTone, KickSaturation, KickShape, KickSweep, KickDecay,
	SnarePitch, SnareTone, SnareBody, SnareDirt, SnareDecay,
	PercPitch, PercTone, PercSnap, PercNoise, PercDecay,
	HatPitch, HatTone, HatBody, HatDecay,
	Volume, Tracking, Mode, n_params
};
extern char const *const kicks, *const snares, *const percussions, *const hats;

class Engine
{
public:
	Engine (double rate);
	void   set_params (double const* p) { _p = p; }
	void   note_on (int key, double velocity);
	void   note_off (int) {}
	void   bend (double v) { _bend = v; }
	void   silence ();
	void   run (float* l, float* r, uint32_t n);
	double hit () const { return _hit; }

private:
	enum { n_voices = 12, n_bells = 6 };
	/** What a hit is made of. Each type of drum gives its numbers when it starts */
	struct Voice {
		bool       on = false;
		long       age = 0;
		double     t = 0, gain = 0, last = 0;
		double     hz = 0, rise = 0, rise_ms = 1, tone = 0, tone_ms = 1, hold_ms = 0, bend_shape = 0; ///< the body
		double     hz2 = 0, tone2 = 0, tone2_ms = 1, fm = 0, fm_ms = 1;
		double     click = 0, click_ms = 1, noise = 0, noise_ms = 1, gate_ms = 1e9;
		double     metal = 0, metal_ms = 1, metal_hz = 0, metal_q = 1, squash = 0, splash = 0;
		int        claps = 0;
		double     clap_ms = 0, p = 0, p2 = 0, pf = 0, bell[n_bells] = {}, bell_hz[n_bells] = {};
		FX::Biquad a, b, m, o;
	};
	double const* _p;
	double        _rate, _bend = 0, _hit = 0;
	long          _age = 0;
	uint32_t      _seed = 3;
	Voice         _v[n_voices];
};

} // namespace DS
