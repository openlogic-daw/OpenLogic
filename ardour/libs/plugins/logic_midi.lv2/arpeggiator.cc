/*
 * OpenLogic - Arpeggiator: plays one after the other the notes that are held
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "ports.h"
#include "midi.h"

namespace OpenLogicMidi {

/** Each step plays one of the notes that are held, in the order that is chosen.
 * The steps count from the start of the song, or from the first note */
struct Arpeggiator : Effect, ArpeggiatorPorts {
	enum { Most = 32, Steps = 16 };
	enum { Up, Down, UpDown, OutsideIn, Random, AsPlayed };
	enum { Reset, Transpose, GatedTranspose, Add, AddTemporarily, Through };
	/** what a controller can move */
	enum { Nothing, Length, LengthRandom, Range, Base, VelocityRandomness, Crescendo, LatchSwitch, Silence, Destinations };
	/** what a key that is held does */
	enum { Free, Plays, Shifts, Visits };

	/** The notes of the arpeggio as they came: channel, key, velocity, and if the
	 * key is still down */
	int    _pool[32][4];
	int    _n = 0;
	/** how many of them are down, and how many keys open the gate */
	int    _down = 0;
	int    _gates = 0;
	int    _role[16][128];
	/** semitones, by a key that came after the chord */
	int    _shift = 0;
	/** The notes in all the octaves: place in _pool, semitones. And the order in
	 * which they play */
	int    _list[128][2];
	int    _all = 0;
	int    _order[512];
	int    _length = 0;
	int    _bag[128];
	int    _last = -1;

	/** where the steps begin to count, and the one that is playing */
	double _origin = 0;
	double _at = 0;
	double _seen = 0;
	bool   _waits = true;
	/** notes since the cycle began, and steps since the arpeggio did */
	int    _count = 0;
	int    _grid = 0;
	Dice   _dice;

	/** the value from a controller, -1 none; and that of the control then */
	double _by[9];
	double _port[9];
	/** the keys of the Remote Range */
	bool   _latch_key = false;
	bool   _silent_key = false;
	bool   _stop_key = false;
	bool   _latched = false;
	int    _was[2] = { 0, 0 };
	bool   _knows = false;

	void start ()
	{
		_dice.seed (_chance);
		_knows      = false;
		_latched    = false;
		_latch_key  = false;
		_silent_key = false;
		_stop_key   = false;
		for (int i = 0; i < Destinations; ++i) {
			_by[i]   = -1;
			_port[i] = 0;
		}
		forget ();
	}
	void forget ()
	{
		_n     = 0;
		_down  = 0;
		_gates = 0;
		for (int c = 0; c < 16; ++c) {
			for (int k = 0; k < 128; ++k) {
				_role[c][k] = Free;
			}
		}
		empty ();
	}
	/** the next note begins another arpeggio */
	void empty ()
	{
		_shift = 0;
		_all   = 0;
		_waits = true;
		_count = 0;
		_grid  = 0;
		_last  = -1;
	}

	/* ---- controls ---- */

	double control (int what) const
	{
		static const int ports[] = { 0, NoteLength, NoteLengthRandom, VelocityRange, VelocityBase, VelocityRandom, DeCrescendo, Latch, SilentCapture };
		return p (ports[what]);
	}
	double setting (int what) const
	{
		static const double lowest[]  = { 0, 1, 0, 0, 1, 0, -100, 0, 0 };
		static const double highest[] = { 0, 150, 100, 100, 127, 100, 100, 1, 1 };
		const double        v         = _by[what];
		if (v < 0) {
			return control (what);
		}
		return what >= LatchSwitch ? (v >= 64 ? 1 : 0) : lowest[what] + (highest[what] - lowest[what]) * v / 127;
	}
	bool plays () const { return on (Play) != _stop_key; }

	void set ()
	{
		for (int i = 1; i < Destinations; ++i) {
			/* the control moves: it has the last word */
			if (!_knows || control (i) != _port[i]) {
				_port[i] = control (i);
				_by[i]   = -1;
			}
		}
		const int now[] = { on (DeleteLast) ? 1 : 0, on (Clear) ? 1 : 0 };
		if (_knows && now[0] > _was[0]) {
			delete_last ();
		}
		if (_knows && now[1] > _was[1]) {
			clear ();
		}
		_was[0] = now[0];
		_was[1] = now[1];
		_knows  = true;
		latch ();
		order ();
	}
	void latch ()
	{
		const bool now = (setting (LatchSwitch) > .5) != _latch_key;
		if (_latched && !now) {
			/* only what is held stays */
			for (int i = _n - 1; i >= 0; --i) {
				if (_pool[i][3] == 0) {
					remove (i);
				}
			}
			_shift = 0;
		}
		_latched = now;
	}
	void delete_last ()
	{
		if (_n > 0) {
			remove (_n - 1);
		}
		order ();
	}
	void clear ()
	{
		_n    = 0;
		_down = 0;
		for (int c = 0; c < 16; ++c) {
			for (int k = 0; k < 128; ++k) {
				_role[c][k] = _role[c][k] == Shifts ? Shifts : Free;
			}
		}
		empty ();
	}

