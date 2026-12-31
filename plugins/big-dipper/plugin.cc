/*
 * OpenLogic - Big Dipper: its controls and its window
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
#include "taps.h"

/* brand.h gives another name to a copy of one's own */
#if __has_include("brand.h") && !defined(OPENLOGIC_PUBLIC)
#include "brand.h"
#else
#define NAME "Big Dipper"
#define PANEL_MAKER "OPENLOGIC"
#define PANEL_NAME "BIG DIPPER"
#define PANEL_MODEL "BD-282"
#define MODEL_X 446
#endif

namespace OL {

/* ---- controls ---- */

using namespace BigDipper;
typedef BigDipper::Param Q;

static std::string
db (double v)
{
	char b[32];
	snprintf (b, sizeof (b), "%.1f dB", v > -.05 ? 0. : v);
	return v < -80 ? "-inf dB" : b;
}
static std::string show_tap (double u) { return db (20 * log10 (std::max (1e-9, pot (u, 47)))); }
static std::string show_direct (double u) { return db (20 * log10 (std::max (1e-9, pot (u, 23.5)))); }
static std::string show_low (double u) { return db (low_cut_db (u)); }
static std::string show_high (double u) { return db (high_cut_db (u)); }

static OL::Param const params[n_params] = {
	{ "Input", "", 0, 10, 5, 1, 0, 0, 1 },
	{ "LF Cut", "dB", 0, 1, 1, 1, 0, 0, 1, show_low },
	{ "HF Cut", "dB", 0, 1, 1, 1, 0, 0, 1, show_high },
	{ "Direct", "dB", 0, 1, 1, 1, 0, 0, 1, show_direct },
	{ "Taps 1 & 2", "dB", 0, 1, .7, 1, 0, 0, 1, show_tap },
	{ "Taps 3 & 4", "dB", 0, 1, .7, 1, 0, 0, 1, show_tap },
	{ "Taps 5 & 6", "dB", 0, 1, .65, 1, 0, 0, 1, show_tap },
	{ "Taps 7 & 8", "dB", 0, 1, .6, 1, 0, 0, 1, show_tap },
	{ "Feedback", "", 0, 10, 7, 1, 0, 0, 1 },
	{ "Echo Time", "ms", 1, 255, 120, 1, 0, 0, 0 },
	{ "Mode", "", 0, 1, 0, 1, 1, "Reverb|Echo", 0 },
	{ "Reverb", "", 0, 1, 1, 1, 1, "Medium|Long", 0 },
	{ "Program", "", 0, 15, 2, 1, 15, "Room 1|Room 2|Room 3|Room 4|Comb 6|Comb 10|Comb 22|Comb 38|Fatty|Cloud|Slap 1|Slap 2|Echo|Repeats 2|Repeats 3|Repeats 4", 0 },
	{ "Output", "", 0, 1, 1, 1, 1, "Dry|Mixed", 0 },
	{ "Push To Set", "", 0, 1, 1, 1, 1, "Hold|Set", 0 },
	{ "Power", "", 0, 1, 1, 1, 1, "Off|On", 0 },
};

/* The panel is that of a rack of three units. Places are in the pixels of the photograph
 * it was measured from, 2576 x 712, and Z takes them to the points of the window */
static const double W = 2576, H = 712, Z = 1000 / W;

About const&
about ()
{
	static const About a = { NAME, "0.1.0", { 0x4F4C4246, 0x58000001, 0x2B8E61D4, 0x9A37C05F }, params, n_params, 1000, 276, 1.3, true, "Fx|Reverb|Delay" };
	return a;
}

class DipperSound : public Sound
{
public:
	DipperSound (double rate) : _e (rate) {}
	void   set_params (double const* p) { _e.set_params (p); }
	void   note_on (int, double) {}
	void   note_off (int) {}
	void   bend (double) {}
	void   silence () { _e.clear (); }
	void   run (float* l, float* r, uint32_t n) { _e.run (l, r, n); }
	double light (int i) const { return i < 4 ? _e.light (i) : 0; }

private:
	Engine _e;
};

std::unique_ptr<Sound>
make_sound (double rate)
{
	return std::unique_ptr<Sound> (new DipperSound (rate));
}

/* ---- where things are ---- */

enum Paint { Black, Blue, Red, White };
static const double tone[4][3] = { { 24, 24, 26 }, { 26, 92, 156 }, { 222, 38, 34 }, { 232, 230, 218 } };

struct Dial {
	double x, y, r;
	int    param;
	Paint  paint;
	double turn; ///< degrees to each side
};
static Dial const dials[] = {
	{ 303, 320, 61, Q::Input, Black, 151 },   { 470, 320, 47, Q::LfCut, Black, 150 },    { 610, 320, 47, Q::HfCut, Black, 150 },
	{ 822, 322, 61, Q::Direct, Blue, 147 },   { 1036, 322, 61, Q::Taps12, Blue, 147 },   { 1252, 322, 61, Q::Taps34, Blue, 147 },
	{ 1467, 322, 61, Q::Taps56, Blue, 147 },  { 1682, 322, 61, Q::Taps78, Blue, 147 },   { 2171, 320, 61, Q::Feedback, Red, 151 },
	{ 2074, 530, 61, Q::EchoTime, Red, 151 },
};
static const int n_dials = sizeof (dials) / sizeof (dials[0]);

struct Button {
	double x, y, w, h; ///< from its centre
	Paint  paint;
	int    param;
	int    worth;
	double (*then) (double, double);
	bool (*in) (double value, int worth); ///< pressed
};
static double other (double now, double) { return now > .5 ? 0 : 1; }
static double other_row (double now, double) { return now < 8 ? now + 8 : now - 8; }
static double same_row (double now, double column) { return column + (now < 8 ? 0 : 8); }
static bool   is_on (double v, int) { return v > .5; }
static bool   is_up (double v, int) { return v < 8; }
static bool   is_column (double v, int c) { return ((int) v & 7) == c; }

static std::vector<Button> const&
buttons ()
{
	static std::vector<Button> l;
	if (l.empty ()) {
		l.push_back ({ 752, 592, 84, 46, Blue, Q::Program, 0, other_row, is_up });
		for (int i = 0; i < 8; ++i) {
			l.push_back ({ 909.5 + 80.2 * i, 592, 79, 46, Blue, Q::Program, i, same_row, is_column });
		}
		l.push_back ({ 1628, 592, 82, 46, Red, Q::Reverb, 0, other, is_on });
		l.push_back ({ 1789, 592, 82, 46, Red, Q::Set, 0, other, is_on });
		l.push_back ({ 1890, 384, 84, 46, Blue, Q::Mixed, 0, other, is_on });
		l.push_back ({ 1975, 384, 84, 46, Red, Q::Mode, 0, other, [] (double v, int) { return v < .5; } });
		l.push_back ({ 2296, 593, 92, 48, White, Q::Power, 0, other, is_on });
	}
	return l;
}

std::vector<Spot>
spots ()
{
	std::vector<Spot> l;
	for (auto const& d : dials) {
		l.push_back ({ Spot::Knob, d.x * Z, d.y * Z, (d.r + 4) * Z, d.param });
	}
	for (auto const& b : buttons ()) {
		l.push_back ({ Spot::Choice, (b.x - b.w / 2) * Z, (b.y - b.h / 2) * Z, 0, b.param, b.w * Z, b.h * Z, (double) b.worth, false, b.then });
	}
	return l;
}

/* ---- what is solid: made once, with its light from above ---- */

class Solid
{
public:
	Solid (int width) : _k (width / W), _w (width), _h ((int) lrint (H * width / W)), _c (3 * _w * _h) {}

