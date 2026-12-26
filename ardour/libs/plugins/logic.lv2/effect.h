/*
 * OpenLogic - what the effects are made of: filters, delays, envelopes
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cmath>
#include <vector>

namespace OpenLogic {

static const double pi = 3.14159265358979323846;

inline double lo (double a, double b) { return a < b ? a : b; }
inline double hi (double a, double b) { return a > b ? a : b; }
inline double clamp (double x, double a, double b) { return x < a ? a : x > b ? b : x; }
inline double blend (double a, double b, double k) { return a + (b - a) * k; }
inline double from_db (double x) { return pow (10, x / 20); }
inline double to_db (double x) { return 20 * log10 (hi (fabs (x), 1e-7)); }
/** what a one pole filter needs to go 63 % of the way in @p samples */
inline double pole (double samples) { return samples < 1 ? 1 : 1 - exp (-1 / samples); }

/** a sample of both channels */
struct Frame {
	double l;
	double r;
	Frame (double a = 0, double b = 0) : l (a), r (b) {}
};

/** Second order filter for both channels, from the Audio EQ Cookbook of
 * R. Bristow-Johnson. Frequencies are divided by the sample rate */
struct Biquad {
	double _b0 = 1;
	double _b1 = 0;
	double _b2 = 0;
	double _a1 = 0;
	double _a2 = 0;
	double _x[2] = { 0, 0 };
	double _y[2] = { 0, 0 };

	void put (double b0, double b1, double b2, double a0, double a1, double a2)
	{
		_b0 = b0 / a0;
		_b1 = b1 / a0;
		_b2 = b2 / a0;
		_a1 = a1 / a0;
		_a2 = a2 / a0;
	}
	void none () { put (1, 0, 0, 1, 0, 0); }
	void low_pass (double f, double q)
	{
		const double w = 2 * pi * clamp (f, 1e-5, .49), c = cos (w), a = sin (w) / (2 * q);
		put ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a);
	}
	void high_pass (double f, double q)
	{
		const double w = 2 * pi * clamp (f, 1e-5, .49), c = cos (w), a = sin (w) / (2 * q);
		put ((1 + c) / 2, -1 - c, (1 + c) / 2, 1 + a, -2 * c, 1 - a);
	}
	/** 0 dB at the centre */
	void band_pass (double f, double q)
	{
		const double w = 2 * pi * clamp (f, 1e-5, .49), a = sin (w) / (2 * q);
		put (a, 0, -a, 1 + a, -2 * cos (w), 1 - a);
	}
	void notch (double f, double q)
	{
		const double w = 2 * pi * clamp (f, 1e-5, .49), c = cos (w), a = sin (w) / (2 * q);
		put (1, -2 * c, 1, 1 + a, -2 * c, 1 - a);
	}
	void all_pass (double f, double q)
	{
		const double w = 2 * pi * clamp (f, 1e-5, .49), c = cos (w), a = sin (w) / (2 * q);
		put (1 - a, -2 * c, 1 + a, 1 + a, -2 * c, 1 - a);
	}
	void peak (double f, double q, double db)
	{
		const double w = 2 * pi * clamp (f, 1e-5, .49), c = cos (w), a = sin (w) / (2 * q), g = pow (10, db / 40);
		put (1 + a * g, -2 * c, 1 - a * g, 1 + a / g, -2 * c, 1 - a / g);
	}
	/** @param high 1, or -1 for a low shelf */
	void shelf (double f, double q, double db, int high)
	{
		const double w = 2 * pi * clamp (f, 1e-5, .49), c = -high * cos (w), g = pow (10, db / 40), a = sin (w) / q * sqrt (g);
		put (g * (g + 1 - (g - 1) * c + a), -high * 2 * g * (g - 1 - (g + 1) * c), g * (g + 1 - (g - 1) * c - a),
		     g + 1 + (g - 1) * c + a, high * 2 * (g - 1 + (g + 1) * c), g + 1 + (g - 1) * c - a);
	}
	double run (double x, int c)
	{
		const double y = _b0 * x + _x[c];
		_x[c]          = _b1 * x - _a1 * y + _y[c];
		_y[c]          = _b2 * x - _a2 * y;
		return y;
	}
};

/** 6 dB per octave, both channels */
struct Pole {
	double _k = 1;
	double _y[2] = { 0, 0 };

