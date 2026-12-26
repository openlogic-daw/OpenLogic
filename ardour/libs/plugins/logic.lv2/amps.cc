/*
 * OpenLogic - Amp Designer and Bass Amp Designer
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include "effect.h"
#include "ports.h"
#include "tank.h"

namespace OpenLogic {

/** The controls Bass, Mids and Treble of an amplifier, that act on each other
 * less than in the real circuit. The middle is always a bit scooped */
struct Tone {
	Biquad _low, _mid, _high;

	void set (double bass, double mids, double treble, double low, double middle, double top, double scoop, double rate)
	{
		_low.shelf (low / rate, .6, (bass - 5) * 2.6, -1);
		_mid.peak (middle / rate, .7, (mids - 5) * 2.2 - scoop);
		_high.shelf (top / rate, .6, (treble - 5) * 2.6, 1);
	}
	double run (double x, int c) { return _high.run (_mid.run (_low.run (x, c), c), c); }
};

/** Loudspeaker: it does not go below its resonance nor above some kHz, and
 * its cone has a peak */
struct Speaker {
	Biquad _cut, _boom, _cone, _dip, _top[2];

	void set (double low, double boom, double cone, double cone_db, double top, double rate)
	{
		_cut.high_pass (low / rate, 1);
		_boom.peak (low * 1.5 / rate, 1, boom);
		_cone.peak (cone / rate, 1.2, cone_db);
		_dip.peak (450 / rate, .8, -3);
		_top[0].low_pass (top / rate, .5412);
		_top[1].low_pass (top / rate, 1.3066);
	}
	double run (double x, int c) { return _top[1].run (_top[0].run (_cone.run (_dip.run (_boom.run (_cut.run (x, c), c), c), c), c), c); }
};

/* ---- Amp Designer ---- */

/** The preamplifier, the tone, the power stage, the loudspeaker and the
 * microphone. The numbers of the models are ours, by the usual description of
 * each kind of amplifier */
struct AmpDesigner : Effect, AmpDesignerPorts {
	Oversample _pre[2], _power[2];
	Pole       _tight, _dc[2];
	Biquad     _bright, _presence, _mic_low, _mic_peak, _mic_top;
	Tone       _tone;
	Speaker    _speaker;
	Follower   _sag;
	Tank       _tank;
	Cycle      _cycle;
	Line       _vibrato[2];
	Pole       _spring;
	double     _gain = 1;
	double     _drive = 1;
	double     _bias = 0;
	double     _master = 1;
	double     _soft = 0;

