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

#include "logic_plugins.h"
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
#include "logic_buses.h"
#include "editor.h"
#include "logic_dialogs.h"
#include "logic_menus.h"
#include "logic_stacks.h"
#include "logic_strip.h"
#include "logic_vca.h"
#include "mixer_strip.h"
#include "mixer_ui.h"
#include "plugin_selector.h"
#include "processor_box.h"
#include "public_editor.h"
#include "route_group_menu.h"
#include "timers.h"
#include "ui_config.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;
using Gtkmm2ext::Keyboard;

namespace Logic {

static const int    marks[]   = { 0, 3, 6, 9, 12, 15, 18, 21, 24, 30, 35, 40, 45, 50, 60 };
static const int    n_marks   = 15;
static const double narrow_w = 75, wide_w = 104, inspector_w = 89;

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

/** the slots in use, and below them half a slot for one more */
static int
send_rows (Strip::Count const& n)
{
	return std::max (1, n.sends - 1);
}

/* ---- */

Strip::Rows
Strip::rows (Where w, Count const& n)
{
	Rows   r;
	double y   = w == Mixer ? 10 : 0;
	auto   row = [&] (StripParts::Part p, double h) {
		/* the inspector has them all but these two */
		const bool shown = w == Mixer ? StripParts::has (p) : p != StripParts::Device && p != StripParts::Icon && p != StripParts::Number && p != StripParts::Vca;
		const double at  = shown ? y : -5000;
		y += shown ? h : 0;
		return at;
	};
	r.device    = row (StripParts::Device, 23);
	r.setting   = row (StripParts::Setting, 22);
	r.reduction = row (StripParts::Reduction, 11) + 2;
	r.eq        = row (StripParts::Eq, 33);
	r.midi      = row (StripParts::MidiFx, n.midi * 21 + 2);
	r.input     = row (StripParts::Input, 23);
	r.fx        = row (StripParts::Fx, n.fx * 21 + 3);
	r.sends     = row (StripParts::Sends, send_rows (n) * 21 + 13);
	r.output    = row (StripParts::Output, 23);
	r.group     = row (StripParts::Group, 23);
	r.mode      = row (StripParts::Automation, 23);
	r.icon      = row (StripParts::Icon, 31);
	r.pan       = row (StripParts::Pan, 45);
	r.vca       = row (StripParts::Vca, 23);
	r.db        = y;
	r.fader     = r.db + 27;
	r.rec       = r.fader + fader_h + 6;
	r.mute      = r.rec + 24;
	y           = r.mute + (w == Mixer ? 47 : 26);
	r.number    = row (StripParts::Number, 18);
	r.name      = y;
	r.end       = r.name + 26;
	return r;
}

/* ---- what is shown ---- */

bool
StripParts::has (Part p)
{
	return UIConfiguration::instance ().get_logic_strip_parts () & p;
}

void
StripParts::toggle (Part p)
{
	UIConfiguration::instance ().set_logic_strip_parts (UIConfiguration::instance ().get_logic_strip_parts () ^ p);
}

bool
StripParts::wide ()
{
	return UIConfiguration::instance ().get_logic_wide_strips ();
}

void
StripParts::set_wide (bool yn)
{
	UIConfiguration::instance ().set_logic_wide_strips (yn);
}

void
StripParts::menu (Gtk::Menu& m)
{
	static struct {
		char const* name; ///< 0: a line
		Part        part;
	} const all[] = {
		{ N_("Audio Device Controls"), Device }, { N_("Setting Menu"), Setting }, { N_("Gain Reduction Meter"), Reduction }, { N_("EQ Thumbnail"), Eq }, { 0, Eq },
		{ N_("MIDI Effects"), MidiFx }, { N_("Input/Instrument"), Input }, { N_("Audio Effects"), Fx }, { N_("Sends"), Sends }, { N_("Output"), Output }, { 0, Eq },
		{ N_("Group"), Group }, { N_("Automation"), Automation }, { N_("Track Icon"), Icon }, { N_("Pan Knob"), Pan }, { N_("VCA"), Vca }, { 0, Eq },
		{ N_("Track Color"), Color }, { N_("Track Number"), Number },
	};
	for (auto const& i : all) {
		if (!i.name) {
			separator (m);
			continue;
		}
		const Part p = i.part;
		check_item (m, _(i.name), has (p), [p] () { toggle (p); });
	}
}

double
Strip::height_for (Where w, Count const& n)
{
	return rows (w, n).end;
}

Strip::Strip (Where w, bool divider)
	: Area (w == Mixer ? narrow_w : inspector_w, height_for (w, Count ()))
	, _where (w)
	, _divider (divider)
	, _master (false)
	, _hover ({ Nothing, 0 })
	, _grab ({ Nothing, 0 })
	, _zone (0)
	, _moving (false)
	, _press_x (0)
	, _move_x (0)
	, _move_y (0)
	, _drop (0)
	, _drop_over (false)
	, _grab_y (0)
	, _grab_value (0)
	, _level { -200, -200 }
	, _peak (-200)
	, _held { -200, -200 }
	, _held_at { 0, 0 }
	, _state (0)
	, _reduction (0)
	, _trim_by (0)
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
	_trim_timer.disconnect ();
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
	_moving   = false;
	_state    = 0;
	_reduction = 0;
	stop_trim ();
	queue_draw ();
}