	/** @p f gives for each place its colour and how much of it there is */
	template<typename F> void fill (double x0, double y0, double x1, double y1, F f)
	{
		for (int j = std::max (0, (int) (y0 * _k)), je = std::min (_h, (int) (y1 * _k) + 2); j < je; ++j) {
			for (int i = std::max (0, (int) (x0 * _k)), ie = std::min (_w, (int) (x1 * _k) + 2); i < ie; ++i) {
				double       rgb[3] = { 0, 0, 0 };
				const double in     = f ((i + .5) / _k, (j + .5) / _k, rgb);
				float*       c      = &_c[3 * (j * _w + i)];
				for (int q = 0; q < 3 && in > 0; ++q) {
					c[q] += (rgb[q] - c[q]) * std::min (1., in);
				}
			}
		}
	}
	/** 1 inside, with a soft edge of one pixel */
	double in (double d) const { return std::max (0., std::min (1., .5 - d * _k)); }

	void shadow (Shape const& s, double x, double y, double size, double dx, double dy, double blur, double dark)
	{
		fill (x - size - blur, y - size - blur, x + size + blur + dx, y + size + blur + dy, [&] (double u, double v, double*) { return dark * (1 - step (-blur, blur, s (u - dx, v - dy))); });
	}
	Picture take () const
	{
		Picture p;
		p.w = _w;
		p.h = _h;
		p.bgra.resize (_w * _h);
		uint32_t seed = 7;
		for (int i = 0; i < _w * _h; ++i) {
			/* less than one step of noise, so that no bands are seen in the dark */
			seed           = seed * 1664525u + 1013904223u;
			const double n = (seed >> 16) / 65536.;
			auto         q = [&] (int c) { return (uint32_t) std::max (0., std::min (255., _c[3 * i + c] + n)); };
			p.bgra[i]      = 0xff000000u | q (0) << 16 | q (1) << 8 | q (2);
		}
		return p;
	}

private:
	double             _k;
	int                _w, _h;
	std::vector<float> _c;
};

/* They are seen a bit from above: the cap comes forward, and so down, and its
 * body is seen behind it */
static double cap_y (Dial const& d) { return d.y + d.r * .12; }
static double cap_r (Dial const& d) { return d.r * .92; }
static double depth (Dial const& d) { return d.r * .27; }

static void
knob (Solid& s, Dial const& d)
{
	const double y0 = cap_y (d), R = cap_r (d), deep = depth (d);
	const Shape  body = [=] (double x, double y) { return capsule (x, y, d.x, y0, d.x, y0 - deep, R); };
	s.shadow (body, d.x, d.y, d.r + 8, 4, 18, 20, .8);
	s.shadow (body, d.x, d.y, d.r + 8, 2, 6, 7, .75);

	/* the body: a turned side with bites for the fingers, that shines above */
	s.fill (d.x - R - 3, y0 - deep - R - 3, d.x + R + 3, y0 + R + 3, [&] (double x, double y, double* c) {
		const double t = std::max (-1., std::min (1., (x - d.x) / R)), a = asin (t);
		/* how far back it is, 0 at the cap */
		const double back = std::max (0., std::min (1., (y0 - sqrt (std::max (0., R * R - (x - d.x) * (x - d.x))) - y) / deep));
		const double g    = fabs (remainder (a - .03, M_PI / 7)), bite = 1 - step (.03, .075, g), lip = step (.05, .09, g) * (1 - step (.1, .17, g));
		const double shine = exp (-pow ((a + .02) / .34, 2)) + .5 * exp (-pow ((a + .85) / .22, 2)) + .22 * exp (-pow ((a - .8) / .2, 2));
		const double v     = (20 + 178 * shine + 40 * lip * shine) * (1 - .8 * bite) * (1 - .3 * back);
		c[0] = v;
		c[1] = v * .99;
		c[2] = v * .97;
		return s.in (body (x, y));
	});
	/* where the cap ends */
	s.fill (d.x - R - 3, y0 - R - 4, d.x + R + 3, y0 + R + 3, [&] (double x, double y, double*) {
		const double q = hypot (x - d.x, y - y0) - R;
		return y < y0 ? .8 * (1 - step (0, 3.2, q)) * s.in (body (x, y)) : 0.;
	});
	double const* t = tone[d.paint];
	s.fill (d.x - R - 2, y0 - R - 2, d.x + R + 2, y0 + R + 2, [&] (double x, double y, double* c) {
		const double dx = x - d.x, dy = y - y0, q = hypot (dx, dy), up = q > 0 ? -(dx * .3 + dy * .95) / q : 0, rim = step (R - 4.5, R - 1.5, q);
		const double flat = 1.02 - .17 * dy / R - .07 * dx / R, lift = d.paint == Black ? 26 : 0;
		for (int i = 0; i < 3; ++i) {
			c[i] = (t[i] + lift) * flat + rim * (up > 0 ? (d.paint == Black ? 52 : 74) * up : (t[i] + lift) * .5 * up);
		}
		return s.in (q - R);
	});
}

static void
key (Solid& s, Button const& b, bool pressed)
{
	const double x0 = b.x - b.w / 2, x1 = b.x + b.w / 2, y0 = b.y - b.h / 2, y1 = b.y + b.h / 2;
	/* the hole, and the shadow of a key that is out */
	s.fill (x0 - 5, y0 - 4, x1 + 5, y1 + 5, [&] (double x, double y, double* c) {
		c[0] = c[1] = c[2] = 3;
		return s.in (box (x, y, x0 - 2, y0 - 2, x1 + 2, y1 + 2, 3));
	});
	double const* t = tone[b.paint];
	/* out, it is seen from above: its upper side, an edge that shines and its front.
	 * In, there is only the front, behind the panel */
	const double edge = y0 + (pressed ? 8 : b.h * .31), l = x0 + 2, r = x1 - 2, top = y0 + (pressed ? 6 : 1), low = y1 - (pressed ? 3 : 1);
	s.fill (x0, y0, x1, y1, [&] (double x, double y, double* c) {
		const double shine = exp (-pow ((y - edge) / (pressed ? 1.1 : 1.9), 2)), up = 1 - step (edge - .8, edge + .8, y), side = 1 - step (1.2, 3.4, x - l), far = 1 - step (1, 3.5, r - x), v = (y - edge) / (low - edge);
		for (int i = 0; i < 3; ++i) {
			const double above = t[i] * .9 + (pressed ? 0 : 52 + 14 * (y - top) / (edge - top)), front = t[i] * (pressed ? .74 - .1 * v : 1.02 - .24 * v);
			c[i] = front * (1 - up) + above * up + shine * (pressed ? 34 : 118) + side * (pressed ? 8 : 40) * (1 - .4 * up) - far * t[i] * .25;
		}
		return s.in (box (x, y, l, top, r, low, 2));
	});
	if (pressed) {
		s.fill (x0, y0, x1, y0 + 20, [&] (double, double y, double*) { return .55 * (1 - step (top, top + 11, y)); });
	}
}

static Solid
plate ()
{
	Solid s (2000);
	/* black and satin, as new */
	s.fill (0, 0, W, H, [] (double x, double y, double* c) {
		const double v = 25 + 5 * (1 - y / H) + 4 * exp (-pow ((x / W - .42) / .4, 2)) - 2, e = std::min (y, H - y);
		c[0] = v;
		c[1] = v;
		c[2] = v * 1.05;
		if (e < 4) {
			const double k = 1 - e / 4;
			for (int i = 0; i < 3; ++i) {
				c[i] += k * (y < H / 2 ? 34 : -14);
			}
		}
		return 1.;
	});
	/* the slots of the rack */
	for (double x : { 45., 2531. }) {
		for (double y : { 202., 513. }) {
			const Shape hole = [=] (double u, double v) { return capsule (u, v, x - 9, y, x + 9, y, 18); };
			s.fill (x - 34, y - 26, x + 34, y + 26, [&] (double u, double v, double* c) {
				const double l = (v - y) / 20;
				c[0] = c[1] = c[2] = l > 0 ? 24 + 60 * l : 12;
				return s.in (hole (u, v) - 2.5);
			});
			s.fill (x - 34, y - 26, x + 34, y + 26, [&] (double u, double v, double* c) {
				c[0] = c[1] = c[2] = 5;
				return s.in (hole (u, v));
			});
		}
	}
	/* the screws, black too */
	static double const at[][3] = { { 180, 103, 19 }, { 180, 571, 19 }, { 618, 589, 15 }, { 2400, 103, 19 }, { 2400, 571, 19 }, { 1921, 589, 15 } };
	int turn = 0;
	for (auto const& q : at) {
		const double x = q[0], y = q[1], r = q[2], a = .3 + 1.1 * turn++;
		s.fill (x - r - 4, y - r - 4, x + r + 4, y + r + 4, [&] (double u, double v, double* c) {
			const double dx = u - x, dy = v - y, d = hypot (dx, dy), up = d > 0 ? -(dx * .35 + dy * .94) / d : 0, rim = step (r - 5, r - 1, d);
			const double p = dx * cos (a) + dy * sin (a), o = dy * cos (a) - dx * sin (a), cross = std::min (std::max (fabs (p) - r * .55, fabs (o) - r * .13), std::max (fabs (o) - r * .55, fabs (p) - r * .13));
			c[0] = c[1] = c[2] = std::max (3., 30 - 8 * dy / r + rim * 34 * up - 26 * s.in (cross));
			return s.in (d - r);
		});
	}
	/* the windows of the lights */
	for (int i = 0; i < 5; ++i) {
		const double x = i < 4 ? 297 + 75 * i : 2196, y = i < 4 ? 620 : 618;
		s.fill (x - 28, y - 14, x + 28, y + 14, [&] (double u, double v, double* c) {
			c[0] = c[1] = c[2] = 6;
			return s.in (box (u, v, x - 24, y - 10, x + 24, y + 10, 2));
		});
	}
	for (auto const& d : dials) {
		knob (s, d);
	}
	return s;
}

/** with all the keys out, or all of them in */
static Picture const&
panel (bool pressed)
{
	static Picture p[2];
	if (!p[pressed].w) {
		Solid s = plate ();
		for (auto const& b : buttons ()) {
			key (s, b, pressed);
		}
		p[pressed] = s.take ();
	}
	return p[pressed];
}

/* ---- what is printed ---- */

typedef std::vector<std::pair<double, double>> Way;
static const Color ink = 0xdcdedcff;

class Print
{
public:
	Print (Canvas& c) : _c (c) {}
	void word (std::string const& s, double x, double y, double size, double wide = 1, Align a = Center, char const* font = "Arial", bool bold = false) 
	{
		/* twice, almost in the same place: between the thin letter and the bold one */
		for (double e : { -.55, .55 }) {
			_c.text (s, (x + e) * Z, y * Z, size * Z, ink, a, font, false, bold, 0, wide);
		}
	}
	void way (Way const& l, double w = 4, bool arrow = false)
	{
		for (size_t i = 1; i < l.size (); ++i) {
			double       x0 = l[i - 1].first, y0 = l[i - 1].second, x1 = l[i].first, y1 = l[i].second;
			const double n = hypot (x1 - x0, y1 - y0), ux = (x1 - x0) / n * w / 2, uy = (y1 - y0) / n * w / 2;
			/* the corners are full */
			if (i > 1) {
				x0 -= ux;
				y0 -= uy;
			}
			if (i + 1 < l.size ()) {
				x1 += ux;
				y1 += uy;
			}
			_c.line (x0 * Z, y0 * Z, x1 * Z, y1 * Z, ink, w * Z);
		}
		if (arrow) {
			const double x = l.back ().first, y = l.back ().second, a = atan2 (y - l[l.size () - 2].second, x - l[l.size () - 2].first);
			/* a head, made of lines */
			for (int k = 0; k <= 10; ++k) {
				const double t = k / 10. * 15, h = t * .38;
				const double px = x - t * cos (a), py = y - t * sin (a);
				_c.line ((px + h * sin (a)) * Z, (py - h * cos (a)) * Z, (px - h * sin (a)) * Z, (py + h * cos (a)) * Z, ink, 1.9 * Z);
			}
		}
	}
	void dot (double x, double y, double r) { _c.circle (x * Z, y * Z, r * Z, ink); }
	void sum (double x, double y, double r)
	{
		_c.ring (x * Z, y * Z, r * Z, ink, 6 * Z);
		way ({ { x - 17, y }, { x + 17, y } });
		way ({ { x, y - 17 }, { x, y + 17 } });
	}
	void frame (double x0, double y0, double x1, double y1) { _c.frame (x0 * Z, y0 * Z, (x1 - x0) * Z, (y1 - y0) * Z, ink, 6 * Z); }
	/** a resistor that is moved */
	void level (double x, double y)
	{
		way ({ { x + 9, y - 28 }, { x - 5, y - 21 }, { x + 9, y - 13 }, { x - 7, y - 4 }, { x + 9, y + 5 }, { x - 5, y + 14 }, { x + 9, y + 23 }, { x + 2, y + 29 } }, 3.6);
		way ({ { x - 22, y + 17 }, { x + 26, y - 21 } }, 3.6, true);
	}
	/** a key, in or out */
	void symbol (double x, double y, bool out)
	{
		const double h = out ? 26 : 12;
		way ({ { x - 29, y }, { x + 29, y } });
		way ({ { x - 16, y }, { x - 16, y - h }, { x + 16, y - h }, { x + 16, y } }, 4);
	}

private:
	Canvas& _c;
};

static void
print (Canvas& c)
{
	Print        p (c);
	const double wide = 1.34; /* as the extended Helvetica of the panel */

	/* how it works, above */
	p.word ("IN", 229, 125, 19);
	p.way ({ { 250, 125 }, { 341, 125 } }, 4, true);
	p.level (307, 125);
	p.sum (376, 125, 32);
	p.way ({ { 500, 33 }, { 456, 33 }, { 401, 93 } }, 4, true);
	p.word ("REVERB/ECHO", 511, 34, 20, 1, Left);
	p.way ({ { 319, 125 }, { 319, 176 }, { 377, 176 } }, 4, true);
	p.word ("DIRECT", 383, 177, 20, 1, Left);
	p.way ({ { 409, 125 }, { 436, 125 } }, 4, true);
	p.frame (439, 93, 642, 157);
	static char const* const hz[] = { "60", "300", "2k", "7kHz" };
	static const double      hx[] = { 460, 512, 567, 612 };
	for (int i = 0; i < 4; ++i) {
		p.word (hz[i], hx[i], 106, 17);
	}
	p.way ({ { 447, 119 }, { 634, 119 } }, 3.6);
	p.way ({ { 449, 133 }, { 474, 133 }, { 503, 119 } }, 3.6);
	p.way ({ { 449, 147 }, { 468, 147 }, { 517, 119 } }, 3.6);
	p.way ({ { 632, 133 }, { 607, 133 }, { 578, 119 } }, 3.6);
	p.way ({ { 632, 147 }, { 613, 147 }, { 564, 119 } }, 3.6);
	p.way ({ { 645, 125 }, { 988, 125 } }, 4, true);
	p.frame (993, 102, 1732, 149);
	p.word ("MULTI-TAP DIGITAL DELAY", 1185, 126, 21.5, 1.07);
	p.word ("REVERBERATION PROCESSOR", 1527, 126, 21.5, 1.07);
	p.sum (1481, 53, 31);
	p.way ({ { 1188, 99 }, { 1188, 36 }, { 1405, 36 }, { 1450, 44 } }, 4, true);
	p.way ({ { 1214, 99 }, { 1214, 55 }, { 1448, 55 } }, 4, true);
	p.way ({ { 1238, 99 }, { 1238, 88 } });
	p.way ({ { 1432, 99 }, { 1432, 90 } });
	p.dot (1391, 66, 3.4);
	p.dot (1401, 77, 3.4);
	p.dot (1413, 86, 3.4);
	p.way ({ { 1420, 73 }, { 1451, 65 } }, 4, true);
	p.way ({ { 1445, 99 }, { 1461, 79 } }, 4, true);
	p.way ({ { 1512, 53 }, { 1863, 53 }, { 1863, 114 }, { 1955, 114 } });
	p.way ({ { 1677, 99 }, { 1677, 80 }, { 1819, 80 }, { 1819, 146 }, { 1955, 146 } });
	p.dot (1956, 114, 6);
	p.dot (1956, 146, 6);
	p.dot (1995, 128, 6);
	p.way ({ { 1956, 119 }, { 1995, 128 } });
	p.word ("REVERB", 1942, 100, 18, .95, Right);
	p.word ("ECHO", 1928, 133, 18, .95, Right);
	p.way ({ { 1995, 128 }, { 2233, 128 }, { 2233, 31 }, { 2137, 31 } }, 4, true);
	p.level (2172, 128);
	for (double x : { 1028., 1051., 1245., 1266., 1463., 1483., 1669., 1695. }) {
		p.way ({ { x, 151 }, { x, 173 } }, 4, true);
	}
	p.way ({ { 1193, 185 }, { 1039, 185 }, { 1039, 198 } });
	p.way ({ { 1525, 185 }, { 1682, 185 }, { 1682, 198 } });
	p.word ("AUDITION DELAY MIXER", 1359, 186, 21.5, 1.2);
	p.way ({ { 750, 176 }, { 775, 176 } }, 4, true);
	p.way ({ { 764, 176 }, { 823, 176 }, { 823, 192 } });

	/* the knobs */
	p.word ("INPUT LEVEL", 303, 224, 22, wide);
	p.word ("EQUALIZATION", 541, 208, 22, wide);
	p.word ("LF CUT", 470, 236, 22.5, 1.12);
	p.word ("HF CUT", 610, 236, 22.5, 1.12);
	p.word ("DIRECT", 822, 208, 22, 1.2);
	static char const* const taps[] = { "TAPS 1 & 2", "TAPS 3 & 4", "TAPS 5 & 6", "TAPS 7 & 8" };
	for (int i = 0; i < 4; ++i) {
		p.word (taps[i], dials[4 + i].x, 209, 22, 1.15);
	}
	p.word ("REVERB/ECHO", 2171, 195, 22, wide);
	p.word ("FEEDBACK", 2171, 224, 22, wide);

	struct Mark {
		char const* s;
		double      x, y;
	};
	static const Mark ten[] = { { "0", -36, 68 }, { "2", -76, 0 }, { "4", -36, -66 }, { "6", 37, -66 }, { "8", 76, 0 }, { "10", 37, 68 } };
	static const Mark cut[] = { { "10", -33, 57 }, { "8", -59, 0 }, { "7", -29, -56 }, { "5", 31, -56 }, { "3", 59, 0 }, { "0dB", 33, 57 } };
	static const Mark mix[] = { { "\u221e", -50, 78 }, { "18", -91, 21 }, { "12", -74, -58 }, { "9", -25, -88 }, { "6", 54, -67 }, { "3", 82, 7 }, { "0dB", 50, 78 } };
	static const Mark ms[]  = { { "0", -45, 80 }, { "30", -82, 43 }, { "60", -90, -16 }, { "90", -63, -63 }, { "120", -19, -87 }, { "150", 34, -80 }, { "180", 81, -42 }, { "210", 89, 11 }, { "240", 68, 62 }, { "255", 41, 81 } };
	for (int i = 0; i < n_dials; ++i) {
		Dial const& d = dials[i];
		auto        l = [&] (Mark const* m, int n, double size) {
            for (int k = 0; k < n; ++k) {
				const bool inf = m[k].s[0] < 0;
				p.word (m[k].s, d.x + m[k].x, d.y + m[k].y, inf ? size * 1.5 : size, inf ? 1 : .98);
			}
		};
		if (d.param == Q::Input || d.param == Q::Feedback) {
			l (ten, 6, 19);
		} else if (d.param == Q::LfCut || d.param == Q::HfCut) {
			l (cut, 6, 18);
		} else if (d.param == Q::EchoTime) {
			l (ms, 10, 18);
		} else {
			l (mix, 7, 23);
		}
	}

	/* the keys */
	p.symbol (1811, 346, false);
	p.symbol (1811, 452, true);
	p.word ("MIXED", 1890, 341, 22, .9);
	p.word ("REVERB", 1975, 341, 22, .9);
	p.word ("DRY", 1890, 437, 22, .9);
	p.word ("ECHO", 1975, 437, 22, .9);
	p.word ("AUDITION DELAY PROGRAMS", 1190, 479, 22, wide);
	p.word ("REVERB", 1628, 480, 22, wide);
	p.word ("PROGRAM", 1628, 509, 22, wide);
	static char const* const up[] = { "1", "2", "3", "4", "6", "10", "22", "38" }, * const low[] = { "FATTY", "CLOUD", "SLAP 1", "SLAP 2", "ECHO", "2", "3", "4" };
	for (int i = 0; i < 8; ++i) {
		p.word (up[i], 909.5 + 80.2 * i, 547, 22, .9);
		p.word (low[i], 909.5 + 80.2 * i, 659, 22, .84);
	}
	auto over = [&] (char const* s, double x0, double x1, double half, double y, double leg) {
		const double m = (x0 + x1) / 2;
		p.way ({ { m - half, y }, { x0, y }, { x0, y + leg } });
		p.way ({ { m + half, y }, { x1, y }, { x1, y + leg } });
		p.word (s, m, y + 1, 22, 1.02);
	};
	over ("ROOMS", 910, 1151, 50, 514, 18);
	over ("COMBS", 1230, 1471, 50, 514, 18);
	over ("DELAY CLUSTERS", 910, 1230, 106, 691, -16);
	p.word ("SPACE REPEATS", 1391, 692, 22, 1.08);
	p.way ({ { 756, 558 }, { 756, 534 }, { 799, 534 } });
	p.symbol (834, 545, false);
	p.way ({ { 756, 626 }, { 756, 669 }, { 799, 669 } });
	p.symbol (834, 685, true);
	p.word ("LONG", 1628, 547, 23, .92);
	p.word ("MEDIUM", 1628, 659, 23, .95);
	p.word ("PUSH TO SET", 1787, 659, 23, .97);
	p.way ({ { 1787, 676 }, { 1787, 699 }, { 2071, 699 }, { 2071, 688 } });
	p.word ("ECHO DELAY TIME (ms)", 2074, 652, 21.5, 1.13);
	p.word ("(ECHO MODE ONLY)", 2074, 675, 17);
	p.word ("POWER", 2297, 537, 22, 1.28);

	/* its name, and the lights */
	p.word (PANEL_MAKER, 108, 443, 27, 1.08, Left, "Georgia", false);
	p.word (PANEL_NAME, 205, 507, 34, 1.12, Left, "Rockwell", false);
	p.word (PANEL_MODEL, MODEL_X, 509, 26, 1.08, Left);
	static char const* const db[] = { "\u221230", "\u221215", "\u22126", "0" };
	for (int i = 0; i < 4; ++i) {
		p.word (db[i], 297 + 75 * i - (i < 3 ? 5 : 0), 588, 21, .92);
	}
	p.word ("PEAK LEVEL-dB", 410, 664, 22, 1.12);
}

/* ---- the window ---- */

static void
lamp (Canvas& c, double x, double y, Color k, bool on)
{
	if (on) {
		c.rect ((x - 32) * Z, (y - 18) * Z, 64 * Z, 36 * Z, (k & 0xffffff00) | 0x22, 14 * Z);
	}
	const uint32_t r = k >> 24, g = k >> 16 & 255, b = k >> 8 & 255;
	c.rect ((x - 21) * Z, (y - 7.5) * Z, 42 * Z, 15 * Z, on ? k : (r * 34 / 100 + 14) << 24 | (g * 34 / 100 + 14) << 16 | (b * 34 / 100 + 14) << 8 | 255, 1.5 * Z);
	c.rect ((x - 19) * Z, (y - 6) * Z, 38 * Z, 4 * Z, on ? 0xffffff70 : 0xffffff18, 1 * Z);
}

void
paint (Canvas& c, Look const& l)
{
	const bool power = l.values[Q::Power] > .5;
	c.picture (panel (false), 0, 0, 1000, about ().height);
	for (auto const& b : buttons ()) {
		if (b.in (l.values[b.param], b.worth)) {
			c.part (panel (true), (b.x - b.w / 2 - 3) / W, (b.y - b.h / 2 - 3) / H, (b.w + 6) / W, (b.h + 6) / H, 1000, about ().height);
		}
	}
	print (c);

	static const Color lit[] = { 0x38e070ff, 0x38e070ff, 0xffb020ff, 0xff3428ff };
	for (int i = 0; i < 4; ++i) {
		lamp (c, 297 + 75 * i, 620, lit[i], power && l.lights && l.lights[i] > 0);
	}
	lamp (c, 2196, 618, 0xff3428ff, power);

	for (auto const& d : dials) {
		const double u = params[d.param].unit01 (l.values[d.param]), a = (2 * u - 1) * d.turn * M_PI / 180, x = sin (a), y = -cos (a);
		/* above, it goes on over the body */
		const double far = cap_r (d) - 2 + std::max (0., -y) * depth (d);
		c.line (d.x * Z, cap_y (d) * Z, (d.x + far * x) * Z, (cap_y (d) + far * y) * Z, 0xf6f6f2ff, 4.4 * Z);
	}

	/* while it is moved, what it is worth */
	if (l.grab >= 0 && l.grab < n_dials) {
		Dial const&       d = dials[l.grab];
		const std::string s = params[d.param].text (l.values[d.param]);
		const double      w = 12 + 5 * s.size (), x = std::max (2., std::min (998 - w, d.x * Z - w / 2)), y = std::min (about ().height - 16, (d.y + d.r + 10) * Z);
		c.rect (x, y, w, 14, 0x000000d8, 3);
		c.frame (x, y, w, 14, 0xffffff50, .6, 3);
		c.text (s, x + w / 2, y + 7, 9, 0xffffffff);
	}
}

} // namespace OL
