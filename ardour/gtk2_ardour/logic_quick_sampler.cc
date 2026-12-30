/*
 * OpenLogic - the window of Quick Sampler
 *
 * The places are those of Logic Pro 13 at 100 %, counted from below the header.
 * See docs/quick-sampler.md
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstring>

#include <glibmm/convert.h>
#include <glibmm/miscutils.h>

#ifdef PLATFORM_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define ENABLE_SNDFILE_WINDOWS_PROTOTYPES 1
#endif
#include <sndfile.h>

#include "ardour/automation_control.h"
#include "ardour/lv2_plugin.h"
#include "ardour/plugin_insert.h"
#include "ardour/session.h"

#include "logic_dialogs.h"
#include "logic_menus.h"
#include "logic_plugin_face.h"
#include "logic_plugins.h"

#include "../libs/plugins/a-quicksampler.lv2/params.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace QuickSampler;

namespace Logic {

namespace {

const Color yellow = 0xffc400ff, blue = 0x0a9bffff, label_c = 0x99a4abff, white = 0xe6ebeeff;

char const* const filter_names[] = {
	"LP 6dB Lush", "LP 6dB Lush (Fat)", "LP 12dB Lush", "LP 12dB Lush (Fat)", "LP 12dB Creamy", "LP 12dB Sharp", "LP 12dB Gritty", "LP 18dB Lush", "LP 18dB Lush (Fat)", "LP 24dB Lush", "LP 24dB Lush (Fat)", "LP 24dB Edgy",
	"BP 6dB Creamy", "BP 6dB Sharp", "BP 6dB Gritty", "BP 12dB Edgy",
	"HP 6dB Sharp", "HP 12dB Creamy", "HP 12dB Gritty", "HP 24dB Edgy",
	"BR 6dB Creamy", "Peak Creamy"
};
char const* const wave_names[]   = { "Sine", "Triangle", "Saw", "Square", "Random", "Random Smooth" };
char const* const loop_names[]   = { "No Loop", "Forward", "Reverse", "Alternate" };
char const* const voice_names[]  = { "Mono", "1", "2", "3", "4", "5", "6", "7", "8", "16", "32", "64" };
char const* const env_names[2][4] = { { "AD", "AR", "ADSR", "AHDSR" }, { "AD", "A", "ADS", "AHDS" } };
char const* const source_names[] = { "None", "Maximum", "Random", "LFO 1", "LFO 2", "Pitch Envelope", "Filter Envelope", "Amp Envelope", "Key", "Velocity", "Velocity Inverted", "Pitch Bend", "Aftertouch", "Mod Wheel" };
char const* const target_names[] = {
	"None", "Sample Start", "Sample End", "Loop Start", "Loop End", "Loop Position", "Flex Speed",
	"Pitch", "Glide Time", "Filter Cutoff", "Filter Resonance", "Filter Drive", "Volume", "Pan",
	"LFO 1 Rate", "LFO 1 Fade", "LFO 1 Phase", "LFO 2 Rate", "LFO 2 Fade", "LFO 2 Phase",
	"Pitch Env Attack", "Pitch Env Hold", "Pitch Env Decay", "Pitch Env Release", "Filter Env Attack", "Filter Env Hold", "Filter Env Decay", "Filter Env Release",
	"Amp Env Attack", "Amp Env Hold", "Amp Env Decay", "Amp Env Release", "All Env Time Stages"
};
/** when it is chosen there is little room */
char const* const target_short[] = {
	"\u2013", "Smp Start", "Smp End", "Loop Start", "Loop End", "Loop Pos", "Flex Speed", "Pitch", "Glide", "Filter Cutoff", "Flt Res", "Flt Drive", "Volume", "Pan",
	"LFO1 Rate", "LFO1 Fade", "LFO1 Phase", "LFO2 Rate", "LFO2 Fade", "LFO2 Phase", "Pitch A", "Pitch H", "Pitch D", "Pitch R", "Filter A", "Filter H", "Filter D", "Filter R", "Amp A", "Amp H", "Amp D", "Amp R", "All Env"
};

std::string
source_name (int i)
{
	if (i <= ModWheel) {
		return source_names[std::max (0, i)];
	}
	const int cc = i - ModWheel + 1;
	return string_compose ("CC #%1%2", cc, cc == 7 ? " (Volume)" : cc == 10 ? " (Pan)" : cc == 11 ? " (Expression)" : "");
}

/** as in Logic, C3 is the 60 */
std::string
key_text (int k)
{
	static char const* const n[] = { "C", "C\u266f", "D", "D\u266f", "E", "F", "F\u266f", "G", "G\u266f", "A", "A\u266f", "B" };
	return string_compose ("%1 %2", n[k % 12], k / 12 - 2);
}

std::string
format (char const* f, double v)
{
	char s[48];
	snprintf (s, sizeof (s), f, v);
	return s;
}

} // namespace

class PluginControls::Sampler : public PluginControls::Face
{
public:
	Sampler (std::shared_ptr<PlugInsertBase> p)
		: Face (p, 1026, 770 - O)
		, _plugin (std::dynamic_pointer_cast<LV2Plugin> (p->plugin ()))
		, _page (0)
		, _hover (-1)
		, _grab (-1)
		, _y (0)
		, _v (0)
		, _key (0)
		, _head (-1)
		, _from (0)
		, _to (1)
		, _tall (1)
	{
		for (int i = 0; i < n_params; ++i) {
			_c[i] = std::dynamic_pointer_cast<AutomationControl> (p->control (Evoral::Parameter (PluginAutomation, 0, first_port + i)));
			if (_c[i]) {
				_all.push_back (_c[i]);
			}
		}
		if (_plugin) {
			for (auto const& d : _plugin->get_supported_properties (false)) {
				if (d.second.datatype == Variant::PATH) {
					_key = d.first;
				}
			}
		}
		std::vector<Gtk::TargetEntry> t;
		t.push_back (Gtk::TargetEntry ("text/uri-list"));
		drag_dest_set (t, Gtk::DEST_DEFAULT_ALL, Gdk::ACTION_COPY);
		signal_drag_data_received ().connect (sigc::mem_fun (*this, &Sampler::dropped));
		lay_out ();
	}

	/** what is not a control: the file, and where it plays */
	void poll ()
	{
		Face::poll ();
		if (!_plugin) {
			return;
		}
		const Variant     v    = _key ? _plugin->get_property_value (_key) : Variant ();
		const std::string file = v.type () == Variant::PATH ? v.get_path () : std::string ();
		if (file != _file) {
			_file = file;
			read_wave ();
			lay_out ();
			queue_draw ();
		}
		const double head = _plugin->get_parameter (first_port - 1);
		if (head != _head) {
			_head = head;
			queue_draw ();
		}
	}

private:
	static constexpr double O          = 102; ///< the first line, of the window of Logic
	static constexpr int    first_port = 5;
	static constexpr double X0 = 29, X1 = 998, Y0 = 167 - O, Y1 = 369 - O; ///< the wave
	enum Kind { Knob, Text, Toggle, Choice, Marker, Slider, Velocity, Point, Button };
	/** something that is under the pointer */
	struct Spot {
		Kind        kind;
		double      x, y, w, h;
		int         param;
		std::string label;
	};
	/** what is not a control */
	enum { TabClassic = 1000, TabOneShot, TabSlice, TabRecorder, FileMenu, PageLfo1, PageLfo2, PageMatrix, FilterPower, Lfo1Power, Lfo2Power, Gear, ZoomTall, ZoomWide };

