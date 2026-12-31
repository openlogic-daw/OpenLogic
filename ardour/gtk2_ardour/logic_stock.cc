/*
 * OpenLogic - the plug-ins of Logic Pro that OpenLogic has too
 *
 * Logic writes the settings of its own plug-ins as a list of numbers. Which one
 * is each comes from the values of factory and from those of the 2800 presets of
 * its library. A number that is not sure is not here: it keeps that of factory.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <utility>

#include "pbd/controllable.h"

#include "ardour/automation_control.h"
#include "ardour/plugin_insert.h"
#include "ardour/plugin_manager.h"
#include "ardour/vst3_plugin.h"

#include "logic_stock.h"

using namespace ARDOUR;
using namespace PBD;

namespace Logic {

namespace {

typedef std::vector<float>                  Values;
typedef std::vector<std::pair<int, double>> Given; /* the control here, and its value */
typedef double (*Turn) (double);

struct One {
	int  here, there;
	Turn to = 0, back = 0; /* nothing: the same number */
};

struct Stock {
	std::vector<char const*> logic; /* what Logic writes: up to 11 letters */
	char const*              name;
	StockSettings            known;
	std::vector<One>         same;
	Given (*more) (Values const&) = 0; /* those that need more than one number */
};

int
nearest (std::vector<double> const& l, double v, bool ratio)
{
	int    best = 0;
	double how  = 1e30;
	for (size_t i = 0; i < l.size (); ++i) {
		const double d = ratio ? fabs (log (l[i] / std::max (1e-9, v))) : fabs (l[i] - v);
		if (d < how) {
			how  = d;
			best = i;
		}
	}
	return best;
}

template <int N> double plus (double v) { return v + N; }

double off_if_plus (double v) { return v < 0; }
double plus_or_minus (double v) { return v > .5 ? -1 : 1; }

/* a note in Logic is how many of them there are in a bar: 5.333 is an eighth with a dot */
double
note (double v)
{
	static const std::vector<double> l = [] {
		std::vector<double> l;
		for (int i = 0; i < 17; ++i) {
			static const double part[] = { 2 / 3., .75, 1 };
			l.push_back (16 / (pow (2, i / 3) * part[i % 3]));
		}
		return l;
	}();
	return nearest (l, v, true);
}
double
note_back (double i)
{
	static const double part[] = { 2 / 3., .75, 1 };
	const int           n      = (int) lrint (i);
	return 16 / (pow (2, n / 3) * part[n % 3]);
}

/* there is no 3 and no 7: they are from before */
const std::vector<double> circuits = { 0, 1, 2, 4, 5, 6, 8 };
double circuit (double v) { return nearest (circuits, v, false); }
double circuit_back (double v) { return circuits[std::max (0, std::min (6, (int) lrint (v)))]; }

/* the one of factory, Clip, is the first */
double crush (double v) { return v < 1.5 ? 1 : v < 2.5 ? 0 : 2; }
double crush_back (double v) { return v < .5 ? 2 : v < 1.5 ? 1 : 3; }

/* negative ones are notes */
double tremolo_rate (double v) { return v < 0 ? std::max (0., 35 + v) : v < .01 ? 35 : 36 + std::max (0., log (v / .02) / .03471234); }
double tremolo_back (double i) { return i < 35 ? i - 35 : i < 36 ? 0 : .02 * exp (.03471234 * (i - 36)); }

double tube_low (double v) { return nearest ({ 20, 30, 60, 100 }, v, true); }
double tube_sel (double v) { return nearest ({ 5, 10, 20 }, v, true); }
double tube_high (double v) { return nearest ({ 1, 2, 3, 4, 5, 6, 8, 10, 12, 14, 16 }, v, true); }
double tube_peak (double v) { return nearest ({ 200, 300, 500, 700, 1000 }, v, true); }
double tube_dip (double v) { return nearest ({ .2, .3, .5, .7, 1, 1.5, 2, 3, 4, 5, 7 }, v, true); }
double tube_top (double v) { return nearest ({ 1.5, 2, 3, 4, 5 }, v, true); }

double octave (double v) { return v / 12; }
double unison (double v) { return v < 1 ? 0 : v < 3 ? 1 : v < 6 ? 2 : 3; }

