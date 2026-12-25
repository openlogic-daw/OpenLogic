/*
 * OpenLogic - channel strips of the inspector and the Mixer
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cctype>
#include <cmath>
#include <cstdio>

#include "gtkmm2ext/keyboard.h"

#include "ardour/automation_list.h"
#include "ardour/dB.h"
#include "ardour/gain_control.h"
#include "ardour/io.h"
#include "ardour/meter.h"
#include "ardour/monitor_control.h"
#include "ardour/mute_control.h"
#include "ardour/plugin.h"
#include "ardour/plugin_insert.h"
#include "ardour/port_insert.h"
#include "ardour/record_enable_control.h"
#include "ardour/route.h"
#include "ardour/route_group.h"
#include "ardour/selection.h"
#include "ardour/send.h"
#include "ardour/session.h"
#include "ardour/solo_control.h"
#include "ardour/track.h"

#include "logic_bar.h"
#include "editor.h"
#include "logic_dialogs.h"
#include "logic_menus.h"
#include "logic_stacks.h"
#include "logic_strip.h"
#include "mixer_strip.h"
#include "mixer_ui.h"
#include "plugin_selector.h"
#include "processor_box.h"
#include "public_editor.h"
#include "route_group_menu.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;
using Gtkmm2ext::Keyboard;

namespace Logic {

static const int    marks[]   = { 0, 3, 6, 9, 12, 15, 18, 21, 24, 30, 35, 40, 45, 50, 60 };
static const int    n_marks   = 15;
static const double fader_h   = 146;
static const double cap_h     = 36;
static const double bar_h     = 40;
static const double labels_w  = 84;
static const double channel_w = 75;

static sigc::signal<void> ResetPeaks;

/** height of a level in the meter, linear between the marks of the scale */
static double
meter_pos (double db)
{
	const double d = -db;
	if (d <= 0) {
		return 1;
	}
	if (d >= 60) {
		return 0;
	}
	int i = 0;
	while (marks[i + 1] <= d) {
		++i;
	}
	return 1 - (i + (d - marks[i]) / (marks[i + 1] - marks[i])) / (n_marks - 1);
}

static bool
blink_on (double period)
{
	return fmod (g_get_monotonic_time () / 1e6, period) < period / 2;
}

/* ---- */

Strip::Rows
Strip::rows (Where w, int fx, int sends)
{
	Rows   r;
	double y  = w == Mixer ? 10 : 0;
	r.setting = y;
	r.eq      = y + 33;
	r.input   = y + 66;
	r.fx      = y + 89;
	r.sends   = r.fx + fx * 21 + 3;
	r.output  = r.sends + sends * 21 + 3;
	r.group   = r.output + 23;
	r.mode    = r.group + 23;
	r.icon    = r.mode + 23;
	r.pan     = w == Mixer ? r.icon + 31 : r.icon;
	r.db      = r.pan + 45;
	r.fader   = r.db + 27;
	r.rec     = r.fader + fader_h + 6;
	r.mute    = r.rec + 24;
	r.name    = r.mute + (w == Mixer ? 47 : 26);
	r.end     = r.name + 26;
	return r;
}

double
Strip::height_for (Where w, int fx, int sends)
{
	return rows (w, fx, sends).end;
}

Strip::Strip (Where w, bool divider)
	: Area (w == Mixer ? channel_w : 118, height_for (w, 2, 1))
	, _where (w)
	, _divider (divider)
	, _master (false)
	, _nfx (2)
	, _nsends (1)
	, _hover ({ Nothing, 0 })
	, _grab ({ Nothing, 0 })
	, _grab_y (0)
	, _grab_value (0)
	, _level { -200, -200 }
	, _peak (-200)
	, _state (0)
{
	set_background (w == Mixer ? 0x262626ff : 0x222222ff);
	_timer = Timers::super_rapid_connect (sigc::mem_fun (*this, &Strip::update));
	ResetPeaks.connect (sigc::track_obj ([this] () { _peak = -200; }, *this));
}

Strip::~Strip ()
{
	_timer.disconnect ();
}

void
Strip::reset_peaks ()
{
	ResetPeaks ();
}

void
Strip::set_route (std::shared_ptr<Route> r, bool master)
{
	if (_route.lock () == r && _master == master) {
		return;
	}
	_route    = r;
	_master   = master;
	_peak     = -200;
	_level[0] = _level[1] = -200;
	_grab     = { Nothing, 0 };
	_state    = 0;
	queue_draw ();
}

void
Strip::set_rows (int fx, int sends)
{
	if (fx == _nfx && sends == _nsends) {
		return;
	}
	_nfx    = fx;
	_nsends = sends;
	set_design_size (_where == Mixer ? channel_w : 118, height_for (_where, fx, sends));
	queue_draw ();
}

double
Strip::inner () const
{
	return _where == Mixer ? 64 : _divider ? 71 : 72;
}

double
Strip::fader_left () const
{
	return left () + (inner () - 62) / 2;
}

MixerStrip*
Strip::backend () const
{
	std::shared_ptr<Route> r = _route.lock ();
	return r && Mixer_UI::instance () ? Mixer_UI::instance ()->strip_by_route (r) : 0;
}

std::shared_ptr<GainControl>
Strip::gain () const
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return std::shared_ptr<GainControl> ();
	}
	return _master && r->volume_control () ? r->volume_control () : r->gain_control ();
}

static std::vector<std::shared_ptr<Processor> >
route_effects (std::shared_ptr<Route> r)
{
	std::vector<std::shared_ptr<Processor> > v;
	r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
		std::shared_ptr<Processor> p = w.lock ();
		if (!p || !p->display_to_user ()) {
			return;
		}
		std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (p);
		if ((pi && !pi->is_instrument ()) || std::dynamic_pointer_cast<PortInsert> (p)) {
			v.push_back (p);
		}
	});
	return v;
}

static std::vector<std::shared_ptr<Processor> >
route_sends (std::shared_ptr<Route> r)
{
	std::vector<std::shared_ptr<Processor> > v;
	for (uint32_t n = 0;; ++n) {
		std::shared_ptr<Processor> p = r->nth_send (n);
		if (!p) {
			break;
		}
		v.push_back (p);
	}
	return v;
}

std::vector<std::shared_ptr<Processor> >
Strip::effects () const
{
	std::shared_ptr<Route> r = _route.lock ();
	return r && !_master ? route_effects (r) : std::vector<std::shared_ptr<Processor> > ();
}

std::vector<std::shared_ptr<Processor> >
Strip::sends () const
{
	std::shared_ptr<Route> r = _route.lock ();
	return r && !_master ? route_sends (r) : std::vector<std::shared_ptr<Processor> > ();
}

void
Strip::count (std::shared_ptr<Route> r, int& fx, int& sends)
{
	fx    = std::max<int> (fx, route_effects (r).size () + 1);
	sends = std::max<int> (sends, route_sends (r).size () + 1);
}

static std::shared_ptr<Processor>
find_eq (std::vector<std::shared_ptr<Processor>> const& fx)
{
	for (auto const& p : fx) {
		std::string n = p->display_name ();
		std::transform (n.begin (), n.end (), n.begin (), [] (unsigned char c) { return std::tolower (c); });
		const std::string::size_type i = n.find ("eq");
		if (i != std::string::npos && (i == 0 || !std::isalpha ((unsigned char) n[i - 1]) || n.find ("equal") != std::string::npos)) {
			return p;
		}
	}
	return std::shared_ptr<Processor> ();
}

std::shared_ptr<Processor>
Strip::equalizer () const
{
	return find_eq (effects ());
}

void
Strip::open_channel_eq (std::shared_ptr<Route> r)
{
	MixerStrip* b = r && Mixer_UI::instance () ? Mixer_UI::instance ()->strip_by_route (r) : 0;
	if (!b) {
		return;
	}
	std::shared_ptr<Processor> p = find_eq (route_effects (r));
	if (!p) {
		Session&                s  = r->session ();
		std::shared_ptr<Plugin> pl = find_plugin (s, "urn:ardour:a-eq", ARDOUR::LV2);
		if (!pl) {
			return;
		}
		p.reset (new PluginInsert (s, *r, pl));
		/* first of the effects, but after the instrument */
		if (r->the_instrument () ? r->add_processor (p, PreFader) : r->add_processor_by_index (p, 0)) {
			return;
		}
	}
	/* the mixer has to know of it before it has a window */
	Glib::signal_timeout ().connect_once ([r, p] () {
		if (MixerStrip* b = Mixer_UI::instance ()->strip_by_route (r)) {
			b->processor_box.edit_processor (p);
		}
	}, 80);
}

