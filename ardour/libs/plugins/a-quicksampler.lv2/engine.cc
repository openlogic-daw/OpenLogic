/*
 * OpenLogic - the sound of Quick Sampler
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <cstring>

#include "engine.h"

using namespace LogicDSP;

namespace QuickSampler {

static double
clamp (double v, double lo, double hi)
{
	return std::max (lo, std::min (hi, v));
}

/* ---- reading between samples ---- */

Reader::Reader ()
{
	for (int b = 0; b < bands; ++b) {
		/* of the speeds up to 1, 2, 4 and 8 */
		const double cut = .94 / (1 << b);
		_t[b].resize ((phases + 1) * half * 2);
		for (int f = 0; f <= phases; ++f) {
			double sum = 0;
			float* t   = &_t[b][f * half * 2];
			for (int i = 0; i < half * 2; ++i) {
				const double x = i - half + 1 - f / (double) phases, w = x / half;
				const double s = fabs (x) < 1e-9 ? 1 : sin (M_PI * x * cut) / (M_PI * x * cut);
				t[i]           = fabs (w) >= 1 ? 0 : s * (.42 + .5 * cos (M_PI * w) + .08 * cos (2 * M_PI * w));
				sum += t[i];
			}
			for (int i = 0; i < half * 2; ++i) {
				t[i] /= sum;
			}
		}
	}
}

float
Reader::read (std::vector<float> const& s, double at, double speed) const
{
	const double  fl = floor (at), f = (at - fl) * phases;
	const int64_t i = (int64_t) fl - half + 1, n = s.size ();
	const int     k = (int) f, b = speed <= 1.001 ? 0 : speed <= 2 ? 1 : speed <= 4 ? 2 : 3;
	if (i >= n || i + half * 2 <= 0) {
		return 0;
	}
	if (b == 0 && f < 1e-6 && speed > .999) {
		return fl < 0 || fl >= n ? 0 : s[(size_t) fl]; /* as it is */
	}
	const float  m = f - k;
	float const* t = &_t[b][k * half * 2];
	float const* u = t + half * 2;
	float        v = 0;
	for (int j = std::max<int64_t> (0, -i); j < half * 2 && i + j < n; ++j) {
		v += s[i + j] * (t[j] + (u[j] - t[j]) * m);
	}
	return v;
}

/* ---- notes ---- */

Engine::Engine (double rate)
	: _rate (rate)
	, _bpm (120)
	, _p (defaults)
	, _sample (0)
	, _clock (0)
	, _bend (0)
	, _touch (0)
	, _last_note (-1)
	, _pedal (false)
{
	_keys.reserve (128);
	std::fill (_cc, _cc + 128, 0.);
	for (int i = 0; i < 2; ++i) {
		_mono[i].start (LFO::Shape (), _noise);
		_mono_now[i] = 0;
	}
}

Sample const*
Engine::set_sample (Sample const* s)
{
	silence ();
	std::swap (_sample, s);
	return s;
}

void
Engine::silence ()
{
	for (auto& v : _v) {
		v.on = false;
	}
	_keys.clear ();
	_last_note = -1;
	_pedal     = false;
}

int
Engine::sounding () const
{
	int n = 0;
	for (auto const& v : _v) {
		n += v.on;
	}
	return n;
}

double
Engine::playhead () const
{
	Voice const* last = 0;
	for (auto const& v : _v) {
		if (v.on && !v.dying && (!last || v.age > last->age)) {
			last = &v;
		}
	}
	return last && _sample && _sample->length () ? clamp (last->at / _sample->length (), 0, 1) : -1;
}

