/*
 * OpenLogic - Free Tempo Recording
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <cmath>
#include <map>

#include "pbd/string_convert.h"

#include "ardour/audio_track.h"
#include "ardour/rc_configuration.h"
#include "ardour/record_enable_control.h"
#include "ardour/region.h"
#include "ardour/session.h"
#include "ardour/solo_control.h"
#include "ardour/track.h"

#include "ardour_ui.h"
#include "editor.h"
#include "gui_object.h"
#include "logic_bar.h"
#include "logic_dialogs.h"
#include "logic_editors.h"
#include "logic_free_tempo.h"
#include "logic_menus.h"
#include "logic_panels.h"
#include "route_time_axis.h"
#include "selection.h"

#include "pbd/i18n.h"

using namespace ARDOUR;

namespace Logic {
namespace FreeTempo {

static enum { Off, Waiting, Recording, Ended } state = Off;

static bool                    clicked = false; ///< the metronome was on
static bool                    armed   = false; ///< the session has got the order
static gint64                  since   = 0;
static std::map<PBD::ID, bool> soloed, enabled; ///< what was changed, as it was

std::vector<std::string>
choices ()
{
	return { _("Apply Region Tempo to Project Tempo"), _("Apply Average Region Tempo to Project Tempo"), _("Apply Project Tempo to Region"), _("Don't analyze region tempo or change project tempo") };
}

int
choice ()
{
	const std::string s = ARDOUR_UI::instance ()->gui_object_state->get_string (X_("logic project"), X_("free-tempo"));
	int               n = -1;
	return !s.empty () && PBD::string_to_int32 (s, n) && n >= 0 && n < 4 ? n : -1;
}

void
set_choice (int n)
{
	ARDOUR_UI::instance ()->gui_object_state->set_property (X_("logic project"), X_("free-tempo"), n < 0 ? std::string () : PBD::to_string (n));
	if (Session* s = PublicEditor::instance ().session ()) {
		s->set_dirty ();
	}
}

bool
on ()
{
	return state == Waiting || state == Recording;
}

/** the metronome and the solos, as they were */
static void
restore (Session* s)
{
	Config->set_clicking (clicked);
	if (s) {
		for (auto const& i : soloed) {
			std::shared_ptr<Route> r = s->route_by_id (i.first);
			if (r && (r->solo_control ()->get_value () > 0) != i.second) {
				s->set_control (r->solo_control (), i.second ? 1 : 0, PBD::Controllable::NoGroup);
			}
		}
	}
	if (s) {
		for (auto const& i : enabled) {
			std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (s->route_by_id (i.first));
			if (t) {
				t->rec_enable_control ()->set_value (i.second, PBD::Controllable::NoGroup);
			}
		}
	}
	soloed.clear ();
	enabled.clear ();
}

void
toggle (Editor& e)
{
	Session* s = e.session ();
	if (!s) {
		return;
	}
	if (on ()) {
		if (s->transport_rolling () || s->actively_recording ()) {
			s->request_stop ();
		} else {
			s->disable_record (false, true);
		}
		return;
	}
	if (s->actively_recording ()) {
		return;
	}
	std::shared_ptr<AudioTrack> t;
	for (auto const& v : e.get_selection ().tracks) {
		RouteTimeAxisView* r = dynamic_cast<RouteTimeAxisView*> (v);
		if (r && !t) {
			t = std::dynamic_pointer_cast<AudioTrack> (r->route ());
		}
	}
	if (!t) {
		notice (_("Select an audio track to record at a free tempo"));
		return;
	}
	if (s->transport_rolling ()) {
		s->request_stop ();
		notice (_("Stop playback before a free tempo recording"));
		return;
	}
	clicked = Config->get_clicking ();
	Config->set_clicking (false);
	soloed.clear ();
	for (auto const& r : held (s->get_routes ())) {
		if (r->is_singleton () || !r->solo_control ()) {
			continue;
		}
		const bool was = r->solo_control ()->get_value () > 0, yn = r == t;
		if (was != yn) {
			soloed[r->id ()] = was;
			s->set_control (r->solo_control (), yn ? 1 : 0, PBD::Controllable::NoGroup);
		}
	}
	enabled.clear ();
	for (auto const& r : held (s->get_tracks ())) {
		std::shared_ptr<Track> o = std::dynamic_pointer_cast<Track> (r);
		if (o && r != t && o->rec_enable_control ()->get_value () > 0) {
			/* only this one records */
			enabled[r->id ()] = true;
			o->rec_enable_control ()->set_value (0, PBD::Controllable::NoGroup);
		}
	}
	if (s->get_play_loop ()) {
		s->request_play_loop (false);
	}
	/* its R goes off at the end if it was off */
	enabled[t->id ()] = t->rec_enable_control ()->get_value () > 0;
	t->rec_enable_control ()->set_value (1, PBD::Controllable::NoGroup);
	state = Waiting;
	armed = false;
	since = g_get_monotonic_time ();
	activate ("Transport", "record-roll");
}

