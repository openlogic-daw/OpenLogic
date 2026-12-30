/*
 * OpenLogic - the sound of ES P
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "engine.h"

namespace ESP {

static const double pi = 3.14159265358979323846;

static double
clamp (double v, double lo, double hi)
{
	return std::max (lo, std::min (hi, v));
}

/** the sum of the oscillators is rounded before the filter, and so more of them are not that much louder */
static double
mixed (double x)
{
	const double top = .368;
	x                = clamp (x / top, -1.5, 1.5);
	return top * (x - 4 * x * x * x / 27);
}

static const double defaults[n_params] = { 0, 0, 0, 28, 32, 100, 0, 22.047, 33.07, 3, 76, 100, 0, 1, 0, 568, 0, 40.3, 36, 0, 0, .02, 0, 12, 0, 0 };

Engine::Engine (double rate)
	: _p (defaults)
	, _rate (rate)
	, _bend (0)
	, _lfo (0)
	, _pedal (false)
	, _clock (0)
	, _seed (22222)
	, _line ((size_t) (rate * .05) + 4)
	, _at (0)
	, _sweep (0)
	, _hp_x (0)
	, _hp_y (0)
{
}

void
Engine::silence ()
{
	for (auto& v : _v) {
		v.on = false;
	}
	_pedal = false;
	_half.reset ();
	_hp_x = _hp_y = 0;
	std::fill (_line.begin (), _line.end (), 0.f);
}

double
Engine::noise ()
{
	_seed = _seed * 1664525u + 1013904223u;
	return (int32_t) _seed / 2147483648.;
}

void
Engine::note_on (int key, double velocity)
{
	/* a free one, or the oldest of those that have been released, or the oldest */
	Voice* v = &_v[0];
	for (auto& w : _v) {
		const int a = !w.on ? 2 : !w.held && !w.kept, b = !v->on ? 2 : !v->held && !v->kept;
		if (a > b || (a == b && w.age < v->age)) {
			v = &w;
		}
	}
	const double was = v->on ? v->was : 0;
	double       phase[4];
	std::copy (v->phase, v->phase + 4, phase);
	*v = Voice ();
	std::copy (phase, phase + 4, v->phase); /* they never stop */
	v->was      = was;
	v->on       = true;
	v->held     = true;
	v->key      = key;
	v->velocity = velocity;
	v->age      = ++_clock;
}

void
Engine::note_off (int key)
{
	for (auto& v : _v) {
		if (v.on && v.held && v.key == key) {
			v.held = false;
			v.kept = _pedal;
			if (!v.kept) {
				v.stage = Fade;
			}
		}
	}
}

void
Engine::pedal (bool yn)
{
	_pedal = yn;
	for (auto& v : _v) {
		if (!yn && v.on && v.kept) {
			v.kept  = false;
			v.stage = Fade;
		}
	}
}

