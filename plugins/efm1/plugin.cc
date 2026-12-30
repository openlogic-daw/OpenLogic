/*
 * OpenLogic - EFM1: its controls and its window
 *
 * The places are those of EFM1 in Logic Pro 13 at 200 %.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdlib>
#include <cstring>

#include "../comun/panel.h"
#include "engine.h"

namespace OL {

/* ---- controls ---- */

static std::string
octaves (double v)
{
	const int s = (int) lrint (v);
	if (!s) {
		return "None";
	}
	const std::string sign = s > 0 ? "+" : "-";
	return s % 12 ? sign + std::to_string (abs (s)) + " s" : sign + std::to_string (abs (s) / 12) + " Oct";
}
static std::string
voices (double v)
{
	return v < .5 ? "Legato" : v < 1.5 ? "Mono" : std::to_string ((int) (v + .5));
}

static Param const params[EF::n_params] = {
	{ "Voices", "", 0, 16, 16, 1, 16, 0, 0, voices },
	{ "Unison", "", 0, 1, 0, 1, 1, "Off|On", 0 },
	{ "Transpose", "", -24, 24, -12, 1, 48, 0, 0, octaves },
	{ "Tune", "c", -50, 50, 0, 1, 100, 0, 0 },
	{ "Main Level", "dB", -84, 12, 2.5, .406, 0, 0, 1 },
	{ "Velocity Sensivity", "", 0, 1, .64, 1, 0, 0, 2 },
	{ "Glide", "ms", 0, 5000, 0, 3.05, 0, 0, 2 },
	{ "Carrier Harmonic", "", 0, 48, 0, 1, 48, 0, 0 },
	{ "Carrier Fine", "", -.5, .5, 0, 1, 0, 0, 3 },
	{ "Carrier FM Intensity", "", 0, 1, .113, 1, 0, 0, 3 },
	{ "Carrier Stereo Detune", "c", 0, 50, 0, 1, 0, 0, 0 },
	{ "Carrier Fixed Freq", "", 0, 1, 1, 1, 1, "Off|On", 0 },
	{ "Modulator Harmonic", "", 0, 48, 1, 1, 48, 0, 0 },
	{ "Modulator Fine", "", -.5, .5, 0, 1, 0, 0, 3 },
	{ "Modulator Wave", "", 0, 9, 0, 1, 0, 0, 1 },
	{ "Sub Osc Level", "", 0, 1, 0, 1, 0, 0, 2 },
	{ "Mod Env Attack", "ms", 0, 5000, .03, 3.05, 0, 0, 2 },
	{ "Mod Env Decay", "ms", 0, 5000, 240, 3.05, 0, 0, 0 },
	{ "Mod Env Sustain", "", 0, 1, .24607, 2, 0, 0, 3 },
	{ "Mod Env Release", "ms", 0, 5000, 58, 3.05, 0, 0, 1 },
	{ "Mod Env FM Amount", "", -1, 1, .63, 1, 0, 0, 2 },
	{ "Mod Env Modulator Pitch Amount", "", -1, 1, 0, 1, 0, 0, 2 },
	{ "Vol Env Attack", "ms", 0, 5000, .48, 3.05, 0, 0, 2 },
	{ "Vol Env Decay", "ms", 0, 5000, 500, 3.05, 0, 0, 0 },
	{ "Vol Env Sustain", "", 0, 1, .42712, 2, 0, 0, 3 },
	{ "Vol Env Release", "ms", 0, 5000, 72, 3.05, 0, 0, 1 },
	{ "LFO Rate", "Hz", 0, 30, .26, 4.3, 0, 0, 3 },
	{ "LFO Amount Vib/FM", "", -1, 1, 0, 1, 0, 0, 2 },
	{ "Ctrl FM Amount", "", -1, 1, .28, 1, 0, 0, 2 },
	{ "Ctrl Vibrato Amount", "", 0, 1, 0, 1, 0, 0, 2 },
	{ "Main Pitch Bend Range", "semi", 0, 24, 2, 1, 24, 0, 0 },
};
enum { Randomize = EF::n_params, n_controls };

static Param const*
all ()
{
	static std::vector<Param> l = [] {
		std::vector<Param> v (params, params + EF::n_params);
		v.push_back ({ "Randomize Intensity", "%", 0, 100, 7, 1, 100, 0, 0 });
		return v;
	}();
	return l.data ();
}

static const int W = 747, H = 468; ///< of the panel, twice the window at 100 %

About const&
about ()
{
	static const About a = { "EFM1", "0.1.0", { 0x4F4C4546, 0x4D310001, 0x5E83A2D7, 0x1C09BF64 }, all (), n_controls, W / 2., H / 2., 2 };
	return a;
}

