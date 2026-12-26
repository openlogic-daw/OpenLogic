/*
 * OpenLogic - pieces that more than one family of effects uses
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include "effect.h"

namespace OpenLogic {

/** what an oscillator is worth some way ahead */
inline double
ahead (double p, double by)
{
	const double q = p + by;
	return q - floor (q);
}

/** @param hardness of the corner of the curve */
inline double
corner (double x, double hardness)
{
	return x / pow (1 + pow (fabs (x), hardness), 1 / hardness);
}

/** Triangle, Sine, Square, Saw Up, Saw Down
 * @param width where the first half ends, 0 to 1 */
inline double
wave (int type, double p, double width)
{
	const double q = p < width ? p / width / 2 : .5 + (p - width) / (1 - width) / 2;
	switch (type) {
		case 0:
			return triangle (q);
		case 1:
			return sine (q);
		case 2:
			return q < .5 ? 1 : -1;
		case 3:
			return 2 * q - 1;
		default:
			return 1 - 2 * q;
	}
}

/** a stage of a phaser: it only turns the phase, by 90 degrees at a frequency */
struct Turn {
	double _y[2] = { 0, 0 };

	/** @param k (1 - g) / (1 + g), g as in svf_g () */
	double run (double x, double k, int c)
	{
		const double y = _y[c] - k * x;
		_y[c]          = x + k * y;
		return y;
	}
};

/** the signal and the same one 90 degrees later at any frequency, with two
 * chains of all passes (the numbers are those of O. Niemitalo) */
struct Quarter {
	double _x[8][2];
	double _y[8][2];
	double _last = 0;
	double re = 0;
	double im = 0;

	void start ()
	{
		for (int i = 0; i < 8; ++i) {
			for (int k = 0; k < 2; ++k) {
				_x[i][k] = 0;
				_y[i][k] = 0;
			}
		}
	}
	double stage (double x, int i, double a)
	{
		const double y = a * a * (x + _y[i][1]) - _x[i][1];
		_x[i][1]       = _x[i][0];
		_x[i][0]       = x;
		_y[i][1]       = _y[i][0];
		_y[i][0]       = y;
		return y;
	}
	void run (double x)
	{
		static const double a[] = { .6923878, .9360654322959, .9882295226860, .9987488452737, .4021921162426, .8561710882420, .9722909545651, .9952884791278 };
		double              u = x, v = x;
		for (int i = 0; i < 4; ++i) {
			u = stage (u, i, a[i]);
			v = stage (v, i + 4, a[i + 4]);
		}
		re    = _last;
		_last = u;
		im    = v;
	}
};

/** Two rotors: a horn for the treble and a drum for the bass. Each one comes
 * closer and goes away (its pitch), and looks at the microphone or not (its
 * level) */
struct Rotors {
	Biquad _low[2], _high[2];
	Line   _horn, _drum;
	Cycle  _h, _d;
	double _rate = 48000;
	double _hs = .8;
	double _ds = .7;
	double _y[2] = { 0, 0 };

	void start (double rate)
	{
		_rate = rate;
		_horn.size (int (rate * .02));
		_drum.size (int (rate * .02));
	}
	/** @param hz between the horn and the drum */
	void split (double hz)
	{
		for (int i = 0; i < 2; ++i) {
			_low[i].low_pass (hz / _rate, .7071);
			_high[i].high_pass (hz / _rate, .7071);
		}
	}
	/** leaves both sides in _y
	 * @param to turns in a second, @param a how fast it gets there
	 * @param ah @param ad how far the microphones are, 0 to .25
	 * @param beam of the horn: how much of its level goes when it looks away
	 * @param horn @param drum their levels */
	void run (double x, double to, double a, double ah, double ad, double beam, double horn, double drum)
	{
		/* the drum is heavy */
		_hs += pole (_rate * .9 / a) * (to - _hs);
		_ds += pole (_rate * 2.6 / a) * (to * .87 - _ds);
		_horn.put (_high[1].run (_high[0].run (x, 0), 0));
		_drum.put (_low[1].run (_low[0].run (x, 0), 0));
		const double h = _h.step (_hs / _rate), d = 1 - _d.step (_ds / _rate), t = _rate / 1000;
		for (int c = 0; c < 2; ++c) {
			const double u = sine (ahead (h, 1 + (c ? ah : -ah))), v = sine (ahead (d, 1 + (c ? ad : -ad)));
			const double k = _horn.at (t * (1.2 - .55 * u)) * (1 - beam * (.5 - .5 * u)), l = _drum.at (t * (1.5 - .4 * v)) * (1 - .35 * (.5 - .5 * v));
			_y[c] = k * horn + l * drum;
		}
	}
};