void
Strip::set_rows (Count const& n)
{
	/* what is shown and the width change it too */
	size_t h = 0;
	mix (h, n.fx);
	mix (h, n.sends);
	mix (h, n.midi);
	mix (h, strip_width ());
	mix (h, height_for (_where, n));
	if (h == _size) {
		return;
	}
	_size  = h;
	_count = n;
	set_design_size (strip_width (), height_for (_where, n));
	queue_draw ();
}

double
Strip::strip_width () const
{
	return _where == Inspector ? _panel_w : StripParts::wide () ? wide_w : narrow_w;
}

/** In the inspector the buttons keep their size, in the middle of what each strip has */
double
Strip::left () const
{
	return _where == Mixer ? 5 : _divider ? floor ((_panel_w - 1 - inner ()) / 2) - 1 : floor ((_panel_w - inner ()) / 2);
}

void
Strip::set_panel_width (double w)
{
	if (w != _panel_w) {
		_panel_w = w;
		set_rows (_count);
	}
}

double
Strip::inner () const
{
	return _where == Mixer ? strip_width () - 11 : 70;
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
	if (send_mode ()) {
		return Buses::level (fader_send ());
	}
	if (!_master && relative_mode (r)) {
		return r->relative_control ();
	}
	return _master && r->volume_control () ? r->volume_control () : r->gain_control ();
}

bool
Strip::send_mode () const
{
	return _where == Mixer && !_master && Buses::shows_send (_route.lock ());
}

std::shared_ptr<Processor>
Strip::fader_send () const
{
	return Buses::fader_send (_route.lock ());
}

std::shared_ptr<AutomationControl>
Strip::send_pan () const
{
	std::shared_ptr<Processor> p = fader_send ();
	return p ? Buses::pan (p) : std::shared_ptr<AutomationControl> ();
}

/** the gain of the input */
std::shared_ptr<GainControl>
Strip::trim_control () const
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r || _where != Mixer || _master || !(r->presentation_info ().flags () & PresentationInfo::AudioTrack)) {
		return std::shared_ptr<GainControl> ();
	}
	return r->trim_control ();
}

/** a narrow strip has short names */
std::string
Strip::shown_name (std::string const& n) const
{
	static struct {
		char const *all, *brief;
	} const names[] = {
		{ "Channel EQ", "Chan EQ" }, { "Compressor", "Compr" }, { "Multipressor", "Multipr" }, { "Limiter", "Limit" }, { "Adaptive Limiter", "AdLimit" },
		{ "Single Band EQ", "Single EQ" }, { "Expander", "Expand" }, { "Reverb", "Reverb" }, { "Arpeggiator", "Arp" }, { "Fluid Synth", "Fluid" }, { "Quick Sampler", "Q-Sampler" },
	};
	const std::string e = effect_name (n);
	if (_where == Mixer && !StripParts::wide ()) {
		for (auto const& k : names) {
			if (e == k.all) {
				return k.brief;
			}
		}
	}
	return e;
}

/* ---- plug-ins that are not here ---- */

bool
is_absent (std::shared_ptr<Processor> p)
{
	return std::dynamic_pointer_cast<UnknownProcessor> (p) != 0;
}

std::shared_ptr<Processor>
absent_instrument (std::shared_ptr<Route> r)
{
	std::shared_ptr<Processor> found, other;
	if (!r || !plays_notes (r) || r->the_instrument ()) {
		return found;
	}
	r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
		std::shared_ptr<UnknownProcessor> u = std::dynamic_pointer_cast<UnknownProcessor> (w.lock ());
		std::string                       role;
		if (u && !found) {
			if (!u->from_logic ()) {
				other = other ? other : u;
			} else if (u->saved_state ().get_property (X_("role"), role) && role == X_("instrument")) {
				found = u;
			}
		}
	});
	/* a session only says which ones are missing: the first one makes the sound */
	return found ? found : other;
}

bool
replace_absent (std::shared_ptr<Route> r, std::shared_ptr<Processor> p)
{
	std::shared_ptr<PluginInsert> pi  = std::dynamic_pointer_cast<PluginInsert> (p);
	std::shared_ptr<Processor>    old = pi && pi->is_instrument () ? absent_instrument (r) : std::shared_ptr<Processor> ();
	if (!old || r->replace_processor (old, p)) {
		return false;
	}
	p->enable (true);
	return true;
}

