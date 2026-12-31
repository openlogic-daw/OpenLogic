/*
 * OpenLogic - the effects that our keyboards share
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <vector>

namespace FX {

static const double pi = 3.14159265358979323846;

inline double clamp (double v, double lo, double hi) { return std::max (lo, std::min (hi, v)); }
inline double db (double v) { return std::pow (10, v / 20); }
/** what is left of 60 dB after a sample */
inline double fall (double seconds, double rate) { return seconds <= 0 ? 0 : std::exp (-6.907755 / (seconds * rate)); }
inline double soft (double x) /* smooth, and never over 1 */
{
	x = clamp (x, -3, 3);
	return x * (27 + x * x) / (27 + 9 * x * x);
}

class Biquad
{
public:
	enum Kind { Low, High, Band, Bell, LowShelf, HighShelf, Notch };
	void set (Kind k, double hz, double q, double gain_db, double rate)
	{
		const double w = 2 * pi * clamp (hz, 5, rate * .47) / rate, c = cos (w), al = sin (w) / (2 * q), A = pow (10, gain_db / 40), s = 2 * sqrt (A) * al;
		double       b0, b1, b2, a0, a1, a2;
		switch (k) {
			case Low: b0 = b2 = (1 - c) / 2; b1 = 1 - c; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
			case High: b0 = b2 = (1 + c) / 2; b1 = -1 - c; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
			case Band: b0 = al; b1 = 0; b2 = -al; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
			case Notch: b0 = b2 = 1; b1 = -2 * c; a0 = 1 + al; a1 = -2 * c; a2 = 1 - al; break;
			case Bell: b0 = 1 + al * A; b1 = -2 * c; b2 = 1 - al * A; a0 = 1 + al / A; a1 = -2 * c; a2 = 1 - al / A; break;
			case LowShelf: b0 = A * (A + 1 - (A - 1) * c + s); b1 = 2 * A * (A - 1 - (A + 1) * c); b2 = A * (A + 1 - (A - 1) * c - s); a0 = A + 1 + (A - 1) * c + s; a1 = -2 * (A - 1 + (A + 1) * c); a2 = A + 1 + (A - 1) * c - s; break;
			default: b0 = A * (A + 1 + (A - 1) * c + s); b1 = -2 * A * (A - 1 + (A + 1) * c); b2 = A * (A + 1 + (A - 1) * c - s); a0 = A + 1 - (A - 1) * c + s; a1 = 2 * (A - 1 - (A + 1) * c); a2 = A + 1 - (A - 1) * c - s; break;
		}
		_b0 = b0 / a0; _b1 = b1 / a0; _b2 = b2 / a0; _a1 = a1 / a0; _a2 = a2 / a0;
	}
	double operator() (double x)
	{
		const double y = _b0 * x + _s1;
		_s1            = _b1 * x - _a1 * y + _s2;
		_s2            = _b2 * x - _a2 * y;
		return y;
	}
	void reset () { _s1 = _s2 = 0; }

private:
	double _b0 = 1, _b1 = 0, _b2 = 0, _a1 = 0, _a2 = 0, _s1 = 0, _s2 = 0;
};

/** a filter that can be moved at each sample */
class Svf
{
public:
	double low = 0, band = 0, high = 0;
	void   run (double x, double g, double k) /* g = tan (pi f / rate), k = 1 / q */
	{
		const double a1 = 1 / (1 + g * (g + k)), v3 = x - _2;
		band            = a1 * _1 + g * a1 * v3;
		low             = _2 + g * band;
		high            = x - k * band - low;
		_1              = 2 * band - _1;
		_2              = 2 * low - _2;
	}
	void reset () { _1 = _2 = low = band = high = 0; }

private:
	double _1 = 0, _2 = 0;
};

