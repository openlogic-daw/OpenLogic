/*
 * OpenLogic - the lane Automation/MIDI of the Piano Roll, and Collapse Mode
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>

#include <ydk/gdkkeysyms.h>

#include "pbd/memento_command.h"

#include "ardour/automation_control.h"
#include "ardour/automation_list.h"
#include "ardour/dB.h"
#include "ardour/location.h"
#include "ardour/midi_automation_list_binder.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/midi_source.h"
#include "ardour/midi_track.h"
#include "ardour/mute_control.h"
#include "ardour/gain_control.h"
#include "ardour/processor.h"
#include "ardour/session.h"
#include "ardour/tempo.h"
#include "ardour/value_as_string.h"

#include "editor.h"
#include "logic_editors.h"
#include "logic_menus.h"
#include "logic_notes.h"
#include "logic_panels.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

static const Color lane_yellow = 0xf7ea55ff, lane_green = 0x55f05aff, lane_orange = 0xf29a35ff, lane_blue = 0x58b7f5ff;

/** beats between two points that would be at the same place */
static const double apart = 1. / 1920;

std::vector<NoteGrid::LanePoint> NoteGrid::_point_clipboard;
double                           NoteGrid::_point_clipboard_at = 0;

/* ---- names ---- */

static std::string
controller_name (int cc)
{
	static const std::map<int, char const*> names = {
		{ 0, N_("Bank MSB") }, { 1, N_("Modulation") }, { 2, N_("Breath") }, { 4, N_("Foot Control") }, { 5, N_("Portamento Time") }, { 6, N_("Data MSB") }, { 7, N_("MIDI Volume") },
		{ 8, N_("Balance") }, { 10, N_("MIDI Pan") }, { 11, N_("Expression") }, { 12, N_("Effect #1 MSB") }, { 13, N_("Effect #2 MSB") },
		{ 16, N_("General #1") }, { 17, N_("General #2") }, { 18, N_("General #3") }, { 19, N_("General #4") }, { 32, N_("Bank LSB") }, { 38, N_("Data LSB") },
		{ 64, N_("Sustain") }, { 65, N_("Portamento") }, { 66, N_("Sostenuto") }, { 67, N_("Soft Pedal") }, { 68, N_("Legato") }, { 69, N_("Hold 2") }, { 70, N_("Sound Variation") },
		{ 71, N_("Timbre") }, { 72, N_("Release Time") }, { 73, N_("Attack Time") }, { 74, N_("Brightness") }, { 75, N_("Decay Time") }, { 76, N_("Vibrato Rate") }, { 77, N_("Vibrato Depth") },
		{ 78, N_("Vibrato Delay") }, { 80, N_("Decay") }, { 81, N_("HPF Frequency") }, { 82, N_("General #7") }, { 83, N_("General #8") }, { 84, N_("Portamento Control") },
		{ 88, N_("High Resolution Velocity Prefix") }, { 91, N_("Reverb") }, { 92, N_("Tremolo Depth") }, { 93, N_("Chorus Send Level") }, { 94, N_("Celeste [Detune] Depth") }, { 95, N_("Phaser Depth") },
		{ 96, N_("Data Increment") }, { 97, N_("Data Decrement") }, { 98, N_("Non-Reg. LSB") }, { 99, N_("Non-Reg. MSB") }, { 100, N_("Reg.Par. LSB") }, { 101, N_("Reg.Par. MSB") }
	};
	auto i = names.find (cc);
	if (i != names.end ()) {
		return _(i->second);
	}
	if (cc > 32 && cc < 64) {
		char b[16];
		snprintf (b, sizeof (b), "(#%02d LSB)", cc - 32);
		return b;
	}
	return string_compose (_("Ctrl %1"), cc);
}

/** "7 = MIDI Volume" */
static std::string
midi_name (int type, int id)
{
	switch (type) {
		case MidiCCAutomation: return string_compose ("%1 = %2", id, controller_name (id));
		case MidiVelocityAutomation: return _("Note Velocity");
		case MidiPitchBenderAutomation: return _("Pitch Bend");
		case MidiChannelPressureAutomation: return _("Aftertouch");
		case MidiPgmChangeAutomation: return _("Program Change");
		default: return _("Display Off");
	}
}

static Color
midi_color (int type, int id)
{
	if (type != MidiCCAutomation) {
		return lane_green;
	}
	return id == 7 ? lane_yellow : id == 64 ? lane_orange : id == 10 ? lane_green : lane_blue;
}

static double
beats_of (timepos_t const& t)
{
	return DoubleableBeats (t.beats ()).to_double ();
}

/* ---- what is shown ---- */

double
NoteGrid::lane_height () const
{
	return _lane ? limit (_lane_h, 84, std::max (84., design_height () - grid_y () - 40)) : 0;
}

int
NoteGrid::lane_channel () const
{
	return std::max (0, _lane_channel);
}

Evoral::Parameter
NoteGrid::lane_param () const
{
	return Evoral::Parameter ((Evoral::ParameterType) _lane_type, lane_channel (), _lane_id);
}

bool
NoteGrid::lane_velocity () const
{
	return !_on_track && _lane_type == MidiVelocityAutomation;
}

/** there are points to draw and to edit */
bool
NoteGrid::lane_has_points () const
{
	return _on_track ? _track_control.lock () != 0 : _lane_type && !lane_velocity () && model ();
}

std::shared_ptr<AutomationControl>
NoteGrid::lane_control (bool create) const
{
	if (_on_track) {
		return _track_control.lock ();
	}
	std::shared_ptr<MidiModel> m = model ();
	if (!m || !_lane_type || _lane_type == MidiVelocityAutomation || _lane_type == MidiPgmChangeAutomation) {
		return std::shared_ptr<AutomationControl> ();
	}
	return m->automation_control (lane_param (), create);
}

Color
NoteGrid::lane_color () const
{
	if (_on_track) {
		std::shared_ptr<AutomationControl> c = _track_control.lock ();
		return !c || c->parameter ().type () == GainAutomation ? lane_yellow : c->parameter ().type () == PanAzimuthAutomation ? lane_green : lane_blue;
	}
	return midi_color (_lane_type, _lane_id);
}

std::string
NoteGrid::lane_name () const
{
	if (_on_track) {
		return _track_control.lock () ? _track_name : _("Display Off");
	}
	const std::string n = midi_name (_lane_type, _lane_id);
	return _lane_type && _lane_channel >= 0 ? string_compose (_("Ch. %1: %2"), _lane_channel + 1, n) : n;
}

/** the notes of the channel of the lane */
bool
NoteGrid::in_lane (Note const& n) const
{
	return _lane_channel < 0 || n->channel () == _lane_channel;
}

/** 0 to 1, from the bottom of the lane */
double
NoteGrid::lane_place (double v) const
{
	if (_on_track) {
		std::shared_ptr<AutomationControl> c = _track_control.lock ();
		return c ? c->desc ().to_interface (v) : 0;
	}
	return limit (v / lane_top (), 0, 1);
}

double
NoteGrid::lane_value (double p) const
{
	p = limit (p, 0, 1);
	if (_on_track) {
		std::shared_ptr<AutomationControl> c = _track_control.lock ();
		return c ? c->desc ().from_interface (p) : 0;
	}
	return rint (p * lane_top ());
}

double
NoteGrid::lane_top () const
{
	return _lane_type == MidiPitchBenderAutomation ? 16383 : 127;
}

double
NoteGrid::lane_y (double place) const
{
	return bottom () + 5 + (1 - place) * (lane_height () - 19);
}

double
NoteGrid::lane_place_at (double y) const
{
	return limit (1 - (y - bottom () - 5) / (lane_height () - 19), 0, 1);
}

double
NoteGrid::velocity_y (int v) const
{
	return lane_y (v / 127.);
}

/** @p full: also with its unit */
std::string
NoteGrid::lane_text (double v, bool full) const
{
	if (!_on_track) {
		return string_compose ("%1", (int) rint (_lane_type == MidiPitchBenderAutomation ? v - 8192 : v));
	}
	std::shared_ptr<AutomationControl> c = _track_control.lock ();
	if (!c) {
		return "";
	}
	if (c->parameter ().type () == GainAutomation) {
		if (v <= 0) {
			return full ? "\u2212\u221e dB" : "\u2212\u221e";
		}
		char b[24];
		snprintf (b, sizeof (b), full ? "%+.1f dB" : "%+.1f", accurate_coefficient_to_dB (v));
		return b;
	}
	return value_as_string (c->desc (), v);
}

