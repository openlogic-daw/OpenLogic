/*
 * OpenLogic - Vintage Clav: its sound
 *
 * A string, as the sum of its tones: how loud each one is depends on where
 * the pickup is, how high it is on how stiff the string is. From what was
 * heard in Logic Pro 13, docs/clav.md
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "engine.h"

namespace CL {

using FX::Biquad;
using FX::clamp;
using FX::db;
using FX::pi;

extern double const beats[];

struct Model {
	double bright;      ///< where the tones begin to fall, in Hz
	double top;         ///< and where they fall twice as fast
	double decay, high; ///< how fast it fades, and how much faster its high tones, against Classic I
	double stiff;       ///< against Classic I
	bool   bell;        ///< its tones are spread as those of a bar
	double stop;        ///< dB in a second, when the key is let go
	double level;       ///< dB
	double pluck;       ///< where it is hit, 0..1 of the string; 0 is everywhere
};
char const* const model_names = "Belltone|Classic I|Classic II|Dulcitone|Funktone|Harpsitone I|Harpsitone II|Mellotone|Plectratone I|Plectratone II|Sitartone|Vintage I|Vintage II|Woodtone";
/* Belltone, both Classic, Dulcitone, Funktone and both Harpsitone were measured. The rest are ours */
static Model const models[n_models] = {
	{ 330, 5000, 1.9, 4.5, 1, true, 12, -8, 0 },
	{ 260, 3500, 1, 1, 1, false, 300, 0, 0 },
	{ 330, 9000, 1.05, .8, .9, false, 800, -6, 0 },
	{ 420, 9000, 1.7, 1.5, 2.1, false, 25, -8, 0 },
	{ 270, 4500, .5, 2.4, 3.3, false, 270, -6, 0 },
	{ 520, 14000, 2.4, .15, 1, false, 450, -11, 0 },
	{ 640, 14000, 2.5, .35, .7, false, 200, -11, 0 },
	{ 170, 1500, .9, 1.4, .6, false, 200, 0, 0 },
	{ 480, 9000, 1.5, .7, .8, false, 350, -7, .11 },
	{ 700, 12000, 1.3, .5, 1.2, false, 260, -9, .07 },
	{ 420, 12000, .45, .35, .4, false, 60, -8, .05 },
	{ 230, 2800, 1.1, 1.3, 1.1, false, 260, 1, 0 },
	{ 300, 6500, .9, 1.1, 1.3, false, 340, -1, 0 },
	{ 200, 1800, 4.2, 2.5, 2.4, false, 150, -1, .22 },
};

/* at 36, 48, 60, 72, 84 and 96 */
static double
by_key (double const* t, int key)
{
	const double k = clamp ((key - 36) / 12., 0, 4.999);
	return t[(int) k] + (t[(int) k + 1] - t[(int) k]) * (k - (int) k);
}
static double const fade[]  = { 3, 4.8, 6.2, 13.4, 19.5, 34 };           ///< dB in a second, of its first tone
static double const more[]  = { .0086, .0147, .055, .114, .42, 1.3 };    ///< and by the square of the number of each tone
static double const stiff[] = { 1.7e-5, 2.31e-5, 6.83e-5, 7.74e-5, 1.2e-4, 2e-4 };
static double const loud[]  = { -14.5, -13.5, -12, -11, -9, -9 };

static const double defaults[n_params] = { 1, 16, 0, .01, 2, 0, 0, .15, 1, 0, 1, .1, -.06, 0, .5, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, .28, .05, 73, 79, 94, 94, 1, 1, 1, 1, 1, 0, 0, 1, 0, 0, 0, 1, 0, 0, 6000, 0, 0, 0, 0, .61, 5 };

Engine::Engine (double rate)
	: _p (defaults)
	, _rate (rate)
	, _squeeze (rate)
	, _mod (rate)
{
	_gate = 0;
	for (auto& d : _dc) {
		d.set (Biquad::High, 25, .7, 0, rate);
	}
}

void
Engine::silence ()
{
	for (auto& v : _v) {
		v.on = false;
	}
	_pedal = false;
	_mod.clear ();
}

