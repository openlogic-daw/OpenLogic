/*
 * OpenLogic - the sound of Big Dipper
 *
 * Everything inside is in volts, as in the schematics of the machine
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "engine.h"

#include <algorithm>
#include <cmath>

#include <immintrin.h>

#include "taps.h"

namespace BigDipper {

static const double frames = 16000, fs = 96000;

/* 1 at the input is the red light when Input is at 5 and it peaks at -6 dB */
static const double volts_in = 6, gain_in = 180. / 39, rail = 13;
/* of the mixer of the outputs: a tap at 0 dB is worth the same as Direct at 0 dB */
static const double gain_direct = 24. / 47, gain_taps = (8.2 / 47) * (24 / 8.2);
/* and 1 again with Input at 5 and Direct at 0 dB */
static const double volts_out = volts_in * gain_in * .5 / (1 + .25 * 50 / 39) * gain_direct;

double
low_cut_db (double u)
{
	return 20 * log10 (24 / (24 + 50 * (1 - u)));
}
double
high_cut_db (double u)
{
	const double w = 2 * M_PI * 7000 * 1200e-12, r = 50000 * (1 - u);
	return 10 * log10 ((1 + pow (w * 100, 2)) / (1 + pow (w * (r + 200), 2)));
}

/* ---- small parts ---- */

static double
bessel (double x)
{
	double s = 1, t = 1;
	for (int k = 1; k < 30; ++k) {
		t *= (x / 2 / k) * (x / 2 / k);
		s += t;
	}
	return s;
}

void
Rate::set (double from, double to)
{
	const double cut = .46 * std::min (1., to / from); /* of the rate it comes from */
	_step            = from / to;
	_half            = std::min (100, (int) ceil (4.5 / cut));
	_t.assign ((2 * _half) * (phases + 1), 0);
	for (int p = 0; p <= phases; ++p) {
		double sum = 0;
		for (int k = 0; k < 2 * _half; ++k) {
			const double t = k - _half + 1 - p / (double) phases, w = t / _half, a = 2 * M_PI * cut * t;
			const double v = fabs (w) >= 1 ? 0 : (fabs (a) < 1e-9 ? 1 : sin (a) / a) * bessel (6 * sqrt (1 - w * w));
			_t[p * 2 * _half + k] = v;
			sum += v;
		}
		for (int k = 0; k < 2 * _half; ++k) {
			_t[p * 2 * _half + k] /= sum;
		}
	}
	clear ();
}

void
Rate::clear ()
{
	std::fill (_x, _x + 2 * (mask + 1), 0.);
	_n  = 2 * _half;
	_at = _half;
}

bool
Rate::pull (double& y)
{
	const int64_t i = (int64_t) _at;
	if (i + _half >= _n) {
		return false;
	}
	const double  f = (_at - i) * phases;
	const int     p = (int) f, m = 2 * _half;
	const double  u = f - p;
	float const*  a = &_t[p * m];
	double const* x = _x + ((i - _half + 1) & mask);
	double        s = 0, t = 0;
	for (int k = 0; k < m; ++k) {
		s += a[k] * x[k];
		t += a[k + m] * x[k];
	}
	y = s + (t - s) * u;
	_at += _step;
	return true;
}

void
Biquad::first (double p0, double p1, double q0, double q1, double rate)
{
	const double k = 2 * rate, a = q0 + q1 * k;
	b0 = (p0 + p1 * k) / a;
	b1 = (p0 - p1 * k) / a;
	a1 = (q0 - q1 * k) / a;
	b2 = a2 = 0;
}

/* The ladder of ANA-1 (25.5K, 23.2K, 24.3K and 12.4K, with 11.3K + 4.22K, 20K + 5.9K
 * and 4.32K + 4.02K down to 1000 pF) at 96 kHz. Flat up to 7.4 kHz, and 50 dB less from 9 */
Ladder::Ladder ()
{
	static const double q[4][5] = {
		{ 0.00404942, 0.00404942, 0, -0.81036331, 0 },
		{ 1, -1.16797421, 1, -1.65381402, 0.75115201 },
		{ 1, -1.61859465, 1, -1.70535181, 0.89140963 },
		{ 1, -1.69255866, 1, -1.74138185, 0.97144979 },
	};
	for (int i = 0; i < 4; ++i) {
		s[i].b0 = q[i][0];
		s[i].b1 = q[i][1];
		s[i].b2 = q[i][2];
		s[i].a1 = q[i][3];
		s[i].a2 = q[i][4];
	}
}
void
Ladder::clear ()
{
	for (auto& b : s) {
		b.clear ();
	}
}

/* ---- the machine ---- */

