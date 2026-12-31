/*
 * OpenLogic - windows of instruments, made of a list of pieces
 *
 * Each piece has its place, its control, its word and its page. From the
 * list come what can be taken with the pointer and most of what is seen.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <algorithm>
#include <cmath>
#include <functional>
#include <string>
#include <vector>

#include "plugin.h"

namespace OL {
namespace Gear {

struct Item {
	enum Kind { Dial, Rise /* a slider up and down */, Across, Rocker /* up is on */, Lamp /* a button that is lit */, Pick /* a menu */, Number /* it is dragged */, Tab /* one of the choices of its control */, Pad /* two at once */ } kind;
	double      x, y; ///< of a dial and a lamp, their middle; of the rest, their corner
	double      w, h; ///< of a dial and a lamp, w is their radius
	int         param;
	char const* word;
	int         page  = -1;
	double      worth = 0; ///< of a tab
	bool (*when) (double const*) = 0; ///< besides its page
	int  also = -1; ///< of a pad, what goes up
};

/** The control that says what page is open, and all that can be asked about pages */
extern int const page_param;
template<int N> bool on_page (double const* v) { return (int) (v[page_param] + .5) == N; }
inline bool (*page_test (int n)) (double const*)
{
	static bool (*const t[]) (double const*) = { on_page<0>, on_page<1>, on_page<2>, on_page<3>, on_page<4>, on_page<5> };
	return n < 0 ? 0 : t[n];
}
inline bool
seen (Item const& i, double const* v)
{
	return (i.page < 0 || (page_param >= 0 && (int) (v[page_param] + .5) == i.page)) && (!i.when || i.when (v));
}
inline double other (double v, double) { return v < .5; }

inline std::vector<Spot>
spots_of (std::vector<Item> const& items)
{
	std::vector<Spot> l;
	for (auto const& i : items) {
		Spot s = { Spot::Knob, i.x, i.y, i.w + 3, i.param };
		switch (i.kind) {
			case Item::Dial: break;
			case Item::Rise: s = { Spot::Fader, i.x - 4, i.y - 6, i.h, i.param, i.w + 8, i.h + 12 }; break;
			case Item::Across: s = { Spot::Fader, i.x - 8, i.y - 5, i.w, i.param, i.w + 16, i.h + 10 }; s.across = true; break;
			case Item::Rocker: s = { Spot::Choice, i.x, i.y, 0, i.param, i.w, i.h }; s.then = other; break;
			case Item::Lamp: s = { Spot::Choice, i.x - i.w, i.y - i.w, 0, i.param, 2 * i.w, 2 * i.w }; s.then = other; break;
			case Item::Pick: s = { Spot::Menu, i.x, i.y, 0, i.param, i.w, i.h }; break;
			case Item::Number: s = { Spot::Fader, i.x, i.y, 120, i.param, i.w, i.h }; break;
			case Item::Pad: s = { Spot::Pad, i.x, i.y, 0, i.param, i.w, i.h }; s.also = i.also; break;
			case Item::Tab: s = { Spot::Choice, i.x, i.y, 0, i.param, i.w, i.h, i.worth }; break;
		}
		s.when = i.when ? i.when : page_test (i.page); /* who asks for more, asks for its page too */
		l.push_back (s);
	}
	return l;
}

/* ---- what they are made of ---- */

