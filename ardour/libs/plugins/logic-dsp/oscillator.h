/*
 * OpenLogic - oscillators of the instruments, without what would fold
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cmath>

namespace LogicDSP {

/** A step is rounded for one sample at each side (PolyBLEP) */
inline double
step_blep (double phase, double inc)
{
	if (phase < inc) {
		const double t = phase / inc;
		return t + t - t * t - 1;
	}
	if (phase > 1 - inc) {
		const double t = (phase - 1) / inc;
		return t * t + t + t + 1;
	}
	return 0;
}

/** from -1 up to 1 */
inline double
saw (double phase, double inc)
{
	return 2 * phase - 1 - step_blep (phase, inc);
}

inline double
pulse (double phase, double inc, double width = .5)
{
	double other = phase + 1 - width;
	other -= std::floor (other);
	return (phase < width ? 1 : -1) + step_blep (phase, inc) - step_blep (other, inc);
}

/** Half the rate, for what has been made at twice of it: 31 taps, half of them zero */
class HalfBand
{
public:
	double operator() (double a, double b)
	{
		push (a);
		push (b);
		static const double c[] = { .3154, -.0954, .0458, -.0234, .0112, -.0047, .0015, -.0003 };
		double              v   = .5 * at (15);
		for (int i = 0; i < 8; ++i) {
			v += c[i] * (at (15 - 2 * i - 1) + at (15 + 2 * i + 1));
		}
		return v;
	}
	void reset ()
	{
		for (double& x : _x) {
			x = 0;
		}
	}

private:
	double at (int back) const { return _x[(_n - 1 - back) & 31]; }
	void   push (double v) { _x[_n++ & 31] = v; }

	double   _x[32] = {};
	unsigned _n     = 0;
};

} // namespace LogicDSP
