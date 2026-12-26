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

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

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
	const double rate = r->session ().sample_rate (), secs = std::max (.01, r->length_samples () / rate), x0 = 12, ww = w - 24, y0 = 74, hh = h - y0 - 12;
	char         buf[64];

	text (cr, r->name (), 12, 20, 13, 0xbbbbbbff, Left, 500, 260);
	double x = 290;
	if (_bpm > 0) {
		snprintf (buf, sizeof (buf), "%.2f", _bpm);
	} else {
		snprintf (buf, sizeof (buf), "%s", _("No tempo found"));
	}
	text (cr, _("Region Tempo"), x, 20, 11.5, fg_dim);
	text (cr, buf, x + 84, 20, 15, fg_text, Left, 500, 0, Tabular);
	x += 200;
	snprintf (buf, sizeof (buf), "%.2f", TempoMap::use ()->tempo_at (r->position ()).quarter_notes_per_minute ());
	text (cr, _("Project Tempo"), x, 20, 11.5, fg_dim);
	text (cr, buf, x + 88, 20, 15, fg_text, Left, 500, 0, Tabular);

	/* buttons */
	_buttons.clear ();
	double bx  = 12;
	auto   add = [&] (std::string const& t, std::function<void ()> f) {
		const double bw = text_width (t, 12) + 20;
		_buttons.push_back ({ t, bx, bw, f });
		bx += bw + 6;
	};
	if (_bpm > 0) {
		add ("\u00f7 2", [this] () { _bpm /= 2; queue_draw (); });
		add ("\u00d7 2", [this] () { _bpm *= 2; queue_draw (); });
		add (_("Apply Region Tempo to Project"), [this] () {
			if (std::shared_ptr<Region> q = _region.lock ()) {
				_editor.logic_set_tempo_at (q->position (), _bpm);
				queue_draw ();
			}
		});
		if (std::dynamic_pointer_cast<AudioRegion> (r)) {
			add (_("Apply Project Tempo to Region"), [this] () { _editor.logic_fit_tempo (_region.lock (), _bpm); });
		}
		add (_("Align Downbeat to Project"), [this] () { _editor.logic_align_downbeat (_region.lock (), _first); });
	}
	add (_("Analyze Again"), [this] () { set_region (_region.lock ()); });
	for (size_t i = 0; i < _buttons.size (); ++i) {
		fill_rounded (cr, _buttons[i].x, 40, _buttons[i].w, 24, 5, _hover == (int) i ? 0x404040ff : 0x333333ff);
		text (cr, _buttons[i].text, _buttons[i].x + _buttons[i].w / 2, 52, 12, fg_text, Center);
	}

	cairo_save (cr);
	rounded (cr, x0, y0, ww, hh, 6);
	cairo_clip (cr);
	fill_rect (cr, x0, y0, ww, hh, 0x101b16ff);
	/* beats of the region */
	if (_bpm > 0) {
		const double beat = 60 / _bpm;
		int          k    = 0;
		for (double t = _first; t < secs; t += beat, ++k) {
			const double bxx = x0 + t / secs * ww;
			fill_rect (cr, bxx, y0, 1, k % 4 ? 12 : hh, k % 4 ? 0xffffff50 : 0x3b7cf5b0);
			if (k % 4 == 0 && beat * 4 / secs * ww > 24) {
				text (cr, string_compose ("%1", k / 4 + 1), bxx + 4, y0 + 8, 10.5, 0xb8cdf2ff);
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
	for (double t : _onsets) {
		fill_rect (cr, x0 + t / secs * ww, y0 + hh - 16, 1, 16, 0xffd24aff);
	}
	fill_rect (cr, _head, y0, 1, hh, 0xe8e8e8ff);
	cairo_restore (cr);
}

bool
SmartTempo::on_button_press_event (GdkEventButton* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	editor_unfocus ();
	if (ev->type != GDK_BUTTON_PRESS || ev->button != 1) {
		return true;
	}
	if (y > 40 && y < 64) {
		for (auto const& b : _buttons) {
			if (x >= b.x && x < b.x + b.w) {
				const std::function<void ()> run = b.run;
				run ();
				break;
			}
		}
		return true;
	}
	std::shared_ptr<Region> r = _region.lock ();
	if (r && y > 74 && _editor.session ()) {
		const double u = limit ((x - 12) / std::max (1., design_width () - 24), 0, 1);
		if (ev->state & GDK_MOD1_MASK) {
			_first = u * r->length_samples () / r->session ().sample_rate (); /* set the downbeat */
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
	if (ev->y / scale () > 40 && ev->y / scale () < 64) {
		for (size_t i = 0; i < _buttons.size (); ++i) {
			if (ev->x / scale () >= _buttons[i].x && ev->x / scale () < _buttons[i].x + _buttons[i].w) {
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