std::shared_ptr<AutomationControl>
Strip::send_level (int n) const
{
	std::shared_ptr<Route> r = _route.lock ();
	return r ? r->send_level_controllable (n) : std::shared_ptr<AutomationControl> ();
}

static double
control_db (std::shared_ptr<AutomationControl> c)
{
	const double g = c ? c->get_value () : 0;
	return g > 0 ? accurate_coefficient_to_dB (g) : -INFINITY;
}

static std::string
io_label (std::string s, bool input, bool midi)
{
	if (s.empty () || s == "-") {
		return input ? _("No Input") : _("No Output");
	}
	if (s == "Master") {
		return "Stereo Out";
	}
	if (std::isdigit ((unsigned char) s[0])) {
		std::replace (s.begin (), s.end (), '+', '-');
		return std::string (input ? "Input " : "Output ") + s;
	}
	return s;
}

static bool
is_strip_track (std::shared_ptr<Route> r)
{
	return std::dynamic_pointer_cast<Track> (r) != 0;
}

/** is there automation to read? */
static bool
has_automation (std::shared_ptr<Route> r)
{
	for (std::shared_ptr<AutomationControl> c : { std::shared_ptr<AutomationControl> (r->gain_control ()), r->pan_azimuth_control (), std::shared_ptr<AutomationControl> (r->mute_control ()) }) {
		if (c && c->alist () && !c->alist ()->empty ()) {
			return true;
		}
	}
	return false;
}

static char const*
mode_name (std::shared_ptr<Route> r)
{
	switch (r->gain_control ()->automation_state ()) {
		case Write: return _("Write");
		case Touch: return _("Touch");
		case Latch: return _("Latch");
		case ARDOUR::Off: return has_automation (r) ? _("Off") : _("Read");
		default: return _("Read");
	}
}

/* ---- polling ---- */

void
Strip::update ()
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r || !get_mapped ()) {
		return;
	}

	/* meters: only their part is painted again */
	const uint32_t n    = r->peak_meter ()->input_streams ().n_total ();
	const Rows     rw   = rows (_where, _nfx, _nsends);
	double         now[2] = { -200, -200 };
	for (uint32_t i = 0; i < n; ++i) {
		const double db = meter_db (r, i);
		now[i % 2]      = std::max (now[i % 2], db);
	}
	if (n == 1) {
		now[1] = now[0];
	}
	if (_master && r->volume_control ()) {
		const double v = control_db (r->volume_control ());
		now[0] += v;
		now[1] += v;
	}
	const double loudest = std::max (now[0], now[1]);
	const double s       = scale ();
	bool         moved   = false;
	for (int c = 0; c < 2; ++c) {
		if (rint (meter_pos (now[c]) * fader_h * s) != rint (meter_pos (_level[c]) * fader_h * s)) {
			moved = true;
		}
		_level[c] = now[c];
	}
	const int x0 = get_has_window () ? 0 : 0;
	if (moved) {
		queue_draw_area (get_allocation ().get_x () + x0 + (int) floor ((fader_left () + 51) * s), get_allocation ().get_y () + (int) floor (rw.fader * s), (int) ceil (12 * s), (int) ceil (fader_h * s));
	}
	if (loudest > _peak && loudest > -60 && r->session ().transport_rolling ()) {
		if (rint (loudest * 10) != rint (_peak * 10)) {
			queue_draw_area (get_allocation ().get_x () + (int) floor (left () * s), get_allocation ().get_y () + (int) floor (rw.db * s), (int) ceil (inner () * s), (int) ceil (21 * s));
		}
		_peak = loudest;
	}

	size_t h = 0;
	mix (h, route_name (r));
	mix (h, route_icon (r));
	mix (h, r->presentation_info ().color ());
	mix (h, r->is_selected ());
	mix (h, rint (control_db (gain ()) * 100));
	mix (h, r->mute_control ()->muted ());
	mix (h, r->solo_control ()->soloed ());
	mix (h, !r->mute_control ()->muted () && r->muted_by_others_soloing () && blink_on (1.1));
	if (r->pan_azimuth_control ()) {
		mix (h, r->pan_azimuth_control ()->get_value ());
	}
	mix (h, std::string (mode_name (r)));
	mix (h, has_automation (r));
	mix (h, r->route_group () ? r->route_group ()->name () : std::string ());
	for (auto const& p : effects ()) {
		mix (h, p->display_name ());
		mix (h, p->enabled ());
	}
	int k = 0;
	for (auto const& p : sends ()) {
		mix (h, p->display_name ());
		mix (h, p->enabled ());
		mix (h, rint (control_db (send_level (k++)) * 100));
	}
	if (r->the_instrument ()) {
		mix (h, r->the_instrument ()->display_name ());
	}
	if (MixerStrip* b = backend ()) {
		mix (h, b->input_button.get_text ());
		mix (h, b->output_button.get_text ());
	}
	if (std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (r)) {
		const bool armed = t->rec_enable_control ()->get_value () > 0;
		mix (h, armed);
		mix (h, armed && r->session ().actively_recording () && blink_on (1));
		mix (h, (int) t->monitoring_control ()->monitoring_choice ());
	}
	if (h != _state) {
		_state = h;
		queue_draw ();
	}
}

/* ---- painting ---- */

static void
brighten (cairo_t* cr, double x, double y, double w, double h)
{
	fill_rounded (cr, x, y, w, h, 4.5, 0xffffff16);
}

void
Strip::draw_slot (cairo_t* cr, double y, double w, std::string const& s, Color bg, Color top, Color fg, bool hover, bool strike)
{
	const double x = left ();
	cairo_save (cr);
	rounded (cr, x, y, w, 20, 4.5);
	cairo_clip (cr);
	fill_rect (cr, x, y, w, 20, bg);
	if (top) {
		fill_rect (cr, x, y, w, 1, top);
	}
	cairo_restore (cr);
	if (hover) {
		brighten (cr, x, y, w, 20);
	}
	text (cr, s, x + w / 2, y + 10, 11, fg, Center, 300, w - 4, strike ? Strike : 0);
}

void
Strip::draw_empty (cairo_t* cr, double y, double h, std::string const& s, bool hover)
{
	fill_rounded (cr, left (), y, inner (), h, 4.5, hover ? 0x333333ff : 0x1c1c1cff);
	text (cr, s, left () + inner () / 2, y + h / 2, 11, hover ? 0xbbbbbbff : 0x5e5e5eff, Center, 300, inner () - 4);
	if (hover) {
		icon (cr, "sube_baja", left () + inner () - 5 - 13, y + h / 2 - 6.5, 13, 0xbbbbbbff, 0x333333ff);
	}
}

