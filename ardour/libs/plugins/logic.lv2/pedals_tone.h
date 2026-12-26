/*
 * OpenLogic - the pedals that change the tone: distortions, compressor, filters
 * and pitch
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include "parts.h"
#include "pedal_ports.h"

namespace OpenLogic {

/** A pedal that does the same to each channel */
struct Pedal : Effect {
	Shaper _shape;

	void start () { _shape.start (_rate); }
	virtual double pass (double x, int) { return x; }
	void run (Frame& s)
	{
		s.l = pass (s.l, 0);
		s.r = pass (s.r, 1);
	}
	/** 0 to 100, from dark to bright, in Hz */
	double tone (double pc, double low, double high) const { return low * pow (high / low, pc / 100) / _rate; }
};

/* ---- Candy Fuzz ---- */

struct CandyFuzz : Pedal, CandyFuzzPorts {
	Pole   _bass;
	Biquad _tone;

	void set ()
	{
		_bass.set (130 / _rate);
		_tone.peak (2600 / _rate, .8, 5);
	}
	double pass (double x, int c)
	{
		const double y = _shape.run (_bass.high (x, c), c, Shaper::Fuzzy, from_db (p (Drive) + 24), 0);
		return _tone.run (y, c) * from_db (p (Level) - 8);
	}
};

/* ---- Double Dragon ---- */

struct DoubleDragon : Pedal, DoubleDragonPorts {
	Biquad   _tone, _mid;
	Pole     _bass;
	Follower _env[2];

	void set ()
	{
		_bass.set ((choice (Mode) ? 220 : 60) / _rate);
		_tone.low_pass (tone (p (Tone), 700, 9000), .7071);
		/* Contour takes the middle away */
		_mid.peak (650 / _rate, .7, 4 - .14 * p (Contour));
		_env[0].set (ms (3), ms (140));
		_env[1].set (ms (3), ms (140));
	}
	double pass (double x, int c)
	{
		/* Squash: a compressor before the distortion keeps the notes for longer */
		const double v = x * from_db (p (Input)), e = _env[c].run (fabs (v)), q = p (Squash) / 100;
		const double g = pow (hi (e, .003) / .1, -.7 * q);
		const double y = _shape.run (_bass.high (v * g, c), c, choice (Mode) ? Shaper::Scream : Shaper::Tube, from_db (p (Drive) + 6), .1);
		return blend (v, _tone.run (_mid.run (y, c), c) * .2, p (Mix) / 100) * from_db (p (Level));
	}
};

/* ---- Fuzz Machine ---- */

struct FuzzMachine : Pedal, FuzzMachinePorts {
	Pole   _low, _high, _bass;

	void set ()
	{
		_bass.set (70 / _rate);
		_low.set (400 / _rate);
		_high.set (1100 / _rate);
	}
	double pass (double x, int c)
	{
		const double y = _shape.run (_bass.high (x, c), c, Shaper::Scream, from_db (p (Fuzz)), .2);
		/* from one filter to the other: between them a hole in the middle */
		return blend (_low.low (y, c) * 1.4, _high.high (y, c), p (Tone)) * from_db (p (Level) - 16);
	}
};

/* ---- Grinder ---- */

struct Grinder : Pedal, GrinderPorts {
	Pole   _bass, _top;
	Biquad _tone;

	void set ()
	{
		_bass.set (100 / _rate);
		_top.set (5500 / _rate);
		if (choice (Mode)) {
			_tone.peak (p (Filter) / _rate, .6, -16);
		} else {
			_tone.peak (p (Filter) / _rate, 1, 6);
		}
	}
	double pass (double x, int c)
	{
		const double y = _shape.run (_bass.high (x, c), c, Shaper::Hard, from_db (p (Grind)), 0);
		return _top.low (_tone.run (y, c), c) * from_db (p (Level) - 11);
	}
};

/* ---- Grit ---- */

struct Grit : Pedal, GritPorts {
	Pole _bass, _tone;

