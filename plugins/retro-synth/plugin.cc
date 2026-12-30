/*
 * OpenLogic - Retro Synth: its controls and its window
 *
 * The places are those of Retro Synth in Logic Pro 13 at 100 %.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <memory>

#include "../comun/panel.h"
#include "engine.h"

namespace OL {

/* ---- controls ---- */

static std::string
wave_name (double v, char const* first)
{
	if (v < .5) {
		return first;
	}
	if (v < 1.5) {
		return "Sawtooth";
	}
	char s[24];
	snprintf (s, sizeof (s), "PW %.1f %%", 50 - (v - 2) / 2);
	return s;
}
static std::string noise_first (double v) { return wave_name (v, "Noise"); }
static std::string triangle_first (double v) { return wave_name (v, "Triangle"); }

static std::string
part_name (double v)
{
	char s[24];
	snprintf (s, sizeof (s), "%.2f", v);
	return s;
}

static char const* const notes  = "32 bars|16 bars|8 bars|4 bars|2 bars|1/1|1/2|1/4|1/4 T|1/8|1/8 T|1/16|1/16 T|1/32";
static char const* const hands  = "Mod Wheel|Aftertouch|Mod Wheel + Aftertouch";
static char const* const goals  = "Filter Cutoff|Wave Shape|LFO Rate|Vibrato Rate";
static char const* const shapes = "Saw Down|Saw Up|Triangle|Square|Square Up";

/* these two are of the window, and not of the sound */
enum { Page = RS::n_params, Vibrates, n_controls };

static Param const params[n_controls] = {
	{ "Oscillator Type", "", 0, 3, 0, 1, 3, "Analog|Sync|Table|FM", 0 },
	{ "Oscillator Mix", "", 0, 1, .5, 1, 0, 0, 2, part_name },
	{ "Sine Level", "", 0, 1, .02, 1, 0, 0, 2, part_name },
	{ "Oscillator Shape by LFO/Env", "", -1, 1, -.012, 1, 0, 0, 2, part_name },
	{ "Vibrato Depth", "semi", 0, 12, .62, 2.3, 0, 0, 2 },
	{ "Oscillator 1 Waveform", "", 0, 102, 1, 1, 102, 0, 0, noise_first },
	{ "Oscillator 2 Waveform", "", 0, 102, 1, 1, 102, 0, 0, triangle_first },
	{ "Oscillator 2 Semitone", "s", -24, 24, 0, 1, 48, 0, 0 },
	{ "Oscillator 2 Detune", "c", -50, 50, 0, 1, 100, 0, 0 },
	{ "Sync Osc 1 Waveform", "", 0, 102, 1, 1, 102, 0, 0, triangle_first },
	{ "Sync Osc 2 Waveform", "", 0, 1, 0, 1, 1, "Sawtooth|Square", 0 },
	{ "Oscillator 2 Sync", "", 0, 1, .5, 1, 0, 0, 2, part_name },
	{ "Table", "", 0, RS::n_tables - 1, 0, 1, RS::n_tables - 1, RS::table_names, 0 },
	{ "Table Osc 1 Shape", "", 0, 1, 0, 1, 0, 0, 2, part_name },
	{ "Table Osc 2 Shape", "", 0, 1, 0, 1, 0, 0, 2, part_name },
	{ "Table Env/LFO Target", "", 0, 1, 0, 1, 1, "Shape|Formant", 0 },
	{ "Table Osc 2 Semitone", "s", -24, 24, 0, 1, 48, 0, 0 },
	{ "Table Osc 2 Detune", "c", -50, 50, 0, 1, 100, 0, 0 },
	{ "FM Intensity", "", 0, 1, .5, 1, 0, 0, 2, part_name },
	{ "FM Harmonic", "", 0, 1, .5, 1, 0, 0, 2, part_name },
	{ "FM Inharmonic", "", 0, 1, .5, 1, 0, 0, 2, part_name },
	{ "FM Shape", "", 0, 1, .5, 1, 0, 0, 2, part_name },
	{ "FM Env/LFO Target", "", 0, 2, 0, 1, 2, "FM|FM+Harmonic|Harmonic", 0 },
	{ "Glide/Autobend", "", 0, 1, 0, 1, 1, "Off|On", 0 },
	{ "Glide/AB Type", "", 0, 1, 0, 1, 1, "Glide|Autobend", 0 },
	{ "Glide/AB Mode", "", 0, 4, 2, 1, 4, "Osc1+Sine|Osc2|All Osc|Opposed|Osc+Filter", 0 },
	{ "Glide/AB Time", "ms", 0, 5000, 10, 4.1, 0, 0, 1 },
	{ "Filter State", "", 0, 1, 1, 1, 1, "Bypass|Active", 0 },
	{ "Filter Type", "", 0, 17, 5, 1, 17, "LP 6dB Lush|LP 12dB Creamy|LP 12dB Sharp|LP 12dB Gritty|LP 18dB Lush|LP 24dB Lush|LP 24dB Lush (Fat)|LP 24dB Edgy|BP 6dB Creamy|BP 6dB Sharp|BP 6dB Gritty|BP 12dB Edgy|HP 6dB Sharp|HP 12dB Creamy|HP 12dB Gritty|HP 24dB Edgy|BR 6dB Creamy|Peak Creamy", 0 },
	{ "Cutoff", "", 0, 1, .484, 1, 0, 0, 3, part_name },
	{ "Resonance", "", 0, 1, 0, 1, 0, 0, 2, part_name },
	{ "Filter Keyscale", "", 0, 1, .66, 1, 0, 0, 1, part_name },
	{ "Cutoff by LFO", "", 0, 1, 0, 1, 0, 0, 2, part_name },
	{ "Cutoff by Env", "", -1, 1, .5, 1, 0, 0, 2, part_name },
	{ "Filter FM/Drive", "", -1, 1, 0, 1, 0, 0, 2, part_name },
	{ "Effect State", "", 0, 1, 0, 1, 1, "Bypass|Active", 0 },
	{ "Effect Type", "", 0, 1, 1, 1, 1, "Chorus|Flanger", 0 },
	{ "Chorus Intensity", "", 0, 1, .75, 1, 0, 0, 2, part_name },
	{ "Chorus Rate", "Hz", .05, 20, .2, 4, 0, 0, 2 },
	{ "Flanger Intensity", "", 0, 1, .5, 1, 0, 0, 2, part_name },
	{ "Flanger Rate", "Hz", .05, 20, .05, 4, 0, 0, 2 },
	{ "LFO Waveform", "", 0, 4, 2, 1, 4, shapes, 0 },
	{ "LFO Sync", "", 0, 1, 0, 1, 1, "Off|On", 0 },
	{ "LFO Rate", "Hz", .1, 100, 6.4, 3.2, 0, 0, 2 },
	{ "LFO Rate (Sync)", "", 0, 13, 7, 1, 13, notes, 0 },
	{ "LFO Via Amount", "", 0, 1, .94, 1, 0, 0, 2, part_name },
	{ "LFO Via Source", "", 0, 2, 0, 1, 2, hands, 0 },
	{ "Vibrato Waveform", "", 0, 4, 2, 1, 4, shapes, 0 },
	{ "Vibrato Sync", "", 0, 1, 1, 1, 1, "Off|On", 0 },
	{ "Vibrato Rate", "Hz", .1, 100, 6.4, 3.2, 0, 0, 2 },
	{ "Vibrato Rate (Sync)", "", 0, 13, 11, 1, 13, notes, 0 },
	{ "Vibrato Via Amount", "", 0, 1, 1, 1, 0, 0, 2, part_name },
	{ "Vibrato Via Source", "", 0, 2, 0, 1, 2, hands, 0 },
	{ "Filter Env Attack", "ms", 0, 10000, .4, 4.1, 0, 0, 1 },
	{ "Filter Env Decay", "ms", 0, 10000, 520, 4.1, 0, 0, 1 },
	{ "Filter Env Sustain", "", 0, 1, .76, 1, 0, 0, 2, part_name },
	{ "Filter Env Release", "ms", 0, 10000, 270, 4.1, 0, 0, 1 },
	{ "Filter Env Velocity", "", 0, 1, .71, 1, 0, 0, 2, part_name },
	{ "Amp Env Attack", "ms", 0, 10000, .4, 4.1, 0, 0, 1 },
	{ "Amp Env Decay", "ms", 0, 10000, 520, 4.1, 0, 0, 1 },
	{ "Amp Env Sustain", "", 0, 1, .76, 1, 0, 0, 2, part_name },
	{ "Amp Env Release", "ms", 0, 10000, 38, 4.1, 0, 0, 1 },
	{ "Amp Env Velocity", "", 0, 1, .51, 1, 0, 0, 2, part_name },
	{ "Output Volume", "dB", -60, 6, -6.5, .5, 0, 0, 1 },
	{ "Polyphony", "", 1, 16, 16, 1, 15, 0, 0 },
	{ "Unison", "", 0, 3, 1, 1, 3, "Off|2 Voices|4 Voices|8 Voices", 0 },
	{ "Transpose", "", -2, 2, 0, 1, 4, "-2 Oct|-1 Oct|None|+1 Oct|+2 Oct", 0 },
	{ "Tune", "c", -50, 50, 0, 1, 100, 0, 0 },
	{ "Pitch Bend Range", "s", 0, 24, 2, 1, 24, 0, 0 },
	{ "Stereo Spread", "", 0, 1, 1, 1, 0, 0, 2, part_name },
	{ "Voice Detune", "", 0, 1, .22, 1, 0, 0, 2, part_name },
	{ "Velocity To", "", 0, 3, 1, 1, 3, goals, 0 },
	{ "Velocity Mod Amount", "", -1, 1, .02, 1, 0, 0, 2, part_name },
	{ "Mod Wheel To", "", 0, 3, 0, 1, 3, goals, 0 },
	{ "Mod Wheel Mod Amount", "", -1, 1, .13, 1, 0, 0, 2, part_name },
	{ "Aftertouch To", "", 0, 3, 0, 1, 3, goals, 0 },
	{ "Aftertouch Mod Amount", "", -1, 1, .28, 1, 0, 0, 2, part_name },
	{ "Window: Settings", "", 0, 1, 0, 1, 1, "Off|On", 0 },
	{ "Window: Vibrato", "", 0, 1, 0, 1, 1, "Off|On", 0 },
};

