/*
 * OpenLogic - the tuner
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <vector>

#include <ytkmm/window.h>

#include "ardour/audio_port.h"
#include "ardour/audioengine.h"
#include "ardour/circular_buffer.h"
#include "ardour/io.h"
#include "ardour/session.h"
#include "ardour/track.h"

#include "ardour_ui.h"
#include "editor.h"
#include "logic_panels.h"
#include "logic_tuner.h"
#include "logic_widgets.h"
#include "route_time_axis.h"
#include "utils.h"

#include "pbd/i18n.h"

using namespace ARDOUR;

namespace Logic {

/** How much @p x differs from itself @p lag samples later, 0 to 1 or more (YIN) */
static double
difference (float const* x, int n, int lag)
{
	double d = 0;
	for (int i = 0; i < n; ++i) {
		const double e = x[i] - x[i + lag];
		d += e * e;
	}
	return d;
}

/** the lowest point of the curve that goes through three */
static double
valley (double a, double b, double c)
{
	const double k = a - 2 * b + c;
	return k > 0 ? std::max (-1., std::min (1., .5 * (a - c) / k)) : 0;
}

double
tuner_pitch (float const* x, int n, double rate)
{
	/* half of the samples is enough to find it, and all of them to say it well */
	std::vector<float> h (n / 2);
	double             power = 0;
	for (size_t i = 0; i < h.size (); ++i) {
		h[i] = .5f * (x[2 * i] + x[2 * i + 1]);
		power += h[i] * h[i];
	}
	if (h.empty () || power / h.size () < 1e-7) {
		return 0;
	}
	const int lo = std::max (4, (int) (rate / 2 / 1400)), hi = (int) (rate / 2 / 27), w = (int) h.size () - hi - 1;
	if (w < hi) {
		return 0;
	}
	std::vector<double> d (hi + 1, 1);
	double              sum = 0;
	for (int k = 1; k <= hi; ++k) {
		const double v = difference (&h[0], w, k);
		sum += v;
		d[k] = sum > 0 ? v * k / sum : 1;
	}
	int best = 0;
	for (int k = lo; k < hi; ++k) {
		if (d[k] < .15 && d[k] <= d[k + 1]) {
			best = k;
			break;
		}
	}
	if (!best) {
		best = std::min_element (d.begin () + lo, d.end () - 1) - d.begin ();
		if (d[best] > .3) {
			return 0;
		}
	}
	/* first one period and then as many as there are in half of the samples: what
	 * it is wrong by is shared out between them */
	double period = 2 * best;
	for (int many = 1; many; many = many == 1 && n / 2 / period >= 2 ? (int) (n / 2 / period) : 0) {
		const int full = (int) lrint (period * many), m = n - full - 5;
		int       at   = full;
		double    low  = INFINITY;
		for (int k = full - 4; k <= full + 4; ++k) {
			const double v = difference (x, m, k);
			if (v < low) {
				low = v;
				at  = k;
			}
		}
		period = (at + valley (difference (x, m, at - 1), low, difference (x, m, at + 1))) / many;
	}
	return rate / period;
}

namespace {

const double tuner_w = 410, tuner_h = 280;

class Dial : public Area
{
public:
	Dial ()
		: Area (tuner_w, tuner_h)
		, _hz (0)
		, _cents (0)
		, _needle (0)
		, _note (-1)
		, _quiet (0)
	{
		set_background (0x1c1c1cff);
		_timer = Glib::signal_timeout ().connect ([this] () {
			listen ();
			return true;
		}, 40);
	}

	~Dial () { _timer.disconnect (); }

protected:
	Skin skin () const { return NoSkin; }

