/*
 * OpenLogic - Drum Synth: its sound
 *
 * Heavy Kick, Snappy Snare, Deep Tom and Crash Cymbal were heard in Logic
 * Pro 13, docs/drum-synth.md. The rest of its drums are ours.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "engine.h"

namespace DS {

using FX::Biquad;
using FX::clamp;
using FX::db;
using FX::pi;

char const* const kicks       = "Heavy Kick|Hard Kick|Punch Kick|Air Kick|Tight Kick";
char const* const snares      = "Snappy Snare|Air Snare|Electronic Snare|Mechanical Clap|Synthetic Side Stick|Gritty Snare|Silicon Side Stick|Human Clap";
char const* const percussions = "Deep Tom|Metal Machine|80s Cowbell|Membrane|Tight Tom|Shaker";
char const* const hats        = "Crash Cymbal|Ride Cymbal|Smooth Hi-Hat|Sharp Hi-Hat|Bell Cymbal";

static const double defaults[n_params] = { 0, 0, 0, 0, 0, 0, 0, 0, .3, .78, .55, 0, .8, .9, 0, .23, 0, 0, .3, .8, .57, 0, 1, .1, .63, -3, 1, 0 };

Engine::Engine (double rate)
	: _p (defaults)
	, _rate (rate)
{
}

void
Engine::silence ()
{
	for (auto& v : _v) {
		v.on = false;
	}
}

void
Engine::note_on (int key, double velocity)
{
	double const* p = _p;
	const bool    mono = p[Mode] < .5;
	Voice*        v    = &_v[0];
	if (!mono) {
		for (auto& w : _v) {
			if (!w.on ? v->on : v->on && w.age < v->age) {
				v = &w;
			}
		}
	} else {
		for (auto& w : _v) {
			w.gate_ms = std::min (w.gate_ms, w.t * 1000 + 3); /* only the last one stays */
			if (!w.on) {
				v = &w;
			}
		}
	}
	const double was = v->last;
	*v               = Voice ();
	v->last          = was;
	v->on            = true;
	v->age           = ++_age;
	_hit             = _age % 1000;
	const double k   = p[Tracking] > .5 ? key : 60, f = 440 * pow (2, (k - 81) / 12.); /* an octave under the key */
	const double g   = pow (velocity, .8);
	v->gain          = g;
	const auto after = [] (double u, double a, double b) { return a * pow (b / a, u); };
	const int  rows  = (int) (p[Family] + .5);
	if (rows == 0) {
		static const struct { double tune, rise, ms, click, len, sat, hold; } t[] = {
			{ 1, 1, 1, 1, 1, 0, 1 }, { 1.1, 1.6, .55, 2.6, .7, .45, .6 }, { 1.05, 2.3, .35, 1.8, .5, .2, .8 }, { .9, .7, 1.3, .3, 1.3, 0, .3 }, { 1.2, 1.2, .5, 1.5, .28, .1, .4 }
		};
		auto const&  q  = t[std::max (0, std::min (4, (int) (p[Kick] + .5)))];
		const double u  = p[KickDecay];
		v->hz           = f * q.tune * pow (2, p[KickPitch] / 12);
		v->rise         = q.rise * 2.32 * p[KickSweep];
		v->rise_ms      = 32 * q.ms * after (p[KickShape], .55, 4);
		v->tone         = .5;
		v->tone_ms      = after (u, 250, 32000) * q.len;
		v->hold_ms      = 90 * q.hold * u / .55;
		v->bend_shape   = .7 * p[KickTone];
		v->click        = .05 * q.click * ((q.click > 1.2 ? .25 : .02) + 2.8 * p[KickTone]);
		v->click_ms     = 3.5;
		v->squash       = std::min (1., p[KickSaturation] + q.sat);
		v->a.set (Biquad::Low, after (p[KickTone], 1800, 9000), .7, 0, _rate);
		v->gate_ms      = (q.len < .5 ? 700 : 1500) * after (u, .2, 3.6);
		if (p[Kick] > 2.5 && p[Kick] < 3.5) { /* with air */
			v->noise    = .1 + .2 * p[KickTone];
			v->noise_ms = 120;
			v->b.set (Biquad::Band, 900, .5, 0, _rate);
		}
	} else if (rows == 1) {
		const int    n = std::max (0, std::min (7, (int) (p[Snare] + .5)));
		const double u = p[SnareDecay], tone = p[SnareTone], body = p[SnareBody], tune = pow (2, p[SnarePitch] / 12);
		v->squash      = p[SnareDirt];
		v->hz          = f * 1.9 * tune;
		v->hz2         = f * 3.35 * tune;
		const double len = after (u, 40, 1500) / 141;
		v->a.set (Biquad::High, after (tone, 500, 2600), .7, 0, _rate);
		v->b.set (Biquad::Low, after (tone, 5000, 17000), .7, 0, _rate);
		v->noise = .6;
		switch (n) {
			case 0: v->tone = .42 * body; v->tone_ms = 90 * len; v->tone2 = .42 * body; v->tone2_ms = 70 * len; v->noise = .5; v->noise_ms = 330 * len; v->gate_ms = 125 * len; v->click = .22; v->click_ms = 5; break;
			case 1: v->tone = .4 * body; v->tone_ms = 130 * len; v->noise = .42; v->noise_ms = 420 * len; v->rise = .3; v->rise_ms = 20; break;
			case 2: v->tone = .6 * body; v->tone_ms = 170 * len; v->rise = .9; v->rise_ms = 14; v->tone2 = .3 * body; v->tone2_ms = 90 * len; v->noise = .45; v->noise_ms = 260 * len; break;
			case 3: v->claps = 3; v->clap_ms = 10; v->noise = 2.6; v->noise_ms = 170 * len; v->tone = 0; v->a.set (Biquad::Band, 1150 * tune * after (tone, .7, 1.5), 1.3 + 1.2 * body, 0, _rate); break;
			case 4: v->hz = f * 6.4 * tune; v->hz2 = f * 13.1 * tune; v->tone = .5 * body; v->tone_ms = 60 * len; v->tone2 = .45; v->tone2_ms = 34 * len; v->noise = .1; v->noise_ms = 14; v->click = .4; v->click_ms = 1.5; break;
			case 5: v->tone = .5 * body; v->tone_ms = 140 * len; v->fm = 2.5; v->fm_ms = 80; v->noise = .55; v->noise_ms = 230 * len; v->squash = std::min (1., .5 + p[SnareDirt]); break;
			case 6: v->hz = f * 3.9 * tune; v->hz2 = f * 9.7 * tune; v->tone = .55 * body; v->tone_ms = 80 * len; v->tone2 = .35; v->tone2_ms = 22 * len; v->fm = 1.2; v->fm_ms = 12; v->noise = .06; v->noise_ms = 9; break;
			default: v->claps = 4; v->clap_ms = 13.5; v->noise = 2.4; v->noise_ms = 260 * len; v->a.set (Biquad::Band, 1000 * tune * after (tone, .7, 1.6), .8 + body, 0, _rate); break;
		}
	} else if (rows == 2) {
		const int    n = std::max (0, std::min (5, (int) (p[Percussion] + .5)));
		const double u = p[PercDecay], tone = p[PercTone], snap = p[PercSnap], air = p[PercNoise], tune = pow (2, p[PercPitch] / 12), len = after (u, 30, 6000) / 614;
		v->hz    = f * tune;
		v->hz2   = f * 1.98 * tune;
		v->click = .55 * snap;
		v->click_ms = 5;
		v->a.set (Biquad::High, 300, .7, 0, _rate);
		v->b.set (Biquad::Low, after (tone, 3000, 14000), .7, 0, _rate);
		switch (n) {
			case 0: v->hz = std::max (97. * tune, v->hz); v->tone = .36 * std::min (1., f / 97); v->tone_ms = 850 * len; v->tone2 = .1 + .3 * tone; v->tone2_ms = 260 * len; v->noise = .13 * air; v->noise_ms = 110; v->rise = .12; v->rise_ms = 9; v->hold_ms = 0; break;
			case 1: v->metal = .8; v->metal_ms = 700 * len; v->metal_hz = f * 6 * tune * after (tone, 1, 3); v->metal_q = .8; v->tone = .15; v->tone_ms = 90; v->hz *= 4; v->noise = .2 * air; v->noise_ms = 60; break;
			case 2: v->hz = f * 4.12 * tune; v->hz2 = f * 6.1 * tune; v->tone = .42; v->tone2 = .42; v->tone_ms = v->tone2_ms = 420 * len; v->bend_shape = .9; v->noise = .05 * air; v->noise_ms = 15; break;
			case 3: v->tone = .5; v->tone_ms = 520 * len; v->rise = .5 + tone; v->rise_ms = 45; v->fm = .6 * tone; v->fm_ms = 60; v->noise = .1 * air; v->noise_ms = 25; break;
			case 4: v->hz *= 1.5; v->hz2 *= 1.6; v->tone = .5; v->tone_ms = 330 * len; v->tone2 = .1 + .3 * tone; v->tone2_ms = 90 * len; v->rise = .5; v->rise_ms = 16; v->noise = .12 * air; v->noise_ms = 40; break;
			default: v->tone = 0; v->noise = .6 + 1.4 * air; v->noise_ms = 190 * len; v->claps = 1; v->clap_ms = 28; v->click *= .2; v->a.set (Biquad::Band, 6200 * tune * after (tone, .7, 1.6), 1.1, 0, _rate); break;
		}
	} else {
		const int    n = std::max (0, std::min (4, (int) (p[Hat] + .5)));
		const double u = p[HatDecay], tone = p[HatTone], body = p[HatBody], tune = pow (2, p[HatPitch] / 12);
		static double const lasts[] = { 3600, 3800, 330, 210, 2600 }, noisy[] = { .5, .18, .45, .3, .15 }, bright[] = { 5200, 4200, 7200, 8400, 3400 };
		v->metal    = (n == 4 ? .6 : n == 1 ? .55 : .3) * (.55 + .6 * body);
		v->metal_ms = lasts[n] * after (u, .06, 1) / after (.63, .06, 1);
		v->metal_hz = f * 2.8 * tune;
		v->metal_q  = .8;
		v->noise    = noisy[n];
		v->noise_ms = v->metal_ms * (n == 1 ? .25 : .9);
		v->tone     = 0;
		v->click    = n == 1 || n == 4 ? .5 : .25;
		v->click_ms = n == 1 ? 12 : 4;
		if (n == 1 || n == 4) { /* the cup */
			v->hz = f * 13 * tune; v->hz2 = f * 19.3 * tune; v->tone = .14 * (.3 + body); v->tone2 = .1 * (.3 + body); v->tone_ms = v->tone2_ms = v->metal_ms * .8;
		}
		const double low = bright[n] * after (tone, .3, 1) * pow (2, (k - 60) / 12.) * tune;
		v->a.set (Biquad::High, std::min (15000., low), .8, 0, _rate);
		v->b.set (Biquad::Low, after (tone, 9000, 19500), .7, 0, _rate);
		v->gate_ms  = v->metal_ms * .54;
		v->splash   = n == 0 ? .5 : n == 1 ? .4 : .2;
	}
	static double const parts[n_bells] = { 1, 1.342, 1.5207, 1.8037, 2.4123, 2.8411 };
	for (int i = 0; i < n_bells; ++i) {
		v->bell_hz[i] = v->metal_hz * parts[i];
		v->bell[i]    = .13 * i;
	}
	v->m = v->a;
	v->o.set (Biquad::High, 22, .7, 0, _rate);
}

