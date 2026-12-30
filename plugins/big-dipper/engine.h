/*
 * OpenLogic - the sound of Big Dipper: one digital delay of 256 ms with 24 taps
 *
 * A machine of 1978: 8 taps to listen, 15 that move and feed the reverb, and
 * one for the echo. The values come from its service manual, docs/big-dipper.md
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <atomic>
#include <cstdint>
#include <vector>

namespace BigDipper {

enum Param { Input, LfCut, HfCut, Direct, Taps12, Taps34, Taps56, Taps78, Feedback, EchoTime, Mode, Reverb, Program, Mixed, Set, Power, n_params };

/** A knob of 50K in a line, with @p load kilohms after it: what is left of the signal */
inline double
pot (double u, double load)
{
	return u / (1 + u * (1 - u) * 50 / load);
}
/** of the two cuts, in dB; @p u is 1 when nothing is cut */
double low_cut_db (double u);
double high_cut_db (double u);

/** from one rate to another. What matters ends at 8 kHz, so it can be short */
class Rate
{
public:
	void set (double from, double to);
	void clear ();
	void push (double x)
	{
		_x[_n & mask] = _x[(_n & mask) + mask + 1] = x;
		++_n;
	}
	bool pull (double& y);

private:
	enum { mask = 255, phases = 256 };
	double             _step = 1, _at = 0; ///< _at counts what has been pushed
	int                _half = 8;
	int64_t            _n = 0;
	std::vector<float> _t;
	double             _x[2 * (mask + 1)] = {};
};

struct Biquad {
	double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0, z1 = 0, z2 = 0;
	double run (double x)
	{
		const double y = b0 * x + z1;
		z1             = b1 * x - a1 * y + z2;
		z2             = b2 * x - a2 * y;
		return y;
	}
	/** of (p0 + p1 s) / (q0 + q1 s) */
	void first (double p0, double p1, double q0, double q1, double rate);
	void clear () { z1 = z2 = 0; }
};

/** the ladder that cuts at 7.4 kHz; there are three */
struct Ladder {
	Biquad s[4];
	Ladder ();
	double run (double x) { return s[3].run (s[2].run (s[1].run (s[0].run (x)))); }
	void   clear ();
};

class Engine
{
public:
	Engine (double rate);
	void set_params (double const* p) { _p = p; }
	void clear ();
	/** in place */
	void run (float* l, float* r, uint32_t n);
	/** the lights of -30, -15, -6 and 0 */
	double light (int i) const { return _lit[i] > 0; }

private:
	enum { sub = 6, n_glide = 11 }; ///< the analog part has six steps for each sample of the memory

	void   frame ();
	void   analog (double in, double& l, double& r);
	double convert (double volts);
	double glide (int i) const { return _now[i]; }

	double const* _p;
	double        _rate;
	Rate          _in, _out_l, _out_r;
	Biquad        _boost, _fb_low, _fb_high, _fb_dc, _sum_dc, _ain_dc, _low, _high, _dc_l, _dc_r;
	Ladder        _anti, _left, _right;

	double   _now[n_params], _was_low, _was_high, _was_back;
	double   _dir, _lev, _on; ///< they move at the rate of the host
	double   _memory[4096];
	double   _tap[24];
	int      _d[24];
	uint32_t _clock;
	int      _step;
	double   _ain, _sum, _wet_l, _wet_r;
	int      _tri[8];
	bool     _up[8];
	int      _lit[4];
	double   _echo; ///< ms
	int      _quiet;
	uint32_t _seed;
	double   _ped[4], _lsb[4];
};

} // namespace BigDipper
