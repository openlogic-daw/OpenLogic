/*
 * OpenLogic - the modulation effects
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include "effect.h"
#include "ports.h"

namespace OpenLogic {

/** what an oscillator is worth some way ahead */
static double
ahead (double p, double by)
{
	const double q = p + by;
	return q - floor (q);
}

/** a stage of a phaser: it only turns the phase, by 90 degrees at a frequency */
struct Turn {
	double _y[2] = { 0, 0 };

	/** @param k (1 - g) / (1 + g), g as in svf_g () */
	double run (double x, double k, int c)
	{
		const double y = _y[c] - k * x;
		_y[c]          = x + k * y;
		return y;
	}
};

/* ---- Chorus ---- */

struct Chorus : Effect, ChorusPorts {
	Line  _line[2];
	Cycle _cycle;

	void start ()
	{
		_line[0].size (int (ms (40)));
		_line[1].size (int (ms (40)));
	}
	void run (Frame& s)
	{
		_line[0].put (s.l);
		_line[1].put (s.r);
		const double q = _cycle.step (p (Rate) / _rate), d = ms (6) * p (Intensity) / 100, m = p (Mix) / 100;
		if (on (DMode)) {
			/* two copies that move against each other: the pitch does not wobble */
			const double w = triangle (q), a = ms (9) + d * w, b = ms (9) - d * w;
			const double l = _line[0].at (a) - .4 * _line[1].at (b), r = _line[1].at (b) - .4 * _line[0].at (a);
			s.l = blend (s.l, l, m);
			s.r = blend (s.r, r, m);
			return;
		}
		s.l = blend (s.l, _line[0].at (ms (9) + d * sine (q)), m);
		s.r = blend (s.r, _line[1].at (ms (9) + d * sine (ahead (q, .25))), m);
	}
};

/* ---- Ensemble ---- */

struct Ensemble : Effect, EnsemblePorts {
	enum { Most = 8 };

	Line   _line[2];
	Cycle  _one, _two, _step;
	Dice   _dice;
	double _to[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
	double _at[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };

	void start ()
	{
		_line[0].size (int (ms (60)));
		_line[1].size (int (ms (60)));
	}
	void run (Frame& s)
	{
		_line[0].put (s.l);
		_line[1].put (s.r);
		const double a = _one.step (p (LFO1Rate) / _rate), b = _two.step (p (LFO2Rate) / _rate);
		const double was = _step._p, now = _step.step (p (RandomRate) / _rate), k = pole (_rate / (4 * hi (.1, p (RandomRate))));
		const double x = on (LFO1) ? ms (6) * p (LFO1Intensity) / 100 : 0, y = on (LFO2) ? ms (3) * p (LFO2Intensity) / 100 : 0;
		const double z = on (Random) ? ms (6) * p (RandomIntensity) / 100 : 0, wide = p (StereoSpread) / 200;
		const int    n = int (clamp (choice (Voices), 1, 8));
		double       l = 0, r = 0;
		for (int i = 0; i < n; ++i) {
			if (now < was) {
				_to[i] = _dice.both ();
			}
			_at[i] += k * (_to[i] - _at[i]);
			const double u = i / double (n), d = ms (12 + 1.3 * i) + x * sine (ahead (a, u)) + y * sine (ahead (b, u + p (Phase) / 360)) + z * _at[i];
			const double w = n > 1 ? (2 * i / double (n - 1) - 1) * wide : 0;
			l += _line[0].at (d) * lo (1, 1 - w);
			r += _line[1].at (d) * lo (1, 1 + w);
		}
		const double g = from_db (p (VolumeCompensation)) / sqrt (n), m = p (OutputMix) / 100;
		s.l = blend (s.l, l * g, m);
		s.r = blend (s.r, r * g, m);
	}
};

/* ---- Flanger ---- */

struct Flanger : Effect, FlangerPorts {
	Line  _line[2];
	Cycle _cycle;