	/** gain dB, bias, bass cut Hz, middle Hz, scoop dB, power gain dB, sag, its own cabinet */
	double model (int what) const
	{
		static const double models[26][8] = {
			{ 24, .3, 60, 600, 1, 9, .5, 1 },    /* Small Tweed */
			{ 25, .25, 60, 550, 1, 8, .4, 2 },   /* Large Tweed */
			{ 22, .35, 90, 700, 0, 10, .6, 3 },  /* Mini Tweed */
			{ 18, .15, 70, 450, 5, 4, .2, 4 },   /* Large Black Panel */
			{ 17, .12, 70, 450, 5, 3, .15, 5 },  /* Silver Panel */
			{ 20, .2, 90, 500, 4, 7, .4, 6 },    /* Mini Black Panel */
			{ 22, .22, 70, 550, 2, 7, .4, 7 },   /* Small Brown Panel */
			{ 25, .28, 65, 500, 3, 7, .4, 8 },   /* Blues Blaster */
			{ 32, .25, 110, 700, 1, 8, .3, 9 },  /* Vintage British Stack */
			{ 38, .2, 130, 700, 2, 6, .2, 9 },   /* Modern British Stack */
			{ 42, .25, 120, 650, 2, 7, .35, 9 }, /* Brown Stack */
			{ 30, .27, 90, 650, 1, 8, .4, 10 },  /* British Blues */
			{ 48, .15, 140, 750, 6, 5, .1, 11 }, /* Modern American Stack */
			{ 36, .2, 110, 700, 3, 6, .25, 1 },  /* Studio Combo */
			{ 27, .3, 100, 800, 0, 9, .45, 10 }, /* British Combo */
			{ 26, .32, 110, 850, 0, 10, .5, 1 }, /* Small British */
			{ 28, .3, 90, 800, 0, 8, .4, 10 },   /* Boutique British */
			{ 34, .25, 80, 550, 1, 8, .4, 12 },  /* Sunshine Stack */
			{ 33, .28, 90, 600, 1, 9, .45, 10 }, /* Small Sunshine */
			{ 24, .12, 70, 600, 2, 5, .1, 13 },  /* Stadium Stack */
			{ 23, .12, 75, 600, 2, 5, .1, 5 },   /* Stadium Combo */
			{ 27, .3, 80, 700, 1, 8, .45, 10 },  /* Boutique Retro */
			{ 46, .18, 130, 750, 5, 6, .15, 9 }, /* High Octane */
			{ 50, .15, 150, 800, 7, 5, .1, 11 }, /* Turbo */
			{ 26, .4, 120, 900, 0, 12, .6, 14 }, /* Pawnshop */
			{ 12, .05, 30, 500, 0, -4, 0, 15 },  /* Clean Preamp */
		};
		return models[choice (Amp)][what];
	}
	void start ()
	{
		for (int c = 0; c < 2; ++c) {
			_pre[c].start ();
			_power[c].start ();
			_vibrato[c].size (int (ms (12)));
			_dc[c].set (18 / _rate);
		}
		_sag.set (ms (8), ms (180));
		_tank.start (_rate);
	}
	void set ()
	{
		/* lowest Hz, resonance dB, peak of the cone, its dB, highest Hz */
		static const double cabinets[15][5] = {
			{ 85, 3, 2600, 4, 5200 },   /* Tweed 1x12 */
			{ 80, 2, 2800, 5, 5600 },   /* Tweed 4x10 */
			{ 110, 3, 2400, 4, 5000 },  /* Tweed 1x10 */
			{ 80, 2, 3000, 6, 6000 },   /* Black Panel 4x10 */
			{ 75, 2, 3200, 6, 6000 },   /* Silver Panel 2x12 */
			{ 115, 2, 2900, 5, 5400 },  /* Black Panel 1x10 */
			{ 90, 3, 2500, 4, 5200 },   /* Brown Panel 1x12 */
			{ 65, 4, 2000, 4, 4600 },   /* Brown Panel 1x15 */
			{ 75, 4, 2400, 5, 4800 },   /* British 4x12 */
			{ 85, 3, 2700, 5, 5300 },   /* British 2x12 */
			{ 65, 5, 2900, 5, 5000 },   /* Modern American 4x12 */
			{ 75, 4, 2200, 4, 4700 },   /* Sunshine 4x12 */
			{ 80, 3, 3000, 4, 5500 },   /* Stadium 4x12 */
			{ 170, 4, 1800, 6, 4200 },  /* Pawnshop 1x8 */
			{ 20, 0, 3000, 0, 18000 },  /* Direct */
		};
		/* bass dB, peak Hz, its dB, highest Hz */
		static const double mics[7][4] = {
			{ 0, 9000, 3, 18000 },   /* Condenser 87 */
			{ 0, 6000, 1, 19000 },   /* Condenser 414 */
			{ 2, 3000, 2, 9000 },    /* Dynamic 20 */
			{ -2, 5500, 5, 11000 },  /* Dynamic 57 */
			{ 1, 4500, 4, 13000 },   /* Dynamic 421 */
			{ 0, 4000, 5, 12000 },   /* Dynamic 609 */
			{ 4, 2500, -1, 7000 },   /* Ribbon 121 */
		};
		/* bass Hz, middle x, treble Hz, scoop x */
		static const double voices[5][4] = { { 120, 1.1, 2200, .5 }, { 100, .9, 1800, .8 }, { 90, .8, 2600, 1.4 }, { 80, 1, 3000, 1.6 }, { 110, 1, 2000, .3 } };
		const int           v = choice (EQVoice), own = choice (Cabinet) ? choice (Cabinet) : int (model (7)), k = own - 1, m = choice (Mic);
		_gain   = from_db (model (0) * p (Gain) / 10);
		_drive  = from_db (model (5) + (p (Master) - 5) * 2.4);
		_master = from_db (-3 - model (5) - hi (0, model (0) * p (Gain) / 10 - 12) * .2) * (p (Master) < .01 ? 0 : 1);
		_bias   = model (1);
		_soft   = model (6);
		_tight.set (model (2) / _rate);
		_bright.shelf (1600 / _rate, .7, 4, 1);
		_presence.shelf (3500 / _rate, .7, (p (Presence) - 3) * 1.4, 1);
		_tone.set (p (Bass), p (Mids), p (Treble), voices[v][0], model (3) * voices[v][1], voices[v][2], model (4) * voices[v][3], _rate);
		_speaker.set (cabinets[k][0], cabinets[k][1], cabinets[k][2], cabinets[k][3], cabinets[k][4], _rate);
		/* near the cone there is more bass, far away less treble */
		_mic_low.shelf (180 / _rate, .7, mics[m][0] + 3 - p (MicDistance) * .06, -1);
		_mic_peak.peak (mics[m][1] / _rate, .9, mics[m][2]);
		_mic_top.low_pass (mics[m][3] * (1 - p (MicDistance) * .003) / _rate, .7071);
		/* Vintage, Bright and Dark Spring, Rich and Warm Reverb */
		static const double rooms[5][4] = { { .55, 2.2, .5, 3500 }, { .5, 2.4, .8, 5500 }, { .6, 2, .3, 2200 }, { .9, 1.9, .8, 6000 }, { .8, 1.6, .4, 3000 } };
		const int           r = choice (ReverbType);
		_spring.set (rooms[r][3] / _rate);
		_tank.set (rooms[r][0], rooms[r][1], .8, 300, rooms[r][2], 3000, r < 3 ? .95 : .8, r < 3 ? .1 : .4, r < 3 ? 2 : .6);
	}
	/** a triode: it bends one way and cuts the other */
	double triode (double v) const
	{
		const double x = v + _bias;
		return (x > 0 ? 1 - exp (-x) : tanh (x)) - (1 - exp (-_bias));
	}
	double pass (double v, int c, double sag)
	{
		double x = _bright.run (_tight.high (v, c), c) * _gain;
		_pre[c].up (x);
		for (int i = 0; i < 4; ++i) {
			/* two stages, the second one takes the other half */
			_pre[c]._x[i] = triode (-1.8 * triode (_pre[c]._x[i]));
		}
		x = _tone.run (_dc[c].high (_pre[c].down (), 0), c) * _drive * sag;
		_power[c].up (x);
		for (int i = 0; i < 4; ++i) {
			const double y = _power[c]._x[i];
			_power[c]._x[i] = y / sqrt (1 + y * y);
		}
		return _presence.run (_power[c].down (), c) * _master;
	}
	void run (Frame& s)
	{
		/* the power supply cannot follow a loud note */
		const double sag = 1 / (1 + _soft * lo (2, _sag._y * _gain * .2));
		_sag.run (loudest (s));
		double l = pass (s.l, 0, sag), r = pass (s.r, 1, sag);
		if (on (Reverb)) {
			Frame        w = Frame (_spring.low (l, 0), _spring.low (r, 1));
			const double k = p (ReverbLevel) / 10;
			_tank.run (w, choice (ReverbType) < 3 ? .5 : 0);
			l += w.l * k;
			r += w.r * k;
		}
		if (on (Effects)) {
			const double q = _cycle.step (p (EffectSpeed) / _rate), d = p (EffectDepth) / 10, w = sine (q);
			if (choice (AmpDesignerPorts::Effect)) {
				_vibrato[0].put (l);
				_vibrato[1].put (r);
				const double t = ms (4 + 3 * d * w / hi (1, p (EffectSpeed) / 2));
				l = _vibrato[0].at (t);
				r = _vibrato[1].at (t);
			} else {
				l *= 1 - d * (.5 - .5 * w);
				r *= 1 - d * (.5 - .5 * w);
			}
		}
		const double o = from_db (p (Output));
		if (choice (Cabinet) == 15 || (choice (Cabinet) == 0 && model (7) == 15)) {
			s.l = l * o;
			s.r = r * o;
			return;
		}
		s.l = _mic_top.run (_mic_peak.run (_mic_low.run (_speaker.run (l, 0), 0), 0), 0) * o;
		s.r = _mic_top.run (_mic_peak.run (_mic_low.run (_speaker.run (r, 1), 1), 1), 1) * o;
	}
};

