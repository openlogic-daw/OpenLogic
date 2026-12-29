/*
 * OpenLogic - Flex: analysis and resynthesis of a voice
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <limits>

#include "ardour/flex_dsp.h"

namespace ARDOUR { namespace FlexDSP {

static const double pi = 3.14159265358979323846;

static const double lowest = 65, highest = 1050; /* Hz */

float
between (float const* x, int64_t n, double at)
{
	const int64_t i = (int64_t) floor (at);
	const float   f = (float) (at - i);
	auto          v = [&] (int64_t k) { return k < 0 || k >= n ? 0.f : x[k]; };
	if (f == 0) {
		return v (i);
	}
	/* cubic, through the four samples around */
	const float a = v (i - 1), b = v (i), c = v (i + 1), d = v (i + 2);
	return b + .5f * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
}

float
Track::at (double sample) const
{
	if (pitch.empty ()) {
		return 0;
	}
	const double  p = std::max (0., sample / hop);
	const size_t  i = std::min<size_t> (pitch.size () - 1, (size_t) p), j = std::min (pitch.size () - 1, i + 1);
	const float   f = (float) (p - i);
	if (pitch[i] <= 0 || pitch[j] <= 0) {
		return f < .5f ? pitch[i] : pitch[j];
	}
	return pitch[i] + std::min (1.f, f) * (pitch[j] - pitch[i]);
}

/* ---- the pitch ---- */

/** a quarter of the samples or so, without what would fold */
static std::vector<float>
decimate (float const* x, int64_t n, int by)
{
	const int          half = 8 * by;
	std::vector<float> h (2 * half + 1);
	float              sum = 0;
	for (int i = -half; i <= half; ++i) {
		const double t = i * .9 / by;
		h[i + half]    = (float) ((i ? sin (pi * t) / (pi * t) : 1) * (.5 + .5 * cos (pi * i / (half + 1.))));
		sum += h[i + half];
	}
	std::vector<float> y (n / by + 1, 0.f);
	for (size_t k = 0; k < y.size (); ++k) {
		const int64_t c = (int64_t) k * by, a = std::max<int64_t> (0, c - half), b = std::min<int64_t> (n - 1, c + half);
		float         s = 0;
		for (int64_t i = a; i <= b; ++i) {
			s += x[i] * h[i - c + half];
		}
		y[k] = s / sum;
	}
	return y;
}

/** where a parabola through three points has its minimum, -0.5 to 0.5 */
static double
valley (double a, double b, double c)
{
	const double d = a - 2 * b + c;
	return d <= 0 ? 0 : std::max (-.5, std::min (.5, .5 * (a - c) / d));
}

