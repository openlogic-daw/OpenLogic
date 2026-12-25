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

#include <ytkmm/menu_elems.h>
#include <ytkmm/toggleaction.h>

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

#include "ardour_ui.h"
#include "logic_bar.h"
#include "public_editor.h"
#include "timers.h"
#include "ui_config.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace Temporal;

namespace Logic {

void
activate (char const* group, char const* action)
{
	Glib::RefPtr<Gtk::Action> a = ActionManager::get_action (group, action, false);
	if (a) {
		a->activate ();
	}
}

/* ---- LCD ---- */

Lcd::Mode          Lcd::_mode = Lcd::Custom;
sigc::signal<void> Lcd::ModeChanged;

Lcd::Lcd ()
	: _smpte ("|00:|00:00:00.00")
	, _pos ("|000|1 1 1 |00|1")
	, _left (_pos)
	, _right (_pos)
	, _meter ("4/4")
	, _div ("/16")
	, _tempo (120)
	, _shown_tempo (120)
	, _cpu (0)
	, _hd (0)
	, _progress (0)
	, _state (0x3f7fd8ff)
	, _hx (-1)
	, _grab (0)
	, _grab_y (0)
{
	ModeChanged.connect (sigc::mem_fun (*this, &Lcd::redraw));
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

void
Lcd::update ()
{
	std::string smpte = "|00:|00:00:00.00", pos = "|000|1 1 1 |00|1", left = pos, right = pos, meter = "4/4";
	double      tempo = 120, cpu = 0, hd = 0, progress = 0;
	Color       state = 0x3f7fd8ff;

	if (_session) {
		const samplepos_t    now = _session->audible_sample ();
		const timepos_t      t (now);
		TempoMap::SharedPtr  map (TempoMap::use ());

		pos = bbt (t);

		const double secs = std::max (0., now / (double) _session->nominal_sample_rate ());
		const double fps  = _session->timecode_frames_per_second ();
		const int    is   = (int) secs;
		const double fr   = (secs - is) * fps;
		char         buf[64];
		snprintf (buf, sizeof (buf), "|%02d:|%02d:%02d:%02d.%02d", is / 3600, (is / 60) % 60, is % 60, (int) fr, (int) ((fr - (int) fr) * 80));
		smpte = buf;

		Location* loop = _session->locations ()->auto_loop_location ();
		if (loop) {
			left  = bbt (loop->start ());
			right = bbt (loop->end ());
		} else {
			right = bbt (timepos_t (map->quarters_at (BBT_Argument (5, 1, 0))));
		}

		const TempoMetric m (map->metric_at (t));
		tempo = m.tempo ().note_types_per_minute ();
		snprintf (buf, sizeof (buf), "%d/%d", (int) m.meter ().divisions_per_bar (), m.meter ().note_value ());
		meter = buf;

		cpu = _session->engine ().get_dsp_load () / 100.;
		hd  = 1. - _session->playback_load () / 100.;

		const samplepos_t end = std::max<samplepos_t> (_session->current_end_sample (), 1);
		progress = std::min (1., std::max (0., now / (double) end));

		if (_session->actively_recording ()) {
			state = 0xff4545ff;
		} else if (_session->soloing ()) {
			state = 0xd3a51aff;
		}
	}
	cpu      = std::min (1., std::max (0., cpu));
	hd       = std::min (1., std::max (0., hd));
	cpu      = rint ((_cpu * .8 + cpu * .2) * 440) / 440;
	progress = rint (progress * 1194) / 1194;

	if (smpte != _smpte || pos != _pos || left != _left || right != _right || meter != _meter || fabs (tempo - _tempo) > 1e-6
	    || cpu != _cpu || fabs (hd - _hd) > .02 || progress != _progress || state != _state) {
		_smpte    = smpte;
		_pos      = pos;
		_left     = left;
		_right    = right;
		_meter    = meter;
		_tempo    = tempo;
		_cpu      = cpu;
		_hd       = hd;
		_progress = progress;
		_state    = state;
		redraw ();
	}
	if (_grab != 1) {
		_shown_tempo = _tempo;
	}
}

static void
separator (cairo_t* cr, double x)
{
	fill_rect (cr, x, 6, 1, 34, 0x23282aff);
}

void
Lcd::paint (cairo_t* cr, double w, double h)
{
	fill_rounded (cr, 0, 1, w, h, 9, 0x33383aff);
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

	if (large || _mode == Beats || _mode == Time || _mode == BeatsProject) {
		/* one long line with its captions */
		const double x = 356;
		if (_mode == BeatsProject) {
			line (cr, split (_pos), x, 16, 24);
		} else {
			line (cr, split (time ? _smpte : _pos), x, 16, 29);
		}
		text (cr, time ? "hr    min    sec    fr" : "bar  beat  div  tick", x, 38, 10.5, 0x858d90ff, Right, 400);
		separator (cr, 374.5);
		if (_mode != Time && _mode != Beats) {
			snprintf (buf, sizeof (buf), _mode == BeatsProject ? "%.4f" : "%.2f", _shown_tempo);
			text (cr, buf, 427, 16, _mode == BeatsProject ? 19 : 21, fg, Center, 300, 0, Display | Tabular);
			text (cr, _mode == BeatsProject ? "Keep Tempo" : "Tempo", 427, 38, 10.5, 0x858d90ff, Center, 400);
			separator (cr, 480);
			text (cr, _meter, 525, 16, 21, fg, Center, 300, 0, Display | Tabular);
			text (cr, "Time", 525, 38, 10.5, 0x858d90ff, Center, 400);
		}
	} else {
		line (cr, split (_smpte), 138.3, y1, 18.5);
		line (cr, split (_pos), 138.3, y2, 18.5);
		separator (cr, 146.3);
		line (cr, split (_left), 266.4, y1, 18.5);
		line (cr, split (_right), 266.4, y2, 18.5);
		separator (cr, 274.4);
		snprintf (buf, sizeof (buf), "%.4f", _shown_tempo);
		text (cr, buf, 327.4, 16.2, 19, fg, Center, 300, 0, Display | Tabular);
		text (cr, "Keep Tempo", 327.4, 34.9, 10.5, 0xc3cacdff, Center, 400);
		separator (cr, 379.4);
		text (cr, _meter, 414.7, 13, 18, fg, Right, 300, 0, Display | Tabular);
		text (cr, _div, 414.7, 33, 14, fg, Right, 300, 0, Display | Tabular);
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
			fill_rect (cr, 517, rows[i].y - 2, 44 * (i ? _hd : _cpu), 4, 0x8fa3adff);
			cairo_restore (cr);
		}
	}

	if (_hx >= 570) {
		fill_rect (cr, 570, 0, 27, 46, 0xffffff12);
	}
	icon (cr, "abajo", 577.5, 17, 12, fg);

	fill_rect (cr, 0, h - 2, w, 2, 0x1d2123ff);
	fill_rect (cr, 0, h - 2, w * _progress, 2, _state);
	cairo_restore (cr);
}

static int
lcd_zone (double x, int mode)
{
	if (x >= 570) {
		return 3; /* arrow */
	}
	if (mode == Lcd::Custom || mode == Lcd::BeatsTime) {
		return x < 146 ? 2 : x < 274 ? 4 : x < 379 ? 1 : x < 423 ? 5 : 0;
	}
	return x < 374 ? 2 : x < 480 ? 1 : 5;
}

std::string
Lcd::tip () const
{
	switch (_hx < 0 ? 0 : lcd_zone (_hx, _mode)) {
		case 1: return _("Tempo\nDrag vertically to speed up or slow down the tempo.");
		case 2: return _("Position\nDrag vertically to move the playhead. Double-click to type a position.");
		case 3: return _("Display Mode\nChooses what the LCD shows.");
		case 4: return _("Locators\nLeft and right edge of the cycle area.");
		case 5: return _("Time Signature\nClick to choose another one.");
	}
	return "";
}

void
Lcd::hover (double x, double)
{
	if ((x >= 570) != (_hx >= 570)) {
		_hx = x;
		redraw ();
	}
	_hx = x;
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
	menu_below (*_meter_menu, 380);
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
	for (char c : _pos) {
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
	const int z = lcd_zone (x, _mode);

	if (z == 3 || ev->button == 3) {
		if (ev->type != GDK_BUTTON_PRESS) {
			return false;
		}
		_menu.reset (new Gtk::Menu);
		_menu->set_name ("ArdourContextMenu");
		static struct { Mode m; char const* t; } const modes[] = {
			{ BeatsProject, N_("Beats & Project") }, { BeatsProjectLarge, N_("Beats & Project (Large)") },
			{ BeatsTime, N_("Beats & Time") }, { BeatsTimeLarge, N_("Beats & Time (Large)") },
			{ Beats, N_("Beats") }, { Time, N_("Time") }, { Custom, N_("Custom") }
		};
		Gtk::RadioMenuItem::Group g;
		for (auto const& i : modes) {
			_menu->items ().push_back (RadioMenuElem (g, _(i.t)));
			Gtk::RadioMenuItem* r = dynamic_cast<Gtk::RadioMenuItem*> (&_menu->items ().back ());
			r->set_active (i.m == _mode);
			const Mode m = i.m;
			r->signal_activate ().connect ([this, m, r] () { if (r->get_active ()) { choose_mode (m); } });
		}
		if (z == 1) {
			/* Smart Tempo: what a recording does with the tempo */
			_menu->items ().push_back (SeparatorElem ());
			const bool adapt = PublicEditor::instance ().logic_tempo_adapts ();
			for (int a = 0; a < 2; ++a) {
				_menu->items ().push_back (CheckMenuElem (a ? _("ADAPT \u2013 Adapt Project Tempo") : _("KEEP \u2013 Keep Project Tempo")));
				Gtk::CheckMenuItem* i = dynamic_cast<Gtk::CheckMenuItem*> (&_menu->items ().back ());
				i->set_active (adapt == (a == 1));
				i->signal_activate ().connect ([a] () { PublicEditor::instance ().logic_set_tempo_adapts (a); });
			}
		}
		_menu->items ().push_back (SeparatorElem ());
		_menu->items ().push_back (MenuElem (_("Customize Control Bar and Display…"), [] () { ARDOUR_UI::instance ()->show_ui_prefs (); }));
		menu_below (*_menu, z == 3 ? 420 : x);
		return false;
	}
	if (ev->button != 1 || !_session) {
		return false;
	}
	if (ev->type == GDK_2BUTTON_PRESS) {
		_grab = 0;
		if (z == 1) {
			char buf[32];
			snprintf (buf, sizeof (buf), "%.4f", _tempo);
			ask (*bar (), _("Tempo"), buf, [] (std::string const& s) {
				const double v = g_ascii_strtod (s.c_str (), 0);
				if (v >= 5 && v <= 990) {
					PublicEditor::instance ().logic_set_tempo (v);
				}
			});
		} else if (z == 2) {
			ask_position ();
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
	if (z == 1 || z == 2) {
		_grab   = z;
		_grab_y = y;
		return true;
	}
	return false;
}

void
Lcd::drag (double, double y, GdkEventMotion* ev)
{
	if (_grab == 1) {
		const double k = (ev->state & GDK_SHIFT_MASK) ? .1 : 1;
		_shown_tempo   = std::min (990., std::max (5., _tempo - rint ((y - _grab_y) / 3 * k * 10) / 10));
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
Lcd::release (double, double, GdkEventButton*)
{
	const int g = _grab;
	if (g == 1 && fabs (_shown_tempo - _tempo) > .001) {
		PublicEditor::instance ().logic_set_tempo (_shown_tempo);
	}
	_grab = 0;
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
		fill_rect (cr, 0, 0, w, 1, 0x111111ff);
		double x = left (w);
		for (int i = 0; i < count; ++i, x += 82) {
			if (_hover == i) {
				fill_rounded (cr, x, 4.5, 78, 48, 8, _pressed == i ? 0xffffff22 : 0xffffff12);
			}
			const std::string            s = _(all[i].text);
			const std::string::size_type b = text_width (s, 11) > 78 ? s.rfind (' ') : std::string::npos;
			if (b == std::string::npos) {
				icon (cr, all[i].icon, x + 29, 10, 20, 0xcfcfcfff, 0x202425ff);
				text (cr, s, x + 39, 41, 11, 0xcfcfcfff, Center);
			} else {
				icon (cr, all[i].icon, x + 29, 4, 20, 0xcfcfcfff, 0x202425ff);
				text (cr, s.substr (0, b), x + 39, 32, 11, 0xcfcfcfff, Center);
				text (cr, s.substr (b + 1), x + 39, 45, 11, 0xcfcfcfff, Center);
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
	: _bar (54, 10, 10, 10)
	, _tools (0)
	, _have_actions (false)
	, _blink (0)
	, _level (0)
{
	const Color bg = 0x202425ff;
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
	_right     = _bar.add (new Group (Group::Capsule));

	for (auto g : { _panels, _bottom, _transport, _modes, _count, _right }) {
		g->set_offset (-3);
	}
	_lcd->set_offset (-1);
	_master->set_offset (-2);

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

void
ControlBar::actions_ready ()
{
	if (_have_actions) {
		return;
	}
	_have_actions = true;
	set_instance (this);

	auto act = [] (char const* g, char const* n) { return ActionManager::get_action (g, n, false); };

	_panels->add ("explorador", _("Browser\nShows sound files to add to the project."), [] () { PublicEditor::instance ().logic_toggle_browser (); });
	_panels->add ("inspector", _("Inspector\nShows region, track, and channel strip parameters."), act ("Editor", "show-editor-mixer"));
	_panels->add ("ayuda", _("Quick Help\nDescribes the item under the pointer."), [] () { PublicEditor::instance ().logic_toggle_quick_help (); });
	_panels->add ("herramientas", _("Toolbar\nContains buttons for key functions."), [] () { toggle_toolbar (); });

	_bottom->add ("perilla", _("Smart Controls\nShows the main controls for the selected track."), act ("Common", "logic-toggle-smart"));
	_bottom->add ("faders", _("Mixer\nShows all channel strips."), act ("Common", "logic-toggle-mixer"));
	_bottom->add ("lapiz", _("Editors\nShows the editor for the selected region."), act ("Common", "logic-toggle-editors"));

	_transport->add ("retroceder", _("Rewind\nMoves the playhead back by one bar."), [this] () { step (-1); }, 0, 43);
	_transport->add ("avanzar", _("Forward\nMoves the playhead forward by one bar."), [this] () { step (1); }, 0, 43);
	_transport->add ("inicio", _("Go to Beginning / Stop\nStops playback, or moves the playhead to the beginning."), [this] () {
		if (_session) {
			Logic::activate ("Transport", _session->transport_state_rolling () ? "Stop" : "GotoZero");
		}
	}, 0, 43);
	_transport->add ("reproducir", _("Play\nStarts playback from the playhead or cycle area."), act ("Transport", "Roll"), 0x0e743aff, 43);
	_transport->add ("grabar", _("Record\nRecords on the record-enabled tracks."), act ("Transport", "record-roll"), 0xb01f24ff, 43);
	_transport->set_icon_color (4, 0xff3b3bff, 0xffffffff);
	_transport->add ("ciclo", _("Cycle\nRepeats the cycle area in the ruler."), act ("Transport", "Loop"), 0x917305ff, 43);

	_modes->add ("reemplazar", _("Replace\nNew recordings replace existing material."), [this] () {
		if (_session) {
			const bool yn = _session->config.get_record_mode () == RecNonLayered;
			_session->config.set_record_mode (yn ? RecLayered : RecNonLayered);
		}
	});
	_modes->add ("latencia", _("Low Latency Monitoring Mode\nPlays without plug-in delay compensation."), act ("Main", "ToggleLatencyCompensation"));
	_modes->add ("afinador", _("Tuner\nShows the spectrum of the selected tracks."), act ("Window", "toggle-rtawindow"));
	_modes->add ("solo", _("Clear/Recall Solo\nTurns off all Solo buttons."), act ("Main", "cancel-solo"), 0x947108ff);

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

	_timer = Timers::super_rapid_connect (sigc::mem_fun (*this, &ControlBar::update));
	update ();
}

void
ControlBar::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
	_lcd->set_session (s);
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
	the_bar->_panels->set_active (3, yn);
}

void
ControlBar::metronome_menu ()
{
	using namespace Gtk::Menu_Helpers;
	_metro_menu.reset (new Gtk::Menu);
	_metro_menu->set_name ("ArdourContextMenu");
	Glib::RefPtr<Gtk::ToggleAction> a = ActionManager::get_toggle_action ("Transport", "ToggleClickOnRec", false);
	_metro_menu->items ().push_back (CheckMenuElem (_("Simple Mode: Click While Recording Only")));
	Gtk::CheckMenuItem* i = dynamic_cast<Gtk::CheckMenuItem*> (&_metro_menu->items ().back ());
	i->set_active (Config->get_click_record_only ());
	i->signal_activate ().connect ([] () { Config->set_click_record_only (!Config->get_click_record_only ()); });
	_metro_menu->items ().push_back (SeparatorElem ());
	_metro_menu->items ().push_back (MenuElem (_("Metronome Settings…"), [] () { PublicEditor::instance ().logic_metronome_settings (); }));
	_count->menu_below (*_metro_menu, 40);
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
	_panels->set_active (0, ed.logic_browser_shown ());
	_panels->set_active (2, ed.logic_quick_help_shown ());
	for (int i = 0; i < 3; ++i) {
		_right->set_active (i, ed.logic_side_shown (i));
	}
	_bottom->set_active (0, ed.logic_smart_shown ());
	_bottom->set_active (1, ed.logic_mixer_shown ());
	_bottom->set_active (2, ed.logic_editors_shown ());

	if (!_session) {
		return;
	}

	const bool rolling   = _session->transport_state_rolling ();
	const bool recording = _session->record_status () != Disabled;
	_blink               = (_blink + 1) % 25; /* one second */

	_transport->set_icon (2, rolling ? "parar" : "inicio");
	_transport->set_active (3, rolling);
	_transport->set_active (4, recording);
	_transport->set_on_color (4, (_blink < 13 || UIConfiguration::instance ().get_no_strobe ()) ? 0xb01f24ff : 0x5c1517ff);
	_transport->set_active (5, _session->get_play_loop ());

	_modes->set_active (0, _session->config.get_record_mode () == RecNonLayered);
	_modes->set_active (3, _session->soloing () || _session->listening ());
	_count->set_active (0, _session->config.get_count_in ());

	/* on each beat the metronome lights up and its needle changes side */
	double light = 0, needle = 0;
	if (rolling && _count->get_active (1)) {
		const timepos_t   now (std::max<samplepos_t> (0, _session->audible_sample ()));
		const TempoMetric tm (TempoMap::use ()->metric_at (now));
		const BBT_Time    b    = TempoMap::use ()->bbt_at (now);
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
		_level         = std::max (l, _level - .02);
		_master->set_level (_level);
	}
}

} // namespace Logic