Engine::Engine (double rate) : _p (0), _rate (rate)
{
	_in.set (rate, fs);
	_out_l.set (fs, rate);
	_out_r.set (fs, rate);

	/* before the ladder the direct signal is raised around 8 kHz: 57.6K, 1000 and 120 pF */
	_boost.b0 = _boost.b2 = 0.05679145;
	_boost.b1             = 0.1135829;
	_boost.a1             = -1.47823983;
	_boost.a2             = 0.70540563;
	/* what goes back loses half of its lows, and its highs from 4 kHz */
	_fb_low.first (12e3, 12e3 * 12e3 * .047e-6, 24e3, 12e3 * 12e3 * .047e-6, fs);
	_fb_high.first (1, 510 * 1e-9, 1, 39510 * 1e-9, fs);
	/* There are condensers of 4.7 uF all along the loop. Without them it would sing at 3 Hz */
	_sum_dc.first (0, 1, 1 / (24e3 * 4.7e-6), 1, fs);
	_ain_dc.first (0, 1, 1 / (10e3 * 4.7e-6), 1, fs);
	_dc_l.first (0, 1, 1 / (4.87e3 * 4.7e-6), 1, fs);
	_dc_r = _dc_l;

	/* The converter: 8 bits in each of four ranges, and a sign. 5 V through 200 ohms feed
	 * the resistors of the range, so each one takes them down a bit */
	static const double fine[4] = { 22100, 4530, 2260, 1430 }, base[4] = { 0, 25500, 5110, 1580 }, load[4] = { 1100, 1100, 0, 0 };
	for (int k = 0; k < 4; ++k) {
		const double g = 1 / fine[k] + (base[k] ? 1 / base[k] : 0) + (load[k] ? 1 / load[k] : 0), v = 5 / (1 + 200 * g);
		_lsb[k]        = v / fine[k] * 1000 / 256;
		_ped[k]        = base[k] ? v / base[k] * 1000 * 255 / 256 : 0;
	}
	clear ();
}

void
Engine::clear ()
{
	_in.clear ();
	_out_l.clear ();
	_out_r.clear ();
	for (Biquad* b : { &_boost, &_fb_low, &_fb_high, &_fb_dc, &_sum_dc, &_ain_dc, &_low, &_high, &_dc_l, &_dc_r }) {
		b->clear ();
	}
	_anti.clear ();
	_left.clear ();
	_right.clear ();
	std::fill (_memory, _memory + 4096, 0.);
	std::fill (_tap, _tap + 24, 0.);
	std::fill (_d, _d + 24, 0);
	std::fill (_lit, _lit + 4, 0);
	for (int k = 0; k < 8; ++k) {
		_tri[k] = 16 * k;
		_up[k]  = k & 1;
	}
	_clock = 0;
	_step  = 0;
	_ain = _sum = _wet_l = _wet_r = 0;
	_was_low = _was_high = _was_back = -1;
	_echo                = 0;
	_quiet               = 1 << 30;
	_seed                = 22222;
	_now[0]              = -1; /* the knobs go to their place at once */
}

/** to its 11 bits and back. The lowest range has steps of .7 mV, the highest, of 11 */
double
Engine::convert (double v)
{
	const double m = fabs (v);
	int          k = 3;
	while (k > 0 && m < _ped[k]) {
		--k;
	}
	const int c = std::min (255, (int) ((m - _ped[k]) / _lsb[k]));
	/* the lights stay for a tenth of a second */
	const bool on[4] = { k > 0, k > 1, k > 2, k == 3 && c >= 224 };
	for (int i = 0; i < 4; ++i) {
		_lit[i] = on[i] ? (int) (frames / 10) : std::max (0, _lit[i] - 1);
	}
	const double y = _ped[k] + c * _lsb[k];
	return v < 0 ? -y : y;
}

/** one sample of the memory */
void
Engine::frame ()
{
	for (int i = 0; i < n_glide; ++i) {
		_now[i] = _now[0] < 0 && i ? _p[i] : _now[i] + (_p[i] - _now[i]) * .004;
	}
	_now[0] = _p[0];
	if (_now[LfCut] != _was_low) {
		_was_low       = _now[LfCut];
		const double r = 50e3 * (1 - _was_low) + 1, t = 24e3 * r * .047e-6;
		_low.first (24e3, t, 24e3 + r, t, fs);
	}
	if (_now[HfCut] != _was_high) {
		_was_high = _now[HfCut];
		_high.first (1, 100 * 1200e-12, 1, (50e3 * (1 - _was_high) + 200) * 1200e-12, fs);
	}

	const double back = _now[Feedback] / 10 + 20 * (_p[Mode] > .5);
	if (back != _was_back) {
		/* the one before the knob sees more or less resistance */
		_was_back      = back;
		const double u = _now[Feedback] / 10, load = _p[Mode] > .5 ? 53.2 : 12.4, r = 50 * (1 - u) + 50 * u * load / (50 * u + load);
		_fb_dc.first (0, 1, 1 / (r * 1e3 * 4.7e-6), 1, fs);
	}

	/* The hiss of the converter, only while something sounds or has just sounded */
	_quiet = fabs (_ain) > 1e-3 ? 0 : std::min (1 << 30, _quiet + 1);
	double x = _ain;
	if (_quiet < 4 * frames) {
		_seed = _seed * 1664525u + 1013904223u;
		x += ((_seed >> 16) / 65536. - .5) * 1.2e-3;
	}
	_memory[_clock & 4095] = convert (std::max (-rail, std::min (rail, x)));

	/* once in 32 samples, some of the pairs move one sample */
	if ((_clock & 31) == 0) {
		const int go = steps[(_clock >> 5) & 31];
		for (int k = 0; k < 8; ++k) {
			if (_tri[k] >= 127) {
				_up[k] = false;
			} else if (_tri[k] <= 0) {
				_up[k] = true;
			}
			if (go >> k & 1) {
				_tri[k] += _up[k] ? 1 : -1;
			}
		}
	}
	uint8_t const* rev = reverb_taps[_p[Reverb] > .5];
	uint8_t const* aud = programs[std::max (0, std::min (15, (int) _p[Program]))];
	for (int i = 0; i < 15; ++i) {
		/* one of the pair goes away while the other comes. It jumps, as there */
		_d[i] = 16 * rev[i] + (i & 1 ? 127 - _tri[i >> 1] : _tri[i >> 1]);
	}
	/* the echo follows its knob only while Push To Set is in */
	if (_p[Set] > .5 || _echo <= 0) {
		_echo = _now[EchoTime];
	}
	_d[15] = 16 * std::max (1, std::min (255, (int) lrint (_echo)));
	for (int i = 0; i < 8; ++i) {
		_d[16 + i] = 16 * aud[i];
	}
}

