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

inline double loudest (Frame const& s) { return hi (fabs (s.l), fabs (s.r)); }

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

	void set (double f)
	{
		const double g = tan (pi * clamp (f, 0, .49));
		_k = g / (1 + g);
	}
	double low (double x, int c)
	{
		const double v = _k * (x - _y[c]), y = _y[c] + v;
		_y[c] = y + v;
		return y;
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
struct Dice {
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
struct Cycle {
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
struct Ahead {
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

/** Changes the pitch with a reader of a delay that goes faster or slower than
 * the sound comes. When it gets to an end it jumps to where the wave looks the
 * most like the one that it leaves, with a crossfade. For one channel */
struct Shifter {
	Line   _line;
	double _d = 3;
	double _old = 3;
	double _fade = 1;
	double _left = 0;

	void size (int longest) { _line.size (2 * longest + 600); }
	/** a place from  from on that goes on as the one at _d does */
	double splice (double from, double range) const
	{
		double best = -1e9, at = from;
		for (int i = 0; i < int (range); i += 2) {
			double same = 0, power = 1e-9;
			for (int j = 0; j < 64; ++j) {
				const double y = _line.tap (int (from) + i + 8 * j);
				same += y * _line.tap (int (_d) + 8 * j);
				power += y * y;
			}
			same /= sqrt (power);
			if (same > best) {
				best = same;
				at   = from + i;
			}
		}
		return at + _d - floor (_d);
	}
	/**  window samples between two jumps
	 *  cross part of the window for the crossfade, up to 1 */
	double run (double x, double ratio, double window, double cross)
	{
		const double drift = 1 - ratio;
		_line.put (x);
		if (_left <= 0) {
			const double fade = hi (32, lo (cross * window, .5 * window / hi (fabs (drift), .01)));
			const bool   end = drift < 0 && _d < 3 - drift * fade, far = drift > 0 && _d > window;
			if (end || far) {
				const double to = end ? window * .7 : 3;
				const double at = splice (floor (to), window * .3);
				_old  = _d;
				_d    = at;
				_fade = fade;
				_left = fade;
			}
		}
		/* the ratio may change in the middle of a crossfade */
		_d = hi (1, _d + drift);
		double y = _line.at (_d);
		if (_left > 0) {
			const double c = _left / _fade;
			_old += drift;
			_left -= 1;
			y = blend (y, _line.at (_old), c * c * (3 - 2 * c));
		}
		return y;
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
	double              _meter[16] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	double              _rate = 48000;
	double              _bpm = 120;
	/** quarter notes since the song began. It goes on when the song does not play */
	double              _beat = 0;
	/** in samples: may change in start () and set () */
	int                 _latency = 0;
	/** both channels hear the same one */
	bool                _mono = false;
	/** the side chain */
	Frame               _key;

	virtual ~Effect () {}

	/** takes memory. The controls have no value yet: set () comes after */
	virtual void start () {}
	/** a control has changed */
	virtual void set () {}
	virtual void run (Frame&) {}
	/** what does not go when the effect begins again, and is kept with the song */
	virtual std::vector<float>* memory () { return 0; }

	double p (int i) const { return _p[i]; }
	int    choice (int i) const { return int (floor (_raw[i] + .5)); }
	bool   on (int i) const { return _raw[i] > .5; }
	double ms (double x) const { return x * _rate / 1000; }
	/** samples of a note value, and what an oscillator goes on in each one */
	double time (int note) const { return beats (note) * 60 / _bpm * _rate; }
	double speed (bool sync, int note, double hz) const { return sync ? 1 / time (note) : hz / _rate; }
	/** where the song is in a note value, 0 to 1 */
	double song (int note) const { return _beat / beats (note) - floor (_beat / beats (note)); }
	/** a level for a meter, that falls 20 dB in half a second */
	double fall (double was, double now) const { return hi (to_db (now), was - 40 / _rate); }
};

/** the length of a delay, that glides like a tape when it changes */
struct Glide {
	double _y = -1;

	double run (double to, double k)
	{
		_y = _y < 0 ? to : _y + (to - _y) * k;
		return _y;
	}
};

/** what the plug-in has to know of an effect: see ports.h */
struct Kind {
	char const* name;
	int         controls;
	int         meters;
	bool        side;
	bool        latency;
	bool        tempo;
	/** from one channel it makes two */
	bool        wide;
	/** wants to know where the song is */
	bool        position;
	Effect* (*make) ();
};

template <class T> Effect*
make_effect ()
{
	return new T;
}

template <class T> Kind
kind ()
{
	const Kind k = { T::name (), T::Controls, T::Meters, T::HasSide != 0, T::HasLatency != 0, T::HasTempo != 0, T::IsWide != 0, T::HasPosition != 0, &make_effect<T> };
	return k;
}

void add_amps (std::vector<Kind>&);
void add_beats (std::vector<Kind>&);
void add_delay (std::vector<Kind>&);
void add_distortion (std::vector<Kind>&);
void add_dynamics (std::vector<Kind>&);
void add_eq (std::vector<Kind>&);
void add_filter (std::vector<Kind>&);
void add_imaging (std::vector<Kind>&);
void add_metering (std::vector<Kind>&);
void add_modulation (std::vector<Kind>&);
void add_multi (std::vector<Kind>&);
void add_pedals (std::vector<Kind>&);
void add_pitch (std::vector<Kind>&);
void add_reverb (std::vector<Kind>&);
void add_spectral (std::vector<Kind>&);
void add_utility (std::vector<Kind>&);

} // namespace OpenLogic
