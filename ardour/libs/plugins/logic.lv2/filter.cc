/*
 * OpenLogic - AutoFilter, Fuzz-Wah and the two EVOC 20
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include "effect.h"
#include "ports.h"
#include "voice.h"

namespace OpenLogic {

/** Triangle, Sine, Square, Saw Up, Saw Down
 * @param width where the first half ends, 0 to 1 */
static double
wave (int type, double p, double width)
{
	const double q = p < width ? p / width / 2 : .5 + (p - width) / (1 - width) / 2;
	switch (type) {
		case 0:
			return triangle (q);
		case 1:
			return sine (q);
		case 2:
			return q < .5 ? 1 : -1;
		case 3:
			return 2 * q - 1;
		default:
			return 1 - 2 * q;
	}
}

/* ---- AutoFilter ---- */

struct Autofilter : Effect, AutofilterPorts {
	Svf      _one[2], _two[2];
	Pole     _pole, _bass;
	Follower _env;
	Cycle    _cycle;
	double   _y = 0;
	int      _part = 0;

	void start () { _bass.set (150 / _rate); }
	void set () { _env.set (ms (1), ms (30)); }
	/** attack, decay and release: open at the threshold */
	void envelope (double level)
	{
		const bool open = level > p (Threshold);
		if (open && (_part == 0 || _part == 3)) {
			_part = 1;
			if (on (Retrigger)) {
				_cycle._p = 0;
			}
		} else if (!open) {
			_part = _y > .0001 ? 3 : 0;
		}
		if (_part == 1) {
			_y += 1 / hi (1, ms (p (Attack)));
			if (_y >= 1) {
				_y    = 1;
				_part = 2;
			}
		} else if (_part == 2) {
			_y += pole (ms (p (Decay)) / 3) * (p (Sustain) / 100 - _y);
		} else if (_part == 3) {
			_y -= pole (ms (p (Release)) / 3) * _y;
		}
	}
	double pass (double x, int c, double f)
	{
		const int    t = choice (Type);
		const double g = svf_g (f), r = p (Resonance) / 100, k = 1.414 - 1.37 * r;
		double       y = x;
		if (t == 4) {
			_one[c].run (x, g, 2 - 1.9 * r);
			/* 6 dB: the low pass and what the second pole took away */
			y = _one[c].low + _one[c].band;
		} else if (t == 5) {
			_one[c].run (x, g, k);
			y = _one[c].low;
		} else if (t == 6) {
			_one[c].run (x, g, k);
			_two[c].run (_one[c].low, g, 1.8);
			y = _two[c].low + _two[c].band * .9;
		} else if (t == 7) {
			_one[c].run (x, g, 1.85 - .3 * r);
			_two[c].run (_one[c].low, g, .77 - .73 * r);
			y = _two[c].low;
		} else {
			_one[c].run (x, g, k);
			y = t == 0 ? _one[c].high : t == 1 ? _one[c].band * k : x + _one[c].band * k * (1 + 3 * r);
		}
		/* the resonance takes the bass away, and Fatness gives it back */
		return y + _bass.low (x - y, c) * p (Fatness) / 100;
	}
	double dirt (double x, double drive) const
	{
		return on (Distortion) && drive > 0 ? tanh (x * (1 + drive / 20)) / (1 + drive / 60) : x;
	}
	void run (Frame& s)
	{
		const double level = _env.run (on (SideChain) ? loudest (_key) : loudest (s));
		envelope (to_db (level));
		_meter[MeterEnvelope] = _y * 100;
		const double q = _cycle.step (speed (on (LFOSync), choice (LFONote), p (LFORate)));
		const Frame  dry = Frame (s.l, s.r);
		if (on (Filter)) {
			/* Dynamic: how much the level of the sound counts */
			const double e = _y * blend (1, lo (1, level * 2), p (Dynamic) / 100) * p (FilterEnvelope) / 100;
			const double w = p (PulseWidth) / 100, m = p (FilterLFO) / 200, u = q + p (StereoPhase) / 360;
			const double a = p (Cutoff) / 100 + e, spread = p (Spread) * .1;
			const int    t = choice (Waveform);
			const double fl = 20 * pow (1000, clamp (a - spread + m * wave (t, q, w), 0, 1)) / _rate;
			const double fr = 20 * pow (1000, clamp (a + spread + m * wave (t, u - floor (u), w), 0, 1)) / _rate;
			s.l = dirt (pass (dirt (s.l, p (PreFilter)), 0, fl), p (PostFilter));
			s.r = dirt (pass (dirt (s.r, p (PreFilter)), 1, fr), p (PostFilter));
		}
		const double o = from_db (p (MainOut)), d = p (DrySignal) / 100;
		s.l = s.l * o + dry.l * d;
		s.r = s.r * o + dry.r * d;
	}
};