static const int W = 1024, H = 664; ///< of the window at 100 %

About const&
about ()
{
	static const About a = { "Retro Synth", "0.1.0", { 0x4F4C5253, 0x00000001, 0x6A19C7D2, 0xB8450E93 }, params, n_controls, (double) W, (double) H, 1 };
	return a;
}

class RsSound : public Sound
{
public:
	RsSound (double rate) : _e (rate) {}
	void set_params (double const* p) { _e.set_params (p); }
	void note_on (int k, double v) { _e.note_on (k, v); }
	void note_off (int k) { _e.note_off (k); }
	void bend (double v) { _e.bend (v); }
	void wheel (double v) { _e.wheel (v); }
	void touch (double v) { _e.touch (v); }
	void pedal (bool yn) { _e.pedal (yn); }
	void tempo (double v) { _e.tempo (v); }
	void silence () { _e.silence (); }
	void run (float* l, float* r, uint32_t n) { _e.run (l, r, n); }

private:
	RS::Engine _e;
};

std::unique_ptr<Sound>
make_sound (double rate)
{
	return std::unique_ptr<Sound> (new RsSound (rate));
}

/* ---- where things are ---- */

typedef bool (*When) (double const*);

static int  engine (double const* v) { return (int) (v[RS::Type] + .5); }
static bool analog (double const* v) { return engine (v) == RS::Analog; }
static bool sync_ (double const* v) { return engine (v) == RS::Sync; }
static bool table (double const* v) { return engine (v) == RS::Wavetable; }
static bool fm (double const* v) { return engine (v) == RS::Fm; }
static bool not_fm (double const* v) { return !fm (v); }
static bool chorus (double const* v) { return v[RS::EffectType] < .5; }
static bool flanger (double const* v) { return !chorus (v); }
static bool settings (double const* v) { return v[Page] > .5; }
static bool sound (double const* v) { return !settings (v); }
static bool lfo (double const* v) { return sound (v) && v[Vibrates] < .5; }
static bool vibrato (double const* v) { return sound (v) && v[Vibrates] > .5; }
static bool lfo_free (double const* v) { return lfo (v) && v[RS::LfoSync] < .5; }
static bool lfo_tied (double const* v) { return lfo (v) && v[RS::LfoSync] > .5; }
static bool vib_free (double const* v) { return vibrato (v) && v[RS::VibratoSync] < .5; }
static bool vib_tied (double const* v) { return vibrato (v) && v[RS::VibratoSync] > .5; }

