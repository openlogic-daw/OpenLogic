/*
 * OpenLogic - the sound of ES1
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "engine.h"

namespace ES1 {

static const double pi = 3.14159265358979323846;

static double
clamp (double v, double lo, double hi)
{
	return std::max (lo, std::min (hi, v));
}

/** how Logic rounds what is loud: it gets to 1 at 1.5 */
static double
round (double x)
{
	x = clamp (x, -1.5, 1.5);
	return x - 4 * x * x * x / 27;
}

static const double top = .368;

static const double defaults[n_params] = { 0, 0, 47, 34, 0, 0, 15.079, 37.007, 4.04, .797, 37.795, 645, 37.7, 3.174, 50.793, 1, 1, 3,
	2, 50, 1, 22.047, 61.417, 6, 0, 0, 2.362, 25.196, 30, 2, -3, 15, 0, 63.383, 0, 0 };

double
rate_hz (double v)
{
	return v > 0 ? 20 * pow (v / 100, 2.3) : 0;
}

int
rate_note (double v)
{
	return (int) clamp (-v / 100 * n_notes, 0, n_notes - 1);
}

double
note_beats (int note)
{
	static const double beats[n_notes] = { 128, 64, 32, 16, 8, 4, 2, 1, 2 / 3., .5, 1 / 3., .25, 1 / 6., .125 };
	return beats[note];
}

double
mod_ms (double v)
{
	const double u = v / 100;
	return (u < 0 ? -10000 : 10000) * u * u * u * u;
}

double
Ladder::operator() (double x, double g, double k, double kept, int tap)
{
	const double G = g / (1 + g), h = 1 / (1 + g), G4 = G * G * G * G;
	const double S  = h * (G * G * G * _s[0] + G * G * _s[1] + G * _s[2] + _s[3]);
	const double y4 = (G4 * x * (1 + k * kept) + S) / (1 + k * G4);
	double       y  = x - top * round (k * (y4 - kept * x) / top), out = 0;
	for (int i = 0; i < 4; ++i) {
		const double v = (y - _s[i]) * G;
		y              = v + _s[i];
		_s[i]          = y + v;
		if (i + 1 == tap) {
			out = y;
		}
	}
	return out;
}

Engine::Engine (double rate)
	: _p (defaults)
	, _rate (rate)
	, _bend (0)
	, _wheel (0)
	, _tempo (120)
	, _lfo_at (0)
	, _lfo (0)
	, _held (0)
	, _slow (0)
	, _pedal (false)
	, _clock (0)
	, _seed (22222)
	, _last_note (-1)
	, _line ((size_t) (rate * .05) + 4)
	, _at (0)
	, _sweep (0)
	, _hp_x (0)
	, _hp_y (0)
	, _back { .025, .025 }
{
	_keys.reserve (128);
}

void
Engine::silence ()
{
	for (auto& v : _v) {
		v.on = false;
	}
	_keys.clear ();
	_pedal     = false;
	_last_note = -1;
	_half.reset ();
	_hp_x = _hp_y = 0;
	std::fill (_line.begin (), _line.end (), 0.f);
}

double
Engine::noise ()
{
	_seed = _seed * 1664525u + 1013904223u;
	return (int32_t) _seed / 2147483648.;
}

/** 1 to 16, 32, 64, Legato and full */
int
Engine::most () const
{
	const int v = (int) (_p[Voices] + .5);
	return v < 16 ? v + 1 : v == 16 ? 32 : v == 18 ? 1 : 64;
}

bool
Engine::single () const
{
	return most () == 1;
}

void
Engine::note_on (int key, double velocity)
{
	const int n = most ();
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
	if (_p[Voices] > 17.5 && _p[Voices] < 18.5 && v->on && v->held) {
		_last_note = key;
		v->key     = key; /* Legato: only the pitch goes there */
		return;
	}
	const double was = v->on ? v->was : 0, phase = v->phase, env = v->on ? v->env : 0; /* the oscillators never stop */
	*v          = Voice ();
	v->phase    = phase;
	v->was      = was;
	v->env      = single () ? env : 0;
	v->on       = true;
	v->held     = true;
	v->key      = key;
	v->velocity = velocity;
	v->age      = ++_clock;
	v->off      = noise ();
	/* it comes from the note before; in Legato only when they are tied */
	const bool tied = _p[Voices] < 17.5 || _p[Voices] > 18.5;
	v->hz      = 440 * pow (2, ((_p[Glide] > 0 && _last_note >= 0 && tied ? _last_note : key) - 69) / 12);
	_last_note = key;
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
			if (single () && !_keys.empty ()) {
				v.key = _keys.back ();
				continue;
			}
			v.held = false;
			v.kept = _pedal;
			if (!v.kept) {
				v.stage = Fade;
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
			v.kept  = false;
			v.stage = Fade;
		}
	}
}

