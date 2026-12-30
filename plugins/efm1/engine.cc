/*
 * OpenLogic - EFM1: two operators of FM
 *
 * A sine whose phase is pushed by another wave.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <vector>

#include "engine.h"

namespace EF {

/* The first two are the ones of Logic: a sine, and a sine that is flatter above.
 * The other eight are ours: each harmonic with its size */
char const* const wave_names = "Sine|Soft|Octaves|Hollow|Reed|Organ|Bell|Glass|Comb|Bright";
static std::vector<std::pair<int, double>> const ours[] = {
	{ { 1, 1 }, { 2, .5 }, { 4, .25 }, { 8, .12 } },
	{ { 1, 1 }, { 3, .5 }, { 5, .3 }, { 7, .2 }, { 9, .12 } },
	{ { 1, .8 }, { 2, .7 }, { 3, .55 }, { 4, .4 }, { 5, .3 }, { 6, .2 } },
	{ { 1, .9 }, { 2, .6 }, { 3, .7 }, { 6, .4 }, { 8, .3 }, { 12, .15 } },
	{ { 1, .7 }, { 4, .5 }, { 7, .45 }, { 10, .3 }, { 13, .2 } },
	{ { 1, .5 }, { 5, .6 }, { 9, .4 }, { 14, .3 } },
	{ { 2, .5 }, { 3, -.6 }, { 6, .5 }, { 9, -.4 }, { 12, .35 }, { 15, -.3 } },
	{ { 1, .4 }, { 7, .4 }, { 8, .5 }, { 11, .4 }, { 15, .35 }, { 16, .3 } },
};

static inline double
turn (double v)
{
	const double w = v - (double) (long long) v;
	return w < 0 ? w + 1 : w;
}

Engine::Engine (double rate)
	: _rate (rate)
{
	for (int w = 0; w < n_waves; ++w) {
		double top = 1e-9;
		std::vector<double> t (table);
		for (int i = 0; i < table; ++i) {
			const double x = 2 * M_PI * i / table;
			if (w < 2) {
				for (int h = 1; h < (w ? 64 : 2); h += 2) {
					t[i] += sin (h * x) / (h * h);
				}
			} else {
				for (auto const& h : ours[w - 2]) {
					t[i] += h.second * sin (h.first * x);
				}
			}
			top = std::max (top, fabs (t[i]));
		}
		for (int i = 0; i <= table; ++i) {
			_wave[w][i] = t[i % table] / top;
		}
	}
}

void
Engine::set_params (double const* p)
{
	std::copy (p, p + n_params, _p);
}

void
Engine::silence ()
{
	for (auto& v : _v) {
		v = Voice ();
	}
	_n_held = 0;
}

void
Engine::start (Voice& v, int key, double velocity, double from, int side)
{
	v          = Voice ();
	v.key      = key;
	v.side     = side;
	v.on       = true;
	v.held     = true;
	v.down     = true;
	v.velocity = velocity;
	v.glide    = from < 0 || _p[Glide] < .01 ? 0 : from - key;
	v.age      = ++_age;
	v.vol.stage = v.mod.stage = 1;
}

void
Engine::release (Voice& v)
{
	v.held = false;
	v.vol.stage = v.mod.stage = 3;
}

void
Engine::note_on (int key, double velocity)
{
	const int  sides = _p[Unison] > .5 ? 2 : 1, wanted = (int) (_p[Voices] + .5);
	const bool mono = wanted < 2;
	_strength[key & 127] = velocity;
	if (_n_held < max_held) {
		_held[_n_held++] = key;
	}
	if (mono) {
		bool any = false;
		if (wanted == 0) { /* legato: only its key changes */
			for (auto& v : _v) {
				if (v.on && v.held) {
					v.glide += _p[Glide] < .01 ? -v.glide : v.key - key;
					v.key = key;
					any   = true;
				}
			}
		}
		if (!any) {
			for (auto& v : _v) {
				v = Voice ();
			}
			for (int s = 0; s < sides; ++s) {
				start (_v[s], key, velocity, _last, sides == 2 ? s * 2 - 1 : 0);
			}
		}
	} else {
		for (int s = 0; s < sides; ++s) {
			int    sounding = 0;
			Voice *old = 0, *none = 0;
			for (auto& v : _v) {
				if (!v.on) {
					none = none ? none : &v;
					continue;
				}
				++sounding;
				/* first those that nobody holds */
				if (!old || (old->held && !v.held) || (old->held == v.held && v.age < old->age)) {
					old = &v;
				}
			}
			start (*(none && sounding < wanted * sides ? none : old), key, velocity, _last, sides == 2 ? s * 2 - 1 : 0);
		}
	}
	_last = key;
}