struct Dial {
	double      x, y, r;
	int         param;
	When        when;
	char const *a, *b; ///< its name, in one or two lines
};
static Dial const dials[] = {
	{ 97, 150, 37, RS::Wave1, analog, "Shape 1", 0 },
	{ 97, 275, 37, RS::Wave2, analog, "Shape 2", 0 },
	{ 97, 150, 37, RS::SyncWave1, sync_, "Shape 1", 0 },
	{ 97, 275, 37, RS::SyncWave2, sync_, "Shape 2", 0 },
	{ 97, 143, 37, RS::Table1, table, "Shape 1", 0 },
	{ 97, 282, 37, RS::Table2, table, 0, 0 },
	{ 222, 158, 29, RS::ShapeMod, not_fm, "Shape", "Modulation" },
	{ 315, 158, 29, RS::VibratoDepth, not_fm, 0, "Vibrato" },
	{ 222, 280, 29, RS::Semitones, analog, 0, "Semitones" },
	{ 315, 280, 29, RS::Cents, analog, 0, "Cents" },
	{ 268, 280, 29, RS::SyncAmount, sync_, 0, "Sync" },
	{ 222, 280, 29, RS::TableSemitones, table, 0, "Semitones" },
	{ 315, 280, 29, RS::TableCents, table, 0, "Cents" },
	{ 75, 151, 29, RS::VibratoDepth, fm, 0, "Vibrato" },
	{ 75, 256, 29, RS::ShapeMod, fm, 0, "Modulation" },
	{ 510, 280, 29, RS::FilterFm, 0, 0, "Filter FM" },
	{ 598, 280, 29, RS::FilterLfo, 0, 0, "LFO" },
	{ 686, 280, 29, RS::FilterEnv, 0, 0, "Env" },
	{ 785, 150, 29, RS::Volume, 0, 0, "Volume" },
	{ 785, 280, 29, RS::SineLevel, 0, 0, "Sine Level" },
	{ 917, 150, 29, RS::ChorusMix, chorus, 0, "Mix" },
	{ 917, 280, 29, RS::ChorusRate, chorus, 0, "Rate" },
	{ 917, 150, 29, RS::FlangerMix, flanger, 0, "Mix" },
	{ 917, 280, 29, RS::FlangerRate, flanger, 0, "Rate" },
	{ 113, 507, 26, RS::GlideTime, sound, 0, "Time" },
};

/** what slides up and down */
struct Rail {
	double x, y0, y1;
	int    param;
	When   when;
	bool   down; ///< more of it is below
};
static Rail const rails[] = {
	{ 417, 140, 286, RS::Mix, not_fm, true },
	{ 157, 135, 264, RS::FmAmount, fm, false },
	{ 215, 135, 264, RS::FmHarmonic, fm, false },
	{ 297, 135, 264, RS::FmInharmonic, fm, false },
	{ 357, 135, 264, RS::FmShape, fm, false },
	{ 425, 135, 264, RS::Mix, fm, false },
	{ 712, 102, 200, RS::Key, 0, false },
	{ 447, 443, 553, RS::LfoVia, lfo, false },
	{ 447, 443, 553, RS::VibratoVia, vibrato, false },
	{ 712, 443, 553, RS::FilterVelocity, sound, false },
	{ 976, 443, 553, RS::AmpVelocity, sound, false },
};

/** a name or a number in a box: to choose, its halves; a number is dragged */
struct Box {
	double x, y, w, h; ///< from its middle
	int    param;
	When   when;
	bool   number;
};
static Box const boxes[] = {
	{ 617, 49, 216, 26, RS::FilterType, 0, false },
	{ 936, 49, 106, 26, RS::EffectType, 0, false },
	{ 132, 403, 126, 26, RS::GlideKind, sound, false },
	{ 145, 437, 98, 20, RS::GlideMode, sound, false },
	{ 414, 586, 90, 20, RS::LfoSource, lfo, false },
	{ 414, 586, 90, 20, RS::VibratoSource, vibrato, false },
	{ 97, 212, 128, 22, RS::Table, table, false },
	{ 222, 86, 76, 18, RS::TableTo, table, false },
	{ 155, 435, 76, 20, RS::Transpose, settings, false },
	{ 155, 480, 76, 20, RS::Tune, settings, true },
	{ 155, 525, 76, 20, RS::Bend, settings, true },
	{ 351, 435, 76, 20, RS::Polyphony, settings, true },
	{ 351, 480, 76, 20, RS::Detune, settings, true },
	{ 351, 525, 76, 20, RS::Spread, settings, true },
	{ 351, 570, 76, 20, RS::Unison, settings, false },
	{ 623, 435, 116, 20, RS::WheelTo, settings, false },
	{ 896, 435, 116, 20, RS::TouchTo, settings, false },
	{ 623, 525, 116, 20, RS::VelocityTo, settings, false },
};
struct Slide {
	double x, y;
	int    param;
};
static Slide const slides[] = { { 576, 476, RS::WheelAmount }, { 850, 476, RS::TouchAmount }, { 576, 566, RS::VelocityAmount } };

template<int N> static double after (double v, double) { return (int) (v + .5) >= N ? 0 : v + 1; }
template<int N> static double before (double v, double) { return (int) (v + .5) <= 0 ? N : v - 1; }
static double after_octave (double v, double) { return v >= 2 ? -2 : v + 1; }
static double before_octave (double v, double) { return v <= -2 ? 2 : v - 1; }
static double other (double v, double) { return v < .5; }