void
Engine::midi (uint8_t const* d, uint32_t size)
{
	const int what = d[0] & 0xf0;
	if (what == 0xd0 && size > 1) {
		_touch = d[1] / 127.;
	}
	if (size < 3) {
		return;
	}
	switch (what) {
		case 0x90:
			if (d[2]) {
				note_on (d[1] & 127, d[2] & 127);
				break;
			}
			/* fallthrough */
		case 0x80:
			note_off (d[1] & 127);
			break;
		case 0xe0:
			_bend = clamp (((d[2] & 127) << 7 | (d[1] & 127)) - 8192, -8191, 8191) / 8191.;
			break;
		case 0xb0:
			_cc[d[1] & 127] = (d[2] & 127) / 127.;
			if (d[1] == 64) {
				_pedal = d[2] >= 64;
				for (auto& v : _v) {
					if (!_pedal && v.on && v.pedal) {
						v.pedal = false;
						let_go (v);
					}
				}
			} else if (d[1] == 120) {
				silence ();
			} else if (d[1] == 123) {
				_keys.clear ();
				for (auto& v : _v) {
					if (v.on && v.held) {
						v.held = false;
						let_go (v);
					}
				}
			}
			break;
	}
}

void
Engine::note_on (int key, int velocity)
{
	if (!_sample || _sample->length () < 2) {
		return;
	}
	const int choice = (int) clamp (p (P_polyphony), 0, 11), most = voices_of[choice];
	_keys.push_back (key);

	int    alive = 0;
	Voice *oldest = 0, *free = 0;
	for (auto& v : _v) {
		if (!v.on) {
			free = &v;
		} else if (!v.dying) {
			++alive;
			if (!oldest || v.age < oldest->age) {
				oldest = &v;
			}
		}
	}
	if (choice == 0 && oldest && oldest->held && p (P_mode) < .5) {
		/* Mono: the same sound goes to the new note */
		start (*oldest, key, velocity, true);
		return;
	}
	if (alive >= most && oldest) {
		oldest->dying = true;
	}
	if (!free) {
		/* all of them are going away: the one that has less left */
		free = &_v[0];
		for (auto& v : _v) {
			if (v.dying && (!free->dying || v.fade < free->fade)) {
				free = &v;
			}
		}
	}
	start (*free, key, velocity, false);
}

void
Engine::note_off (int key)
{
	for (size_t i = _keys.size (); i-- > 0;) {
		if (_keys[i] == key) {
			_keys.erase (_keys.begin () + i);
			break;
		}
	}
	const bool mono = p (P_polyphony) < .5 && p (P_mode) < .5;
	for (auto& v : _v) {
		if (!v.on || !v.held || v.key != key) {
			continue;
		}
		if (mono && !v.dying && !_keys.empty ()) {
			/* back to the one that is still down */
			start (v, _keys.back (), v.velocity, true);
			continue;
		}
		v.held = false;
		if (_pedal) {
			v.pedal = true;
		} else {
			let_go (v);
		}
	}
}

void
Engine::let_go (Voice& v)
{
	Moved m;
	modulate (v, m);
	v.penv.release (shape (P_penv_type, m, PitchA));
	v.fenv.release (shape (P_fenv_type, m, FilterA));
	v.aenv.release (shape (P_aenv_type, m, AmpA));
	v.past_loop = p (P_loop_release) > .5;
}

void
Engine::start (Voice& v, int key, int velocity, bool legato)
{
	const double was = _last_note;
	_last_note       = key;
	v.key            = key;
	if (legato) {
		return; /* the glide takes it there */
	}
	v          = Voice ();
	v.on       = true;
	v.held     = true;
	v.key      = key;
	v.velocity = velocity;
	v.age      = ++_clock;
	v.random   = _noise ();
	v.note     = p (P_glide) > 0 && was >= 0 ? was : key;
	v.penv.start ();
	v.fenv.start ();
	v.aenv.start ();
	for (int i = 0; i < 2; ++i) {
		LFO::Shape s = lfo_shape (i, 0);
		if (p (i ? P_lfo2_key : P_lfo1_key) < .5) {
			s.phase = .5 + .5 * _noise (); /* it was already moving */
		}
		v.lfo[i].start (s, _noise);
		if (p (i ? P_lfo2_mono : P_lfo1_mono) > .5 && p (i ? P_lfo2_key : P_lfo1_key) > .5) {
			_mono[i].start (s, _noise);
		}
	}
	/* where it starts and ends is known now: only the notes that come later move it */
	Moved m;
	modulate (v, m);
	const double n = _sample->length ();
	double       a = clamp (p (P_start) + m.v[SampleStart], 0, 1), b = clamp (p (P_end) + m.v[SampleEnd], 0, 1);
	if (b < a) {
		std::swap (a, b);
	}
	v.from = floor (a * n);
	v.to   = std::max (v.from + 1, floor (b * n));
	v.dir  = p (P_reverse) > .5 ? -1 : 1;
	v.at   = v.dir > 0 ? v.from : v.to - 1;
}