/** how far each tone turns in a sample, with what the pitch is now */
void
Engine::aim (Voice& v)
{
	const double far  = (v.key - 60) / 48., bend = _bend * _p[BendRange] + _touch * _p[Pressure];
	const double tune = v.away + _p[Tune] / 100 + _p[Stretch] * far * fabs (far) * .5 + bend + v.pull + v.sag;
	const double f0   = 440 * pow (2, (v.key - 12 - 69 + tune) / 12) / _rate;
	for (int i = 0; i < v.tones; ++i) {
		const double w = 2 * pi * std::min (.49, f0 * v.ratio[i]);
		v.c[i]         = cos (w);
		v.s[i]         = sin (w);
	}
}

void
Engine::note_on (int key, double velocity)
{
	const int most = std::max (1, std::min<int> (n_voices, _p[Voices] + .5));
	Voice*    v    = 0;
	int       n    = 0;
	for (auto& w : _v) {
		n += w.on;
		if (w.on && w.key == key) {
			v = &w;
		}
	}
	for (auto& w : _v) {
		if (v && v->key == key && v->on) {
			break;
		}
		if (n >= most ? w.on && (!v || w.age < v->age) : !w.on) {
			v = &w;
			if (n < most) {
				break;
			}
		}
	}
	double const* p   = _p;
	const int     c   = (int) (p[Curve] + .5); /* soft, linear, hard, and three that are always the same */
	velocity          = c == 0 ? sqrt (velocity) : c == 2 ? velocity * velocity : c == 3 ? 1 : c == 4 ? .7 : c == 5 ? .4 : velocity;
	const int     mod = std::max (0, std::min<int> (n_models - 1, p[Model_] + .5));
	Model const&  m   = models[mod];
	v->on = v->down = true;
	v->kept         = false;
	v->key          = key;
	v->model        = mod;
	v->age          = ++_age;
	v->velocity     = velocity;
	_seed           = _seed * 1664525u + 1013904223u;
	v->away         = ((_seed >> 16) / 32768. - 1) * .12 * p[Warmth];
	v->pull         = 1.2 * p[Tension] * velocity;
	v->sag          = 0;
	v->click        = 0;
	v->thud         = .05 * velocity * velocity;

	const double f0 = 440 * pow (2, (key - 81) / 12.), b = by_key (stiff, key) * m.stiff * pow (12, p[Inharmonicity]);
	const double hz = m.bright * pow (2, clamp ((key - 68) / 17., -1.4, 1.6)) * pow (4, p[Brilliance]) * (.4 + .6 * velocity), top = m.top * pow (3, p[Brilliance]) * (.35 + .65 * velocity);
	const double g  = db (by_key (loud, key) + m.level) * pow (velocity, 1.05);
	const double d1 = by_key (fade, key) * m.decay * pow (6, -p[DecayTime]), d2 = by_key (more, key) * m.high * pow (8, p[Damping] + .4 * p[Stiffness]);
	const double u  = clamp ((key - 29) / 60., 0, 1);
	/* 100 is the end of the string */
	const double at_low = (100 - (p[LowerLeft] + (p[LowerRight] - p[LowerLeft]) * u)) * .0104, at_up = (100 - (p[UpperLeft] + (p[UpperRight] - p[UpperLeft]) * u)) * .0104;
	/* between -1 and 1: less of the even ones, or more */
	const double shape = p[Shape] - .1;
	v->tones           = 0;
	for (int h = 1; h <= n_tones; ++h) {
		const double r = h * (m.bell ? 1.17 - .25 * exp (-.19 * h) : 1) * sqrt (1 + b * h * h), f = f0 * r;
		if (f > std::min (17000., _rate * .45)) {
			break;
		}
		double a = g / sqrt ((1 + pow (f / hz, 2)) * (1 + pow (f / top, 2)));
		if (mod != 1) { /* only Classic I has all of the lowest octave */
			a *= f / sqrt (f * f + 8100);
		}
		if (m.pluck > 0) {
			a *= .4 + 1.1 * fabs (sin (pi * h * m.pluck));
		}
		a *= shape > 0 ? pow (h, .8 * shape) * (h & 1 ? 1 : 1 - .6 * shape) : pow (h, .9 * shape);
		const int i  = v->tones++;
		v->ratio[i]  = r;
		v->fall[i]   = exp (-(d1 + d2 * h * h) / 8.686 / _rate);
		v->low[i]    = a * sin (pi * h * at_low);
		v->up[i]     = a * sin (pi * h * at_up);
		v->x[i]      = 1;
		v->y[i]      = 0;
	}
	aim (*v);
}

