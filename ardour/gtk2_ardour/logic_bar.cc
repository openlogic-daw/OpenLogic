/*
 * OpenLogic - control bar with the LCD, and the toolbar below it
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <cmath>
#include <cstdio>
#include <cstring>
#include <locale>
#include <sstream>

#include <ytkmm/menu_elems.h>
#include <ytkmm/toggleaction.h>
#include <ytkmm/window.h>

#include "gtkmm2ext/actions.h"

#include "temporal/tempo.h"
#include "temporal/timeline.h"

#include "ardour/audioengine.h"
#include "ardour/dB.h"
#include "ardour/gain_control.h"
#include "ardour/location.h"
#include "ardour/meter.h"
#include "ardour/rc_configuration.h"
#include "ardour/route.h"
#include "ardour/session.h"
#include "ardour/varispeed.h"

#include "ardour_ui.h"
#include "editor.h"
#include "logic_bar.h"
#include "logic_capture.h"
#include "logic_dialogs.h"
#include "logic_free_tempo.h"
#include "logic_menu.h"
#include "logic_menus.h"
#include "logic_tuner.h"
#include "public_editor.h"
#include "timers.h"
#include "ui_config.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace Temporal;

namespace Logic {

/** where the playhead is seen: while it is dragged, below the pointer */
static samplepos_t
shown_sample (Session* s)
{
	PublicEditor& e = PublicEditor::instance ();
	return e.dragging_playhead () ? e.playhead_cursor_sample () : s->audible_sample ();
}

void
activate (char const* group, char const* action)
{
	Glib::RefPtr<Gtk::Action> a = ActionManager::get_action (group, action, false);
	if (a) {
		a->activate ();
	}
}

/* ---- LCD ---- */

Lcd::Mode          Lcd::_mode = Lcd::BeatsProject;
sigc::signal<void> Lcd::ModeChanged;
double             Lcd::_work = -1;

Lcd::ModeName const Lcd::modes[] = {
	{ BeatsProject, N_("Beats & Project") }, { BeatsProjectLarge, N_("Beats & Project (Large)") },
	{ BeatsTime, N_("Beats & Time") }, { BeatsTimeLarge, N_("Beats & Time (Large)") },
	{ Beats, N_("Beats") }, { Time, N_("Time") }, { Custom, N_("Custom") }
};

Lcd::Lcd ()
	: _shown_tempo (120)
	, _hx (-1)
	, _hy (-1)
	, _grab (0)
	, _grab_y (0)
{
	/* it can also change its width */
	ModeChanged.connect (sigc::mem_fun (*this, &Lcd::resized));
}

/** "|" toggles between dim and lit, starting lit */
Lcd::Parts
Lcd::split (std::string const& s)
{
	Parts  p;
	bool   dim = false;
	size_t a   = 0;
	while (a <= s.size ()) {
		size_t b = s.find ('|', a);
		if (b == std::string::npos) {
			b = s.size ();
		}
		if (b > a) {
			p.push_back (Part { s.substr (a, b - a), dim });
		}
		dim = !dim;
		a   = b + 1;
	}
	return p;
}

void
Lcd::line (cairo_t* cr, Parts const& parts, double right, double yc, double size) const
{
	double x = right;
	for (auto i = parts.rbegin (); i != parts.rend (); ++i) {
		x -= text_width (i->s, size, 300, Display | Tabular);
		text (cr, i->s, x, yc, size, i->dim ? 0x394044ff : 0xe6edf0ff, Left, 300, 0, Display | Tabular);
	}
}

std::string
Lcd::bbt (timepos_t const& t) const
{
	/* bar beat division tick: 16ths of 240 ticks, as in Logic */
	const BBT_Time b    = TempoMap::use ()->bbt_at (t);
	const int      div  = b.ticks / 480 + 1;
	const int      tick = (b.ticks % 480) / 2 + 1;
	char           bar[16], tk[16], buf[64];
	snprintf (bar, sizeof (bar), "%d", b.bars);
	snprintf (tk, sizeof (tk), "%d", tick);
	const int zb = std::max (0, 4 - (int) strlen (bar));
	const int zt = std::max (0, 3 - (int) strlen (tk));
	snprintf (buf, sizeof (buf), "|%s|%s %d %d |%s|%s", std::string (zb, '0').c_str (), bar, b.beats, div, std::string (zt, '0').c_str (), tk);
	return buf;
}

/** a note comes in or goes out on some track */
static bool
midi_seen (Session& s)
{
	for (auto const& r : held (s.get_routes ())) {
		const uint32_t n = r->peak_meter ()->input_streams ().n_midi ();
		for (uint32_t i = 0; i < n; ++i) {
			if (r->peak_meter ()->meter_level (i, MeterPeak) > .001) {
				return true;
			}
		}
	}
	return false;
}

void
Lcd::update ()
{
	Shown s;
	if (_session) {
		s = _s;
		const samplepos_t   now = shown_sample (_session);
		const timepos_t     t (now);
		TempoMap::SharedPtr map (TempoMap::use ());
		const TempoMetric   m (map->metric_at (t));
		/* a tenth of a second is enough for some of it, and a bar that trembles
		 * would have everything painted again each time */
		const bool          tenth = _tenth ();
		char                buf[64];

		s.tempo = m.tempo ().note_types_per_minute ();
		snprintf (buf, sizeof (buf), "%d/%d", (int) m.meter ().divisions_per_bar (), m.meter ().note_value ());
		s.meter = buf;
		s.vari      = Varispeed::on ();
		s.ratio     = Varispeed::ratio ();
		s.vari_mode = Varispeed::mode ();
		s.free      = FreeTempo::on ();

		if (_mode == BeatsProject) {
			/* a beat at a time, instead of the time to a frame */
			const BBT_Time b = map->bbt_at (t);
			s.bar  = b.bars;
			s.beat = b.beats;
			s.solo = _session->soloing ();
			if (tenth) {
				s.midi = midi_seen (*_session);
				s.key  = PublicEditor::instance ().logic_key ();
				s.keep = !PublicEditor::instance ().logic_tempo_adapts ();
			}
		} else {
			const double secs = std::max (0., now / (double) _session->nominal_sample_rate ());
			const int    is   = (int) secs;
			const double fr   = (secs - is) * _session->timecode_frames_per_second ();
			snprintf (buf, sizeof (buf), "|%02d:|%02d:%02d:%02d.%02d", is / 3600, (is / 60) % 60, is % 60, (int) fr, (int) ((fr - (int) fr) * 80));
			s.smpte = buf;
			s.pos   = bbt (t);

			Location* loop = _session->locations ()->auto_loop_location ();
			s.left  = loop ? bbt (loop->start ()) : Shown ().left;
			s.right = bbt (loop ? loop->end () : timepos_t (map->quarters_at (BBT_Argument (5, 1, 0))));

			if (tenth) {
				auto part = [] (double v) { return rint (std::min (1., std::max (0., v)) * 44) / 44; };
				s.cpu = part (s.cpu * .6 + _session->engine ().get_dsp_load () / 100. * .4);
				s.hd  = part (1. - _session->playback_load () / 100.);
			}
			const double end = std::max<samplepos_t> (_session->current_end_sample (), 1);
			s.progress = rint (std::min (1., std::max (0., now / end)) * 1194) / 1194;
			s.state    = _session->actively_recording () ? 0xff4545ff : _session->soloing () ? 0xd3a51aff : 0x3f7fd8ff;
		}
	}
	s.work = _work < 0 ? -1 : rint (std::min (1., _work) * 1194) / 1194;
	if (s.all () != _s.all ()) {
		_s = s;
		redraw ();
	}
	if (_grab != 1) {
		_shown_tempo = _s.tempo;
	}
}