/* ---- Bass Amp Designer ---- */

struct BassAmpDesigner : Effect, BassAmpDesignerPorts {
	Oversample _over[2];
	Biquad     _bright, _graphic[7];
	Tone       _tone;
	Speaker    _speaker;
	Pole       _dc;
	Follower   _env;
	double     _gain = 1;
	double     _level = 1;
	double     _bias = 0;

	void start ()
	{
		_over[0].start ();
		_over[1].start ();
		_dc.set (12 / _rate);
		_env.set (ms (8), ms (160));
	}
	void set ()
	{
		static const double cabinets[5][5] = { { 40, 2, 2500, 3, 6000 }, { 48, 2, 3000, 4, 7000 }, { 55, 3, 2200, 4, 5000 }, { 45, 4, 1200, 2, 3200 }, { 20, 0, 3000, 0, 18000 } };
		static const double mids[]  = { 220, 800, 3000 };
		static const double bands[] = { 40, 100, 250, 625, 1560, 3900, 6600 };
		static const double gains[] = { 14, 22, 26 };
		static const double bias[]  = { .05, .2, .35 };
		const int           m = choice (Model), c = choice (Cabinet);
		/* the second channel has more gain */
		_gain  = from_db (gains[m] * p (Gain) / 10 + (choice (Channel) ? 6 : 0));
		_level = from_db ((p (Master) - 5) * 3 - gains[m] * p (Gain) / 10 * .5) * (p (Master) < .01 ? 0 : 1);
		_bias  = bias[m];
		_bright.shelf (2500 / _rate, .7, on (Bright) ? 7 : 0, 1);
		_tone.set (p (Bass), p (Mid), p (Treble), 90, mids[choice (MidFreq)], 3500, 0, _rate);
		for (int i = 0; i < 7; ++i) {
			_graphic[i].peak (bands[i] / _rate, 1.1, p (F40Hz + i));
		}
		_speaker.set (cabinets[c][0], cabinets[c][1], cabinets[c][2], cabinets[c][3], cabinets[c][4], _rate);
	}
	double pass (double v, int c, double squeeze)
	{
		_over[c].up (_bright.run (v, c) * _gain);
		for (int i = 0; i < 4; ++i) {
			_over[c]._x[i] = tanh (_over[c]._x[i] + _bias) - tanh (_bias);
		}
		double x = _tone.run (_dc.high (_over[c].down (), c), c);
		if (on (GraphicEQ)) {
			for (int i = 0; i < 7; ++i) {
				x = _graphic[i].run (x, c);
			}
		}
		x *= squeeze * _level;
		return choice (Cabinet) == 4 ? x : _speaker.run (x, c);
	}
	void run (Frame& s)
	{
		double g = 0;
		if (on (Compressor)) {
			/* one knob: a lower threshold and a higher ratio */
			g = compression (to_db (_env.run (loudest (s))), -8 - p (Comp) * 2.4, 2 + p (Comp) * .5, 8);
		}
		_meter[MeterReduction] = g;
		const double k = from_db (g + (on (Compressor) ? p (CompGain) : 0)), m = p (AmpDirect) / 100, o = from_db (p (Output));
		s.l = blend (pass (s.l, 0, k), s.l, m) * o;
		s.r = blend (pass (s.r, 1, k), s.r, m) * o;
	}
};

void
add_amps (std::vector<Kind>& l)
{
	l.push_back (kind<AmpDesigner> ());
	l.push_back (kind<BassAmpDesigner> ());
}

} // namespace OpenLogic
