/*
 * OpenLogic - the menu of effects and the window that they share
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "ardour/automation_control.h"
#include "ardour/parameter_descriptor.h"
#include "ardour/plug_insert_base.h"
#include "ardour/plugin.h"
#include "ardour/plugin_insert.h"
#include "ardour/plugin_manager.h"
#include "ardour/session.h"

#include "logic_menus.h"
#include "logic_plugin_face.h"
#include "logic_plugins.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

/* ---- menu ---- */

static char const* const ours = "urn:openlogic:";

struct Family {
	char const* name;
	/** pairs of what the menu says and the end of the unique id */
	std::vector<std::pair<char const*, char const*> > effects;
};

static std::vector<Family> const&
families ()
{
	static const std::vector<Family> all = {
		{ N_("Amps and Pedals"), { { "Amp Designer", "amp-designer" }, { "Bass Amp Designer", "bass-amp-designer" }, { "Pedalboard", "pedalboard" } } },
		{ N_("Delay"), { { "Delay Designer", "delay-designer" }, { "Echo", "echo" }, { "Sample Delay", "sample-delay" }, { "Stereo Delay", "stereo-delay" }, { "Tape Delay", "tape-delay" } } },
		{ N_("Distortion"), { { "Bitcrusher", "bitcrusher" }, { "ChromaGlow", "chromaglow" }, { "Clip Distortion", "clip-distortion" }, { "Distortion", "distortion" }, { "Distortion II", "distortion-ii" }, { "Overdrive", "overdrive" }, { "Phase Distortion", "phase-distortion" } } },
		{ N_("Dynamics"), { { "Adaptive Limiter", "adaptive-limiter" }, { "Compressor", "compressor" }, { "DeEsser 2", "deesser-2" }, { "Enveloper", "enveloper" }, { "Expander", "expander" }, { "Limiter", "limiter" }, { "Multipressor", "multipressor" }, { "Noise Gate", "noise-gate" } } },
		{ N_("EQ"), { { "Channel EQ", "urn:ardour:a-eq" }, { "Linear Phase EQ", "linear-phase-eq" }, { "Match EQ", "match-eq" }, { "Single Band EQ", "single-band-eq" }, { "Vintage Console EQ", "vintage-console-eq" }, { "Vintage Graphic EQ", "vintage-graphic-eq" }, { "Vintage Tube EQ", "vintage-tube-eq" } } },
		{ N_("Filter"), { { "AutoFilter", "autofilter" }, { "EVOC 20 Filterbank", "evoc-20-filterbank" }, { "EVOC 20 TrackOscillator", "evoc-20-trackoscillator" }, { "Fuzz-Wah", "fuzz-wah" }, { "Spectral Gate", "spectral-gate" } } },
		{ N_("Imaging"), { { "Direction Mixer", "direction-mixer" }, { "Stereo Spread", "stereo-spread" } } },
		{ N_("Metering"), { { "BPM Counter", "bpm-counter" }, { "Correlation Meter", "correlation-meter" }, { "Level Meter", "level-meter" }, { "Loudness Meter", "loudness-meter" }, { "MultiMeter", "multimeter" }, { "Tuner", "tuner" } } },
		{ N_("Modulation"), { { "Chorus", "chorus" }, { "Ensemble", "ensemble" }, { "Flanger", "flanger" }, { "Microphaser", "microphaser" }, { "Modulation Delay", "modulation-delay" }, { "Phaser", "phaser" }, { "Ringshifter", "ringshifter" }, { "Rotor Cabinet", "rotor-cabinet" }, { "Scanner Vibrato", "scanner-vibrato" }, { "Spreader", "spreader" }, { "Tremolo", "tremolo" } } },
		{ N_("Multi Effects"), { { "Beat Breaker", "beat-breaker" }, { "Phat FX", "phat-fx" }, { "Remix FX", "remix-fx" }, { "Step FX", "step-fx" } } },
		{ N_("Pitch"), { { "Pitch Correction", "pitch-correction" }, { "Pitch Shifter", "pitch-shifter" }, { "Vocal Transformer", "vocal-transformer" } } },
		{ N_("Reverb"), { { "ChromaVerb", "chromaverb" }, { "EnVerb", "enverb" }, { "SilverVerb", "silververb" }, { "Space Designer", "space-designer" } } },
		{ N_("Specialized"), { { "Exciter", "exciter" }, { "SubBass", "subbass" } } },
		{ N_("Utility"), { { "Gain", "gain" }, { "Test Oscillator", "test-oscillator" } } },
	};
	return all;
}