void
Engine::run (float* left, float* right, uint32_t n)
{
	std::fill (left, left + n, 0.f);
	const double volume = db (_p[Volume] + 3), up = pow (2, _bend * 2 / 12);
	const auto   fall   = [] (double ms, double t) { return exp (-6907.755 * t / ms); };
	for (auto& v : _v) {
		if (!v.on && fabs (v.last) < 1e-6) {
			continue;
		}
		for (uint32_t i = 0; i < n; ++i) {
			double y = 0;
			if (v.on) {
				const double t = v.t, ms = t * 1000;
				v.t += 1 / _rate;
				if (v.tone > 0) {
					const double f = v.hz * up * (1 + v.rise * exp (-ms / v.rise_ms));
					v.p += std::min (.45, f / _rate);
					v.p -= floor (v.p);
					double turn = 2 * pi * v.p;
					if (v.fm > 0) {
						v.pf += std::min (.45, f * 1.41 / _rate);
						v.pf -= floor (v.pf);
						turn += v.fm * exp (-ms / v.fm_ms) * sin (2 * pi * v.pf);
					}
					double s = sin (turn);
					if (v.bend_shape > 0) {
						s = FX::soft (s * (1 + 2.5 * v.bend_shape)) / FX::soft (1 + 2.5 * v.bend_shape);
					}
					y += v.tone * s * fall (v.tone_ms, std::max (0., ms - v.hold_ms) / 1000) * std::min (1., t * 3000);
				}
				if (v.tone2 > 0) {
					v.p2 += std::min (.45, v.hz2 * up / _rate);
					v.p2 -= floor (v.p2);
					double s = sin (2 * pi * v.p2);
					if (v.bend_shape > .8) {
						s = FX::soft (3 * s);
					}
					y += v.tone2 * s * fall (v.tone2_ms, t);
				}
				_seed = _seed * 1664525u + 1013904223u;
				const double w = (int32_t) _seed / 2147483648.;
				double       air = 0;
				if (v.click > 0) {
					air += v.click * w * exp (-ms / v.click_ms);
				}
				if (v.noise > 0) {
					double e = fall (v.noise_ms, t) * (1 - v.splash * (1 - exp (-ms / 70)));
					if (v.claps) { /* some hands before the last one */
						const int at = (int) (ms / v.clap_ms);
						e            = at < v.claps ? exp (-(ms - at * v.clap_ms) / (v.clap_ms * .35)) * .85 : fall (v.noise_ms, t - v.claps * v.clap_ms / 1000);
						if (v.claps == 1) { /* a shake goes up first */
							e = at < 1 ? ms / v.clap_ms : e;
						}
					}
					air += v.noise * w * e;
				}
				if (v.metal > 0) {
					double s = 0;
					for (int b = 0; b < n_bells; ++b) {
						v.bell[b] += std::min (.45, v.bell_hz[b] * up / _rate);
						v.bell[b] -= floor (v.bell[b]);
						s += v.bell[b] < .5 ? 1 : -1;
					}
					y += v.m (s / n_bells) * v.metal * fall (v.metal_ms, t) * (1 - v.splash * (1 - exp (-ms / 70)));
				}
				y += v.b (v.a (air));
				if (v.squash > 0) {
					const double g = 1 + 9 * v.squash * v.squash;
					y              = FX::soft (y * g * 1.2) / pow (g, .45) / 1.1;
				}
				if (ms > v.gate_ms) {
					y *= std::max (0., 1 - (ms - v.gate_ms) / 12);
					v.on = ms < v.gate_ms + 12;
				}
				y = v.o (y) * v.gain;
				if (t > 14 || (t > .2 && v.tone * fall (v.tone_ms, std::max (0., ms - v.hold_ms) / 1000) + v.tone2 * fall (v.tone2_ms, t) + v.noise * fall (v.noise_ms, t) + v.metal * fall (v.metal_ms, t) < 1e-5)) {
					v.on = false;
				}
			}
			v.last *= .985; /* what there was before goes away without a click */
			left[i] += y;
		}
		if (!v.on) {
			v.last = 0;
		}
	}
	for (uint32_t i = 0; i < n; ++i) {
		left[i] = right[i] = left[i] * volume;
	}
}

} // namespace DS
