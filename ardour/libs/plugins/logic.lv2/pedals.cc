/*
 * OpenLogic - Pedalboard, and the list of its pedals. Each one is an effect too
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include "pedals_time.h"
#include "pedals_tone.h"

namespace OpenLogic {

/** a pedal as the board sees it: three of its controls, -1 for none. Those that
 * follow the tempo have Sync as their first control, and their rate at a */
struct Stomp {
	Effect* (*make) ();
	double (*limit) (int, int);
	int  controls;
	bool tempo;
	int  a;
	int  b;
	int  c;
	/** b is a rate too */
	bool two;
};

template <class T> Stomp
stomp (int a, int b, int c, bool two = false)
{
	const Stomp s = { &make_effect<T>, &T::limit_of, T::Controls, T::HasTempo != 0, a, b, c, two };
	return s;
}

/** in the order of the menu of the board. The names of the three controls are in
 * gtk2_ardour/logic_effects.cc */
static std::vector<Stomp> const&
stomps ()
{
	static std::vector<Stomp> l;
	if (l.empty ()) {
		l.push_back (stomp<BlueEcho> (BlueEcho::Time, BlueEcho::Repeats, BlueEcho::Mix));
		l.push_back (stomp<SpringBox> (SpringBox::Tone, SpringBox::Mix, -1));
		l.push_back (stomp<TieDyeDelay> (TieDyeDelay::Time, TieDyeDelay::Feedback, TieDyeDelay::Mix));
		l.push_back (stomp<TruTapeDelay> (TruTapeDelay::Time, TruTapeDelay::Feedback, TruTapeDelay::Mix));
		l.push_back (stomp<CandyFuzz> (CandyFuzz::Drive, CandyFuzz::Level, -1));
		l.push_back (stomp<DoubleDragon> (DoubleDragon::Drive, DoubleDragon::Tone, DoubleDragon::Level));
		l.push_back (stomp<FuzzMachine> (FuzzMachine::Fuzz, FuzzMachine::Tone, FuzzMachine::Level));
		l.push_back (stomp<Grinder> (Grinder::Grind, Grinder::Filter, Grinder::Level));
		l.push_back (stomp<Grit> (Grit::Distortion, Grit::Filter, Grit::Volume));
		l.push_back (stomp<HappyFaceFuzz> (HappyFaceFuzz::Fuzz, HappyFaceFuzz::Volume, -1));
		l.push_back (stomp<HiDrive> (HiDrive::Level, -1, -1));
		l.push_back (stomp<MonsterFuzz> (MonsterFuzz::Roar, MonsterFuzz::Tone, MonsterFuzz::Level));
		l.push_back (stomp<Octafuzz> (Octafuzz::Fuzz, Octafuzz::Tone, Octafuzz::Level));
		l.push_back (stomp<RawkDistortion> (RawkDistortion::Crunch, RawkDistortion::Tone, RawkDistortion::Level));
		l.push_back (stomp<TubeBurner> (TubeBurner::Drive, TubeBurner::Tone, TubeBurner::Output));
		l.push_back (stomp<VintageDrive> (VintageDrive::Drive, VintageDrive::Tone, VintageDrive::Level));
		l.push_back (stomp<SquashCompressor> (SquashCompressor::Sustain, SquashCompressor::Level, -1));
		l.push_back (stomp<AutoFunk> (AutoFunk::Cutoff, AutoFunk::Sensitivity, -1));
		l.push_back (stomp<ClassicWah> (ClassicWah::PedalPosition, -1, -1));
		l.push_back (stomp<GraphicEq> (GraphicEq::F02KHz, GraphicEq::F08KHz, GraphicEq::F32KHz));
		l.push_back (stomp<ModernWah> (ModernWah::PedalPosition, ModernWah::Q, -1));
		l.push_back (stomp<FlangeFactory> (FlangeFactory::Rate, FlangeFactory::Depth, FlangeFactory::Mix));
		l.push_back (stomp<HeavenlyChorus> (HeavenlyChorus::Rate, HeavenlyChorus::Depth, HeavenlyChorus::Density));
		l.push_back (stomp<PhaseTripper> (PhaseTripper::Rate, PhaseTripper::Depth, PhaseTripper::Feedback));
		l.push_back (stomp<Phaze2> (Phaze2::Phaser1Rate, Phaze2::Phaser2Rate, Phaze2::OutputMix, true));
		l.push_back (stomp<RetroChorus> (RetroChorus::Rate, RetroChorus::Depth, -1));
		l.push_back (stomp<RoboFlanger> (RoboFlanger::Rate, RoboFlanger::Depth, RoboFlanger::Feedback));
		l.push_back (stomp<RoswellRinger> (RoswellRinger::FreqCoarse, RoswellRinger::Feedback, RoswellRinger::Mix));
		l.push_back (stomp<RotoPhase> (RotoPhase::Rate, RotoPhase::Intensity, -1));
		l.push_back (stomp<SpinBox> (SpinBox::FastRate, SpinBox::Drive, SpinBox::Response));
		l.push_back (stomp<TheVibe> (TheVibe::Rate, TheVibe::Depth, -1));
		l.push_back (stomp<TotalTremolo> (TotalTremolo::Rate, TotalTremolo::Depth, TotalTremolo::Volume));
		l.push_back (stomp<TremOTone> (TremOTone::Rate, TremOTone::Depth, TremOTone::Level));
		l.push_back (stomp<DrOctave> (DrOctave::Octave1, DrOctave::Octave2, DrOctave::Direct));
		l.push_back (stomp<Wham> (Wham::PedalPosition, Wham::Mix, -1));
	}
	return l;
}

