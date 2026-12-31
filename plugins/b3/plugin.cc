/*
 * OpenLogic - Vintage B3: its controls and its window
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

static char const* const yes  = "Off|On";
static char const* const octs = "-2 Oct|-1 Oct|0 Oct|+1 Oct|+2 Oct";

static std::string
key_name (double v)
{
	static char const* const n[] = { "C ", "C# ", "D ", "D# ", "E ", "F ", "F# ", "G ", "G# ", "A ", "A# ", "B " };
	const int                k   = (int) lrint (v);
	return n[k % 12] + std::to_string (k / 12 - 2);
}
static std::string
lasting (double v)
{
	return v < 12 ? "Click" : std::to_string ((int) lrint (v)) + " ms";
}

enum { Page = B3::n_params, n_controls };
int const Gear::page_param = Page;

#define BAR(n, d) { n, "", 0, 8, d, 1, 8, 0, 0 }
static Param const params[n_controls] = {
	BAR ("1 UM 16'", 8), BAR ("2 UM 5 1/3'", 5), BAR ("3 UM 8'", 8), BAR ("4 UM 4'", 6), BAR ("5 UM 2 2/3'", 0), BAR ("6 UM 2'", 2), BAR ("7 UM 1 3/5'", 0), BAR ("8 UM 1 1/3'", 0), BAR ("9 UM 1'", 3),
	BAR ("1 LM 16'", 8), BAR ("2 LM 5 1/3'", 2), BAR ("3 LM 8'", 8), BAR ("4 LM 4'", 1), BAR ("5 LM 2 2/3'", 0), BAR ("6 LM 2'", 0), BAR ("7 LM 1 3/5'", 0), BAR ("8 LM 1 1/3'", 0), BAR ("9 LM 1'", 0),
	BAR ("1 Pedal 16'", 8), BAR ("2 Pedal 8'", 2),
	{ "Bass Filter", "", 50, 500, 150, 1, 0, 0, 0 },
	{ "Vibrato Upper", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Vibrato Lower", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Vibrato", "", 0, 6, 6, 1, 6, "C0|V1|C1|V2|C2|V3|C3", 0 },
	{ "Vibrato Depth", "", 0, 2, .5, 1, 0, 0, 2 },
	{ "Vibrato Rate", "Hz", .5, 10, 6.85, 1, 0, 0, 2 },
	{ "UM Sustain", "", 0, 5000, 0, 3, 0, 0, 0, lasting },
	{ "LM Sustain", "", 0, 5000, 0, 3, 0, 0, 0, lasting },
	{ "Pedal Sustain", "", 0, 5000, 10, 3, 0, 0, 0, lasting },
	{ "Percussion", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Percussion Mode", "", 0, 1, 0, 1, 1, "Only B|Always", 0 },
	{ "Perc Volume", "", 0, 1, 1, 1, 1, "Normal|Soft", 0 },
	{ "Perc Decay", "", 0, 1, 1, 1, 1, "Slow|Fast", 0 },
	{ "Perc Harmonic", "", 0, 1, 1, 1, 1, "2nd|3rd", 0 },
	{ "Percussion Polyphonic", "", 0, 2, 0, 1, 2, "Mono|Para|Poly", 0 },
	{ "Perc Fast", "ms", 20, 1000, 150, 1.8, 0, 0, 0 },
	{ "Perc Slow", "ms", 50, 1500, 500, 1.4, 0, 0, 0 },
	{ "Perc Soft", "", 0, 4, 1.01, 1.4, 0, 0, 2 },
	{ "Perc Normal", "", 0, 4, 2.96, 1, 0, 0, 2 },
	{ "UpperLevel", "dB", -12, 0, 0, 1, 0, 0, 1 },
	{ "Perc Velocity", "", 0, 1, 0, 1, 0, 0, 2 },
	{ "Master FX", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Equalizer", "", 0, 1, 0, 1, 1, yes, 0 },
	{ "EQ Low", "dB", -15, 15, 0, 1, 0, 0, 1 },
	{ "EQ Mid", "dB", -15, 15, 0, 1, 0, 0, 1 },
	{ "EQ High", "dB", -15, 15, 0, 1, 0, 0, 1 },
	{ "EQ Level", "dB", -15, 15, 0, 1, 0, 0, 1 },
	{ "Wah Wah", "", 0, 1, 0, 1, 1, yes, 0 },
	{ "Wah Mode", "", 0, 3, 2, 1, 3, "ResoLP|ResoHP|Peak|CryB", 0 },
	{ "Wah Range", "", 0, 3, 1, 1, 0, 0, 1 },
	{ "Bite", "", -1, 1, 0, 1, 0, 0, 2 },
	{ "Wah Pedal Angle", "", 0, 1, .5, 1, 0, 0, 3 },
	{ "Distortion", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Dist Type", "", 0, 2, 0, 1, 2, "Class AB, Soft|Class A, Hard|Grit", 0 },
	{ "Dist Drive", "", 0, 1, .11, 1, 0, 0, 2 },
	{ "Dist Tone", "dB", -12, 12, 0, 1, 0, 0, 1 },
	{ "Reverb", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Reverb Mode", "", 0, 6, 0, 1, 6, "Air|Box|Small|Medium|Large|Big|Spring", 0 },
	{ "Reverb Level", "%", 0, 100, 38, 1, 100, 0, 0 },
	{ "Reverb Place", "", 0, 1, 1, 1, 1, "Pre|Post", 0 },
	{ "Pedal through Effects", "", 0, 1, 1, 1, 1, "Byp|FX", 0 },
	{ "Rotor Cabinet", "", 0, 1, 1, 1, 1, yes, 0 },
	{ "Rotor Speed", "", 0, 2, 0, 1, 2, "Slow|Brake|Fast", 0 },
	{ "Speed Control", "", 0, 2, 1, 1, 2, "Off|Sustain Pedal Temp|Mod Wheel", 0 },
	{ "Rotor Fast Rate", "Hz", 1, 10, 6.2, 1, 0, 0, 2 },
	{ "Acc/Dec Scale", "", .1, 4, 1, 2, 0, 0, 2 },
	{ "Horn Width", "", 0, 1, 1, 1, 0, 0, 3 },
	{ "Drum Width", "", 0, 1, .9, 1, 0, 0, 3 },
	{ "Balance", "%", 0, 100, 40, 1, 100, 0, 0 },
	{ "Dry Level", "dB", -20, 6, 0, 1, 0, 0, 1 },
	{ "Leakage", "", 0, 1, .29, 1, 0, 0, 2 },
	{ "Crosstalk", "", 0, 1, .084, 1, 0, 0, 3 },
	{ "Tonal Balance", "", 0, 1, .5, 1, 0, 0, 2 },
	{ "Filter Age", "", -1, 1, 0, 1, 0, 0, 2 },
	{ "Upper stretch", "", 0, 1, 0, 1, 0, 0, 2 },
	{ "Lower stretch", "", 0, 1, 0, 1, 0, 0, 2 },
	{ "Warmth", "", 0, 1, 0, 1, 0, 0, 2 },
	{ "Shape", "", -1, 1, 0, 1, 0, 0, 2 },
	{ "RandomFM", "", 0, 1, .32, 1, 0, 0, 2 },
	{ "Click On", "", 0, 10, 3.8, 1, 0, 0, 1 },
	{ "Click Off", "", 0, 1, .096, 2, 0, 0, 3 },
	{ "Click Min", "ms", 0, 20, 13.4, 1, 0, 0, 1 },
	{ "Click Max", "ms", 0, 20, 20, 1, 0, 0, 1 },
	{ "Click Color", "Hz", 300, 6000, 1800, 1.6, 0, 0, 0 },
	{ "Pedal Click", "", 0, 10, 0, 1, 0, 0, 2 },
	{ "Velo to Click", "", 0, 1, 1, 1, 0, 0, 2 },
	{ "Tune", "c", -50, 50, 0, 1, 100, 0, 0 },
	{ "Expression", "", 0, 1, 1, 1, 0, 0, 3 },
	{ "Volume", "dB", -40, 6, -5, .6, 0, 0, 1 },
	{ "Lower Volume", "dB", -12, 12, 0, 1, 0, 0, 1 },
	{ "Pedal Volume", "dB", -12, 12, 0, 1, 0, 0, 1 },
	{ "Pitchbend Up", "", 0, 12, 2, 1, 12, 0, 0 },
	{ "Keyboard Mode", "", 0, 1, 0, 1, 1, "Single|Split", 0 },
	{ "Split Point Pd/LM", "", 24, 72, 36, 1, 48, 0, 0, key_name },
	{ "Split Point LM/UM", "", 24, 96, 60, 1, 72, 0, 0, key_name },
	{ "Transpose UM", "", -2, 2, 0, 1, 4, octs, 0 },
	{ "Transpose LM", "", -2, 2, 1, 1, 4, octs, 0 },
	{ "Transpose Pedal", "", -2, 2, 0, 1, 4, octs, 0 },
	{ "Window: Page", "", 0, 4, 0, 1, 4, "Main|Rotor Cabinet|Options|Effects|Expert", 0 },
};

static const int W = 770, H = 500;

About const&
about ()
{
	static const About a = { "Vintage B3", "0.1.0", { 0x4F4C4233, 0x4F520001, 0x91D4C6E7, 0x2A5BF083 }, params, n_controls, W, H, 1 };
	return a;
}

class B3Sound : public Sound
{
public:
	B3Sound (double rate) : _e (rate) {}
	void   set_params (double const* p) { _e.set_params (p); }
	void   note_on (int k, double v) { _e.note_on (k, v); }
	void   note_off (int k) { _e.note_off (k); }
	void   bend (double v) { _e.bend (v); }
	void   wheel (double v) { _e.wheel (v); }
	void   pedal (bool y) { _e.pedal (y); }
	void   silence () { _e.silence (); }
	void   run (float* l, float* r, uint32_t n) { _e.run (l, r, n); }
	double light (int i) const { return i ? 0 : _e.turn (); }

private:
	B3::Engine _e;
};

std::unique_ptr<Sound>
make_sound (double rate)
{
	return std::unique_ptr<Sound> (new B3Sound (rate));
}

/* ---- the window ---- */