/** the pedals of Pedalboard, that can be inserted alone too */
static std::vector<Family> const&
stompboxes ()
{
	static const std::vector<Family> all = {
		{ N_("Delay"), { { "Blue Echo", "blue-echo" }, { "Spring Box", "spring-box" }, { "Tie Dye Delay", "tie-dye-delay" }, { "Tru-Tape Delay", "tru-tape-delay" } } },
		{ N_("Distortion"), { { "Candy Fuzz", "candy-fuzz" }, { "Double Dragon", "double-dragon" }, { "Fuzz Machine", "fuzz-machine" }, { "Grinder", "grinder" }, { "Grit", "grit" }, { "Happy Face Fuzz", "happy-face-fuzz" }, { "Hi-Drive", "hi-drive" }, { "Monster Fuzz", "monster-fuzz" }, { "OctaFuzz", "octafuzz" }, { "Rawk! Distortion", "rawk-distortion" }, { "Tube Burner", "tube-burner" }, { "Vintage Drive", "vintage-drive" } } },
		{ N_("Dynamics"), { { "Squash Compressor", "squash-compressor" } } },
		{ N_("Filter"), { { "Auto-Funk", "auto-funk" }, { "Classic Wah", "classic-wah" }, { "Graphic EQ", "graphic-eq" }, { "Modern Wah", "modern-wah" } } },
		{ N_("Modulation"), { { "Flange Factory", "flange-factory" }, { "Heavenly Chorus", "heavenly-chorus" }, { "Phase Tripper", "phase-tripper" }, { "Phaze 2", "phaze-2" }, { "Retro Chorus", "retro-chorus" }, { "Robo Flanger", "robo-flanger" }, { "Roswell Ringer", "roswell-ringer" }, { "Roto Phase", "roto-phase" }, { "Spin Box", "spin-box" }, { "The Vibe", "the-vibe" }, { "Total Tremolo", "total-tremolo" }, { "Trem-O-Tone", "trem-o-tone" } } },
		{ N_("Pitch"), { { "Dr. Octave", "dr-octave" }, { "Wham", "wham" } } },
	};
	return all;
}

/** What the three knobs of a place of Pedalboard are, by the pedal that is in
 * it: see stomps () in libs/plugins/logic.lv2/pedals.cc */
static char const*
knob_name (int pedal, int knob)
{
	static char const* const all[][3] = {
		{ "", "", "" },
		{ "Time", "Repeats", "Mix" },
		{ "Tone", "Mix", "" },
		{ "Time", "Feedback", "Mix" },
		{ "Time", "Feedback", "Mix" },
		{ "Drive", "Level", "" },
		{ "Drive", "Tone", "Level" },
		{ "Fuzz", "Tone", "Level" },
		{ "Grind", "Filter", "Level" },
		{ "Distortion", "Filter", "Volume" },
		{ "Fuzz", "Volume", "" },
		{ "Level", "", "" },
		{ "Roar", "Tone", "Level" },
		{ "Fuzz", "Tone", "Level" },
		{ "Crunch", "Tone", "Level" },
		{ "Drive", "Tone", "Output" },
		{ "Drive", "Tone", "Level" },
		{ "Sustain", "Level", "" },
		{ "Cutoff", "Sensitivity", "" },
		{ "Pedal Position", "", "" },
		{ "0.2 kHz", "0.8 kHz", "3.2 kHz" },
		{ "Pedal Position", "Q", "" },
		{ "Rate", "Depth", "Mix" },
		{ "Rate", "Depth", "Density" },
		{ "Rate", "Depth", "Feedback" },
		{ "Rate 1", "Rate 2", "Output Mix" },
		{ "Rate", "Depth", "" },
		{ "Rate", "Depth", "Feedback" },
		{ "Freq Coarse", "Feedback", "Mix" },
		{ "Rate", "Intensity", "" },
		{ "Fast Rate", "Drive", "Response" },
		{ "Rate", "Depth", "" },
		{ "Rate", "Depth", "Volume" },
		{ "Rate", "Depth", "Level" },
		{ "Octave 1", "Octave 2", "Direct" },
		{ "Pedal Position", "Mix", "" },
	};
	return pedal >= 0 && pedal < (int) (sizeof (all) / sizeof (all[0])) ? all[pedal][knob] : "";
}

static bool
is_ours (std::string const& id)
{
	return id.compare (0, strlen (ours), ours) == 0;
}

static bool
is_midi (std::string const& id)
{
	return is_ours (id) && id.compare (strlen (ours), 5, "midi:") == 0;
}

/** the script in share/scripts/logic_scripter.lua */
static char const* const scripter = "Scripter";

std::shared_ptr<Plugin>
load_effect (Session& s, std::string const& id, bool mono)
{
	if (id != scripter) {
		/* ours have another one for a single channel */
		return find_plugin (s, mono && is_ours (id) && !is_midi (id) ? id + "#mono" : id, ARDOUR::LV2);
	}
	/* the id of a script changes with its text */
	for (auto const& i : PluginManager::instance ().lua_plugin_info ()) {
		if (i->name == scripter) {
			return i->load (s);
		}
	}
	return std::shared_ptr<Plugin> ();
}

