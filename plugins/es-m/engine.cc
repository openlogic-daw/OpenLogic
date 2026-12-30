/*
 * OpenLogic - the sound of ES M
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "engine.h"

namespace ESM {

static const double pi = 3.14159265358979323846;

/* fitted to what Logic exported, see docs/es-m.md */
static const double most_k = 6.6, kept_bass = .79, loop_top = .515, most_drive = 40;

static double
clamp (double v, double lo, double hi)
{
	return std::max (lo, std::min (hi, v));
}

/** like tanh, and cheaper */
static double
soft (double x)
{
	x = clamp (x, -3, 3);
	return x * (27 + x * x) / (27 + 9 * x * x);
}

static const double defaults[n_params] = { 22.6, 1, 0, 34.6, 50.4, 2400, 27, 65, 6050, 9, 0, 0, 12, 0, 0 };

Engine::Engine (double rate)
	: _p (defaults)
	, _rate (rate)
	, _velocity (0)
	, _note (36)
	, _target (36)
	, _bend (0)
{
	_keys.reserve (128);
	silence ();
}

void
Engine::silence ()
{
	_keys.clear ();
	_on = _held = false;
	_phase = .5;
	_sub   = .25;
	_attack = _env = _filter_env = 0;
	_release                     = 1;
	_hp_x = _hp_y = 0;
	std::fill (_s, _s + 4, 0.);
	_half.reset ();
}

void
Engine::note_on (int key, double velocity)
{
	const bool legato = _held;
	_keys.push_back (key);
	_target = key;
	if (legato) {
		/* the same sound goes to another key, and its envelopes go on */
		return;
	}
	if (!_on) {
		_phase  = .5;
		_sub    = .25;
		_attack = 0;
	} else {
		/* what still sounds is not cut */
		_attack = clamp (_env * _release, 0, 1);
	}
	_on = _held = true;
	_note       = key;
	_velocity   = velocity;
	_env = _filter_env = _release = 1;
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
	if (_keys.empty ()) {
		_held = false;
	} else {
		_target = _keys.back ();
	}
}

void
Engine::all_off ()
{
	_keys.clear ();
	_held = false;
}

/** Four poles with their feedback, heard after the third. What goes around is
 * what comes out less most of what goes in, and it is rounded: the bass stays,
 * and the resonance alone never goes too far */
double
Engine::ladder (double x, double g, double k)
{
	const double G = g / (1 + g), h = 1 / (1 + g);
	const double S = h * (G * G * G * _s[0] + G * G * _s[1] + G * _s[2] + _s[3]);
	const double G4 = G * G * G * G;
	const double y4 = (G4 * x * (1 + k * kept_bass) + S) / (1 + k * G4);
	double       y  = x - loop_top * soft (k * (y4 - kept_bass * x) / loop_top), third = 0;
	for (int i = 0; i < 4; ++i) {
		const double v = (y - _s[i]) * G;
		y              = v + _s[i];
		_s[i]          = y + v;
		if (i == 2) {
			third = y;
		}
	}
	return third;
}

void
Engine::run (float* l, float* r, uint32_t n)
{
	/* a decay takes away 20 dB in its time; the longest one never ends */
	auto fall = [&] (double ms) { return ms >= 9999 ? 1 : exp (-2.302585 / (std::max (1., ms) / 1000 * _rate)); };

	const double glide = _p[Glide] > 0 ? 1 - exp (-2.4 / (_p[Glide] / 1000 * _rate)) : 1;
	const double env = fall (_p[VolumeDecay]), fenv = fall (_p[FilterDecay]), rel = exp (-1 / (.0087 * _rate));
	const double mix = _p[Mix] / 100, k = most_k * _p[Resonance] / 100;
	const double octave = _p[Octave] <= .5 ? 0 : _p[Octave] <= 1.5 ? -12 : -24;
	const double down   = _p[BendDown] > .5 ? _p[BendDown] - 1 : _p[BendUp]; /* the first one is Linked */
	const double bend   = _bend > 0 ? _bend * _p[BendUp] : _bend * down;
	const double soft_by = 1 - _p[VolumeVelo] / 100, force = 1 - (1 - soft_by * soft_by) * (1 - _velocity * _velocity);
	const double volume = _p[Volume] <= -60 ? 0 : pow (10, _p[Volume] / 20);
	const double drive  = _p[Overdrive] / 100, gain = pow (10, drive * most_drive / 20);
	const double depth  = _p[FilterDepth] / 100 * (1 - _p[FilterVelo] / 100 * (1 - _velocity));
	const double hp     = exp (-pi * 20 / _rate);

	for (uint32_t i = 0; i < n; ++i) {
		if (!_on) {
			l[i] = r[i] = 0;
			continue;
		}
		_note += (_target - _note) * glide;
		if (!_held) {
			_release *= rel;
		}
		_env *= env;
		_filter_env *= fenv;
		_attack        = std::min (1., _attack + 1 / (.004 * _rate));
		const double a = _attack * _env * _release * force;

		const double key = _note + bend + octave + _p[Tune] / 100, hz = 440 * pow (2, (key - 69) / 12);
		const double inc = std::min (.45, hz / (2 * _rate));
		const double fc = clamp (5.5 * pow (2, 10.15 * (_p[Cutoff] / 100 + depth * _filter_env) + .766 * (_note + bend - 36) / 12) * (1 - .025 * std::min (1., _p[Resonance] / 60)), 5, _rate * .45);
		/* it loses a bit when it is wide open */
		const double level = pow (10, (.6 + std::min (1., _p[Resonance] / 60) - 1.15 * pow (fc / 18000, 1.4)) / 20);
		const double g = tan (pi * fc / (2 * _rate));

		double two[2];
		for (double& o : two) {
			/* the one below falls with every second fall of the saw: half of each make a saw an octave lower */
			_sub += inc / 2;
			_sub -= floor (_sub);
			_phase = 2 * _sub - floor (2 * _sub);
			/* the mix is rounded: the saw bends, and the square stays as it is */
			const double m = (1 - mix) * LogicDSP::saw (_phase, inc) - mix * LogicDSP::pulse (_sub, inc / 2);
			double       x = .6036 * (m - .266 * m * m * m);
			x        = ladder (x * level, g, k) * a;
			_hp_y    = hp * (_hp_y + x - _hp_x);
			_hp_x    = x;
			o        = drive > 0 ? _hp_y + (soft (_hp_y * gain) - _hp_y) * std::min (1., drive * 10) : _hp_y;
		}
		l[i] = r[i] = _half (two[0], two[1]) * volume;
		if (!_held && _release < 1e-5) {
			_on = false;
		}
	}
}

} // namespace ESM
