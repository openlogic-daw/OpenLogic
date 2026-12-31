/*
 * OpenLogic - EVOC 20 PolySynth: its controls and its window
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

int const Gear::page_param = -1;

static char const* const yes    = "Off|On";
static char const* const waves  = "Sawtooth|Square|Pulse|Digiwave 1|Digiwave 2|Digiwave 3|Digiwave 4|Digiwave 5|Digiwave 6|Digiwave 7|Digiwave 8|Digiwave 9|Digiwave 10|Digiwave 11|Digiwave 12|Digiwave 13|Digiwave 14|Digiwave 15|Digiwave 16|Digiwave 17|Digiwave 18|Digiwave 19|Digiwave 20|Digiwave 21|Digiwave 22|Digiwave 23|Digiwave 24";
static char const* const shapes = "Triangle|Saw Down|Saw Up|Pulse Up|Pulse|Random";
static char const* const notes  = "32 Bars|16 Bars|8 Bars|4 Bars|2 Bars|1/1|1/2|1/4|1/4 T|1/8|1/8 T|1/16|1/16 T|1/32";

static Param const params[EV::n_params] = {
	{ "Mode", "", 0, 2, 0, 1, 2, "poly|mono|legato", 0 }, { "Voices", "", 1, 16, 16, 1, 15, 0, 0 }, { "Unison", "", 0, 1, 0, 1, 1, yes, 0 },
	{ "Oscillator Mode", "", 0, 1, 0, 1, 1, "FM|Dual", 0 }, { "Octave", "", 0, 2, 0, 1, 2, "16'|8'|4'", 0 }, { "Wave 1", "", 0, 26, 1, 1, 26, waves, 0 }, { "Wave 2", "", 0, 26, 12, 1, 26, waves, 0 },
	{ "FM Int", "", 0, 1, .15, 1, 0, 0, 2 }, { "Ratio c", "", 0, 32, 1, 1, 32, 0, 0 }, { "Ratio f", "", -.5, .5, 0, 1, 0, 0, 3 }, { "Wave 2 Semi", "s", -24, 24, 0, 1, 48, 0, 0 }, { "Wave 2 Detune", "c", -50, 50, 4, 1, 100, 0, 0 }, { "Balance", "", 0, 1, .5, 1, 0, 0, 2 },
	{ "Noise Level", "", 0, 1, 0, 1, 0, 0, 2 }, { "Noise Color", "", 0, 1, 0, 1, 0, 0, 2 }, { "Cutoff", "", 0, 1, .9, 1, 0, 0, 2 }, { "Resonance", "", 0, 1, 0, 1, 0, 0, 2 },
	{ "Attack", "ms", 0, 5000, 900, 3, 0, 0, 0 }, { "Release", "ms", 0, 5000, 900, 3, 0, 0, 0 }, { "Tune", "c", -50, 50, 0, 1, 100, 0, 0 }, { "Analog", "", 0, 1, 0, 1, 0, 0, 2 }, { "Glide", "ms", 0, 5000, 0, 3, 0, 0, 0 }, { "Bend Range", "", 0, 12, 5, 1, 12, 0, 0 },
	{ "Analysis Input", "", 0, 1, 1, 1, 1, "Synthesizer|Side Chain", 0 }, { "Analysis Attack", "ms", 0, 500, 3, 3, 0, 0, 1 }, { "Analysis Release", "ms", 1, 2000, 40, 3, 0, 0, 0 }, { "Freeze", "", 0, 1, 0, 1, 1, yes, 0 }, { "Bands", "", 5, 20, 10, 1, 15, 0, 0 },
	{ "Low Frequency", "Hz", 60, 1000, 80, 2.5, 0, 0, 0 }, { "High Frequency", "Hz", 1200, 14000, 8000, 1.6, 0, 0, 0 }, { "Lowest", "", 0, 1, 0, 1, 1, "Bandpass|Highpass", 0 }, { "Highest", "", 0, 1, 0, 1, 1, "Bandpass|Lowpass", 0 },
	{ "Formant Stretch", "", .5, 2, 1, 1.585, 0, 0, 2 }, { "Formant Shift", "", -1, 1, 0, 1, 0, 0, 2 }, { "Band Resonance", "", 0, 1, .5, 1, 0, 0, 2 },
	{ "Pitch LFO Wave", "", 0, 5, 0, 1, 5, shapes, 0 }, { "Pitch LFO Sync", "", 0, 1, 1, 1, 1, yes, 0 }, { "Pitch LFO Rate", "Hz", .02, 30, 5, 4, 0, 0, 2 }, { "Pitch LFO Rate (Sync)", "", 0, 13, 0, 1, 13, notes, 0 }, { "Pitch LFO Int via Whl", "", 0, 1, 0, 1, 0, 0, 2 },
	{ "Shift LFO Wave", "", 0, 5, 0, 1, 5, shapes, 0 }, { "Shift LFO Sync", "", 0, 1, 0, 1, 1, yes, 0 }, { "Shift LFO Rate", "Hz", .02, 30, .99, 4, 0, 0, 2 }, { "Shift LFO Rate (Sync)", "", 0, 13, 7, 1, 13, notes, 0 }, { "Shift LFO Intensity", "", 0, 1, 0, 1, 0, 0, 2 },
	{ "Sensitivity", "", 0, 1, .85, 1, 0, 0, 2 }, { "U/V Mode", "", 0, 3, 0, 1, 3, "OFF|Noise|N + Syn|Blend", 0 }, { "U/V Level", "", 0, 1, .3, 1, 0, 0, 2 },
	{ "Signal", "", 0, 2, 1, 1, 2, "Voc|Syn|Ana", 0 }, { "Ensemble", "", 0, 2, 2, 1, 2, "off|I|II", 0 }, { "Level", "dB", -60, 12, 0, .5, 0, 0, 1 }, { "Stereo Width", "", 0, 1, .8, 1, 0, 0, 2 },
};

static const int W = 632, H = 262;

About const&
about ()
{
	static const About a = { "EVOC 20 PolySynth", "0.1.0", { 0x4F4C4556, 0x50530001, 0xD31F86AB, 0x74E9520C }, params, EV::n_params, W, H, 1.33, false, "Instrument|Synth", true };
	return a;
}

class EvSound : public Sound
{
public:
	EvSound (double rate) : _e (rate) {}
	void   set_params (double const* p) { _e.set_params (p); }
	void   note_on (int k, double v) { _e.note_on (k, v); }
	void   note_off (int k) { _e.note_off (k); }
	void   bend (double v) { _e.bend (v); }
	void   wheel (double v) { _e.wheel (v); }
	void   pedal (bool y) { _e.pedal (y); }
	void   tempo (double v) { _e.tempo (v); }
	void   hear (float const* l, float const* r) { _e.hear (l, r); }
	void   silence () { _e.silence (); }
	void   run (float* l, float* r, uint32_t n) { _e.run (l, r, n); }
	double light (int i) const { return _e.light (i); }

private:
	EV::Engine _e;
};

std::unique_ptr<Sound>
make_sound (double rate)
{
	return std::unique_ptr<Sound> (new EvSound (rate));
}

static bool is_fm (double const* v) { return v[EV::OscMode] < .5; }
static bool is_dual (double const* v) { return v[EV::OscMode] > .5; }
static bool pf (double const* v) { return v[EV::PitchSync] < .5; }
static bool ps (double const* v) { return v[EV::PitchSync] > .5; }
static bool sf (double const* v) { return v[EV::ShiftSync] < .5; }
static bool ss (double const* v) { return v[EV::ShiftSync] > .5; }

static std::vector<Item> const&
items ()
{
	static const std::vector<Item> l = [] {
		using namespace EV;
		std::vector<Item> v = {
			{ Item::Tab, 19, 17, 28, 13, Mode, "poly", -1, 0 }, { Item::Tab, 19, 35, 28, 13, Mode, "mono", -1, 1 }, { Item::Tab, 19, 53, 28, 13, Mode, "legato", -1, 2 },
			{ Item::Number, 55, 27, 18, 12, Voices, "Voices" }, { Item::Lamp, 64, 56, 6, 0, Unison, "unison" },
			{ Item::Dial, 115, 33, 17, 0, SideAttack, "Attack" }, { Item::Dial, 181, 33, 17, 0, SideRelease, "Release" }, { Item::Lamp, 224, 31, 7, 0, Freeze, "Freeze" }, { Item::Number, 219, 81, 22, 12, Bands, "" },
			{ Item::Pick, 16, 88, 34, 12, OscMode, "" }, { Item::Pick, 17, 102, 72, 11, Wave1, "" }, { Item::Tab, 17, 115, 22, 10, Octave, "16'", -1, 0 }, { Item::Tab, 40, 115, 18, 10, Octave, "8'", -1, 1 }, { Item::Tab, 59, 115, 18, 10, Octave, "4'", -1, 2 },
			{ Item::Number, 54, 128, 35, 11, FmInt, "", -1, 0, is_fm }, { Item::Number, 54, 142, 35, 11, RatioC, "", -1, 0, is_fm }, { Item::Number, 54, 156, 35, 11, RatioF, "", -1, 0, is_fm },
			{ Item::Number, 54, 128, 35, 11, Semi, "", -1, 0, is_dual }, { Item::Number, 54, 142, 35, 11, Cents, "", -1, 0, is_dual }, { Item::Number, 54, 156, 35, 11, Balance, "", -1, 0, is_dual }, { Item::Pick, 17, 171, 72, 11, Wave2, "", -1, 0, is_dual },
			{ Item::Dial, 115, 110, 17, 0, NoiseLevel, "Level" }, { Item::Dial, 115, 168, 17, 0, NoiseColor, "Color" }, { Item::Dial, 174, 110, 17, 0, Cutoff, "Cutoff" }, { Item::Dial, 174, 168, 17, 0, Resonance, "Resonance" },
			{ Item::Rise, 202, 118, 13, 60, Attack, "A" }, { Item::Rise, 230, 118, 13, 60, Release, "R" },
			{ Item::Number, 14, 211, 28, 12, Tune, "Tune" }, { Item::Dial, 73, 214, 13, 0, Analog, "Analog" }, { Item::Dial, 123, 214, 13, 0, Glide, "Glide" }, { Item::Number, 156, 211, 24, 12, BendRange, "Bend Range" },
			{ Item::Across, 290, 25, 78, 12, LowHz, "" }, { Item::Across, 372, 25, 78, 12, HighHz, "" }, { Item::Tab, 250, 80, 22, 13, Lowest, "", -1, 1 }, { Item::Tab, 460, 80, 22, 13, Highest, "", -1, 1 },
			{ Item::Dial, 301, 160, 17, 0, Stretch, "Formant Stretch" }, { Item::Dial, 366, 160, 17, 0, Shift, "Formant Shift" }, { Item::Dial, 431, 160, 17, 0, BandReso, "Resonance" },
			{ Item::Across, 234, 226, 58, 10, PitchInt, "" }, { Item::Dial, 323, 223, 16, 0, PitchRate, "", -1, 0, pf }, { Item::Dial, 323, 223, 16, 0, PitchNote, "", -1, 0, ps }, { Item::Lamp, 296, 206, 4, 0, PitchSync, "" },
			{ Item::Across, 444, 226, 58, 10, ShiftInt, "" }, { Item::Dial, 409, 223, 16, 0, ShiftRate, "", -1, 0, sf }, { Item::Dial, 409, 223, 16, 0, ShiftNote, "", -1, 0, ss }, { Item::Lamp, 436, 206, 4, 0, ShiftSync, "" },
			{ Item::Dial, 516, 40, 17, 0, Sensitivity, "Sensitivity" }, { Item::Pick, 492, 103, 50, 12, UvMode, "Mode" }, { Item::Dial, 516, 172, 17, 0, UvLevel, "Level" },
			{ Item::Pick, 558, 14, 50, 12, Signal, "" }, { Item::Tab, 559, 87, 18, 11, Ensemble, "off", -1, 0 }, { Item::Tab, 559, 101, 18, 11, Ensemble, "I", -1, 1 }, { Item::Tab, 559, 115, 18, 11, Ensemble, "II", -1, 2 },
			{ Item::Rise, 592, 78, 13, 82, Level, "Level" }, { Item::Dial, 583, 203, 19, 0, Width, "Stereo Width" }, { Item::Pick, 552, 43, 64, 11, Input, "" },
		};
		for (int i = 0; i < 6; ++i) {
			v.push_back ({ Item::Tab, 350, 197. + 10.2 * i, 9, 9, PitchWave, "", -1, (double) i });
			v.push_back ({ Item::Tab, 373, 197. + 10.2 * i, 9, 9, ShiftWave, "", -1, (double) i });
		}
		return v;
	}();
	return l;
}

std::vector<Spot>
spots ()
{
	std::vector<Spot> l = Gear::spots_of (items ());
	for (auto& s : l) {
		if (s.param == EV::Lowest || s.param == EV::Highest) {
			s.then = Gear::other;
		}
	}
	return l;
}

void
paint (Canvas& c, Look const& l)
{
	using namespace EV;
	static const Color   ink = 0x10181cff, lit = 0x3cff4cff, blue = 0x30d8f0ff, yellow = 0xf0f000ff;
	static const Picture body = [] {
		Picture p;
		p.w = W * 2;
		p.h = H * 2;
		p.bgra.resize (p.w * p.h);
		for (int y = 0; y < p.h; ++y) {
			for (int x = 0; x < p.w; ++x) {
				const double X = x / 2., Y = y / 2., n = 9 * (Gear::cloud (X * 1.4, Y * 1.4, 5) - Gear::cloud (X * 1.4 + .8, Y * 1.4 + .8, 5));
				const double a = hypot ((X - 367) / 122., (Y - 82) / 78.), in = std::max (0., std::min (1., (1 - a) * 26)), edge = exp (-pow ((a - 1) * 34, 2)), t = 1 - Y / 900;
				const double b = hypot ((X - 366) / 148., (Y - 262) / 70.), lo = std::max (0., std::min (1., (1 - b) * 30));
				double       g = 1 - .3 * in - .35 * lo - .3 * edge;
				p.bgra[y * p.w + x] = Gear::pixel (112 * t * g + n, 134 * t * g + n, 148 * t * g + n);
			}
		}
		return p;
	}();
	static const Gear::Style style = { "Segoe UI", ink, 0xffffffff, lit, 7.8, Gear::Style::Grey, lit, false, false };
	double const*            v = l.values;
	c.picture (body, 0, 0, W, H);
	c.frame (8, 6, 612, 238, 0x20303880, 1.2, 7);
	const auto word = [&] (std::string const& s, double x, double y, double size, Color k = 0x10181cff, Align at = Center, bool bold = false) { c.text (s, x, y, size, k, at, style.face, false, bold); };
	word ("Sidechain Analysis in", 148, 76, 8.5, ink, Center, true);
	word ("Bands", 230, 74, 8);
	c.rect (14, 86, 78, 100, 0x04161eff, 4); /* the oscillator */
	const bool dual = v[OscMode] > .5;
	word (dual ? "Semi" : "FM Int", 51, 133.5, 8, blue, Right);
	word (dual ? "Detune" : "Ratio c", 51, 147.5, 8, blue, Right);
	word (dual ? "Balance" : "Ratio f", 51, 161.5, 8, blue, Right);
	word ("Noise", 143, 143, 8.5, 0x103848ff, Center, true);
	c.rect (277, 44, 180, 82, 0x000000ff, 7); /* the bands */
	const int    n = (int) (v[Bands] + .5);
	const double x0 = 283, wide = 168;
	const auto   at = [&] (double hz) { return x0 + wide * log (hz / 60) / log (14000 / 60.); };
	const double a = at (v[LowHz]), b = at (v[HighHz]);
	c.rect (283, 84, wide, 36, 0x087818ff);
	c.rect (283, 84, wide, 10, 0x10a428ff);
	for (int i = 0; i < n; ++i) {
		const double x = a + (b - a) * (i + .5) / n, e = l.lights[std::min (7, i * 8 / n)], mid = .5 * (a + b), o = mid + (x - mid) * v[Stretch] + v[Shift] * (b - a) * .5;
		c.line (x, 56, x, 118, 0xb0a01cff, 1);
		c.rect (x - 2, 84 - 26 * e, 4, 26 * e, blue & 0xffffffa0);
		if (o > x0 && o < x0 + wide) {
			c.line (o, 88, o, 118, yellow, 1.2);
		}
	}
	word (params[LowHz].text (v[LowHz]), 296, 51, 8.5, blue, Left);
	word (params[HighHz].text (v[HighHz]), 440, 51, 8.5, blue, Right);
	word ("lowest", 261, 99, 8);
	word ("highest", 471, 99, 8);
	word ("Pitch LFO", 264, 210, 9.5, 0xe4ecf0ff, Center, true);
	word ("Int via Whl", 263, 241, 8, 0xe4ecf0ff);
	word ("Shift LFO", 486, 210, 9.5, 0xe4ecf0ff, Center, true);
	word ("Intensity", 473, 241, 8, 0xe4ecf0ff);
	word (params[v[PitchSync] > .5 ? PitchNote : PitchRate].text (v[v[PitchSync] > .5 ? PitchNote : PitchRate]), 323, 251, 8.5, yellow);
	word (params[v[ShiftSync] > .5 ? ShiftNote : ShiftRate].text (v[v[ShiftSync] > .5 ? ShiftNote : ShiftRate]), 409, 251, 8.5, yellow);
	static char const* const signs[] = { "\xE2\x88\xA7", "\xE2\x97\xBA", "\xE2\x97\xBF", "\xE2\x8A\x93", "\xE2\x8E\x8D", "?" };
	for (int i = 0; i < 6; ++i) {
		c.text (signs[i], 366, 201.5 + 10.2 * i, 8, 0xe4ecf0ff, Center, "Segoe UI Symbol");
	}
	word ("U/V Detection", 512, 136, 8.5, ink, Center, true);
	word ("Signal", 583, 32, 8);
	word ("Ensemble", 568, 134, 8);
	c.line (547, 10, 547, 240, 0x20303880, 1);
	word ("EVOC 20", 30, 247, 1, 0x00000000);

	Gear::paint_items (c, style, items (), l, [&] (Item const& i, double u) {
		if (i.kind == Item::Lamp) {
			const bool on = v[i.param] > .5;
			c.circle (i.x, i.y, i.w, 0x303c44ff);
			c.circle (i.x, i.y, i.w * .7, on ? lit : 0x98a4a8ff);
			word (i.param == PitchSync || i.param == ShiftSync ? "sync" : i.word, i.x, i.y + (i.w > 5 ? i.w + 6 : 9), 7.5, i.w > 5 ? ink : 0xe4ecf0ff);
			return true;
		}
		if (i.kind == Item::Tab && (i.param == PitchWave || i.param == ShiftWave)) {
			c.circle (i.x + 4.5, i.y + 4.5, 3, 0x101820ff);
			c.circle (i.x + 4.5, i.y + 4.5, 2, fabs (v[i.param] - i.worth) < .5 ? yellow : 0x50606aff);
			return true;
		}
		if (i.param == Lowest || i.param == Highest) {
			const bool on = v[i.param] > .5;
			const double x = i.x, y = i.y + i.h - 3, z = i.w;
			c.rect (i.x, i.y, i.w, i.h, 0x000000ff, 2);
			const bool low = i.param == Lowest;
			on && low ? c.line (x + 3, y - 6, x + 10, y - 6, lit, 1.2) : c.line (x + 3, y, x + 7, y - 6, lit, 1.2);
			c.line (x + 7, y - 6, x + z - 7, y - 6, lit, 1.2);
			on && !low ? c.line (x + z - 10, y - 6, x + z - 3, y - 6, lit, 1.2) : c.line (x + z - 7, y - 6, x + z - 3, y, lit, 1.2);
			return true;
		}
		if (i.kind == Item::Across) {
			const bool range = i.param == LowHz || i.param == HighHz;
			c.rect (i.x, i.y + i.h / 2 - 2, i.w, 4, range ? 0x083848ff : 0x101820ff, 2);
			if (range) {
				i.param == LowHz ? c.rect (i.x + i.w * u, i.y + i.h / 2 - 2, i.w * (1 - u) + 4, 4, blue) : c.rect (i.x, i.y + i.h / 2 - 2, i.w * u, 4, blue);
			}
			c.circle (i.x + i.w * u, i.y + i.h / 2, 5, 0x303c44ff);
			c.circle (i.x + i.w * u - .5, i.y + i.h / 2 - .7, 4, 0xe0e8ecff);
			return true;
		}
		return false;
	});
}

} // namespace OL
