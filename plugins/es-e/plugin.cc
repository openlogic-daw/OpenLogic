/*
 * OpenLogic - ES E: its controls and its window
 *
 * The places are those of ES E in Logic Pro 13 at 200 %.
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

static std::string
wave_name (double v)
{
	if (v < .5) {
		return "Saw";
	}
	char s[24];
	snprintf (s, sizeof (s), "PW %.1f%%", 50 + (v - 1) / 2);
	return s;
}

static Param const params[ESE::n_params] = {
	{ "Octave", "", 0, 2, 1, 1, 2, "4'|8'|16'", 0 },
	{ "Wave", "", 0, 101, 0, 1, 101, 0, 0, wave_name },
	{ "Cutoff", "%", 0, 100, 35.433, 1, 0, 0, 1 },
	{ "Resonance", "%", 0, 100, 6.299, 1, 0, 0, 1 },
	{ "Filter Env Depth", "%", -100, 100, 24, 1, 0, 0, 0 },
	{ "Filter Vel", "%", 0, 100, 53, 1, 0, 0, 0 },
	{ "Volume Vel", "%", 0, 100, 10, 1, 0, 0, 0 },
	{ "Attack", "ms", 0, 10000, 240, 4.1, 0, 0, 1 },
	{ "Release", "ms", 0, 10000, 1280, 4.1, 0, 0, 1 },
	{ "Modulation", "", 0, 3, 1, 1, 3, "Off|Chorus I|Chorus II|Ensemble", 0 },
	{ "Volume", "dB", -60, 0, -.8, .5, 0, 0, 1 },
	{ "LFO Speed", "Hz", .02, 20, 1, 5.5, 0, 0, 2 },
	{ "Vib/PWM", "%", 0, 100, 6, 1, 0, 0, 0 },
	{ "Bend Up", "", 0, 24, 12, 1, 24, 0, 0 },
	{ "Bend Down", "", 0, 25, 0, 1, 25, "Linked|0|1|2|3|4|5|6|7|8|9|10|11|12|13|14|15|16|17|18|19|20|21|22|23|24", 0 },
	{ "Tune", "ct", -50, 50, 0, 1, 0, 0, 1 },
};

static const int W = 952, H = 442; ///< of the panel, twice the window at 100 %

About const&
about ()
{
	static const About a = { "ES E", "0.1.0", { 0x4F4C4553, 0x45000001, 0x5B3FD1A6, 0xC2074E8D }, params, ESE::n_params, W / 2., H / 2., 1.5 };
	return a;
}

class EseSound : public Sound
{
public:
	EseSound (double rate) : _e (rate) {}
	void set_params (double const* p) { _e.set_params (p); }
	void note_on (int k, double v) { _e.note_on (k, v); }
	void note_off (int k) { _e.note_off (k); }
	void bend (double v) { _e.bend (v); }
	void pedal (bool yn) { _e.pedal (yn); }
	void silence () { _e.silence (); }
	void run (float* l, float* r, uint32_t n) { _e.run (l, r, n); }

private:
	ESE::Engine _e;
};

std::unique_ptr<Sound>
make_sound (double rate)
{
	return std::unique_ptr<Sound> (new EseSound (rate));
}

/* ---- where things are ---- */

struct Dial {
	double x, y, r;
	int    param;
};
static Dial const dials[] = {
	{ 207, 114, 56, ESE::Wave }, { 207, 220, 41, ESE::VibPwm }, { 206, 345, 40, ESE::Speed }, { 388, 143, 56, ESE::Cutoff }, { 388, 305, 56, ESE::Resonance },
	{ 485, 223, 40, ESE::FilterDepth }, { 545, 344, 40, ESE::FilterVel }, { 776, 223, 56, ESE::Volume }, { 717, 344, 40, ESE::VolumeVel }
};
static const int n_dials = sizeof (dials) / sizeof (dials[0]);

struct Rail {
	double x;
	int    param;
};
static Rail const   rails[] = { { 599, ESE::Attack }, { 647, ESE::Release } };
static const int    n_rails = 2;
static const double rail_top = 148, rail_low = 300;
static const double foot[] = { 176, 206, 235, 264 }, side[] = { 175, 206, 235, 270 }; ///< the edges of the buttons

std::vector<Spot>
spots ()
{
	std::vector<Spot> l;
	for (auto const& d : dials) {
		l.push_back ({ Spot::Knob, d.x / 2, d.y / 2, d.r / 2 + 2, d.param });
	}
	for (auto const& f : rails) {
		l.push_back ({ Spot::Fader, (f.x - 18) / 2, 134 / 2, (rail_low - rail_top) / 2, f.param, 18, (314 - 134) / 2 });
	}
	for (int i = 0; i < 3; ++i) {
		l.push_back ({ Spot::Choice, 0, foot[i] / 2, 0, ESE::Octave, 25, (foot[i + 1] - foot[i]) / 2, (double) i });
		l.push_back ({ Spot::Choice, 864 / 2, side[i] / 2, 0, ESE::Modulation, 44, (side[i + 1] - side[i]) / 2, i + 1., true });
	}
	/* the small button puts in the middle what is below */
	l.push_back ({ Spot::Choice, 473 / 2., 163 / 2., 0, ESE::FilterDepth, 10, 10, 0 });
	return l;
}