	void set (double f) { _k = 1 - exp (-2 * pi * clamp (f, 0, .49)); }
	double low (double x, int c)
	{
		_y[c] += _k * (x - _y[c]);
		return _y[c];
	}
	double high (double x, int c) { return x - low (x, c); }
};

/** 12 dB per octave that can be moved at each sample, with resonance and all
 * its outputs (topology preserving, after A. Simper) */
struct Svf {
	double _s1 = 0;
	double _s2 = 0;
	double low = 0;
	double band = 0;
	double high = 0;

	/** @param g tan (pi * frequency / rate)
	 * @param k 1 / Q */
	void run (double x, double g, double k)
	{
		const double a = 1 / (1 + g * (g + k));
		high           = (x - (g + k) * _s1 - _s2) * a;
		band           = g * high + _s1;
		_s1            = g * high + band;
		low            = g * band + _s2;
		_s2            = g * band + low;
	}
};

inline double svf_g (double f) { return tan (pi * clamp (f, 1e-5, .49)); }

/** the past of a signal */
struct Line {
	std::vector<float> _b;
	int                _n = 1;
	int                _i = 0;

	void size (int n)
	{
		_n = n + 4;
		_i = 0;
		_b.assign (_n, 0);
	}
	void put (double x)
	{
		_i     = _i + 1 < _n ? _i + 1 : 0;
		_b[_i] = x;
	}
	/** @param d samples ago, 0 for the last one */
	double tap (int d) const
	{
		const int i = _i - d;
		return _b[i < 0 ? i + _n : i];
	}
	/** between samples, with a cubic */
	double at (double d) const
	{
		const double x = clamp (d, 1, _n - 3);
		const int    i = int (x);
		const double t = x - i, a = tap (i - 1), b = tap (i), c = tap (i + 1), e = tap (i + 2);
		return b + t / 2 * (c - a + t * (2 * a - 5 * b + 4 * c - e + t * (3 * (b - c) + e - a)));
	}
	/** Schroeder all pass: writes and reads */
	double diffuse (double x, double d, double g)
	{
		const double y = at (d), w = x + g * y;
		put (w);
		return y - g * w;
	}
};

/** the same numbers each time (Park and Miller) */
struct Random {
	double _n = 4711;

	/** 0 to 1 */
	double next ()
	{
		_n = fmod (_n * 16807, 2147483647);
		return _n / 2147483647;
	}
	double both () { return 2 * next () - 1; }
};

/** from 0 to 1, again and again */
struct Phase {
	double _p = 0;

	double step (double by)
	{
		_p += by;
		_p -= floor (_p);
		return _p;
	}
};

inline double sine (double p) { return sin (2 * pi * p); }
inline double triangle (double p)
{
	const double q = p + .25 - floor (p + .25);
	return 1 - 4 * fabs (q - .5);
}

/** goes to a level at one speed up and at another down */
struct Follower {
	double _up = 1;
	double _down = 1;
	double _y = 0;

	void set (double up, double down)
	{
		_up   = pole (up);
		_down = pole (down);
	}
	double run (double x)
	{
		_y += (x > _y ? _up : _down) * (x - _y);
		return _y;
	}
};

/** what a compressor does to a level, in dB: never above 0
 * @param knee width in dB */
inline double compression (double level, double threshold, double ratio, double knee)
{
	const double over = level - threshold, slope = 1 / ratio - 1;
	if (2 * over <= -knee) {
		return 0;
	}
	if (2 * over < knee) {
		return slope * (over + knee / 2) * (over + knee / 2) / (2 * knee);
	}
	return slope * over;
}

/** Gain for a limiter that sees what comes. The audio has to be @p n - 1
 * samples late: then no peak goes over */
struct Lookahead {
	std::vector<double> _value;
	std::vector<double> _when;
	std::vector<double> _past;
	int                 _n = 1;
	int                 _head = 0;
	int                 _count = 0;
	int                 _i = 0;
	double              _now = 0;
	double              _sum = 0;
	double              _held = 1;

