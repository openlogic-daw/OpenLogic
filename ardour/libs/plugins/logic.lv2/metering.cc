/*
 * OpenLogic - the meters: they leave the sound as it is
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include "effect.h"
#include "ports.h"
#include "voice.h"

namespace OpenLogic {

struct CorrelationMeter : Effect, CorrelationMeterPorts {
	double _lr = 0;
	double _ll = 0;
	double _rr = 0;
	double _k = 0;

	void start () { _k = pole (ms (300)); }
	void run (Frame& s)
	{
		_lr += _k * (s.l * s.r - _lr);
		_ll += _k * (s.l * s.l - _ll);
		_rr += _k * (s.r * s.r - _rr);
		const double m = sqrt (_ll * _rr);
		_meter[MeterCorrelation] = m > 1e-9 ? clamp (_lr / m, -1, 1) : 0;
		_meter[MeterBalance]     = _ll + _rr > 1e-9 ? clamp (10 * log10 ((_rr + 1e-10) / (_ll + 1e-10)), -20, 20) : 0;
	}
};

struct LevelMeter : Effect, LevelMeterPorts {
	double _square[2] = { 0, 0 };
	double _k = 0;

	void start ()
	{
		_k = pole (ms (300));
		_meter[MeterLeft]    = -60;
		_meter[MeterRight]   = -60;
		_meter[MeterHighest] = -60;
	}
	void run (Frame& s)
	{
		for (int c = 0; c < 2; ++c) {
			const double x = c ? s.r : s.l;
			_square[c] += _k * (x * x - _square[c]);
			_meter[MeterLeft + c] = choice (Level) == 1 ? 10 * log10 (hi (_square[c], 1e-10)) : fall (_meter[MeterLeft + c], x);
		}
		_meter[MeterHighest] = hi (_meter[MeterHighest], to_db (loudest (s)));
	}
};

/* ---- Loudness Meter ---- */

/** ITU-R BS.1770-4 and EBU Tech 3342: the sound through a filter that hears as
 * we do, blocks of 400 ms, and those that are too quiet do not count */
struct LoudnessMeter : Effect, LoudnessMeterPorts {
	enum { Bins = 800 };

	Biquad _shelf, _cut;
	double _tenth[30];
	double _blocks[800];
	double _shorts[800];
	double _sum = 0;
	int    _count = 0;
	int    _n = 0;

	void start ()
	{
		const double k = tan (pi * 1681.974450955533 / _rate), q = .7071752369554196, h = pow (10, 3.999843853973347 / 20), b = pow (h, .4996667741545416);
		_shelf.put (h + b * k / q + k * k, 2 * (k * k - h), h - b * k / q + k * k, 1 + k / q + k * k, 2 * (k * k - 1), 1 - k / q + k * k);
		const double j = tan (pi * 38.13547087602444 / _rate), r = .5003270373238773, a = 1 + j / r + j * j;
		_cut.put (a, -2 * a, a, a, 2 * (j * j - 1), 1 - j / r + j * j);
		clear ();
	}
	void clear ()
	{
		for (int i = 0; i < 30; ++i) {
			_tenth[i] = 0;
		}
		for (int i = 0; i < Bins; ++i) {
			_blocks[i] = 0;
			_shorts[i] = 0;
		}
		_sum   = 0;
		_count = 0;
		_n     = 0;
		_meter[MeterMomentary]  = -60;
		_meter[MeterShortTerm]  = -60;
		_meter[MeterIntegrated] = -60;
		_meter[MeterLURange]    = 0;
	}
	void set ()
	{
		if (on (Reset)) {
			clear ();
		}
	}
	double loudness (double power) const { return -.691 + 10 * log10 (hi (power, 1e-10)); }
	/** tenths of a LU from -70 */
	double middle (int bin) const { return -69.95 + bin / 10.; }
	void count (double* where, double level)
	{
		if (level > -70) {
			where[int (clamp (floor ((level + 70) * 10), 0, Bins - 1))] += 1;
		}
	}
	/** the mean of what is louder than a gate */
	double mean (double const* where, double gate) const
	{
		double n = 0, power = 0;
		for (int i = 0; i < Bins; ++i) {
			if (where[i] > 0 && middle (i) > gate) {
				n += where[i];
				power += where[i] * pow (10, middle (i) / 10);
			}
		}
		return n > 0 ? 10 * log10 (power / n) : -70;
	}
	/** the level that a part of the blocks does not reach */
	double below (double const* where, double gate, double part) const
	{
		double n = 0, seen = 0;
		for (int i = 0; i < Bins; ++i) {
			n += middle (i) > gate ? where[i] : 0;
		}
		for (int i = 0; i < Bins; ++i) {
			seen += middle (i) > gate ? where[i] : 0;
			if (n > 0 && seen >= n * part) {
				return middle (i);
			}
		}
		return -70;
	}
	void tenth ()
	{
		double now = 0, last = 0;
		for (int i = 29; i > 0; --i) {
			_tenth[i] = _tenth[i - 1];
		}
		_tenth[0] = _sum / _count;
		_sum      = 0;
		_count    = 0;
		_n += 1;
		for (int i = 0; i < 30; ++i) {
			now += i < 4 ? _tenth[i] / 4 : 0;
			last += _tenth[i] / 30;
		}
		_meter[MeterMomentary] = hi (-60, loudness (now));
		_meter[MeterShortTerm] = hi (-60, loudness (last));
		if (_n >= 4) {
			count (_blocks, loudness (now));
		}
		if (_n >= 30) {
			count (_shorts, loudness (last));
		}
		_meter[MeterIntegrated] = hi (-60, mean (_blocks, mean (_blocks, -70) - 10));
		if (_n >= 30) {
			const double gate = mean (_shorts, -70) - 20;
			_meter[MeterLURange] = below (_shorts, gate, .95) - below (_shorts, gate, .1);
		}
	}
	void run (Frame& s)
	{
		if (!on (Start)) {
			return;
		}
		const double l = _cut.run (_shelf.run (s.l, 0), 0), r = _cut.run (_shelf.run (s.r, 1), 1);
		_sum += _mono ? l * l : l * l + r * r;
		if (++_count >= int (_rate / 10)) {
			tenth ();
		}
	}
};