/* ---- reading ---- */

static std::vector<std::pair<double, double> >
read_list (std::shared_ptr<AutomationList> l, double origin)
{
	std::vector<std::pair<double, double> > v;
	if (l) {
		RWLock::ReaderLock lm (l->lock ());
		for (auto const* e : l->events ()) {
			v.push_back ({ beats_of (e->when) - origin, e->value });
		}
	}
	return v;
}

/** where the times of the points begin */
double
NoteGrid::lane_origin () const
{
	std::shared_ptr<MidiRegion> r = _region.lock ();
	return _on_track ? region_position () : r ? beats_of (r->start ()) : 0;
}

bool
NoteGrid::in_region (double b) const
{
	return b > -apart && b < region_length () + apart;
}

std::vector<NoteGrid::LanePoint>
NoteGrid::read_points () const
{
	std::vector<LanePoint>     v;
	std::shared_ptr<MidiModel> m = model ();
	if (!_on_track && _lane_type == MidiPgmChangeAutomation && m) {
		MidiModel::ReadLock lock (m->read_lock ());
		const double        o = lane_origin ();
		for (auto const& p : m->patch_changes ()) {
			const double b = DoubleableBeats (p->time ()).to_double () - o;
			if (p->channel () == lane_channel () && in_region (b)) {
				LanePoint k (b, p->program ());
				k.bank = p->bank ();
				v.push_back (k);
			}
		}
		return v;
	}
	if (std::shared_ptr<AutomationControl> c = lane_control ()) {
		for (auto const& p : read_list (c->alist (), lane_origin ())) {
			if (_on_track || in_region (p.first)) {
				v.push_back (LanePoint (p.first, p.second));
			}
		}
	}
	return v;
}

/** the parameters of the region that have something, by channel */
std::vector<Evoral::Parameter>
NoteGrid::used_midi () const
{
	std::vector<Evoral::Parameter> v;
	std::shared_ptr<MidiModel>     m = model ();
	if (!m) {
		return v;
	}
	std::set<int> velocity, program;
	for (auto const& n : notes ()) {
		velocity.insert (n->channel ());
	}
	const double o = beats_of (_region.lock ()->start ());
	{
		MidiModel::ReadLock lock (m->read_lock ());
		for (auto const& p : m->patch_changes ()) {
			if (in_region (DoubleableBeats (p->time ()).to_double () - o)) {
				program.insert (p->channel ());
			}
		}
		for (auto const& c : m->controls ()) {
			const int t = c.first.type ();
			if (t != MidiCCAutomation && t != MidiPitchBenderAutomation && t != MidiChannelPressureAutomation) {
				continue;
			}
			for (auto const& p : read_list (std::dynamic_pointer_cast<AutomationList> (c.second->list ()), o)) {
				if (in_region (p.first)) {
					v.push_back (c.first);
					break;
				}
			}
		}
	}
	for (int c : program) {
		v.push_back (Evoral::Parameter (MidiPgmChangeAutomation, c, 0));
	}
	for (int c : velocity) {
		v.push_back (Evoral::Parameter (MidiVelocityAutomation, c, 0));
	}
	return v;
}

/** volume, pan, mute and what the plug-ins have */
std::vector<NoteGrid::TrackParam>
NoteGrid::track_params () const
{
	std::vector<TrackParam>    v;
	std::shared_ptr<MidiTrack> t = _track.lock ();
	if (!t) {
		return v;
	}
	auto add = [&v] (std::string const& group, std::string const& name, std::shared_ptr<AutomationControl> c) {
		if (c && c->alist ()) {
			v.push_back ({ group, name, c });
		}
	};
	add ("", _("Volume"), t->gain_control ());
	add ("", _("Pan"), t->pan_azimuth_control ());
	add ("", _("Mute"), t->mute_control ());
	std::shared_ptr<Processor> p;
	for (uint32_t i = 0; (p = t->nth_plugin (i)); ++i) {
		if (!p->display_to_user ()) {
			continue;
		}
		const std::string g = string_compose ("%1 %2", i + 1, effect_name (p->display_name ()));
		for (auto const& w : p->what_can_be_automated ()) {
			add (g, p->describe_parameter (w), p->automation_control (w, true));
		}
	}
	return v;
}

/** keeps what the lane shows as it is in the project. It is not read at each
 * frame: a pitch bend that was played can have thousands of points */
size_t
NoteGrid::read_lane ()
{
	size_t h = 1;
	if (!_lane) {
		return h;
	}
	std::vector<LanePoint> now = read_points ();
	for (auto& p : now) {
		mix (h, p.at);
		mix (h, p.value);
		for (auto const& q : _points) {
			if (q.selected && q.value == p.value && fabs (q.at - p.at) < apart) {
				p.selected = true;
				break;
			}
		}
	}
	if (!lane_grabbed ()) {
		_points.swap (now);
	}
	_ghosts.clear ();
	if (!_on_track) {
		std::shared_ptr<MidiModel> m = model ();
		for (auto const& p : used_midi ()) {
			if (p.type () == MidiVelocityAutomation || p.type () == MidiPgmChangeAutomation || (_lane_type && p == lane_param ())) {
				continue;
			}
			Ghost g;
			g.color          = midi_color (p.type (), p.id ());
			g.stepped        = false;
			const double top = p.type () == MidiPitchBenderAutomation ? 16383 : 127;
			if (std::shared_ptr<AutomationControl> c = m->automation_control (p)) {
				g.stepped = c->alist ()->interpolation () == AutomationList::Discrete;
				for (auto const& k : read_list (c->alist (), lane_origin ())) {
					if (in_region (k.first)) {
						g.points.push_back ({ k.first, k.second / top });
						mix (h, k.first);
						mix (h, k.second);
					}
				}
			}
			_ghosts.push_back (g);
		}
	}
	mix (h, _on_track);
	mix (h, _lane_type * 1000 + _lane_id);
	mix (h, _lane_channel);
	mix (h, bypassed ());
	if (_on_track) {
		if (std::shared_ptr<AutomationControl> c = _track_control.lock ()) {
			mix (h, c->get_value ());
		}
	}
	return h;
}

void
NoteGrid::mix_state (size_t& h)
{
	refresh_rows ();
	mix (h, read_lane ());
}

/** the button of the bar */
void
NoteGrid::show_lane ()
{
	_grab = Nothing;
	_iy   = 0;
	reset_lane ();
	changed_options ();
}

/** another region: its first channel, and nothing selected */
void
NoteGrid::reset_lane ()
{
	_points.clear ();
	_ghosts.clear ();
	const std::vector<Note> all = notes ();
	if (!all.empty ()) {
		bool found = _lane_channel < 0;
		for (auto const& n : all) {
			found = found || n->channel () == _lane_channel;
		}
		if (!found) {
			_lane_channel = all.front ()->channel ();
		}
	}
	/* the parameters of another track are not those of this one */
	std::shared_ptr<MidiTrack> t = _track.lock ();
	if (t != _lane_track.lock () || !_track_control.lock ()) {
		_lane_track = t;
		_track_control.reset ();
		if (t && t->gain_control ()) {
			_track_control = std::shared_ptr<AutomationControl> (t->gain_control ());
			_track_name    = _("Volume");
		}
	}
	read_lane ();
}

/* ---- writing ---- */

