/*
 * OpenLogic - panels of metal and leather for the windows of our plug-ins
 *
 * They are made of shapes, with the light from above at the left, and in grey.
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
#include <vector>

#include "plugin.h"

namespace OL {

typedef std::function<double (double, double)> Shape; ///< how far from its edge: less than 0 is inside

inline double
capsule (double x, double y, double ax, double ay, double bx, double by, double r)
{
	const double dx = bx - ax, dy = by - ay, t = std::max (0., std::min (1., ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)));
	return hypot (x - ax - t * dx, y - ay - t * dy) - r;
}
inline double
disc (double x, double y, double cx, double cy, double r)
{
	return hypot (x - cx, y - cy) - r;
}
inline double
step (double a, double b, double x)
{
	x = std::max (0., std::min (1., (x - a) / (b - a)));
	return x * x * (3 - 2 * x);
}

/** @p p are its corners, in order */
inline double
polygon (double x, double y, std::vector<std::pair<double, double>> const& p)
{
	double d = 1e18;
	bool   in = false;
	for (size_t i = 0, j = p.size () - 1; i < p.size (); j = i++) {
		const double ax = p[i].first, ay = p[i].second, bx = p[j].first, by = p[j].second;
		const double ex = bx - ax, ey = by - ay, wx = x - ax, wy = y - ay, t = std::max (0., std::min (1., (wx * ex + wy * ey) / (ex * ex + ey * ey)));
		d = std::min (d, pow (wx - t * ex, 2) + pow (wy - t * ey, 2));
		if ((ay > y) != (by > y) && x < (bx - ax) * (y - ay) / (by - ay) + ax) {
			in = !in;
		}
	}
	return in ? -sqrt (d) : sqrt (d);
}
inline double
box (double x, double y, double x0, double y0, double x1, double y1, double r)
{
	const double dx = std::max (x0 + r - x, x - x1 + r), dy = std::max (y0 + r - y, y - y1 + r);
	return hypot (std::max (dx, 0.), std::max (dy, 0.)) + std::min (std::max (dx, dy), 0.) - r;
}

/** light in grey: more than 0 is brighter */
class Panel
{
public:
	/** @p w and @p h pixels */
	Panel (int w, int h) : W (w), H (h), _g (w * h) {}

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
		});
	}
	/** Something thick with flat sides, @p edge wide. Less than 0 in @p high is a
	 * hollow. @p inside paints what is flat: with its own metal, or not */
	void cut (Shape const& s, double high, double edge, double strong, double body, bool inside = true)
	{
		if (high > 0) {
			each ([&] (int x, int y, int i) {
				const double out = s (x, y);
				if (out > -1 && out < high * 3) {
					_g[i] *= 1 - .5 * (1 - step (-high * .6, high, s (x - high * .7, y - high * .8))) * step (-1, 1, out);
				}
			});
		}
		each ([&] (int x, int y, int i) {
			const double d = s (x, y), in = 1 - step (-.7, .7, d);
			if (in <= 0) {
				return;
			}
			const double t = x / (double) W, side = 1 - step (edge - .8, edge + .8, -d);
			double       v = _g[i];
			if (inside) {
				v = body - 62 * step (.1, 1, t) + 6 * (noise (x / 60., y * .9, 9) + .6 * noise (x / 23., y * 1.7, 8));
			}
			const double l = lit (s, x, y) * (high > 0 ? 1 : -1);
			v += side * strong * (l > 0 ? l : l * 1.15) * (1 - .15 * t);
			_g[i] += (std::max (8., std::min (250., v)) - _g[i]) * in;
		});
	}
	/** a dark slot */
	void slot (double x0, double y0, double x1, double y1)
	{
		each ([&] (int x, int y, int i) {
			const double d = box (x, y, x0, y0, x1, y1, 2), in = 1 - step (-.6, .6, d);
			_g[i] += (9 - _g[i]) * in;
			if (in <= 0 && d < 3 && x > x1 - 1) {
				_g[i] += 34 * (1 - d / 3); /* the light on its other side */
			}
		});
	}
	/** flat, a bit darker or brighter, from side to side */
	void shade (Shape const& s, double left, double right, double x0, double x1)
	{
		each ([&] (int x, int y, int i) {
			const double in = 1 - step (-.7, .7, s (x, y));
			_g[i] += in * (left + (right - left) * step (x0, x1, x));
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
	/** @p tint gives its colour to each grey, 0..255 */
	Picture take (std::function<uint32_t (double)> tint) const
	{
		Picture p;
		p.w = W;
		p.h = H;
		p.bgra.resize (W * H);
		for (int i = 0; i < W * H; ++i) {
			p.bgra[i] = 0xff000000u | tint (std::max (0., std::min (255., (double) _g[i])));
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

	int                W, H;
	std::vector<float> _g;
};

} // namespace OL