Track
follow (float const* x, int64_t n, double rate)
{
	Track t;
	t.rate = rate;
	t.hop  = std::max (1, (int) rint (rate * .005));
	const int64_t frames = n / t.hop + 1;
	t.pitch.assign (frames, 0.f);
	t.level.assign (frames, -120.f);
	if (n < rate * .05) {
		return t;
	}

	const int                by = std::max (1, (int) floor (rate / 11000));
	const double             r  = rate / by;
	const std::vector<float> y  = decimate (x, n, by);
	const int                w = (int) (r * .026), t0 = std::max (2, (int) floor (r / highest)), t1 = (int) ceil (r / lowest);

	/* the level first: what is almost silent has no pitch */
	float top = -120;
	for (int64_t f = 0; f < frames; ++f) {
		const int64_t a = std::max<int64_t> (0, f * t.hop - t.hop), b = std::min (n, f * t.hop + t.hop);
		double        e = 0;
		for (int64_t i = a; i < b; ++i) {
			e += x[i] * x[i];
		}
		t.level[f] = b > a ? (float) (10 * log10 (e / (b - a) + 1e-12)) : -120;
		top        = std::max (top, t.level[f]);
	}

	/* the YIN method gives some periods for each frame, and the path that
	 * costs less goes through one of them, or through none */
	struct Way {
		float pitch, own, sum;
		int   from;
	};
	std::vector<std::vector<Way> > ways (frames);
	std::vector<float>             d (t1 + 2);
	const float                    none = .33f;
	for (int64_t f = 0; f < frames; ++f) {
		std::vector<Way>& v = ways[f];
		v.push_back ({ 0, none, 0, 0 });
		const int64_t c = f * t.hop / by, a = c - (w + t1) / 2;
		if (t.level[f] > std::max (-70.f, top - 48) && a >= 0 && a + w + t1 + 1 < (int64_t) y.size ()) {
			float const* p   = &y[a];
			double       run = 0;
			d[0] = 1;
			for (int k = 1; k <= t1 + 1; ++k) {
				float s = 0;
				for (int i = 0; i < w; ++i) {
					const float e = p[i] - p[i + k];
					s += e * e;
				}
				run += s;
				d[k] = run > 0 ? (float) (s * k / run) : 1;
			}
			for (int k = t0; k <= t1; ++k) {
				if (d[k] < .55f && d[k] <= d[k - 1] && d[k] < d[k + 1]) {
					const double tau = k + valley (d[k - 1], d[k], d[k + 1]);
					/* with the same quality, the shortest: the others are its multiples */
					v.push_back ({ (float) (69 + 12 * log2 (r / tau / 440)), d[k] + .06f * (float) log2 ((double) k / t0) * .5f, 0, 0 });
				}
			}
			if (v.size () > 7) {
				std::partial_sort (v.begin () + 1, v.begin () + 7, v.end (), [] (Way const& m, Way const& o) { return m.own < o.own; });
				v.resize (7);
			}
		}
		for (Way& me : v) {
			me.sum = me.own;
			if (!f) {
				continue;
			}
			float best = std::numeric_limits<float>::max ();
			for (size_t i = 0; i < ways[f - 1].size (); ++i) {
				Way const&  o    = ways[f - 1][i];
				const float jump = !o.pitch && !me.pitch ? 0 : !o.pitch || !me.pitch ? .25f : std::min (1.2f, .12f * fabsf (o.pitch - me.pitch));
				if (o.sum + jump < best) {
					best    = o.sum + jump;
					me.from = i;
				}
			}
			me.sum += best;
		}
	}
	int k = 0;
	for (size_t i = 1; i < ways.back ().size (); ++i) {
		if (ways.back ()[i].sum < ways.back ()[k].sum) {
			k = i;
		}
	}
	for (int64_t f = frames - 1; f >= 0; --f) {
		t.pitch[f] = ways[f][k].pitch;
		k          = ways[f][k].from;
	}

	/* exact, with all the samples */
	std::vector<double> e;
	for (int64_t f = 0; f < frames; ++f) {
		if (t.pitch[f] <= 0) {
			continue;
		}
		const double  tau = rate / (440 * pow (2, (t.pitch[f] - 69) / 12));
		const int     a = std::max (2, (int) floor (tau - by)), b = (int) ceil (tau + by), len = (int) std::min (rate * .03, 2.5 * tau);
		const int64_t s = f * t.hop - (len + b) / 2;
		if (s < 0 || s + len + b >= n) {
			continue;
		}
		e.assign (b - a + 1, 0);
		int best = 0;
		for (int q = a; q <= b; ++q) {
			float sum = 0;
			for (int i = 0; i < len; ++i) {
				const float z = x[s + i] - x[s + i + q];
				sum += z * z;
			}
			e[q - a] = sum;
			best     = sum < e[best] ? q - a : best;
		}
		if (best > 0 && best < b - a) {
			t.pitch[f] = (float) (69 + 12 * log2 (rate / (a + best + valley (e[best - 1], e[best], e[best + 1])) / 440));
		}
	}

	/* what lasts less than 25 ms is not a note */
	for (int64_t f = 0; f < frames;) {
		int64_t g = f;
		while (g < frames && t.pitch[g] > 0) {
			++g;
		}
		if (g > f && g - f < 5) {
			std::fill (t.pitch.begin () + f, t.pitch.begin () + g, 0.f);
		}
		f = std::max (g, f + 1);
	}
	return t;
}

/* ---- notes ---- */

static float
middle (std::vector<float> v)
{
	if (v.empty ()) {
		return 0;
	}
	std::nth_element (v.begin (), v.begin () + v.size () / 2, v.end ());
	return v[v.size () / 2];
}