/** the points of the lane go to the project: one step to undo */
void
NoteGrid::write_points (std::string const& name)
{
	std::shared_ptr<MidiModel> m = model ();
	if (!session () || (!_on_track && !m)) {
		return;
	}
	std::stable_sort (_points.begin (), _points.end (), [] (LanePoint const& a, LanePoint const& b) { return a.at < b.at; });
	const double o = lane_origin ();

	if (!_on_track && _lane_type == MidiPgmChangeAutomation) {
		std::vector<MidiModel::PatchChangePtr> old;
		{
			MidiModel::ReadLock lock (m->read_lock ());
			for (auto const& p : m->patch_changes ()) {
				if (p->channel () == lane_channel () && in_region (DoubleableBeats (p->time ()).to_double () - o)) {
					old.push_back (p);
				}
			}
		}
		MidiModel::PatchChangeDiffCommand* c = m->new_patch_change_diff_command (name);
		for (auto const& p : old) {
			c->remove (p);
		}
		for (auto const& p : _points) {
			c->add (MidiModel::PatchChangePtr (new Evoral::PatchChange<Beats> (source_beats (p.at), lane_channel (), (uint8_t) p.value, p.bank)));
		}
		m->apply_diff_command_as_commit (*session (), c);
		queue_draw ();
		return;
	}

	std::shared_ptr<AutomationControl> c = lane_control (true);
	std::shared_ptr<AutomationList>    l = c ? c->alist () : std::shared_ptr<AutomationList> ();
	if (!l) {
		return;
	}
	/* those of the source that are out of the region stay */
	std::vector<std::pair<double, double> > all;
	const bool                              empty = l->empty ();
	if (!_on_track) {
		for (auto const& p : read_list (l, o)) {
			if (!in_region (p.first)) {
				all.push_back (p);
			}
		}
	}
	for (auto const& p : _points) {
		all.push_back ({ p.at, p.value });
	}
	std::stable_sort (all.begin (), all.end (), [] (std::pair<double, double> const& a, std::pair<double, double> const& b) { return a.first < b.first; });

	XMLNode& before = l->get_state ();
	l->freeze ();
	l->clear ();
	int64_t last = -1;
	for (auto const& p : all) {
		/* two at the same place are a jump: the second one, a tick later */
		const int64_t t = std::max (last + 1, Beats::from_double (std::max (0., p.first + o)).to_ticks ());
		last            = t;
		const timepos_t w (Beats::ticks (t));
		l->fast_simple_add (l->time_domain () == AudioTime ? timepos_t (w.samples ()) : w, p.second);
	}
	l->thaw ();
	XMLNode& after = l->get_state ();

	_editor.begin_reversible_command (name);
	if (_on_track) {
		session ()->add_command (new MementoCommand<AutomationList> (*l.get (), &before, &after));
	} else {
		session ()->add_command (new MementoCommand<AutomationList> (new MidiAutomationListBinder (*_region.lock ()->midi_source (0), lane_param ()), &before, &after));
	}
	_editor.commit_reversible_command ();

	if (_on_track) {
		if (empty && c->automation_state () == Off) {
			c->set_automation_state (Play);
		}
	} else {
		if (bypassed ()) {
			l->set_automation_state (Off);
		}
		/* what is playing reads it again */
		std::shared_ptr<MidiSource> s = _region.lock ()->midi_source (0);
		Source::WriterLock          lm (s->mutex (), RWLock::TryLock);
		if (lm.locked ()) {
			s->invalidate (lm);
		}
	}
	session ()->set_dirty ();
	read_lane ();
	queue_draw ();
}

/** the points before the first one that is written: a pitch that was at rest, or
 * the volume that the track had */
void
NoteGrid::add_anchor ()
{
	if (!_points.empty ()) {
		return;
	}
	if (_on_track) {
		if (std::shared_ptr<AutomationControl> c = _track_control.lock ()) {
			_points.push_back (LanePoint (low (), c->get_value ()));
		}
	} else if (_lane_type == MidiPitchBenderAutomation) {
		_points.push_back (LanePoint (0, 8192));
	}
}

/* ---- bypass ---- */

static std::string
lane_id (std::shared_ptr<MidiRegion> r)
{
	return string_compose ("logic lane %1", r->midi_source (0)->id ());
}

bool
NoteGrid::bypassed () const
{
	if (_on_track) {
		std::shared_ptr<AutomationControl> c = _track_control.lock ();
		return c && c->alist () && !c->alist ()->empty () && c->automation_state () == Off;
	}
	std::shared_ptr<MidiRegion> r = _region.lock ();
	return r && ARDOUR_UI::instance ()->gui_object_state->get_string (lane_id (r), X_("bypass")) == "1";
}

/** all the automation of the region, or that of the track, as in Logic */
void
NoteGrid::toggle_bypass ()
{
	const bool off = !bypassed ();
	if (_on_track) {
		for (auto const& p : track_params ()) {
			if (!p.control->alist ()->empty ()) {
				p.control->set_automation_state (off ? Off : Play);
			}
		}
	} else if (std::shared_ptr<MidiRegion> r = _region.lock ()) {
		ARDOUR_UI::instance ()->gui_object_state->set_property (lane_id (r), X_("bypass"), std::string (off ? "1" : "0"));
		std::vector<std::shared_ptr<AutomationList> > lists;
		if (std::shared_ptr<MidiModel> m = model ()) {
			MidiModel::ReadLock lock (m->read_lock ());
			for (auto const& c : m->controls ()) {
				if (std::shared_ptr<AutomationList> l = std::dynamic_pointer_cast<AutomationList> (c.second->list ())) {
					lists.push_back (l);
				}
			}
		}
		/* out of the lock: the region takes it to know what it plays */
		for (auto const& l : lists) {
			l->set_automation_state (off ? Off : Play);
		}
	}
	if (session ()) {
		session ()->set_dirty ();
	}
	queue_draw ();
}

/* ---- painting ---- */

static void
paint_line (cairo_t* cr, std::vector<std::pair<double, double> > const& p, bool stepped)
{
	cairo_new_path (cr);
	for (size_t i = 0; i < p.size (); ++i) {
		if (i && stepped) {
			cairo_line_to (cr, p[i].first, p[i - 1].second);
		}
		cairo_line_to (cr, p[i].first, p[i].second);
	}
	cairo_stroke (cr);
}

void
NoteGrid::paint_points (cairo_t* cr, double w)
{
	const double x0 = grid_x (), y1 = bottom () + lane_height ();
	const bool   off = bypassed ();
	const Color  c   = off ? 0x8c8c8cff : lane_color ();
	std::shared_ptr<AutomationControl> ctl     = lane_control ();
	const bool                         stepped = _lane_type == MidiPgmChangeAutomation && !_on_track ? true : ctl && ctl->alist () && ctl->alist ()->interpolation () == AutomationList::Discrete;

	std::vector<LanePoint> const& p = _points;
	auto px = [&] (double at) { return x0 + at * _z - _sx; };
	if (p.empty ()) {
		if (_on_track && ctl) {
			/* what the track has, while nothing is written */
			const double y = lane_y (lane_place (ctl->get_value ()));
			fill_rect (cr, x0, y, w - x0, 1, (c & 0xffffff00) | 0x40);
			text (cr, lane_text (ctl->get_value (), true), std::max (x0, px (low ())) + 4, y - 8, 10, (c & 0xffffff00) | 0x50, Left, 600);
		}
		return;
	}
	const double end = _on_track ? w : std::min (w, px (region_length ()));

	if (_on_track) {
		cairo_new_path (cr);
		cairo_move_to (cr, px (p.front ().at), y1);
		for (size_t i = 0; i < p.size (); ++i) {
			if (i && stepped) {
				cairo_line_to (cr, px (p[i].at), lane_y (lane_place (p[i - 1].value)));
			}
			cairo_line_to (cr, px (p[i].at), lane_y (lane_place (p[i].value)));
		}
		cairo_line_to (cr, std::max (end, px (p.back ().at)), lane_y (lane_place (p.back ().value)));
		cairo_line_to (cr, std::max (end, px (p.back ().at)), y1);
		cairo_close_path (cr);
		set_color (cr, (c & 0xffffff00) | 0x1c);
		cairo_fill (cr);
	}

	double left, top, right, below;
	cairo_clip_extents (cr, &left, &top, &right, &below);
	for (size_t i = 0; i < p.size (); ++i) {
		/* the pieces beside a selected point are white too */
		const double x = px (p[i].at), y = lane_y (lane_place (p[i].value));
		if (i + 1 < p.size ()) {
			const double x2 = px (p[i + 1].at), y2 = lane_y (lane_place (p[i + 1].value));
			if (x2 < left - 4 || x > right + 4) {
				continue;
			}
			cairo_set_line_width (cr, 1.6);
			set_color (cr, p[i].selected || p[i + 1].selected ? 0xffffffff : c);
			paint_line (cr, { { x, y }, { x2, y2 } }, stepped);
		} else if (end > x) {
			fill_rect (cr, x, y - .5, end - x, 1, p[i].selected ? 0xffffffff : c);
		}
	}
	for (auto const& k : p) {
		const double x = px (k.at);
		if (x < left - 6 || x > right + 6) {
			continue;
		}
		cairo_new_path (cr);
		cairo_arc (cr, x, lane_y (lane_place (k.value)), k.selected ? 3.6 : 2.6, 0, 2 * M_PI);
		set_color (cr, k.selected ? 0xffffffff : c);
		cairo_fill (cr);
	}

	/* the values: at the ends and where the line turns. The others, if there is room */
	for (size_t i = 0; i < p.size (); ++i) {
		const double x = px (p[i].at), v = p[i].value;
		if (x < left - 70 || x > right + 10) {
			continue;
		}
		const bool first = i == 0, last = i + 1 == p.size ();
		const bool up_in = !first && p[i - 1].value < v, up_out = !last && p[i + 1].value > v;
		const bool turns = first || last || (p[i - 1].value - v) * (v - p[i + 1].value) < 0;
		if (!turns && px (p[i + 1].at) - x < 46) {
			continue;
		}
		const double y   = lane_y (lane_place (v));
		bool         low = !up_in && (!first || up_out) && (!last || !first);
		low              = y < bottom () + 16 || (low && y < y1 - 22);
		text (cr, lane_text (v, !low), x + 2, y + (low ? 9 : -8), 10, p[i].selected ? 0xffffffff : c, Left, 600);
	}
}

