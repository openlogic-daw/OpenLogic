/*
 * OpenLogic - ES2: its controls and its window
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

static char const* const yes = "Off|On";
#define DIGIS "|Digiwave 1|Digiwave 2|Digiwave 3|Digiwave 4|Digiwave 5|Digiwave 6|Digiwave 7|Digiwave 8|Digiwave 9|Digiwave 10|Digiwave 11|Digiwave 12|Digiwave 13|Digiwave 14|Digiwave 15|Digiwave 16|Digiwave 17|Digiwave 18|Digiwave 19|Digiwave 20|Digiwave 21|Digiwave 22|Digiwave 23|Digiwave 24"

static std::string down_name (double v) { return v < .5 ? "link" : std::to_string ((int) lrint (v) - 1); }
static std::string semis (double v) { return std::to_string ((int) lrint (v)) + " s"; }
static std::string hundredth (double v) { char s[24]; snprintf (s, sizeof (s), "%.2f", v); return s; }
static std::string delays (double v) { return fabs (v) < .01 ? "Off" : hundredth (v); }

/** what each row of the matrix is when it comes from the factory */
static double
first (int row, int part)
{
	static const double r[][ES2::route_size] = {
		{ ES2::G_Pitch123, ES2::F_ModWhl, ES2::F_Lfo2, 0, .26, 0, 0 }, {}, {}, {}, {}, { ES2::G_Cut12, 0, ES2::F_Env2, .28, .28, 0, 0 }, { ES2::G_Cut12, 0, ES2::F_Kybd, .5, .5, 0, 0 }, {}, {}, {}
	};
	return r[row][part];
}