std::vector<Found>
notes (Track const& t, int64_t n)
{
	struct Part {
		int64_t a, b;
		int64_t core; ///< where the glide to it ends
	};
	std::vector<Found> out;
	const int64_t      frames = t.pitch.size ();
	const float        change = 12, most = 1.5f; /* what it costs to go to another note, and what a frame costs at most out of it */
	const float        top    = t.level.empty () ? -120 : *std::max_element (t.level.begin (), t.level.end ());

	for (int64_t a = 0; a < frames;) {
		if (t.pitch[a] <= 0) {
			++a;
			continue;
		}
		int64_t b = a;
		float   lo = 200, hi = 0;
		while (b < frames && t.pitch[b] > 0) {
			lo = std::min (lo, t.pitch[b]);
			hi = std::max (hi, t.pitch[b]);
			++b;
		}

		/* the semitones that go best with the line, without following a vibrato */
		const int                       base = (int) floor (lo), states = (int) ceil (hi) - base + 1;
		std::vector<float>              cost (states, 0.f);
		std::vector<std::vector<short> > from (b - a, std::vector<short> (states));
		for (int64_t f = a; f < b; ++f) {
			const int   best = std::min_element (cost.begin (), cost.end ()) - cost.begin ();
			const float jump = cost[best] + (f > a ? change : 0);
			for (int s = 0; s < states; ++s) {
				from[f - a][s] = cost[s] <= jump ? s : best;
				cost[s]        = std::min (cost[s], jump) + std::min (most, fabsf (t.pitch[f] - base - s));
			}
		}
		std::vector<Part> parts;
		int               s = std::min_element (cost.begin (), cost.end ()) - cost.begin ();
		int64_t           end = b;
		for (int64_t f = b - 1; f >= a; --f) {
			const int p = from[f - a][s];
			if (p != s || f == a) {
				/* as in Logic, the glide belongs to the note it goes to */
				int64_t e = f;
				if (f > a) {
					while (e > a + 1 && f - e < 12 && fabsf (t.pitch[e - 1] - base - p) > .6f) {
						--e;
					}
				}
				/* a peak of 70 ms far from the note is another one, however short */
				int64_t until = end;
				for (int64_t g = end - 1; g > f; --g) {
					const bool up   = t.pitch[g] > base + s;
					int64_t    from = g;
					while (from > f && fabsf (t.pitch[from] - base - s) > 1.5f && up == (t.pitch[from] > base + s)) {
						--from;
					}
					if (g - from >= 14) {
						if (until - g > 1) {
							parts.push_back ({ g + 1, until, g + 1 });
						}
						/* what is before it is only the way up, unless it stays */
						const int64_t core = from + 1;
						int           stay = 0;
						for (int64_t i = f; i < core; ++i) {
							stay += fabsf (t.pitch[i] - base - s) < .6f;
						}
						until = stay < 10 ? e : core;
						parts.push_back ({ until, g + 1, core });
					}
					g = std::min (g, from + 1);
				}
				if (until > e) {
					parts.push_back ({ e, until, std::min (f, until) });
				}
				end = e;
			}
			s = p;
		}
		std::reverse (parts.begin (), parts.end ());

		/* the same note sung again: the level goes down and up */
		std::vector<Part> all;
		for (Part p : parts) {
			for (int64_t f = p.a + 8; f + 8 < p.b; ++f) {
				if (t.level[f] > t.level[f - 1] || t.level[f] > t.level[f + 1]) {
					continue;
				}
				const float before = *std::max_element (t.level.begin () + p.a, t.level.begin () + f);
				const float after  = *std::max_element (t.level.begin () + f, t.level.begin () + std::min (p.b, f + 30));
				if (std::min (before, after) - t.level[f] > 9) {
					all.push_back ({ p.a, f, p.core });
					p.a = p.core = f;
					f += 8;
				}
			}
			all.push_back (p);
		}

		/* the very short ones belong to a neighbour */
		for (size_t i = 0; i < all.size () && all.size () > 1;) {
			if (all[i].b - all[i].a >= 10) {
				++i;
			} else if (i) {
				all[i - 1].b = all[i].b;
				all.erase (all.begin () + i);
			} else {
				all[1].a = all[1].core = all[0].a;
				all.erase (all.begin ());
			}
		}
		for (Part const& p : all) {
			const int64_t core = p.b - p.core >= 8 ? p.core : p.a, edge = (p.b - core) / 6;
			const float   m    = middle (std::vector<float> (t.pitch.begin () + core + edge, t.pitch.begin () + p.b - edge));
			/* a short tone in the noise between two phrases is not a note */
			const float loud = *std::max_element (t.level.begin () + p.a, t.level.begin () + p.b);
			if (p.b - p.a >= 8 && m > 0 && (p.b - p.a >= 24 || loud > top - 28)) {
				out.push_back ({ p.a * t.hop, std::min (n, p.b * t.hop), m });
			}
		}
		a = b;
	}

	/* a note begins with its consonant, and lasts until the next one if
	 * there is only a short silence between them */
	int64_t before = 0;
	for (size_t i = 0; i < out.size (); ++i) {
		Found&      o    = out[i];
		int64_t     f    = o.from / t.hop;
		const float loud = *std::max_element (t.level.begin () + f, t.level.begin () + std::min (frames, f + 20));
		for (int k = 0; k < 16 && f > 0 && (f - 1) * t.hop >= before && t.level[f - 1] > loud - 20; ++k) {
			--f;
		}
		o.from = std::max (before, f * t.hop);
		if (i && o.from - out[i - 1].to < t.rate * .2) {
			out[i - 1].to = o.from;
		}
		before = o.to;
	}
	return out;
}