void
NoteGrid::paint_lane (cairo_t* cr, double w)
{
	const double x0 = grid_x (), y0 = bottom (), h = lane_height (), len = region_length (), y1 = y0 + h;
	double       left, top, right, below;
	cairo_clip_extents (cr, &left, &top, &right, &below);
	if (left < x0) {
		paint_lane_panel (cr);
	}
	cairo_save (cr);
	cairo_rectangle (cr, x0, y0, w - x0, h);
	cairo_clip (cr);
	fill_rect (cr, x0, y0, w - x0, h, 0x1e1e1eff);
	const int bpb = beats_per_bar (), offset = (int) rint (region_position ());
	for (int i = std::max (-offset * 4, (int) floor (_sx / _z * 4)); i * _z / 4 - _sx < w - x0; ++i) {
		const bool   beat = i % 4 == 0, bar = beat && (i / 4 + offset) % bpb == 0;
		const double x = x0 + i * _z / 4 - _sx;
		if ((beat || _z >= 40) && x >= left - 1 && x <= right) {
			fill_rect (cr, x, y0, 1, h, bar ? 0xffffff30 : beat ? 0xffffff17 : 0xffffff0b);
		}
	}

	const bool off = bypassed ();
	const std::vector<Note> all = notes ();
	if (!lane_velocity () && !_on_track && !all.empty ()) {
		/* the notes, very thin, to know where they are */
		int lo = 127, hi = 0;
		for (auto const& n : all) {
			lo = std::min<int> (lo, n->note ());
			hi = std::max<int> (hi, n->note ());
		}
		const double rows = std::max (12.5, hi - lo + 5.5), row = h / rows, mid = (lo + hi) / 2.;
		const Color  c    = (colors ().body & 0xffffff00) | 0x90;
		for (auto const& n : all) {
			const double a = at (n), b = std::min (a + length_of (n), len);
			fill_rect (cr, x0 + a * _z - _sx, y0 + h / 2 + (mid - n->note ()) * row, std::max (1., (b - a) * _z), 1, c);
		}
	}
	for (auto const& g : _ghosts) {
		std::vector<std::pair<double, double> > v;
		for (auto const& p : g.points) {
			v.push_back ({ x0 + p.first * _z - _sx, lane_y (p.second) });
		}
		if (!v.empty ()) {
			v.push_back ({ x0 + len * _z - _sx, v.back ().second });
			cairo_set_line_width (cr, 1);
			set_color (cr, ((off ? 0x8c8c8cff : g.color) & 0xffffff00) | 0x38);
			paint_line (cr, v, g.stepped);
		}
	}

	if (lane_velocity ()) {
		for (int pass = 0; pass < 2; ++pass) {
			for (auto const& n : all) {
				const bool sel = _selected.count (n);
				if (sel != (pass == 1) || !in_lane (n)) {
					continue;
				}
				const double a = at (n), x = x0 + a * _z - _sx, y = velocity_y (shown_velocity (n));
				const double e = x0 + std::min (a + length_of (n), len) * _z - _sx;
				if (x > right + 6 || e < left - 6) {
					continue;
				}
				const Color c = sel ? 0xffffffff : lane_green;
				fill_rect (cr, x, y - .5, std::max (3., e - x), 1, c);
				cairo_new_path (cr);
				cairo_arc (cr, x, y, sel ? 3.6 : 2.6, 0, 2 * M_PI);
				set_color (cr, c);
				cairo_fill (cr);
			}
		}
		if (_grab == VelocityLine) {
			set_color (cr, (lane_green & 0xffffff00) | 0x90);
			cairo_set_line_width (cr, 1);
			paint_line (cr, { { _gx, _gy }, { _x, limit (_y, y0 + 5, y1 - 14) } }, false);
		}
	} else if (lane_has_points ()) {
		paint_points (cr, w);
	}

	if (_grab == LaneRubber && _moved) {
		const double a = std::min (_gx, _x), b = std::max (_gx, _x);
		fill_rect (cr, a, y0 + 1, b - a, h - 2, 0x2f62b459);
		set_color (cr, 0x2f7fd0ff);
		cairo_set_line_width (cr, 1);
		cairo_rectangle (cr, a + .5, y0 + 1.5, b - a, h - 3);
		cairo_stroke (cr);
	}
	if (len > 0) {
		const double end = x0 + len * _z - _sx;
		if (end < w && !_on_track) {
			fill_rect (cr, std::max (x0, end), y0, w - std::max (x0, end), h, 0x00000048);
		}
		if (_sx < 0 && !_on_track) {
			fill_rect (cr, x0, y0, -_sx, h, 0x00000048);
		}
	}
	if (_tag_line >= 0 && lane_grabbed ()) {
		fill_rect (cr, _tag_line, y0, 1, h, 0xffffff90);
	}
	if (session ()) {
		const Color c = session ()->actively_recording () ? 0xff4545ff : session ()->soloing () ? 0xe2b322ff : 0xe8e8e8ff;
		fill_rect (cr, playhead_x (), y0, 1, h, c);
	}
	fill_rect (cr, x0, y0, w - x0, 1, 0x000000ff);
	if (ins_w <= 0) {
		/* without the inspector, the menu is over the lane */
		text (cr, lane_name (), x0 + 8, y0 + 12, 11, lane_color (), Left, 500);
	}
	cairo_restore (cr);
}

/** switch, Region or Track, the next one, the parameter and its value */
void
NoteGrid::paint_lane_panel (cairo_t* cr)
{
	const double w = grid_x (), y = bottom (), h = lane_height ();
	cairo_save (cr);
	cairo_rectangle (cr, 0, y, w, h);
	cairo_clip (cr);
	fill_rect (cr, 0, y, w, h, 0x222222ff);
	fill_rect (cr, 0, y, w, 1, 0x000000ff);
	fill_rect (cr, w - 1, y, 1, h, 0x111111ff);
	if (ins_w <= 0) {
		cairo_restore (cr);
		return;
	}
	const bool on = !bypassed ();
	const int  hot = lane_part (_x, _y);
	text (cr, _("Automation/MIDI"), 11, y + 16, 11, fg_dim);
	const Color c_blue = 0x0a7affff;
	fill_rounded (cr, 8, y + 26, 28, 20, 5, on ? c_blue : hot == PartPower ? 0x454545ff : 0x363636ff);
	icon (cr, "encendido", 15.5, y + 29.5, 13, on ? 0xffffffff : 0xbbbbbbff);
	fill_rounded (cr, 41, y + 26, w - 82, 20, 5, on ? c_blue : hot == PartMode ? 0x454545ff : 0x363636ff);
	text (cr, _on_track ? _("Track") : _("Region"), 41 + (w - 82) / 2, y + 36.5, 12, 0xffffffff, Center, 500);
	fill_rounded (cr, w - 36, y + 26, 28, 20, 5, hot == PartNext ? 0x454545ff : 0x363636ff);
	/* an arrow that turns to the right */
	set_color (cr, 0xddddddff);
	cairo_set_line_width (cr, 1.3);
	cairo_new_path (cr);
	cairo_move_to (cr, w - 27, y + 41);
	cairo_curve_to (cr, w - 27, y + 35, w - 25, y + 34.5, w - 18, y + 34.5);
	cairo_move_to (cr, w - 21, y + 31);
	cairo_line_to (cr, w - 17.5, y + 34.5);
	cairo_line_to (cr, w - 21, y + 38);
	cairo_stroke (cr);

	fill_rounded (cr, 8, y + 58, w - 16, 20, 5, hot == PartParam ? 0x404040ff : 0x333333ff);
	text (cr, lane_name (), 8 + (w - 32) / 2, y + 68.5, 12, lane_color (), Center, 500, w - 50);
	icon (cr, "sube_baja", w - 26, y + 62, 12, 0xbbbbbbff);

	if (_on_track && h > 104) {
		if (std::shared_ptr<AutomationControl> c = _track_control.lock ()) {
			const double v = c->get_value (), p = c->desc ().to_interface (v), sw = w - 82;
			fill_rounded (cr, 8, y + 92, sw, 4, 2, 0x444444ff);
			fill_rounded (cr, 8, y + 92, std::max (4., sw * p), 4, 2, 0x3b7cf5ff);
			fill_rounded (cr, 8 + p * (sw - 19), y + 87, 19, 14, 7, 0xf1f1f1ff);
			fill_rounded (cr, w - 66, y + 84, 58, 20, 5, 0x161616ff);
			text (cr, lane_text (v, true), w - 37, y + 94.5, 11.5, lane_color (), Center, 400, 54, Tabular);
		}
	}
	cairo_restore (cr);
}