	void start ()
	{
		_line[0].size (int (ms (20)));
		_line[1].size (int (ms (20)));
	}
	void run (Frame& s)
	{
		const double q = _cycle.step (speed (on (Sync), choice (Note), p (Rate))), k = p (Intensity) / 100, f = p (Feedback) / 101, m = p (Mix) / 100;
		const double a = _line[0].at (ms (.4 + 4 * k * (1 + sine (q)))), b = _line[1].at (ms (.4 + 4 * k * (1 + sine (ahead (q, .25)))));
		_line[0].put (s.l + a * f);
		_line[1].put (s.r + b * f);
		s.l = blend (s.l, a, m);
		s.r = blend (s.r, b, m);
	}
};

/* ---- Microphaser ---- */

struct Microphaser : Effect, MicrophaserPorts {
	Turn   _turn[4];
	Cycle  _cycle;
	double _last[2] = { 0, 0 };

	void run (Frame& s)
	{
		const double q = _cycle.step (speed (on (Sync), choice (Note), p (Rate)));
		const double g = svf_g (900 * pow (2, 2.5 * p (Intensity) / 100 * sine (q)) / _rate), k = (1 - g) / (1 + g);
		for (int c = 0; c < 2; ++c) {
			const double x = c ? s.r : s.l;
			double       y = x + _last[c] * p (Feedback) / 110;
			for (int i = 0; i < 4; ++i) {
				y = _turn[i].run (y, k, c);
			}
			_last[c] = y;
			y        = (x + y) / 2;
			if (c) {
				s.r = y;
			} else {
				s.l = y;
			}
		}
	}
};

/* ---- Modulation Delay ---- */

struct ModulationDelay : Effect, ModulationDelayPorts {
	Line   _line[2];
	Cycle  _one[2], _two[2];
	Biquad _low, _high;
	Glide  _glide;

	void start ()
	{
		_line[0].size (int (ms (80)));
		_line[1].size (int (ms (80)));
	}
	void set ()
	{
		_low.high_pass (p (LowCut) / _rate, .7071);
		_high.low_pass (p (HighCut) / _rate, .7071);
	}
	void run (Frame& s)
	{
		/* from a flanger to a chorus: 1 to 35 ms */
		const double t = _glide.run (ms (1 + 34 * p (Time) * p (Time) / 10000), pole (ms (50))), f = p (Feedback) / 101, m = p (OutputMix) / 100;
		double       y[2];
		for (int c = 0; c < 2; ++c) {
			const int    o = on (LinkLR) ? 0 : c;
			const double r1 = p (Rate1Left + o), r2 = p (Rate2Left + o), late = c ? p (Phase) / 360 + 1 : 0;
			const double a = _one[c].step (r1 / _rate), b = _two[c].step (r2 / _rate);
			const double w = blend (sine (ahead (a, late)), sine (ahead (b, late)), p (LFOMix) / 100);
			double       d = t * .95 * p (ModIntensity) / 100;
			if (on (ConstantMod)) {
				/* the same change of pitch at any rate */
				d *= lo (1, 1 / hi (.1, blend (r1, r2, p (LFOMix) / 100)));
			}
			y[c] = _line[c].at (hi (1, t + d * w)) * (1 - p (VolumeMod) / 200 * (1 + w));
			if (on (DeWarble)) {
				/* half of it does not move */
				y[c] = (y[c] + _line[c].at (t)) / 2;
			}
			y[c] = _high.run (_low.run (y[c], c), c);
		}
		_line[0].put (s.l + y[0] * f);
		_line[1].put (s.r + y[1] * f);
		s.l = blend (s.l, y[0], m);
		s.r = blend (s.r, y[1], m);
	}
};

/* ---- Phaser ---- */

struct Phaser : Effect, PhaserPorts {
	Turn   _turn[12];
	Cycle  _one, _two;
	Biquad _low, _high;
	double _last[2] = { 0, 0 };