static void
fill (Gtk::Menu& m, std::vector<Family> const& l, std::function<void (std::string const&)> insert)
{
	for (auto const& f : l) {
		Gtk::Menu* s = submenu (m, _(f.name));
		for (auto const& e : f.effects) {
			const std::string id = strncmp (e.second, "urn:", 4) == 0 ? e.second : std::string (ours) + e.second;
			item (*s, e.first, [insert, id] () { insert (id); });
		}
		if (&f == &families ()[0]) {
			fill (*submenu (*s, _("Stompboxes")), stompboxes (), insert);
		}
	}
}

void
effects_menu (Gtk::Menu& m, std::function<void (std::string const&)> insert)
{
	fill (m, families (), insert);
}

void
midi_effects_menu (Gtk::Menu& m, std::function<void (std::string const&)> insert)
{
	static char const* const all[][2] = {
		{ "Arpeggiator", "arpeggiator" },
		{ "Chord Trigger", "chord-trigger" },
		{ "Modifier", "modifier" },
		{ "Modulator", "modulator" },
		{ "Note Repeater", "note-repeater" },
		{ "Randomizer", "randomizer" },
		{ "Scripter", 0 },
		{ "Transposer", "transposer" },
		{ "Velocity Processor", "velocity-processor" },
	};
	for (auto const& e : all) {
		const std::string id = e[1] ? std::string (ours) + "midi:" + e[1] : scripter;
		item (m, e[0], [insert, id] () { insert (id); });
	}
}

/* ---- window ---- */

/** How many controls go in each row, for the effects that have groups of them, A
 * to E for 10 to 14. The others: seven in each one. s are 16 bars side by side
 * and t the 16 switches below them */
static char const*
rows_of (std::string const& id)
{
	static char const* const all[][2] = {
		{ "amp-designer", "4771" },
		{ "autofilter", "74673" },
		{ "bass-amp-designer", "451733" },
		{ "beat-breaker", "5CCCC" },
		{ "chromaverb", "77" },
		{ "compressor", "655" },
		{ "delay-designer", "677777777" },
		{ "double-dragon", "44" },
		{ "enverb", "77" },
		{ "flange-factory", "66" },
		{ "graphic-eq", "8" },
		{ "linear-phase-eq", "434444341" },
		{ "match-eq", "445" },
		{ "midi:arpeggiator", "A8CAstt" },
		{ "midi:chord-trigger", "8" },
		{ "midi:modulator", "6677" },
		{ "midi:note-repeater", "45" },
		{ "midi:randomizer", "44" },
		{ "midi:transposer", "557" },
		{ "midi:velocity-processor", "546" },
		{ "multipressor", "3656565653" },
		{ "pedalboard", "CCCC2" },
		{ "phat-fx", "EACC6E" },
		{ "phaze-2", "1771" },
		{ "remix-fx", "CAC" },
		{ "space-designer", "756" },
		{ "step-fx", "96A7C9st9st9st" },
		{ "stereo-delay", "55553" },
		{ "tie-dye-delay", "44" },
		{ "total-tremolo", "55" },
		{ "tru-tape-delay", "55" },
		{ "tube-burner", "55" },
		{ "vintage-console-eq", "73" },
		{ "vintage-graphic-eq", "1554" },
		{ "vintage-tube-eq", "4573" },
	};
	for (auto const& r : all) {
		if (id == r[0]) {
			return r[1];
		}
	}
	return "";
}

/** All the controls of a plug-in, with their value and name below. On top, what
 * it measures; the models of the Compressor are tabs */
class PluginControls::Knobs : public PluginControls::Face
{
public:
	Knobs (std::shared_ptr<PlugInsertBase> p)
		: Face (p, 520, 100)
		, _tabs (-1)
		, _hover (-1)
		, _grab (-1)
		, _hover_tab (-1)
		, _y (0)
		, _v (0)
	{
		std::shared_ptr<Plugin> g  = p->plugin ();
		std::string             id = g->unique_id ();
		_own  = is_ours (id);
		_midi = is_midi (id);
		if (_own) {
			id.erase (0, strlen (ours));
			id = id.substr (0, id.find ('#'));
		}
		_board = _own && id == "pedalboard";
		for (uint32_t i = 0; i < g->parameter_count (); ++i) {
			bool           ok = false;
			const uint32_t n  = g->nth_parameter (i, ok);
			/* the power button of the window is for all of them */
			if (!ok || !g->parameter_is_control (n) || (_midi && n == g->designated_bypass_port ())) {
				continue;
			}
			if (g->parameter_is_output (n)) {
				add_meter (g, n);
				continue;
			}
			Control c = std::dynamic_pointer_cast<AutomationControl> (p->control (Evoral::Parameter (PluginAutomation, 0, n)));
			if (c && !(c->flags () & Controllable::HiddenControl)) {
				if (_own && id == "compressor" && c->desc ().label == "Model" && c->desc ().scale_points) {
					_tabs = _all.size ();
				}
				_all.push_back (c);
			}
		}
		_dial = _own && (id == "compressor" || id == "tuner") && !_meters.empty ();
		arrange (id);
	}

private:
	struct Meter {
		enum Look { Reduction, Level, Balance, Number };
		uint32_t    port;
		std::string name, unit;
		double      lower, upper, value;
		Look        look;
	};
	struct Place {
		enum Look { Knob, Bar, Tie };
		double x, y, w, h;
		Look   look;
	};