std::vector<Spot>
spots ()
{
	std::vector<Spot> l;
	const auto        add = [&] (Spot s, When when) { s.when = when; l.push_back (s); };
	const auto        press = [&] (double x, double y, double w, double h, int p, double worth, When when, double (*then) (double, double) = 0) {
		Spot s = { Spot::Choice, x, y, 0, p, w, h, worth };
		s.then = then;
		add (s, when);
	};
	for (int i = 0; i < 4; ++i) {
		press (34 + 106.6 * i, 36, 106, 26, RS::Type, i, 0);
	}
	press (473, 36, 31, 26, RS::FilterOn, 0, 0, other);
	press (846, 36, 33, 26, RS::EffectOn, 0, 0, other);
	press (33, 390, 32, 26, RS::GlideOn, 0, sound, other);
	press (204, 390, 128, 26, Vibrates, 0, sound);
	press (334, 390, 128, 26, Vibrates, 1, sound);
	press (906, 630, 92, 30, Page, 0, 0, other);
	for (int i = 0; i < 5; ++i) {
		press (213 + 42 * i, 432, 41, 20, RS::LfoWave, i, lfo);
		press (213 + 42 * i, 432, 41, 20, RS::VibratoWave, i, vibrato);
	}
	press (246, 570, 62, 34, RS::LfoSync, 0, lfo, other);
	press (246, 570, 62, 34, RS::VibratoSync, 0, vibrato, other);
	for (int i = 0; i < 3; ++i) {
		press (142 + 20 * i, 280, 20, 28, RS::FmTo, i, fm);
	}
	for (auto const& b : boxes) {
		if (b.number) {
			add ({ Spot::Fader, b.x - b.w / 2, b.y - b.h / 2, 160, b.param, b.w, b.h }, b.when);
			continue;
		}
		double (*less) (double, double) = 0;
		double (*more) (double, double) = 0;
		switch (params[b.param].steps) {
			case 1: less = before<1>, more = after<1>; break;
			case 2: less = before<2>, more = after<2>; break;
			case 3: less = before<3>, more = after<3>; break;
			case 5: less = before<5>, more = after<5>; break;
			case 17: less = before<17>, more = after<17>; break;
			default: less = before<4>, more = after<4>;
		}
		if (b.param == RS::Transpose) {
			less = before_octave;
			more = after_octave;
		}
		press (b.x - b.w / 2, b.y - b.h / 2, b.w / 2, b.h, b.param, 0, b.when, less);
		press (b.x, b.y - b.h / 2, b.w / 2, b.h, b.param, 0, b.when, more);
	}
	for (auto const& d : dials) {
		add ({ Spot::Knob, d.x, d.y, d.r + 6, d.param }, d.when);
	}
	for (auto const& r : rails) {
		add ({ Spot::Fader, r.x - 15, r.y0 - 12, r.down ? r.y0 - r.y1 : r.y1 - r.y0, r.param, 30, r.y1 - r.y0 + 24 }, r.when);
	}
	for (auto const& s : slides) {
		Spot f   = { Spot::Fader, s.x - 108, s.y - 16, 210, s.param, 216, 38 };
		f.across = true;
		add (f, settings);
	}
	struct { int param; When when; } const rates[] = { { RS::LfoRate, lfo_free }, { RS::LfoNote, lfo_tied }, { RS::VibratoRate, vib_free }, { RS::VibratoNote, vib_tied } };
	for (auto const& r : rates) {
		Spot f   = { Spot::Fader, 240, 538, 100, r.param, 180, 22 };
		f.across = true;
		add (f, r.when);
	}
	/* the screens: each quarter, one of the four; and the filter, two halves */
	for (int i = 0; i < 4; ++i) {
		add ({ Spot::Fader, 476 + (i & 1) * 107., 432 + (i > 1) * 64., 150, RS::FilterAttack + i, 107, 64 }, sound);
		add ({ Spot::Fader, 740 + (i & 1) * 107., 432 + (i > 1) * 64., 150, RS::AmpAttack + i, 107, 64 }, sound);
	}
	add ({ Spot::Fader, 476, 77, 150, RS::Cutoff, 107, 130 }, 0);
	add ({ Spot::Fader, 583, 77, 150, RS::Resonance, 107, 130 }, 0);
	return l;
}

/* ---- the panels ---- */

/** each engine is dressed in its own way, but Sync, that goes as Analog */
struct Dress {
	double plate[3];                 ///< the metal
	Color  ink, title, dim, light;   ///< names, the big ones, what is off and what is on
	Color  glass, trace;             ///< the screens
	bool   wood, capitals;
};
static Dress const dresses[] = {
	{ { 50, 53, 52 }, 0xb4b8b6ff, 0xc0c4c0ff, 0x7c807eff, 0xff9620ff, 0x1c1204ff, 0xe08a1cff, true, false },
	{ { 37, 74, 162 }, 0xe8eefcff, 0xe8eefcff, 0x9ab0e4ff, 0x50f080ff, 0x0a2212ff, 0x58d884ff, false, true },
	{ { 62, 54, 50 }, 0xd8d0c8ff, 0xece6deff, 0x8c827aff, 0xff7868ff, 0x0c1a18ff, 0x5ac8b0ff, false, true },
};
static int dress_of (double const* v) { return engine (v) == RS::Wavetable ? 1 : engine (v) == RS::Fm ? 2 : 0; }

static double
grain (double x, double y, int seed)
{
	const auto at = [seed] (int i, int j) {
		uint32_t h = i * 374761393u + j * 668265263u + seed * 2246822519u;
		h          = (h ^ (h >> 13)) * 1274126177u;
		return ((h ^ (h >> 16)) & 0xffff) / 32767.5 - 1;
	};
	const int    i = (int) floor (x), j = (int) floor (y);
	const double u = step (0, 1, x - i), v = step (0, 1, y - j);
	return (at (i, j) * (1 - u) + at (i + 1, j) * u) * (1 - v) + (at (i, j + 1) * (1 - u) + at (i + 1, j + 1) * u) * v;
}

static Picture const&
panel (int which)
{
	static Picture all[3];
	Picture&       p = all[which];
	if (p.w) {
		return p;
	}
	Dress const& d = dresses[which];
	p.w            = W;
	p.h            = H;
	p.bgra.resize (W * H);
	const auto lower = [] (double x, double y, double grow) { /* the box below, with the corner of the button cut */
		const double b = box (x, y, 18 - grow, 384 - grow, 1006 + grow, 640 + grow, 6);
		static const std::vector<std::pair<double, double>> notch = { { 870, 645 }, { 893, 618 }, { 1030, 618 }, { 1030, 670 }, { 870, 670 } };
		return std::max (b, -polygon (x, y, notch) - grow);
	};
	for (int y = 0; y < H; ++y) {
		for (int x = 0; x < W; ++x) {
			const double rough = grain (x / 1.6, y / 1.6, 1) + .6 * grain (x / 3.3, y / 3.3, 2) - grain ((x - 1.4) / 1.6, (y - 1.4) / 1.6, 1);
			double       c[3];
			for (int i = 0; i < 3; ++i) {
				c[i] = which == 1 ? d.plate[i] * .55 : 30 + 5 * rough + (which == 2 ? 6 * (2 - i) : 0);
			}
			const double up = box (x, y, 18, 18, 1006, 372, 6), low = lower (x, y, 0), out = std::min (up, low);
			/* around both, leather and its bevel */
			const double rim = box (x, y, 6, 6, W - 6, H - 6, 12);
			for (double& v : c) {
				v += 46 * exp (-(rim + 2) * (rim + 2) / 5) * (x + y < W ? 1 : .35) - 14 * step (20, 0, out);
			}
			if (out < 0) {
				const double in = -out;
				/* wood, or a white line */
				const double thick = y < 380 ? 13 : 8;
				if (d.wood && in < thick) {
					const bool   lying = fabs (y - 24) < 9 || fabs (y - 366) < 9 || fabs (y - 388) < 5 || y > 610;
					const double a = lying ? x : y, b = lying ? y : x, vein = grain (a / 60, b * .9, 3) + .7 * grain (a / 22, b * 2.1, 4) + .3 * grain (a / 7, b * 3, 5);
					const double lit = 1 + .3 * vein + .5 * exp (-(in - 2) * (in - 2) / 3) - .7 * step (thick - 4, thick, in);
					c[0]             = 108 * lit;
					c[1]             = 60 * lit;
					c[2]             = 38 * lit;
				} else {
					const double wash = 1 + .16 * (1 - y / (double) H) + .05 * grain (x / 90., y / 70., 6) + (which == 1 ? .06 * rough : .1 * rough);
					for (int i = 0; i < 3; ++i) {
						c[i] = d.plate[i] * wash;
					}
					if (d.wood) {
						for (double& v : c) {
							v *= 1 - .5 * step (20, 13, in);
						}
					}
				}
				if (which == 1) {
					const double far = y < 380 ? 9 : 3.4, line = exp (-(in - far) * (in - far) / 1.6);
					for (double& v : c) {
						v += (236 - v) * line;
					}
				}
			}
			/* the lines between the parts */
			if (out < -13) {
				static const double tops[] = { 467, 731, 840 }, lows[] = { 202, 466, 731 };
				for (int i = 0; i < 3; ++i) {
					const double e = x - (y < 380 ? tops : lows)[i];
					for (double& v : c) {
						if (y < 380 || which >= 0) {
							v += which == 1 ? (236 - v) * exp (-e * e / 1.2) * (y < 380) : (y < 380 ? 1 : 0) * (-26 * exp (-e * e / 1.2) + 30 * exp (-(e - 1.6) * (e - 1.6) / 1.2));
						}
					}
				}
				if (which == 2 && y > 326 && y < 372) {
					for (double& v : c) {
						v *= .34;
					}
				}
			}
			const auto b = [] (double v) { return (uint32_t) std::max (0., std::min (255., v)); };
			p.bgra[y * W + x] = 0xff000000u | b (c[0]) << 16 | b (c[1]) << 8 | b (c[2]);
		}
	}
	return p;
}

