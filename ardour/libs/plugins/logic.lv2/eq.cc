/*
 * OpenLogic - Single Band EQ and the three equalizers with the sound of old circuits
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include "effect.h"
#include "ports.h"

namespace OpenLogic {

/* ---- Single Band EQ ---- */

struct SingleBandEq : Effect, SingleBandEqPorts {
	Biquad _f[4];
	Pole   _pole;
	int    _n = 0, _odd = 0;

	void set ()
	{
		static const int orders[] = { 1, 2, 3, 4, 6, 8 };
		const double     f = p (Frequency) / _rate;
		const int        m = choice (Mode), o = orders[choice (Slope)];
		_odd = 0;
		_n   = 1;
		if (m == 1 || m == 3) {
			_f[0].shelf (f, lo (p (Q), 2), p (Gain), m == 3 ? 1 : -1);
		} else if (m == 2) {
			_f[0].peak (f, p (Q), p (Gain));
		} else {
			/* Butterworth; Q acts on the last section */
			_odd = o % 2;
			_n   = (o - _odd) / 2;
			_pole.set (f);
			for (int i = 0; i < _n; ++i) {
				const double a = _odd ? pi * (i + 1) / o : pi * (2 * i + 1) / (2 * o);
				const double q = 1 / (2 * cos (a)) * (i == _n - 1 ? p (Q) / .7071 : 1);
				if (m == 0) {
					_f[i].high_pass (f, q);
				} else {
					_f[i].low_pass (f, q);
				}
			}
		}
	}
	double pass (double v, int c)
	{
		double x = v;
		if (_odd) {
			x = choice (Mode) == 0 ? _pole.high (x, c) : _pole.low (x, c);
		}
		for (int i = 0; i < _n; ++i) {
			x = _f[i].run (x, c);
		}
		return x;
	}
	void run (Frame& s)
	{
		s.l = pass (s.l, 0);
		s.r = pass (s.r, 1);
	}
};

/* ---- the output of the vintage equalizers ---- */

/** A transformer or a valve: the harder it is driven, the more harmonics.
 * Silky gives the even ones, Punchy the odd ones, Smooth rounds the treble */
struct Stage {
	Oversample _over[2];
	Pole       _round;
	double     _drive = 0, _in = 1, _out = 1;
	int        _model = 0;

	void start ()
	{
		_over[0].start ();
		_over[1].start ();
	}
	void set (double drive, int model, double volume, double rate)
	{
		_drive = drive;
		_model = model;
		_in    = from_db (drive * 2);
		_out   = from_db (volume - drive * 1.4);
		_round.set (13000 / rate);
	}
	double shape (double x) const
	{
		if (_model == 0) {
			return (tanh (x + .35) - .33638) * 1.128;
		}
		if (_model == 1) {
			return x / sqrt (1 + x * x);
		}
		return tanh (x);
	}
	double run (double x, int c)
	{
		if (_drive < .01) {
			return x * _out;
		}
		_over[c].up (x * _in);
		for (int i = 0; i < 4; ++i) {
			_over[c]._x[i] = shape (_over[c]._x[i]);
		}
		const double y = _over[c].down () * _out;
		return _model == 2 ? _round.low (y, c) : y;
	}
};

/* ---- Vintage Console EQ ---- */

/** The three bands and the low cut of 18 dB per octave of a British desk */
struct VintageConsoleEq : Effect, VintageConsoleEqPorts {
	Biquad _cut, _low, _mid, _high;
	Pole   _pole;
	Stage  _stage;