static void
separator (cairo_t* cr, double x)
{
	fill_rect (cr, x, 6, 1, 34, 0x23282aff);
}

/** The LCD of Logic as it comes: bar and beat, tempo, signature and key. Its
 * measures are in docs/video-workflow-seids.md, 1.1 */
static const Color vari_color = 0xff9f1aff; /* what Varispeed changes */

void
Lcd::paint_small (cairo_t* cr, double w, double h)
{
	const Color fg    = _s.solo ? 0xf4f4d8ff : 0xd5e7f3ff;
	const Color plain = _s.solo ? 0xe4e6d8ff : 0xd3d9deff;
	const Color dim   = _s.solo ? 0x64614eff : 0x4f5a62ff;
	const Color none  = 0x232323ff;
	char        buf[32];

	fill_rounded (cr, 0, 0, w, h, 9, 0x101010ff);

	const std::string bar = std::to_string (_s.bar);
	/* three figures, and the ones that are not needed are almost not seen */
	const int zeros = std::max (0, 3 - (int) bar.size ());
	double    x     = 67;
	x -= text_width (bar, 29, 300, Display | Tabular);
	text (cr, bar, x, h * .46, 29, fg, Left, 300, 0, Display | Tabular);
	if (zeros) {
		text (cr, std::string (zeros, '0'), x, h * .46, 29, none, Right, 300, 0, Display | Tabular);
	}
	text (cr, std::to_string (_s.beat), 91, h * .46, 29, fg, Center, 300, 0, Display | Tabular);
	text (cr, "BAR", 42, h * .87, 9.5, dim, Center, 500);
	text (cr, "BEAT", 91, h * .87, 9.5, dim, Center, 500);
	fill_rect (cr, 118, 9, 1, h - 18, 0x191919ff);

	/* without decimals, and in orange while Varispeed is on */
	const std::string tempo = std::to_string ((int) floor (_shown_tempo + .5));
	const Color       now   = _s.vari ? vari_color : plain;
	if (_s.free) {
		/* there is no tempo until it ends */
		text (cr, "FREE", 150, h * .42, 15, plain, Center, 500);
	} else {
		text (cr, tempo, 150, h * .26, 15, now, Center, 400, 0, Tabular);
	}
	if (_s.free) {
		/* neither KEEP nor ADAPT */
	} else {
		text (cr, _s.keep ? "KEEP" : "ADAPT", 150, h * .59, 10, now, Center, 600);
	}
	text (cr, "TEMPO", 150, h * .87, 9.5, dim, Center, 500);
	fill_rect (cr, 182, 9, 1, h - 18, 0x191919ff);

	text (cr, _s.meter, 213, h * .30, 14, plain, Center, 400, 0, Tabular);
	text (cr, _s.key, 213, h * .73, 14, plain, Center, 400);
	if (_s.midi) {
		cairo_arc (cr, 238, h * .17, 2.8, 0, 2 * M_PI);
		set_color (cr, _s.solo ? 0xf2f4b3ff : 0xcbdce6ff);
		cairo_fill (cr);
	}
	fill_rect (cr, 245, 9, 1, h - 18, 0x191919ff);
	if (_hx >= 246) {
		cairo_save (cr);
		rounded (cr, 0, 0, w, h, 9);
		cairo_clip (cr);
		fill_rect (cr, 246, 0, w - 246, h, 0xffffff12);
		cairo_restore (cr);
	}
	icon (cr, "abajo", 248, h * .5 - 5.5, 11, plain, 0, 2.6);
}

void
Lcd::paint (cairo_t* cr, double w, double h)
{
	static const double thick = 8;
	if (_s.work >= 0) {
		/* the display grows a little, for the bar */
		fill_rounded (cr, 0, 0, w, h + thick, 9, 0x101010ff);
		paint_mode (cr, w, h);
		fill_rounded (cr, 0, h, w, thick, thick / 2, 0x1a1a1aff);
		fill_rounded (cr, 0, h, std::max (thick, w * _s.work), thick, thick / 2, 0x257bd3ff);
		return;
	}
	paint_mode (cr, w, h);
}

void
Lcd::paint_mode (cairo_t* cr, double w, double h)
{
	fill_rounded (cr, 0, 1, w, h, 9, 0x33383aff);
	if (_mode == BeatsProject) {
		paint_small (cr, w, h);
		return;
	}
	cairo_save (cr);
	rounded (cr, 0, 0, w, h, 9);
	cairo_clip (cr);
	fill_rect (cr, 0, 0, w, h, 0x101214ff);
	fill_rect (cr, 0, 0, w, 1, 0x050606ff);

	const Color  fg = 0xe6edf0ff;
	const double y1 = 11.5, y2 = 33.5;
	char         buf[32];

	const bool large = _mode == BeatsProjectLarge || _mode == BeatsTimeLarge;
	const bool time  = _mode == BeatsTime || _mode == BeatsTimeLarge || _mode == Time;

	if (large || _mode == Beats || _mode == Time) {
		/* one long line with its captions */
		const double x = 356;
		line (cr, split (time ? _s.smpte : _s.pos), x, 16, 29);
		text (cr, time ? "hr    min    sec    fr" : "bar  beat  div  tick", x, 38, 10.5, 0x858d90ff, Right, 400);
		separator (cr, 374.5);
		if (_mode != Time && _mode != Beats) {
			snprintf (buf, sizeof (buf), "%.2f", _shown_tempo);
			text (cr, _s.free ? "FREE" : buf, 427, 16, 21, fg, Center, 300, 0, Display | Tabular);
			if (_s.vari) {
				paint_varispeed (cr, 427, 38);
			} else {
				text (cr, "Tempo", 427, 38, 10.5, 0x858d90ff, Center, 400);
			}
			separator (cr, 480);
			text (cr, _s.meter, 525, 16, 21, fg, Center, 300, 0, Display | Tabular);
			text (cr, "Time", 525, 38, 10.5, 0x858d90ff, Center, 400);
		}
	} else {
		line (cr, split (_s.smpte), 138.3, y1, 18.5);
		line (cr, split (_s.pos), 138.3, y2, 18.5);
		separator (cr, 146.3);
		line (cr, split (_s.left), 266.4, y1, 18.5);
		line (cr, split (_s.right), 266.4, y2, 18.5);
		separator (cr, 274.4);
		snprintf (buf, sizeof (buf), "%.4f", _shown_tempo);
		text (cr, _s.free ? "FREE" : buf, 327.4, 16.2, 19, fg, Center, 300, 0, Display | Tabular);
		if (_s.vari) {
			paint_varispeed (cr, 327.4, 34.9);
		} else {
			text (cr, "Keep Tempo", 327.4, 34.9, 10.5, 0xc3cacdff, Center, 400);
		}
		separator (cr, 379.4);
		text (cr, _s.meter, 414.7, 13, 18, fg, Right, 300, 0, Display | Tabular);
		text (cr, "/16", 414.7, 33, 14, fg, Right, 300, 0, Display | Tabular);
		separator (cr, 422.7);
		text (cr, "No In", 431.7, 13.2, 13, fg);
		text (cr, "No Out", 431.7, 32.8, 13, fg);
		separator (cr, 482);
		static struct { char const* t; double y; } const rows[] = { { "CPU", 13.1 }, { "HD", 32.9 } };
		for (int i = 0; i < 2; ++i) {
			text (cr, rows[i].t, 491, rows[i].y, 9, 0x8b9396ff);
			fill_rounded (cr, 517, rows[i].y - 2, 44, 4, 2, 0x24292bff);
			cairo_save (cr);
			rounded (cr, 517, rows[i].y - 2, 44, 4, 2);
			cairo_clip (cr);
			fill_rect (cr, 517, rows[i].y - 2, 44 * (i ? _s.hd : _s.cpu), 4, 0x8fa3adff);
			cairo_restore (cr);
		}
	}

	if (_hx >= 570) {
		fill_rect (cr, 570, 0, 27, 46, 0xffffff12);
	}
	icon (cr, "abajo", 577.5, 17, 12, fg);

	fill_rect (cr, 0, h - 2, w, 2, 0x1d2123ff);
	fill_rect (cr, 0, h - 2, w * _s.progress, 2, _s.state);
	cairo_restore (cr);
}

