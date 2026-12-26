/*
 * OpenLogic - distortions, Bitcrusher, ChromaGlow, Exciter and SubBass
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include "effect.h"
#include "ports.h"

namespace OpenLogic {

/* ---- Bitcrusher ---- */

struct Bitcrusher : Effect, BitcrusherPorts {
	Frame  _held;
	int    _count = 0;

	double shape (double v) const
	{
		const double top = from_db (p (ClipLevel));
		double       x = v * from_db (p (Drive)) / top;
		switch (choice (Mode)) {
			case 0:
				/* Fold: what goes over comes back */
				x = 1 - fabs (x - 1 - 4 * floor ((x + 1) / 4));
				break;
			case 1:
				x = clamp (x, -1, 1);
				break;
			default:
				/* Wrap: it goes on from the other side */
				x = x - 2 * floor ((x + 1) / 2);
				break;
		}
		const double steps = pow (2, choice (Resolution) - 1);
		return floor (x * steps + .5) / steps * top;
	}
	void run (Frame& s)
	{
		if (_count <= 0) {
			_held.l = shape (s.l);
			_held.r = shape (s.r);
			_count  = choice (Downsampling);
		}
		--_count;
		s.l = blend (s.l, _held.l, p (Mix) / 100);
		s.r = blend (s.r, _held.r, p (Mix) / 100);
	}
};

/* ---- ChromaGlow ---- */

struct Chromaglow : Effect, ChromaglowPorts {
	Oversample _over[2];
	Biquad     _low[2], _high[2];
	Pole       _split, _head, _dc;
	Follower   _env;
	double     _drive = 1, _trim = 1;

	void start ()
	{
		_over[0].start ();
		_over[1].start ();
		_env.set (ms (2), ms (120));
		_head.set (70 / _rate);
		_dc.set (8 / _rate);
	}
	void set ()
	{
		_drive = from_db (p (Drive) * (choice (Style) ? .36 : .24));
		_split.set (p (BypassFrequency) / _rate);
		/* 24 dB per octave: the resonance on the second half */
		for (int i = 0; i < 2; ++i) {
			const double q = i ? 1.3066 : .5412;
			_low[i].high_pass (p (LowCutFrequency) / _rate, i ? q * p (LowCutResonance) / .71 : q);
			_high[i].low_pass (p (HighCutFrequency) / _rate, i ? q * p (HighCutResonance) / .71 : q);
		}
		_trim = 1 / (1 + (_drive - 1) * .45);
	}
	double shape (double x) const
	{
		switch (choice (Model)) {
			case 0:
				/* Retro Tube: one half rounder than the other */
				return x >= 0 ? 1 - exp (-x) : tanh (x * .8) / .8;
			case 1:
				return (tanh (x + .15) - .14889) * 1.0227;
			case 2:
				/* Magnetic */
				return x / pow (1 + pow (fabs (x), 2.5), .4);
			case 3:
				return x / (1 + fabs (x) * .6);
			default:
				return x / sqrt (1 + x * x);
		}
	}
	double cuts (double v, int c, int where)
	{
		double x = v;
		if (on (LowCut) && choice (LowCutPosition) == where) {
			x = _low[1].run (_low[0].run (x, c), c);
		}
		if (on (HighCut) && choice (HighCutPosition) == where) {
			x = _high[1].run (_high[0].run (x, c), c);
		}
		return x;
	}
	double pass (double x, int c, double squeeze)
	{
		double       y = cuts (x * from_db (p (LevelIn)), c, 0), under = 0;
		if (on (BypassBelow)) {
			under = _split.low (y, c);
			y -= under;
		}
		if (choice (Model) == 2) {
			/* a tape has more bass around its head */
			y += _head.low (y, c) * .25;
		}
		const double dry = y;
		_over[c].up (y * _drive * squeeze);
		for (int i = 0; i < 4; ++i) {
			_over[c]._x[i] = shape (_over[c]._x[i]);
		}
		y = _dc.high (_over[c].down (), c) * _trim;
		if (choice (Style) == 0) {
			/* Clean keeps part of the sound as it was */
			y = blend (dry, y, .3 + .4 * p (Drive) / 100);
		}
		return blend (x, cuts (y + under, c, 1) * from_db (p (LevelOut)), p (Mix) / 100);
	}
	void run (Frame& s)
	{
		const double e = _env.run (hi (fabs (s.l), fabs (s.r))), k = choice (Model) == 3 ? 1 / (1 + e * _drive) : 1;
		s.l = pass (s.l, 0, k);
		s.r = pass (s.r, 1, k);
	}
};

