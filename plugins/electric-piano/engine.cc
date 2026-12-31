/*
 * OpenLogic - Vintage Electric Piano: its sound
 *
 * A sine that fades, in front of a pickup that does not hear in a straight
 * line: that is why the high tones fade first and a soft note is a plain one.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "engine.h"
#include "models.h"

namespace EP {

using FX::Biquad;
using FX::db;
using FX::pi;

/** beats of each choice of a rate that follows the tempo */
double const beats[] = { 16, 8, 4, 2, 3, 1, 1.5, .5, .75, 1 / 3., .25, .375, 1 / 6., .125 };

static const double defaults[n_params] = { 1, 130, 100, 1, 1, 0, .4, 100, 88, 0, .6, 1, 4, 3, 1, 0, 1, 10000, 0, 1, 1, 3, 0, 0, 1, 1, 2, 5, 10, 180, 1, .69, 0, -2, 75, 2, 2, 1 };

Engine::Engine (double rate)
	: _p (defaults)
	, _rate (rate)
	, _phaser (rate)
	, _tremolo (rate)
	, _chorus (rate)
{
	for (int s = 0; s < 2; ++s) {
		/* the pianos were heard with the equalizer that comes in the factory: it is taken away here, and put again later */
		_flat[0][s].set (Biquad::LowShelf, 180, .7, -3, rate);
		_flat[1][s].set (Biquad::HighShelf, 2200, .7, -4, rate);
		_flat[2][s].set (Biquad::LowShelf, 110, .7, -4.5, rate);
		_dc[s].set (Biquad::High, 18, .7, 0, rate);
	}
}

void
Engine::silence ()
{
	for (auto& v : _v) {
		v.on = false;
	}
	_pedal = false;
	_phaser.clear ();
	_chorus.clear ();
}

static double
curve (double const* q, double u)
{
	return exp (q[0] + q[1] * u + q[2] * u * u);
}

void
Engine::note_on (int key, double velocity)
{
	const int   most = std::max (1, std::min<int> (n_voices, _p[Voices] + .5));
	Voice*      v    = 0;
	int         n    = 0;
	for (auto& w : _v) { /* the same tine is hit again */
		n += w.on;
		if (w.on && w.key == key) {
			v = &w;
		}
	}
	if (!v) {
		for (auto& w : _v) {
			if (n >= most ? w.on && (!v || w.age < v->age) : !w.on) {
				v = &w;
				if (n < most) {
					break;
				}
			}
		}
	}
	const double phase = v->on && v->key == key ? v->phase : 0, pole = v->pole;
	*v                 = Voice ();
	v->on = v->down = true;
	v->key          = key;
	v->age          = ++_age;
	v->model        = std::max (0, std::min<int> (n_models - 1, _p[Model_] + .5));
	v->phase        = phase;
	v->pole         = pole;
	Model const& m  = models[v->model];
	/* the table was measured between 36 and 96: outside of there it goes on in a straight line */
	const double u  = std::max (-1.25, std::min (1.75, (key - 60) / 24.));
	v->swing        = curve (m.swing, u) * pow (velocity, m.touch);
	v->loud         = curve (m.loud, u);
	v->bell         = m.bell * velocity * _p[Bell];
	v->knock        = .02 * velocity * velocity;
	_seed           = key * 7919u + 3;
	_seed           = _seed * 1664525u + 1013904223u;
	v->away         = ((_seed >> 16 & 0xffff) / 32768. - 1) * .07 * _p[Warmth];
	/* low keys at the left; measured at an octave each */
	static const double place[] = { 14, 11.2, 5.6, 1.55, -2.2, -6.4, -12.5, -16 };
	const double        k = std::max (0., std::min (6.999, (key - 24) / 12.)), side = (place[(int) k] + (place[(int) k + 1] - place[(int) k]) * (k - (int) k)) * _p[Stereo] / 100;
	v->right        = sqrt (2 / (1 + db (2 * side)));
	v->left         = v->right * db (side);
}

void
Engine::note_off (int key)
{
	for (auto& v : _v) {
		if (v.on && v.down && v.key == key) {
			v.down = false;
			v.kept = _pedal;
			if (!_pedal) {
				v.knock = std::max (v.knock, .012 * _p[Damper] * std::min (1., v.swing));
			}
		}
	}
}

void
Engine::pedal (bool yes)
{
	_pedal = yes;
	if (!yes) {
		for (auto& v : _v) {
			v.kept = false;
		}
	}
}