	void paint (cairo_t* cr, double w, double h)
	{
		fill_rounded (cr, 4, 4, w - 8, h - 8, 7, 0x242424ff);
		const double cx = w / 2, cy = 176, r = 128;
		const bool   on = _note >= 0, tuned = on && fabs (_cents) < 3;
		/* the scale: 50 cents to each side */
		auto angle = [] (double cents) { return cents / 50 * 60 * M_PI / 180; };
		for (int c = -50; c <= 50; c += 2) {
			const double a = angle (c), in = c % 10 ? r - 7 : r - 11;
			cairo_move_to (cr, cx + sin (a) * in, cy - cos (a) * in);
			cairo_line_to (cr, cx + sin (a) * r, cy - cos (a) * r);
			set_color (cr, on && abs (c) <= 2 ? 0x46d068ff : 0x6a6a6aff);
			cairo_set_line_width (cr, c % 10 ? 1 : 2);
			cairo_stroke (cr);
			if (c % 10 == 0) {
				char b[8];
				snprintf (b, sizeof (b), "%d", c);
				text (cr, b, cx + sin (a) * (r + 15), cy - cos (a) * (r + 15), 12, 0x9a9a9aff, Center, 300, 0, Tabular);
			}
		}
		/* the needle */
		const double a = angle (_needle);
		cairo_move_to (cr, cx + sin (a) * 44, cy - cos (a) * 44);
		cairo_line_to (cr, cx + sin (a) * (r - 4), cy - cos (a) * (r - 4));
		set_color (cr, !on ? 0x5a5a5aff : tuned ? 0x46d068ff : 0xe8e8e8ff);
		cairo_set_line_width (cr, 2);
		cairo_stroke (cr);
		cairo_arc (cr, cx, cy, 44, -M_PI + .35, -.35);
		set_color (cr, 0x5a5a5aff);
		cairo_set_line_width (cr, 1);
		cairo_stroke (cr);

		if (on) {
			static char const* const names[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
			text (cr, names[_note % 12], cx, cy - 8, 34, tuned ? 0x46d068ff : 0xf0f0f0ff, Center, 400);
			text (cr, string_compose ("%1", _note / 12 - 2), cx + 28, cy + 6, 12, 0x9a9a9aff, Center, 300);
		}
		char b[32];
		snprintf (b, sizeof (b), "%.1f Hz", on ? _hz : 440.);
		text (cr, b, cx - 92, 226, 16, on ? 0xe0e0e0ff : 0x6a6a6aff, Center, 300, 0, Tabular);
		snprintf (b, sizeof (b), "%+.0f cents", _cents);
		text (cr, on ? b : _("0 cents"), cx + 92, 226, 16, on ? 0xe0e0e0ff : 0x6a6a6aff, Center, 300, 0, Tabular);
		text (cr, _from, cx, h - 20, 11.5, 0x8a8a8aff, Center, 300, w - 40);
	}

private:
	/** the input of the selected audio track, or the first one of the device */
	std::shared_ptr<CircularSampleBuffer> source ()
	{
		const PortManager::AudioInputPorts all = AudioEngine::instance ()->audio_input_ports ();
		RouteTimeAxisView*                 v   = selected_track (static_cast<Editor&> (PublicEditor::instance ()));
		std::shared_ptr<Track>             t   = v ? v->track () : std::shared_ptr<Track> ();
		if (t && t->input ()->n_ports ().n_audio () > 0) {
			std::vector<std::string> to;
			t->input ()->audio (0)->get_connections (to);
			for (auto const& c : to) {
				auto const i = all.find (c);
				if (i != all.end ()) {
					_from = t->name ();
					return i->second.scope;
				}
			}
		}
		_from = all.empty () ? _("There is no audio input") : _("Input 1");
		return all.empty () ? std::shared_ptr<CircularSampleBuffer> () : all.begin ()->second.scope;
	}

	void listen ()
	{
		std::shared_ptr<CircularSampleBuffer> s = source ();
		if (!s) {
			return;
		}
		Sample a, b;
		for (int i = 0; i < 16384 && s->read (a, b, 1); ++i) {
			_heard.push_back (a);
		}
		const size_t want = 8192;
		if (_heard.size () < want) {
			return;
		}
		_heard.erase (_heard.begin (), _heard.end () - want);
		const double hz = tuner_pitch (&_heard[0], want, AudioEngine::instance ()->sample_rate ());
		if (hz > 0) {
			const double n = 69 + 12 * log2 (hz / 440);
			_hz            = hz;
			_note          = std::max (0, (int) lrint (n));
			_cents         = (n - _note) * 100;
			_quiet         = 0;
		} else if (++_quiet > 12) {
			_note  = -1;
			_cents = 0;
		}
		_needle += ((_note < 0 ? 0 : _cents) - _needle) * .35;
		queue_draw ();
	}

	std::vector<float> _heard;
	std::string        _from;
	double             _hz, _cents, _needle;
	int                _note, _quiet;
	sigc::connection   _timer;
};

class TunerWindow : public Gtk::Window
{
public:
	TunerWindow ()
	{
		set_title (_("Tuner"));
		set_resizable (false);
		set_type_hint (Gdk::WINDOW_TYPE_HINT_UTILITY);
		set_transient_for (ARDOUR_UI::instance ()->main_window ());
		set_position (Gtk::WIN_POS_CENTER_ON_PARENT);
		add (_dial);
		_dial.show ();
	}

private:
	bool on_delete_event (GdkEventAny*);
	bool on_key_press_event (GdkEventKey* ev) { return ARDOUR_UI_UTILS::relay_key_press (ev, &ARDOUR_UI::instance ()->main_window ()); }

	Dial _dial;
};

TunerWindow* tuner = 0;

bool
TunerWindow::on_delete_event (GdkEventAny*)
{
	Glib::signal_idle ().connect_once ([] () {
		if (tuner) {
			toggle_tuner ();
		}
	});
	return true;
}

} // namespace

bool
tuner_shown ()
{
	return tuner != 0;
}

void
toggle_tuner ()
{
	if (tuner) {
		delete tuner;
		tuner = 0;
	} else if (ARDOUR_UI::instance ()->the_session ()) {
		tuner = new TunerWindow;
		tuner->present ();
	}
}

} // namespace Logic
