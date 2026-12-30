/*
 * OpenLogic - the blue style of the small plug-ins of Logic
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <algorithm>
#include <cmath>

#include "plugin.h"

namespace OL {
namespace Blue {

static const Color green = 0x9ef0a0ff, dim = 0x9eb0c4ff, off = 0x9eb0c460, black = 0x0a0f16ff;
static char const* const face = "Segoe UI";

inline void
ground (Canvas& c, double w, double h, double from = 0)
{
	const int n = 48;
	for (int i = 0; i < n; ++i) {
		const double   u = (i + .5) / n;
		const auto     mix = [u] (int a, int b) { return (uint32_t) (a + (b - a) * u); };
		c.rect (0, from + (h - from) * i / n, w, (h - from) / n + 1, mix (45, 34) << 24 | mix (82, 52) << 16 | mix (114, 80) << 8 | 255);
	}
}
inline void
word (Canvas& c, std::string const& s, double x, double y, double size, Color k, Align at = Center)
{
	c.text (s, x, y, size, k, at, face);
}
inline void
arc (Canvas& c, double x, double y, double r, double from, double to, Color k, double wide)
{
	const int n = std::max (1, (int) (fabs (to - from) / 5));
	for (int i = 0; i < n; ++i) {
		const double a = (from + (to - from) * i / n) * M_PI / 180, b = (from + (to - from) * (i + 1.08) / n) * M_PI / 180;
		c.line (x + r * sin (a), y - r * cos (a), x + r * sin (b), y - r * cos (b), k, wide);
	}
}
/** a knob, and in green its way from @p zero (0..1) to where it is */
inline void
knob (Canvas& c, double x, double y, double r, double u, double zero, bool live = true)
{
	const Color k = live ? green : (green & 0xffffff00) | 0x70;
	c.circle (x, y, r, 0x32455cff);
	c.circle (x, y - r * .1, r * .84, 0x3a4e6680);
	arc (c, x, y, r, -150, 150, black, 2);
	if (fabs (u - zero) > .004) {
		arc (c, x, y, r, -150 + 300 * zero, -150 + 300 * u, k, 2.6);
	}
	const double a = (-150 + 300 * u) * M_PI / 180;
	c.line (x + r * .14 * sin (a), y - r * .14 * cos (a), x + r * .9 * sin (a), y - r * .9 * cos (a), k, 1.3);
}
/** a number with its unit, the unit smaller */
inline void
value (Canvas& c, std::string const& s, double x, double y, bool live = true, double size = 15.5)
{
	const Color  k = live ? green : (green & 0xffffff00) | 0x70;
	const size_t b = s.rfind (' ');
	if (b == std::string::npos) {
		word (c, s, x, y, size, k);
		return;
	}
	const std::string n = s.substr (0, b), unit = s.substr (b + 1);
	const double      wn = n.size () * size * .54, wu = unit.size () * size * .43, left = x - (wn + 3 + wu) / 2;
	word (c, n, left + wn, y, size, k, Right);
	word (c, unit, left + wn + 3, y + 1, size * .78, k, Left);
}
inline void
handle (Canvas& c, double x, double y)
{
	c.rect (x - 11, y - 3, 22, 6, 0x64788cff, 1);
	c.line (x - 11, y, x + 11, y, 0xd8e4ecff, 1);
}
/** what is chosen, and what is not */
inline void
button (Canvas& c, double x, double y, double w, double h, std::string const& s, bool on, bool live = true)
{
	c.rect (x, y, w, h, on ? 0x142434ff : 0x3e5672ff, 1.5);
	word (c, s, x + w / 2, y + h / 2, 13.5, on ? (live ? green : (green & 0xffffff00) | 0x70) : live ? 0xb4c4d4ff : off);
}

} // namespace Blue
} // namespace OL
