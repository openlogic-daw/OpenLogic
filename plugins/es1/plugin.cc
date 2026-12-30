/*
 * OpenLogic - ES1: its controls and its window
 *
 * The places are those of ES1 in Logic Pro 13 at 200 %.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "../comun/panel.h"
#include "engine.h"

namespace OL {

/* ---- controls ---- */

static std::string
wave_name (double v)
{
	if (v < .5) {
		return "Triangle";
	}
	if (v < 1.5) {
		return "Sawtooth";
	}
	char s[24];
	snprintf (s, sizeof (s), "Pulse %.0f%%", 50 - (v - 2) / 2);
	return s;
}

static std::string
rate_name (double v)
{
	static char const* const notes[] = { "32 bars", "16 bars", "8 bars", "4 bars", "2 bars", "1/1", "1/2", "1/4", "1/4 T", "1/8", "1/8 T", "1/16", "1/16 T", "1/32" };
	if (v < 0) {
		return notes[ES1::rate_note (v)];
	}
	char s[24];
	snprintf (s, sizeof (s), "%.2f Hz", ES1::rate_hz (v));
	return s;
}

static std::string
time_name (double v)
{
	const double ms = ES1::mod_ms (v);
	if (fabs (ms) < .5) {
		return "Off";
	}
	char s[24];
	snprintf (s, sizeof (s), "%.0f ms", ms);
	return s;
}

static char const* const routes = "Pitch|Pulse Width|Mix|Cutoff|Resonance|Volume|Filter FM|LFO Amp";

static Param const params[ES1::n_params] = {
	{ "Tune", "ct", -50, 50, 0, 1, 0, 0, 1 },
	{ "Glide", "ms", 0, 5000, 0, 3, 0, 0, 1 },
	{ "Osc Mix", "%", 0, 100, 47, 1, 0, 0, 0 },
	{ "Drive", "%", 0, 100, 34, 1, 0, 0, 0 },
	{ "Mod Env Time", "", -100, 100, 0, 1, 0, 0, 0, time_name },
	{ "Mod Env Vel. Min", "%", 0, 100, 0, 1, 0, 0, 1 },
	{ "Mod Env Vel. Max", "%", 0, 100, 15.079, 1, 0, 0, 1 },
	{ "Resonance", "%", 0, 100, 37.007, 1, 0, 0, 1 },
	{ "Release", "ms", 0, 10000, 4.04, 4.1, 0, 0, 1 },
	{ "Attack", "ms", 0, 10000, .797, 4.1, 0, 0, 1 },
	{ "Cutoff", "%", 0, 100, 37.795, 1, 0, 0, 1 },
	{ "Decay", "ms", 0, 10000, 645, 4.1, 0, 0, 1 },
	{ "Sustain", "%", 0, 100, 37.7, 2.1, 0, 0, 1 },
	{ "ADSR Vel. Min", "%", -100, 100, 3.174, 1, 0, 0, 1 },
	{ "ADSR Vel. Max", "%", -100, 100, 50.793, 1, 0, 0, 1 },
	{ "Waveform", "", 0, 101, 1, 1, 101, 0, 0, wave_name },
	{ "Sub Osc Wave", "", 0, 6, 1, 1, 6, "-1 Oct (PW 50%)|-2 Oct (PW 25%)|-2 Oct (PW 50%)|-2 Oct (Wave 1)|-2 Oct (Wave 2)|Off|Noise", 0 },
	{ "Octave", "", 0, 4, 3, 1, 4, "32'|16'|8'|4'|2'", 0 },
	{ "Filter Mode", "", 0, 3, 2, 1, 3, "12 dB|18 dB|24 Fat|24 dB", 0 },
	{ "Key Follow", "%", 0, 100, 50, 1, 0, 0, 0 },
	{ "Amp Mode", "", 0, 2, 1, 1, 2, "AR|ADSR|R", 0 },
	{ "Amp Vel. Min", "%", 0, 100, 22.047, 1, 0, 0, 1 },
	{ "Amp Vel. Max", "%", 0, 100, 61.417, 1, 0, 0, 1 },
	{ "Mod Env Destination", "", 0, 7, 6, 1, 7, routes, 0 },
	{ "LFO Destination", "", 0, 5, 0, 1, 5, "Pitch|Pulse Width|Mix|Cutoff|Resonance|Volume", 0 },
	{ "LFO Wave", "", 0, 5, 0, 1, 5, "Triangle|Saw Down|Saw Up|Square|Sample & Hold|Random", 0 },
	{ "LFO Wheel Min", "%", 0, 100, 2.362, 1, 0, 0, 1 },
	{ "LFO Wheel Max", "%", 0, 100, 25.196, 1, 0, 0, 1 },
	{ "Analog", "%", 0, 100, 30, 1, 0, 0, 0 },
	{ "PB Range Up", "", 0, 24, 2, 1, 24, 0, 0 },
	{ "Out Level", "dB", -60, 6, -3, .5, 0, 0, 1 },
	{ "Voices", "", 0, 19, 15, 1, 19, "1|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16|32|64|Legato|full", 0 },
	{ "Chorus", "", 0, 3, 0, 1, 3, "Off|C1|C2|Ens", 0 },
	{ "Rate", "", -100, 100, 63.383, 1, 0, 0, 0, rate_name },
	{ "PB Range Down", "", 0, 25, 0, 1, 25, "Linked|0|1|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16|17|18|19|20|21|22|23|24", 0 },
	{ "Filter Boost", "", 0, 1, 0, 1, 1, "Off|On", 0 },
};