class Line
{
public:
	Line (size_t n = 4) { size (n); }
	void size (size_t n)
	{
		size_t m = 4;
		while (m < n + 4) {
			m *= 2;
		}
		_x.assign (m, 0.f);
		_at = 0;
	}
	void   push (double v) { _x[++_at & (_x.size () - 1)] = v; }
	double operator() (double back) const /* samples, not under 1 */
	{
		const size_t m = _x.size () - 1, i = (size_t) back;
		const double f = back - i, a = _x[(_at - i + 1) & m], b = _x[(_at - i) & m], c = _x[(_at - i - 1) & m], d = _x[(_at - i - 2) & m];
		return b + .5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
	}
	void clear () { std::fill (_x.begin (), _x.end (), 0.f); }

private:
	std::vector<float> _x;
	size_t             _at = 0;
};

/** a triangle or a sine, 0..1 where it is, -1..1 what it gives */
inline double tri (double p) { p -= floor (p); return 1 - 4 * fabs (p - .5); }

/** The four that turn or move: phaser, flanger, chorus and tremolo of both sides */
class Modulation
{
public:
	Modulation (double rate) : _rate (rate) { _l[0].size (rate * .05); _l[1].size (rate * .05); }
	void clear ()
	{
		for (int s = 0; s < 2; ++s) {
			_l[s].clear ();
			_back[s] = 0;
			for (auto& z : _z[s]) {
				z = 0;
			}
		}
	}
	/** @p much 0..1, @p stereo how far the other side goes, 0..1 of a turn */
	void phaser (double& l, double& r, double hz, double much, double color, double stereo)
	{
		turn (hz);
		double* x[] = { &l, &r };
		for (int s = 0; s < 2; ++s) {
			const double f = 500 * pow (2, 2.1 * tri (_p + s * stereo)), t = tan (pi * std::min (f, _rate * .4) / _rate), a = (t - 1) / (t + 1);
			double       v = *x[s] + _back[s] * color * .8;
			for (double& z : _z[s]) {
				const double y = a * v + z;
				z              = v - a * y;
				v              = y;
			}
			_back[s] = soft (v);
			*x[s] += (v - *x[s]) * .5 * much;
		}
	}
	void flanger (double& l, double& r, double hz, double much)
	{
		turn (hz);
		double* x[] = { &l, &r };
		for (int s = 0; s < 2; ++s) {
			const double d = _l[s] ((3 + 2.4 * tri (_p + .25 * s)) * .001 * _rate);
			_l[s].push (*x[s] + .5 * much * d);
			*x[s] += .7 * much * d;
		}
	}
	void chorus (double& l, double& r, double hz, double much)
	{
		turn (hz);
		double* x[] = { &l, &r };
		for (int s = 0; s < 2; ++s) {
			_l[s].push (*x[s]);
			const double d = _l[s] ((9 + 4 * much * tri (_p + .5 * s)) * .001 * _rate);
			*x[s] += (d - *x[s] * .3) * .7 * much;
		}
	}
	void tremolo (double& l, double& r, double hz, double much, double stereo)
	{
		turn (hz);
		l *= 1 - much * (.5 - .5 * sin (2 * pi * _p));
		r *= 1 - much * (.5 - .5 * sin (2 * pi * (_p + stereo)));
	}

private:
	void turn (double hz)
	{
		_p += hz / _rate;
		_p -= floor (_p);
	}
	double _rate, _p = 0, _back[2] = {}, _z[2][6] = {};
	Line   _l[2];
};

class Squeeze /* a compressor */
{
public:
	Squeeze (double rate) : _up (exp (-1 / (.004 * rate))), _down (exp (-1 / (.12 * rate))) {}
	void run (double& l, double& r, double ratio)
	{
		const double x = std::max (fabs (l), fabs (r));
		_e             = x + (_e - x) * (x > _e ? _up : _down);
		if (ratio > 1.001) {
			const double over = std::max (0., 20 * log10 (_e + 1e-9) + 24), g = db (-over * (1 - 1 / ratio) + 9 * (1 - 1 / ratio));
			l *= g;
			r *= g;
		}
	}

private:
	double _up, _down, _e = 0;
};