/** saw, or a pulse with its width; the third one is noise in the first oscillator and a triangle in the others */
double
retro_wave (double kind, double width)
{
	return kind < 1.5 && kind > .5 ? 1 : kind > 1.5 && kind < 2.5 ? 2 + std::max (0., std::min (100., (50 - width) * 2)) : 0;
}

Given
retro (Values const& v)
{
	static const std::vector<double> notes = { 32, 16, 8, 4, 2, 1, .5, .25, 1 / 6., .125, 1 / 12., 1 / 16., 1 / 24., 1 / 32. };
	Given g = { { 5, retro_wave (v[302], v[303]) }, { 6, retro_wave (v[304], v[305]) }, { 9, retro_wave (v[310], v[311]) } };
	/* the effect has here a rate and an intensity for each one of its two kinds */
	const bool chorus = v[503] > .5;
	g.push_back ({ 36, chorus ? 0 : 1 });
	g.push_back ({ chorus ? 37 : 39, v[505] });
	g.push_back ({ chorus ? 38 : 40, v[506] });
	g.push_back (v[604] > .5 ? std::pair<int, double> (44, nearest (notes, v[605], true)) : std::pair<int, double> (43, v[605]));
	g.push_back (v[654] > .5 ? std::pair<int, double> (50, nearest (notes, v[655], true)) : std::pair<int, double> (49, v[655]));
	return g;
}

/** The matrix of ES2: only the rows that are sure, and the others off. In Logic the
 * source goes first; the sources and the targets have other numbers there */
Given
router (Values const& v)
{
	Given g;
	for (int i = 0; i < 10; ++i) {
		const int at = 38 + 5 * i, here = 80 + 7 * i;
		static const int sources[] = { 1, 2, 3, 4 }; /* LFO 1 and 2, Env 1 and 2 */
		const int source = (int) v[at], target = (int) v[at + 1], via = (int) v[at + 2];
		const int from   = source >= 0 && source < 4 ? sources[source] : source == 6 ? 8 : 0;
		const int to     = target == 16 ? 14 : target >= 1 && target <= 4 ? target : 0;
		const bool good  = from && to && (via == 0 || via == 3);
		g.push_back ({ here, good ? to : 0 });
		g.push_back ({ here + 1, good && via == 3 ? 11 : 0 }); /* the wheel */
		g.push_back ({ here + 2, good ? from : 0 });
		g.push_back ({ here + 3, good ? v[at + 3] : 0 });
		g.push_back ({ here + 4, good ? v[at + 4] : 0 });
	}
	return g;
}

Given
gate (Values const& v)
{
	/* there is a filter only if it does something */
	return { { 8, v[12] > .5 && (v[7] < 19999 || v[8] > 20.5) } };
}

/** four bands, from the high one to the low one */
Given
multi (Values const& v)
{
	static const int from[4] = { 36, 25, 14, 3 };
	Given            g;
	for (int b = 0; b < 4; ++b) {
		const int h = 3 + 13 * b, t = from[b];
		if (b < 3) {
			g.push_back ({ h, v[from[b + 1]] }); /* the frontier with the band over it */
		}
		static const int at[][2] = { { 1, 1 }, { 2, 2 }, { 3, 3 }, { 4, 4 }, { 5, 5 }, { 6, 6 }, { 7, 7 }, { 8, 8 }, { 9, 9 }, { 12, 10 } };
		for (auto const& i : at) {
			g.push_back ({ h + i[0], v[t + i[1]] });
		}
	}
	return g;
}

/** the same number of the list, from @p first here and in Logic */
std::vector<One>
in_order (int n)
{
	std::vector<One> l;
	for (int i = 0; i < n; ++i) {
		l.push_back ({ i, i + 1 });
	}
	return l;
}

std::vector<One>
linear_eq ()
{
	std::vector<One> l = in_order (33);
	l[2]  = { 2, 3, plus<-1>, plus<1> }; /* the slopes begin at 1 */
	l[30] = { 30, 31, plus<-1>, plus<1> };
	return l;
}