/** one for all the voices, and it never stops */
void
Engine::lfo (uint32_t n)
{
	const double hz = _p[Rate] < 0 ? _tempo / 60 / note_beats (rate_note (_p[Rate])) : rate_hz (_p[Rate]);
	_lfo_at += n * hz / _rate;
	if (_lfo_at >= 1) {
		_lfo_at -= floor (_lfo_at);
		_held = noise ();
	}
	_slow += (_held - _slow) * (1 - exp (-(double) n * hz / (.37 * _rate)));
	const double t = _lfo_at;
	switch ((int) (_p[LfoWave] + .5)) {
		case 0: { const double u = t + .049; _lfo = 4 * fabs (u - floor (u) - .5) - 1; break; }
		case 1: _lfo = 1 - 2 * t; break;
		case 2: _lfo = 2 * t - 1; break;
		case 3: _lfo = t < .5; break;
		case 4: _lfo = _held; break;
		default: _lfo = _slow;
	}
}

/** adds to @p two, at twice the rate; @p n is of the sound */
void
Engine::voice (Voice& v, double* two, uint32_t n)
{
	const double dt = n / _rate, sustain = _p[Sustain] / 100;

	/* the attack goes for twice as much and is cut half way; the others are nine tenths of the way after their time */
	const auto rise = [&] (double e) { return std::min (1., _p[Attack] > 0 ? e + (2 - e) * (1 - exp (-.693147 * dt / (_p[Attack] / 1000))) : 1); };
	const auto fall = [&] (double ms) { return exp (-2.302585 * dt / std::max (.002, ms / 1000)); };
	const bool down = !v.held && !v.kept;
	if (v.stage == Rise) {
		v.env = rise (v.env);
		if (v.env >= 1) {
			v.stage = Fall;
		}
	} else {
		const double to = v.stage == Fall ? sustain : 0;
		v.env           = to + (v.env - to) * fall (_p[v.stage == Fall ? Decay : Release]);
	}
	/* without its decay, it goes on rising: half way after its time */
	v.ramp = down ? v.ramp * fall (_p[Release]) : _p[Attack] > 0 ? 1 - (1 - v.ramp) * exp (-.693147 * dt / (_p[Attack] / 1000)) : 1;
	v.gate = down ? v.gate * fall (_p[Release]) : 1;

	const auto by_force = [&] (Param lo, Param hi) { return (_p[lo] + (_p[hi] - _p[lo]) * v.velocity) / 100; };

	/* the second envelope: it falls, or comes from below, or is always there */
	const double t   = mod_ms (_p[ModTime]) / 1000, left = t == 0 ? 1 : exp (-2.302585 * v.time / fabs (t));
	const double mod = (t > 0 ? -left : left) * by_force (ModMin, ModMax);
	v.time += dt;
	const int    mod_to = (int) (_p[ModTo] + .5), lfo_to = (int) (_p[LfoTo] + .5);
	const double wheel  = (_p[WheelMin] + (_p[WheelMax] - _p[WheelMin]) * _wheel) / 100 * (mod_to == ToLfo ? (t > 0 ? 1 - left : left) * by_force (ModMin, ModMax) : 1);
	double       add[ToLfo + 1] = {};
	add[mod_to] = mod;
	/* that of the pitch is finer below, and the square one only goes up */
	add[lfo_to] += lfo_to == ToPitch ? _lfo * wheel * wheel * (_p[LfoWave] > 2.5 && _p[LfoWave] < 3.5 ? 1 : .8) : _lfo * wheel;

	/* pitch: everything goes in frequency, and not in notes */
	const auto   hertz    = [] (double key) { return 440 * pow (2, (key - 69) / 12); };
	const double goal     = hertz (v.key);
	v.hz += (goal - v.hz) * (_p[Glide] > 0 ? 1 - exp (-2.302585 * dt / (_p[Glide] / 1000)) : 1);
	const double low_bend = _p[BendDown] > .5 ? _p[BendDown] - 1 : _p[BendUp]; /* the first one is Linked */
	const double bend     = _bend * (_bend > 0 ? _p[BendUp] : low_bend);
	const double hz       = v.hz * pow (2, (bend + 12 * (_p[Octave] - 2) + (_p[Tune] + _p[Analog] / 100 * (1.5 + .3 * v.off)) / 100) / 12) * std::max (.01, 1 + add[ToPitch]);
	const double inc      = clamp (hz / (2 * _rate), 0, .45);

	/* the oscillators */
	const int    wave = (int) (_p[Wave] + .5), sub = (int) (_p[SubWave] + .5);
	const double mix  = clamp (_p[Mix] / 100 - .5 * add[ToMix], 0, 1);
	const double thin = 2.48 / 48000 * hz, pulse = clamp ((wave - 2) / 100., 0, 1);
	const double width = clamp (thin + (.5 - thin) * (1 - pulse) - .49 * add[ToPulse], std::min (thin, .5), 1 - std::min (thin, .5));
	if (v.wide < 0) {
		v.wide = v.next = width;
	}

	/* the filter */
	const int    mode  = (int) (_p[FilterMode] + .5), tap = mode == 0 ? 2 : mode == 1 ? 3 : 4;
	const double reso  = clamp (_p[Resonance] / 100 + add[ToResonance], 0, 1);
	const double k     = 5.86 * reso, kept = mode == 2 ? .97 : 0;
	const double base  = _p[Cutoff] / 100 + by_force (AdsrMin, AdsrMax) * v.env + .9724 * _p[Key] / 100 * (69 + 12 * log2 (v.hz / 440) + bend - 64) / 12 / 9.966 + .25 * add[ToCutoff]
	                  ;
	const double fm    = .6155 * add[ToFM];
	const auto   shape = [&] (double c) { return tan (pi * .02 * pow (1000, std::min (.986, c)) / (_rate / 1000 * 2)); };
	double       g     = shape (base);
	const double loss  = pow (10, -.0275 * tap / 20 * .02 * pow (1000, std::min (.986, base)));
	/* Drive rounds what comes in more and more; Filter Boost gives less to the filter and takes more from it */
	const double part = _p[Drive] / 100, drive = 1 + 7.94 * part, after = pow (.709, part * sqrt (part)), boost = _p[Boost] > .5 ? 3.162 : 1;

	const double soft_ = _p[AmpMin] / 100, loud = _p[AmpMax] / 100, force = soft_ * soft_ + (loud * loud - soft_ * soft_) * v.velocity * v.velocity;
	const int    amp   = (int) (_p[AmpMode] + .5);
	const double to    = (amp == 0 ? v.ramp : amp == 1 ? v.env : v.gate) * force * std::max (0., 1 + add[ToVolume]) * loss * boost * 2.7;

	const double   A = .278;
	const uint32_t m = 2 * n;
	double         hiss = 0;
	for (uint32_t i = 0; i < m; ++i) {
		if (sub == 6 && !(i & 1)) {
			hiss = noise (); /* as many as samples of the sound */
		}
		/* all of them fall together, and one is counted from the other */
		v.phase += inc / 4;
		const bool turn = v.phase * 4 - floor (v.phase * 4) < inc;
		v.phase -= floor (v.phase);
		const double p4 = v.phase, p2 = 2 * p4 - floor (2 * p4), p = 4 * p4 - floor (4 * p4);
		const double q4 = p4 < .25 ? p4 + .75 : p4 - .25; /* two octaves below goes up with one octave below */
		if (turn) {
			v.wide = v.next;
			v.low  = false;
		}
		if (!v.low && p >= v.wide) {
			v.low  = true;
			v.next = width;
		}
		const double tri = 4 * fabs (p - .5) - 1;
		double       x   = 0;
		if (mix < 1) {
			double o;
			if (wave == 0) {
				o = tri;
			} else if (wave == 1) {
				o = LogicDSP::saw (p, inc);
			} else {
				const double other = p - v.wide;
				o = LogicDSP::saw (other < 0 ? other + 1 : other, inc) - LogicDSP::saw (p, inc) + 2 * v.wide - 1;
			}
			x += (1 - mix) * o;
		}
		if (mix > 0) {
			double o = 0;
			switch (sub) {
				case 0: o = -LogicDSP::pulse (p2, inc / 2); break;
				case 1: o = LogicDSP::pulse (q4, inc / 4, .25); break;
				case 2: o = LogicDSP::pulse (q4, inc / 4); break;
				case 3: o = 2 / 3. * LogicDSP::pulse (q4, inc / 4) - LogicDSP::pulse (p2, inc / 2) / 3; break;
				case 4: o = .25 * LogicDSP::pulse (q4, inc / 4) - .75 * LogicDSP::pulse (p2, inc / 2); break;
				case 6: o = 1.1 * hiss; break;
				default: break;
			}
			x += mix * o;
		}
		if (fm != 0) {
			g = shape (base + fm * tri);
		}
		x = after / boost * top * round (A * drive * x / top);
		two[i] += v.filter (x, g, k, kept, tap) * (v.was + (to - v.was) * (i + 1.) / m);
	}
	v.was = to;
	if (down && std::max (std::max (v.env, v.ramp), v.gate) < 1e-5) {
		v.on = false;
	}
}