	static constexpr double row_h = 128, keys_h = 44;

	double column () const { return _own ? 604 / 7. : 496 / 6.; }
	/** a single name is only that of a special value */
	static bool choice (Control c) { return c->desc ().toggled || c->desc ().enumeration || (c->desc ().scale_points && c->desc ().scale_points->size () > 1); }
	/** it does something when it is pressed, and goes back */
	bool button (size_t i) const
	{
		const std::string l = _all[i]->desc ().label;
		return _midi && (l == "Delete Last" || l == "Clear All" || (l == "Clear" && _all.size () > 16));
	}

	/** how many controls a letter of rows_of () says */
	static size_t in_row (char c) { return c >= '0' && c <= '9' ? c - '0' : c >= 'A' && c <= 'E' ? c - 'A' + 10 : 0; }

	/** the name of a control: that of a knob of the board is in its pedal */
	std::string name_of (size_t i) const
	{
		const std::string label = _all[i]->desc ().label;
		if (_board && label.compare (0, 5, "Knob ") == 0) {
			const int k = i % 6 - 2;
			return knob_name ((int) lrint (_all[i - i % 6]->get_value ()), std::max (0, std::min (2, k)));
		}
		return label;
	}

	void add_meter (std::shared_ptr<Plugin> g, uint32_t n)
	{
		ParameterDescriptor d;
		if (g->get_parameter_descriptor (n, d) != 0 || d.label.empty () || d.label == "Latency" || d.label == "latency") {
			return;
		}
		if (_midi && d.label.compare (0, 5, "Keys ") == 0) {
			_keys.push_back (std::make_pair (n, 0));
			return;
		}
		Meter m;
		m.port  = n;
		m.name  = d.label;
		m.unit  = d.unit == ParameterDescriptor::DB ? " dB" : d.unit == ParameterDescriptor::HZ ? " Hz" : "";
		m.lower = d.lower;
		m.upper = d.upper;
		m.value = g->get_parameter (n);
		m.look  = Meter::Number;
		if (m.name.find ("Reduction") != std::string::npos) {
			m.look = Meter::Reduction;
		} else if (d.lower <= -60) {
			m.look = Meter::Level;
		} else if (d.lower < 0 && d.upper > 0) {
			m.look = Meter::Balance;
		}
		_meters.push_back (m);
	}

	void arrange (std::string const& id)
	{
		char const*  r = _own ? rows_of (id) : "";
		const size_t most = _own ? 7 : 6;
		size_t       widest = 7;
		for (char const* c = r; *c; ++c) {
			widest = std::max (widest, in_row (*c));
		}
		const double w = _own ? 16 + widest * column () : 520;
		double       y = _tabs >= 0 ? 44 : 12;
		_top = y;
		y += _dial ? 160 : _meters.empty () ? 0 : 10 + 26 * ((_meters.size () + 1) / 2);
		y += _tabs >= 0 || !_meters.empty () ? 20 : 22;
		_places.assign (_all.size (), Place { 0, -1000, 0, 0, Place::Knob });
		size_t i = 0;
		while (i < _all.size ()) {
			if (*r == 's' || *r == 't') {
				/* a step below the other */
				const bool   bars = *r++ == 's';
				const double sw   = (w - 48) / 16, sh = bars ? 84 : 20;
				for (int k = 0; k < 16 && i < _all.size (); ++k, ++i) {
					_places[i] = Place { 24 + k * sw, y, sw, sh, bars ? Place::Bar : Place::Tie };
				}
				y += bars ? 90 : 48;
				continue;
			}
			const size_t n = *r ? in_row (*r++) : most;
			/* what is left out of the row: the tabs */
			std::vector<size_t> row;
			for (; i < _all.size () && row.size () < n; ++i) {
				if ((int) i != _tabs) {
					row.push_back (i);
				}
			}
			/* full rows begin at the left, the groups go in the middle */
			const double x = _own ? (w - row.size () * column ()) / 2 : 12;
			for (size_t k = 0; k < row.size (); ++k) {
				_places[row[k]] = Place { x + k * column (), y, column (), 104, Place::Knob };
			}
			y += row.empty () ? 0 : row_h;
		}
		_keys_y = y - 8;
		y += _keys.empty () ? 0 : keys_h + 14;
		set_design_size (w, _all.empty () && _meters.empty () ? 172 : _all.empty () ? y : _own ? y - 12 : y + 10);
	}