void
Strip::draw_fader (cairo_t* cr, double y)
{
	const double x = fader_left ();

	/* slot and ticks */
	fill_rounded (cr, x + 11, y, 3, fader_h, 1.5, 0x0c0c0cff);
	for (double t = y + 17; t < y + fader_h - 17; t += 8) {
		fill_rect (cr, x, t, 9, 1, 0x5b5b5bff);
	}

	/* cap */
	const double db = control_db (gain ());
	const double cy = y + (1 - db_to_pos (db)) * (fader_h - cap_h);
	const double cx = x + 4;
	for (int i = 5; i > 0; --i) {
		fill_rounded (cr, cx - i * .6, cy + 2 - i * .6, 17 + i * 1.2, cap_h + i * 1.2, 4 + i * .6, 0x00000020);
	}
	cairo_save (cr);
	rounded (cr, cx, cy, 17, cap_h, 4);
	cairo_clip (cr);
	cairo_pattern_t* g = cairo_pattern_create_linear (0, cy, 0, cy + cap_h);
	const bool       h = _hover.part == Fader || _grab.part == Fader;
	const double     k = h ? 1.12 : 1;
	cairo_pattern_add_color_stop_rgb (g, 0, 0xa2 / 255. * k, 0xa2 / 255. * k, 0xa2 / 255. * k);
	cairo_pattern_add_color_stop_rgb (g, 1, 0x6d / 255. * k, 0x6d / 255. * k, 0x6d / 255. * k);
	cairo_set_source (cr, g);
	cairo_paint (cr);
	cairo_pattern_destroy (g);
	for (double t = 3; t < cap_h; t += 4) {
		fill_rect (cr, cx, cy + t, 17, 1, 0x00000033);
	}
	fill_rect (cr, cx, cy, 17, 1, 0xffffff50);
	cairo_restore (cr);
	fill_rect (cr, cx - 2, cy + 17, 21, 2, 0xffffffff);

	/* scale */
	for (int i = 0; i < n_marks; ++i) {
		char buf[8];
		snprintf (buf, sizeof (buf), "%d", marks[i]);
		text (cr, buf, x + 45, y + i * (fader_h / (n_marks - 1)), 8.5, 0x999999ff, Right);
	}

	/* meter */
	const double mx = x + 51;
	cairo_save (cr);
	rounded (cr, mx, y, 11, fader_h, 1.5);
	cairo_clip (cr);
	fill_rect (cr, mx, y, 11, fader_h, 0x101010ff);
	g = cairo_pattern_create_linear (0, y, 0, y + fader_h);
	cairo_pattern_add_color_stop_rgb (g, 0, 0xf0 / 255., 0x86 / 255., 0x2e / 255.);
	cairo_pattern_add_color_stop_rgb (g, .12, 0xe3 / 255., 0xcf / 255., 0x3c / 255.);
	cairo_pattern_add_color_stop_rgb (g, .34, 0x46 / 255., 0xb4 / 255., 0x67 / 255.);
	cairo_pattern_add_color_stop_rgb (g, 1, 0x2f / 255., 0x9d / 255., 0x52 / 255.);
	cairo_set_source (cr, g);
	for (int c = 0; c < 2; ++c) {
		const double lh = rint (meter_pos (_level[c]) * fader_h);
		cairo_rectangle (cr, mx + c * 6, y + fader_h - lh, 5, lh);
	}
	cairo_fill (cr);
	cairo_pattern_destroy (g);
	cairo_restore (cr);
}

/** the response of an equalizer, from the values of its parameters */
static void
draw_eq (cairo_t* cr, double x, double y, double w, double h, std::shared_ptr<Processor> p)
{
	struct Band {
		double f, g;
	};
	std::vector<Band>             bands;
	struct {
		double f, on, order;
	} cuts[2] = { { 0, 0, 1 }, { 1, 0, 1 } };
	std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (p);
	if (pi) {
		std::shared_ptr<Plugin>       plug = pi->plugin ();
		std::map<std::string, double> freqs, gains;
		for (uint32_t i = 0; i < plug->parameter_count (); ++i) {
			ParameterDescriptor d;
			if (!plug->parameter_is_input (i) || !plug->parameter_is_control (i) || plug->get_parameter_descriptor (i, d)) {
				continue;
			}
			std::string l = d.label;
			std::transform (l.begin (), l.end (), l.begin (), [] (unsigned char c) { return std::tolower (c); });
			for (int k = 0; k < 2; ++k) {
				if (l == (k ? "high cut" : "low cut")) {
					cuts[k].on = plug->get_parameter (i);
				} else if (l == (k ? "order hc" : "order lc")) {
					cuts[k].order = plug->get_parameter (i);
				}
			}
			for (char const* k : { "frequency", "freq", "gain" }) {
				const std::string::size_type at = l.find (k);
				if (at != std::string::npos) {
					std::string key = l.substr (0, at) + l.substr (at + strlen (k));
					key.erase (std::remove_if (key.begin (), key.end (), [] (unsigned char c) { return !std::isalnum (c); }), key.end ());
					(*k == 'g' ? gains : freqs)[key] = plug->get_parameter (i);
					break;
				}
			}
		}
		for (auto const& f : freqs) {
			auto g = gains.find (f.first);
			if (g != gains.end () && f.second > 0) {
				bands.push_back ({ log (f.second / 20) / log (1000.), g->second });
			}
		}
		for (int i = 0; i < 2; ++i) {
			auto f = freqs.find (i ? "hc" : "lc");
			if (f != freqs.end () && f->second > 0 && cuts[i].on > 0) {
				cuts[i].f = log (f->second / 20) / log (1000.);
			} else {
				cuts[i].on = 0;
			}
		}
	}
	auto curve = [&] () {
		for (int i = 0; i <= 40; ++i) {
			const double u = i / 40.;
			double       g = 0;
			for (Band const& b : bands) {
				g += b.g * exp (-pow (u - b.f, 2) / .008);
			}
			for (int k = 0; k < 2; ++k) {
				if (cuts[k].on > 0) {
					/* octaves beyond the frequency */
					g -= 12 * cuts[k].order * std::max (0., (k ? u - cuts[k].f : cuts[k].f - u) * log2 (1000.));
				}
			}
			const double yy = y + h / 2 - std::min (18., std::max (-18., g)) / 18 * h / 2;
			i ? cairo_line_to (cr, x + u * w, yy) : cairo_move_to (cr, x, yy);
		}
	};
	cairo_save (cr);
	rounded (cr, x, y, w, h, 4);
	cairo_clip (cr);
	curve ();
	cairo_line_to (cr, x + w, y + h);
	cairo_line_to (cr, x, y + h);
	cairo_close_path (cr);
	set_color (cr, 0x4a94f526);
	cairo_fill (cr);
	curve ();
	set_color (cr, 0x7db6ffff);
	cairo_set_line_width (cr, 1.4);
	cairo_stroke (cr);
	cairo_restore (cr);
}