static bool
is_absent_midi_effect (std::shared_ptr<Processor> p)
{
	std::shared_ptr<UnknownProcessor> u = std::dynamic_pointer_cast<UnknownProcessor> (p);
	std::string                       role;
	return u && u->from_logic () && u->saved_state ().get_property (X_("role"), role) && role == X_("midi");
}

/** it was bypassed where it comes from */
static bool
was_off (std::shared_ptr<Processor> p)
{
	std::shared_ptr<UnknownProcessor> u  = std::dynamic_pointer_cast<UnknownProcessor> (p);
	bool                              on = true;
	return u && u->saved_state ().get_property (X_("active"), on) && !on;
}

/** An effect on the notes: it is before the instrument. Without one, it gives
 * notes and no sound */
static bool
is_midi_effect (std::shared_ptr<Route> r, std::shared_ptr<PluginInsert> pi)
{
	if (!pi || pi->is_instrument () || !plays_notes (r)) {
		return false;
	}
	std::shared_ptr<Processor> i = r->the_instrument ();
	if (!i) {
		return pi->output_streams ().n_midi () > 0 && pi->output_streams ().n_audio () == 0;
	}
	bool before = false, done = false;
	r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
		std::shared_ptr<Processor> p = w.lock ();
		if (!done && (p == i || p == pi)) {
			before = p == pi;
			done   = true;
		}
	});
	return before;
}

/** @p midi: those of the notes, or those of the sound */
static std::vector<std::shared_ptr<Processor> >
route_effects (std::shared_ptr<Route> r, bool midi = false)
{
	std::vector<std::shared_ptr<Processor> > v;
	/* no locks inside of the loop below: this is asked first */
	std::vector<std::shared_ptr<Processor> > notes;
	if (plays_notes (r)) {
		std::vector<std::shared_ptr<PluginInsert> > all;
		r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
			std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (w.lock ());
			if (pi && pi->display_to_user ()) {
				all.push_back (pi);
			}
		});
		for (auto const& pi : all) {
			if (is_midi_effect (r, pi)) {
				notes.push_back (pi);
			}
		}
		if (midi) {
			/* with those that are not here, in their order */
			std::vector<std::shared_ptr<Processor> > in;
			r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
				std::shared_ptr<Processor> p = w.lock ();
				if (is_absent_midi_effect (p) || std::find (notes.begin (), notes.end (), p) != notes.end ()) {
					in.push_back (p);
				}
			});
			return in;
		}
	}
	if (midi) {
		return notes;
	}
	std::shared_ptr<Processor> const instrument = absent_instrument (r);
	r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
		std::shared_ptr<Processor> p = w.lock ();
		if (!p || !p->display_to_user ()) {
			return;
		}
		std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (p);
		if (std::find (notes.begin (), notes.end (), p) != notes.end ()) {
			return;
		}
		if ((pi && !pi->is_instrument ()) || std::dynamic_pointer_cast<PortInsert> (p) || (is_absent (p) && p != instrument && !is_absent_midi_effect (p))) {
			v.push_back (p);
		}
	});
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
	return r && !_master ? Buses::sends (r) : std::vector<std::shared_ptr<Processor> > ();
}

std::vector<std::shared_ptr<Processor> >
Strip::midi_effects () const
{
	std::shared_ptr<Route> r = _route.lock ();
	return r && !_master ? route_effects (r, true) : std::vector<std::shared_ptr<Processor> > ();
}

void
Strip::count (std::shared_ptr<Route> r, Count& n)
{
	const int notes = route_effects (r, true).size ();
	n.fx            = std::max<int> (n.fx, route_effects (r).size () + 1);
	n.sends         = std::max<int> (n.sends, Buses::sends (r).size () + 1);
	n.midi          = std::max<int> (n.midi, notes ? notes + 1 : 1);
}

