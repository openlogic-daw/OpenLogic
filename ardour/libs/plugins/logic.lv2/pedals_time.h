/*
 * OpenLogic - the pedals that repeat and move the sound: delays, Spring Box,
 * choruses, flangers, phasers, tremolos and rotors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include "parts.h"
#include "pedal_ports.h"

namespace OpenLogic {

/** A delay with up to 200 % of feedback: it grows until its parts give no more */
struct EchoLine {
	Line      _line[2];
	Glide     _glide;
	Backwards _back;
	Pole      _dc;
	double    _rate = 48000;

	/** 4 seconds, or 2 backwards */
	void start (double rate)
	{
		_rate = rate;
		_line[0].size (int (rate * 4.1));
		_line[1].size (int (rate * 4.1));
		_dc.set (15 / rate);
	}
	Frame hear (double samples, bool reverse)
	{
		if (reverse) {
			const double n = clamp (samples, _rate * .02, _rate * 2);
			return _back.run (_line[0], _line[1], n, lo (n / 4, _rate * .01));
		}
		const double d = _glide.run (clamp (samples, 1, _rate * 4), pole (_rate * .06));
		return Frame (_line[0].at (d), _line[1].at (d));
	}
	void put (double l, double r)
	{
		_line[0].put (1.25 * tanh (_dc.high (l, 0) * .8));
		_line[1].put (1.25 * tanh (_dc.high (r, 1) * .8));
	}
};

/* ---- Blue Echo ---- */

struct BlueEcho : Effect, BlueEchoPorts {
	EchoLine _echo;
	Pole     _dark, _cut;
	double   _open = 1;

	void start () { _echo.start (_rate); }
	void set ()
	{
		_dark.set (3400 / _rate);
		_cut.set ((choice (ToneCut) == 1 ? 350 : 1200) / _rate);
	}
	void run (Frame& s)
	{
		Frame     y = _echo.hear (on (Sync) ? time (choice (Note)) : ms (p (Time)), false);
		const int t = choice (ToneCut);
		y.l = _dark.low (y.l, 0);
		y.r = _dark.low (y.r, 1);
		if (t == 1) {
			y.l = _cut.high (y.l, 0);
			y.r = _cut.high (y.r, 1);
		} else if (t == 2) {
			y.l = _cut.low (y.l, 0);
			y.r = _cut.low (y.r, 1);
		}
		const double f = p (Repeats) / 100, m = p (Mix) / 100;
		_echo.put (s.l + y.l * f, s.r + y.r * f);
		/* Mute: the repeats go on, but are not heard */
		_open += pole (ms (5)) * ((on (Mute) ? 0 : 1) - _open);
		s.l = s.l * (1 - m) + y.l * m * _open;
		s.r = s.r * (1 - m) + y.r * m * _open;
	}
};

/* ---- Spring Box ---- */

/** A wave in a spring: the higher a sound is, the later it comes, and it goes
 * from one end to the other. Many all passes and a delay */
struct Coil {
	enum { Stages = 24, Longest = 24 };

	Line   _line;
	double _v[24][24];
	Pole   _top;
	int    _n = 6;
	int    _i = 0;

	/** @param hz where the sound cannot follow */
	void start (double rate, double hz)
	{
		_line.size (int (rate * .08));
		_n = int (clamp (floor (rate / hz / 2 + .5), 1, Longest));
		_i = 0;
		for (int k = 0; k < Stages; ++k) {
			for (int j = 0; j < Longest; ++j) {
				_v[k][j] = 0;
			}
		}
	}
	double run (double x, double late, double bend, double back)
	{
		double y = _line.at (late);
		_i = (_i + 1) % _n;
		for (int k = 0; k < Stages; ++k) {
			const double was = _v[k][_i], v = y - bend * was;
			_v[k][_i] = v;
			y         = bend * v + was;
		}
		y = _top.low (y, 0);
		_line.put (x + y * back);
		return y;
	}
};

struct SpringBox : Effect, SpringBoxPorts {
	Coil   _coil[3];
	Biquad _tone;
	Pole   _bass;
	double _late[3] = { 1000, 1000, 1000 };
	double _loss[3] = { 0, 0, 0 };
	double _bend = .6;