void
Strip::paint (cairo_t* cr, double w, double h)
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return;
	}
	const Rows  rw   = rows (_where, _nfx, _nsends);
	const bool  mix  = _where == Mixer;
	const bool  sel  = mix && r->is_selected () && !_master;
	const Color bg   = sel ? 0x414141ff : mix ? 0x262626ff : 0x222222ff;
	const Tones t    = tones (_master ? 0x6638a7ff : (Color) r->presentation_info ().color () | 0xff);
	const double x   = left (), in = inner ();
	const bool  out  = r->is_master ();
	const bool  trk  = is_strip_track (r);
	const Color fg   = 0xecececff;

	double cx0, cy0, cx1, cy1;
	cairo_clip_extents (cr, &cx0, &cy0, &cx1, &cy1);
	auto seen = [&] (double y, double hh) { return y < cy1 && y + hh > cy0; };

	fill_rect (cr, 0, 0, w, h, bg);
	if (mix) {
		fill_rect (cr, w - 1, 0, 1, h, 0x151515ff);
	} else if (_divider) {
		fill_rect (cr, w - 1, 0, 1, h, 0x333333ff);
	}

	if (seen (rw.fader - 4, fader_h + 8)) {
		draw_fader (cr, rw.fader);
		if (cx0 >= fader_left () + 50 && cy0 >= rw.fader - 1 && cy1 <= rw.fader + fader_h + 1) {
			return; /* only the meter */
		}
	}

	if (!_master && seen (0, rw.pan)) {
		MixerStrip* b = backend ();
		draw_slot (cr, rw.setting, in, _("Setting"), 0x323232ff, 0x393939ff, 0x858585ff, _hover.part == Setting);
		fill_rounded (cr, x, rw.setting + 24, in, 5, 2, 0x1b1b1bff);

		fill_rounded (cr, x, rw.eq, in, 30, 4, _hover.part == Eq ? 0x2b2b2bff : 0x1b1b1bff);
		if (std::shared_ptr<Processor> eq = equalizer ()) {
			draw_eq (cr, x, rw.eq, in, 30, eq);
		} else if (!mix) {
			text (cr, "EQ", x + in / 2, rw.eq + 15, 11.5, 0x5e5e5eff, Center);
		}

		const bool midi = r->presentation_info ().flags () & PresentationInfo::MidiTrack;
		if (midi) {
			std::shared_ptr<Processor> i = r->the_instrument ();
			if (i) {
				draw_slot (cr, rw.input, in, effect_name (i->display_name ()), 0x007118ff, 0, fg, _hover.part == Input);
			} else {
				fill_rounded (cr, x, rw.input, in, 20, 4.5, _hover.part == Input ? 0x333333ff : 0x1c1c1cff);
				text (cr, mix ? "" : _("Instrument"), x + in / 2, rw.input + 10, 11, 0x5e5e5eff, Center);
			}
		} else {
			draw_slot (cr, rw.input, in, "", 0x323232ff, 0x393939ff, fg, _hover.part == Input);
			const std::string s  = trk || b ? io_label (b ? b->input_button.get_text () : "", true, false) : "";
			const double      tw = std::min (in - 4 - 18, text_width (s, 11));
			const bool        bare = out || s == _("No Input");
			const double      ix = bare ? x + (in - 13) / 2 : x + (in - 18 - tw) / 2;
			icon (cr, r->input ()->n_ports ().n_audio () == 1 ? "mono" : "estereo", ix, rw.input + 3.5, 13, fg, 0x323232ff);
			if (!bare) {
				text (cr, s, ix + 18, rw.input + 10, 11, fg, Left, 300, in - 22);
			}
		}

		int  i  = 0;
		auto fx = effects ();
		for (auto const& p : fx) {
			const bool hv = _hover == Hit { Fx, i };
			if (p->enabled ()) {
				draw_slot (cr, rw.fx + 21 * i, in, effect_name (p->display_name ()), 0x0d5295ff, 0x2a69a6ff, fg, hv);
			} else {
				draw_slot (cr, rw.fx + 21 * i, in, effect_name (p->display_name ()), 0x2c3540ff, 0, 0x7c8894ff, hv, true);
			}
			++i;
		}
		draw_empty (cr, rw.fx + 21 * i, fx.empty () ? std::min (_nfx, 2) * 20 : 20, fx.empty () && !mix ? _("Audio FX") : "", _hover.part == FxEmpty);

		if (!out) {
			i = 0;
			for (auto const& p : sends ()) {
				const double y = rw.sends + 21 * i;
				draw_slot (cr, y, in - 21, p->display_name (), p->enabled () ? 0x0d5295ff : 0x2c3540ff, p->enabled () ? 0x2a69a6ff : 0, p->enabled () ? fg : 0x7c8894ff, _hover == Hit { SendSlot, i }, !p->enabled ());
				knob (cr, x + in - 18, y + 1, 18, db_to_pos (control_db (send_level (i))), false, _hover == Hit { SendKnob, i });
				++i;
			}
			if (trk) {
				draw_empty (cr, rw.sends + 21 * i, 20, mix ? "" : _("Sends"), _hover.part == SendEmpty);
			}
		}

		if (!out) {
			draw_slot (cr, rw.output, in, io_label (b ? b->output_button.get_text () : "", false, midi), 0x323232ff, 0x393939ff, fg, _hover.part == Output);
		}
		if (std::shared_ptr<RouteGroup> g = r->route_group ()) {
			draw_slot (cr, rw.group, in, g->name (), 0x323232ff, 0x393939ff, fg, _hover.part == GroupSlot);
		} else {
			fill_rounded (cr, x, rw.group, in, 20, 4.5, _hover.part == GroupSlot ? 0x333333ff : 0x1c1c1cff);
			text (cr, mix ? "" : _("Group"), x + in / 2, rw.group + 10, 11, _hover.part == GroupSlot ? 0xbbbbbbff : 0x5e5e5eff, Center);
		}
	}

	if (seen (rw.mode, rw.fader - rw.mode)) {
		const bool on = has_automation (r) && !_master;
		draw_slot (cr, rw.mode, in, _master ? _("Read") : mode_name (r), on ? 0x007136ff : 0x323232ff, on ? 0 : 0x393939ff, on ? 0xffffffff : 0x41c96bff, _hover.part == Mode);
		if (mix) {
			icon (cr, _master ? "audio" : route_icon (r).c_str (), x + in / 2 - 11.5, rw.icon + 2.5, 23, t.icon, bg);
		}
		if (!_master && r->pan_azimuth_control ()) {
			const double v = r->pan_azimuth_control ()->get_value ();
			const int    n = (int) rint ((v - .5) * 128);
			char         buf[8];
			snprintf (buf, sizeof (buf), n ? "%+d" : "", n);
			knob (cr, x + in / 2 - 16.5, rw.pan + 4.5, 33, v, true, _hover.part == Pan || _grab.part == Pan, buf);
		}

		const double bw = (in - 3) / 2;
		fill_rounded (cr, x, rw.db + .5, bw, 20, 4, 0x141414ff);
		text (cr, db_text (control_db (gain ())), x + bw / 2, rw.db + 10.5, 11.5, fg, Center, 300, bw, Tabular);
		Color pb = 0x141414ff, pc = 0x46d068ff;
		if (_peak > 0) {
			pb = out ? 0xc3272bff : 0xc4661bff;
			pc = 0xffffffff;
		} else if (_peak > -3) {
			pc = 0xe4d44aff;
		}
		fill_rounded (cr, x + bw + 3, rw.db + .5, bw, 20, 4, pb);
		if (_peak > -60) {
			text (cr, db_text (_peak), x + bw + 3 + bw / 2, rw.db + 10.5, 11.5, pc, Center, 300, bw, Tabular);
		}
	}

	if (!seen (rw.rec, rw.end - rw.rec)) {
		return;
	}

	auto button = [&] (double bx, double by, double bw, char const* s, Color fill, Color letter, Part p, int side) {
		cairo_save (cr);
		cairo_rectangle (cr, bx, by, bw, 20);
		cairo_clip (cr);
		const double ex = side < 0 ? 0 : side > 0 ? -8 : 0, ew = side ? 8 : 0;
		fill_rounded (cr, bx + ex, by, bw + ew, 20, side ? 4.5 : 4, fill);
		if (_hover.part == p) {
			fill_rounded (cr, bx + ex, by, bw + ew, 20, side ? 4.5 : 4, 0xffffff1f);
		}
		cairo_restore (cr);
		text (cr, s, bx + bw / 2, by + 10, 12, letter, Center, 400);
	};

	/* rows of buttons are 21 high */
	if (trk) {
		std::shared_ptr<Track> tr    = std::dynamic_pointer_cast<Track> (r);
		const bool             armed = tr->rec_enable_control ()->get_value () > 0;
		const bool             live  = armed && r->session ().actively_recording ();
		const bool             input = tr->monitoring_control ()->monitoring_choice () & MonitorInput;
		const double           bx    = x + (in - 48) / 2;
		button (bx, rw.rec + .5, 24, "R", live ? (blink_on (1) ? 0xcc2222ff : 0x661111ff) : 0x333333ff, live ? 0xffffffff : armed ? 0xff5a5aff : fg, Rec, -1);
		button (bx + 24, rw.rec + .5, 24, "I", 0x333333ff, input ? 0xffa23aff : fg, Monitor, 1);
		fill_rect (cr, bx + 24, rw.rec + 4.5, 1, 12, 0xffffff20);
	} else if (out && !_master) {
		button (x + in - 34, rw.rec + .5, 34, _("Bnc"), 0x333333ff, fg, Bounce, 0);
	}

	const double mw  = mix ? 30 : 34;
	const double mx  = x + (in - 2 * mw - 3) / 2;
	const bool   m   = r->mute_control ()->muted ();
	const bool   imp = !m && r->muted_by_others_soloing () && blink_on (1.1);
	button (mx, rw.mute + .5, mw, "M", m ? 0x157183ff : 0x333333ff, imp ? 0x35b6cfff : fg, Mute, 0);
	button (mx + mw + 3, rw.mute + .5, mw, _master ? "D" : "S", r->solo_control ()->soloed () && !_master ? 0x947108ff : 0x333333ff, fg, Solo, 0);

	/* a Track Stack opens and closes here too */
	if (mix && !_master && Stacks::kind (r) != Stacks::None) {
		icon (cr, "derecha", x + in / 2 - 5.5, rw.mute + 27, 11, _hover.part == Stack ? 0xffffffff : 0xbbbbbbff, bg, 0, Stacks::open (r) ? 90 : 0);
	}

	const double nw = w - (mix || _divider ? 1 : 0);
	fill_rect (cr, 0, rw.name, nw, 26, t.body);
	if (sel) {
		fill_rect (cr, 0, rw.name + 22, nw, 4, 0xffffff50);
	}
	text (cr, _master ? _("Master") : route_name (r), nw / 2, rw.name + 13, 12, fg, Center, 300, nw - 6);
}

/* ---- pointer ---- */