/* ---- Fuzz-Wah ---- */

struct FuzzWah : Effect, FuzzWahPorts {
	Svf        _wah[2];
	Oversample _over[2];
	Biquad     _tone;
	Pole       _dc, _cut;
	Follower   _env, _squeeze;

	void start ()
	{
		_over[0].start ();
		_over[1].start ();
		_dc.set (15 / _rate);
		_cut.set (90 / _rate);
		_squeeze.set (ms (2), ms (150));
	}
	void set ()
	{
		_env.set (ms (p (Attack)), ms (p (Release)));
		_tone.low_pass (p (FuzzTone) / _rate, .7071);
	}
	double wah (double x, int c, double g, double q)
	{
		const int t = choice (WahType);
		_wah[c].run (x, g, 1 / q);
		/* what the peak has over the rest */
		const double level = from_db (p (WahLevel)) * (on (AutoGain) ? 1.6 / sqrt (q) : 1);
		if (t == 2) {
			return _wah[c].low * level;
		}
		if (t == 3) {
			return (_wah[c].band + x * .25) * level;
		}
		return (_wah[c].band * (t ? 1.2 : 1) + (t ? _wah[c].low * .3 : 0)) * level;
	}
	double fuzz (double x, int c)
	{
		_over[c].up (_cut.high (x, c) * from_db (p (FuzzGain)));
		for (int i = 0; i < 4; ++i) {
			/* two transistors: one half breaks before the other */
			const double y = _over[c]._x[i];
			_over[c]._x[i] = y > 0 ? 1 - exp (-y) : -.7 * (1 - exp (y / .7));
		}
		return _tone.run (_dc.high (_over[c].down (), c), c) * .5;
	}
	void run (Frame& s)
	{
		/* lowest and highest Hz, Q */
		static const double types[4][3] = { { 420, 1700, 6 }, { 320, 2300, 4 }, { 280, 3200, 5 }, { 250, 2600, 5 } };
		const double        level = _env.run (on (SideChain) ? loudest (_key) : loudest (s));
		const bool          first = choice (Order) == 1;
		const int           t = choice (WahType);
		const double        pos = clamp (p (PedalPosition) / 100 + lo (1, level * 2.5) * p (Depth) / 100, 0, 1);
		const double        g = svf_g (types[t][0] * pow (types[t][1] / types[t][0], pos) / _rate), q = types[t][2] * p (RelativeQ);
		for (int i = 0; i < 2; ++i) {
			if ((i == 0) == first) {
				if (on (Wah)) {
					s.l = wah (s.l, 0, g, q);
					s.r = wah (s.r, 1, g, q);
				}
			} else if (on (Fuzz)) {
				s.l = fuzz (s.l, 0);
				s.r = fuzz (s.r, 1);
			}
			if (i == 0 && on (Comp)) {
				const double r = from_db (compression (to_db (_squeeze.run (loudest (s))), -24, p (CompRatio), 6) * .7);
				s.l *= r;
				s.r *= r;
			}
		}
	}
};

/* ---- EVOC 20 ---- */