	void start ()
	{
		_coil[0].start (_rate, 4200);
		_coil[1].start (_rate, 3900);
		_coil[2].start (_rate, 4600);
	}
	void set ()
	{
		/* ms of the first spring, how much it bends, highest Hz, how long */
		static const double styles[5][4] = { { 34, .58, 4500, 1 }, { 27, .4, 5200, .7 }, { 41, .66, 3300, 1.2 }, { 31, .55, 8500, 1 }, { 38, .72, 5000, 1.8 } };
		static const double times[] = { .9, 1.8, 3.4 };
		static const double sizes[] = { 1, 1.21, .87 };
		const int           m = choice (Style);
		_bend = styles[m][1];
		_bass.set (110 / _rate);
		_tone.shelf (1500 / _rate, .6, p (Tone) * .24, 1);
		for (int i = 0; i < 3; ++i) {
			const double t = styles[m][0] * sizes[i];
			_late[i] = ms (t);
			_loss[i] = pow (10, -3 * t / 1000 / (times[choice (Time)] * styles[m][3])) * (i % 2 ? -1 : 1);
			_coil[i]._top.set (styles[m][2] / _rate);
		}
	}
	void run (Frame& s)
	{
		const double x = _bass.high ((s.l + s.r) / 2, 0), a = _coil[0].run (x, _late[0], _bend, _loss[0]);
		const double b = _coil[1].run (x, _late[1], _bend, _loss[1]), c = _coil[2].run (x, _late[2], _bend, _loss[2]), m = p (Mix) / 100;
		s.l = blend (s.l, _tone.run (a + .5 * c, 0) * .8, m);
		s.r = blend (s.r, _tone.run (b + .5 * c, 1) * .8, m);
	}
};

/* ---- Tie Dye Delay ---- */

/** Backwards. Input Listen begins a new piece when a note begins */
struct TieDyeDelay : Effect, TieDyeDelayPorts {
	EchoLine _echo;
	Pole     _tone, _bass;
	Follower _fast, _slow;
	double   _rest = 0;

	void start ()
	{
		_echo.start (_rate);
		_fast.set (ms (1), ms (30));
		_slow.set (ms (60), ms (120));
	}
	void set ()
	{
		_tone.set ((choice (Type) ? 1500 * pow (12, p (Tone) / 100) : 300 * pow (16, p (Tone) / 100)) / _rate);
		_bass.set ((choice (Type) ? 220 : 40) / _rate);
	}
	void run (Frame& s)
	{
		const double a = _fast.run (loudest (s)), b = _slow.run (loudest (s));
		_rest -= 1;
		if (on (InputListen) && _rest <= 0 && a > .01 && a > 2.5 * b) {
			_rest = ms (120);
			_echo._back._again = true;
		}
		Frame y = _echo.hear (on (Sync) ? time (choice (Note)) : ms (p (Time)), true);
		y.l = _bass.high (_tone.low (y.l, 0), 0);
		y.r = _bass.high (_tone.low (y.r, 1), 1);
		const double f = p (Feedback) / 100, m = p (Mix) / 100;
		_echo.put (s.l + y.l * f, s.r + y.r * f);
		s.l = blend (s.l, y.l, m);
		s.r = blend (s.r, y.r, m);
	}
};

/* ---- Tru-Tape Delay ---- */

struct TruTapeDelay : Effect, TruTapeDelayPorts {
	EchoLine _echo;
	Biquad   _high, _low;
	Cycle    _wow, _flutter;

	void start () { _echo.start (_rate); }
	void set ()
	{
		_high.low_pass (p (HiCut) / _rate, .7071);
		_low.high_pass (p (LoCut) / _rate, .7071);
	}
	void run (Frame& s)
	{
		const double w = p (Flutter) / 100 * (ms (.9) * sine (_wow.step (.7 / _rate)) + ms (.12) * sine (_flutter.step (6.3 / _rate)));
		Frame        y = _echo.hear ((on (Sync) ? time (choice (Note)) : ms (p (Time))) + w, choice (Mode) == 1);
		/* the head saturates: more level, but not louder */
		const double g = from_db (18 * p (Dirt) / 100);
		y.l = _low.run (_high.run (tanh (y.l * g) / sqrt (g), 0), 0);
		y.r = _low.run (_high.run (tanh (y.r * g) / sqrt (g), 1), 1);
		/* a quiet sound gets louder in the head, but not at each repeat */
		const double f = p (Feedback) / 100 / sqrt (g), m = p (Mix) / 100;
		_echo.put (s.l + y.l * f, s.r + y.r * f);
		s.l = blend (s.l, y.l, m);
		s.r = blend (s.r, y.r, m);
	}
};