void
Engine::note_off (int key)
{
	for (int i = 0; i < _n_held; ++i) {
		if (_held[i] == key) {
			std::copy (_held + i + 1, _held + _n_held--, _held + i);
			break;
		}
	}
	if (_p[Voices] < 1.5 && _n_held) { /* back to the one that is still down */
		const int back = _held[_n_held - 1];
		for (auto& v : _v) {
			if (v.on && v.held && v.key == key) {
				v.glide += _p[Glide] < .01 ? -v.glide : v.key - back;
				v.key = back;
				_last = back;
			}
		}
		return;
	}
	for (auto& v : _v) {
		if (v.on && v.down && v.key == key) {
			v.down = false;
			if (!_pedal) {
				release (v);
			}
		}
	}
}

void
Engine::pedal (bool yes)
{
	_pedal = yes;
	if (!yes) {
		for (auto& v : _v) {
			if (v.on && v.held && !v.down) {
				release (v);
			}
		}
	}
}

/** semitones of the vibrato and of the envelope: up to three octaves */
static double
reach (double amount)
{
	return 36 * pow (fabs (amount), 2.7);
}

/** what is left of 20 dB after a sample */
static double
left_of (double ms, double rate)
{
	return ms < .01 ? 0 : exp (-2.302585 / (ms * .001 * rate));
}

