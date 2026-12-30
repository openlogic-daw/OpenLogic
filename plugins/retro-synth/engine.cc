/*
 * OpenLogic - the sound of Retro Synth
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <complex>
#include <memory>

#include "engine.h"

namespace RS {

static const double pi = 3.14159265358979323846;

static double
clamp (double v, double lo, double hi)
{
	return std::max (lo, std::min (hi, v));
}

/** only for what is not very far from 0 */
static inline double
turn (double v)
{
	const double w = v - (double) (long long) v;
	return w < 0 ? w + 1 : w;
}

/** a sine of @p v turns: good to a hundred thousandth, and much faster */
static inline double
wheel_of (double v)
{
	v = turn (v + .25);
	v = fabs (v - .5) * 2 - .5; /* -.5 .. .5: half a wave, that goes up */
	const double x = v * pi, y = x * x;
	return -x * (1 - y * (.16666666 - y * (.0083333 - y * (.00019841 - y * .0000027))));
}

double
note_beats (int note)
{
	static const double beats[n_notes] = { 128, 64, 32, 16, 8, 4, 2, 1, 2 / 3., .5, 1 / 3., .25, 1 / 6., .125 };
	return beats[std::max (0, std::min (n_notes - 1, note))];
}

/* ---- envelope ---- */

double
Envelope::step (double dt, double attack, double decay, double sustain, double release)
{
	/* ms; a tenth of what is left after their time */
	const auto left = [&] (double ms, double nepers) { return exp (-nepers * dt / std::max (.0005, ms / 1000)); };
	if (_stage == 0) {
		_v = attack > 0 ? 1.5 - (1.5 - _v) * left (attack, 1.098612) : 1;
		if (_v >= 1) {
			_v     = 1;
			_stage = 1;
		}
	} else if (_stage == 1) {
		_v = sustain + (_v - sustain) * left (decay, 2.302585);
	} else {
		_v *= left (release, 2.302585);
	}
	return _v;
}

/* ---- the waves of Table: ours, made of harmonics ---- */

char const* const table_names = "Digital Sweep|Organ Pipes|Hollow Reed|Vowels|Bright Bells|Pulse Comb";

Waves const&
Waves::get (int table)
{
	static std::unique_ptr<Waves> all[n_tables];
	auto&                         w = all[std::max (0, std::min (n_tables - 1, table))];
	if (!w) {
		w.reset (new Waves (table));
	}
	return *w;
}

/** how loud is harmonic @p k when @p s, 0..1, goes through the table */
static double
harmonic (int table, double s, int k)
{
	const auto hill = [&] (double at, double wide) { const double d = (k - at) / wide; return exp (-d * d); };
	switch (table) {
		case 0: { /* from a sine to a saw that resonates higher and higher */
			const double top = pow (2, 7 * s);
			return (k <= top ? 1. / k : exp (-(k - top) / (1 + top / 4)) / k) + .5 * s * hill (top, 1 + top / 10);
		}
		case 1: { /* the pipes of an organ, that come one after the other */
			static const int pipes[] = { 1, 2, 3, 4, 6, 8, 10, 12, 16 };
			for (int i = 0; i < 9; ++i) {
				if (pipes[i] == k) {
					return clamp (1 + s * 8 - i, 0, 1) * (1 - .35 * s * (i % 3 == 2)) / (1 + .35 * i);
				}
			}
			return 0;
		}
		case 2: return (k & 1 ? 1 : s) * pow (k, -2 + 1.1 * s) * (1 + 2.5 * hill (5 + 14 * s, 3)); /* odd ones, and then all */
		case 3: { /* two formants that go from u to i */
			const double a = 3 + 5 * sin (pi * s), b = 6 + 16 * s;
			return (hill (a, 2) + .7 * hill (b, 2.5) + .25 * hill (28, 6)) + .5 / k;
		}
		case 4: { /* few and high, as a bell */
			const double far = 2 + 9 * s;
			return k == 1 ? 1 : .8 * hill (far, .9) + .6 * hill (far * 2.3, 1.1) + .4 * hill (far * 4.1, 1.3);
		}
		default: { /* two pulses that go away one from the other */
			return fabs (sin (pi * k * (.5 - .46 * s))) * fabs (cos (pi * k * s / 7)) / k;
		}
	}
}

