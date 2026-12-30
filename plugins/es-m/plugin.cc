/*
 * OpenLogic - ES M: its controls and its window
 *
 * The panel is made here, with the light from above at the left. The places
 * are those of ES M in Logic Pro 13 at 200 %.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "../comun/panel.h"
#include "engine.h"

namespace OL {

/* ---- controls ---- */

static Param const params[ESM::n_params] = {
	{ "Glide", "ms", 0, 5000, 22.6, 3, 0, 0, 1 },
	{ "Octave", "", 0, 2, 1, 1, 2, "8|16|32", 0 },
	{ "Saw/Square Mix", "%", 0, 100, 0, 1, 0, 0, 0 },
	{ "Cutoff", "%", 0, 100, 34.645, 1, 0, 0, 1 },
	{ "Resonance", "%", 0, 100, 50.393, 1, 0, 0, 1 },
	{ "Filter Decay", "ms", 1, 6000, 2400, 3.3, 0, 0, 0 },
	{ "Filter Env Depth", "%", 0, 100, 27, 1, 0, 0, 0 },
	{ "Filter Env Velo", "%", 0, 100, 65, 1, 0, 0, 0 },
	{ "Volume Decay", "ms", 0, 10000, 6050, 3.3, 0, 0, 0 },
	{ "Volume Velo", "%", 0, 100, 9, 1, 0, 0, 0 },
	{ "Overdrive", "%", 0, 100, 0, 1, 0, 0, 0 },
	{ "Volume", "dB", -60, 0, 0, .5, 0, 0, 1 },
	{ "Pitch Bend Up", "", 0, 24, 12, 1, 24, 0, 0 },
	{ "Pitch Bend Down", "", 0, 25, 0, 1, 25, "Linked|0|1|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16|17|18|19|20|21|22|23|24", 0 },
	{ "Tune", "ct", -50, 50, 0, 1, 0, 0, 1 },
};

static const int W = 882, H = 537; ///< of the panel, twice the window at 100 %

About const&
about ()
{
	static const About a = { "ES M", "0.1.0", { 0x4F4C4553, 0x4D000001, 0x9C2B4E17, 0x6A5D3F81 }, params, ESM::n_params, W / 2., H / 2., 1.5 };
	return a;
}

class EsmSound : public Sound
{
public:
	EsmSound (double rate) : _e (rate) {}
	void set_params (double const* p) { _e.set_params (p); }
	void note_on (int k, double v) { _e.note_on (k, v); }
	void note_off (int k) { _e.note_off (k); }
	void bend (double v) { _e.bend (v); }
	void silence () { _e.silence (); }
	void run (float* l, float* r, uint32_t n) { _e.run (l, r, n); }

private:
	ESM::Engine _e;
};

std::unique_ptr<Sound>
make_sound (double rate)
{
	return std::unique_ptr<Sound> (new EsmSound (rate));
}

/* ---- where things are ---- */

struct Dial {
	double x, y, r;
	int    param;
};
static Dial const dials[] = {
	{ 219, 267, 56, ESM::Mix }, { 393, 155, 57, ESM::Cutoff }, { 393, 380, 57, ESM::Resonance }, { 98, 388, 41, ESM::Glide },
	{ 469, 268, 42, ESM::FilterDepth }, { 559, 178, 41, ESM::FilterDecay }, { 640, 96, 41, ESM::FilterVelo },
	{ 650, 268, 41, ESM::Volume }, { 559, 358, 41, ESM::VolumeDecay }, { 640, 437, 41, ESM::VolumeVelo }, { 767, 268, 41, ESM::Overdrive }
};

std::vector<Spot>
spots ()
{
	std::vector<Spot> l;
	for (auto const& d : dials) {
		l.push_back ({ Spot::Knob, d.x / 2, d.y / 2, d.r / 2 + 2, d.param });
	}
	static double const y[] = { 178, 225, 268 }, x[] = { 63, 45, 40 };
	for (int i = 0; i < 3; ++i) {
		l.push_back ({ Spot::Choice, (x[i] - 24) / 2, (y[i] - 22) / 2, 0, ESM::Octave, 24, 22, (double) i });
	}
	return l;
}

/* ---- the panel ---- */

