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
#include <functional>

#include "../comun/plugin.h"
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

typedef std::function<double (double, double)> Shape; ///< how far from its edge: less than 0 is inside

static double
capsule (double x, double y, double ax, double ay, double bx, double by, double r)
{
	const double dx = bx - ax, dy = by - ay, t = std::max (0., std::min (1., ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)));
	return hypot (x - ax - t * dx, y - ay - t * dy) - r;
}
static double
disc (double x, double y, double cx, double cy, double r)
{
	return hypot (x - cx, y - cy) - r;
}
static double
step (double a, double b, double x)
{
	x = std::max (0., std::min (1., (x - a) / (b - a)));
	return x * x * (3 - 2 * x);
}

/** light in grey: more than 0 is brighter */
class Panel
{
public:
	Panel () : _g (W * H), _plate (W * H, 0.f) {}

	void ground ()
	{
		/* leather: noise of several sizes, lit from the left and from above */
		std::vector<double> n (W * H);
		for (int o = 0; o < 4; ++o) {
			const double size = 26 / pow (2, o), amp = o == 0 ? .35 : o == 1 ? .8 : o == 2 ? 1 : .5;
			each ([&] (int x, int y, int i) { n[i] += amp * noise (x / size, y / size, o); });
		}
		each ([&] (int x, int y, int i) {
			const int    a = x > 1 ? i - 2 : i, b = y > 1 ? i - 2 * W : i;
			const double t = (x / (double) W * .75 + y / (double) H * .25), base = 170 - 96 * step (.05, .95, t);
			_g[i] = base + ((n[i] - n[a]) + (n[i] - n[b])) * 10 * (1 - .2 * t);
		});
	}
	/** smooth metal, with lines from side to side */
	void metal (Shape const& s)
	{
		each ([&] (int x, int y, int i) {
			const double in = 1 - step (-.7, .7, s (x, y));
			if (in > 0) {
				const double t = x / (double) W, v = 158 - 78 * step (.15, 1, t) + 7 * (noise (x / 60., y * .9, 9) + .6 * noise (x / 23., y * 1.7, 8)) - 10 * (y / (double) H - .5);
				_g[i] += (v - _g[i]) * in;
				_plate[i] = std::max<float> (_plate[i], in);
			}
		});
	}
	/** A line that has been cut: dark where the light goes away, bright in front of it.
	 * @p where says how much of it is there */
	void groove (Shape const& s, double strong = 1, std::function<double (double, double)> where = 0)
	{
		each ([&] (int x, int y, int i) {
			const double d = s (x, y);
			if (fabs (d) > 6) {
				return;
			}
			const double k = where ? where (x, y) : 1;
			if (k > 0) {
				_g[i] += k * strong * lit (s, x, y) * (d * exp (-d * d / 2.6)) * 125 - k * strong * 26 * exp (-d * d / 1.1);
			}
		});
	}
	/** something thick: its shadow, its body and its round edge */
	void raise (Shape const& s, double high, double body, double edge)
	{
		std::vector<float> dark (W * H);
		each ([&] (int x, int y, int i) { dark[i] = 1 - step (-high * .5, high * .9, s (x - high * .75, y - high * .75)); });
		each ([&] (int x, int y, int i) { _g[i] *= 1 - .62 * dark[i] * step (-1, 1, s (x, y)); });
		each ([&] (int x, int y, int i) {
			const double d = s (x, y), in = 1 - step (-.7, .7, d);
			if (in <= 0) {
				return;
			}
			const double t = x / (double) W;
			double       v = body - 60 * step (.2, 1, t) + 5 * noise (x / 60., y * .9, 9);
			const double u = std::min (1., -d / edge); /* 0 at the edge, 1 where it is flat */
			v += lit (s, x, y) * cos (u * 1.5708) * 145 * (1 - .1 * t);
			_g[i] += (std::max (6., v) - _g[i]) * in;
			_plate[i] = std::max<float> (_plate[i], in);
		});
	}
	/** a hollow around the big knob, and the turned metal in it */
	void dish (double cx, double cy, double outer, double inner)
	{
		each ([&] (int x, int y, int i) {
			const double d = hypot (x - cx, y - cy), in = 1 - step (outer - 1, outer + .5, d);
			if (in <= 0) {
				return;
			}
			const double a = atan2 (y - cy, x - cx), up = -cos (a - .7); /* 1 towards the light */
			double       v;
			if (d > inner) {
				/* a wide edge, white towards the light and also at the other side */
				const double u = (d - inner) / (outer - inner);
				v = 196 + 42 * cos (2 * (a - .7)) + 34 * sin (u * M_PI) - 26 * u * std::max (0., -up) - 30 * (1 - u) * std::max (0., up);
			} else {
				/* inside it is dark above and at the sides, and bright below */
				const double low = sin (a), w = d / inner;
				v = 118 + 112 * pow (std::max (0., low), 1.5) * w - 52 * std::max (0., -low) * w - 26 * fabs (cos (a)) * w + 7 * noise (d * .9, 3, 5);
			}
			_g[i] += (std::max (20., std::min (252., v)) - _g[i]) * in;
			_plate[i] = 1;
		});
	}
	/** the side of something round, that is only seen where there is no light */
	void side (double cx, double cy, double from, double to)
	{
		each ([&] (int x, int y, int i) {
			const double d = hypot (x - cx, y - cy);
			if (d < from - 1 || d > to + 1) {
				return;
			}
			const double up = -((x - cx) * .66 + (y - cy) * .75) / d, k = step (from - 1, from + 1, d) * (1 - step (to - 3, to + 1, d));
			_g[i] += k * (up > 0 ? 60 * up : 92 * up);
			_g[i] = std::max (14.f, _g[i]);
		});
	}
	void knob (double cx, double cy, double r)
	{
		each ([&] (int x, int y, int i) {
			/* its shadow falls below, at the right */
			const double s = hypot (x - cx - r * .16, y - cy - r * .2), k = 1 - step (r * .8, r * 1.27, s);
			_g[i] *= 1 - .5 * k;
		});
		each ([&] (int x, int y, int i) {
			const double d = hypot (x - cx, y - cy), in = 1 - step (r - .8, r + .8, d);
			if (in <= 0) {
				return;
			}
			const double up = d > 0 ? -((x - cx) * .74 + (y - cy) * .67) / d : 0, u = d / r;
			double       v  = 147 + 24 * up * u;
			/* the slope between its flat top and its side */
			const double slope = step (.75, .82, u) * (1 - step (.94, 1.0, u));
			v += slope * (up > 0 ? 96 * pow (up, 1.4) : 88 * up) - 58 * step (.93, 1, u);
			_g[i] += (std::max (18., std::min (250., v)) - _g[i]) * in;
		});
	}
	Picture take () const
	{
		Picture p;
		p.w = W;
		p.h = H;
		p.bgra.resize (W * H);
		for (int i = 0; i < W * H; ++i) {
			const double v = std::max (0., std::min (255., (double) _g[i]));
			/* a grey that is a bit blue where it is dark */
			const int r = (int) v, b = (int) std::min (255., v + 7 * (1 - v / 255));
			p.bgra[i]   = 0xff000000u | r << 16 | r << 8 | b;
		}
		return p;
	}

private:
	template<typename F> void each (F f)
	{
		for (int y = 0; y < H; ++y) {
			for (int x = 0; x < W; ++x) {
				f (x, y, y * W + x);
			}
		}
	}
	static double corner (int x, int y, int seed)
	{
		uint32_t h = x * 374761393u + y * 668265263u + seed * 2246822519u;
		h          = (h ^ (h >> 13)) * 1274126177u;
		return ((h ^ (h >> 16)) & 0xffff) / 32767.5 - 1;
	}
	static double noise (double x, double y, int seed)
	{
		const int    i = (int) floor (x), j = (int) floor (y);
		const double u = step (0, 1, x - i), v = step (0, 1, y - j);
		return (corner (i, j, seed) * (1 - u) + corner (i + 1, j, seed) * u) * (1 - v) + (corner (i, j + 1, seed) * (1 - u) + corner (i + 1, j + 1, seed) * u) * v;
	}
	/** 1 where the edge looks at the light, -1 where it looks away */
	static double lit (Shape const& s, double x, double y)
	{
		const double dx = s (x + .5, y) - s (x - .5, y), dy = s (x, y + .5) - s (x, y - .5), l = hypot (dx, dy);
		return l > 1e-6 ? -(dx * .66 + dy * .75) / l : 0;
	}

	std::vector<float> _g, _plate;
};

static Picture const&
panel ()
{
	static Picture p;
	if (p.w) {
		return p;
	}
	Panel a;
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
	p = a.take ();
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
