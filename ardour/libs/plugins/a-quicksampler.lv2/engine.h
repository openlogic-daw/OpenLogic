/*
 * OpenLogic - the sound of Quick Sampler, that knows nothing of LV2 or of Ardour
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <memory>
#include <vector>

#include "../logic-dsp/filter.h"
#include "../logic-dsp/modulators.h"
#include "params.h"

namespace QuickSampler {

/** one or two channels of the same length */
struct Sample {
	std::vector<float> channel[2];
	double             rate = 48000;

	int64_t length () const { return channel[0].size (); }
	bool    stereo () const { return !channel[1].empty (); }
	float   at (int c, int64_t i) const { return i < 0 || i >= length () ? 0.f : channel[c][i]; }
};

/** Reads between samples with a windowed sinc. When it is played faster, what
 * would fold is taken away first */
class Reader
{
public:
	Reader ();
	float read (std::vector<float> const&, double at, double speed) const;

private:
	enum { half = 8, phases = 256, bands = 4 };
	std::vector<float> _t[bands];
};

class Engine
{
public:
	Engine (double rate);

	/** The value of each control; it is read while run () works */
	void set_params (float const* p) { _p = p; }
	void set_tempo (double bpm) { _bpm = bpm > 0 ? bpm : 120; }
	/** @return the one there was. Nothing sounds after it */
	Sample const* set_sample (Sample const*);
	/** three bytes at most */
	void midi (uint8_t const*, uint32_t size);
	/** adds nothing: it writes over them */
	void run (float* l, float* r, uint32_t n);
	void silence ();
	/** where the last note is in the sample, 0..1, or -1 */
	double playhead () const;
	int    sounding () const;

private:
	enum { max_voices = 72, block = 16 };

	struct Voice {
		bool                 on = false, held = false, pedal = false, dying = false;
		int                  key = 0, velocity = 0;
		uint32_t             age = 0;
		double               at = 0, dir = 1;      ///< in the sample
		double               from = 0, to = 0;     ///< of what is played
		double               note = 0, fade = 1, random = 0;
		double               gl = 0, gr = 0;       ///< gains of the end of the last block
		bool                 fresh = true, past_loop = false;
		LogicDSP::Envelope   penv, fenv, aenv;
		LogicDSP::LFO        lfo[2];
		double               lfo_now[2] = { 0, 0 };
		LogicDSP::Filter     filter[2];
	};
	struct Moved {
		double v[n_targets];
	};

	float  p (Param i) const { return _p[i]; }
	void   note_on (int key, int velocity);
	void   note_off (int key);
	void   let_go (Voice&);
	void   start (Voice&, int key, int velocity, bool legato);
	double source (Voice const&, int which) const;
	void   modulate (Voice const&, Moved&) const;
	LogicDSP::Envelope::Shape shape (int first, Moved const&, Target a) const;
	LogicDSP::LFO::Shape      lfo_shape (int n, Moved const*) const;
	void   voice (Voice&, float* l, float* r, uint32_t n);
	void   render (float* l, float* r, uint32_t n);

	double          _rate, _bpm;
	float const*    _p;
	Sample const*   _sample;
	Reader          _reader;
	Voice           _v[max_voices];
	LogicDSP::LFO   _mono[2];
	double          _mono_now[2];
	LogicDSP::Noise _noise;
	uint32_t        _clock;
	double          _bend, _touch, _cc[128], _last_note;
	bool            _pedal;
	std::vector<int> _keys; ///< that are down, for Mono
};

} // namespace QuickSampler
