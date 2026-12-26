/*
 * OpenLogic - Linear Phase EQ and Spectral Gate
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include "effect.h"
#include "ports.h"
#include "fft.h"

namespace OpenLogic {

/* ---- Linear Phase EQ ---- */

/** The same curves as the Channel EQ without its changes of phase: their gain
 * makes a symmetric response, and the sound goes through it */
struct LinearPhaseEq : Effect, LinearPhaseEqPorts {
	enum { Half = 2048, Size = 8192, Next = Frequency2 - Frequency1 };

	Fft                 _fft;
	std::vector<double> _re, _im, _hr, _hi, _gr, _gi, _yr, _yi;
	std::vector<double> _back[2];
	int                 _pos = 0;
	bool                _dirty = true;
	bool                _first = true;

	void start ()
	{
		_fft.size (Size);
		_re.assign (Size, 0);
		_im.assign (Size, 0);
		_hr.assign (Size, 0);
		_hi.assign (Size, 0);
		_gr.assign (Size, 0);
		_gi.assign (Size, 0);
		_yr.assign (2 * Half, 0);
		_yi.assign (2 * Half, 0);
		_back[0].assign (Size, 0);
		_back[1].assign (Size, 0);
		_first   = true;
		_latency = 3 * Half;
	}
	void set ()
	{
		_dirty = true;
		if (_first) {
			_first = false;
			curve ();
		}
	}
	/** gain of a filter at a frequency, as power
	 * @param c @param d cosines of the frequency and of twice of it */
	double power (Biquad const& f, double c, double d) const
	{
		const double a = f._b0 * f._b0 + f._b1 * f._b1 + f._b2 * f._b2 + 2 * (f._b0 * f._b1 + f._b1 * f._b2) * c + 2 * f._b0 * f._b2 * d;
		const double b = 1 + f._a1 * f._a1 + f._a2 * f._a2 + 2 * (f._a1 + f._a1 * f._a2) * c + 2 * f._a2 * d;
		return a / hi (b, 1e-12);
	}
	void curve ()
	{
		Biquad f[8];
		int    times[8];
		for (int i = 0; i < 8; ++i) {
			times[i] = 0;
		}
		if (on (LowCut)) {
			f[0].high_pass (p (FrequencyLC) / _rate, p (QLC));
			times[0] = choice (OrderLC);
		}
		if (on (FilterL)) {
			f[1].shelf (p (FrequencyL) / _rate, .7071, p (GainL), -1);
			times[1] = 1;
		}
		for (int i = 0; i < 4; ++i) {
			const int o = i * Next;
			if (on (Filter1 + o)) {
				f[2 + i].peak (p (Frequency1 + o) / _rate, 1 / (2 * sinh (.34657 * p (Bandwidth1 + o))), p (Gain1 + o));
				times[2 + i] = 1;
			}
		}
		if (on (FilterH)) {
			f[6].shelf (p (FrequencyH) / _rate, .7071, p (GainH), 1);
			times[6] = 1;
		}
		if (on (HighCut)) {
			f[7].low_pass (p (FrequencyHC) / _rate, p (QHC));
			times[7] = choice (OrderHC);
		}
		const double g = from_db (p (MasterGain));
		for (int i = 0; i <= Size / 2; ++i) {
			const double w = 2 * pi * i / Size, c = cos (w), d = cos (2 * w);
			double       a = 1;
			for (int k = 0; k < 8; ++k) {
				for (int n = 0; n < times[k]; ++n) {
					a *= power (f[k], c, d);
				}
			}
			_hr[i] = sqrt (hi (a, 0)) * g;
			_hi[i] = 0;
			if (i > 0) {
				_hr[(Size - i) % Size] = _hr[i];
				_hi[(Size - i) % Size] = 0;
			}
		}
		_fft.run (_hr, _hi, 1);
		/* around 0: now it begins at 0, 2 * Half long */
		for (int i = 0; i < Size; ++i) {
			_gr[i] = 0;
			_gi[i] = 0;
		}
		for (int i = -Half + 1; i < Half; ++i) {
			_gr[i + Half] = _hr[(i + Size) % Size] * (.5 + .5 * cos (pi * i / Half));
		}
		_fft.run (_gr, _gi, -1);
		_hr.swap (_gr);
		_hi.swap (_gi);
		_dirty = false;
	}
	void run (Frame& s)
	{
		_yr[_pos] = s.l;
		_yi[_pos] = s.r;
		s.l       = _back[0][_pos];
		s.r       = _back[1][_pos];
		if (++_pos < 2 * Half) {
			return;
		}
		_pos = 0;
		if (_dirty) {
			curve ();
		}
		for (int i = 0; i < Size; ++i) {
			_re[i] = i < 2 * Half ? _yr[i] : 0;
			_im[i] = i < 2 * Half ? _yi[i] : 0;
		}
		_fft.run (_re, _im, -1);
		/* a real response: both channels at once */
		for (int i = 0; i < Size; ++i) {
			const double a = _re[i], b = _im[i];
			_re[i] = a * _hr[i] - b * _hi[i];
			_im[i] = a * _hi[i] + b * _hr[i];
		}
		_fft.run (_re, _im, 1);
		for (int i = 0; i < 2 * Half; ++i) {
			_back[0][i]            = _back[0][i + 2 * Half] + _re[i];
			_back[1][i]            = _back[1][i + 2 * Half] + _im[i];
			_back[0][i + 2 * Half] = _re[i + 2 * Half];
			_back[1][i + 2 * Half] = _im[i + 2 * Half];
		}
	}
};