static Param const*
all ()
{
	static std::vector<std::string> names;
	static std::vector<Param>       l = [] {
		names.reserve (ES2::n_routes * ES2::route_size);
		std::vector<Param> v = {
			{ "Tune", "c", -50, 50, 0, 1, 100, 0, 0 }, { "Analog", "", 0, 1, .1, 1, 0, 0, 2 }, { "CBD", "", 0, 1, 0, 1, 0, 0, 2 }, { "Glide", "ms", 0, 5000, 0, 3, 0, 0, 0 },
			{ "Bend Range Up", "", 0, 36, 2, 1, 36, 0, 0 }, { "Bend Range Down", "", 0, 37, 0, 1, 37, 0, 0, down_name }, { "Keyboard Mode", "", 0, 2, 0, 1, 2, "Poly|Mono|Legato", 0 }, { "Voices", "", 1, 32, 8, 1, 31, 0, 0 },
			{ "Unison", "", 0, 1, 0, 1, 1, yes, 0 }, { "Osc Start", "", 0, 2, 0, 1, 2, "Free|Soft|Hard", 0 }, { "Flt Reset", "", 0, 1, 0, 1, 1, yes, 0 },
			{ "Osc 1 Semi", "", -36, 36, 0, 1, 72, 0, 0, semis }, { "Osc 1 Cent", "c", -50, 50, 0, 1, 100, 0, 0 }, { "Osc 1 Wave", "", 0, 31, 2, 1, 31, "Sine|Triangle|Sawtooth|Square|Pulse|FM|Sine 2|Triangle 2" DIGIS, 0 }, { "Osc 1 Shape", "", 0, 1, .3, 1, 0, 0, 2 }, { "Osc 1", "", 0, 1, 1, 1, 1, yes, 0 },
			{ "Osc 2 Semi", "", -36, 36, 0, 1, 72, 0, 0, semis }, { "Osc 2 Cent", "c", -50, 50, 3, 1, 100, 0, 0 }, { "Osc 2 Wave", "", 0, 31, 2, 1, 31, "Sine|Triangle|Sawtooth|Square|Pulse|Sync Square|Sync Saw|Ring" DIGIS, 0 }, { "Osc 2 Shape", "", 0, 1, .3, 1, 0, 0, 2 }, { "Osc 2", "", 0, 1, 1, 1, 1, yes, 0 },
			{ "Osc 3 Semi", "", -36, 36, 0, 1, 72, 0, 0, semis }, { "Osc 3 Cent", "c", -50, 50, -3, 1, 100, 0, 0 }, { "Osc 3 Wave", "", 0, 31, 2, 1, 31, "Sine|Triangle|Sawtooth|Square|Pulse|Sync Square|Sync Saw|Noise" DIGIS, 0 }, { "Osc 3 Shape", "", 0, 1, .3, 1, 0, 0, 2 }, { "Osc 3", "", 0, 1, 1, 1, 1, yes, 0 },
			{ "Osc Mix X", "", 0, 1, .6, 1, 0, 0, 2 }, { "Osc Mix Y", "", 0, 1, .5, 1, 0, 0, 2 }, { "Filter Blend", "", -1, 1, -1, 1, 0, 0, 2 }, { "Filter Configuration", "", 0, 1, 0, 1, 1, "Parallel|Series", 0 },
			{ "Cutoff 1", "", 0, 1, .55, 1, 0, 0, 3 }, { "Resonance 1", "", 0, 1, 0, 1, 0, 0, 2 }, { "Drive", "", 0, 1, 0, 1, 0, 0, 2 }, { "Filter 1 Mode", "", 0, 4, 0, 1, 4, "Lo|Hi|Peak|BR|BP", 0 },
			{ "Cutoff 2", "", 0, 1, .55, 1, 0, 0, 3 }, { "Resonance 2", "", 0, 1, 0, 1, 0, 0, 2 }, { "Filter 2 FM", "", 0, 1, 0, 1, 0, 0, 2 }, { "Filter 2 Slope", "", 0, 3, 0, 1, 3, "12dB|18dB|24dB|fat", 0 },
			{ "Volume", "dB", -60, 6, -6, .5, 0, 0, 1 }, { "Sine Level", "", 0, 1, 0, 1, 0, 0, 2 }, { "Distortion Type", "", 0, 1, 0, 1, 1, "Soft|Hard", 0 }, { "Distortion", "", 0, 1, 0, 1, 0, 0, 2 }, { "Distortion Tone", "", 0, 1, .7, 1, 0, 0, 2 },
			{ "Effect Type", "", 0, 2, 0, 1, 2, "Chorus|Flanger|Phaser", 0 }, { "Effect Intensity", "%", 0, 100, 0, 1, 100, 0, 0 }, { "Effect Speed", "Hz", .02, 12, .6, 3, 0, 0, 2 }, { "Square X", "", -1, 1, 0, 1, 0, 0, 2 }, { "Square Y", "", -1, 1, 0, 1, 0, 0, 2 },
			{ "LFO 1 EG", "", -1, 1, 0, 1, 0, 0, 2, delays }, { "LFO 1 Rate", "Hz", 0, 100, 5.9, 4, 0, 0, 3 }, { "LFO 1 Wave", "", 0, 6, 0, 1, 6, ES2::lfo_names, 0 }, { "LFO 2 Rate", "Hz", 0, 100, 5.97, 4, 0, 0, 2 }, { "LFO 2 Sync", "", 0, 1, 0, 1, 1, yes, 0 }, { "LFO 2 Rate (Sync)", "", 0, 13, 7, 1, 13, ES2::notes, 0 }, { "LFO 2 Wave", "", 0, 6, 0, 1, 6, ES2::lfo_names, 0 },
			{ "Env 1 Attack", "ms", 0, 10000, 0, 4, 0, 0, 1 }, { "Env 1 Decay", "ms", 0, 10000, 20, 4, 0, 0, 1 }, { "Env 1 Attack via Vel", "", 0, 1, 0, 1, 0, 0, 2 },
			{ "Env 2 Attack", "ms", 0, 10000, 0, 4, 0, 0, 1 }, { "Env 2 Decay", "ms", 0, 10000, 420, 4, 0, 0, 1 }, { "Env 2 Sustain", "", 0, 1, .7, 1, 0, 0, 2 }, { "Env 2 Sustain Time", "", -1, 1, 0, 1, 0, 0, 2 }, { "Env 2 Release", "ms", 0, 10000, 420, 4, 0, 0, 1 }, { "Env 2 Velocity", "", 0, 1, .5, 1, 0, 0, 2 },
			{ "Env 3 Attack", "ms", 0, 10000, 0, 4, 0, 0, 1 }, { "Env 3 Decay", "ms", 0, 10000, 420, 4, 0, 0, 1 }, { "Env 3 Sustain", "", 0, 1, 1, 1, 0, 0, 2 }, { "Env 3 Sustain Time", "", -1, 1, 0, 1, 0, 0, 2 }, { "Env 3 Release", "ms", 0, 10000, 90, 4, 0, 0, 1 }, { "Env 3 Velocity", "", 0, 1, .5, 1, 0, 0, 2 },
			{ "Macro Detune", "", -1, 1, 0, 1, 0, 0, 2 }, { "Macro Wave", "", -1, 1, 0, 1, 0, 0, 2 }, { "Macro Cutoff", "", -1, 1, 0, 1, 0, 0, 2 }, { "Macro Resonance", "", -1, 1, 0, 1, 0, 0, 2 }, { "Macro Mod", "", -1, 1, 0, 1, 0, 0, 2 }, { "Macro Attack", "", -1, 1, 0, 1, 0, 0, 2 }, { "Macro Decay", "", -1, 1, 0, 1, 0, 0, 2 }, { "Macro Sustain", "", -1, 1, 0, 1, 0, 0, 2 }, { "Macro Release", "", -1, 1, 0, 1, 0, 0, 2 }, { "Macro Volume", "", -1, 1, 0, 1, 0, 0, 2 },
		};
		static char const* const parts[] = { "Target", "Via", "Source", "Amount Low", "Amount", "Via Invert", "Bypass" };
		for (int i = 0; i < ES2::n_routes; ++i) {
			for (int k = 0; k < ES2::route_size; ++k) {
				names.push_back ("Router " + std::to_string (i + 1) + " " + parts[k]);
				char const*  n = names.back ().c_str ();
				const double d = first (i, k);
				if (k == ES2::Target) {
					v.push_back ({ n, "", 0, ES2::n_goals - 1, d, 1, ES2::n_goals - 1, ES2::goal_names, 0 });
				} else if (k == ES2::Via || k == ES2::Source) {
					v.push_back ({ n, "", 0, ES2::n_froms - 1, d, 1, ES2::n_froms - 1, ES2::from_names, 0 });
				} else if (k == ES2::Low || k == ES2::High) {
					v.push_back ({ n, "", -1, 1, d, 1, 0, 0, 3 });
				} else {
					v.push_back ({ n, "", 0, 1, d, 1, 1, yes, 0 });
				}
			}
		}
		return v;
	}();
	return l.data ();
}