/* ---- Clip Distortion ---- */

/** Two filters of 6 dB before and after the clipping, a mixer, and a shelf */
struct ClipDistortion : Effect, ClipDistortionPorts {
	Oversample _over[2];
	Pole       _tone, _clip, _post, _dc;
	Biquad     _shelf;

	void start ()
	{
		_over[0].start ();
		_over[1].start ();
		_dc.set (10 / _rate);
	}
	void set ()
	{
		_tone.set (p (Tone) / _rate);
		_clip.set (p (ClipFilter) / _rate);
		_post.set (p (LPFilter) / _rate);
		_shelf.shelf (p (HighShelving) / _rate, .7071, p (HighShelvingGain), 1);
	}
	double pass (double v, int c)
	{
		const double x = v * from_db (p (InputGain)), h = _tone.high (x, c), b = p (Symmetry) / 100 * .7;
		_over[c].up (h * from_db (p (Drive)));
		for (int i = 0; i < 4; ++i) {
			_over[c]._x[i] = tanh (_over[c]._x[i] + b);
		}
		const double wet = _clip.low (_dc.high (_over[c].down (), c), c);
		return _shelf.run (_post.low (blend (x, wet, p (Mix) / 100), c), c) * from_db (p (OutputGain));
	}
	void run (Frame& s)
	{
		s.l = pass (s.l, 0);
		s.r = pass (s.r, 1);
	}
};

/* ---- Distortion, Overdrive ---- */

/** @param hardness of the corner of the curve */
static double
corner (double x, double hardness)
{
	return x / pow (1 + pow (fabs (x), hardness), 1 / hardness);
}

struct DistortionEffect : Effect, DistortionPorts {
	Oversample _over[2];
	Biquad     _tone;

	virtual double hardness () const { return 6; }
	void start ()
	{
		_over[0].start ();
		_over[1].start ();
	}
	void set () { _tone.low_pass (p (Tone) * 4 / _rate, .6); }
	double pass (double x, int c)
	{
		_over[c].up (x * from_db (p (Drive) + 6));
		for (int i = 0; i < 4; ++i) {
			_over[c]._x[i] = corner (_over[c]._x[i], hardness ());
		}
		return _tone.run (_over[c].down (), c) * from_db (p (Output) - (on (LevelCompensation) ? p (Drive) * .3 + 3 : 0));
	}
	void run (Frame& s)
	{
		s.l = pass (s.l, 0);
		s.r = pass (s.r, 1);
	}
};

/** the same controls in the same order, and a rounder curve */
struct Overdrive : DistortionEffect {
	enum { Controls = OverdrivePorts::Controls, Meters = 0 };

	double hardness () const { return 1.6; }
	static char const* name () { return OverdrivePorts::name (); }
};

/* ---- Distortion II ---- */

/** the preamplifier of an electric organ: three stages, one after another */
struct DistortionIi : Effect, DistortionIiPorts {
	Oversample _over[2];
	Pole       _bass, _dc;
	Biquad     _tone;

	void start ()
	{
		_over[0].start ();
		_over[1].start ();
		_dc.set (12 / _rate);
	}
	void set ()
	{
		static const double bass[] = { 40, 180, 90 };
		_bass.set (bass[choice (Type)] / _rate);
		_tone.low_pass (500 * pow (24, p (Tone) / 100) / _rate, .7071);
	}
	double shape (double v) const
	{
		const int t = choice (Type);
		if (t == 0) {
			return tanh (v + .4) - .37995;
		}
		if (t == 1) {
			return corner (v * 1.5, 4) * .8;
		}
		const double a = tanh (v * 2 + .3) - .29131;
		return corner (a * 3, 5);
	}
	double pass (double v, int c)
	{
		const double g = from_db (p (PreGain) + p (Drive) * .4), x = _bass.high (v, c);
		_over[c].up (x * g);
		for (int i = 0; i < 4; ++i) {
			_over[c]._x[i] = shape (_over[c]._x[i]);
		}
		return _tone.run (_dc.high (_over[c].down (), c), c) * from_db (-p (Drive) * .14);
	}
	void run (Frame& s)
	{
		s.l = pass (s.l, 0);
		s.r = pass (s.r, 1);
	}
};

/* ---- Phase Distortion ---- */

/** The sound, filtered, moves the reader of its own delay */
struct PhaseDistortion : Effect, PhaseDistortionPorts {
	Line   _line[2];
	Biquad _filter;