int
Lcd::zone (double x, double y) const
{
	if (x >= width () - (_mode == BeatsProject ? 16 : 27)) {
		return 3; /* arrow */
	}
	if (_mode == BeatsProject) {
		return x < 118 ? 2 : x < 182 ? (y > height () * .44 && !_s.free ? 8 : 1) : y < height () / 2 ? 5 : 6;
	}
	const bool low = _s.vari && y > height () * .5;
	if (_mode == Custom || _mode == BeatsTime) {
		return x < 146 ? 2 : x < 274 ? 4 : x < 379 ? (low ? 7 : y > height () * .5 && !_s.free ? 8 : 1) : x < 423 ? 5 : 0;
	}
	return x < 374 ? 2 : x < 480 ? (low && _mode != Beats && _mode != Time ? 7 : 1) : 5;
}

std::string
Lcd::tip () const
{
	switch (_hx < 0 ? 0 : zone (_hx, _hy)) {
		case 1: return _("Tempo\nDrag vertically to speed up or slow down the tempo.");
		case 2: return _("Position\nDrag vertically to move the playhead. Double-click to type a position.");
		case 3: return _("Display Mode\nChooses what the LCD shows.");
		case 4: return _("Locators\nLeft and right edge of the cycle area.");
		case 5: return _("Time Signature\nClick to choose another one.");
		case 6: return _("Key Signature\nClick to choose another one.");
		case 8: return _("Project Tempo Mode\nClick to choose what a recording does with the tempo of the project.");
		case 7: return _("Varispeed\nDrag vertically to play the project faster or slower. Click to choose what changes, double-click to go back to the tempo of the project.");
	}
	return "";
}

void
Lcd::hover (double x, double y)
{
	const double arrow = width () - (_mode == BeatsProject ? 16 : 27);
	const bool   other = (x >= arrow) != (_hx >= arrow);
	_hx                = x;
	_hy                = y;
	if (other) {
		redraw ();
	}
}

void
Lcd::choose_mode (Mode m)
{
	_mode = m;
	ModeChanged (); /* EMIT SIGNAL */
}

void
Lcd::signature_menu ()
{
	using namespace Gtk::Menu_Helpers;
	static int const all[][2] = { { 2, 4 }, { 3, 4 }, { 4, 4 }, { 5, 4 }, { 6, 4 }, { 7, 4 }, { 5, 8 }, { 6, 8 }, { 7, 8 }, { 9, 8 }, { 12, 8 } };
	_meter_menu.reset (new Gtk::Menu);
	_meter_menu->set_name ("ArdourContextMenu");
	for (auto const& m : all) {
		const int n = m[0], d = m[1];
		char      buf[16];
		snprintf (buf, sizeof (buf), "%d/%d", n, d);
		_meter_menu->items ().push_back (MenuElem (buf, [n, d] () { PublicEditor::instance ().logic_set_meter (n, d); }));
	}
	menu_below (*_meter_menu, _mode == BeatsProject ? 182 : 380);
}

void
Lcd::key_menu ()
{
	Gtk::Menu*        m   = fresh (_key_menu);
	const std::string now = PublicEditor::instance ().logic_key ();
	for (int i = 0; char const* k = key_name (i); ++i) {
		const std::string s = k;
		if (s == "Cmin") {
			separator (*m);
		}
		check_item (*m, s, s == now, [s] () { PublicEditor::instance ().logic_set_key (s); });
	}
	menu_below (*m, 182);
}

void
Lcd::set_position (std::string const& s)
{
	int       b = 1, t = 1, d = 1, k = 1;
	if (!_session || sscanf (s.c_str (), "%d %d %d %d", &b, &t, &d, &k) < 1) {
		return;
	}
	const BBT_Argument a (std::max (1, b), std::max (1, t), std::max (0, (d - 1) * 480 + (k - 1) * 2));
	_session->request_locate (timepos_t (TempoMap::use ()->quarters_at (a)).samples ());
}

void
Lcd::ask_position ()
{
	std::string s;
	for (char c : _session ? bbt (timepos_t (shown_sample (_session))) : _s.pos) {
		if (c != '|') {
			s += c;
		}
	}
	while (s.size () > 1 && s[0] == '0') {
		s.erase (0, 1);
	}
	ask (*bar (), _("Go to Position"), s, sigc::mem_fun (*this, &Lcd::set_position));
}

bool
Lcd::press (double x, double y, GdkEventButton* ev)
{
	using namespace Gtk::Menu_Helpers;
	const int z = zone (x, y);

	if (ev->button == 3) {
		if (ev->type == GDK_BUTTON_PRESS) {
			Gtk::Menu* m = fresh (_menu);
			item (*m, _("Customize Control Bar and Display…"), [] () { customize_bar (); });
			item (*m, _("Apply Defaults"), [] () { BarItems::apply_defaults (); });
			item (*m, _("Save As Defaults"), [] () { BarItems::save_defaults (); });
			menu_below (*m, x);
		}
		return false;
	}
	if (z == 3) {
		if (ev->type != GDK_BUTTON_PRESS) {
			return false;
		}
		Gtk::Menu* m = fresh (_menu);
		for (int i = 0; i < n_modes; ++i) {
			const Mode k = modes[i].mode;
			check_item (*m, _(modes[i].name), k == _mode, [k] () { choose_mode (k); });
		}
		separator (*m);
		item (*m, _("Open Giant Beats Display"), [] () { giant_display (false); });
		item (*m, _("Open Giant Time Display"), [] () { giant_display (true); });
		separator (*m);
		item (*m, _("Customize Control Bar and Display…"), [] () { customize_bar (); });
		menu_below (*m, _mode == BeatsProject ? 60 : 420);
		return false;
	}
	if (z == 8 && ev->button == 1) {
		if (ev->type == GDK_BUTTON_PRESS) {
			/* Smart Tempo: what a recording does with the tempo */
			Gtk::Menu* m     = fresh (_menu);
			const bool adapt = PublicEditor::instance ().logic_tempo_adapts ();
			for (int a = 0; a < 2; ++a) {
				check_item (*m, a ? _("ADAPT (Adapt Project Tempo)") : _("KEEP (Keep Project Tempo)"), adapt == (a == 1), [a] () { PublicEditor::instance ().logic_set_tempo_adapts (a); });
			}
			separator (*m);
			item (*m, _("Smart Tempo Project Settings…"), [] () { project_settings (dynamic_cast<Editor&> (PublicEditor::instance ()), SmartTempoPage); });
			menu_below (*m, x);
		}
		return false;
	}
	if (ev->button != 1 || !_session) {
		return false;
	}
	if (ev->type == GDK_2BUTTON_PRESS) {
		_grab = 0;
		if (z == 1) {
			char buf[32];
			snprintf (buf, sizeof (buf), "%.4f", _s.tempo);
			ask (*bar (), _("Tempo"), buf, [] (std::string const& s) {
				const double v = g_ascii_strtod (s.c_str (), 0);
				if (v >= 5 && v <= 990) {
					PublicEditor::instance ().logic_set_tempo (v);
				}
			});
		} else if (z == 2) {
			ask_position ();
		} else if (z == 7) {
			set_varispeed (*_session, true, _s.vari_mode, 1);
		}
		return false;
	}
	if (ev->type != GDK_BUTTON_PRESS) {
		return false;
	}
	if (z == 5) {
		signature_menu ();
		return false;
	}
	if (z == 6) {
		key_menu ();
		return false;
	}
	if (z == 1 || z == 2 || z == 7) {
		_grab       = z;
		_grab_y     = y;
		_grab_ratio = _s.ratio;
		return true;
	}
	return false;
}

