/*
 * OpenLogic - Chord Trigger: one key plays a chord
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "ports.h"
#include "midi.h"

namespace OpenLogicMidi {

/** Learn: the first key is the one that will play the chord, the next ones are
 * its notes. Single has one chord, that goes up and down with the key; in Multi
 * each key has its own */
struct ChordTrigger : Effect, ChordTriggerPorts {
	enum { Notes = 12, Row = 13, Rows = 129 };

	/** For each key, and in the last row for Single: how many notes, and each one
	 * + 128: -128 to 127 semitones from the key. No notes: there is no chord */
	std::vector<float> _chords;
	/** what each key plays now: how many, and the keys */
	int                _plays[16][128][13];
	/** learns; by a key instead of the control */
	bool               _learns = false;
	bool               _remote = false;
	int                _trigger = -1;
	int                _was[3] = { 0, 0, 0 };
	bool               _knows = false;

	std::vector<float>* memory () { return &_chords; }

	void start ()
	{
		_chords.assign (Row * Rows, 0);
		_knows  = false;
		_remote = false;
		_learns = false;
		forget ();
	}
	void forget ()
	{
		for (int c = 0; c < 16; ++c) {
			for (int k = 0; k < 128; ++k) {
				_plays[c][k][0] = 0;
			}
		}
	}
	int row (int key) const { return Row * (choice (Mode) == 1 ? key : 128); }
	void clear_all ()
	{
		for (int i = 0; i < Rows; ++i) {
			_chords[i * Row] = 0;
		}
	}
	void learn ()
	{
		const bool now = on (Learn) != _remote;
		if (now != _learns) {
			_learns  = now;
			_trigger = -1;
		}
		_meter[MeterLearning]   = _learns ? 1 : 0;
		_meter[MeterTriggerKey] = _trigger < 0 ? 0 : _trigger;
	}
	void set ()
	{
		const int now[] = { on (Learn) ? 1 : 0, on (Clear) ? 1 : 0, on (ClearAll) ? 1 : 0 };
		/* a song that was saved with one of them on clears nothing */
		if (_knows && now[1] > _was[1] && choice (Mode) == 0) {
			_chords[row (0)] = 0;
		}
		if (_knows && now[2] > _was[2]) {
			clear_all ();
		}
		if (_knows && now[0] != _was[0]) {
			_remote = false;
		}
		for (int i = 0; i < 3; ++i) {
			_was[i] = now[i];
		}
		_knows = true;
		learn ();
	}
	/** one more note of the chord that is being learnt, or one less */
	void teach (int key)
	{
		if (_trigger < 0) {
			_trigger               = key;
			_chords[row (_trigger)] = 0;
			return;
		}
		const int   r = row (_trigger), n = int (clamp (_chords[r], 0, Notes));
		const float v = float (key - _trigger + 128);
		for (int i = 1; i <= n; ++i) {
			if (_chords[r + i] == v) {
				for (int k = i; k < n; ++k) {
					_chords[r + k] = _chords[r + k + 1];
				}
				_chords[r] = float (n - 1);
				return;
			}
		}
		if (n < Notes) {
			_chords[r + n + 1] = v;
			_chords[r]         = float (n + 1);
		}
	}
	void note (int channel, int key, int velocity)
	{
		if (choice (LearnRemote) > 0 && key == choice (LearnRemote)) {
			_remote = !_remote;
			learn ();
			return;
		}
		if (_learns) {
			teach (key);
			learn ();
			play (channel, key, key, velocity);
			return;
		}
		const bool ours = key >= p (RangeLow) && key <= p (RangeHigh);
		if (ours && on (Clear) && choice (Mode) == 1) {
			_chords[row (key)] = 0;
		}
		const int r = row (key), n = ours ? int (_chords[r]) : 0;
		if (n < 1) {
			play (channel, key, key, velocity);
			return;
		}
		silence (channel, key, 64);
		int m = 0;
		for (int i = 1; i <= n && i <= Notes; ++i) {
			const int k = key + int (_chords[r + i]) - 128 + choice (ChordTranspose);
			if (k >= 0 && k < 128) {
				++m;
				_plays[channel][key][m] = k;
				note_on (channel, k, velocity);
			}
		}
		_plays[channel][key][0] = m;
	}
	void silence (int channel, int key, int velocity)
	{
		for (int i = 1; i <= _plays[channel][key][0]; ++i) {
			note_off (channel, _plays[channel][key][i], velocity);
		}
		_plays[channel][key][0] = 0;
	}
	void end (int channel, int key, int velocity)
	{
		silence (channel, key, velocity);
		finish (channel, key, velocity);
	}
};

void
add_chords (std::vector<Kind>& l)
{
	l.push_back (kind<ChordTrigger> ());
}

} // namespace OpenLogicMidi
