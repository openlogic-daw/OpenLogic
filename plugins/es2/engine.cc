/*
 * OpenLogic - ES2: its sound
 *
 * Three oscillators, two filters and a matrix of ten. Its factory sound was
 * compared with Logic Pro 13, docs/es2.md. The digital waves are ours.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "engine.h"

namespace ES2 {

using FX::Biquad;
using FX::clamp;
using FX::db;
using FX::pi;

char const* const goal_names = "Off|Pitch123|Pitch 1|Pitch 2|Pitch 3|Detune|OscWaves|Osc1Wave|Osc2Wave|Osc3Wave|SineLevl|Osc1Levl|Osc2Levl|Osc3Levl|Cut 1+2|Cut1inv2|Cutoff 1|Cutoff 2|Reso 1|Reso 2|Drive|F2 FM|FltBlend|Amp|Pan|LFO1Rate";
char const* const from_names = "Off|LFO1|LFO2|Env1|Env2|Env3|Pad-X|Pad-Y|Kybd|Velo|Bender|ModWhl|Touch|Whl+To|RndN01|RndN02";
char const* const lfo_names  = "Triangle|Saw Down|Saw Up|Pulse Up|Pulse|Random|Smooth";
char const* const notes      = "32 bars|16 bars|8 bars|4 bars|2 bars|1/1|1/2|1/4|1/4 T|1/8|1/8 T|1/16|1/16 T|1/32";
static double const beats[]  = { 128, 64, 32, 16, 8, 4, 2, 1, 2 / 3., .5, 1 / 3., .25, 1 / 6., .125 };

static inline double
turn (double v)
{
	return v - floor (v);
}

Engine::Engine (double rate)
	: _p (0)
	, _rate (rate)
	, _mod (rate)
{
	for (auto& d : _dc) {
		d.set (Biquad::High, 18, .7, 0, rate);
	}
}

void
Engine::silence ()
{
	for (auto& v : _v) {
		v = Voice ();
	}
	_n_held = 0;
	_pedal  = false;
	_mod.clear ();
}

double
Engine::random ()
{
	_seed = _seed * 1664525u + 1013904223u;
	return (int32_t) _seed / 2147483648.;
}

void
Engine::start (Voice& v, int key, double velocity, double from, double side, bool fresh)
{
	const double phase[3] = { v.phase[0], v.phase[1], v.phase[2] };
	const int    begin    = (int) (_p[OscStart] + .5); /* free, soft (all at zero), hard (all at the top) */
	const Env    e1 = v.e1, e2 = v.e2, e3 = v.e3;
	const FX::Svf f1 = v.f1;
	const Ladder  f2 = v.f2;
	v = Voice ();
	if (!fresh) {
		v.e1 = e1;
		v.e2 = e2;
		v.e3 = e3;
	}
	if (!fresh || _p[FilterReset] < .5) {
		v.f1 = f1;
		v.f2 = f2;
	}
	for (int i = 0; i < 3; ++i) {
		v.phase[i] = begin == 0 ? phase[i] : begin == 1 ? 0 : .25;
	}
	v.on = v.down = true;
	v.key         = key;
	v.age         = ++_age;
	v.velocity    = velocity;
	v.side        = side;
	v.glide       = from < 0 || _p[Glide] < .5 ? 0 : from - key;
	v.away        = random () * .12 * _p[Analog];
	v.r1          = random ();
	v.r2          = random ();
	v.lfo         = _p[Lfo1Rate] > 0 ? 0 : 0;
	v.lfo_a       = random ();
	v.lfo_b       = random ();
	v.e1.stage = v.e2.stage = v.e3.stage = 1;
}

