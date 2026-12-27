/*
 * OpenLogic - Smart Tempo
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdio>

#include <ydk/gdkkeysyms.h>

#include "ardour/audioregion.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/midi_source.h"
#include "ardour/minibpm.h"
#include "ardour/session.h"
#include "ardour/tempo.h"

#include "editor.h"
#include "logic_editors.h"
#include "logic_menus.h"
#include "logic_notes.h"
#include "logic_panels.h"
#include "midi_time_axis.h"
#include "region_selection.h"
#include "region_view.h"
#include "selection.h"
#include "timers.h"

#include "pbd/i18n.h"
#include "pbd/string_convert.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

static double const head_h = 46;

SmartTempo::SmartTempo (Editor& e)
	: Area (-1, 60)
	, _editor (e)
	, _bpm (0)
	, _first (0)
	, _analysed (false)
	, _hover (-1)
	, _head (-1)
{
	_timer = Timers::smooth_connect (sigc::mem_fun (*this, &SmartTempo::follow));
}

SmartTempo::~SmartTempo ()
{
	_timer.disconnect ();
}

void
SmartTempo::set_region (std::shared_ptr<Region> r)
{
	_region   = r;
	_analysed = false;
	_bpm      = 0;
	_onsets.clear ();
	_peaks.clear ();
	queue_draw ();
}

/** the period that fits most of the distances between onsets */
static double
tempo_of_onsets (std::vector<double> const& t)
{
	if (t.size () < 4) {
		return 0;
	}
	double best = 0, top = -1;
	for (double bpm = 60; bpm <= 200; bpm += .25) {
		const double step = 60 / bpm / 4;
		double       sum  = 0;
		for (size_t i = 1; i < t.size (); ++i) {
			const double u = (t[i] - t[0]) / step, e = fabs (u - rint (u));
			sum += 1 - 4 * e * e;
			const double q = (t[i] - t[i - 1]) / (step * 4);
			sum += fabs (q - rint (q)) < .06 ? .6 : 0;
		}
		sum -= fabs (log2 (bpm / 115)) * t.size () * .12;
		if (sum > top) {
			top  = sum;
			best = bpm;
		}
	}
	return best;
}

double
SmartTempo::detect (std::shared_ptr<Region> region, double* first)
{
	std::shared_ptr<AudioRegion> r = std::dynamic_pointer_cast<AudioRegion> (region);
	if (!r) {
		return 0;
	}
	const double     rate = r->session ().sample_rate ();
	const samplecnt_t len = std::min<samplecnt_t> (r->length_samples (), (samplecnt_t) (rate * 240)), block = 65536;
	if (len < rate * 2) {
		return 0;
	}
	breakfastquay::MiniBPM bpm (rate);
	bpm.setBPMRange (60, 190);
	std::vector<Sample> buf (block), mixdown (block), gain (block);
	double              strongest = 0;
	bool                started   = false;
	for (samplepos_t p = 0; p < len; p += block) {
		const samplecnt_t n = std::min (block, len - p);
		std::fill (mixdown.begin (), mixdown.end (), 0.f);
		for (uint32_t c = 0; c < std::max<uint32_t> (1, r->n_channels ()); ++c) {
			r->read_at (&buf[0], &gain[0], &gain[0], r->position_sample () + p, n, c);
			for (samplecnt_t i = 0; i < n; ++i) {
				mixdown[i] += buf[i];
			}
		}
		for (samplecnt_t i = 0; i < n && !started; ++i) {
			strongest = std::max<double> (strongest, fabs (mixdown[i]));
			if (fabs (mixdown[i]) > .08) {
				started = true;
				if (first) {
					*first = (p + i) / rate;
				}
			}
		}
		bpm.process (&mixdown[0], n);
	}
	return bpm.estimateTempo ();
}