static Picture const&
panel ()
{
	static Picture p;
	if (p.w) {
		return p;
	}
	Panel a (W, H);
	a.ground ();

	/* smooth: around Mix, below Cutoff and Resonance, and to the point at the right */
	const Shape middle = [] (double x, double y) {
		const double ring = disc (x, y, 219, 267, 141), up = disc (x, y, 393, 155, 70), down = disc (x, y, 393, 380, 70);
		const double box  = std::max (fabs (x - 393) - 75, fabs (y - 267) - 111);
		/* two arcs that meet in the point */
		const double nose = std::max (std::max (disc (x, y, 640, 493, 321), disc (x, y, 640, 42, 321)), 440 - x);
		return std::min (std::min (std::min (ring, up), std::min (down, box)), nose);
	};
	const auto right_of = [] (double at) { return [at] (double x, double) { return step (at, at + 6, x); }; };

	/* lines on the leather */
	a.groove ([] (double x, double) { return x - 394; }, 1, [] (double, double y) { return y < 48 || y > 487 ? 1. : 0.; });
	a.groove ([] (double, double y) { return y - 98; }, 1, right_of (727));
	a.groove ([] (double, double y) { return y - 438; }, 1, right_of (727));
	a.groove ([] (double x, double) { return x - 768; }, 1, [] (double, double y) { return (y > 100 && y < 197) || (y > 338 && y < 436) ? 1. : 0.; });
	a.groove ([] (double x, double y) { return (x + y - 481) * .7071; }, 1, [] (double x, double) { return x < 36 ? 1. : 0.; });

	/* around the big knob: two arcs, from Cutoff to Resonance by the left, and the three choices of Octave */
	const auto left_side = [] (double x, double y) { return (y < 267 && x < 322) || (y >= 267 && x < 40) || (y > 380 && x > 150 && x < 322) ? 1. : 0.; };
	a.groove ([] (double x, double y) { return disc (x, y, 219, 267, 204); }, 1, left_side);
	a.groove ([] (double x, double y) { return disc (x, y, 219, 267, 155); }, 1, [] (double x, double y) { return (y < 300 && x < 326) || (y > 385 && x > 180 && x < 326) ? 1. : 0.; });
	a.groove ([] (double x, double y) { return disc (x, y, 393, 155, 107); }, 1, [&middle] (double x, double y) { return y < 155 && middle (x, y) > 2 ? 1. : 0.; });
	a.groove ([] (double x, double y) { return disc (x, y, 393, 380, 107); }, 1, [&middle] (double x, double y) { return y > 376 && middle (x, y) > 2 ? 1. : 0.; });
	for (double deg : { 216.5, 201., 188., 172.8 }) {
		const double c = cos (deg * M_PI / 180), s = sin (deg * M_PI / 180);
		a.groove ([c, s] (double x, double y) { return (x - 219) * s - (y - 267) * c; }, 1, [] (double x, double y) { const double d = hypot (x - 219, y - 267); return x < 219 && d > 156 && d < 203 ? 1. : 0.; });
	}

	/* around the two long pieces */
	const Shape filter = [] (double x, double y) { return capsule (x, y, 469, 268, 640, 96, 59); };
	const Shape volume = [] (double x, double y) { return std::min (capsule (x, y, 650, 268, 559, 358, 60), capsule (x, y, 559, 358, 640, 437, 60)); };
	a.groove ([] (double x, double y) { return capsule (x, y, 469, 268, 640, 96, 87); }, 1, [&middle] (double x, double y) { return middle (x, y) > 1 && x > 500 ? 1. : 0.; });
	a.groove ([] (double x, double y) { return capsule (x, y, 559, 358, 640, 437, 87); }, 1, [&middle] (double x, double y) { return middle (x, y) > 1 && x > 500 ? 1. : 0.; });
	a.groove ([] (double x, double y) { return capsule (x, y, 98, 388, 200, 290, 87); }, 1, [&middle] (double x, double y) { return middle (x, y) > 14 && y > 292 ? 1. : 0.; });

	a.metal (middle);
	a.groove (middle);

	a.raise ([] (double x, double y) { return capsule (x, y, 98, 388, 200, 290, 57); }, 13, 172, 7);
	a.side (219, 267, 124, 141);
	a.dish (219, 267, 125, 100);
	a.raise (filter, 15, 150, 7);
	a.raise (volume, 15, 146, 8);
	for (auto const& d : dials) {
		a.knob (d.x, d.y, d.r);
	}
	/* a grey that is a bit blue where it is dark */
	p = a.take ([] (double v) { return (uint32_t) v << 16 | (uint32_t) v << 8 | (uint32_t) std::min (255., v + 7 * (1 - v / 255)); });
	return p;
}

/* ---- the window ---- */

static char const* const font = "Bahnschrift Condensed";