/** what there is below the pointer in the panel of the lane */
int
NoteGrid::lane_part (double x, double y) const
{
	const double w = grid_x (), t = y - bottom ();
	if (!_lane || x < 0 || x >= w || t < 0 || ins_w <= 0) {
		return PartNone;
	}
	if (t >= 24 && t < 48) {
		return x < 39 ? PartPower : x < w - 39 ? PartMode : PartNext;
	}
	return t >= 56 && t < 80 ? PartParam : _on_track && t >= 82 && t < 106 && lane_height () > 104 && x < w - 70 ? PartValue : PartNone;
}

/* ---- the menu ---- */

static void
heading (Gtk::Menu& m, std::string const& label)
{
	item (m, label, [] () {}, false);
	g_object_set_data (G_OBJECT (m.items ().back ().gobj ()), "logic-heading", (gpointer) 1);
}

void
NoteGrid::show_midi_param (int type, int id, int channel)
{
	_on_track     = false;
	_lane_type    = type;
	_lane_id      = id;
	_lane_channel = channel;
	_points.clear ();
	read_lane ();
	queue_draw ();
}

void
NoteGrid::show_track_param (std::string const& name, std::shared_ptr<AutomationControl> c)
{
	_on_track      = true;
	_track_control = c;
	_track_name    = name;
	_points.clear ();
	read_lane ();
	queue_draw ();
}

void
NoteGrid::lane_menu ()
{
	Gtk::Menu*                           m    = fresh (_menu);
	const std::vector<Evoral::Parameter> used = used_midi ();
	const bool                           midi = !_on_track;
	bool                                 found = !midi || !_lane_type;
	for (auto const& p : used) {
		found = found || p == lane_param ();
	}
	if (!found) {
		/* what is shown has nothing yet, so it is not in the last part */
		check_item (*m, midi_name (_lane_type, _lane_id), true, [] () {});
		separator (*m);
	} else if (_on_track && _track_control.lock ()) {
		check_item (*m, _track_name, true, [] () {});
		separator (*m);
	}
	check_item (*m, _("Display Off"), midi ? !_lane_type : !_track_control.lock (), [this] () { show_midi_param (0, 0, _lane_channel); });
	check_item (*m, _("Bypass"), bypassed (), [this] () { toggle_bypass (); });
	separator (*m);

	heading (*m, _("Automation"));
	Gtk::Menu*  main = 0;
	std::vector<std::pair<std::string, std::vector<TrackParam> > > plugins;
	for (auto const& p : track_params ()) {
		if (p.group.empty ()) {
			std::weak_ptr<AutomationControl> c (p.control);
			const std::string                n    = p.name;
			auto                             show = [this, n, c] () {
				if (std::shared_ptr<AutomationControl> k = c.lock ()) {
					show_track_param (n, k);
				}
			};
			if (!main) {
				item (*m, n, show);
				main = submenu (*m, _("Main"));
			}
			item (*main, n, show);
		} else {
			if (plugins.empty () || plugins.back ().first != p.group) {
				plugins.push_back ({ p.group, std::vector<TrackParam> () });
			}
			plugins.back ().second.push_back (p);
		}
	}
	for (auto const& g : plugins) {
		Gtk::Menu*   all  = submenu (*m, g.first);
		Gtk::Menu*   to   = all;
		const size_t many = 40, n = g.second.size ();
		for (size_t i = 0; i < n; ++i) {
			if (n > many && i % many == 0) {
				/* a synthesizer can have thousands */
				to = submenu (*all, string_compose ("%1 \u2013 %2", i + 1, std::min (n, i + many)));
			}
			std::weak_ptr<AutomationControl> c (g.second[i].control);
			const std::string                name = g.second[i].name;
			item (*to, name, [this, name, c] () {
				if (std::shared_ptr<AutomationControl> k = c.lock ()) {
					show_track_param (name, k);
				}
			});
		}
	}
	separator (*m);

	heading (*m, _("MIDI"));
	Gtk::Menu* ch = submenu (*m, _("MIDI Channel"));
	for (int i = -1; i < 16; ++i) {
		check_item (*ch, i < 0 ? std::string (_("Any")) : string_compose ("%1", i + 1), _lane_channel == i, [this, i] () { show_midi_param (_on_track ? (int) MidiVelocityAutomation : _lane_type, _on_track ? 0 : _lane_id, i); });
	}
	auto add = [this] (Gtk::Menu& to, std::string const& name, int type, int id) {
		item (to, name, [this, type, id] () { show_midi_param (type, id, _lane_channel); });
	};
	for (int cc : { 7, 10, 1, 11, 64 }) {
		add (*m, controller_name (cc), MidiCCAutomation, cc);
	}
	for (int from : { 0, 64 }) {
		Gtk::Menu* s = submenu (*m, from ? _("MIDI Control 64-127") : _("MIDI Control 0-63"));
		/* from 120 on they are orders for the instrument, not controllers */
		for (int cc = from; cc < std::min (120, from + 64); ++cc) {
			add (*s, midi_name (MidiCCAutomation, cc), MidiCCAutomation, cc);
		}
	}
	add (*m, _("Note Velocity"), MidiVelocityAutomation, 0);
	add (*m, _("Pitch Bend"), MidiPitchBenderAutomation, 0);
	add (*m, _("Aftertouch"), MidiChannelPressureAutomation, 0);
	add (*m, _("Program Change"), MidiPgmChangeAutomation, 0);

	if (!used.empty ()) {
		separator (*m);
		heading (*m, _("Used"));
		for (auto const& p : used) {
			const int t = p.type (), id = p.id (), c = p.channel ();
			check_item (*m, string_compose (_("Ch. %1: %2"), c + 1, midi_name (t, id)), midi && _lane_type && p == lane_param (), [this, t, id, c] () { show_midi_param (t, id, c); });
		}
	}
	popup_below (*m, *this, ins_w > 0 ? 8 : grid_x (), bottom () + (ins_w > 0 ? 78 : 22));
}

/** the button with the arrow: the next one that has something */
void
NoteGrid::next_param ()
{
	if (_on_track) {
		std::vector<TrackParam> v;
		size_t                  now = 0;
		for (auto const& p : track_params ()) {
			if (!p.control->alist ()->empty ()) {
				now = p.control == _track_control.lock () ? v.size () + 1 : now;
				v.push_back (p);
			}
		}
		if (!v.empty ()) {
			show_track_param (v[now % v.size ()].name, v[now % v.size ()].control);
		}
		return;
	}
	const std::vector<Evoral::Parameter> v = used_midi ();
	if (v.empty ()) {
		return;
	}
	size_t now = 0;
	for (size_t i = 0; i < v.size (); ++i) {
		if (_lane_type && v[i] == lane_param ()) {
			now = i + 1;
		}
	}
	Evoral::Parameter const& p = v[now % v.size ()];
	show_midi_param (p.type (), p.id (), p.channel ());
}