void
Lcd::drag (double, double y, GdkEventMotion* ev)
{
	if (_grab == 1) {
		const double k = (ev->state & GDK_SHIFT_MASK) ? .1 : 1;
		_shown_tempo   = std::min (990., std::max (5., _s.tempo - rint ((y - _grab_y) / 3 * k * 10) / 10));
		redraw ();
	} else if (_grab == 7 && _session) {
		/* heard while it is dragged */
		const double k = (ev->state & GDK_SHIFT_MASK) ? .1 : 1;
		_grab_ratio    = std::max (.5, std::min (2., _s.ratio * (_s.tempo - rint ((y - _grab_y) / 3 * k * 10) / 10) / _s.tempo));
		redraw ();
	} else if (_grab == 2 && _session) {
		const int bars = (int) ((_grab_y - y) / 8);
		if (bars) {
			_grab_y -= bars * 8;
			TempoMap::SharedPtr map (TempoMap::use ());
			BBT_Time            b = map->bbt_at (timepos_t (_session->transport_sample ()));
			b.bars                = std::max (1, b.bars + bars);
			_session->request_locate (timepos_t (map->quarters_at (BBT_Argument (b))).samples ());
		}
	}
}

void
Lcd::release (double x, double, GdkEventButton*)
{
	const int g = _grab;
	if (g == 7 && _session) {
		if (fabs (_grab_ratio - _s.ratio) > 1e-5) {
			set_varispeed (*_session, true, _s.vari_mode, _grab_ratio);
			_s.ratio = _grab_ratio;
		} else {
			varispeed_menu (x);
		}
	}
	if (g == 1 && fabs (_shown_tempo - _s.tempo) > .001) {
		PublicEditor::instance ().logic_set_tempo (_shown_tempo);
	}
	_grab = 0;
}

/* ---- Varispeed ---- */

static char const* const vari_names[] = { N_("Speed Only"), N_("Varispeed (Speed and Pitch)"), N_("Varispeed and MIDI") };

/** in orange, the tempo that is heard */
void
Lcd::paint_varispeed (cairo_t* cr, double xc, double yc)
{
	char buf[32];
	snprintf (buf, sizeof (buf), "%.2f", _shown_tempo * varispeed_shown ());
	text (cr, buf, xc, yc, 12.5, vari_color, Center, 500, 0, Tabular);
}

void
Lcd::varispeed_menu (double x)
{
	Gtk::Menu* m = fresh (_menu);
	for (int i = 0; i < 3; ++i) {
		check_item (*m, _(vari_names[i]), _s.vari_mode == i, [this, i] () {
			if (_session) {
				set_varispeed (*_session, true, i, _s.ratio);
			}
		});
	}
	menu_below (*m, x);
}

void
Lcd::set_varispeed (Session& s, bool yn, int mode, double ratio)
{
	Varispeed::set (s, yn, Varispeed::Mode (mode), ratio);
	ARDOUR_UI::instance ()->gui_object_state->set_property (X_("logic varispeed"), X_("state"), string_compose ("%1 %2 %3", yn ? 1 : 0, mode, ratio));
	s.set_dirty ();
}

void
Lcd::load_varispeed (Session* s)
{
	int    on = 0, mode = 1;
	double ratio = 1;
	if (!s) {
		return;
	}
	std::istringstream in (ARDOUR_UI::instance ()->gui_object_state->get_string (X_("logic varispeed"), X_("state")));
	in.imbue (std::locale::classic ());
	if (in >> on >> mode >> ratio && (on || ratio != 1)) {
		Varispeed::set (*s, on, Varispeed::Mode (std::max (0, std::min (2, mode))), ratio);
	}
}

/* ---- giant displays ---- */

class Giant : public Gtk::Window
{
public:
	Giant (bool time)
		: _time (time)
		, _face (-1, 60, [this] (cairo_t* cr, double w, double h) { draw (cr, w, h); })
	{
		set_title (time ? _("Giant Time Display") : _("Giant Beats Display"));
		set_default_size (px (720), px (200));
		_face.set_background (0x101214ff);
		add (_face);
		_face.show ();
		_timer = Timers::smooth_connect ([this] () { update (); });
	}
	~Giant () { _timer.disconnect (); }

private:
	void update ()
	{
		Session* s = ARDOUR_UI::instance ()->the_session ();
		if (!get_mapped () || !s || s->deletion_in_progress ()) {
			return;
		}
		char                buf[64];
		const samplepos_t   now = shown_sample (s);
		if (_time) {
			const double secs = std::max (0., now / (double) s->nominal_sample_rate ());
			const int    is   = (int) secs;
			snprintf (buf, sizeof (buf), "%02d:%02d:%02d.%02d", is / 3600, (is / 60) % 60, is % 60, (int) ((secs - is) * s->timecode_frames_per_second ()));
		} else {
			const BBT_Time b = TempoMap::use ()->bbt_at (timepos_t (now));
			snprintf (buf, sizeof (buf), "%d  %d  %d  %d", b.bars, b.beats, b.ticks / 480 + 1, (b.ticks % 480) / 2 + 1);
		}
		if (_text != buf) {
			_text = buf;
			_face.queue_draw ();
		}
	}
	void draw (cairo_t* cr, double w, double h)
	{
		/* as wide as the longest one, so that it does not tremble */
		const double all  = text_width (_time ? "00:00:00.00" : "0000  0  0  000", 100, 300, Display | Tabular);
		const double size = std::min (h * .9, 100 * (w - 40) / all);
		text (cr, _text, w / 2, h / 2, size, 0xe6edf0ff, Center, 300, 0, Display | Tabular);
	}

	bool             _time;
	std::string      _text;
	Painter          _face;
	sigc::connection _timer;
};

void
giant_display (bool time)
{
	static Giant* windows[2] = { 0, 0 };
	if (!windows[time]) {
		windows[time] = new Giant (time);
	}
	windows[time]->present ();
}

/* ---- toolbar ---- */

class ControlBar::Tools : public Area
{
public:
	Tools () : Area (-1, 56), _hover (-1), _pressed (-1) {}

private:
	struct Tool { char const* text; char const* icon; char const* group; char const* action; };
	static Tool const all[];
	static int const  count = 12;

	double left (double w) const { return (w - (count * 78 + (count - 1) * 4)) * .5; }
	int    at (double x) const
	{
		const double d = x - left (design_width ());
		const int    n = (int) floor (d / 82);
		return (d >= 0 && n < count && d - n * 82 < 78) ? n : -1;
	}