void
Engine::note_on (int key, double velocity)
{
	const int mode = (int) (_p[Mode] + .5), wide = _p[Unison] > .5 ? (mode ? std::max (2, std::min (8, (int) (_p[Voices] + .5))) : 2) : 1;
	if (_n_held < 32) {
		_held[_n_held++] = key;
	}
	if (mode) { /* one note: mono, or legato, that does not start again while keys are held */
		const bool tied = _n_held > 1;
		if (mode == 2 && tied) {
			for (auto& v : _v) {
				if (v.on && v.down) {
					v.glide = _p[Glide] < .5 ? 0 : v.glide + v.key - key;
					v.key   = key;
				}
			}
		} else {
			for (int i = 0; i < n_voices; ++i) {
				if (i < wide) {
					start (_v[i], key, velocity, tied || _last >= 0 ? _last : -1, wide > 1 ? 2. * i / (wide - 1) - 1 : 0, true);
				} else {
					_v[i].down = false;
				}
			}
		}
	} else {
		const int most = std::min<int> (n_voices, std::max (1, (int) (_p[Voices] + .5)) * wide);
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
			start (none && n < most ? *none : *old, key, velocity, _last, wide > 1 ? 2. * i / (wide - 1) - 1 : 0, true);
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
	if (_p[Mode] > .5 && _n_held) { /* back to the one that is still down */
		const int back = _held[_n_held - 1];
		for (auto& v : _v) {
			if (v.on && v.down && v.key == key) {
				v.glide = _p[Glide] < .5 ? 0 : v.glide + v.key - back;
				v.key   = back;
				_last   = back;
			}
		}
		return;
	}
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
Engine::Ladder::run (double x, double g, double k, int tap)
{
	/* four poles without delay; what comes back is rounded */
	const double G = g / (1 + g), h = 1 / (1 + g), S = h * (G * G * G * s[0] + G * G * s[1] + G * s[2] + s[3]);
	double       u = (x * (1 + .5 * k) - k * S) / (1 + k * G * G * G * G), y[4];
	u              = FX::soft (u * .6) / .6;
	for (int i = 0; i < 4; ++i) {
		const double v = (u - s[i]) * G;
		y[i]           = v + s[i];
		s[i]           = y[i] + v;
		u              = y[i];
	}
	return y[tap];
}

double
Engine::wave (int osc, int kind, double shape, double phase, double inc) const
{
	switch (kind) {
		case Sine: return sin (2 * pi * phase);
		case Triangle: return 1 - 4 * fabs (turn (phase + .25) - .5);
		case Saw: return LogicDSP::saw (phase, inc);
		case Square: return LogicDSP::pulse (phase, inc);
		case Pulse: return LogicDSP::pulse (phase, inc, .5 - .48 * shape) + .96 * shape;
		case Special1: case Special2: case Special3: return 0; /* made where the other oscillators are known */
	}
	(void) osc;
	return _digi.at (kind - Digi + shape, phase, inc);
}

double
Engine::lfo_value (int kind, double p, double& a, double& b)
{
	switch (kind) {
		case 0: return 1 - 4 * fabs (turn (p + .25) - .5);
		case 1: return 1 - 2 * p;
		case 2: return 2 * p - 1;
		case 3: return p < .5 ? 1 : 0;
		case 4: return p < .5 ? 1 : -1;
		case 5: return a;
		default: return a + (b - a) * (.5 - .5 * cos (pi * p));
	}
}

void
Engine::voice (Voice& v, float* left, float* right, uint32_t n)
{
	double const* p  = _p;
	const double  dt = n / _rate;
	/* ---- envelopes: up in a line, 20 dB in the time of the rest ---- */
	const bool   open = v.down || v.kept;
	const auto   next = [&] (Env& e, double a, double d, double s, double t, double r, double vel) {
		a = a * (vel > 0 ? 1 - vel * v.velocity * .9 : 1) * pow (4, p[MacroAttack]);
		d *= pow (4, p[MacroDecay]);
		r *= pow (4, p[MacroRelease]);
		s = clamp (s + p[MacroSustain], 0, 1);
		if (!open && e.stage < 4) {
			e.stage = 4;
		}
		switch (e.stage) {
			case 1:
				e.v += a < .5 ? 1 : 1000 * dt / a;
				if (e.v >= 1) {
					e.v     = 1;
					e.stage = 2;
				}
				break;
			case 2: {
				e.v = s + (e.v - s) * exp (-2302.585 * dt / std::max (1., d));
				if (e.v - s < .003) {
					e.stage = 3;
				}
				break;
			}
			case 3: /* the sustain may fall or rise */
				if (t < 0) {
					e.v *= exp (-dt / (.05 + 10 * pow (1 + t, 2)));
				} else if (t > 0) {
					e.v += (1 - e.v) * (1 - exp (-dt / (.05 + 10 * pow (1 - t, 2))));
				}
				break;
			case 4: e.v *= exp (-2302.585 * dt / std::max (3., r)); break;
		}
	};
	next (v.e1, p[E1Attack], p[E1Decay], 0, 0, p[E1Decay], p[E1Vel]);
	next (v.e2, p[E2Attack], p[E2Decay], p[E2Sustain], p[E2Time], p[E2Release], 0);
	next (v.e3, p[E3Attack], p[E3Decay], p[E3Sustain], p[E3Time], p[E3Release], 0);
	v.since += dt;

	/* ---- what comes from each source, and the matrix ---- */
	double from[n_froms];
	const double eg = p[Lfo1Eg], grown = eg > .01 ? clamp (v.since / (5 * eg * eg), 0, 1) : eg < -.01 ? exp (-v.since / (5 * eg * eg)) : 1;
	from[F_None]    = 1;
	from[F_Lfo1]    = grown * lfo_value ((int) (p[Lfo1Wave] + .5), v.lfo, v.lfo_a, v.lfo_b);
	from[F_Lfo2]    = _lfo2_v;
	from[F_Env1]    = v.e1.v * (1 - .5 * p[E1Vel] * (1 - v.velocity));
	from[F_Env2]    = v.e2.v * (1 - p[E2Vel] * (1 - v.velocity));
	from[F_Env3]    = v.e3.v * (1 - p[E3Vel] * (1 - v.velocity));
	from[F_PadX]    = p[SquareX];
	from[F_PadY]    = p[SquareY];
	from[F_Kybd]    = (v.key + v.glide - 60) / 60;
	from[F_Velo]    = v.velocity;
	from[F_Bender]  = _bend;
	from[F_ModWhl]  = _wheel;
	from[F_Touch]   = _touch;
	from[F_WhlTouch] = std::min (1., _wheel + _touch);
	from[F_Random1] = v.r1;
	from[F_Random2] = v.r2;
	double to[n_goals] = {};
	for (int i = 0; i < n_routes; ++i) {
		double const* q = p + Routes + i * route_size;
		const int     g = (int) (q[Target] + .5), s = (int) (q[Source] + .5), w = (int) (q[Via] + .5);
		if (!g || !s || q[Off] > .5) {
			continue;
		}
		/* without a via it is all of it; with one, between the two marks */
		double a = q[High];
		if (w) {
			const double u = from[w];
			a              = q[Low] + (q[High] - q[Low]) * (q[Inverse] > .5 ? 1 - u : u);
		}
		to[g] += a * from[s] * pow (2, 2 * p[MacroMod]);
	}
	v.lfo += p[Lfo1Rate] * pow (8, to[G_Lfo1Rate]) * dt;
	if (v.lfo >= 1) {
		v.lfo   = turn (v.lfo);
		v.lfo_a = v.lfo_b;
		v.lfo_b = random ();
	}

	/* ---- pitch ---- */
	const double bend = _bend * (_bend < 0 && p[BendDown] > .5 ? p[BendDown] - 1 : p[BendUp]);
	const double wide = v.side * .01 * (6 + 18 * p[Analog]);
	const auto   deep = [] (double x) { return 36 * x * fabs (x); }; /* little by little near the middle */
	const double key  = v.key + v.glide + p[Tune] / 100 + bend + v.away + wide;
	const double cbd  = p[Cbd] * (v.key - 60) / 60.; /* the higher, the less apart */
	double       inc[3];
	for (int i = 0; i < 3; ++i) {
		const double cents = p[Osc1 + 5 * i + 1] * (1 - .7 * clamp (cbd, -1, 1)) * (1 + to[G_Detune] + 3 * p[MacroDetune]);
		const double drift = .02 * p[Analog] * (i - 1) * v.r1;
		inc[i]             = std::min (.45, 440 * pow (2, (key - 69 + p[Osc1 + 5 * i] + cents / 100 + drift + deep (to[G_Pitch123]) + deep (to[G_Pitch1 + i])) / 12) / (2 * _rate));
	}
	v.glide *= exp (-2302.585 * dt / std::max (1., p[Glide]));
	if (fabs (v.glide) < 1e-3) {
		v.glide = 0;
	}
	/* ---- the triangle: each corner is one of them ---- */
	const double x = p[MixX], y = p[MixY]; /* 2 at the left, 1 above and 3 below at the right */
	double       level[3] = { clamp (.5 * x + (y - .5) * 1, 0, 1), clamp (1 - x, 0, 1), clamp (.5 * x - (y - .5) * 1, 0, 1) }, shape[3];
	for (int i = 0; i < 3; ++i) {
		level[i] = p[Osc1 + 5 * i + 4] > .5 ? clamp (level[i] * 1.7 + to[G_Osc1Level + i], 0, 1.7) : 0;
		shape[i] = clamp (p[Osc1 + 5 * i + 3] + p[MacroWave] + to[G_OscWaves] + to[G_Osc1Wave + i], 0, i || (int) (p[Osc1 + 2] + .5) != Special1 ? 1 : 2);
	}
	const int kind[3] = { (int) (p[Osc1 + 2] + .5), (int) (p[Osc2 + 2] + .5), (int) (p[Osc3 + 2] + .5) };

	/* ---- filters ---- */
	const auto   hz = [&] (double u) { return std::min (.45 * _rate, 20 * pow (1000, clamp (u, 0, 1.05))); };
	const double c1 = p[Cut1] + p[MacroCutoff] + to[G_Cut12] + to[G_Cut1Inv2] + to[G_Cut1], c2 = p[Cut2] + p[MacroCutoff] + to[G_Cut12] - to[G_Cut1Inv2] + to[G_Cut2];
	const double t1 = tan (pi * hz (c1) / (2 * _rate)), r1 = clamp (p[Res1] + p[MacroReso] + to[G_Res1], 0, 1), k1 = 2 - 1.985 * pow (r1, .7);
	const double r2 = clamp (p[Res2] + p[MacroReso] + to[G_Res2], 0, 1), k2 = 4.2 * r2, f2 = hz (c2);
	const double blend = clamp (p[Blend] + to[G_Blend], -1, 1), fm = clamp (p[Fm2] + to[G_Fm], 0, 1), drive = 1 + 9 * clamp (p[Drive] + to[G_Drive], 0, 1);
	const int    type = (int) (p[Kind1] + .5), slope = (int) (p[Kind2] + .5), tap = slope == 0 ? 1 : slope == 1 ? 2 : 3;
	const bool   series = p[Series] > .5;
	const double fat = slope == 3 ? 1 + .5 * k2 : 1, w1 = .5 - .5 * blend, w2 = .5 + .5 * blend;
	const double sine = clamp (p[SineLevel] + to[G_SineLevel], 0, 1), sine_inc = inc[0] * 2;

	const double pan = clamp (to[G_Pan] + (p[Unison] > .5 ? v.side * .7 : 0), -1, 1), amp = std::max (0., from[F_Env3] * (1 + to[G_Amp]));
	const double gl = amp * std::min (1., 1 - pan), gr = amp * std::min (1., 1 + pan);
	if (v.gl < 0) {
		v.gl = v.gr = 0;
	}
	double t2 = tan (pi * f2 / (2 * _rate));
	for (uint32_t i = 0; i < n; ++i) {
		double two[2];
		for (int s = 0; s < 2; ++s) {
			double o[3];
			v.phase[0] += inc[0];
			const bool wrap = v.phase[0] >= 1;
			v.phase[0]      = turn (v.phase[0]);
			o[0]            = kind[0] == Special1 ? sin (2 * pi * v.phase[0] + 8 * shape[0] * v.was) : wave (0, kind[0], shape[0], v.phase[0], inc[0]);
			for (int q = 1; q < 3; ++q) {
				const bool synced = kind[q] == Special1 || kind[q] == Special2;
				v.phase[q]        = turn (v.phase[q] + inc[q]);
				if (synced && wrap) {
					v.phase[q] = turn (v.phase[0] / inc[0] * inc[q]);
				}
				o[q] = kind[q] == Special1 ? LogicDSP::pulse (v.phase[q], inc[q]) : kind[q] == Special2 ? LogicDSP::saw (v.phase[q], inc[q]) : kind[q] == Special3 ? (q == 1 ? LogicDSP::pulse (v.phase[1], inc[1]) * o[0] : random ()) : wave (q, kind[q], shape[q], v.phase[q], inc[q]);
			}
			v.was          = o[1]; /* the second moves the first */
			const double m = (o[0] * level[0] + o[1] * level[1] + o[2] * level[2]) * .3;
			double       a = FX::soft (m * drive) / pow (drive, .6), b;
			v.f1.run (a, t1, k1);
			switch (type) {
				case 0: a = v.f1.low; break;
				case 1: a = v.f1.high; break;
				case 2: a = a + v.f1.band * (1 + 3 * r1); break;
				case 3: a = v.f1.low + v.f1.high; break;
				default: a = v.f1.band * std::max (.4, k1); break;
			}
			if (fm > 0) {
				t2 = tan (pi * clamp (f2 * (1 + fm * fm * 4 * sin (2 * pi * v.phase[0])), 20, .9 * _rate) / (2 * _rate));
			}
			b      = v.f2.run (series ? a * w1 * 2 + m * std::max (0., blend) * 1. : m, t2, k2, tap) * fat;
			two[s] = series ? b * (1 - std::max (0., -blend)) + a * std::max (0., -blend) : a * w1 + b * w2;
		}
		double z = v.half (two[0], two[1]) * 2;
		if (sine > 0) {
			v.sine = turn (v.sine + sine_inc);
			z += .5 * sine * sin (2 * pi * v.sine);
		}
		const double u = (i + 1.) / n;
		left[i] += z * (v.gl + (gl - v.gl) * u);
		right[i] += z * (v.gr + (gr - v.gr) * u);
	}
	v.gl = gl;
	v.gr = gr;
	if (v.e3.stage == 4 && v.e3.v < 1e-5) {
		v.on = false;
	}
}

void
Engine::run (float* left, float* right, uint32_t n)
{
	double const* p = _p;
	std::fill (left, left + n, 0.f);
	std::fill (right, right + n, 0.f);
	const double hz2 = p[Lfo2Sync] > .5 ? _tempo / 60 / beats[std::max (0, std::min (13, (int) (p[Lfo2Note] + .5)))] : p[Lfo2Rate];
	for (uint32_t i = 0; i < n; i += block) {
		const uint32_t m = std::min<uint32_t> (block, n - i);
		_lfo2 += hz2 * m / _rate;
		if (_lfo2 >= 1) {
			_lfo2   = turn (_lfo2);
			_lfo2_a = _lfo2_b;
			_lfo2_b = random ();
		}
		_lfo2_v = lfo_value ((int) (p[Lfo2Wave] + .5), _lfo2, _lfo2_a, _lfo2_b);
		for (auto& v : _v) {
			if (v.on) {
				voice (v, left + i, right + i, m);
			} else {
				for (double& q : v.phase) {
					q = turn (q + .137);
				}
			}
		}
	}
	const double g = db (p[Volume] + 12 * p[MacroVolume]) * .54, dist = p[Dist], push = 1 + 24 * dist * dist, much = p[FxIntensity] / 100;
	const int    turned = (int) (p[FxKind] + .5);
	for (auto& t : _tone) {
		t.set (Biquad::Low, 300 * pow (60, p[DistTone]), .7, 0, _rate);
	}
	for (uint32_t i = 0; i < n; ++i) {
		double x[2] = { _dc[0](left[i]), _dc[1](right[i]) };
		if (dist > .005) {
			for (int s = 0; s < 2; ++s) {
				const double y = x[s] * push;
				x[s] += (_tone[s](p[DistKind] < .5 ? FX::soft (y * 1.3) : clamp (y * 1.8, -.7, .7)) / pow (push, .45) - x[s]) * std::min (1., dist * 3);
			}
		}
		if (much > .005) {
			turned == 0 ? _mod.chorus (x[0], x[1], p[FxSpeed], much) : turned == 1 ? _mod.flanger (x[0], x[1], p[FxSpeed], much) : _mod.phaser (x[0], x[1], p[FxSpeed], much, .5, .25);
		}
		left[i]  = x[0] * g;
		right[i] = x[1] * g;
	}
}

} // namespace ES2
