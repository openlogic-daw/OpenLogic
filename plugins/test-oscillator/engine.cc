/*
 * OpenLogic - Test Oscillator: tones, noises and sweeps to test with
 *
 * It sounds all the time. A note only gives its frequency.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "engine.h"

namespace TO {

/** a pulse without what goes over half of the rate: eight samples long */
static double
needle (double t)
{
	if (fabs (t) >= 4) {
		return 0;
	}
	const double c = cos (M_PI * t / 8);
	return (fabs (t) < 1e-9 ? 1 : sin (M_PI * t) / (M_PI * t)) * c * c;
}

/** What an edge from 0 to 1 has more than the bare edge: the sum of the pulse */
static double
edge (double t)
{
	enum { fine = 256, size = 8 * fine };
	static double sum[size + 1];
	static const bool made = [] {
		double s = 0;
		for (int i = 0; i <= size; ++i) {
			sum[i] = s;
			s += needle ((i + .5) / fine - 4) / fine;
		}
		for (int i = 0; i <= size; ++i) {
			sum[i] /= sum[size];
		}
		return true;
	}();
	(void) made;
	if (fabs (t) >= 4) {
		return 0;
	}
	const double x = (t + 4) * fine;
	const int    i = std::min ((int) x, size - 1);
	return sum[i] + (sum[i + 1] - sum[i]) * (x - i) - (t >= 0 ? 1 : 0);
}

Engine::Engine (double rate)
	: _rate (rate)
{
	_p[AntiAlias] = 1;
	_p[Frequency] = 1000;
	_p[SweepTime] = 10;
	_p[SweepStart] = 20;
	_p[SweepEnd] = 20000;
	_p[Level]    = -12;
}

void
Engine::set_params (double const* p)
{
	if (_first || fabs (p[Frequency] - _p[Frequency]) > 1e-9) {
		_hz = p[Frequency];
		if (_first) {
			_now = _hz;
		}
	}
	/* Single: each press is a sweep. Continuous: for as long as it is on */
	const bool on = p[SweepTrigger] > .5, was = _p[SweepTrigger] > .5;
	if (p[SweepOn] < .5) {
		_sweeps = false;
	} else if (p[SweepRepeat] > .5) {
		if (on && !_sweeps) {
			_at = _phase = 0;
		}
		_sweeps = on;
	} else if (!_first && on != was) {
		_at = _phase = 0;
		_sweeps = true;
	}
	std::copy (p, p + n_params, _p);
	_first = false;
}

void
Engine::note_on (int key)
{
	_hz = std::max (20., std::min (20000., 440 * pow (2, (key - 69) / 12.)));
}

void
Engine::silence ()
{
	for (auto& k : _k) {
		std::fill (k, k + 7, 0);
	}
	for (auto& t : _tail) {
		std::fill (t, t + 16, 0);
	}
}

double
Engine::noise ()
{
	_seed ^= _seed << 13;
	_seed ^= _seed >> 17;
	_seed ^= _seed << 5;
	return _seed / 2147483648. - 1;
}

/** white noise that loses 3 dB in each octave: the filter of Paul Kellet */
double
Engine::pink (int side)
{
	double*      k = _k[side];
	const double w = noise ();
	k[0]           = .99886 * k[0] + w * .0555179;
	k[1]           = .99332 * k[1] + w * .0750759;
	k[2]           = .969 * k[2] + w * .153852;
	k[3]           = .8665 * k[3] + w * .3104856;
	k[4]           = .55 * k[4] + w * .5329522;
	k[5]           = -.7616 * k[5] - w * .016898;
	const double r = k[0] + k[1] + k[2] + k[3] + k[4] + k[5] + k[6] + w * .5362;
	k[6]           = w * .115926;
	return r * .2044;
}

void
Engine::run (float* left, float* right, uint32_t n)
{
	const int    wave = (int) (_p[Wave] + .5);
	const bool   sweeping = _p[SweepOn] > .5, clean = _p[AntiAlias] > .5;
	const double level = pow (10, (_p[Level] - (_p[Dim] > .5 ? 18 : 0)) / 20), soft = exp (-1 / (.002 * _rate)), slide = exp (-1 / (.0215 * _rate));
	const double a = _p[SweepStart], b = _p[SweepEnd], step = 1 / (_p[SweepTime] * _rate);
	for (uint32_t i = 0; i < n; ++i) {
		double l = 0, r = 0;
		_gain    = level + (_gain - level) * soft;
		if (sweeping) {
			if (_sweeps) {
				_now = _p[SweepMode] > .5 ? a * pow (b / a, _at) : a + (b - a) * _at;
				l = r = sin (2 * M_PI * _phase);
				_phase += _now / _rate;
				_phase -= floor (_phase);
				_at += step;
				if (_at >= 1) {
					_at     = 0;
					_sweeps = _p[SweepRepeat] > .5;
				}
			}
		} else {
			_now = _hz + (_now - _hz) * slide;
			/* its table of notes is not exact: .08 cents */
			const double inc = std::min (.45, _now / _rate * (wave == 0 ? 1.0000445 : 1));
			const double was = _phase;
			_phase += inc;
			if (wave == 0) {
				l = r = sin (2 * M_PI * _phase);
			} else if (wave == 1) {
				l = noise ();
				r = _p[Decorrelated] > .5 ? noise () : l;
			} else if (wave == 2) {
				l = pink (0);
				r = _p[Decorrelated] > .5 ? pink (1) : l;
			} else {
				/* what is painted here sounds four samples later, so that an edge can begin before */
				double* ring = _tail[0];
				const auto put = [&] (double back, double size) { /* the edge was @p back samples ago */
					for (int j = -4; j < 4; ++j) {
						ring[(_t + 4 + j) & 15] += size * (wave == 3 ? edge (j + back) : needle (j + back));
					}
				};
				if (_phase >= 1) {
					const double back = (_phase - 1) / inc;
					if (wave == 4) {
						clean ? put (back, 1) : (void) (ring[(_t + 4) & 15] += 1);
					} else if (clean) {
						put (back, 2);
					}
				}
				if (wave == 3) {
					if (clean && was < .5 && _phase >= .5) {
						put ((_phase - .5) / inc, -2);
					}
					ring[(_t + 4) & 15] += (_phase - floor (_phase)) < .5 ? 1 : -1;
				}
				l = r = ring[_t];
				ring[_t] = 0;
				_t       = (_t + 1) & 15;
			}
			_phase -= floor (_phase);
		}
		left[i]  = _gain * l;
		right[i] = _gain * r;
	}
}

} // namespace TO