void
Engine::run (float* left, float* right, uint32_t n)
{
	std::fill (left, left + n, 0.f);
	std::fill (right, right + n, 0.f);

	struct Times {
		double up, down, stay, out;
	};
	const auto times = [&] (int a) {
		const double ms = _p[a];
		return Times { ms < .01 ? 0 : exp (-2.397895 / (ms * .001 * _rate)), left_of (_p[a + 1], _rate), _p[a + 2], left_of (_p[a + 3], _rate) };
	};
	const Times  tv = times (VolAttack), tm = times (ModAttack);
	const auto   next = [] (Env& e, Times const& t) {
		switch (e.stage) {
			case 1:
				e.v = 1.1 + (e.v - 1.1) * t.up;
				if (e.v >= 1) {
					e.v     = 1;
					e.stage = 2;
				}
				break;
			case 2: e.v = t.stay + (e.v - t.stay) * t.down; break;
			case 3: e.v *= t.out; break;
		}
		return e.v;
	};
	const double glide = left_of (_p[Glide], _rate), glide_16 = pow (glide, 16);
	const double lfo_in = _p[LfoRate] / _rate, a = _p[LfoAmount], lfo_fm = a > 0 ? a * a : 0;
	const double vibrato = (a < 0 ? reach (-a) : 0) + reach (_p[TouchVibrato] * _touch);
	const double pitch = copysign (reach (_p[ModPitch]), _p[ModPitch]);
	const double base = _p[Transpose] + _p[Tune] / 100 + _bend * _p[Bend];
	const double cr = _p[CarrierHarmonic] + _p[CarrierFine], mr = _p[ModHarmonic] + _p[ModFine];
	const bool   two = _p[StereoDetune] > .01;
	const double wide = _p[StereoDetune], split = pow (2, wide / 2400), hz_more = wide * .07567;
	const double fm0 = _p[Fm] + _p[WheelFm] * _wheel;
	const double level = .3769 * pow (10, _p[MainLevel] / 20);
	const int    w = std::min<int> (n_waves - 2, _p[ModWave]);
	const float  wf = _p[ModWave] - w;
	float const *w0 = _wave[w], *w1 = _wave[w + 1];

	for (auto& v : _v) {
		if (!v.on) {
			continue;
		}
		const double strong = 1 - _p[Velocity] * (1 - v.velocity), g = level * strong * (v.side ? 4 / 3. : 1);
		const double away = v.side > 0 ? -.024 : v.side < 0 ? .0029 : 0;
		const auto   triangle = [] (double p) { return p < .5 ? 1 - 4 * p : 4 * p - 3; };
		/* its two pitches, in cycles for each sample: @p tri is the LFO, @p sag what the envelope gives */
		const auto   pitch_c = [&] (double tri, double slide) { return 440 / _rate * pow (2, (v.key - 69 + base + slide + away + vibrato * tri) / 12); };
		const auto   pitch_m = [&] (double c, double env) { return c * mr * (pitch ? pow (2, pitch * strong * (v.mod.stage == 1 ? std::max (0., env - _p[ModSustain]) : env - _p[ModSustain]) / 12) : 1); };
		double       tri = triangle (v.lfo), tri_to = tri, inc = pitch_c (tri, v.glide), inc_m = pitch_m (inc, v.mod.stage == 1 ? 1 : v.mod.v), by_c = 1, by_m = 1;
		if (v.age > 0 && v.p_m == 0 && v.vol.v == 0) { /* Logic starts a bit further than 0 */
			v.p_m = .25 * inc_m;
			v.p_s = .3 * inc;
			v.p_c[0] = v.p_c[1] = (_p[CarrierFixed] > .5 ? 32.703 / _rate : inc) * cr * .1;
		}
		for (uint32_t i = 0; i < n; ++i) {
			if (!(i & 15)) { /* the LFO goes in steps of 16 samples, as in Logic, and the rest without them */
				tri    = triangle (v.lfo);
				tri_to = triangle (turn (v.lfo + 16 * lfo_in));
				inc    = pitch_c (tri, v.glide);
				inc_m  = pitch_m (inc, v.mod.stage == 1 && _p[ModAttack] < 1 ? 1 : v.mod.v);
				if (v.glide || pitch) {
					Env e = v.mod;
					if (pitch) {
						for (int j = 0; j < 16; ++j) {
							next (e, tm);
						}
					}
					const double c = pitch_c (tri, v.glide * glide_16);
					by_c           = pow (c / inc, 1 / 16.);
					by_m           = mr > 0 ? pow (pitch_m (c, e.v) / inc_m, 1 / 16.) : 1;
				}
			} else {
				inc *= by_c;
				inc_m *= by_m;
			}
			v.lfo = turn (v.lfo + lfo_in);
			v.glide *= glide;
			const double ev = next (v.vol, tv), em = next (v.mod, tm);
			const double q  = fm0 + _p[ModFm] * em * strong + lfo_fm * (tri + (tri_to - tri) * (i & 15) / 16);
			v.p_m           = turn (v.p_m + inc_m);
			v.p_s           = turn (v.p_s + inc * .5);
			const double at = v.p_m * table;
			const int    k  = (int) at;
			const float  u = at - k, m = (w0[k] + (w0[k + 1] - w0[k]) * u) * (1 - wf) + (w1[k] + (w1[k + 1] - w1[k]) * u) * wf;
			const double push = 19.63495 * q * q * m, sub = _p[SubLevel] > 0 ? _p[SubLevel] * sin (2 * M_PI * v.p_s) : 0;
			double       l, r;
			if (two) {
				const double hz = inc * _rate;
				for (int s = 0; s < 2; ++s) {
					const double f = _p[CarrierFixed] > .5 ? 32.703 : hz;
					v.p_c[s]       = turn (v.p_c[s] + (s ? (f + hz_more) * split : (f - hz_more) / split) * cr / _rate);
				}
				l = 2 / 3. * sin (2 * M_PI * v.p_c[0] + push);
				r = 2 / 3. * sin (2 * M_PI * v.p_c[1] + push);
			} else {
				v.p_c[0] = v.p_c[1] = turn (v.p_c[0] + (_p[CarrierFixed] > .5 ? 32.703 / _rate : inc) * cr);
				l = r = sin (2 * M_PI * v.p_c[0] + push);
			}
			if (v.side <= 0) {
				left[i] += g * ev * (l + sub);
			}
			if (v.side >= 0) {
				right[i] += g * ev * (r + sub);
			}
		}
		if (v.vol.stage == 3 && v.vol.v < 1e-6) {
			v.on = false;
		}
	}
}

} // namespace EF