void
SmartTempo::analyse ()
{
	std::shared_ptr<Region> r = _region.lock ();
	_analysed                 = true;
	if (!r) {
		return;
	}
	if (std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (r)) {
		if (a->maximum_amplitude () < 1e-4) {
			/* silence has no tempo */
			_changed = false;
			return;
		}
		_bpm = detect (r, &_first);
		AnalysisFeatureList f;
		a->get_transients (f);
		for (samplepos_t s : f) {
			_onsets.push_back ((double) (s - a->position_sample ()) / a->session ().sample_rate ());
		}
	} else if (std::shared_ptr<MidiRegion> m = std::dynamic_pointer_cast<MidiRegion> (r)) {
		const double        rate = m->session ().sample_rate ();
		std::set<int64_t>   when;
		{
			MidiModel::ReadLock lock (m->model ()->read_lock ());
			for (auto const& n : m->model ()->notes ()) {
				const Beats b = n->time () - m->start ().beats ();
				if (b >= Beats () && b < m->length ().beats ()) {
					when.insert (timepos_t (m->position ().beats () + b).samples () - m->position_sample ());
				}
			}
		}
		for (int64_t s : when) {
			_onsets.push_back (s / rate);
		}
		_bpm   = tempo_of_onsets (_onsets);
		/* most MIDI was made with the grid of the project */
		size_t fits = 0;
		for (int64_t s : when) {
			const double u = DoubleableBeats (timepos_t ((samplepos_t) (m->position_sample () + s)).beats ()).to_double () * 12;
			fits += fabs (u - rint (u)) < .08;
		}
		if (!when.empty () && fits >= when.size () * .85) {
			_bpm = TempoMap::use ()->tempo_at (m->position ()).quarter_notes_per_minute ();
		}
		_first = _onsets.empty () ? 0 : _onsets[0];
	}
	/* what was applied before is worth more than what is found */
	const std::string  id = string_compose ("logic %1", r->id ());
	GUIObjectState&    g  = *ARDOUR_UI::instance ()->gui_object_state;
	const std::string  was = g.get_string (id, X_("tempo"));
	double             bpm = 0, first = 0;
	int                n = 4, d = 4;
	if (!was.empty () && PBD::string_to_double (was, bpm) && bpm > 0) {
		_bpm = bpm;
		PBD::string_to_double (g.get_string (id, X_("downbeat")), first);
		_first = first;
		if (sscanf (g.get_string (id, X_("signature")).c_str (), "%d/%d", &n, &d) == 2) {
			_per_bar = n;
			_note    = d;
		}
	}
	_changed = false;
}

/** Apply Changes: the region remembers it */
void
SmartTempo::save ()
{
	std::shared_ptr<Region> r = _region.lock ();
	if (!r) {
		return;
	}
	const std::string id = string_compose ("logic %1", r->id ());
	GUIObjectState&   g  = *ARDOUR_UI::instance ()->gui_object_state;
	g.set_property (id, X_("tempo"), PBD::to_string (_bpm));
	g.set_property (id, X_("downbeat"), PBD::to_string (_first));
	g.set_property (id, X_("signature"), string_compose ("%1/%2", _per_bar, _note));
	r->session ().set_dirty ();
	_changed = false;
	queue_draw ();
}

void
SmartTempo::change_tempo (double bpm)
{
	if (bpm >= 20 && bpm <= 400) {
		_bpm     = bpm;
		_changed = true;
		queue_draw ();
	}
}

void
SmartTempo::edit_menu ()
{
	Gtk::Menu*              m     = fresh (_menu);
	std::shared_ptr<Region> r     = _region.lock ();
	const bool              found = r && _bpm > 0;
	action_item (*m, "Editing", "undo", _("Undo"));
	action_item (*m, "Editing", "redo", _("Redo"));
	separator (*m);
	item (*m, _("Apply Region Tempo to Project Tempo"), [this] () {
		if (std::shared_ptr<Region> q = _region.lock ()) {
			_editor.logic_set_tempo_at (q->position (), _bpm);
			queue_draw ();
		}
	}, found);
	item (*m, _("Apply Project Tempo to Region"), [this] () { _editor.logic_fit_tempo (_region.lock (), _bpm); }, found && std::dynamic_pointer_cast<AudioRegion> (r));
	item (*m, _("Align Downbeat to Project"), [this] () { _editor.logic_align_downbeat (_region.lock (), _first); }, found);
	separator (*m);
	item (*m, _("Analyze Again"), [this] () {
		if (std::shared_ptr<Region> q = _region.lock ()) {
			ARDOUR_UI::instance ()->gui_object_state->set_property (string_compose ("logic %1", q->id ()), X_("tempo"), std::string ());
			set_region (q);
		}
	}, (bool) r);
	popup_below (*m, *this, 12, 34);
}

void
SmartTempo::view_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	check_item (*m, _("Transients"), _transients, [this] () { _transients = !_transients; queue_draw (); });
	check_item (*m, _("Beat Markers"), _grid, [this] () { _grid = !_grid; queue_draw (); });
	popup_below (*m, *this, 72, 34);
}

void
SmartTempo::signature_menu ()
{
	static int const all[][2] = { { 3, 4 }, { 4, 4 }, { 5, 4 }, { 6, 8 }, { 7, 8 }, { 12, 8 } };
	Gtk::Menu*       m        = fresh (_menu);
	for (auto const& s : all) {
		const int n = s[0], d = s[1];
		check_item (*m, string_compose ("%1/%2", n, d), n == _per_bar && d == _note, [this, n, d] () {
			_per_bar = n;
			_note    = d;
			_changed = true;
			queue_draw ();
		});
	}
	popup_below (*m, *this, _tempo_x + 112, 38);
}