	void set ()
	{
		_low.high_pass (p (LowCut) / _rate, .7071);
		_high.low_pass (p (HighCut) / _rate, .7071);
	}
	void run (Frame& s)
	{
		const double a = _one.step (speed (on (Sync), choice (Note), p (Rate1))), b = _two.step (speed (on (Sync), choice (Note), p (Rate2)));
		const int    n = 4 + 2 * choice (Stages);
		const double floor_hz = p (Floor), top = hi (p (Ceiling), floor_hz * 1.05), m = p (Mix) / 100;
		for (int c = 0; c < 2; ++c) {
			const double late = c ? p (Phase) / 360 + 1 : 0;
			double       w = .5 + .5 * blend (triangle (ahead (a, late)), triangle (ahead (b, late)), p (LFOMix) / 100);
			if (choice (SweepMode)) {
				w *= w;
			}
			const double g = svf_g (floor_hz * pow (top / floor_hz, w) / _rate), k = (1 - g) / (1 + g), x = c ? s.r : s.l;
			double       back = _last[c];
			if (on (FeedbackFilter)) {
				back = _high.run (_low.run (back, c), c);
			}
			double y = x + back * p (Feedback) / 101;
			if (on (Warmth)) {
				y = tanh (y);
			}
			for (int i = 0; i < n; ++i) {
				y = _turn[i].run (y, k, c);
			}
			_last[c] = y;
			/* at 50 % the notches are complete; a negative mix turns them into peaks */
			y = x * (1 - fabs (m)) + y * m;
			if (c) {
				s.r = y;
			} else {
				s.l = y;
			}
		}
	}
};

/* ---- Ringshifter ---- */

/** the signal and the same one 90 degrees later at any frequency, with two
 * chains of all passes (the numbers are those of O. Niemitalo) */
struct Quarter {
	double _x[8][2];
	double _y[8][2];
	double _last = 0;
	double re = 0;
	double im = 0;

	void start ()
	{
		for (int i = 0; i < 8; ++i) {
			for (int k = 0; k < 2; ++k) {
				_x[i][k] = 0;
				_y[i][k] = 0;
			}
		}
	}
	double stage (double x, int i, double a)
	{
		const double y = a * a * (x + _y[i][1]) - _x[i][1];
		_x[i][1]       = _x[i][0];
		_x[i][0]       = x;
		_y[i][1]       = _y[i][0];
		_y[i][0]       = y;
		return y;
	}
	void run (double x)
	{
		static const double a[] = { .6923878, .9360654322959, .9882295226860, .9987488452737, .4021921162426, .8561710882420, .9722909545651, .9952884791278 };
		double              u = x, v = x;
		for (int i = 0; i < 4; ++i) {
			u = stage (u, i, a[i]);
			v = stage (v, i + 4, a[i + 4]);
		}
		re    = _last;
		_last = u;
		im    = v;
	}
};

struct Ringshifter : Effect, RingshifterPorts {
	Quarter  _q[2];
	Line     _line[2];
	Cycle    _osc, _lfo;
	Follower _env;
	Glide    _glide;
	double   _back[2] = { 0, 0 };