	double get (int i) const { return _c[i] ? _c[i]->get_value () : defaults[i]; }
	bool   on (int i) const { return get (i) > .5; }
	void   put (int i, double v)
	{
		if (_c[i]) {
			_c[i]->set_value (std::max (_c[i]->lower (), std::min (_c[i]->upper (), v)), Controllable::NoGroup);
		}
	}
	/** the times go slowly at first: the third part of the way is a tenth of a second or so */
	static bool time_like (int i)
	{
		for (int e : { P_penv_type, P_fenv_type, P_aenv_type }) {
			if (i == e + 1 || i == e + 2 || i == e + 3 || i == e + 5) {
				return true;
			}
		}
		return i == P_glide || i == P_lfo1_fade || i == P_lfo2_fade;
	}
	double unit (int i) const
	{
		if (!_c[i]) {
			return 0;
		}
		const double lo = _c[i]->lower (), hi = _c[i]->upper (), v = get (i);
		return i == P_lfo1_rate || i == P_lfo2_rate ? log (v / lo) / log (hi / lo) : time_like (i) ? cbrt ((v - lo) / (hi - lo)) : (v - lo) / (hi - lo);
	}
	void put_unit (int i, double u)
	{
		if (!_c[i]) {
			return;
		}
		u               = std::max (0., std::min (1., u));
		const double lo = _c[i]->lower (), hi = _c[i]->upper ();
		double       v = i == P_lfo1_rate || i == P_lfo2_rate ? lo * pow (hi / lo, u) : time_like (i) ? lo + (hi - lo) * u * u * u : lo + (hi - lo) * u;
		put (i, _c[i]->desc ().integer_step ? rint (v) : v);
	}

	std::string value (int i) const
	{
		const double v = get (i);
		switch (i) {
			case P_lfo1_rate: case P_lfo2_rate: return format ("%.2fHz", v);
			case P_lfo1_beat: case P_lfo2_beat: return beat_names[(int) v];
			case P_lfo1_phase: case P_lfo2_phase: return format ("%.0f\u00b0", v);
			case P_coarse: return format (v ? "%+.0f" : "%.0f", v);
			case P_fine: return format (v ? "%+.0f cent" : "%.0f cent", v);
			case P_pitch_depth: return format ("%.0f cent", v);
			case P_volume: return v <= -60 ? "-60 dB" : format (v > 0 ? "+%.1f dB" : "%.1f dB", v);
			case P_tune: return format ("%.0f c", v);
			case P_bend: return format ("%.0f", v);
			case P_root: return key_text ((int) v);
			case P_aenv_vel: return format ("%.1f", v);
			case P_filter_depth: return format (v ? "%+.1f %%" : "%.0f %%", v);
			default: break;
		}
		if (time_like (i)) {
			return format ("%.0f ms", v);
		}
		for (int k = 0; k < 4; ++k) {
			if (i == P_mod1_amount + 3 * k) {
				return amount (v, (int) get (i + 1));
			}
		}
		if (i == P_lfo1_amount || i == P_lfo2_amount) {
			return amount (v, (int) get (i + 2));
		}
		return format (v && _c[i] && _c[i]->lower () < 0 ? "%+.1f %%" : "%.1f %%", v);
	}
	static std::string amount (double v, int target)
	{
		return target == Pitch ? format ("%.0f cent", v * 12) : format (v ? "%+.1f %%" : "%.0f %%", v);
	}

	int lfo (int param) const { return param + (_page == 1 ? P_lfo2_on - P_lfo1_on : 0); }

	/** all that can be touched now */
	void lay_out ()
	{
		_spots.clear ();
		auto knob = [&] (double x, double y, int p, char const* l) { _spots.push_back ({ Knob, x - 27, y - O - 27, 54, 54, p, l }); };
		auto put  = [&] (Kind k, double x, double y, double w, double h, int p) { _spots.push_back ({ k, x, y - O, w, h, p, "" }); };
		const bool classic = !on (P_mode);

		put (Button, 9, 110, 92, 28, TabClassic);
		put (Button, 103, 110, 92, 28, TabOneShot);
		put (Button, 414, 112, 300, 24, FileMenu);
		put (Button, 919, 113, 25, 22, ZoomTall);
		put (Button, 945, 113, 25, 22, ZoomWide);
		put (Button, 980, 113, 34, 22, Gear);
		if (!_file.empty ()) {
			put (Text, 86, 404, 40, 22, P_root);
			put (Text, 132, 404, 36, 22, P_tune);
			put (Toggle, 285, 404, 80, 22, P_reverse);
			if (classic) {
				put (Choice, 428, 404, 80, 22, P_loop);
			}
		}

		put (Button, 5, 444, 18, 24, Lfo1Power);
		put (Button, 23, 444, 64, 28, PageLfo1);
		put (Button, 91, 444, 18, 24, Lfo2Power);
		put (Button, 109, 444, 64, 28, PageLfo2);
		put (Button, 175, 444, 112, 28, PageMatrix);
		if (_page < 2) {
			knob (52, 539, lfo (on (lfo (P_lfo1_sync)) ? P_lfo1_beat : P_lfo1_rate), "Rate");
			put (Toggle, 87, 527, 24, 22, lfo (P_lfo1_sync));
			put (Toggle, 110, 485, 71, 22, lfo (P_lfo1_fade_out));
			knob (145, 539, lfo (P_lfo1_fade), "");
			knob (235, 539, lfo (P_lfo1_phase), "Phase");
			put (Choice, 18, 595, 70, 22, lfo (P_lfo1_wave));
			put (Toggle, 18, 619, 70, 22, lfo (P_lfo1_unipolar));
			put (Toggle, 110, 619, 68, 22, lfo (P_lfo1_mono));
			put (Toggle, 217, 619, 37, 22, lfo (P_lfo1_key));
			put (Text, 14, 692, 78, 22, lfo (P_lfo1_amount));
			put (Choice, 100, 692, 90, 22, lfo (P_lfo1_via));
			put (Choice, 194, 692, 90, 22, lfo (P_lfo1_target));
			put (Slider, 14, 724, 262, 22, lfo (P_lfo1_amount));
		} else {
			for (int i = 0; i < 4; ++i) {
				const double y = 540 + 63 * i;
				put (Choice, 10, y - 11, 110, 22, P_mod1_source + 3 * i);
				put (Text, 122, y - 11, 60, 22, P_mod1_amount + 3 * i);
				put (Choice, 184, y - 11, 96, 22, P_mod1_target + 3 * i);
				put (Slider, 14, y + 13, 262, 20, P_mod1_amount + 3 * i);
			}
		}

		knob (333, 539, P_coarse, "Coarse");
		knob (412, 539, P_fine, "Fine");
		knob (489, 539, P_glide, "Glide");
		knob (333, 628, P_pitch_depth, "Env Depth");
		put (Toggle, 394, 619, 37, 22, P_key_tracking);
		put (Choice, 468, 618, 42, 22, P_bend);
		put (Button, 538, 446, 22, 22, FilterPower);
		if (on (P_filter_on)) {
			put (Choice, 660, 446, 116, 22, P_filter_type);
			knob (580, 539, P_cutoff, "Cutoff");
			knob (658, 539, P_reso, "Reso");
			knob (735, 539, P_drive, "Drive");
			knob (580, 628, P_filter_depth, "Env Depth");
			knob (735, 628, P_keyscale, "Keyscale");
		}
		knob (845, 539, P_pan, "Pan");
		put (Choice, 938, 511, 44, 22, P_polyphony);
		knob (902, 628, P_volume, "Volume");

		for (int e = 0; e < 3; ++e) {
			const double x = 289 + 246 * e;
			const int    p = env (e), t = (int) get (p);
			put (Choice, x + 82, 750, 52, 20, p);
			put (Velocity, x + 217, 684, 22, 74, p + 6);
			if (e == 1 && !on (P_filter_on)) {
				continue;
			}
			put (Text, x + 2, 669, 66, 18, p + 1);
			if (t == LogicEnv_AHDSR) {
				put (Text, x + 72, 669, 66, 18, p + 2);
			}
			if (t != LogicEnv_AR) {
				put (Text, x + 143, 669, 66, 18, p + 3);
			}
			if (t >= LogicEnv_ADSR) {
				put (Text, x + 2, 752, 70, 18, p + 4);
			}
			if (t != LogicEnv_AD && classic) {
				put (Text, x + 143, 752, 66, 18, p + 5);
			}
		}

		if (!_file.empty ()) {
			put (Marker, 9, 371, 20, 21, P_start);
			_spots.back ().x = std::max (9., x_of (get (P_start)) - 20);
			put (Marker, 998, 371, 20, 21, P_end);
			_spots.back ().x = std::min (998., x_of (get (P_end)));
			const bool   loop = classic && get (P_loop) > 0;
			const double fy   = loop ? 168 : 145;
			put (Marker, 9, fy, 20, 21, P_fade_in);
			_spots.back ().x = std::max (9., x_of (get (P_start) + get (P_fade_in) * played ()) - 20);
			put (Marker, 998, fy, 20, 21, P_fade_out);
			_spots.back ().x = std::min (998., x_of (get (P_end) - get (P_fade_out) * played ()));
			if (loop) {
				put (Marker, 9, 146, 20, 21, P_loop_start);
				_spots.back ().x = std::max (9., x_of (get (P_loop_start)) - 20);
				put (Marker, 998, 146, 20, 21, P_loop_end);
				_spots.back ().x = std::min (998., x_of (get (P_loop_end)));
				put (Marker, 987, 350, 21, 21, P_crossfade);
				_spots.back ().x = x_of (get (P_loop_end) - get (P_crossfade) * (get (P_loop_end) - get (P_loop_start))) - 11;
			}
		}
	}
	enum { LogicEnv_AD, LogicEnv_AR, LogicEnv_ADSR, LogicEnv_AHDSR };
	static int env (int e) { return e == 0 ? P_penv_type : e == 1 ? P_fenv_type : P_aenv_type; }
	double     played () const { return std::max (1e-6, get (P_end) - get (P_start)); }