static const int W = 720, H = 486;

About const&
about ()
{
	static const About a = { "ES2", "0.1.0", { 0x4F4C4553, 0x32000001, 0x6B40F1D8, 0xA97C25E3 }, all (), ES2::n_params, W, H, 1.33 };
	return a;
}

class Es2Sound : public Sound
{
public:
	Es2Sound (double rate) : _e (rate) {}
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
	ES2::Engine _e;
};

std::unique_ptr<Sound>
make_sound (double rate)
{
	return std::unique_ptr<Sound> (new Es2Sound (rate));
}

/* ---- the window ---- */

static bool free2 (double const* v) { return v[ES2::Lfo2Sync] < .5; }
static bool sync2 (double const* v) { return v[ES2::Lfo2Sync] > .5; }

static std::vector<Item> const&
items ()
{
	static const std::vector<Item> l = [] {
		using namespace ES2;
		std::vector<Item> v = {
			{ Item::Tab, 304, 4, 28, 11, Mode, "Poly", -1, 0 }, { Item::Tab, 336, 4, 30, 11, Mode, "Mono", -1, 1 }, { Item::Tab, 370, 4, 36, 11, Mode, "Legato", -1, 2 },
			{ Item::Number, 412, 4, 18, 11, Voices, "" }, { Item::Lamp, 472, 9, 4.5, 0, Unison, "Unison" }, { Item::Pick, 566, 4, 38, 11, OscStart, "" }, { Item::Lamp, 648, 9, 4.5, 0, FilterReset, "Flt Reset" },
			{ Item::Number, 18, 32, 28, 10, Tune, "Tune" }, { Item::Dial, 32, 78, 17, 0, Analog, "Analog" }, { Item::Number, 12, 121, 38, 10, Cbd, "CBD" }, { Item::Dial, 32, 167, 17, 0, Glide, "Glide" },
			{ Item::Number, 6, 208, 24, 10, BendUp, "Bend up" }, { Item::Number, 34, 208, 26, 10, BendDown, "down" },
			{ Item::Pad, 246, 94, 50, 66, MixX, "", -1, 0, 0, MixY },
			{ Item::Across, 356, 44, 74, 8, Blend, "" }, { Item::Dial, 371, 73, 16, 0, Cut1, "" }, { Item::Dial, 344, 129, 16, 0, Res1, "Res" }, { Item::Dial, 371, 180, 16, 0, Drive, "Drive" },
			{ Item::Dial, 448, 73, 16, 0, Cut2, "" }, { Item::Dial, 475, 129, 16, 0, Res2, "Res" }, { Item::Dial, 448, 180, 16, 0, Fm2, "FM" }, { Item::Rocker, 474, 199, 34, 12, Series, "series" },
			{ Item::Dial, 540, 84, 17, 0, Volume, "Volume" }, { Item::Dial, 540, 165, 17, 0, SineLevel, "Sine Level" },
			{ Item::Dial, 605, 54, 17, 0, Dist, "Distortion" }, { Item::Dial, 680, 47, 17, 0, DistTone, "Tone" }, { Item::Tab, 586, 88, 30, 11, DistKind, "Soft", -1, 0 }, { Item::Tab, 586, 101, 30, 11, DistKind, "Hard", -1, 1 },
			{ Item::Tab, 580, 126, 38, 11, FxKind, "Chorus", -1, 0 }, { Item::Tab, 580, 139, 38, 11, FxKind, "Flanger", -1, 1 }, { Item::Tab, 580, 152, 38, 11, FxKind, "Phaser", -1, 2 },
			{ Item::Dial, 605, 190, 17, 0, FxIntensity, "Intensity" }, { Item::Dial, 680, 198, 17, 0, FxSpeed, "Speed" }, { Item::Pad, 645, 96, 64, 64, SquareX, "", -1, 0, 0, SquareY },
			/* below */
			{ Item::Rise, 40, 356, 14, 66, Lfo1Eg, "EG" }, { Item::Rise, 65, 356, 14, 66, Lfo1Rate, "Rate" }, { Item::Rise, 198, 356, 14, 66, Lfo2Rate, "Rate", -1, 0, free2 }, { Item::Rise, 198, 356, 14, 66, Lfo2Note, "Rate", -1, 0, sync2 }, { Item::Tab, 216, 408, 26, 11, Lfo2Sync, "free", -1, 0 }, { Item::Tab, 216, 421, 26, 11, Lfo2Sync, "sync", -1, 1 },
			{ Item::Rise, 293, 356, 13, 66, E1Attack, "A" }, { Item::Rise, 318, 356, 13, 66, E1Decay, "D" },
			{ Item::Rise, 366, 356, 13, 66, E2Attack, "A" }, { Item::Rise, 391, 356, 13, 66, E2Decay, "D" }, { Item::Rise, 416, 356, 13, 66, E2Sustain, "S" }, { Item::Rise, 441, 356, 13, 66, E2Time, "Time" }, { Item::Rise, 466, 356, 13, 66, E2Release, "R" }, { Item::Rise, 491, 356, 13, 66, E2Vel, "Vel" },
			{ Item::Rise, 539, 356, 13, 66, E3Attack, "A" }, { Item::Rise, 564, 356, 13, 66, E3Decay, "D" }, { Item::Rise, 589, 356, 13, 66, E3Sustain, "S" }, { Item::Rise, 614, 356, 13, 66, E3Time, "Time" }, { Item::Rise, 639, 356, 13, 66, E3Release, "R" }, { Item::Rise, 664, 356, 13, 66, E3Vel, "Vel" },
		};
		static const double oy[] = { 60, 127, 194 }, ox[] = { 122, 90, 122 }, wx[] = { 234, 174, 234 };
		for (int i = 0; i < 3; ++i) {
			const int o = Osc1 + 5 * i;
			v.push_back ({ Item::Dial, ox[i], oy[i], 21, 0, o, "" });
			v.push_back ({ Item::Number, ox[i] - 24, oy[i] + 25, 23, 10, o, "" });
			v.push_back ({ Item::Number, ox[i] + 1, oy[i] + 25, 25, 10, o + 1, "" });
			v.push_back ({ Item::Dial, wx[i], oy[i] - 3, 15, 0, o + 3, "" }); /* before the ring: it is inside of it */
			v.push_back ({ Item::Pick, wx[i] - 34, oy[i] + 19, 68, 12, o + 2, "" });
			v.push_back ({ Item::Lamp, wx[i] + 52, oy[i], 8, 0, o + 4, "" });
		}
		for (int i = 0; i < 5; ++i) {
			static char const* const w[] = { "Lo", "Hi", "Peak", "BR", "BP" };
			v.push_back ({ Item::Tab, 378, 96. + 12.6 * i, 25, 11, Kind1, w[i], -1, (double) i });
		}
		for (int i = 0; i < 4; ++i) {
			static char const* const w[] = { "12dB", "18dB", "24dB", "fat" };
			v.push_back ({ Item::Tab, 417, 96. + 12.6 * i, 26, 11, Kind2, w[i], -1, (double) i });
		}
		for (int i = 0; i < 7; ++i) {
			static char const* const w[] = { "tri", "saw", "ramp", "up", "sqr", "S&H", "rnd" };
			v.push_back ({ Item::Tab, 104, 343. + 13 * i, 27, 11.5, Lfo1Wave, w[i], -1, (double) i });
			v.push_back ({ Item::Tab, 134, 343. + 13 * i, 27, 11.5, Lfo2Wave, w[i], -1, (double) i });
		}
		for (int i = 0; i < n_routes; ++i) {
			const int    q = Routes + i * route_size;
			const double x = 6 + 66 * i;
			v.push_back ({ Item::Pick, x, 263, 50, 11, q + Target, "" });
			v.push_back ({ Item::Pick, x, 285, 50, 11, q + Via, "" });
			v.push_back ({ Item::Pick, x, 307, 50, 11, q + Source, "" });
			v.push_back ({ Item::Tab, x + 34, 252, 16, 9, q + Off, "b/p", -1, 1 });
			v.push_back ({ Item::Tab, x + 34, 275, 16, 9, q + Inverse, "inv", -1, 1 });
			v.push_back ({ Item::Rise, x + 53, 256, 9, 60, q + Low, "" }); /* two marks on one rail */
		}
		static char const* const macros[] = { "Detune", "Wave", "Cutoff", "Reso", "Mod", "Atk", "Dec", "Sus", "Rel", "Vol" };
		for (int i = 0; i < 10; ++i) {
			v.push_back ({ Item::Dial, 176 + 56. * i, 459, 9, 0, MacroDetune + i, macros[i] });
		}
		return v;
	}();
	return l;
}

