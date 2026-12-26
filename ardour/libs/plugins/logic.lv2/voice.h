/*
 * OpenLogic - how high a voice sings, and moving it elsewhere
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#pragma once

#include "effect.h"

namespace OpenLogic {

/** The pitch of one voice, by the YIN method of A. de Cheveigné and H.
 * Kawahara: how much the sound differs from itself some time ago */
struct Finder {
	enum { Window = 512, Longest = 260, Every = 128 };

	Biquad              _low[2];
	std::vector<double> _b;
	std::vector<double> _d;
	double              _rate = 12000;
	/** 0 if there is no pitch */
	double              _hz = 0;
	int                 _skip = 4;
	int                 _count = 0;
	int                 _i = 0;
	int                 _new = 0;

	void start (double rate)
	{
		_skip = int (hi (1, floor (rate / 11000)));
		_rate = rate / _skip;
		_b.assign (Window + Longest, 0);
		_d.assign (Longest + 1, 1);
		_low[0].low_pass (2500 / rate, .5412);
		_low[1].low_pass (2500 / rate, 1.3066);
		_i  = 0;
		_hz = 0;
	}
	/** a sample; says if there is a new measure */
	bool run (double x)
	{
		const double y = _low[1].run (_low[0].run (x, 0), 0);
		if (++_count < _skip) {
			return false;
		}
		_count = 0;
		_b[_i] = y;
		_i     = (_i + 1) % (Window + Longest);
		if (++_new < Every) {
			return false;
		}
		_new = 0;
		measure ();
		return true;
	}
	double past (int i) const { return _b[(_i + i) % (Window + Longest)]; }
	void measure ()
	{
		double sum = 0, power = 0;
		int    best = 0;
		for (int i = 0; i < Window; ++i) {
			power += past (i) * past (i);
		}
		if (power < Window * 1e-7) {
			_hz = 0;
			return;
		}
		for (int t = 1; t <= Longest; ++t) {
			double d = 0;
			for (int i = 0; i < Window; ++i) {
				const double e = past (i) - past (i + t);
				d += e * e;
			}
			sum += d;
			_d[t] = sum > 0 ? d * t / sum : 1;
		}
		/* the first valley that is deep enough: a later one is an octave below */
		for (int t = 8; t < Longest; ++t) {
			if (_d[t] < .15 && _d[t] <= _d[t + 1]) {
				best = t;
				break;
			}
		}
		if (best == 0) {
			_hz = 0;
			return;
		}
		const double a = _d[best - 1], b = _d[best], c = _d[best + 1], e = a - 2 * b + c;
		_hz = _rate / (best + (e > 0 ? (a - c) / (2 * e) : 0));
	}
};

inline double note_of (double hz, double a) { return 69 + 12 * log2 (hz / a); }
inline double hz_of (double note, double a) { return a * pow (2, (note - 69) / 12); }

/** Takes the voice apart in its waves and puts them closer or farther (that is
 * the pitch), each one faster or slower (those are the formants) */
struct Psola {
	enum { Grains = 24 };

	Line   _line[2];
	Finder _finder;
	double _rate = 48000;
	double _late = 0;
	double _period = 400;
	bool   _voiced = false;
	double _time = 0;
	double _epoch = 0;
	double _next = 0;
	double _where[24];
	double _age[24];
	double _half[24];
	double _speed[24];
	double _gain[24];

	void start (double rate)
	{
		_rate = rate;
		_late = floor (rate * .05);
		_line[0].size (int (rate * .15));
		_line[1].size (int (rate * .15));
		_finder.start (rate);
		_period = rate * .008;
		_time   = 0;
		_epoch  = 0;
		_next   = 0;
		for (int i = 0; i < Grains; ++i) {
			_half[i] = 0;
		}
	}
	/** a wave of the voice begins to sound now
	 * @param ratio of the pitch
	 * @param formant ratio of the formants */
	void grain (double ratio, double formant)
	{
		const double half = lo (_period / formant, _rate * .028), want = _time + half - _late;
		_epoch += floor ((want - _epoch) / _period + .5) * _period;
		const double hop = _period / ratio;
		_next += hop;
		if (_next < _time) {
			_next = _time + hop;
		}
		for (int i = 0; i < Grains; ++i) {
			if (_half[i] <= 0) {
				_where[i] = _epoch;
				_age[i]   = 0;
				_half[i]  = half;
				_speed[i] = formant;
				_gain[i]  = hop < half ? hop / half : sqrt (hop / half);
				return;
			}
		}
	}
	/** what is below the pitch of the voice sounds as it is */
	void run (Frame& s, double ratio, double formant)
	{
		_time += 1;
		_line[0].put (s.l);
		_line[1].put (s.r);
		if (_finder.run ((s.l + s.r) / 2)) {
			_voiced = _finder._hz > 70 && _finder._hz < 1200;
			_period = _voiced ? _rate / _finder._hz : _rate * .008;
		}
		if (_time >= _next) {
			grain (_voiced ? ratio : 1, formant);
		}
		s.l = 0;
		s.r = 0;
		for (int i = 0; i < Grains; ++i) {
			if (_half[i] <= 0) {
				continue;
			}
			const double a = _age[i] - _half[i], w = (.5 + .5 * cos (pi * a / _half[i])) * _gain[i], d = _time - (_where[i] + a * _speed[i]);
			s.l += _line[0].at (d) * w;
			s.r += _line[1].at (d) * w;
			_age[i] += 1;
			if (_age[i] >= 2 * _half[i]) {
				_half[i] = 0;
			}
		}
	}
};

} // namespace OpenLogic