	void paint (cairo_t* cr, double w, double)
	{
		const Color ink = logic11 () ? 0x303030ff : 0xcfcfcfff;
		fill_rect (cr, 0, 0, w, 1, logic11 () ? 0x868686ff : 0x111111ff);
		double x = left (w);
		for (int i = 0; i < count; ++i, x += 82) {
			if (_hover == i) {
				fill_rounded (cr, x, 4.5, 78, 48, 8, _pressed == i ? 0xffffff22 : 0xffffff12);
			}
			const std::string            s = _(all[i].text);
			const std::string::size_type b = text_width (s, 11) > 78 ? s.rfind (' ') : std::string::npos;
			if (b == std::string::npos) {
				icon (cr, all[i].icon, x + 29, 10, 20, ink, bar_color ());
				text (cr, s, x + 39, 41, 11, ink, Center);
			} else {
				icon (cr, all[i].icon, x + 29, 4, 20, ink, bar_color ());
				text (cr, s.substr (0, b), x + 39, 32, 11, ink, Center);
				text (cr, s.substr (b + 1), x + 39, 45, 11, ink, Center);
			}
		}
	}
	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		const int n = at (ev->x / scale ());
		if (n != _hover) {
			_hover = n;
			set_tip (n >= 0 ? _(all[n].text) : "");
			queue_draw ();
		}
		return false;
	}
	bool on_leave_notify_event (GdkEventCrossing*)
	{
		_hover = _pressed = -1;
		queue_draw ();
		return false;
	}
	bool on_button_press_event (GdkEventButton* ev)
	{
		_pressed = ev->button == 1 ? at (ev->x / scale ()) : -1;
		queue_draw ();
		return true;
	}
	bool on_button_release_event (GdkEventButton* ev)
	{
		const int n = at (ev->x / scale ());
		if (n >= 0 && n == _pressed) {
		 Logic::activate (all[n].group, all[n].action);
		}
		_pressed = -1;
		queue_draw ();
		return true;
	}

	int _hover, _pressed;
};

ControlBar::Tools::Tool const ControlBar::Tools::all[] = {
	{ N_("Split by Playhead"), "tijeras", "Editor", "split-region" },
	{ N_("Join Regions"), "unir", "Region", "combine-regions" },
	{ N_("Repeat Once"), "duplicar", "Region", "duplicate-region" },
	{ N_("Loop"), "ciclo", "Region", "loop-region" },
	{ N_("Mute"), "letraM", "Editor", "logic-mute" },
	{ N_("Move to Playhead"), "catch", "Region", "align-regions-start" },
	{ N_("Nudge Left"), "retroceder", "Region", "nudge-backward" },
	{ N_("Nudge Right"), "avanzar", "Region", "nudge-forward" },
	{ N_("Set Locators"), "autoh", "Editor", "logic-cycle-from-selection" },
	{ N_("Zoom"), "lupa", "Editor", "logic-zoom-toggle" },
	{ N_("Colors"), "cuadros", "Editor", "logic-track-color" },
	{ N_("Delete"), "borrador", "Editing", "editor-delete" },
};

/* ---- control bar ---- */

ControlBar::ControlBar ()
	: _bar (59, 10, 10, 18)
	, _tools (0)
	, _have_actions (false)
	, _level (0)
{
	const Color bg = bar_color ();
	_bar.set_background (bg);

	_panels    = _bar.add (new Group (Group::Capsule));
	_bottom    = _bar.add (new Group (Group::Capsule));
	_bar.add_space ();
	_transport = _bar.add (new Group (Group::Capsule));
	_lcd       = _bar.add (new Lcd);
	_modes     = _bar.add (new Group (Group::Capsule));
	_count     = _bar.add (new Group (Group::Capsule));
	_bar.add_space ();
	_master    = _bar.add (new Slider (Slider::Volume, _("Master Volume\nVolume of the Stereo Out. Double-click to reset it to 0 dB.")));
	_bar.add_space ();
	_right     = _bar.add (new Group (Group::Capsule));
	_more      = _bar.add (new Group (Group::Capsule));

	for (auto g : { _panels, _bottom, _transport, _modes, _count, _right, _more }) {
		g->set_offset (-5);
	}
	/* in a small window nothing gets smaller: some of it goes to a menu, as in Logic */
	_more->add ("", _("More\nShows the buttons that do not fit in the window."), sigc::mem_fun (*this, &ControlBar::more_menu));
	_more->set_painter (0, [] (cairo_t* cr, double x, double y, double size, Color fg) { text (cr, "\u00bb", x + size / 2, y + size / 2 - 1, size * 1.1, fg, Center, 400); });
	_master->set_yield (1);
	_modes->set_yield (1);
	_count->set_yield (2);
	_transport->set_yield (3);
	_bar.set_overflow (_more);
	/* in Logic it is in the middle of the window, whatever is around it */
	_bar.set_middle (_lcd);
	_lcd->set_offset (-4);
	_master->set_offset (-5);

	_tools = Gtk::manage (new Tools);
	_tools->set_background (bg);
	_tools->set_no_show_all ();

	pack_start (_bar, false, false);
	pack_start (*_tools, false, false);
	_bar.show ();

	_master->set_default (db_to_pos (0));
	_master->set_value (db_to_pos (0));
	_master->Moved.connect (sigc::mem_fun (*this, &ControlBar::master_moved));
}

ControlBar::~ControlBar ()
{
	_timer.disconnect ();
}

static void set_instance (ControlBar*);

/** a place to go to, or to play from: which one is said by the letter */
static void
place_icon (cairo_t* cr, double x, double y, double size, Color fg, bool play, char const* letter)
{
	const double u = size / 19, yc = y + size / 2;
	cairo_new_path (cr);
	if (play) {
		cairo_move_to (cr, x - 1 * u, yc - 6 * u);
		cairo_line_to (cr, x + 9 * u, yc);
		cairo_line_to (cr, x - 1 * u, yc + 6 * u);
	} else {
		fill_rect (cr, x - 1 * u, yc - 6 * u, 2 * u, 12 * u, fg);
		cairo_new_path (cr);
		cairo_move_to (cr, x + 10 * u, yc - 6 * u);
		cairo_line_to (cr, x + 1.5 * u, yc);
		cairo_line_to (cr, x + 10 * u, yc + 6 * u);
	}
	cairo_close_path (cr);
	set_color (cr, fg);
	cairo_fill (cr);
	text (cr, letter, x + 15.5 * u, yc, 11 * u, fg, Center, 600);
}