/* ---- transients ---- */

std::vector<int64_t>
onsets (float const* x, int64_t n, double rate)
{
	std::vector<int64_t> out;
	const int            hop    = std::max (1, (int) rint (rate * .0029));
	const int64_t        frames = n / hop;
	std::vector<float>   e (frames);
	float                top = -120;
	for (int64_t f = 0; f < frames; ++f) {
		double s = 0;
		for (int64_t i = std::max<int64_t> (1, f * hop); i < (f + 1) * hop; ++i) {
			const double d = x[i] - .9 * x[i - 1]; /* the attack is in the treble */
			s += d * d;
		}
		e[f] = (float) (10 * log10 (s / hop + 1e-12));
		top  = std::max (top, e[f]);
	}
	const int before = 14, apart = std::max (1, (int) (rate * .06 / hop));
	int64_t   last = -apart;
	for (int64_t f = 1; f + 2 < frames; ++f) {
		float mean = 0;
		int   k    = 0;
		for (int64_t i = std::max<int64_t> (0, f - before); i < f; ++i, ++k) {
			mean += std::max (e[i], top - 60);
		}
		mean /= k;
		const float now = std::max (e[f], std::max (e[f + 1], e[f + 2]));
		if (now > top - 42 && now - mean > 8 && f - last >= apart) {
			/* back to where it begins to rise */
			int64_t at = f;
			while (at > 0 && at > f - 4 && e[at - 1] < e[at] - 1) {
				--at;
			}
			out.push_back (at * hop);
			last = f;
		}
	}
	return out;
}

/* ---- resynthesis ---- */

Epochs
epochs (float const* x, int64_t n, Track const& t)
{
	Epochs        out;
	const int64_t still = std::max<int64_t> (8, (int64_t) (t.rate * .005));
	auto          period = [&] (int64_t at) {
		const float p = t.at (at);
		return p > 0 ? t.rate / (440 * pow (2, (p - 69) / 12)) : 0.;
	};
	int64_t at = 0;
	bool    was = false;
	out.at.push_back (0);
	out.voiced.push_back (0);
	while (at < n) {
		const double p = period (at + 1);
		if (p <= 0) {
			at += still;
			was = false;
		} else if (!was) {
			/* the first one, on the highest peak */
			const int64_t a = at + (int64_t) (p * .4), b = std::min<int64_t> (n - 1, a + (int64_t) p);
			int64_t       best = std::min (a, n - 1);
			for (int64_t i = a; i <= b; ++i) {
				best = fabsf (x[i]) > fabsf (x[best]) ? i : best;
			}
			at  = std::max (at + 1, best);
			was = true;
		} else {
			/* where the wave looks most like it did a period ago */
			const int     half = (int) (p * .5), step = std::max (1, half / 48);
			const int64_t a = at + (int64_t) (p * .82), b = at + (int64_t) ceil (p * 1.18);
			double        best = -2;
			int64_t       where = at + (int64_t) rint (p);
			for (int64_t c = a; c <= b; ++c) {
				if (at - half < 0 || c + half >= n) {
					break;
				}
				double xy = 0, xx = 1e-12, yy = 1e-12;
				for (int i = -half; i <= half; i += step) {
					const float u = x[at + i], v = x[c + i];
					xy += u * v;
					xx += u * u;
					yy += v * v;
				}
				const double like = xy / sqrt (xx * yy) - .15 * fabs (c - at - p) / p;
				if (like > best) {
					best  = like;
					where = c;
				}
			}
			at = where;
		}
		if (at < n) {
			out.at.push_back (at);
			out.voiced.push_back (was);
		}
	}
	return out;
}