/* ---- mouse ---- */

bool
NoteGrid::lane_grabbed () const
{
	return _grab == LanePoints || _grab == LanePencil || _grab == LaneErase || _grab == LaneRubber || _grab == VelocityLane || _grab == VelocityLine;
}

int
NoteGrid::shown_velocity (Note const& n) const
{
	if (_grab == VelocitySlider || _grab == VelocityTool || _grab == VelocityLane || _grab == VelocityLine) {
		for (auto const& p : _velocities) {
			if (p.first == n) {
				return (int) limit (p.second + (_grab == VelocityLine ? 0 : _dn), 1, 127);
			}
		}
	}
	return n->velocity ();
}

/** its head, or the line at its right */
NoteGrid::Note
NoteGrid::velocity_at (double x, double y) const
{
	Note   found;
	double best = 7;
	for (auto const& n : notes ()) {
		if (!in_lane (n)) {
			continue;
		}
		const double nx = grid_x () + at (n) * _z - _sx, dy = fabs (velocity_y (n->velocity ()) - y);
		const double d  = x < nx ? hypot (nx - x, dy) : x <= nx + length_of (n) * _z ? dy + std::min (2., (x - nx) / 40) : 99;
		if (d < best || (d == best && _selected.count (n))) {
			best  = d;
			found = n;
		}
	}
	return found;
}

int
NoteGrid::point_at (double x, double y) const
{
	int    found = -1;
	double best  = 7;
	for (size_t i = 0; i < _points.size (); ++i) {
		const double d = hypot (grid_x () + _points[i].at * _z - _sx - x, lane_y (lane_place (_points[i].value)) - y);
		if (d < best) {
			best  = d;
			found = i;
		}
	}
	return found;
}

/** the piece of the line below the pointer: the index of its first point */
int
NoteGrid::segment_at (double x, double y) const
{
	const double b = beat_at (x);
	for (size_t i = 0; i < _points.size (); ++i) {
		const bool last = i + 1 == _points.size ();
		if (b < _points[i].at || (!last && b >= _points[i + 1].at) || (last && !_on_track && !in_region (b))) {
			continue;
		}
		return fabs (lane_y (line_place (b)) - y) < 5 ? (int) i : -1;
	}
	return -1;
}

/** height of the line at @p b */
double
NoteGrid::line_place (double b) const
{
	double p = 0;
	for (size_t i = 0; i < _points.size () && _points[i].at <= b; ++i) {
		p = lane_place (_points[i].value);
		if (i + 1 < _points.size () && _points[i + 1].at > b) {
			p += (lane_place (_points[i + 1].value) - p) * (b - _points[i].at) / (_points[i + 1].at - _points[i].at);
		}
	}
	return p;
}

/** what says the tag over the lane: a place, a value and, for a velocity, its note */
void
NoteGrid::tag_lane (double b, std::string const& value, Note const& n)
{
	_lane_tag.clear ();
	const double p = region_position ();
	auto         place = [] (double q) { return timepos_t (Beats::from_double (std::max (0., q))); };
	_lane_tag.push_back ({ _("Position:"), position_text (place (p + b), false), "", false });
	if (n) {
		_lane_tag.push_back ({ _("Length:"), position_text (place (p + b + length_of (n)), true, place (p + b)), "", false });
		_lane_tag.push_back ({ _("Pitch:"), note_name (n->note ()), "", false });
	}
	std::string name = lane_velocity () ? _("Velocity") : _on_track ? _track_name : _lane_type == MidiCCAutomation ? _lane_id == 7 ? _("Volume") : controller_name (_lane_id) : midi_name (_lane_type, _lane_id);
	_lane_tag.push_back ({ name + ":", value, "", true });
	_tag_line = grid_x () + b * _z - _sx;
}

void
NoteGrid::paint_lane_tag (cairo_t* cr, double w)
{
	if (_lane_tag.empty () || !lane_grabbed () || _tag_line < 0) {
		return;
	}
	double names = 0, values = 0;
	for (auto const& r : _lane_tag) {
		names  = std::max (names, text_width (r.name, 12));
		values = std::max (values, text_width (r.value, 12, 300, Tabular));
	}
	const double tw = names + values + 28, th = 12 + 16 * _lane_tag.size (), tip = limit (_tag_line, 12, w - 16);
	const double x = limit (tip - tw / 2, 4, w - tw - 4), y = std::max (4., bottom () - th - 9);
	fill_rounded (cr, x - 1, y + 2, tw + 2, th + 2, 6, 0x00000060);
	fill_rounded (cr, x, y, tw, th, 5, 0x5a5a5aff);
	cairo_new_path (cr);
	cairo_move_to (cr, tip - 7, y + th);
	cairo_line_to (cr, tip, y + th + 6);
	cairo_line_to (cr, tip + 7, y + th);
	cairo_close_path (cr);
	set_color (cr, 0x5a5a5aff);
	cairo_fill (cr);
	fill_rounded (cr, x + 1, y + 1, tw - 2, th - 2, 4, 0x141414f5);
	for (size_t i = 0; i < _lane_tag.size (); ++i) {
		const double yy = y + 14 + i * 16;
		text (cr, _lane_tag[i].name, x + 10 + names, yy, 12, 0x9c9c9cff, Right);
		text (cr, _lane_tag[i].value, x + 18 + names, yy, 12, _lane_tag[i].changed ? 0xffffffff : 0xebe3a0ff, Left, 300, 0, Tabular);
	}
}

/** @return where a point can go in time */
double
NoteGrid::lane_beat (double b) const
{
	return _on_track ? std::max (low (), b) : limit (b, 0, region_length ());
}

void
NoteGrid::press_lane (GdkEventButton* ev, double x, double y)
{
	_tag_line = -1;
	_lane_tag.clear ();
	if (x < grid_x ()) {
		if (ev->button != 1) {
			return;
		}
		switch (lane_part (x, y)) {
			case PartPower:
				toggle_bypass ();
				break;
			case PartMode:
				_on_track = !_on_track;
				_points.clear ();
				read_lane ();
				break;
			case PartNext:
				next_param ();
				break;
			case PartParam:
				lane_menu ();
				break;
			case PartValue:
				_grab = LaneValue;
				drag_lane ();
				break;
			default:
				break;
		}
		queue_draw ();
		return;
	}
	if (ins_w <= 0 && y < bottom () + 22 && x < grid_x () + 16 + text_width (lane_name (), 11, 500)) {
		lane_menu ();
		return;
	}
	if (ev->button == 3) {
		lane_context (ev->time);
		return;
	}
	if (ev->button != 1) {
		return;
	}
	const Tool tool   = ev->state & GDK_CONTROL_MASK ? Pencil : _tool;
	const bool twice  = ev->type == GDK_2BUTTON_PRESS, shift = ev->state & GDK_SHIFT_MASK;

	if (lane_velocity ()) {
		if (tool == Pencil) {
			/* a line: the notes below it take its height */
			_velocities.clear ();
			_grab = VelocityLine;
			drag_lane ();
			return;
		}
		if (Note n = tool == AutomationSelect ? Note () : velocity_at (x, y)) {
			if (shift) {
				if (!_selected.erase (n)) {
					_selected.insert (n);
				}
				Changed ();
				queue_draw ();
				return;
			}
			if (!_selected.count (n)) {
				_selected.clear ();
				_selected.insert (n);
				Changed ();
			}
			_velocities.clear ();
			for (auto const& s : selected ()) {
				_velocities.push_back ({ s, s->velocity () });
			}
			_held = n;
			_grab = VelocityLane;
			tag_lane (at (n), string_compose ("%1", (int) n->velocity ()), n);
			audition (n->note (), n->velocity ());
			queue_draw ();
			return;
		}
	} else if (!lane_has_points ()) {
		return;
	}

	const int i = lane_velocity () ? -1 : point_at (x, y);
	if (!lane_velocity () && tool == Eraser) {
		_grab = LaneErase;
		drag_lane ();
		return;
	}
	if (!lane_velocity () && tool == Pencil) {
		_before_points = _points;
		add_anchor ();
		_stroke.clear ();
		_grab = LanePencil;
		drag_lane ();
		return;
	}
	if (!lane_velocity () && tool != AutomationSelect) {
		if (twice) {
			if (i >= 0) {
				_points.erase (_points.begin () + i);
				write_points (_("delete automation"));
			} else if (_on_track || in_region (beat_at (x))) {
				add_anchor ();
				for (auto& p : _points) {
					p.selected = false;
				}
				LanePoint p (lane_beat (beat_at (x)), lane_value (lane_place_at (y)));
				p.selected = true;
				_points.push_back (p);
				write_points (_("add automation"));
			}
			return;
		}
		int first = i, last = i;
		if (i < 0) {
			first = segment_at (x, y);
			last  = first < 0 ? -1 : std::min (first + 1, (int) _points.size () - 1);
		}
		if (first >= 0) {
			if (shift) {
				for (int k = first; k <= last; ++k) {
					_points[k].selected = i < 0 || !_points[k].selected;
				}
				queue_draw ();
				return;
			}
			_loose = !_points[first].selected || !_points[last].selected;
			if (_loose) {
				for (int k = 0; k < (int) _points.size (); ++k) {
					_points[k].selected = k >= first && k <= last;
				}
			}
			_before_points = _points;
			_held_point    = i;
			_grab          = LanePoints;
			const double b = i < 0 ? beat_at (x) : _points[i].at;
			tag_lane (b, lane_text (i < 0 ? lane_value (line_place (b)) : _points[i].value, true));
			queue_draw ();
			return;
		}
	}
	/* all that there is between two moments */
	_grab = LaneRubber;
	if (!shift) {
		_selected.clear ();
		for (auto& p : _points) {
			p.selected = false;
		}
	}
	_before        = _selected;
	_before_points = _points;
	Changed ();
	queue_draw ();
}