const std::vector<Stock>&
all ()
{
	static const std::vector<Stock> l = {
		/* ---- dynamics ---- */
		{ { "Compressor" }, "Compressor", AllSettings, { { 0, 10, circuit, circuit_back }, { 1, 1 }, { 2, 2 }, { 3, 5 }, { 4, 6 }, { 5, 3 }, { 6, 4 }, { 7, 7 }, { 8, 8 }, { 9, 27 }, { 10, 28 }, { 11, 25 }, { 12, 13 }, { 13, 12 }, { 14, 9 }, { 16, 14 }, { 17, 17 }, { 18, 16 }, { 19, 18 }, { 20, 19 } } },
		{ { "Noise Gate" }, "Noise Gate", AllSettings, { { 1, 1 }, { 2, 3 }, { 3, 4 }, { 4, 5 }, { 5, 6 }, { 6, 2 }, { 7, 9 }, { 10, 7 }, { 11, 8 } }, gate },
		{ { "Limiter" }, "Limiter", AllSettings, { { 0, 1 }, { 1, 4 }, { 2, 5 }, { 3, 2 }, { 5, 7 }, { 6, 8 } } },
		{ { "DeEsser 2" }, "DeEsser 2", AllSettings, { { 0, 2 }, { 1, 1 }, { 2, 4 }, { 4, 7 }, { 5, 9 }, { 3, 10 } } },
		{ { "Enveloper" }, "Enveloper", AllSettings, { { 0, 5 }, { 1, 2 }, { 2, 1 }, { 3, 4 }, { 4, 3 }, { 5, 6 }, { 6, 7 } } },
		{ { "Multipr", "Multipressor" }, "Multipressor", AllSettings, { { 0, 2 }, { 1, 49 }, { 2, 47 } }, multi },
		{ { "AdLimit", "Adaptive Limiter" }, "Adaptive Limiter", SomeSettings, { { 0, 2 }, { 1, 3 }, { 2, 5 } } },
		{ { "Expander" }, "Expander", NoSettings, {} },

		/* ---- distortion ---- */
		{ { "Bitcrusher" }, "Bitcrusher", AllSettings, { { 0, 3, crush, crush_back }, { 1, 1 }, { 2, 4 }, { 3, 5 }, { 4, 6 }, { 5, 2 } } },
		{ { "ClipDist", "Clip Distortion" }, "Clip Distortion", AllSettings, { { 0, 9 }, { 1, 1 }, { 2, 2 }, { 3, 3 }, { 4, 5 }, { 5, 4 }, { 6, 6 }, { 7, 8 }, { 8, 7 }, { 9, 10 } } },
		{ { "Distortion" }, "Distortion", AllSettings, in_order (4) },
		{ { "Overdrive" }, "Overdrive", AllSettings, in_order (4) },
		{ { "Dist II", "Distortion II" }, "Distortion II", AllSettings, { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4, plus<-1>, plus<1> }, { 4, 5 }, { 5, 6 }, { 6, 7 } } },
		{ { "PhaseDist", "Phase Dist", "Phase Distortion" }, "Phase Distortion", NoSettings, {} },

		/* ---- delay ---- */
		{ { "St-Delay", "Stereo Delay" }, "Stereo Delay", AllSettings, { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 8 }, { 8, 11 }, { 9, 27 }, { 11, 12, note, note_back }, { 12, 13 }, { 13, 14, note, note_back }, { 14, 15 }, { 15, 16 }, { 16, 17 },
		  { 17, 18, off_if_plus, plus_or_minus }, { 18, 19, off_if_plus, plus_or_minus }, { 19, 20, off_if_plus, plus_or_minus }, { 20, 21, off_if_plus, plus_or_minus }, { 21, 23 }, { 22, 24 }, { 23, 25 }, { 24, 26 } } },
		{ { "Tape Delay" }, "Tape Delay", AllSettings, { { 0, 4 }, { 1, 5 }, { 2, 6 }, { 3, 7 }, { 4, 8, note, note_back }, { 5, 9 }, { 6, 23 }, { 7, 10 }, { 8, 11 }, { 9, 12 }, { 10, 13 }, { 11, 14 }, { 12, 15 }, { 13, 22 }, { 14, 24 }, { 15, 25 }, { 16, 20 }, { 17, 21 } } },
		{ { "SmpleDly", "Sample Delay" }, "Sample Delay", AllSettings, { { 0, 1 }, { 1, 2 } } },
		{ { "Echo" }, "Echo", NoSettings, {} },
		{ { "Delay D", "Delay Designer" }, "Delay Designer", NoSettings, {} },
		{ { "ModDel", "Modulation Delay" }, "Modulation Delay", NoSettings, {} },

		/* ---- equalizers ---- */
		{ { "Linear EQ", "Linear Phase EQ" }, "Linear Phase EQ", AllSettings, linear_eq () },
		{ { "Single EQ", "Single Band EQ" }, "Single Band EQ", AllSettings, { { 0, 1 }, { 1, 2 }, { 2, 3, plus<-1>, plus<1> }, { 3, 4 }, { 4, 5 }, { 5, 6 } } },
		{ { "Graph EQ", "Graphic EQ" }, "Vintage Graphic EQ", AllSettings, in_order (16) },
		{ { "Tube EQ" }, "Vintage Tube EQ", AllSettings, { { 0, 2 }, { 1, 3 }, { 2, 4 }, { 3, 5, tube_low }, { 4, 6 }, { 5, 7, tube_sel }, { 6, 8 }, { 7, 9, tube_high }, { 8, 10 }, { 9, 12 }, { 10, 13 }, { 11, 14, tube_peak }, { 12, 15 }, { 13, 16, tube_dip }, { 14, 18 }, { 15, 19, tube_top }, { 16, 20 }, { 17, 21 }, { 18, 22 }, { 19, 23 } } },
		{ { "Console EQ" }, "Vintage Console EQ", NoSettings, {} },
		{ { "Match EQ" }, "Match EQ", NoSettings, {} },

		/* ---- filter ---- */
		{ { "AutoFilter" }, "AutoFilter", AllSettings, { { 0, 3 }, { 1, 4 }, { 2, 5 }, { 3, 31 }, { 4, 10 }, { 5, 13 }, { 6, 6 }, { 11, 1 }, { 12, 2 }, { 15, 21 }, { 16, 23 }, { 17, 16 }, { 18, 12 }, { 19, 17 }, { 20, 18 }, { 21, 19 }, { 22, 20 }, { 26, 27 }, { 28, 22 }, { 29, 14 } } },
		{ { "Fuzz-Wah" }, "Fuzz-Wah", NoSettings, {} },
		{ { "SpecGate", "Spectral Gate" }, "Spectral Gate", AllSettings, { { 0, 1 }, { 1, 4 }, { 2, 3 }, { 3, 5 }, { 4, 6 }, { 5, 7 }, { 6, 8 }, { 7, 9 }, { 8, 10 }, { 9, 11 }, { 10, 12 } } },
		{ { "EVOC TO" }, "EVOC 20 TrackOscillator", NoSettings, {} },
		{ { "EVOC FB" }, "EVOC 20 Filterbank", NoSettings, {} },

		/* ---- modulation and image ---- */
		{ { "Chorus" }, "Chorus", AllSettings, in_order (4) },
		{ { "Flanger" }, "Flanger", AllSettings, { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 } } },
		{ { "Ensemble" }, "Ensemble", AllSettings, in_order (14) },
		{ { "Spreader" }, "Spreader", AllSettings, in_order (4) },
		{ { "Tremolo" }, "Tremolo", AllSettings, { { 0, 1 }, { 1, 2, tremolo_rate, tremolo_back }, { 2, 3 }, { 3, 4 }, { 4, 5 }, { 5, 6 } } },
		{ { "Phaser" }, "Phaser", SomeSettings, { { 0, 7 }, { 1, 6 }, { 2, 5 }, { 4, 1 }, { 7, 2 }, { 10, 3 }, { 11, 9 }, { 12, 10 }, { 13, 12 }, { 14, 13 }, { 15, 15 }, { 16, 14 }, { 17, 4 } } },
		{ { "Microphaser" }, "Microphaser", SomeSettings, { { 0, 1 }, { 4, 10 } } },
		{ { "ScanVib", "Scanner Vibrato" }, "Scanner Vibrato", AllSettings, { { 0, 1 }, { 1, 2 }, { 2, 5 }, { 3, 3 }, { 4, 4 } } },
		{ { "Rotor", "Rotor Cabinet" }, "Rotor Cabinet", NoSettings, {} },
		{ { "Ringshifter" }, "Ringshifter", NoSettings, {} },
		{ { "DirMix", "Direction Mixer" }, "Direction Mixer", AllSettings, in_order (7) },
		{ { "Spread", "Stereo Spread" }, "Stereo Spread", AllSettings, in_order (5) },

		/* ---- instruments ---- */
		{ { "Retro Synth" }, "Retro Synth", AllSettings, { { 0, 202 }, { 1, 210 }, { 2, 211 }, { 3, 209 }, { 4, 203 }, { 7, 308 }, { 8, 309 }, { 10, 312, plus<-1>, plus<1> }, { 11, 314 }, { 13, 306 }, { 14, 307 }, { 18, 315 }, { 19, 316 }, { 20, 317 }, { 21, 318 }, { 23, 204 }, { 24, 205 }, { 25, 206 }, { 26, 208 }, { 27, 402 }, { 28, 403 }, { 29, 404 }, { 30, 405 },
		  { 31, 406 }, { 32, 407 }, { 33, 408 }, { 34, 409 }, { 35, 502 }, { 42, 604 }, { 45, 607 }, { 48, 654 }, { 51, 657 }, { 53, 703 }, { 54, 704 }, { 55, 705 }, { 56, 706 }, { 57, 707 }, { 58, 803 }, { 59, 804 }, { 60, 805 }, { 61, 806 }, { 62, 807 }, { 63, 6 }, { 64, 2 }, { 65, 3, unison }, { 66, 4, octave }, { 67, 5 }, { 68, 9 }, { 69, 12 }, { 70, 13 }, { 72, 104 }, { 74, 106 }, { 76, 108 } }, retro },
		{ { "ES2" }, "ES2", SomeSettings, { { 1, 2 }, { 3, 1 }, { 11, 8 }, { 12, 9 }, { 16, 13 }, { 17, 14 }, { 21, 18 }, { 22, 19 }, { 28, 26 }, { 30, 28 }, { 31, 29 }, { 34, 33 }, { 35, 34 }, { 38, 37 }, { 49, 90 }, { 51, 92 }, { 58, 98 }, { 59, 100 }, { 60, 102 }, { 62, 103 }, { 64, 104 }, { 65, 107 }, { 66, 109 }, { 68, 110 } }, router },
		{ { "E-Piano" }, "Vintage Electric Piano", SomeSettings, { { 0, 1 }, { 1, 2 }, { 2, 3 }, { 3, 4 }, { 4, 5 }, { 5, 6 }, { 6, 7 }, { 7, 8 }, { 8, 9 }, { 9, 10 }, { 10, 11 }, { 12, 12 }, { 13, 13 }, { 16, 14 }, { 17, 15 }, { 22, 17 }, { 23, 18 }, { 28, 20 }, { 29, 21 }, { 33, 24 }, { 35, 25 }, { 36, 26 }, { 31, 27 }, { 32, 28 } } },
		{ { "EFM1" }, "EFM1", NoSettings, {} },
		{ { "Klopfgeist" }, "Klopfgeist", NoSettings, {} },
		{ { "ES M" }, "ES M", NoSettings, {} },
		{ { "ES P" }, "ES P", NoSettings, {} },
		{ { "ES E" }, "ES E", NoSettings, {} },
		{ { "ES1" }, "ES1", NoSettings, {} },
		{ { "Drum Synth" }, "Drum Synth", NoSettings, {} },
		{ { "EVOC PS" }, "EVOC 20 PolySynth", NoSettings, {} },
		{ { "Clav", "Vintage Clav" }, "Vintage Clav", NoSettings, {} },
		{ { "B3", "Vintage B3" }, "Vintage B3", NoSettings, {} },
	};
	return l;
}