/* ---- the panel ---- */

/** a drop: two circles, and all that is between them */
static double
drop (double x, double y, double ax, double ay, double ar, double bx, double by, double br)
{
	const double dx = bx - ax, dy = by - ay, t = std::max (0., std::min (1., ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)));
	return hypot (x - ax - t * dx, y - ay - t * dy) - (ar + (br - ar) * t);
}

static Picture const&
panel ()
{
	static Picture p;
	if (p.w) {
		return p;
	}
	Panel a (W, H);
	a.ground ();

	const Shape left = [] (double x, double y) {
		return std::min (std::min (disc (x, y, 207, 110, 70), disc (x, y, 166, 224, 86)), std::min (disc (x, y, 206, 345, 48), box (x, y, 190, 150, 300, 292, 8)));
	};
	const Shape middle = [] (double x, double y) { return std::min (disc (x, y, 388, 143, 80), std::min (disc (x, y, 388, 305, 80), box (x, y, 290, 158, 440, 292, 8))); };
	const Shape velo   = [] (double x, double y) { return drop (x, y, 470, 205, 48, 545, 344, 50); };
	const Shape volume = [] (double x, double y) { return drop (x, y, 776, 223, 64, 717, 344, 50); };
	const Shape inner  = [=] (double x, double y) { return std::min (std::min (left (x, y), middle (x, y)), std::min (velo (x, y), volume (x, y))); };
	const Shape outer  = [=] (double x, double y) {
		static const std::vector<std::pair<double, double>> q = { { 450, 118 }, { 728, 118 }, { 790, 150 }, { 760, 322 }, { 560, 322 }, { 450, 260 } };
		return std::min (inner (x, y) - 23, polygon (x, y, q));
	};
	const Shape feet  = [] (double x, double y) { return box (x, y, -20, 164, 54, 276, 12); };
	const Shape sides = [] (double x, double y) { return box (x, y, 860, 162, 980, 282, 12); };
	const Shape frame = [=] (double x, double y) {
		return std::max (box (x, y, 21, 21, W - 21, H - 21, 9), std::max (-feet (x, y), -sides (x, y)));
	};
	/* leather around the metal, and around what is on it */
	a.metal ([=] (double x, double y) { return std::max (frame (x, y), -outer (x, y)); });
	a.metal (inner);
	a.groove (frame, 1.1);
	a.groove ([] (double x, double y) { return box (x, y, 9, 9, W - 9, H - 9, 14); }, 1);
	a.groove (outer, 1.25);
	a.groove (inner, 1.25);
	/* a mark around what matters most */
	a.groove ([] (double x, double y) { return disc (x, y, 207, 114, 63); }, .8, [] (double, double y) { return y < 112 ? 1. : 0.; });

	/* the choices at both sides */
	for (int i = 0; i < 3; ++i) {
		const double y = foot[i], z = foot[i + 1], u = side[i], v = side[i + 1];
		a.cut ([=] (double x, double q) { return box (x, q, -9, y, 48, z - 1, 2); }, 2, 4, 58, 0, false);
		a.cut ([=] (double x, double q) { return box (x, q, 866, u, W + 9, v - 1, 2); }, 2, 4, 58, 0, false);
	}
	a.cut ([] (double x, double y) { return box (x, y, 473, 163, 493, 183, 3); }, 3, 3, 50, 0, false);
	for (auto const& f : rails) {
		a.slot (f.x - 3, 144, f.x + 3, 305);
	}
	for (auto const& d : dials) {
		a.knob (d.x, d.y, d.r);
	}
	/* grey, a bit towards the brown */
	p = a.take ([] (double v) {
		const double u = v / 255, k = 4 * u * (1 - u);
		return (uint32_t) std::min (255., v * (1 + .055 * k)) << 16 | (uint32_t) v << 8 | (uint32_t) (v * (1 - .1 * k));
	});
	/* and the knobs a bit towards the blue */
	for (auto const& d : dials) {
		for (int y = (int) (d.y - d.r) - 1; y <= d.y + d.r + 1; ++y) {
			for (int x = (int) (d.x - d.r) - 1; x <= d.x + d.r + 1; ++x) {
				const double in = 1 - step (d.r - 1, d.r + .5, hypot (x - d.x, y - d.y));
				uint32_t&    c  = p.bgra[y * W + x];
				const double g  = (c >> 8) & 255;
				const auto   to = [&] (int s, double k) { const double v = (c >> s) & 255; return (uint32_t) std::min (255., v + (g * k - v) * in) << s; };
				c               = 0xff000000u | to (16, .97) | to (8, .985) | to (0, 1.03);
			}
		}
	}
	return p;
}

/* ---- the window ---- */

static char const* const font = "Bahnschrift Condensed";