class EfSound : public Sound
{
public:
	EfSound (double rate) : _e (rate) {}
	void set_params (double const* p) { _e.set_params (p); }
	void note_on (int k, double v) { _e.note_on (k, v); }
	void note_off (int k) { _e.note_off (k); }
	void bend (double v) { _e.bend (v); }
	void wheel (double v) { _e.wheel (v); }
	void touch (double v) { _e.touch (v); }
	void pedal (bool yes) { _e.pedal (yes); }
	void silence () { _e.silence (); }
	void run (float* l, float* r, uint32_t n) { _e.run (l, r, n); }

private:
	EF::Engine _e;
};

std::unique_ptr<Sound>
make_sound (double rate)
{
	return std::unique_ptr<Sound> (new EfSound (rate));
}

/* ---- where things are ---- */

struct Dial {
	double x, y, r;
	int    param;
};
static Dial const dials[] = {
	{ 97, 169, 40, EF::ModHarmonic }, { 175, 184, 26, EF::ModFine }, { 236, 191, 18, EF::ModWave }, { 649, 169, 40, EF::CarrierHarmonic }, { 571, 184, 26, EF::CarrierFine },
	{ 373, 226, 43, EF::Fm }, { 284, 125, 19, EF::ModPitch }, { 462, 125, 19, EF::ModFm }, { 373, 333, 19, EF::LfoAmount }, { 373, 378, 19, EF::LfoRate },
	{ 187, 304, 19, EF::SubLevel }, { 249, 393, 19, EF::StereoDetune }, { 558, 304, 19, EF::MainLevel }, { 496, 393, 19, EF::Velocity },
};
struct Rail {
	double x, y0, y1;
	int    param;
};
static Rail const rails[] = {
	{ 339, 78, 136, EF::ModAttack }, { 362, 78, 136, EF::ModDecay }, { 385, 78, 136, EF::ModSustain }, { 408, 78, 136, EF::ModRelease },
	{ 446, 272, 326, EF::VolAttack }, { 469, 272, 326, EF::VolDecay }, { 491, 272, 326, EF::VolSustain }, { 514, 272, 326, EF::VolRelease },
};
/** a number behind a glass */
struct Glass {
	double x, y, w;
	int    param;
};
static Glass const glasses[] = {
	{ 222, 50, 46, EF::Transpose }, { 191, 81, 44, EF::Tune }, { 523, 50, 44, EF::Voices }, { 553, 81, 40, EF::Glide },
	{ 142, 144, 24, EF::ModHarmonic }, { 603, 144, 24, EF::CarrierHarmonic }, { 690, 429, 52, Randomize },
};

static double other (double v, double) { return v < .5; }

/** Each control goes to a place near the one it had */
static void
shake (double* v)
{
	static const int which[] = { EF::CarrierHarmonic, EF::CarrierFine, EF::Fm, EF::StereoDetune, EF::ModHarmonic, EF::ModFine, EF::ModWave, EF::SubLevel, EF::ModAttack, EF::ModDecay, EF::ModSustain, EF::ModRelease,
		EF::ModFm, EF::ModPitch, EF::VolAttack, EF::VolDecay, EF::VolSustain, EF::VolRelease, EF::LfoRate, EF::LfoAmount };
	const double much = v[Randomize] / 100;
	for (int i : which) {
		const double u = params[i].unit01 (v[i]) + much * (2. * rand () / RAND_MAX - 1);
		v[i]           = params[i].value (std::max (0., std::min (1., u)));
	}
}

std::vector<Spot>
spots ()
{
	std::vector<Spot> l;
	for (auto const& d : dials) {
		l.push_back ({ Spot::Knob, d.x / 2, d.y / 2, d.r / 2 + 1, d.param });
	}
	for (auto const& r : rails) {
		l.push_back ({ Spot::Fader, r.x / 2 - 5.5, r.y0 / 2 - 5, (r.y1 - r.y0) / 2, r.param, 11, (r.y1 - r.y0) / 2 + 10 });
	}
	for (auto const& g : glasses) {
		l.push_back ({ Spot::Fader, (g.x - g.w / 2) / 2, g.y / 2 - 6, g.w < 30 ? 120. : 90., g.param, g.w / 2, 12 });
	}
	Spot u = { Spot::Choice, 173, 6, 0, EF::Unison, 28, 11 }, f = { Spot::Choice, 243, 88, 0, EF::CarrierFixed, 19, 17 }, r = { Spot::Choice, 319, 208, 0, Randomize, 12, 12 };
	u.then = f.then = other;
	r.act = shake;
	l.push_back (u);
	l.push_back (f);
	l.push_back (r);
	return l;
}

