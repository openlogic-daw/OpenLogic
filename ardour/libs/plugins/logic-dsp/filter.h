/*
 * OpenLogic - the filters of the instruments
 *
 * Written from what was measured in Logic Pro 13 (docs/quick-sampler.md):
 * Lush is a ladder of four poles heard after one to four of them, Creamy and
 * Sharp are state variable filters, Gritty has the resonance of a Sallen-Key,
 * and Edgy is a ladder that keeps its bass. All of them are solved without
 * delay in their feedback (V. Zavalishin, The Art of VA Filter Design).
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <algorithm>
#include <cmath>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace LogicDSP {

/** in the order of the menu */
enum FilterType {
	LP6Lush, LP6LushFat, LP12Lush, LP12LushFat, LP12Creamy, LP12Sharp, LP12Gritty, LP18Lush, LP18LushFat, LP24Lush, LP24LushFat, LP24Edgy,
	BP6Creamy, BP6Sharp, BP6Gritty, BP12Edgy,
	HP6Sharp, HP12Creamy, HP12Gritty, HP24Edgy,
	BR6Creamy, PeakCreamy,
	n_filter_types
};

/** from the knob, 0..1, to Hz: 20 to 20000, even in the ear */
inline double
cutoff_hz (double v)
{
	return 20 * std::pow (1000., v);
}

/** One channel of one voice */
class Filter
{
public:
	void reset ()
	{
		std::fill (_s, _s + 4, 0.);
		_last = 0;
	}

	/** @p cutoff, @p reso and @p drive 0..1. @p more is false when @p rate is already twice that of the sound */
	void set (FilterType type, double cutoff, double reso, double drive, double rate, bool more = true)
	{
		_type         = type;
		_ladder       = is_ladder (type);
		reso          = std::max (0., std::min (1., reso));
		/* twice the rate, or the treble would fall sooner than in Logic. Sharp, Gritty and Edgy do fall there */
		_twice        = more && (type <= LP12Creamy || (type >= LP18Lush && type <= LP24LushFat) || type == BP6Creamy || type == HP12Creamy || type >= BR6Creamy);
		const double r = _twice ? rate * 2 : rate;
		const double f = std::min (cutoff_hz (std::max (0., std::min (1., cutoff))), rate * .47);
		_g            = std::tan (M_PI * f / r);
		_pre          = std::pow (10., drive * 24 / 20);
		if (_ladder) {
			const bool edgy = is_edgy (type);
			_k              = edgy ? std::min (3.6, 3.9 * reso) : 5.9 * reso;
			_gain           = edgy ? 1 + 1.1 * reso : is_fat (type) ? 1 + _k : 1;
			_gain *= type == BP12Edgy ? 3 : 1;
		} else {
			_k    = damping (type, reso);
			_gain = 1;
		}
		/* what the ladder needs at each sample */
		_G  = _g / (1 + _g);
		_h  = 1 / (1 + _g);
		_g4 = _G * _G * _G * _G;
		_d  = 1 / (1 + _k * _g4);
	}

	/** of the ladders: how loud the resonance can be by itself, how much of the bass it leaves (0..1),
	 * and from where what comes in is rounded. 0 and 2 are as Quick Sampler. @p cubic is the
	 * rounding of ES E, the same as that of its oscillators */
	void set_loop (double top, double bass = 0, double in = 2, bool cubic = false)
	{
		_cubic = cubic;
		_loop = top;
		_bass = bass;
		_in   = in;
	}

	float process (float x)
	{
		if (!_twice) {
			return step (x);
		}
		/* a line between samples is enough before, and their mean after */
		const double a = step (.5 * (_last + x)), b = step (x);
		_last          = x;
		return .5 * (a + b);
	}

private:
	static bool is_edgy (FilterType t) { return t == LP24Edgy || t == BP12Edgy || t == HP24Edgy; }
	static bool is_fat (FilterType t) { return t == LP6LushFat || t == LP12LushFat || t == LP18LushFat || t == LP24LushFat; }
	static bool is_ladder (FilterType t) { return t <= LP12LushFat || (t >= LP18Lush && t <= LP24Edgy) || t == BP12Edgy || t == HP24Edgy; }