/** the centre of a band and how narrow it has to be for that many of them */
static double
band_centre (double lowest, double highest, int bands, int i)
{
	return lowest * pow (hi (highest, lowest * 1.5) / lowest, i / double (bands - 1));
}

static double
band_q (double lowest, double highest, int bands, double resonance)
{
	const double r = pow (hi (highest, lowest * 1.5) / lowest, 1 / double (bands - 1));
	return sqrt (r) / (r - 1) * (1 + 3 * resonance / 100);
}

/** Up to 20 band passes with two sets of faders and a crossfade between them */
struct Evoc20Filterbank : Effect, Evoc20FilterbankPorts {
	enum { Most = 20 };

	Svf    _f[20][2][2];
	double _g[20];
	double _k = 1;
	Cycle  _move, _swap;
	double _amount[20];
	double _pan[20];
	int    _n = 5;
	int    _tick = 0;

	double fader (int curve, int i) const
	{
		const double x = i / double (_n - 1);
		switch (curve) {
			case 0:
				return 1;
			case 1:
				return (1 - x) * (1 - x);
			case 2:
				return x * x;
			case 3:
				return i % 2 == 0 ? 1 : 0;
			case 4:
				return i % 2;
			case 5:
				return 1 - fabs (2 * x - 1);
			case 6:
				return fabs (2 * x - 1);
			default:
				return (3 - i % 4) / 3.;
		}
	}
	void start ()
	{
		for (int i = 0; i < Most; ++i) {
			_amount[i] = 0;
			_pan[i]    = 0;
			_g[i]      = 0;
		}
	}
	void set () { tune (0, 0); }
	void tune (double shift, double swing)
	{
		_n = int (clamp (choice (Bands), 5, 20));
		const double a = p (Lowest), b = p (Highest), q = band_q (a, b, _n, p (Resonance)), k = pow (2, (p (FormantShift) + shift) / 12);
		const double fade = clamp (p (FadeAB) / 100 + swing, 0, 1), one = from_db (p (BoostA)), two = from_db (p (BoostB));
		_k = 1 / q;
		for (int i = 0; i < _n; ++i) {
			_g[i]      = svf_g (lo (.45, band_centre (a, b, _n, i) * k / _rate));
			_amount[i] = blend (fader (choice (CurveA), i) * one, fader (choice (CurveB), i) * two, fade);
			_pan[i]    = (i % 2 ? 1 : -1) * p (StereoWidth) / 100;
		}
	}
	double pass (Svf& f, double x, int i) const
	{
		f.run (x, _g[i], _k);
		return f.band * _k;
	}
	void run (Frame& s)
	{
		const double a = _move.step (speed (true, choice (LFOShiftNote), 1)), b = _swap.step (speed (true, choice (LFOFadeNote), 1));
		if (++_tick >= 32) {
			_tick = 0;
			if (p (LFOShiftIntensity) > 0 || p (LFOFadeIntensity) > 0) {
				tune (triangle (a) * p (LFOShiftIntensity), triangle (b) * p (LFOFadeIntensity) / 200);
			}
		}
		double l = 0, r = 0;
		for (int i = 0; i < _n; ++i) {
			double x = pass (_f[i][0][0], s.l, i), y = pass (_f[i][1][0], s.r, i);
			if (choice (Slope)) {
				x = pass (_f[i][0][1], x, i) * 1.4;
				y = pass (_f[i][1][1], y, i) * 1.4;
			}
			l += x * _amount[i] * lo (1, 1 - _pan[i]);
			r += y * _amount[i] * lo (1, 1 + _pan[i]);
		}
		const double g = from_db (p (Level));
		s.l = on (Overdrive) ? tanh (l * g * 2) : l * g;
		s.r = on (Overdrive) ? tanh (r * g * 2) : r * g;
	}
};

/** Vocoder: the bands of the voice open those of an oscillator that follows
 * its pitch, or of the side chain */
struct Evoc20Trackoscillator : Effect, Evoc20TrackoscillatorPorts {
	enum { Most = 20 };

