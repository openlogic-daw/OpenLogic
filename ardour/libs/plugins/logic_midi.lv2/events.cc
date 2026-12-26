/*
 * OpenLogic - Modifier, Note Repeater, Randomizer, Transposer and Velocity Processor
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "ports.h"
#include "midi.h"

namespace OpenLogicMidi {

/* ---- Modifier ---- */

/** Makes one kind of event of another one, or changes its value. A new velocity
 * or key goes in the notes that begin: the note itself, if it is the one that is
 * read, or else those that come after it */
struct Modifier : Effect, ModifierPorts {
	/** what the next notes take, -1 nothing */
	double _key = -1;
	double _velocity = -1;
	double _release = -1;

	void set ()
	{
		_key      = -1;
		_velocity = -1;
		_release  = -1;
	}
	double changed (double v) const { return clamp (v * p (Scale) / 100 + p (Add), 0, 127); }
	bool of_note (int what) const { return what == NoteNumber || what == Velocity || what == ReleaseVelocity; }

	/** the value that was read becomes something else */
	void give (int channel, double v)
	{
		const int to = choice (ReAssignTo);
		if (to == NoteNumber) {
			_key = changed (v);
		} else if (to == Velocity) {
			_velocity = changed (v);
		} else if (to == ReleaseVelocity) {
			_release = changed (v);
		} else {
			event (channel, to, changed (v));
		}
	}
	void note (int channel, int key, int velocity)
	{
		const int from = choice (InputEvent), to = choice (ReAssignTo);
		if (to != None && (from == NoteNumber || from == Velocity)) {
			give (channel, from == Velocity ? velocity : key);
			if (!on (Thru) && !of_note (to)) {
				/* there is only the new event */
				return;
			}
		}
		play (channel, key, _key >= 0 ? seven (_key) : key, _velocity >= 0 ? int (hi (1, seven (_velocity))) : velocity);
	}
	void end (int channel, int key, int velocity)
	{
		if (choice (InputEvent) == ReleaseVelocity && choice (ReAssignTo) != None) {
			give (channel, velocity);
		}
		finish (channel, key, _release >= 0 ? seven (_release) : velocity);
	}
	void other (int a, int b, int c)
	{
		const double v = value (choice (InputEvent), a, b, c);
		if (v >= 0 && choice (ReAssignTo) != None) {
			give (a & 15, v);
		}
		if (v < 0 || (on (Thru) && choice (InputEvent) != choice (ReAssignTo))) {
			Effect::other (a, b, c);
		}
	}
};

/* ---- Note Repeater ---- */

/** Each repeat makes the next one, until there are no more or they cannot be
 * heard: the beginning and the end of a note go apart, one after the other */
struct NoteRepeater : Effect, NoteRepeaterPorts {
	enum { Most = 512 };

	/** when, samples to the next one, channel, key, velocity, how many are left,
	 * semitones, how the velocity changes, 1 for the end of a note */
	double _echo[512][9];
	int    _count = 0;
	double _first = 1e18;
	/** of the notes that are held: samples, velocity, repeats, semitones, how the
	 * velocity changes. No repeats: it had none */
	double _held[16][128][5];

	void start () { forget (); }
	void forget ()
	{
		_count = 0;
		_first = 1e18;
		for (int c = 0; c < 16; ++c) {
			for (int k = 0; k < 128; ++k) {
				_held[c][k][2] = 0;
			}
		}
	}
	bool add (int channel, int key, int what)
	{
		if (_count == Most) {
			return false;
		}
		_echo[_count][0] = _now + _held[channel][key][0];
		_echo[_count][1] = _held[channel][key][0];
		_echo[_count][2] = channel;
		_echo[_count][3] = key;
		_echo[_count][4] = _held[channel][key][1];
		_echo[_count][5] = _held[channel][key][2];
		_echo[_count][6] = _held[channel][key][3];
		_echo[_count][7] = _held[channel][key][4];
		_echo[_count][8] = what;
		_first           = lo (_first, _echo[_count][0]);
		++_count;
		return true;
	}
	/** the repeats of the note end as late as they have begun */
	void release (int channel, int key)
	{
		if (_held[channel][key][2] > 0) {
			add (channel, key, 1);
			_held[channel][key][2] = 0;
		}
	}
	void note (int channel, int key, int velocity)
	{
		const bool ours = key >= p (NoteRangeMin) && key <= p (NoteRangeMax);
		release (channel, key);
		if (on (Thru) || !ours) {
			play (channel, key, key, velocity);
		}
		/* there has to be room for the ends of all */
		if (!ours || choice (Repeats) < 1 || _count >= Most / 2) {
			return;
		}
		_held[channel][key][0] = hi (1, floor (on (Sync) ? samples (beats (TwoBars + choice (Delay))) : p (DelayTime) * _rate / 1000));
		_held[channel][key][1] = velocity;
		_held[channel][key][2] = choice (Repeats);
		_held[channel][key][3] = choice (Transpose);
		_held[channel][key][4] = p (VelocityRamp) / 100;
		add (channel, key, 0);
	}
	void end (int channel, int key, int velocity)
	{
		finish (channel, key, velocity);
		release (channel, key);
	}
	void tick ()
	{
		if (_now < _first) {
			return;
		}
		/* the ends before what begins */
		for (int pass = 1; pass >= 0; --pass) {
			for (int i = 0; i < _count; ++i) {
				if (_now < _echo[i][0] || _echo[i][8] != pass) {
					continue;
				}
				_echo[i][3] += _echo[i][6];
				_echo[i][4] *= _echo[i][7];
				_echo[i][5] -= 1;
				_echo[i][0] += _echo[i][1];
				const bool heard = _echo[i][3] >= 0 && _echo[i][3] <= 127 && _echo[i][4] >= .5;
				if (heard && pass == 1) {
					note_off (int (_echo[i][2]), int (_echo[i][3]), 64);
				} else if (heard) {
					note_on (int (_echo[i][2]), int (_echo[i][3]), seven (_echo[i][4]));
				}
				if (!heard || _echo[i][5] < .5) {
					--_count;
					for (int k = 0; k < 9; ++k) {
						_echo[i][k] = _echo[_count][k];
					}
					--i;
				}
			}
		}
		_first = 1e18;
		for (int i = 0; i < _count; ++i) {
			_first = lo (_first, _echo[i][0]);
		}
	}
};

