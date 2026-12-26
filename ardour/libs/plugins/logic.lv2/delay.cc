/*
 * OpenLogic - Echo, Sample Delay, Stereo Delay, Tape Delay and Delay Designer
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include "effect.h"
#include "ports.h"

namespace OpenLogic {

static const double longest = 16; /* seconds */

/* ---- Echo ---- */

struct Echo : Effect, EchoPorts {
	Line   _line[2];
	Pole   _tone;
	Glide  _glide;
	double _k = 1;

	void start ()
	{
		_line[0].size (int (longest * _rate));
		_line[1].size (int (longest * _rate));
		_k = pole (ms (60));
	}
	void set () { _tone.set (200 * pow (100, p (Color) / 100) / _rate); }
	void run (Frame& s)
	{
		const double d = _glide.run (lo (longest * _rate, time (choice (Note))), _k), f = p (Feedback) / 100;
		const double a = _tone.low (_line[0].at (d), 0), b = _tone.low (_line[1].at (d), 1);
		_line[0].put (s.l + a * f);
		_line[1].put (s.r + b * f);
		s.l = s.l * p (Dry) / 100 + a * p (Wet) / 100;
		s.r = s.r * p (Dry) / 100 + b * p (Wet) / 100;
	}
};

/* ---- Sample Delay ---- */

struct SampleDelay : Effect, SampleDelayPorts {
	Line _line[2];

	void start ()
	{
		_line[0].size (int (ms (10000)) + 8);
		_line[1].size (int (ms (10000)) + 8);
	}
	int late (int i) const { return int (choice (Unit) ? ms (_raw[i]) : _raw[i]); }
	void run (Frame& s)
	{
		_line[0].put (s.l);
		_line[1].put (s.r);
		s.l = _line[0].tap (late (DelayLeft));
		s.r = _line[1].tap (late (on (LinkLR) ? DelayLeft : DelayRight));
	}
};

/* ---- Stereo Delay ---- */

struct StereoDelay : Effect, StereoDelayPorts {
	enum { Side = RightInput - LeftInput };

	Line   _line[2];
	Glide  _glide[2];
	Biquad _low[2], _high[2];
	double _k = 1;

	void start ()
	{
		_line[0].size (int (longest * _rate));
		_line[1].size (int (longest * _rate));
		_k = pole (ms (60));
	}
	void set ()
	{
		for (int c = 0; c < 2; ++c) {
			_low[c].high_pass (p (LeftLowCut + c * Side) / _rate, .7071);
			_high[c].low_pass (p (LeftHighCut + c * Side) / _rate, .7071);
		}
	}
	double hears (Frame const& s, int which) const
	{
		return which == 0 ? 0 : which == 1 ? s.l : which == 2 ? s.r : (s.l + s.r) / 2;
	}
	void run (Frame& s)
	{
		double y[2];
		for (int c = 0; c < 2; ++c) {
			const int o = c * Side;
			double    t = on (TempoSync) ? time (choice (LeftNote + o)) : ms (p (LeftDelayTime + o));
			t *= 1 + p (LeftDeviation + o) / 100;
			y[c] = _high[c].run (_low[c].run (_line[c].at (_glide[c].run (lo (t, longest * _rate), _k)), 0), 0);
		}
		for (int c = 0; c < 2; ++c) {
			/* each side has what it sends to itself and to the other */
			const int    o = c * Side, t = (1 - c) * Side;
			const double own = y[c] * p (LeftFeedback + o) / 100 * (on (LeftFeedbackPhase + o) ? -1 : 1);
			const double other = y[1 - c] * p (LeftCrossfeed + t) / 100 * (on (LeftCrossfeedPhase + t) ? -1 : 1);
			_line[c].put (tame (hears (s, choice (LeftInput + o)) + own + other));
		}
		s.l = blend (s.l, y[0], p (LeftMix) / 100);
		s.r = blend (s.r, y[1], p (RightMix) / 100);
	}
	/** feedback and crossfeed together can be more than 100 % */
	double tame (double x) const { return fabs (x) < 1 ? x : (x < 0 ? -1 : 1) * (1 + tanh (fabs (x) - 1)); }
};

/* ---- Tape Delay ---- */

struct TapeDelay : Effect, TapeDelayPorts {
	Line   _line[2], _diffuse[2][3];
	Biquad _low, _high;
	Glide  _glide;
	Cycle  _lfo, _flutter;
	double _ceiling = 1;

