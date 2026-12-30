/*
 * OpenLogic - the sound of Retro Synth: four engines (Analog, Sync, Table and
 * FM) before the same filter, envelopes and effects
 *
 * From what was measured in Logic Pro 13, docs/retro-synth.md
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>
#include <vector>

#include "../../ardour/libs/plugins/logic-dsp/filter.h"
#include "../../ardour/libs/plugins/logic-dsp/oscillator.h"

namespace RS {

enum Param {
	Type, Mix, SineLevel, ShapeMod, VibratoDepth,
	Wave1, Wave2, Semitones, Cents,
	SyncWave1, SyncWave2, SyncAmount,
	Table, Table1, Table2, TableTo, TableSemitones, TableCents,
	FmAmount, FmHarmonic, FmInharmonic, FmShape, FmTo,
	GlideOn, GlideKind, GlideMode, GlideTime,
	FilterOn, FilterType, Cutoff, Resonance, Key, FilterLfo, FilterEnv, FilterFm,
	EffectOn, EffectType, ChorusMix, ChorusRate, FlangerMix, FlangerRate,
	LfoWave, LfoSync, LfoRate, LfoNote, LfoVia, LfoSource,
	VibratoWave, VibratoSync, VibratoRate, VibratoNote, VibratoVia, VibratoSource,
	FilterAttack, FilterDecay, FilterSustain, FilterRelease, FilterVelocity,
	AmpAttack, AmpDecay, AmpSustain, AmpRelease, AmpVelocity,
	Volume, Polyphony, Unison, Transpose, Tune, Bend, Spread, Detune,
	VelocityTo, VelocityAmount, WheelTo, WheelAmount, TouchTo, TouchAmount,
	n_params
};

enum { Analog, Sync, Wavetable, Fm };
enum { n_notes = 14, n_tables = 6 };
extern char const* const table_names;
double note_beats (int);

/** it rises to one and a half and is cut at 1, and falls 20 dB in its time */
class Envelope
{
public:
	void   start () { _stage = 0; }
	void   stop () { _stage = 2; }
	double step (double dt, double attack, double decay, double sustain, double release);
	double value () const { return _v; }

private:
	int    _stage = 2;
	double _v     = 0;
};

/** a wave of one turn, with as many versions as octaves so that it has no more harmonics than it may */
class Waves
{
public:
	static Waves const& get (int table);
	/** the version for a wave that goes @p inc at each step */
	int level (double inc) const;
	/** @p shape 0..1 goes through its waves */
	float at (double phase, double shape, int level) const;

private:
	enum { frames = 16, size = 1024, levels = 9 };
	Waves (int table);
	std::vector<float> _d;
};

class Engine
{
public:
	Engine (double rate);
	/** in the units of the table of plugin.cc; they are read while run () works */
	void set_params (double const* p) { _p = p; }
	void note_on (int key, double velocity); ///< 0..1
	void note_off (int key);
	void pedal (bool);
	void bend (double v) { _bend = v; }   ///< -1..1
	void wheel (double v) { _wheel = v; } ///< 0..1
	void touch (double v) { _touch = v; } ///< 0..1
	void tempo (double v) { _tempo = v > 0 ? v : 120; }
	void silence ();
	void run (float* l, float* r, uint32_t n);

private:
	enum { n_notes_on = 16, n_unison = 8, block = 16 };

	/** one of the voices in unison */
	struct Part {
		double           p1 = 0, p2 = 0, sine = 0; ///< where each oscillator is
		double           high = 0, high2 = 0;      ///< the pulses: how wide
		double           off = 0;                  ///< out of tune, -1..1
		LogicDSP::Filter filter;
	};
	struct Lfo {
		double at = 0, value = 0;
	};
	struct Voice {
		bool     on = false, held = false, kept = false;
		int      key = 0, parts = 1;
		uint32_t age = 0;
		double   velocity = 0, was = 0, slide = 0, slid = 0, place = 0; ///< slide: how much is left to glide, and slid from where, in notes; place: from left to right
		Envelope amp, tone;
		Lfo      lfo, vibrato;
		Part     part[n_unison];
	};
	struct Echo {
		std::vector<float> line;
		double             back = 1;
	};

	void   lfo (Lfo&, uint32_t n, int wave, bool sync, double rate, int note, double via, int source) const;
	void   voice (Voice&, double* l, double* r, uint32_t n);
	void   effect (float* l, float* r, uint32_t n);
	double noise ();

	double const*      _p;
	double             _rate, _bend, _wheel, _touch, _tempo;
	bool               _pedal;
	uint32_t           _clock, _seed;
	std::vector<int>   _keys;
	int                _last;
	Voice              _v[n_notes_on];
	LogicDSP::HalfBand _half[2];
	Echo               _echo[2];
	size_t             _at;
	double             _sweep;
};

} // namespace RS