/* ---- modulation ---- */

double
Engine::source (Voice const& v, int which) const
{
	switch (which) {
		case NoSource: return 0;
		case Maximum: return 1;
		case RandomSource: return v.random;
		case LFO1: return v.lfo_now[0];
		case LFO2: return v.lfo_now[1];
		case PitchEnv: return v.penv.value ();
		case FilterEnv: return v.fenv.value ();
		case AmpEnv: return v.aenv.value ();
		case Key: return (v.key - 60) / 60.;
		case Velocity: return v.velocity / 127.;
		case VelocityInverted: return 1 - v.velocity / 127.;
		case PitchBend: return _bend;
		case Aftertouch: return _touch;
		default: return which - ModWheel + 1 < 128 ? _cc[which - ModWheel + 1] : 0;
	}
}

void
Engine::modulate (Voice const& v, Moved& m) const
{
	std::fill (m.v, m.v + n_targets, 0.);
	auto add = [&] (Param target, double x) {
		const int t = (int) p (target);
		if (t > 0 && t < n_targets) {
			m.v[t] += x;
		}
	};
	for (int i = 0; i < 2; ++i) {
		const int via = (int) p (i ? P_lfo2_via : P_lfo1_via);
		if (p (i ? P_lfo2_on : P_lfo1_on) > .5) {
			add (i ? P_lfo2_target : P_lfo1_target, v.lfo_now[i] * p (i ? P_lfo2_amount : P_lfo1_amount) / 100 * (via ? source (v, via) : 1));
		}
	}
	for (int i = 0; i < 4; ++i) {
		add (Param (P_mod1_target + 3 * i), source (v, (int) p (Param (P_mod1_source + 3 * i))) * p (Param (P_mod1_amount + 3 * i)) / 100);
	}
}

/** the times of an envelope; @p first is its type, and @p a the first of its four targets */
Envelope::Shape
Engine::shape (int first, Moved const& m, Target a) const
{
	auto time = [&] (int i, int target) {
		/* all of the way is eight times longer or shorter */
		return p (Param (first + i)) / 1000. * pow (8, clamp (m.v[a + target] + m.v[AllEnvTimes], -1, 1));
	};
	Envelope::Shape s;
	s.type    = Envelope::Type ((int) p (Param (first)));
	s.attack  = time (1, 0);
	s.hold    = time (2, 1);
	s.decay   = time (3, 2);
	s.sustain = p (Param (first + 4)) / 100;
	s.release = time (5, 3);
	s.gated   = p (P_mode) < .5;
	return s;
}

LFO::Shape
Engine::lfo_shape (int n, Moved const* m) const
{
	const int  o = n ? P_lfo2_on - P_lfo1_on : 0;
	auto       q = [&] (Param i) { return p (Param (i + o)); };
	LFO::Shape s;
	s.wave     = LFO::Wave ((int) q (P_lfo1_wave));
	s.rate     = q (P_lfo1_sync) > .5 ? _bpm / 60 / beats_of[(int) clamp (q (P_lfo1_beat), 0, 15)] : q (P_lfo1_rate);
	s.fade     = q (P_lfo1_fade) / 1000;
	s.fade_out = q (P_lfo1_fade_out) > .5;
	s.unipolar = q (P_lfo1_unipolar) > .5;
	s.phase    = q (P_lfo1_phase) / 360;
	if (m) {
		s.rate *= pow (10, m->v[n ? LFO2Rate : LFO1Rate]);
		s.fade *= pow (8, m->v[n ? LFO2Fade : LFO1Fade]);
	}
	return s;
}