inline Color
mix (Color a, Color b, double u)
{
	Color o = 0;
	for (int s = 0; s < 32; s += 8) {
		o |= (Color) lrint (((a >> s) & 255) * (1 - u) + ((b >> s) & 255) * u) << s;
	}
	return o;
}
inline double
grain (int x, int y, int seed)
{
	uint32_t h = x * 374761393u + y * 668265263u + seed * 2246822519u;
	h          = (h ^ (h >> 13)) * 1274126177u;
	return ((h ^ (h >> 16)) & 0xffff) / 65535.;
}
inline double
cloud (double x, double y, int seed)
{
	const int    i = (int) floor (x), j = (int) floor (y);
	double       u = x - i, v = y - j;
	u = u * u * (3 - 2 * u);
	v = v * v * (3 - 2 * v);
	return (grain (i, j, seed) * (1 - u) + grain (i + 1, j, seed) * u) * (1 - v) + (grain (i, j + 1, seed) * (1 - u) + grain (i + 1, j + 1, seed) * u) * v;
}
inline uint32_t
pixel (double r, double g, double b)
{
	const auto c = [] (double v) { return (uint32_t) std::max (0., std::min (255., v)); };
	return 0xff000000u | c (r) << 16 | c (g) << 8 | c (b);
}
/** wood with its lines from side to side, at twice the size; @p up turns them */
inline Picture
wood (int w, int h, Color light, Color dark, int seed, bool up = false)
{
	Picture p;
	p.w = w;
	p.h = h;
	p.bgra.resize (w * h);
	for (int y = 0; y < h; ++y) {
		for (int x = 0; x < w; ++x) {
			const double a = up ? y : x, b = up ? x : y, bend = 14 * cloud (a / 260., b / 90., seed);
			const double v = .55 * cloud (a / 300., (b + bend) / 5., seed + 1) + .3 * cloud (a / 70., (b + bend) / 1.6, seed + 2) + .15 * cloud (a / 9., b / 1.1, seed + 3);
			const double u = std::max (0., std::min (1., (v - .25) * 1.7)), sh = 1.06 - .16 * y / h;
			p.bgra[y * w + x] = pixel ((((dark >> 24) & 255) * (1 - u) + ((light >> 24) & 255) * u) * sh, (((dark >> 16) & 255) * (1 - u) + ((light >> 16) & 255) * u) * sh, (((dark >> 8) & 255) * (1 - u) + ((light >> 8) & 255) * u) * sh);
		}
	}
	return p;
}
/** metal brushed from side to side, or skin when @p skin */
inline Picture
sheet (int w, int h, Color top, Color low, double rough, bool skin, int seed)
{
	Picture p;
	p.w = w;
	p.h = h;
	p.bgra.resize (w * h);
	for (int y = 0; y < h; ++y) {
		const Color c = mix (top, low, y / (double) h);
		for (int x = 0; x < w; ++x) {
			const double n = skin ? cloud (x / 3.1, y / 3.1, seed) - cloud ((x + 1.4) / 3.1, (y + 1.4) / 3.1, seed) : cloud (x / 60., y, seed) + .5 * cloud (x / 9., y, seed + 1) - .75;
			p.bgra[y * w + x] = pixel (((c >> 24) & 255) + n * rough, ((c >> 16) & 255) + n * rough, ((c >> 8) & 255) + n * rough);
		}
	}
	return p;
}

/** how the pieces of one instrument look */
struct Style {
	char const* face;
	Color       word, bright, value;
	double      size; ///< of its words
	enum Knob { Ivory /* pale, with a dot */, Ribbed /* black, with a white line */, Metal /* a wide edge and black inside */, Grey /* with an arc of colour */ } knob;
	Color accent;
	bool  ticks = true;
	bool  above = true; ///< the word of a dial is over it
};

