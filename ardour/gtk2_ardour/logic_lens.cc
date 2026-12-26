/*
 * OpenLogic - the picture of a piece of glass
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include <ytk/ytk.h>
#include <ydk/gdkkeysyms.h>

#include <ydk/gdkwin32.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>

#include "logic_glass.h"
#include "logic_lens.h"
#include "logic_widgets.h"
#include "timers.h"

namespace Logic {

/** three box blurs are as good as a gaussian */
static void
blur (std::vector<float>& p, int w, int h, double sigma)
{
	const int          r = std::max (1, (int) floor (sigma * 1.88 + .5) / 2);
	std::vector<float> line (std::max (w, h));
	auto pass = [&] (float* a, int n, int step) {
		float sum = 0;
		for (int i = -r; i <= r; ++i) {
			sum += a[std::min (n - 1, std::max (0, i)) * step];
		}
		for (int i = 0; i < n; ++i) {
			line[i] = sum / (2 * r + 1);
			sum += a[std::min (n - 1, i + r + 1) * step] - a[std::max (0, i - r) * step];
		}
		for (int i = 0; i < n; ++i) {
			a[i * step] = line[i];
		}
	};
	for (int k = 0; k < 3; ++k) {
		for (int c = 0; c < 3; ++c) {
			for (int y = 0; y < h; ++y) {
				pass (&p[(y * w) * 3 + c], w, 3);
			}
			for (int x = 0; x < w; ++x) {
				pass (&p[x * 3 + c], h, w * 3);
			}
		}
	}
}

/** how much the light is bent, 0 at the edge and 1 where the glass is flat */
static double
snell (double t)
{
	const double u = 1 - std::min (1., std::max (1e-3, t));
	const double a = atan (2.5 * u * u * u / pow (std::max (1e-6, 1 - u * u * u * u), .75));
	return std::min (1., tan (a - asin (sin (a) / 1.5)) / 1.117);
}

/** The blur is made at a quarter of the size: nobody sees the difference, and
 * a large menu opens at once instead of waiting for it */