/* ---- Randomizer ---- */

/** Moves a value up or down at random. What would go out of 0 to 127 is not cut
 * there: the other values are more likely */
struct Randomizer : Effect, RandomizerPorts {
	Dice _dice;
	int  _seed = 0;

	void start () { _dice.seed (_chance); }
	/** with a seed, the song always plays the same */
	void roll ()
	{
		if (_seed > 0) {
			_dice.seed (_seed);
		}
	}
	void set ()
	{
		if (choice (Seed) != _seed) {
			_seed = choice (Seed);
			roll ();
		}
	}

	double moved (double v)
	{
		if (v < p (InputRangeLow) || v > p (InputRangeHigh)) {
			return v;
		}
		/* always two numbers, so that the next ones do not depend on this */
		const double yes = _dice.next (), u = pow (_dice.next (), pow (4, -p (Weight) / 100));
		if (yes * 100 >= p (Probability)) {
			return v;
		}
		const double from = hi (0, v - p (RandomAmount)), to = lo (127, v + p (RandomAmount));
		return clamp (from + (to - from) * u + p (OutputOffset), 0, 127);
	}
	void note (int channel, int key, int velocity)
	{
		const int what = choice (EventType);
		play (channel, key, what == NoteNumber ? seven (moved (key)) : key, what == Velocity ? int (hi (1, seven (moved (velocity)))) : velocity);
	}
	void end (int channel, int key, int velocity)
	{
		finish (channel, key, choice (EventType) == ReleaseVelocity ? seven (moved (velocity)) : velocity);
	}
	void other (int a, int b, int c)
	{
		const int    what = choice (EventType);
		const double v    = value (what, a, b, c);
		if (v < 0) {
			Effect::other (a, b, c);
		} else if (what == PolyAftertouch) {
			Effect::other (a, b, seven (moved (v)));
		} else {
			event (a & 15, what, moved (v));
		}
	}
};

/* ---- Transposer ---- */

struct Transposer : Effect, TransposerPorts {
	/** velocity of the keys that are held, 0 the others */
	int _held[16][128];

	void start () { forget (); }
	void forget ()
	{
		for (int c = 0; c < 16; ++c) {
			for (int k = 0; k < 128; ++k) {
				_held[c][k] = 0;
			}
		}
	}
	int notes () const
	{
		if (choice (Scale) != OwnScale) {
			return scale (choice (Scale));
		}
		int m = 0;
		for (int i = 0; i < 12; ++i) {
			/* from the root, as in the other scales */
			if (on (C + (i + choice (Root)) % 12)) {
				m += 1 << i;
			}
		}
		return m;
	}
	int moved (int key) const
	{
		const int m = notes ();
		if (choice (ProcessingOrder) == 1) {
			return snap (key, choice (Root), m) + choice (Transpose);
		}
		return snap (key + choice (Transpose), choice (Root), m);
	}
	void set ()
	{
		if (!on (RetriggerHeldNotes)) {
			return;
		}
		for (int c = 0; c < 16; ++c) {
			for (int k = 0; k < 128; ++k) {
				if (_held[c][k] > 0 && moved (k) + 1 != _as[c][k]) {
					play (c, k, moved (k), _held[c][k]);
				}
			}
		}
	}
	void note (int channel, int key, int velocity)
	{
		_held[channel][key] = velocity;
		play (channel, key, moved (key), velocity);
	}
	void end (int channel, int key, int velocity)
	{
		_held[channel][key] = 0;
		finish (channel, key, velocity);
	}
};

/* ---- Velocity Processor ---- */

struct VelocityProcessor : Effect, VelocityProcessorPorts {
	double bent (double v) const { return v > p (Threshold) ? p (Threshold) + (v - p (Threshold)) / hi (.01, p (Ratio)) : v; }

	int out (int key, int velocity)
	{
		double v = velocity;
		if (key < p (NoteRangeMin) || key > p (NoteRangeMax)) {
			return velocity;
		}
		if (choice (Mode) == 0) {
			/* with Auto, the loudest note stays as it is */
			v = bent (v) + (on (AutoGain) ? 127 - bent (127) : p (MakeUp));
		} else if (choice (Mode) == 2) {
			v = v * p (Scale) / 100 + p (Add);
		} else if (choice (ValueOrRange) == 0) {
			v = p (Value);
		} else {
			v = clamp (v, p (Minimum), hi (p (Minimum), p (Maximum)));
		}
		v = clamp (floor (v + .5), 1, 127);
		_meter[MeterInput]  = velocity;
		_meter[MeterOutput] = v;
		return int (v);
	}
	void note (int channel, int key, int velocity) { play (channel, key, key, on (NoteOn) ? out (key, velocity) : velocity); }
	void end (int channel, int key, int velocity) { finish (channel, key, on (NoteOff) ? out (key, velocity) : velocity); }
};

void
add_events (std::vector<Kind>& l)
{
	l.push_back (kind<Modifier> ());
	l.push_back (kind<NoteRepeater> ());
	l.push_back (kind<Randomizer> ());
	l.push_back (kind<Transposer> ());
	l.push_back (kind<VelocityProcessor> ());
}

} // namespace OpenLogicMidi