Waves::Waves (int table)
	: _d (frames * levels * (size + 1))
{
	std::vector<std::complex<double>> x (size);
	for (int f = 0; f < frames; ++f) {
		double loud = 0;
		for (int l = 0; l < levels; ++l) {
			std::fill (x.begin (), x.end (), 0.);
			const int most = size / 2 >> l;
			for (int k = 1; k < most; ++k) {
				/* only sines, but the bells, that begin anywhere */
				const double a = harmonic (table, f / (frames - 1.), k), p = table == 4 ? k * k * .7 : 0;
				x[k]        = std::polar (a, p - pi / 2);
				x[size - k] = std::conj (x[k]);
			}
			for (size_t i = 1, j = 0; i < size; ++i) {
				size_t bit = size >> 1;
				for (; j & bit; bit >>= 1) {
					j ^= bit;
				}
				j ^= bit;
				if (i < j) {
					std::swap (x[i], x[j]);
				}
			}
			for (size_t n = 2; n <= size; n <<= 1) {
				const std::complex<double> w = std::polar (1., 2 * pi / n);
				for (size_t i = 0; i < size; i += n) {
					std::complex<double> t = 1;
					for (size_t j = 0; j < n / 2; ++j, t *= w) {
						const auto a = x[i + j], b = x[i + j + n / 2] * t;
						x[i + j]         = a + b;
						x[i + j + n / 2] = a - b;
					}
				}
			}
			if (l == 0) {
				double sum = 0, top = 0;
				for (auto const& v : x) {
					sum += v.real () * v.real ();
					top = std::max (top, fabs (v.real ()));
				}
				/* all of them as loud as a saw, or almost */
				loud = std::min (.577 / sqrt (sum / size), 1.8 / top);
			}
			float* d = &_d[(l * frames + f) * (size + 1)];
			for (int i = 0; i <= size; ++i) {
				d[i] = x[i % size].real () * loud;
			}
		}
	}
}

int
Waves::level (double inc) const
{
	/* no harmonic above half of the rate */
	int l = 0;
	while (l < levels - 1 && inc * (size / 2 >> l) > .5) {
		++l;
	}
	return l;
}

float
Waves::at (double phase, double shape, int l) const
{
	const double x = phase * size, f = clamp (shape, 0, 1) * (frames - 1);
	const int    i = std::min ((int) x, size - 1), j = std::min ((int) f, frames - 2);
	const float  u = x - i, v = f - j;
	float const *a = &_d[(l * frames + j) * (size + 1) + i], *b = a + size + 1;
	return (a[0] + (a[1] - a[0]) * u) * (1 - v) + (b[0] + (b[1] - b[0]) * u) * v;
}

/* ---- the oscillators ---- */

/** a saw that falls, a pulse that is up as long as @p wide, and a triangle */
static double
classic (double wave, double p, double inc, double wide)
{
	if (wave < .5) {
		return 1 - 4 * fabs (turn (p + .25) - .5);
	}
	if (wave < 1.5) {
		return -LogicDSP::saw (p, inc);
	}
	return LogicDSP::pulse (p, inc, wide);
}

/** the second one of Sync: it begins again with the first */
static double
synced (bool square, double p, double inc, double ratio)
{
	const double q = turn (p * ratio), last = turn (ratio), fast = inc * ratio;
	const auto   plain = [&] (double u) { return square ? (u < .5 ? 1. : -1.) : 1 - 2 * u; };
	double       v     = plain (q);
	/* its own steps, but where the first one cuts them */
	const double done = p * ratio, all = ratio;
	if (q < fast && done >= 1) {
		v += LogicDSP::step_blep (q, fast);
	}
	if (q > 1 - fast && done + (1 - q) <= all) {
		v += LogicDSP::step_blep (q, fast);
	}
	if (square) {
		double h = q - .5;
		h -= floor (h);
		if ((h < fast && done >= .5) || (h > 1 - fast && done + (1 - h) <= all)) {
			v -= LogicDSP::step_blep (h, fast);
		}
	}
	return v + LogicDSP::step_blep (p, inc) * (1 - plain (last)) / 2;
}

/** a sine that goes up faster than it falls: @p w is how long it goes up */
static double
leaning (double q, double w)
{
	q = turn (q - .25);
	return wheel_of (.25 + (q < 1 - w ? .5 * q / (1 - w) : .5 * (1 - q) / w));
}