static char const* const feet[] = { "16'", "5\xE2\x85\x93'", "8'", "4'", "2\xE2\x85\x94'", "2'", "1\xE2\x85\x97'", "1\xE2\x85\x93'", "1'" };

static std::vector<Item> const&
items ()
{
	static const std::vector<Item> l = [] {
		std::vector<Item>        v;
		static char const* const tabs[] = { "MAIN", "ROTOR CABINET", "OPTIONS", "EFFECTS", "EXPERT" };
		for (int i = 0; i < 5; ++i) {
			v.push_back ({ Item::Tab, 197. + 76 * i, 16, 72, 32, Page, tabs[i], -1, (double) i });
		}
		const double r = 28;
		/* main */
		for (int i = 0; i < 9; ++i) {
			v.push_back ({ Item::Rise, 93.5 + 27 * i, 122, 24, 136, B3::Upper + i, feet[i], 0 });
			v.push_back ({ Item::Rise, 435. + 27 * i, 122, 24, 136, B3::Lower + i, feet[i], 0 });
		}
		v.push_back ({ Item::Rise, 359, 122, 24, 136, B3::Pedals, "16'", 0 });
		v.push_back ({ Item::Rise, 386, 122, 24, 136, B3::Pedals + 1, "8'", 0 });
		static const struct { double x; int p; char const* w; } keys[] = { { 55, B3::VibUpper, "UPPER" }, { 129, B3::VibLower, "LOWER" }, { 452, B3::Perc, "PERCUSSION" }, { 526, B3::PercSoft, "VOLUME" }, { 600, B3::PercFast, "TIME" }, { 674, B3::PercThird, "HARMONIC" } };
		for (auto const& k : keys) {
			v.push_back ({ Item::Rocker, k.x, 341, 38, 78, k.p, k.w, 0 });
		}
		v.push_back ({ Item::Dial, 239, 388, r, 0, B3::VibType, "TYPE", 0 });
		v.push_back ({ Item::Dial, 349, 388, r, 0, B3::DistDrive, "DRIVE", 0 });
		v.push_back ({ Item::Pick, 590, 466, 60, 17, B3::Split, "", 0 });
		v.push_back ({ Item::Pick, 656, 466, 38, 17, B3::SplitPedal, "", 0 });
		v.push_back ({ Item::Pick, 700, 466, 38, 17, B3::SplitLower, "", 0 });
		/* rotor */
		v.push_back ({ Item::Rocker, 41, 93, 38, 78, B3::Rotor, "", 1 });
		v.push_back ({ Item::Dial, 178, 130, r, 0, B3::HornWidth, "HORN", 1 });
		v.push_back ({ Item::Dial, 288, 130, r, 0, B3::DrumWidth, "DRUM", 1 });
		v.push_back ({ Item::Dial, 399, 130, r, 0, B3::Balance, "BALANCE", 1 });
		v.push_back ({ Item::Dial, 77, 264, r, 0, B3::RotorHaste, "ACCELERATION", 1 });
		v.push_back ({ Item::Dial, 180, 264, r, 0, B3::RotorFast, "MAX RATE", 1 });
		v.push_back ({ Item::Pick, 288, 288, 108, 17, B3::RotorBy, "SPEED CONTROL", 1 });
		for (int i = 0; i < 2; ++i) { /* the lever is on two pages */
			v.push_back ({ Item::Tab, 38, 466, 40, 17, B3::RotorSpeed, "SLOW", i, 0 });
			v.push_back ({ Item::Tab, 82, 466, 46, 17, B3::RotorSpeed, "BRAKE", i, 1 });
			v.push_back ({ Item::Tab, 132, 466, 40, 17, B3::RotorSpeed, "FAST", i, 2 });
		}
		/* options */
		static const struct { double x, y; int p; char const* w; } knobs[] = {
			{ 82, 134, B3::Tune, "TUNE" }, { 177, 134, B3::Volume, "VOLUME" }, { 272, 134, B3::Expression, "EXPRESSION" },
			{ 405, 134, B3::ClickOn, "KEY ON" }, { 500, 134, B3::ClickOff, "KEY OFF" }, { 595, 134, B3::PedalClick, "PEDAL" }, { 690, 134, B3::ClickVelocity, "VELOCITY" },
			{ 232, 272, B3::PercTimeSlow, "SLOW" }, { 324, 272, B3::PercTimeFast, "FAST" }, { 416, 272, B3::PercLevelSoft, "LOW" }, { 508, 272, B3::PercLevelNormal, "HIGH" }, { 599, 272, B3::PercUpper, "UPPER LEVEL" }, { 690, 272, B3::PercVelocity, "VELOCITY" },
			{ 82, 404, B3::VibRate, "RATE" }, { 177, 404, B3::VibDepth, "DEPTH" }
		};
		for (auto const& k : knobs) {
			v.push_back ({ Item::Dial, k.x, k.y, r, 0, k.p, k.w, 2 });
		}
		v.push_back ({ Item::Pick, 48, 262, 62, 18, B3::PercMode, "MODE", 2 });
		v.push_back ({ Item::Pick, 122, 262, 62, 18, B3::PercAlways, "ON PRESET", 2 });
		v.push_back ({ Item::Pick, 392, 400, 70, 18, B3::TransUpper, "UPPER", 2 });
		v.push_back ({ Item::Pick, 502, 400, 70, 18, B3::TransLower, "LOWER", 2 });
		v.push_back ({ Item::Pick, 612, 400, 70, 18, B3::TransPedal, "PEDALS", 2 });
		/* effects */
		v.push_back ({ Item::Rocker, 52, 95, 38, 78, B3::FxOn, "", 3 });
		v.push_back ({ Item::Rocker, 157, 95, 38, 78, B3::PedalFx, "", 3 });
		v.push_back ({ Item::Rocker, 262, 95, 38, 78, B3::RevOn, "", 3 });
		v.push_back ({ Item::Pick, 338, 104, 56, 17, B3::RevPost, "", 3 });
		v.push_back ({ Item::Pick, 326, 158, 84, 17, B3::RevMode, "TYPE", 3 });
		v.push_back ({ Item::Dial, 491, 128, r, 0, B3::RevLevel, "LEVEL", 3 });
		v.push_back ({ Item::Rocker, 53, 243, 38, 78, B3::EqOn, "", 3 });
		v.push_back ({ Item::Dial, 167, 276, r, 0, B3::EqLevel, "OUTPUT LEVEL", 3 });
		v.push_back ({ Item::Dial, 73, 388, r, 0, B3::EqLow, "LOW", 3 });
		v.push_back ({ Item::Dial, 167, 388, r, 0, B3::EqMid, "MID", 3 });
		v.push_back ({ Item::Dial, 262, 388, r, 0, B3::EqHigh, "HIGH", 3 });
		v.push_back ({ Item::Rocker, 358, 243, 38, 78, B3::WahOn, "", 3 });
		v.push_back ({ Item::Number, 422, 258, 84, 17, B3::WahPedal, "PEDAL", 3 });
		v.push_back ({ Item::Pick, 422, 304, 84, 17, B3::WahMode, "TYPE", 3 });
		v.push_back ({ Item::Dial, 377, 388, r, 0, B3::WahRange, "RANGE", 3 });
		v.push_back ({ Item::Dial, 470, 388, r, 0, B3::WahBite, "BITE", 3 });
		v.push_back ({ Item::Rocker, 565, 243, 38, 78, B3::DistOn, "", 3 });
		v.push_back ({ Item::Pick, 628, 304, 92, 17, B3::DistType, "TYPE", 3 });
		v.push_back ({ Item::Dial, 585, 388, r, 0, B3::DistTone, "TONE", 3 });
		v.push_back ({ Item::Dial, 677, 388, r, 0, B3::DistDrive, "DRIVE", 3 });
		/* expert */
		static const struct { int c, n, p; char const* w; } rails[] = {
			{ 0, 0, B3::StretchUp, "UPPER" }, { 0, 1, B3::StretchLow, "LOWER" }, { 0, 2, B3::Warmth, "WARMTH" }, { 0, 3, B3::BendUp, "PITCHBEND UP" },
			{ 1, 0, B3::UpSustain, "UPPER" }, { 1, 1, B3::LowSustain, "LOWER" }, { 1, 2, B3::PedSustain, "PEDALS" },
			{ 2, 0, B3::ClickMin, "CLICK MINIMUM" }, { 2, 1, B3::ClickMax, "CLICK MAXIMUM" }, { 2, 2, B3::ClickColor, "CLICK COLOR" }, { 2, 3, B3::Age, "FILTER AGE" }, { 2, 4, B3::Leak, "LEAKAGE" }, { 2, 5, B3::Crosstalk, "CROSSTALK" }, { 2, 6, B3::RandomFm, "RANDOM FM" },
			{ 3, 0, B3::Tonal, "TONAL" }, { 3, 1, B3::LowerVolume, "LOWER VOLUME" }, { 3, 2, B3::PedalVolume, "PEDALS VOLUME" }, { 3, 3, B3::Shape, "SHAPE" }, { 3, 4, B3::BassFilter, "BASS FILTER" }
		};
		for (auto const& k : rails) {
			v.push_back ({ Item::Across, 28 + 187. * k.c, 118 + 45. * k.n, 154, 14, k.p, k.w, 4 });
		}
		return v;
	}();
	return l;
}

