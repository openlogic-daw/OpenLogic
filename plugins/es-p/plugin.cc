/*
 * OpenLogic - ES P: its controls and its window
 *
 * The places are those of ES P in Logic Pro 13 at 200 %.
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

static Param const params[ESP::n_params] = {
	{ "Octave", "", 0, 2, 0, 1, 2, "4'|8'|16'", 0 },
	{ "Triangle", "%", 0, 100, 0, 1, 0, 0, 0 },
	{ "Sawtooth", "%", 0, 100, 0, 1, 0, 0, 0 },
	{ "Square", "%", 0, 100, 28, 1, 0, 0, 0 },
	{ "-1 Octave", "%", 0, 100, 32, 1, 0, 0, 0 },
	{ "-2 Octaves", "%", 0, 100, 100, 1, 0, 0, 0 },
	{ "Noise", "%", 0, 100, 0, 1, 0, 0, 0 },
	{ "Cutoff", "%", 0, 100, 22.047, 1, 0, 0, 1 },
	{ "Resonance", "%", 0, 100, 33.07, 1, 0, 0, 1 },
	{ "Keytrack", "", 0, 3, 3, 1, 3, "Off|1/3|2/3|Full", 0 },
	{ "Filter Env Depth", "%", -100, 100, 76, 1, 0, 0, 0 },
	{ "Filter Vel", "%", 0, 100, 100, 1, 0, 0, 0 },
	{ "Volume Vel", "%", 0, 100, 0, 1, 0, 0, 0 },
	{ "VCA Mode", "", 0, 1, 1, 1, 1, "Gate|ADSR", 0 },
	{ "Attack", "ms", 0, 10000, 0, 4.1, 0, 0, 1 },
	{ "Decay", "ms", 0, 10000, 568, 4.1, 0, 0, 1 },
	{ "Sustain", "%", 0, 100, 0, 1, 0, 0, 1 },
	{ "Release", "ms", 0, 10000, 40.3, 4.1, 0, 0, 1 },
	{ "Overdrive", "%", 0, 100, 36, 1, 0, 0, 0 },
	{ "Chorus", "%", 0, 100, 0, 1, 0, 0, 0 },
	{ "Volume", "dB", -60, 0, 0, .5, 0, 0, 1 },
	{ "LFO Speed", "Hz", .02, 20, .02, 3, 0, 0, 2 },
	{ "Vibrato/Wah", "%", -100, 100, 0, 1, 0, 0, 0 },
	{ "Bend Up", "", 0, 24, 12, 1, 24, 0, 0 },
	{ "Bend Down", "", 0, 25, 0, 1, 25, "Linked|0|1|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16|17|18|19|20|21|22|23|24", 0 },
	{ "Tune", "ct", -50, 50, 0, 1, 0, 0, 1 },
};

static const int W = 1012, H = 488; ///< of the panel, twice the window at 100 %

About const&
about ()
{
	static const About a = { "ES P", "0.1.0", { 0x4F4C4553, 0x50000001, 0x7A1D52C8, 0x3E904B6D }, params, ESP::n_params, W / 2., H / 2., 1.5 };
	return a;
}

class EspSound : public Sound
{
public:
	EspSound (double rate) : _e (rate) {}
	void set_params (double const* p) { _e.set_params (p); }
	void note_on (int k, double v) { _e.note_on (k, v); }
	void note_off (int k) { _e.note_off (k); }
	void bend (double v) { _e.bend (v); }
	void pedal (bool yn) { _e.pedal (yn); }
	void silence () { _e.silence (); }
	void run (float* l, float* r, uint32_t n) { _e.run (l, r, n); }

private:
	ESP::Engine _e;
};

std::unique_ptr<Sound>
make_sound (double rate)
{
	return std::unique_ptr<Sound> (new EspSound (rate));
}

/* ---- where things are ---- */

struct Dial {
	double x, y, r;
	int    param;
};
static Dial const dials[] = {
	{ 502, 108, 56, ESP::Cutoff }, { 502, 380, 56, ESP::Resonance }, { 397, 187, 40, ESP::VibWah }, { 397, 305, 40, ESP::Speed },
	{ 688, 97, 39, ESP::FilterVel }, { 604, 187, 39, ESP::FilterDepth }, { 604, 301, 39, ESP::Volume }, { 688, 391, 39, ESP::VolumeVel },
	{ 926, 181, 40, ESP::Chorus }, { 926, 306, 40, ESP::Overdrive }
};
static const int n_dials = sizeof (dials) / sizeof (dials[0]);