/* ---- the window ---- */

static char const* const face = "Bahnschrift";

static std::string
capitals (std::string s)
{
	for (char& c : s) {
		c = toupper (c);
	}
	return s;
}

struct Pen {
	Canvas&       c;
	Dress const&  d;
	double const* v;
	int           skin;

	double part (int i) const { return params[i].unit01 (v[i]); }
	bool   on (int i) const { return v[i] > .5; }

	void word (std::string const& s, double x, double y, double size, Color k, Align at = Center, bool bold = false) { c.text (s, x, y, size, k, at, face, false, bold); }
	void name (char const* s, double x, double y, Align at = Center, bool bold = false) { word (d.capitals ? capitals (s) : s, x, y, d.capitals ? 11.5 : 13, d.ink, at, bold); }

	void knob (double x, double y, double r, double u, bool twin)
	{
		const double k = M_PI / 180;
		for (int i = 0; i <= 10; ++i) {
			const double a = (-135 + 27 * i) * k, e = r + (skin == 0 ? 6 : 9);
			c.line (x + (r + 3) * sin (a), y - (r + 3) * cos (a), x + e * sin (a), y - e * cos (a), skin ? 0xf0f0f0d0 : 0x9a9e9cb0, skin ? 1.6 : 1.1);
		}
		if (twin) { /* 0 is above */
			c.line (x - 4, y - r - 11, x + 4, y - r - 11, d.dim, 1.2);
			c.line (x - 3, y - r - 10, x, y - r - 6, d.dim, 1.2);
			c.line (x + 3, y - r - 10, x, y - r - 6, d.dim, 1.2);
		}
		for (int i = 6; i > 0; --i) {
			c.circle (x + i * .7, y + i * 1.1, r + i * .6, 0x0000001c);
		}
		c.circle (x, y, r, 0x0a0b0bff);
		const double turn = -135 + 270 * u;
		for (int i = 0; i < 9; ++i) { /* it is held by its waves */
			const double a = (turn + 20 + 40 * i) * k;
			c.circle (x + r * .86 * sin (a), y - r * .86 * cos (a), r * .2, 0x141616ff);
		}
		c.circle (x, y, r * .86, 0x1c1f1fff);
		c.ring (x, y, r * .85, 0x3c4040a0, 1);
		if (skin == 0) {
			for (int i = 0; i < 10; ++i) {
				const uint32_t g = 112 + 13 * i;
				c.circle (x - i * .3, y - i * .5, r * (.64 - .05 * i), g << 24 | g << 16 | (g - 2) << 8 | 255);
			}
			for (int i = -3; i < 4; ++i) { /* turned metal shines as a bow */
				const double a = (45 + 5 * i) * k, w = r * .6;
				c.line (x - w * sin (a), y - w * cos (a), x + w * sin (a), y + w * cos (a), 0xffffff20, 2);
			}
			for (int i = 0; i < 3; ++i) {
				const double a = turn * k, w = r * (.7 + .11 * i);
				c.circle (x + w * sin (a), y - w * cos (a), 1.15, 0xffffffff);
			}
		} else {
			for (int i = 0; i < 6; ++i) {
				const uint32_t g = 34 + 5 * i;
				c.circle (x - i * .4, y - i * .7, r * (.66 - .08 * i), g << 24 | g << 16 | g << 8 | 255);
			}
			const double a = turn * k;
			c.line (x + r * .1 * sin (a), y - r * .1 * cos (a), x + r * .84 * sin (a), y - r * .84 * cos (a), 0xffffffff, 2.2);
		}
	}
	void rail (Rail const& r)
	{
		const bool big = r.when == not_fm || r.when == fm;
		if (big) {
			for (int i = 0; i <= (skin ? 20 : 5); ++i) {
				const double y = r.y0 + (r.y1 - r.y0) * i / (skin ? 20 : 5);
				c.line (r.x + (skin == 2 ? 8 : -24), y, r.x + (skin == 2 ? 20 : 24), y, skin ? 0xe8e8e8b0 : 0x9a9e9cb0, 1.2);
			}
		}
		c.rect (r.x - 6, r.y0 - 9, 12, r.y1 - r.y0 + 18, 0x050606ff, 5);
		c.frame (r.x - 6, r.y0 - 9, 12, r.y1 - r.y0 + 18, 0x50545440, 1, 5);
		const double u = part (r.param), y = r.down ? r.y0 + (r.y1 - r.y0) * u : r.y1 - (r.y1 - r.y0) * u;
		if (skin == 2) {
			c.rect (r.x - 13, y - 5, 28, 13, 0x00000060, 2);
			c.rect (r.x - 14, y - 6, 28, 12, 0x26292aff, 2);
			c.rect (r.x - 14, y - 6, 28, 4, 0x484c4eff, 2);
			c.line (r.x - 14, y, r.x + 14, y, 0xf0f0f0ff, 1.4);
			return;
		}
		c.circle (r.x + 1, y + 2, 12.5, 0x00000070);
		if (skin == 1) {
			c.circle (r.x, y, 10, 0x141616ff);
			c.circle (r.x - .5, y - 1, 7.5, 0x3a3e40ff);
			return;
		}
		c.circle (r.x, y, 12.2, 0x5a6064ff);
		c.circle (r.x - .4, y - .5, 11, 0xd8dee2ff);
		c.circle (r.x, y, 8.6, 0x6c8098ff);
		c.circle (r.x - .6, y - 1, 7.4, 0x9cb4ccff);
		c.circle (r.x - 1.6, y - 2.4, 4, 0xd0e2f4c0);
		c.line (r.x - 5, y, r.x + 5, y, 0x40546cff, 1.2);
	}
	/** what may be on: a button with its sign */
	void power (double x, double y, bool yes)
	{
		c.rect (x - 15, y - 13, 30, 26, yes ? 0x241a10ff : 0x202323ff, 3);
		c.frame (x - 15, y - 13, 30, 26, 0x60646460, 1, 3);
		const Color k = yes ? d.light : d.dim;
		if (yes) {
			c.circle (x, y, 11, (k & 0xffffff00) | 0x30);
		}
		c.ring (x, y + .5, 6.2, k, 2);
		c.rect (x - 2.6, y - 8.5, 5.2, 7, yes ? 0x241a10ff : 0x202323ff);
		c.line (x, y - 8, x, y - .5, k, 2);
	}
	void box_of (Box const& b, bool over)
	{
		const bool head = b.h > 24;
		c.rect (b.x - b.w / 2, b.y - b.h / 2, b.w, b.h, b.param == RS::Table ? d.glass : skin == 2 && head ? 0x4cb8a0ff : 0x262929ff, head ? 3 : b.h / 2);
		c.frame (b.x - b.w / 2, b.y - b.h / 2, b.w, b.h, 0x64686850, 1, head ? 3 : b.h / 2);
		std::string s = params[b.param].text (v[b.param]);
		if (s == "Mod Wheel" && b.param != RS::WheelTo) {
			s = "Wheel";
		} else if (s == "Mod Wheel + Aftertouch") {
			s = "Wheel+Touch";
		}
		word (s, b.x, b.y, head ? 17 : 12.5, b.param == RS::Table ? d.light : skin == 2 && head ? 0x10302aff : head ? 0x9ca09eff : 0xa0a4a2ff);
		if (!b.number && over) { /* one before and one after */
			for (int i = -1; i < 2; i += 2) {
				const double x = b.x + i * (b.w / 2 - 8);
				c.line (x - i * 3, b.y - 4, x + i, b.y, d.ink, 1.3);
				c.line (x + i, b.y, x - i * 3, b.y + 4, d.ink, 1.3);
			}
		}
	}
	void glass (double x, double y, double w, double h)
	{
		c.rect (x - 3, y - 3, w + 6, h + 6, 0x080909ff, 5);
		c.frame (x - 3, y - 3, w + 6, h + 6, 0x585c5c60, 1, 5);
		c.rect (x, y, w, h, d.glass, 2);
		c.rect (x, y, w, h * .45, 0xffffff08, 2);
	}
	void number (char const* what, std::string const& s, double x, double y, double w)
	{
		word (what, x - w / 2 - 4, y, 13, d.trace, Right);
		c.rect (x - w / 2, y - 7.5, w, 15, (d.trace & 0xffffff00) | 0x20, 7);
		word (s, x, y, 13, d.trace);
	}
	void envelope (double x, int first)
	{
		glass (x, 430, 216, 130);
		number ("A:", params[first].text (v[first]), x + 60, 442, 80);
		number ("D:", params[first + 1].text (v[first + 1]), x + 166, 442, 80);
		number ("S:", params[first + 2].text (v[first + 2]), x + 60, 549, 80);
		number ("R:", params[first + 3].text (v[first + 3]), x + 166, 549, 80);
		const double a = 8 + 44 * part (first), b = a + 4 + 44 * part (first + 1), e = b + 30, f = e + 4 + 60 * part (first + 3), top = 458, low = 533, s = low - (low - top) * v[first + 2];
		double       px = x + 8, py = low;
		const double to[][2] = { { a, top }, { b, s }, { e, s }, { f, low } };
		for (int i = 0; i < 4; ++i) {
			c.line (px, py, x + to[i][0], to[i][1], d.trace, 1.4);
			px = x + to[i][0];
			py = to[i][1];
			if (i != 2) {
				c.circle (px, py, 2.8, d.light);
			}
		}
	}
	/** one turn of the LFO: its shape in a box */
	void turn (int wave, double x, double y, double w, double h, Color k, double line)
	{
		const auto go = [&] (std::initializer_list<std::pair<double, double>> l) {
			for (auto a = l.begin (), b = a + 1; b != l.end (); a = b++) {
				c.line (x + w * a->first, y + h * a->second, x + w * b->first, y + h * b->second, k, line);
			}
		};
		switch (wave) {
			case 0: go ({ { 0, 1 }, { 0, 0 }, { 1, 1 } }); break;
			case 1: go ({ { 0, 1 }, { 1, 0 }, { 1, 1 } }); break;
			case 2: go ({ { 0, .5 }, { .25, 0 }, { .75, 1 }, { 1, .5 } }); break;
			case 3: go ({ { 0, 1 }, { 0, 0 }, { .5, 0 }, { .5, 1 }, { 1, 1 }, { 1, 0 } }); break;
			default: go ({ { 0, .5 }, { 0, 0 }, { .5, 0 }, { .5, .5 }, { 1, .5 }, { 1, 0 } });
		}
	}
};

