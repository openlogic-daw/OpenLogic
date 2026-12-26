/*
 * OpenLogic - Linear Phase EQ, Match EQ and Spectral Gate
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

/* ---- Match EQ ---- */

/** Listens to two sounds, one after the other or at once, and gives to the
 * first one the balance of the second. It hears semitones from 20 Hz on; what is
 * learnt stays with the song */
struct MatchEq : Effect, MatchEqPorts {
	enum { Half = 2048, Size = 8192, Bands = 121 };

	Fft                 _fft;
	std::vector<double> _re, _im, _yr, _yi, _window;
	/** the response of each side */
	std::vector<double> _hr[2];
	std::vector<double> _hi[2];
	std::vector<double> _back[2];
	/** dB that each band changes */
	std::vector<double> _side[2];
	/** what comes in, left, right and side chain */
	std::vector<double> _past[3];
	/** how many times it has listened to each sound, and the power of their
	 * bands: current left and right, reference left and right */
	std::vector<float>  _learnt;
	int                 _pos = 0;
	bool                _dirty = true;
	bool                _first = true;
	bool                _was[2] = { false, false };

	void start ()
	{
		_fft.size (Size);
		_re.assign (Size, 0);
		_im.assign (Size, 0);
		_yr.assign (2 * Half, 0);
		_yi.assign (2 * Half, 0);
		_window.assign (Size, 0);
		_learnt.assign (2 + 4 * Bands, 0);
		for (int i = 0; i < Size; ++i) {
			_window[i] = .5 - .5 * cos (2 * pi * i / Size);
		}
		for (int c = 0; c < 2; ++c) {
			_hr[c].assign (Size, 0);
			_hi[c].assign (Size, 0);
			_back[c].assign (Size, 0);
			_side[c].assign (Bands, 0);
		}
		for (int c = 0; c < 3; ++c) {
			_past[c].assign (Size, 0);
		}
		_first = true;
	}
	std::vector<float>* memory () { return &_learnt; }
	void set ()
	{
		_latency = choice (Phase) ? 2 * Half : 3 * Half;
		for (int i = 0; i < 2; ++i) {
			const bool now = on (i ? ReferenceLearn : CurrentLearn);
			if (now && !_was[i] && !_first) {
				/* from the beginning */
				_learnt[i] = 0;
			}
			_was[i] = now;
		}
		_dirty = true;
		if (_first) {
			_first = false;
			curve ();
		}
	}
	double hz (double band) const { return 20 * pow (2, band / 12); }
	/** the power of the last sound in each band
	 * @param which sound, 0 or 1 */
	void listen (int which)
	{
		const bool key = which == 1 && choice (ReferenceSource) == 1;
		double     loud = 0;
		for (int i = 0; i < Size; ++i) {
			_re[i] = _past[key ? 2 : 0][i] * _window[i];
			_im[i] = key ? _re[i] : _past[1][i] * _window[i];
			loud += _re[i] * _re[i] + _im[i] * _im[i];
		}
		if (loud < Size * 1e-7) {
			/* silence says nothing */
			return;
		}
		_fft.run (_re, _im, -1);
		_learnt[which] += 1;
		for (int b = 0; b < Bands; ++b) {
			const double from = hz (b - .5) * Size / _rate, to = hz (b + .5) * Size / _rate;
			double       l = 0, r = 0;
			int          n = 0;
			for (int i = int (hi (1, floor (from + .5))); i < Size / 2 && (n == 0 || i < to); ++i) {
				/* two real sounds in one spectrum */
				const double a = _re[i] + _re[Size - i], e = _im[i] - _im[Size - i], c = _im[i] + _im[Size - i], d = _re[Size - i] - _re[i];
				l += a * a + e * e;
				r += c * c + d * d;
				++n;
			}
			for (int c = 0; c < 2; ++c) {
				const int    at = 2 + (2 * which + c) * Bands + b;
				const double x = n > 0 ? (c ? r : l) / n : 0;
				_learnt[at] += (x - _learnt[at]) / _learnt[which];
			}
		}
	}
	/** how much of the change is left at a band */
	double fade (double f) const
	{
		if (!on (FadeExtremes)) {
			return 1;
		}
		const double a = p (FadeLFBottom), b = hi (p (FadeLFTop), a * 1.01), c = p (FadeHFBottom), d = hi (p (FadeHFTop), c * 1.01);
		return clamp (log2 (f / a) / log2 (b / a), 0, 1) * clamp (log2 (d / f) / log2 (d / c), 0, 1);
	}
	/** the change of each band in dB, of one side */
	void change (int c, std::vector<double>& to) const
	{
		double raw[121];
		double top = 1e-12, mean = 0;
		int    n = 0;
		for (int b = 0; b < Bands; ++b) {
			top = hi (top, hi (_learnt[2 + c * Bands + b], _learnt[2 + (2 + c) * Bands + b]));
		}
		for (int b = 0; b < Bands; ++b) {
			/* 80 dB below the rest there is only noise */
			raw[b] = 10 * log10 ((_learnt[2 + (2 + c) * Bands + b] + top * 1e-8) / (_learnt[2 + c * Bands + b] + top * 1e-8));
		}
		const double wide = p (Smoothing) / 2;
		for (int b = 0; b < Bands; ++b) {
			double sum = 0, all = 0;
			for (int k = 0; k < Bands; ++k) {
				const double d = (k - b) / hi (.1, wide), g = fabs (d) < 4 ? exp (-d * d / 2) : 0;
				sum += g * raw[k];
				all += g;
			}
			to[b] = sum / all;
			if (b > 18 && b < 111) {
				/* from 60 Hz to 12 kHz: the level is not a part of the balance */
				mean += to[b];
				++n;
			}
		}
		for (int b = 0; b < Bands; ++b) {
			to[b] -= mean / n;
		}
	}
	void curve ()
	{
		for (int b = 0; b < Bands; ++b) {
			_side[0][b] = 0;
			_side[1][b] = 0;
		}
		if (on (Match) && _learnt[0] > 0 && _learnt[1] > 0) {
			change (0, _side[0]);
			change (1, _side[1]);
			const double link = p (ChannelLink) / 100, amount = p (ApplyAmount) / 100;
			for (int b = 0; b < Bands; ++b) {
				const double m = (_side[0][b] + _side[1][b]) / 2, k = amount * fade (hz (b));
				_side[0][b] = clamp (blend (_side[0][b], m, link), -24, 24) * k;
				_side[1][b] = clamp (blend (_side[1][b], m, link), -24, 24) * k;
			}
		}
		for (int c = 0; c < 2; ++c) {
			response (_side[c]);
			_hr[c].swap (_re);
			_hi[c].swap (_im);
		}
		_dirty = false;
	}
	/** leaves in _re and _im what the sound has to be multiplied with */
	void response (std::vector<double> const& change)
	{
		const bool minimal = choice (Phase) == 1;
		for (int i = 0; i <= Size / 2; ++i) {
			const double b = clamp (12 * log2 (hi (i, .5) * _rate / Size / 20), 0, Bands - 1.001);
			const int    k = int (b);
			const double db = blend (change[k], change[k + 1], b - k);
			_re[i] = minimal ? db * .1151292546 : from_db (db);
			_im[i] = 0;
			if (i > 0) {
				_re[(Size - i) % Size] = _re[i];
				_im[(Size - i) % Size] = 0;
			}
		}
		_fft.run (_re, _im, 1);
		if (minimal) {
			/* its logarithm without the part before 0 has the least phase */
			for (int i = 1; i < Size; ++i) {
				_re[i] *= i < Size / 2 ? 2 : i == Size / 2 ? 1 : 0;
				_im[i] = 0;
			}
			_im[0] = 0;
			_fft.run (_re, _im, -1);
			for (int i = 0; i < Size; ++i) {
				const double m = exp (_re[i]), a = _im[i];
				_re[i] = m * cos (a);
				_im[i] = m * sin (a);
			}
			_fft.run (_re, _im, 1);
			for (int i = 0; i < Size; ++i) {
				_re[i] *= i < 2 * Half ? .5 + .5 * cos (pi * i / (2 * Half)) : 0;
				_im[i] = 0;
			}
		} else {
			/* around 0: now it begins at 0, 2 * Half long */
			for (int i = 0; i < Size; ++i) {
				_im[i] = _re[i];
			}
			for (int i = 0; i < Size; ++i) {
				const int d = i - Half;
				_re[i] = i > 0 && i < 2 * Half ? _im[(d + Size) % Size] * (.5 + .5 * cos (pi * d / Half)) : 0;
			}
			for (int i = 0; i < Size; ++i) {
				_im[i] = 0;
			}
		}
		_fft.run (_re, _im, -1);
	}
	void run (Frame& s)
	{
		_yr[_pos] = s.l;
		_yi[_pos] = s.r;
		for (int c = 0; c < 3; ++c) {
			_past[c][Size - 2 * Half + _pos] = c == 0 ? s.l : c == 1 ? s.r : _key.l;
		}
		s.l = _back[0][_pos];
		s.r = _back[1][_pos];
		if (++_pos < 2 * Half) {
			return;
		}
		_pos = 0;
		if (on (CurrentLearn)) {
			listen (0);
		}
		if (on (ReferenceLearn)) {
			listen (1);
		}
		for (int c = 0; c < 3; ++c) {
			for (int i = 0; i < Size - 2 * Half; ++i) {
				_past[c][i] = _past[c][i + 2 * Half];
			}
		}
		_meter[MeterCurrentMaterial]   = lo (999, _learnt[0] * 2 * Half / _rate);
		_meter[MeterReferenceMaterial] = lo (999, _learnt[1] * 2 * Half / _rate);
		if (_dirty) {
			curve ();
		}
		for (int i = 0; i < Size; ++i) {
			_re[i] = i < 2 * Half ? _yr[i] : 0;
			_im[i] = i < 2 * Half ? _yi[i] : 0;
		}
		_fft.run (_re, _im, -1);
		for (int i = 0; i <= Size / 2; ++i) {
			/* each side by its own response, and together again */
			const int    k = (Size - i) % Size;
			const double a = (_re[i] + _re[k]) / 2, b = (_im[i] - _im[k]) / 2, c = (_im[i] + _im[k]) / 2, d = (_re[k] - _re[i]) / 2;
			const double u = a * _hr[0][i] - b * _hi[0][i], v = a * _hi[0][i] + b * _hr[0][i];
			const double x = c * _hr[1][i] - d * _hi[1][i], y = c * _hi[1][i] + d * _hr[1][i];
			_re[i] = u - y;
			_im[i] = v + x;
			if (k != i) {
				_re[k] = u + y;
				_im[k] = x - v;
			}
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
	l.push_back (kind<MatchEq> ());
	l.push_back (kind<SpectralGate> ());
}

} // namespace OpenLogic
