/*
 * OpenLogic - the sound of ES E
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "engine.h"

namespace ESE {

static const double pi = 3.14159265358979323846;

static double
clamp (double v, double lo, double hi)
{
	return std::max (lo, std::min (hi, v));
}

/** what comes out of the oscillator is rounded before the filter, as in ES P */
static double
mixed (double x)
{
	const double top = .368;
	x                = clamp (x / top, -1.5, 1.5);
	return top * (x - 4 * x * x * x / 27);
}

static const double defaults[n_params] = { 1, 0, 35.433, 6.299, 24, 53, 10, 240, 1280, 1, -.8, 1, 6, 12, 0, 0 };

Engine::Engine (double rate)
	: _p (defaults)
	, _rate (rate)
	, _bend (0)
	, _lfo (0)
	, _pedal (false)
	, _clock (0)
	, _line ((size_t) (rate * .05) + 4)
	, _at (0)
	, _sweep (0)
	, _hp_x (0)
	, _hp_y (0)
	, _back { .025, .025 }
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

/** a triangle, that starts above */
double
Engine::lfo () const
{
	return fabs (4 * _lfo - 2) - 1;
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
	const double was = v->on ? v->was : 0, phase = v->phase; /* the oscillators never stop */
	*v          = Voice ();
	v->phase    = phase;
	v->was      = was;
	v->on       = true;
	v->held     = true;
	v->rising   = true;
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
		}
	}
}

void
Engine::pedal (bool yn)
{
	_pedal = yn;
	for (auto& v : _v) {
		if (!yn && v.kept) {
			v.kept = false;
		}
	}
}

/** adds to @p two, at twice the rate; @p n is of the sound */
void
Engine::voice (Voice& v, double* two, uint32_t n)
{
	const double dt = n / _rate, swing = lfo (), depth = _p[VibPwm] / 100;

	/* the attack goes for twice as much and is cut half way; the release is nine tenths of the way after its time */
	if (!v.held && !v.kept) {
		v.env *= exp (-2.302585 * dt / std::max (.002, _p[Release] / 1000));
	} else if (v.rising) {
		v.env += _p[Attack] > 0 ? (2 - v.env) * (1 - exp (-.693147 * dt / (_p[Attack] / 1000))) : 1;
		if (v.env >= 1) {
			v.env    = 1;
			v.rising = false;
		}
	}
	const double soft_by = 1 - _p[VolumeVel] / 100, by_force = 1 - (1 - soft_by * soft_by) * (1 - v.velocity * v.velocity);

	const bool   saw  = _p[Wave] < .5;
	const double down = _p[BendDown] > .5 ? _p[BendDown] - 1 : _p[BendUp]; /* the first one is Linked */
	const double bend = _bend * (_bend > 0 ? _p[BendUp] : down);
	const double key  = v.key + bend + 12 - 12 * _p[Octave] + _p[Tune] / 100;
	/* the vibrato of the saw moves the frequency, and not the notes, the same up and down; a little of it is finer */
	const double hz  = 440 * pow (2, (key - 69) / 12) * (saw ? 1 + .8 * swing * depth * depth : 1);
	const double inc = clamp (hz / (2 * _rate), 0, .45);
	/* the pulse is never thinner than some samples */
	const double thin = 2.48 / 48000 * hz, wide = thin + (.5 - thin) * (1 - (_p[Wave] - 1) / 100) - .492 * swing * depth, width = clamp (wide, std::min (thin, .5), 1 - std::min (thin, .5));

	const double c = std::min (.97, _p[Cutoff] / 100 + _p[FilterDepth] / 100 * v.env * (1 - _p[FilterVel] / 100 * (1 - v.velocity)) + .4862 * (v.key + bend - 64) / 12 / 9.966);
	v.filter.set (LogicDSP::LP12Lush, c, 1.01 * _p[Resonance] / 100, 0, 2 * _rate, false);
	v.filter.set_loop (.369, .4955, 50, true);

	if (v.wide < 0) {
		v.wide = v.next = width;
	}
	const double   to = v.env * by_force * 1.3582 * pow (10, -.054 / 20 * std::min (21.5, .02 * pow (1000, c))); /* it takes a bit when it is wide open */
	const uint32_t m  = 2 * n;
	for (uint32_t i = 0; i < m; ++i) {
		v.phase += inc;
		if (v.phase >= 1) {
			v.phase -= 1;
			v.wide = v.next;
			v.low  = false;
		}
		/* how wide a pulse is was settled when the one before ended */
		if (!v.low && v.phase >= v.wide) {
			v.low  = true;
			v.next = width;
		}
		double x = LogicDSP::saw (v.phase, inc);
		if (!saw) { /* it goes up where the saw falls, and falls later */
			const double other = v.phase - v.wide;
			x                  = LogicDSP::saw (other < 0 ? other + 1 : other, inc) - x + 2 * v.wide - 1;
		}
		two[i] += v.filter.process (mixed (.278 * x)) * (v.was + (to - v.was) * (i + 1.) / m);
	}
	v.was = to;
	if (!v.held && !v.kept && to < 1e-5) {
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
		} else {
			v.phase += .37; /* anywhere */
			v.phase -= floor (v.phase);
		}
	}
	const double hp = exp (-pi * 20 / _rate);
	for (uint32_t i = 0; i < n; ++i) {
		double o[2];
		for (int k = 0; k < 2; ++k) {
			_hp_y = hp * (_hp_y + two[2 * i + k] - _hp_x);
			_hp_x = two[2 * i + k];
			o[k]  = _hp_y;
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
	const int    kind   = (int) (_p[Modulation] + .5);
	const size_t size   = _line.size ();
	/* half of what comes in, and half of it later: how much later goes in a line up and down, each side by itself */
	const auto   up     = [] (double at) { const double u = at - floor (at); return 4 * fabs (u - .5) - 1; };
	const double slow   = 1 - exp (-1 / (.02 * _rate)); /* and its corners are round */
	const auto   later  = [&] (int side) {
		switch (kind) {
			case 1: return 1.175 + 1.15 * up (.5 * _sweep + .5 + .5 * side);
			case 2: return 1.743 + 1.73 * up (_sweep / 1.2 + .5 + .25 * side);
			default: return 1.459 + 1.035 * up (.5 * _sweep + .5 + .5 * side) + .39 * up (5.6 * _sweep + .5 + .5 * side);
		}
	};
	const auto echo = [&] (double back) {
		const double whole = floor (back), f = back - whole;
		const size_t i = _at + size - (size_t) whole;
		const double a = _line[(i + 1) % size], b = _line[i % size], c = _line[(i - 1) % size], d = _line[(i - 2) % size];
		return b + .5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
	};
	for (uint32_t i = 0; i < n; i += block) {
		const uint32_t m = std::min<uint32_t> (block, n - i);
		float          x[block];
		block_of (x, m);
		for (uint32_t k = 0; k < m; ++k) {
			_line[_at] = x[k];
			l[i + k] = r[i + k] = x[k] * volume;
			if (kind) {
				float* out[] = { l, r };
				for (int side = 0; side < 2; ++side) {
					_back[side] += (later (side) - _back[side]) * slow;
					out[side][i + k] = .5 * (x[k] + echo (std::max (1., _back[side] * _rate / 1000))) * volume;
				}
			}
			_at = (_at + 1) % size;
			_sweep += 1 / _rate;
			if (_sweep >= 60) {
				_sweep -= 60; /* all of them are then where they began */
			}
		}
	}
}

} // namespace ESE
