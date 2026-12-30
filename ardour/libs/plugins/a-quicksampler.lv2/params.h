/*
 * OpenLogic - the controls of Quick Sampler
 *
 * a-quicksampler.ttl.in is made from this table by herramientas/quick_sampler_ttl.py:
 * run it after any change. New ones go at the end, or saved projects would change.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

/* QS (symbol, name, lowest, highest, default, kind)
 * kind: F a number, I whole, B on or off, L a number even in the ear */
#define QS_LFO(n) \
	QS (lfo##n##_on, "LFO " #n " On", 0, 1, 1, B) \
	QS (lfo##n##_rate, "LFO " #n " Rate", 0.1, 35, 4.8, L) \
	QS (lfo##n##_sync, "LFO " #n " Sync", 0, 1, 0, B) \
	QS (lfo##n##_beat, "LFO " #n " Note", 0, 15, 9, I) \
	QS (lfo##n##_fade, "LFO " #n " Fade", 0, 9999, 0, F) \
	QS (lfo##n##_fade_out, "LFO " #n " Fade Out", 0, 1, 0, B) \
	QS (lfo##n##_phase, "LFO " #n " Phase", 0, 360, 0, F) \
	QS (lfo##n##_wave, "LFO " #n " Waveform", 0, 5, 1, I) \
	QS (lfo##n##_unipolar, "LFO " #n " Unipolar", 0, 1, 0, B) \
	QS (lfo##n##_mono, "LFO " #n " Mono", 0, 1, 0, B) \
	QS (lfo##n##_key, "LFO " #n " Key Trigger", 0, 1, 1, B) \
	QS (lfo##n##_amount, "LFO " #n " Amount", -100, 100, 0, F) \
	QS (lfo##n##_via, "LFO " #n " Via", 0, 132, 0, I) \
	QS (lfo##n##_target, "LFO " #n " Target", 0, 32, 0, I)

#define QS_MOD(n, from) \
	QS (mod##n##_source, "Mod " #n " Source", 0, 132, from, I) \
	QS (mod##n##_amount, "Mod " #n " Amount", -100, 100, 0, F) \
	QS (mod##n##_target, "Mod " #n " Target", 0, 32, 0, I)

#define QS_ENV(e, name, type, sustain, vel, vel_top) \
	QS (e##_type, name " Env Type", 0, 3, type, I) \
	QS (e##_a, name " Env Attack", 0, 10000, 0, F) \
	QS (e##_h, name " Env Hold", 0, 10000, 0, F) \
	QS (e##_d, name " Env Decay", 0, 10000, 0, F) \
	QS (e##_s, name " Env Sustain", 0, 100, sustain, F) \
	QS (e##_r, name " Env Release", 0, 10000, 0, F) \
	QS (e##_vel, name " Env Velocity", 0, vel_top, vel, F)

#define QS_PARAMS \
	QS (mode, "Mode", 0, 1, 0, I) \
	QS (start, "Sample Start", 0, 1, 0, F) \
	QS (end, "Sample End", 0, 1, 1, F) \
	QS (loop_start, "Loop Start", 0, 1, 0, F) \
	QS (loop_end, "Loop End", 0, 1, 1, F) \
	QS (fade_in, "Fade In", 0, 1, 0, F) \
	QS (fade_out, "Fade Out", 0, 1, 0, F) \
	QS (crossfade, "Loop Crossfade", 0, 1, 0, F) \
	QS (crossfade_power, "Equal Power Crossfade", 0, 1, 0, B) \
	QS (loop, "Loop", 0, 3, 0, I) \
	QS (loop_release, "Play to End on Release", 0, 1, 0, B) \
	QS (reverse, "Reverse", 0, 1, 0, B) \
	QS (root, "Root Key", 0, 127, 60, I) \
	QS (tune, "Tune", -50, 50, 0, F) \
	QS_LFO (1) QS_LFO (2) \
	QS_MOD (1, 9) QS_MOD (2, 11) QS_MOD (3, 13) QS_MOD (4, 12) \
	QS (coarse, "Coarse", -24, 24, 0, I) \
	QS (fine, "Fine", -50, 50, 0, F) \
	QS (glide, "Glide", 0, 5000, 0, F) \
	QS (pitch_depth, "Pitch Env Depth", -1200, 1200, 0, F) \
	QS (key_tracking, "Key Tracking", 0, 1, 1, B) \
	QS (bend, "Bend Range", 0, 24, 2, I) \
	QS (filter_on, "Filter On", 0, 1, 0, B) \
	QS (filter_type, "Filter Type", 0, 21, 2, I) \
	QS (cutoff, "Cutoff", 0, 100, 100, F) \
	QS (reso, "Resonance", 0, 100, 0, F) \
	QS (drive, "Drive", 0, 100, 10, F) \
	QS (filter_depth, "Filter Env Depth", -100, 100, 0, F) \
	QS (keyscale, "Keyscale", 0, 100, 0, F) \
	QS (pan, "Pan", -100, 100, 0, F) \
	QS (polyphony, "Polyphony", 0, 11, 8, I) \
	QS (volume, "Volume", -60, 6, 0, F) \
	QS_ENV (penv, "Pitch", 0, 0, 0, 100) \
	QS_ENV (fenv, "Filter", 2, 0, 0, 100) \
	QS_ENV (aenv, "Amp", 2, 100, 30, 48)

namespace QuickSampler {

enum Param {
#define QS(symbol, name, lo, hi, def, kind) P_##symbol,
	QS_PARAMS
#undef QS
	n_params
};

static float const defaults[n_params] = {
#define QS(symbol, name, lo, hi, def, kind) def,
	QS_PARAMS
#undef QS
};

/** what moves something, in the order of the menu. From ModWheel on, a controller each: 1 to 120 */
enum Source { NoSource, Maximum, RandomSource, LFO1, LFO2, PitchEnv, FilterEnv, AmpEnv, Key, Velocity, VelocityInverted, PitchBend, Aftertouch, ModWheel };

enum Target {
	NoTarget, SampleStart, SampleEnd, LoopStart, LoopEnd, LoopPosition, FlexSpeed,
	Pitch, GlideTime, FilterCutoff, FilterResonance, FilterDrive, Volume, Pan,
	LFO1Rate, LFO1Fade, LFO1Phase, LFO2Rate, LFO2Fade, LFO2Phase,
	PitchA, PitchH, PitchD, PitchR, FilterA, FilterH, FilterD, FilterR, AmpA, AmpH, AmpD, AmpR, AllEnvTimes,
	n_targets
};

/** voices of each choice of Polyphony; 0 is Mono, and the one after it, one voice that starts again */
static int const voices_of[] = { 1, 1, 2, 3, 4, 5, 6, 7, 8, 16, 32, 64 };
/** quarters of each choice of Note */
static float const beats_of[] = { 32, 16, 12, 8, 6, 4, 3, 2, 1, .5, 1 / 3.f, .25, 1 / 6.f, .125, 1 / 12.f, .0625 };
static char const* const beat_names[] = { "8/1", "4/1", "3/1", "2/1", "1/1 .", "1/1", "1/2 .", "1/2", "1/4", "1/8", "1/8 T", "1/16", "1/16 T", "1/32", "1/32 T", "1/64" };

} // namespace QuickSampler