bool
SmartTempo::over (Button const& b, double x, double y) const
{
	/* x2 is above and //2 below */
	return x >= b.x && x < b.x + b.w && (b.half < 0 ? y > 4 && y < 38 : b.half == 0 ? y > 4 && y < 21 : y >= 21 && y < 38);
}

/** the playhead, with each frame */
void
SmartTempo::follow ()
{
	std::shared_ptr<Region> r = _region.lock ();
	if (!r || !_editor.session () || _editor.session ()->deletion_in_progress () || !get_mapped ()) {
		return;
	}
	const double u = (double) (_editor.playhead_cursor_sample () - r->position_sample ()) / std::max<samplecnt_t> (1, r->length_samples ());
	const double x = u < 0 || u > 1 ? -10 : rint ((12 + u * (design_width () - 24)) * scale ()) / scale ();
	if (x != _head) {
		draw_part (_head - 2, 5);
		draw_part (x - 2, 5);
		draw_part (380, 320); /* bar and beat */
		_head = x;
	}
}

void
SmartTempo::paint (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x222222ff);
	std::shared_ptr<Region> r = _region.lock ();
	if (!r || w < 60) {
		return;
	}
	if (!_analysed) {
		analyse ();
	}
	const double rate = r->session ().sample_rate (), secs = std::max (.01, r->length_samples () / rate), x0 = 12, ww = w - 24, y0 = head_h, hh = h - y0 - 12;

	/* the bar, as that of Logic: menus, name, Apply Changes and what was found */
	_buttons.clear ();
	auto add = [&] (std::string const& t, double x, double bw, std::function<void ()> f, bool arrow = false, Color body = 0x333333ff, bool on = true) {
		const int  n   = _buttons.size ();
		_buttons.push_back ({ t, x, bw, on ? f : std::function<void ()> () });
		if (body) {
			fill_rounded (cr, x, 8, bw, 24, 5, on && _hover == n ? 0x434343ff : body);
		} else if (on && _hover == n) {
			fill_rounded (cr, x, 8, bw, 24, 5, 0xffffff18);
		}
		text (cr, t, arrow ? x + 10 : x + bw / 2, 20, 12.5, on ? fg_text : 0x6a6a6aff, arrow ? Left : Center);
		if (arrow) {
			icon (cr, "abajo", x + bw - 17, 15, 10, 0xbbbbbbff);
		}
	};
	const double bx = 12;
	add (_("Edit"), bx, 58, [this] () { edit_menu (); }, true);
	add (_("View"), bx + 60, 62, [this] () { view_menu (); }, true);
	double x = bx + 132;
	fill_rounded (cr, x, 8, 180, 24, 5, 0x1a1a1aff);
	text (cr, r->name (), x + 10, 20, 13, fg_text, Left, 400, 160);
	x += 190;
	add (_("Apply Changes"), x, 108, [this] () { save (); }, false, 0x333333ff, _changed && _bpm > 0);
	x += 118;

	/* the readings */
	const double read_w = 268;
	fill_rounded (cr, x, 4, read_w, 34, 6, 0x111111ff);
	auto reading = [&] (double cx, std::string const& v, char const* name) {
		text (cr, v, cx, 16, 15, fg_text, Center, 400, 0, Tabular);
		text (cr, name, cx, 31, 7.5, 0x8a8a8aff, Center, 500);
	};
	int    bar = 1, beat = 1;
	if (_bpm > 0) {
		const double t = (_editor.playhead_cursor_sample () - r->position_sample ()) / rate - _first;
		const int    k = std::max (0, (int) floor (t * _bpm / 60 + 1e-6));
		bar            = k / _per_bar + 1;
		beat           = k % _per_bar + 1;
	}
	reading (x + 24, string_compose ("%1.", bar), _("BAR"));
	reading (x + 58, string_compose ("%1.", beat), _("BEAT"));
	char buf[64];
	snprintf (buf, sizeof (buf), "%.1f", _bpm);
	reading (x + 118, _bpm > 0 ? buf : "–", _("TEMPO"));
	_tempo_x = x + 88;
	for (int i = 0; i < 2; ++i) {
		const int n = _buttons.size ();
		_buttons.push_back ({ i ? "//2" : "x2", x + 158, 30, _bpm > 0 ? std::function<void ()> ([this, i] () { change_tempo (_bpm * (i ? .5 : 2)); }) : std::function<void ()> (), i });
		text (cr, i ? "//2" : "x2", x + 173, i ? 28.5 : 13.5, 11.5, _bpm <= 0 ? 0x6a6a6aff : _hover == n ? 0xffffffff : 0xc8c8c8ff, Center, 400);
	}
	reading (x + 230, string_compose ("%1/%2", _per_bar, _note), _("SIGNATURE"));
	_buttons.push_back ({ "", x + 200, 60, [this] () { signature_menu (); } });
	x += read_w + 12;
	if (w > x + 160) {
		text (cr, _("Tempo:"), x, 20, 12.5, 0xa3a3a3ff);
		x += text_width (_("Tempo:"), 12.5) + 8;
		fill_rounded (cr, x, 8, 98, 24, 5, 0x333333ff);
		text (cr, _("Constant"), x + 10, 20, 12.5, fg_text);
	}
	if (_bpm <= 0) {
		text (cr, _("No tempo found"), w - 14, 20, 12, fg_dim, Right);
	}

	cairo_save (cr);
	rounded (cr, x0, y0, ww, hh, 6);
	cairo_clip (cr);
	fill_rect (cr, x0, y0, ww, hh, 0x101b16ff);
	/* beats of the region */
	if (_bpm > 0) {
		const double beat = 60 / _bpm;
		int          k    = 0;
		for (double t = _first; t < secs && _grid; t += beat, ++k) {
			const double bxx = x0 + t / secs * ww;
			fill_rect (cr, bxx, y0, 1, k % _per_bar ? 12 : hh, k % _per_bar ? 0xffffff50 : 0x3b7cf5b0);
			if (k % _per_bar == 0 && beat * _per_bar / secs * ww > 24) {
				text (cr, string_compose ("%1", k / _per_bar + 1), bxx + 4, y0 + 8, 10.5, 0xb8cdf2ff);
			}
		}
	}
	if (std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (r)) {
		const int n = std::max (1, (int) ww);
		if ((int) _peaks.size () != 2 * n) {
			_peaks.assign (2 * n, 0);
			std::vector<PeakData> p (n);
			for (uint32_t c = 0; c < std::max<uint32_t> (1, a->n_channels ()); ++c) {
				const samplecnt_t got = a->read_peaks (&p[0], n, 0, a->length_samples (), c, (double) a->length_samples () / n);
				for (samplecnt_t i = 0; i < std::min<samplecnt_t> (got, n); ++i) {
					_peaks[2 * i]     = std::min (_peaks[2 * i], p[i].min);
					_peaks[2 * i + 1] = std::max (_peaks[2 * i + 1], p[i].max);
				}
			}
		}
		const double mid = y0 + hh / 2 + 6, amp = (hh - 24) * .48;
		for (int i = 0; i < n; ++i) {
			const double t = std::min (1.f, _peaks[2 * i + 1]) * amp, b = std::max (-1.f, _peaks[2 * i]) * amp;
			fill_rect (cr, x0 + i, mid - t, 1, std::max (1., t - b), 0x58c98cff);
		}
	}
	if (_transients) {
		for (double t : _onsets) {
			fill_rect (cr, x0 + t / secs * ww, y0 + hh - 16, 1, 16, 0xff9a2eff);
		}
	}
	fill_rect (cr, _head, y0, 1, hh, 0xe8e8e8ff);
	cairo_restore (cr);
}