	void measure (size_t& h)
	{
		std::shared_ptr<Plugin> g = _pib->plugin ();
		for (auto& k : _keys) {
			k.second = (int) g->get_parameter (k.first);
			mix (h, k.second);
		}
		for (auto& m : _meters) {
			const double v = g->get_parameter (m.port);
			if (std::isfinite (v)) {
				/* a needle has some weight */
				if (m.look == Meter::Number) {
					/* others do not always say their range */
					m.value = v;
				} else {
					m.value += (std::max (m.lower, std::min (m.upper, v)) - m.value) * .5;
				}
			}
			mix (h, (int) lrint (m.value * (m.upper - m.lower > 4 ? 10 : 100)));
		}
	}

	int at (double x, double y) const
	{
		for (size_t i = 0; i < _all.size (); ++i) {
			Place const& p = _places[i];
			if (x >= p.x && x < p.x + p.w && y >= p.y && y < p.y + p.h) {
				return name_of (i).empty () ? -1 : i;
			}
		}
		return -1;
	}
	size_t tab_count () const { return _tabs < 0 ? 0 : _all[_tabs]->desc ().scale_points->size (); }
	int    tab_at (double x, double y) const
	{
		const int n = tab_count ();
		if (n == 0 || y < 10 || y > 34 || x < 8 || x >= design_width () - 8) {
			return -1;
		}
		return std::min (n - 1, (int) ((x - 8) / ((design_width () - 16) / n)));
	}
	/** the names in the order of their values */
	std::vector<std::pair<double, std::string> > tabs () const
	{
		std::vector<std::pair<double, std::string> > l;
		if (_tabs >= 0) {
			for (auto const& s : *_all[_tabs]->desc ().scale_points) {
				l.push_back (std::make_pair ((double) s.second, s.first));
			}
			std::sort (l.begin (), l.end ());
		}
		return l;
	}

	static std::string number (Meter const& m)
	{
		char b[64];
		if (m.name == "Note Number" || m.name == "Trigger Key") {
			static char const* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
			const int                n = (int) lrint (m.value);
			/* Logic calls 60 C3 */
			snprintf (b, sizeof (b), "%s%d", names[n % 12], n / 12 - 2);
			return b;
		}
		snprintf (b, sizeof (b), m.upper - m.lower > 1000 ? "%.0f%s" : m.upper - m.lower > 4 ? "%.1f%s" : "%.2f%s", m.value, m.unit.c_str ());
		return b;
	}

	/** a scale of 90 degrees with a needle, @p v 0 to 1 */
	void needle (cairo_t* cr, double x, double y, double w, double h, double v, std::vector<std::pair<double, std::string> > const& marks, std::string const& below)
	{
		const double cx = x + w / 2, cy = y + h + 24, r = h - 6;
		fill_rounded (cr, x, y, w, h, 8, 0x0d0e10ff);
		cairo_save (cr);
		rounded (cr, x, y, w, h, 8);
		cairo_clip (cr);
		auto angle = [] (double p) { return -M_PI * .75 + p * M_PI / 2; };
		cairo_new_path (cr);
		cairo_arc (cr, cx, cy, r, angle (0), angle (1));
		set_color (cr, 0x8a8a8aff);
		cairo_set_line_width (cr, 1.5);
		cairo_stroke (cr);
		for (auto const& m : marks) {
			const double a = angle (m.first);
			cairo_move_to (cr, cx + cos (a) * r, cy + sin (a) * r);
			cairo_line_to (cr, cx + cos (a) * (r - 7), cy + sin (a) * (r - 7));
			cairo_stroke (cr);
			text (cr, m.second, cx + cos (a) * (r + 11), cy + sin (a) * (r + 11), 10, 0xbbbbbbff, Center, 300, 0, Tabular);
		}
		const double a = angle (std::max (0., std::min (1., v)));
		cairo_move_to (cr, cx, cy);
		cairo_line_to (cr, cx + cos (a) * (r - 2), cy + sin (a) * (r - 2));
		set_color (cr, 0xff8a3cff);
		cairo_set_line_width (cr, 2);
		cairo_stroke (cr);
		cairo_restore (cr);
		text (cr, below, cx, y + h - 14, 13, 0xecececff, Center, 400, w - 20, Tabular);
	}

	void bar (cairo_t* cr, Meter const& m, double x, double y, double w)
	{
		const double name_w = 92, value_w = 58, bw = w - name_w - value_w - 12, bx = x + name_w + 6;
		text (cr, m.name, x + name_w, y + 8, 12, 0xbbbbbbff, Right, 300, name_w);
		text (cr, number (m), x + w, y + 8, 12, 0xecececff, Right, 400, value_w, Tabular);
		fill_rounded (cr, bx, y + 4, bw, 8, 3, 0x0d0e10ff);
		const double v = std::max (0., std::min (1., (m.value - m.lower) / (m.upper - m.lower)));
		switch (m.look) {
			case Meter::Reduction:
				fill_rect (cr, bx + bw * v, y + 4, bw * (1 - v), 8, 0xff8a3cff);
				break;
			case Meter::Balance: {
				const double zero = -m.lower / (m.upper - m.lower);
				fill_rect (cr, bx + bw * zero, y + 2, 1, 12, 0x8a8a8aff);
				fill_rect (cr, bx + bw * v - 2, y + 2, 4, 12, m.value < 0 && m.name == "Correlation" ? 0xe04a3fff : 0x4fa8ffff);
				break;
			}
			case Meter::Level:
				fill_rect (cr, bx, y + 4, bw * v, 8, m.value > 0 ? 0xe04a3fff : m.value > -6 ? 0xe8c33cff : 0x43c759ff);
				break;
			default:
				fill_rect (cr, bx, y + 4, bw * v, 8, 0x4fa8ffff);
				break;
		}
	}