void
Engine::block_of (float* mono, uint32_t n)
{
	double two[2 * block] = {};
	lfo (n);
	for (auto& v : _v) {
		if (v.on) {
			voice (v, two, n);
		} else {
			v.phase += .37; /* anywhere */
			v.phase -= floor (v.phase);
		}
	}
	const double hp = exp (-pi * 20 / _rate);
	for (uint32_t i = 0; i < n; ++i) {
		double o[2];
		for (int k = 0; k < 2; ++k) {
			_hp_y = hp * (_hp_y + two[2 * i + k] - _hp_x);
			_hp_x = two[2 * i + k];
			o[k]  = _hp_y;
		}
		mono[i] = _half (o[0], o[1]);
	}
}

void
Engine::run (float* l, float* r, uint32_t n)
{
	const double volume = _p[Volume] <= -60 ? 0 : pow (10, _p[Volume] / 20);
	const int    kind   = (int) (_p[Chorus] + .5);
	const size_t size   = _line.size ();
	/* half of what comes in, and half of it later: how much later goes in a line up and down, each side by itself */
	const auto   up     = [] (double at) { const double u = at - floor (at); return 4 * fabs (u - .5) - 1; };
	const double slow   = 1 - exp (-1 / (.02 * _rate)); /* and its corners are round */
	const auto   later  = [&] (int side) {
		switch (kind) {
			case 1: return 1.175 + 1.15 * up (.5 * _sweep + .5 + .5 * side);
			case 2: return 1.743 + 1.73 * up (_sweep / 1.2 + .5 + .25 * side);
			default: return 1.459 + 1.035 * up (.5 * _sweep + .5 + .5 * side) + .39 * up (5.6 * _sweep + .5 + .5 * side);
		}
	};
	const auto echo = [&] (double back) {
		const double whole = floor (back), f = back - whole;
		const size_t i = _at + size - (size_t) whole;
		const double a = _line[(i + 1) % size], b = _line[i % size], c = _line[(i - 1) % size], d = _line[(i - 2) % size];
		return b + .5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
	};
	for (uint32_t i = 0; i < n; i += block) {
		const uint32_t m = std::min<uint32_t> (block, n - i);
		float          x[block];
		block_of (x, m);
		for (uint32_t k = 0; k < m; ++k) {
			_line[_at] = x[k];
			l[i + k] = r[i + k] = x[k] * volume;
			if (kind) {
				float* out[] = { l, r };
				for (int side = 0; side < 2; ++side) {
					_back[side] += (later (side) - _back[side]) * slow;
					out[side][i + k] = .5 * (x[k] + echo (std::max (1., _back[side] * _rate / 1000))) * volume;
				}
			}
			_at = (_at + 1) % size;
			_sweep += 1 / _rate;
			if (_sweep >= 60) {
				_sweep -= 60; /* all of them are then where they began */
			}
		}
	}
}

} // namespace ES1
