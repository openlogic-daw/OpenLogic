/*
 * OpenLogic - Compressor, Expander, limiters, Noise Gate, Enveloper, DeEsser 2 and Multipressor
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "effect.h"
#include "ports.h"

namespace OpenLogic {

struct Compressor : Effect, CompressorPorts {
	double _ratio = 1, _knee = 0, _rms = 1, _attack = 1, _release = 50, _slow = 0, _colour = 0, _makeup = 1, _input = 1, _ceiling = 1;
	double _square = 0, _gain = 0, _long = 0, _average = 0, _peak = 0, _fall = 0;
	bool   _back = false;
	Frame  _last;
	Biquad _filter;

	void start ()
	{
		_average = pole (ms (1000));
		_fall    = 1 - pole (ms (50));
		_meter[MeterInput]  = -60;
		_meter[MeterOutput] = -60;
	}
	void set ();
	void run (Frame&);
	/** harmonics of the circuit, the even ones too */
	double colour (double x) const { return _colour > 0 ? x + _colour * (tanh (x * 1.5 + .2) - .19738 - x) : x; }
};

struct Expander : Effect, ExpanderPorts {
	Follower _env;
	double   _makeup = 0, _square = 0, _rms = 1;

	void   start () { _rms = pole (ms (10)); }
	void   set ();
	void   run (Frame&);
	double boost (double) const;
};

struct TruePeak {
	double _x[2][3] = { { 0, 0, 0 }, { 0, 0, 0 } };
	double run (double, int);
};

struct Limiter : Effect, LimiterPorts {
	Line     _line[2];
	Ahead    _ahead;
	TruePeak _peak;
	int      _n = 0;
	double   _in = 1, _out = 1, _back = 1, _was = 0;

	void start ();
	void set ();
	void run (Frame&);
};

struct AdaptiveLimiter : Effect, AdaptiveLimiterPorts {
	Line     _line[2];
	Ahead    _ahead;
	TruePeak _peak;
	int      _n = 0;
	double   _in = 1, _out = 1, _slow = 1, _dc_k = 0, _work = 0, _was = 0;
	double   _dc[2] = { 0, 0 };

	void start ();
	void set ();
	void run (Frame&);
};

struct NoiseGate : Effect, NoiseGatePorts {
	Line     _line[2];
	Biquad   _low, _high;
	Follower _env;
	double   _up = 1, _down = 1, _gain = -100, _held = 0;
	int      _late = 0;
	bool     _open = false;

	void start ();
	void set ();
	void run (Frame&);
};

struct Enveloper : Effect, EnveloperPorts {
	Line     _line[2];
	Follower _fast, _start, _end;
	double   _out = 0, _smooth = 1, _gain = 0;
	int      _late = 0;

	void start ();
	void set ();
	void run (Frame&);
};

struct DeEsser2 : Effect, Deesser2Ports {
	Svf      _f[2];
	Follower _env, _all, _move;
	double   _g = 0;

	void set ();
	void run (Frame&);
};

struct Crossing {
	Biquad _low[2], _high[2], _same;

	void   set (double f);
	double low (double, int);
	double high (double, int);
	double through (double, int);
};

/** as many controls in each band as in the first one */
struct Multipressor : Effect, MultipressorPorts {
	enum { PerBand = GainMakeUp2 - GainMakeUp1 };

	Crossing _one, _two, _three;
	Line     _line[4][2];
	Follower _env[4];
	double   _rms[4] = { 1, 1, 1, 1 };
	double   _square[4] = { 0, 0, 0, 0 };
	double   _level[4] = { 0, 0, 0, 0 };
	int      _late = 0;
	bool     _any_solo = false;

	void start ();
	void set ();
	void run (Frame&);
};

/** Off, Soft, Hard, Clip */
static double clip (double x, int how)
{
	const double a = fabs (x), s = x < 0 ? -1 : 1;
	switch (how) {
		case 1:
			return tanh (x);
		case 2:
			return a < 1.5 ? x - x * a * a * 4 / 27. : s;
		case 3:
			return clamp (x, -1, 1);
		default:
			return x;
	}
}

/* ---- Compressor ---- */

/** The seven circuits differ in where they listen, how they measure, how fast
 * they are and what harmonics they add. The numbers are ours, by the usual
 * description of each kind of circuit */
