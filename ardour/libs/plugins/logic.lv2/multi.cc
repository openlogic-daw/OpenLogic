/*
 * OpenLogic - Phat FX and Step FX: many small effects in a row, and pads,
 * envelopes and patterns that move their controls
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include "multi_ports.h"
#include "parts.h"
#include "tank.h"

namespace OpenLogic {

/** An effect whose controls can be moved by others. It looks at them each few
 * samples */
struct Moved : Effect {
	enum { Every = 8 };

	std::vector<double> _mod;
	std::vector<double> _now;
	/** the controls that something has moved until now */
	std::vector<int>    _moving;
	int                 _wait = 0;
	bool                _all = true;

	/** see limit_of () in the ports */
	virtual double limit (int, int) const { return 0; }
	/** calls push () for each control that something moves */
	virtual void move () {}
	/** what has to be measured again when a control is at another place */
	virtual void arrange () {}

	void set ()
	{
		if (_now.empty ()) {
			_mod.assign (_p.size (), 0);
			_now.assign (_p.size (), 0);
			_moving.reserve (_p.size ());
		}
		_all = true;
	}
	/** a control with what moves it */
	double v (int i) const { return _now[i]; }
	/** @param by 1 for all its range */
	void push (int control, double by)
	{
		if (control < 0) {
			return;
		}
		for (size_t i = 0; i < _moving.size (); ++i) {
			if (_moving[i] == control) {
				_mod[control] += by;
				return;
			}
		}
		_moving.push_back (control);
		_mod[control] = by;
	}
	double moved (int i) const
	{
		const double x = p (i), m = _mod[i], a = limit (i, 0), b = limit (i, 1);
		if (m == 0) {
			return x;
		}
		if (limit (i, 2) > 0) {
			return a * pow (b / a, clamp (log2 (x / a) / log2 (b / a) + m, 0, 1));
		}
		return clamp (x + m * (b - a), a, b);
	}
	/** call it for each sample, before anything else */
	void look ()
	{
		if (--_wait > 0) {
			return;
		}
		_wait = Every;
		for (size_t i = 0; i < _moving.size (); ++i) {
			_mod[_moving[i]] = 0;
		}
		move ();
		if (_all) {
			for (size_t i = 0; i < _now.size (); ++i) {
				_now[i] = p (i);
			}
		}
		for (size_t i = 0; i < _moving.size (); ++i) {
			const double x = moved (_moving[i]);
			if (_now[_moving[i]] != x) {
				_now[_moving[i]] = x;
				_all             = true;
			}
		}
		if (_all) {
			arrange ();
			_all = false;
		}
	}
};

/* ---- the filter ---- */

/** The types of the menus of Phat FX and Step FX: low pass, band pass and high
 * pass with six characters, combs, notch and peak. One channel */
struct Multimode {
	Svf    _a, _b;
	Line   _comb;
	double _g = .1;
	double _k = 1;
	double _late = 100;
	double _res = 0;
	double _in = 1;
	double _out = 1;
	int    _type = 0;
	int    _kind = 0;
	bool   _steep = false;
	/** Sharp, Smooth, Edgy, Rich, Clean, Gritty */
	int    _is = 0;