	void size (int n)
	{
		_n = n < 1 ? 1 : n;
		_value.assign (_n + 1, 0);
		_when.assign (_n + 1, 0);
		_past.assign (_n, 1);
		_head  = 0;
		_count = 0;
		_i     = 0;
		_now   = 0;
		_sum   = _n;
		_held  = 1;
	}
	/** @param g gain that this sample needs
	 * @param release how fast it comes back, see pole () */
	double run (double g, double release)
	{
		/* the smallest of the last n, in a queue where each is above the one before */
		_now += 1;
		while (_count > 0 && _value[(_head + _count - 1) % (_n + 1)] >= g) {
			--_count;
		}
		_value[(_head + _count) % (_n + 1)] = g;
		_when[(_head + _count) % (_n + 1)]  = _now;
		++_count;
		if (_when[_head] <= _now - _n) {
			_head = (_head + 1) % (_n + 1);
			--_count;
		}
		const double m = _value[_head];
		_held          = m < _held ? m : _held + (m - _held) * release;
		/* and their mean, that has no corners */
		_sum += _held - _past[_i];
		_past[_i] = _held;
		_i        = (_i + 1) % _n;
		if (_i == 0) {
			/* no rounding errors that grow */
			_sum = 0;
			for (int k = 0; k < _n; ++k) {
				_sum += _past[k];
			}
		}
		return _sum / _n;
	}
};

/** Four times the sample rate around something that is not linear, so that
 * its new harmonics do not come back as other notes. One channel */
struct Oversample {
	Biquad _in[2];
	Biquad _out[2];
	double _x[4] = { 0, 0, 0, 0 };

	void start ()
	{
		/* Butterworth of fourth order, a bit below the half of the rate */
		for (int i = 0; i < 2; ++i) {
			const double q = i ? 1.3066 : .5412;
			_in[i].low_pass (.112, q);
			_out[i].low_pass (.112, q);
		}
	}
	void up (double x)
	{
		for (int i = 0; i < 4; ++i) {
			_x[i] = _in[1].run (_in[0].run (i ? 0 : 4 * x, 0), 0);
		}
	}
	double down ()
	{
		double y = 0;
		for (int i = 0; i < 4; ++i) {
			y = _out[1].run (_out[0].run (_x[i], 0), 0);
		}
		return y;
	}
};

/** Changes the pitch with two readers of a delay that take turns, for one channel */
struct Shifter {
	Line   _line;
	Phase  _phase;
	double _window = 1;

	void size (int longest) { _line.size (longest + 8); }
	/** @param window samples of each turn
	 * @param cross part of the turn where both sound, up to 1 */
	double run (double x, double ratio, double window, double cross)
	{
		_line.put (x);
		const double p = _phase.step ((1 - ratio) / window), q = p < .5 ? p + .5 : p - .5;
		return _line.at (2 + p * window) * weight (p, cross) + _line.at (2 + q * window) * weight (q, cross);
	}
	/** those of p and p + 1/2 add up to 1 */
	double weight (double p, double cross) const
	{
		const double d = 2 * lo (p, 1 - p), c = clamp ((d - .5) / hi (cross, .02) + .5, 0, 1);
		return c * c * (3 - 2 * c);
	}
};

/** beats of a note value: those of the menus Note and Rate */
inline double beats (int note)
{
	static const double b[] = { 32, 16, 8, 4, 3, 2, 4 / 3., 1.5, 1, 2 / 3., .75, .5, 1 / 3., .375, .25, 1 / 6., .125, .0625 };
	return b[note < 0 ? 0 : note > 17 ? 17 : note];
}

/** An effect hears both channels. The controls arrive slowly changed, so that
 * they do not click; menus and switches at once */
struct Effect {
	std::vector<double> _p;
	std::vector<double> _raw;
	double              _meter[12] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	double              _rate = 48000;
	double              _bpm = 120;
	/** in samples: may change in start () and set () */
	int                 _latency = 0;
	/** the side chain */
	Frame               _key;

	virtual ~Effect () {}

	/** takes memory. The controls have their values, set () comes after */
	virtual void start () {}
	/** a control has changed */
	virtual void set () {}
	virtual void run (Frame&) {}

	double p (int i) const { return _p[i]; }
	int    choice (int i) const { return int (floor (_raw[i] + .5)); }
	bool   on (int i) const { return _raw[i] > .5; }
	double ms (double x) const { return x * _rate / 1000; }
	/** a level for a meter, that falls 20 dB in half a second */
	double fall (double was, double now) const { return hi (to_db (now), was - 40 / _rate); }
};

} // namespace OpenLogic
