/*
 * OpenLogic - a room made of eight delays that feed each other
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#pragma once

#include "effect.h"

namespace OpenLogic {

/** Feedback delay network: each delay hears all the others through a Hadamard
 * matrix, that neither adds nor loses energy. What it loses is said by the time
 * of the reverb, for the low, middle and high part of the sound */
struct Tank {
	enum { Lines = 8 };

	Line   _line[8];
	Line   _in[4][2];
	Pole   _low[4], _high[4];
	Glide  _glide[8];
	Cycle  _cycle;
	double _rate = 48000;
	double _length[8];
	double _loss[8][3];
	double _swing = 0;
	double _turn = 0;
	double _dense = .7;
	double _late = .25;

	void start (double rate)
	{
		_rate = rate;
		for (int i = 0; i < Lines; ++i) {
			_line[i].size (int (rate * .4));
			_length[i] = 1000;
			for (int k = 0; k < 3; ++k) {
				_loss[i][k] = 0;
			}
		}
		for (int i = 0; i < 4; ++i) {
			_in[i][0].size (int (rate * .1));
			_in[i][1].size (int (rate * .1));
		}
	}
	/** @param size 1 for a room with delays from 29 to 79 ms
	 * @param seconds until it is 60 dB quieter; less than 0: for ever
	 * @param low @param high how much longer or shorter these parts last
	 * @param dense 0 to 1
	 * @param swing ms that the delays move, @param hz how fast */
	void set (double size, double seconds, double low, double low_hz, double high, double high_hz, double dense, double swing, double hz)
	{
		static const double times[] = { 29.3, 34.7, 41.1, 47.9, 53.3, 61.7, 68.9, 78.7 };
		for (int i = 0; i < Lines; ++i) {
			_length[i] = clamp (times[i] * size, 2, 380) * _rate / 1000;
			for (int k = 0; k < 3; ++k) {
				const double t = seconds * (k == 0 ? low : k == 2 ? high : 1);
				_loss[i][k]    = seconds < 0 ? 1 : pow (10, -3 * _length[i] / (hi (.02, t) * _rate));
			}
		}
		for (int i = 0; i < 4; ++i) {
			_low[i].set (low_hz / _rate);
			_high[i].set (high_hz / _rate);
		}
		_dense = dense * .72;
		_swing = swing * _rate / 1000;
		_turn  = hz / _rate;
	}
	/** @param s what goes in and what comes out
	 * @param slow longer diffusion: the sound takes a while to come, 0 to 1 */
	void run (Frame& s, double slow)
	{
		static const double small[] = { 4.77, 3.59, 12.73, 9.31 };
		double              x[8];
		double              a = s.l, b = s.r;
		for (int i = 0; i < 4; ++i) {
			const double d = small[i] * (1 + slow * 5) * _rate / 1000;
			a = _in[i][0].diffuse (a, d, _dense);
			b = _in[i][1].diffuse (b, d * 1.07, _dense);
		}
		const double q = _cycle.step (_turn);
		for (int i = 0; i < Lines; ++i) {
			const double move = _swing > 0 ? _swing * (1 + sine (q + i / 8. + (i % 2) * _late)) : 0;
			const double y = _line[i].at (_glide[i].run (_length[i], .0004) + move);
			const double l = _low[i >> 1].low (y, i % 2), h = _high[i >> 1].high (y - l, i % 2);
			x[i] = l * _loss[i][0] + (y - l - h) * _loss[i][1] + h * _loss[i][2];
		}
		s.l = (x[0] - x[2] + x[4] - x[6]) * .5;
		s.r = (x[1] - x[3] + x[5] - x[7]) * .5;
		for (int half = 1; half < Lines; half *= 2) {
			for (int i = 0; i < Lines; ++i) {
				if ((i & half) == 0) {
					const double u = x[i], v = x[i + half];
					x[i]        = (u + v) * .70710678;
					x[i + half] = (u - v) * .70710678;
				}
			}
		}
		for (int i = 0; i < Lines; ++i) {
			_line[i].put (x[i] + (i % 2 ? b : a) * .5);
		}
	}
};

} // namespace OpenLogic