	/** @param lowest Hz */
	void start (double rate, double lowest) { _comb.size (int (rate / lowest)); }
	/** @param f frequency / rate, @param res @param drive 0 to 1 */
	void set (int type, double f, double res, double drive)
	{
		/* highest Q, and how much louder the sound is in the filter */
		static const double most[] = { 25, 3, 14, 9, 11, 12 };
		static const double level[] = { 1, 1.2, 1.6, 2, 1, 4 };
		_type  = type;
		_kind  = type >= 24 ? 3 : type >> 3;
		_steep = _kind < 3 && type % 8 > 5;
		_is    = _kind == 3 ? 4 : _steep ? type % 8 - 4 : type % 8;
		_g     = svf_g (f);
		_k     = 1.4142 * pow (.7071 / most[_is], res);
		_in    = level[_is] * from_db (24 * drive);
		/* the level that it loses at its end comes back in part */
		_out   = _in > 1 ? pow (_in, .4) : 1;
		_late  = 1 / hi (f, 1e-5) - 1; /* it is read before the new sample is in */
		_res   = res;
	}
	/** Clean and Sharp stay as they are, the others have an end */
	double bend (double x) const
	{
		if (_in <= 1) {
			return x;
		}
		const double y = x * _in;
		switch (_is) {
			case 1:
				return tanh (y) / _in;
			case 3:
				/* one half more than the other */
				return (tanh (y + .25) - .244919) / _in * 1.0638;
			case 5:
				return clamp (y, -1, 1) / _in;
			default:
				return corner (y, 4) / _in;
		}
	}
	double run (double v)
	{
		const double x = bend (v) * _out;
		if (_kind == 3) {
			return other (x);
		}
		_a.run (x, _g, _k);
		if (_kind == 1) {
			/* 0 dB in the middle */
			if (_steep) {
				_b.run (_a.band * _k, _g, 1);
				return _b.band;
			}
			return _a.band * _k;
		}
		const double y = _kind == 0 ? _a.low : _a.high;
		if (!_steep) {
			return y;
		}
		_b.run (y, _g, 1.8478);
		return _kind == 0 ? _b.low : _b.high;
	}
	double other (double x)
	{
		if (_type < 27) {
			const double r = .97 * _res, d = _comb.at (_late);
			_comb.put (x + (_type == 26 ? r : -r) * d);
			/* the one in the middle turns the phase too */
			return (_type == 25 ? x - d : x + (_type == 26 ? d : -d)) * (1 - .5 * r) * .7;
		}
		_a.run (x, _g, 1 / (.7 + 9 * _res));
		return _type == 27 ? _a.low + _a.high : x + _a.band * (.5 + _res);
	}
};

/* ---- the distortions ---- */

/** The types of the three distortions of Phat FX, both channels */
struct Dirt {
	enum { SoftSaturation, Diode, Tube, Scream, VariDrive, Squared, DirtType, GritType, BitCrusher, Downsampler, Exciter };

	Shaper _shape;
	Pole   _high;
	double _held[2] = { 0, 0 };
	double _count[2] = { 0, 0 };

	void start (double rate)
	{
		_shape.start (rate);
		_high.set (3500 / rate);
	}
	/** @param d drive, 0 to 1. At 0 it does nothing */
	double run (double x, int c, int type, double d)
	{
		if (type == BitCrusher) {
			/* from 16 bits to 3 */
			const double n = pow (2, 15 - 12.5 * d);
			return d > 0 ? floor (x * n + .5) / n : x;
		}
		if (type == Downsampler) {
			_count[c] -= 1;
			if (_count[c] <= 0) {
				_count[c] += pow (64, d);
				_held[c] = x;
			}
			return _held[c];
		}
		const double g = from_db (36 * d);
		if (type == Exciter) {
			return d > 0 ? x + d * _shape.run (_high.high (x, c), c, Shaper::Tube, 4, .2) : x;
		}
		if (d <= 0) {
			return x;
		}
		switch (type) {
			case SoftSaturation:
				return _shape.run (x, c, Shaper::Soft, g, 0) / sqrt (g);
			case Diode:
				return _shape.run (x, c, Shaper::Diode, g, 0) / sqrt (g);
			case Tube:
				return _shape.run (x, c, Shaper::Tube, g, 0) / sqrt (g);
			case Scream:
				return _shape.run (x, c, Shaper::Scream, g * 1.5, .2) / sqrt (g);
			case VariDrive:
				return _shape.run (x, c, Shaper::Tube, g, .8 * d) / sqrt (g);
			case Squared:
				return _shape.run (x, c, Shaper::Hard, g * g, 0) / g * (1 + d);
			case DirtType:
				return _shape.run (x, c, Shaper::Fuzzy, g, .1 * d) / sqrt (g);
			default:
				return _shape.run (x, c, Shaper::Folded, g, 0) / sqrt (g);
		}
	}
};

