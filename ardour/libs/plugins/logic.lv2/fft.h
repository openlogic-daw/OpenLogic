/*
 * OpenLogic - Fourier transform for the effects that work with the spectrum
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#pragma once

#include "effect.h"

namespace OpenLogic {

/** Radix 2, in place. Two real signals go as one complex signal */
struct Fft {
	int                 _n = 0;
	std::vector<double> _cos;
	std::vector<double> _sin;

	/** @param n a power of two */
	void size (int n)
	{
		_n = n;
		_cos.assign (n / 2, 0);
		_sin.assign (n / 2, 0);
		for (int i = 0; i < n / 2; ++i) {
			_cos[i] = cos (2 * pi * i / n);
			_sin[i] = sin (2 * pi * i / n);
		}
	}
	/** @param way -1 forwards, 1 back: this one divides by n */
	void run (std::vector<double>& re, std::vector<double>& im, int way) const
	{
		for (int i = 1, j = 0; i < _n; ++i) {
			int bit = _n >> 1;
			while (j & bit) {
				j ^= bit;
				bit >>= 1;
			}
			j |= bit;
			if (i < j) {
				const double a = re[i], b = im[i];
				re[i] = re[j];
				im[i] = im[j];
				re[j] = a;
				im[j] = b;
			}
		}
		for (int half = 1; half < _n; half *= 2) {
			const int step = _n / (2 * half);
			for (int i = 0; i < _n; i += 2 * half) {
				for (int k = 0; k < half; ++k) {
					const int    a = i + k, b = a + half;
					const double c = _cos[k * step], s = way * _sin[k * step];
					const double x = re[b] * c - im[b] * s, y = re[b] * s + im[b] * c;
					re[b] = re[a] - x;
					im[b] = im[a] - y;
					re[a] += x;
					im[a] += y;
				}
			}
		}
		if (way > 0) {
			for (int i = 0; i < _n; ++i) {
				re[i] /= _n;
				im[i] /= _n;
			}
		}
	}
};

} // namespace OpenLogic
