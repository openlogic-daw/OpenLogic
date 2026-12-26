/*
 * OpenLogic - Modulator: an LFO and an envelope that move controllers
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "ports.h"
#include "midi.h"

namespace OpenLogicMidi {

/** The LFO and the envelope each move one controller. The envelope can also change
 * how fast and how strong the LFO is */
struct Modulator : Effect, ModulatorPorts {
	/** samples between two values */
	enum { Every = 64 };
	enum { Triangle, Sine, Pulse, Chaos };
	enum { Single, Multi, Free };

	Dice   _dice;
	int    _wait = 0;
	/** 0 to 1, what has been drawn for this cycle, and if one has just begun */
	double _phase = 0;
	double _drawn = .5;
	bool   _again = false;
	/** ms since the envelope began, -1 if it has not */
	double _time = -1;
	int    _held = 0;
	int    _channel = 0;
	/** what was sent the last time, for the LFO and the envelope */
	int    _was[2] = { -1, -1 };

	void start ()
	{
		_dice.seed (_chance);
		_wait  = 0;
		_phase = 0;
		_time  = -1;
		_again = true;
		forget ();
	}
	void forget ()
	{
		_held   = 0;
		_was[0] = -1;
		_was[1] = -1;
	}
	void set ()
	{
		_was[0] = -1;
		_was[1] = -1;
	}
	void note (int channel, int key, int velocity)
	{
		_channel = channel;
		if (_as[channel][key] == 0) {
			++_held;
		}
		const bool first = _held == 1;
		if (choice (LfoTrigger) == Multi || (choice (LfoTrigger) == Single && first)) {
			_phase = p (LfoTriggerPhase) - floor (p (LfoTriggerPhase));
			_again = true;
			_drawn = _dice.next ();
		}
		if (choice (EnvTrigger) == Multi || (choice (EnvTrigger) == Single && first)) {
			_time = 0;
		}
		/* the value goes before the note */
		value_now (0);
		play (channel, key, key, velocity);
	}
	void end (int channel, int key, int velocity)
	{
		if (_as[channel][key] > 0) {
			_held = int (hi (0, _held - 1));
		}
		finish (channel, key, velocity);
	}

	/** with ENV Sync the times are sixteenths of the song */
	double time (int port) const
	{
		const double sixteenth = 15000 / _bpm;
		return on (EnvSync) ? sixteenth * floor (p (port) / sixteenth + .5) : p (port);
	}
	double envelope ()
	{
		if (!on (EnvOn) || _time < 0) {
			return 0;
		}
		const double delay = time (EnvDelay), attack = time (EnvAttack), hold = time (EnvHold), release = time (EnvRelease), all = delay + attack + hold + release;
		if (_time >= all) {
			return 0;
		}
		const int n = choice (StepsPerEnvPass);
		/* 100: no steps */
		const double t = n > 99 ? _time : floor (_time / all * n) / n * all;
		if (t < delay) {
			return 0;
		}
		if (t < delay + attack) {
			return (t - delay) / attack;
		}
		return t < delay + attack + hold ? 1 : (all - t) / release;
	}
	/** 0 to 1 */
	double wave () const
	{
		const int    n = choice (StepsPerLfoCycle), shape = choice (LfoShape);
		const double f = n > 100 ? _phase : (floor (_phase * n) + .5) / n;
		/* the symmetry moves the middle of the wave */
		const double m = clamp (.5 + .5 * p (LfoSymmetry), .01, .99), w = f < m ? f / m * .5 : .5 + (f - m) / (1 - m) * .5;
		if (shape == Chaos) {
			return _drawn;
		}
		if (shape == Pulse) {
			return f < m ? 1 : 0;
		}
		if (shape == Sine) {
			return .5 + .5 * sin (2 * pi * w);
		}
		return w < .25 ? .5 + 2 * w : w < .75 ? 1.5 - 2 * w : 2 * w - 1.5;
	}
	/** one of the two goes out, if it has changed
	 * @param v 0 to 1 */
	void put (int which, int to, double v, double level, double offset)
	{
		const int channel = choice (MidiChannel) == 0 ? _channel : choice (MidiChannel) - 1;
		double    x;
		/* a controller goes up from the offset, the pitch both sides of it */
		if (to == Pitchbend) {
			x = 63.5 + ((2 * v - 1) * level + offset) * 63.5;
		} else {
			x = (v * level + offset) * 127;
		}
		x              = clamp (x, 0, 127);
		_meter[which] = x;
		const int now = to == Pitchbend ? int (floor (x * 129 + .5)) : seven (x);
		if (to != None && now != _was[which]) {
			_was[which] = now;
			event (channel, to, x);
		}
	}
	/** the menus have only what goes for all the notes */
	int target (int n) const { return n == 0 ? None : n == 1 ? Aftertouch : n == 2 ? Pitchbend : FirstController + n - 3; }

	void value_now (double samples)
	{
		const double ms = samples * 1000 / _rate, e = envelope (), k = on (EnvOn) ? p (EnvToLfoAmp) / 100 : 0, r = on (EnvOn) ? p (EnvToLfoRate) / 100 : 0;
		if (on (LfoOn)) {
			const double cycle = beats (choice (LfoRate)), by = on (LfoSync) ? _bpm / 60 / _rate / cycle : p (LfoSpeed) / _rate, was = _phase;
			/* up to four octaves faster or slower */
			_phase += by * samples * pow (2, 4 * r * e);
			if (on (LfoSync) && _rolls && choice (LfoTrigger) == Free && r == 0) {
				_phase = _beat / cycle;
			}
			_phase -= floor (_phase);
			if (_phase < was) {
				_drawn = _dice.next ();
				_again = true;
			}
			put (0, target (choice (LfoTo)), wave (), p (LfoOutputLevel) / 100 * (k < 0 ? 1 + k * e : 1 - k + k * e), p (LfoOutputOffset) / 100);
		}
		if (on (EnvOn)) {
			if (_time >= 0) {
				_time += ms;
			}
			if (_again && choice (EnvTrigger) == 2) {
				_time = 0;
			}
			put (1, target (choice (EnvTo)), envelope (), p (EnvOutputLevel) / 100, p (EnvOutputOffset) / 100);
		}
		_again = false;
	}

	void tick ()
	{
		if (--_wait <= 0) {
			_wait = Every;
			value_now (Every);
		}
	}
	void roll () { set (); }
};

void
add_modulator (std::vector<Kind>& l)
{
	l.push_back (kind<Modulator> ());
}

} // namespace OpenLogicMidi
