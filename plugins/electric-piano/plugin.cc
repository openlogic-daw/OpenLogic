/*
 * OpenLogic - Vintage Electric Piano: its controls and its window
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
#include "models.h"

namespace OL {

using Gear::Item;

static char const* const notes = "4 bars|2 bars|1/1|1/2|1/2 .|1/4|1/4 .|1/8|1/8 .|1/8 T|1/16|1/16 .|1/16 T|1/32";
static char const* const yes = "Off|On";

static std::string
model_name (double v)
{
	return EP::models[std::max (0, std::min (EP::n_models - 1, (int) (v + .5)))].name;
}
static std::string off_first (double v) { return v < .5 ? "Off" : std::to_string ((int) lrint (v)) + " %"; }

enum { Page = EP::n_params, n_controls };
int const Gear::page_param = Page;

static Param const params[n_controls] = {
	{ "Model", "", 0, EP::n_models - 1, 1, 1, EP::n_models - 1, 0, 0, model_name },
	{ "Decay", "%", 5, 200, 130, 1, 0, 0, 0 },
	{ "Release", "%", 5, 200, 100, 1, 0, 0, 0 },
	{ "Bell Volume", "", 0, 2, 1, 1, 0, 0, 2 },
	{ "Damper Volume", "", 0, 2, 1, 1, 0, 0, 2 },
	{ "Lower stretch", "", 0, 2, 0, 1, 0, 0, 2 },
	{ "Upper stretch", "", 0, 2, .4, 1, 0, 0, 2 },
	{ "Stereo", "", 0, 100, 100, 1, 100, 0, 0 },
	{ "Voices", "", 1, 88, 88, 1, 87, 0, 0 },
	{ "Tune", "c", -50, 50, 0, 1, 100, 0, 0 },
	{ "Warmth", "", 0, 1, .6, 1, 0, 0, 2 },
	{ "EQ", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Treble", "dB", -12, 12, 4, 1, 0, 0, 1 },
	{ "Bass", "dB", -12, 12, 3, 1, 0, 0, 1 },
	{ "Drive", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Drive Type", "", 0, 1, 0, 1, 1, "I|II", 0 },
	{ "Drive Gain", "", 1, 30, 1, 2.5, 0, 0, 2 },
	{ "Drive Tone", "Hz", 200, 10000, 10000, 2, 0, 0, 0 },
	{ "Phaser", "", 0, 1, 0, 1, 1, yes, 0 },
	{ "Phaser Sync", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Phaser Rate", "Hz", .05, 20, 1, 3, 0, 0, 2 },
	{ "Phaser Rate (Sync)", "", 0, 13, 3, 1, 13, notes, 0 },
	{ "Phaser Color", "%", 0, 100, 0, 1, 100, 0, 0 },
	{ "Phaser Stereo", "\xC2\xB0", 0, 180, 0, 1, 180, 0, 0 },
	{ "Tremolo", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Tremolo Sync", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Tremolo Rate", "Hz", .05, 20, 2, 3, 0, 0, 2 },
	{ "Tremolo Rate (Sync)", "", 0, 13, 5, 1, 13, notes, 0 },
	{ "Tremolo Depth", "%", 0, 100, 10, 1, 100, 0, 0 },
	{ "Tremolo Stereo", "\xC2\xB0", 0, 180, 180, 1, 180, 0, 0 },
	{ "Chorus", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Chorus Rate", "Hz", .05, 10, .69, 2.5, 0, 0, 2 },
	{ "Chorus Intensity", "", 0, 100, 0, 1, 100, 0, 0, off_first },
	{ "Volume", "dB", -40, 12, -2, .6, 0, 0, 1 },
	{ "Bass Boost", "%", 0, 100, 75, 1, 100, 0, 0 },
	{ "Bend Range Down", "", 0, 12, 2, 1, 12, 0, 0 },
	{ "Bend Range Up", "", 0, 12, 2, 1, 12, 0, 0 },
	{ "Mod Wheel to Tremolo", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Window: Page", "", 0, 1, 0, 1, 1, "Effects|Details", 0 },
};

static const int W = 768, H = 500;

About const&
about ()
{
	static const About a = { "Vintage Electric Piano", "0.1.0", { 0x4F4C4550, 0x4E4F0001, 0x7C1E42B9, 0x5DA803F6 }, params, n_controls, W, H, 1 };
	return a;
}

class EpSound : public Sound
{
public:
	EpSound (double rate) : _e (rate) {}
	void set_params (double const* p) { _e.set_params (p); }
	void note_on (int k, double v) { _e.note_on (k, v); }
	void note_off (int k) { _e.note_off (k); }
	void bend (double v) { _e.bend (v); }
	void wheel (double v) { _e.wheel (v); }
	void pedal (bool y) { _e.pedal (y); }
	void tempo (double v) { _e.tempo (v); }
	void silence () { _e.silence (); }
	void run (float* l, float* r, uint32_t n) { _e.run (l, r, n); }

private:
	EP::Engine _e;
};

std::unique_ptr<Sound>
make_sound (double rate)
{
	return std::unique_ptr<Sound> (new EpSound (rate));
}

/* ---- the window ---- */