void
paint (Canvas& c, Look const& l)
{
	c.picture (panel (), 0, 0, W / 2., H / 2.);

	const Color print = 0x26262cd8, bright = 0xe9e9eef0;
	auto        word  = [&] (char const* s, double x, double y, double size, Color k, bool italic = false, double turn = 0) { c.text (s, x / 2, y / 2, size / 2, k, Center, font, italic, true, turn); };
	word ("Mix", 219, 201, 19, print);
	word ("Glide", 99, 337, 19, print);
	word ("Int", 521, 247, 19, print);
	word ("Decay", 560, 128, 19, print);
	word ("Velo", 634, 150, 19, print);
	word ("Vol", 642, 320, 19, print);
	word ("Decay", 559, 411, 19, print);
	word ("Velo", 640, 387, 19, print);
	word ("Overdrive", 767, 217, 19, print);
	word ("Cutoff", 397, 73, 25, bright, true);
	word ("Resonance", 397, 459, 25, bright, true);
	word ("Filter", 524, 108, 24, bright, true, -45);
	word ("Volume", 528, 433, 24, bright, true, 45);

	/* 8, 16 and 32 feet: the chosen one is pressed */
	static double const ox[] = { 63, 45, 40 }, oy[] = { 178, 225, 269 };
	static char const* const on[] = { "8", "16", "32" };
	for (int i = 0; i < 3; ++i) {
		const bool yes = (int) l.values[ESM::Octave] == i;
		if (yes) {
			/* a piece of the ring, from line to line */
			static double const from[] = { 201.5, 188.5, 173.3 }, to[] = { 216, 200.5, 187.5 };
			for (double a = from[i]; a < to[i]; a += .5) {
				const double x = cos (a * M_PI / 180), y = sin (a * M_PI / 180);
				c.line ((219 + 158 * x) / 2, (267 + 158 * y) / 2, (219 + 201 * x) / 2, (267 + 201 * y) / 2, 0x00000030, 1.1);
			}
		}
		word (on[i], ox[i], oy[i], 24, yes ? 0x18181cff : 0x4a4a52e0);
	}

	/* the two waves */
	const Color wave = 0x2a2a30ff;
	for (int i = 0; i < 2; ++i) {
		c.line ((137 + 15 * i) / 2., 160, (137 + 15 * i) / 2., 152, wave, 1);
		c.line ((137 + 15 * i) / 2., 152, (152 + 15 * i) / 2., 160, wave, 1);
	}
	static double const q[][2] = { { 265, 319 }, { 272, 319 }, { 272, 305 }, { 286, 305 }, { 286, 319 }, { 297, 319 }, { 297, 311 } };
	for (int i = 0; i < 5; ++i) {
		c.line (q[i][0] / 2, q[i][1] / 2, q[i + 1][0] / 2, q[i + 1][1] / 2, wave, 1);
	}

	for (auto const& d : dials) {
		/* the ends of the way, and a red light that says where it is */
		const double e = d.param == ESM::Mix ? 0 : d.r > 50 ? 45 : 34;
		if (e) {
			c.ring ((d.x - e) / 2, (d.y + e) / 2, 2, d.param == ESM::FilterDepth ? 0xffffffff : 0x1c1c20ff, 1);
			if (d.param == ESM::FilterDepth) {
				c.circle ((d.x - e) / 2, (d.y + e) / 2, 2, 0xffffffff);
			}
			c.circle ((d.x + e) / 2, (d.y + e) / 2, 2.2, 0x101014ff);
		}
		const double u = params[d.param].unit01 (l.values[d.param]), a = (-135 + 270 * u) * M_PI / 180, r = d.r * (d.r > 45 ? .63 : .5);
		const double x = (d.x + r * sin (a)) / 2, y = (d.y - r * cos (a)) / 2;
		c.circle (x - .4, y - .4, 3.1, 0x2a2a2eff);
		c.circle (x + .5, y + .5, 2.7, 0xd8d8dcff);
		c.circle (x, y, 2.5, 0xe60a14ff);
		c.circle (x - .7, y - .7, .8, 0xff7a70c0);
	}

	/* while it is moved, what it is worth */
	if (l.grab >= 0 && l.grab < (int) (sizeof (dials) / sizeof (dials[0]))) {
		Dial const&       d = dials[l.grab];
		const std::string s = params[d.param].text (l.values[d.param]);
		const double      w = 14 + 5.2 * s.size (), x = std::max (2., std::min (W / 2. - w - 2, d.x / 2 - w / 2)), y = std::min (H / 2. - 18, (d.y + d.r) / 2 + 3);
		c.rect (x, y, w, 15, 0x1c1c1ef2, 4);
		c.text (s, x + w / 2, y + 7.5, 9.5, 0xf4f4f6ff);
	}
}

} // namespace OL