/** a drawn line, with only the points that it needs */
static void
simplify (std::vector<std::pair<double, double> > const& v, size_t a, size_t b, double most, std::vector<size_t>& keep)
{
	double away = 0;
	size_t at  = 0;
	const double dx = v[b].first - v[a].first, dy = v[b].second - v[a].second, l = hypot (dx, dy);
	for (size_t i = a + 1; i < b; ++i) {
		const double d = l > 0 ? fabs (dy * (v[i].first - v[a].first) - dx * (v[i].second - v[a].second)) / l : hypot (v[i].first - v[a].first, v[i].second - v[a].second);
		if (d > away) {
			away = d;
			at  = i;
		}
	}
	if (away > most) {
		simplify (v, a, at, most, keep);
		keep.push_back (at);
		simplify (v, at, b, most, keep);
	}
}

void
NoteGrid::drag_lane ()
{
	switch (_grab) {
		case LaneEdge:
			_moved  = true;
			_lane_h = design_height () - _y;
			clamp ();
			break;
		case LaneValue:
			if (std::shared_ptr<AutomationControl> c = _track_control.lock ()) {
				c->set_value (c->desc ().from_interface (limit ((_x - 17.5) / (grid_x () - 101), 0, 1)), Controllable::NoGroup);
			}
			break;
		case VelocityLane:
			_moved = true;
			_dn    = (int) rint ((_gy - _y) * 127 / (lane_height () - 19));
			if (_held) {
				tag_lane (at (_held), string_compose ("%1", (int) limit (_held->velocity () + _dn, 1, 127)), _held);
			}
			break;
		case VelocityLine: {
			_moved = true;
			_velocities.clear ();
			_selected.clear ();
			const double a = std::min (_gx, _x) - 4, b = std::max (_gx, _x) + 4, p0 = lane_place_at (_gy), p1 = lane_place_at (_y);
			for (auto const& n : notes ()) {
				const double nx = grid_x () + at (n) * _z - _sx;
				if (in_lane (n) && nx >= a && nx <= b) {
					const double k = fabs (_x - _gx) < 1 ? 1 : limit ((nx - _gx) / (_x - _gx), 0, 1);
					_velocities.push_back ({ n, (int) limit (rint ((p0 + (p1 - p0) * k) * 127), 1, 127) });
					_selected.insert (n);
				}
			}
			Changed ();
			tag_lane (beat_at (_x), string_compose ("%1", (int) limit (rint (p1 * 127), 1, 127)));
			break;
		}
		case LaneRubber: {
			_moved         = true;
			const double a = beat_at (std::min (_gx, _x)), b = beat_at (std::max (_gx, _x));
			if (lane_velocity ()) {
				_selected = _before;
				for (auto const& n : notes ()) {
					if (in_lane (n) && at (n) >= a && at (n) <= b) {
						_selected.insert (n);
					}
				}
			} else {
				_points = _before_points;
				for (auto& p : _points) {
					p.selected = p.selected || (p.at >= a && p.at <= b);
				}
			}
			break;
		}
		case LaneErase: {
			const int i = point_at (_x, _y);
			if (i >= 0) {
				_points.erase (_points.begin () + i);
				_moved = true;
			}
			break;
		}
		case LanePencil: {
			_moved = true;
			_stroke.push_back ({ beat_at (_x), lane_place_at (_y) });
			/* going back rubs out what was drawn */
			const bool   right = _stroke.back ().first >= _stroke.front ().first;
			const double tip   = _stroke.back ().first;
			std::vector<std::pair<double, double> > s;
			for (size_t i = 0; i + 1 < _stroke.size (); ++i) {
				if (i == 0 || (right ? _stroke[i].first < tip && _stroke[i].first > s.back ().first : _stroke[i].first > tip && _stroke[i].first < s.back ().first)) {
					s.push_back (_stroke[i]);
				}
			}
			if (s.empty () || fabs (s.back ().first - tip) * _z >= 1) {
				s.push_back (_stroke.back ());
			} else {
				s.back () = _stroke.back ();
			}
			_stroke = s;
			std::vector<std::pair<double, double> > px;
			for (auto const& k : s) {
				px.push_back ({ k.first * _z, k.second * (lane_height () - 19) });
			}
			std::vector<size_t> keep (1, 0);
			if (px.size () > 1) {
				simplify (px, 0, px.size () - 1, 1.5, keep);
				keep.push_back (px.size () - 1);
			}
			const double from = std::min (s.front ().first, tip), to = std::max (s.front ().first, tip), close = 3 / _z;
			_points = _before_points;
			add_anchor ();
			_points.erase (std::remove_if (_points.begin (), _points.end (), [&] (LanePoint const& p) { return p.at > from - close && p.at < to + close; }), _points.end ());
			for (size_t i : keep) {
				_points.push_back (LanePoint (lane_beat (s[i].first), lane_value (s[i].second)));
			}
			std::stable_sort (_points.begin (), _points.end (), [] (LanePoint const& a, LanePoint const& b) { return a.at < b.at; });
			tag_lane (lane_beat (tip), lane_text (lane_value (s.back ().second), true));
			break;
		}
		case LanePoints: {
			_moved  = true;
			_points = _before_points;
			int    some = 0;
			double back = -1e9, on = 1e9;
			for (size_t i = 0; i < _points.size (); ++i) {
				if (!_points[i].selected) {
					continue;
				}
				++some;
				/* none jumps over one that stays */
				if (i == 0 || !_points[i - 1].selected) {
					back = std::max (back, (i ? _points[i - 1].at : _on_track ? low () : 0) - _points[i].at);
				}
				if (i + 1 == _points.size () || !_points[i + 1].selected) {
					on = std::min (on, (i + 1 < _points.size () ? _points[i + 1].at : _on_track ? high () : region_length ()) - _points[i].at);
				}
			}
			const double dy = (_gy - _y) / (lane_height () - 19);
			const bool   gain = _on_track && _track_control.lock () && _track_control.lock ()->parameter ().type () == GainAutomation;
			std::string  said;
			if (_held_point >= 0) {
				/* a point: also in time. The others go with it, each one in proportion */
				LanePoint const h  = _before_points[_held_point];
				const double    db = back <= on ? limit ((_x - _gx) / _z, back, on) : 0, v = lane_value (lane_place (h.value) + dy);
				const bool      scaled = !_on_track && _lane_type != MidiPitchBenderAutomation && h.value > 0 && some > 1;
				for (auto& p : _points) {
					if (!p.selected) {
						continue;
					}
					p.at += db;
					if (scaled) {
						p.value = limit (rint (p.value * v / h.value), 0, lane_top ());
					} else if (gain && h.value > 0 && v > 0) {
						p.value = std::min ((double) _track_control.lock ()->upper (), p.value * v / h.value);
					} else {
						p.value = lane_value (lane_place (p.value) + lane_place (v) - lane_place (h.value));
					}
				}
				if (scaled) {
					char b[24];
					snprintf (b, sizeof (b), "%.1f%%", v / h.value * 100);
					said = b;
				} else {
					said = lane_text (_points[_held_point].value, true);
				}
				tag_lane (_points[_held_point].at, said);
			} else {
				/* a piece of the line only goes up and down, and keeps its shape */
				const double b  = beat_at (_gx), v0 = lane_value (lane_place_at (_gy)), v = lane_value (lane_place_at (_gy) + dy);
				for (auto& p : _points) {
					if (p.selected) {
						p.value = gain && v0 > 0 && v > 0 ? std::min ((double) _track_control.lock ()->upper (), p.value * v / v0) : lane_value (lane_place (p.value) + dy);
					}
				}
				tag_lane (b, lane_text (lane_value (line_place (b)), true));
			}
			break;
		}
		default:
			return;
	}
	queue_draw ();
}