	void set ()
	{
		_bass.set (720 / _rate);
		_tone.set (p (Filter) / _rate);
	}
	double pass (double x, int c)
	{
		/* less gain for the bass, as in the operational amplifier of the original */
		const double v = x * .3 + _bass.high (x, c) * .7;
		return _tone.low (_shape.run (v, c, Shaper::Hard, from_db (p (Distortion) + 6), 0), c) * from_db (p (Volume));
	}
};

/* ---- Happy Face Fuzz ---- */

struct HappyFaceFuzz : Pedal, HappyFaceFuzzPorts {
	Pole _bass, _top;

	void set ()
	{
		_bass.set (45 / _rate);
		_top.set (6000 / _rate);
	}
	double pass (double x, int c)
	{
		const double y = _shape.run (_bass.high (x, c), c, Shaper::Fuzzy, from_db (p (Fuzz) + 10), .05);
		return _top.low (y, c) * from_db (p (Volume) + 2);
	}
};

/* ---- Hi-Drive ---- */

struct HiDrive : Pedal, HiDrivePorts {
	Pole _split;

	void set () { _split.set (1500 / _rate); }
	double pass (double x, int c)
	{
		const double g = from_db (p (Level));
		/* Treble lifts only what is above */
		const double v = choice (BoostMode) ? x * g : x + _split.high (x, c) * (g - 1);
		return _shape.run (v, c, Shaper::Tube, 1, 0);
	}
};

/* ---- Monster Fuzz ---- */

struct MonsterFuzz : Pedal, MonsterFuzzPorts {
	Biquad   _tone, _growl;
	Shaper   _second;
	Follower _env[2];

	void start ()
	{
		_shape.start (_rate);
		_second.start (_rate);
	}
	void set ()
	{
		_growl.shelf (220 / _rate, .7071, p (Growl), -1);
		_tone.low_pass (tone (p (Tone), 900, 12000), .8);
		_env[0].set (ms (1), ms (90));
		_env[1].set (ms (1), ms (90));
	}
	double pass (double x, int c)
	{
		/* Texture folds the wave; Grain opens and closes the sound at its end */
		const double e = _env[c].run (fabs (x)), t = p (Texture) / 100, k = p (Grain) / 100;
		const double y = _shape.run (_growl.run (x, c), c, Shaper::Scream, from_db (p (Roar)), .1);
		const double z = blend (y, _second.run (y, c, Shaper::Folded, 1 + 6 * t, 0), t);
		const double gate = clamp ((e - .008 * k) / (.012 * k + 1e-6), 0, 1);
		return _tone.run (z * blend (1, gate, k), c) * from_db (p (Level) - 13);
	}
};

/* ---- OctaFuzz ---- */

struct Octafuzz : Pedal, OctafuzzPorts {
	Pole   _bass, _dc;
	Biquad _tone;

	void set ()
	{
		_bass.set (90 / _rate);
		_dc.set (30 / _rate);
		_tone.low_pass (tone (p (Tone), 900, 12000), .7071);
	}
	double pass (double x, int c)
	{
		/* both halves on the same side: twice the frequency */
		const double v = _bass.high (x, c), up = _dc.high (fabs (v) * 2, c);
		return _tone.run (_shape.run (v * .35 + up, c, Shaper::Fuzzy, from_db (p (Fuzz) + 8), 0), c) * from_db (p (Level) - 12);
	}
};

/* ---- Rawk! Distortion ---- */

struct RawkDistortion : Pedal, RawkDistortionPorts {
	Pole   _bass;
	Biquad _mid, _top;

	void set ()
	{
		_bass.set (150 / _rate);
		_mid.peak (900 / _rate, .7, 5);
		_top.low_pass (tone (p (Tone), 1200, 11000), .7071);
	}
	double pass (double x, int c)
	{
		const double y = _shape.run (_mid.run (_bass.high (x, c), c), c, Shaper::Scream, from_db (p (Crunch)), .15);
		return _top.run (y, c) * from_db (p (Level) - 20);
	}
};

/* ---- Tube Burner ---- */

struct TubeBurner : Pedal, TubeBurnerPorts {
	Biquad   _low, _mid, _high;
	Pole     _tone, _bass;
	Follower _env[2];

