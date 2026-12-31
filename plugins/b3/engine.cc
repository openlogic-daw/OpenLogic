/*
 * OpenLogic - Vintage B3: its sound
 *
 * 91 wheels that never stop, and keys that let nine of them through. From
 * what was heard in Logic Pro 13, docs/b3.md
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "engine.h"

namespace B3 {

using FX::Biquad;
using FX::clamp;
using FX::db;
using FX::pi;

static int const    steps[] = { -12, 7, 0, 12, 19, 24, 28, 31, 36 };
/* dB of each place of a drawbar: 2, 3, 5, 6 and 8 were measured */
static double const pulled[] = { -200, -36, -29, -23.5, -17, -11.5, -8.5, -4, 0 };

static const double defaults[n_params] = { 8, 5, 8, 6, 0, 2, 0, 0, 3, 8, 2, 8, 1, 0, 0, 0, 0, 0, 8, 2, 150, 1, 1, 6, .5, 6.85, 0, 0, 10, 1, 0, 1, 1, 1, 0, 150, 500, 1.01, 2.96, 0, 0, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, .5, 1, 0, .11, 0, 1, 0, 38, 1, 1, 1, 0, 1, 6.2, 1, 1, .9, 40, 0,
	.29, .084, .5, 0, 0, 0, 0, 0, .32, 3.8, .096, 13.4, 20, 1800, 0, 1, 0, 1, -5, 0, 0, 2, 0, 36, 60, 0, 1, 0 };

Engine::Engine (double rate)
	: _p (defaults)
	, _rate (rate)
	, _rotor (rate)
	, _room (rate)
{
	uint32_t h = 77;
	for (int i = 0; i < n_wheels; ++i) {
		h             = h * 1664525u + 1013904223u;
		const double a = 2 * pi * (h >> 16) / 65536.;
		_x[i]         = cos (a);
		_y[i]         = sin (a);
		h             = h * 1664525u + 1013904223u;
		_off[i]       = (h >> 16) / 32768. - 1;
	}
	_line[0].size (rate * .006);
	_line[1].size (rate * .006);
	for (auto& d : _dc) {
		d.set (Biquad::High, 25, .7, 0, rate);
	}
}

void
Engine::silence ()
{
	for (auto& k : _k) {
		k.on = false;
	}
	_pedal = false;
	_perc  = 0;
	_room.clear ();
	_line[0].clear ();
	_line[1].clear ();
}

void
Engine::note_on (int key, double velocity)
{
	double const* p     = _p;
	const bool    split = p[Split] > .5;
	const int     board = !split || key >= p[SplitLower] ? 0 : key >= p[SplitPedal] ? 1 : 2;
	bool          alone = true;
	Key*          k     = 0;
	for (auto& o : _k) {
		alone = alone && !(o.on && (o.down || o.kept) && o.board == 0);
		if (o.on && o.key == key) {
			k = &o;
		}
	}
	for (auto& o : _k) {
		if (k) {
			break;
		}
		if (!o.on) {
			k = &o;
		}
	}
	if (!k) {
		k = &_k[0];
		for (auto& o : _k) {
			if (o.age < k->age) {
				k = &o;
			}
		}
	}
	const bool again = k->on && k->key == key;
	k->on = k->down = true;
	k->kept         = false;
	k->key          = key;
	k->board        = board;
	k->age          = ++_age;
	k->sung         = 1;
	const int at    = key + 12 * (int) lrint (p[board == 0 ? TransUpper : board == 1 ? TransLower : TransPedal]);
	/* the contacts do not close all at once, and less so when the key goes down slowly */
	const double spread = (p[ClickMax] - .6 * p[ClickMin] * p[ClickVelocity] * velocity) * (1 - .95 * p[ClickVelocity] * velocity) * .001 * _rate;
	for (int i = 0; i < 9; ++i) {
		int w = at + steps[i];
		while (w < first + 12) {
			w += 12;
		}
		while (w > last) {
			w -= 12;
		}
		k->wheel[i] = w - first;
		_seed       = _seed * 1664525u + 1013904223u;
		k->wait[i]  = spread * (_seed >> 16) / 65536.;
		if (!again) {
			k->level[i] = 0;
		}
	}
	const bool foot = board == 2;
	k->click        = .0016 * (foot ? p[PedalClick] : p[ClickOn]) * (1 - p[ClickVelocity] * (1 - velocity) * .8);
	if (board == 0 && p[Perc] > .5) {
		const int mode = (int) (p[PercMode] + .5); /* mono: only the first of those that are held */
		if (alone || mode > 0) {
			_perc       = .072 * (p[PercSoft] > .5 ? p[PercLevelSoft] : p[PercLevelNormal]) * (1 - p[PercVelocity] * (1 - velocity));
			_perc_wheel = k->wheel[p[PercThird] > .5 ? 4 : 3];
		}
	}
}