Stock const*
stock_of (std::string const& name)
{
	for (auto const& s : all ()) {
		for (char const* n : s.logic) {
			/* Logic has room for 11 letters */
			if (name == n || (name.size () >= 11 && std::string (n).compare (0, name.size (), name) == 0)) {
				return &s;
			}
		}
	}
	return 0;
}

std::shared_ptr<AutomationControl>
control (std::shared_ptr<PluginInsert> p, int n)
{
	bool           ok = false;
	const uint32_t k  = p->plugin ()->nth_parameter (n, ok);
	return ok ? p->automation_control (Evoral::Parameter (PluginAutomation, 0, k), true) : std::shared_ptr<AutomationControl> ();
}

bool
good (Values const& v, int n)
{
	/* 1e30 is one that is not used */
	return n < (int) v.size () && std::isfinite (v[n]) && fabs (v[n]) < 1e20;
}

} // namespace

bool
is_stock (PluginInfoPtr const& i)
{
	/* "OL" is how the identifiers of all of ours begin */
	return i && i->type == ARDOUR::VST3 && i->unique_id.size () == 32 && i->unique_id.compare (0, 4, "4F4C") == 0;
}

PluginInfoPtr
stock_plugin (ProjectFile::Plugin const& p, bool instrument)
{
	Stock const* s = p.apple ? stock_of (p.name) : 0;
	if (s && p.name == "Graphic EQ" && ProjectFile::settings_of (p).size () != 17) {
		return PluginInfoPtr (); /* the stompbox has the same name */
	}
	if (s) {
		PluginManager& m = PluginManager::instance ();
		for (auto const& i : m.vst3_plugin_info ()) {
			if (is_stock (i) && i->name == s->name && i->is_instrument () == instrument && m.get_status (i) != PluginManager::Concealed) {
				return i;
			}
		}
	}
	return PluginInfoPtr ();
}

