/*
 * OpenLogic - Klopfgeist: its controls and its window
 *
 * The places are those of Klopfgeist in Logic Pro 13 at 100 %.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "../comun/blue.h"
#include "engine.h"

namespace OL {

static Param const params[KG::n_params] = {
	{ "Mode", "", 0, 1, 1, 1, 1, "Mono|Poly", 0 },
	{ "Semitone", "semi", -48, 48, 0, 1, 96, 0, 0 },
	{ "Detune", "cent", -50, 50, 0, 1, 100, 0, 0 },
	{ "Tonality", "", 0, 1, .5, 1, 0, 0, 2 },
	{ "NoteOff Damp", "", 0, 1, 0, 1, 0, 0, 2 },
	{ "Level", "dB", -84, 12, 0, .406, 0, 0, 1 },
	{ "Level Min Vel", "dB", -84, 12, -84, .406, 0, 0, 1 },
};

About const&
about ()
{
	static const About a = { "Klopfgeist", "0.1.0", { 0x4F4C4B47, 0x00000001, 0x3B70D9A6, 0x51E2C48F }, params, KG::n_params, 516, 253, 1.32 };
	return a;
}

class KgSound : public Sound
{
public:
	KgSound (double rate) : _e (rate) {}
	void set_params (double const* p) { _e.set_params (p); }
	void note_on (int k, double v) { _e.note_on (k, v); }
	void note_off (int k) { _e.note_off (k); }
	void bend (double v) { _e.bend (v); }
	void silence () { _e.silence (); }
	void run (float* l, float* r, uint32_t n) { _e.run (l, r, n); }

private:
	KG::Engine _e;
};

std::unique_ptr<Sound>
make_sound (double rate)
{
	return std::unique_ptr<Sound> (new KgSound (rate));
}

std::vector<Spot>
spots ()
{
	Spot level = { Spot::Fader, 451, 79, 119, KG::Level, 30, 119 };
	level.also = KG::LevelMin;
	return {
		{ Spot::Choice, 61, 55, 0, KG::Mode, 59, 22, 1 }, { Spot::Choice, 120, 55, 0, KG::Mode, 59, 22, 0 },
		{ Spot::Knob, 69, 179, 28, KG::Semitone }, { Spot::Knob, 172, 179, 28, KG::Detune },
		{ Spot::Fader, 262, 74, 135, KG::Tonality, 32, 146 }, { Spot::Fader, 338, 74, 135, KG::Damp, 32, 146 },
		level,
	};
}

void
paint (Canvas& c, Look const& l)
{
	double const* v    = l.values;
	const auto    part = [&] (int i) { return params[i].unit01 (v[i]); };
	const auto    text = [&] (int i) { return params[i].text (v[i]); };
	Blue::ground (c, 516, 253);
	c.line (417, 16, 417, 239, 0x1c2c40ff, 1.2);
	Blue::word (c, "Trigger Mode", 120, 45, 13, Blue::dim);
	Blue::button (c, 61, 55, 58.5, 22, "Poly", v[KG::Mode] > .5);
	Blue::button (c, 120.5, 55, 58.5, 22, "Mono", v[KG::Mode] < .5);
	struct { int p; char const* name; double x; char const *a, *b; } const dials[] = { { KG::Semitone, "Tune", 69, "-48", "48" }, { KG::Detune, "Detune", 172, "-50", "50" } };
	for (auto const& d : dials) {
		Blue::word (c, d.name, d.x, 121, 13, Blue::dim);
		Blue::value (c, text (d.p), d.x, 138);
		Blue::knob (c, d.x, 179, 26, part (d.p), .5);
		Blue::word (c, d.a, d.x - 15, 216, 9.5, Blue::dim);
		Blue::word (c, d.b, d.x + 15, 216, 9.5, Blue::dim);
	}
	struct { int p; char const* name; double x; } const slides[] = { { KG::Tonality, "Tonality", 278 }, { KG::Damp, "Damp", 354 } };
	for (auto const& s : slides) {
		const double y = 214 - 135 * part (s.p);
		Blue::word (c, s.name, s.x, 45, 13, Blue::dim);
		Blue::value (c, text (s.p), s.x, 61);
		c.line (s.x, 79, s.x, 214, Blue::black, 2);
		c.line (s.x, y, s.x, 214, Blue::green, 3);
		Blue::handle (c, s.x, y);
	}
	c.circle (398, 18, 3.6, 0x10202eff);
	Blue::word (c, "Level via Vel", 467, 45, 13, Blue::dim);
	Blue::value (c, text (KG::Level), 467, 59);
	Blue::value (c, text (KG::LevelMin), 467, 214);
	const double a = 198 - 119 * part (KG::Level), b = 198 - 119 * part (KG::LevelMin);
	c.line (466, 79, 466, 198, Blue::black, 2);
	c.line (466, a, 466, b, Blue::green, 3);
	Blue::handle (c, 466, a);
	Blue::handle (c, 466, b);
	Blue::word (c, "12", 482, 77, 9.5, Blue::dim);
	Blue::word (c, "0", 481, 112, 9.5, Blue::dim);
	Blue::word (c, "-84", 484, 199, 9.5, Blue::dim);
}

} // namespace OL