	/* ---- the wave ---- */

	double x_of (double part) const { return X0 + (part - _from) / (_to - _from) * (X1 - X0); }
	double part_at (double x) const { return _from + (x - X0) / (X1 - X0) * (_to - _from); }

	/** The lowest and the highest of each piece: enough to go eight times nearer */
	void read_wave ()
	{
		_wave.clear ();
		_seconds = 0;
		_from    = 0;
		_to      = 1;
		_tall    = 1;
		if (_file.empty ()) {
			return;
		}
		SF_INFO info;
		memset (&info, 0, sizeof (info));
#ifdef PLATFORM_WINDOWS
		gunichar2* w = g_utf8_to_utf16 (_file.c_str (), -1, 0, 0, 0);
		SNDFILE*   f = w ? sf_wchar_open ((wchar_t const*) w, SFM_READ, &info) : 0;
		g_free (w);
#else
		SNDFILE* f = sf_open (_file.c_str (), SFM_READ, &info);
#endif
		if (!f) {
			return;
		}
		if (info.frames > 0 && info.channels > 0 && info.samplerate > 0) {
			_seconds            = info.frames / (double) info.samplerate;
			const size_t pieces = std::min<sf_count_t> (info.frames, (X1 - X0) * 8);
			_wave.assign (pieces, std::make_pair (1e9f, -1e9f));
			std::vector<float> buf (4096 * info.channels);
			sf_count_t         at = 0, got;
			while ((got = sf_readf_float (f, buf.data (), 4096)) > 0) {
				for (sf_count_t i = 0; i < got; ++i, ++at) {
					auto& p = _wave[std::min<size_t> (pieces - 1, at * pieces / info.frames)];
					float s = 0;
					for (int c = 0; c < info.channels; ++c) {
						s += buf[i * info.channels + c] / info.channels;
					}
					p.first  = std::min (p.first, s);
					p.second = std::max (p.second, s);
				}
			}
		}
		sf_close (f);
	}

	void wave (cairo_t* cr)
	{
		const double mid = (Y0 + 18 + Y1 - 8) / 2 + 1, half = 80 * _tall;
		const bool   loop = !on (P_mode) && get (P_loop) > 0;
		const double a = x_of (get (P_loop_start)), b = x_of (get (P_loop_end));
		cairo_save (cr);
		cairo_rectangle (cr, X0, Y0, X1 - X0, Y1 - Y0);
		cairo_clip (cr);
		if (loop) {
			fill_rect (cr, a, Y0, b - a, Y1 - Y0, 0xffc40048);
		}
		/* seconds */
		const double span = _seconds * (_to - _from);
		double       step = .1;
		for (double s : { .001, .002, .005, .01, .02, .05, .1, .2, .5, 1., 2., 5., 10., 20., 60. }) {
			step = s;
			if (span / s <= 21) {
				break;
			}
		}
		for (double t = ceil (_from * _seconds / step) * step; _seconds > 0 && t < _to * _seconds; t += step) {
			const double x = x_of (t / _seconds);
			fill_rect (cr, rint (x), Y0, 1, 15, 0x4d9fd070);
			text (cr, format (step < .01 ? "%.3fs" : step < .1 ? "%.2fs" : "%.1fs", t), x + 3, Y0 + 9, 10.5, 0x5fa8d4b0);
			for (int k = 1; k < 4; ++k) {
				fill_rect (cr, rint (x_of ((t + step * k / 4) / _seconds)), Y0, 1, k == 2 ? 6 : 4, 0x4d9fd060);
			}
		}
		if (!_wave.empty ()) {
			auto draw = [&] (Color c) {
				cairo_new_path (cr);
				std::vector<double> low;
				for (double x = X0; x < X1; x += 1) {
					const size_t i = std::max (0., part_at (x) * _wave.size ()), j = std::max<size_t> (i + 1, part_at (x + 1) * _wave.size ());
					float        lo = 1e9, hi = -1e9;
					for (size_t k = i; k < std::min (j, _wave.size ()); ++k) {
						lo = std::min (lo, _wave[k].first);
						hi = std::max (hi, _wave[k].second);
					}
					if (hi < lo) {
						lo = hi = 0;
					}
					cairo_line_to (cr, x, mid - hi * half - .5);
					low.push_back (mid - lo * half + .5);
				}
				for (size_t i = low.size (); i-- > 0;) {
					cairo_line_to (cr, X0 + i, low[i]);
				}
				cairo_close_path (cr);
				set_color (cr, c);
				cairo_fill (cr);
			};
			draw (blue);
			if (loop) {
				cairo_save (cr);
				cairo_rectangle (cr, a, Y0, b - a, Y1 - Y0);
				cairo_clip (cr);
				draw (yellow);
				cairo_restore (cr);
			}
		}
		/* what is not played */
		const double s = x_of (get (P_start)), e = x_of (get (P_end));
		fill_rect (cr, X0, Y0, s - X0, Y1 - Y0, 0x00101cb0);
		fill_rect (cr, e, Y0, X1 - e, Y1 - Y0, 0x00101cb0);
		/* fades */
		cairo_set_line_width (cr, 1);
		set_color (cr, 0xd0d0d0c0);
		for (int k = 0; k < 2; ++k) {
			const double w = get (k ? P_fade_out : P_fade_in) * (e - s), x = k ? e : s;
			if (w > 1) {
				cairo_move_to (cr, x, Y1);
				cairo_line_to (cr, x + (k ? -w : w), Y0);
				cairo_stroke (cr);
			}
		}
		const double cross = get (P_crossfade) * (b - a);
		if (loop && cross > 1) {
			cairo_move_to (cr, b - cross, Y0);
			cairo_line_to (cr, b, Y1);
			cairo_move_to (cr, b - cross, Y1);
			cairo_line_to (cr, b, Y0);
			cairo_stroke (cr);
		}
		/* the bar of what is seen */
		fill_rounded (cr, X0 + 4, Y1 - 12, X1 - X0 - 8, 7, 3.5, 0x00203480);
		if (_to - _from < .999) {
			fill_rounded (cr, X0 + 4 + _from * (X1 - X0 - 8), Y1 - 12, (_to - _from) * (X1 - X0 - 8), 7, 3.5, 0x3d86b0c0);
		}
		if (_head >= 0) {
			fill_rect (cr, rint (x_of (_head)), Y0, 1, Y1 - Y0, 0xffffffff);
		}
		cairo_restore (cr);
		fill_rect (cr, rint (s), Y0, 1, Y1 - Y0, blue);
		fill_rect (cr, rint (e), Y0, 1, Y1 - Y0, blue);
		if (loop) {
			fill_rect (cr, rint (a), Y0 - 21, 1, Y1 - Y0 + 21, yellow);
			fill_rect (cr, rint (b), Y0 - 21, 1, Y1 - Y0 + 21, yellow);
		}
		text (cr, key_text ((int) get (P_root)), std::max (33., s + 4), 382 - O, 12.5, blue, Left, 400);
	}