static const int W = 1232, H = 742; ///< of the panel, twice the window at 100 %

About const&
about ()
{
	static const About a = { "ES1", "0.1.0", { 0x4F4C4553, 0x31000001, 0x2D8C61F4, 0x97B3E05A }, params, ES1::n_params, W / 2., H / 2., 1.25 };
	return a;
}

class Es1Sound : public Sound
{
public:
	Es1Sound (double rate) : _e (rate) {}
	void set_params (double const* p) { _e.set_params (p); }
	void note_on (int k, double v) { _e.note_on (k, v); }
	void note_off (int k) { _e.note_off (k); }
	void bend (double v) { _e.bend (v); }
	void wheel (double v) { _e.wheel (v); }
	void pedal (bool yn) { _e.pedal (yn); }
	void tempo (double v) { _e.tempo (v); }
	void silence () { _e.silence (); }
	void run (float* l, float* r, uint32_t n) { _e.run (l, r, n); }

private:
	ES1::Engine _e;
};

std::unique_ptr<Sound>
make_sound (double rate)
{
	return std::unique_ptr<Sound> (new Es1Sound (rate));
}

/* ---- where things are ---- */

/** the slider of Glide and those of the envelope */
struct Rail {
	double x;
	int    param;
};
static Rail const   rails[] = { { 47, ES1::Glide }, { 1000, ES1::Attack }, { 1061, ES1::Decay }, { 1122, ES1::Sustain }, { 1186, ES1::Release } };
static const double rail_top = 446, rail_low = 572;
/** the numbers below */
static Rail const   numbers[] = { { 98, ES1::Tune }, { 305, ES1::Analog }, { 512, ES1::BendUp }, { 719, ES1::Volume }, { 926, ES1::Voices }, { 1133, ES1::Chorus } };
static const double foot[] = { 128, 164, 201, 238, 276, 313 }, amp[] = { 164, 202, 239, 275 };
static const double route[] = { 441, 465, 489, 512, 536, 559, 582, 606 };

std::vector<Spot>
spots ()
{
	std::vector<Spot> l;
	const auto        fader = [&] (double x, double y, double w, double h, int p, double track, int also = -1) {
		Spot s = { Spot::Fader, x / 2, y / 2, track / 2, p, w / 2, h / 2 };
		s.also = also;
		l.push_back (s);
	};
	const auto button = [&] (double x, double y, double w, double h, int p, double worth) { l.push_back ({ Spot::Choice, x / 2, y / 2, 0, p, w / 2, h / 2, worth }); };
	const auto knob   = [&] (double x, double y, double r, int p) { l.push_back ({ Spot::Knob, x / 2, y / 2, r / 2, p }); };
	knob (226, 119, 58, ES1::Wave);
	knob (228, 314, 56, ES1::SubWave);
	for (int i = 0; i < 5; ++i) {
		button (0, foot[i], 81, foot[i + 1] - foot[i], ES1::Octave, 4 - i);
	}
	fader (322, 112, 52, 214, ES1::Mix, -196);
	fader (468, 140, 66, 156, ES1::Drive, 140);
	button (541, 143, 74, 74, ES1::FilterMode, 3);
	button (615, 143, 74, 74, ES1::FilterMode, 2);
	button (541, 217, 74, 74, ES1::FilterMode, 1);
	button (615, 217, 74, 74, ES1::FilterMode, 0);
	knob (615, 84, 58, ES1::Cutoff);
	knob (615, 356, 60, ES1::Resonance);
	fader (694, 140, 70, 156, ES1::Key, 140);
	fader (786, 98, 74, 244, ES1::AdsrMin, 250, ES1::AdsrMax);
	button (866, 207, 24, 24, ES1::AdsrMin, 0);
	fader (1034, 122, 56, 194, ES1::AmpMin, 194, ES1::AmpMax);
	for (int i = 0; i < 3; ++i) {
		button (1126, amp[i], 106, amp[i + 1] - amp[i], ES1::AmpMode, i);
	}
	for (auto const& r : rails) {
		fader (r.x - 24, rail_top - 8, 48, rail_low - rail_top + 18, r.param, rail_low - rail_top);
	}
	knob (191, 523, 66, ES1::LfoWave);
	knob (382, 522, 62, ES1::Rate);
	fader (506, 478, 36, 128, ES1::WheelMin, 128, ES1::WheelMax);
	fader (690, 478, 34, 128, ES1::ModMin, 128, ES1::ModMax);
	for (int i = 0; i < 8; ++i) {
		if (i < 6) {
			button (543, route[i] - 12, 73, 23, ES1::LfoTo, i);
		}
		button (616, route[i] - 12, 73, 23, ES1::ModTo, i);
	}
	knob (849, 520, 64, ES1::ModTime);
	for (auto const& n : numbers) {
		fader (n.x - 48, 670, 96, 52, n.param, n.param == ES1::Chorus ? 90 : 240);
	}
	return l;
}

/* ---- the panel ---- */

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