inline void
text (Canvas& c, Style const& s, std::string const& t, double x, double y, double size, Color k, Align at = Center, bool bold = false)
{
	c.text (t, x, y, size, k, at, s.face, false, bold);
}
inline void
dial (Canvas& c, Style const& s, double x, double y, double r, double u, double zero, bool hot)
{
	const double from = -140, a = (from + 280 * u) * M_PI / 180, sa = sin (a), ca = cos (a);
	if (s.ticks) {
		for (int i = 0; i <= 10; ++i) {
			const double t = (from + 28 * i) * M_PI / 180, d = i % 5 ? 2.6 : 4;
			c.line (x + (r + 3) * sin (t), y - (r + 3) * cos (t), x + (r + 3 + d) * sin (t), y - (r + 3 + d) * cos (t), mix (s.word, 0x80808000 | (s.word & 255), .15), .9);
		}
	}
	c.circle (x + r * .05, y + r * .16, r * 1.08, 0x00000050);
	switch (s.knob) {
		case Style::Ivory:
			c.circle (x, y, r, 0x908e8aff);
			for (int i = 0; i < 6; ++i) {
				c.circle (x, y - .3 + i * .1, r * (.95 - .03 * i), mix (0xfafaf6ff, 0xdcdad4ff, i / 5.));
			}
			c.circle (x + r * .72 * sa, y - r * .72 * ca, r * .1, 0x55524eff);
			break;
		case Style::Ribbed:
			for (int i = 0; i < 36; ++i) {
				const double t = (i * 10 + 280 * u) * M_PI / 180;
				c.circle (x + r * .94 * sin (t), y - r * .94 * cos (t), r * .09, 0x2c2a28ff);
			}
			c.circle (x, y, r * .95, 0x1c1b1aff);
			c.ring (x, y, r * .8, 0x4a4845ff, .8);
			for (int i = 0; i < 6; ++i) {
				c.circle (x, y, r * (.78 - .1 * i), mix (0x32302eff, 0x26252400 | 255, i / 5.));
			}
			c.line (x + r * .48 * sa, y - r * .48 * ca, x + r * .82 * sa, y - r * .82 * ca, 0xf4f2eeff, r * .11);
			break;
		case Style::Metal:
			for (int i = 0; i < 40; ++i) { /* light at both sides, as turned metal */
				const double t = i * 9 * M_PI / 180, g = .5 + .5 * cos (2 * (t - .7));
				c.line (x + r * .6 * sin (t), y - r * .6 * cos (t), x + r * .99 * sin (t), y - r * .99 * cos (t), mix (0x6c6c6cff, 0xf6f6f6ff, g), r * .17);
			}
			c.ring (x, y, r, 0x505050ff, .8);
			c.circle (x, y, r * .62, 0x141414ff);
			c.circle (x, y, r * .54, 0x2c2c2cff);
			c.line (x + r * .7 * sa, y - r * .7 * ca, x + r * .97 * sa, y - r * .97 * ca, 0x101010ff, r * .11);
			break;
		case Style::Grey: {
			const int n = std::max (1, (int) (fabs (u - zero) * 40));
			c.circle (x, y, r * 1.12, 0x1c242cff);
			for (int i = 0; i < n && fabs (u - zero) > .003; ++i) {
				const double p = (from + 280 * (zero + (u - zero) * i / n)) * M_PI / 180, q = (from + 280 * (zero + (u - zero) * (i + 1.06) / n)) * M_PI / 180;
				c.line (x + r * 1.04 * sin (p), y - r * 1.04 * cos (p), x + r * 1.04 * sin (q), y - r * 1.04 * cos (q), s.accent, r * .13);
			}
			c.circle (x, y, r * .92, 0x70787cff);
			for (int i = 0; i < 7; ++i) {
				c.circle (x - r * .03 * i, y - r * .045 * i, r * (.88 - .09 * i), mix (0x8a9296ff, 0xf0f4f4ff, i / 6.));
			}
			c.line (x + r * .5 * sa, y - r * .5 * ca, x + r * .9 * sa, y - r * .9 * ca, 0x181c20ff, r * .12);
			break;
		}
	}
	if (hot) {
		c.ring (x, y, r, 0xffffff40, 1);
	}
}