/** what the filter does to each frequency, only to draw it: 0 dB is 0 */
static double
curve (int type, double octaves, double reso)
{
	static const int poles[] = { 1, 2, 2, 2, 3, 4, 4, 4, 1, 1, 1, 2, 1, 2, 2, 4, 0, 0 };
	const double     q = 26 * reso * reso * exp (-octaves * octaves * 7), n = 6.02 * poles[type];
	const auto       low = [&] (double o) { return o > 0 ? -n * o : 0.; };
	if (type < 8) {
		return low (octaves) + q;
	}
	if (type < 12) {
		return -n * fabs (octaves) + q;
	}
	if (type < 16) {
		return low (-octaves) + q;
	}
	return type == 16 ? -30 * exp (-octaves * octaves * (2 + 12 * reso)) : 6 * exp (-octaves * octaves * 2) + q;
}

void
paint (Canvas& c, Look const& l)
{
	double const* v    = l.values;
	const int     skin = dress_of (v);
	Dress const&  d    = dresses[skin];
	Pen           p    = { c, d, v, skin };
	c.picture (panel (skin), 0, 0, W, H);

	/* ---- the head: the four engines ---- */
	static char const* const engines[] = { "ANALOG", "SYNC", "TABLE", "FM" };
	for (int i = 0; i < 4; ++i) {
		const double x = 34 + 106.6 * i;
		const bool   on = engine (v) == i;
		c.rect (x, 36, 105.4, 26, skin == 2 ? (on ? 0xf06a5cff : 0x4cb8a0ff) : skin == 1 ? (on ? 0x1c5a3cff : 0x3a5cb4ff) : on ? 0x3a2410ff : 0x2a2d2dff, 3);
		c.frame (x, 36, 105.4, 26, skin == 1 ? 0xe8eefcc0 : 0x64686850, 1, 3);
		if (on && skin == 0) {
			c.rect (x + 10, 42, 85, 14, 0xff962018, 7);
		}
		p.word (engines[i], x + 53, 49.5, 18, skin == 2 ? (on ? 0xffe8e0ff : 0x10302aff) : on ? d.light : skin == 1 ? 0xc8d6f8ff : 0x8a8e8cff);
	}
	const Color title = d.title;
	p.word ("OSCILLATOR", 247, skin == 2 ? 348 : 338, 23, title, Center, skin > 0);
	p.word ("FILTER", 597, skin == 2 ? 348 : 338, 23, title, Center, skin > 0);
	p.word ("AMP", 786, skin == 2 ? 348 : 338, 23, title, Center, skin > 0);
	p.word ("EFFECT", 920, skin == 2 ? 348 : 338, 23, title, Center, skin > 0);

	/* ---- the oscillators ---- */
	const Color sign = skin ? d.ink : 0xa8acaaff;
	if (engine (v) < 2) {
		for (int i = 0; i < 2; ++i) {
			const double y = 150 + 125 * i;
			const bool   two = i && engine (v) == RS::Sync;
			for (int a = -60; a < 125; a += 5) { /* where the pulses are */
				const double b = a * M_PI / 180, e = (a + 5.4) * M_PI / 180;
				c.line (97 + 48 * sin (b), y - 48 * cos (b), 97 + 48 * sin (e), y - 48 * cos (e), 0xb0b4b290, 1.2);
			}
			p.turn (3, 48, y - 41, 14, 9, sign, 1.3);
			c.line (133, y + 38, 133, y + 29, sign, 1.3);
			c.line (133, y + 38, 145, y + 38, sign, 1.3);
			c.line (145, y + 38, 145, y + 29, sign, 1.3);
			p.turn (0, 39, y - 7, 11, 9, sign, 1.3);
			if (!two) {
				if (!i && engine (v) == RS::Analog) {
					for (int k = 0; k < 6; ++k) {
						c.line (46 + 2.6 * k, y + 33 + (k & 1 ? -5 : 5), 48.6 + 2.6 * k, y + 33 + (k & 1 ? 5 : -5), sign, 1.2);
					}
				} else {
					c.line (48, y + 38, 54, y + 29, sign, 1.3);
					c.line (54, y + 29, 60, y + 38, sign, 1.3);
				}
			}
		}
	}
	if (!fm (v)) {
		p.name ("LFO", 193, 200);
		p.name (skin ? "Filter Env" : "Filter Env", 250, 200);
		p.name ("Mix", 416, 84, Center, true);
		p.name ("Osc 1", 417, 113);
		p.name ("Osc 2", 417, 309);
		if (table (v)) {
			p.name ("Shape 2", 97, 334, Center, true);
		}
	} else {
		static char const* const what[] = { "FM", "Harmonic", "Inharmonic", "Shape", "Mix" };
		static const double      at[]   = { 157, 215, 297, 357, 425 };
		for (int i = 0; i < 5; ++i) {
			p.word (capitals (what[i]), at[i], 86, 11, d.ink);
		}
		p.word ("MODULATOR", 425, 111, 10.5, d.trace);
		p.word ("CARRIER", 425, 288, 10.5, d.trace);
		p.word ("LFO", 42, 298, 10.5, d.trace);
		p.word ("FILTER ENV", 104, 304, 10.5, d.trace);
		c.rect (146, 283, 54, 20, 0x080909ff, 10);
		c.circle (156 + 17 * v[RS::FmTo], 293, 8.5, 0x9ca0a4ff);
		c.circle (155 + 17 * v[RS::FmTo], 292, 6, 0xd4d8dcff);
	}

	/* ---- the filter ---- */
	p.power (488, 49, p.on (RS::FilterOn));
	p.power (863, 49, p.on (RS::EffectOn));
	p.glass (475, 76, 216, 130);
	{
		const double at = 40 + 150 * v[RS::Cutoff];
		double       px = 0, py = 0;
		for (int i = 0; i <= 108; ++i) {
			const double x = 2 * i, y = std::max (82., std::min (183., 130 - 1.6 * curve ((int) (v[RS::FilterType] + .5), (x - at) / 15, v[RS::Resonance])));
			if (i && (py < 183 || y < 183)) {
				c.line (475 + px, py, 475 + x, y, p.on (RS::FilterOn) ? d.trace : (d.trace & 0xffffff00) | 0x60, 1.3);
			}
			px = x;
			py = y;
		}
		c.circle (475 + at, std::max (84., 130 - 1.6 * curve ((int) (v[RS::FilterType] + .5), 0, v[RS::Resonance])), 3.2, d.light);
		char s[24];
		snprintf (s, sizeof (s), "%.3f", v[RS::Cutoff]);
		p.number ("Cutoff:", s, 557, 194, 62);
		p.number ("Res:", params[RS::Resonance].text (v[RS::Resonance]), 655, 194, 62);
	}
	p.name ("Key", 711, 80);
	p.name ("Static", 487, 319);
	p.name ("Env", 538, 319);

	/* ---- what is below ---- */
	const int low = settings (v) ? 1 : 0;
	if (low) {
		p.word ("GLOBAL", 82, 401, 18, d.dim);
		p.word ("CONTROLLER", 535, 401, 18, d.dim);
		c.line (426, 398, 426, 620, 0x90949270, 1.5);
		struct { char const* s; double x, y; } const says[] = { { "Transpose", 105, 435 }, { "Tune", 105, 480 }, { "Bend", 105, 525 }, { "Polyphony", 302, 435 }, { "Voice Detune", 302, 480 }, { "Stereo Spread", 302, 525 }, { "Unison", 302, 570 },
			{ "Mod Wheel to", 560, 435 }, { "Aftertouch to", 833, 435 }, { "Velocity to", 560, 525 } };
		for (auto const& s : says) {
			p.name (s.s, s.x, s.y, Right);
		}
		for (auto const& s : slides) {
			for (int i = 0; i <= 40; ++i) {
				const double x = s.x - 100 + 5 * i;
				c.line (x, s.y - (i % 5 ? 6 : 10), x, s.y + (i % 5 ? 6 : 10), 0xa0a4a280, 1);
			}
			c.rect (s.x - 106, s.y - 2.5, 212, 5, 0x050606ff, 2);
			const double x = s.x + 100 * v[s.param];
			c.rect (x - 5, s.y - 19, 12, 40, 0x00000070, 2);
			c.rect (x - 6, s.y - 20, 12, 40, 0x3a3e40ff, 2);
			c.rect (x - 4, s.y - 19, 3, 38, 0x9ca0a4ff, 1);
			c.line (x + 1.5, s.y - 18, x + 1.5, s.y + 18, 0xf4f4f4ff, 2);
		}
	} else {
		for (double x : { 202., 466., 731. }) {
			c.line (x, 398, x, 627, skin == 1 ? 0xe8eefcff : (Color) 0x080909c0, 1.2);
			c.line (x + 1.3, 398, x + 1.3, 627, 0xa0a4a230, 1);
		}
		p.power (49, 403, p.on (RS::GlideOn));
		p.name ("Mode", 70, 437);
		const bool vib = p.on (Vibrates);
		for (int i = 0; i < 2; ++i) {
			const bool here = i == vib;
			if (!here) {
				c.rect (i ? 334 : 204, 390, 128, 28, 0x0000004c, 3);
			}
			p.word (i ? "VIBRATO" : "LFO", i ? 391 : 268, 404, 19, here ? d.title : d.dim);
			const bool lit = here;
			c.circle (i ? 447 : 317, 403.5, 6.5, 0x0a0b0bff);
			c.circle (i ? 447 : 317, 403.5, 4, lit ? d.light : (d.light & 0xffffff00) | 0x50);
		}
		const int wave = (int) (v[vib ? RS::VibratoWave : RS::LfoWave] + .5);
		p.glass (210, 430, 216, 130);
		for (int i = 0; i < 5; ++i) {
			const double x = 214 + 42 * i;
			c.rect (x, 435, 39, 15, (d.trace & 0xffffff00) | (i == wave ? 0x60 : 0x20), 2);
			if (i == wave) {
				c.frame (x, 435, 39, 15, d.trace, 1.2, 2);
			}
			p.turn (i, x + 10, 438, 19, 9, d.trace, 1);
		}
		p.turn (wave, 218, 458, 202, 74, d.trace, 1.4);
		const bool   tied = p.on (vib ? RS::VibratoSync : RS::LfoSync);
		const int    rate = vib ? (tied ? RS::VibratoNote : RS::VibratoRate) : tied ? RS::LfoNote : RS::LfoRate;
		p.word ("Rate:", 242, 549, 13, d.trace, Right);
		c.rect (246, 542.5, 116, 13, (d.trace & 0xffffff00) | 0x50, 6.5);
		c.circle (253 + 102 * p.part (rate), 549, 6.4, d.light);
		p.word (params[rate].text (v[rate]), 422, 549, 13, d.trace, Right);
		p.name ("Sync", 225, 586);
		c.rect (249, 574, 56, 24, 0x080909ff, 12);
		c.frame (249, 574, 56, 24, 0x54585860, 1, 12);
		const double sw = tied ? 293 : 261;
		c.rect (std::min (277., sw) - 1, 579, 18, 14, 0x8c9094ff, 6);
		c.circle (sw, 586, 10.5, 0x84888cff);
		c.circle (sw - 1, 585, 8, 0xd4d8dcff);
		p.word ("Off", 259, 604, 10.5, tied ? d.dim : d.ink);
		p.word ("On", 306, 604, 10.5, tied ? d.ink : d.dim);
		p.word ("FILTER ENV", 601, 404, 19, d.title);
		p.word ("AMP ENV", 867, 404, 19, d.title);
		p.envelope (475, RS::FilterAttack);
		p.envelope (739, RS::AmpAttack);
		p.name ("Vel", 710, 586);
		p.name ("Vel", 975, 586);
	}
	c.rect (909, 634, 88, 24, 0x141616ff, 4);
	c.frame (909, 634, 88, 24, 0x5c606080, 1.2, 4);
	p.word ("SETTINGS", 953, 646.5, 14, low ? d.light : 0xa8acaaff);

	for (auto const& b : boxes) {
		if (!b.when || b.when (v)) {
			bool over = false;
			if (l.hover >= 0) {
				static const std::vector<Spot> all = spots ();
				Spot const&                    s   = all[l.hover];
				over = s.kind == Spot::Choice && s.param == b.param && s.then;
			}
			p.box_of (b, over);
		}
	}
	for (auto const& r : rails) {
		if (!r.when || r.when (v)) {
			p.rail (r);
		}
	}
	for (auto const& k : dials) {
		if (k.when && !k.when (v)) {
			continue;
		}
		const bool   wave = k.param == RS::Wave1 || k.param == RS::Wave2 || k.param == RS::SyncWave1;
		const double w = v[k.param], top = k.y - k.r - (k.r > 30 ? 30 : 23);
		/* the first two have their place, and then the pulses */
		const double u = wave ? (w < 1.5 ? w / 6 : (75 + 195 * (w - 2) / 100) / 270) : p.part (k.param);
		p.knob (k.x, k.y, k.r, u, params[k.param].lo < 0 && params[k.param].hi > 0 && k.param != RS::Volume);
		const bool to = k.param == RS::ShapeMod && table (v); /* there is a box there */
		if (k.a && !to) {
			p.name (k.b && sync_ (v) ? "Sync" : k.a, k.x, k.b ? top - 19 : top - (skin ? 0 : 0), Center, !k.b);
		}
		if (k.b) {
			p.name (k.b, k.x, top);
		}
	}

	/* while it is moved, what it is worth */
	if (l.held >= 0 && l.grab >= 0) {
		static const std::vector<Spot> all = spots ();
		Spot const&                    s   = all[l.grab];
		const std::string              t   = params[l.held].text (l.values[l.held]);
		const double cx = s.kind == Spot::Knob ? s.x : s.x + s.w / 2, bottom = s.kind == Spot::Knob ? s.y + s.r : s.y + s.h;
		const double wide = 18 + 7.4 * t.size (), x = std::max (2., std::min (W - wide - 2, cx - wide / 2)), y = std::min (H - 24., bottom + 2);
		c.rect (x, y, wide, 20, 0x14191cf4, 5);
		c.frame (x, y, wide, 20, 0x80848860, 1, 5);
		c.text (t, x + wide / 2, y + 10, 13, 0xf4f4f6ff);
	}
}

} // namespace OL