void
Engine::note_off (int key)
{
	for (auto& v : _v) {
		if (v.on && v.down && v.key == key) {
			v.down = false;
			v.kept = _pedal;
			_seed  = _seed * 1664525u + 1013904223u;
			const double by = 1 - _p[ClickVelocity] * (1 - v.velocity), any = 1 - _p[ClickRandom] * (_seed >> 16) / 65536.;
			v.click = .06 * std::max (0., 1 + _p[ClickIntensity]) * by * any;
		}
	}
}

void
Engine::pedal (bool yes)
{
	_pedal = yes;
	if (!yes) {
		for (auto& v : _v) {
			v.kept = false;
		}
	}
}

void
Engine::run (float* left, float* right, uint32_t n)
{
	double const* p = _p;
	std::fill (left, left + n, 0.f);
	std::fill (right, right + n, 0.f);
	const bool b = p[PickupAB] > .5, d = p[PickupCD] > .5;
	/* A C lower, B C upper, B D both, A D one against the other */
	const double lower = !b || d ? 1 : 0, upper = b ? 1 : d ? -1 : 0, wide = p[PickupStereo];
	const double damper = clamp (p[Damper] + (p[WheelDamper] > .5 ? _wheel : 0), 0, 1), held_fall = pow (std::max (0., damper - .15) / .85, 2) * 260;

	for (uint32_t from = 0; from < n; from += block) {
		const uint32_t m = std::min<uint32_t> (block, n - from);
		for (auto& v : _v) {
			if (!v.on) {
				continue;
			}
			Model const& q = models[v.model];
			const bool   free = !v.down && !v.kept;
			if (fabs (v.pull) > 1e-4) {
				v.pull *= exp (-(double) m / (.09 * _rate));
			}
			if (free && p[PitchFall] != 0) {
				v.sag -= 14 * p[PitchFall] * m / _rate;
			}
			aim (v);
			const double stop = exp (-(held_fall + (free ? q.stop * pow (6, -p[Release]) * std::max (.3, 1 + (v.key - 60) / 40.) : 0)) / 8.686 / _rate);
			const double side = p[KeyStereo] * (60 - v.key) / 30., gl = 1 + clamp (side, -.9, .9), gr = 1 - clamp (side, -.9, .9);
			double       lo[block] = {}, up[block] = {}, most = 0;
			const double f0        = 440 * pow (2, (v.key - 81) / 12.);
			int          i         = 0;
			for (; i < v.tones; ++i) {
				double       x = v.x[i], y = v.y[i];
				const double f = v.fall[i] * (free ? pow (stop, .55 + .45 * std::min (6., v.ratio[i] * f0 / 160)) : stop), c = v.c[i] * f, s = v.s[i] * f, al = v.low[i], au = v.up[i];
				for (uint32_t j = 0; j < m; ++j) {
					const double t = x * c - y * s;
					y              = x * s + y * c;
					x              = t;
					lo[j] += al * y;
					up[j] += au * y;
				}
				v.x[i] = x;
				v.y[i] = y;
				most   = std::max (most, (x * x + y * y) * (al * al + au * au));
			}
			for (uint32_t j = 0; j < m; ++j) {
				double w = 0;
				if (v.click > 1e-5 || v.thud > 1e-5) {
					_seed = _seed * 1664525u + 1013904223u;
					w     = (int32_t) _seed / 2147483648. * (v.click + v.thud);
					if (free) {
						v.click *= exp (-1 / (.004 * _rate));
					}
					v.thud *= exp (-1 / (.0012 * _rate));
				}
				const double a = lower * lo[j] + w, c = upper * up[j];
				left[from + j] += (a * (1 + wide) + c * (1 - wide)) * gl;
				right[from + j] += (a * (1 - wide) + c * (1 + wide)) * gr;
			}
			if (most < 1e-12 && v.click < 1e-5) {
				v.on = false;
			}
		}
	}
	if (!upper || !lower) { /* only one: it is in the middle */
		const double gl = upper ? 1 / (1 - wide + 1e-3) : 1 / (1 + wide), gr = upper ? 1 / (1 + wide) : 1 / (1 - wide + 1e-3);
		for (uint32_t i = 0; i < n; ++i) {
			left[i] *= gl;
			right[i] *= gr;
		}
	}

	/* the switches: the lowest one says where the bass begins, the highest one where the treble ends */
	static double const from_hz[] = { 780, 418, 265, 219 }, from_q[] = { .71, .73, .62, .55 }, to_hz[] = { 20000, 5200, 2600, 1600 };
	int                 low = -1, high = -1;
	for (int i = 0; i < 4; ++i) {
		if (p[Brilliant + i] > .5) {
			high = high < 0 ? i : high;
			low  = i < 3 || low < 0 ? i : low;
		}
	}
	if (low >= 0) {
		for (auto& f : _pass) {
			f.set (Biquad::High, from_hz[low], from_q[low], 0, _rate);
		}
	}
	const double dull = high > 0 ? 1 - exp (-2 * pi * to_hz[high] / _rate) : 1;
	const bool   fx = p[FxOn] > .5, wah = fx && p[WahOn] > .5, comp = fx && p[CompOn] > .5, dist = fx && p[DistOn] > .5, mod = fx && p[ModOn] > .5;
	const int    kind = (int) (p[WahMode] + .5), turn = (int) (p[ModMode] + .5);
	for (auto& t : _tone) {
		t.set (Biquad::Low, p[DistTone], .7, 0, _rate);
	}

	const double hz = p[ModSync] > .5 ? _tempo / 60 / beats[std::max (0, std::min (13, (int) (p[ModNote] + .5)))] : p[ModRate], much = p[ModIntensity] / 100;
	const double volume = db (p[Volume]), g = db (p[DistGain]);
	const double follow_up = exp (-1 / (.005 * _rate)), follow_down = exp (-1 / ((kind == 3 ? .05 : kind == 4 ? .2 : .12) * _rate));
	for (uint32_t i = 0; i < n; ++i) {
		double x[2] = { _dc[0](left[i]), _dc[1](right[i]) };
		for (int s = 0; s < 2; ++s) {
			if (low >= 0) {
				x[s] = _pass[s](x[s]);
			}
			_dull[s] += (x[s] - _dull[s]) * dull;
			x[s] = _dull[s];
		}
		const double e = fabs (x[0] + x[1]);
		_env           = e + (_env - e) * (e > _env ? follow_up : follow_down);
		if (wah) {
			const double where = clamp (p[WahPedal] + (kind == 3 || kind == 4 ? std::max (.5, p[WahEnvelope]) : p[WahEnvelope]) * std::min (1., _env * 5), 0, 1);
			const double f = std::min (_rate * .4, (kind == 2 ? 300 : 400) * pow (2, p[WahRange] * (kind == 2 ? 3.2 : 2.4) * where)), t = tan (pi * f / _rate);
			for (int s = 0; s < 2; ++s) {
				_wah[s].run (x[s], t, kind == 1 ? .35 : kind == 2 ? .14 : kind >= 5 ? .25 : .2);
				x[s] = kind == 5 ? _wah[s].low * .9 : kind == 6 ? _wah[s].high * .9 : kind == 7 ? x[s] + _wah[s].band * .5 : _wah[s].band * .55 + .12 * _wah[s].low;
			}
		}
		if (comp) {
			_squeeze.run (x[0], x[1], p[CompRatio]);
		}
		if (dist) {
			for (int s = 0; s < 2; ++s) {
				x[s] = _tone[s](FX::soft (x[s] * g * 1.5)) / 1.5 / pow (g, .55);
			}
		}
		if (mod && much > 0) {
			turn == 0 ? _mod.phaser (x[0], x[1], hz, much, .6, .25) : turn == 1 ? _mod.flanger (x[0], x[1], hz, much) : _mod.chorus (x[0], x[1], hz, much);
		}
		left[i]  = x[0] * volume;
		right[i] = x[1] * volume;
	}
}

/** beats of each choice of a rate that follows the tempo */
double const beats[] = { 16, 8, 4, 2, 3, 1, 1.5, .5, .75, 1 / 3., .25, .375, 1 / 6., .125 };

} // namespace CL