StockSettings
load_stock (std::shared_ptr<PluginInsert> p, ProjectFile::Plugin const& from)
{
	Stock const* s = stock_of (from.name);
	if (!p || !s || s->known == NoSettings) {
		return NoSettings;
	}
	const Values v = ProjectFile::settings_of (from);
	int          most = 0;
	Given        g;
	for (auto const& i : s->same) {
		most = std::max (most, i.there);
		if (good (v, i.there)) {
			g.push_back ({ i.here, i.to ? i.to (v[i.there]) : v[i.there] });
		}
	}
	if (v.size () < 2 || (s->more && (int) v.size () <= most)) {
		return NoSettings;
	}
	if (s->more) {
		for (auto const& i : s->more (v)) {
			if (std::isfinite (i.second) && fabs (i.second) < 1e20) {
				g.push_back (i);
			}
		}
	}
	for (auto const& i : g) {
		if (std::shared_ptr<AutomationControl> c = control (p, i.first)) {
			c->set_value (std::max (c->lower (), std::min (c->upper (), i.second)), Controllable::NoGroup);
		}
	}
	return s->known;
}

void
save_stock (std::shared_ptr<PluginInsert> p, ProjectFile::Plugin& to)
{
	Stock const* s = stock_of (to.name);
	Values       v = ProjectFile::settings_of (to);
	if (!p || !s || v.empty ()) {
		return;
	}
	for (auto const& i : s->same) {
		std::shared_ptr<AutomationControl> c = control (p, i.here);
		if (!c || !good (v, i.there) || (i.to && !i.back)) {
			continue;
		}
		/* what was not changed stays as it was, also if it is not the same here */
		const double was = std::max (c->lower (), std::min (c->upper (), i.to ? i.to (v[i.there]) : (double) v[i.there])), now = c->get_value ();
		if (fabs (was - now) > 1e-4 * std::max (1., fabs (now))) {
			v[i.there] = i.back ? i.back (now) : now;
		}
	}
	ProjectFile::put_settings (to, v, 2);
}

std::shared_ptr<AutomationControl>
stock_control (std::shared_ptr<PluginInsert> p, std::string const& name, int n, std::function<double (double)>& to)
{
	Stock const* s = stock_of (name);
	for (size_t i = 0; s && i < s->same.size (); ++i) {
		/* the automation counts from the one after the first */
		if (s->same[i].there != n + 1 || s->same[i].to) {
			continue;
		}
		std::shared_ptr<AutomationControl> c = control (p, s->same[i].here);
		if (c) {
			const double lo = c->lower (), hi = c->upper ();
			const bool   frequency = lo > 0 && hi / lo > 100;
			to = [lo, hi, frequency] (double u) { return frequency ? lo * pow (hi / lo, u) : lo + (hi - lo) * u; };
		}
		return c;
	}
	return std::shared_ptr<AutomationControl> ();
}

} // namespace Logic