	/** those of the Compressor and the Tuner */
	void gauge (cairo_t* cr, double w)
	{
		std::vector<std::pair<double, std::string> > marks;
		if (_tabs >= 0) {
			/* the first dB take more room, as in a VU */
			auto place = [] (double db) { return 1 - sqrt (std::max (0., -db) / 50); };
			static const int dbs[] = { 0, 1, 3, 6, 10, 20, 30, 50 };
			for (int d : dbs) {
				char b[8];
				snprintf (b, sizeof (b), "%d", d);
				marks.push_back (std::make_pair (place (-d), std::string (b)));
			}
			needle (cr, w / 2 - 130, _top, 260, 150, place (_meters[0].value), marks, number (_meters[0]));
			/* the input at one side and the output at the other */
			for (size_t i = 1; i < _meters.size () && i < 3; ++i) {
				Meter const& m = _meters[i];
				const double x = i == 1 ? w / 2 - 168 : w / 2 + 154, v = std::max (0., std::min (1., (m.value - m.lower) / (m.upper - m.lower)));
				fill_rounded (cr, x, _top, 14, 130, 3, 0x0d0e10ff);
				fill_rect (cr, x, _top + 130 * (1 - v), 14, 130 * v, m.value > 0 ? 0xe04a3fff : m.value > -6 ? 0xe8c33cff : 0x43c759ff);
				text (cr, m.name, x + 7, _top + 142, 11, 0xbbbbbbff, Center);
			}
			return;
		}
		static const int cents[] = { -50, -25, 0, 25, 50 };
		for (int c : cents) {
			char b[8];
			snprintf (b, sizeof (b), "%d", c);
			marks.push_back (std::make_pair ((c + 50) / 100., std::string (b)));
		}
		const double c = _meters.size () > 1 ? _meters[1].value : 0;
		needle (cr, w / 2 - 130, _top, 260, 150, (c + 50) / 100, marks, _meters.size () > 2 ? number (_meters[2]) : "");
		text (cr, number (_meters[0]), w / 2, _top + 96, 34, fabs (c) < 3 ? 0x43c759ff : 0xffffffff, Center, 500, 0, Display);
	}

	void paint (cairo_t* cr, double w, double h)
	{
		cairo_pattern_t* p = cairo_pattern_create_radial (0, 0, 0, 0, 0, 1);
		cairo_pattern_add_color_stop_rgb (p, 0, 0x2d / 255., 0x31 / 255., 0x38 / 255.);
		cairo_pattern_add_color_stop_rgb (p, 1, 0x17 / 255., 0x19 / 255., 0x1d / 255.);
		cairo_save (cr);
		cairo_translate (cr, w / 2, h / 2);
		cairo_scale (cr, w / M_SQRT2, h / M_SQRT2);
		cairo_set_source (cr, p);
		cairo_paint (cr);
		cairo_restore (cr);
		cairo_pattern_destroy (p);

		if (_all.empty () && _meters.empty ()) {
			text (cr, _("This plug-in has no controls"), w / 2, h / 2, 13, 0x8a8a8aff, Center);
		}
		if (_tabs >= 0) {
			const auto   l  = tabs ();
			const double tw = (w - 16) / l.size ();
			fill_rounded (cr, 8, 10, w - 16, 24, 5, 0x2b2b2bff);
			for (size_t i = 0; i < l.size (); ++i) {
				const bool on = fabs (_all[_tabs]->get_value () - l[i].first) < .5;
				if (on || _hover_tab == (int) i) {
					fill_rounded (cr, 8 + i * tw, 10, tw, 24, 5, on ? 0x2b64f9ff : 0x404040ff);
				}
				text (cr, l[i].second, 8 + (i + .5) * tw, 22, 11, 0xecececff, Center, on ? 500 : 300, tw - 6);
			}
		}
		if (_dial) {
			gauge (cr, w);
		} else {
			const double mw = (w - 48) / 2;
			for (size_t i = 0; i < _meters.size (); ++i) {
				bar (cr, _meters[i], 16 + (i % 2) * (mw + 16), _top + 4 + 26 * (i / 2), mw);
			}
		}
		for (size_t i = 0; i < _all.size (); ++i) {
			if ((int) i != _tabs) {
				control (cr, i);
			}
		}
		if (!_keys.empty ()) {
			keyboard (cr, w);
		}
		veil (cr, w, h);
	}

