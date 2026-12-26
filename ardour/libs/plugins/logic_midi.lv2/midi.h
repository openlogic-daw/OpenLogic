/*
 * OpenLogic - what the MIDI effects are made of: notes, timers, scales
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cmath>
#include <vector>

namespace OpenLogicMidi {

static const double pi = 3.14159265358979323846;

inline double lo (double a, double b) { return a < b ? a : b; }
inline double hi (double a, double b) { return a > b ? a : b; }
inline double clamp (double x, double a, double b) { return x < a ? a : x > b ? b : x; }
/** a value of a MIDI message */
inline int seven (double x) { return int (clamp (floor (x + .5), 0, 127)); }

/** 0 to 1, always the same after the same seed */
struct Dice {
	double _n = 4711;

	void seed (double n)
	{
		_n = 1 + fmod (fabs (n) * 48271, 2147483646);
		next ();
		next ();
	}
	double next ()
	{
		_n = fmod (_n * 16807, 2147483647);
		return _n / 2147483647;
	}
	int upto (int n) { return int (lo (n - 1, floor (next () * n))); }
};

/** Quarter notes of a note value. The menus have a part of them: that of the
 * Arpeggiator begins at Whole and that of the Note Repeater at TwoBars */
enum { TwoBars = 4, Whole = 6 };
inline double beats (int note)
{
	static const double b[] = { 128, 64, 32, 16, 8, 6, 4, 3, 8 / 3., 2, 1.5, 4 / 3., 1, .75, 2 / 3., .5, .375, 1 / 3., .25, .1875, 1 / 6., .125, .09375, 1 / 12., .0625, .046875, 1 / 24., .03125 };
	return b[note < 0 ? 0 : note > 27 ? 27 : note];
}

/** The scales, in the order of the menu: a bit for each note, the root is the
 * lowest one. After them, the notes that one chooses */
enum { Chromatic = 0, OwnScale = 17 };
inline int scale (int n)
{
	static const int s[] = { 0xfff, 0xab5, 0x295, 0x29d, 0xad5, 0x6b5, 0x5b3, 0x4a9, 0x4e9, 0x1a3, 0x5ad, 0x9ad, 0xaad, 0x6ad, 0x5ab, 0x56b, 0x18b };
	return s[n < 0 || n >= OwnScale ? 0 : n];
}
/** the nearest key that is in a scale; between two, the lower one */
inline int snap (int key, int root, int notes)
{
	for (int d = 0; d < 12; ++d) {
		if (notes & (1 << ((key - d - root + 144) % 12))) {
			return key - d;
		}
		if (notes & (1 << ((key + d - root + 144) % 12))) {
			return key + d;
		}
	}
	return key;
}

/** What Modifier, Modulator and Randomizer can change, in the order of their
 * menus. Then there are the controllers */
enum { None, NoteNumber, Velocity, ReleaseVelocity, Aftertouch, PolyAftertouch, Pitchbend, PitchbendUp, PitchbendDown, ProgramChange, FirstController };
/** The menus have the controllers 1 to 31 and 64 to 119: the others are the
 * second half of a value, or change how the instrument works */
inline int controller (int event)
{
	const int n = event - FirstController;
	return n < 0 ? -1 : n < 31 ? n + 1 : n + 33;
}

/** Hears the MIDI messages in the order of their time and sends others. Each
 * sample has a tick () after its messages */
struct Effect {
	enum { Queue = 1024, Timers = 1024 };

	std::vector<double> _p;
	double              _meter[4] = { 0, 0, 0, 0 };
	double              _rate = 48000;
	double              _bpm = 120;
	/** quarter notes since the song began. It goes on when the song does not play */
	double              _beat = 0;
	bool                _rolls = false;
	/** another number each time, for what has no seed */
	double              _chance = 1;
	/** samples since the effect began */
	double              _now = 0;

	/** what is to be sent: bytes, status, data */
	int                 _out[1024][4];
	int                 _sent = 0;
	/** how many times each note has begun and not ended */
	int                 _sounds[16][128];
	/** The key that sounds for one that is held, + 1. It ends that one, even if
	 * the controls have moved meanwhile */
	int                 _as[16][128];
	/** when, channel, key, velocity (0 is the end of a note) */
	double              _timer[1024][4];
	int                 _timers = 0;
	double              _soonest = 1e18;

	virtual ~Effect () {}