void
Compressor::set ()
{
	/* hears its output, RMS in ms, attack x, release x, at least this attack, release that gets slower, harmonics, knee x */
	static const double kinds[7][8] = {
		{ 0, 0, 1, 1, 0, 0, 0, 1 },          /* Platinum Digital */
		{ 0, 5, 1, 1, .1, 0, .01, .8 },      /* Studio VCA */
		{ 1, 0, .3, .8, .02, .3, .05, .6 },  /* Studio FET */
		{ 0, 20, 1, 1.2, 1, 0, .015, 0 },    /* Classic VCA */
		{ 1, 10, 1, 1, .1, .2, .03, 1.2 },   /* Vintage VCA */
		{ 1, 0, .2, .6, .02, .5, .09, .8 },  /* Vintage FET */
		{ 1, 10, 2, 1.5, 8, 1.5, .06, 1.6 }, /* Vintage Opto */
	};
	const int m = choice (Model);
	_ratio      = p (Ratio);
	_knee       = p (Knee) * 24 * kinds[m][7];
	_back       = kinds[m][0] > 0 && !on (SideChain);
	_rms        = kinds[m][1] > 0 ? pole (ms (kinds[m][1])) : 1;
	_attack     = pole (ms (hi (kinds[m][4], p (Attack) * kinds[m][2])));
	if (_back) {
		/* or it would not settle */
		_attack = lo (_attack, .5 / _ratio);
	}
	_release = p (Release) * kinds[m][3];
	_slow    = kinds[m][5];
	_colour  = kinds[m][6];
	const int auto_gain = choice (AutoGain);
	_makeup = p (MakeUp) + p (OutputGain);
	if (auto_gain > 0) {
		/* what is as loud as possible stays at 0, or at -12 */
		_makeup += lo (30, -compression (0, p (Threshold), _ratio, _knee)) - (auto_gain == 2 ? lo (12, -compression (0, p (Threshold), _ratio, _knee)) : 0);
	}
	_makeup = from_db (_makeup);
	_input  = from_db (p (InputGain));
	_filter.high_pass (p (SideChainLowCut) / _rate, .7071);
	_ceiling = from_db (p (LimiterThreshold));
}

void
Compressor::run (Frame& s)
{
	const Frame dry = Frame (s.l, s.r);
	s.l *= _input;
	s.r *= _input;
	_meter[MeterInput] = fall (_meter[MeterInput], loudest (s));

	double l = s.l, r = s.r;
	if (on (SideChain)) {
		l = _key.l;
		r = _key.r;
	} else if (_back) {
		l = _last.l;
		r = _last.r;
	}
	const double k = hi (fabs (_filter.run (l, 0)), fabs (_filter.run (r, 1)));
	_square += _rms * (k * k - _square);
	const double level = 10 * log10 (hi (_square, 1e-10)) + (_rms < 1 ? 3 : 0);

	/* what listens to its output needs a steeper slope for the same ratio */
	const double g = _back ? hi (-40, compression (level, p (Threshold), 1e6, _knee) * (_ratio - 1)) : compression (level, p (Threshold), _ratio, _knee);
	if (g < _gain) {
		_gain += _attack * (g - _gain);
	} else {
		double t = _release * (1 + _slow * 3 * exp (_gain / 4));
		if (on (AutoRelease)) {
			/* short peaks come back soon, what lasts comes back slowly */
			t *= .4 + 3 * _long / (_long + 8);
		}
		_gain += pole (ms (t)) * (g - _gain);
	}
	_long += _average * (-_gain - _long);

	const double a = from_db (_gain);
	_last.l        = s.l * a;
	_last.r        = s.r * a;
	s.l            = clip (colour (_last.l) * _makeup, choice (Distortion));
	s.r            = clip (colour (_last.r) * _makeup, choice (Distortion));
	if (on (Limiter)) {
		_peak         = hi (loudest (s), _peak * _fall);
		const double c = _peak > _ceiling ? _ceiling / _peak : 1;
		s.l *= c;
		s.r *= c;
	}
	const double w = p (Mix) / 100;
	s.l = blend (dry.l, s.l, w);
	s.r = blend (dry.r, s.r, w);
	_meter[MeterReduction] = _gain;
	_meter[MeterOutput]    = fall (_meter[MeterOutput], loudest (s));
}

/* ---- Expander ---- */

/** Above the threshold it gives more, not less: the inverse of a compressor */
void
Expander::set ()
{
	_env.set (ms (p (Attack)), ms (p (Release)));
	_makeup = p (Gain) - (on (AutoGain) ? boost (0) : 0);
}

double
Expander::boost (double level) const
{
	const double g = -compression (level, p (Threshold), 2, p (Knee) * 24);
	return 2 * g * (1 / p (Ratio) - 1);
}