	void marker (cairo_t* cr, Spot const& s, bool lit)
	{
		const bool  loop = s.param == P_loop_start || s.param == P_loop_end, ends = s.param == P_start || s.param == P_end, right = s.param == P_end || s.param == P_loop_end || s.param == P_fade_out;
		const Color c    = loop ? yellow : ends ? blue : 0xb4b4b4ff;
		fill_rounded (cr, s.x, s.y, s.w, s.h, 2, lit ? (c | 0x20202000) : c);
		const double x = s.x + s.w / 2, y = s.y + s.h / 2, k = right ? -1 : 1;
		set_color (cr, 0x101010ff);
		cairo_set_line_width (cr, 1.6);
		cairo_new_path (cr);
		if (ends) {
			cairo_move_to (cr, x - 2.5 * k, y - 4.5);
			cairo_line_to (cr, x + 2.5 * k, y);
			cairo_line_to (cr, x - 2.5 * k, y + 4.5);
		} else if (loop) {
			if (right) {
				cairo_arc (cr, x, y, 4.5, -M_PI / 2, M_PI / 2);
			} else {
				cairo_arc_negative (cr, x, y, 4.5, -M_PI / 2, M_PI / 2);
			}
			cairo_move_to (cr, x + 4.5 * k, y - 4.5);
			cairo_line_to (cr, x, y - 4.5);
			cairo_move_to (cr, x + 4.5 * k, y + 4.5);
			cairo_line_to (cr, x, y + 4.5);
		} else if (s.param == P_crossfade) {
			cairo_move_to (cr, x - 5, y - 5);
			cairo_line_to (cr, x + 5, y + 5);
			cairo_move_to (cr, x + 5, y - 5);
			cairo_line_to (cr, x - 5, y + 5);
		} else {
			cairo_move_to (cr, x - 5.5, y + 5.5 * k);
			cairo_line_to (cr, x + 5.5, y - 5.5 * k);
		}
		cairo_stroke (cr);
	}

	/* ---- pieces ---- */

	void round_knob (cairo_t* cr, double x, double y, int p, bool lit)
	{
		static const double a0 = 2.09, a1 = 2 * M_PI + 1.05; /* from 7 to 5 o'clock */
		const double        u = unit (p), a = a0 + (a1 - a0) * u;
		const bool          two = _c[p] && _c[p]->lower () < 0 && p != P_volume;
		const bool          lfo = p == P_lfo1_phase || p == P_lfo2_phase;
		cairo_pattern_t*    g = cairo_pattern_create_linear (0, y - 26, 0, y + 26);
		cairo_pattern_add_color_stop_rgb (g, 0, lit ? .32 : .28, lit ? .39 : .35, lit ? .43 : .39);
		cairo_pattern_add_color_stop_rgb (g, 1, .20, .27, .31);
		cairo_new_path (cr);
		cairo_arc (cr, x, y, 25.5, 0, 2 * M_PI);
		cairo_set_source (cr, g);
		cairo_fill_preserve (cr);
		cairo_pattern_destroy (g);
		set_color (cr, 0x141d23ff);
		cairo_set_line_width (cr, 1.2);
		cairo_stroke (cr);
		const double from = two ? (a0 + a1) / 2 : a0;
		if (!lfo && p != P_volume && fabs (a - from) > .02) {
			cairo_new_path (cr);
			cairo_arc (cr, x, y, 27.5, std::min (a, from), std::max (a, from));
			set_color (cr, yellow);
			cairo_set_line_width (cr, 3.6);
			cairo_stroke (cr);
		}
		/* the phase goes all around, from below */
		const double n = lfo ? M_PI / 2 + 2 * M_PI * u : a;
		cairo_new_path (cr);
		cairo_move_to (cr, x + 3 * cos (n), y + 3 * sin (n));
		cairo_line_to (cr, x + 27 * cos (n), y + 27 * sin (n));
		set_color (cr, yellow);
		cairo_set_line_width (cr, 1.6);
		cairo_stroke (cr);
	}

	/** two small arrows, of what opens a menu */
	void arrows (cairo_t* cr, double x, double y, Color c)
	{
		set_color (cr, c);
		cairo_set_line_width (cr, 1.3);
		cairo_new_path (cr);
		for (int k = -1; k <= 1; k += 2) {
			cairo_move_to (cr, x - 3.5, y + 2 * k);
			cairo_line_to (cr, x, y + 5.5 * k);
			cairo_line_to (cr, x + 3.5, y + 2 * k);
		}
		cairo_stroke (cr);
	}
	void choice (cairo_t* cr, std::string const& s, double x, double y, Align a = Center, double size = 14, Color c = yellow, double max = 0)
	{
		const double w = std::min (max > 0 ? max : 1e4, text_width (s, size)), left = a == Center ? x - (w + 12) / 2 : a == Right ? x - w - 12 : x;
		text (cr, s, left, y, size, c, Left, 300, max);
		arrows (cr, left + w + 8, y, c);
	}
	void button (cairo_t* cr, std::string const& s, double x, double y, double w, double h, Color back, Color c)
	{
		fill_rounded (cr, x, y, w, h, 2, back);
		text (cr, s, x + w / 2, y + h / 2, 14, c, Center);
	}
	void power (cairo_t* cr, double x, double y, bool lit)
	{
		set_color (cr, lit ? blue : 0x8c979eff);
		cairo_set_line_width (cr, 1.5);
		cairo_new_path (cr);
		cairo_arc (cr, x, y, 5.5, -M_PI / 2 + .6, 1.5 * M_PI - .6);
		cairo_new_sub_path (cr);
		cairo_move_to (cr, x, y - 7.5);
		cairo_line_to (cr, x, y - 1);
		cairo_stroke (cr);
	}
	void lfo_wave (cairo_t* cr, double x, double y, int w)
	{
		cairo_new_path (cr);
		for (int i = 0; i <= 64; ++i) {
			static const double r[] = { .2, -.7, .9, -.3, .5, .5 };
			const double        t = i / 32., f = t - floor (t), q = t * 2;
			const int           k = std::min (4, (int) q);
			const double        v = w == 0 ? sin (2 * M_PI * t) : w == 1 ? (f < .25 ? 4 * f : f < .75 ? 2 - 4 * f : 4 * f - 4) : w == 2 ? 1 - 2 * f : w == 3 ? (f < .5 ? 1 : -1) : w == 4 ? r[k] : r[k] + (r[k + 1] - r[k]) * (.5 - .5 * cos (M_PI * (q - k)));
			cairo_line_to (cr, x + i / 2., y - 5.5 * v);
		}
		set_color (cr, yellow);
		cairo_set_line_width (cr, 1.2);
		cairo_stroke (cr);
	}

