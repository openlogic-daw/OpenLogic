/*
 * OpenLogic - Test Oscillator: its controls and its window
 *
 * The places are those of Test Oscillator in Logic Pro 13 at 100 %.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "../comun/blue.h"
#include "engine.h"

namespace OL {

static Param const params[TO::n_params] = {
	{ "Waveform", "", 0, 4, 0, 1, 4, "Sine Wave|White Noise|Pink Noise|Square Wave|Needle Pulse", 0 },
	{ "AntiAlias", "", 0, 1, 1, 1, 1, "Off|On", 0 },
	{ "Frequency", "Hz", 20, 20000, 1000, 5.3, 0, 0, 1 },
	{ "Sweep On/Off", "", 0, 1, 0, 1, 1, "Off|On", 0 },
	{ "Sweep Time", "s", 1, 30, 10, 3.15, 0, 0, 1 },
	{ "Sweep Start Freq", "Hz", 20, 20000, 20, 5.3, 0, 0, 0 },
	{ "Sweep End Freq", "Hz", 20, 20000, 20000, 5.3, 0, 0, 0 },
	{ "Sweep Trigger", "", 0, 1, 0, 1, 1, "Off|On", 0 },
	{ "Sweep Repeat", "", 0, 1, 0, 1, 1, "Single|Continuous", 0 },
	{ "Sweep Mode", "", 0, 1, 0, 1, 1, "Linear|Logarithmic", 0 },
	{ "Level", "dB", -96, 6, -12, 1, 0, 0, 0 },
	{ "Dim", "", 0, 1, 0, 1, 1, "Off|On", 0 },
	{ "Decorrelated Noise", "", 0, 1, 0, 1, 1, "Off|On", 0 },
};

About const&
about ()
{
	static const About a = { "Test Oscillator", "0.1.0", { 0x4F4C544F, 0x00000001, 0x7D25B13C, 0x9A4E60F7 }, params, TO::n_params, 583, 253, 1.32 };
	return a;
}

class ToSound : public Sound
{
public:
	ToSound (double rate) : _e (rate) {}
	void set_params (double const* p) { _e.set_params (p); }
	void note_on (int k, double) { _e.note_on (k); }
	void note_off (int) {}
	void bend (double) {}
	void silence () { _e.silence (); }
	void run (float* l, float* r, uint32_t n) { _e.run (l, r, n); }
	double light (int i) const { return i == 0 ? _e.frequency () : i == 1 ? _e.sweep () : 0; }

private:
	TO::Engine _e;
};

std::unique_ptr<Sound>
make_sound (double rate)
{
	return std::unique_ptr<Sound> (new ToSound (rate));
}

static bool tone (double const* v) { return v[TO::SweepOn] < .5; }
static bool sweep (double const* v) { return !tone (v); }
static bool pitched (double const* v) { return tone (v) && (v[TO::Wave] < .5 || v[TO::Wave] > 2.5); }
static bool noisy (double const* v) { return tone (v) && !pitched (v); }
static bool edges (double const* v) { return tone (v) && v[TO::Wave] > 2.5; }
static double other (double v, double) { return v < .5; }

std::vector<Spot>
spots ()
{
	std::vector<Spot> l;
	const auto        add = [&] (Spot s, bool (*when) (double const*), double (*then) (double, double) = 0) {
		s.when = when;
		s.then = then;
		l.push_back (s);
	};
	add ({ Spot::Choice, 0, 0, 0, TO::SweepOn, 234, 38, 0 }, 0);
	add ({ Spot::Choice, 234, 0, 0, TO::SweepOn, 234, 38, 1 }, 0);
	for (int i = 0; i < 5; ++i) {
		add ({ Spot::Choice, 21 + 59. * i, 88, 0, TO::Wave, 59, 56, (double) i }, tone);
	}
	add ({ Spot::Choice, 124, 200, 0, TO::Decorrelated, 30, 21 }, noisy, other);
	add ({ Spot::Choice, 241, 200, 0, TO::AntiAlias, 30, 21 }, edges, other);
	add ({ Spot::Knob, 401, 135, 30, TO::Frequency }, pitched);
	add ({ Spot::Knob, 68, 134, 30, TO::SweepTime }, sweep);
	add ({ Spot::Knob, 188, 134, 30, TO::SweepStart }, sweep);
	add ({ Spot::Knob, 290, 134, 30, TO::SweepEnd }, sweep);
	add ({ Spot::Choice, 360, 84, 0, TO::SweepRepeat, 86, 18 }, sweep, other);
	add ({ Spot::Choice, 389, 105, 0, TO::SweepTrigger, 27, 20 }, sweep, other);
	add ({ Spot::Choice, 24, 200, 0, TO::SweepMode, 90, 18 }, sweep, other);
	add ({ Spot::Knob, 526, 135, 32, TO::Level }, 0);
	add ({ Spot::Choice, 500, 200, 0, TO::Dim, 52, 21 }, 0, other);
	return l;
}

static void
sign (Canvas& c, int wave, double x, double y, Color k)
{
	double px = 0, py = 0;
	for (int i = 0; i <= 36; ++i) {
		static const double noise[] = { 0, .2, -.3, .5, -.6, .4, -.8, .9, -.5, .7, -.9, .3, -.4, .6, -.2, .3, -.1, .1, 0 };
		const double        u = i / 36.;
		double              h = 0, at = -9 + 18 * u;
		switch (wave) {
			case 0: h = sin (2 * M_PI * u); break;
			case 1: h = .8 * noise[i / 2]; break;
			case 2: h = .7 * sin (4 * M_PI * u) * (.5 + .5 * sin (M_PI * u)); break;
			case 3: h = u < .04 ? -1 : u < .36 ? 1 : u < .7 ? -1 : u < .96 ? 1 : -1; break;
			default: h = -.7 + 1.7 * std::max (0., 1 - fabs (fmod (u * 3, 1) - .5) * 5);
		}
		if (i) {
			c.line (px, py, x + at, y - 4.5 * h, k, 1.1);
		}
		px = x + at;
		py = y - 4.5 * h;
	}
}

void
paint (Canvas& c, Look const& l)
{
	double const* v    = l.values;
	const auto    part = [&] (int i) { return params[i].unit01 (v[i]); };
	const auto    text = [&] (int i) { return params[i].text (v[i]); };
	const bool    t    = tone (v);
	const Color   d    = Blue::dim;
	Blue::ground (c, 583, 253);
	c.rect (0, 0, 234, 38, t ? 0x1c3048ff : 0x44607eff);
	c.rect (234, 0, 234, 38, t ? 0x44607eff : 0x1c3048ff);
	Blue::word (c, "TEST TONE", 116, 19, 21, t ? Blue::green : d);
	Blue::word (c, "SINE SWEEP", 350, 19, 21, t ? d : Blue::green);
	c.line (468, 50, 468, 239, 0x1c2c40ff, 1.2);

	const auto dial = [&] (int p, char const* name, double x, double y, double r, char const* a, char const* b, bool live, std::string const& s, double u) {
		Blue::word (c, name, x, y - 59, 12.5, live ? d : Blue::off);
		Blue::value (c, s, x, y - 42, live);
		Blue::knob (c, x, y, r, u, 0, live);
		Blue::word (c, a, x - 16, y + r + 9, 9.5, live ? d : Blue::off);
		Blue::word (c, b, x + 16, y + r + 9, 9.5, live ? d : Blue::off);
		(void) p;
	};
	if (t) {
		static char const* const names[][2] = { { "Sine", "Wave" }, { "White", "Noise" }, { "Pink", "Noise" }, { "Square", "Wave" }, { "Needle", "Pulse" } };
		const int wave = (int) (v[TO::Wave] + .5);
		Blue::word (c, "Generator", 168, 77, 12.5, d);
		for (int i = 0; i < 5; ++i) {
			const double x = 21 + 59 * i;
			c.rect (x, 88, 58, 21, i == wave ? 0x142434ff : 0x3e5672ff, 1.5);
			sign (c, i, x + 29, 98.5, i == wave ? Blue::green : 0xb4c4d4ff);
			Blue::word (c, names[i][0], x + 29, 120, 12, i == wave ? Blue::green : d);
			Blue::word (c, names[i][1], x + 29, 134, 12, i == wave ? Blue::green : d);
		}
		Blue::word (c, "Decorrelated", 139, 189, 12.5, noisy (v) ? d : Blue::off);
		Blue::button (c, 125, 200, 28, 21, v[TO::Decorrelated] > .5 ? "ON" : "OFF", v[TO::Decorrelated] > .5, noisy (v));
		Blue::word (c, "Anti Aliased", 256, 189, 12.5, edges (v) ? d : Blue::off);
		Blue::button (c, 242, 200, 28, 21, v[TO::AntiAlias] > .5 ? "ON" : "OFF", v[TO::AntiAlias] > .5, edges (v));
		/* a note may have moved it */
		const double hz = l.lights && l.lights[0] > 0 && l.grab < 0 ? l.lights[0] : v[TO::Frequency];
		char         s[24];
		snprintf (s, sizeof (s), hz < 1000 ? "%.2f Hz" : "%.1f Hz", hz);
		dial (TO::Frequency, "Frequency", 401, 135, 28, "20", "20 k", pitched (v), s, params[TO::Frequency].unit01 (hz));
	} else {
		dial (TO::SweepTime, "Time", 68, 134, 28, "1", "30", true, text (TO::SweepTime), part (TO::SweepTime));
		dial (TO::SweepStart, "Start Frequency", 188, 134, 27, "20", "20 k", true, text (TO::SweepStart), part (TO::SweepStart));
		dial (TO::SweepEnd, "End Frequency", 290, 134, 28, "20", "20 k", true, text (TO::SweepEnd), part (TO::SweepEnd));
		const auto more = [&] (double x, double y) { /* there is something else to choose */
			c.line (x - 2.5, y - 2, x, y - 5, Blue::green, 1);
			c.line (x, y - 5, x + 2.5, y - 2, Blue::green, 1);
			c.line (x - 2.5, y + 2, x, y + 5, Blue::green, 1);
			c.line (x, y + 5, x + 2.5, y + 2, Blue::green, 1);
		};
		Blue::word (c, "Trigger", 402, 76, 12.5, d);
		Blue::word (c, text (TO::SweepRepeat), 397, 93, 15, Blue::green);
		more (v[TO::SweepRepeat] > .5 ? 441 : 427, 93);
		Blue::button (c, 389, 105, 27, 20, v[TO::SweepRepeat] > .5 ? "\xe2\x88\x9e" : "+1", v[TO::SweepTrigger] > .5 && v[TO::SweepRepeat] > .5);
		Blue::word (c, "Sweep Mode", 68, 192, 12.5, d);
		Blue::word (c, text (TO::SweepMode), 63, 208, 15, Blue::green);
		more (v[TO::SweepMode] > .5 ? 110 : 92, 208);
		Blue::word (c, "Frequency", 238, 192, 12.5, d);
		char s[24] = "--";
		if (l.lights && l.lights[1] > 0) {
			snprintf (s, sizeof (s), "%.0f Hz", l.lights[1]);
		}
		Blue::value (c, s, 238, 209);
	}
	Blue::word (c, "Level", 526, 77, 12.5, d);
	Blue::value (c, text (TO::Level), 526, 93);
	Blue::knob (c, 526, 135, 28, part (TO::Level), 0);
	Blue::word (c, "0", 554, 159, 9.5, d);
	Blue::word (c, "-96", 511, 171, 9.5, d);
	Blue::word (c, "6", 540, 171, 9.5, d);
	Blue::button (c, 500, 200, 52, 21, "DIM", v[TO::Dim] > .5);
}

} // namespace OL