void
poll (Editor& e)
{
	static Session* of = 0;
	Session*        s  = e.session ();
	if (s != of && state != Off) {
		/* another project was opened in the middle */
		restore (0);
		state = Off;
	}
	of = s;
	switch (state) {
		case Waiting:
			if (s->actively_recording ()) {
				state = Recording;
			} else if (s->get_record_enabled ()) {
				armed = true;
			} else if (armed || g_get_monotonic_time () - since > 3000000) {
				/* it was stopped in the count-in, or it did not begin */
				restore (s);
				state = Off;
			}
			break;
		case Recording:
			if (!s->actively_recording ()) {
				restore (s);
				state = Ended;
			}
			break;
		case Ended:
			if (s->actively_recording ()) {
				/* nothing came out of the last one, and this is another */
				state = Off;
			}
			break;
		default:
			break;
	}
}

namespace {

class EndSheet : public Sheet
{
public:
	EndSheet ()
		: Sheet (_("Free Tempo Recording"), 470, 236)
		, _now (0)
		, _hover (-1)
		, _always (false)
	{
		_buttons.push_back ({ _("Apply"), 470 - 22 - 86, 236 - 44, 86, true, [this] () { response (Gtk::RESPONSE_OK); } });
	}
	int  now () const { return _now; }
	bool always () const { return _always; }

private:
	static constexpr double first = 68, row = 28, check_y = 207;

	int at (double x, double y) const
	{
		if (y >= check_y - 12 && y < check_y + 12 && x > 20 && x < 220) {
			return 4;
		}
		const int i = (int) floor ((y - first + row / 2) / row);
		return x > 20 && x < 450 && i >= 0 && i < 4 ? i : -1;
	}
	void body (cairo_t* cr, double, double)
	{
		const std::vector<std::string> all = choices ();
		for (int i = 0; i < 4; ++i) {
			const double y = first + i * row;
			cairo_new_path (cr);
			cairo_arc (cr, 32, y, 7.5, 0, 2 * M_PI);
			set_color (cr, i == _now ? 0x2b64f9ff : _hover == i ? 0x4a4a4aff : 0x3a3a3aff);
			cairo_fill (cr);
			if (i == _now) {
				cairo_arc (cr, 32, y, 3, 0, 2 * M_PI);
				set_color (cr, 0xffffffff);
				cairo_fill (cr);
			}
			text (cr, all[i], 48, y, 13, 0xecececff);
		}
		fill_rounded (cr, 25, check_y - 7, 14, 14, 3.5, _always ? 0x2b64f9ff : _hover == 4 ? 0x4a4a4aff : 0x3a3a3aff);
		if (_always) {
			set_color (cr, 0xffffffff);
			cairo_set_line_width (cr, 1.8);
			cairo_move_to (cr, 28.5, check_y);
			cairo_line_to (cr, 31, check_y + 3);
			cairo_line_to (cr, 35.5, check_y - 3.5);
			cairo_stroke (cr);
		}
		text (cr, _("Don't show again"), 48, check_y, 13, 0xecececff);
	}
	void body_press (double x, double y)
	{
		const int i = at (x, y);
		if (i == 4) {
			_always = !_always;
		} else if (i >= 0) {
			_now = i;
		}
		redraw ();
	}
	void body_motion (double x, double y)
	{
		const int i = at (x, y);
		if (i != _hover) {
			_hover = i;
			redraw ();
		}
	}

	int  _now, _hover;
	bool _always;
};

} // namespace

static void
finish (std::weak_ptr<Region> w)
{
	Editor&                 e = static_cast<Editor&> (PublicEditor::instance ());
	std::shared_ptr<Region> r = w.lock ();
	int                     what = choice ();
	if (!r || !e.session () || e.session ()->deletion_in_progress ()) {
		return;
	}
	if (what < 0) {
		EndSheet d;
		if (d.run () != Gtk::RESPONSE_OK) {
			return;
		}
		what = d.now ();
		if (d.always ()) {
			set_choice (what);
		}
	}
	if (what == 3) {
		return;
	}
	double       first = 0;
	const double bpm   = SmartTempo::detect (r, &first);
	if (bpm <= 0) {
		notice (_("No tempo was found in the recording"));
		return;
	}
	switch (what) {
		case 0:
			/* the bars go where the music is */
			e.logic_set_tempo_at (r->position (), rint (bpm * 100) / 100);
			e.logic_align_downbeat (r, first);
			break;
		case 1:
			e.logic_set_tempo_at (r->position (), rint (bpm));
			break;
		case 2:
			e.logic_fit_tempo (r, bpm);
			break;
	}
}

bool
recorded (Editor&, std::shared_ptr<Region> r)
{
	if (state != Ended) {
		return false;
	}
	state = Off;
	if (r) {
		/* not inside the timer that calls this */
		std::weak_ptr<Region> w (r);
		Glib::signal_idle ().connect_once ([w] () { finish (w); });
	}
	return true;
}

} // namespace FreeTempo
} // namespace Logic