std::vector<Spot>
spots ()
{
	std::vector<Spot> l = Gear::spots_of (items ());
	for (size_t i = 0; i < l.size (); ++i) {
		const int q = items ()[i].param - ES2::Routes;
		if (q >= 0 && q % ES2::route_size == ES2::Low) {
			l[i].also = l[i].param + 1;
		}
		if (q >= 0 && (q % ES2::route_size == ES2::Off || q % ES2::route_size == ES2::Inverse)) {
			l[i].then = Gear::other;
		}
	}
	return l;
}

static Picture const&
panel ()
{
	static Picture p;
	if (p.w) {
		return p;
	}
	const int s = 2;
	p.w         = W * s;
	p.h         = H * s;
	p.bgra.resize (p.w * p.h);
	for (int y = 0; y < p.h; ++y) {
		for (int x = 0; x < p.w; ++x) {
			const double X = x / (double) s, Y = y / (double) s, n = 5 * (Gear::cloud (X / 50., Y * 1.6, 3) - .5);
			double       r = 122 + .10 * X, g = 146 + .09 * X, b = 156 + .085 * X;
			/* what sounds is under two pale wings */
			const double wing = hypot ((X - 60) / 300., (Y - 122) / 118.), right = hypot ((X - 690) / 250., (Y - 120) / 116.), in = std::min (wing, right);
			const double w = std::max (0., std::min (1., (1 - in) * 40)), edge = exp (-pow ((in - 1) * 55, 2));
			r += 44 * w * (1 - Y / 420) - 60 * edge;
			g += 40 * w * (1 - Y / 420) - 60 * edge;
			b += 38 * w * (1 - Y / 420) - 56 * edge;
			const double d = hypot (X - 409, Y - 126); /* the disc of the filters */
			if (d < 103) {
				const double u = d > 98 ? 1.28 : 1.12 - .0011 * (Y - 26);
				r = 150 * u; g = 166 * u; b = 172 * u;
			}
			if (Y > 238 && Y < 329) { /* the matrix */
				r = 3; g = 20; b = 36;
			} else if (Y > 329) {
				const double t = (Y - 329) / 157;
				r = 150 - 46 * t; g = 170 - 44 * t; b = 178 - 42 * t;
			}
			p.bgra[y * p.w + x] = Gear::pixel (r + n, g + n, b + n);
		}
	}
	return p;
}