Strip::Hit
Strip::at (double px, double y) const
{
	const Hit              none = { Nothing, 0 };
	std::shared_ptr<Route> r    = _route.lock ();
	if (!r) {
		return none;
	}
	const Rows   rw = rows (_where, _nfx, _nsends);
	const double x  = px - left (), in = inner ();
	const bool   trk = is_strip_track (r), out = r->is_master ();

	if (y >= rw.name) {
		return { Name, 0 };
	}
	if (x < 0 || x >= in) {
		return none;
	}
	auto row = [&] (double top, double h) { return y >= top && y < top + h; };

	if (_where == Mixer && !_master && row (rw.mute + 22, 22) && Stacks::kind (r) != Stacks::None) {
		return { Stack, 0 };
	}

	if (!_master) {
		if (row (rw.setting, 20)) { return { Setting, 0 }; }
		if (row (rw.eq, 30)) { return { Eq, 0 }; }
		if (row (rw.input, 20)) { return { Input, 0 }; }
		if (row (rw.fx, _nfx * 21)) {
			const int i = (y - rw.fx) / 21, n = effects ().size ();
			return i < n ? Hit { Fx, i } : i == n || (n == 0 && i == 1) ? Hit { FxEmpty, 0 } : none;
		}
		if (row (rw.sends, _nsends * 21) && !out) {
			const int i = (y - rw.sends) / 21, n = sends ().size ();
			return i < n ? Hit { x >= in - 18 ? SendKnob : SendSlot, i } : i == n && trk ? Hit { SendEmpty, 0 } : none;
		}
		if (row (rw.output, 20) && !out) { return { Output, 0 }; }
		if (row (rw.group, 20)) { return { GroupSlot, 0 }; }
		if (row (rw.mode, 20)) { return { Mode, 0 }; }
		if (_where == Mixer && row (rw.icon, 28)) { return { Icon, 0 }; }
		if (row (rw.pan, 42) && fabs (x - in / 2) < 18 && r->pan_azimuth_control ()) { return { Pan, 0 }; }
	}
	if (row (rw.db, 21)) { return { x < in / 2 ? Db : Peak, 0 }; }
	if (row (rw.fader, fader_h) && px >= fader_left () - 3 && px < fader_left () + 26) { return { Fader, 0 }; }
	if (row (rw.rec, 21)) {
		if (trk && fabs (x - in / 2) < 24) { return { x < in / 2 ? Rec : Monitor, 0 }; }
		if (out && !_master && x >= in - 34) { return { Bounce, 0 }; }
	}
	if (row (rw.mute, 21)) { return { x < in / 2 ? Mute : Solo, 0 }; }
	return none;
}

void
Strip::help (Hit const& h) const
{
	char const* s = "";
	switch (h.part) {
		case Setting: s = _("Setting\nChoose, copy or save the settings of the channel strip."); break;
		case Eq: s = _("Channel EQ\nClick to open it."); break;
		case Input: s = _("Input slot\nClick to choose the input or the instrument."); break;
		case Fx: s = _("Audio Effect slot\nClick to open the plug-in window. Alt-click to bypass it. Right-click for more options."); break;
		case FxEmpty: s = _("Audio Effect slot\nClick to insert a plug-in."); break;
		case SendSlot: s = _("Send slot\nClick to choose where the send goes."); break;
		case SendKnob: s = _("Send Level\nDrag up or down to change the level sent to the bus."); break;
		case SendEmpty: s = _("Send slot\nClick to send the signal to a bus."); break;
		case Output: s = _("Output slot\nClick to choose the output."); break;
		case GroupSlot: s = _("Group slot\nClick to assign the channel strip to a group."); break;
		case Mode: s = _("Automation Mode\nClick to choose how automation is read or written."); break;
		case Pan: s = _("Pan\nDrag up or down to change the position in the stereo field. Double-click to centre it."); break;
		case Db: s = _("Gain\nDouble-click to type a value."); break;
		case Peak: s = _("Peak Level\nClick to reset it."); break;
		case Fader: s = _("Volume fader\nDrag to change the volume. Double-click to reset it to 0 dB."); break;
		case Rec: s = _("Record Enable\nArms the track for recording."); break;
		case Monitor: s = _("Input Monitoring\nLets you hear incoming audio."); break;
		case Stack: s = _("Track Stack\nShows or hides the subtracks."); break;
		case Bounce: s = _("Bounce\nCreates an audio file of the project."); break;
		case Mute: s = _("Mute\nSilences the channel strip."); break;
		case Solo: s = _master ? _("Dim\nLowers the level of the output.") : _("Solo\nSolos the channel strip."); break;
		case Name: s = _("Channel Strip\nClick to select it, double-click the name to rename it."); break;
		default: break;
	}
	set_help (s);
}

void
Strip::set_db (double db)
{
	if (fabs (db) < .35) {
		db = 0;
	}
	/* several strips keep the difference between them */
	double d = 0;
	for (auto const& g : _grab_db) {
		if (g.first.lock () == _route.lock ()) {
			d = db - g.second;
		}
	}
	for (auto const& g : _grab_db) {
		std::shared_ptr<Route> r = g.first.lock ();
		if (!r) {
			continue;
		}
		std::shared_ptr<GainControl> c = r == _route.lock () ? gain () : r->gain_control ();
		const double                 v = std::min (6., (std::isfinite (g.second) ? g.second : -60.) + (std::isfinite (d) ? d : db + 60));
		c->set_value (v <= -60 ? 0 : dB_to_coefficient (v), _grab_db.size () > 1 ? Controllable::NoGroup : Controllable::UseGroup);
	}
}

void
Strip::plugin_menu (guint32 time)
{
	MixerStrip* b = backend ();
	if (!b) {
		return;
	}
	PluginSelector* ps = Mixer_UI::instance ()->plugin_selector ();
	ProcessorBox&   pb = b->processor_box;
	pb._placement      = -1;
	ps->set_interested_object (pb);
	Gtk::Menu* m = ps->plugin_menu ();
	if (m->get_attach_widget ()) {
		m->detach ();
	}
	m->popup (1, time);
}

void
Strip::fx_menu (std::shared_ptr<Processor> p)
{
	MixerStrip*            b = backend ();
	std::shared_ptr<Route> r = _route.lock ();
	if (!b || !r) {
		return;
	}
	Gtk::Menu* m = fresh (_menu);
	item (*m, _("Open"), [b, p] () { b->processor_box.edit_processor (p); });
	item (*m, _("Controls"), [b, p] () { b->processor_box.generic_edit_processor (p); });
	item (*m, p->enabled () ? _("Bypass") : _("Turn On"), [p] () { p->enable (!p->enabled ()); });
	separator (*m);
	auto fx = effects ();
	for (size_t i = 0; i < fx.size (); ++i) {
		if (fx[i] != p) {
			continue;
		}
		auto swap = [r, fx] (size_t a, size_t c) {
			Route::ProcessorList order;
			r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
				std::shared_ptr<Processor> q = w.lock ();
				order.push_back (q == fx[a] ? fx[c] : q == fx[c] ? fx[a] : q);
			});
			r->reorder_processors (order);
		};
		item (*m, _("Move Up"), [swap, i] () { swap (i - 1, i); }, i > 0);
		item (*m, _("Move Down"), [swap, i] () { swap (i, i + 1); }, i + 1 < fx.size ());
	}
	item (*m, _("Side Chain and Connections…"), [b, p] () { b->processor_box.manage_pins (p); }, std::dynamic_pointer_cast<PluginInsert> (p) != 0);
	separator (*m);
	item (*m, _("No Plug-in"), [r, p] () { r->remove_processor (p); });
	m->popup (3, gtk_get_current_event_time ());
}

void
Strip::send_menu (std::shared_ptr<Processor> p)
{
	MixerStrip*            b = backend ();
	std::shared_ptr<Route> r = _route.lock ();
	if (!b || !r) {
		return;
	}
	Gtk::Menu* m = fresh (_menu);
	check_item (*m, _("No Send"), !p, [r, p] () { if (p) { r->remove_processor (p); } });
	if (p) {
		item (*m, p->enabled () ? _("Bypass") : _("Turn On"), [p] () { p->enable (!p->enabled ()); });
	}
	separator (*m);
	Gtk::Menu* sub = Gtk::manage (new Gtk::Menu);
	sub->set_name ("ArdourContextMenu");
	std::shared_ptr<RouteList const> all = r->session ().get_routes ();
	for (auto const& o : *all) {
		if (is_strip_track (o) || o->is_singleton () || o == r || o->feeds (r)) {
			continue;
		}
		check_item (*sub, o->name (), p && p->display_name () == o->name (), [b, r, p, o] () {
			if (p) {
				r->remove_processor (p);
			}
			r->session ().add_internal_send (o, std::shared_ptr<Processor> (), r);
		});
	}
	if (sub->items ().empty ()) {
		item (*sub, _("Create a bus first"), [] () {}, false);
	}
	m->items ().push_back (Gtk::Menu_Helpers::MenuElem (_("Bus"), *sub));
	item (*m, _("New Auxiliary Channel Strip…"), [] () { create_tracks (static_cast<Editor&> (PublicEditor::instance ()), Busses, 1); });
	item (*m, _("External Send…"), [b] () { b->processor_box.choose_send (); });
	m->popup (1, gtk_get_current_event_time ());
}

