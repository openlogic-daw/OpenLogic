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
#include "ardour/internal_send.h"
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
#include "logic_sends.h"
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
static const double channel_w = 75;

static sigc::signal<void> ResetPeaks;

/** height of a level in the meter, linear between the marks of the scale */
double
Strip::meter_pos (double db)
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

/* ---- */

Strip::Rows
Strip::rows (Where w, Slots const& n)
{
	Rows   r;
	double y  = w == Mixer ? 10 : 0;
	r.setting = y;
	r.eq      = y + 33;
	r.midi    = y + 66;
	r.input   = r.midi + (n.midi > 0 ? n.midi * 21 + 3 : 0);
	r.fx      = r.input + 23;
	r.sends   = r.fx + n.fx * 21 + 3;
	r.output  = r.sends + n.sends * 21 + 3;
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
Strip::height_for (Where w, Slots const& n)
{
	return rows (w, n).end;
}

Strip::Strip (Where w, bool divider)
	: Area (w == Mixer ? channel_w : 118, height_for (w, Slots { 0, 2, 1 }))
	, _where (w)
	, _divider (divider)
	, _master (false)
	, _slots ({ 0, 2, 1 })
	, _hover ({ Nothing, 0 })
	, _grab ({ Nothing, 0 })
	, _grab_y (0)
	, _grab_value (0)
	, _level { -200, -200 }
	, _peak (-200)
	, _held { -200, -200 }
	, _held_at { 0, 0 }
	, _state (0)
{
	set_background (w == Mixer ? 0x262626ff : 0x222222ff);
	_timer       = Timers::super_rapid_connect (sigc::mem_fun (*this, &Strip::update));
	_meter_timer = Timers::smooth_connect (sigc::mem_fun (*this, &Strip::update_meter));
	ResetPeaks.connect (sigc::track_obj ([this] () { _peak = -200; }, *this));
}

Strip::~Strip ()
{
	_timer.disconnect ();
	_meter_timer.disconnect ();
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
	_held[0] = _held[1] = -200;
	_grab     = { Nothing, 0 };
	_state    = 0;
	_grab_control.reset ();
	queue_draw ();
}

void
Strip::set_rows (Slots const& n)
{
	if (n == _slots) {
		return;
	}
	_slots = n;
	set_design_size (_where == Mixer ? channel_w : 118, height_for (_where, n));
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
	return _master && r->volume_control () ? r->volume_control () : fader_of (r);
}

bool
Strip::shows_send () const
{
	std::shared_ptr<Route> r = _route.lock ();
	return _where == Mixer && !_master && r && is_strip_track (r) && Sends::on_faders ();
}

std::shared_ptr<GainControl>
Strip::fader_of (std::shared_ptr<Route> r) const
{
	/* an Aux and the outputs keep their faders */
	std::shared_ptr<Route> to = _where == Mixer && is_strip_track (r) ? Sends::on_faders () : std::shared_ptr<Route> ();
	if (!to) {
		return r->gain_control ();
	}
	std::shared_ptr<Send> s = r->internal_send_for (to);
	return s ? s->gain_control () : std::shared_ptr<GainControl> ();
}

std::shared_ptr<AutomationControl>
Strip::send_pan () const
{
	std::shared_ptr<Route> r = _route.lock ();
	return r && shows_send () ? Sends::pan (r->internal_send_for (Sends::on_faders ())) : std::shared_ptr<AutomationControl> ();
}

/** @param midi those that are before the instrument: they have no audio yet */
static std::vector<std::shared_ptr<Processor> >
route_effects (std::shared_ptr<Route> r, bool midi = false)
{
	std::vector<std::shared_ptr<Processor> > v;
	const bool track = r->presentation_info ().flags () & PresentationInfo::MidiTrack;
	r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
		std::shared_ptr<Processor> p = w.lock ();
		if (!p || !p->display_to_user ()) {
			return;
		}
		std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (p);
		const bool before = track && pi && !pi->is_instrument () && p->output_streams ().n_audio () == 0 && p->output_streams ().n_midi () > 0;
		if (before == midi && ((pi && !pi->is_instrument ()) || std::dynamic_pointer_cast<PortInsert> (p))) {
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
Strip::midi_effects () const
{
	std::shared_ptr<Route> r = _route.lock ();
	return r && !_master ? route_effects (r, true) : std::vector<std::shared_ptr<Processor> > ();
}

std::vector<std::shared_ptr<Processor> >
Strip::sends () const
{
	std::shared_ptr<Route> r = _route.lock ();
	return r && !_master ? route_sends (r) : std::vector<std::shared_ptr<Processor> > ();
}

void
Strip::count (std::shared_ptr<Route> r, Slots& n)
{
	if (r->presentation_info ().flags () & PresentationInfo::MidiTrack) {
		n.midi = std::max<int> (n.midi, route_effects (r, true).size () + 1);
	}
	n.fx    = std::max<int> (n.fx, route_effects (r).size () + 1);
	n.sends = std::max<int> (n.sends, route_sends (r).size () + 1);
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

double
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

std::string
Strip::send_name (std::shared_ptr<Processor> p) const
{
	std::shared_ptr<InternalSend> i = std::dynamic_pointer_cast<InternalSend> (p);
	const int                     n = i ? Buses::number (i->target_route ()) : 0;
	return n ? Buses::name (n) : p->display_name ();
}

std::string
Strip::output_name () const
{
	std::shared_ptr<Route> r = _route.lock ();
	MixerStrip*            b = backend ();
	if (!r || !b) {
		return io_label ("", false, false);
	}
	const std::string s = b->output_button.get_text ();
	const int         n = Buses::number (r->session ().route_by_name (s));
	return n ? Buses::name (n) : io_label (s, false, r->presentation_info ().flags () & PresentationInfo::MidiTrack);
}

bool
is_strip_track (std::shared_ptr<Route> r)
{
	return std::dynamic_pointer_cast<Track> (r) != 0;
}

/** is there automation to read? */
static bool
has_automation (std::shared_ptr<Route> r)
{
	for (std::shared_ptr<AutomationControl> c : { std::shared_ptr<AutomationControl> (r->gain_control ()), r->pan_azimuth_control (), r->pan_width_control (), std::shared_ptr<AutomationControl> (r->mute_control ()) }) {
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

/** only the part of the meter is painted again */
void
Strip::update_meter ()
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r || !get_mapped ()) {
		/* it does not fall from an old level when it is seen again */
		_level[0] = _level[1] = _held[0] = _held[1] = -200;
		return;
	}
	const uint32_t n      = r->peak_meter ()->input_streams ().n_total ();
	double         now[2] = { -200, -200 };
	for (uint32_t i = 0; i < n; ++i) {
		now[i % 2] = std::max<double> (now[i % 2], meter_db (r, i));
	}
	if (n == 1) {
		now[1] = now[0];
	}
	if (_master && r->volume_control ()) {
		const double v = control_db (r->volume_control ());
		now[0] += v;
		now[1] += v;
	}

	const Rows            rw   = rows (_where, _slots);
	const double          s    = scale ();
	const Gtk::Allocation a    = get_allocation ();
	auto                  part = [&] (double x, double y, double w, double h) {
		queue_draw_area (a.get_x () + (int) floor (x * s), a.get_y () + (int) floor (y * s), (int) ceil (w * s), (int) ceil (h * s));
	};
	auto height = [s] (double db) { return rint (meter_pos (db) * fader_h * s); };

	const double loudest = std::max (now[0], now[1]);

	/* up at once, down slowly, and the mark of the peak waits */
	const double fall  = meter_fall * _clock.lap ();
	const gint64 t     = g_get_monotonic_time ();
	bool         paint = false;
	for (int c = 0; c < 2; ++c) {
		const double level = std::max (now[c], _level[c] - fall);
		double       held  = _held[c];
		if (level >= held) {
			held        = level;
			_held_at[c] = t;
		} else if (t - _held_at[c] > meter_hold * 1e6) {
			held = level;
		}
		paint     = paint || height (level) != height (_level[c]) || height (held) != height (_held[c]);
		_level[c] = level;
		_held[c]  = held;
	}
	if (paint) {
		part (fader_left () + 51, rw.fader, 12, fader_h);
	}

	if (loudest > _peak && loudest > -60 && r->session ().transport_rolling ()) {
		if (rint (loudest * 10) != rint (_peak * 10)) {
			part (left (), rw.db, inner (), 21);
		}
		_peak = loudest;
	}
}

void
Strip::update ()
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r || !get_mapped ()) {
		return;
	}

	size_t h = 0;
	mix (h, route_name (r));
	mix (h, route_icon (r));
	mix (h, r->presentation_info ().color ());
	mix (h, r->is_selected ());
	mix (h, rint (control_db (gain ()) * 100));
	mix (h, r->mute_control ()->muted ());
	mix (h, r->solo_control ()->soloed ());
	mix (h, r->mute_control ()->muted_by_self ());
	mix (h, Stacks::implicitly_muted (r) && blink_on (mute_period));
	mix (h, PanKnob::state (r));
	mix (h, std::string (mode_name (r)));
	mix (h, has_automation (r));
	mix (h, r->route_group () ? r->route_group ()->name () : std::string ());
	for (auto const& l : { midi_effects (), effects () }) {
		mix (h, l.size ());
		for (auto const& p : l) {
			mix (h, p->display_name ());
			mix (h, p->enabled ());
		}
	}
	int k = 0;
	for (auto const& p : sends ()) {
		mix (h, send_name (p));
		mix (h, p->enabled ());
		mix (h, rint (control_db (send_level (k++)) * 100));
		if (std::shared_ptr<Send> s = std::dynamic_pointer_cast<Send> (p)) {
			mix (h, (int) Sends::tap (r, s));
			mix (h, Sends::independent (s));
		}
	}
	mix (h, shows_send ());
	mix (h, gain () != 0);
	if (std::shared_ptr<AutomationControl> c = send_pan ()) {
		mix (h, c->get_value ());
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
		mix (h, armed && r->session ().actively_recording ());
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
	if (shows_send ()) {
		/* gold: this is the level of a send */
		cairo_pattern_add_color_stop_rgb (g, 0, 0xd8 / 255. * k, 0xb0 / 255. * k, 0x45 / 255. * k);
		cairo_pattern_add_color_stop_rgb (g, 1, 0x94 / 255. * k, 0x72 / 255. * k, 0x1e / 255. * k);
	} else {
		cairo_pattern_add_color_stop_rgb (g, 0, 0xa2 / 255. * k, 0xa2 / 255. * k, 0xa2 / 255. * k);
		cairo_pattern_add_color_stop_rgb (g, 1, 0x6d / 255. * k, 0x6d / 255. * k, 0x6d / 255. * k);
	}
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

}

void
Strip::draw_meter (cairo_t* cr, double y)
{
	const double mx = fader_left () + 51;
	cairo_save (cr);
	rounded (cr, mx, y, 11, fader_h, 1.5);
	cairo_clip (cr);
	fill_rect (cr, mx, y, 11, fader_h, 0x101010ff);
	cairo_pattern_t* g = cairo_pattern_create_linear (0, y, 0, y + fader_h);
	cairo_pattern_add_color_stop_rgb (g, 0, 0xf0 / 255., 0x86 / 255., 0x2e / 255.);
	cairo_pattern_add_color_stop_rgb (g, .12, 0xe3 / 255., 0xcf / 255., 0x3c / 255.);
	cairo_pattern_add_color_stop_rgb (g, .34, 0x46 / 255., 0xb4 / 255., 0x67 / 255.);
	cairo_pattern_add_color_stop_rgb (g, 1, 0x2f / 255., 0x9d / 255., 0x52 / 255.);
	cairo_set_source (cr, g);
	for (int c = 0; c < 2; ++c) {
		const double lh = rint (meter_pos (_level[c]) * fader_h);
		cairo_rectangle (cr, mx + c * 6, y + fader_h - lh, 5, lh);
		const double ph = rint (meter_pos (_held[c]) * fader_h);
		if (ph > lh + 2) {
			cairo_rectangle (cr, mx + c * 6, y + fader_h - ph, 5, 2);
		}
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
	const Rows  rw   = rows (_where, _slots);
	const bool  mix  = _where == Mixer;
	const bool  sel  = mix && r->is_selected () && !_master;
	const Color bg   = sel ? 0x414141ff : mix ? 0x262626ff : 0x222222ff;
	const Tones t    = tones (_master ? 0x6638a7ff : (Color) r->presentation_info ().color () | 0xff);
	const double x   = left (), in = inner ();
	const bool  out  = r->is_master ();
	const bool  trk  = is_strip_track (r);
	const Color fg   = 0xecececff;
	const bool  snd  = shows_send ();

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
		draw_meter (cr, rw.fader);
		if (cx0 >= fader_left () + 50 && cy0 >= rw.fader - 1 && cy1 <= rw.fader + fader_h + 1) {
			return;
		}
		if (gain ()) {
			draw_fader (cr, rw.fader);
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
			int m = 0;
			for (auto const& p : midi_effects ()) {
				const bool on = p->enabled ();
				draw_slot (cr, rw.midi + 21 * m, in, effect_name (p->display_name ()), on ? 0x007118ff : 0x2b3a2eff, 0, on ? fg : 0x7c9482ff, _hover == Hit { MidiFx, m }, !on);
				++m;
			}
			if (m < _slots.midi) {
				draw_empty (cr, rw.midi + 21 * m, 20, mix ? "" : _("MIDI FX"), _hover.part == MidiFxEmpty);
			}
			std::shared_ptr<Processor> i = r->the_instrument ();
			if (i) {
				draw_slot (cr, rw.input, in, effect_name (i->display_name ()), 0x007118ff, 0, fg, _hover.part == Input);
			} else {
				fill_rounded (cr, x, rw.input, in, 20, 4.5, _hover.part == Input ? 0x333333ff : 0x1c1c1cff);
				text (cr, mix ? "" : _("Instrument"), x + in / 2, rw.input + 10, 11, 0x5e5e5eff, Center);
			}
		} else {
			draw_slot (cr, rw.input, in, "", 0x323232ff, 0x393939ff, fg, _hover.part == Input);
			std::string       s  = trk || b ? io_label (b ? b->input_button.get_text () : "", true, false) : "";
			const int         bn = s == _("No Input") ? Buses::number (r) : 0;
			if (bn) {
				s = Buses::name (bn);
			}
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
		draw_empty (cr, rw.fx + 21 * i, fx.empty () ? std::min (_slots.fx, 2) * 20 : 20, fx.empty () && !mix ? _("Audio FX") : "", _hover.part == FxEmpty);

		if (!out) {
			i = 0;
			for (auto const& p : sends ()) {
				const double          y    = rw.sends + 21 * i;
				std::shared_ptr<Send> s    = std::dynamic_pointer_cast<Send> (p);
				const Sends::Tap      t    = s ? Sends::tap (r, s) : Sends::PostFader;
				const bool            pre  = t == Sends::PreFader;
				const bool            over = _hover == Hit { SendSlot, i } || _hover == Hit { SendPower, i };
				const Color           sbg  = p->enabled () ? 0x0d5295ff : 0x2c3540ff, sfg = p->enabled () ? fg : 0x7c8894ff;
				/* before the fader the knob goes at the other side */
				cairo_save (cr);
				cairo_translate (cr, pre ? 21 : 0, 0);
				draw_slot (cr, y, in - 21, over ? "" : send_name (p), sbg, p->enabled () ? 0x2a69a6ff : 0, sfg, over, !p->enabled ());
				if (over) {
					/* the name gives way to what can be clicked: power and menu */
					const double half = (in - 21) / 2;
					icon (cr, "encendido", x + half / 2 - 6, y + 4, 12, _hover.part == SendPower ? 0xffffffff : sfg, sbg);
					fill_rect (cr, x + half, y + 4, 1, 12, 0xffffff40);
					icon (cr, "sube_baja", x + half * 1.5 - 6, y + 4, 12, _hover.part == SendSlot ? 0xffffffff : sfg, sbg);
				}
				cairo_restore (cr);
				const double v = db_to_pos (control_db (send_level (i)));
				dial (cr, pre ? x : x + in - 18, y + 1, 18, v, 0, v, Sends::color (t, s && Sends::independent (s)), _hover == Hit { SendKnob, i });
				++i;
			}
			if (trk) {
				draw_empty (cr, rw.sends + 21 * i, 20, mix ? "" : _("Sends"), _hover.part == SendEmpty);
			}
		}

		if (!out) {
			draw_slot (cr, rw.output, in, output_name (), 0x323232ff, 0x393939ff, fg, _hover.part == Output);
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
		if (std::shared_ptr<AutomationControl> c = send_pan ()) {
			const double v = c->get_value ();
			dial (cr, x + in / 2 - 16.5, rw.pan + 4.5, 33, v, std::min (.5, v), std::max (.5, v), Sends::color (Sends::PostFader, true), _hover.part == Pan || _grab.part == Pan);
		} else if (!snd && !_master && r->pan_azimuth_control ()) {
			const double v = r->pan_azimuth_control ()->get_value ();
			const int    n = (int) rint ((v - .5) * 128);
			char         buf[8];
			snprintf (buf, sizeof (buf), n ? "%+d" : "", n);
			_pan.paint (cr, r, x + in / 2 - 16.5, rw.pan + 4.5, 33, _hover.part == Pan || _pan.grabbed (), buf);
		}

		const double bw = (in - 3) / 2;
		fill_rounded (cr, x, rw.db + .5, bw, 20, 4, 0x141414ff);
		if (gain ()) {
			text (cr, db_text (control_db (gain ())), x + bw / 2, rw.db + 10.5, 11.5, snd ? 0xe8c33aff : fg, Center, 300, bw, Tabular);
		}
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
		button (bx, rw.rec + .5, 24, "R", live ? 0xcc2222ff : 0x333333ff, live ? 0xffffffff : armed ? 0xff5a5aff : fg, Rec, -1);
		button (bx + 24, rw.rec + .5, 24, "I", 0x333333ff, input ? 0xffa23aff : fg, Monitor, 1);
		fill_rect (cr, bx + 24, rw.rec + 4.5, 1, 12, 0xffffff20);
	} else if (out && !_master) {
		button (x + in - 34, rw.rec + .5, 34, _("Bnc"), 0x333333ff, fg, Bounce, 0);
	}

	const double mw  = mix ? 30 : 34;
	const double mx  = x + (in - 2 * mw - 3) / 2;
	const bool   m   = r->mute_control ()->muted_by_self ();
	const bool   imp = Stacks::implicitly_muted (r) && blink_on (mute_period);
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

} // namespace Logic