	void start () { _stage.start (); }
	void set ()
	{
		static const double cuts[] = { 0, 50, 80, 160, 300 };
		static const double lows[] = { 35, 60, 110, 220 };
		static const double mids[] = { 360, 700, 1600, 3200, 4800, 7200 };
		const double        c = cuts[choice (LowCut)];
		_cut.high_pass (hi (c, 10) / _rate, 1);
		_pole.set (hi (c, 10) / _rate);
		_low.shelf (lows[choice (LowFreq)] / _rate, .6, p (LowGain), -1);
		/* the more gain, the narrower */
		_mid.peak (mids[choice (MidFreq)] / _rate, .6 + fabs (p (MidGain)) / 18, p (MidGain));
		_high.shelf (12000 / _rate, .5, p (HighGain), 1);
		_stage.set (p (Drive), choice (OutputModel), p (Volume), _rate);
	}
	double pass (double v, int c)
	{
		double x = v;
		if (on (In)) {
			if (choice (LowCut)) {
				x = _cut.run (_pole.high (x, c), c);
			}
			x = _high.run (_mid.run (_low.run (x, c), c), c);
		}
		return _stage.run (x, c);
	}
	void run (Frame& s)
	{
		s.l = pass (s.l, 0);
		s.r = pass (s.r, 1);
	}
};

/* ---- Vintage Graphic EQ ---- */

/** Ten bands an octave apart that get narrower with the gain */
struct VintageGraphicEq : Effect, VintageGraphicEqPorts {
	Biquad _f[10];
	Stage  _stage;

	void start () { _stage.start (); }
	void set ()
	{
		const double t = pow (2, p (Tune) / 12);
		for (int i = 0; i < 10; ++i) {
			const double g = p (F31Hz + i);
			_f[i].peak (31.25 * pow (2, i) * t / _rate, .7 + fabs (g) / 12, g);
		}
		_stage.set (p (Drive), choice (OutputModel), p (Volume), _rate);
	}
	double pass (double v, int c)
	{
		double x = v;
		if (on (In)) {
			for (int i = 0; i < 10; ++i) {
				x = _f[i].run (x, c);
			}
		}
		return _stage.run (x, c);
	}
	void run (Frame& s)
	{
		s.l = pass (s.l, 0);
		s.r = pass (s.r, 1);
	}
};

/* ---- Vintage Tube EQ ---- */

/** Above, the passive equalizer that can boost and attenuate the bass at once:
 * both curves are not the same, and between them there is a dip. Below, its
 * partner for the middle */
struct VintageTubeEq : Effect, VintageTubeEqPorts {
	Biquad _boost, _atten, _high, _cut, _low_peak, _dip, _high_peak;
	Stage  _stage;

	void start () { _stage.start (); }
	void set ()
	{
		static const double lows[]  = { 20, 30, 60, 100 };
		static const double sel[]   = { 5000, 10000, 20000 };
		static const double peaks[] = { 200, 300, 500, 700, 1000 };
		static const double tops[]  = { 1500, 2000, 3000, 4000, 5000 };
		const double        f = lows[choice (LowFreq)] / _rate;
		_boost.shelf (f * 2, .5, p (LowBoost) * 1.35, -1);
		_atten.shelf (f * 5, .5, p (LowAtten) * -1.75, -1);
		_high.peak (p (HighFreq) / _rate, 2.2 - p (HighBandwidth) * .18, p (HighBoost) * 1.8);
		_cut.shelf (sel[choice (HighAttenSel)] / _rate, .5, p (HighAtten) * -1.6, 1);
		_low_peak.peak (peaks[choice (LowPeakFreq)] / _rate, .8, p (LowPeak));
		_dip.peak (p (DipFreq) / _rate, .7, -p (Dip));
		_high_peak.peak (tops[choice (HighPeakFreq)] / _rate, .8, p (HighPeak));
		_stage.set (p (Drive), choice (OutputModel), p (Volume), _rate);
	}
	double pass (double v, int c)
	{
		double x = v;
		if (on (InUpper)) {
			x = _cut.run (_high.run (_atten.run (_boost.run (x, c), c), c), c);
		}
		if (on (InLower)) {
			x = _high_peak.run (_dip.run (_low_peak.run (x, c), c), c);
		}
		return _stage.run (x, c);
	}
	void run (Frame& s)
	{
		s.l = pass (s.l, 0);
		s.r = pass (s.r, 1);
	}
};

void
add_eq (std::vector<Kind>& l)
{
	l.push_back (kind<SingleBandEq> ());
	l.push_back (kind<VintageConsoleEq> ());
	l.push_back (kind<VintageGraphicEq> ());
	l.push_back (kind<VintageTubeEq> ());
}

} // namespace OpenLogic