/* ---- Pedalboard ---- */

/** Eight places for pedals, one after the other, on two buses side by side.
 * There is one pedal of each kind, made before the sound begins: a second one
 * of the same kind does nothing */
struct Pedalboard : Effect, PedalboardPorts {
	enum { Places = 8, Next = Pedal2 - Pedal1 };

	std::vector<Effect*> _pedal;
	/** 0 for none */
	int                  _want[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
	int                  _now[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
	double               _in[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
	double               _both = 0;

	~Pedalboard ()
	{
		for (size_t i = 0; i < _pedal.size (); ++i) {
			delete _pedal[i];
		}
	}
	void start ()
	{
		for (size_t i = 0; i < stomps ().size (); ++i) {
			Stomp const& m = stomps ()[i];
			Effect*      e = m.make ();
			_pedal.push_back (e);
			e->_rate = _rate;
			e->_mono = _mono;
			e->_p.assign (m.controls, 0);
			for (int k = 0; k < m.controls; ++k) {
				e->_p[k] = m.limit (k, 3);
			}
			e->_raw = e->_p;
			e->start ();
			e->set ();
		}
	}
	/** a control of a pedal, by a knob from -100 to 100: in the middle it is
	 * where the pedal has it at first */
	void turn (Effect* e, Stomp const& m, int control, double knob)
	{
		if (control < 0) {
			return;
		}
		const double first = m.limit (control, 3), to = m.limit (control, knob < 0 ? 0 : 1), k = fabs (knob) / 100;
		e->_p[control]   = m.limit (control, 2) > 0 ? first * pow (to / first, k) : blend (first, to, k);
		e->_raw[control] = e->_p[control];
	}
	void set ()
	{
		for (int i = 0; i < Places; ++i) {
			const int o = i * Next;
			_want[i] = on (On1 + o) ? choice (Pedal1 + o) : 0;
			for (int k = 0; k < i; ++k) {
				if (_want[k] == _want[i]) {
					_want[i] = 0;
				}
			}
			if (_want[i] == 0) {
				continue;
			}
			Stomp const& m = stomps ()[_want[i] - 1];
			Effect*      e = _pedal[_want[i] - 1];
			turn (e, m, m.a, p (KnobA1 + o));
			turn (e, m, m.b, p (KnobB1 + o));
			turn (e, m, m.c, p (KnobC1 + o));
			if (m.tempo) {
				/* once its rate is touched, it leaves the tempo. Phaze 2 has two */
				const bool same = fabs (p (KnobA1 + o)) < .5 && (!m.two || fabs (p (KnobB1 + o)) < .5);
				e->_raw[0] = same ? m.limit (0, 3) : 0;
			}
			e->set ();
		}
	}
	void run (Frame& s)
	{
		Frame a = Frame (s.l, s.r), b = Frame (s.l, s.r);
		bool  one = false, two = false;
		for (int i = 0; i < Places; ++i) {
			if (_now[i] != _want[i]) {
				/* the old one goes, then the new one comes */
				_in[i] -= 1 / ms (10);
				if (_in[i] <= 0) {
					_in[i]  = 0;
					_now[i] = _want[i];
				}
			} else {
				_in[i] = lo (1, _in[i] + 1 / ms (10));
			}
			if (_now[i] == 0) {
				continue;
			}
			Effect* e = _pedal[_now[i] - 1];
			e->_bpm  = _bpm;
			e->_beat = _beat;
			if (choice (Bus1 + i * Next)) {
				two     = true;
				Frame y = Frame (b.l, b.r);
				e->run (y);
				b.l = blend (b.l, y.l, _in[i]);
				b.r = blend (b.r, y.r, _in[i]);
			} else {
				one     = true;
				Frame y = Frame (a.l, a.r);
				e->run (y);
				a.l = blend (a.l, y.l, _in[i]);
				a.r = blend (a.r, y.r, _in[i]);
			}
		}
		/* a bus without pedals is not there */
		const double to = two ? (one ? .5 + p (MixerAB) / 200 : 1) : 0, g = from_db (p (Output));
		_both += pole (ms (8)) * (to - _both);
		s.l = blend (a.l, b.l, _both) * g;
		s.r = blend (a.r, b.r, _both) * g;
	}
};

void
add_pedals (std::vector<Kind>& l)
{
	l.push_back (kind<AutoFunk> ());
	l.push_back (kind<BlueEcho> ());
	l.push_back (kind<CandyFuzz> ());
	l.push_back (kind<ClassicWah> ());
	l.push_back (kind<DoubleDragon> ());
	l.push_back (kind<DrOctave> ());
	l.push_back (kind<FlangeFactory> ());
	l.push_back (kind<FuzzMachine> ());
	l.push_back (kind<GraphicEq> ());
	l.push_back (kind<Grinder> ());
	l.push_back (kind<Grit> ());
	l.push_back (kind<HappyFaceFuzz> ());
	l.push_back (kind<HeavenlyChorus> ());
	l.push_back (kind<HiDrive> ());
	l.push_back (kind<ModernWah> ());
	l.push_back (kind<MonsterFuzz> ());
	l.push_back (kind<Octafuzz> ());
	l.push_back (kind<Pedalboard> ());
	l.push_back (kind<PhaseTripper> ());
	l.push_back (kind<Phaze2> ());
	l.push_back (kind<RawkDistortion> ());
	l.push_back (kind<RetroChorus> ());
	l.push_back (kind<RoboFlanger> ());
	l.push_back (kind<RoswellRinger> ());
	l.push_back (kind<RotoPhase> ());
	l.push_back (kind<SpinBox> ());
	l.push_back (kind<SpringBox> ());
	l.push_back (kind<SquashCompressor> ());
	l.push_back (kind<TheVibe> ());
	l.push_back (kind<TieDyeDelay> ());
	l.push_back (kind<TotalTremolo> ());
	l.push_back (kind<TremOTone> ());
	l.push_back (kind<TruTapeDelay> ());
	l.push_back (kind<TubeBurner> ());
	l.push_back (kind<VintageDrive> ());
	l.push_back (kind<Wham> ());
}

} // namespace OpenLogic