Vibrato::Vibrato (Track const& t, double from, double to)
	: _hop (t.hop)
	, _first (std::max<int64_t> (0, (int64_t) floor (from / t.hop)))
{
	const int64_t end = std::min<int64_t> (t.pitch.size (), (int64_t) ceil (to / t.hop) + 1);
	if (end - _first < 12) {
		return;
	}
	_wave.assign (end - _first, 0.f);
	const double frame = t.hop / t.rate;
	/* a consonant or a creak does not cut the wave in two */
	std::vector<float> pitch (t.pitch.begin (), t.pitch.begin () + end);
	for (int64_t i = _first + 1; i < end; ++i) {
		if (pitch[i] > 0 || pitch[i - 1] <= 0) {
			continue;
		}
		int64_t j = i;
		while (j < end && pitch[j] <= 0) {
			++j;
		}
		if (j < end && (j - i) * frame < .06) {
			for (int64_t k = i; k < j; ++k) {
				pitch[k] = pitch[i - 1] + (pitch[j] - pitch[i - 1]) * (k - i + 1) / (j - i + 1);
			}
		}
		i = j;
	}
	for (int64_t a = _first; a < end;) {
		if (pitch[a] <= 0) {
			++a;
			continue;
		}
		int64_t b = a;
		while (b < end && pitch[b] > 0) {
			++b;
		}
		/* where it turns, if it is more than the noise of the pitch */
		std::vector<int64_t> turns;
		int64_t              low = a, high = a;
		int                  way = 0;
		for (int64_t i = a + 1; i < b; ++i) {
			const float p = pitch[i];
			low  = p < pitch[low] ? i : low;
			high = p > pitch[high] ? i : high;
			if (way >= 0 && p < pitch[high] - .08f) {
				if (way > 0) {
					turns.push_back (high);
				}
				way = -1;
				low = i;
			} else if (way <= 0 && p > pitch[low] + .08f) {
				if (way < 0) {
					turns.push_back (low);
				}
				way  = 1;
				high = i;
			}
		}
		auto swing = [&] (size_t i) {
			const double s = (turns[i + 1] - turns[i]) * frame;
			return s > .03 && s < .17 && fabsf (pitch[turns[i + 1]] - pitch[turns[i]]) < 3;
		};
		for (size_t i = 0; i + 2 < turns.size ();) {
			size_t j = i;
			while (j + 1 < turns.size () && swing (j)) {
				++j;
			}
			if (j - i < 2) {
				i = std::max (i + 1, j);
				continue;
			}
			/* the slow line goes through the middle of every swing */
			auto mid  = [&] (size_t k) { return std::make_pair ((turns[k] + turns[k + 1]) / 2., (pitch[turns[k]] + pitch[turns[k + 1]]) / 2.); };
			size_t k  = i;
			for (int64_t q = turns[i]; q <= turns[j]; ++q) {
				while (k + 2 < j && q > mid (k + 1).first) {
					++k;
				}
				auto const   u = mid (k), v = mid (k + 1);
				const double x = std::max (0., std::min (1., (q - u.first) / (v.first - u.first)));
				_wave[q - _first] = (float) (pitch[q] - (u.second + x * (v.second - u.second)));
			}
			/* and the glides at the sides are left as they are */
			const int64_t l = (turns[i + 1] - turns[i]) / 2, r = (turns[j] - turns[j - 1]) / 2;
			for (int64_t q = 1; q < l && turns[i] - q >= a; ++q) {
				_wave[turns[i] - q - _first] = _wave[turns[i] - _first] * (float) (.5 + .5 * cos (pi * q / l));
			}
			for (int64_t q = 1; q < r && turns[j] + q < b; ++q) {
				_wave[turns[j] + q - _first] = _wave[turns[j] - _first] * (float) (.5 + .5 * cos (pi * q / r));
			}
			i = j;
		}
		a = b;
	}
}