void
ControlBar::actions_ready ()
{
	if (_have_actions) {
		return;
	}
	_have_actions = true;
	set_instance (this);

	auto act = [] (char const* g, char const* n) { return ActionManager::get_action (g, n, false); };

	/* the first one is of Logic 13, and this one of Logic 11 */
	_panels->add ("explorador", _("Browser\nShows sound files to add to the project."), [] () { PublicEditor::instance ().logic_toggle_browser (); });
	_panels->add ("archivos", _("Library\nShows the patches for the selected track."), [] () { PublicEditor::instance ().logic_toggle_library (); });
	_panels->add ("inspector", _("Inspector\nShows region, track, and channel strip parameters."), act ("Editor", "show-editor-mixer"));
	_panels->add ("ayuda", _("Quick Help\nDescribes the item under the pointer."), [] () { PublicEditor::instance ().logic_toggle_quick_help (); });
	_panels->add ("herramientas", _("Toolbar\nContains buttons for key functions."), [] () { toggle_toolbar (); });
	_right->add ("explorador", _("Browser\nShows sound files to add to the project."), [] () { PublicEditor::instance ().logic_toggle_browser (); });

	_bottom->add ("lapiz", _("Editors\nShows the editor for the selected region."), act ("Common", "logic-toggle-editors"));
	_bottom->add ("perilla", _("Smart Controls\nShows the main controls for the selected track."), act ("Common", "logic-toggle-smart"));
	_bottom->add ("faders", _("Mixer\nShows all channel strips."), act ("Common", "logic-toggle-mixer"));

	put ("inspector", _panels, 2);
	put ("help", _panels, 3);
	put ("toolbar", _panels, 4);
	put ("editors", _bottom, 0);
	put ("smart", _bottom, 1);
	put ("mixer", _bottom, 2);

	/* in the order of Customize Control Bar and Display */
	auto locate = [this] (bool left, bool play) {
		if (Location* l = _session ? _session->locations ()->auto_loop_location () : 0) {
			_session->request_locate (left ? l->start_sample () : l->end_sample (), false, play ? MustRoll : RollIfAppropriate);
		}
	};
	auto chosen = [this] (bool play) {
		timepos_t a, z;
		if (_session && PublicEditor::instance ().get_selection_extents (a, z)) {
			_session->request_locate (a.samples (), false, play ? MustRoll : RollIfAppropriate);
		}
	};
	auto place = [this] (char const* key, bool play, char const* letter, std::string const& tip, std::function<void ()> f) {
		const int n = _transport->add ("", tip, f, 0, 43);
		_transport->set_painter (n, [play, letter] (cairo_t* cr, double x, double y, double size, Color fg) { place_icon (cr, x, y, size, fg, play, letter); });
		put (key, _transport, n);
	};
	put ("beginning", _transport, _transport->add ("inicio", _("Go to Beginning\nMoves the playhead to the beginning of the project."), act ("Transport", "GotoZero"), 0, 43));
	place ("position", false, "#", _("Go to Position\nAsks for a position and moves the playhead there."), [this] () { ask_position (); });
	place ("left-locator", false, "L", _("Go to Left Locator\nMoves the playhead to the beginning of the cycle area."), [locate] () { locate (true, false); });
	place ("right-locator", false, "R", _("Go to Right Locator\nMoves the playhead to the end of the cycle area."), [locate] () { locate (false, false); });
	place ("selection", false, "S", _("Go to Selection Start\nMoves the playhead to the beginning of what is selected."), [chosen] () { chosen (false); });
	place ("play-beginning", true, "B", _("Play from Beginning\nStarts playback from the beginning of the project."), [this] () {
		if (_session) {
			_session->request_locate (0, false, MustRoll);
		}
	});
	place ("play-window", true, "W", _("Play from Left Window Edge\nStarts playback from the first position that is seen."), [this] () {
		if (_session) {
			_session->request_locate (PublicEditor::instance ().leftmost_sample (), false, MustRoll);
		}
	});
	place ("play-left", true, "L", _("Play from Left Locator\nStarts playback from the beginning of the cycle area."), [locate] () { locate (true, true); });
	place ("play-right", true, "R", _("Play from Right Locator\nStarts playback from the end of the cycle area."), [locate] () { locate (false, true); });
	place ("play-selection", true, "S", _("Play from Selection\nStarts playback from the beginning of what is selected."), [chosen] () { chosen (true); });
	put ("rewind", _transport, _transport->add ("retroceder", _("Rewind\nMoves the playhead back by one bar."), [this] () { step (-1); }, 0, 43));
	put ("forward", _transport, _transport->add ("avanzar", _("Forward\nMoves the playhead forward by one bar."), [this] () { step (1); }, 0, 43));
	_stop = _transport->add ("inicio", _("Go to Beginning / Stop\nStops playback, or moves the playhead to the beginning."), [this] () {
		if (_session) {
			Logic::activate ("Transport", _session->transport_state_rolling () ? "Stop" : "GotoZero");
		}
	}, 0, 43);
	_play = _transport->add ("reproducir", _("Play\nStarts playback from the playhead or cycle area."), act ("Transport", "Roll"), 0x0e743aff, 43);
	_pause = _transport->add ("", _("Pause\nStops playback where it is, and goes on from there."), [this] () {
		if (_session) {
			_session->transport_state_rolling () ? _session->request_stop () : _session->request_roll ();
		}
	}, 0, 43);
	_transport->set_painter (_pause, [] (cairo_t* cr, double x, double y, double size, Color fg) {
		fill_rounded (cr, x + size * .2, y + size * .16, size * .2, size * .68, size * .05, fg);
		fill_rounded (cr, x + size * .6, y + size * .16, size * .2, size * .68, size * .05, fg);
	});
	_record = _transport->add ("grabar", _("Record\nRecords on the record-enabled tracks or, if there are none, on the selected one."), act ("Transport", "record-roll"), 0xb01f24ff, 43);
	_transport->set_icon_color (_record, 0xff3b3bff, 0xffffffff);
	_free = _transport->add ("", _("Free Tempo Recording\nRecords on the selected audio track alone, without the metronome. The tempo is found when the recording stops. Right-click to choose what is done with it."), [] () { FreeTempo::toggle (static_cast<Editor&> (PublicEditor::instance ())); }, 0xb01f24ff, 43);
	_transport->set_painter (_free, [] (cairo_t* cr, double x, double y, double size, Color fg) {
		const double c = size / 2;
		set_color (cr, fg);
		for (int i = 0; i < 12; ++i) {
			cairo_new_path (cr);
			cairo_arc (cr, x + c + cos (i * M_PI / 6) * size * .42, y + c + sin (i * M_PI / 6) * size * .42, size * .055, 0, 2 * M_PI);
			cairo_fill (cr);
		}
		cairo_new_path (cr);
		cairo_arc (cr, x + c, y + c, size * .22, 0, 2 * M_PI);
		cairo_fill (cr);
	});
	_transport->set_context (_free, sigc::mem_fun (*this, &ControlBar::free_menu));
	_capture = _transport->add ("", _("Flashback Capture\nMakes a region with what was played on the selected track while it was not recording."), act ("Editor", "logic-capture"), 0, 43);
	_transport->set_painter (_capture, [] (cairo_t* cr, double x, double y, double size, Color fg) {
		const double c = size / 2;
		set_color (cr, fg);
		cairo_set_line_width (cr, size * .085);
		rounded (cr, x + size * .1, y + size * .1, size * .8, size * .8, size * .2);
		cairo_stroke (cr);
		cairo_arc (cr, x + c, y + c, size * .17, 0, 2 * M_PI);
		cairo_fill (cr);
	});
	_cycle = _transport->add ("ciclo", _("Cycle\nRepeats the cycle area in the ruler."), act ("Transport", "Loop"), 0x917305ff, 43);

	put ("stop", _transport, _stop);
	put ("play", _transport, _play);
	put ("pause", _transport, _pause);
	put ("record", _transport, _record);
	put ("free-tempo", _transport, _free);
	put ("flashback", _transport, _capture);
	put ("cycle", _transport, _cycle);

	auto letters = [this] (char const* key, char const* s, std::string const& tip, std::function<void ()> f) {
		const int n = _modes->add ("", tip, f);
		_modes->set_painter (n, [s] (cairo_t* cr, double x, double y, double size, Color fg) { text (cr, s, x + size / 2, y + size / 2, size * .62, fg, Center, 500); });
		put (key, _modes, n);
		return n;
	};
	_sync = letters ("sync", "Sync", _("Sync\nFollows the clock of another program or machine."), [this] () {
		if (_session) {
			_session->config.set_external_sync (!_session->config.get_external_sync ());
		}
	});
	_replace = _modes->add ("reemplazar", _("Replace\nNew recordings replace existing material."), [this] () {
		if (_session) {
			const bool yn = _session->config.get_record_mode () == RecNonLayered;
			_session->config.set_record_mode (yn ? RecLayered : RecNonLayered);
		}
	});
	put ("replace", _modes, _replace);
	auto toggle = [&] (char const* key, char const* s, std::string const& tip, char const* action) {
		const int n = _modes->add ("", tip, act ("Transport", action), 0xb01f24ff);
		_modes->set_painter (n, [s] (cairo_t* cr, double x, double y, double size, Color fg) { text (cr, s, x + size / 2, y + size / 2, size * .62, fg, Center, 500); });
		put (key, _modes, n);
	};
	toggle ("autopunch", "Punch", _("Autopunch\nRecords only between the punch locators."), "TogglePunch");
	toggle ("auto-input", "Auto", _("Auto Input Monitoring\nThe input is heard only while it records."), "ToggleAutoInput");
	letters ("locators-playhead", "[\u2193", _("Set Left Locator by Playhead\nThe cycle area begins at the playhead."), [this] () { locator_here (true); });
	letters ("locators-playhead", "\u2193]", _("Set Right Locator by Playhead\nThe cycle area ends at the playhead."), [this] () { locator_here (false); });
	letters ("move-locators", "\u2190[ ]", _("Move Locators Backwards by Cycle Length\nThe cycle area goes to where it began."), [] () { Menus::move_locators (-1); });
	letters ("move-locators", "[ ]\u2192", _("Move Locators Forward by Cycle Length\nThe cycle area goes to where it ended."), [] () { Menus::move_locators (1); });
	_vari = _modes->add ("", _("Varispeed\nPlays all the project faster or slower. The tempo of the project does not change."), [this] () {
		if (_session) {
			Lcd::set_varispeed (*_session, !Varispeed::on (), Varispeed::mode (), Varispeed::ratio ());
		}
	}, 0xc26a00ff);
	put ("varispeed", _modes, _vari);
	_modes->set_painter (_vari, [] (cairo_t* cr, double x, double y, double size, Color fg) {
		text (cr, "\u2212", x + size * .22, y + size / 2, size * .85, fg, Center, 500);
		text (cr, "+", x + size * .78, y + size / 2, size * .85, fg, Center, 500);
	});
	_tuner = _modes->add ("", _("Tuner\nShows the pitch of the input of the selected audio track."), [] () { toggle_tuner (); }, 0x025ca1ff);
	_modes->set_painter (_tuner, [] (cairo_t* cr, double x, double y, double size, Color fg) {
		/* a tuning fork */
		cairo_save (cr);
		cairo_translate (cr, x + size / 2, y + size / 2);
		cairo_rotate (cr, .6);
		cairo_scale (cr, size, size);
		cairo_move_to (cr, -.15, -.42);
		cairo_line_to (cr, -.15, -.05);
		cairo_arc_negative (cr, 0, -.05, .15, M_PI, 0);
		cairo_line_to (cr, .15, -.42);
		cairo_move_to (cr, 0, .1);
		cairo_line_to (cr, 0, .42);
		set_color (cr, fg);
		cairo_set_line_width (cr, .09);
		cairo_stroke (cr);
		cairo_restore (cr);
	});
	put ("tuner", _modes, _tuner);
	_solo = _modes->add ("solo", _("Clear/Recall Solo\nTurns off all Solo buttons."), act ("Main", "cancel-solo"), 0x947108ff);

	put ("solo", _modes, _solo);

	_count->add_text ("1234", _("Count In\nPlays one bar before recording starts."), [this] () {
		if (_session) {
			_session->config.set_count_in (!_session->config.get_count_in ());
		}
	}, false);
	_count->set_on_color (0, 0x6a2ca6ff);
	_count->add ("metronomo", _("Metronome Click\nPlays a click on each beat."), act ("Transport", "ToggleClick"), 0x6a2ca6ff);
	_count->set_context (1, sigc::mem_fun (*this, &ControlBar::metronome_menu));
	_count->set_painter (1, [this] (cairo_t* cr, double x, double y, double size, Color fg) { metronome (cr, x, y, size, fg, _beat_light, _needle); });

	_right->add ("lista", _("List Editors\nEvents, markers, tempo and signature changes in lists."), [] () { PublicEditor::instance ().logic_side (0); });
	_right->add ("notas", _("Note Pad\nNotes about the project and the selected track."), [] () { PublicEditor::instance ().logic_side (1); });
	_right->add ("archivos", _("Project Files\nShows the information and files of the project."), [] () { PublicEditor::instance ().logic_side (2); });

	put ("count-in", _count, 0);
	put ("metronome", _count, 1);
	put ("lists", _right, 1);
	put ("notes", _right, 2);
	put ("files", _right, 3);
	_browser_at[0] = _panels;
	_browser_at[1] = _right;
	UIConfiguration::instance ().ParameterChanged.connect (sigc::track_obj ([this] (std::string const& p) {
		if (p == "logic-control-bar") {
			show_chosen ();
		}
	}, *this));
	show_chosen ();

	_timer = Timers::smooth_connect (sigc::mem_fun (*this, &ControlBar::update));
	update ();
}

