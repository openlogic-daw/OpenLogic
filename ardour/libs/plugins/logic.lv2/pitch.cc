/*
 * OpenLogic - Pitch Shifter, Vocal Transformer and Pitch Correction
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

/* ---- Pitch Shifter ---- */

struct PitchShifter : Effect, PitchShifterPorts {
	Shifter _shift[2];

	void start ()
	{
		_shift[0].size (int (ms (200)));
		_shift[1].size (int (ms (200)));
	}
	void run (Frame& s)
	{
		/* Drums, Speech and Vocals: ms of each turn, and how much of it is a crossfade */
		static const double windows[] = { 60, 32, 48, 70 };
		static const double cross[]   = { .8, .3, .6, .9 };
		const int           t = choice (Timing);
		const double        w = ms (t < 4 ? windows[t] : p (Delay)), c = t < 4 ? cross[t] : p (Crossfade) / 100;
		const double        a = pow (2, (choice (SemiTones) + p (Cents) / 100) / 12), b = choice (StereoLink) ? 1 / a : a;
		const double        l = _shift[0].run (s.l, a, w, c), r = _shift[1].run (s.r, b, w, c), m = p (Mix) / 100;
		s.l = blend (s.l, l, m);
		s.r = blend (s.r, r, m);
	}
};

/* ---- Vocal Transformer ---- */

struct VocalTransformer : Effect, VocalTransformerPorts {
	Psola _voice;
	Line  _dry[2];

	void start ()
	{
		_voice.start (_rate);
		_latency = int (_voice._late);
		_dry[0].size (_latency + 8);
		_dry[1].size (_latency + 8);
	}
	void run (Frame& s)
	{
		_dry[0].put (s.l);
		_dry[1].put (s.r);
		double ratio = pow (2, p (Pitch) / 12);
		if (on (Robotize) && _voice._finder._hz > 0) {
			/* always the same note */
			ratio *= hz_of (p (PitchBase), 440) / _voice._finder._hz;
		}
		_voice.run (s, clamp (ratio, .2, 5), pow (2, p (Formant) / 12));
		const double m = p (Mix) / 100;
		s.l = blend (_dry[0].tap (_latency), s.l, m);
		s.r = blend (_dry[1].tap (_latency), s.r, m);
	}
};

/* ---- Pitch Correction ---- */

struct PitchCorrection : Effect, PitchCorrectionPorts {
	Psola  _voice;
	double _cents = 0;

	void start ()
	{
		_voice.start (_rate);
		_latency = int (_voice._late);
	}
	/** a bit for each semitone from the root, the lowest for the root */
	int notes () const
	{
		static const int scales[] = { 4095, 2741, 1453, 2477, 661, 1193, 1257 };
		return scales[choice (Scale)];
	}
	void run (Frame& s)
	{
		const double f = _voice._finder._hz;
		double       to = 0;
		if (f > (choice (PitchRange) ? 70 : 80)) {
			const double n = note_of (f, p (Reference));
			double       best = 100;
			for (int k = int (floor (n)) - 3; k <= int (floor (n)) + 4; ++k) {
				if (((notes () >> ((k - choice (RootNote) + 1200) % 12)) & 1) && fabs (k - n) < fabs (best)) {
					best = k - n;
				}
			}
			to = fabs (best) * 100 <= p (Tolerance) ? 0 : best * 100;
			_cents += pole (ms (p (Response)) / 3) * (to - _cents);
		} else {
			_cents += pole (ms (50)) * (0 - _cents);
		}
		_meter[MeterPitchInput] = f;
		_meter[MeterCorrection] = clamp (_cents, -100, 100);
		_voice.run (s, pow (2, (_cents + p (Detune)) / 1200), 1);
	}
};

void
add_pitch (std::vector<Kind>& l)
{
	l.push_back (kind<PitchShifter> ());
	l.push_back (kind<VocalTransformer> ());
	l.push_back (kind<PitchCorrection> ());
}

} // namespace OpenLogic