float
Vibrato::at (double sample) const
{
	const double  x = sample / _hop - _first;
	const int64_t i = (int64_t) floor (x);
	if (i < 0 || i + 1 >= (int64_t) _wave.size ()) {
		return 0;
	}
	return (float) (_wave[i] + (x - i) * (_wave[i + 1] - _wave[i]));
}

void
loop_slices (std::vector<float const*> const& in, int64_t n, std::vector<std::pair<int64_t, int64_t> > const& cuts, double rate,
             double length, double decay, int64_t offset, int64_t out_n, std::vector<std::vector<float> >& out)
{
	out.assign (in.size (), std::vector<float> (out_n, 0.f));
	const int64_t soft = std::max<int64_t> (1, (int64_t) (rate * .003));
	auto          put  = [&] (int64_t to, int64_t from, double g) {
		if (to >= 0 && to < out_n && from >= 0 && from < n) {
			for (size_t c = 0; c < in.size (); ++c) {
				out[c][to] += (float) (g * in[c][from]);
			}
		}
	};
	for (size_t k = 1; k < cuts.size (); ++k) {
		const int64_t src = cuts[k - 1].first, dst = cuts[k - 1].second, own = cuts[k].first - src, room = cuts[k].second - dst;
		if (own <= 0 || room <= 0) {
			continue;
		}
		if (room <= own || own < 256) {
			for (int64_t o = 0; o < std::min (own, room); ++o) {
				put (dst + o, src + o, room < own && room - o < soft ? (double) (room - o) / soft : 1);
			}
			continue;
		}
		const int64_t least = std::min<int64_t> (own, (int64_t) (rate * .02));
		const int64_t end   = std::max (least, own - std::max<int64_t> (0, offset));
		int64_t       loop  = std::max (std::min (least, end), (int64_t) (std::min (own * length / 100, (double) end)));
		const int64_t melt  = std::max<int64_t> (1, std::min<int64_t> (loop / 2, (int64_t) (rate * .03)));
		/* it begins where the wave is most like its end */
		double  like = 0;
		int64_t from = end - loop;
		{
			const int64_t reach = std::min<int64_t> ((int64_t) (rate * .012), std::max<int64_t> (0, loop - 2 * melt));
			const int     step  = std::max<int> (1, (int) (melt / 200));
			double        best  = -2;
			for (int64_t d = 0; d <= reach; d += 2) {
				double xy = 0, xx = 1e-12, yy = 1e-12;
				for (int64_t i = 0; i < melt; i += step) {
					const int64_t p = src + end - loop + d + i, q = src + end - melt + i;
					if (p < 0 || p >= n || q < 0 || q >= n) {
						continue;
					}
					for (auto const& c : in) {
						xy += c[p] * c[q];
						xx += c[p] * c[p];
						yy += c[q] * c[q];
					}
				}
				const double l = xy / sqrt (xx * yy);
				if (l > best) {
					best = l;
					from = end - loop + d;
				}
			}
			loop = end - from;
			like = std::max (0., best);
		}
		/* one that goes and one that comes, as loud as each of them alone */
		auto pass = [&] (int64_t i, bool comes) {
			const double x = (i + .5) / melt, g = comes ? x : 1 - x;
			return g / sqrt (x * x + (1 - x) * (1 - x) + 2 * x * (1 - x) * like);
		};
		auto fall = [&] (int64_t o) {
			return (decay > 0 && o > end ? exp (-6.9 * (o - end) / (decay * rate)) : 1.) * (room - o < soft ? (double) (room - o) / soft : 1.);
		};
		for (int64_t o = 0; o < std::min (end, room); ++o) {
			put (dst + o, src + o, (o >= end - melt ? pass (o - end + melt, false) : 1) * fall (o));
		}
		for (int64_t at = end - melt; at < room; at += loop - melt) {
			for (int64_t i = 0; i < loop && at + i < room; ++i) {
				put (dst + at + i, src + from + i, (i < melt ? pass (i, true) : i >= loop - melt ? pass (i - loop + melt, false) : 1) * fall (at + i));
			}
		}
	}
}