	void envelope (cairo_t* cr, int e)
	{
		const double x = 289 + 246 * e, top = 692 - O, low = 748 - O;
		const int    p = env (e), t = (int) get (p);
		const bool   classic = !on (P_mode), dim = e == 1 && !on (P_filter_on);
		const Color  c = dim ? 0x0a9bff80 : blue, off = 0x2a6d94ff;
		auto         stage = [&] (char const* n, double tx, double ty, int q, bool there) {
			const bool lit = there && (_hover_param == q || _grab_param == q);
			text (cr, std::string (n) + ": " + (there ? q == p + 4 ? format ("%.1f %%", get (q)) : value (q) : std::string ("\u2014")), tx, ty - O, 12, lit ? white : there ? c : off, Left, 300, 76);
		};
		stage ("A", x + 4, 678, p + 1, true);
		stage ("H", x + 74, 678, p + 2, t == LogicEnv_AHDSR);
		stage ("D", x + 145, 678, p + 3, t != LogicEnv_AR);
		stage ("S", x + 4, 761, p + 4, t >= LogicEnv_ADSR);
		stage ("R", x + 145, 761, p + 5, t != LogicEnv_AD && classic);
		choice (cr, env_names[classic ? 0 : 1][t], x + 108, 761 - O, Center, 12.5, c);

		/* each stage has a share of the width */
		const double each = 42, x0 = x + 8, a = 3 + unit (p + 1) * each, h = t == LogicEnv_AHDSR ? 3 + unit (p + 2) * each : 1, d = t == LogicEnv_AR ? 0 : 5 + unit (p + 3) * each;
		const double s = t == LogicEnv_AD ? low : t == LogicEnv_AR ? top : low - (low - top) * get (p + 4) / 100, r = unit (p + 5) * each;
		const double x1 = x0 + a, x2 = x1 + h, x3 = x2 + d, x4 = classic ? std::max (x3 + 30, x0 + 40) : x + 197;
		cairo_new_path (cr);
		cairo_move_to (cr, x0, low);
		cairo_line_to (cr, x1, top);
		cairo_line_to (cr, x2, top);
		cairo_line_to (cr, x3, s);
		if (t != LogicEnv_AD) {
			cairo_line_to (cr, x4, s);
			if (classic) {
				cairo_line_to (cr, x4 + r, low);
			}
		}
		set_color (cr, c);
		cairo_set_line_width (cr, 1.5);
		cairo_stroke (cr);
		auto dot = [&] (double px, double py) {
			cairo_new_path (cr);
			cairo_arc (cr, px, py, 3.2, 0, 2 * M_PI);
			set_color (cr, c);
			cairo_fill (cr);
		};
		dot (x1, top);
		if (t == LogicEnv_AHDSR) {
			dot (x2, top);
		}
		if (d > 0) {
			dot (x3, s);
		}
		if (t != LogicEnv_AD && classic) {
			dot (x4 + r, low);
		}
		cairo_new_path (cr);
		cairo_arc (cr, x0, low, 2.8, 0, 2 * M_PI);
		cairo_set_line_width (cr, 1);
		cairo_stroke (cr);

		/* how much the force counts */
		const double u = unit (p + 6), vy = low + 3 - (low + 3 - top + 3) * u;
		text (cr, _hover_param == p + 6 || _grab_param == p + 6 ? value (p + 6) : std::string ("Vel"), x + 227, 678 - O, 12, c, Center);
		fill_rect (cr, x + 219, top - 3, 16, low - top + 6, 0x0a4a70ff);
		fill_rect (cr, x + 219, vy, 16, low + 3 - vy, 0x0a7bc4ff);
		fill_rect (cr, x + 219, vy - .75, 19, 1.5, c);
		dot (x + 238, vy);
		text (cr, e == 2 ? "dB" : "%", x + 227, 762 - O, 10, off, Center);
	}

	void slider (cairo_t* cr, Spot const& s)
	{
		const double y = s.y + s.h / 2, mid = s.x + s.w / 2, x = s.x + unit (s.param) * s.w;
		fill_rect (cr, s.x, y - .5, s.w, 1, 0x000000ff);
		if (fabs (x - mid) > 1) {
			fill_rect (cr, std::min (x, mid), y - 1, fabs (x - mid), 2, yellow);
		}
		fill_rounded (cr, x - 5, y - 10, 10, 20, 2, 0x55666fff);
		fill_rect (cr, x - .75, y - 7, 1.5, 14, yellow);
	}

