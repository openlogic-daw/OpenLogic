/*
 * OpenLogic - Beat Breaker and Remix FX: they play again what came some beats ago
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include "multi_ports.h"
#include "parts.h"
#include "tank.h"

namespace OpenLogic {

/* ---- Beat Breaker ---- */

/** Cuts some beats in slices. Each one begins at its Output Beat and lasts until
 * the next one; what it plays is what came at its Input Beat, at another speed
 * or some times. What has not come yet is taken from the time before */
struct BeatBreaker : Effect, BeatBreakerPorts {
	enum { Slices = 8, Next = OutputBeat2 - OutputBeat1 };

	Line   _line[2];
	/** beat where it begins, where it reads, speed, repeats, volume, its slope */
	double _slice[8][6];
	int    _count = 0;
	/** quarter notes until all begins again */
	double _length = 4;
	/** what sounds now, and how many samples ago each reader is */
	int    _now = -1;
	double _d = 1;
	double _old = 1;
	double _rise = 0;
	double _fade = 0;
	double _gain = 1;

	void start ()
	{
		_line[0].size (int (_rate * 20));
		_line[1].size (int (_rate * 20));
		for (int i = 0; i < Slices; ++i) {
			for (int k = 0; k < 6; ++k) {
				_slice[i][k] = 0;
			}
		}
	}
	void slice (double output, double input, double speed, double repeats, double volume, double slope)
	{
		int i = _count;
		/* in the order of their beats */
		while (i > 0 && _slice[i - 1][0] > output) {
			for (int k = 0; k < 6; ++k) {
				_slice[i][k] = _slice[i - 1][k];
			}
			--i;
		}
		_slice[i][0] = output;
		_slice[i][1] = input;
		_slice[i][2] = speed;
		_slice[i][3] = repeats;
		_slice[i][4] = volume;
		_slice[i][5] = slope;
		++_count;
	}
	void set ()
	{
		/* output beat, input beat, speed in %, repeats: four beats each one. Those
		 * without repeats are not there */
		static const double patterns[9][8][4] = {
			/* Half Time */
			{ { 1, 1, 50, 1 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 } },
			/* Instant Triplet */
			{ { 1, 1, 100, 3 }, { 2, 2, 100, 3 }, { 3, 3, 100, 3 }, { 4, 4, 100, 3 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 } },
			/* Reverse End */
			{ { 1, 1, 100, 1 }, { 4, 4, -100, 1 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 } },
			/* Skip Around */
			{ { 1, 1, 100, 1 }, { 2, 1.5, 100, 1 }, { 2.5, 1, 100, 1 }, { 3, 2, 100, 1 }, { 3.5, 3.5, 100, 1 }, { 4, 2.5, 100, 1 }, { 4.5, 1, 100, 1 }, { 1, 1, 0, 0 } },
			/* Sleight of Hand */
			{ { 1, 1, 100, 1 }, { 2.5, 2, 100, 2 }, { 3, 3, 100, 1 }, { 4, 2, 100, 1 }, { 4.5, 4, 100, 2 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 } },
			/* Hold Back */
			{ { 1, 1, 100, 1 }, { 2, 2, 50, 1 }, { 3, 3, 100, 1 }, { 4, 4, 50, 1 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 } },
			/* Scratch Back */
			{ { 1, 1, 100, 1 }, { 2, 2, -150, 1 }, { 2.5, 2, 150, 1 }, { 3, 3, 100, 1 }, { 4, 3.5, -200, 1 }, { 4.25, 3, 200, 1 }, { 4.5, 3.5, -200, 1 }, { 4.75, 3, 200, 1 } },
			/* Gate & Repeat */
			{ { 1, 1, 100, 2 }, { 1.5, 1.5, 100, 2 }, { 2, 2, 100, 4 }, { 3, 3, 100, 2 }, { 3.5, 3.5, 100, 2 }, { 4, 4, 100, 8 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 } },
			/* Instant Fill */
			{ { 1, 1, 100, 1 }, { 3, 2, 100, 1 }, { 3.5, 3, 100, 2 }, { 4, 1, 100, 2 }, { 4.5, 2, 100, 4 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 }, { 1, 1, 0, 0 } }
		};
		const int t = choice (Pattern);
		_count = 0;
		if (t == 1) {
			_length = pow (2, choice (Length));
			for (int i = 0; i < choice (NumberOfSlices); ++i) {
				const int o = i * Next;
				if (_raw[OutputBeat1 + o] - 1 < _length) {
					slice (_raw[OutputBeat1 + o] - 1, _raw[InputBeat1 + o] - 1, _raw[Speed1 + o] / 100, choice (Repeats1 + o), p (Volume1 + o), p (VolumeSlope1 + o) / 100);
				}
			}
			return;
		}
		_length = 4;
		for (int i = 0; t > 1 && i < Slices; ++i) {
			if (patterns[t - 2][i][3] > 0) {
				/* Gate & Repeat: each time it dies away */
				slice (patterns[t - 2][i][0] - 1, patterns[t - 2][i][1] - 1, patterns[t - 2][i][2] / 100, patterns[t - 2][i][3], 0, t == 9 ? -.9 : 0);
			}
		}
	}
	void run (Frame& s)
	{
		const double beat = 60 / _bpm * _rate, at = _beat - floor (_beat / _length) * _length;
		_line[0].put (s.l);
		_line[1].put (s.r);
		int i = _count - 1;
		while (i >= 0 && _slice[i][0] > at) {
			--i;
		}
		double d = 1, gain = 1;
		int    now = -1;
		if (i >= 0) {
			const double from = _slice[i][0], to = i + 1 < _count ? _slice[i + 1][0] : _length, part = (to - from) / hi (1, _slice[i][3]);
			const int    k = int (clamp (floor ((at - from) / hi (1e-6, part)), 0, _slice[i][3] - 1));
			/* samples since it began, how long it is, and how far its first and its
			 * last sample are */
			const double t = (at - from - k * part) * beat, n = part * beat, back = 1 - _slice[i][2], first = (from + k * part - _slice[i][1]) * beat, last = first + n * back;
			double       late = 0;
			while (lo (first, last) + late < -.5) {
				/* this has not come yet */
				late += _length * beat;
			}
			d    = first + t * back + late;
			now  = 100 * i + k;
			gain = from_db (_slice[i][4]);
			const double w = clamp (t / hi (1, n), 0, 1), v = _slice[i][5];
			gain *= v < 0 ? 1 + v * w : 1 - v + v * w;
		}
		d = hi (1, d);
		if (now != _now || fabs (d - _d) > 40) {
			/* the reader that was goes on for a while */
			_old  = _d;
			_rise = 0;
			_fade = ms (.2 + .1 * p (DeClick));
			_now  = now;
		}
		_d = d;
		Frame y = Frame (_line[0].at (d), _line[1].at (d));
		if (_fade > 0) {
			const double c = lo (1, _rise / _fade);
			_old = hi (1, _old);
			y.l  = blend (_line[0].at (_old), y.l, c);
			y.r  = blend (_line[1].at (_old), y.r, c);
			_rise += 1;
			if (c >= 1) {
				_fade = 0;
			}
		}
		_gain += pole (ms (.3 + .03 * p (DeClick))) * (gain - _gain);
		const double m = p (Mix) / 100;
		/* the reader is never nearer than one sample */
		s.l = blend (_line[0].tap (1), y.l * _gain, m);
		s.r = blend (_line[1].tap (1), y.r * _gain, m);
	}
};

