/*
 * OpenLogic - envelopes and low frequency oscillators of the instruments
 *
 * As measured in Logic Pro 13 (docs/quick-sampler.md): the attack is a line, and
 * the decay falls the same dB per second and is at the sustain when its time ends.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <cstdint>

#ifndef M_PI
#define M_PI 3.14159265358979323846
#endif

namespace LogicDSP {

class Envelope
{
public:
	/** in the order of the menu. Without release: AD, A, ADS and AHDS */
	enum Type { AD, AR, ADSR, AHDSR };
	struct Shape {
		Type   type    = ADSR;
		double attack  = 0, hold = 0, decay = 0, sustain = 1, release = 0; ///< seconds, and 0..1
		bool   gated   = true; ///< the end of the note is heard
	};

	void start ()
	{
		_stage = Attack;
		_t     = 0;
		_v     = 0;
	}
	void release (Shape const& s)
	{
		if (s.gated && s.type != AD && _stage != Off && _stage != Release) {
			_stage = Release;
			_t     = 0;
			_from  = _v;
		}
	}
	bool   off () const { return _stage == Off; }
	bool   releasing () const { return _stage == Release; }
	double value () const { return _v; }

	/** @p dt seconds later */
	double advance (Shape const& s, double dt)
	{
		_t += dt;
		/* a stage that has ended gives what is left of its time to the next one */
		for (int n = 0; n < 5; ++n) {
			switch (_stage) {
				case Attack:
					if (_t < s.attack) {
						return _v = _t / s.attack;
					}
					next (Hold, s.attack);
					break;
				case Hold: {
					const double h = s.type == AHDSR ? s.hold : 0;
					if (s.type == AR || _t < h) {
						return _v = 1;
					}
					next (Decay, h);
					break;
				}
				case Decay: {
					const double to = s.type == AD ? 0 : level (s.sustain);
					if (_t < s.decay) {
						return _v = std::pow (std::max (floor_ (), to), _t / s.decay);
					}
					next (s.type == AD ? Off : Sustain, s.decay);
					break;
				}
				case Sustain:
					return _v = level (s.sustain);
				case Release:
					if (_t < s.release) {
						return _v = _from * std::pow (floor_ (), _t / s.release);
					}
					_stage = Off;
					break;
				default:
					return _v = 0;
			}
		}
		return _v;
	}

	/** 50 % was 7 dB below */
	static double level (double sustain) { return std::pow (std::max (0., std::min (1., sustain)), 1.168); }

private:
	enum Stage { Attack, Hold, Decay, Sustain, Release, Off };
	static double floor_ () { return 1e-3; }
	void          next (Stage s, double used)
	{
		_stage = s;
		_t -= used;
	}

	Stage  _stage = Off;
	double _t = 0, _v = 0, _from = 0;
};

/** small and always the same from a seed */
class Noise
{
public:
	double operator() () ///< -1..1
	{
		_x = _x * 1664525u + 1013904223u;
		return (int32_t) _x / 2147483648.;
	}

private:
	uint32_t _x = 22222;
};

class LFO
{
public:
	enum Wave { Sine, Triangle, Saw, Square, Random, RandomSmooth };
	struct Shape {
		Wave   wave     = Triangle;
		double rate     = 4.8; ///< Hz
		double fade     = 0;   ///< seconds
		bool   fade_out = false, unipolar = false;
		double phase    = 0; ///< 0..1
	};

	void start (Shape const& s, Noise& n)
	{
		_p    = s.phase - std::floor (s.phase);
		_t    = 0;
		_now  = n ();
		_next = n ();
	}
	double advance (Shape const& s, double dt, Noise& n)
	{
		_t += dt;
		_p += dt * s.rate;
		if (_p >= 1) {
			_p -= std::floor (_p);
			_now  = _next;
			_next = n ();
		}
		double v = 0;
		switch (s.wave) {
			case Sine: v = std::sin (2 * M_PI * _p); break;
			case Triangle: v = _p < .25 ? 4 * _p : _p < .75 ? 2 - 4 * _p : 4 * _p - 4; break;
			case Saw: v = 1 - 2 * _p; break;
			case Square: v = _p < .5 ? 1 : -1; break;
			case Random: v = _now; break;
			case RandomSmooth: v = _now + (_next - _now) * (3 - 2 * _p) * _p * _p; break;
		}
		if (s.unipolar) {
			v = .5 + .5 * v;
		}
		const double f = s.fade > 0 ? std::min (1., _t / s.fade) : 1;
		return v * (s.fade_out ? (s.fade > 0 ? 1 - f : 1) : f);
	}

private:
	double _p = 0, _t = 0, _now = 0, _next = 0;
};

} // namespace LogicDSP