	void paint (cairo_t* cr, double w, double h)
	{
		const bool file = !_file.empty (), classic = !on (P_mode);
		/* above, a blue that comes from the dark */
		cairo_pattern_t* g = cairo_pattern_create_linear (0, 0, 0, 436 - O);
		cairo_pattern_add_color_stop_rgb (g, 0, 0, .09, .14);
		cairo_pattern_add_color_stop_rgb (g, 1, 0, .25, .40);
		cairo_rectangle (cr, 0, 0, w, 436 - O);
		cairo_set_source (cr, g);
		cairo_fill (cr);
		cairo_pattern_destroy (g);

		auto tab = [&] (char const* t, double x, double tw, bool lit, bool there) {
			fill_rect (cr, x, 110 - O, tw, 28, lit ? 0x5b4a12ff : 0x1d3c4cff);
			text (cr, t, x + tw / 2, 124 - O, 15, lit ? yellow : there ? 0xb4c0c6ff : 0x5c7380ff, Center);
		};
		tab ("CLASSIC", 9, 92, classic, true);
		tab ("ONE SHOT", 103, 92, !classic, true);
		/* not made yet */
		tab ("SLICE", 197, 92, false, false);
		tab ("RECORDER", 300, 92, false, false);
		choice (cr, file ? Glib::path_get_basename (_file) : std::string (_("No audio file loaded")), 417, 124 - O, Left, 15, yellow, 280);
		text (cr, "Zoom:", 911, 124 - O, 14.5, label_c, Right);
		for (int k = 0; k < 2; ++k) {
			const double x = 919 + 26 * k, cx = x + 12.5, cy = 124 - O;
			fill_rect (cr, x, 113 - O, 25, 22, (k ? _to - _from < .999 : _tall > 1) ? 0x5b4a12ff : 0x24485aff);
			cairo_save (cr);
			cairo_translate (cr, cx, cy);
			cairo_rotate (cr, k ? M_PI / 2 : 0);
			set_color (cr, 0xc4ced3ff);
			cairo_set_line_width (cr, 1.2);
			cairo_new_path (cr);
			for (int j = -1; j <= 1; j += 2) {
				cairo_move_to (cr, -5, 7 * j);
				cairo_line_to (cr, 5, 7 * j);
				cairo_move_to (cr, 0, 0);
				cairo_line_to (cr, 0, 5 * j);
				cairo_move_to (cr, -2.5, 2.5 * j);
				cairo_line_to (cr, 0, 5 * j);
				cairo_line_to (cr, 2.5, 2.5 * j);
			}
			cairo_stroke (cr);
			cairo_restore (cr);
		}
		fill_rect (cr, 980, 113 - O, 34, 22, 0x24485aff);
		icon (cr, "engranaje", 985, 117 - O, 14, 0xc4ced3ff);
		arrows (cr, 1006, 124 - O, 0xc4ced3ff);

		if (file) {
			cairo_save (cr);
			cairo_pattern_t* q = cairo_pattern_create_linear (0, Y0, 0, Y1);
			cairo_pattern_add_color_stop_rgb (q, 0, 0, .20, .31);
			cairo_pattern_add_color_stop_rgb (q, 1, 0, .29, .45);
			cairo_rectangle (cr, X0, Y0, X1 - X0, Y1 - Y0);
			cairo_set_source (cr, q);
			cairo_fill (cr);
			cairo_pattern_destroy (q);
			cairo_restore (cr);
			wave (cr);
		} else {
			set_color (cr, 0x0a7bc4ff);
			cairo_set_line_width (cr, 1.5);
			cairo_rectangle (cr, X0, Y0, X1 - X0, Y1 - Y0);
			cairo_stroke (cr);
			text (cr, _("Load or drag an audio file here."), w / 2, 267 - O, 14.5, 0x6f8a98ff, Center);
		}

		const Color dim = 0x3d6277ff;
		fill_rect (cr, 9, 401 - O, 1008, 28, 0x00263cff);
		text (cr, "Root Key:", 18, 415 - O, 14.5, file ? label_c : dim);
		text (cr, "Playback:", 206, 415 - O, 14.5, file ? label_c : dim);
		button (cr, on (P_reverse) ? "Reverse" : "Forward", 285, 404 - O, 80, 22, file ? 0x4f4214ff : 0x0c3f5cff, file ? yellow : 0x7fa0b0ff);
		if (classic) {
			text (cr, "Loop:", 385, 415 - O, 14.5, file ? label_c : dim);
		}
		if (file) {
			text (cr, value (P_root), 90, 415 - O, 14.5, yellow);
			text (cr, value (P_tune), 135, 415 - O, 14.5, yellow);
			if (classic) {
				choice (cr, loop_names[(int) get (P_loop)], 430, 415 - O, Left, 14.5);
			}
		}

		/* below */
		fill_rect (cr, 0, 436 - O, w, h - 436 + O, 0x26363fff);
		fill_rect (cr, 0, 436 - O, 288, 42, 0x1b272eff);
		const double px[] = { 0, 88, 175 }, pw[] = { 87, 86, 113 };
		fill_rect (cr, px[_page], 436 - O, pw[_page], 42, 0x26363fff);
		power (cr, 15, 457 - O, on (P_lfo1_on));
		power (cr, 100, 457 - O, on (P_lfo2_on));
		text (cr, "LFO 1", 27, 457 - O, 15, _page == 0 ? white : label_c);
		text (cr, "LFO 2", 112, 457 - O, 15, _page == 1 ? white : label_c);
		text (cr, "MOD MATRIX", 230, 457 - O, 15, _page == 2 ? white : label_c, Center);
		text (cr, "PITCH", 411, 457 - O, 15, white, Center);
		text (cr, "FILTER", 563, 457 - O, 15, white);
		text (cr, "AMP", 903, 457 - O, 15, white, Center);
		power (cr, 548, 457 - O, on (P_filter_on));
		const bool filter = on (P_filter_on);
		choice (cr, filter_names[(int) get (P_filter_type)], 773, 457 - O, Right, 14.5, filter ? yellow : 0x7a6a28ff);
		for (double x : { 288., 534., 780. }) {
			fill_rect (cr, x, 436 - O, 1, h - 436 + O, 0x5a6970ff);
		}

		/* knobs: their name, or what they say while they are touched */
		for (auto const& s : _spots) {
			if (s.kind == Knob) {
				const double cx = s.x + 27, cy = s.y + 27;
				const bool   lit = _hover_param == s.param || _grab_param == s.param;
				round_knob (cr, cx, cy, s.param, lit);
				const bool said = lit || s.param == lfo (P_lfo1_beat);
				if (said && s.label.empty ()) {
					text (cr, value (s.param), cx, cy + 41, 13, yellow, Center);
				} else if (!s.label.empty ()) {
					text (cr, said ? value (s.param) : s.label, cx, cy - 43, 14, said ? yellow : label_c, Center);
				}
			}
		}
		if (!filter) {
			for (auto const& k : { std::make_pair (P_cutoff, "Cutoff"), std::make_pair (P_reso, "Reso"), std::make_pair (P_drive, "Drive"), std::make_pair (P_filter_depth, "Env Depth"), std::make_pair (P_keyscale, "Keyscale") }) {
				const double cx = k.first == P_cutoff || k.first == P_filter_depth ? 580 : k.first == P_reso ? 658 : 735, cy = (k.first >= P_filter_depth ? 628 : 539) - O;
				round_knob (cr, cx, cy, k.first, false);
				text (cr, k.second, cx, cy - 43, 14, label_c, Center);
			}
			fill_rect (cr, 536, 480 - O, 243, 187, 0x26363f90);
		}

		if (_page < 2) {
			const bool sync = on (lfo (P_lfo1_sync));
			fill_rounded (cr, 87, 527 - O, 24, 22, 2, sync ? 0x11191dff : 0x45545cff);
			text (cr, "\u266a", 99, 538 - O, 15, sync ? yellow : 0xc4ced3ff, Center);
			button (cr, on (lfo (P_lfo1_fade_out)) ? "Fade Out" : "Fade In", 110, 485 - O, 71, 22, 0x141d22ff, yellow);
			text (cr, "Waveform", 53, 586 - O, 14, label_c, Center);
			fill_rect (cr, 18, 596 - O, 70, 21, 0x141d22ff);
			lfo_wave (cr, 27, 606 - O, (int) get (lfo (P_lfo1_wave)));
			arrows (cr, 78, 606 - O, yellow);
			button (cr, on (lfo (P_lfo1_unipolar)) ? "Unipolar" : "Bipolar", 18, 619 - O, 70, 22, 0x141d22ff, yellow);
			text (cr, "Mode", 144, 603 - O, 14, label_c, Center);
			button (cr, on (lfo (P_lfo1_mono)) ? "Mono" : "Poly", 110, 619 - O, 68, 22, 0x141d22ff, yellow);
			text (cr, "Key", 235, 586 - O, 14, label_c, Center);
			text (cr, "Trigger", 235, 603 - O, 14, label_c, Center);
			button (cr, on (lfo (P_lfo1_key)) ? "ON" : "OFF", 217, 619 - O, 37, 22, 0x141d22ff, yellow);
			text (cr, "Amount", 52, 677 - O, 14, label_c, Center);
			text (cr, "Via", 145, 677 - O, 14, label_c, Center);
			text (cr, "Target", 236, 677 - O, 14, label_c, Center);
			text (cr, value (lfo (P_lfo1_amount)), 52, 703 - O, 14, yellow, Center);
			const int via = (int) get (lfo (P_lfo1_via));
			choice (cr, via ? source_name (via) : std::string ("\u2013"), 145, 703 - O, Center, 14, yellow, 70);
			choice (cr, target_short[(int) get (lfo (P_lfo1_target))], 238, 703 - O, Center, 14, yellow, 72);
		} else {
			text (cr, "Source", 12, 496 - O, 14, label_c);
			text (cr, "Target", 276, 496 - O, 14, label_c, Right);
			fill_rect (cr, 64, 496 - O, 162, 1, 0x7d8a91ff);
			for (int i = 0; i < 4; ++i) {
				const double y = 540 - O + 63 * i;
				choice (cr, source_name ((int) get (P_mod1_source + 3 * i)), 13, y, Left, 14, yellow, 92);
				text (cr, value (P_mod1_amount + 3 * i), 146, y, 14, yellow, Center);
				choice (cr, target_short[(int) get (P_mod1_target + 3 * i)], 276, y, Right, 14, yellow, 76);
			}
		}
		text (cr, "Key", 412, 586 - O, 14, label_c, Center);
		text (cr, "Tracking", 412, 603 - O, 14, label_c, Center);
		button (cr, on (P_key_tracking) ? "ON" : "OFF", 394, 619 - O, 37, 22, 0x141d22ff, yellow);
		text (cr, "Bend", 489, 586 - O, 14, label_c, Center);
		text (cr, "Range", 489, 603 - O, 14, label_c, Center);
		choice (cr, value (P_bend), 489, 629 - O);
		text (cr, "Polyphony", 960, 496 - O, 14, label_c, Center);
		choice (cr, voice_names[(int) get (P_polyphony)], 960, 522 - O);

		g = cairo_pattern_create_linear (0, 668 - O, 0, 770 - O);
		cairo_pattern_add_color_stop_rgb (g, 0, 0, .13, .21);
		cairo_pattern_add_color_stop_rgb (g, 1, 0, .20, .32);
		cairo_rectangle (cr, 289, 668 - O, w - 289, 102);
		cairo_set_source (cr, g);
		cairo_fill (cr);
		cairo_pattern_destroy (g);
		fill_rect (cr, 534, 668 - O, 1, 102, 0x5a6970ff);
		fill_rect (cr, 780, 668 - O, 1, 102, 0x5a6970ff);
		for (int e = 0; e < 3; ++e) {
			envelope (cr, e);
		}
		for (size_t i = 0; i < _spots.size (); ++i) {
			if (_spots[i].kind == Slider) {
				slider (cr, _spots[i]);
			} else if (_spots[i].kind == Marker) {
				marker (cr, _spots[i], (int) i == _hover || _spots[i].param == _grab_param);
			}
		}
		veil (cr, w, h);
	}

