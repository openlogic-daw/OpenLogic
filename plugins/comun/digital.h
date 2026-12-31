/*
 * OpenLogic - digital waves of our own, made of harmonics
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <algorithm>
#include <cmath>

namespace OL {

class Digital
{
public:
	enum { n_waves = 24, table = 1024 };
	Digital ()
	{
		/* each one has its own way of filling the harmonics: some have gaps, some a hill, some are bells */
		for (int w = 0; w < n_waves; ++w) {
			for (int few = 0; few < 2; ++few) {
				double t[table] = {}, top = 1e-9;
				for (int h = 1; h <= (few ? 10 : 40); ++h) {
					const int    kind = w % 6, k = w / 6;
					double       a = 0;
					const double hill = 3 + 3.5 * k;
					switch (kind) {
						case 0: a = exp (-pow ((h - hill) / (1.5 + k), 2)) + (h == 1 ? .5 : 0); break;
						case 1: a = h % (k + 2) ? 1. / h : 0; break;
						case 2: a = (h & (h - 1)) ? 0 : pow (.75, k + h / 9.); break;
						case 3: a = 1. / h * (1 + 3 * exp (-pow ((h - 5 - 4 * k) / 2., 2)) + 2 * exp (-pow ((h - 14 - 3 * k) / 2.5, 2))); break;
						case 4: a = (h * (k + 2)) % 5 == 1 ? 1 / sqrt (h) : .08 / h; break;
						default: a = fabs (sin (h * (.7 + .33 * k))) / pow (h, .8); break;
					}
					for (int i = 0; i < table; ++i) {
						t[i] += a * sin (2 * M_PI * h * i / table + (kind == 4 ? h * h * .4 : 0));
					}
				}
				for (double v : t) {
					top = std::max (top, fabs (v));
				}
				for (int i = 0; i <= table; ++i) {
					_digi[w][few][i] = t[i % table] / top;
				}
			}
		}
	}
	/** from a wave to the next one; @p inc is what the phase moves each time */
	double at (double which, double phase, double inc) const
	{
		const double w = std::max (0., std::min (n_waves - 1.001, which)), x = phase * table;
		const int    k = (int) w, i = (int) x, few = inc > .012;
		const double f = w - k, u = x - i;
		float const *a = _digi[k][few], *b = _digi[k + 1][few];
		return ((a[i] + (a[i + 1] - a[i]) * u) * (1 - f) + (b[i] + (b[i + 1] - b[i]) * u) * f) * .9;
	}

private:
	float _digi[n_waves][2][table + 1];
};

} // namespace OL