/* ---- Remix FX ---- */

/** the effects of a DJ, each one with its switch. None of them clicks when it
 * comes or goes */
struct RemixFx : Effect, RemixFxPorts {
	Line      _line[2], _loop[2], _delay[2];
	Backwards _back;
	Comb      _comb;
	Notches   _notches;
	Svf       _filter[2][2], _wobble[2][2];
	Tank      _tank;
	Glide     _far;
	Cycle     _scratch;
	Dice      _dice;
	Follower  _env;
	Pole      _dark, _hiss;
	/** how much of each effect there is now, 0 to 1 */
	double    _is[11] = { 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0 };
	double    _held[2] = { 0, 0 };
	double    _count = 0;
	double    _since = 0;
	double    _stop = 1;
	double    _speed = 1;
	double    _gate = 1;
	double    _k = 1;

	void start ()
	{
		for (int c = 0; c < 2; ++c) {
			_line[c].size (int (_rate * 8));
			_loop[c].size (int (_rate * 8));
			_delay[c].size (int (_rate * 8));
		}
		_comb.start (_rate);
		_tank.start (_rate);
		_env.set (ms (2), ms (120));
		_dark.set (5500 / _rate);
		_hiss.set (2500 / _rate);
		_k = 1 / ms (8);
	}
	void set ()
	{
		static const double tones[] = { .35, .6, .95 };
		_tank.set (1.1, p (ReverbTime), 1, 200, tones[choice (ReverbTone)], 4500, .95, .4, .6);
	}
	/** the switch of an effect, that takes a while */
	double fade (int i, int control)
	{
		_is[i] = clamp (_is[i] + (on (control) ? _k : -_k), 0, 1);
		return _is[i];
	}
	/** samples of a note value, for what has only 8 seconds */
	double note (int control) const { return clamp (time (choice (control)), 32, _rate * 7.9); }
	void mix (Frame& s, double l, double r, double k)
	{
		s.l = blend (s.l, l, k);
		s.r = blend (s.r, r, k);
	}
	/** those that play the tape in another way */
	void tape (Frame& s)
	{
		_line[0].put (s.l);
		_line[1].put (s.r);
		if (_is[6] == 0) {
			_back._again = true;
		}
		const double reverse = fade (6, Reverse);
		if (reverse > 0) {
			const Frame y = _back.run (_line[0], _line[1], lo (note (ReverseRate), _rate * 3.9), ms (6));
			mix (s, y.l, y.r, reverse);
		}
		if (_is[7] == 0) {
			/* begins with a rest, that is, where the sound is */
			_scratch._p = 0;
		}
		const double scratch = fade (7, Scratch);
		if (scratch > 0) {
			const double d = 1 + _rate * .16 * (.5 - .5 * cos (2 * pi * _scratch.step (p (ScratchRate) * 4 / _rate)));
			mix (s, _line[0].at (d), _line[1].at (d), scratch);
		}
		if (_is[8] == 0) {
			_stop  = 1;
			_speed = 1;
		}
		const double stop = fade (8, TapeStop);
		if (stop > 0) {
			if (on (TapeStop)) {
				_speed = hi (0, _speed - 1 / note (TapeStopSpeed));
			}
			_stop = lo (_stop + 1 - _speed, _rate * 7.9);
			/* a tape that hardly moves gives no sound */
			const double g = lo (1, _speed * 8);
			mix (s, _line[0].at (_stop) * g, _line[1].at (_stop) * g, stop);
		}
		if (_is[3] == 0) {
			_since = 0;
		}
		const double repeat = fade (3, Repeater);
		if (repeat > 0) {
			/* once as it comes, and then always the same */
			const double n = note (RepeaterRate), e = lo (ms (3), n / 4);
			Frame        y = Frame (s.l, s.r);
			_since += 1;
			if (_since > n) {
				y = Frame (_loop[0].at (n - 1), _loop[1].at (n - 1));
			}
			_loop[0].put (y.l);
			_loop[1].put (y.r);
			/* the seam */
			const double at = _since - floor (_since / n) * n, w = _since > n ? lo (1, lo (at, n - at) / e) : 1;
			mix (s, y.l * w, y.r * w, repeat * p (RepeaterMix) / 100);
		}
	}
	void filters (Frame& s)
	{
		const double f = fade (0, Filter), w = fade (1, Wobble), o = fade (2, Orbit), c = p (FilterCutoff);
		if (f > 0) {
			/* to the left a low pass, to the right a high pass */
			const double g = svf_g ((c < 0 ? 20000 * pow (.0035, -c) : 20 * pow (450, c)) / _rate), k = 1.4142 * pow (.045, p (FilterResonance) / 100);
			const double a = from_db (24 * p (FilterDrive) / 100);
			const bool   phat = choice (FilterMode) == 1;
			double       y[2];
			for (int i = 0; i < 2; ++i) {
				double x = i ? s.r : s.l;
				if (phat || a > 1) {
					x = tanh (x * a * (phat ? 1.6 : 1)) / sqrt (a) / (phat ? 1.26 : 1);
				}
				_filter[i][0].run (x, g, k);
				x = c < 0 ? _filter[i][0].low : _filter[i][0].high;
				if (phat) {
					_filter[i][1].run (x, g, 1.8478);
					x = c < 0 ? _filter[i][1].low : _filter[i][1].high;
				}
				/* in the middle it is not there */
				y[i] = blend (i ? s.r : s.l, x, lo (1, fabs (c) * 40));
			}
			mix (s, y[0], y[1], f);
		}
		if (w > 0) {
			const double d = p (WobbleDepth) / 100, g = svf_g (9000 * pow (2, -6.5 * d * (.5 + .5 * sine (song (choice (WobbleRate)) + .75))) / _rate);
			double       y[2];
			for (int i = 0; i < 2; ++i) {
				_wobble[i][0].run (i ? s.r : s.l, g, .35);
				_wobble[i][1].run (_wobble[i][0].low, g, 1.6);
				y[i] = _wobble[i][1].low;
			}
			mix (s, y[0], y[1], w);
		}
		if (o > 0) {
			const double d = p (OrbitDepth) / 100, q = song (choice (OrbitRate)), a = sine (q), b = sine (ahead (q, .25));
			const int    m = choice (OrbitMode);
			Frame        y = Frame (s.l, s.r);
			if (m < 2) {
				y.l = _notches.run (y.l, 0, 8, svf_g (900 * pow (2, 2.5 * d * a) / _rate), .55 * d) * 1.2;
				y.r = _notches.run (y.r, 1, 8, svf_g (900 * pow (2, 2.5 * d * b) / _rate), .55 * d) * 1.2;
			}
			if (m != 1) {
				const Frame z = _comb.run (y, ms (.6 + 4 * d * (1 + a)), ms (.6 + 4 * d * (1 + b)), .6 * d);
				y.l = (y.l + z.l) * .7;
				y.r = (y.r + z.r) * .7;
			}
			/* and around the head */
			y.l *= 1 - .4 * d * (1 + b);
			y.r *= 1 - .4 * d * (1 - b);
			mix (s, y.l, y.r, o);
		}
	}
	void run (Frame& s)
	{
		tape (s);
		filters (s);
		const double down = fade (4, Downsampler);
		if (down > 0) {
			const bool   extreme = choice (DownsamplerMode) == 1;
			/* from the rate of the song to 800 Hz */
			const double hz = 800 * pow (_rate / 800, p (DownsamplerFrequency) / 100) * (extreme ? .5 : 1);
			_count += hz / _rate;
			if (_count >= 1) {
				_count -= floor (_count);
				_held[0] = extreme ? floor (s.l * 32 + .5) / 32 : s.l;
				_held[1] = extreme ? floor (s.r * 32 + .5) / 32 : s.r;
			}
			mix (s, _held[0], _held[1], down);
		}
		const double gater = fade (5, Gater), e = _env.run (loudest (s));
		if (gater > 0) {
			_gate += pole (ms (.8)) * ((song (choice (GaterRate)) < .5 ? 1 : 0) - _gate);
			const double n = on (GaterNoise) ? .25 * e * _hiss.high (_dice.both (), 0) : 0;
			mix (s, (s.l + n) * _gate, (s.r + n) * _gate, gater);
		}
		/* what is in the delay and in the reverb is heard until its end */
		const double d = fade (9, Delay), t = _far.run (note (DelayRate), pole (ms (60)));
		const double l = _dark.low (_delay[0].at (t), 0), r = _dark.low (_delay[1].at (t), 1), f = p (DelayFeedback) / 105;
		_delay[0].put (s.l * d + l * f);
		_delay[1].put (s.r * d + r * f);
		s.l += l * .7;
		s.r += r * .7;
		const double v = fade (10, Reverb) * p (ReverbMix) / 100;
		Frame        w = Frame (s.l * v, s.r * v);
		_tank.run (w, .3);
		s.l = s.l * (1 - .5 * v) + w.l;
		s.r = s.r * (1 - .5 * v) + w.r;
	}
};

void
add_beats (std::vector<Kind>& l)
{
	l.push_back (kind<BeatBreaker> ());
	l.push_back (kind<RemixFx> ());
}

} // namespace OpenLogic