/** a sixth of a sample of the memory: what is between the converters */
void
Engine::analog (double in, double& l, double& r)
{
	if (_step == 0) {
		frame ();
	}
	/* the taps come out one after another in the rest of the sample, and stay */
	if (_step > 0) {
		for (int i = (_step - 1) * 24 / (sub - 1), e = _step * 24 / (sub - 1); i < e; ++i) {
			_tap[i] = _memory[(_clock - _d[i]) & 4095];
		}
		_sum = 0;
		for (int i = 0; i < 15; ++i) {
			_sum += _tap[i];
		}
		double      out[2] = { 0, 0 };
		for (int i = 0; i < 8; ++i) {
			out[i & 1] += _tap[16 + i] * pot (glide (Taps12 + (i >> 1)), 47);
		}
		_wet_l = out[0] * gain_taps;
		_wet_r = out[1] * gain_taps;
	}
	if (++_step == sub) {
		_step = 0;
		++_clock;
	}

	const double u = _now[Feedback] / 10;
	const bool   echo = _p[Mode] > .5;
	const double rev  = _fb_high.run (_fb_low.run (_sum_dc.run (_sum * 3.01 / 47)));
	const double back = _fb_dc.run (echo ? _tap[15] : rev);
	/* the signs are those of the mixers that turn it over */
	const double fb = echo ? back * pot (u, 53.2) * 23.5 / 53.2 : -back * pot (u, 12.4) * 23.5 / 12.4;
	const double mix = std::max (-rail, std::min (rail, _boost.run (in) * .5 + fb));
	_ain             = _ain_dc.run (_high.run (_low.run (2 * _anti.run (mix))));

	l = _dc_l.run (_left.run (_wet_l));
	r = _dc_r.run (_right.run (_wet_r));
}

void
Engine::run (float* l, float* r, uint32_t n)
{
	/* what is almost nothing is nothing, or the end of each tail would take ten times longer */
	const unsigned int was = _mm_getcsr ();
	_mm_setcsr (was | 0x8040);

	const double k = 1 - exp (-1 / (.01 * _rate));
	if (_now[0] < 0) {
		_dir = -1;
	}
	for (uint32_t i = 0; i < n; ++i) {
		const double gi = volts_in * gain_in * pot (_p[Input] / 10, 39), gd = gain_direct * pot (_p[Direct], 23.5), on = _p[Power] > .5;
		if (_dir < 0) {
			_lev = gi;
			_dir = gd;
			_on  = on;
		}
		_lev += (gi - _lev) * k;
		_dir += (gd - _dir) * k;
		_on += (on - _on) * k;
		const double x0 = std::isfinite (l[i]) ? l[i] : 0, y0 = std::isfinite (r[i]) ? r[i] : 0, a = x0 * _lev, b = y0 * _lev;
		_in.push (std::max (-rail, std::min (rail, (a + b) / 2)));
		double x, y, z;
		while (_in.pull (x)) {
			analog (x, y, z);
			_out_l.push (y);
			_out_r.push (z);
		}
		double wl = 0, wr = 0;
		_out_l.pull (wl);
		_out_r.pull (wr);
		if (_p[Mixed] < .5) {
			wl = wr = 0;
		}
		/* the taps are upside down in front of the direct signal */
		l[i] = x0 + ((a * _dir - wl) / volts_out - x0) * _on;
		r[i] = y0 + ((b * _dir - wr) / volts_out - y0) * _on;
	}
	_mm_setcsr (was);
}

} // namespace BigDipper