	void start ()
	{
		_line[0].size (int (ms (42)));
		_line[1].size (int (ms (42)));
	}
	void set () { _filter.low_pass (p (Cutoff) / _rate, .7071 * pow (20, p (Resonance) / 100)); }
	void run (Frame& s)
	{
		const double a = _filter.run (s.l, 0), b = _filter.run (s.r, 1);
		_line[0].put (s.l);
		_line[1].put (s.r);
		const double d = ms (20) * p (Delay) / 100, k = p (Intensity) / 100, way = on (PhaseReverse) ? -1 : 1;
		const double l = _line[0].at (d * (1 + k * tanh (a)) + 1), r = _line[1].at (d * (1 + way * k * tanh (b)) + 1);
		s.l = on (Monitor) ? a : blend (s.l, l, p (Mix) / 100);
		s.r = on (Monitor) ? b : blend (s.r, r, p (Mix) / 100);
	}
};

/* ---- Exciter ---- */

struct Exciter : Effect, ExciterPorts {
	Oversample _over[2];
	Biquad     _before, _after;

	void start ()
	{
		_over[0].start ();
		_over[1].start ();
	}
	void set ()
	{
		_before.high_pass (p (Frequency) / _rate, .7071);
		_after.high_pass (p (Frequency) / _rate, .7071);
	}
	double pass (double v, int c)
	{
		_over[c].up (_before.run (v, c) * 4);
		for (int i = 0; i < 4; ++i) {
			const double x = _over[c]._x[i];
			_over[c]._x[i] = choice (Color) ? tanh (x * 2 + .5) - .46212 : tanh (x) + .35 * x * x / (1 + x * x);
		}
		return _after.run (_over[c].down (), c) * p (Harmonics) / 100 + (on (DrySignal) ? v : 0);
	}
	void run (Frame& s)
	{
		s.l = pass (s.l, 0);
		s.r = pass (s.r, 1);
	}
};

/* ---- SubBass ---- */

/** Finds each wave of a narrow band and plays a sine two or more times slower */
struct Subbass : Effect, SubbassPorts {
	Biquad   _band[2][2];
	Follower _env[2];
	Cycle    _phase[2];
	double   _last[2] = { 0, 0 };
	double   _since[2] = { 0, 0 };
	double   _step[2] = { 0, 0 };

	void set ()
	{
		for (int i = 0; i < 2; ++i) {
			const int    o = i * (LowRatio - HighRatio);
			const double f = p (HighCenter + o), b = p (HighBandwidth + o), q = 1 / (2 * sinh (.34657 * b));
			_band[i][0].band_pass (f / _rate, q);
			_band[i][1].band_pass (f / _rate, q);
			_env[i].set (ms (6), ms (60));
			if (_step[i] <= 0) {
				_step[i] = f / _rate;
			}
		}
	}
	void run (Frame& s)
	{
		const double x = (s.l + s.r) / 2;
		double       y = 0;
		for (int i = 0; i < 2; ++i) {
			const int    o = i * (LowRatio - HighRatio);
			const double b = _band[i][1].run (_band[i][0].run (x, 0), 0);
			_since[i] += 1;
			if (_last[i] < 0 && b >= 0) {
				/* between half and twice the centre */
				const double c = p (HighCenter + o) / _rate;
				_step[i] += .2 * (clamp (1 / _since[i], c / 2, c * 2) - _step[i]);
				_since[i] = 0;
			}
			_last[i] = b;
			const double m = p (FreqMix) / 100;
			y += sine (_phase[i].step (_step[i] / p (HighRatio + o))) * _env[i].run (fabs (b)) * 1.5 * (i ? m : 1 - m) * 2;
		}
		s.l = s.l * p (Dry) / 100 + y * p (Wet) / 100;
		s.r = s.r * p (Dry) / 100 + y * p (Wet) / 100;
	}
};

void
add_distortion (std::vector<Kind>& l)
{
	l.push_back (kind<Bitcrusher> ());
	l.push_back (kind<Chromaglow> ());
	l.push_back (kind<ClipDistortion> ());
	l.push_back (kind<DistortionEffect> ());
	l.push_back (kind<DistortionIi> ());
	l.push_back (kind<Overdrive> ());
	l.push_back (kind<PhaseDistortion> ());
	l.push_back (kind<Exciter> ());
	l.push_back (kind<Subbass> ());
}

} // namespace OpenLogic