/** where the green ends */
static double
shore (double x)
{
	const double u = (x - 616) / 616;
	return 415 - 46 * u * u;
}

static double
bump (double x, double y)
{
	return .8 * grain (x / 9, y / 9, 1) + grain (x / 4.6, y / 4.6, 2) + .5 * grain (x / 2.3, y / 2.3, 3);
}

/** a line cut in the green: its dark side and its bright one, from how far it is */
static double
cut (double d)
{
	return -.2 * exp (-(d + .8) * (d + .8) / 1.6) + .16 * exp (-(d - 1.4) * (d - 1.4) / 1.6);
}

/** how much light has the green, 1 is as it is */
static double
green_at (double x, double y)
{
	double l = .94 - .1 * (x / W) + .05 * (bump (x, y) - bump (x - 1.6, y - 1.6));

	/* the hollow of the oscillator, that closes towards the filter */
	const double s = std::max (0., (x - 310) / 230), s2 = pow (s, 1.7);
	const double a = 120 + 58 * s2, b = 317 - 58 * s2;
	if (x < 560) {
		const double in = step (-1.5, 1.5, y - a) * step (-1.5, 1.5, b - y);
		const double lum = .92 + .15 * exp (-pow ((x - 405) / 70, 2)) - .56 * step (440, 560, x) + .05 * (bump (x, y) - bump (x - 1.6, y - 1.6));
		l += (lum - l) * in * step (120, 330, x);
		l += .3 * cut (y - a) * (x > 290 ? 1.6 : 0) - .3 * cut (y - b) * (x > 290 ? 1.6 : 0);
	}
	/* that of the amplifier, much wider and dark at the filter */
	if (x > 640) {
		const double u = (x - 690) / 540., c = 217 - 172 * step (0, .62, u) - 34, e = 217 + 168 * step (0, .55, u) + 34;
		const double in = step (-7, 7, y - c) * step (-7, 7, e - y);
		const double lum = .5 + .1 * step (700, 640, x) + .42 * step (850, 1190, x) + .05 * (bump (x, y) - bump (x - 1.6, y - 1.6));
		l += (lum - l) * in;
		/* and what is lit inside */
		const double d = std::max (disc (x, y, 1002, 217, 101), x - 1042);
		l += (1.12 - .32 * step (930, 1050, x) + .05 * (bump (x, y) - bump (x - 1.6, y - 1.6)) - l) * step (4, -5, d);
	}
	/* around the filter, and what is above and below it */
	const double dome = disc (x, y, 615, 118, 93), bowl = disc (x, y, 615, 318, 82), ring = disc (x, y, 615, 217, 96);
	const double all  = std::min (ring, std::min (y < 150 ? dome : 1e3, y > 290 ? bowl : 1e3));
	l += (1.05 - .16 * step (520, 710, x) + .04 * (bump (x, y) - bump (x - 1.6, y - 1.6)) - l) * step (1.2, -1.2, all);
	l += 1.3 * cut (all);
	l -= .34 * step (14, 0, disc (x, y, 622, 226, 96)) * step (-1, 1, all);

	/* the knobs of the oscillators */
	for (int i = 0; i < 2; ++i) {
		const double cx = i ? 228 : 226, cy = i ? 314 : 119, d = disc (x, y, cx, cy, 88), k = hypot (x - cx, y - cy);
		if (i ? y < 316 : y > 122) {
			l += 1.2 * cut (d);
		}
		l -= .62 * step (56, 50, k) * step (41, 46, k);
		if (k < 46) {
			const double light = -((x - cx) * .5 + (y - cy) * .86) / 44;
			l = .56 + .3 * light + .26 * step (34, 43, k) * light;
		}
	}
	/* the line that goes around everything */
	const double u = (x - 616) / 616, top = 22 + 34 * u * u;
	const double corner = box (x, y, 15, top, W - 17, 900, 60);
	l += 1.1 * cut (corner);
	/* the edge, in the shadow */
	return l - .4 * step (26, 0, shore (x) - y) + .1 * step (3, 0, fabs (y - shore (x) + 26));
}

static double
dark_at (double x, double y)
{
	const auto   wave = [] (double v) { v = fabs (v - floor (v) - .5); return step (.12, 0, .5 - v); };
	const double p = wave ((x + 1.75 * y) / 29), q = wave ((x - 1.75 * y) / 29);
	double       l = .92 + .1 * (y - 400) / 340 + .03 * grain (x / 2, y / 2, 7) - .16 * p - .1 * q + .1 * wave ((x + 1.75 * y) / 29 + .1);
	l -= .75 * step (30, 0, y - shore (x));
	/* the lines around each part */
	const auto round_line = [&] (double x0, double x1, double y1) {
		const double d = box (x, y, x0, 200, x1, y1, 26);
		return y > shore (x) + 14 ? .55 * exp (-d * d / 2.4) - .5 * exp (-(d + 2.6) * (d + 2.6) / 3) : 0;
	};
	if (x < 543) {
		l += x < 84 ? round_line (17, 700, 639) : 0;
		l += x >= 84 ? round_line (17, 538, 639) : 0;
		l += y > 440 && y < 612 ? .4 * exp (-(x - 84) * (x - 84) / 2.4) - .5 * exp (-(x - 81) * (x - 81) / 4.) : 0;
	} else if (x > 689) {
		l += round_line (694, 1214, 639);
		l += y > 440 && y < 612 ? .4 * exp (-(x - 966) * (x - 966) / 2.4) - .5 * exp (-(x - 963) * (x - 963) / 4.) : 0;
	}
	l -= .6 * exp (-(y - 651) * (y - 651) / 5);
	const double d = box (x, y, 17, 664, W - 17, 729, 24);
	l += .5 * exp (-d * d / 2.4) - .5 * exp (-(d + 2.6) * (d + 2.6) / 3);
	return l;
}