	static double damping (FilterType t, double r)
	{
		if (t == LP12Gritty || t == BP6Gritty || t == HP12Gritty) {
			static double const d[] = { 1.86, 1.67, 1.45, 1.25, 1.07, .91, .75, .61, .49, .37, .27, .17, .06, .02 };
			const double        x   = std::min (12.999, r * 16);
			const int           i   = (int) x;
			return d[i] + (d[i + 1] - d[i]) * (x - i);
		}
		if (t == LP12Sharp || t == BP6Sharp || t == HP6Sharp) {
			return std::max (.02, 1.85 - 2 * r);
		}
		return std::max (.02, 1.45 * (1 - r * r));
	}

	/** what is loud is rounded, what is soft goes through as it is */
	static double soft (double x)
	{
		x = std::max (-3., std::min (3., x));
		return x * (27 + x * x) / (27 + 9 * x * x);
	}

	/** the same, with a corner nearer: it gets to 1 at 1.5 */
	static double round (double x)
	{
		x = std::max (-1.5, std::min (1.5, x));
		return x - 4 * x * x * x / 27;
	}

	double step (double x)
	{
		x = soft (x * _pre / _in) * _in / _pre;
		return _ladder ? ladder (x) : variable (x);
	}

	double ladder (double x)
	{
		const double G = _G, h = _h;
		const double S = h * (G * G * G * _s[0] + G * G * _s[1] + G * _s[2] + _s[3]);
		double       u;
		if (_loop > 0) {
			/* what goes around is rounded, so that alone it never gets very loud */
			const double y4 = (_g4 * x * (1 + _k * _bass) + S) * _d;
			const double back = _k * (y4 - _bass * x) / _loop;
			u                 = x - _loop * (_cubic ? round (back) : soft (back));
		} else {
			u = 2 * soft (.5 * (x - _k * S) * _d);
		}
		double       y[5];
		y[0] = u;
		for (int i = 0; i < 4; ++i) {
			const double v = (y[i] - _s[i]) * G;
			y[i + 1]       = v + _s[i];
			_s[i]          = y[i + 1] + v;
		}
		switch (_type) {
			case LP6Lush: case LP6LushFat: return _gain * y[1];
			case LP12Lush: case LP12LushFat: return _gain * y[2];
			case LP18Lush: case LP18LushFat: return _gain * y[3];
			case BP12Edgy: return _gain * (y[2] - 2 * y[3] + y[4]);
			case HP24Edgy: return _gain * (y[0] - 4 * y[1] + 6 * y[2] - 4 * y[3] + y[4]);
			default: return _gain * y[4];
		}
	}

	double variable (double x)
	{
		const double hp = (x - (_k + _g) * _s[0] - _s[1]) / (1 + _g * (_k + _g));
		const double v  = _g * hp, bp = 4 * soft (.25 * (v + _s[0]));
		_s[0]           = bp + v;
		const double w = _g * bp, lp = w + _s[1];
		_s[1]          = lp + w;
		switch (_type) {
			case BP6Creamy: case BP6Sharp: case BP6Gritty: return bp;
			case HP12Creamy: case HP12Gritty: return hp;
			case HP6Sharp: return hp + bp;
			case BR6Creamy: return hp + lp;
			case PeakCreamy: return x + bp;
			default: return lp;
		}
	}

	FilterType _type   = LP12Lush;
	bool       _ladder = true, _twice = true, _cubic = false;
	double     _G = 0, _h = 1, _g4 = 0, _d = 1;
	double     _g = .1, _k = 0, _gain = 1, _pre = 1, _last = 0, _loop = 0, _bass = 0, _in = 2;
	double     _s[4] = { 0, 0, 0, 0 };
};

} // namespace LogicDSP