/* ---- the panel ---- */

/** between two discs of different size */
static double
arm (double x, double y, double ax, double ay, double ar, double bx, double by, double br)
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
	const Shape left  = [] (double x, double y) { return arm (x, y, 97, 165, 70, 269, 211, 34); };
	const Shape right = [] (double x, double y) { return arm (x, y, 649, 165, 70, 477, 211, 34); };
	const Shape ring  = [] (double x, double y) { return std::max (disc (x, y, 373, 247, 287), -disc (x, y, 373, 247, 190)); };
	const Shape low   = [&ring] (double x, double y) { return std::max (ring (x, y), 200 - y); };
	const Shape high  = [] (double x, double y) { return std::max (disc (x, y, 373, 247, 287), y - 205); };
	const Shape white = [] (double x, double y) { return std::max (disc (x, y, 373, 247, 214), y - 155); };
	const Shape stem  = [] (double x, double y) {
		static const std::vector<std::pair<double, double>> body = { { 286, 154 }, { 460, 154 }, { 424, 376 }, { 322, 376 } };
		return std::min (polygon (x, y, body) - 2, disc (x, y, 373, 374, 49));
	};
	Panel a (W, H);
	a.ground ();
	a.metal ([&low] (double x, double y) { return -low (x, y); });
	a.shade ([] (double, double) { return -9.; }, 28, 22, 0, W);
	a.groove ([] (double x, double y) { return box (x, y, 15, 14, 733, 455, 10); }, .8);
	a.groove (low);
	a.cut (high, 5, 9, 60, 188);
	a.cut (white, 5, 5, 60, 232);
	a.cut (stem, 5, 5, 60, 196);
	a.groove ([] (double x, double y) { return disc (x, y, 373, 333, 47); }, .7, [] (double, double y) { return y < 333 ? 1. : 0.; });
	for (auto const& s : { left, right }) {
		a.raise ([s] (double x, double y) { return s (x, y) - 4; }, 9, 210, 6);
		a.cut ([s] (double x, double y) { return s (x, y) + 8; }, -2, 3, 70, 104);
	}
	for (int i = 10; i < 14; ++i) {
		const Dial d = dials[i];
		a.raise ([d] (double x, double y) { return disc (x, y, d.x, d.y, 43); }, 7, 196, 5);
		a.cut ([d] (double x, double y) { return disc (x, y, d.x, d.y, 35); }, -2, 4, 60, 176);
	}
	a.shade ([] (double x, double y) { return disc (x, y, 373, 226, 55); }, -400, -400, 0, W);
	for (auto const& r : rails) {
		a.slot (r.x - 2, r.y0 - 4, r.x + 2, r.y1 + 4);
	}
	for (auto const& d : dials) {
		a.knob (d.x, d.y, d.r);
	}

	p = a.take ([] (double g) { const uint32_t v = (uint32_t) g; return v << 16 | v << 8 | v; });
	for (int y = 0; y < H; ++y) {
		for (int x = 0; x < W; ++x) {
			uint32_t&    q = p.bgra[y * W + x];
			const double g = q & 0xff;
			double       grey = 1 - step (-1, 1, std::min (left (x, y), right (x, y)) - 5); /* the arms and the knobs are grey, the rest is gold and the leather is green */
			for (auto const& d : dials) {
				grey = std::max (grey, 1 - step (d.r - 1, d.r + 1, hypot (x - d.x, y - d.y)));
			}
			bool         skin = low (x, y) < 0 && stem (x, y) > 0;
			for (int i = 10; i < 14; ++i) {
				skin = skin && hypot (x - dials[i].x, y - dials[i].y) > 43;
			}
			const double bold = 1.0 - .02 * grey, green = skin ? .965 : .925, blue = skin ? .76 : .80;
			const auto   b = [] (double v) { return (uint32_t) std::max (0., std::min (255., v)); };
			q = 0xff000000u | b (g * bold) << 16 | b (g * (green + (.975 - green) * grey)) << 8 | b (g * (blue + (.97 - blue) * grey));
		}
	}
	return p;
}

/* ---- the window ---- */

static char const* const face = "Segoe UI";