std::vector<Spot> spots () { return Gear::spots_of (items ()); }

void
paint (Canvas& c, Look const& l)
{
	static const Picture     body = Gear::wood (W, H, 0xa4522aff, 0x6e2c14ff, 9), dark = Gear::sheet (W, H, 0x343230ff, 0x1c1b1aff, 9, true, 4);
	static const Gear::Style style = { "Georgia", 0x9a8448ff, 0xffffffff, 0xe8d898ff, 9, Gear::Style::Ribbed, 0xe8d898ff, true, false };
	static const Color       gold = 0x9a8448ff;
	double const*            v    = l.values;
	const int                page = (int) (v[Page] + .5);
	c.picture (body, 0, 0, W, H);
	const auto title = [&] (char const* s, double x0, double x1, double y) {
		const double m = (x0 + x1) / 2, w = 4.6 * std::string (s).size ();
		c.line (x0, y, m - w, y, gold & 0xffffffb0, 1);
		c.line (m + w, y, x1, y, gold & 0xffffffb0, 1);
		c.text (s, m, y, 11.5, 0xb49a54ff, Center, style.face, false, true);
	};
	const auto well = [&] (double x, double y, double w, double h) {
		c.part (dark, x / W, y / H, w / W, h / H, W, H);
		c.frame (x, y, w, h, 0x00000090, 2);
	};
	if (page == 0) {
		well (10, 120, W - 20, 332);
		for (int i = 0; i < 2; ++i) { /* the slots of the cabinet, where the horn is seen turning */
			c.rect (246, 70 + 17 * i, 276, 7, 0x0c0808ff, 3);
			const double a = 2 * M_PI * l.lights[0];
			c.rect (384 + 60 * sin (a) - 24, 70 + 17 * i, 48, 7, cos (a) > 0 ? 0x5c6870ff : 0x30383cff, 3);
		}
		title ("UPPER", 93, 332, 290);
		title ("PEDALS", 350, 420, 290);
		title ("LOWER", 435, 674, 290);
		c.frame (24, 306, W - 48, 138, 0x565450ff, 1.4, 2);
		title ("VIBRATO/CHORUS", 48, 284, 325);
		title ("DISTORTION", 300, 398, 325);
		title ("PERCUSSION", 446, 718, 325);
		static char const* const types[] = { "C0", "V1", "C1", "V2", "C2", "V3", "C3" };
		for (int i = 0; i < 7; ++i) {
			const double a = (-140 + 280 * i / 6.) * M_PI / 180;
			c.text (types[i], 239 + 42 * sin (a), 387 - 42 * cos (a), 8.5, gold, Center, style.face);
		}
		c.text ("SPLIT", 566, 474, 9, 0xe0c890ff, Center, style.face, false, true);
	} else {
		well (10, 60, W - 20, 392);
	}
	switch (page) {
		case 1: {
			title ("CABINET", 24, 96, 78);
			title ("MIC PROCESSING", 138, 434, 80);
			title ("MOTOR", 36, 434, 215);
			c.rect (454, 68, 284, 366, 0x080706ff, 5);
			c.rect (522, 160, 150, 214, 0x4a2012ff, 3);
			c.rect (516, 150, 162, 14, 0x7c3c20ff, 3);
			c.rect (516, 366, 162, 14, 0x5c2814ff, 3);
			for (int i = 0; i < 4; ++i) {
				c.rect (540, 178 + 7 * i, 114, 3, 0x180c08ff, 1);
				c.rect (540, 334 + 7 * i, 114, 3, 0x180c08ff, 1);
			}
			const double a = 2 * M_PI * l.lights[0];
			c.circle (597, 262, 40, 0x180c08ff); /* the horn from above */
			c.line (597 - 30 * sin (a), 262 + 30 * cos (a), 597 + 30 * sin (a), 262 - 30 * cos (a), 0x9c9890ff, 9);
			c.circle (597 + 30 * sin (a), 262 - 30 * cos (a), 9, 0xe0dcd0ff);
			c.text ("REAL CABINET", 597, 90, 11, 0xe8d898ff, Center, style.face);
			break;
		}
		case 2:
			title ("MASTER", 44, 312, 80);
			title ("CLICK", 368, 728, 80);
			title ("PERCUSSION", 44, 728, 217);
			title ("SCAN VIBRATO/CHORUS", 44, 224, 355);
			title ("TRANSPOSE", 368, 728, 355);
			break;
		case 3:
			title ("MASTER", 40, 102, 80);
			title ("PEDAL", 146, 206, 80);
			title ("REVERB", 256, 526, 80);
			for (auto const& b : { std::pair<double, double> (20, 308), std::pair<double, double> (332, 200), std::pair<double, double> (536, 214) }) {
				c.frame (b.first, 206, b.second, 240, 0x565450ff, 1.2, 2);
			}
			title ("EQUALIZER", 34, 314, 226);
			title ("WAH WAH", 344, 520, 226);
			title ("DISTORTION", 548, 738, 226);
			break;
		case 4:
			title ("PITCH", 22, 190, 82);
			title ("SUSTAIN", 209, 377, 82);
			title ("CONDITION", 396, 564, 82);
			title ("ORGAN MODEL", 583, 751, 82);
			for (int i = 1; i < 4; ++i) {
				c.line (12 + 187 * i, 64, 12 + 187 * i, 448, 0x00000080, 1.5);
			}
			break;
	}
	Gear::paint_items (c, style, items (), l, [&] (Item const& i, double u) {
		if (i.kind == Item::Tab && i.param == Page) {
			const bool it = fabs (v[Page] - i.worth) < .5;
			c.rect (i.x - 2, i.y - 2, i.w + 4, i.h + 4, 0x0c0808ff, 3);
			c.rect (i.x, i.y, i.w, i.h, it ? 0x1c1210ff : 0x4c3632ff, 3);
			c.rect (i.x, i.y, i.w, i.h * .45, it ? 0x1c1210ff : 0x58403cff, 3);
			const std::string s = i.word;
			const size_t      k = s.find (' ');
			c.text (s.substr (0, k), i.x + i.w / 2, i.y + i.h / 2 - (k == std::string::npos ? .5 : 6), 9.5, 0xc4b4a8ff, Center, "Segoe UI");
			if (k != std::string::npos) {
				c.text (s.substr (k + 1), i.x + i.w / 2, i.y + i.h / 2 + 5, 9.5, 0xc4b4a8ff, Center, "Segoe UI");
			}
			return true;
		}
		if (i.kind == Item::Rise) { /* a drawbar comes out towards who plays */
			const int    d = (int) lrint (v[i.param]), pitch = i.param >= B3::Pedals ? 2 * (i.param - B3::Pedals) : i.param % 9;
			const double y = 122 + 13.2 * d;
			const bool   brown = pitch < 2, black = pitch == 4 || pitch == 6 || pitch == 7;
			const bool   foot = i.param >= B3::Pedals;
			c.rect (i.x + 4, 121, 16, 13.2 * d + 4, 0x0c0c0cff);
			for (int k = 0; k < d; ++k) {
				c.text (std::to_string (d - k), i.x + 12, 129 + 13.2 * (d - 1 - (d - 1 - k)), 10.5, 0xe4e0d8ff, Center, "Segoe UI", false, true);
			}
			const Color a = (brown && !foot) || foot ? 0x4a342eff : black ? 0x26201eff : 0xe8e2c8ff, b = (brown && !foot) || foot ? 0x30201cff : black ? 0x100e0eff : 0xb8b08cff;
			c.rect (i.x + 1, y, 22, 44, 0x00000090, 2);
			c.rect (i.x, y - 1, 24, 30, a, 2);
			c.rect (i.x, y + 27, 24, 17, b, 2);
			c.rect (i.x, y + 27, 24, 2, 0xffffff30);
			c.text (i.word, i.x + 12, y + 35, 8, brown || black || foot ? 0xc8bcb0ff : 0x3c342cff, Center, "Segoe UI");
			(void) u;
			return true;
		}
		return false;
	});
}

} // namespace OL