void
Strip::mode_menu ()
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return;
	}
	Gtk::Menu*      m   = fresh (_menu);
	const AutoState now = r->gain_control ()->automation_state ();
	struct {
		char const* n;
		AutoState   s;
	} const modes[] = { { _("Off"), ARDOUR::Off }, { _("Read"), Play }, { _("Touch"), Touch }, { _("Latch"), Latch }, { _("Write"), Write } };
	for (auto const& k : modes) {
		const AutoState s = k.s;
		check_item (*m, k.n, s == now, [r, s] () {
			for (std::shared_ptr<AutomationControl> c : { std::shared_ptr<AutomationControl> (r->gain_control ()), r->pan_azimuth_control (), std::shared_ptr<AutomationControl> (r->mute_control ()) }) {
				if (c) {
					c->set_automation_state (s);
				}
			}
			r->foreach_processor ([s] (std::weak_ptr<Processor> w) {
				std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (w.lock ());
				if (!pi) {
					return;
				}
				for (auto const& p : pi->what_can_be_automated ()) {
					std::shared_ptr<AutomationControl> c = pi->automation_control (p);
					if (c && c->alist () && !c->alist ()->empty ()) {
						c->set_automation_state (s);
					}
				}
			});
		});
	}
	popup_below (*m, *this, left (), rows (_where, _nfx, _nsends).mode + 20);
}

bool
Strip::on_button_press_event (GdkEventButton* ev)
{
	std::shared_ptr<Route> r = _route.lock ();
	MixerStrip*            b = backend ();
	if (!r || !b) {
		return false;
	}
	const double x = ev->x / scale (), y = ev->y / scale ();
	const Hit    h     = at (x, y);
	const bool   twice = ev->type == GDK_2BUTTON_PRESS;
	const bool   right = Keyboard::is_context_menu_event (ev);
	const bool   alt   = ev->state & GDK_MOD1_MASK;

	if (ev->type == GDK_3BUTTON_PRESS) {
		return true;
	}

	switch (h.part) {
	case Stack:
		if (!twice) {
			Stacks::set_open (r, !Stacks::open (r));
		}
		return true;
	case Setting:
		if (!twice) {
			b->list_route_operations ();
			b->route_ops_menu->popup (ev->button, ev->time);
		}
		return true;
	case Eq:
		if (!twice) {
			if (std::shared_ptr<Processor> p = equalizer ()) {
				right ? fx_menu (p) : b->processor_box.edit_processor (p);
			} else {
				open_channel_eq (r);
			}
		}
		return true;
	case Input:
		if (twice) {
			return true;
		}
		if (r->presentation_info ().flags () & PresentationInfo::MidiTrack) {
			std::shared_ptr<Processor> i = r->the_instrument ();
			if (i && right) {
				fx_menu (i);
			} else if (i) {
				b->processor_box.edit_processor (i);
			} else {
				plugin_menu (ev->time);
			}
		} else {
			b->input_button.button_press (ev);
		}
		return true;
	case Fx: {
		auto fx = effects ();
		if (twice || h.index >= (int) fx.size ()) {
			return true;
		}
		std::shared_ptr<Processor> p = fx[h.index];
		if (right) {
			fx_menu (p);
		} else if (alt) {
			p->enable (!p->enabled ());
		} else {
			b->processor_box.edit_processor (p);
		}
		return true;
	}
	case FxEmpty:
		if (!twice) {
			plugin_menu (ev->time);
		}
		return true;
	case SendSlot:
	case SendEmpty: {
		if (twice) {
			return true;
		}
		auto                       v = sends ();
		std::shared_ptr<Processor> p = h.part == SendSlot && h.index < (int) v.size () ? v[h.index] : std::shared_ptr<Processor> ();
		if (p && alt) {
			p->enable (!p->enabled ());
		} else {
			send_menu (p);
		}
		return true;
	}
	case Output:
		if (!twice) {
			b->output_button.button_press (ev);
		}
		return true;
	case GroupSlot:
		if (!twice) {
			b->select_route_group (ev);
		}
		return true;
	case Mode:
		if (!twice) {
			mode_menu ();
		}
		return true;
	case Icon:
		if (twice) {
			PublicEditor::instance ().logic_choose_icon (r, *this);
			return true;
		}
		break;
	case Peak:
		_peak = -200;
		queue_draw ();
		return true;
	case Db:
		if (twice) {
			ask (*this, _("Gain (dB)"), db_text (control_db (gain ())), [this] (std::string const& s) {
				double v;
				if (sscanf (s.c_str (), "%lf", &v) == 1) {
					_grab_db.assign (1, std::make_pair (_route, control_db (gain ())));
					set_db (std::min (6., v));
				}
			});
		}
		return true;
	case Rec:
		return twice ? true : (b->rec_enable_press (ev), true);
	case Monitor:
		if (!twice) {
			std::shared_ptr<Track> t  = std::dynamic_pointer_cast<Track> (r);
			const bool             in = t->monitoring_control ()->monitoring_choice () & MonitorInput;
			t->monitoring_control ()->set_value (in ? MonitorAuto : MonitorInput, Controllable::UseGroup);
		}
		return true;
	case Bounce:
		if (!twice) {
			PublicEditor::instance ().logic_bounce ();
		}
		return true;
	case Mute:
		return twice ? true : (b->mute_press (ev), true);
	case Solo:
		if (_master) {
			Logic::activate ("Monitor Section", "monitor-dim-all");
			return true;
		}
		return twice || r->is_master () ? true : (b->solo_press (ev), true);
	case Pan:
	case SendKnob:
	case Fader: {
		if (ev->button != 1) {
			return true;
		}
		std::shared_ptr<AutomationControl> c = h.part == Pan ? r->pan_azimuth_control () : h.part == Fader ? std::shared_ptr<AutomationControl> (gain ()) : send_level (h.index);
		if (!c) {
			return true;
		}
		if (twice || alt) {
			_grab = { Nothing, 0 };
			c->set_value (h.part == Pan ? .5 : 1., Controllable::UseGroup);
			return true;
		}
		_grab       = h;
		_grab_y     = y;
		_grab_value = h.part == Pan ? c->get_value () : db_to_pos (control_db (c));
		_grab_db.clear ();
		if (h.part == Fader) {
			if (r->is_selected () && !_master) {
				std::shared_ptr<RouteList const> all = r->session ().get_routes ();
				for (auto const& o : *all) {
					if (o->is_selected ()) {
						_grab_db.push_back (std::make_pair (std::weak_ptr<Route> (o), control_db (o->gain_control ())));
					}
				}
			} else {
				_grab_db.push_back (std::make_pair (_route, control_db (gain ())));
			}
		}
		c->start_touch (timepos_t (r->session ().transport_sample ()));
		queue_draw ();
		return true;
	}
	default:
		break;
	}

	/* name or background */
	if (right) {
		b->list_route_operations ();
		b->route_ops_menu->popup (ev->button, ev->time);
		return true;
	}
	if (twice && h.part == Name && !_master) {
		b->route_rename ();
		return true;
	}
	if (!twice && ev->button == 1 && _where == Mixer && !_master) {
		const SelectionOperation op = ev->state & GDK_SHIFT_MASK ? SelectionExtend : ev->state & GDK_CONTROL_MASK ? SelectionToggle : SelectionSet;
		r->session ().selection ().select_stripable_and_maybe_group (r, op, true, true);
	}
	return true;
}

bool
Strip::on_button_release_event (GdkEventButton* ev)
{
	std::shared_ptr<Route> r = _route.lock ();
	MixerStrip*            b = backend ();
	if (!r || !b) {
		return false;
	}
	if (_grab.part != Nothing) {
		std::shared_ptr<AutomationControl> c = _grab.part == Pan ? r->pan_azimuth_control () : _grab.part == Fader ? std::shared_ptr<AutomationControl> (gain ()) : send_level (_grab.index);
		if (c) {
			c->stop_touch (timepos_t (r->session ().transport_sample ()));
		}
		_grab = { Nothing, 0 };
		queue_draw ();
		return true;
	}
	switch (at (ev->x / scale (), ev->y / scale ()).part) {
		case Rec: b->rec_enable_release (ev); break;
		case Mute: b->mute_release (ev); break;
		case Solo: if (!_master && !r->is_master ()) { b->solo_release (ev); } break;
		default: break;
	}
	return true;
}