/** All the pieces that are now in sight, but the ones that @p own paints and says true */
inline void
paint_items (Canvas& c, Style const& s, std::vector<Item> const& items, Look const& l, std::function<bool (Item const&, double)> own = 0)
{
	double const* v = l.values;
	for (size_t n = 0; n < items.size (); ++n) {
		Item const& i = items[n];
		if (!seen (i, v)) {
			continue;
		}
		Param const& p = about ().params[i.param];
		const double u = p.unit01 (v[i.param]), zero = p.lo < 0 && p.hi > 0 ? p.unit01 (0) : 0;
		const bool   on = v[i.param] > .5 * (p.lo + p.hi), hot = l.hover == (int) n || l.grab == (int) n;
		if (own && own (i, u)) {
			continue;
		}
		switch (i.kind) {
			case Item::Dial:
				dial (c, s, i.x, i.y, i.w, u, zero, hot);
				text (c, s, i.word, i.x, s.above ? i.y - i.w - 14 : i.y + i.w + 13, s.size, s.word);
				break;
			case Item::Rise:
				c.rect (i.x + i.w / 2 - 1.5, i.y, 3, i.h, 0x101010ff, 1.5);
				if (s.knob == Style::Grey) {
					const double a = i.y + i.h * (1 - u), b = i.y + i.h * (1 - zero);
					c.rect (i.x + i.w / 2 - 1.2, std::min (a, b), 2.4, fabs (a - b), s.accent, 1);
				}
				c.rect (i.x, i.y + i.h * (1 - u) - 5, i.w, 11, 0x00000060, 3);
				c.rect (i.x, i.y + i.h * (1 - u) - 6, i.w, 11, 0xe4e2deff, 3);
				c.line (i.x + 1, i.y + i.h * (1 - u) - .5, i.x + i.w - 1, i.y + i.h * (1 - u) - .5, 0x807e7aff, 1);
				text (c, s, i.word, i.x + i.w / 2, i.y - 13, s.size, s.word);
				break;
			case Item::Across:
				c.rect (i.x, i.y + i.h / 2 - 1.5, i.w, 3, 0x181410ff, 1.5);
				c.rect (i.x + i.w * u - 8, i.y + i.h / 2 - 5, 17, 11, 0x00000050, 4);
				c.rect (i.x + i.w * u - 8, i.y + i.h / 2 - 6, 17, 11, 0xf2f0ecff, 4);
				c.line (i.x + i.w * u + .5, i.y + i.h / 2 - 5, i.x + i.w * u + .5, i.y + i.h / 2 + 4, 0x8c8a86ff, 1);
				text (c, s, i.word, i.x, i.y - 6, s.size, s.word, Left);
				break;
			case Item::Rocker: {
				c.rect (i.x - 2, i.y - 2, i.w + 4, i.h + 4, 0x080808ff, 3);
				c.rect (i.x, i.y, i.w, i.h, on ? 0xf8f4dcff : 0xb4aa98ff, 2);
				c.rect (i.x, on ? i.y : i.y + i.h - 6, i.w, 6, on ? 0xd8d0b0ff : 0x80786aff, 2);
				std::string a = "ON", b = "OFF";
				if (p.names && std::string (p.names) != "Off|On") {
					b = p.text (p.lo);
					a = p.text (p.hi);
				}
				text (c, s, a, i.x + i.w / 2, i.y + 15, 8.5, on ? 0x1c1a16ff : 0x6c665aff, Center, true);
				text (c, s, b, i.x + i.w / 2, i.y + i.h - 15, 8.5, on ? 0x8c866cff : 0x1c1a16ff, Center, true);
				text (c, s, i.word, i.x + i.w / 2, i.y + i.h + 13, s.size, s.word);
				break;
			}
			case Item::Lamp:
				c.circle (i.x, i.y + .8, i.w + 1, 0x00000080);
				c.circle (i.x, i.y, i.w, 0x3c3a38ff);
				c.circle (i.x, i.y, i.w * .8, on ? s.accent : 0x6c6a68ff);
				c.ring (i.x, i.y + .5, i.w * .38, on ? 0xffffffe0 : 0xd0d0d0a0, 1.2);
				c.line (i.x, i.y - i.w * .5, i.x, i.y, on ? 0xffffffe0 : 0xd0d0d0a0, 1.2);
				text (c, s, i.word, i.x + i.w + 8, i.y, s.size * 1.35, s.word, Left);
				break;
			case Item::Pick:
				c.rect (i.x, i.y, i.w, i.h, 0x00000060, std::min (9., i.h / 2));
				c.frame (i.x, i.y, i.w, i.h, hot ? 0xffffff90 : 0xffffff38, .9, std::min (9., i.h / 2));
				text (c, s, p.text (v[i.param]), i.x + i.w / 2, i.y + i.h / 2 - .5, std::min (s.size + 1, i.h * .66), s.value, Center);
				text (c, s, i.word, i.x + i.w / 2, i.y - 9, s.size, s.word);
				break;
			case Item::Number:
				c.rect (i.x, i.y, i.w, i.h, 0x000000d0, 2);
				text (c, s, p.text (v[i.param]), i.x + i.w / 2, i.y + i.h / 2 - .5, std::min (s.size + 1, i.h * .72), s.value);
				text (c, s, i.word, i.x + i.w / 2, i.y + i.h + 7, s.size, s.word);
				break;
			case Item::Pad: {
				const double px = i.x + i.w * u, py = i.y + i.h * (1 - about ().params[i.also].unit01 (v[i.also]));
				c.frame (i.x, i.y, i.w, i.h, s.accent & 0xffffff70, .8);
				c.rect (px - 3, py - 3, 6, 6, s.value);
				break;
			}
			case Item::Tab: {
				const bool it = fabs (v[i.param] - i.worth) < .5;
				c.rect (i.x, i.y, i.w, i.h, it ? 0x00000090 : 0xffffff24, 2);
				c.frame (i.x, i.y, i.w, i.h, it ? s.accent : 0x00000060, .8, 2);
				text (c, s, i.word, i.x + i.w / 2, i.y + i.h / 2 - .5, std::min (s.size, i.h * .7), it ? s.value : s.word);
				break;
			}
		}
	}
	/* while it is moved, what it is worth */
	if (l.held >= 0 && l.grab >= 0) {
		Item const&       i = items[l.grab];
		const std::string t = about ().params[l.held].text (v[l.held]);
		const double      w = 16 + 6 * t.size (), cx = i.kind == Item::Dial ? i.x : i.x + i.w / 2, low = i.kind == Item::Dial ? i.y + i.w + 4 : i.y + i.h + 3;
		const double      x = std::max (2., std::min (about ().width - w - 2, cx - w / 2)), y = std::min (about ().height - 22, low);
		c.rect (x, y, w, 18, 0x18181af4, 5);
		c.text (t, x + w / 2, y + 8.5, 11, 0xf6f6f8ff);
	}
}

} // namespace Gear
} // namespace OL
