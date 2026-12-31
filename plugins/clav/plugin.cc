/*
 * OpenLogic - Vintage Clav: its controls and its window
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

static char const* const notes = "4 bars|2 bars|1/1|1/2|1/2 .|1/4|1/4 .|1/8|1/8 .|1/8 T|1/16|1/16 .|1/16 T|1/32";
static char const* const yes = "Off|On";

enum { Page = CL::n_params, n_controls };
int const Gear::page_param = Page;

static Param const params[n_controls] = {
	{ "Model", "", 0, CL::n_models - 1, 1, 1, CL::n_models - 1, CL::model_names, 0 },
	{ "Voices", "", 1, 32, 16, 1, 31, 0, 0 },
	{ "Tune", "c", -50, 50, 0, 1, 100, 0, 0 },
	{ "Warmth", "", 0, 1, .01, 1, 0, 0, 3 },
	{ "Pitch Bend Range", "", 0, 24, 2, 1, 24, 0, 0 },
	{ "Stretch Tune", "", 0, 1, 0, 1, 0, 0, 2 },
	{ "Aftertouch->Freq", "", -1, 1, 0, 1, 0, 0, 2 },
	{ "Damper", "", 0, 1, .15, 1, 0, 0, 2 },
	{ "Mod Wheel to Damper", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Level", "dB", -60, 12, 0, .45, 0, 0, 1 },
	{ "Velo Curve", "", 0, 5, 1, 1, 5, "Convex|Linear|Concave|Fixed 1|Fixed 2|Fixed 3", 0 },
	{ "Shape", "", -1, 1, .1, 1, 0, 0, 2 },
	{ "Brilliance", "", -1, 1, -.06, 1, 0, 0, 2 },
	{ "Release Click Intensity", "", -1, 1, 0, 1, 0, 0, 2 },
	{ "Release Click Velocity", "", 0, 1, .5, 1, 0, 0, 2 },
	{ "Release Click Random", "", 0, 1, 0, 1, 0, 0, 2 },
	{ "String Tension Mod", "", -1, 1, 0, 1, 0, 0, 2 },
	{ "String Damping", "", -1, 1, 0, 1, 0, 0, 2 },
	{ "String Stiffness", "", -1, 1, 0, 1, 0, 0, 2 },
	{ "String Inharmonicity", "", -1, 1, 0, 1, 0, 0, 2 },
	{ "String Decay", "", -1, 1, 0, 1, 0, 0, 2 },
	{ "String Release", "", -1, 1, 0, 1, 0, 0, 2 },
	{ "String Pitch Fall", "", -1, 1, 0, 1, 0, 0, 2 },
	{ "Pickup AB", "", 0, 1, 0, 1, 1, "A|B", 0 },
	{ "Pickup CD", "", 0, 1, 0, 1, 1, "C|D", 0 },
	{ "Pickup Stereo", "", 0, 1, .28, 1, 0, 0, 2 },
	{ "Key Stereo", "", -1, 1, .05, 1, 0, 0, 2 },
	{ "Pickup L Pos Low", "", 50, 100, 73, 1, 50, 0, 0 },
	{ "Pickup L Pos High", "", 50, 100, 79, 1, 50, 0, 0 },
	{ "Pickup U Pos Low", "", 50, 100, 94, 1, 50, 0, 0 },
	{ "Pickup U Pos High", "", 50, 100, 94, 1, 50, 0, 0 },
	{ "Brilliant", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Treble", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Medium", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Soft", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Effects", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Wah", "", 0, 1, 0, 1, 1, yes, 0 },
	{ "Wah Mode", "", 0, 7, 0, 1, 7, "Classic Wah|Retro Wah|Modern Wah|Opto Wah 1|Opto Wah 2|Resonant LP|Resonant HP|Peak", 0 },
	{ "Wah Range", "", 0, 2, 1, 1, 0, 0, 2 },
	{ "Wah Env Depth", "", 0, 1, 0, 1, 0, 0, 2 },
	{ "Wah Pedal Pos", "", 0, 1, 0, 1, 0, 0, 3 },
	{ "Compression", "", 0, 1, 0, 1, 1, yes, 0 },
	{ "Comp Ratio", ":1", 1, 20, 1, 2, 0, 0, 1 },
	{ "Distortion", "", 0, 1, 0, 1, 1, yes, 0 },
	{ "Dist Gain", "dB", 0, 40, 0, 1, 0, 0, 1 },
	{ "Dist Tone", "Hz", 200, 10000, 6000, 1.7, 0, 0, 0 },
	{ "ModFx", "", 0, 1, 0, 1, 1, yes, 0 },
	{ "ModFx Mode", "", 0, 2, 0, 1, 2, "Phaser|Flanger|Chorus", 0 },
	{ "ModFx Intensity", "", 0, 100, 0, 1, 100, 0, 0 },
	{ "ModFx Sync", "", 0, 1, 0, 1, 1, yes, 0 },
	{ "ModFx Rate", "Hz", .05, 20, .61, 3, 0, 0, 2 },
	{ "ModFx Rate (Sync)", "", 0, 13, 5, 1, 13, notes, 0 },
	{ "Window: Page", "", 0, 2, 0, 1, 2, "Main|Effects|Details", 0 },
};

static const int W = 768, H = 500;

About const&
about ()
{
	static const About a = { "Vintage Clav", "0.1.0", { 0x4F4C434C, 0x41560001, 0x2B9D7E14, 0xC0365AF8 }, params, n_controls, W, H, 1 };
	return a;
}

class ClSound : public Sound
{
public:
	ClSound (double rate) : _e (rate) {}
	void set_params (double const* p) { _e.set_params (p); }
	void note_on (int k, double v) { _e.note_on (k, v); }
	void note_off (int k) { _e.note_off (k); }
	void bend (double v) { _e.bend (v); }
	void wheel (double v) { _e.wheel (v); }
	void touch (double v) { _e.touch (v); }
	void pedal (bool y) { _e.pedal (y); }
	void tempo (double v) { _e.tempo (v); }
	void silence () { _e.silence (); }
	void run (float* l, float* r, uint32_t n) { _e.run (l, r, n); }

private:
	CL::Engine _e;
};

std::unique_ptr<Sound>
make_sound (double rate)
{
	return std::unique_ptr<Sound> (new ClSound (rate));
}

/* ---- the window ---- */