/** what moves the phase in FM: some harmonics around the one that is chosen */
static double
modulator (double p, double also, double harmonic, double off, double shape)
{
	const double r = 1 + 15 * harmonic, w = .5 - .4474 * shape;
	double       v = 0;
	for (int k = std::max (0, (int) ceil (r - 1.5)); k <= r + 1.5; ++k) {
		const double c = cos (pi * (k - r) / 3);
		if (fabs (k - r) < 1.5 && k + off > .001) {
			v += c * c * leaning (k * p + also + .125 * (k - 1), w);
		}
	}
	return v;
}

/* ---- the engine ---- */

Engine::Engine (double rate)
	: _p (0)
	, _rate (rate)
	, _bend (0)
	, _wheel (0)
	, _touch (0)
	, _tempo (120)
	, _pedal (false)
	, _clock (0)
	, _seed (22222)
	, _last (-1)
	, _at (0)
	, _sweep (0)
{
	_keys.reserve (128);
	for (auto& e : _echo) {
		e.line.resize ((size_t) (rate * .05) + 4);
	}
}

void
Engine::silence ()
{
	for (auto& v : _v) {
		v.on = false;
	}
	_keys.clear ();
	_pedal = false;
	_last  = -1;
	for (int i = 0; i < 2; ++i) {
		_half[i].reset ();
		std::fill (_echo[i].line.begin (), _echo[i].line.end (), 0.f);
	}
}

double
Engine::noise ()
{
	_seed = _seed * 1664525u + 1013904223u;
	return (int32_t) _seed / 2147483648.;
}

void
Engine::note_on (int key, double velocity)
{
	/* 64 voices in all, or it would be too much for one core */
	const int n = std::max (1, std::min<int> (std::min<int> (n_notes_on, 64 >> (int) (_p[Unison] + .5)), _p[Polyphony] + .5));
	Voice*    v = &_v[0];
	for (int i = 1; i < n; ++i) {
		/* a free one, or the oldest of those that have been released, or the oldest */
		Voice&    w = _v[i];
		const int a = !w.on ? 2 : !w.held && !w.kept, b = !v->on ? 2 : !v->held && !v->kept;
		if (a > b || (a == b && w.age < v->age)) {
			v = &w;
		}
	}
	_keys.push_back (key);
	const bool fresh = !v->on;
	v->on       = true;
	v->held     = true;
	v->kept     = false;
	v->key      = key;
	v->velocity = velocity;
	v->age      = ++_clock;
	v->parts    = 1 << (int) (_p[Unison] + .5);
	v->slid     = _p[GlideKind] > .5 ? 12 : _last >= 0 ? _last - key : 0; /* Autobend always comes from above */
	v->slide    = 1;
	v->place    = noise ();
	_last       = key;
	if (fresh) {
		v->was  = 0;
		v->amp  = Envelope ();
		v->tone = Envelope ();
	}
	v->lfo = v->vibrato = Lfo (); /* both begin with the note */
	v->amp.start ();
	v->tone.start ();
	for (int i = 0; i < v->parts; ++i) {
		Part& p = v->part[i];
		p.off   = noise ();
		if (fresh) {
			p.filter.reset ();
			p.p1 = p.p2 = p.sine = i ? .5 + .5 * noise () : 0;
			p.high = p.high2 = -1;
		}
	}
}

void
Engine::note_off (int key)
{
	for (size_t i = _keys.size (); i-- > 0;) {
		if (_keys[i] == key) {
			_keys.erase (_keys.begin () + i);
			break;
		}
	}
	for (auto& v : _v) {
		if (v.on && v.held && v.key == key) {
			if (_p[Polyphony] < 1.5 && !_keys.empty ()) {
				v.slid = key - _keys.back () + v.slid * v.slide;
				v.slide = 1;
				v.key = _last = _keys.back ();
				continue;
			}
			v.held = false;
			v.kept = _pedal;
			if (!v.kept) {
				v.amp.stop ();
				v.tone.stop ();
			}
		}
	}
}

void
Engine::pedal (bool yn)
{
	_pedal = yn;
	for (auto& v : _v) {
		if (!yn && v.on && v.kept) {
			v.kept = false;
			v.amp.stop ();
			v.tone.stop ();
		}
	}
}