	/* ---- the notes ---- */

	void remove (int i)
	{
		if (_pool[i][3] > 0 && _role[_pool[i][0]][_pool[i][1]] == Plays) {
			_role[_pool[i][0]][_pool[i][1]] = Free;
			--_down;
		}
		--_n;
		for (int j = i; j < _n; ++j) {
			for (int k = 0; k < 4; ++k) {
				_pool[j][k] = _pool[j + 1][k];
			}
		}
		if (_n == 0) {
			empty ();
		}
	}
	int find (int channel, int key) const
	{
		for (int i = 0; i < _n; ++i) {
			if (_pool[i][0] == channel && _pool[i][1] == key) {
				return i;
			}
		}
		return -1;
	}
	void add (int channel, int key, int velocity, int role)
	{
		int i = find (channel, key);
		if (i < 0 && _n == Most) {
			return;
		}
		if (i < 0) {
			i = _n;
			++_n;
			_pool[i][3] = 0;
		} else if (role == Visits) {
			/* it is there already */
			return;
		}
		_pool[i][0] = channel;
		_pool[i][1] = key;
		_pool[i][2] = velocity;
		if (role == Plays) {
			_down += _pool[i][3] > 0 ? 0 : 1;
			_pool[i][3] = 1;
		}
		_role[channel][key] = role;
	}
	int lowest () const
	{
		int k = 127;
		for (int i = 0; i < _n; ++i) {
			k = _pool[i][1] < k ? _pool[i][1] : k;
		}
		return k;
	}
	/** @return if this key is not for the arpeggio */
	bool remote (int key)
	{
		if (key < p (RemoteRangeStart) || key > p (RemoteRangeEnd)) {
			return key < p (ArpeggioRangeStart) || key > p (ArpeggioRangeEnd);
		}
		const int i = key - choice (RemoteRangeStart);
		if (i == 0) {
			_latch_key = !_latch_key;
			latch ();
			order ();
		} else if (i == 1) {
			delete_last ();
		} else if (i == 2) {
			clear ();
		} else if (i == 3) {
			_silent_key = !_silent_key;
		} else if (i == 4) {
			_stop_key = !_stop_key;
		}
		return true;
	}
	bool is_remote (int key) const { return on (KeyboardSplit) && key >= p (RemoteRangeStart) && key <= p (RemoteRangeEnd); }

	void note (int channel, int key, int velocity)
	{
		end (channel, key, 64);
		if (on (KeyboardSplit) && remote (key)) {
			if (!is_remote (key)) {
				play (channel, key, key, velocity);
			}
			return;
		}
		if (!plays ()) {
			play (channel, key, key, velocity);
			return;
		}
		const int mode = choice (LatchMode);
		if (_latched && _n > 0 && _down == 0) {
			/* the chord has been let go: this is another thing */
			if (mode == Through) {
				play (channel, key, key, velocity);
				return;
			}
			if (mode == Transpose || mode == GatedTranspose) {
				_shift              = key - lowest ();
				_role[channel][key] = Shifts;
				++_gates;
				if (mode == GatedTranspose && _gates == 1) {
					/* the gate opens: from the first note */
					_waits = true;
					_count = 0;
					_grid  = 0;
				}
				return;
			}
			if (mode == AddTemporarily) {
				add (channel, key, velocity, Visits);
				order ();
				return;
			}
			if (mode == Reset) {
				clear ();
			}
		}
		add (channel, key, velocity, Plays);
		order ();
	}
	void end (int channel, int key, int velocity)
	{
		const int role = _role[channel][key], i = find (channel, key);
		_role[channel][key] = Free;
		if (role == Shifts) {
			--_gates;
		} else if (role == Visits && i >= 0) {
			remove (i);
			order ();
		} else if (role == Plays && i >= 0) {
			_down -= _pool[i][3];
			_pool[i][3] = 0;
			if (!_latched) {
				remove (i);
				order ();
			}
		}
		finish (channel, key, velocity);
	}
	void other (int a, int b, int c)
	{
		bool ours = false;
		for (int i = 0; i < 4 && (a & 0xf0) == 0xb0; ++i) {
			const int from = choice (MidiControllerA + 2 * i), to = choice (ControllerDestinationA + 2 * i);
			if (from > 0 && to > 0 && controller (FirstController + from - 1) == b) {
				_by[to] = c;
				ours    = true;
			}
		}
		if (ours) {
			latch ();
			order ();
		} else {
			Effect::other (a, b, c);
		}
	}