	Biquad   _ana[20][2], _syn[20][2];
	Follower _env[20];
	Finder   _finder;
	Dice     _dice;
	Cycle    _carrier, _modulator;
	Pole     _air;
	Follower _hiss, _body;
	double   _note = 45;
	double   _wanted = 45;
	int      _n = 5;

	void start ()
	{
		_finder.start (_rate);
		_air.set (5000 / _rate);
		_hiss.set (ms (2), ms (25));
		_body.set (ms (2), ms (25));
	}
	void set ()
	{
		_n = int (clamp (choice (Bands), 5, 20));
		const double a = p (Lowest), b = p (Highest), q = band_q (a, b, _n, p (Resonance)), middle = sqrt (a * b);
		for (int i = 0; i < _n; ++i) {
			const double f = band_centre (a, b, _n, i), g = middle * pow (f / middle, 1 + p (FormantStretch) * .5) * pow (2, p (FormantShift) / 12);
			for (int k = 0; k < 2; ++k) {
				_ana[i][k].band_pass (f / _rate, q);
				_syn[i][k].band_pass (g / _rate, q);
			}
			_env[i].set (ms (p (Attack)), ms (p (Release)));
		}
	}
	void run (Frame& s)
	{
		const double x = (s.l + s.r) / 2;
		if (_finder.run (x) && _finder._hz > 0) {
			_wanted = clamp (note_of (_finder._hz, 440), 12, 108);
		}
		_meter[MeterPitchNow] = _finder._hz;
		double to = on (TrackPitch) ? _wanted : p (Pitch);
		if (on (PitchQuantize)) {
			to = floor (to + .5);
		}
		_note += pole (ms (p (Glide)) / 3) * (to - _note);

		double c = 0, d = 0;
		if (choice (SynthesisIn)) {
			c = _key.l;
			d = _key.r;
		} else {
			/* FM with one modulator: rich in harmonics, as a vocoder needs */
			const double f = hz_of (_note + p (Tune) / 100, 440) / _rate, index = lo (p (FMInt), .3 / (f * hi (1, p (FMRatio))));
			const double m = sine (_modulator.step (f * p (FMRatio)));
			c = sine (_carrier.step (f) + m * index / (2 * pi)) * .7;
			d = c;
		}
		/* without voice, the noise of the consonants */
		const double low = _air.low (x, 0), hiss = _hiss.run (fabs (x - low)), body = _body.run (fabs (low));
		const double u = clamp (hiss / hi (body, 1e-6) * (.4 + 4 * p (UVSensitivity) / 100) - .6, 0, 1) * p (UVLevel) / 100;
		const double noise = _dice.both () * u;
		c += noise;
		d += noise;

		double l = 0, r = 0, heard = 0;
		for (int i = 0; i < _n; ++i) {
			const double v = _ana[i][1].run (_ana[i][0].run (x, 0), 0);
			if (!on (Freeze)) {
				_env[i].run (fabs (v));
			}
			heard += v;
			const double e = _env[i]._y * 6, w = (i % 2 ? 1 : -1) * p (StereoWidth) / 100;
			l += _syn[i][1].run (_syn[i][0].run (c, 0), 0) * e * lo (1, 1 - w);
			r += _syn[i][1].run (_syn[i][0].run (d, 1), 1) * e * lo (1, 1 + w);
		}
		const double g = from_db (p (Level));
		const int    m = choice (Signal);
		s.l = (m == 0 ? l : m == 1 ? c * .5 : heard) * g;
		s.r = (m == 0 ? r : m == 1 ? d * .5 : heard) * g;
	}
};

void
add_filter (std::vector<Kind>& l)
{
	l.push_back (kind<Autofilter> ());
	l.push_back (kind<FuzzWah> ());
	l.push_back (kind<Evoc20Filterbank> ());
	l.push_back (kind<Evoc20Trackoscillator> ());
}

} // namespace OpenLogic