/** a sound that does not go over 0 dB */
inline double
soft_limit (double x)
{
	const double a = fabs (x);
	return a < .7 ? x : (x < 0 ? -1 : 1) * (.7 + .3 * tanh ((a - .7) / .3));
}

/* ---- Phat FX ---- */

struct PhatFx : Moved, PhatFxPorts {
	Multimode _low[2], _high[2], _filter[2];
	Dirt      _dirt[3];
	Line      _line[2], _dry[2];
	Pole      _bass, _sub, _top;
	Biquad    _shelf;
	Shaper    _clip;
	Cycle     _chorus;
	Cycle     _lfo[2];
	double    _dice[2] = { 0, 0 };
	Dice      _next;
	double    _env = 0;
	double    _up = 1;
	double    _down = 1;
	double    _gain = 0;
	Follower  _level;
	double    _release = 1;

	double limit (int control, int what) const { return limit_of (control, what); }
	void start ()
	{
		for (int c = 0; c < 2; ++c) {
			_low[c].start (_rate, 20);
			_high[c].start (_rate, 20);
			_filter[c].start (_rate, 19);
			_line[c].size (int (ms (60)));
			_dry[c].size (64);
		}
		for (int i = 0; i < 3; ++i) {
			_dirt[i].start (_rate);
		}
		_clip.start (_rate);
		_top.set (9000 / _rate);
	}
	void set ()
	{
		Moved::set ();
		/* they reach it in this time, 99 % of the way */
		_up   = pole (_rate * p (EnvelopeAttack) / 4.6);
		_down = pole (_rate * p (EnvelopeRelease) / 4.6);
	}
	/** a control by its place in the menus of targets */
	int target (int menu) const
	{
		static const int all[] = { -1, BandpassLowCutoff, BandpassHighCutoff, BandpassLowResonance, BandpassHighResonance, BandpassRejectMix,
		                           DistortionDrive1, DistortionDrive2, DistortionDrive3, FilterCutoff, FilterResonance, FilterDrive, FilterMix,
		                           ModFXMix, ModFXRate, BassEnhancerAmount, BassEnhancerTune, CompressorAmount, CompressorRelease,
		                           MasterInputGain, MasterMix, MasterOutput };
		return all[choice (menu)];
	}
	double shape (int type, double q, int i) const
	{
		static const int waves[] = { 1, 0, 2, 3, 4 };
		return type > 4 ? _dice[i] : wave (waves[type], q, .5);
	}
	void move ()
	{
		if (on (XYPadXOn)) {
			push (target (XYPadXTarget1), p (XYPadX) * p (XYPadXDepth1) / 10000);
			push (target (XYPadXTarget2), p (XYPadX) * p (XYPadXDepth2) / 10000);
		}
		if (on (XYPadYOn)) {
			push (target (XYPadYTarget1), p (XYPadY) * p (XYPadYDepth1) / 10000);
			push (target (XYPadYTarget2), p (XYPadY) * p (XYPadYDepth2) / 10000);
		}
		if (on (Envelope)) {
			push (target (EnvelopeTarget), _env * p (EnvelopeDepth) / 100);
		}
		for (int i = 0; i < 2; ++i) {
			const int o = i * (LFO2 - LFO1);
			if (!on (LFO1 + o)) {
				continue;
			}
			const double was = _lfo[i]._p;
			double       q = 0;
			if (on (LFO1Sync + o)) {
				q          = song (choice (LFO1Note + o));
				_lfo[i]._p = q;
			} else {
				q = _lfo[i].step (p (LFO1Rate + o) * Every / _rate);
			}
			if (q < was) {
				_dice[i] = _next.both ();
			}
			push (target (LFO1Target + o), shape (choice (LFO1Shape + o), q, i) * p (LFO1Depth + o) / 200);
		}
	}
	void arrange ()
	{
		/* the menu of the band pass has another order than that of the filter */
		static const int types[] = { 4, 1, 2, 3, 0, 5 };
		const int        t = types[choice (BandpassType)];
		for (int c = 0; c < 2; ++c) {
			_low[c].set (16 + t, v (BandpassLowCutoff) / _rate, v (BandpassLowResonance) / 100, 0);
			_high[c].set (t, v (BandpassHighCutoff) / _rate, v (BandpassHighResonance) / 100, 0);
			_filter[c].set (choice (FilterType), v (FilterCutoff) / _rate, v (FilterResonance) / 100, v (FilterDrive) / 100);
		}
		const double f = v (BassEnhancerTune) / _rate;
		_bass.set (f * 1.5);
		_sub.set (f * .4);
		_shelf.shelf (f * 1.6, .8, v (BassEnhancerAmount) * .15, -1);
		_release = pole (ms (v (CompressorRelease)));
		_level.set (ms (1), ms (30));
	}
	/** the first two are before the filter, the third after Mod FX
	 * @return 1 if the sound comes late out of it */
	int distort (Frame& s, int i)
	{
		const int    t = choice (DistortionType1 + 2 * i);
		const double d = v (DistortionDrive1 + 2 * i) / 100;
		s.l = _dirt[i].run (s.l, 0, t, d);
		s.r = _dirt[i].run (s.r, 1, t, d);
		return d > 0 && t < Dirt::BitCrusher ? 1 : 0;
	}
	void chorus (Frame& s)
	{
		/* ms, how much they move, how much comes back, voices */
		static const double modes[4][4] = { { 7, 2.2, 0, 1 }, { 11, 1.6, 0, 2 }, { 24, 3, 0, 2 }, { 5, 4, .55, 2 } };
		const int           m = choice (ModFXMode);
		const double        q = _chorus.step (v (ModFXRate) / _rate), mix = v (ModFXMix) / 100;
		double              y[2];
		for (int c = 0; c < 2; ++c) {
			const double late = c * .25;
			y[c] = _line[c].at (ms (modes[m][0] + modes[m][1] * sine (ahead (q, late))));
			if (modes[m][3] > 1) {
				y[c] = .7 * (y[c] + _line[c].at (ms (modes[m][0] * 1.31 + modes[m][1] * sine (ahead (q, late + .5)))));
			}
		}
		_line[0].put (s.l + y[0] * modes[m][2]);
		_line[1].put (s.r + y[1] * modes[m][2]);
		s.l = blend (s.l, y[0], mix);
		s.r = blend (s.r, y[1], mix);
	}
	double enhance (double x, int c)
	{
		const double a = v (BassEnhancerAmount) / 100;
		if (choice (BassEnhancerMode) == 1) {
			return _shelf.run (x, c);
		}
		/* new harmonics of the bass: they are heard where the bass is not */
		const double low = _sub.high (_bass.low (x, c), c);
		if (choice (BassEnhancerMode) == 0) {
			return x + a * 1.6 * _clip.run (low, c, Shaper::Tube, 3, .3) / 2;
		}
		return x + a * _clip.run (low, c, Shaper::Hard, 12, .1) / 4;
	}
	void compress (Frame& s, Frame const& key)
	{
		/* ms of attack, ratio, knee in dB */
		static const double modes[9][3] = { { 10, 4, 6 }, { .1, 20, 0 }, { 5, 3, 3 }, { 3, 5, 3 }, { .5, 8, 4 }, { 8, 6, 0 }, { 15, 4, 10 }, { 1, 12, 6 }, { 20, 3, 12 } };
		const int           m = choice (CompressorMode);
		const double        amount = v (CompressorAmount), level = to_db (_level.run (loudest (key)));
		/* -12 dB takes 12 dB from a sound at 0 dB */
		const double threshold = amount / (1 - 1 / modes[m][1]), to = compression (level, threshold, modes[m][1], modes[m][2]);
		_gain += (to < _gain ? pole (ms (modes[m][0])) : _release) * (to - _gain);
		/* half of it comes back */
		const double g = from_db (_gain - amount / 2);
		s.l *= g;
		s.r *= g;
	}
	void run (Frame& s)
	{
		const Frame key = on (SideChain) ? Frame (_key.l, _key.r) : Frame (s.l, s.r);
		const double e = lo (1, loudest (key));
		_env += (e > _env ? _up : _down) * (e - _env);
		look ();
		const double g = from_db (v (MasterInputGain));
		int          shaped = 0;
		s.l *= g;
		s.r *= g;
		_dry[0].put (s.l);
		_dry[1].put (s.r);
		if (on (Bandpass)) {
			const double l = _high[0].run (_low[0].run (s.l)), r = _high[1].run (_low[1].run (s.r)), m = v (BandpassRejectMix) / 100;
			s.l = l + m * (s.l - l);
			s.r = r + m * (s.r - r);
		}
		if (on (Distortion)) {
			shaped += distort (s, 0) + distort (s, 1);
		}
		if (on (Filter)) {
			const double m = v (FilterMix) / 100;
			s.l = blend (s.l, _filter[0].run (s.l), m);
			s.r = blend (s.r, _filter[1].run (s.r), m);
		}
		if (on (ModFX)) {
			chorus (s);
		}
		if (on (Distortion)) {
			shaped += distort (s, 2);
		}
		if (on (BassEnhancer)) {
			s.l = enhance (s.l, 0);
			s.r = enhance (s.r, 1);
		}
		if (on (Compressor)) {
			compress (s, on (SideChain) ? key : Frame (s.l, s.r));
		} else {
			_gain = 0;
		}
		_meter[MeterReduction] = _gain;
		/* the filters of each distortion are late by this */
		const double m = v (MasterMix) / 100, late = 1.11 * shaped, o = from_db (v (MasterOutput));
		if (m < 1) {
			s.l = blend (shaped > 0 ? _dry[0].at (late) : _dry[0].tap (0), s.l, m);
			s.r = blend (shaped > 0 ? _dry[1].at (late) : _dry[1].tap (0), s.r, m);
		}
		s.l *= o;
		s.r *= o;
		if (choice (MasterLimiter) == 1) {
			s.l = clamp (s.l, -1, 1);
			s.r = clamp (s.r, -1, 1);
		} else if (choice (MasterLimiter) == 2) {
			s.l = soft_limit (s.l);
			s.r = soft_limit (s.r);
		}
		_meter[MeterOutput] = clamp (fall (_meter[MeterOutput], loudest (s)), -60, 6);
	}
};