void
Engine::run (float* left, float* right, uint32_t n)
{
	double const* p = _p;
	std::fill (left, left + n, 0.f);
	std::fill (right, right + n, 0.f);
	const double release = exp (-6.907755 / (.085 * std::max (.05, p[Release] / 100) * _rate)), bend = _bend * (_bend > 0 ? p[BendUp] : p[BendDown]);
	const double knock_off = exp (-1 / (.006 * _rate));

	for (auto& v : _v) {
		if (!v.on) {
			continue;
		}
		Model const& m    = models[v.model];
		const double u    = std::max (-1.25, std::min (1.75, (v.key - 60) / 24.)), far = (v.key - 60) / 48.;
		const double tune = v.away + p[Tune] / 100 + (far > 0 ? p[StretchHigh] * far * far * .5 : -p[StretchLow] * far * far * .5);
		const double inc  = 440 * pow (2, (v.key - 69 + bend + tune) / 12) / _rate;
		const double fade = exp (-curve (m.fade, u) * 130 / std::max (5., p[Decay]) / _rate), b_fade = exp (-7.5 * (1 + std::max (0., u)) / _rate);
		const double dull = 1 - exp (-2 * pi * std::min (m.dull, _rate * .45) / _rate), k = 2 * m.power;
		const double b1 = inc * 9.08, b2 = inc * 16.94, soften = inc > .1 ? .5 : 1; /* the highest ones have no room for more */
		for (uint32_t i = 0; i < n; ++i) {
			v.phase += inc;
			v.phase -= floor (v.phase);
			const double a = 2 * pi * v.phase, x = v.swing * soften * sin (a) - m.off;
			double       y = -k * x * v.swing * cos (a) * exp (-(m.power + 1) * log (1 + x * x)) * v.loud;
			v.pole += (y - v.pole) * dull;
			y = v.pole;
			if (v.bell > 1e-7) {
				v.pb[0] += b1;
				v.pb[0] -= floor (v.pb[0]);
				v.pb[1] += b2;
				v.pb[1] -= floor (v.pb[1]);
				y += v.bell * ((b1 < .45 ? sin (2 * pi * v.pb[0]) : 0) + (b2 < .45 ? .4 * sin (2 * pi * v.pb[1]) : 0));
				v.bell *= b_fade;
			}
			if (v.knock > 1e-6) {
				_seed = _seed * 1664525u + 1013904223u;
				v.off_by += ((int32_t) _seed / 2147483648. - v.off_by) * .06;
				y += v.knock * v.off_by;
				v.knock *= knock_off;
			}
			v.swing *= fade;
			if (!v.down && !v.kept) {
				v.out *= release;
			}
			y *= v.out;
			left[i] += y * v.left;
			right[i] += y * v.right;
		}
		if (v.out < 1e-5 || v.swing * v.loud < 1e-7) {
			v.on = false;
		}
	}

	const bool eq = p[EqOn] > .5, drive = p[DriveOn] > .5 && p[DriveGain] > 1.001, phaser = p[PhaserOn] > .5, tremolo = p[TremoloOn] > .5, chorus = p[ChorusOn] > .5 && p[ChorusIntensity] > .1;
	for (int s = 0; s < 2; ++s) {
		_bass[s].set (Biquad::LowShelf, 180, .7, p[Bass], _rate);
		_treble[s].set (Biquad::HighShelf, 2200, .7, p[Treble], _rate);
		_tone[s].set (Biquad::Low, p[DriveTone], .7, 0, _rate);
		_boost[s].set (Biquad::LowShelf, 110, .7, 6 * p[BassBoost] / 100, _rate);
	}
	const auto   note   = [&] (int a) { return _tempo / 60 / beats[std::max (0, std::min (13, (int) (p[a] + .5)))]; };
	const double hz_p   = p[PhaserSync] > .5 ? note (PhaserNote) : p[PhaserRate], hz_t = p[TremoloSync] > .5 ? note (TremoloNote) : p[TremoloRate];
	const double depth  = std::min (1., p[TremoloDepth] / 100 + (p[WheelTremolo] > .5 ? _wheel : 0)), volume = db (p[Volume] + 2), g = p[DriveGain];
	for (uint32_t i = 0; i < n; ++i) {
		double x[2] = { left[i], right[i] };
		for (int s = 0; s < 2; ++s) {
			x[s] = _boost[s](_flat[2][s](_flat[1][s](_flat[0][s](_dc[s](x[s])))));
			if (eq) {
				x[s] = _treble[s](_bass[s](x[s]));
			}
			if (drive) {
				const double y = x[s] * g * 1.6;
				/* the first is round, the second is not the same above and below */
				x[s] = _tone[s](p[DriveType] < .5 ? FX::soft (y) : FX::soft (y + .35) - .336) / (1 + .25 * (g - 1)) / 1.2;
			}
		}
		if (phaser) {
			_phaser.phaser (x[0], x[1], hz_p, 1, p[PhaserColor] / 100, p[PhaserStereo] / 360);
		}
		if (chorus) {
			_chorus.chorus (x[0], x[1], p[ChorusRate], p[ChorusIntensity] / 100);
		}
		if (tremolo) {
			_tremolo.tremolo (x[0], x[1], hz_t, depth, p[TremoloStereo] / 360);
		}
		left[i]  = x[0] * volume;
		right[i] = x[1] * volume;
	}
}

} // namespace EP