bool
SmartTempo::on_button_press_event (GdkEventButton* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	editor_unfocus ();
	if (ev->type == GDK_2BUTTON_PRESS && y < head_h - 4 && x > _tempo_x && x < _tempo_x + 62) {
		ask (*this, _("Tempo"), string_compose ("%1", rint (_bpm * 100) / 100), [this] (std::string const& s) { change_tempo (atof (s.c_str ())); });
		return true;
	}
	if (ev->type != GDK_BUTTON_PRESS || ev->button != 1) {
		return true;
	}
	if (y < head_h - 4) {
		for (auto const& b : _buttons) {
			if (b.run && over (b, x, y)) {
				const std::function<void ()> run = b.run;
				run ();
				break;
			}
		}
		return true;
	}
	std::shared_ptr<Region> r = _region.lock ();
	if (r && y > head_h && _editor.session ()) {
		const double u = limit ((x - 12) / std::max (1., design_width () - 24), 0, 1);
		if (ev->state & GDK_MOD1_MASK) {
			_first   = u * r->length_samples () / r->session ().sample_rate (); /* set the downbeat */
			_changed = true;
			queue_draw ();
		} else {
			_editor.session ()->request_locate (r->position_sample () + (samplepos_t) (u * r->length_samples ()));
		}
	}
	return true;
}

bool
SmartTempo::on_motion_notify_event (GdkEventMotion* ev)
{
	int n = -1;
	if (ev->y / scale () < head_h - 4) {
		for (size_t i = 0; i < _buttons.size (); ++i) {
			if (over (_buttons[i], ev->x / scale (), ev->y / scale ())) {
				n = i;
			}
		}
	}
	if (n != _hover) {
		_hover = n;
		queue_draw ();
	}
	return false;
}

bool
SmartTempo::on_leave_notify_event (GdkEventCrossing*)
{
	_hover = -1;
	queue_draw ();
	return false;
}

} // namespace Logic