	/* ---- the order ---- */

	void push (int i)
	{
		if (_length < 512) {
			_order[_length] = i;
			++_length;
		}
	}
	/** all of them from one end to the other. Then back, without the ends */
	void there (bool up)
	{
		for (int i = 0; i < _all; ++i) {
			push (up ? i : _all - 1 - i);
		}
	}
	void back (bool up)
	{
		for (int i = _all - 2; i > 0; --i) {
			push (up ? i : _all - 1 - i);
		}
	}
	void inwards (bool low_first)
	{
		for (int i = 0; i < _all; ++i) {
			const int k = i / 2;
			push ((i % 2 == 0) == low_first ? k : _all - 1 - k);
		}
	}
	void order ()
	{
		const int what = choice (NoteOrder), way = choice (NoteOrderVariation), octaves = choice (OctaveRange);
		/* by height */
		int sorted[32];
		for (int i = 0; i < _n; ++i) {
			int k = i;
			while (what != AsPlayed && k > 0 && _pool[sorted[k - 1]][1] > _pool[i][1]) {
				sorted[k] = sorted[k - 1];
				--k;
			}
			sorted[k] = i;
		}
		_all = 0;
		for (int o = 0; o < octaves && _n > 0; ++o) {
			for (int i = 0; i < _n; ++i) {
				/* an inversion begins one note higher, and those below go up */
				const int k = choice (OctavingMode) == 1 ? i + o : i + _n * o;
				_list[_all][0] = sorted[k % _n];
				_list[_all][1] = k / _n * 12;
				++_all;
			}
		}
		_length = 0;
		if (_all == 0) {
			return;
		}
		if (what == UpDown) {
			if (way == 4 && _all > 2) {
				for (int i = 0; i < _all - 2; ++i) {
					push (i);
					push (i + 1);
					push (i + 2);
				}
			} else if (way == 2) {
				there (true);
				there (false);
			} else {
				there (way != 3);
				back (way != 3);
			}
		} else if (what == OutsideIn) {
			inwards (way != 2);
			if (way >= 3) {
				/* outwards: the same from the end */
				const int n = _length;
				for (int i = 0; way == 3 && i < n / 2; ++i) {
					const int k          = _order[i];
					_order[i]         = _order[n - 1 - i];
					_order[n - 1 - i] = k;
				}
				for (int i = n - 2; way == 4 && i > 0; --i) {
					push (_order[i]);
				}
			}
		} else if (what == AsPlayed) {
			if (way == 3) {
				for (int i = 0; i < 2 * _all; ++i) {
					push (i / 2);
				}
			} else {
				there (way != 2);
				if (way == 4) {
					back (true);
				}
			}
		} else {
			/* up, down and random */
			const bool up = what != Down;
			for (int i = 0; i < _all; ++i) {
				const int k = up ? i : _all - 1 - i;
				if (what == Random || way == 1) {
					push (k);
				} else if (way == 2) {
					push (k);
					if (i + 2 < _all) {
						push (up ? k + 2 : k - 2);
					}
				} else if (way == 3) {
					push (k);
					push (k);
				} else if (i > 0 || _all == 1) {
					push (up ? 0 : _all - 1);
					if (_all > 1) {
						push (k);
					}
				}
			}
		}
	}
	/** the note of this step, a place in _list */
	int next ()
	{
		if (choice (NoteOrder) != Random) {
			return _order[_count % _length];
		}
		const int way = choice (NoteOrderVariation);
		int       k   = _dice.upto (_all);
		if (way == 2 && k == _last) {
			k = (k + 1) % _all;
		} else if (way == 3) {
			/* each one once, in another order each time */
			const int i = _count % _all;
			if (i == 0) {
				for (int j = 0; j < _all; ++j) {
					_bag[j] = j;
				}
			}
			const int j = i + _dice.upto (_all - i), x = _bag[j];
			_bag[j] = _bag[i];
			_bag[i] = x;
			k       = x < _all ? x : 0;
		} else if (way == 4 && _count == 0) {
			k = 0;
		}
		_last = k;
		return k;
	}