	/** the notes that the effect plays, on the 128 keys */
	void keyboard (cairo_t* cr, double w)
	{
		static const int black[] = { 0, 1, 0, 1, 0, 0, 1, 0, 1, 0, 1, 0 };
		const double     kw = (w - 32) / 75;
		/* first the white ones: the others are on top */
		for (int b = 0; b < 2; ++b) {
			int white = 0;
			for (int k = 0; k < 128; ++k) {
				white += black[k % 12] ? 0 : 1;
				if (black[k % 12] != b) {
					continue;
				}
				const size_t port = k / 22;
				const bool   on   = port < _keys.size () && (_keys[port].second >> (k % 22) & 1);
				if (b) {
					fill_rect (cr, 16 + (white - .3) * kw, _keys_y, kw * .6, keys_h * .6, on ? 0x43c759ff : 0x17191dff);
				} else {
					fill_rect (cr, 16 + (white - 1) * kw, _keys_y, kw - 1, keys_h, on ? 0x43c759ff : 0xc8c8c8ff);
				}
			}
		}
	}

	void control (cairo_t* cr, size_t i)
	{
		Control      c  = _all[i];
		const double cx = _places[i].x + column () / 2, y = _places[i].y, v = c->internal_to_interface (c->get_value ());
		const bool   hot = _hover == (int) i || _grab == (int) i;
		if (_places[i].look != Place::Knob) {
			step (cr, i, v, hot);
			return;
		}
		if (name_of (i).empty ()) {
			/* this pedal has no more knobs */
			return;
		}
		if (button (i)) {
			const bool on = c->get_value () > .5;
			fill_rounded (cr, cx - 38, y + 17, 76, 24, 5, on ? 0x2b64f9ff : hot ? 0x474747ff : 0x3a3a3aff);
			text (cr, name_of (i), cx, y + 29, 12, 0xecececff, Center, 300, 72);
			return;
		}
		if (c->desc ().toggled) {
			const bool on = c->get_value () > (c->lower () + c->upper ()) / 2;
			fill_rounded (cr, cx - 19, y + 18, 38, 22, 11, on ? 0x2b64f9ff : hot ? 0x4a4a4aff : 0x3a3a3aff);
			cairo_new_path (cr);
			cairo_arc (cr, on ? cx + 8 : cx - 8, y + 29, 9, 0, 2 * M_PI);
			set_color (cr, 0xf2f2f2ff);
			cairo_fill (cr);
			text (cr, on ? _("On") : _("Off"), cx, y + 73, 13, 0xecececff, Center, 400);
		} else if (choice (c)) {
			fill_rounded (cr, cx - 38, y + 17, 76, 24, 5, hot ? 0x474747ff : 0x3a3a3aff);
			text (cr, value_text (c), cx - 32, y + 29, 12, 0xecececff, Left, 300, 50);
			icon (cr, "sube_baja", cx + 22, y + 23, 12, 0xbbbbbbff);
		} else {
			knob (cr, cx - 29, y, 58, v, c->lower () < 0 && c->upper () > 0 && fabs (c->lower () + c->upper ()) < 1e-3, hot);
			text (cr, value_text (c), cx, y + 73, 13, 0xecececff, Center, 400, column () - 2, Tabular);
		}
		text (cr, name_of (i), cx, y + 96, 12, 0xbbbbbbff, Center, 300, column () - 4);
	}

	/** one of the 16 of a pattern: its value, or the switch that ties it to the
	 * next one */
	void step (cairo_t* cr, size_t i, double v, bool hot)
	{
		Place const& p = _places[i];
		if (p.look == Place::Tie) {
			fill_rounded (cr, p.x + 2, p.y + 2, p.w - 4, 12, 3, v > .5 ? 0xff8a3cff : hot ? 0x474747ff : 0x2b2b2bff);
			if (_midi && p.w > 40) {
				/* there are two rows of them */
				const std::string l = _all[i]->desc ().label;
				text (cr, l.substr (0, l.find (' ')), p.x + p.w / 2, p.y + 8, 9, v > .5 ? 0x000000ff : 0x8a8a8aff, Center);
			}
			return;
		}
		fill_rounded (cr, p.x + 2, p.y, p.w - 4, p.h, 3, 0x0d0e10ff);
		fill_rounded (cr, p.x + 2, p.y + p.h * (1 - v), p.w - 4, p.h * v, 3, hot ? 0x6fbaffff : 0x4fa8ffff);
		if (hot) {
			text (cr, value_text (_all[i]), p.x + p.w / 2, p.y + 10, 11, 0xffffffff, Center, 400, 0, Tabular);
		}
	}
	/** a bar of a pattern goes to where the mouse is; it may go on over the ones
	 * at its sides */
	void draw_step (double x, double y)
	{
		const double top = _places[_grab].y;
		for (size_t i = 0; i < _places.size (); ++i) {
			Place const& p = _places[i];
			if (p.look == Place::Bar && p.y == top && x >= p.x && x < p.x + p.w && (int) i != _grab) {
				touch (_all[_grab], false);
				_grab = i;
				touch (_all[_grab], true);
				break;
			}
		}
		Control c = _all[_grab];
		c->set_value (c->interface_to_internal (std::max (0., std::min (1., 1 - (y - top) / _places[_grab].h))), Controllable::NoGroup);
	}