	void set ()
	{
		_low.shelf (180 / _rate, .7071, p (Low), -1);
		_mid.peak (p (MidFreq) / _rate, .8, p (MidGain));
		_high.shelf (3200 / _rate, .7071, p (High), 1);
		_tone.set (p (Tone) / _rate);
		_bass.set ((on (Fat) ? 40 : 160) / _rate);
		_env[0].set (ms (5), ms (160));
		_env[1].set (ms (5), ms (160));
	}
	double pass (double x, int c)
	{
		/* the voltage of the valve falls when it has to work */
		const double e = _env[c].run (fabs (x)), g = from_db (p (Drive) + 3) / (1 + e * 12 * p (Squash) / 100);
		const double y = _shape.run (_bass.high (x, c), c, Shaper::Tube, g, p (Bias) / 100);
		return _tone.low (_high.run (_mid.run (_low.run (y, c), c), c), c) * from_db (p (Output) - 9);
	}
};

/* ---- Vintage Drive ---- */

struct VintageDrive : Pedal, VintageDrivePorts {
	Pole _bass, _tone;

	void set ()
	{
		_bass.set (720 / _rate);
		_tone.set (p (Tone) / _rate);
	}
	double pass (double x, int c)
	{
		/* only the middle and the treble go through the diodes: the bass, as it is.
		 * Fat leaves more of it */
		const double h = _bass.high (x, c);
		const double y = _shape.run (h, c, Shaper::Soft, from_db (p (Drive) * .6 + 6), 0) * .5 + (x - h) * (on (Fat) ? 1.6 : .7);
		return _tone.low (y, c) * from_db (p (Level) - 3);
	}
};

/* ---- Squash Compressor ---- */

/** Both channels turn down together. Sustain is the threshold; what it takes
 * away comes back at the output, so that a lower one is not a quieter one */
struct SquashCompressor : Effect, SquashCompressorPorts {
	Follower _env;
	double   _gain = 0;

	void set () { _env.set (ms (.3), ms (60)); }
	void run (Frame& s)
	{
		const double to = compression (to_db (_env.run (loudest (s))), p (Sustain), 8, 6);
		_gain += pole (ms (to < _gain ? (choice (Attack) ? 25 : 2) : 220)) * (to - _gain);
		const double g = from_db (_gain - p (Sustain) * .4 + p (Level) - 4);
		s.l *= g;
		s.r *= g;
		_meter[MeterReduction] = _gain;
	}
};

/* ---- Auto-Funk ---- */

struct AutoFunk : Effect, AutoFunkPorts {
	Svf      _f[2];
	Follower _env;

	void set () { _env.set (ms (6), ms (180)); }
	void run (Frame& s)
	{
		const double e = clamp (_env.run (loudest (s)) * from_db (p (Sensitivity) + 16) * 1.4, 0, 1);
		/* octaves from the bottom of the range */
		const double at = p (Cutoff) / 100 * 2.5 + (choice (UpDown) ? 2.5 * (1 - e) : 2.5 * e);
		const double g = svf_g ((choice (HiLo) ? 110 : 260) * pow (2, at) / _rate);
		_f[0].run (s.l, g, .22);
		_f[1].run (s.r, g, .22);
		if (choice (BPLP)) {
			s.l = _f[0].low * .7;
			s.r = _f[1].low * .7;
		} else {
			s.l = _f[0].band * .5;
			s.r = _f[1].band * .5;
		}
	}
};

/* ---- Classic Wah, Modern Wah ---- */

struct ClassicWah : Effect, ClassicWahPorts {
	Svf _f[2];

	void run (Frame& s)
	{
		const double g = svf_g (430 * pow (2050 / 430., p (PedalPosition)) / _rate);
		_f[0].run (s.l, g, .17);
		_f[1].run (s.r, g, .17);
		/* the coil lets some bass through too */
		s.l = _f[0].band * .6 + _f[0].low * .12;
		s.r = _f[1].band * .6 + _f[1].low * .12;
	}
};