/* ---- choruses ---- */

struct HeavenlyChorus : Effect, HeavenlyChorusPorts {
	Line   _line[2];
	Cycle  _cycle;
	Biquad _top;
	double _last[2] = { 0, 0 };

	void start ()
	{
		_line[0].size (int (ms (60)));
		_line[1].size (int (ms (60)));
	}
	void set () { _top.shelf (3500 / _rate, .7071, on (Bright) ? 6 : -4, 1); }
	void run (Frame& s)
	{
		const double q = _cycle.step (speed (on (Sync), choice (Note), p (Rate))), d = ms (5) * p (Depth) / 100, f = p (Feedback) / 110;
		_line[0].put (s.l + _last[0] * f);
		_line[1].put (s.r + _last[1] * f);
		double y[2];
		for (int c = 0; c < 2; ++c) {
			/* Density: more copies, each one at another place */
			double sum = 0, level = 0, all = 0;
			for (int i = 0; i < 4; ++i) {
				const double g = i ? clamp (p (Density) / 100 * 3 - i + 1, 0, 1) : 1;
				sum += g * _line[c].at (ms (8 + 4.7 * i) + d * sine (ahead (q, i * .25 + c * .125)));
				level += g * g;
				all += g;
			}
			/* what comes back can never be more than what went */
			_last[c] = sum / all;
			y[c]     = _top.run (sum / sqrt (level), c);
		}
		s.l = (s.l + y[0]) * .7;
		s.r = (s.r + y[1]) * .7;
	}
};

struct RetroChorus : Effect, RetroChorusPorts {
	Line  _line[2];
	Cycle _cycle;
	Pole  _dark;

	void start ()
	{
		_line[0].size (int (ms (30)));
		_line[1].size (int (ms (30)));
		_dark.set (6500 / _rate);
	}
	void run (Frame& s)
	{
		_line[0].put (s.l);
		_line[1].put (s.r);
		/* the faster, the shorter: the pitch moves about the same */
		const double r = speed (on (Sync), choice (Note), p (Rate)), q = _cycle.step (r), d = ms (3) * p (Depth) / 100 / hi (1, r * _rate);
		s.l = (s.l + _dark.low (_line[0].at (ms (7) + d * triangle (q)), 0)) * .7;
		s.r = (s.r + _dark.low (_line[1].at (ms (7) - d * triangle (q)), 1)) * .7;
	}
};

/* ---- flangers ---- */

struct FlangeFactory : Effect, FlangeFactoryPorts {
	Comb   _comb;
	Cycle  _cycle;
	Biquad _low, _high;

	void start () { _comb.start (_rate); }
	void set ()
	{
		_low.high_pass (p (Low) / _rate, .7071);
		_high.low_pass (hi (p (High), p (Low) * 1.1) / _rate, .7071);
	}
	/** how far the delay goes at a place of the wave, -1 to 1 */
	double move (double q) const
	{
		static const int waves[] = { 1, 0, 3, 4 };
		/* Shape moves the top of the wave, Curve bends its way there */
		const double w = wave (waves[choice (Wave)], q, .5 + p (Shape) * .0045);
		return 2 * pow (.5 + .5 * w, pow (2, p (Curve) / 50)) - 1;
	}
	void run (Frame& s)
	{
		const double q = _cycle.step (speed (on (Sync), choice (Note), p (Rate))), d = .95 * p (Depth) / 100, t = ms (p (Manual)), m = p (Mix) / 100;
		const Frame  y = _comb.run (s, t * (1 + d * move (q)), t * (1 + d * move (ahead (q, .25))), p (Reso) / 105);
		s.l = blend (s.l, _high.run (_low.run (y.l, 0), 0), m);
		s.r = blend (s.r, _high.run (_low.run (y.r, 1), 1), m);
	}
};

struct RoboFlanger : Effect, RoboFlangerPorts {
	Comb  _comb;
	Cycle _cycle;