void
NoteGrid::release_lane ()
{
	switch (_grab) {
		case VelocityLine:
			if (!_velocities.empty ()) {
				set_velocity (_velocities);
			}
			break;
		case LanePencil:
			_grab = Nothing;
			write_points (_("draw automation"));
			break;
		case LaneErase:
			_grab = Nothing;
			if (_moved) {
				write_points (_("delete automation"));
			}
			break;
		case LanePoints:
			_grab = Nothing;
			if (_moved) {
				if (_loose) {
					/* they were taken only to move them */
					for (auto& p : _points) {
						p.selected = false;
					}
				}
				write_points (_("move automation"));
			}
			break;
		default:
			break;
	}
	_tag_line = -1;
	_lane_tag.clear ();
	_stroke.clear ();
	_before_points.clear ();
}

/* ---- the selected points ---- */

bool
NoteGrid::any_point () const
{
	return _lane && std::any_of (_points.begin (), _points.end (), [] (LanePoint const& p) { return p.selected; });
}

void
NoteGrid::delete_points ()
{
	_points.erase (std::remove_if (_points.begin (), _points.end (), [] (LanePoint const& p) { return p.selected; }), _points.end ());
	write_points (_("delete automation"));
}

void
NoteGrid::copy_points ()
{
	_point_clipboard.clear ();
	for (auto const& p : _points) {
		if (p.selected) {
			LanePoint k = p;
			if (_point_clipboard.empty ()) {
				_point_clipboard_at = p.at + region_position ();
			}
			/* by its height, so it can go to another parameter */
			k.value = lane_place (p.value);
			k.at    = p.at + region_position () - _point_clipboard_at;
			_point_clipboard.push_back (k);
		}
	}
}

/** at the playhead, or where they were */
void
NoteGrid::paste_points (bool replace, bool in_place)
{
	if (_point_clipboard.empty () || !lane_has_points ()) {
		return;
	}
	const double b = in_place ? _point_clipboard_at - region_position () : head (), e = b + _point_clipboard.back ().at;
	if (!_on_track && (!in_region (b) || !in_region (e))) {
		notice (_("The automation does not fit in the region"));
		return;
	}
	if (replace) {
		_points.erase (std::remove_if (_points.begin (), _points.end (), [&] (LanePoint const& p) { return p.at > b - apart && p.at < e + apart; }), _points.end ());
	}
	for (auto& p : _points) {
		p.selected = false;
	}
	for (LanePoint p : _point_clipboard) {
		p.at += b;
		p.value    = lane_value (p.value);
		p.selected = true;
		_points.push_back (p);
	}
	write_points (_("paste automation"));
}

void
NoteGrid::lane_context (guint32 time)
{
	Gtk::Menu* m     = fresh (_menu);
	const bool notes = lane_velocity ();
	if (any_point ()) {
		item (*m, _("Cut"), [this] () { copy_points (); delete_points (); });
		item (*m, _("Copy"), [this] () { copy_points (); });
	}
	item (*m, _("Paste"), [this, notes] () { notes ? paste () : paste_points (false, false); }, notes ? can_paste () : !_point_clipboard.empty ());
	item (*m, _("Paste and Replace"), [this, notes] () { notes ? paste (true) : paste_points (true, false); }, notes ? can_paste () : !_point_clipboard.empty ());
	item (*m, _("Paste at Original Position"), [this] () { paste_points (false, true); }, !notes && !_point_clipboard.empty ());
	if (any_point ()) {
		item (*m, _("Delete"), [this] () { delete_points (); });
	}
	separator (*m);
	item (*m, _("Select All"), [this] () { select_all_points (-1e9, 1e9); });
	Location* l = session () ? session ()->locations ()->auto_loop_location () : 0;
	item (*m, _("Select All Inside Locators"), [this] () {
		if (Location* k = session () ? session ()->locations ()->auto_loop_location () : 0) {
			select_all_points (beats_of (k->start ()) - region_position (), beats_of (k->end ()) - region_position ());
		}
	}, l != 0);
	separator (*m);
	item (*m, _("Select Overlapped Notes"), [this] () { select_overlapped (); });
	separator (*m);
	check_item (*m, _("Scroll in Play"), _scroll, [this] () { _scroll = !_scroll; });
	m->popup (3, time);
}

void
NoteGrid::select_all_points (double from, double to)
{
	if (lane_velocity ()) {
		select ([&] (Note const& n) { return in_lane (n) && at (n) >= from && at (n) < to; });
		return;
	}
	for (auto& p : _points) {
		p.selected = p.at >= from && p.at < to;
	}
	queue_draw ();
}

/** the keys when the last click was on the points */
bool
NoteGrid::lane_key (GdkEventKey* ev)
{
	if (!_lane || !_in_lane || !lane_has_points ()) {
		return false;
	}
	const bool ctrl = ev->state & GDK_CONTROL_MASK, alt = ev->state & GDK_MOD1_MASK;
	if (alt) {
		return false;
	}
	if (!ctrl) {
		if ((ev->keyval == GDK_Delete || ev->keyval == GDK_BackSpace) && any_point ()) {
			delete_points ();
			return true;
		}
		return false;
	}
	switch (gdk_keyval_to_lower (ev->keyval)) {
		case GDK_a:
			select_all_points (-1e9, 1e9);
			return true;
		case GDK_c:
		case GDK_x:
			if (!any_point ()) {
				return false;
			}
			copy_points ();
			if (gdk_keyval_to_lower (ev->keyval) == GDK_x) {
				delete_points ();
			}
			return true;
		case GDK_v:
			if (_point_clipboard.empty ()) {
				return false;
			}
			paste_points (false, false);
			return true;
		default:
			return false;
	}
}

/* ---- Collapse Mode: only the keys that are used ---- */

void
NoteGrid::refresh_rows ()
{
	if (_grab == Move || _grab == Draw || _grab == Paint) {
		return;
	}
	std::set<int> keys;
	if (_collapse) {
		for (auto const& n : notes ()) {
			keys.insert (n->note ());
		}
	}
	_rows.assign (keys.rbegin (), keys.rend ());
}

int
NoteGrid::n_rows () const
{
	return _rows.empty () ? 128 : _rows.size ();
}

/** the row of a key, from the top. The key can be between two rows */
int
NoteGrid::row_of (int pitch) const
{
	if (_rows.empty ()) {
		return 127 - pitch;
	}
	int r = 0;
	while (r + 1 < (int) _rows.size () && _rows[r] > pitch) {
		++r;
	}
	return r;
}

int
NoteGrid::pitch_of_row (int r) const
{
	return _rows.empty () ? (int) limit (127 - r, 0, 127) : _rows[(int) limit (r, 0, _rows.size () - 1)];
}

void
NoteGrid::set_collapse (bool yn)
{
	if (yn == _collapse) {
		return;
	}
	_collapse = yn;
	if (yn) {
		_key_h_before = key_h;
		key_h         = std::max (key_h, 22.);
	} else {
		key_h = _key_h_before;
	}
	refresh_rows ();
	_sy     = 0;
	_center = !yn;
	Changed ();
	queue_draw ();
}

} // namespace Logic