void
Expander::run (Frame& s)
{
	const double k = on (SideChain) ? loudest (_key) : loudest (s);
	_square += (choice (Mode) ? _rms : 1) * (k * k - _square);
	const double g = _env.run (boost (10 * log10 (hi (_square, 1e-10))));
	const double a = from_db (g + _makeup);
	s.l            = clip (s.l * a, choice (OutputClip));
	s.r            = clip (s.r * a, choice (OutputClip));
	_meter[MeterExpansion] = g;
}

/* ---- Limiter ---- */

/** the highest point of the curve between the last samples */
double
TruePeak::run (double x, int c)
{
	const double a = _x[c][0], b = _x[c][1], d = _x[c][2];
	_x[c][0]       = b;
	_x[c][1]       = d;
	_x[c][2]       = x;
	double m       = fabs (d);
	for (int i = 1; i < 4; ++i) {
		const double t = i / 4.;
		m = hi (m, fabs (b + t / 2 * (d - a + t * (2 * a - 5 * b + 4 * d - x + t * (3 * (b - d) + x - a)))));
	}
	return m;
}

void
Limiter::start ()
{
	for (int c = 0; c < 2; ++c) {
		_line[c].size (int (ms (10)) + 8);
	}
	/* the longest one: later it does not ask for memory */
	_ahead.size (int (ms (10)) + 2);
	_n = 0;
	_meter[MeterOutput] = -60;
}

void
Limiter::set ()
{
	const int n = int (ms (hi (.1, _raw[Lookahead]))) + 1;
	if (n != _n) {
		_n = n;
		_ahead.size (n);
	}
	_latency = _n + 1;
	_in      = from_db (p (Gain));
	_out     = from_db (p (OutputLevel));
	_back    = pole (ms (p (Release)));
}

void
Limiter::run (Frame& s)
{
	const double l = s.l * _in, r = s.r * _in;
	_line[0].put (l);
	_line[1].put (r);
	const double tl = _peak.run (l, 0), tr = _peak.run (r, 1), now = on (TruePeakDetection) ? hi (tl, tr) : hi (fabs (_line[0].tap (1)), fabs (_line[1].tap (1)));
	/* the detector is one sample late, and what it sees is between two samples */
	const double k = hi (now, _was);
	_was           = now;
	const double g = _ahead.run (k > 1 ? 1 / k : 1, _back);
	s.l = clamp (_line[0].tap (_n + 1) * g, -1, 1) * _out;
	s.r = clamp (_line[1].tap (_n + 1) * g, -1, 1) * _out;
	_meter[MeterReduction] = to_db (g);
	_meter[MeterOutput]    = fall (_meter[MeterOutput], loudest (s));
}

void
AdaptiveLimiter::start ()
{
	for (int c = 0; c < 2; ++c) {
		_line[c].size (int (ms (200)) + 8);
		_dc[c] = 0;
	}
	_ahead.size (int (ms (200)) + 2);
	_n = 0;
	_meter[MeterInput]  = -60;
	_meter[MeterOutput] = -60;
}

void
AdaptiveLimiter::set ()
{
	const int n = int (ms (_raw[Lookahead])) + 1;
	if (n != _n) {
		_n = n;
		_ahead.size (n);
	}
	_latency = _n + 1;
	_in      = from_db (p (Gain));
	_out     = from_db (p (OutCeiling));
	_slow    = pole (ms (400));
	_dc_k    = pole (_rate / (2 * pi * 3));
}

/** The release depends on how much it has worked: the more, the slower, so
 * that it does not pump */
void
AdaptiveLimiter::run (Frame& s)
{
	double l = s.l * _in, r = s.r * _in;
	_meter[MeterInput] = fall (_meter[MeterInput], hi (fabs (l), fabs (r)));
	_dc[0] += _dc_k * (l - _dc[0]);
	_dc[1] += _dc_k * (r - _dc[1]);
	if (on (RemoveDCOffset)) {
		l -= _dc[0];
		r -= _dc[1];
	}
	_line[0].put (l);
	_line[1].put (r);
	const double tl = _peak.run (l, 0), tr = _peak.run (r, 1), now = on (TruePeakDetection) ? hi (tl, tr) : hi (fabs (_line[0].tap (1)), fabs (_line[1].tap (1)));
	/* the detector is one sample late, and what it sees is between two samples */
	const double k = hi (now, _was);
	_was           = now;
	_work += _slow * ((k > 1 ? to_db (k) : 0) - _work);
	const double g = _ahead.run (k > 1 ? 1 / k : 1, pole (ms (60 + 120 * lo (_work, 8))));
	s.l = clamp (_line[0].tap (_n + 1) * g, -1, 1) * _out;
	s.r = clamp (_line[1].tap (_n + 1) * g, -1, 1) * _out;
	_meter[MeterReduction] = to_db (g);
	_meter[MeterOutput]    = fall (_meter[MeterOutput], loudest (s));
}