void
Engine::note_off (int key)
{
	for (auto& k : _k) {
		if (k.on && k.down && k.key == key) {
			k.down  = false;
			k.kept  = _pedal && _p[RotorBy] < .5;
			k.click = .06 * (k.board == 2 ? _p[PedalClick] : _p[ClickOff]);
			for (double& w : k.wait) {
				_seed = _seed * 1664525u + 1013904223u;
				w     = .022 * _rate * (_seed >> 16) / 65536.;
			}
		}
	}
}

void
Engine::pedal (bool yes)
{
	_pedal = yes;
	if (!yes) {
		for (auto& k : _k) {
			k.kept = false;
		}
	}
}

void
Engine::run (float* left, float* right, uint32_t n)
{
	double const* p = _p;
	double        gain[3][9];
	for (int i = 0; i < 9; ++i) {
		const auto at = [&] (double v) { const int a = std::min (7, (int) v); return .04 * db (pulled[a] + (pulled[a + 1] - pulled[a]) * (v - a)); };
		gain[0][i] = at (p[Upper + i]) * (p[Perc] > .5 ? db (p[PercUpper]) : 1);
		gain[1][i] = at (p[Lower + i]) * db (p[LowerVolume]);
		gain[2][i] = i == 0 ? at (p[Pedals]) * db (p[PedalVolume]) : i == 2 ? at (p[Pedals + 1]) * db (p[PedalVolume]) : 0;
	}
	/* percussion takes the wire of the last drawbar */
	double       tone[n_wheels];
	const double tilt = (p[Tonal] - .5) * 12, age = p[Age];
	for (int i = 0; i < n_wheels; ++i) {
		const double u = (i - 45) / 45.;
		tone[i]        = db (tilt * u + 1.6 * _off[i] - (age > 0 ? age * 9 * fabs (_off[(i * 37) % n_wheels]) : -age * 6 * u));
	}
	const double tune = p[Tune] / 100 + (_bend > 0 ? _bend * p[BendUp] : 0), slow = _bend < 0 ? std::max (0., 1 + _bend) : 1; /* down it is the brake of the motor */
	double       turn_c[n_wheels], turn_s[n_wheels];
	const double leak = .00002 * p[Leak] / .29, cross = .0012 * p[Crosstalk];
	const double contact = 1 - exp (-1 / (.00035 * _rate));
	const double perc = exp (-2.302585 / ((p[PercFast] > .5 ? p[PercTimeFast] : p[PercTimeSlow]) * .001 * _rate));
	double       sustain[3];
	for (int b = 0; b < 3; ++b) {
		const double ms = p[UpSustain + b];
		sustain[b]      = ms < 12 ? 0 : exp (-6.907755 / (ms * .001 * _rate));
	}
	const double bass = 1 - exp (-2 * pi * p[BassFilter] * 4 / _rate);
	const int    vib = (int) (p[VibType] + .5); /* C0 V1 C1 V2 C2 V3 C3 */
	const double reach = (vib == 0 ? 0 : vib < 3 ? .3 : vib < 5 ? .6 : 1.15) * p[VibDepth] * .001 * _rate;
	const bool   mixed = vib && !(vib & 1);
	_color.set (Biquad::Band, p[ClickColor], .8, 0, _rate);
	const bool   fx = p[FxOn] > .5, eq = fx && p[EqOn] > .5, wah = fx && p[WahOn] > .5, dist = fx && p[DistOn] > .5, room = fx && p[RevOn] > .5 && p[RevLevel] > 0;
	for (int s = 0; s < 2; ++s) {
		_low[s].set (Biquad::LowShelf, 200, .7, p[EqLow], _rate);
		_mid[s].set (Biquad::Bell, 1000, .7, p[EqMid], _rate);
		_high[s].set (Biquad::HighShelf, 3500, .7, p[EqHigh], _rate);
		_tone[s].set (Biquad::HighShelf, 1800, .6, p[DistTone], _rate);
	}
	static double const lasts[] = { .35, .3, .6, 1.1, 1.9, 3, 1.6 }, sizes[] = { .5, .25, .45, .8, 1.15, 1.6, .7 }, dulls[] = { .8, .5, .55, .5, .45, .35, .25 };
	const int           mode = std::max (0, std::min (6, (int) (p[RevMode] + .5)));
	const double        volume = db (p[Volume] + 5 - 1.4) * p[Expression], drive = 1 + 22 * p[DistDrive] * p[DistDrive];
	const int           kind = (int) (p[DistType] + .5);
	/* its speed is the switch, or the wheel or the pedal the other way */
	int where = (int) (p[RotorSpeed] + .5);
	if (where != 1 && ((p[RotorBy] > 1.5 && _wheel > .5) || (p[RotorBy] > .5 && p[RotorBy] < 1.5 && _pedal))) {
		where = where ? 0 : 2;
	}
	const auto turned = [&] (double& l, double& r) {
		if (p[Rotor] > .5) {
			_rotor.run (l, r, where, p[RotorFast], p[RotorHaste] * 2.6, p[HornWidth], p[DrumWidth], p[Balance] / 100);
			l *= 2.1;
			r *= 2.1;
		}
	};
	const auto echoed = [&] (double& l, double& r) { _room.run (l, r, .004 * p[RevLevel], lasts[mode], sizes[mode], dulls[mode]); };

	for (uint32_t from = 0; from < n; from += block) {
		const uint32_t m = std::min<uint32_t> (block, n - from);
		_seed            = _seed * 1664525u + 1013904223u;
		_drift += ((_seed >> 16) / 32768. - 1 - _drift) * .02;
		_was += (slow - _was) * .02;
		for (int i = 0; i < n_wheels; ++i) {
			const double far = (i - 45) / 45., cents = far > 0 ? 30 * p[StretchUp] * far * far : -30 * p[StretchLow] * far * far;
			const double f = 440 * pow (2, (i + first - 69 + tune + cents / 100 + .06 * p[Warmth] * _off[(i * 53) % n_wheels] + .25 * p[RandomFm] * _drift * .02) / 12) * _was, w = 2 * pi * f / _rate;
			turn_c[i] = cos (w);
			turn_s[i] = sin (w);
		}
		/* how much of each wheel goes to what is shaken and to what is not, at both ends of the block */
		double straight[block] = {}, shaken[block] = {}, feet[block] = {}, noise[block] = {};
		double wave[n_wheels][block];
		bool   any            = false;
		for (auto const& k : _k) {
			if (k.on) {
				any = true;
			}
		}
		double hum[block]       = {};
		for (int i = 0; i < n_wheels; ++i) {
			double       x = _x[i], y = _y[i];
			const double c = turn_c[i], s = turn_s[i], g = tone[i];
			const double q = .12 * p[Shape];
			for (uint32_t j = 0; j < m; ++j) {
				const double t = x * c - y * s;
				y              = x * s + y * c;
				x              = t;
				wave[i][j]     = g * (y + q * 2 * x * y);
			}
			const double fix = 1.5 - .5 * (x * x + y * y);
			_x[i]            = x * fix;
			_y[i]            = y * fix;
			if (any && leak > 0) {
				for (uint32_t j = 0; j < m; ++j) {
					hum[j] += wave[i][j];
				}
			}
		}
		for (auto& k : _k) {
			if (!k.on) {
				continue;
			}
			const bool   open = k.down || k.kept;
			double*      to   = (k.board == 0 && p[VibUpper] > .5) || (k.board == 1 && p[VibLower] > .5) ? shaken : k.board == 2 ? feet : straight;
			double       most = 0;
			for (int i = 0; i < 9; ++i) {
				const double  g = gain[k.board][i];
				double const* w = wave[k.wheel[i]];
				double const* v = wave[std::min (n_wheels - 1, k.wheel[i] + 1)];
				double        a = k.level[i];
				for (uint32_t j = 0; j < m; ++j) {
					if (k.wait[i] > 0) {
						k.wait[i] -= 1;
					} else if (open) {
						a += (1 - a) * contact;
					} else {
						a = sustain[k.board] > 0 ? a * sustain[k.board] : a - a * contact;
					}
					to[j] += a * g * (w[j] + cross * 20 * v[j]);
				}
				k.level[i] = a;
				most       = std::max (most, a);
			}
			if (k.click > 1e-6) {
				for (uint32_t j = 0; j < m; ++j) {
					_seed = _seed * 1664525u + 1013904223u;
					noise[j] += (int32_t) _seed / 2147483648. * k.click;
					k.click *= exp (-1 / (.0025 * _rate));
				}
			}
			if (!open && most < 1e-5) {
				k.on = false;
			}
		}
		for (uint32_t j = 0; j < m; ++j) {
			_perc *= perc;
			double x = shaken[j] + _color (noise[j] * 6);
			if (p[VibUpper] > .5) {
				x += _perc * wave[(int) _perc_wheel][j];
			} else {
				straight[j] += _perc * wave[(int) _perc_wheel][j];
			}
			x += any ? leak * hum[j] : 0;
			_line[0].push (x);
			_scan += p[VibRate] / _rate;
			_scan -= floor (_scan);
			if (reach > 0) {
				const double late = _line[0](2 + reach * (.5 + .5 * FX::tri (_scan)));
				x                 = mixed ? .62 * (x + late) : late;
			}
			_bass += (feet[j] - _bass) * bass;
			x += straight[j];
			double l = x + _bass, r = l;
			if (p[PedalFx] < .5) {
				l = r = x; /* the pedals go round them */
			}
			if (eq) {
				l = r = _high[0](_mid[0](_low[0](l))) * db (p[EqLevel]);
			}
			if (wah) {
				const double f = std::min (_rate * .4, 350 * pow (2, p[WahRange] * 3 * p[WahPedal])), t = tan (pi * f / _rate);
				const int    w = (int) (p[WahMode] + .5);
				_wah[0].run (l, t, .32 - .22 * p[WahBite]);
				l = r = w == 0 ? _wah[0].low : w == 1 ? _wah[0].high : w == 2 ? l + _wah[0].band * .6 : _wah[0].band * .6 + .1 * l;
			}
			if (dist) {
				const double y = l * drive * 2.2;
				const double z = kind == 0 ? FX::soft (y) : kind == 1 ? clamp (y, -.75, .75) : FX::soft (y + .3) - .2915;
				l = r = _tone[0](z) / 2.2 / pow (drive, .72);
			}
			if (room && p[RevPost] < .5) {
				echoed (l, r);
			}
			turned (l, r);
			if (p[PedalFx] < .5) {
				l += _bass;
				r += _bass;
			}
			if (room && p[RevPost] > .5) {
				echoed (l, r);
			}
			left[from + j]  = _dc[0](l) * volume;
			right[from + j] = _dc[1](r) * volume;
		}
	}
	_turn = floor (_rotor.at () * 48) / 48;
}

} // namespace B3