/* ---- Step FX ---- */

struct StepFx : Moved, StepFxPorts {
	enum { Gate = 1, PanTarget = 2, Next = StepMod2 - StepMod1 };

	Multimode _filter[2];
	Dirt      _exciter, _dirt;
	Comb      _comb;
	Cycle     _chorus;
	Line      _line[2];
	Glide     _glide[2];
	Biquad    _delay_high, _delay_low, _delay_band;
	Tank      _tank;
	double    _open = 1;
	double    _gate = 1;
	double    _soft = 1;
	double    _side = 0;
	double    _value = 0;
	/** what the reverb was made for */
	double    _room = -1;
	double    _long = 0;

	double limit (int control, int what) const { return limit_of (control, what); }
	void start ()
	{
		_filter[0].start (_rate, 19);
		_filter[1].start (_rate, 19);
		_exciter.start (_rate);
		_dirt.start (_rate);
		_comb.start (_rate);
		_line[0].size (int (ms (4000)));
		_line[1].size (int (ms (4000)));
		_delay_low.high_pass (220 / _rate, .7071);
		_tank.start (_rate);
		_soft = pole (ms (.7));
	}
	int target (int menu) const
	{
		static const int all[] = { -1, -1, Pan, FilterCutoff, FilterResonance, FilterMix, DistortionExciter, DistortionDirt, ModFXDelay, ModFXRate, ModFXDepth,
		                           ModFXFeedback, ModFXMix, DelayFeedback, DelayCutoff, DelayMix, ReverbTime, ReverbMix, MasterInputGain, MasterMix,
		                           MasterOutput, StepMod1Depth, StepMod2Depth, StepMod3Depth };
		return all[choice (menu)];
	}
	/** Where a step begins. Each second one is late with Swing */
	double begins (int step, double late) const { return step + (step % 2 ? late : 0); }
	/** The envelope of a pattern now, 0 to 1. Steps that are tied sound as a
	 * longer one, with the value of the first of them, that is left in _value */
	double pattern (int o)
	{
		const int    n = int (clamp (choice (StepMod1NumSteps + o), 1, 16));
		const double at = _beat / beats (choice (StepMod1Rate + o)), q = at - floor (at / n) * n, late = clamp (p (StepMod1Swing + o) / 50 - 1, 0, .9);
		int          i = int (clamp (floor (q), 0, n - 1));
		if (i % 2 && q < begins (i, late)) {
			--i;
		}
		int a = i, b = i;
		while (a > 0 && on (StepMod1Tie1 + o + a - 1)) {
			--a;
		}
		while (b < n - 1 && on (StepMod1Tie1 + o + b)) {
			++b;
		}
		const double from = begins (a, late), to = b == n - 1 ? n : begins (b + 1, late), x = clamp ((q - from) / (to - from), 0, 1) * 100;
		const double up = p (StepMod1Attack + o), held = up + p (StepMod1Hold + o), down = p (StepMod1Release + o);
		_value = p (StepMod1Value1 + o + a) / 100;
		if (x < up) {
			return x / up;
		}
		return x <= held ? 1 : down > 0 ? hi (0, 1 - (x - held) / down) : 0;
	}
	/** one direction of the pad: at its end the gate is closed */
	void pad (int menu, double by)
	{
		if (choice (menu) == Gate) {
			_gate *= 1 - lo (1, fabs (by));
		} else {
			push (target (menu), by);
		}
	}
	void move ()
	{
		_gate = 1;
		if (on (XYPadXOn)) {
			pad (XYPadXTarget1, p (XYPadX) * p (XYPadXDepth1) / 10000);
			pad (XYPadXTarget2, p (XYPadX) * p (XYPadXDepth2) / 10000);
		}
		if (on (XYPadYOn)) {
			pad (XYPadYTarget1, p (XYPadY) * p (XYPadYDepth1) / 10000);
			pad (XYPadYTarget2, p (XYPadY) * p (XYPadYDepth2) / 10000);
		}
		for (int i = 0; i < 3; ++i) {
			const int o = i * Next, t = choice (StepMod1Target + o);
			if (!on (StepMod1 + o) || t == 0) {
				continue;
			}
			/* the depth of the last look: another pattern may move it */
			const double e = pattern (o), d = v (StepMod1Depth + o) / 100;
			if (t == Gate) {
				_gate *= 1 - fabs (d) * (1 - (d < 0 ? 1 - e * _value : e * _value));
			} else if (t == PanTarget) {
				/* 50 is the middle */
				push (Pan, e * (_value - .5) * d);
			} else {
				push (target (StepMod1Target + o), e * _value * d);
			}
		}
	}
	void arrange ()
	{
		/* size, dense, how long the treble lasts */
		static const double rooms[4][3] = { { .45, .8, .6 }, { .8, 1, .7 }, { 1.5, .9, .55 }, { .7, 1, .9 } };
		const int           r = choice (ReverbMode);
		_filter[0].set (choice (FilterType), v (FilterCutoff) / _rate, v (FilterResonance) / 100, 0);
		_filter[1].set (choice (FilterType), v (FilterCutoff) / _rate, v (FilterResonance) / 100, 0);
		_delay_high.low_pass (v (DelayCutoff) / _rate, .7071);
		if (choice (DelayMode) == 3) {
			_delay_high.high_pass (v (DelayCutoff) / _rate, .7071);
		}
		_delay_band.band_pass (v (DelayCutoff) / _rate, .8);
		if (r != _room || v (ReverbTime) != _long) {
			_room = r;
			_long = v (ReverbTime);
			_tank.set (rooms[r][0], _long / 1000, 1, 200, rooms[r][2], 5000, rooms[r][1], .3, .7);
		}
	}
	double colour (double x, int c)
	{
		switch (choice (DelayMode)) {
			case 0:
				return _delay_low.run (_delay_high.run (x, c), c);
			case 2:
				return _delay_band.run (x, c);
			default:
				return _delay_high.run (x, c);
		}
	}
	void run (Frame& s)
	{
		look ();
		const double g = from_db (v (MasterInputGain));
		s.l *= g;
		s.r *= g;
		const Frame dry = Frame (s.l, s.r);
		/* the gate and the pan are first: what repeats goes on when they close */
		_open += _soft * (_gate - _open);
		_side += _soft * (v (Pan) / 100 - _side);
		s.l *= _open * lo (1, 1 - _side);
		s.r *= _open * lo (1, 1 + _side);
		if (on (Filter)) {
			const double m = v (FilterMix) / 100;
			s.l = blend (s.l, _filter[0].run (s.l), m);
			s.r = blend (s.r, _filter[1].run (s.r), m);
		}
		if (on (Distortion)) {
			const double e = v (DistortionExciter) / 100, d = v (DistortionDirt) / 100;
			s.l = _dirt.run (_exciter.run (s.l, 0, Dirt::Exciter, e), 0, Dirt::DirtType, d);
			s.r = _dirt.run (_exciter.run (s.r, 1, Dirt::Exciter, e), 1, Dirt::DirtType, d);
		}
		if (on (ModFX)) {
			const double q = _chorus.step (v (ModFXRate) / _rate), t = ms (v (ModFXDelay)), d = .45 * v (ModFXDepth) / 100, m = v (ModFXMix) / 100;
			const Frame  y = _comb.run (s, t * (1 + d * sine (q)), t * (1 + d * sine (ahead (q, .25))), v (ModFXFeedback) / 105);
			s.l = blend (s.l, y.l, m);
			s.r = blend (s.r, y.r, m);
		}
		if (on (Delay)) {
			const double k = pole (ms (60)), f = v (DelayFeedback) / 102, m = v (DelayMix) / 100;
			const double a = on (DelaySync) ? time (choice (DelayLNote)) : ms (p (DelayLTime)), b = on (DelaySync) ? time (choice (DelayRNote)) : ms (p (DelayRTime));
			const double l = colour (_line[0].at (_glide[0].run (lo (a, ms (3990)), k)), 0), r = colour (_line[1].at (_glide[1].run (lo (b, ms (3990)), k)), 1);
			_line[0].put (s.l + l * f);
			_line[1].put (s.r + r * f);
			s.l = blend (s.l, l, m);
			s.r = blend (s.r, r, m);
		}
		if (on (Reverb)) {
			Frame        w = Frame (s.l, s.r);
			const double m = v (ReverbMix) / 100;
			_tank.run (w, choice (ReverbMode) == 2 ? .4 : 0);
			s.l = blend (s.l, w.l, m);
			s.r = blend (s.r, w.r, m);
		}
		const double m = v (MasterMix) / 100, o = from_db (v (MasterOutput));
		s.l = blend (dry.l, s.l, m) * o;
		s.r = blend (dry.r, s.r, m) * o;
	}
};

void
add_multi (std::vector<Kind>& l)
{
	l.push_back (kind<PhatFx> ());
	l.push_back (kind<StepFx> ());
}

} // namespace OpenLogic