struct Rail {
	double x;
	int    param;
};
static Rail const rails[] = {
	{ 106, ESP::Triangle }, { 146, ESP::Sawtooth }, { 186, ESP::Square }, { 226, ESP::Sub1 }, { 266, ESP::Sub2 }, { 306, ESP::NoiseLevel },
	{ 726, ESP::Attack }, { 766, ESP::Decay }, { 806, ESP::Sustain }, { 846, ESP::Release }
};
static const int    n_rails = sizeof (rails) / sizeof (rails[0]);
static const double rail_top = 172, rail_low = 308;

std::vector<Spot>
spots ()
{
	std::vector<Spot> l;
	for (auto const& d : dials) {
		l.push_back ({ Spot::Knob, d.x / 2, d.y / 2, d.r / 2 + 2, d.param });
	}
	for (auto const& f : rails) {
		l.push_back ({ Spot::Fader, (f.x - 18) / 2, 156 / 2, (rail_low - rail_top) / 2, f.param, 18, (324 - 156) / 2 });
	}
	for (int i = 0; i < 3; ++i) {
		l.push_back ({ Spot::Choice, 10, (198 + 30.5 * i) / 2, 0, ESP::Octave, 29, 15, (double) i });
		l.push_back ({ Spot::Choice, 474 / 2, (199 + 30.5 * i) / 2, 0, ESP::Keytrack, 31, 15, i + 1., true });
	}
	/* the small buttons put in the middle what is below */
	l.push_back ({ Spot::Choice, 386 / 2, 125 / 2, 0, ESP::VibWah, 10, 10, 0 });
	l.push_back ({ Spot::Choice, 593 / 2, 125 / 2, 0, ESP::FilterDepth, 10, 10, 0 });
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

	/* the long body: round at the left, with corners at the right */
	const Shape body = [] (double x, double y) {
		if (x > 415) {
			return box (x, y, 300, 65, 1000, 421, 38);
		}
		const double u = pow (fabs ((x - 415) / 400), 3.5) + pow (fabs ((y - 243) / 178), 3.5), k = pow (u, 1 / 3.5);
		const double dx = pow (fabs ((x - 415) / 400), 2.5) / 400, dy = pow (fabs ((y - 243) / 178), 2.5) / 178, g = hypot (dx, dy) * pow (std::max (u, 1e-9), 1 / 3.5 - 1);
		return g > 1e-9 ? std::max (-60., (k - 1) / g) : -60.;
	};
	const Shape rings = [] (double x, double y) { return std::min (disc (x, y, 502, 98, 89), disc (x, y, 502, 390, 89)); };
	a.cut ([&] (double x, double y) { return std::min (body (x, y), rings (x, y)); }, 12, 11, 74, 158);

	/* inside at the left, a step down to the sliders */
	const Shape left = [] (double x, double y) {
		static const std::vector<std::pair<double, double>> q = { { 24, 154 }, { 372, 114 }, { 372, 376 }, { 24, 334 } };
		return polygon (x, y, q);
	};
	a.cut (left, 1.5, 4, 62, 150);
	a.shade ([] (double x, double y) { return box (x, y, 78, 147, 360, 341, 1); }, -9, -14, 78, 360);

	const Shape vib = [] (double x, double y) {
		static const std::vector<std::pair<double, double>> q = { { 372, 116 }, { 420, 116 }, { 458, 158 }, { 458, 336 }, { 420, 375 }, { 372, 375 }, { 336, 338 }, { 336, 156 } };
		return polygon (x, y, q);
	};
	const Shape filter = [] (double x, double y) {
		static const std::vector<std::pair<double, double>> q = { { 546, 166 }, { 656, 22 }, { 722, 22 }, { 763, 66 }, { 763, 128 }, { 698, 184 }, { 698, 243 }, { 546, 243 } };
		return polygon (x, y, q);
	};
	const Shape volume = [] (double x, double y) {
		static const std::vector<std::pair<double, double>> q = { { 546, 247 }, { 698, 247 }, { 698, 304 }, { 763, 360 }, { 763, 424 }, { 722, 466 }, { 656, 466 }, { 546, 324 } };
		return polygon (x, y, q);
	};
	const Shape effects = [] (double x, double y) {
		static const std::vector<std::pair<double, double>> q = { { 902, 113 }, { 956, 113 }, { 995, 152 }, { 995, 334 }, { 956, 375 }, { 902, 375 }, { 866, 338 }, { 866, 150 } };
		return polygon (x, y, q);
	};
	/* the hollow of the envelope, dark in the middle */
	const Shape hollow = [] (double x, double y) { return box (x, y, 690, 113, 900, 375, 4); };
	a.shade (hollow, -14, -24, 690, 800);
	a.cut (hollow, -10, 5, 46, 0, false);
	a.cut (vib, 11, 10, 70, 152);
	a.cut (volume, 13, 13, 74, 150);
	a.cut (filter, 13, 13, 74, 156);
	a.cut (effects, 12, 11, 66, 158);

	for (auto const& f : rails) {
		a.slot (f.x - 3.5, 168, f.x + 3.5, 321);
	}
	/* the three choices of Octave and of Keytrack */
	for (int i = 0; i < 3; ++i) {
		const double y = 198 + 30.5 * i;
		a.cut ([y] (double x, double q) { return box (x, q, 21, y, 77, y + 29.5, 1); }, 1.2, 2, 48, 0, false);
		a.cut ([y] (double x, double q) { return box (x, q, 474, y, 536, y + 31, 1); }, -2, 2.2, 60, 0, false);
	}
	for (double x : { 396., 603. }) {
		a.cut ([x] (double u, double v) { return box (u, v, x - 10, 125, x + 10, 145, 3); }, 3, 3, 50, 0, false);
	}
	for (auto const& d : dials) {
		a.knob (d.x, d.y, d.r);
	}
	/* grey, and green towards the blue */
	p = a.take ([] (double v) {
		const double u = v / 255, k = 4 * u * (1 - u); /* only between black and white */
		return (uint32_t) (v * (1 - .13 * k)) << 16 | (uint32_t) std::min (255., v * (1 + .015 * k)) << 8 | (uint32_t) std::min (255., v * (1 + .04 * k));
	});
	/* and the knobs of grey metal, without colour */
	for (auto const& d : dials) {
		for (int y = (int) (d.y - d.r) - 1; y <= d.y + d.r + 1; ++y) {
			for (int x = (int) (d.x - d.r) - 1; x <= d.x + d.r + 1; ++x) {
				const double in = 1 - step (d.r - 1, d.r + .5, hypot (x - d.x, y - d.y));
				uint32_t&    c  = p.bgra[y * W + x];
				const double g  = (c >> 8) & 255;
				const auto   to = [&] (int s) { const double v = (c >> s) & 255; return (uint32_t) (v + (g - v) * in) << s; };
				c               = 0xff000000u | to (16) | to (8) | to (0);
			}
		}
	}
	return p;
}