static Picture const&
panel ()
{
	static Picture p;
	if (p.w) {
		return p;
	}
	p.w = W;
	p.h = H;
	p.bgra.resize (W * H);
	const auto put = [] (double r, double g, double b) {
		const auto c = [] (double v) { return (uint32_t) std::max (0., std::min (255., v)); };
		return 0xff000000u | c (r) << 16 | c (g) << 8 | c (b);
	};
	for (int y = 0; y < H; ++y) {
		for (int x = 0; x < W; ++x) {
			const double g = std::max (.08, green_at (x, y)), over = std::max (0., g - 1), on = step (.8, -.8, y - shore (x));
			const double d = std::max (.1, dark_at (x, y));
			/* the dark boxes of the choices */
			const double boxes = std::min (box (x, y, -20, 127, 81, 314, 12), std::min (box (x, y, 1123, 160, W + 20, 277, 12), disc (x, y, 615, 217, 80)));
			double       r[3] = { (104 + 14 * g) * g + 150 * over, 200 * g + 80 * over, 10 * g * g + 110 * over };
			const double v[3] = { 38 * d, 62 * d, 56 * d };
			for (int i = 0; i < 3; ++i) {
				r[i] = v[i] + (r[i] - v[i]) * on;
			}
			const double in = step (.8, -.8, boxes), rim = .35 * step (4, 0, fabs (boxes));
			for (int i = 0; i < 3; ++i) {
				static const double iron[] = { 26, 36, 38 };
				r[i] = r[i] * (1 - rim * (1 - in)) + (iron[i] * (.8 + .3 * grain (x / 1.7, y / 1.7, 5) * .3) - r[i]) * in;
			}
			p.bgra[y * W + x] = put (r[0], r[1], r[2]);
		}
	}
	return p;
}

/* ---- the window ---- */

static char const* const face = "Bahnschrift";
static const Color       ink = 0x1c3400f0, mint = 0x18e08cff, haze = 0x5b8a7cff, blue = 0x2c9cf4ff, sky = 0x9ad8ffff;

/** everything below is in the points of the panel */
struct Pen {
	Canvas& c;

	void line (double x0, double y0, double x1, double y1, Color k, double w = 2) { c.line (x0 / 2, y0 / 2, x1 / 2, y1 / 2, k, w / 2); }
	void word (std::string const& s, double x, double y, double size, Color k, Align at = Center, bool bold = false, double turn = 0) { c.text (s, x / 2, y / 2, size / 2, k, at, face, false, bold, turn); }
	void path (std::initializer_list<std::pair<double, double>> l, double x, double y, Color k, double w = 2.4)
	{
		auto a = l.begin ();
		for (auto b = a + 1; b != l.end (); a = b++) {
			line (x + a->first, y + a->second, x + b->first, y + b->second, k, w);
		}
	}
	/** part of a circle, from one angle to the other: 0 is above, and it goes as the clock */
	void arc (double x, double y, double r, double from, double to, Color k, double w)
	{
		const int n = std::max (2, (int) (fabs (to - from) / 4));
		for (int i = 0; i < n; ++i) {
			const double a = (from + (to - from) * i / n) * M_PI / 180, b = (from + (to - from) * (i + 1.06) / n) * M_PI / 180;
			line (x + r * sin (a), y - r * cos (a), x + r * sin (b), y - r * cos (b), k, w);
		}
	}
	void ticks (double x, double y, double r, double from, double to, int n, double size, Color k)
	{
		for (int i = 0; i <= n; ++i) {
			const double a = (from + (to - from) * i / n) * M_PI / 180, e = r + (i % 5 ? size * .6 : size);
			line (x + r * sin (a), y - r * cos (a), x + e * sin (a), y - e * cos (a), k, 1.4);
		}
	}
	/** a triangle with its point in x, y, that looks to @p angle */
	void point (double x, double y, double angle, double size, Color dark, Color light)
	{
		const double a = angle * M_PI / 180, dx = sin (a), dy = -cos (a);
		for (int pass = 0; pass < 2; ++pass) {
			const double s = pass ? size - 3 : size + 1, back = pass ? 2 : -1;
			for (double t = 0; t <= s; t += .9) {
				const double w = t * .52, cx = x - dx * (t + back), cy = y - dy * (t + back);
				line (cx - dy * w, cy + dx * w, cx + dy * w, cy - dx * w, pass ? light : dark, 1.9);
			}
		}
	}
	/** letters of the same green, as if they were cut */
	void stamp (char const* s, double x, double y, double size)
	{
		word (s, x + 1.2, y + 1.6, size, 0xb8f040b0, Center, true);
		word (s, x - .8, y - .8, size, 0x2a4a00d0, Center, true);
		word (s, x, y, size, 0x6fae08ff, Center, true);
	}
};