void
paint (Canvas& c, Look const& l)
{
	using namespace ES2;
	static const Color       ink = 0x10181cff, lit = 0x3cff5cff, orange = 0xff8c1eff;
	static const Gear::Style style = { "Segoe UI", ink, 0xffffffff, 0xf0f000ff, 8, Gear::Style::Grey, orange, false, false };
	double const*            v = l.values;
	c.picture (panel (), 0, 0, W, H);
	const auto word = [&] (char const* s, double x, double y, double size, Color k = 0x10181cff, Align at = Center, bool bold = false) { c.text (s, x, y, size, k, at, style.face, false, bold); };
	word ("Voices", 433, 9, 8, ink, Left);
	word ("Osc Start", 607, 9, 8, ink, Left);
	static const double oy[] = { 60, 127, 194 }, wx[] = { 234, 174, 234 };
	for (int i = 0; i < 3; ++i) {
		c.circle (wx[i], oy[i] - 1, 38, 0x0c2030ff);
		c.ring (wx[i], oy[i] - 1, 38, 0x24506cff, 1.2);
		for (int k = 0; k < 9; ++k) {
			const double a = (-120 + 30 * k) * M_PI / 180;
			c.circle (wx[i] + 27 * sin (a), oy[i] - 3 - 27 * cos (a), 1.4, 0x3ca0c8ff);
		}
	}
	c.rect (237, 82, 66, 92, 0x0c1a26ff, 10); /* the mix */
	c.line (246, 127, 296, 94, 0x4c8ca8ff, 1);
	c.line (246, 127, 296, 160, 0x4c8ca8ff, 1);
	c.line (296, 94, 296, 160, 0x4c8ca8ff, 1);
	word ("1", 300, 90, 8, lit);
	word ("2", 241, 127, 8, lit);
	word ("3", 300, 166, 8, lit);
	word ("Blend", 409, 38, 8.5);
	word ("Cut", 346, 78, 8);
	word ("Cut", 474, 78, 8);
	word ("1", 409, 100, 15, 0x7c8c94ff, Center, true);
	word ("2", 409, 160, 15, 0x7c8c94ff, Center, true);
	c.rect (398, 176, 22, 13, 0x5c6c74ff, 3);
	word ("Filter", 409, 182, 8, lit, Center, true);
	c.rect (633, 86, 84, 84, 0x0c1a26ff, 12);
	c.line (677, 96, 677, 160, 0x24506cff, .8);
	c.line (645, 128, 709, 128, 0x24506cff, .8);
	word ("y", 639, 128, 9, 0xf0f000ff);
	word ("x", 677, 165, 9, 0xf0f000ff);
	for (int i = 0; i < n_routes; ++i) {
		const double x = 6 + 66 * i;
		static char const* const parts[] = { "Target", "via", "Source" };
		for (int k = 0; k < 3; ++k) {
			c.rect (x, 252 + (k == 0 ? 0 : k == 1 ? 23 : 45), 50, k == 2 ? 10 : 9, 0x2c7ca0ff);
			word (parts[k], x + 3, 256.5 + (k == 0 ? 0 : k == 1 ? 23 : 45.5), 7.5, ink, Left);
		}
	}
	word ("Matrix", 690, 258, 9, 0x9ce0f0ff);
	word ("LFO", 20, 376, 10, 0x50626aff, Center, true);
	word ("1", 20, 392, 17, 0x50626aff, Center, true);
	word ("poly", 20, 406, 7.5);
	word ("LFO", 228, 376, 10, 0x50626aff, Center, true);
	word ("2", 228, 392, 17, 0x50626aff, Center, true);
	word ("Wave", 132, 337, 8);
	static const double ex[] = { 272, 352, 525 };
	static char const* const en[] = { "1", "2", "3" };
	for (int i = 0; i < 3; ++i) {
		word ("ENV", ex[i] + (i ? -8 : 0), 376, 9, 0x50626aff, Center, true);
		word (en[i], ex[i] + (i ? -8 : 0), 392, 17, 0x50626aff, Center, true);
	}
	word ("vol", 517, 406, 7.5);
	word (all ()[Lfo1Rate].text (v[Lfo1Rate]).c_str (), 66, 436, 8);
	word (all ()[v[Lfo2Sync] > .5 ? Lfo2Note : Lfo2Rate].text (v[v[Lfo2Sync] > .5 ? Lfo2Note : Lfo2Rate]).c_str (), 200, 436, 8);
	c.line (0, 446, W, 446, 0x40525a80, 1);
	word ("Macro", 34, 462, 10, ink, Center, true);
	word ("Controls", 96, 462, 9, ink, Center, true);

	Gear::paint_items (c, style, items (), l, [&] (Item const& i, double u) {
		const int q = i.param - Routes;
		if (q >= 0) {
			const int  part = q % route_size, row = i.param - part;
			const bool used = v[row + Target] > .5 && v[row + Off] < .5;
			if (i.kind == Item::Pick) {
				c.rect (i.x, i.y, i.w, i.h, 0x04121cff);
				word (all ()[i.param].text (v[i.param]).c_str (), i.x + i.w / 2, i.y + 5, 8.5, v[i.param] > .5 && used ? 0xc8f0ffff : 0x3c6478ff);
				return true;
			}
			if (i.kind == Item::Tab) {
				word (i.word, i.x + i.w / 2, i.y + 4.5, 7, v[i.param] > .5 ? 0xffe040ff : 0x083048ff);
				return true;
			}
			/* below green, above orange: from one to the other goes the via */
			const double y0 = i.y + i.h * (1 - all ()[row + High].unit01 (v[row + High])), y1 = i.y + i.h * (1 - all ()[row + Low].unit01 (v[row + Low]));
			c.rect (i.x + 3.5, i.y, 2, i.h, 0x1c5068ff);
			if (used) {
				if (v[row + Via] > .5) {
					c.rect (i.x + 3, std::min (y0, y1), 3, fabs (y0 - y1), orange);
					for (int k = 0; k < 4; ++k) {
						c.line (i.x + k, y1 - 3 + k, i.x + k, y1 + 3 - k, orange, 1);
					}
				}
				for (int k = 0; k < 5; ++k) {
					c.line (i.x + 9 - k, y0 - 4 + k, i.x + 9 - k, y0 + 4 - k, lit, 1);
				}
			} else {
				c.circle (i.x + 4.5, y0, 2, 0x2c7ca0ff);
			}
			return true;
		}
		if (i.kind == Item::Lamp) {
			const bool on = v[i.param] > .5;
			if (i.param == Osc1 + 4 || i.param == Osc2 + 4 || i.param == Osc3 + 4) {
				c.rect (i.x - 8, i.y - 9, 16, 18, 0x34444cff, 3);
				word (std::to_string ((i.param - Osc1) / 5 + 1).c_str (), i.x, i.y - .5, 14, on ? lit : 0x5c6c74ff, Center, true);
				return true;
			}
			c.circle (i.x, i.y, 4.5, 0x50606aff);
			c.circle (i.x, i.y, 3.4, on ? orange : 0xb8c4c8ff);
			word (i.word, i.x + 8, i.y, 8, ink, Left);
			return true;
		}
		if (i.kind == Item::Rocker) {
			const bool on = v[i.param] > .5;
			c.frame (i.x, i.y, i.w, i.h, ink, .8, 2);
			c.rect (i.x, i.y, i.w, i.h, on ? 0x24404cff : 0xffffff30, 2);
			word (on ? "series" : "parallel", i.x + i.w / 2, i.y + i.h / 2 - .5, 7.5, on ? lit : ink);
			return true;
		}
		if (i.kind == Item::Tab) {
			const bool it = fabs (v[i.param] - i.worth) < .5;
			c.circle (i.x + 4, i.y + i.h / 2, 3.6, 0x50606aff);
			c.circle (i.x + 4, i.y + i.h / 2, 2.7, it ? orange : 0xb8c4c8ff);
			word (i.word, i.x + 10, i.y + i.h / 2 - .3, 7.6, ink, Left);
			return true;
		}
		if (i.kind == Item::Pad) {
			const double x = i.x + i.w * u, y = i.y + i.h * (1 - all ()[i.also].unit01 (v[i.also]));
			c.frame (x - 3.5, y - 3.5, 7, 7, lit, 1);
			c.rect (x - 1.2, y - 1.2, 2.4, 2.4, lit);
			return true;
		}
		return false;
	});
}

} // namespace OL