static bool ph_free (double const* v) { return v[Page] < .5 && v[EP::PhaserSync] < .5; }
static bool ph_note (double const* v) { return v[Page] < .5 && v[EP::PhaserSync] > .5; }
static bool tr_free (double const* v) { return v[Page] < .5 && v[EP::TremoloSync] < .5; }
static bool tr_note (double const* v) { return v[Page] < .5 && v[EP::TremoloSync] > .5; }

static std::vector<Item> const&
items ()
{
	static const double big = 27, r = 20;
	static const std::vector<Item> l = {
		{ Item::Pick, 28, 26, 220, 40, EP::Model_, "" },
		{ Item::Tab, 510, 29, 78, 30, Page, "EFFECTS", -1, 0 }, { Item::Tab, 594, 29, 80, 30, Page, "DETAILS", -1, 1 },
		{ Item::Dial, 490, 160, big, 0, EP::BassBoost, "BASS BOOST" }, { Item::Dial, 607, 160, big, 0, EP::Volume, "VOLUME" },
		/* effects */
		{ Item::Lamp, 62, 257, 9, 0, EP::EqOn, "EQ", 0 }, { Item::Dial, 105, 323, r, 0, EP::Bass, "BASS", 0 }, { Item::Dial, 199, 323, r, 0, EP::Treble, "TREBLE", 0 },
		{ Item::Lamp, 295, 257, 9, 0, EP::DriveOn, "DRIVE", 0 }, { Item::Pick, 412, 248, 38, 18, EP::DriveType, "", 0 }, { Item::Dial, 337, 323, r, 0, EP::DriveGain, "GAIN", 0 }, { Item::Dial, 431, 323, r, 0, EP::DriveTone, "TONE", 0 },
		{ Item::Lamp, 526, 257, 9, 0, EP::ChorusOn, "CHORUS", 0 }, { Item::Dial, 568, 323, r, 0, EP::ChorusRate, "RATE", 0 }, { Item::Dial, 664, 323, r, 0, EP::ChorusIntensity, "INTENSITY", 0 },
		{ Item::Lamp, 62, 388, 9, 0, EP::PhaserOn, "PHASER", 0 }, { Item::Dial, 105, 453, r, 0, EP::PhaserRate, "RATE", 0, 0, ph_free }, { Item::Dial, 105, 453, r, 0, EP::PhaserNote, "RATE", 0, 0, ph_note },
		{ Item::Lamp, 142, 420, 7, 0, EP::PhaserSync, "", 0 }, { Item::Dial, 210, 453, r, 0, EP::PhaserColor, "COLOR", 0 }, { Item::Dial, 315, 453, r, 0, EP::PhaserStereo, "STEREO", 0 },
		{ Item::Lamp, 410, 388, 9, 0, EP::TremoloOn, "TREMOLO", 0 }, { Item::Dial, 453, 453, r, 0, EP::TremoloRate, "RATE", 0, 0, tr_free }, { Item::Dial, 453, 453, r, 0, EP::TremoloNote, "RATE", 0, 0, tr_note },
		{ Item::Lamp, 490, 420, 7, 0, EP::TremoloSync, "", 0 }, { Item::Dial, 558, 453, r, 0, EP::TremoloDepth, "INTENSITY", 0 }, { Item::Dial, 664, 453, r, 0, EP::TremoloStereo, "STEREO", 0 },
		/* details */
		{ Item::Dial, 105, 323, r, 0, EP::Voices, "VOICES", 1 }, { Item::Dial, 219, 323, r, 0, EP::Decay, "DECAY", 1 }, { Item::Dial, 314, 323, r, 0, EP::Release, "RELEASE", 1 },
		{ Item::Dial, 105, 436, r, 0, EP::Stereo, "STEREO WIDTH", 1 }, { Item::Dial, 219, 436, r, 0, EP::Bell, "TINE BELL", 1 }, { Item::Dial, 314, 436, r, 0, EP::Damper, "DAMPER NOISE", 1 },
		{ Item::Dial, 454, 323, r, 0, EP::Tune, "TUNE", 1 }, { Item::Dial, 566, 323, r, 0, EP::BendDown, "DOWN", 1 }, { Item::Dial, 663, 323, r, 0, EP::BendUp, "UP", 1 },
		{ Item::Dial, 454, 436, r, 0, EP::Warmth, "WARMTH", 1 }, { Item::Dial, 566, 436, r, 0, EP::StretchLow, "LOWER", 1 }, { Item::Dial, 663, 436, r, 0, EP::StretchHigh, "UPPER", 1 },
	};
	return l;
}

std::vector<Spot> spots () { return Gear::spots_of (items ()); }