/* ---- the window ---- */

static char const* const font = "Bahnschrift Condensed";

/** an orange light in a dark hole; @p z is in the points of the panel */
static void
light (Canvas& c, double x, double y)
{
	c.circle (x / 2 - .3, y / 2 - .3, 3.6, 0x1e2226ff);
	c.circle (x / 2 + .5, y / 2 + .5, 3.0, 0xd6dadcff);
	c.circle (x / 2, y / 2, 2.7, 0xff9410ff);
	c.circle (x / 2 - .6, y / 2 - .7, .9, 0xffd08cc0);
}

static void
wave (Canvas& c, std::initializer_list<std::pair<double, double>> l)
{
	auto a = l.begin ();
	for (auto b = a + 1; b != l.end (); a = b++) {
		c.line (a->first / 2, a->second / 2, b->first / 2, b->second / 2, 0xf4f8f8ff, 1.1);
	}
}

void
paint (Canvas& c, Look const& l)
{
	c.picture (panel (), 0, 0, W / 2., H / 2.);

	const Color bright = 0xeef4f4f2;
	auto        word   = [&] (char const* s, double x, double y, double size = 20, Color k = 0) { c.text (s, x / 2, y / 2, size / 2, k ? k : bright, Center, font, false, false); };
	word ("Vib", 366, 233);
	word ("Wah", 428, 233);
	word ("Speed", 397, 256);
	word ("Frequency", 502, 170);
	word ("Resonance", 502, 314);
	word ("Velo Filter", 683, 142);
	word ("ADSR Int", 655, 228);
	word ("Volume", 658, 260);
	word ("Velo Volume", 685, 345);
	word ("A", 708, 243);
	word ("D", 748, 243);
	word ("S", 788, 243);
	word ("R", 828, 243);
	word ("Chorus", 926, 229);
	word ("Overdrive", 926, 256);
	word ("Noise", 307, 335, 19);

	/* what is chosen is pressed */
	static char const* const feet[] = { "4", "8", "16" };
	static char const* const part[] = { "1/3", "2/3", "3/3" };
	for (int i = 0; i < 3; ++i) {
		const double y = 198 + 30.5 * i;
		if ((int) l.values[ESP::Octave] == i) {
			for (int k = 0; k < 28; ++k) {
				c.rect ((21 + 2 * k) / 2., y / 2, 1.01, 14.75, (Color) (0x10202800 | (int) (40 + 100 * k / 27.)));
			}
		}
		word (feet[i], 46, y + 16);
		if ((int) l.values[ESP::Keytrack] == i + 1) {
			c.rect (475 / 2., (y + 1) / 2, 30, 14.5, 0x0c1c2480);
		}
		word (part[i], 504, y + 16.5);
	}
	for (int i = 0; i < 2; ++i) {
		const bool yes = fabs (l.values[i ? ESP::FilterDepth : ESP::VibWah]) < .5;
		c.ring ((i ? 603 : 396) / 2., 135 / 2., 2.4, yes ? 0xffb040ff : 0xe8f0f0e0, 1.1);
	}

	wave (c, { { 95, 337 }, { 102, 326 }, { 110, 339 }, { 118, 328 } });
	wave (c, { { 139, 340 }, { 139, 327 }, { 153, 340 }, { 153, 327 } });
	wave (c, { { 178, 340 }, { 178, 327 }, { 188, 327 }, { 188, 340 }, { 197, 340 }, { 197, 327 } });
	for (int i = 0; i < 2; ++i) {
		const double x = 217 + 40 * i;
		wave (c, { { x, 340 }, { x, 327 }, { x + 12, 327 }, { x + 12, 340 }, { x + 22, 340 }, { x + 22, 327 } });
		c.text (i ? "-2" : "-1", (x + 6.5) / 2, 335 / 2., 4.6, bright, Center, font);
	}

	for (auto const& f : rails) {
		c.circle ((f.x + 11) / 2, 171 / 2., 1.9, 0x1a2428ff);
		c.ring ((f.x + 11) / 2, 317 / 2., 1.7, 0x1a2428ff, .9);
		const double y = rail_low - (rail_low - rail_top) * params[f.param].unit01 (l.values[f.param]);
		/* a round handle that shines above */
		c.circle ((f.x + 2.5) / 2, (y + 4) / 2, 7.6, 0x00000050);
		c.circle (f.x / 2, y / 2, 7.2, 0x3c4448ff);
		c.circle (f.x / 2 - .3, y / 2 - .4, 6.5, 0xb6bec0ff);
		c.circle (f.x / 2 - .8, y / 2 - 1, 5.2, 0xeef2f2ff);
		c.circle (f.x / 2 + .2, y / 2 + .3, 4.6, 0x7c868aff);
		light (c, f.x, y);
	}
	for (auto const& d : dials) {
		const double e = d.r > 50 ? 45 : 32;
		if (d.param == ESP::VibWah || d.param == ESP::FilterDepth) {
			c.circle ((d.x - e) / 2, (d.y + e) / 2, 2.1, 0xffffffff);
		} else {
			c.ring ((d.x - e) / 2, (d.y + e) / 2, 1.8, 0x18242aff, .9);
		}
		c.circle ((d.x + e) / 2, (d.y + e) / 2, 2.1, 0x10181cff);
		const double u = params[d.param].unit01 (l.values[d.param]), a = (-135 + 270 * u) * M_PI / 180, r = d.r * (d.r > 50 ? .66 : .53);
		light (c, d.x + r * sin (a), d.y - r * cos (a));
	}

	/* while it is moved, what it is worth */
	if (l.grab >= 0 && l.grab < n_dials + n_rails) {
		const bool        knob = l.grab < n_dials;
		const int         q    = knob ? dials[l.grab].param : rails[l.grab - n_dials].param;
		const std::string s    = params[q].text (l.values[q]);
		const double      cx = knob ? dials[l.grab].x : rails[l.grab - n_dials].x, below = knob ? dials[l.grab].y + dials[l.grab].r : 342;
		const double      w = 14 + 5.2 * s.size (), x = std::max (2., std::min (W / 2. - w - 2, cx / 2 - w / 2)), y = std::min (H / 2. - 18, below / 2 + 3);
		c.rect (x, y, w, 15, 0x14191cf2, 4);
		c.text (s, x + w / 2, y + 7.5, 9.5, 0xf4f4f6ff);
	}
}

} // namespace OL