	void start ()
	{
		_q[0].start ();
		_q[1].start ();
		_line[0].size (int (ms (2000)) + 8);
		_line[1].size (int (ms (2000)) + 8);
	}
	void set () { _env.set (ms (p (FollowerAttack)), ms (p (FollowerDecay))); }
	void run (Frame& s)
	{
		const int    m = choice (Mode);
		const double e = _env.run (loudest (s)), q = _lfo.step (speed (on (LFOSync), choice (LFONote), p (LFORate)));
		/* Symmetry moves the top of the triangle, Smooth takes its corners */
		const double c = .5 + p (LFOSymmetry) * .0049, t = q < c ? 2 * q / c - 1 : 1 - 2 * (q - c) / (1 - c);
		const double w = blend (t, sin (pi / 2 * t), p (LFOSmooth) / 100);
		const double f = p (Frequency) + p (EnvFollow) * e + p (LFODepth) * w, o = _osc.step (f / _rate), co = cos (2 * pi * o), si = sine (o);
		double       a = 0, b = 0;
		const double x = s.l + _back[0], y = s.r + _back[1];
		if (m < 2) {
			_q[0].run (x);
			_q[1].run (y);
			/* up and down: the sum and the difference of the two products */
			const double up = _q[0].re * co + _q[0].im * si, down = _q[1].re * co - _q[1].im * si;
			if (m == 0) {
				a = up;
				b = _q[1].re * co + _q[1].im * si;
			} else {
				a = up;
				b = down;
			}
		} else if (m == 2) {
			a = x * si;
			b = y * si;
		} else {
			a = x * _key.l * 2;
			b = y * _key.r * 2;
		}
		const double d = _glide.run (hi (1, ms (p (DelayTime))), pole (ms (50))), k = p (DelayLevel) / 100;
		const double u = _line[0].at (d), v = _line[1].at (d);
		_line[0].put (a);
		_line[1].put (b);
		_back[0] = u * p (Feedback) / 101;
		_back[1] = v * p (Feedback) / 101;
		a        = blend (a, u, k);
		b        = blend (b, v, k);
		const double h = (a + b) / 2, wide = p (StereoWidth) / 100, z = p (DryWet) / 100;
		s.l = blend (s.l, blend (h, a, wide), z);
		s.r = blend (s.r, blend (h, b, wide), z);
	}
};

/* ---- Rotor Cabinet ---- */

/** Two rotors: a horn above 800 Hz and a drum below. Each one comes closer and
 * goes away (its pitch), and looks at the microphone or not (its level) */
struct RotorCabinet : Effect, RotorCabinetPorts {
	Biquad _low[2], _high[2], _box, _top;
	Line   _horn, _drum;
	Cycle  _h, _d;
	double _hs = .8;
	double _ds = .7;

	void start ()
	{
		_horn.size (int (ms (20)));
		_drum.size (int (ms (20)));
	}
	void set ()
	{
		/* crossover, peak Hz, its dB, highest Hz */
		static const double types[6][4] = { { 800, 250, 3, 7000 }, { 900, 400, 2, 9000 }, { 200, 300, 2, 7000 }, { 700, 200, 2, 8000 }, { 800, 280, 5, 6000 }, { 800, 220, 4, 6500 } };
		const int           t = choice (Type);
		for (int i = 0; i < 2; ++i) {
			_low[i].low_pass (types[t][0] / _rate, .7071);
			_high[i].high_pass (types[t][0] / _rate, .7071);
		}
		_box.peak (types[t][1] / _rate, .9, types[t][2]);
		_top.low_pass (types[t][3] * (choice (MicPosition) ? .7 : 1) / _rate, .6);
	}
	void run (Frame& s)
	{
		const int    r = choice (Rotation);
		const double x = (s.l + s.r) / 2, to = r == 0 ? .8 : r == 1 ? 0 : p (MaxRate), a = hi (.05, p (Acceleration));
		/* the drum is heavy */
		_hs += pole (ms (900 / a)) * (to - _hs);
		_ds += pole (ms (2600 / a)) * (to * .87 - _ds);
		_meter[MeterHornSpeed] = _hs;
		_meter[MeterDrumSpeed] = _ds;
		_horn.put (_high[1].run (_high[0].run (x, 0), 0));
		_drum.put (_low[1].run (_low[0].run (x, 0), 0));
		const double h = _h.step (_hs / _rate), d = 1 - _d.step (_ds / _rate), ah = p (HornWidth) / 400, ad = p (DrumWidth) / 400;
		/* without the deflector the horn is a narrower beam */
		const double beam = on (Deflector) ? .45 : .7, b = p (Balance) / 100;
		double       y[2];
		for (int c = 0; c < 2; ++c) {
			const double u = sine (ahead (h, 1 + (c ? ah : -ah))), v = sine (ahead (d, 1 + (c ? ad : -ad)));
			const double k = _horn.at (ms (1.2 - .55 * u)) * (1 - beam * (.5 - .5 * u)), l = _drum.at (ms (1.5 - .4 * v)) * (1 - .35 * (.5 - .5 * v));
			y[c] = _top.run (_box.run (k * lo (1, 1 + b) * 1.2 + l * lo (1, 1 - b), c), c);
		}
		s.l = blend (s.l, y[0], p (Mix) / 100);
		s.r = blend (s.r, y[1], p (Mix) / 100);
	}
};

/* ---- Scanner Vibrato ---- */

/** A scanner that goes along a line of delays and back. C adds the sound that
 * does not move */
struct ScannerVibrato : Effect, ScannerVibratoPorts {
	Line  _line[2];
	Pole  _tone;
	Cycle _l, _r;