static bool mod_free (double const* v) { return fabs (v[Page] - 1) < .5 && v[CL::ModSync] < .5; }
static bool mod_note (double const* v) { return fabs (v[Page] - 1) < .5 && v[CL::ModSync] > .5; }

static std::vector<Item> const&
items ()
{
	static const std::vector<Item> l = {
		{ Item::Pick, 28, 20, 220, 40, CL::Model_, "" },
		{ Item::Tab, 462, 23, 83, 29, Page, "MAIN", -1, 0 }, { Item::Tab, 548, 23, 83, 29, Page, "EFFECTS", -1, 1 }, { Item::Tab, 634, 23, 83, 29, Page, "DETAILS", -1, 2 },
		/* always there */
		{ Item::Rocker, 72, 370, 37, 88, CL::Brilliant, "BRILLIANT" }, { Item::Rocker, 111, 370, 37, 88, CL::Treble, "TREBLE" }, { Item::Rocker, 150, 370, 37, 88, CL::Medium, "MEDIUM" }, { Item::Rocker, 189, 370, 37, 88, CL::Soft, "SOFT" },
		{ Item::Rocker, 228, 370, 37, 88, CL::PickupCD, "D" }, { Item::Rocker, 267, 370, 37, 88, CL::PickupAB, "B" },
		{ Item::Dial, 403, 418, 32, 0, CL::Volume, "VOLUME" }, { Item::Rise, 639, 372, 16, 104, CL::Damper, "DAMPER" },
		/* main */
		{ Item::Dial, 645, 155, 25, 0, CL::Brilliance, "BRILLIANCE", 0 }, { Item::Dial, 645, 254, 25, 0, CL::DecayTime, "DECAY", 0 },
		{ Item::Number, 368, 177, 68, 26, CL::KeyStereo, "KEY", 0 }, { Item::Number, 368, 207, 68, 26, CL::PickupStereo, "PICKUP", 0 },
		{ Item::Rise, 108, 142, 18, 116, CL::LowerLeft, "", 0 }, { Item::Rise, 268, 142, 18, 116, CL::LowerRight, "", 0 },
		{ Item::Rise, 82, 142, 18, 116, CL::UpperLeft, "", 0 }, { Item::Rise, 292, 142, 18, 116, CL::UpperRight, "", 0 },
		/* effects */
		{ Item::Lamp, 51, 101, 13, 0, CL::FxOn, "", 1 },
		{ Item::Lamp, 118, 101, 11, 0, CL::WahOn, "WAH", 1 }, { Item::Pick, 132, 118, 82, 16, CL::WahMode, "", 1 }, { Item::Dial, 172, 190, 25, 0, CL::WahRange, "RANGE", 1 }, { Item::Dial, 172, 275, 25, 0, CL::WahEnvelope, "ENVELOPE", 1 },
		{ Item::Lamp, 281, 101, 11, 0, CL::CompOn, "COMPRESSOR", 1 }, { Item::Dial, 335, 190, 25, 0, CL::CompRatio, "RATIO", 1 },
		{ Item::Lamp, 444, 101, 11, 0, CL::DistOn, "DISTORTION", 1 }, { Item::Dial, 498, 190, 25, 0, CL::DistGain, "GAIN", 1 }, { Item::Dial, 498, 275, 25, 0, CL::DistTone, "TONE", 1 },
		{ Item::Lamp, 606, 101, 11, 0, CL::ModOn, "MODULATION", 1 }, { Item::Pick, 626, 118, 70, 16, CL::ModMode, "", 1 }, { Item::Dial, 661, 190, 25, 0, CL::ModIntensity, "INTENSITY", 1 },
		{ Item::Dial, 661, 275, 25, 0, CL::ModRate, "RATE", 1, 0, mod_free }, { Item::Dial, 661, 275, 25, 0, CL::ModNote, "RATE", 1, 0, mod_note }, { Item::Lamp, 700, 240, 8, 0, CL::ModSync, "", 1 },
		/* details */
		{ Item::Across, 45, 116, 122, 12, CL::Shape, "SHAPE", 2 }, { Item::Across, 45, 186, 122, 12, CL::ClickIntensity, "INTENSITY", 2 }, { Item::Across, 45, 221, 122, 12, CL::ClickRandom, "RANDOM", 2 }, { Item::Across, 45, 256, 122, 12, CL::ClickVelocity, "VELOCITY", 2 },
		{ Item::Across, 229, 116, 122, 12, CL::Release, "RELEASE", 2 }, { Item::Across, 229, 151, 122, 12, CL::Damping, "DAMPING", 2 }, { Item::Across, 229, 186, 122, 12, CL::Stiffness, "STIFFNESS", 2 }, { Item::Across, 229, 221, 122, 12, CL::Inharmonicity, "INHARMONICITY", 2 }, { Item::Across, 229, 256, 122, 12, CL::Tension, "TENSION MOD", 2 }, { Item::Across, 229, 291, 122, 12, CL::PitchFall, "PITCH FALL", 2 },
		{ Item::Across, 412, 116, 122, 12, CL::Tune, "TUNE", 2 }, { Item::Across, 412, 151, 122, 12, CL::Stretch, "STRETCH TUNING", 2 }, { Item::Across, 412, 186, 122, 12, CL::Warmth, "WARMTH", 2 }, { Item::Across, 412, 221, 122, 12, CL::BendRange, "PITCH WHEEL", 2 }, { Item::Across, 412, 256, 122, 12, CL::Pressure, "PITCH PRESSURE", 2 },
		{ Item::Pick, 662, 116, 68, 16, CL::Voices, "", 2 }, { Item::Pick, 662, 162, 68, 16, CL::Curve, "", 2 }, { Item::Pick, 662, 208, 68, 16, CL::WheelDamper, "", 2 },
	};
	return l;
}