	bool on_button_press_event (GdkEventButton* ev)
	{
		const double x = ev->x / scale (), y = ev->y / scale ();
		const int    t = tab_at (x, y);
		if (t >= 0) {
			if (ev->button == 1 && ev->type == GDK_BUTTON_PRESS) {
				_all[_tabs]->set_value (tabs ()[t].first, Controllable::NoGroup);
			}
			return true;
		}
		const int i = at (x, y);
		if (i < 0) {
			return true;
		}
		Control c = _all[i];
		if (ev->button == 3 && !button (i)) {
			ask (*this, name_of (i), value_text (c), [c] (std::string const& s) {
				if (!s.empty ()) {
					c->set_value (std::max (c->lower (), std::min (c->upper (), atof (s.c_str ()))), Controllable::NoGroup);
				}
			});
		} else if (ev->button != 1) {
			return true;
		} else if (button (i)) {
			if (ev->type == GDK_BUTTON_PRESS) {
				_pressed = c;
				c->set_value (1, Controllable::NoGroup);
			}
		} else if (c->desc ().toggled) {
			if (ev->type == GDK_BUTTON_PRESS) {
				c->set_value (c->get_value () > (c->lower () + c->upper ()) / 2 ? c->lower () : c->upper (), Controllable::NoGroup);
			}
		} else if (choice (c)) {
			if (ev->type == GDK_BUTTON_PRESS && c->desc ().scale_points) {
				/* scale_points is sorted by name: a menu goes by value */
				std::vector<std::pair<double, std::string> > l;
				for (auto const& s : *c->desc ().scale_points) {
					l.push_back (std::make_pair ((double) s.second, s.first));
				}
				std::sort (l.begin (), l.end ());
				Gtk::Menu* m = fresh (_menu);
				for (auto const& s : l) {
					const double v = s.first;
					check_item (*m, s.second, fabs (c->get_value () - v) < 1e-6, [c, v] () { c->set_value (v, Controllable::NoGroup); });
				}
				popup_below (*m, *this, _places[i].x + column () / 2 - 38, _places[i].y + 41);
			}
		} else if (ev->type == GDK_2BUTTON_PRESS || (ev->state & GDK_MOD1_MASK)) {
			if (_grab >= 0) {
				touch (_all[_grab], false);
				_grab = -1;
			}
			c->set_value (c->normal (), Controllable::NoGroup);
		} else if (ev->type == GDK_BUTTON_PRESS) {
			_grab = i;
			_y    = y;
			_v    = c->internal_to_interface (c->get_value ());
			touch (c, true);
			if (_places[i].look == Place::Bar) {
				draw_step (x, y);
			}
		}
		return true;
	}
	bool on_button_release_event (GdkEventButton*)
	{
		if (_pressed) {
			_pressed->set_value (0, Controllable::NoGroup);
			_pressed.reset ();
		}
		if (_grab >= 0) {
			touch (_all[_grab], false);
			_grab = -1;
		}
		return true;
	}
	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		const double x = ev->x / scale (), y = ev->y / scale ();
		if (_grab >= 0 && _places[_grab].look == Place::Bar) {
			draw_step (x, y);
			return true;
		}
		if (_grab >= 0) {
			Control c = _all[_grab];
			c->set_value (c->interface_to_internal (std::max (0., std::min (1., _v + (_y - y) * .8 / 127 * (ev->state & GDK_SHIFT_MASK ? .15 : 1)))), Controllable::NoGroup);
			return true;
		}
		const int i = at (x, y), t = tab_at (x, y);
		if (i != _hover || t != _hover_tab) {
			_hover     = i;
			_hover_tab = t;
			queue_draw ();
		}
		return false;
	}
	bool on_leave_notify_event (GdkEventCrossing*)
	{
		_hover     = -1;
		_hover_tab = -1;
		queue_draw ();
		return false;
	}

	std::vector<Meter>         _meters;
	std::vector<Place>         _places;
	/** one of ours: wider, and its controls may go in groups */
	bool                       _own;
	/** a MIDI effect; the ports that tell which keys sound, and what they say */
	bool                       _midi;
	std::vector<std::pair<uint32_t, int> > _keys;
	double                     _keys_y;
	Control                    _pressed;
	/** Pedalboard */
	bool                       _board;
	/** with a needle instead of bars */
	bool                       _dial;
	double                     _top;
	int                        _tabs, _hover, _grab, _hover_tab;
	double                     _y, _v;
	std::unique_ptr<Gtk::Menu> _menu;
};

PluginControls::Face*
PluginControls::knobs (std::shared_ptr<PlugInsertBase> p)
{
	return new Knobs (p);
}

} // namespace Logic