	/* ---- files ---- */

	void load (std::string const& path, bool optimized)
	{
		std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (_pib);
		if (pi && !path.empty ()) {
			quick_sampler_load (pi, path, optimized);
		}
	}
	void set_file (std::string const& path)
	{
		if (_plugin && _key) {
			_plugin->set_property (_key, Variant (Variant::PATH, path));
		}
	}
	void dropped (Glib::RefPtr<Gdk::DragContext> const& c, int, int, Gtk::SelectionData const& d, guint, guint time)
	{
		bool                     done = false;
		std::vector<std::string> l    = d.get_uris ();
		for (auto const& u : l) {
			try {
				load (Glib::filename_from_uri (u), false);
				done = true;
				break;
			} catch (Glib::Error const&) {
			}
		}
		c->drag_finish (done, false, time);
	}
	void file_menu (Spot const& s)
	{
		Gtk::Menu* m = fresh (_menu);
		check_item (*m, _file.empty () ? std::string (_("No audio file loaded")) : Glib::path_get_basename (_file), true, [] () {});
		separator (*m);
		item (*m, _("Remove Current File"), [this] () { set_file (""); }, !_file.empty ());
		separator (*m);
		for (bool optimized : { false, true }) {
			item (*m, optimized ? _("Load Audio File (Optimized)\u2026") : _("Load Audio File\u2026"), [this, optimized] () {
				const std::vector<std::string> f = ask_files (OpenFile, _("Load Audio File"), "*.wav;*.aif;*.aiff;*.caf;*.flac;*.ogg;*.mp3;*.m4a");
				if (!f.empty ()) {
					load (f.front (), optimized);
				}
			});
		}
		popup_below (*m, *this, s.x, s.y + s.h);
	}
	void gear_menu (Spot const& s)
	{
		Gtk::Menu* m = fresh (_menu);
		item (*m, _("Initialize Synth Parameters"), [this] () {
			/* the sample, and what is chosen of it, stay */
			for (int i = P_tune + 1; i < n_params; ++i) {
				put (i, defaults[i]);
			}
		});
		separator (*m);
		check_item (*m, _("Linear Crossfade"), !on (P_crossfade_power), [this] () { put (P_crossfade_power, 0); });
		check_item (*m, _("Equal Power Crossfade"), on (P_crossfade_power), [this] () { put (P_crossfade_power, 1); });
		popup_below (*m, *this, s.x, s.y + s.h);
	}

	/* ---- mouse ---- */

	int at (double x, double y) const
	{
		for (size_t i = _spots.size (); i-- > 0;) {
			Spot const& s = _spots[i];
			if (x >= s.x && x < s.x + s.w && y >= s.y && y < s.y + s.h) {
				return i;
			}
		}
		return -1;
	}

	void choose (Spot const& s)
	{
		Gtk::Menu* m   = fresh (_menu);
		const int  p   = s.param, now = (int) get (p);
		auto       add = [&] (Gtk::Menu& to, std::string const& l, int v) { check_item (to, l, now == v, [this, p, v] () { put (p, v); }); };
		if (p == P_filter_type) {
			static struct { char const* name; int from, to; } const g[] = { { "Low Pass Filter", 0, 12 }, { "Band Pass Filter", 12, 16 }, { "High Pass Filter", 16, 20 }, { "Other Filter", 20, 22 } };
			for (auto const& k : g) {
				Gtk::Menu* sub = Gtk::manage (new Gtk::Menu);
				sub->set_name ("ArdourContextMenu");
				for (int i = k.from; i < k.to; ++i) {
					add (*sub, filter_names[i], i);
				}
				m->items ().push_back (Gtk::Menu_Helpers::MenuElem (k.name, *sub));
			}
		} else if (p == P_loop) {
			for (int i = 0; i < 4; ++i) {
				add (*m, loop_names[i], i);
			}
			separator (*m);
			check_item (*m, _("Play to End on Release"), on (P_loop_release), [this] () { put (P_loop_release, !on (P_loop_release)); });
		} else if (p == P_polyphony) {
			for (int i = 0; i < 12; ++i) {
				add (*m, voice_names[i], i);
			}
		} else if (p == P_bend) {
			for (int i = 0; i <= 24; ++i) {
				add (*m, string_compose ("%1", i), i);
			}
		} else if (p == P_lfo1_wave || p == P_lfo2_wave) {
			for (int i = 0; i < 6; ++i) {
				add (*m, wave_names[i], i);
			}
		} else if (p == P_penv_type || p == P_fenv_type || p == P_aenv_type) {
			for (int i = 0; i < 4; ++i) {
				add (*m, env_names[on (P_mode)][i], i);
			}
		} else if (p == P_lfo1_target || p == P_lfo2_target || (p >= P_mod1_source && p <= P_mod4_target && (p - P_mod1_source) % 3 == 2)) {
			for (int i = 0; i < n_targets; ++i) {
				if (i == SampleStart || i == Pitch || i == LFO1Rate || i == LFO2Rate || i == PitchA || i == FilterA || i == AmpA || i == AllEnvTimes) {
					separator (*m);
				}
				if (i != FlexSpeed) { /* there is no Flex here yet */
					add (*m, target_names[i], i);
				}
			}
		} else {
			for (int i = 0; i <= ModWheel + 119; ++i) {
				if (i == Maximum || i == LFO1 || i == PitchEnv || i == Key || i == ModWheel) {
					separator (*m);
				}
				add (*m, source_name (i), i);
			}
		}
		popup_below (*m, *this, s.x, s.y + s.h);
	}