void
ControlBar::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
	_lcd->set_session (s);
	Lcd::load_varispeed (s);
	update ();
}

/* every window of Ardour has a bar, the one of the main window is the one that is seen */
static std::vector<ControlBar*> bars;

static void
set_instance (ControlBar* b)
{
	bars.push_back (b);
}

static ControlBar*
seen_bar ()
{
	for (auto b : bars) {
		if (b->get_mapped ()) {
			return b;
		}
	}
	return 0;
}

bool
ControlBar::toolbar_shown ()
{
	ControlBar* the_bar = seen_bar ();
	return the_bar && the_bar->_tools->get_visible ();
}

void
ControlBar::toggle_toolbar ()
{
	ControlBar* the_bar = seen_bar ();
	if (!the_bar) {
		return;
	}
	const bool yn = !toolbar_shown ();
	if (yn) {
		the_bar->_tools->show ();
	} else {
		the_bar->_tools->hide ();
	}
	the_bar->_panels->set_active (4, yn);
}

void
ControlBar::metronome_menu ()
{
	using namespace Gtk::Menu_Helpers;
	_metro_menu.reset (new Gtk::Menu);
	_metro_menu->set_name ("ArdourContextMenu");
	Gtk::Menu& m = *_metro_menu;
	check_item (m, _("Click While Recording"), Config->get_clicking (), [] () { Config->set_clicking (!Config->get_clicking ()); });
	check_item (m, _("Click While Playing"), Config->get_clicking () && !Config->get_click_record_only (), [] () {
		const bool on = Config->get_clicking () && !Config->get_click_record_only ();
		Config->set_click_record_only (on);
		if (!on) {
			Config->set_clicking (true);
		}
	});
	separator (m);
	Menus::count_in_items (*submenu (m, _("Count-in")));
	separator (m);
	item (m, _("Metronome Settings…"), [] () { PublicEditor::instance ().logic_metronome_settings (); });
	_count->menu_below (*_metro_menu, 40);
}

void
ControlBar::more_menu ()
{
	Gtk::Menu* m    = fresh (_metro_menu);
	bool       some = false;
	for (Group const* g : { _transport, _modes, _count }) {
		if (g->away ()) {
			if (some) {
				separator (*m);
			}
			g->menu_items (*m);
			some = true;
		}
	}
	_more->menu_below (*m);
}