/* ---- Noise Gate ---- */

void
NoiseGate::start ()
{
	for (int c = 0; c < 2; ++c) {
		_line[c].size (int (ms (100)) + 8);
	}
}

void
NoiseGate::set ()
{
	_low.low_pass (p (HighCutoff) / _rate, .7071);
	_high.high_pass (p (LowCutoff) / _rate, .7071);
	/* the whole way, in dB, in the time of the control */
	_up      = -p (Reduction) / hi (1, ms (p (Attack)));
	_down    = -p (Reduction) / hi (1, ms (p (Release)));
	_env.set (1, ms (10));
	_late    = int (ms (p (Lookahead)));
	_latency = _late;
}

void
NoiseGate::run (Frame& s)
{
	const double l = on (SideChain) ? _key.l : s.l, r = on (SideChain) ? _key.r : s.r;
	double       a = _high.run (_low.run (l, 0), 0), b = _high.run (_low.run (r, 1), 1);
	if (choice (Characteristics)) {
		/* Bandstop */
		a = l - a;
		b = r - b;
	}
	const double level = to_db (_env.run (hi (fabs (a), fabs (b))));
	if (level > p (Threshold)) {
		_open = true;
		_held = 0;
	} else if (_open && level < p (Threshold) + p (Hysteresis)) {
		_held += 1;
		if (_held > ms (p (Hold))) {
			_open = false;
		}
	}
	/* the Ducker is quiet when the gate would sound */
	const double to = _open == (choice (Mode) == 0) ? 0 : p (Reduction);
	_gain           = hi (_gain, p (Reduction));
	_gain           = to > _gain ? lo (to, _gain + _up) : hi (to, _gain - _down);
	_line[0].put (s.l);
	_line[1].put (s.r);
	const double g = _gain <= -99.9 ? 0 : from_db (_gain);
	s.l            = on (Monitor) ? a : _line[0].tap (_late) * g;
	s.r            = on (Monitor) ? b : _line[1].tap (_late) * g;
	_meter[MeterOpen] = _open ? 1 : 0;
	_meter[MeterReductionNow] = _gain;
}

/* ---- Enveloper ---- */

void
Enveloper::start ()
{
	for (int c = 0; c < 2; ++c) {
		_line[c].size (int (ms (20)) + 8);
	}
}

/** Two followers: one as fast as the sound, another late at the attack or at
 * the end. What is between them is the part that Gain moves */
void
Enveloper::set ()
{
	_fast.set (ms (.5), ms (30));
	_start.set (ms (p (AttackTime)), ms (30));
	_end.set (ms (.5), ms (30 + p (ReleaseTime)));
	_out     = p (OutLevel);
	_late    = int (ms (p (Lookahead)));
	_latency = _late;
	_smooth  = pole (ms (1));
}

void
Enveloper::run (Frame& s)
{
	const double k = loudest (s), f = to_db (_fast.run (k)), a = to_db (_start.run (k)), e = to_db (_end.run (k));
	double       g = 0;
	if (f > p (Threshold) || e > p (Threshold)) {
		g = clamp (f - a, 0, 24) * p (AttackGain) / 100 + clamp (e - f, 0, 24) * p (ReleaseGain) / 100;
	}
	_gain += _smooth * (clamp (g, -40, 24) - _gain);
	_line[0].put (s.l);
	_line[1].put (s.r);
	const double m = from_db (_gain + _out);
	s.l            = _line[0].tap (_late) * m;
	s.r            = _line[1].tap (_late) * m;
	_meter[MeterGainNow] = _gain;
}

/* ---- DeEsser 2 ---- */

void
DeEsser2::set ()
{
	_g = svf_g (p (Frequency) / _rate);
	_env.set (ms (.5), ms (15));
	_all.set (ms (5), ms (60));
	_move.set (ms (20), ms (1));
}