/** letter by letter around x, y; @p mid is where its middle is, 0 above */
static void
around (Canvas& c, char const* s, double x, double y, double r, double mid, double size, Color k)
{
	static char const* const thin = "iltfj .r";
	const auto wide = [&] (char q) { return size * (q == 'm' || q == 'w' ? .86 : strchr (thin, q) ? .32 : .54); };
	double all = 0;
	for (char const* q = s; *q; ++q) {
		all += wide (*q);
	}
	double at = -all / 2;
	for (char const* q = s; *q; ++q) {
		const double t = mid + (at + wide (*q) / 2) / r, px = (x + r * sin (t)) / 2, py = (y - r * cos (t)) / 2;
		c.text (std::string (1, *q), px, py, size / 2, k, Center, face, false, false, t * 180 / M_PI);
		at += wide (*q);
	}
}

void
paint (Canvas& c, Look const& l)
{
	double const* v = l.values;
	c.picture (panel (), 0, 0, W / 2., H / 2.);
	const Color dark = 0x3a342cff, pale = 0xf4f4f0ff;
	const auto  word = [&] (std::string const& s, double x, double y, double size, Color k, bool bold = false, Align at = Center) { c.text (s, x / 2, y / 2, size / 2, k, at, face, false, bold); };
	const auto  mark = [&] (double x, double y, bool full, Color k) {
		full ? c.rect (x / 2 - 1.4, y / 2 - 1.4, 2.8, 2.8, k, .5) : c.frame (x / 2 - 1.4, y / 2 - 1.4, 2.8, 2.8, k, .8, .5);
	};

	/* the black well of FM */
	c.circle (373 / 2., 226 / 2., 27, 0x1a1816ff);
	c.ring (373 / 2., 226 / 2., 27, 0x7c746880, .8);
	c.circle (373 / 2., 226 / 2., 21.6, 0x9c9a96ff);
	for (int i = 0; i < 14; ++i) {
		const uint32_t g = 122 + 7 * i;
		c.circle (373 / 2. - i * .28, 226 / 2. - i * .42, 21 - i * .72, g << 24 | g << 16 | (g - 2) << 8 | 255);
	}

	word ("Transpose", 254, 28, 12.5, dark);
	word ("Tune", 188, 104, 12.5, dark);
	word ("Voices", 516, 28, 12.5, dark);
	word ("Glide", 557, 104, 12.5, dark);
	word ("ms", 583, 82, 10.5, dark);
	word ("Modulation Env", 374, 64, 14, dark, true);
	word ("Volume Env", 480, 258, 13, pale, true);
	word ("Harmonic", 97, 122, 12.5, pale, true);
	word ("Fine", 175, 143, 12.5, pale, true);
	word ("Wave", 275, 206, 12.5, pale, true);
	word ("Modulator", 240, 222, 14.5, pale, true);
	word ("Harmonic", 649, 122, 12.5, pale, true);
	word ("Fine", 572, 143, 12.5, pale, true);
	word ("Fixed", 505, 181, 12.5, pale, true);
	word ("Carrier", 494, 222, 14.5, pale, true);
	word ("FM", 372, 163, 15, pale, true);
	word ("LFO", 374, 298, 14, pale, true);
	word ("Vib", 340, 341, 12.5, dark);
	word ("FM", 407, 341, 12.5, dark);
	word ("Rate", 373, 405, 14, pale, true);
	word ("Randomize", 690, 409, 12, 0xe8e0d4ff);
	around (c, "sub osc level", 187, 304, 28, 0, 11.5, pale);
	around (c, "stereo detune", 249, 393, 28, 0, 11.5, pale);
	around (c, "main level", 558, 304, 28, 0, 11.5, pale);
	around (c, "velocity", 496, 393, 28, 0, 11.5, pale);
	around (c, "modulator pitch", 284, 125, 33, 0, 11.5, dark);
	around (c, "fm depth", 462, 125, 33, 0, 11.5, dark);
	for (auto const& d : dials) {
		const double e = (d.r + (d.r > 30 ? 5 : 3)) * .76;
		const bool   both = all ()[d.param].lo < 0 && d.param != EF::MainLevel, black = d.param == EF::ModPitch || d.param == EF::ModFm || d.param == EF::LfoAmount;
		if (both) {
			word ("0", d.x, d.y - d.r - 5, 9.5, black ? dark : pale);
			if (d.param != EF::LfoAmount) {
				word ("-", d.x - e - 3, d.y + e, 12, black ? dark : pale, true);
				word ("+", d.x + e + 3, d.y + e, 12, black ? dark : pale, true);
			}
		} else if (d.param == EF::ModWave) {
			for (int i = 0; i < 10; ++i) {
				const double a = (-135 + 30 * i) * M_PI / 180;
				c.line ((d.x + 21 * sin (a)) / 2, (d.y - 21 * cos (a)) / 2, (d.x + 25 * sin (a)) / 2, (d.y - 25 * cos (a)) / 2, pale, .8);
			}
		} else {
			mark (d.x - e - 2, d.y + e + 2, false, d.r > 40 || d.param == EF::LfoRate ? dark : pale);
			mark (d.x + e + 2, d.y + e + 2, true, d.r > 40 || d.param == EF::LfoRate ? dark : pale);
		}
	}

	/* Unison, Fixed and the one that shakes */
	const bool uni = v[EF::Unison] > .5;
	c.rect (347 / 2., 13 / 2., 54 / 2., 19 / 2., uni ? 0x5a1812ff : 0xc4b8a4ff, 1);
	c.frame (347 / 2., 13 / 2., 54 / 2., 19 / 2., 0x5c5444ff, .8, 1);
	word ("Unison", 374, 23, 12.5, uni ? 0xff8a78ff : dark);
	c.circle (505 / 2., 197 / 2., 4.8, 0x8c8a88ff);
	c.ring (505 / 2., 197 / 2., 4.4, 0xe4e4e2ff, .8);
	c.circle (505 / 2., 197 / 2., 2.8, v[EF::CarrierFixed] > .5 ? 0xff3428ff : 0x4a1614ff);
	c.circle (649 / 2., 428 / 2., 4.6, 0x4c4a46ff);
	c.circle (649 / 2. - .3, 428 / 2. - .4, 3.8, 0xdcdcdaff);
	c.circle (649 / 2., 428 / 2., 2.4, 0xa4a4a2ff);

	for (auto const& g : glasses) {
		const double w = g.w / 2, x = g.x / 2 - w / 2, y = g.y / 2 - 5.4;
		c.rect (x - 1, y - 1, w + 2, 12.8, 0x5c564cff, 3);
		c.rect (x, y, w, 10.8, 0x0a1014ff, 2.4);
		std::string s = all ()[g.param].text (v[g.param]);
		if (g.param == EF::Glide) {
			s = s.substr (0, s.find (' '));
			s = s.substr (0, 5);
		} else if (g.param == EF::Tune || g.param == Randomize) {
			s.erase (std::remove (s.begin (), s.end (), ' '), s.end ());
		}
		word (s, g.x, g.y, 13, 0x30e4f0ff, true);
	}

	static char const* const steps[] = { "A", "D", "S", "R" };
	for (int i = 0; i < 8; ++i) {
		Rail const&  r = rails[i];
		const Color  k = i < 4 ? dark : pale;
		const double u = params[r.param].unit01 (v[r.param]), x = r.x / 2, y = (r.y1 - (r.y1 - r.y0) * u) / 2;
		word (steps[i % 4], r.x - 10, r.y0 + 28, 12, k);
		mark (r.x + 7, r.y0 - 1, true, k);
		mark (r.x + 7, r.y1, false, k);
		c.line (x, y, x, r.y1 / 2 + 1, 0xb01c14ff, 1.5);
		c.circle (x + .6, y + .9, 5.2, 0x00000060);
		c.circle (x, y, 5, 0x6c6a66ff);
		c.circle (x - .2, y - .3, 4.4, 0xe6e4e0ff);
		c.circle (x, y, 3, 0x8c8884ff);
		c.circle (x, y, 2.1, 0xd01c18ff);
	}
	for (auto const& d : dials) {
		const double u = all ()[d.param].unit01 (v[d.param]), a = (-135 + 270 * u) * M_PI / 180, r = d.r * (d.r > 30 ? .62 : .5);
		const double x = (d.x + r * sin (a)) / 2, y = (d.y - r * cos (a)) / 2, s = d.r > 30 ? 2.6 : 1.9;
		c.circle (x - .3, y - .3, s + .6, 0x2a2a2eff);
		c.circle (x + .4, y + .4, s + .3, 0xd8d8dcff);
		c.circle (x, y, s, 0xe60a14ff);
		c.circle (x - .5, y - .5, s * .35, 0xff7a70c0);
	}

	/* while it is moved, what it is worth */
	if (l.held >= 0 && l.grab >= 0) {
		static const std::vector<Spot> places = spots ();
		Spot const&                    q      = places[l.grab];
		const std::string s = all ()[l.held].text (v[l.held]);
		const double cx = q.kind == Spot::Knob ? q.x : q.x + q.w / 2, bottom = q.kind == Spot::Knob ? q.y + q.r : q.y + q.h;
		const double w = 14 + 5.2 * s.size (), x = std::max (2., std::min (W / 2. - w - 2, cx - w / 2)), y = std::min (H / 2. - 18, bottom + 1);
		c.rect (x, y, w, 15, 0x1c1c1ef2, 4);
		c.text (s, x + w / 2, y + 7.5, 9.5, 0xf4f4f6ff);
	}
}

} // namespace OL