Glass*
make_glass (int x0, int y0, int w, int h, bool light)
{
	static const int F = 4;
	const double     z = scale ();
	const int        m = F * (int) ceil (42 * z / F), W = w + 2 * m, H = h + 2 * m;

	HDC        screen = GetDC (0);
	HDC        dc     = CreateCompatibleDC (screen);
	BITMAPINFO bi;
	memset (&bi, 0, sizeof (bi));
	bi.bmiHeader.biSize     = sizeof (bi.bmiHeader);
	bi.bmiHeader.biWidth    = W;
	bi.bmiHeader.biHeight   = -H;
	bi.bmiHeader.biPlanes   = 1;
	bi.bmiHeader.biBitCount = 32;
	void*   bits = 0;
	HBITMAP bmp  = CreateDIBSection (dc, &bi, DIB_RGB_COLORS, &bits, 0, 0);
	if (!bmp) {
		DeleteDC (dc);
		ReleaseDC (0, screen);
		return 0;
	}
	HGDIOBJ old = SelectObject (dc, bmp);
	BitBlt (dc, 0, 0, W, H, screen, x0 - m, y0 - m, SRCCOPY);
	GdiFlush ();
	const uint32_t* src = (const uint32_t*) bits;

	/* one more at each side, so that the interpolation has always a neighbour */
	const int          sw = (W + F - 1) / F + 1, sh = (H + F - 1) / F + 1;
	std::vector<float> soft (sw * sh * 3);
	for (int j = 0; j < sh; ++j) {
		for (int i = 0; i < sw; ++i) {
			int sum[3] = { 0, 0, 0 };
			for (int v = 0; v < F; ++v) {
				const uint32_t* row = src + std::min (H - 1, j * F + v) * W;
				for (int u = 0; u < F; ++u) {
					const uint32_t c = row[std::min (W - 1, i * F + u)];
					sum[0] += c >> 16 & 255;
					sum[1] += c >> 8 & 255;
					sum[2] += c & 255;
				}
			}
			for (int c = 0; c < 3; ++c) {
				soft[(j * sw + i) * 3 + c] = sum[c] / (float) (F * F);
			}
		}
	}
	blur (soft, sw, sh, 10 * z / F);

	/* what passes through, how vivid it is, and the light of the glass itself */
	const float pass = light ? .52f : .30f, vivid = light ? 1.5f : 1.4f, own = light ? 129 : 22;
	for (size_t i = 0; i < soft.size (); i += 3) {
		const float grey = .299f * soft[i] + .587f * soft[i + 1] + .114f * soft[i + 2];
		for (int c = 0; c < 3; ++c) {
			soft[i + c] = (grey + (soft[i + c] - grey) * vivid) * pass + own;
		}
	}
	auto at = [&] (double x, double y, int c) {
		/* the middle of a small pixel is that of F large ones */
		x             = std::min (sw - 1.001, std::max (0., (x + m - (F - 1) * .5) / F));
		y             = std::min (sh - 1.001, std::max (0., (y + m - (F - 1) * .5) / F));
		const int   i = (int) x, j = (int) y;
		const float u = x - i, v = y - j;
		const float* q = &soft[(j * sw + i) * 3 + c];
		return (q[0] * (1 - u) + q[3] * u) * (1 - v) + (q[sw * 3] * (1 - u) + q[sw * 3 + 3] * u) * v;
	};

	const double side   = std::min (w, h);
	const double radius = std::min (8 * z, side / 2); /* as the system cuts the window */
	const double zone   = std::max (4 * z, std::min (12 * z, side * .25));
	const double most   = std::min (side * .8, 40 * z) * .47;
	const double line   = std::max (1., rint (z));

	Glass* g = new Glass;
	g->w     = w;
	g->h     = h;
	g->s     = cairo_image_surface_create (CAIRO_FORMAT_RGB24, w, h);
	cairo_surface_flush (g->s);
	uint8_t*  out    = cairo_image_surface_get_data (g->s);
	const int stride = cairo_image_surface_get_stride (g->s);
	uint32_t  seed   = 7;

	for (int y = 0; y < h; ++y) {
		uint32_t* row = (uint32_t*) (out + y * stride);
		for (int x = 0; x < w; ++x) {
			const double px = x + .5 - w / 2., py = y + .5 - h / 2.;
			const double qx = fabs (px) - (w / 2. - radius), qy = fabs (py) - (h / 2. - radius);
			const bool   corner = qx > 0 && qy > 0;
			const double depth  = corner ? radius - hypot (qx, qy) : radius - std::max (qx, qy);
			seed                = seed * 1664525 + 1013904223;
			const float noise   = (int) (seed >> 24) * (3 / 255.f) - 1.5f; /* no bands */
			uint32_t    rgb     = 0;

			if (depth >= zone) {
				for (int c = 0; c < 3; ++c) {
					rgb = rgb << 8 | (uint32_t) std::min (255.f, std::max (0.f, at (x, y, c) + noise + .5f));
				}
				row[x] = rgb;
				continue;
			}

			double nx = 0, ny = 0;
			if (corner) {
				const double l = hypot (qx, qy);
				nx = qx / l;
				ny = qy / l;
			} else if (qx > qy) {
				nx = 1;
			} else {
				ny = 1;
			}
			nx = px < 0 ? -nx : nx;
			ny = py < 0 ? -ny : ny;

			const double f = depth > -1 ? most * snell (depth / zone) : 0;
			/* a thin line of light inside, brighter at the top; nothing dark outside */
			const double on    = std::min (1., std::max (0., line + .5 - depth));
			const double edge  = on * (light ? .30 : .10 + .05 * std::max (0., -ny));
			const double cover = std::min (1., std::max (0., depth + .5));
			const uint32_t was = src[(y + m) * W + x + m];
			for (int c = 0; c < 3; ++c) {
				const double k = c == 0 ? 1.1 : c == 1 ? 1. : .9;
				double       v = at (x - nx * f * k, y - ny * f * k, c) + noise;
				v += (255 - v) * edge;
				/* the corners show what was there */
				v   = v * cover + (was >> (16 - 8 * c) & 255) * (1 - cover);
				rgb = rgb << 8 | (uint32_t) std::min (255., std::max (0., v + .5));
			}
			row[x] = rgb;
		}
	}
	cairo_surface_mark_dirty (g->s);

	SelectObject (dc, old);
	DeleteObject (bmp);
	DeleteDC (dc);
	ReleaseDC (0, screen);
	return g;
}

} // namespace Logic