/* ---- Spectral Gate ---- */

/** Each part of the spectrum is above or below the threshold, and each group
 * has its own level. What is out of the band sounds with Low and High Level */
struct SpectralGate : Effect, SpectralGatePorts {
	enum { Size = 2048, Hop = 512 };

	Fft                 _fft;
	std::vector<double> _re, _im, _yr, _yi, _window, _gain;
	std::vector<double> _back[2];
	Cycle               _cycle;
	int                 _pos = 0;
	int                 _count = 0;

	void start ()
	{
		_fft.size (Size);
		_re.assign (Size, 0);
		_im.assign (Size, 0);
		_yr.assign (Size, 0);
		_yi.assign (Size, 0);
		_window.assign (Size, 0);
		_gain.assign (Size, 1);
		_back[0].assign (Size, 0);
		_back[1].assign (Size, 0);
		for (int i = 0; i < Size; ++i) {
			_window[i] = .5 - .5 * cos (2 * pi * i / Size);
		}
		_latency = Size;
	}
	double part (double db) const { return db < -99.9 ? 0 : from_db (db); }
	void spectrum ()
	{
		const double w = sine (_cycle.step (p (Speed) * Hop / _rate));
		const double centre = p (CenterFreq) * pow (2, 3 * w * p (CFModulation) / 100), width = p (Bandwidth) * pow (2, 2 * w * p (BWModulation) / 100);
		const double from = centre - width / 2, to = centre + width / 2;
		const double top = part (p (SuperEnergy)), under = part (p (SubEnergy)), low = part (p (LowLevel)), high = part (p (HighLevel)), limit = from_db (p (Threshold));
		for (int i = 0; i < Size; ++i) {
			const int j = (_pos + i) % Size;
			_re[i] = _yr[j] * _window[i];
			_im[i] = _yi[j] * _window[i];
		}
		_fft.run (_re, _im, -1);
		for (int i = 0; i <= Size / 2; ++i) {
			const int    k = (Size - i) % Size;
			const double f = i * _rate / Size;
			/* of both channels, 1 for a sine at 0 dB */
			const double e = sqrt ((_re[i] * _re[i] + _im[i] * _im[i] + _re[k] * _re[k] + _im[k] * _im[k]) / 2) * 4 / Size / 1.414;
			const double g = f < from ? low : f > to ? high : e > limit ? top : under;
			/* not at once: it would sound like water */
			_gain[i] += (g > _gain[i] ? .7 : .35) * (g - _gain[i]);
			_re[i] *= _gain[i];
			_im[i] *= _gain[i];
			if (k != i) {
				_re[k] *= _gain[i];
				_im[k] *= _gain[i];
			}
		}
		_fft.run (_re, _im, 1);
		const double g = from_db (p (Gain)) * 2 / 3;
		for (int i = 0; i < Size; ++i) {
			const int j = (_pos + i) % Size;
			_back[0][j] += _re[i] * _window[i] * g;
			_back[1][j] += _im[i] * _window[i] * g;
		}
	}
	void run (Frame& s)
	{
		_yr[_pos] = s.l;
		_yi[_pos] = s.r;
		s.l       = _back[0][_pos];
		s.r       = _back[1][_pos];
		_back[0][_pos] = 0;
		_back[1][_pos] = 0;
		_pos           = (_pos + 1) % Size;
		if (++_count >= Hop) {
			_count = 0;
			spectrum ();
		}
	}
};

void
add_spectral (std::vector<Kind>& l)
{
	l.push_back (kind<LinearPhaseEq> ());
	l.push_back (kind<SpectralGate> ());
}

} // namespace OpenLogic