	void start () { _comb.start (_rate); }
	void run (Frame& s)
	{
		const double q = _cycle.step (speed (on (Sync), choice (Note), p (Rate))), d = .95 * p (Depth) / 100, t = ms (p (Manual));
		const double a = t * (1 + d * triangle (q));
		const Frame  y = _comb.run (s, a, a, -p (Feedback) / 105);
		s.l = (s.l + y.l) * .7;
		s.r = (s.r + y.r) * .7;
	}
};

/* ---- phasers ---- */

struct PhaseTripper : Effect, PhaseTripperPorts {
	Notches _notches;
	Cycle  _cycle;

	void run (Frame& s)
	{
		const double q = _cycle.step (speed (on (Sync), choice (Note), p (Rate)));
		const double g = svf_g (750 * pow (2, 3 * p (Depth) / 100 * sine (q)) / _rate), f = p (Feedback) / 108;
		s.l = _notches.run (s.l, 0, 6, g, f);
		s.r = _notches.run (s.r, 1, 6, g, f);
	}
};

/** Two phasers, and how much of each one */
struct Phaze2 : Effect, Phaze2Ports {
	enum { Next = Phaser2Note - Phaser1Note };

	Notches _notches[2];
	Cycle  _cycle[2];
	Biquad _tone[2];

	void set ()
	{
		_tone[0].shelf (1200 / _rate, .5, p (Phaser1Tone) * .12, 1);
		_tone[1].shelf (1200 / _rate, .5, p (Phaser2Tone) * .12, 1);
	}
	void run (Frame& s)
	{
		double l[2];
		double r[2];
		for (int i = 0; i < 2; ++i) {
			const int    o = i * Next, n = choice (Phaser1Order + o);
			const double q = _cycle[i].step (speed (on (Sync), choice (Phaser1Note + o), p (Phaser1Rate + o)));
			const double a = p (Phaser1SweepFloor + o), b = p (Phaser1SweepCeiling + o), f = p (Phaser1Feedback + o) / 108;
			const double g = svf_g (a * pow (b / a, .5 + .5 * triangle (q)) / _rate);
			l[i] = _tone[i].run (_notches[i].run (s.l, 0, n, g, f), 0);
			r[i] = _tone[i].run (_notches[i].run (s.r, 1, n, g, f), 1);
		}
		s.l = blend (l[0], l[1], p (OutputMix) / 100);
		s.r = blend (r[0], r[1], p (OutputMix) / 100);
	}
};

struct RotoPhase : Effect, RotoPhasePorts {
	Notches _notches;
	Cycle  _cycle;

	void run (Frame& s)
	{
		const bool   modern = choice (Type) == 1;
		const double q = _cycle.step (speed (on (Sync), choice (Note), p (Rate))), k = p (Intensity) / 100;
		/* the lamp of the old one is quick to light and slow to go out */
		const double w = modern ? triangle (q) : 2 * pow (.5 + .5 * sine (q), 1.8) - 1, v = modern ? triangle (ahead (q, .25)) : w;
		const int    n = modern ? 10 : 6;
		s.l = _notches.run (s.l, 0, n, svf_g ((modern ? 900 : 620) * pow (2, 2.6 * k * w) / _rate), k * (modern ? .75 : .45));
		s.r = _notches.run (s.r, 1, n, svf_g ((modern ? 900 : 620) * pow (2, 2.6 * k * v) / _rate), k * (modern ? .75 : .45));
	}
};

/* ---- Roswell Ringer ---- */

struct RoswellRinger : Effect, RoswellRingerPorts {
	Cycle  _osc;
	double _last[2] = { 0, 0 };

	void run (Frame& s)
	{
		const double c = (p (FreqCoarse) + 100) / 200, f = choice (Type) ? pow (2, 12.3 * c + p (FreqFine) / 6) : hi (0, 5000 * c + 20 * p (FreqFine));
		const double w = sine (_osc.step (f / _rate)), b = p (Feedback) / 105, m = p (Mix) / 100;
		_last[0] = (s.l + _last[0] * b) * w;
		_last[1] = (s.r + _last[1] * b) * w;
		s.l      = blend (s.l, _last[0], m);
		s.r      = blend (s.r, _last[1], m);
	}
};

/* ---- Spin Box ---- */