bool
Strip::on_motion_notify_event (GdkEventMotion* ev)
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return false;
	}
	const double x = ev->x / scale (), y = ev->y / scale ();
	const double fine = ev->state & GDK_SHIFT_MASK ? .15 : 1;
	gdk_event_request_motions (ev);
	switch (_grab.part) {
	case Fader: {
		const double v = _grab_value + (_grab_y - y) / (fader_h - cap_h) * fine;
		set_db (v <= 0 ? -60 : pos_to_db (std::min (1., v)));
		return true;
	}
	case Pan:
		if (r->pan_azimuth_control ()) {
			r->pan_azimuth_control ()->set_value (std::min (1., std::max (0., _grab_value + (_grab_y - y) * .8 / 128 * fine)), Controllable::UseGroup);
		}
		return true;
	case SendKnob:
		if (std::shared_ptr<AutomationControl> c = send_level (_grab.index)) {
			const double v = std::min (1., std::max (0., _grab_value + (_grab_y - y) * .8 / 127 * fine));
			c->set_value (v <= 0 ? 0 : dB_to_coefficient (pos_to_db (v)), Controllable::NoGroup);
		}
		return true;
	default:
		break;
	}
	const Hit h = at (x, y);
	if (!(h == _hover)) {
		_hover = h;
		help (h);
		queue_draw ();
	}
	return false;
}

bool
Strip::on_leave_notify_event (GdkEventCrossing*)
{
	if (_hover.part != Nothing) {
		_hover = { Nothing, 0 };
		queue_draw ();
	}
	return false;
}

bool
Strip::on_scroll_event (GdkEventScroll* ev)
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r || (ev->direction != GDK_SCROLL_UP && ev->direction != GDK_SCROLL_DOWN)) {
		return false;
	}
	const Hit    h = at (ev->x / scale (), ev->y / scale ());
	const double d = (ev->direction == GDK_SCROLL_UP ? 1 : -1) * (ev->state & GDK_SHIFT_MASK ? .1 : 1);
	if (h.part == Fader) {
		_grab_db.assign (1, std::make_pair (_route, control_db (gain ())));
		const double now = control_db (gain ());
		std::shared_ptr<GainControl> g = gain ();
		const double v = std::min (6., (std::isfinite (now) ? now : -60) + d * .5);
		g->set_value (v <= -60 ? 0 : dB_to_coefficient (v), Controllable::UseGroup);
		return true;
	}
	if (h.part == Pan) {
		std::shared_ptr<AutomationControl> c = r->pan_azimuth_control ();
		c->set_value (std::min (1., std::max (0., c->get_value () + d / 64)), Controllable::UseGroup);
		return true;
	}
	return false;
}

/* ---- the Mixer ---- */

static void
paint_labels (cairo_t* cr, double w, double h, int fx, int sends)
{
	const Strip::Rows r = Strip::rows (Strip::Mixer, fx, sends);
	fill_rect (cr, 0, 0, w, h, 0x222222ff);
	auto put = [&] (double yc, char const* s) { text (cr, s, w - 9, yc, 11.5, 0x9b9b9bff, Right); };
	put (r.setting + 10, _("Setting"));
	put (r.eq + 15, _("EQ"));
	put (r.input + 10, _("Input"));
	put (r.fx + 10, _("Audio FX"));
	put (r.sends + 10, _("Sends"));
	put (r.output + 10, _("Output"));
	put (r.group + 10, _("Group"));
	put (r.mode + 10, _("Automation"));
	put (r.icon + 14, _("Track Icon"));
	put (r.pan + 21, _("Pan"));
	put (r.db + 10.5, _("dB"));
	put (r.mute + 10.5, _("Mute / Solo"));
	put (r.name + 13, _("Name"));
}

class MixerPanel::Overview : public Area
{
public:
	Overview (MixerPanel& p)
		: Area (-1, 34)
		, _p (p)
		, _state (0)
	{
		_timer = Timers::super_rapid_connect ([this] () {
			if (!get_mapped ()) {
				return;
			}
			size_t h = _p._strips.size ();
			for (Strip* s : _p._strips) {
				mix (h, (int) rint (meter_pos (std::max (s->_level[0], s->_level[1])) * 26 * scale ()));
				mix (h, s->route () && s->route ()->is_selected ());
			}
			mix (h, _p._hscroll.get_hadjustment ()->get_value ());
			mix (h, _p._hscroll.get_hadjustment ()->get_page_size ());
			if (h != _state) {
				_state = h;
				queue_draw ();
			}
		});
	}
	~Overview () { _timer.disconnect (); }

private:
	double each () const { return std::min (14., (design_width () - 16) / std::max<size_t> (1, _p._strips.size ())); }
	void   paint (cairo_t* cr, double w, double h)
	{
		const double     e = each ();
		Gtk::Adjustment* a = _p._hscroll.get_hadjustment ();
		fill_rect (cr, 0, 0, w, h, 0x1c1c1cff);
		fill_rect (cr, 0, h - 1, w, 1, 0x0a0a0aff);
		if (a->get_upper () > a->get_page_size () + 1) {
			/* what is seen below */
			const double all = e * _p._strips.size ();
			fill_rounded (cr, 8 + a->get_value () / a->get_upper () * all - 1, 2, a->get_page_size () / a->get_upper () * all + 2, h - 5, 4, 0xffffff1c);
		}
		for (size_t i = 0; i < _p._strips.size (); ++i) {
			Strip const* s = _p._strips[i];
			if (!s->route ()) {
				continue;
			}
			const double x = 8 + i * e, b = std::max (1.5, (e - 3) / 2);
			for (int c = 0; c < 2; ++c) {
				const double l = meter_pos (s->_level[c]) * 26;
				fill_rect (cr, x + c * (b + .5), 4, b, 26, s->route ()->is_selected () ? 0x3d3d3dff : 0x0c0c0cff);
				fill_rect (cr, x + c * (b + .5), 30 - l, b, l, s->_level[c] > 0 ? 0xe5453bff : s->_level[c] > -6 ? 0xe3cf3cff : 0x3fae5fff);
			}
		}
	}
	bool on_button_press_event (GdkEventButton* ev)
	{
		const int        i = (int) floor ((ev->x / scale () - 8) / each ());
		Gtk::Adjustment* a = _p._hscroll.get_hadjustment ();
		if (ev->button == 1 && i >= 0 && i < (int) _p._strips.size ()) {
			const double at = a->get_upper () * (i + .5) / _p._strips.size () - a->get_page_size () / 2;
			a->set_value (std::max (0., std::min (a->get_upper () - a->get_page_size (), at)));
			if (_p._strips[i]->route ()) {
				_p._session->selection ().select_stripable_and_maybe_group (_p._strips[i]->route (), SelectionSet, false, true);
			}
		}
		return true;
	}

	MixerPanel&      _p;
	size_t           _state;
	sigc::connection _timer;
};