/* ---- MultiMeter ---- */

/** An analyser of ten octaves, two levels, the loudness, and how much alike both
 * sides are */
struct Multimeter : Effect, MultimeterPorts {
	enum { Octaves = 10 };

	Biquad        _octave[10][2];
	LoudnessMeter _loud;
	double        _level[12];
	double        _lr = 0;
	double        _ll = 0;
	double        _rr = 0;
	double        _slow = 0;
	double        _k = 1;
	double        _fall = 0;

	void start ()
	{
		for (int i = 0; i < Octaves; ++i) {
			/* together 3 dB less at half of an octave */
			_octave[i][0].band_pass (31.25 * pow (2, i) / _rate, .91);
			_octave[i][1].band_pass (31.25 * pow (2, i) / _rate, .91);
		}
		_loud._rate = _rate;
		_loud._mono = _mono;
		_loud._p.assign (LoudnessMeter::Controls, 0);
		_loud._raw.assign (LoudnessMeter::Controls, 0);
		_loud._raw[LoudnessMeter::Start] = 1;
		_loud.start ();
		_slow = pole (ms (300));
		for (int i = 0; i < 12; ++i) {
			_level[i] = 0;
		}
	}
	void set ()
	{
		/* a mean of 1000 or of 300 ms; peaks at once */
		_k    = choice (Mode) == 0 ? pole (ms (1000)) : choice (Mode) == 1 ? pole (ms (300)) : 1;
		_fall = from_db (-2 * p (ReturnRate) / _rate);
		if (on (Reset)) {
			_loud.clear ();
		}
	}
	/** the power of a band, as its meter shows it */
	void measure (int i, double power)
	{
		if (choice (Mode) < 2) {
			_level[i] += _k * (2 * power - _level[i]);
		} else {
			_level[i] = hi (power, _level[i] * _fall);
		}
		_meter[MeterF31Hz + i] = clamp (10 * log10 (_level[i] + 1e-9), -60, 6);
	}
	void run (Frame& s)
	{
		const int d = choice (Detection);
		for (int i = 0; i < Octaves; ++i) {
			const double l = _octave[i][1].run (_octave[i][0].run (s.l, 0), 0), r = _octave[i][1].run (_octave[i][0].run (s.r, 1), 1), m = (l + r) / 2;
			measure (i, d == 0 ? l * l : d == 1 ? r * r : d == 2 ? hi (l * l, r * r) : m * m);
		}
		measure (10, s.l * s.l);
		measure (11, s.r * s.r);
		_loud.run (s);
		_meter[MeterLUS] = _loud._meter[LoudnessMeter::MeterShortTerm];
		_meter[MeterLUI] = _loud._meter[LoudnessMeter::MeterIntegrated];
		_lr += _slow * (s.l * s.r - _lr);
		_ll += _slow * (s.l * s.l - _ll);
		_rr += _slow * (s.r * s.r - _rr);
		const double m = sqrt (_ll * _rr);
		_meter[MeterCorrelation] = m > 1e-9 ? clamp (_lr / m, -1, 1) : 0;
		_meter[MeterBalance]     = _ll + _rr > 1e-9 ? clamp (10 * log10 ((_rr + 1e-10) / (_ll + 1e-10)), -20, 20) : 0;
	}
};