static std::shared_ptr<Processor>
find_eq (std::vector<std::shared_ptr<Processor>> const& fx)
{
	for (auto const& p : fx) {
		if (is_absent (p)) {
			continue;
		}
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

std::shared_ptr<PluginInsert>
new_channel_eq (std::shared_ptr<Route> r)
{
	std::shared_ptr<Plugin> pl = find_plugin (r->session (), "urn:ardour:a-eq", ARDOUR::LV2);
	return pl ? std::shared_ptr<PluginInsert> (new PluginInsert (r->session (), *r, pl)) : std::shared_ptr<PluginInsert> ();
}

bool
is_channel_eq (std::shared_ptr<Processor> p)
{
	std::shared_ptr<PluginInsert> i = std::dynamic_pointer_cast<PluginInsert> (p);
	return i && i->plugin ()->unique_id () == "urn:ardour:a-eq";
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
		std::shared_ptr<PluginInsert> made (new PluginInsert (s, *r, pl));
		load_default (made);
		p = made;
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
	auto v = sends ();
	return n >= 0 && n < (int) v.size () ? Buses::level (v[n]) : std::shared_ptr<GainControl> ();
}

double
control_db (std::shared_ptr<AutomationControl> c)
{
	const double g = c ? c->get_value () : 0;
	return g > 0 ? accurate_coefficient_to_dB (g) : -INFINITY;
}

/** the output that lowers the most, from the plug-ins that say it */
static double
gain_reduction (std::vector<std::shared_ptr<Processor> > const& fx)
{
	double most = 0;
	for (auto const& p : fx) {
		std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (p);
		if (!pi || !pi->enabled ()) {
			continue;
		}
		std::shared_ptr<Plugin> g = pi->plugin ();
		if (g->get_info ()->type != ARDOUR::LV2 && g->get_info ()->type != ARDOUR::Lua) {
			continue; /* to ask a VST for all its parameters is slow */
		}
		for (uint32_t i = 0; i < g->parameter_count (); ++i) {
			ParameterDescriptor d;
			if (!g->parameter_is_output (i) || !g->parameter_is_control (i) || g->get_parameter_descriptor (i, d) || d.label != "Gain Reduction") {
				continue;
			}
			const double v = fabs (g->get_parameter (i));
			most           = std::isfinite (v) ? std::max (most, v) : most;
		}
	}
	return most;
}

/** what the output goes to: a bus says its number, not its name */
static std::string
bus_label (Session& s, std::string const& name)
{
	std::shared_ptr<Route> r = s.route_by_name (name);
	return Buses::number (r) ? Buses::label (r) : name;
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

void
set_route_name (std::shared_ptr<Route> r, std::string const& name)
{
	std::string plain = name;
	std::replace (plain.begin (), plain.end (), '/', '_');
	std::replace (plain.begin (), plain.end (), ':', '_');
	if (r->name () != plain) {
		std::string free = plain;
		for (int i = 1; !r->session ().route_name_unique (free) && i < 1000; ++i) {
			free = string_compose ("%1 %2", plain, i);
		}
		r->set_name (free);
	}
	GUIObjectState&   g  = *ARDOUR_UI::instance ()->gui_object_state;
	const std::string id = string_compose ("logic %1", r->id ());
	g.set_property (id, X_("title"), r->name () == name ? std::string () : name);
	g.set_property (id, X_("title-of"), r->name ());
}

bool
plays_notes (std::shared_ptr<Route> r)
{
	return (r->presentation_info ().flags () & PresentationInfo::MidiTrack) && !Stacks::lead (r);
}

std::string
instrument_name (std::shared_ptr<Processor> p)
{
	const std::string as = ARDOUR_UI::instance ()->gui_object_state->get_string (string_compose ("logic %1", p->id ()), X_("as"));
	return as.empty () ? p->display_name () : as;
}

bool
is_strip_track (std::shared_ptr<Route> r)
{
	/* the main track of a stack is an Aux, also when it has regions */
	return std::dynamic_pointer_cast<Track> (r) != 0 && !Stacks::lead (r);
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
	if (trim_mode (r)) {
		return _("Trim");
	}
	if (relative_mode (r)) {
		return _("Relative");
	}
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

	const Rows            rw   = rows ();
	const double          s    = scale ();
	const Gtk::Allocation a    = get_allocation ();
	auto                  part = [&] (double x, double y, double w, double h) {
		queue_draw_area (a.get_x () + (int) floor (x * s), a.get_y () + (int) floor (y * s), (int) ceil (w * s), (int) ceil (h * s));
	};
	auto height = [s] (double db) { return rint (meter_pos (db) * fader_h * s); };

	const double loudest = std::max (now[0], now[1]);

	/* up at once, down slowly, and the mark of the peak waits */
	const double fall  = meter_fall () * _clock.lap ();
	const gint64 t     = g_get_monotonic_time ();
	bool         paint = false;
	for (int c = 0; c < 2; ++c) {
		const double level = std::max (now[c], _level[c] - fall);
		double       held  = _held[c];
		if (level >= held) {
			held        = level;
			_held_at[c] = t;
		} else if (t - _held_at[c] > meter_hold () * 1e6) {
			held = level;
		}
		paint     = paint || height (level) != height (_level[c]) || height (held) != height (_held[c]);
		_level[c] = level;
		_held[c]  = held;
	}
	if (paint) {
		part (fader_left () + 51, rw.fader, 12, fader_h);
	}

	if (rw.reduction > 0 && !_master) {
		const double g = gain_reduction (effects ()), was = _reduction;
		if (rint (std::min (20., g) / 20 * inner ()) != rint (std::min (20., was) / 20 * inner ())) {
			_reduction = g;
			part (left (), rw.reduction, inner (), 5);
		}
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
	for (auto const& p : effects ()) {
		mix (h, p->display_name ());
		mix (h, p->enabled ());
	}
	int k = 0;
	for (auto const& p : sends ()) {
		mix (h, Buses::name (p));
		mix (h, Buses::is_on (p));
		mix (h, (int) Buses::mode (p));
		mix (h, Buses::independent (p));
		mix (h, rint (control_db (Buses::level (p)) * 100));
		++k;
	}
	mix (h, k);
	for (auto const& p : midi_effects ()) {
		mix (h, p->display_name ());
		mix (h, p->enabled ());
	}
	mix (h, send_mode () ? Buses::on_faders () : 0);
	if (send_mode () && send_pan ()) {
		mix (h, send_pan ()->get_value ());
	}
	if (trim_control ()) {
		mix (h, trim_control ()->get_value ());
	}
	if (_where == Mixer) {
		mix (h, UIConfiguration::instance ().get_logic_strip_parts ());
		mix (h, r->presentation_info ().order ());
	}
	mix (h, Buses::number (r));
	if (r->the_instrument ()) {
		mix (h, instrument_name (r->the_instrument ()));
	} else if (std::shared_ptr<Processor> i = absent_instrument (r)) {
		mix (h, i->display_name ());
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
Strip::draw_slot (cairo_t* cr, double y, double w, std::string const& s, Color bg, Color top, Color fg, bool hover, bool strike, double dx)
{
	const double x = left () + dx;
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
Strip::draw_absent (cairo_t* cr, double y, double w, std::shared_ptr<Processor> p, bool hover)
{
	draw_slot (cr, y, w, shown_name (p->display_name ()), 0x2b2b2bff, 0, 0x7a7a7aff, hover, was_off (p));
}

int
Strip::slot_zone (double px) const
{
	const double x = px - left (), in = inner (), arrows = 17;
	return x >= in - arrows ? 2 : x >= (in - arrows) / 2 ? 1 : 0;
}

void
Strip::draw_slot_buttons (cairo_t* cr, double y, bool on, Color bg, Color fg)
{
	const double x = left (), w = inner (), arrows = 17, half = (w - arrows) / 2;
	auto         c = [&] (int z) { return _zone == z ? 0xffffffff : (fg & 0xffffff00) | 0xc0; };
	if (_zone == 2) {
		fill_rounded (cr, x + w - arrows, y, arrows, 20, 4.5, 0xffffff18);
	} else {
		fill_rounded (cr, x + _zone * half, y, half, 20, 4.5, 0xffffff18);
	}
	icon (cr, "encendido", x + half / 2 - 6.5, y + 3.5, 13, on || _zone == 0 ? c (0) : (fg & 0xffffff00) | 0x90);
	icon (cr, "faders", x + half * 1.5 - 6.5, y + 3.5, 13, c (1), bg, 0, 90);
	fill_rect (cr, x + w - arrows, y + 2, 1, 16, 0x00000060);
	icon (cr, "sube_baja", x + w - arrows / 2 - 6, y + 4, 12, c (2));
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

	/* scale */
	for (int i = 0; i < n_marks; ++i) {
		char buf[8];
		snprintf (buf, sizeof (buf), "%d", marks[i]);
		text (cr, buf, x + 45, y + i * (fader_h / (n_marks - 1)), 8.5, 0x999999ff, Right);
	}
	if (!gain ()) {
		return; /* Sends on Faders, and it does not send there */
	}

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
	const bool       send = send_mode ();
	if (send) {
		cairo_pattern_add_color_stop_rgba (g, 0, 0xc8 / 255. * k, 0xb0 / 255. * k, 0x50 / 255. * k, .72);
		cairo_pattern_add_color_stop_rgba (g, 1, 0x8c / 255. * k, 0x78 / 255. * k, 0x28 / 255. * k, .72);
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
	fill_rect (cr, cx - 2, cy + 17, 21, 2, send ? 0xf5e3a0ff : 0xffffffff);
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
	const Rows  rw   = rows ();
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
		draw_meter (cr, rw.fader);
		if (cx0 >= fader_left () + 50 && cy0 >= rw.fader - 1 && cy1 <= rw.fader + fader_h + 1) {
			return;
		}
		draw_fader (cr, rw.fader);
	}

	if (!_master && seen (0, rw.db)) {
		MixerStrip* b = backend ();
		draw_slot (cr, rw.setting, in, _("Setting"), 0x323232ff, 0x393939ff, 0x858585ff, _hover.part == Setting);
		if (std::shared_ptr<GainControl> g = trim_control ()) {
			/* the gain of the input: value and knob */
			const double d = std::max (-20., std::min (20., control_db (g)));
			char         buf[16];
			snprintf (buf, sizeof (buf), "%.0f", rint (d) == 0 ? 0. : d);
			fill_rounded (cr, x, rw.device, in - 22, 20, 4, 0x141414ff);
			text (cr, buf, x + (in - 22) / 2, rw.device + 10, 11.5, fg, Center, 300, 0, Tabular);
			dial (cr, x + in - 18, rw.device + 1, 18, .5 + d / 40, std::min (.5, .5 + d / 40), std::max (.5, .5 + d / 40), 0x3b9dffff, _hover.part == Device || _grab.part == Device);
		}

		/* it goes from right to left, 20 dB are all of it */
		fill_rounded (cr, x, rw.reduction, in, 5, 2, 0x1b1b1bff);
		if (const double g = rint (std::min (20., _reduction) / 20 * in)) {
			fill_rounded (cr, x + in - g, rw.reduction, g, 5, 2, 0xe3a63cff);
		}

		fill_rounded (cr, x, rw.eq, in, 30, 4, _hover.part == Eq ? 0x2b2b2bff : 0x1b1b1bff);
		if (std::shared_ptr<Processor> eq = equalizer ()) {
			draw_eq (cr, x, rw.eq, in, 30, eq);
		} else if (!mix) {
			text (cr, "EQ", x + in / 2, rw.eq + 15, 11.5, 0x5e5e5eff, Center);
		}

		const bool midi = plays_notes (r);
		if (midi) {
			int k = 0;
			for (auto const& p : midi_effects ()) {
				const bool hv = _hover == Hit { MidiFx, k };
				if (is_absent (p)) {
					draw_absent (cr, rw.midi + 21 * k++, in, p, hv);
					continue;
				}
				const Color c = p->enabled () ? 0x007118ff : 0x2c3540ff;
				draw_slot (cr, rw.midi + 21 * k, in, hv ? "" : shown_name (p->display_name ()), c, 0, p->enabled () ? fg : 0x7c8894ff, hv, !p->enabled ());
				if (hv) {
					draw_slot_buttons (cr, rw.midi + 21 * k, p->enabled (), c, fg);
				}
				++k;
			}
			if (k < _count.midi) {
				draw_empty (cr, rw.midi + 21 * k, 20, mix || k ? "" : _("MIDI FX"), _hover.part == MidiEmpty);
			}
			std::shared_ptr<Processor> i = r->the_instrument ();
			if (i) {
				draw_slot (cr, rw.input, in, _hover.part == Input ? "" : shown_name (instrument_name (i)), i->enabled () ? 0x007118ff : 0x2c3540ff, 0, i->enabled () ? fg : 0x7c8894ff, _hover.part == Input, !i->enabled ());
				if (_hover.part == Input) {
					draw_slot_buttons (cr, rw.input, i->enabled (), 0x007118ff, fg);
				}
			} else if (std::shared_ptr<Processor> gone = absent_instrument (r)) {
				draw_absent (cr, rw.input, in, gone, _hover.part == Input);
			} else {
				fill_rounded (cr, x, rw.input, in, 20, 4.5, _hover.part == Input ? 0x333333ff : 0x1c1c1cff);
				text (cr, mix ? "" : _("Instrument"), x + in / 2, rw.input + 10, 11, 0x5e5e5eff, Center);
			}
		} else {
			draw_slot (cr, rw.input, in, "", 0x323232ff, 0x393939ff, fg, _hover.part == Input);
			const std::string s  = Buses::number (r) && !r->input ()->physically_connected () ? Buses::label (r) : trk || b ? io_label (b ? b->input_button.get_text () : "", true, false) : "";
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
			const bool   hv = !_moving && _hover == Hit { Fx, i };
			const double sy = rw.fx + 21 * i;
			if (is_absent (p)) {
				draw_absent (cr, sy, in, p, hv);
				++i;
				continue;
			}
			/* with the pointer over it, its buttons are there instead of the name */
			const std::string name = hv ? std::string () : shown_name (p->display_name ());
			if (p->enabled ()) {
				draw_slot (cr, sy, in, name, 0x0d5295ff, 0x2a69a6ff, fg, hv);
			} else {
				draw_slot (cr, sy, in, name, 0x2c3540ff, 0, 0x7c8894ff, hv, true);
			}
			if (hv) {
				draw_slot_buttons (cr, sy, p->enabled (), p->enabled () ? 0x0d5295ff : 0x2c3540ff, p->enabled () ? fg : 0xb4bcc4ff);
			}
			++i;
		}
		draw_empty (cr, rw.fx + 21 * i, fx.empty () ? std::min (_count.fx, 2) * 20 : 20, fx.empty () && !mix ? _("Audio FX") : "", _hover.part == FxEmpty);
		if (_moving && _drop_over) {
			rounded (cr, x + .75, rw.fx + 21 * _drop + .75, in - 1.5, 18.5, 4);
			set_color (cr, 0xffffffff);
			cairo_set_line_width (cr, 1.5);
			cairo_stroke (cr);
		} else if (_moving || _hover.part == FxBetween) {
			fill_rect (cr, x - 2, rw.fx + 21 * (_moving ? _drop : _hover.index) - 2, in + 4, 3, 0x000000ff);
		}
		if (_moving && _grab.index < (int) fx.size ()) {
			std::shared_ptr<Processor> p = fx[_grab.index];
			cairo_save (cr);
			cairo_translate (cr, _move_x - _press_x, _move_y - _grab_y);
			cairo_push_group (cr);
			if (is_absent (p)) {
				draw_absent (cr, rw.fx + 21 * _grab.index, in, p, false);
			} else {
				draw_slot (cr, rw.fx + 21 * _grab.index, in, shown_name (p->display_name ()), p->enabled () ? 0x0d5295ff : 0x2c3540ff, p->enabled () ? 0x2a69a6ff : 0, fg, false);
			}
			cairo_pop_group_to_source (cr);
			cairo_paint_with_alpha (cr, .7);
			cairo_restore (cr);
		}

		if (!out) {
			i = 0;
			for (auto const& p : sends ()) {
				const double      y    = rw.sends + 21 * i, v = db_to_pos (control_db (Buses::level (p)));
				const Buses::Mode md   = Buses::mode (p);
				const bool        pre  = md == Buses::PreFader, hv = _hover == Hit { SendSlot, i }, held = _grab == Hit { SendKnob, i };
				const bool        lit  = mix && send_mode () && p == fader_send ();
				const Color       c    = !Buses::is_on (p) ? 0x3a3a3aff : lit ? 0x9c8408ff : 0x0d5295ff;
				const double      dx   = pre ? 21 : 0, sw = in - 21;
				/* while its knob moves the slot says the value */
				draw_slot (cr, y, sw, held ? db_text (control_db (Buses::level (p))) : hv ? std::string () : Buses::name (p), c, !Buses::is_on (p) ? 0 : lit ? 0xb69d2aff : 0x2a69a6ff, Buses::is_on (p) ? fg : 0x8a8a8aff, hv, false, dx);
				if (hv) {
					icon (cr, "encendido", x + dx + 3, y + 3.5, 13, _zone == 0 ? 0xffffffff : 0xffffffb0);
					icon (cr, "sube_baja", x + dx + sw - 15, y + 4, 12, _zone == 1 ? 0xffffffff : 0xffffffb0);
				}
				const Color arc = !Buses::is_on (p) ? 0x6a6a6aff : Buses::independent (p) ? 0xf2c31dff : md == Buses::PostPan ? 0x45c868ff : 0x3b9dffff;
				dial (cr, pre ? x : x + in - 18, y + 1, 18, v, 0, v, arc, held || _hover == Hit { SendKnob, i });
				++i;
			}
			/* a whole slot if there is room, and always half of one below */
			const int all = send_rows (_count);
			if (i < all) {
				const bool hv = _hover == Hit { SendEmpty, i };
				const double y = rw.sends + 21 * i;
				fill_rounded (cr, x, y, in - 21, 20, 4.5, hv ? 0x333333ff : 0x1c1c1cff);
				text (cr, mix || i ? "" : _("Sends"), x + (in - 21) / 2, y + 10, 11, hv ? 0xbbbbbbff : 0x5e5e5eff, Center, 300, in - 23);
				fill_rounded (cr, x + in - 18, y + 1, 18, 18, 9, 0x1c1c1cff);
			}
			fill_rounded (cr, x, rw.sends + 21 * all, in - 21, 9, 3, _hover == Hit { SendEmpty, all } ? 0x333333ff : 0x1c1c1cff);
		}

		if (!out) {
			draw_slot (cr, rw.output, in, io_label (b ? bus_label (r->session (), b->output_button.get_text ()) : "", false, midi), 0x323232ff, 0x393939ff, fg, _hover.part == Output);
		}
		if (std::shared_ptr<RouteGroup> g = r->route_group ()) {
			draw_slot (cr, rw.group, in, g->name (), 0x323232ff, 0x393939ff, fg, _hover.part == GroupSlot);
		} else {
			fill_rounded (cr, x, rw.group, in, 20, 4.5, _hover.part == GroupSlot ? 0x333333ff : 0x1c1c1cff);
			text (cr, mix ? "" : _("Group"), x + in / 2, rw.group + 10, 11, _hover.part == GroupSlot ? 0xbbbbbbff : 0x5e5e5eff, Center);
		}
	}

	if (seen (0, rw.fader)) {
		const bool on = has_automation (r) && !_master;
		draw_slot (cr, rw.mode, in, _master ? _("Read") : mode_name (r), on ? 0x007136ff : 0x323232ff, on ? 0 : 0x393939ff, on ? 0xffffffff : 0x41c96bff, _hover.part == Mode);
		if (mix) {
			icon (cr, _master ? "audio" : route_icon (r).c_str (), x + in / 2 - 11.5, rw.icon + 2.5, 23, t.icon, bg);
		}
		if (send_mode ()) {
			if (std::shared_ptr<AutomationControl> c = send_pan ()) {
				const double v = c->get_value ();
				const int    n = (int) rint ((v - .5) * 128);
				char         buf[8];
				snprintf (buf, sizeof (buf), n ? "%+d" : "", n);
				dial (cr, x + in / 2 - 16.5, rw.pan + 4.5, 33, v, std::min (.5, v), std::max (.5, v), 0xf2c31dff, _hover.part == Pan || _grab.part == Pan, buf);
			}
		} else if (!_master && r->pan_azimuth_control ()) {
			const double v = r->pan_azimuth_control ()->get_value ();
			const int    n = (int) rint ((v - .5) * 128);
			char         buf[8];
			snprintf (buf, sizeof (buf), n ? "%+d" : "", n);
			_pan.paint (cr, r, x + in / 2 - 16.5, rw.pan + 4.5, 33, _hover.part == Pan || _pan.grabbed (), buf);
		}

		if (mix && !out && rw.vca > 0) {
			const Vcas::One v = Vcas::of (r);
			if (v) {
				draw_slot (cr, rw.vca, in, v->name (), 0x323232ff, 0x393939ff, fg, _hover.part == VcaSlot);
			} else {
				fill_rounded (cr, x, rw.vca, in, 20, 4.5, _hover.part == VcaSlot ? 0x333333ff : 0x1c1c1cff);
			}
		}

		const double bw = (in - 3) / 2;
		fill_rounded (cr, x, rw.db + .5, bw, 20, 4, send_mode () && gain () ? 0x7d6a0cff : 0x141414ff);
		text (cr, gain () ? db_text (control_db (gain ())) : std::string (), x + bw / 2, rw.db + 10.5, 11.5, fg, Center, 300, bw, Tabular);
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
	if (mix && !_master && !out && rw.number > 0) {
		text (cr, string_compose ("%1", r->presentation_info ().order () + 1), nw / 2, rw.number + 8, 11, 0x9b9b9bff, Center, 300, 0, Tabular);
	}
	const bool tinted = !mix || StripParts::has (StripParts::Color);
	fill_rect (cr, 0, rw.name, nw, 26, tinted ? t.body : 0x323232ff);
	if (sel) {
		fill_rect (cr, 0, rw.name + 22, nw, 4, 0xffffff50);
	}
	text (cr, _master ? _("Master") : route_name (r), nw / 2, rw.name + 13, 12, fg, Center, 300, nw - 6);
}

/* ---- Trim ---- */

static std::string
trim_key (std::shared_ptr<Route> r)
{
	return string_compose ("logic %1", r->id ());
}

bool
relative_mode (std::shared_ptr<Route> r)
{
	return r->relative_control () && r->relative_control ()->automation_state () != Play && ARDOUR_UI::instance ()->gui_object_state->get_string (trim_key (r), X_("relative")) == "1";
}

AutoState
automation_mode (std::shared_ptr<Route> r)
{
	return relative_mode (r) ? r->relative_control ()->automation_state () : r->gain_control ()->automation_state ();
}

bool
trim_mode (std::shared_ptr<Route> r)
{
	const AutoState s = r->gain_control ()->automation_state ();
	return (s == Touch || s == Latch) && ARDOUR_UI::instance ()->gui_object_state->get_string (trim_key (r), X_("trim")) == "1";
}

/** While the fader is held the engine writes what there was plus what has been
 * moved: the mode of the engine is Touch */
void
Strip::start_trim ()
{
	std::shared_ptr<Route>       r = _route.lock ();
	std::shared_ptr<GainControl> g = gain ();
	if (!r || !g || !g->alist () || g->alist ()->empty () || !r->session ().transport_rolling ()) {
		return;
	}
	_trim_list.reset (new AutomationList (*g->alist ()));
	_trim_by    = 0;
	_trim_timer = Glib::signal_timeout ().connect ([this] () {
		run_trim ();
		return (bool) _trim_list;
	}, 15);
}

void
Strip::run_trim ()
{
	std::shared_ptr<Route>       r = _route.lock ();
	std::shared_ptr<GainControl> g = gain ();
	if (!r || !g || !_trim_list) {
		return;
	}
	if (!r->session ().transport_rolling ()) {
		stop_trim ();
		return;
	}
	const double was = _trim_list->eval (timepos_t (r->session ().transport_sample ()));
	const double db  = was > 0 ? std::min (6., accurate_coefficient_to_dB (was) + _trim_by) : -INFINITY;
	g->set_value (db <= -60 ? 0 : dB_to_coefficient (db), Controllable::NoGroup);
}

void
Strip::stop_trim ()
{
	_trim_timer.disconnect ();
	_trim_list.reset ();
}

} // namespace Logic