struct SpinBox : Effect, SpinBoxPorts {
	Rotors _rotors;
	Shaper _shape;
	Biquad _box, _top;

	void start ()
	{
		_rotors.start (_rate);
		_shape.start (_rate);
	}
	void set ()
	{
		/* crossover, peak Hz, its dB, highest Hz */
		static const double types[4][4] = { { 800, 250, 4, 6500 }, { 800, 420, 2, 9500 }, { 250, 300, 3, 7000 }, { 700, 200, 2, 8000 } };
		const int           t = choice (Cabinet);
		_rotors.split (types[t][0]);
		_box.peak (types[t][1] / _rate, .9, types[t][2]);
		_top.low_pass (types[t][3] * (on (Bright) ? 1.6 : 1) / _rate, .6);
	}
	void run (Frame& s)
	{
		const int    t = choice (Cabinet), v = choice (Speed);
		const double g = from_db (p (Drive)), x = _shape.run ((s.l + s.r) / 2, 0, Shaper::Tube, g, 0) / sqrt (g);
		/* Split: the microphones are farther from each other */
		_rotors.run (x, v == 0 ? .8 : v == 1 ? 0 : p (FastRate), p (Response), t == 3 ? .25 : .14, t == 3 ? .2 : .08, .55, on (Bright) ? 1.5 : 1.2, 1);
		s.l = _top.run (_box.run (_rotors._y[0], 0), 0);
		s.r = _top.run (_box.run (_rotors._y[1], 1), 1);
	}
};

/* ---- The Vibe ---- */

struct TheVibe : Effect, TheVibePorts {
	Scanner _scanner;
	Cycle   _cycle;

	void start () { _scanner.start (_rate); }
	void run (Frame& s)
	{
		const double q = _cycle.step (speed (on (Sync), choice (Note), p (Rate)));
		_scanner.run (s, choice (Type), p (Depth) / 100, q, q);
	}
};

/* ---- tremolos ---- */

/** an oscillator that finds its place in the bar again */
struct Locked {
	double _q = 0;
	bool   _new = true;

	double alone (double by)
	{
		_q += by;
		_q -= floor (_q);
		return _q;
	}
	/** @param to where it should be now */
	double follow (double by, double to)
	{
		if (_new) {
			_new = false;
			_q   = to;
			return _q;
		}
		const double e = to - _q - by;
		_q += by + .002 * (e - floor (e + .5));
		_q -= floor (_q);
		return _q;
	}
};

struct TotalTremolo : Effect, TotalTremoloPorts {
	Locked   _osc;
	Follower _soft;
	double   _times = 1;

	void set () { _soft.set (ms (.2 + .3 * p (Smoothing)), ms (.2 + .3 * p (Smoothing))); }
	void run (Frame& s)
	{
		/* these two are for the foot: it goes there little by little, and comes back */
		const double to = on (SpeedUp) ? 4 : on (SlowDown) ? .1 : 1;
		_times += pole (ms (to == 1 ? 250 : 900)) * (to - _times);
		if (to == 1 && fabs (_times - 1) < .002) {
			_times = 1;
		}
		const double k = choice (Speed) == 0 ? .5 : choice (Speed) == 1 ? 1 : 2, by = speed (on (Sync), choice (Note), p (Rate)) * k;
		double       q;
		if (on (Sync) && _times == 1) {
			const double b = _beat / beats (choice (Note)) * k;
			q = _osc.follow (by, b - floor (b));
		} else {
			q = _osc.alone (by * _times);
		}
		/* Wave: from a sine to a square */
		const double w = clamp (sine (ahead (q, .25)) / (1 - .98 * p (Wave) / 100), -1, 1);
		const double g = _soft.run (1 - p (Depth) / 100 * (.5 - .5 * w)) * from_db (p (Volume));
		s.l *= g;
		s.r *= g;
	}
};

struct TremOTone : Effect, TremOTonePorts {
	Locked _osc;

	void run (Frame& s)
	{
		const double by = speed (on (Sync), choice (Note), p (Rate)), q = on (Sync) ? _osc.follow (by, song (choice (Note))) : _osc.alone (by);
		const double g = (1 - p (Depth) / 100 * (.5 - .5 * sine (ahead (q, .25)))) * from_db (p (Level));
		s.l *= g;
		s.r *= g;
	}
};

} // namespace OpenLogic
