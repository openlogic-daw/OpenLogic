/*
 * OpenLogic - EVOC 20 PolySynth: its sound
 *
 * A synth that goes through some bands, each as loud as the same band of
 * what comes by the side chain.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "engine.h"

namespace EV {

using FX::Biquad;
using FX::clamp;
using FX::pi;

static double const beats[] = { 128, 64, 32, 16, 8, 4, 2, 1, 2 / 3., .5, 1 / 3., .25, 1 / 6., .125 };

static const double defaults[n_params] = { 0, 16, 0, 0, 0, 0, 12, .15, 1, 0, 0, 0, .5, 0, 0, .9, 0, 900, 900, 0, 0, 0, 5, 1, 3, 40, 0, 10, 80, 8000, 0, 0, 1, 0, .5, 0, 1, 1, 0, 0, 0, 0, .99, 7, 0, .85, 0, .3, 1, 2, 0, .8 };

Engine::Engine (double rate)
	: _p (defaults)
	, _rate (rate)
	, _line (rate * .04)
{
	_dc.set (Biquad::High, 20, .7, 0, rate);
	_hiss.set (Biquad::High, 4500, .7, 0, rate);
	_body.set (Biquad::Low, 1200, .7, 0, rate);
}

void
Engine::silence ()
{
	for (auto& v : _v) {
		v = Voice ();
	}
	for (auto& b : _b) {
		b.e = 0;
		for (int i = 0; i < 2; ++i) {
			b.in[i].reset ();
			b.out[0][i].reset ();
			b.out[1][i].reset ();
		}
	}
	_line.clear ();
	_pedal = false;
}

double
Engine::random ()
{
	_seed = _seed * 1664525u + 1013904223u;
	return (int32_t) _seed / 2147483648.;
}

void
Engine::start (Voice& v, int key, double from, double side)
{
	const double p1 = v.p1, p2 = v.p2, env = v.on ? v.env : 0;
	v       = Voice ();
	v.p1    = p1;
	v.p2    = p2;
	v.env   = env;
	v.on = v.down = true;
	v.key   = key;
	v.age   = ++_age;
	v.side  = side;
	v.glide = from < 0 || _p[Glide] < .5 ? 0 : from - key;
	v.away  = random () * .15 * _p[Analog];
}

void
Engine::note_on (int key, double)
{
	const int mode = (int) (_p[Mode] + .5), wide = _p[Unison] > .5 ? 2 : 1;
	if (mode) {
		bool tied = false;
		for (auto& v : _v) {
			tied = tied || (v.on && v.down);
		}
		for (int i = 0; i < n_voices; ++i) {
			if (i >= wide) {
				_v[i].down = false;
			} else if (mode == 2 && tied) {
				_v[i].glide = _p[Glide] < .5 ? 0 : _v[i].glide + _v[i].key - key;
				_v[i].key   = key;
			} else {
				start (_v[i], key, _last, wide > 1 ? 2 * i - 1 : 0);
			}
		}
	} else {
		const int most = std::min<int> (n_voices, (int) (_p[Voices] + .5) * wide);
		for (int i = 0; i < wide; ++i) {
			int    n = 0;
			Voice *old = 0, *none = 0;
			for (auto& v : _v) {
				if (!v.on) {
					none = none ? none : &v;
					continue;
				}
				++n;
				const bool a = v.down || v.kept, b = old && (old->down || old->kept);
				if (!old || (b && !a) || (a == b && v.age < old->age)) {
					old = &v;
				}
			}
			start (none && n < most ? *none : *old, key, _last, wide > 1 ? 2 * i - 1 : 0);
		}
	}
	_last = key;
}

void
Engine::note_off (int key)
{
	for (auto& v : _v) {
		if (v.on && v.down && v.key == key) {
			v.down = false;
			v.kept = _pedal;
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

double
Engine::lfo (int wave, double p) const
{
	switch (wave) {
		case 0: return 1 - 4 * fabs (p + .25 - floor (p + .25) - .5);
		case 1: return 1 - 2 * p;
		case 2: return 2 * p - 1;
		case 3: return p < .5 ? 1 : 0;
		case 4: return p < .5 ? 1 : -1;
		default: return 0;
	}
}

void
Engine::run (float* left, float* right, uint32_t n)
{
	double const* p = _p;
	const int     bands = std::max (5, std::min<int> (max_bands, p[Bands] + .5)), osc = (int) (p[OscMode] + .5), signal = (int) (p[Signal] + .5), uv = (int) (p[UvMode] + .5);
	const bool    side = p[Input] > .5 && _hear_l;
	const auto    speed = [&] (int sync, int rate, int note) { return p[sync] > .5 ? _tempo / 60 / beats[std::max (0, std::min (13, (int) (p[note] + .5)))] : p[rate]; };
	const double  hz_p = speed (PitchSync, PitchRate, PitchNote), hz_s = speed (ShiftSync, ShiftRate, ShiftNote);
	const double  level = FX::db (p[Level]), bend = _bend * p[BendRange], up = exp (-1 / (std::max (.2, p[SideAttack]) * .001 * _rate)), down = exp (-1 / (std::max (1., p[SideRelease]) * .001 * _rate));
	const double  octave = 12 * (p[Octave] - 1);
	/* the bands of what is heard only change with their knobs */
	const double  now[8] = { (double) bands, p[LowHz], p[HighHz], p[Lowest], p[Highest], 0, 0, 0 };
	const double  ratio = pow (p[HighHz] / p[LowHz], 1. / bands), q = 1.1 * sqrt (ratio) / (ratio - 1);
	if (!std::equal (now, now + 8, _tuned)) {
		std::copy (now, now + 8, _tuned);
		for (int i = 0; i < bands; ++i) {
			const double f = p[LowHz] * pow (ratio, i + .5);
			for (auto& b : _b[i].in) {
				b.set (i == 0 && p[Lowest] > .5 ? Biquad::Low : i == bands - 1 && p[Highest] > .5 ? Biquad::High : Biquad::Band, f, i == 0 && p[Lowest] > .5 ? .7 : i == bands - 1 && p[Highest] > .5 ? .7 : q, 0, _rate);
			}
		}
	}

	for (uint32_t from = 0; from < n; from += block) {
		const uint32_t m = std::min<uint32_t> (block, n - from);
		const double   dt = m / _rate;
		_lp += hz_p * dt;
		if (_lp >= 1) {
			_lp -= floor (_lp);
			_held_random[0] = random ();
		}
		_ls += hz_s * dt;
		if (_ls >= 1) {
			_ls -= floor (_ls);
			_held_random[1] = random ();
		}
		const int    wp = (int) (p[PitchWave] + .5), ws = (int) (p[ShiftWave] + .5);
		const double sway = (wp == 5 ? _held_random[0] : lfo (wp, _lp)) * p[PitchInt] * p[PitchInt] * 12 * _wheel;
		const double move = clamp (p[Shift] + (ws == 5 ? _held_random[1] : lfo (ws, _ls)) * p[ShiftInt], -1, 1);

		/* ---- the synth ---- */
		double syn[block] = {}, hiss[block];
		for (uint32_t i = 0; i < m; ++i) { /* white in the middle of its way, blue at its end */
			const double w = random (), d = w - _dark;
			_dark          = w;
			hiss[i]        = w * (1 - p[NoiseColor]) + d * p[NoiseColor];
		}
		for (auto& v : _v) {
			if (!v.on) {
				v.p1 += .137;
				v.p1 -= floor (v.p1);
				continue;
			}
			if (v.down || v.kept) {
				v.env += (1.05 - v.env) * (1 - exp (-3 * dt / std::max (.002, p[Attack] / 1000)));
				v.env = std::min (1., v.env);
			} else {
				v.env *= exp (-1.151293 * dt / std::max (.004, p[Release] / 1000));
				if (v.env < 2e-3) {
					v.on = false;
				}
			}
			const double key = v.key + v.glide + bend + p[Tune] / 100 + v.away + .08 * v.side + octave + sway;
			v.glide *= exp (-2302.585 * dt / std::max (1., p[Glide]));
			const double inc = std::min (.45, 440 * pow (2, (key - 69) / 12) / _rate), other = std::min (.45, osc ? inc * pow (2, (p[Semi] + p[Cents] / 100) / 12) : inc * (p[RatioC] + p[RatioF]));
			const double f = std::min (.45 * _rate, 20 * pow (1000, clamp (p[Cutoff] + .1 * (v.key - 60) / 12 * .5, 0, 1))), g = tan (pi * f / _rate), k = 2 - 1.95 * p[Resonance];
			const double index = .8 * p[FmInt] * p[FmInt] * 6, a = v.env * v.env * .12;
			const int    w1 = (int) (p[Wave1] + .5), w2 = (int) (p[Wave2] + .5);
			const auto   wave = [&] (int w, double ph, double in) { return w == 0 ? LogicDSP::saw (ph, in) : w == 1 ? LogicDSP::pulse (ph, in) : w == 2 ? LogicDSP::pulse (ph, in, .2) + .6 : _digi.at (w - 3, ph, in); };
			for (uint32_t i = 0; i < m; ++i) {
				v.p1 += inc;
				v.p1 -= floor (v.p1);
				v.p2 += other;
				v.p2 -= floor (v.p2);
				double x;
				if (osc) {
					x = wave (w1, v.p1, inc) * (1 - p[Balance]) + wave (w2, v.p2, other) * p[Balance];
				} else { /* the second, a sine, moves the first */
					const double t = v.p1 + index * sin (2 * pi * v.p2) / (2 * pi);
					x              = wave (w1, t - floor (t), inc);
				}
				x += hiss[i] * p[NoiseLevel];
				v.f.run (x, g, k);
				syn[i] += v.f.low * a;
			}
		}

		/* ---- the bands ---- */
		const double mid = .5 * bands;
		if (signal == 0) {
			const double qs = q * pow (6, p[BandReso] - .35);
			for (int i = 0; i < bands; ++i) {
				const double at = mid + (i + .5 - mid) * p[Stretch] + move * bands * .5, f = clamp (p[LowHz] * pow (ratio, at), 30, .45 * _rate);
				for (int s = 0; s < 2; ++s) {
					for (auto& b : _b[i].out[s]) {
						b.set (Biquad::Band, f, qs, 0, _rate);
					}
				}
			}
		}
		for (uint32_t i = 0; i < m; ++i) {
			const uint32_t j = from + i;
			const double   ana = side ? .5 * (_hear_l[j] + _hear_r[j]) : p[Input] > .5 ? 0 : syn[i];
			double         l = 0, r = 0;
			if (signal == 0) {
				/* s, f and t have no note: there the noise is heard */
				const double hs = fabs (_hiss (ana)), bo = fabs (_body (ana));
				_hiss_e += (hs - _hiss_e) * .003;
				_body_e += (bo - _body_e) * .003;
				const double is = uv && _hiss_e > _body_e * (1.6 - 1.5 * p[Sensitivity]) + 1e-5 ? 1 : 0;
				_voiced += (is - _voiced) * .004;
				double x = syn[i];
				if (uv) {
					const double noise = hiss[i] * p[UvLevel] * .8;
					x = uv == 1 ? x * (1 - _voiced) + noise * _voiced : uv == 2 ? x + noise * _voiced : x * (1 - _voiced) + (noise + ana * p[UvLevel] * 4) * _voiced;
				}
				for (int b = 0; b < bands; ++b) {
					Band&        o = _b[b];
					const double e = fabs (o.in[1](o.in[0](ana)));
					if (p[Freeze] < .5) {
						o.e = e + (o.e - e) * (e > o.e ? up : down);
					}
					const double y = o.out[0][1](o.out[0][0](x)) * o.e * 60, w = p[Width] * (b & 1 ? 1 : -1);
					l += y * (1 - w);
					r += y * (1 + w);
				}
				l = FX::soft (l * .5) * 1.4;
				r = FX::soft (r * .5) * 1.4;
			} else {
				l = r = signal == 1 ? syn[i] : ana;
			}
			/* ---- ensemble ---- */
			if (p[Ensemble] > .5) {
				_line.push (.5 * (l + r));
				_sweep += (p[Ensemble] > 1.5 ? 1.1 : .55) / _rate;
				_sweep -= floor (_sweep);
				const double reach = p[Ensemble] > 1.5 ? 2.6 : 1.8;
				double       wet[2] = {};
				for (int t = 0; t < 3; ++t) {
					const double d = _line ((6 + reach * FX::tri (_sweep + t / 3.) + .35 * sin (2 * pi * (_sweep * 6 + t / 3.))) * .001 * _rate);
					wet[0] += d * (t == 0 ? 1 : t == 1 ? .5 : .1);
					wet[1] += d * (t == 0 ? .1 : t == 1 ? .5 : 1);
				}
				l = .4 * l + .55 * wet[0];
				r = .4 * r + .55 * wet[1];
			}
			left[j]  = l * level;
			right[j] = r * level;
		}
	}
	for (int i = 0; i < 8; ++i) { /* some of the bands, in steps, for the window */
		_shown[i] = floor (std::min (1., pow (_b[i * bands / 8].e * 8, .5)) * 40) / 40;
	}
	_hear_l = _hear_r = 0;
}

} // namespace EV