void
Engine::lfo (Lfo& l, uint32_t n, int wave, bool sync, double rate, int note, double via, int source) const
{
	const double t = l.at;
	l.at = turn (l.at + n / _rate * (sync ? _tempo / 60 / note_beats (note) : rate));
	double       v = 0;
	switch (wave) {
		case 0: v = 1 - 2 * t; break;
		case 1: v = 2 * t - 1; break;
		case 2: v = 4 * fabs (turn (t + .75) - .5) - 1; break; /* it begins at 0 and goes up */
		case 3: v = t < .5 ? 1 : -1; break;
		default: v = t < .5; /* only up */
	}
	const double hand = source == 0 ? _wheel : source == 1 ? _touch : std::max (_wheel, _touch);
	l.value = v * (1 - via + via * hand);
}

/** adds to @p l and @p r, at twice the rate; @p n is of the sound */
void
Engine::voice (Voice& v, double* l, double* r, uint32_t n)
{
	const double dt = n / _rate;
	const double loud = v.amp.step (dt, _p[AmpAttack], _p[AmpDecay], _p[AmpSustain], _p[AmpRelease]);
	const double tone = v.tone.step (dt, _p[FilterAttack], _p[FilterDecay], _p[FilterSustain], _p[FilterRelease]);
	const double force = 1 - _p[AmpVelocity] * (1 - v.velocity);

	/* what the hands do */
	double hand[4] = {}; /* the cutoff, the shape, and how fast are the LFO and the vibrato */
	hand[(int) (_p[VelocityTo] + .5)] += _p[VelocityAmount] * v.velocity;
	hand[(int) (_p[WheelTo] + .5)] += _p[WheelAmount] * _wheel;
	hand[(int) (_p[TouchTo] + .5)] += _p[TouchAmount] * _touch;

	lfo (v.lfo, n, (int) (_p[LfoWave] + .5), _p[LfoSync] > .5, _p[LfoRate] * pow (16, hand[2]), (int) (_p[LfoNote] + .5), _p[LfoVia], (int) (_p[LfoSource] + .5));
	lfo (v.vibrato, n, (int) (_p[VibratoWave] + .5), _p[VibratoSync] > .5, _p[VibratoRate] * pow (16, hand[3]), (int) (_p[VibratoNote] + .5), _p[VibratoVia], (int) (_p[VibratoSource] + .5));

	/* the shape goes with the LFO to the left, and with the envelope of the filter to the right */
	const double by   = _p[ShapeMod], swing = by < 0 ? -by * v.lfo.value : by * tone;
	const int    type = (int) (_p[Type] + .5);

	/* pitch, in notes */
	const bool   bent = _p[GlideOn] > .5;
	const int    mode = (int) (_p[GlideMode] + .5); /* the first one and the sine, the second, all, one against the other, and the filter too */
	v.slide *= bent ? exp (-2.302585 * dt / std::max (.0005, _p[GlideTime] / 1000)) : 0;
	const double slide = v.slid * v.slide, slide1 = mode != 1 ? slide : 0, slide2 = mode == 0 ? 0 : mode == 3 ? -slide : slide;
	const double key   = v.key + _bend * _p[Bend] + 12 * _p[Transpose] + _p[Tune] / 100 + v.vibrato.value * _p[VibratoDepth];

	/* the filter */
	const bool   filtered = _p[FilterOn] > .5;
	const auto   ft       = [&] () {
		static const LogicDSP::FilterType t[] = { LogicDSP::LP6Lush, LogicDSP::LP12Creamy, LogicDSP::LP12Sharp, LogicDSP::LP12Gritty, LogicDSP::LP18Lush, LogicDSP::LP24Lush, LogicDSP::LP24LushFat, LogicDSP::LP24Edgy,
			LogicDSP::BP6Creamy, LogicDSP::BP6Sharp, LogicDSP::BP6Gritty, LogicDSP::BP12Edgy, LogicDSP::HP6Sharp, LogicDSP::HP12Creamy, LogicDSP::HP12Gritty, LogicDSP::HP24Edgy, LogicDSP::BR6Creamy, LogicDSP::PeakCreamy };
		return t[std::max (0, std::min (17, (int) (_p[FilterType] + .5)))];
	} ();
	const double fvel = 1 - _p[FilterVelocity] * (1 - v.velocity);
	const double c    = _p[Cutoff] + _p[FilterEnv] * tone * fvel + _p[FilterLfo] * v.lfo.value + hand[0]
	                 + _p[Key] * (v.key + _bend * _p[Bend] - 60 + (bent && mode == 4 ? slide : 0)) / 12 / 9.966;
	const double reso = clamp (_p[Resonance], 0, 1);
	const double fm   = _p[FilterFm] < 0 ? -_p[FilterFm] : _p[FilterFm] * tone; /* always, or as the envelope */

	const double mix = _p[Mix], sine = _p[SineLevel];
	/* what is wide open loses a bit */
	const int    poles = ft == LogicDSP::LP6Lush ? 1 : ft == LogicDSP::LP18Lush ? 3 : ft == LogicDSP::LP24Lush || ft == LogicDSP::LP24LushFat ? 4 : 0;
	const double loss = filtered ? pow (10, -.0275 * poles / 20 * .02 * pow (1000, clamp (c, 0, .986))) : 1;
	const double to  = loss * loud * force * .375 * (v.parts > 1 ? sqrt (2. / v.parts) : 1);
	const uint32_t m = 2 * n;

	for (int i = 0; i < v.parts; ++i) {
		Part&        q    = v.part[i];
		const double cent = _p[Detune] * 11. * q.off / 100;
		const double hz1  = 440 * pow (2, (key + cent + slide1 - 69) / 12), inc = clamp (hz1 / (2 * _rate), 0, .45);
		const bool   flat = type == Analog || type == Wavetable;
		const double part = flat ? (type == Analog ? _p[Semitones] + _p[Cents] / 100 : _p[TableSemitones] + _p[TableCents] / 100) : 0;
		const double inc2 = clamp (440 * pow (2, (key + cent + slide2 + part - 69) / 12) / (2 * _rate), 0, .45);
		if (filtered) {
			q.filter.set (ft, clamp (c, 0, 1), reso * 1.013, 0, 2 * _rate, false);
			q.filter.set_loop (.741, 0, 5.8, true);
		}
		/* where each one is, from left to right, always as loud; one alone goes anywhere */
		const double pan = _p[Spread] * (v.parts > 1 ? 2. * i / (v.parts - 1) - 1 : v.place), gl = 1.41421 * cos (pi / 4 * (1 + pan)), gr = 1.41421 * sin (pi / 4 * (1 + pan));

		const double w1  = type == Sync ? _p[SyncWave1] : _p[Wave1], w2 = type == Sync ? _p[SyncWave2] : _p[Wave2];
		const auto   wide = [&] (double w) { const double thin = 2.16 * inc; return clamp (.5 - (w - 2) / 200 + .5 * swing + .5 * hand[1], thin, 1 - thin); };
		const double h1 = wide (w1), h2 = wide (w2);
		Waves const* table = type == Wavetable ? &Waves::get ((int) (_p[Table] + .5)) : 0;
		const double s1 = _p[Table1] + (_p[TableTo] < .5 ? swing : 0) + hand[1], s2 = _p[Table2] + (_p[TableTo] < .5 ? swing : 0) + hand[1];
		const double formant = type == Wavetable && _p[TableTo] > .5 ? pow (4, swing) : 1;
		const int    l1 = table ? table->level (inc * formant) : 0, l2 = table ? table->level (inc2 * formant) : 0;
		const double ratio   = pow (16, clamp (_p[SyncAmount] + swing + hand[1], 0, 1));
		const int    fto     = (int) (_p[FmTo] + .5);
		const double depth = clamp (_p[FmAmount] + (fto < 2 ? swing : 0) + hand[1], 0, 1), harm = clamp (_p[FmHarmonic] + (fto > 0 ? swing : 0), 0, 1), index = 9 * pi * depth * depth * exp (-hz1 / 1642); /* it is less the higher the note */
		const double rest = type == Fm ? modulator (0, 0, harm, _p[FmInharmonic], 0) + .33 * _p[FmShape] : 0; /* where the phase begins */
		if (q.high < 0) {
			q.high  = h1;
			q.high2 = h2;
		}

		double hiss = 0;
		for (uint32_t j = 0; j < m; ++j) {
			q.p1 += inc;
			if (q.p1 >= 1) {
				q.p1 -= 1;
				q.high = h1;
			}
			q.p2 += inc2;
			if (q.p2 >= 1) {
				q.p2 -= 1;
				q.high2 = h2;
			}
			double a = 0, b = 0;
			switch (type) {
				case Analog:
				case Sync:
					if (w1 < .5 && type == Analog) {
						hiss = j & 1 ? hiss : 2 * noise ();
						a    = hiss;
					} else if (mix < 1) {
						a = classic (w1, q.p1, inc, q.high);
					}
					if (mix > 0)
						b = type == Sync ? synced (w2 > .5, q.p1, inc, ratio) : classic (w2, q.p2, inc2, q.high2);
					break;
				case Wavetable: {
					const double f1 = q.p1 * formant, f2 = q.p2 * formant;
					a = f1 < 1 || formant <= 1 ? table->at (std::min (f1, .99999), s1, l1) : 0;
					b = f2 < 1 || formant <= 1 ? table->at (std::min (f2, .99999), s2, l2) : 0;
					break;
				}
				default: {
					/* what is not in tune has its own turn */
					q.sine = turn (q.sine + inc * _p[FmInharmonic]);
					const double o = modulator (q.p1, q.sine, harm, _p[FmInharmonic], _p[FmShape]);
					a = 2 * wheel_of (q.p1 + (index * (o - rest)) / (2 * pi));
					b = 2 * o;
				}
			}
			double x = a * (1 - mix) + b * mix;
			if (sine > 0) {
				x += 2 * sine * wheel_of (q.p1 + 6.7 * inc + .30048);
			}
			if (filtered) {
				if (fm > 0) {
					q.filter.set (ft, clamp (c + .35 * fm * wheel_of (q.p1 + 6.65 * inc + .29253), 0, 1), reso * 1.013, 0, 2 * _rate, false);
				}
				x = q.filter.process (x * .375) / .375;
			}
			const double g = x * (v.was + (to - v.was) * (j + 1.) / m);
			l[j] += g * gl;
			r[j] += g * gr;
		}
	}
	v.was = to;
	if (!v.held && !v.kept && v.amp.value () < 1e-5) {
		v.on = false;
	}
}

