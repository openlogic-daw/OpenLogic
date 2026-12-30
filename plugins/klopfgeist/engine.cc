/*
 * OpenLogic - Klopfgeist: a knock, the click of the metronome
 *
 * A filter that rings, and an impulse that hits it.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "engine.h"

namespace KG {

/** how much of its sound the filter loses, from a knock to a note */
static double
loss (double tonality)
{
	const double u = pow (1 - tonality, 3);
	return .01 + 1.39 * u * (2 - u);
}

Engine::Engine (double rate)
	: _rate (rate)
{
	_p[Mode]     = 1;
	_p[Tonality] = .5;
	_p[LevelMin] = -84;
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
}

void
Engine::note_on (int key, double velocity)
{
	Voice* v = &_v[0];
	if (_p[Mode] > .5) {
		for (auto& o : _v) {
			if (!o.on) {
				v = &o;
				break;
			}
			if (o.age < v->age) {
				v = &o;
			}
		}
	} else {
		silence ();
	}
	*v      = Voice ();
	v->key  = key;
	v->on   = true;
	v->held = true;
	v->age  = ++_age;
	/* the softest gives Level Min, the strongest Level */
	const double top = pow (10, _p[Level] / 20), low = pow (10, _p[LevelMin] / 20);
	v->band = .7 * (low + (top - low) * velocity * velocity);
}

void
Engine::note_off (int key)
{
	for (auto& v : _v) {
		if (v.key == key) {
			v.held = false;
		}
	}
}

void
Engine::run (float* left, float* right, uint32_t n)
{
	std::fill (left, left + n, 0.f);
	const double q_on = loss (_p[Tonality]), q_off = std::max (q_on, loss (_p[Tonality] * (1 - _p[Damp])));
	for (auto& v : _v) {
		if (!v.on) {
			continue;
		}
		const double hz = 440 * pow (2, (v.key - 69 + _p[Semitone] + _p[Detune] / 100 + 2 * _bend) / 12);
		const double f  = std::min (1.2, .9988 * 2 * sin (M_PI * std::min (.45, hz / _rate))), q = v.held ? q_on : q_off;
		double       top = 0;
		for (uint32_t i = 0; i < n; ++i) {
			v.band -= f * (v.low + q * v.band);
			v.low += f * v.band;
			left[i] += v.low;
			top = std::max (top, fabs (v.low) + fabs (v.band));
		}
		if (top < 1e-7) {
			v.on = false;
		}
	}
	std::copy (left, left + n, right);
}

} // namespace KG