/** a small room: eight lines that feed each other */
class Room
{
public:
	Room (double rate) : _rate (rate)
	{
		static const double ms[] = { 29.7, 37.1, 41.1, 43.7, 53.3, 59.9, 67.7, 73.1 };
		for (int i = 0; i < 8; ++i) {
			_l[i].size (rate * .12);
			_ms[i] = ms[i];
		}
	}
	void clear ()
	{
		for (auto& l : _l) {
			l.clear ();
		}
	}
	/** adds to them @p much of the room, that lasts @p seconds and is @p size big */
	void run (double& l, double& r, double much, double seconds, double size, double dull)
	{
		double x[8], sum = 0;
		for (int i = 0; i < 8; ++i) {
			const double d = _ms[i] * size;
			const double v = _l[i] (std::max (2., d * .001 * _rate)) * pow (.001, d * .001 / seconds);
			x[i] = _dull[i] += (v - _dull[i]) * dull;
			sum += x[i];
		}
		for (int i = 0; i < 8; ++i) {
			_l[i].push (x[i] - sum * .25 + (i & 1 ? r : l) * .35);
		}
		l += much * (x[0] - x[2] + x[4] - x[6]);
		r += much * (x[1] - x[3] + x[5] - x[7]);
	}

private:
	double _rate, _ms[8], _dull[8] = {};
	Line   _l[8];
};

/** a cabinet with a horn and a drum that turn, and two microphones */
class Rotor
{
public:
	Rotor (double rate) : _rate (rate)
	{
		_h.size (rate * .02);
		_d.size (rate * .02);
		_lo[0].set (Biquad::Low, 800, .54, 0, rate);
		_lo[1].set (Biquad::Low, 800, 1.31, 0, rate);
		_hi[0].set (Biquad::High, 800, .54, 0, rate);
		_hi[1].set (Biquad::High, 800, 1.31, 0, rate);
		_top.set (Biquad::Low, 6500, .7, 0, rate);
		_mid.set (Biquad::Bell, 2400, .9, 5, rate);
	}
	/** @p where 0 slow, 1 stopped, 2 fast; @p haste how fast it gets there */
	void run (double& l, double& r, int where, double fast, double haste, double wide_h, double wide_d, double balance)
	{
		const double to_h = where == 1 ? 0 : where ? fast : .73, to_d = where == 1 ? 0 : where ? fast * .87 : .66;
		_vh += (to_h - _vh) * (1 - exp (-haste * (to_h > _vh ? 1.4 : .9) / _rate));
		_vd += (to_d - _vd) * (1 - exp (-haste * (to_d > _vd ? .35 : .5) / _rate));
		_ph += _vh / _rate;
		_ph -= floor (_ph);
		_pd -= _vd / _rate;
		_pd -= floor (_pd);
		const double x = .5 * (l + r), lo = _lo[1](_lo[0](x)), hi = _mid (_top (_hi[1](_hi[0](soft (x * 1.1) / 1.1))));
		_h.push (hi);
		_d.push (lo);
		double o[2];
		for (int s = 0; s < 2; ++s) {
			const double ah = 2 * pi * _ph + (s ? 1 : -1) * wide_h * pi / 2, ad = 2 * pi * _pd + (s ? 1 : -1) * wide_d * pi / 2, c = cos (ah), e = cos (ad);
			/* it is heard straight and from the back of the cabinet */
			const double a = _h ((.0016 - .00055 * c) * _rate) * (.62 + .38 * c), b = _h ((.0049 + .00055 * c) * _rate) * (.3 - .22 * c);
			const double d = _d ((.0012 - .0003 * e) * _rate) * (.8 + .2 * e);
			o[s]           = 1.35 * (a + b) * 2 * (1 - balance) + d * 2 * balance;
		}
		l = o[0];
		r = o[1];
	}
	double at () const { return _ph; }

private:
	double _rate, _vh = .73, _vd = .66, _ph = 0, _pd = 0;
	Line   _h, _d;
	Biquad _lo[2], _hi[2], _top, _mid;
};

} // namespace FX
