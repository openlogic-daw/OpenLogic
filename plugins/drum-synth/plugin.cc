/*
 * OpenLogic - Drum Synth: its controls and its window
 *
 * The places are those of the one in Logic Pro 13.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "../comun/gear.h"
#include "engine.h"

namespace OL {

using Gear::Item;

int const Gear::page_param = DS::Family; ///< each family has its own controls

static std::string
part (double v)
{
	return std::to_string ((int) lrint (v * 100)) + " %";
}
#define PART(n, d) { n, "", 0, 1, d, 1, 0, 0, 0, part }
#define TUNE(n) { n, "s", -24, 24, 0, 1, 0, 0, 1 }
static Param const params[DS::n_params] = {
	{ "Family", "", 0, 3, 0, 1, 3, "Kicks|Snares and Claps|Percussion|Hats and Cymbals", 0 },
	{ "Kick", "", 0, 4, 0, 1, 4, DS::kicks, 0 }, { "Snare", "", 0, 7, 0, 1, 7, DS::snares, 0 }, { "Percussion", "", 0, 5, 0, 1, 5, DS::percussions, 0 }, { "Cymbal", "", 0, 4, 0, 1, 4, DS::hats, 0 },
	TUNE ("Kick Pitch"), PART ("Kick Tone", 0), PART ("Kick Saturation", 0), PART ("Kick Shape", .3), PART ("Kick Sweep", .78), PART ("Kick Decay", .55),
	TUNE ("Snare Pitch"), PART ("Snare Tone", .8), PART ("Snare Body", .9), PART ("Snare Dirt", 0), PART ("Snare Decay", .23),
	TUNE ("Percussion Pitch"), PART ("Percussion Tone", 0), PART ("Percussion Snap", .3), PART ("Percussion Noise", .8), PART ("Percussion Decay", .57),
	TUNE ("Cymbal Pitch"), PART ("Cymbal Tone", 1), PART ("Cymbal Body", .1), PART ("Cymbal Decay", .63),
	{ "Volume", "dB", -60, 6, -3, .38, 0, 0, 1 },
	{ "Key Tracking", "", 0, 1, 1, 1, 1, "OFF|ON", 0 },
	{ "Mode", "", 0, 1, 0, 1, 1, "Mono|Poly", 0 },
};

static const int W = 768, H = 250;

About const&
about ()
{
	static const About a = { "Drum Synth", "0.1.0", { 0x4F4C4452, 0x554D0001, 0xE27A915C, 0x48B60FD3 }, params, DS::n_params, W, H, 1 };
	return a;
}

class DsSound : public Sound
{
public:
	DsSound (double rate) : _e (rate) {}
	void   set_params (double const* p) { _e.set_params (p); }
	void   note_on (int k, double v) { _e.note_on (k, v); }
	void   note_off (int k) { _e.note_off (k); }
	void   bend (double v) { _e.bend (v); }
	void   silence () { _e.silence (); }
	void   run (float* l, float* r, uint32_t n) { _e.run (l, r, n); }

private:
	DS::Engine _e;
};

std::unique_ptr<Sound>
make_sound (double rate)
{
	return std::unique_ptr<Sound> (new DsSound (rate));
}

static std::vector<Item> const&
items ()
{
	static const double x1 = 321, x2 = 443, x3 = 565, x4 = 687, y1 = 70, y2 = 168, r = 26;
	static const std::vector<Item> l = {
		{ Item::Pick, 60, 26, 146, 27, DS::Family, "" },
		{ Item::Pick, 60, 62, 146, 27, DS::Kick, "", 0 }, { Item::Pick, 60, 62, 146, 27, DS::Snare, "", 1 }, { Item::Pick, 60, 62, 146, 27, DS::Percussion, "", 2 }, { Item::Pick, 60, 62, 146, 27, DS::Hat, "", 3 },
		{ Item::Dial, x1, y1, r, 0, DS::KickPitch, "Pitch", 0 }, { Item::Dial, x2, y1, r, 0, DS::KickTone, "Tone", 0 }, { Item::Dial, x4, y1, r, 0, DS::KickSaturation, "Saturation", 0 },
		{ Item::Dial, x1, y2, r, 0, DS::KickShape, "Shape", 0 }, { Item::Dial, x2, y2, r, 0, DS::KickSweep, "Sweep", 0 }, { Item::Dial, x3, y2, r, 0, DS::KickDecay, "Decay", 0 },
		{ Item::Dial, x1, y1, r, 0, DS::SnarePitch, "Pitch", 1 }, { Item::Dial, x2, y1, r, 0, DS::SnareTone, "Tone", 1 }, { Item::Dial, x3, y1, r, 0, DS::SnareBody, "Body", 1 }, { Item::Dial, x4, y1, r, 0, DS::SnareDirt, "Dirt", 1 }, { Item::Dial, x3, y2, r, 0, DS::SnareDecay, "Decay", 1 },
		{ Item::Dial, x1, y1, r, 0, DS::PercPitch, "Pitch", 2 }, { Item::Dial, x2, y1, r, 0, DS::PercTone, "Tone", 2 }, { Item::Dial, x4, y1, r, 0, DS::PercSnap, "Snap", 2 }, { Item::Dial, x1, y2, r, 0, DS::PercNoise, "Noise", 2 }, { Item::Dial, x3, y2, r, 0, DS::PercDecay, "Decay", 2 },
		{ Item::Dial, x1, y1, r, 0, DS::HatPitch, "Pitch", 3 }, { Item::Dial, x2, y1, r, 0, DS::HatTone, "Tone", 3 }, { Item::Dial, x3, y1, r, 0, DS::HatBody, "Body", 3 }, { Item::Dial, x3, y2, r, 0, DS::HatDecay, "Decay", 3 },
		{ Item::Dial, x4, y2, r, 0, DS::Volume, "Volume" },
		{ Item::Rocker, 560, 219, 28, 20, DS::Tracking, "" }, { Item::Pick, 666, 219, 48, 20, DS::Mode, "" },
	};
	return l;
}

std::vector<Spot> spots () { return Gear::spots_of (items ()); }

void
paint (Canvas& c, Look const& l)
{
	static const Color    each[] = { 0xf53cc8ff, 0xf5a614ff, 0x36e23cff, 0x5ce6e2ff };
	static Picture        glow[4];
	static char const* const face = "Segoe UI";
	double const*         v = l.values;
	const int             q = std::max (0, std::min (3, (int) (v[DS::Family] + .5)));
	const Color           k = each[q];
	if (!glow[q].w) { /* light behind the drum */
		Picture& p = glow[q];
		p.w        = W / 2;
		p.h        = H / 2;
		p.bgra.resize (p.w * p.h);
		for (int y = 0; y < p.h; ++y) {
			for (int x = 0; x < p.w; ++x) {
				const double d = hypot ((x - 40) / 105., (y - 95) / 80.), u = .2 * exp (-d * d * 1.3), b = 18 + 6. * y / p.h * 0;
				p.bgra[y * p.w + x] = Gear::pixel (b + u * (k >> 24), b + 1 + u * ((k >> 16) & 255), b + 2 + u * ((k >> 8) & 255));
			}
		}
	}
	c.picture (glow[q], 0, 0, W, H);
	/* the drum */
	const double x = 133, y = 152;
	switch (q) {
		case 0:
			c.ring (x, y - 5, 33, k, 4);
			c.rect (x - 6, y + 20, 12, 22, k, 2);
			c.line (x, y + 4, x, y + 22, k, 3);
			c.circle (x, y + 4, 5, k);
			c.line (x - 22, y + 22, x - 30, y + 40, k, 5);
			c.line (x + 22, y + 22, x + 30, y + 40, k, 5);
			break;
		case 1:
		case 2: {
			const double h = q == 1 ? 34 : 40;
			c.rect (x - 38, y - 18, 76, h + 10, k, 9);
			c.rect (x - 33, y - 6, 66, h - 8, 0x000000a0, 2);
			for (int i = -2; i < 3; ++i) {
				c.line (x + 15 * i, y - 4, x + 15 * i, y + h - 16, k, 2.4);
				c.circle (x + 15 * i, y + (q == 1 ? 8 : 4), 3, k);
			}
			for (int i = 0; i < 9; ++i) { /* its skin, seen from above */
				c.rect (x - 38 + i * i * .35, y - 18 - i, 76 - i * i * .7, 1.6, k, 1);
				c.rect (x - 32 + i * i * .35, y - 11 - i, 64 - i * i * .7, 1.2, 0x00000080, 1);
			}
			break;
		}
		default:
			for (int i = -38; i <= 38; ++i) {
				const double t = i / 38., h = 11 * sqrt (1 - t * t);
				c.line (x + i, y - t * 9 - h, x + i, y - t * 9 + h, k, 1.6);
			}
			for (int i = -12; i <= 12; ++i) {
				const double t = i / 12., h = 7 * sqrt (1 - t * t);
				c.line (x + i, y - 5 - t * 3 - h, x + i, y - 5 - t * 3, 0x00000070, 1.4);
			}
			c.circle (x, y - 9, 2.4, 0x101418ff);
			break;
	}
	c.text ("Key Tracking:", 552, 229, 12.5, 0xd4d4d6ff, Right, face);
	c.text ("Mode:", 660, 229, 12.5, 0xd4d4d6ff, Right, face);
	const Gear::Style style = { face, 0xd4d4d6ff, 0xffffffff, k, 12.5, Gear::Style::Grey, k, false };
	Gear::paint_items (c, style, items (), l, [&] (Item const& i, double u) {
		if (i.kind == Item::Dial) {
			const auto   turn = [] (double z) { return (-145 + 290 * z) * M_PI / 180; };
			const double zero = params[i.param].lo < 0 && i.param != DS::Volume ? .5 : 0, a = turn (u);
			c.circle (i.x, i.y, i.w, 0x26282aff);
			c.ring (i.x, i.y, i.w, 0x38393cff, 1);
			const int n = std::max (1, (int) (fabs (u - zero) * 50));
			for (int s = 0; s < n && fabs (u - zero) > .004; ++s) {
				const double p = turn (zero + (u - zero) * s / n), r = turn (zero + (u - zero) * (s + 1.05) / n);
				c.line (i.x + i.w * sin (p), i.y - i.w * cos (p), i.x + i.w * sin (r), i.y - i.w * cos (r), k, 3);
			}
			c.line (i.x, i.y, i.x + (i.w - 1) * sin (a), i.y - (i.w - 1) * cos (a), k, 1.2);
			c.text (i.word, i.x, i.y - i.w - 14, 12.5, 0xd4d4d6ff, Center, face);
			return true;
		}
		if (i.kind == Item::Rocker) {
			c.rect (i.x, i.y, i.w, i.h, 0x000000ff, 3);
			c.text (v[i.param] > .5 ? "ON" : "OFF", i.x + i.w / 2, i.y + i.h / 2 - .5, 12, v[i.param] > .5 ? k : 0x8c8c90ff, Center, face);
			return true;
		}
		const std::string s = params[i.param].text (v[i.param]);
		if (i.param == DS::Family) {
			c.rect (i.x, i.y, i.w, i.h, 0xffffff18, 2);
		}
		c.text (s + " \xE2\x96\xBE", i.x + i.w / 2, i.y + i.h / 2 - .5, i.param == DS::Mode ? 12.5 : 14.5, i.param == DS::Family ? 0xc4c4c6ff : k, Center, face);
		return true;
	});
}

} // namespace OL