MixerPanel::MixerPanel ()
	: _bar (bar_h, 12, 12, 9)
	, _labels (labels_w, 100, [this] (cairo_t* cr, double w, double h) { paint_labels (cr, w, h, _nfx, _nsends); })
	, _nfx (3)
	, _nsends (2)
	, _view (All)
	, _shape (0)
	, _bottom (true)
{
	_bar.set_background (0x222222ff);
	_bar.set_edges (0x0a0a0aff, 0);
	_menus = _bar.add (new Group (Group::Segments));
	_menus->add_text (_("Edit"), "", sigc::mem_fun (*this, &MixerPanel::edit_menu), true);
	_menus->add_text (_("Options"), "", sigc::mem_fun (*this, &MixerPanel::options_menu), true);
	_menus->add_text (_("View"), "", sigc::mem_fun (*this, &MixerPanel::view_menu), true);
	_bar.add_space ();
	_view_group = _bar.add (new Group (Group::Segments));
	char const* const views[] = { _("Single"), _("Tracks"), _("All") };
	for (int i = 0; i < 3; ++i) {
		_view_group->add_text (views[i], "", [this, i] () {
			_view = (View) i;
			update ();
		}, false, 74);
		_view_group->set_on_color (i, 0x025ca1ff);
	}
	_bar.add_space ();
	_filters = _bar.add (new Group (Group::Segments));
	struct {
		char const* n;
		double      w;
	} const f[] = { { _("Audio"), 52.6 }, { _("Inst"), 41.1 }, { _("Aux"), 41.5 }, { _("Output"), 61.1 }, { _("Master/VCA"), 90.1 } };
	for (int i = 0; i < 5; ++i) {
		_filters->add_text (f[i].n, "", [this, i] () {
			_filters->set_active (i, !_filters->get_active (i));
			update ();
		}, false, f[i].w);
		_filters->set_on_color (i, 0x025ca1ff);
		_filters->set_active (i, true);
	}

	_hscroll.set_policy (Gtk::POLICY_AUTOMATIC, Gtk::POLICY_NEVER);
	_hscroll.set_shadow_type (Gtk::SHADOW_NONE);
	_hscroll.add (_strips_box);
	if (Gtk::Viewport* v = dynamic_cast<Gtk::Viewport*> (_hscroll.get_child ())) {
		v->set_shadow_type (Gtk::SHADOW_NONE);
		v->set_name ("LogicPanel");
	}
	_row.pack_start (_labels, false, false);
	_row.pack_start (_hscroll, true, true);
	_vscroll.set_policy (Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
	_vscroll.set_shadow_type (Gtk::SHADOW_NONE);
	_vscroll.add (_row);
	if (Gtk::Viewport* v = dynamic_cast<Gtk::Viewport*> (_vscroll.get_child ())) {
		v->set_shadow_type (Gtk::SHADOW_NONE);
		v->set_name ("LogicPanel");
	}
	_hscroll.add_events (Gdk::SCROLL_MASK);
	_hscroll.signal_scroll_event ().connect (sigc::mem_fun (*this, &MixerPanel::wheel), false);
	/* starts at the bottom, where the faders are, and stays there */
	_vscroll.get_vadjustment ()->signal_changed ().connect (sigc::track_obj ([this] () {
		if (_bottom) {
			Gtk::Adjustment* a = _vscroll.get_vadjustment ();
			a->set_value (std::max (0., a->get_upper () - a->get_page_size ()));
		}
	}, *this));
	_vscroll.get_vadjustment ()->signal_value_changed ().connect (sigc::track_obj ([this] () {
		Gtk::Adjustment* a = _vscroll.get_vadjustment ();
		if (_vscroll.get_mapped ()) {
			_bottom = a->get_value () >= a->get_upper () - a->get_page_size () - 2;
		}
	}, *this));

	_overview = Gtk::manage (new Overview (*this));
	pack_start (_bar, false, false);
	pack_start (*_overview, false, false);
	pack_start (_vscroll, true, true);
	show_all ();
	_timer = Timers::rapid_connect (sigc::mem_fun (*this, &MixerPanel::update));
}

MixerPanel::~MixerPanel ()
{
	_timer.disconnect ();
}

void
MixerPanel::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
	_shape = 0;
	if (!s) {
		for (Strip* k : _strips) {
			k->set_route (std::shared_ptr<Route> ());
		}
	}
}

void
MixerPanel::on_map ()
{
	Gtk::VBox::on_map ();
	update ();
}

bool
MixerPanel::wheel (GdkEventScroll* ev)
{
	Gtk::Adjustment* a = 0;
	double           d = 0;
	if (ev->direction == GDK_SCROLL_LEFT || ev->direction == GDK_SCROLL_RIGHT || (ev->state & GDK_SHIFT_MASK)) {
		a = _hscroll.get_hadjustment ();
		d = ev->direction == GDK_SCROLL_LEFT || ev->direction == GDK_SCROLL_UP ? -1 : 1;
	} else {
		a = _vscroll.get_vadjustment ();
		d = ev->direction == GDK_SCROLL_UP ? -1 : 1;
	}
	a->set_value (std::min (a->get_upper () - a->get_page_size (), std::max (a->get_lower (), a->get_value () + d * px (60))));
	return true;
}

void
MixerPanel::update ()
{
	for (int i = 0; i < 3; ++i) {
		_view_group->set_active (i, _view == i);
	}
	if (!_session || _session->deletion_in_progress () || !get_mapped ()) {
		return;
	}
	rebuild ();
}

void
MixerPanel::rebuild ()
{
	struct Channel {
		std::shared_ptr<Route> r;
		bool                   master;
	};
	std::vector<Channel> v;

	RouteList all = *_session->get_routes ();
	all.sort (Stripable::Sorter (true));
	std::shared_ptr<Route> out = _session->master_out ();

	bool selected = false;
	for (auto const& r : all) {
		selected = selected || (r->is_selected () && !r->is_singleton ());
	}
	for (auto const& r : all) {
		if (r->is_singleton () || r->is_auditioner ()) {
			continue;
		}
		const bool midi = r->presentation_info ().flags () & PresentationInfo::MidiTrack;
		const bool bus  = !is_strip_track (r);
		if (_view == Single && selected && !r->is_selected ()) {
			continue;
		}
		if (_view != All && r->presentation_info ().hidden ()) {
			continue;
		}
		if (!_filters->get_active (bus ? 2 : midi ? 1 : 0)) {
			continue;
		}
		v.push_back ({ r, false });
	}
	if (out) {
		if (_filters->get_active (3)) {
			v.push_back ({ out, false });
		}
		if (_filters->get_active (4) && _view != Single && Config->get_use_master_volume () && out->volume_control ()) {
			v.push_back ({ out, true });
		}
	}

	int    fx = 3, sends = 2;
	size_t h = 0;
	for (auto const& c : v) {
		if (!c.master) {
			Strip::count (c.r, fx, sends);
		}
		mix (h, c.r->id ().to_s ());
		mix (h, c.master);
	}
	mix (h, fx);
	mix (h, sends);
	mix (h, v.size ());
	if (h == _shape) {
		return;
	}
	_shape  = h;
	_nfx    = fx;
	_nsends = sends;

	while (_strips.size () > v.size ()) {
		_strips_box.remove (*_strips.back ());
		delete _strips.back ();
		_strips.pop_back ();
	}
	while (_strips.size () < v.size ()) {
		Strip* s = new Strip (Strip::Mixer);
		_strips_box.pack_start (*s, false, false);
		s->show ();
		_strips.push_back (s);
	}
	for (size_t i = 0; i < v.size (); ++i) {
		_strips[i]->set_rows (fx, sends);
		_strips[i]->set_route (v[i].r, v[i].master);
	}
	_labels.set_design_size (labels_w, Strip::height_for (Strip::Mixer, fx, sends));
	_labels.queue_draw ();
}

void
MixerPanel::edit_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	action_item (*m, "Editing", "undo", _("Undo"));
	action_item (*m, "Editing", "redo", _("Redo"));
	separator (*m);
	item (*m, _("Select All Channel Strips"), [this] () {
		if (_session) {
			for (Strip* s : _strips) {
				if (s->route () && !s->is_master_channel ()) {
					_session->selection ().select_stripable_and_maybe_group (s->route (), SelectionAdd, false, true);
				}
			}
		}
	});
	item (*m, _("Clear Overload Flag"), [] () { Strip::reset_peaks (); });
	_menus->menu_below (*m);
}

void
MixerPanel::options_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	item (*m, _("Create New Auxiliary Channel Strip…"), [] () { create_tracks (static_cast<Editor&> (PublicEditor::instance ()), Busses, 1); });
	separator (*m);
	action_item (*m, "Main", "cancel-solo", _("Solo Off"));
	action_item (*m, "Window", "toggle-audio-midi-setup", _("Audio/MIDI Setup…"));
	_menus->menu_below (*m, _menus->left_of (1));
}

void
MixerPanel::view_menu ()
{
	Gtk::Menu*        m       = fresh (_menu);
	char const* const views[] = { _("Single"), _("Tracks"), _("All") };
	for (int i = 0; i < 3; ++i) {
		check_item (*m, views[i], _view == i, [this, i] () {
			_view = (View) i;
			update ();
		});
	}
	separator (*m);
	check_item (*m, _("Level Overview"), _overview->get_visible (), [this] () { _overview->get_visible () ? _overview->hide () : _overview->show (); });
	_menus->menu_below (*m, _menus->left_of (2));
}

} // namespace Logic
