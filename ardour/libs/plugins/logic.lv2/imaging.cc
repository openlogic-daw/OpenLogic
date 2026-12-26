/*
 * OpenLogic - Direction Mixer and Stereo Spread
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include "effect.h"
#include "ports.h"

namespace OpenLogic {

/* ---- Direction Mixer ---- */

struct DirectionMixer : Effect, DirectionMixerPorts {
	Biquad _low[2], _high[2];

	void set ()
	{
		for (int i = 0; i < 2; ++i) {
			_low[i].low_pass (p (Crossover) / _rate, .7071);
			_high[i].high_pass (p (Crossover) / _rate, .7071);
		}
	}
	/** Spread 0 is mono, 2 only leaves the difference. Then the whole image
	 * turns: at 90 degrees the centre is at one side, at 180 the sides are swapped */
	Frame place (double l, double r, double direction, double spread) const
	{
		const double m = (l + r) / 2 * lo (1, 2 - spread), d = (l - r) / 2 * lo (1, spread);
		const double a = m + d, b = m - d, t = direction * pi / 360, c = cos (t), s = sin (t);
		return Frame (a * c - b * s, b * c + a * s);
	}
	void run (Frame& s)
	{
		double l = s.l, r = s.r;
		if (choice (Input)) {
			l = s.l + s.r;
			r = s.l - s.r;
		}
		if (!on (Split)) {
			const Frame a = place (l, r, p (Direction), p (Spread));
			s.l = a.l;
			s.r = a.r;
			return;
		}
		const double x = _low[1].run (_low[0].run (l, 0), 0), y = _low[1].run (_low[0].run (r, 1), 1);
		const double u = _high[1].run (_high[0].run (l, 0), 0), v = _high[1].run (_high[0].run (r, 1), 1);
		const Frame  a = place (x, y, p (LowDirection), p (LowSpread)), b = place (u, v, p (Direction), p (Spread));
		s.l = a.l + b.l;
		s.r = a.r + b.r;
	}
};

/* ---- Stereo Spread ---- */

/** Bands that go to one side and the other in turns: what one channel gains
 * the other loses, so in mono it sounds nearly the same */
struct StereoSpread : Effect, StereoSpreadPorts {
	enum { Most = 12 };

	Biquad _l[12], _r[12];
	int    _n = 12;

	void set ()
	{
		_n = int (clamp (choice (Order), 1, 12));
		const double a = p (LowerFreq), b = hi (p (UpperFreq), a * 1.5), ratio = pow (b / a, 1 / double (_n));
		const double q = sqrt (ratio) / (ratio - 1);
		for (int i = 0; i < _n; ++i) {
			const double x = (i + .5) / _n, g = 9 * blend (p (LowerInt), p (UpperInt), x) / 100 * (i % 2 ? 1 : -1);
			const double f = a * pow (ratio, i + .5) / _rate;
			_l[i].peak (f, q, g);
			_r[i].peak (f, q, -g);
		}
	}
	void run (Frame& s)
	{
		for (int i = 0; i < _n; ++i) {
			s.l = _l[i].run (s.l, 0);
			s.r = _r[i].run (s.r, 0);
		}
	}
};

void
add_imaging (std::vector<Kind>& l)
{
	l.push_back (kind<DirectionMixer> ());
	l.push_back (kind<StereoSpread> ());
}

} // namespace OpenLogic