void
paint (Canvas& c, Look const& l)
{
	static const Picture     skin = Gear::sheet (W, H, 0x343434ff, 0x141414ff, 26, true, 3), steel = Gear::sheet (720, 270, 0xd6d6d6ff, 0xb4b4b4ff, 12, false, 5);
	static const Gear::Style style = { "Segoe UI", 0x181818ff, 0xffffffff, 0xf0f0f0ff, 9.5, Gear::Style::Metal, 0xe8c85cff };
	const auto               box   = [&] (double x, double y, double w, double h) {
		c.rect (x - 1, y - 1, w + 2, h + 2, 0x2c2c2cff, 6);
		c.part (steel, (x - 20) / 720, .1, w / 720, h / 270, 720, 270); /* keeps the size of its lines */
	};
	c.picture (skin, 0, 0, W, H);
	c.rect (22, 76, 724, 152, 0x101010ff);
	for (int i = 0; i < 24; ++i) { /* the ribs at the front */
		const double g = .5 + .5 * sin (i * .7);
		c.rect (22, 78 + i * 6, 724, 3.4, Gear::mix (0x9a9a9aff, 0xf2f2f2ff, g));
		c.rect (22, 81.4 + i * 6, 724, 2.4, 0x5c5c5cff);
	}
	c.rect (22, 218, 724, 10, 0xc4c4c4ff);
	c.rect (32, 232, 706, H - 236, 0x8c8c8cff);
	const auto panel = [&] (double x, double y, double w, double h) {
		c.rect (x - 2, y - 2, w + 4, h + 4, 0x303030ff, 7);
		c.rect (x, y, w, h, 0xd2d2d2ff, 5);
		for (int i = 0; i < h / 2; ++i) {
			c.line (x + 3, y + 2 * i + 1, x + w - 3, y + 2 * i + 1, i % 3 ? 0xffffff18 : 0x00000010, 1);
		}
	};
	(void) box;
	panel (420, 92, 258, 112);
	const auto word = [&] (char const* s, double x, double y, double size) { c.text (s, x, y, size, 0x181818ff, Left, style.face); };
	const auto brace = [&] (char const* s, double x0, double x1, double y) {
		const double m = (x0 + x1) / 2, w = 4 * std::string (s).size ();
		c.line (x0, y - 9, x0, y, 0x181818ff, 1);
		c.line (x1, y - 9, x1, y, 0x181818ff, 1);
		c.line (x0, y, m - w, y, 0x181818ff, 1);
		c.line (m + w, y, x1, y, 0x181818ff, 1);
		c.text (s, m, y, 9.5, 0x181818ff, Center, style.face);
	};
	if (l.values[Page] < .5) {
		panel (42, 240, 212, 116);
		panel (276, 240, 212, 116);
		panel (508, 240, 218, 116);
		panel (42, 371, 328, 118);
		panel (391, 371, 335, 118);
	} else {
		panel (42, 240, 328, 249);
		panel (391, 240, 335, 249);
		word ("MODEL", 58, 256, 15);
		word ("PITCH", 408, 256, 15);
		brace ("TINE", 194, 338, 362);
		brace ("VOLUME", 194, 338, 477);
		brace ("BEND RANGE", 541, 688, 362);
		brace ("STRETCH TUNING", 541, 688, 477);
	}
	Gear::paint_items (c, style, items (), l, [&] (Item const& i, double) {
		if (i.param == EP::Model_) { /* its name, on the badge */
			c.rect (i.x - 2, i.y - 2, i.w + 4, i.h + 4, 0x080808ff, 4);
			c.rect (i.x, i.y, i.w, i.h, 0x4c4c4cff, 3);
			c.rect (i.x, i.y, i.w, i.h / 2, 0x646464ff, 3);
			c.text (model_name (l.values[i.param]), i.x + i.w / 2, i.y + i.h / 2 - 1, 19, 0xf4f4f4ff, Center, "Bahnschrift");
			return true;
		}
		if (i.kind == Item::Tab) {
			const bool it = fabs (l.values[i.param] - i.worth) < .5;
			c.rect (i.x - 2, i.y - 2, i.w + 4, i.h + 4, 0x080808ff, 3);
			c.rect (i.x, i.y, i.w, i.h, it ? 0x6e6e6eff : 0xc8c8c8ff, 2);
			c.text (i.word, i.x + i.w / 2, i.y + i.h / 2 - .5, 12, it ? 0xe0e0e0ff : 0x3a3a3aff, Center, style.face);
			return true;
		}
		if (i.param == EP::PhaserSync || i.param == EP::TremoloSync) {
			const bool on = l.values[i.param] > .5;
			c.circle (i.x, i.y, i.w + 1, 0x303030ff);
			c.circle (i.x, i.y, i.w, on ? style.accent : 0xb0b0b0ff);
			c.text ("\xE2\x99\xAA", i.x, i.y - .5, 10, 0x181818ff, Center, "Segoe UI Symbol");
			return true;
		}
		return false;
	});
}

} // namespace OL