/** a blue light in a dark hole; @p z is in the points of the panel */
static void
light (Canvas& c, double x, double y)
{
	c.circle (x / 2 - .3, y / 2 - .3, 3.6, 0x1e2226ff);
	c.circle (x / 2 + .5, y / 2 + .5, 3.0, 0xd6dadcff);
	c.circle (x / 2, y / 2, 2.7, 0x14d4e4ff);
	c.circle (x / 2 - .6, y / 2 - .7, .9, 0xc0fcffc0);
}

static void
wave (Canvas& c, std::initializer_list<std::pair<double, double>> l)
{
	auto a = l.begin ();
	for (auto b = a + 1; b != l.end (); a = b++) {
		c.line (a->first / 2, a->second / 2, b->first / 2, b->second / 2, 0xf6f4eeff, 1.1);
	}
}

void
paint (Canvas& c, Look const& l)
{
	c.picture (panel (), 0, 0, W / 2., H / 2.);

	const Color bright = 0xf6f4eef4;
	auto        word   = [&] (char const* s, double x, double y, double size = 20, Align at = Center) { c.text (s, x / 2, y / 2, size / 2, bright, at, font, false, false); };
	word ("Wave", 208, 31);
	word ("Vib/PWM", 208, 272);
	word ("Speed", 207, 294);
	word ("Cutoff", 390, 208);
	word ("Resonance", 390, 237);
	word ("AR Int", 488, 272);
	word ("Velo Filter", 536, 293);
	word ("Attack", 567, 175);
	word ("Release", 690, 175);
	word ("Volume", 778, 137);
	word ("Velo Volume", 740, 293);

	/* what is chosen is pressed */
	static char const* const feet[]  = { "4", "8", "16" };
	static char const* const kinds[] = { "Chorus I", "Chorus II", "Ensemble" };
	for (int i = 0; i < 3; ++i) {
		const double y = (foot[i] + foot[i + 1]) / 2, z = (side[i] + side[i + 1]) / 2;
		if ((int) l.values[ESE::Octave] == i) {
			c.rect (0, foot[i] / 2, 23.5, (foot[i + 1] - foot[i] - 1) / 2, 0x100c0878, 1);
		}
		if ((int) l.values[ESE::Modulation] == i + 1) {
			c.rect (867 / 2., side[i] / 2, (W - 867) / 2., (side[i + 1] - side[i] - 1) / 2, 0x100c0878, 1);
		}
		word (feet[i], 30, y);
		word (kinds[i], 873, z, 20, Left);
	}
	c.ring (483 / 2., 173 / 2., 2.4, fabs (l.values[ESE::FilterDepth]) < .5 ? 0x30e4f4ff : 0xf0f0e8e0, 1.1);

	/* from the saw to the pulses, and what the vibrato moves of each */
	wave (c, { { 124, 148 }, { 132, 148 }, { 132, 134 }, { 143, 134 }, { 143, 148 }, { 151, 148 } });
	wave (c, { { 133, 178 }, { 133, 163 }, { 149, 178 }, { 149, 163 } });
	wave (c, { { 266, 178 }, { 272, 178 }, { 272, 163 }, { 284, 163 }, { 284, 178 }, { 292, 178 } });
	wave (c, { { 164, 165 }, { 164, 274 }, { 169, 274 } });
	wave (c, { { 252, 165 }, { 252, 274 }, { 247, 274 } });

	for (auto const& f : rails) {
		c.circle ((f.x + 12) / 2, 148 / 2., 1.9, 0x201c18ff);
		c.ring ((f.x + 12) / 2, 301 / 2., 1.7, 0x201c18ff, .9);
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
		if (d.param == ESE::FilterDepth) {
			c.circle ((d.x - e) / 2, (d.y + e) / 2, 2.1, 0xffffffff);
		} else {
			c.ring ((d.x - e) / 2, (d.y + e) / 2, 1.8, 0x24201cff, .9);
		}
		c.circle ((d.x + e) / 2, (d.y + e) / 2, 2.1, 0x18140eff);
		const double u = params[d.param].unit01 (l.values[d.param]), a = (-135 + 270 * u) * M_PI / 180, r = d.r * (d.r > 50 ? .66 : .53);
		light (c, d.x + r * sin (a), d.y - r * cos (a));
	}

	/* while it is moved, what it is worth */
	if (l.grab >= 0 && l.grab < n_dials + n_rails) {
		const bool        knob = l.grab < n_dials;
		const int         q    = knob ? dials[l.grab].param : rails[l.grab - n_dials].param;
		const std::string s    = params[q].text (l.values[q]);
		const double      cx = knob ? dials[l.grab].x : rails[l.grab - n_dials].x, below = knob ? dials[l.grab].y + dials[l.grab].r : 316;
		const double      w = 14 + 5.2 * s.size (), x = std::max (2., std::min (W / 2. - w - 2, cx / 2 - w / 2)), y = std::min (H / 2. - 18, below / 2 + 3);
		c.rect (x, y, w, 15, 0x14191cf2, 4);
		c.text (s, x + w / 2, y + 7.5, 9.5, 0xf4f4f6ff);
	}
}

} // namespace OL