std::vector<Spot> spots () { return Gear::spots_of (items ()); }

void
paint (Canvas& c, Look const& l)
{
	static const Picture     skin = Gear::sheet (W, H, 0x343434ff, 0x181818ff, 24, true, 3), high = Gear::wood (738, 252, 0xd89a58ff, 0xa86430ff, 5), low = Gear::wood (738, 176, 0xc07c48ff, 0x8e5028ff, 21, true);
	static const Gear::Style style = { "Segoe UI", 0x2a1a0cff, 0xffffffff, 0xf6f0e8ff, 9.5, Gear::Style::Ivory, 0xe07818ff };
	static const Color       ink = 0x2a1a0cff;
	double const*            v = l.values;
	c.picture (skin, 0, 0, W, H);
	c.picture (high, 15, 72, 738, 252);
	c.picture (low, 15, 324, 738, 176);
	c.rect (15, 322, 738, 3, 0x00000080);
	const auto word = [&] (char const* s, double x, double y, double size, Align at = Center) { c.text (s, x, y, size, ink, at, style.face); };
	/* the switches */
	c.rect (59, 357, 258, 114, 0x2c2c2eff, 3);
	word ("FILTER", 149, 345, 9.5);
	word ("PICKUP", 266, 345, 9.5);
	c.line (74, 345, 128, 345, ink, .8);
	c.line (170, 345, 224, 345, ink, .8);
	c.line (230, 345, 244, 345, ink, .8);
	c.line (288, 345, 304, 345, ink, .8);
	switch ((int) (v[Page] + .5)) {
		case 0: {
			word ("PICKUP POSITION", 64, 122, 9.5, Left);
			word ("STEREO SPREAD", 402, 145, 9.5);
			c.rect (62, 134, 250, 132, 0x2a1a10ff, 2);
			c.frame (62, 134, 250, 132, 0x00000090, 2, 2);
			for (int i = 0; i < 16; ++i) {
				c.line (78 + 10.4 * i, 262, 150 + 9.4 * i, 138, 0xb8b4a8ff, .8 + .05 * (16 - i));
			}
			const auto bar = [&] (int a, int b, double x0, double x1, bool on) { /* where each pickup is over the strings */
				const double y0 = 258 - 116 * params[a].unit01 (v[a]), y1 = 258 - 116 * params[b].unit01 (v[b]);
				c.line (x0, y0, x1, y1, on ? 0x18181cff : 0x18181c60, 8);
				c.line (x0, y0, x1, y1, on ? 0x74747cff : 0x74747c60, 4);
				c.circle (x0, y0, 5, on ? 0xb4b4bcff : 0xb4b4bc60);
				c.circle (x1, y1, 5, on ? 0xb4b4bcff : 0xb4b4bc60);
			};
			const bool b = v[CL::PickupAB] > .5, d = v[CL::PickupCD] > .5;
			bar (CL::UpperLeft, CL::UpperRight, 91, 301, b || d);
			bar (CL::LowerLeft, CL::LowerRight, 117, 277, !b || d);
			c.circle (402, 205, 51, 0x7c5434ff);
			c.circle (402, 205, 47, 0xb89878ff);
			c.circle (402, 205, 36, 0xe8e6e0ff);
			c.line (366, 205, 438, 205, 0x8c8a84ff, 1);
			const double k = v[CL::KeyStereo], s = v[CL::PickupStereo];
			for (int side = -1; side < 2; side += 2) {
				const double a = side * k * 2.2, e = M_PI - side * s * 2.2;
				c.circle (402 + 41 * sin (a), 205 - 41 * cos (a), 3.4, 0xff5a20ff);
				c.circle (402 + 41 * sin (e), 205 - 41 * cos (e), 3.4, 0xff9a40ff);
			}
			break;
		}
		case 1:
			for (int i = 0; i < 4; ++i) {
				c.frame (93 + 163 * i, 82, 161, 232, 0x2a1408ff, 2, 5);
			}
			break;
		case 2:
			for (int i = 1; i < 4; ++i) {
				c.line (15 + 184.5 * i, 72, 15 + 184.5 * i, 322, 0x00000060, 1);
			}
			word ("EXCITE", 107, 88, 14);
			word ("CLICK", 107, 158, 14);
			word ("STRING", 290, 88, 14);
			word ("PITCH", 474, 88, 14);
			word ("MISC", 658, 88, 14);
			word ("VOICES", 656, 124, 9.5, Right);
			word ("VELOCITY CURVE", 656, 170, 9.5, Right);
			word ("WHEEL TO DAMPER", 656, 216, 9.5, Right);
			break;
	}
	Gear::paint_items (c, style, items (), l, [&] (Item const& i, double) {
		if (i.param == CL::Model_) {
			c.rect (i.x - 2, i.y - 2, i.w + 4, i.h + 4, 0x080808ff, 4);
			c.rect (i.x, i.y, i.w, i.h, 0x3c3c3eff, 3);
			c.rect (i.x, i.y, i.w, i.h / 2, 0x545456ff, 3);
			c.text (params[i.param].text (v[i.param]), i.x + i.w / 2, i.y + i.h / 2 - 1, 21, 0xe4e4e4ff, Center, "Georgia", true);
			return true;
		}
		if (i.kind == Item::Tab) {
			const bool it = fabs (v[i.param] - i.worth) < .5;
			c.rect (i.x - 2, i.y - 2, i.w + 4, i.h + 4, 0x080808ff, 3);
			c.rect (i.x, i.y, i.w, i.h, it ? 0xa09684ff : 0xf0eeeaff, 2);
			c.text (i.word, i.x + i.w / 2, i.y + i.h / 2 - .5, 10.5, 0x202020ff, Center, style.face);
			return true;
		}
		if (i.kind == Item::Rocker) { /* what is on is pressed */
			const bool on = v[i.param] > .5, pick = i.param == CL::PickupAB || i.param == CL::PickupCD;
			const double x = i.x + i.w / 2;
			for (int q = 0; q < 11; ++q) {
				c.rect (i.x, i.y + q * 8, i.w, 8.2, Gear::mix (on ? 0x9c9a94ff : 0xffffffff, on ? 0xf2f0ecff : 0xc4c2bcff, q / 10.));
			}
			if (pick) {
				c.text (i.word, x, i.y + 24, 11, on ? 0x181818ff : 0x18181860, Center, style.face, false, true, -90);
				c.text (i.param == CL::PickupAB ? "A" : "C", x, i.y + 68, 11, on ? 0x18181860 : 0x181818ff, Center, style.face, false, true, -90);
			} else {
				c.text (i.word, x, i.y + 46, 11, 0x181818ff, Center, style.face, false, true, -90);
			}
			return true;
		}
		if (i.param == CL::KeyStereo || i.param == CL::PickupStereo) {
			c.text (i.word, i.x + i.w / 2, i.y + i.h / 2, 11, 0x383634ff, Center, style.face);
			return true;
		}
		if (i.param >= CL::LowerLeft && i.param <= CL::UpperRight) {
			return true; /* already with the strings */
		}
		if (i.param == CL::ModSync) {
			c.circle (i.x, i.y, i.w + 1, 0x504038ff);
			c.circle (i.x, i.y, i.w, v[i.param] > .5 ? style.accent : 0xdcdad4ff);
			c.text ("\xE2\x99\xAA", i.x, i.y - .5, 11, 0x181818ff, Center, "Segoe UI Symbol");
			return true;
		}
		return false;
	});
}

} // namespace OL