/* ---- sound ---- */

void
Engine::voice (Voice& v, float* l, float* r, uint32_t n)
{
	Sample const& s  = *_sample;
	const double  dt = n / _rate, len = s.length ();

	/* what moves */
	Moved m;
	modulate (v, m);
	for (int i = 0; i < 2; ++i) {
		const bool mono = p (i ? P_lfo2_mono : P_lfo1_mono) > .5;
		v.lfo_now[i]    = mono ? _mono_now[i] : v.lfo[i].advance (lfo_shape (i, &m), v.fresh ? 0 : dt, _noise);
	}
	const double                e_dt = v.fresh ? 0 : dt;
	const Envelope::Shape       amp  = shape (P_aenv_type, m, AmpA);
	const double                pe = v.penv.advance (shape (P_penv_type, m, PitchA), e_dt), fe = v.fenv.advance (shape (P_fenv_type, m, FilterA), e_dt), ae = v.aenv.advance (amp, e_dt);
	modulate (v, m);
	if (v.aenv.off ()) {
		v.on = false;
		return;
	}

	/* pitch */
	const double glide = p (P_glide) / 1000. * pow (8, clamp (m.v[GlideTime], -1, 1));
	if (glide > 0) {
		/* the last hundredth is too small to hear */
		v.note += (v.key - v.note) * (1 - exp (-4.6 * dt / glide));
	} else {
		v.note = v.key;
	}
	auto         by_force = [&] (Param q) { return 1 - p (q) / 100. * (1 - v.velocity / 127.); };
	const double semis    = (p (P_key_tracking) > .5 ? v.note - p (P_root) : 0) + p (P_coarse) + (p (P_fine) + p (P_tune)) / 100 + _bend * p (P_bend)
	                     + (pe * by_force (P_penv_vel) * p (P_pitch_depth) + clamp (m.v[Pitch], -4, 4) * 1200) / 100;
	const double speed = clamp (pow (2, semis / 12) * s.rate / _rate, 1e-4, 64);

	/* loudness */
	const double soft = 1 - v.velocity / 127.;
	double       gain = ae * pow (10, (p (P_volume) - p (P_aenv_vel) * pow (soft, 1.58)) / 20) * clamp (1 + m.v[Volume], 0, 2);
	gain              = p (P_volume) <= -60 ? 0 : gain;
	const double pan  = clamp (p (P_pan) / 100 + m.v[Pan], -1, 1);
	double       gl = gain * std::min (1., 1 - pan), gr = gain * std::min (1., 1 + pan);
	if (v.dying) {
		/* another one needs its place: 4 ms */
		v.fade = std::max (0., v.fade - dt / .004);
	}
	gl *= v.fade;
	gr *= v.fade;
	if (v.fresh) {
		v.gl    = gl;
		v.gr    = gr;
		v.fresh = false;
	}

	const bool filter = p (P_filter_on) > .5, stereo = s.stereo ();
	if (filter) {
		const double c = p (P_cutoff) / 100 + fe * by_force (P_fenv_vel) * p (P_filter_depth) / 100 + m.v[FilterCutoff] + p (P_keyscale) / 100 * (v.note - 60) / 12 / 9.966;
		for (int i = 0; i < (stereo ? 2 : 1); ++i) {
			v.filter[i].set (FilterType ((int) clamp (p (P_filter_type), 0, n_filter_types - 1)), c, p (P_reso) / 100 + m.v[FilterResonance], clamp (p (P_drive) / 100 + m.v[FilterDrive], 0, 1), _rate);
		}
	}

	/* the loop, inside what is played */
	const int kind = p (P_mode) < .5 && !v.past_loop ? (int) p (P_loop) : 0;
	double    a = 0, b = 0, x = 0;
	if (kind) {
		const double move = m.v[LoopPosition];
		a = clamp (p (P_loop_start) + m.v[LoopStart] + move, 0, 1) * len;
		b = clamp (p (P_loop_end) + m.v[LoopEnd] + move, 0, 1) * len;
		if (b < a) {
			std::swap (a, b);
		}
		a = clamp (a, v.from, v.to - 2);
		b = clamp (b, a + 2, v.to);
		/* what is mixed at the end of the loop is what comes before its start */
		x = kind == 1 && v.dir > 0 ? std::min (p (P_crossfade) * (b - a), a) : 0;
	}
	const double fi = p (P_fade_in) * (v.to - v.from), fo = p (P_fade_out) * (v.to - v.from);
	const bool   even = p (P_crossfade_power) > .5;

	for (uint32_t i = 0; i < n; ++i) {
		if (v.at < v.from - .5 || v.at > v.to - .5) {
			v.on = false;
			return;
		}
		double out[2];
		for (int c = 0; c < (stereo ? 2 : 1); ++c) {
			out[c] = _reader.read (s.channel[c], v.at, speed);
			if (x > 1 && v.at > b - x) {
				const double f = clamp ((v.at - b + x) / x, 0, 1), other = _reader.read (s.channel[c], v.at - (b - a), speed);
				out[c]         = even ? out[c] * cos (f * M_PI / 2) + other * sin (f * M_PI / 2) : out[c] * (1 - f) + other * f;
			}
			if (!kind || v.at < a) {
				out[c] *= fi > 0 ? clamp ((v.at - v.from) / fi, 0, 1) : 1;
			}
			if (!kind) {
				out[c] *= fo > 0 ? clamp ((v.to - v.at) / fo, 0, 1) : 1;
			}
			if (filter) {
				out[c] = v.filter[c].process (out[c]);
			}
		}
		if (!stereo) {
			out[1] = out[0];
		}
		const double f = (i + 1.) / n;
		l[i] += out[0] * (v.gl + (gl - v.gl) * f);
		r[i] += out[1] * (v.gr + (gr - v.gr) * f);

		v.at += speed * v.dir;
		if (kind) {
			const double w = b - a;
			if (kind == 1) {
				if (v.dir > 0 && v.at >= b) {
					v.at = a + fmod (v.at - b, w);
				} else if (v.dir < 0 && v.at < a) {
					v.at = b - fmod (a - v.at, w);
				}
			} else if (v.dir > 0 && v.at >= b) {
				v.at  = std::max (a, 2 * b - v.at);
				v.dir = -1;
			} else if (v.dir < 0 && v.at < a) {
				/* Reverse jumps to the end again, Alternate turns */
				v.at  = kind == 2 ? b - fmod (a - v.at, w) : std::min (b, 2 * a - v.at);
				v.dir = kind == 2 ? -1 : 1;
			}
		}
	}
	v.gl = gl;
	v.gr = gr;
	if (v.dying && v.fade <= 0) {
		v.on = false;
	}
}

void
Engine::render (float* l, float* r, uint32_t n)
{
	for (int i = 0; i < 2; ++i) {
		_mono_now[i] = _mono[i].advance (lfo_shape (i, 0), n / _rate, _noise);
	}
	for (auto& v : _v) {
		if (v.on) {
			voice (v, l, r, n);
		}
	}
}

void
Engine::run (float* l, float* r, uint32_t n)
{
	std::memset (l, 0, n * sizeof (float));
	std::memset (r, 0, n * sizeof (float));
	if (!_sample) {
		return;
	}
	for (uint32_t i = 0; i < n; i += block) {
		render (l + i, r + i, std::min<uint32_t> (block, n - i));
	}
}

} // namespace QuickSampler