	/* ---- the steps ---- */

	/** @param height of this step of the Grid, 0 in Live
	 * @param length in quarter notes
	 * @param where in the cycle, 0 to 1 */
	void sound (int i, double height, double length, double where)
	{
		const int    n = _list[i][0], channel = _pool[n][0];
		const double r = setting (Range) / 100, played = _pool[n][2], base = setting (Base);
		double       v = height > 0 ? height * (1 - r + r * played / 127) : base + (played - base) * r;
		if (choice (VelocityAlteration) == 0) {
			v *= 1 - setting (VelocityRandomness) / 100 * _dice.next ();
		} else {
			const double c = setting (Crescendo) / 100;
			v *= c > 0 ? 1 - c * (1 - where) : 1 + c * where;
		}
		const int key = snap (_pool[n][1] + _list[i][1] + _shift, choice (Key), scale (choice (ScaleType)));
		if (key < 0 || key > 127) {
			return;
		}
		length *= setting (Length) / 100 * (1 - setting (LengthRandom) / 100 * _dice.next ());
		note_on (channel, key, int (hi (1, seven (v))));
		later (samples (length), channel, key, 0);
	}
	/** @param even, odd how long the steps are
	 * @param is_odd which one this is */
	void fire (double even, double odd, bool is_odd)
	{
		if (setting (Silence) > .5 || _silent_key || (_latched && choice (LatchMode) == GatedTranspose && _down == 0 && _gates == 0)) {
			return;
		}
		/* the ties do not go over the end of the Grid */
		const int  steps = choice (GridLength);
		const bool grid  = on (GridControl);
		int        cycle = choice (CycleLength);
		cycle            = cycle == 0 ? steps : cycle > 32 ? _length : cycle;
		double height = 0, length = is_odd ? odd : even;
		bool   chord = false;
		if (grid) {
			const int  g    = _grid % steps;
			const bool tied = g > 0 && on (Tie1 + g - 1) && p (Step1 + g - 1) >= .5;
			++_grid;
			if (g == 0 && choice (CycleLength) == 0) {
				_count = 0;
			}
			height = p (Step1 + g);
			if (tied || height < .5) {
				/* the note before goes on, or there is nothing */
				return;
			}
			chord = on (Chord1 + g);
			for (int k = g; k < steps - 1 && on (Tie1 + k) && p (Step1 + k) >= .5; ++k) {
				is_odd = !is_odd;
				length += is_odd ? odd : even;
			}
		}
		if (_count >= cycle) {
			_count = 0;
		}
		const double where = cycle > 1 ? _count / (cycle - 1.) : 1;
		if (chord) {
			for (int i = 0; i < _n; ++i) {
				sound (i, height, length, where);
			}
		} else {
			sound (next (), height, length, where);
		}
		_meter[MeterStep] = grid ? (_grid - 1) % steps + 1 : _count + 1;
		++_count;
	}
	/** the song begins: the steps go with it */
	void roll () { _waits = true; }

	void tick ()
	{
		if (_n == 0 || _all == 0 || !plays ()) {
			_waits = true;
			return;
		}
		const double d = beats (Whole + choice (Rate)) * (on (DoubleRate) ? .5 : 1) * (on (HalveRate) ? 2 : 1), a_sample = _bpm / 60 / _rate;
		if (_waits) {
			_origin = _rolls && choice (InputSnap) == 1 ? 0 : _beat;
		} else if (_beat < _seen && _seen - _beat < .02) {
			/* the host has put the count right: this has been played */
			return;
		}
		_seen = _beat;
		/* in pairs: with swing the second one comes later */
		const double t = _beat - _origin + a_sample / 2, pair = floor (t / (2 * d)), even = 2 * d * p (Swing) / 100;
		const bool   is_odd = t - pair * 2 * d >= even;
		const double n = 2 * pair + (is_odd ? 1 : 0), late = t - pair * 2 * d - (is_odd ? even : 0);
		if (!_waits && n == _at) {
			return;
		}
		/* A note that comes a bit after its step still plays in it. And if the song
		 * jumps to the middle of a step, the next one is waited for */
		const double most = lo (d / 4, _waits ? .015 * _bpm / 60 : .02);
		_waits            = false;
		_at               = n;
		if (late <= most) {
			fire (even, 2 * d - even, is_odd);
		}
	}
};

void
add_arpeggiator (std::vector<Kind>& l)
{
	l.push_back (kind<Arpeggiator> ());
}

} // namespace OpenLogicMidi