	void start ()
	{
		for (int c = 0; c < 2; ++c) {
			_line[c].size (int (longest * _rate));
			for (int i = 0; i < 3; ++i) {
				_diffuse[c][i].size (int (ms (40)));
			}
		}
	}
	void set ()
	{
		_low.high_pass (p (LowCut) / _rate, .7071);
		_high.low_pass (p (HighCut) / _rate, .7071);
		_ceiling = from_db (p (ClipThreshold));
	}
	void run (Frame& s)
	{
		static const double times[] = { 4.7, 11.3, 23.1 };
		const double beat = on (TempoSync) ? time (choice (Note)) : ms (p (DelayTime));
		double       d = _glide.run (lo (longest * .9 * _rate, beat * (1 + p (Deviation) / 100)), pole (ms (p (Smoothing))));
		const double w = sine (_lfo.step (p (LFORate) / _rate)), v = sine (_flutter.step (p (FlutterRate) / _rate));
		d += ms (4) * w * p (LFOIntensity) / 100 + ms (.6) * v * p (FlutterIntensity) / 100;
		/* the right head a bit later: it sounds wide */
		const double wide = ms (15) * p (Spread) / 100;
		double       y[2];
		for (int c = 0; c < 2; ++c) {
			const double x = c ? s.r : s.l;
			y[c]           = _line[c].at (d + (c ? wide : 0));
			if (on (Freeze)) {
				/* neither filters nor new sound: it goes round as it is */
				_line[c].put (_line[c].at (d));
			} else {
				const double b = _high.run (_low.run (x + y[c] * p (Feedback) / 100, c), c) / _ceiling;
				_line[c].put (tanh (b) * _ceiling);
			}
			if (choice (TapeHeadMode)) {
				for (int i = 0; i < 3; ++i) {
					y[c] = _diffuse[c][i].diffuse (y[c], ms (times[i] * (c ? 1.13 : 1)), .6);
				}
			}
		}
		s.l = s.l * p (Dry) / 100 + y[0] * p (Wet) / 100;
		s.r = s.r * p (Dry) / 100 + y[1] * p (Wet) / 100;
	}
};

/* ---- Delay Designer ---- */

/** Eight taps, A to H. Logic has 26 */
struct DelayDesigner : Effect, DelayDesignerPorts {
	enum { Tap = TapC - TapB, Taps = 8 };

	Line    _line[2];
	Biquad  _low[8], _high[8];
	Shifter _shift[8][2];
	Glide   _glide[8];
	double  _k = 1, _back = 0;
	Frame   _again;

	void start ()
	{
		_line[0].size (int (longest * _rate));
		_line[1].size (int (longest * _rate));
		for (int i = 0; i < Taps; ++i) {
			_shift[i][0].size (int (ms (60)));
			_shift[i][1].size (int (ms (60)));
		}
		_k = pole (ms (60));
	}
	void set ()
	{
		for (int i = 0; i < Taps; ++i) {
			_high[i].high_pass (p (HighPassA + i * Tap) / _rate, .7071);
			_low[i].low_pass (p (LowPassA + i * Tap) / _rate, .7071);
		}
	}
	void run (Frame& s)
	{
		_line[0].put (s.l + _again.l * p (Feedback) / 100);
		_line[1].put (s.r + _again.r * p (Feedback) / 100);
		Frame        sum = Frame (0, 0);
		const double grid = time (choice (Grid));
		for (int i = 0; i < Taps; ++i) {
			const int o = i * Tap;
			if (!on (TapA + o)) {
				continue;
			}
			double t = ms (p (TimeA + o));
			if (on (Sync)) {
				t = hi (1, floor (t / grid + .5)) * grid;
			}
			const double d = _glide[i].run (lo (t, longest * .9 * _rate), _k);
			double       a = _low[i].run (_high[i].run (_line[0].at (d), 0), 0), b = _low[i].run (_high[i].run (_line[1].at (d), 1), 1);
			if (fabs (p (TransposeA + o)) > .01) {
				const double r = pow (2, p (TransposeA + o) / 12);
				a = _shift[i][0].run (a, r, ms (50), .5);
				b = _shift[i][1].run (b, r, ms (50), .5);
			}
			if (i == choice (FeedbackTap)) {
				_again.l = a;
				_again.r = b;
			}
			const double g = p (LevelA + o) < -59.9 ? 0 : from_db (p (LevelA + o)), n = p (PanA + o) / 100;
			sum.l += a * g * lo (1, 1 - n);
			sum.r += b * g * lo (1, 1 + n);
		}
		s.l = s.l * p (Dry) / 100 + sum.l * p (Wet) / 100;
		s.r = s.r * p (Dry) / 100 + sum.r * p (Wet) / 100;
	}
};

void
add_delay (std::vector<Kind>& l)
{
	l.push_back (kind<Echo> ());
	l.push_back (kind<SampleDelay> ());
	l.push_back (kind<StereoDelay> ());
	l.push_back (kind<TapeDelay> ());
	l.push_back (kind<DelayDesigner> ());
}

} // namespace OpenLogic