/* ---- Tuner ---- */

struct Tuner : Effect, TunerPorts {
	Finder _finder;
	double _note = 0;

	void start () { _finder.start (_rate); }
	void run (Frame& s)
	{
		if (_finder.run ((s.l + s.r) / 2) && _finder._hz > 0) {
			const double n = note_of (_finder._hz, p (Reference)) - p (Tuning) / 100;
			/* the needle does not shake, but it goes to another note at once */
			_note = fabs (n - _note) > .6 ? n : _note + .25 * (n - _note);
			_meter[MeterNoteNumber]   = clamp (floor (_note + .5), 0, 127);
			_meter[MeterCents]        = (_note - floor (_note + .5)) * 100;
			_meter[MeterFrequencyNow] = _finder._hz;
		}
		if (on (Mute)) {
			s.l = 0;
			s.r = 0;
		}
	}
};

/* ---- BPM Counter ---- */

/** When does the rise of the level look most like itself some time ago? */
struct BpmCounter : Effect, BpmCounterPorts {
	/* 200 a second, 8 seconds */
	enum { Size = 1600 };

	std::vector<double> _rise;
	Pole                _bass;
	double              _power = 0;
	double              _was = 0;
	int                 _count = 0;
	int                 _i = 0;
	int                 _seen = 0;
	/** the lag that comes now, 0 if it is not looking */
	int                 _t = 0;
	double              _best = 0;
	double              _at = 0;

	void start ()
	{
		_rise.assign (Size, 0);
		_bass.set (200 / _rate);
	}
	void set ()
	{
		if (on (Reset)) {
			for (int i = 0; i < Size; ++i) {
				_rise[i] = 0;
			}
			_seen = 0;
			_t    = 0;
			_meter[MeterBPM] = 0;
		}
	}
	double alike (int late) const
	{
		double y = 0;
		int    n = 0;
		for (int i = late; i < Size && i < _seen; ++i) {
			y += _rise[(_i + Size - 1 - i) % Size] * _rise[(_i + Size - 1 - i + late) % Size];
			++n;
		}
		return n > 0 ? y / n : 0;
	}
	/** a few lags in each tick: all at once would take too long */
	void measure ()
	{
		for (int i = 0; i < 2 && _t <= 200; ++i) {
			/* one beat and two beats; people like about 120 */
			const double o = log2 (_t / 100.), y = (alike (_t) + .5 * alike (2 * _t)) * exp (-.5 * o * o);
			if (y > _best) {
				_best = y;
				_at   = _t;
			}
			_t += 1;
		}
		if (_t <= 200) {
			return;
		}
		_t = 0;
		if (_at > 0) {
			/* four beats measure four times better */
			double top = 0;
			int    k = 0;
			for (int t = int (4 * _at) - 3; t <= int (4 * _at) + 3; ++t) {
				const double y = alike (t);
				if (y > top) {
					top = y;
					k   = t;
				}
			}
			_meter[MeterBPM] = k ? 48000. / k : 12000 / _at;
		}
	}
	void run (Frame& s)
	{
		const double m = (s.l + s.r) / 2, b = _bass.low (m, 0);
		_power += b * b * 4 + m * m;
		if (++_count < int (_rate / 200)) {
			return;
		}
		const double now = log10 (1e-6 + _power / _count);
		_power   = 0;
		_count   = 0;
		_rise[_i] = hi (0, now - _was);
		_was     = now;
		_i       = (_i + 1) % Size;
		if (++_seen > 600 && _seen % 100 == 0) {
			_t    = 60;
			_best = 0;
			_at   = 0;
		}
		if (_t > 0) {
			measure ();
		}
		if (_seen > 1000000) {
			_seen = Size;
		}
	}
};

void
add_metering (std::vector<Kind>& l)
{
	l.push_back (kind<CorrelationMeter> ());
	l.push_back (kind<LevelMeter> ());
	l.push_back (kind<LoudnessMeter> ());
	l.push_back (kind<Multimeter> ());
	l.push_back (kind<Tuner> ());
	l.push_back (kind<BpmCounter> ());
}

} // namespace OpenLogic