void
ControlBar::free_menu ()
{
	Gtk::Menu* m   = fresh (_metro_menu);
	const int  now = FreeTempo::choice ();
	check_item (*m, _("Ask After Recording"), now < 0, [] () { FreeTempo::set_choice (-1); });
	separator (*m);
	int n = 0;
	for (auto const& s : FreeTempo::choices ()) {
		check_item (*m, s, now == n, [n] () { FreeTempo::set_choice (n); });
		++n;
	}
	_transport->menu_below (*m, _transport->left_of (_free));
}

/** Logic 11: grey bar, the Library at the left and the Browser at the right */
void
ControlBar::set_look ()
{
	_look = logic11 ();
	_bar.set_background (bar_color ());
	_tools->set_background (bar_color ());
	show_chosen ();
	_bar.queue_resize ();
	ARDOUR_UI::instance ()->logic_menus_look ();
}

/** what has been chosen in Customize Control Bar and Display */
void
ControlBar::show_chosen ()
{
	if (!_browser_at[0]) {
		return;
	}
	for (auto const& p : _places) {
		std::get<1> (p)->set_visible (std::get<2> (p), BarItems::shown (std::get<0> (p)));
	}
	const bool browser = BarItems::shown ("browser");
	_panels->set_visible (0, _look != 1 && browser);
	_panels->set_visible (1, _look == 1);
	_right->set_visible (0, _look == 1 && browser);
	for (auto g : { _panels, _bottom, _transport, _modes, _count, _right }) {
		g->set_shown (g->any_visible ());
	}
	_master->set_shown (BarItems::shown ("output"));
	_bar.relayout ();
}

void
ControlBar::locator_here (bool left)
{
	Location* l = _session ? _session->locations ()->auto_loop_location () : 0;
	if (!l) {
		return;
	}
	Beats       a = l->start ().beats (), b = l->end ().beats ();
	const Beats len = b - a, now = timepos_t (_session->transport_sample ()).beats ();
	if (left) {
		a = now;
		b = b > a ? b : a + len;
	} else {
		b = now;
		a = a < b ? a : std::max (Beats (), b - len);
	}
	if (b > a) {
		PublicEditor::instance ().set_loop_range (timepos_t (a), timepos_t (b), _("set cycle area"));
	}
}

double
ControlBar::lcd_centre ()
{
	ControlBar* b = seen_bar ();
	int         x = 0, y = 0;
	if (b && b->_bar.get_window ()) {
		b->_bar.get_window ()->get_origin (x, y);
		x += b->_bar.get_allocation ().get_x ();
		return x + (b->_lcd->x () + b->_lcd->width () / 2) * scale ();
	}
	return -1;
}

int
ControlBar::lcd_bottom ()
{
	ControlBar* b = seen_bar ();
	int         x = 0, y = 0;
	if (!b || !b->_bar.get_window ()) {
		return 0;
	}
	b->_bar.get_window ()->get_origin (x, y);
	return y + b->_bar.get_allocation ().get_y () + px (b->_lcd->height () + 2);
}

void
ControlBar::step (int bars)
{
	if (!_session) {
		return;
	}
	TempoMap::SharedPtr map (TempoMap::use ());
	BBT_Time            b      = map->bbt_at (timepos_t (_session->transport_sample ()));
	const bool          inside = b.beats > 1 || b.ticks > 0;
	b.bars                     = std::max (1, b.bars + ((bars < 0 && inside) ? bars + 1 : bars));
	b.beats                    = 1;
	b.ticks                    = 0;
	_session->request_locate (timepos_t (map->quarters_at (BBT_Argument (b))).samples ());
}

void
ControlBar::master_moved (double v)
{
	if (_session && _session->master_out ()) {
		_session->set_control (_session->master_out ()->gain_control (), v <= 0 ? 0 : dB_to_coefficient (pos_to_db (v)), PBD::Controllable::UseGroup);
	}
}

void
ControlBar::update ()
{
	if (!_have_actions || !get_mapped ()) {
		return;
	}
	_lcd->update ();

	PublicEditor& ed (PublicEditor::instance ());
	if (_look != (int) logic11 ()) {
		set_look ();
	}
	_panels->set_active (0, ed.logic_browser_shown ());
	_panels->set_active (1, ed.logic_library_shown ());
	_right->set_active (0, ed.logic_browser_shown ());
	_panels->set_active (3, ed.logic_quick_help_shown ());
	for (int i = 0; i < 3; ++i) {
		_right->set_active (i + 1, ed.logic_side_shown (i));
	}
	_bottom->set_active (0, ed.logic_editors_shown ());
	_bottom->set_active (1, ed.logic_smart_shown ());
	_bottom->set_active (2, ed.logic_mixer_shown ());

	if (!_session) {
		return;
	}

	const bool rolling   = _session->transport_state_rolling () || ed.logic_hushed ();
	const bool recording = _session->record_status () != Disabled;
	const double passed  = _clock.lap ();

	_transport->set_icon (_stop, rolling ? "parar" : "inicio");
	_transport->set_active (_play, rolling);
	_transport->set_active (_record, recording);
	_transport->set_on_color (_record, 0xb01f24ff);
	_transport->set_active (_free, FreeTempo::on ());
	_transport->set_enabled (_capture, Capture::any ());
	_transport->set_active (_cycle, _session->get_play_loop ());

	_modes->set_active (_sync, _session->config.get_external_sync ());
	_modes->set_active (_replace, _session->config.get_record_mode () == RecNonLayered);
	_modes->set_active (_vari, Varispeed::on ());
	_modes->set_active (_tuner, tuner_shown ());
	_modes->set_active (_solo, _session->soloing () || _session->listening ());
	_count->set_active (0, _session->config.get_count_in ());

	/* on each beat the metronome lights up and its needle changes side */
	double light = 0, needle = 0;
	if (rolling && _count->get_active (1)) {
		const timepos_t   here (std::max<samplepos_t> (0, shown_sample (_session)));
		const TempoMetric tm (TempoMap::use ()->metric_at (here));
		const BBT_Time    b    = TempoMap::use ()->bbt_at (here);
		const double      secs = b.ticks / 1920. * 60 / std::max (1., tm.tempo ().note_types_per_minute () * tm.meter ().note_value () / tm.tempo ().note_type ());
		const bool        odd  = (b.bars * (int) tm.meter ().divisions_per_bar () + b.beats) % 2;
		const double      f    = std::min (1., secs / .16), s = f * f * (3 - 2 * f);
		light                  = std::max (0., 1 - secs / .28);
		needle                 = odd ? s : 1 - s;
	}
	if (fabs (light - _beat_light) > .004 || fabs (needle - _needle) > .004) {
		_beat_light = light;
		_needle     = needle;
		_count->redraw ();
	}

	std::shared_ptr<Route> m = _session->master_out ();
	if (m) {
		if (!_master->dragging ()) {
			const double g = m->gain_control ()->get_value ();
			_master->set_value (g > 0 ? db_to_pos (accurate_coefficient_to_dB (g)) : 0);
		}
		double db = -200;
		for (uint32_t i = 0; i < m->peak_meter ()->input_streams ().n_audio (); ++i) {
			db = std::max<double> (db, m->peak_meter ()->meter_level (i, MeterPeak));
		}
		const double l = db <= -60 ? 0 : std::min (1., (db + 60) / 60);
		_level         = std::max (l, _level - meter_fall () / 60 * passed);
		_master->set_level (_level);
	}
}

} // namespace Logic