	void press (Spot const& s)
	{
		switch (s.param) {
			case TabClassic: put (P_mode, 0); break;
			case TabOneShot: put (P_mode, 1); break;
			case FileMenu: file_menu (s); return;
			case Gear: gear_menu (s); return;
			case PageLfo1: _page = 0; break;
			case PageLfo2: _page = 1; break;
			case PageMatrix: _page = 2; break;
			case Lfo1Power: put (P_lfo1_on, !on (P_lfo1_on)); break;
			case Lfo2Power: put (P_lfo2_on, !on (P_lfo2_on)); break;
			case FilterPower: put (P_filter_on, !on (P_filter_on)); break;
			case ZoomTall: {
				float top = 0;
				for (auto const& p : _wave) {
					top = std::max (top, std::max (fabsf (p.first), fabsf (p.second)));
				}
				_tall = _tall > 1 || top <= 0 ? 1 : std::max (1.f, .98f / top);
				break;
			}
			case ZoomWide: {
				/* what is played, or its loop, from side to side */
				const bool   loop = !on (P_mode) && get (P_loop) > 0;
				const double a = get (loop ? P_loop_start : P_start), b = get (loop ? P_loop_end : P_end), wide = std::max (b - a, .125);
				const bool   close = _to - _from < .999;
				_from = close ? 0 : std::max (0., std::min (1 - wide, a));
				_to   = close ? 1 : _from + wide;
				break;
			}
			default: return;
		}
		lay_out ();
		queue_draw ();
	}

	bool on_button_press_event (GdkEventButton* ev)
	{
		const double x = ev->x / scale (), y = ev->y / scale ();
		const int    i = at (x, y);
		if (i < 0) {
			return true;
		}
		const Spot s = _spots[i];
		const int  p = s.param;
		if (s.kind == Button) {
			if (ev->type == GDK_BUTTON_PRESS && ev->button == 1) {
				press (s);
			}
			return true;
		}
		if (!_c[p]) {
			return true;
		}
		const bool number = s.kind != Toggle && s.kind != Choice && s.kind != Marker;
		if (number && (ev->button == 3 || (ev->button == 1 && ev->type == GDK_2BUTTON_PRESS))) {
			release ();
			ask (*this, _c[p]->desc ().label, value (p), [this, p] (std::string const& t) {
				if (!t.empty ()) {
					const int  k    = p == P_lfo1_amount || p == P_lfo2_amount ? p + 2 : p >= P_mod1_source && p <= P_mod4_target ? p + 1 : -1;
					const bool cent = k >= 0 && (int) get (k) == Pitch;
					put (p, atof (t.c_str ()) / (cent ? 12 : 1));
				}
			});
			return true;
		}
		if (ev->button != 1 || ev->type != GDK_BUTTON_PRESS) {
			return true;
		}
		if (s.kind == Toggle) {
			put (p, !on (p));
			lay_out ();
		} else if (s.kind == Choice) {
			choose (s);
		} else if (ev->state & GDK_MOD1_MASK) {
			put (p, defaults[p]);
		} else {
			_grab       = i;
			_grab_param = p;
			_y          = s.kind == Marker ? x : y;
			_v          = s.kind == Marker ? get (p) : unit (p);
			touch (_c[p], true);
			if (s.kind == Slider) {
				put_unit (p, (x - s.x) / s.w);
			}
		}
		queue_draw ();
		return true;
	}
	void release ()
	{
		if (_grab_param >= 0) {
			touch (_c[_grab_param], false);
		}
		_grab = _grab_param = -1;
	}
	bool on_button_release_event (GdkEventButton*)
	{
		release ();
		lay_out ();
		queue_draw ();
		return true;
	}

	/** the markers do not go beyond each other */
	void drag_marker (int p, double move)
	{
		const double least = .0005;
		switch (p) {
			case P_start: put (p, std::min (_v + move, get (P_end) - least)); break;
			case P_end: put (p, std::max (_v + move, get (P_start) + least)); break;
			case P_loop_start: put (p, std::min (_v + move, get (P_loop_end) - least)); break;
			case P_loop_end: put (p, std::max (_v + move, get (P_loop_start) + least)); break;
			case P_fade_in: put (p, std::min (_v + move / played (), 1 - get (P_fade_out))); break;
			case P_fade_out: put (p, std::min (_v - move / played (), 1 - get (P_fade_in))); break;
			case P_crossfade: put (p, _v - move / std::max (least, get (P_loop_end) - get (P_loop_start))); break;
			default: break;
		}
	}
	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		const double x = ev->x / scale (), y = ev->y / scale (), k = ev->state & GDK_SHIFT_MASK ? .1 : 1;
		if (_grab_param >= 0) {
			const Kind kind = _spots[_grab].kind;
			if (kind == Marker) {
				drag_marker (_grab_param, (x - _y) / (X1 - X0) * (_to - _from) * k);
				lay_out ();
			} else if (kind == Slider) {
				put_unit (_grab_param, (x - _spots[_grab].x) / _spots[_grab].w);
			} else {
				put_unit (_grab_param, _v + (_y - y) / (kind == Velocity ? 62 : 160) * k);
			}
			queue_draw ();
			return true;
		}
		const int i = at (x, y);
		if (i != _hover) {
			_hover       = i;
			_hover_param = i >= 0 && _spots[i].param < n_params ? _spots[i].param : -1;
			queue_draw ();
		}
		return false;
	}
	bool on_leave_notify_event (GdkEventCrossing*)
	{
		_hover = _hover_param = -1;
		queue_draw ();
		return false;
	}
	/** over the wave, nearer or farther */
	bool on_scroll_event (GdkEventScroll* ev)
	{
		const double x = ev->x / scale (), y = ev->y / scale ();
		if (_file.empty () || _grab >= 0 || x < X0 || x > X1 || y < Y0 || y > Y1) {
			return true;
		}
		if (ev->direction == GDK_SCROLL_UP || ev->direction == GDK_SCROLL_DOWN) {
			const double p = part_at (x), w = std::max (.125, std::min (1., (_to - _from) * (ev->direction == GDK_SCROLL_UP ? .8 : 1.25)));
			_from          = std::max (0., std::min (1 - w, p - (x - X0) / (X1 - X0) * w));
			_to            = _from + w;
		} else {
			const double w = _to - _from, d = w * (ev->direction == GDK_SCROLL_LEFT ? -.05 : .05);
			_from          = std::max (0., std::min (1 - w, _from + d));
			_to            = _from + w;
		}
		lay_out ();
		queue_draw ();
		return true;
	}

	std::shared_ptr<LV2Plugin>           _plugin;
	Control                              _c[n_params];
	std::vector<Spot>                    _spots;
	int                                  _page, _hover, _grab;
	int                                  _hover_param = -1, _grab_param = -1;
	double                               _y, _v;
	uint32_t                             _key;
	std::string                          _file;
	double                               _head, _from, _to, _tall, _seconds = 0;
	std::vector<std::pair<float, float>> _wave;
	std::unique_ptr<Gtk::Menu>           _menu;
};

PluginControls::Face*
PluginControls::quick_sampler (std::shared_ptr<PlugInsertBase> p)
{
	return new Sampler (p);
}

} // namespace Logic