void
psola (std::vector<float const*> const& in, int64_t n, Epochs const& e, std::function<double (double)> const& warp,
       std::function<Shape (double)> const& shape, int64_t out_n, std::vector<std::vector<float> >& out)
{
	out.assign (in.size (), std::vector<float> (out_n, 0.f));
	std::vector<float>          sum (out_n, 0.f);
	std::vector<int64_t> const& a = e.at;
	const int64_t               count = a.size ();
	if (count < 3 || out_n <= 0) {
		return;
	}
	auto nearest = [&] (double t) {
		const int64_t j = std::lower_bound (a.begin (), a.end (), (int64_t) t) - a.begin ();
		const int64_t i = std::max<int64_t> (0, j - 1), k = std::min (count - 1, j);
		return fabs (a[i] - t) <= fabs (a[k] - t) ? i : k;
	};

	const double begin = warp (0);
	int64_t      k     = nearest (begin), last = -1;
	double       s     = a[k] - begin;
	int          times = 0;
	uint32_t     seed  = 1;
	while (s < out_n + .1 * out_n + 4096) {
		const double t = warp (s);
		k              = nearest (t);
		times          = k == last ? times + 1 : 0;
		last           = k;
		/* the same period again and again buzzes: every other time, the next one */
		if (times & 1 && e.voiced[k] && k + 2 < count && e.voiced[k + 1] && e.voiced[k + 2]) {
			++k;
		}
		const double L = k ? a[k] - a[k - 1] : a[1] - a[0], R = k + 1 < count ? a[k + 1] - a[k] : L;
		const Shape  g = shape (a[k]);
		const double f = std::max (.4f, std::min (2.5f, g.formant)), ratio = e.voiced[k] ? std::max (.2f, std::min (5.f, g.ratio)) : 1;
		/* noise that is repeated as it is would sound like a tone */
		const bool    back = !e.voiced[k] && (times & 1);
		/* and it is not taken twice from the same place */
		double        from = a[k];
		if (times && !e.voiced[k]) {
			seed = seed * 1103515245u + 12345u;
			from += ((seed >> 16 & 0x7fff) / 16383.5 - 1) * std::min (L, R);
		}
		const double  l = (back ? R : L) / f, r = (back ? L : R) / f;
		const int64_t i0 = std::max<int64_t> (0, (int64_t) ceil (s - l)), i1 = std::min<int64_t> (out_n - 1, (int64_t) floor (s + r));
		for (int64_t i = i0; i <= i1; ++i) {
			const double d = i - s;
			const float  w = (float) (.5 + .5 * cos (pi * d / (d < 0 ? l : r)));
			const double p = from + (back ? -d : d) * f;
			for (size_t c = 0; c < in.size (); ++c) {
				out[c][i] += w * between (in[c], n, p);
			}
			sum[i] += w;
		}
		double step = R / ratio;
		if (fabs (ratio - 1) < 1e-3 && fabs (warp (s + R) - t - R) < .5) {
			/* back to its place, so that it joins the original. Where there is no pitch
			 * nobody notices, and in a voice only as much as it takes to be there at the end */
			const double off = a[k] - t, most = e.voiced[k] ? std::min (.006, fabs (off) / std::max (R, out_n - s - 4 * R)) * R : .25 * R;
			step += std::max (-most, std::min (most, off));
		}
		step = std::max (8., step);
		if (!e.voiced[k]) {
			/* the first period of a voice is heard where it has to be */
			int64_t v = k + 1;
			while (v < count && !e.voiced[v] && a[v] < t + 4 * R) {
				++v;
			}
			if (v < count && e.voiced[v] && a[v] > t && warp (s + 1.5 * step) >= a[v]) {
				double x = s, y = s + 1.5 * step;
				for (int i = 0; i < 24; ++i) {
					(warp ((x + y) / 2) < a[v] ? x : y) = (x + y) / 2;
				}
				step = std::max (8., y - s);
			}
		}
		s += step;
		if (s >= out_n + 2 * R) {
			break;
		}
	}
	/* the gain, and the places where the windows add more than one */
	float g0 = shape (warp (0)).gain;
	for (int64_t b = 0; b < out_n; b += 32) {
		const int64_t m  = std::min<int64_t> (32, out_n - b);
		const float   g1 = shape (warp (b + m)).gain;
		for (int64_t i = 0; i < m; ++i) {
			const float q = (g0 + (g1 - g0) * i / m) / std::max (1.f, sum[b + i]);
			for (auto& c : out) {
				c[b + i] *= q;
			}
		}
		g0 = g1;
	}
}

} } // namespace ARDOUR::FlexDSP