struct ModernWah : Effect, ModernWahPorts {
	Svf _f[2];

	void run (Frame& s)
	{
		/* lowest and highest Hz, Q, how much of the low pass */
		static const double types[4][4] = { { 400, 1900, 5, .15 }, { 330, 2500, 4, .3 }, { 300, 3300, 6, 0 }, { 220, 1500, 3.5, .6 } };
		const int           m = choice (Mode);
		if (m == 4) {
			/* a pedal of volume */
			const double v = p (PedalPosition) * p (PedalPosition);
			s.l *= v;
			s.r *= v;
			return;
		}
		const double q = types[m][2] * pow (4, p (Q) / 50), g = svf_g (types[m][0] * pow (types[m][1] / types[m][0], p (PedalPosition)) / _rate);
		_f[0].run (s.l, g, 1 / q);
		_f[1].run (s.r, g, 1 / q);
		const double level = 1.4 / sqrt (q);
		s.l = _f[0].band * level + _f[0].low * types[m][3];
		s.r = _f[1].band * level + _f[1].low * types[m][3];
	}
};

/* ---- Graphic EQ ---- */

struct GraphicEq : Pedal, GraphicEqPorts {
	Biquad _f[7];

	void set ()
	{
		for (int i = 0; i < 7; ++i) {
			/* an octave each one, from 100 Hz */
			_f[i].peak (100 * pow (2, i) / _rate, 1.4, p (F01KHz + i));
		}
	}
	double pass (double v, int c)
	{
		double x = v;
		for (int i = 0; i < 7; ++i) {
			x = _f[i].run (x, c);
		}
		return x * from_db (p (Level));
	}
};

/* ---- Dr. Octave ---- */

/** Each time that the wave goes up through 0 a switch turns: half of its
 * frequency. A second switch after it: a quarter */
struct DrOctave : Pedal, DrOctavePorts {
	Biquad   _find[2], _round[2];
	Follower _env[2];
	double   _one[2] = { 1, 1 };
	double   _two[2] = { 1, 1 };
	bool     _high[2] = { false, false };

	void set ()
	{
		for (int i = 0; i < 2; ++i) {
			_find[i].low_pass (240 / _rate, .7071);
			_round[i].low_pass ((i ? 260 : 420) / _rate, .7071);
			_env[i].set (ms (3), ms (50));
		}
	}
	double pass (double x, int c)
	{
		const double v = _find[1].run (_find[0].run (x, c), c), e = _env[c].run (fabs (v));
		/* it has to go some way down before it may go up again */
		if (!_high[c] && v > .15 * e) {
			_high[c] = true;
			_one[c]  = -_one[c];
			if (_one[c] > 0) {
				_two[c] = -_two[c];
			}
		} else if (_high[c] && v < -.15 * e) {
			_high[c] = false;
		}
		const double a = _round[0].run (v * _one[c], c) * p (Octave1) / 100, b = _round[1].run (v * _one[c] * _two[c], c) * p (Octave2) / 100;
		const double d = p (Drive) / 100, y = (a + b) * 1.4;
		return x * p (Direct) / 100 + blend (y, _shape.run (y, c, Shaper::Diode, 1 + 9 * d, 0) / (1 + 2 * d), d);
	}
};

/* ---- Wham ---- */

struct Wham : Effect, WhamPorts {
	Shifter _shift[2];
	double  _ratio = 1;

	void start ()
	{
		_shift[0].size (int (ms (60)));
		_shift[1].size (int (ms (60)));
	}
	void set ()
	{
		static const double tunes[] = { -24, -12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, -.5, -.25, -.1, .1, .25, .5, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 24 };
		_ratio = pow (2, tunes[int (clamp (choice (Tune), 0, 31))] * p (PedalPosition) / 12);
	}
	void run (Frame& s)
	{
		const double m = p (Mix) / 100;
		s.l = blend (s.l, _shift[0].run (s.l, _ratio, ms (45), .4), m);
		s.r = blend (s.r, _shift[1].run (s.r, _ratio, ms (45), .4), m);
	}
};

} // namespace OpenLogic