	/** takes memory. The controls have no value yet: set () comes after */
	virtual void start () {}
	/** a control has changed */
	virtual void set () {}
	virtual void note (int channel, int key, int velocity) { play (channel, key, key, velocity); }
	virtual void end (int channel, int key, int velocity) { finish (channel, key, velocity); }
	/** what is not a note */
	virtual void other (int a, int b, int c)
	{
		/* the pressure of a key goes where its note went */
		const int as = (a & 0xf0) == 0xa0 ? _as[a & 15][b] : 0;
		send (a, as > 0 ? as - 1 : b, c);
	}
	virtual void tick () {}
	/** the song begins to play */
	virtual void roll () {}
	/** no key is held any more */
	virtual void forget () {}
	/** what is kept with the song */
	virtual std::vector<float>* memory () { return 0; }

	double p (int i) const { return _p[i]; }
	int    choice (int i) const { return int (floor (_p[i] + .5)); }
	bool   on (int i) const { return _p[i] > .5; }
	double samples (double beats) const { return beats * 60 / _bpm * _rate; }

	void begin ()
	{
		_now     = 0;
		_sent    = 0;
		_timers  = 0;
		_soonest = 1e18;
		for (int c = 0; c < 16; ++c) {
			for (int k = 0; k < 128; ++k) {
				_sounds[c][k] = 0;
				_as[c][k]     = 0;
			}
		}
		start ();
	}
	/** a message has come */
	void hear (int a, int b, int c)
	{
		const int kind = a & 0xf0, channel = a & 15;
		if (kind == 0x90 && c > 0) {
			note (channel, b, c);
		} else if (kind == 0x90 || kind == 0x80) {
			end (channel, b, kind == 0x80 ? c : 64);
		} else if (kind == 0xb0 && (b == 120 || b == 123)) {
			/* the host wants silence */
			quiet ();
			send (a, b, c);
		} else {
			other (a, b, c);
		}
	}
	/** the same while the effect is switched off. The notes are remembered, to end
	 * them if it is switched on before their keys go up */
	void pass (int a, int b, int c)
	{
		const int kind = a & 0xf0, channel = a & 15;
		if (kind == 0x90 && c > 0) {
			play (channel, b, b, c);
		} else if (kind == 0x90 || kind == 0x80) {
			finish (channel, b, kind == 0x80 ? c : 64);
		} else {
			if (kind == 0xb0 && (b == 120 || b == 123)) {
				quiet ();
			}
			send (a, b, c);
		}
	}
	/** all that has begun ends */
	void quiet ()
	{
		_timers  = 0;
		_soonest = 1e18;
		for (int c = 0; c < 16; ++c) {
			for (int k = 0; k < 128; ++k) {
				if (_sounds[c][k] > 0) {
					send (0x80 + c, k, 64);
				}
				_sounds[c][k] = 0;
				_as[c][k]     = 0;
			}
		}
		forget ();
	}
	void send (int a, int b, int c)
	{
		if (_sent < Queue) {
			_out[_sent][0] = (a & 0xe0) == 0xc0 ? 2 : 3;
			_out[_sent][1] = a;
			_out[_sent][2] = b;
			_out[_sent][3] = c;
			++_sent;
		}
	}
	/** A note that sounds already begins again, and ends when both have ended */
	void note_on (int channel, int key, int velocity)
	{
		/* half of the queue is only for the ends */
		if (key < 0 || key > 127 || _sent > Queue / 2) {
			return;
		}
		if (_sounds[channel][key] > 0) {
			send (0x80 + channel, key, 64);
		}
		++_sounds[channel][key];
		send (0x90 + channel, key, int (clamp (velocity, 1, 127)));
	}
	void note_off (int channel, int key, int velocity)
	{
		if (key < 0 || key > 127 || _sounds[channel][key] == 0) {
			return;
		}
		if (--_sounds[channel][key] == 0) {
			send (0x80 + channel, key, velocity);
		}
	}
	/** a key that is held sounds as another one */
	void play (int channel, int key, int as, int velocity)
	{
		finish (channel, key, 64);
		if (as >= 0 && as < 128) {
			_as[channel][key] = as + 1;
			note_on (channel, as, velocity);
		}
	}
	void finish (int channel, int key, int velocity)
	{
		if (_as[channel][key] > 0) {
			note_off (channel, _as[channel][key] - 1, velocity);
			_as[channel][key] = 0;
		}
	}
	/** @param velocity 0 to end the note */
	void later (double samples, int channel, int key, int velocity)
	{
		if (_timers == Timers) {
			if (velocity == 0) {
				note_off (channel, key, 64);
			}
			return;
		}
		_timer[_timers][0] = _now + hi (1, floor (samples + .5));
		_timer[_timers][1] = channel;
		_timer[_timers][2] = key;
		_timer[_timers][3] = velocity;
		_soonest           = lo (_soonest, _timer[_timers][0]);
		++_timers;
	}
	/** the end of a sample */
	void step ()
	{
		if (_now >= _soonest) {
			/* ends first: another note may begin with the same key */
			for (int pass = 0; pass < 2; ++pass) {
				for (int i = 0; i < _timers; ++i) {
					const int v = int (_timer[i][3]);
					if (_now < _timer[i][0] || (v > 0) != (pass > 0)) {
						continue;
					}
					if (v > 0) {
						note_on (int (_timer[i][1]), int (_timer[i][2]), v);
					} else {
						note_off (int (_timer[i][1]), int (_timer[i][2]), 64);
					}
					--_timers;
					for (int k = 0; k < 4; ++k) {
						_timer[i][k] = _timer[_timers][k];
					}
					--i;
				}
			}
			_soonest = 1e18;
			for (int i = 0; i < _timers; ++i) {
				_soonest = lo (_soonest, _timer[i][0]);
			}
		}
		tick ();
		++_now;
		_beat += _bpm / 60 / _rate;
	}
	/** sends a value, 0 to 127, as one of the events of the menus */
	void event (int channel, int what, double v)
	{
		const double x = clamp (v, 0, 127);
		int          bend = -1;
		if (what == Aftertouch) {
			send (0xd0 + channel, seven (x), 0);
		} else if (what == ProgramChange) {
			send (0xc0 + channel, seven (x), 0);
		} else if (what == Pitchbend) {
			bend = int (floor (x / 127 * 16383 + .5));
		} else if (what == PitchbendUp) {
			bend = 8192 + int (floor (x / 127 * 8191 + .5));
		} else if (what == PitchbendDown) {
			bend = 8192 - int (floor (x / 127 * 8192 + .5));
		} else if (what == PolyAftertouch) {
			for (int k = 0; k < 128; ++k) {
				if (_as[channel][k] > 0) {
					send (0xa0 + channel, _as[channel][k] - 1, seven (x));
				}
			}
		} else if (what >= FirstController) {
			send (0xb0 + channel, controller (what), seven (x));
		}
		if (bend >= 0) {
			send (0xe0 + channel, bend & 127, bend >> 7);
		}
	}
	/** the value, 0 to 127, that a message has for one of the events of the menus,
	 * -1 if it is not that event */
	double value (int what, int a, int b, int c) const
	{
		const int kind = a & 0xf0;
		if (kind == 0xb0) {
			return what >= FirstController && controller (what) == b ? c : -1;
		}
		if (kind == 0xa0) {
			return what == PolyAftertouch ? c : -1;
		}
		if (kind == 0xc0) {
			return what == ProgramChange ? b : -1;
		}
		if (kind == 0xd0) {
			return what == Aftertouch ? b : -1;
		}
		if (kind == 0xe0) {
			const int bend = b + 128 * c;
			if (what == Pitchbend) {
				return bend * 127 / 16383.;
			}
			if (what == PitchbendUp && bend >= 8192) {
				return (bend - 8192) * 127 / 8191.;
			}
			if (what == PitchbendDown && bend <= 8192) {
				return (8192 - bend) * 127 / 8192.;
			}
		}
		return -1;
	}
};

/** what the plug-in has to know of an effect: see ports.h */
struct Kind {
	char const* name;
	int         controls;
	int         meters;
	/** tells which keys sound */
	bool        keys;
	Effect* (*make) ();
};

template <class T> Effect*
make_effect ()
{
	return new T;
}

template <class T> Kind
kind ()
{
	const Kind k = { T::name (), T::Controls, T::Meters, T::HasKeys != 0, &make_effect<T> };
	return k;
}

void add_arpeggiator (std::vector<Kind>&);
void add_chords (std::vector<Kind>&);
void add_events (std::vector<Kind>&);
void add_modulator (std::vector<Kind>&);

} // namespace OpenLogicMidi
