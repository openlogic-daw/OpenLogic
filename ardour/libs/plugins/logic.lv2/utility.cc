/*
 * OpenLogic - Gain and Test Oscillator
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include "effect.h"
#include "ports.h"

namespace OpenLogic {

/** its struct is not called Gain: that is one of its controls */
struct GainEffect : Effect, GainPorts {
	void run (Frame& s)
	{
		const double g = p (Gain) < -95.9 ? 0 : from_db (p (Gain)), b = p (Balance) / 100;
		double       l = s.l * (on (PhaseInvertL) ? -1 : 1), r = s.r * (on (PhaseInvertR) ? -1 : 1);
		if (on (Mono)) {
			l = (l + r) / 2;
			r = l;
		}
		s.l = (on (SwapLR) ? r : l) * g * lo (1, 1 - b);
		s.r = (on (SwapLR) ? l : r) * g * lo (1, 1 + b);
	}
};

/* ---- Test Oscillator ---- */

struct TestOscillator : Effect, TestOscillatorPorts {
	Cycle  _phase;
	Dice   _dice;
	double _pink[2][3];
	double _sweep = 0;

	void start ()
	{
		for (int c = 0; c < 2; ++c) {
			for (int i = 0; i < 3; ++i) {
				_pink[c][i] = 0;
			}
		}
	}
	/** white noise through three poles: 3 dB less in each octave (P. Kellet) */
	double pink (int c)
	{
		const double w = _dice.both ();
		_pink[c][0] = .99765 * _pink[c][0] + w * .0990460;
		_pink[c][1] = .96300 * _pink[c][1] + w * .2965164;
		_pink[c][2] = .57000 * _pink[c][2] + w * 1.0526913;
		return (_pink[c][0] + _pink[c][1] + _pink[c][2] + w * .1848) * .2;
	}
	/** what a jump needs so that it has no harmonics above the limit (PolyBLEP) */
	double corner (double p, double step) const
	{
		if (p < step) {
			const double t = p / step;
			return t + t - t * t - 1;
		}
		if (p > 1 - step) {
			const double t = (p - 1) / step;
			return t * t + t + t + 1;
		}
		return 0;
	}
	void run (Frame& s)
	{
		const int    w = choice (Waveform);
		const double g = (p (Level) < -95.9 ? 0 : from_db (p (Level) - (on (Dim) ? 20 : 0)));
		double       f = p (Frequency) / _rate, l = 0, r = 0;
		if (w == 5) {
			_sweep += 1 / (p (SweepTime) * _rate);
			_sweep -= floor (_sweep);
			f = p (Frequency) * pow (p (SweepEnd) / p (Frequency), _sweep) / _rate;
		}
		f = lo (f, .49);
		const double q = _phase.step (f);
		if (w == 1) {
			l = _dice.both ();
			r = on (Decorrelated) ? _dice.both () : l;
		} else if (w == 2) {
			l = pink (0);
			r = on (Decorrelated) ? pink (1) : l;
		} else if (w == 3) {
			l = q < .5 ? 1 : -1;
			if (on (AntiAliased)) {
				l += corner (q, f) - corner (q < .5 ? q + .5 : q - .5, f);
			}
			r = l;
		} else if (w == 4) {
			l = q < f ? 1 : 0;
			r = l;
		} else {
			l = sine (q);
			r = l;
		}
		s.l = l * g;
		s.r = r * g;
	}
};

void
add_utility (std::vector<Kind>& l)
{
	l.push_back (kind<GainEffect> ());
	l.push_back (kind<TestOscillator> ());
}

} // namespace OpenLogic