void
Engine::effect (float* l, float* r, uint32_t n)
{
	const bool   flanger = _p[EffectType] > .5;
	const double wet = .5 * (flanger ? _p[FlangerMix] : _p[ChorusMix]), rate = flanger ? _p[FlangerRate] : _p[ChorusRate], again = flanger ? .5 : 0;
	const size_t size = _echo[0].line.size ();
	float*       io[] = { l, r };
	for (uint32_t i = 0; i < n; ++i) {
		for (int side = 0; side < 2; ++side) {
			Echo&        e  = _echo[side];
			const double up = 4 * fabs (turn (_sweep + .5 * side) - .5) - 1;
			e.back += ((flanger ? 3.0 + 2.4 * up : 4.9 + 4.5 * up) * _rate / 1000 - e.back) * .002; /* with round corners */
			const double back = std::max (2., e.back), whole = floor (back), f = back - whole;
			const size_t o = _at + size - (size_t) whole;
			const double a = e.line[(o + 1) % size], b = e.line[o % size], c = e.line[(o - 1) % size], d = e.line[(o - 2) % size];
			const double y = b + .5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
			const double x = io[side][i];
			e.line[_at]    = x + again * y;
			io[side][i]    = (1 - wet) * x + wet * y;
		}
		_at    = (_at + 1) % size;
		_sweep = turn (_sweep + rate / _rate);
	}
}

void
Engine::run (float* l, float* r, uint32_t n)
{
	const double volume = _p[Volume] <= -60 ? 0 : pow (10, _p[Volume] / 20);
	for (uint32_t i = 0; i < n; i += block) {
		const uint32_t m = std::min<uint32_t> (block, n - i);
		double         a[2 * block] = {}, b[2 * block] = {};
		for (auto& v : _v) {
			if (v.on) {
				voice (v, a, b, m);
			}
		}
		for (uint32_t k = 0; k < m; ++k) {
			l[i + k] = _half[0] (a[2 * k], a[2 * k + 1]) * volume;
			r[i + k] = _half[1] (b[2 * k], b[2 * k + 1]) * volume;
		}
		if (_p[EffectOn] > .5) {
			effect (l + i, r + i, m);
		}
	}
}

} // namespace RS
