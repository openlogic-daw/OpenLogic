/*
 * OpenLogic - the sound of ES1: an analogue synth with its sub oscillator,
 * four filters, a router for its LFO and another for its second envelope
 *
 * From what was measured in Logic Pro 13, docs/es1.md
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

namespace ES1 {

enum Param {
	Tune, Glide, Mix, Drive, ModTime, ModMin, ModMax, Resonance, Release, Attack, Cutoff, Decay, Sustain, AdsrMin, AdsrMax, Wave, SubWave, Octave,
	FilterMode, Key, AmpMode, AmpMin, AmpMax, ModTo, LfoTo, LfoWave, WheelMin, WheelMax, Analog, BendUp, Volume, Voices, Chorus, Rate, BendDown, Boost, n_params
};

/** where the LFO and the second envelope may go */
enum Target { ToPitch, ToPulse, ToMix, ToCutoff, ToResonance, ToVolume, ToFM, ToLfo };

/** four poles with their feedback, solved without delay */
class Ladder
{
public:
	/** @p g the frequency, @p k the resonance, @p kept how much of the bass stays, @p tap after which pole it is heard */
	double operator() (double x, double g, double k, double kept, int tap);
	void   reset () { _s[0] = _s[1] = _s[2] = _s[3] = 0; }

private:
	double _s[4] = { 0, 0, 0, 0 };
};

/** Rate goes from -100 to 100: to the right Hz, 0 does not move, and to the left it follows the song */
double rate_hz (double);
int    rate_note (double);    ///< which of the notes, 0 the longest
double note_beats (int note); ///< how long it is
enum { n_notes = 14 };
/** the time of the second envelope also: to the left it falls and to the right it comes, ms */
double mod_ms (double);

class Engine
{
public:
	Engine (double rate);
	/** in the units of the table of plugin.cc; they are read while run () works */
	void set_params (double const* p) { _p = p; }
	void note_on (int key, double velocity); ///< 0..1
	void note_off (int key);
	void pedal (bool);
	void bend (double v) { _bend = v; }  ///< -1..1
	void wheel (double v) { _wheel = v; } ///< 0..1
	void tempo (double v) { _tempo = v > 0 ? v : 120; }
	void silence ();
	void run (float* l, float* r, uint32_t n);

private:
	enum { n_voices = 64, block = 16 };
	enum Stage { Rise, Fall, Fade };

	struct Voice {
		bool     on = false, held = false, kept = false;
		int      key = 0;
		uint32_t age = 0;
		Stage    stage = Rise;
		double   velocity = 0, env = 0, gate = 0, ramp = 0, was = 0, time = 0; ///< gate and ramp: the loudness without the envelope; was: that of the last block
		double   hz = 440, phase = 0, wide = -1, next = 0;                  ///< the phase is of two octaves below
		double   off = 0; ///< how much Analog moves its pitch
		bool     low = false;
		Ladder   filter;
	};

	int    most () const;
	bool   single () const;
	void   block_of (float* mono, uint32_t n);
	void   voice (Voice&, double* two, uint32_t n);
	void   lfo (uint32_t n);
	double noise ();

	double const*      _p;
	double             _rate, _bend, _wheel, _tempo;
	double             _lfo_at, _lfo, _held, _slow; ///< the LFO: where it is, what it is worth, and what it drew
	bool               _pedal;
	uint32_t           _clock, _seed;
	std::vector<int>   _keys; ///< that are down, for a single voice
	double             _last_note;
	Voice              _v[n_voices];
	LogicDSP::HalfBand _half;
	std::vector<float> _line; ///< of the chorus
	size_t             _at;
	double             _sweep, _hp_x, _hp_y;
	double             _back[2]; ///< how much later each side is now, in ms
};

} // namespace ES1