	void start ()
	{
		_line[0].size (int (ms (10)));
		_line[1].size (int (ms (10)));
		_tone.set (7000 / _rate);
	}
	void run (Frame& s)
	{
		static const double depths[] = { 0, .35, .35, .7, .7, 1.1, 1.1 };
		const int           t = choice (Type);
		if (t == 0) {
			return;
		}
		_line[0].put (s.l);
		_line[1].put (s.r);
		const double d = ms (depths[t]) * p (Depth) / 100 / 2, a = _l.step (p (RateLeft) / _rate), b = _r.step (p (RateRight) / _rate);
		const double x = triangle (a), y = triangle (ahead (b, p (StereoPhase) / 360));
		/* the scanner is quieter at the end of the line */
		const double l = _tone.low (_line[0].at (1 + d * (1 + x)), 0) * (1 - .06 * x), r = _tone.low (_line[1].at (1 + d * (1 + y)), 1) * (1 - .06 * y);
		s.l = t % 2 ? l : (s.l + l) * .6;
		s.r = t % 2 ? r : (s.r + r) * .6;
	}
};

/* ---- Spreader ---- */

struct Spreader : Effect, SpreaderPorts {
	Line   _line[2];
	Cycle  _l;
	Dice   _dice;
	double _to[2] = { 0, 0 };
	double _at[2] = { 0, 0 };

	void start ()
	{
		_line[0].size (int (ms (30)) + 256);
		_line[1].size (int (ms (30)) + 256);
	}
	void run (Frame& s)
	{
		_line[0].put (s.l);
		_line[1].put (s.r);
		const double was = _l._p, now = _l.step (p (Rate) / _rate), k = pole (_rate / (6 * p (Rate)));
		if (now < was) {
			_to[0] = _dice.both ();
			_to[1] = _dice.both ();
		}
		_at[0] += k * (_to[0] - _at[0]);
		_at[1] += k * (_to[1] - _at[1]);
		const double d = ms (4) * p (Intensity) / 100 / hi (1, sqrt (p (Rate))), m = p (Mix) / 100;
		const double l = _line[0].at (ms (6) + d * _at[0]), r = _line[1].at (ms (6) + choice (ChannelDelay) + d * _at[1]);
		s.l = blend (s.l, l, m);
		s.r = blend (s.r, r, m);
	}
};

/* ---- Tremolo ---- */

struct Tremolo : Effect, TremoloPorts {
	Cycle _cycle;

	double shape (double q) const
	{
		/* Symmetry: how long is the loud half. Smoothing: from a square to a sine */
		const double c = clamp (p (Symmetry) / 100, .02, .98), w = q < c ? q / c / 2 : .5 + (q - c) / (1 - c) / 2;
		const double k = hi (.02, p (Smoothing) / 100), y = clamp (sine (w) / k, -1, 1);
		return 1 - p (Depth) / 100 * (.5 - .5 * y);
	}
	void run (Frame& s)
	{
		const double q = ahead (_cycle.step (speed (on (Sync), choice (Note), p (Rate))), p (Offset) / 360);
		s.l *= shape (q);
		s.r *= shape (ahead (q, p (Phase) / 360));
	}
};

void
add_modulation (std::vector<Kind>& l)
{
	l.push_back (kind<Chorus> ());
	l.push_back (kind<Ensemble> ());
	l.push_back (kind<Flanger> ());
	l.push_back (kind<Microphaser> ());
	l.push_back (kind<ModulationDelay> ());
	l.push_back (kind<Phaser> ());
	l.push_back (kind<Ringshifter> ());
	l.push_back (kind<RotorCabinet> ());
	l.push_back (kind<ScannerVibrato> ());
	l.push_back (kind<Spreader> ());
	l.push_back (kind<Tremolo> ());
}

} // namespace OpenLogic