void
paint (Canvas& c, Look const& l)
{
	c.picture (panel (), 0, 0, W / 2., H / 2.);
	Pen        p { c };
	const auto part = [&] (int i) { return params[i].unit01 (l.values[i]); };
	const auto is   = [&] (int i, int v) { return (int) (l.values[i] + .5) == v; };

	/* ---- the green ---- */
	static char const* const feet[]  = { "2'", "4'", "8'", "16'", "32'" };
	static char const* const kinds[] = { "AGateR", "ADSR", "GateR" };
	for (int i = 0; i < 5; ++i) {
		const bool on = is (ES1::Octave, 4 - i);
		c.rect (16 / 2., (foot[i] + 1.5) / 2, 32, (foot[i + 1] - foot[i] - 3) / 2, on ? blue : (Color) 0x4a5a5cff, 1.5);
		c.rect (16 / 2., (foot[i] + 1.5) / 2, 32, 7, on ? 0x90d8ff80 : 0xffffff18, 1.5);
		p.word (feet[i], 48, (foot[i] + foot[i + 1]) / 2, 22, on ? 0x001830ff : 0x101a1cff, Center, true);
	}
	for (int i = 0; i < 3; ++i) {
		const bool on = is (ES1::AmpMode, i);
		c.rect (1130 / 2., (amp[i] + 1.5) / 2, 42.5, (amp[i + 1] - amp[i] - 3) / 2, on ? blue : (Color) 0x4a5a5cff, 1.5);
		c.rect (1130 / 2., (amp[i] + 1.5) / 2, 42.5, 7, on ? 0x90d8ff80 : 0xffffff18, 1.5);
		p.word (kinds[i], 1173, (amp[i] + amp[i + 1]) / 2, 20, on ? 0x001830ff : 0x101a1cff, Center, true);
	}
	p.stamp ("Oscillator", 149, 217, 24);
	p.stamp ("Amplifier", 972, 217, 24);

	p.word ("Wave", 309, 102, 21, ink, Left);
	p.word ("Mix", 306, 217, 21, ink);
	p.word ("Sub", 343, 337, 21, ink);
	p.word ("full", 465, 157, 18, ink);
	p.word ("Drive", 446, 217, 21, ink);
	p.word ("0", 472, 286, 18, ink);
	p.word ("1", 754, 157, 18, ink);
	p.word ("Key", 779, 217, 21, ink);
	p.word ("0", 754, 286, 18, ink);
	p.word ("0", 513, 111, 18, ink);
	p.word ("Cutoff", 616, 101, 22, ink);
	p.word ("open", 733, 111, 18, ink);
	p.word ("0", 534, 323, 18, ink);
	p.word ("full", 703, 323, 18, ink);
	p.word ("Resonance", 616, 396, 21, ink);
	p.word ("+", 788, 106, 20, ink);
	p.word ("-", 788, 331, 22, ink);
	p.word ("ADSR via Vel", 902, 334, 21, ink);
	p.word ("full", 1016, 137, 18, ink);
	p.word ("0", 1022, 303, 18, ink);
	p.word ("Level via Vel", 1146, 303, 21, ink);

	/* what each place of the knobs is */
	const Color old = 0x223c00f0;
	p.path ({ { -9, 6 }, { 0, -7 }, { 9, 6 } }, 175, 171, old);
	p.path ({ { -9, 7 }, { -9, -7 }, { 9, 7 } }, 153, 122, old);
	p.path ({ { -13, 7 }, { -7, 7 }, { -7, -7 }, { 6, -7 }, { 6, 7 }, { 13, 7 } }, 172, 70, old);
	p.path ({ { -13, 7 }, { -5, 7 }, { -5, -7 }, { 3, -7 }, { 3, 7 }, { 13, 7 } }, 277, 171, old);
	p.path ({ { -13, 6 }, { -13, -6 }, { -7, -6 }, { -7, 6 }, { -2, 6 }, { -2, -6 }, { 4, -6 }, { 4, 6 }, { 9, 6 }, { 9, -6 }, { 13, -6 } }, 157, 292, old);
	p.path ({ { -13, 6 }, { -13, -6 }, { -6, -6 }, { -6, 6 }, { 6, 6 }, { 6, -6 }, { 13, -6 } }, 195, 251, old);
	p.path ({ { -13, 6 }, { -7, 6 }, { -7, -6 }, { 6, -6 }, { 6, 6 }, { 13, 6 } }, 260, 251, old);
	p.path ({ { -13, -6 }, { -6, -6 }, { -6, -1 }, { 1, -1 }, { 1, 2 }, { 7, 2 }, { 7, 6 }, { 13, 6 }, { 13, -6 } }, 295, 292, old);
	p.path ({ { -13, -6 }, { -6, -6 }, { -6, 4 }, { 1, 4 }, { 1, -3 }, { 7, -3 }, { 7, 6 }, { 13, 6 }, { 13, -6 } }, 295, 343, old);
	p.word ("OFF", 264, 383, 18, old);
	p.path ({ { -11, 2 }, { -8, -6 }, { -5, 7 }, { -2, -4 }, { 0, 5 }, { 3, -8 }, { 5, 6 }, { 8, -5 }, { 11, 7 } }, 191, 380, old, 2);
	const double wave = l.values[ES1::Wave], turn = wave < 1.5 ? -135 + 45 * wave : -45 + 180 * (wave - 2) / 99, sub = -67.5 + 45 * l.values[ES1::SubWave];
	p.ticks (226, 119, 50, -45, 135, 9, 7, old);
	p.point (226 + 38 * sin (turn * M_PI / 180), 119 - 38 * cos (turn * M_PI / 180), turn, 34, 0x0a3050c0, sky);
	p.point (228 + 38 * sin (sub * M_PI / 180), 314 - 38 * cos (sub * M_PI / 180), sub, 34, 0x0a3050c0, sky);

	/* a dark track, and in blue as far as it goes */
	const Color track = 0x3c4a50ff, edge = 0x16240cff;
	const auto  bar = [&] (double x, double from, double to, bool blue_one) { p.line (x, from, x, to, blue_one ? blue : track, blue_one ? 5 : 9); };
	const double mix = 120 + 1.96 * l.values[ES1::Mix];
	p.line (343, 118, 343, 318, edge, 3);
	bar (365, 118, 318, false);
	bar (365, mix, 316, true);
	for (int i = 0; i <= 10; ++i) {
		p.line (350, 120 + 19.6 * i, i % 5 ? 355 : 359, 120 + 19.6 * i, edge, 1.4);
	}
	p.point (361, mix, 90, 28, 0x0a3050c0, blue);

	const auto side = [&] (double r, double from, double to, double at, double low, bool left) {
		const double z = left ? -1 : 1;
		p.arc (615, 217, r, z * (90 + from), z * (90 - to), track, 9);
		p.arc (615, 217, r, z * (90 + low), z * (90 - at), blue, 5);
	};
	const double drive = -35 + 67 * part (ES1::Drive), key = -35 + 67 * part (ES1::Key);
	side (106, 36, 33, drive, 35, true);
	p.arc (615, 217, 133, -126, -57, edge, 3);
	p.ticks (615, 217, 114, -125, -58, 10, 9, edge);
	p.point (615 - 112 * cos (drive * M_PI / 180), 217 - 112 * sin (drive * M_PI / 180), 90 + drive, 28, 0x0a3050c0, blue);
	side (106, 36, 33, key, 35, false);
	p.arc (615, 217, 133, 57, 126, edge, 3);
	p.ticks (615, 217, 114, 58, 125, 10, 9, edge);
	p.point (615 + 112 * cos (key * M_PI / 180), 217 - 112 * sin (key * M_PI / 180), -90 - key, 28, 0x0a3050c0, sky);

	const double cut_ = -90 + 180 * part (ES1::Cutoff), res = 270 - 180 * part (ES1::Resonance);
	p.arc (615, 118, 76, -92, 92, track, 10);
	p.arc (615, 118, 76, -90, cut_, blue, 5);
	p.arc (615, 118, 57, -90, 90, edge, 2.4);
	p.ticks (615, 118, 82, -90, 90, 10, 7, edge);
	p.point (615 + 72 * sin (cut_ * M_PI / 180), 118 - 72 * cos (cut_ * M_PI / 180), cut_, 28, 0x0a3050c0, sky);
	p.arc (615, 318, 46, 268, 92, track, 9);
	p.arc (615, 318, 46, 270, res, blue, 5);
	p.arc (615, 318, 62, 268, 92, edge, 2.4);
	p.ticks (615, 318, 52, 270, 90, 10, 7, edge);
	p.point (615 + 50 * sin (res * M_PI / 180), 318 - 50 * cos (res * M_PI / 180), res + 180, 28, 0x0a3050c0, sky);

	/* from the least to the most, by how strong the note is */
	const double lo = 32 * l.values[ES1::AdsrMin] / 100, hi = 32 * l.values[ES1::AdsrMax] / 100;
	p.arc (615, 217, 204, 57, 123, track, 9);
	p.arc (615, 217, 204, 90 - std::min (lo, 0.), 90 - std::max (hi, 0.), blue, 5);
	p.arc (615, 217, 238, 57, 123, edge, 3);
	p.ticks (615, 217, 212, 58, 122, 20, 11, edge);
	p.arc (615, 217, 229, 90 - lo, 90 - hi, 0x58ccf0ff, 12);
	p.point (615 + 229 * cos ((hi + 3.6) * M_PI / 180), 217 - 229 * sin ((hi + 3.6) * M_PI / 180), -hi, 26, 0x0a3050c0, blue);
	p.point (615 + 229 * cos ((lo - 3.6) * M_PI / 180), 217 - 229 * sin ((lo - 3.6) * M_PI / 180), 180 - lo, 26, 0x0a3050c0, sky);
	c.frame (867 / 2., 208 / 2., 11, 11, 0x24400090, 1, 1.5);
	p.word ("0", 878, 219, 17, ink);
	const auto level = [&] (double v) { return 316 - 1.94 * v; };
	const double soft = level (l.values[ES1::AmpMin]), loud = level (l.values[ES1::AmpMax]);
	bar (1042, 120, 318, false);
	bar (1042, std::min (soft, loud), 316, true);
	p.line (1073, 120, 1073, 318, edge, 3);
	for (int i = 0; i <= 10; ++i) {
		p.line (1050, 122 + 19.4 * i, i % 5 ? 1055 : 1059, 122 + 19.4 * i, edge, 1.4);
	}
	p.line (1072, soft, 1072, loud, 0x58ccf0ff, 14);
	p.point (1050, loud, -90, 28, 0x0a3050c0, blue);
	p.point (1050, soft, -90, 28, 0x0a3050c0, blue);

	/* the four filters */
	struct { int mode; double from, x, y; char const *a, *b; double turn; } const quarter[] = {
		{ 3, -90, 574, 176, "24dB", "classic", -48 }, { 2, 0, 656, 176, "24dB", "fat", 48 }, { 1, 180, 577, 257, "18dB", 0, 45 }, { 0, 90, 653, 257, "12dB", 0, -45 } };
	for (auto const& q : quarter) {
		const bool on = is (ES1::FilterMode, q.mode);
		for (double r = 42; r < 74; r += 3) {
			p.arc (615, 217, r, q.from + 2, q.from + 86, on ? (r > 60 ? (Color) 0x48b4ffff : blue) : (Color) 0x4c5c5eff, 3.8);
		}
		const Color k = on ? 0x001428ff : 0x18262aff;
		const double a = q.turn * M_PI / 180, up = q.b ? 9 : 0; /* two lines, one below the other as they are turned */
		p.word (q.a, q.x + up * sin (a), q.y - up * cos (a), 20, k, Center, true, q.turn);
		if (q.b) {
			p.word (q.b, q.x - 8 * sin (a), q.y + 8 * cos (a), 15, k, Center, true, q.turn);
		}
	}
	p.arc (615, 217, 76, 0, 360, 0x10181aff, 4);
	p.arc (615, 217, 39, 0, 360, 0x10181aff, 5);
	c.circle (615 / 2., 217 / 2., 18.2, 0x42504eff);
	c.circle (615 / 2., 217 / 2., 15.5, 0x36423fff);
	p.word ("Filter", 615, 217, 23, 0x9ce012ff, Center, true);

	/* ---- the dark ---- */
	p.word ("long", 50, 422, 18, mint);
	p.word ("short", 52, 588, 18, mint);
	p.word ("Glide", 49, 617, 22, haze);
	p.word ("Low Frequency Oscillator", 298, 617, 22, haze);
	p.word ("Router", 616, 635, 22, haze);
	p.word ("Mod Envelope", 826, 617, 22, haze);
	static char const* const above[] = { "long", "long", "long", "full", "long" };
	static char const* const below[] = { "short", "short", "short", "0", "short" };
	static char const* const name[]  = { "", "A", "D", "S", "R" };
	for (int i = 0; i < 5; ++i) {
		const double x = rails[i].x, y = rail_low - (rail_low - rail_top) * part (rails[i].param);
		if (i) {
			p.word (above[i], x - 4, 422, 18, mint);
			p.word (below[i], x - 2, 588, 18, mint);
			p.word (name[i], x - 4, 617, 23, haze);
		}
		p.line (x + 3, rail_top - 4, x + 3, rail_low + 4, 0x060c0cff, 6);
		for (int k = 0; k <= 20; ++k) {
			const double t = rail_low - (rail_low - rail_top) * k / 20;
			p.line (x - (k % 5 ? 9 : 15), t, x - 4, t, t >= y ? mint : (Color) 0x0a1412ff, 1.8);
		}
		p.point (x - 5, y, -90, 21, 0x04281cff, mint);
	}
	/* the wave of the LFO */
	p.arc (191, 523, 37, 0, 360, 0x0a1412ff, 4);
	p.path ({ { -8, 6 }, { 0, -6 }, { 8, 6 } }, 153, 586, mint, 2.2);
	p.path ({ { -8, 6 }, { -8, -7 }, { 9, 6 } }, 124, 539, mint, 2.2);
	p.path ({ { -9, 6 }, { 8, -7 }, { 8, 6 } }, 133, 483, mint, 2.2);
	p.path ({ { -11, 6 }, { -6, 6 }, { -6, -6 }, { 6, -6 }, { 6, 6 }, { 11, 6 } }, 190, 457, mint, 2.2);
	p.path ({ { -11, 7 }, { -7, 7 }, { -7, 1 }, { -3, 1 }, { -3, 7 }, { 1, 7 }, { 1, -7 }, { 5, -7 }, { 5, 0 }, { 8, 0 }, { 8, -7 }, { 13, -7 } }, 246, 478, mint, 2.2);
	p.path ({ { -13, 2 }, { -10, -2 }, { -7, 3 }, { -4, 6 }, { -1, -6 }, { 2, -7 }, { 4, 6 }, { 7, 5 }, { 9, -4 }, { 12, 0 } }, 261, 530, mint, 2.2);
	p.word ("Wave", 191, 523, 20, mint);
	const double w = (-148 + 49.3 * l.values[ES1::LfoWave]) * M_PI / 180;
	for (int i = 0; i < 6; ++i) {
		const double a = (-148 + 49.3 * i) * M_PI / 180;
		p.line (191 + 42 * sin (a), 523 - 42 * cos (a), 191 + 51 * sin (a), 523 - 51 * cos (a), mint, 1.8);
	}
	p.point (191 + 45 * sin (w), 523 - 45 * cos (w), w * 180 / M_PI, 21, 0x04281cff, mint);

	const auto round_one = [&] (double x, double y, double v, char const* s) {
		const double a = 128 * v / 100;
		p.arc (x, y, 36, -128, 128, 0x0a1412ff, 4);
		for (int i = -12; i <= 12; ++i) {
			const double t = 128. / 12 * i, q = t * M_PI / 180, e = i % 6 ? 50 : 54;
			const bool   lit = v >= 0 ? t >= 0 && t <= a : t <= 0 && t >= a;
			p.line (x + 43 * sin (q), y - 43 * cos (q), x + e * sin (q), y - e * cos (q), lit ? mint : (Color) 0x0a1412ff, 1.8);
		}
		p.word (s, x, y, 20, mint);
		p.point (x + 42 * sin (a * M_PI / 180), y - 42 * cos (a * M_PI / 180), a, 21, 0x04281cff, mint);
	};
	const auto screen = [&] (std::string const& s, double x, double y, double wide) {
		c.rect ((x - wide / 2) / 2, (y - 13) / 2, wide / 2, 13, 0x0c2408ff, 1);
		c.frame ((x - wide / 2) / 2, (y - 13) / 2, wide / 2, 13, 0x061006ff, 1.2, 1);
		p.word (s, x, y, 21, 0xd4f4d0ff);
	};
	round_one (382, 522, l.values[ES1::Rate], "Rate");
	p.word ("0", 382, 456, 18, mint);
	p.word ("sync", 312, 557, 18, mint);
	p.word ("free", 451, 557, 18, mint);
	screen (params[ES1::Rate].text (l.values[ES1::Rate]), 382, 580, 92);
	round_one (849, 522, l.values[ES1::ModTime], "Form");
	p.word ("full", 849, 457, 18, mint);
	p.word ("decay", 774, 557, 18, mint);
	p.word ("attack", 924, 557, 18, mint);
	screen (params[ES1::ModTime].text (l.values[ES1::ModTime]), 848, 580, 90);

	/* how much of each, by the wheel and by how strong the note is */
	const auto amount = [&] (double x, int a, int b, bool left) {
		const double z = left ? -1 : 1, y0 = 606 - 1.28 * l.values[a], y1 = 606 - 1.28 * l.values[b];
		p.line (x, 474, x, 610, 0x060c0cff, 6);
		for (int k = 0; k <= 20; ++k) {
			const double t = 606 - 6.4 * k;
			p.line (x + z * 7, t, x + z * (k % 5 ? 13 : 19), t, t >= std::min (y0, y1) ? mint : (Color) 0x0a1412ff, 1.8);
		}
		p.line (x + z * -9, y0, x + z * -9, y1, mint, 8);
		p.point (x + z * 5, y1, left ? -90 : 90, 20, 0x04281cff, mint);
		p.point (x + z * 5, y0, left ? -90 : 90, 20, 0x04281cff, mint);
	};
	p.word ("Int via Whl", 482, 431, 18, mint);
	p.word ("Int via Vel", 750, 431, 18, mint);
	p.word ("full", 506, 459, 18, mint);
	p.word ("full", 723, 459, 18, mint);
	p.word ("0", 508, 612, 18, mint);
	p.word ("0", 726, 612, 18, mint);
	amount (522, ES1::WheelMin, ES1::WheelMax, true);
	amount (708, ES1::ModMin, ES1::ModMax, false);

	static char const* const to[] = { "Pitch", "Pulse Width", "Mix", "Cutoff", "Resonance", "Volume", "Filter FM", "LFO Amp" };
	for (int i = 0; i < 8; ++i) {
		p.word (to[i], 616, route[i], 19, mint);
		for (int k = i < 6 ? 0 : 1; k < 2; ++k) {
			const double x = k ? 676 : 555;
			c.ring (x / 2, route[i] / 2, 4.6, 0x149a66ff, 1);
			if (is (k ? ES1::ModTo : ES1::LfoTo, i)) {
				c.circle (x / 2, route[i] / 2, 3, 0x40f8b0ff);
			}
		}
	}
	static char const* const label[] = { "Tune", "Analog", "Bender Range", "Out Level", "Voices", "Chorus" };
	for (int i = 0; i < 6; ++i) {
		screen (params[numbers[i].param].text (l.values[numbers[i].param]), numbers[i].x, 687, 90);
		p.word (label[i], numbers[i].x, 714, 19, mint);
	}

	/* while it is moved, what it is worth */
	if (l.held >= 0 && l.grab >= 0) {
		Spot const        s = spots ()[l.grab];
		const std::string t = params[l.held].text (l.values[l.held]);
		const double      cx = s.kind == Spot::Knob ? s.x : s.x + s.w / 2, low = s.kind == Spot::Knob ? s.y + s.r : s.y + s.h;
		const double      wide = 14 + 5.6 * t.size (), x = std::max (2., std::min (W / 2. - wide - 2, cx - wide / 2)), y = std::min (H / 2. - 18, low + 3);
		c.rect (x, y, wide, 15, 0x14191cf2, 4);
		c.text (t, x + wide / 2, y + 7.5, 9.5, 0xf4f4f6ff);
	}
}

} // namespace OL