/** adds to @p two, at twice the rate; @p n is of the sound */
void
Engine::voice (Voice& v, double* two, uint32_t n)
{
	const double dt = n / _rate, sustain = _p[Sustain] / 100;

	/* the attack goes for twice as much and is cut half way; the others are nine tenths of the way after their time */
	const auto part = [&] (double ms) { return 1 - exp (-2.302585 * dt / std::max (.002, ms / 1000)); };
	if (v.stage == Rise) {
		v.env += _p[Attack] > 0 ? (2 - v.env) * (1 - exp (-.693147 * dt / (_p[Attack] / 1000))) : 1;
		if (v.env >= 1) {
			v.env   = 1;
			v.stage = Fall;
		}
	} else if (v.stage == Fall) {
		v.env += (sustain - v.env) * part (_p[Decay]);
	} else {
		v.env -= v.env * part (_p[Release]);
	}
	/* in Gate the loudness is all or nothing, and the envelope is only of the filter */
	const bool open = v.held || v.kept;
	v.gate          = open ? 1 : v.gate * exp (-dt / .0025);
	const double soft_by = 1 - _p[VolumeVel] / 100, by_force = 1 - (1 - soft_by * soft_by) * (1 - v.velocity * v.velocity);
	const double loud     = (_p[VcaMode] > .5 ? v.env : v.gate) * by_force;

	const double lfo = fabs (4 * _lfo - 2) - 1, side = _p[VibWah] / 100; /* a triangle, that starts above */
	const double down = _p[BendDown] > .5 ? _p[BendDown] - 1 : _p[BendUp]; /* the first one is Linked */
	const double bend = _bend * (_bend > 0 ? _p[BendUp] : down);
	const double key  = v.key + bend + 12 - 12 * _p[Octave] + _p[Tune] / 100;
	/* the vibrato moves the frequency, and not the notes, the same up and down; a little of it is finer */
	const double hz   = 440 * pow (2, (key - 69) / 12) * (1 + .8 * std::max (0., -side) * std::max (0., -side) * lfo);
	const double inc  = clamp (hz / (2 * _rate), 0, .45);

	const double c = _p[Cutoff] / 100 + _p[FilterDepth] / 100 * v.env * (1 - _p[FilterVel] / 100 * (1 - v.velocity))
	               + _p[Keytrack] / 3 * (v.key + bend - 64) / 12 / 9.966 + .5 * std::max (0., side) * lfo;
	v.filter.set (LogicDSP::LP24Lush, c, .96 * _p[Resonance] / 100, 0, 2 * _rate, false);
	v.filter.set_loop (.96 - .92 * clamp (_p[Resonance] / 100 - .5, 0, .5), 0, 50); /* what comes in is rounded before, see mixed () */
	/* it takes a bit when it is all open */
	const double open_loss = pow (10, -1.8 / 20 * pow (clamp ((c - .75) / .25, 0, 1), 2));

	const double tri = _p[Triangle] / 100, sawt = _p[Sawtooth] / 100, sq = _p[Square] / 100, s1 = _p[Sub1] / 100, s2 = _p[Sub2] / 100, ns = _p[NoiseLevel] / 100;
	const double to = loud * 1.29 * open_loss;
	const uint32_t m = 2 * n;
	for (uint32_t i = 0; i < m; ++i) {
		/* all of them fall together, and one is counted from the other */
		double* p = v.phase;
		p[2] += inc / 4;
		p[2] -= floor (p[2]);
		p[1] = 2 * p[2] - floor (2 * p[2]);
		p[0] = 4 * p[2] - floor (4 * p[2]);
		double x = 0;
		if (tri > 0) {
			x += tri * (.215 * (4 * fabs (p[0] - .5) - 1) + .045 * cos (2 * pi * p[0]));
		}
		if (sawt > 0) {
			x += sawt * .28 * LogicDSP::saw (p[0], inc);
		}
		if (sq > 0) {
			x -= sq * .275 * LogicDSP::pulse (p[0], inc);
		}
		if (s1 > 0) {
			x -= s1 * .275 * LogicDSP::pulse (p[1], inc / 2);
		}
		if (s2 > 0) {
			x -= s2 * .262 * LogicDSP::pulse (p[2], inc / 4);
		}
		if (ns > 0) {
			x += ns * .41 * noise ();
		}
		two[i] += v.filter.process (mixed (x)) * (v.was + (to - v.was) * (i + 1.) / m);
	}
	v.was = to;
	if (!open && to < 1e-5) {
		v.on = false;
	}
}

void
Engine::block_of (float* mono, uint32_t n)
{
	double two[2 * block] = {};
	for (auto& v : _v) {
		if (v.on) {
			voice (v, two, n);
		}
	}
	const double d = _p[Overdrive] / 100, gain = pow (9.04, d), wet = clamp (d * 5, 0, 1), hp = exp (-pi * 18 / _rate);
	for (uint32_t i = 0; i < n; ++i) {
		double o[2];
		for (int k = 0; k < 2; ++k) {
			_hp_y = hp * (_hp_y + two[2 * i + k] - _hp_x);
			_hp_x = two[2 * i + k];
			const double x = _hp_y;
			o[k]           = d > 0 ? x + (sin (pi / 2 * clamp (gain * x, -1, 1)) - x) * wet : x;
		}
		mono[i] = _half (o[0], o[1]);
	}
	_lfo += n * _p[Speed] / _rate;
	_lfo -= floor (_lfo);
}

void
Engine::run (float* l, float* r, uint32_t n)
{
	const double volume = _p[Volume] <= -60 ? 0 : pow (10, _p[Volume] / 20);
	const double mix    = .5 * _p[Chorus] / 100;
	const size_t size   = _line.size ();
	/* it comes and goes in a line: the voice that is added is always out of tune by the same */
	const auto echo = [&] (double at) {
		const double t = at - floor (at), back = (.007 + .0033 * (t < .5 ? 2 * t : 2 - 2 * t)) * _rate, whole = floor (back), f = back - whole;
		const size_t i = _at + size - (size_t) whole;
		return _line[i % size] * (1 - f) + _line[(i - 1) % size] * f;
	};
	for (uint32_t i = 0; i < n; i += block) {
		const uint32_t m = std::min<uint32_t> (block, n - i);
		float          x[block];
		block_of (x, m);
		for (uint32_t k = 0; k < m; ++k) {
			_line[_at] = x[k];
			l[i + k] = r[i + k] = x[k] * volume;
			if (mix > 0) {
				l[i + k] = ((1 - mix) * x[k] + mix * echo (_sweep)) * volume;
				r[i + k] = ((1 - mix) * x[k] + mix * echo (_sweep + .25)) * volume;
			}
			_at = (_at + 1) % size;
			_sweep += .6 / _rate;
			_sweep -= floor (_sweep);
		}
	}
}

} // namespace ESP