/** A scanner that goes along a line of delays and back, as in some organs. The
 * second type of each two adds the sound that does not move */
struct Scanner {
	Line   _line[2];
	Pole   _tone;
	double _rate = 48000;

	void start (double rate)
	{
		_rate = rate;
		_line[0].size (int (rate * .01));
		_line[1].size (int (rate * .01));
		_tone.set (7000 / rate);
	}
	/** @param type V1, C1, V2, C2, V3, C3
	 * @param a @param b where the scanner of each side is, 0 to 1 */
	void run (Frame& s, int type, double depth, double a, double b)
	{
		static const double depths[] = { .35, .35, .7, .7, 1.1, 1.1 };
		const double        d = _rate / 1000 * depths[type] * depth / 2, x = triangle (a), y = triangle (b);
		_line[0].put (s.l);
		_line[1].put (s.r);
		/* it is quieter at the end of the line */
		const double l = _tone.low (_line[0].at (1 + d * (1 + x)), 0) * (1 - .06 * x), r = _tone.low (_line[1].at (1 + d * (1 + y)), 1) * (1 - .06 * y);
		s.l = type % 2 ? (s.l + l) * .6 : l;
		s.r = type % 2 ? (s.r + r) * .6 : r;
	}
};

/** Plays the last samples of a delay backwards, and then those that came
 * since */
struct Backwards {
	double _i = 0;
	double _was = 0;
	/** begins a new piece now */
	bool   _again = false;

	Frame run (Line const& l, Line const& r, double length, double fade)
	{
		_i += 1;
		if (_again || _i >= length) {
			_was   = _i;
			_i     = 0;
			_again = false;
		}
		Frame y = Frame (l.at (2 * _i), r.at (2 * _i));
		if (_i < fade) {
			/* the last piece goes on for a bit */
			const double k = _i / fade, d = 2 * (_was + _i);
			y.l = blend (l.at (d), y.l, k);
			y.r = blend (r.at (d), y.r, k);
		}
		return y;
	}
};

/** a delay for a flanger, both channels */
struct Comb {
	Line _line[2];

	void start (double rate)
	{
		_line[0].size (int (rate * .065));
		_line[1].size (int (rate * .065));
	}
	Frame run (Frame const& s, double a, double b, double back)
	{
		const Frame y = Frame (_line[0].at (hi (1, a)), _line[1].at (hi (1, b)));
		_line[0].put (s.l + y.l * back);
		_line[1].put (s.r + y.r * back);
		return y;
	}
};

/** the stages of a phaser, both channels */
struct Notches {
	Turn   _turn[12];
	double _last[2] = { 0, 0 };

	/** half of it is the sound itself, so that the notches are complete */
	double run (double x, int c, int n, double g, double back)
	{
		const double k = (1 - g) / (1 + g);
		double       y = x + _last[c] * back;
		for (int i = 0; i < n; ++i) {
			y = _turn[i].run (y, k, c);
		}
		_last[c] = y;
		return (x + y) / 2;
	}
};

/** What the parts of an old pedal or amplifier do to a wave, at four times the
 * rate, for both channels, without the DC that it leaves */
struct Shaper {
	enum { Soft, Diode, Tube, Scream, Hard, Fuzzy, Folded };

	Oversample _over[2];
	Pole       _dc;

	void start (double rate)
	{
		_over[0].start ();
		_over[1].start ();
		_dc.set (12 / rate);
	}
	/** the sound itself when it is quiet, and never over 1 or so */
	double bend (int curve, double x) const
	{
		switch (curve) {
			case Soft:
				return tanh (x);
			case Diode:
				/* one half reaches its end before the other */
				return x > 0 ? tanh (x) : .6 * tanh (x / .6);
			case Tube:
				return x > 0 ? 1 - exp (-x) : corner (x, 2);
			case Scream:
				return corner (x, 3);
			case Hard:
				return clamp (x, -1, 1);
			case Fuzzy:
				/* two transistors that hardly let the lower half through */
				return x > 0 ? corner (x, 5) : -.35 * (1 - exp (x / .35));
			default:
				/* what goes over comes back */
				return sin (clamp (x, -7.8, 7.8));
		}
	}
	double run (double x, int c, int curve, double gain, double bias)
	{
		_over[c].up (x * gain);
		for (int i = 0; i < 4; ++i) {
			_over[c]._x[i] = bend (curve, _over[c]._x[i] + bias);
		}
		return _dc.high (_over[c].down (), c);
	}
};

} // namespace OpenLogic