void
DeEsser2::run (Frame& s)
{
	const bool shelf = choice (Filter) == 0;
	_f[0].run (s.l, _g, shelf ? 1.414 : .8);
	_f[1].run (s.r, _g, shelf ? 1.414 : .8);
	const double a = shelf ? _f[0].high : _f[0].band * .8, b = shelf ? _f[1].high : _f[1].band * .8;
	double       e = to_db (_env.run (hi (fabs (a), fabs (b))));
	const double m = to_db (_all.run (loudest (s)));
	if (choice (Mode) == 0) {
		/* Relative: how much of the sound is there, however loud it is */
		e = m < -70 ? -100 : e - m;
	}
	const double g = _move.run (hi (-p (MaxReduction), compression (e, p (Threshold), 8, 3))), k = from_db (g);
	if (on (FilterSolo)) {
		s.l = a;
		s.r = b;
	} else if (choice (Range) == 0) {
		s.l += (k - 1) * a;
		s.r += (k - 1) * b;
	} else {
		s.l *= k;
		s.r *= k;
	}
	_meter[MeterDetection] = hi (-60, e);
	_meter[MeterReduction] = g;
}

/* ---- Multipressor ---- */

/** Linkwitz-Riley: each filter twice, so the bands add up flat */
void
Crossing::set (double f)
{
	for (int i = 0; i < 2; ++i) {
		_low[i].low_pass (f, .7071);
		_high[i].high_pass (f, .7071);
	}
	_same.all_pass (f, .7071);
}

double Crossing::low (double x, int c) { return _low[1].run (_low[0].run (x, c), c); }
double Crossing::high (double x, int c) { return _high[1].run (_high[0].run (x, c), c); }
/** only the change of phase of both halves together */
double Crossing::through (double x, int c) { return _same.run (x, c); }

void
Multipressor::start ()
{
	for (int i = 0; i < 4; ++i) {
		for (int c = 0; c < 2; ++c) {
			_line[i][c].size (int (ms (20)) + 8);
		}
		_square[i] = 0;
	}
}

void
Multipressor::set ()
{
	const double a = p (Crossover1), b = hi (p (Crossover2), a * 1.1), c = hi (p (Crossover3), b * 1.1);
	_one.set (a / _rate);
	_two.set (b / _rate);
	_three.set (c / _rate);
	_any_solo = false;
	for (int i = 0; i < 4; ++i) {
		const int o = i * PerBand;
		_env[i].set (ms (p (Release1 + o)), ms (p (Attack1 + o)));
		_rms[i]   = pole (ms (p (PeakRMS1 + o)) / 2);
		_any_solo = _any_solo || on (Solo1 + o);
		_level[i] = p (GainMakeUp1 + o) + p (Out);
		if (on (Autogain)) {
			_level[i] -= compression (0, p (ComprThreshold1 + o), p (ComprRatio1 + o), 3) / 2;
		}
	}
	_late    = int (ms (p (Lookahead)));
	_latency = _late;
}

void
Multipressor::run (Frame& s)
{
	double b[4][2];
	for (int c = 0; c < 2; ++c) {
		const double x = c ? s.r : s.l, l = _three.through (_two.low (x, c), c), h = _one.through (_two.high (x, c), c);
		b[0][c] = _one.low (l, c);
		b[1][c] = _one.high (l, c);
		b[2][c] = _three.low (h, c);
		b[3][c] = _three.high (h, c);
	}
	s.l = 0;
	s.r = 0;
	for (int i = 0; i < 4; ++i) {
		const int    o = i * PerBand;
		const double k = hi (fabs (b[i][0]), fabs (b[i][1]));
		/* the RMS of a peak that is held as long as one says */
		_square[i] = hi (k * k, _square[i] + _rms[i] * (k * k - _square[i]));
		const double level = 10 * log10 (hi (_square[i], 1e-10));
		double       g     = compression (level, p (ComprThreshold1 + o), p (ComprRatio1 + o), 3);
		if (level < p (ExpndThreshold1 + o)) {
			g += hi (p (ExpndReduction1 + o), (level - p (ExpndThreshold1 + o)) * (p (ExpndRatio1 + o) - 1));
		}
		g = _env[i].run (g);
		_meter[i] = g;
		_line[i][0].put (b[i][0]);
		_line[i][1].put (b[i][1]);
		if (_any_solo && !on (Solo1 + o)) {
			continue;
		}
		const double a = on (Bypass1 + o) ? 1 : from_db (g + _level[i]);
		s.l += _line[i][0].tap (_late) * a;
		s.r += _line[i][1].tap (_late) * a;
	}
}

void
add_dynamics (std::vector<Kind>& l)
{
	l.push_back (kind<Compressor> ());
	l.push_back (kind<Expander> ());
	l.push_back (kind<Limiter> ());
	l.push_back (kind<AdaptiveLimiter> ());
	l.push_back (kind<NoiseGate> ());
	l.push_back (kind<Enveloper> ());
	l.push_back (kind<DeEsser2> ());
	l.push_back (kind<Multipressor> ());
}

} // namespace OpenLogic
