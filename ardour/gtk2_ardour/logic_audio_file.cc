/*
 * OpenLogic - Audio File Editor, the tab File of the audio editors
 *
 * The file itself is never written: what changes is the part of it that the
 * region uses, and what the region does with it.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include <windows.h>
#include <shellapi.h>

#include "pbd/stateful_diff_command.h"

#include "ardour/audioregion.h"
#include "ardour/audiosource.h"
#include "ardour/file_source.h"
#include "ardour/flex.h"
#include "ardour/playlist.h"
#include "ardour/region_factory.h"
#include "ardour/session.h"

#include "editor.h"
#include "logic_audio_file.h"
#include "logic_panels.h"
#include "logic_dialogs.h"
#include "logic_editors.h"
#include "logic_menus.h"
#include "logic_notes.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

static const double small_h = 26, ruler_h = 20, row_h = 19, side_w = 52;
static const Color  c_transient = 0xf09a37ff;

FileView::FileView (Editor& e)
	: Area (-1, 100)
	, _editor (e)
{
	_timer = Timers::smooth_connect (sigc::mem_fun (*this, &FileView::follow));
}

FileView::~FileView ()
{
	_timer.disconnect ();
}

Session*
FileView::session () const
{
	return _editor.session ();
}

std::shared_ptr<AudioSource>
FileView::source (uint32_t n) const
{
	RegionPtr r = region ();
	return r && n < r->n_channels () ? r->audio_source (n) : std::shared_ptr<AudioSource> ();
}

double
FileView::length () const
{
	std::shared_ptr<AudioSource> s = source (0);
	return s ? std::max<double> (1, s->length ().samples ()) : 1;
}

double
FileView::x_of (double s) const
{
	return side_w + (s - _left) / _spp;
}

double
FileView::sample_at (double x) const
{
	return limit (_left + (x - side_w) * _spp, 0, length ());
}

double
FileView::body_h () const
{
	return std::max (10., design_height () - small_h - ruler_h - 2 * row_h);
}

void
FileView::clamp ()
{
	const double w = std::max (50., design_width () - side_w);
	_spp  = limit (_spp, 1, std::max (1., length () / w));
	_left = limit (_left, 0, std::max (0., length () - w * _spp));
}

void
FileView::set_region (std::shared_ptr<Region> r)
{
	RegionPtr a = std::dynamic_pointer_cast<AudioRegion> (r);
	if (a == region ()) {
		return;
	}
	/* the same file stays where it was */
	const bool same = a && region () && a->audio_source (0) == region ()->audio_source (0);
	_region = a;
	_grab   = Nothing;
	if (!same) {
		_placed = false;
		_from = _to = 0;
	}
	_state = 0;
	queue_draw ();
}

void
FileView::poll ()
{
	RegionPtr r = region ();
	if (!r || !session ()) {
		return;
	}
	if (!_placed && get_mapped () && design_width () > side_w + 50) {
		_spp    = 1e9;
		_left   = 0;
		_placed = true;
		clamp ();
		select_region ();
		Zoomed ();
	}
	if (_grab == Nothing) {
		_start  = r->start ().samples ();
		_end    = _start + r->length_samples ();
		_anchor = _start + (r->sync_position ().samples () - r->position_sample ());
	}
	size_t h = 1;
	mix (h, _start);
	mix (h, _end);
	mix (h, _anchor);
	mix (h, r->name ());
	mix (h, r->scale_amplitude ());
	mix (h, length ());
	mix (h, _with_transients && Flex::analysis (r));
	if (h != _state) {
		_state = h;
		queue_draw ();
	}
}

/** the playhead, with each frame */
void
FileView::follow ()
{
	RegionPtr r = region ();
	if (!r || !session () || session ()->deletion_in_progress () || !get_mapped ()) {
		return;
	}
	const double at = (double) _editor.playhead_cursor_sample () - r->position_sample () + r->start ().samples (), w = design_width ();
	const bool   in = at >= _start && at <= _end;
	if (in && _catch && _grab == Nothing && session ()->transport_rolling () && (x_of (at) > w || x_of (at) < side_w)) {
		_left = at;
		clamp ();
		queue_draw ();
	}
	double x = in ? rint (x_of (at) * scale ()) / scale () : -10;
	if (x < side_w || x > w) {
		x = -10;
	}
	if (x != _line) {
		draw_part (_line - 2, 5);
		draw_part (x - 2, 5);
		_line = x;
	}
}

void
FileView::set_zoom (double v)
{
	const double w = std::max (50., design_width () - side_w), mid = _left + w / 2 * _spp, all = std::max (1., length () / w);
	_spp  = pow (all, 1 - limit (v, 0, 1));
	_left = mid - w / 2 * _spp;
	clamp ();
	queue_draw ();
}

double
FileView::zoom () const
{
	const double all = std::max (1.01, length () / std::max (50., design_width () - side_w));
	return limit (1 - log (std::max (1., _spp)) / log (all), 0, 1);
}

void
FileView::set_height_zoom (double v)
{
	_tall = pow (16, limit (v, 0, 1));
	queue_draw ();
}

/* ---- transients ---- */

void
FileView::set_transients (bool yn)
{
	_with_transients = yn;
	queue_draw ();
}

void
FileView::more_transients (int step)
{
	_part            = limit (_part + step * .1, .1, 1);
	_with_transients = true;
	queue_draw ();
}

/** in order, the strongest ones */
std::vector<double>
FileView::marks ()
{
	RegionPtr                           r = region ();
	std::shared_ptr<FlexAnalysis const> a = r ? Flex::analysis (r) : std::shared_ptr<FlexAnalysis const> ();
	std::shared_ptr<AudioSource>        s = source (0);
	if (!a || !s) {
		return std::vector<double> ();
	}
	const std::string key = string_compose ("%1 %2 %3 %4", s->id (), a->from, a->until, a->transients.size ()) + std::to_string (_part);
	if (key != _marks_key) {
		_marks_key = key;
		std::vector<std::pair<float, double> > v;
		const samplecnt_t                      n = session ()->sample_rate () / 40;
		for (samplepos_t t : a->transients) {
			PeakData p = { 0, 0 };
			if (t < s->length ().samples ()) {
				s->read_peaks (&p, 1, t, std::min<samplecnt_t> (n, s->length ().samples () - t), n);
			}
			v.push_back ({ std::max (p.max, -p.min), t });
		}
		std::sort (v.begin (), v.end (), [] (std::pair<float, double> const& x, std::pair<float, double> const& y) { return x.first > y.first; });
		v.resize ((size_t) ceil (v.size () * _part));
		_marks.clear ();
		for (auto const& i : v) {
			_marks.push_back (i.second);
		}
		std::sort (_marks.begin (), _marks.end ());
	}
	return _marks;
}

void
FileView::next_transient (int way)
{
	const std::vector<double> v = marks ();
	if (v.empty ()) {
		return;
	}
	/* from one to the next */
	size_t i = 0;
	if (way > 0) {
		i = std::upper_bound (v.begin (), v.end (), _from) - v.begin ();
	} else {
		i = std::lower_bound (v.begin (), v.end (), _from) - v.begin ();
		if (!i) {
			return;
		}
		--i;
	}
	if (i < v.size ()) {
		select (v[i], i + 1 < v.size () ? v[i + 1] : _end);
	}
}

/* ---- selection ---- */

void
FileView::select (double from, double to)
{
	_from = limit (std::min (from, to), 0, length ());
	_to   = limit (std::max (from, to), 0, length ());
	queue_draw ();
}

void
FileView::select_all ()
{
	select (0, length ());
}

void
FileView::select_region ()
{
	if (RegionPtr r = region ()) {
		select (r->start ().samples (), r->start ().samples () + r->length_samples ());
	}
}

/** the audio stays at its place in the project */
void
FileView::trim (double start, double end)
{
	RegionPtr r = region ();
	if (!r || end - start < 16) {
		return;
	}
	const samplepos_t p = r->position_sample () + (samplepos_t) rint (start) - r->start ().samples ();
	if (p < 0) {
		notice (_("The region would begin before the start of the project"));
		return;
	}
	_editor.begin_reversible_command (_("Change Region Borders"));
	r->clear_changes ();
	r->trim_to (timepos_t (p), timecnt_t ((samplecnt_t) rint (end - start), timepos_t (p)));
	session ()->add_command (new StatefulDiffCommand (r));
	_editor.commit_reversible_command ();
	_state = 0;
}

void
FileView::region_from_selection ()
{
	if (any_selected ()) {
		trim (_from, _to);
	}
}

/** another region with what is selected, after the last one of its track */
void
FileView::create_region ()
{
	RegionPtr                 r  = region ();
	std::shared_ptr<Playlist> pl = r ? r->playlist () : std::shared_ptr<Playlist> ();
	if (!pl || !any_selected ()) {
		return;
	}
	std::string name;
	RegionFactory::region_name (name, r->name (), false);
	PropertyList p;
	p.add (Properties::start, timepos_t ((samplepos_t) _from));
	p.add (Properties::length, timecnt_t ((samplecnt_t) (_to - _from)));
	p.add (Properties::name, name);
	p.add (Properties::whole_file, false);
	std::shared_ptr<Region> neu = RegionFactory::create (r->sources (), p, true);
	if (!neu) {
		return;
	}
	timepos_t at = pl->get_extent ().second;
	_editor.begin_reversible_command (_("Create Region"));
	pl->clear_changes ();
	pl->add_region (neu, at);
	session ()->add_command (new StatefulDiffCommand (pl));
	_editor.commit_reversible_command ();
}

/** what is selected, or the region */
void
FileView::audition ()
{
	RegionPtr r = region ();
	if (!r || !session ()) {
		return;
	}
	if (session ()->is_auditioning ()) {
		session ()->cancel_audition ();
		return;
	}
	const double a = any_selected () ? _from : _start, b = any_selected () ? _to : _end;
	PropertyList p;
	p.add (Properties::start, timepos_t ((samplepos_t) a));
	p.add (Properties::length, timecnt_t ((samplecnt_t) std::max (16., b - a)));
	p.add (Properties::name, r->name ());
	std::shared_ptr<AudioRegion> k = std::dynamic_pointer_cast<AudioRegion> (RegionFactory::create (r->sources (), p, false));
	if (k) {
		k->set_scale_amplitude (r->scale_amplitude ());
		k->set_position (timepos_t (0));
		session ()->audition_region (k);
	}
}

/* ---- paint ---- */

void
FileView::wave (cairo_t* cr, double x, double y, double w, double h, double from, double spp, double zoom, Color col, std::vector<std::vector<float> >& keep, std::string& key)
{
	RegionPtr      r     = region ();
	const uint32_t chans = std::max<uint32_t> (1, r->n_channels ());
	const int      n     = std::max (1, (int) floor (w * scale ()));
	const double   per   = spp / scale ();
	char           buf[128];
	snprintf (buf, sizeof (buf), "%s %d %.1f %.4f %.0f", source (0) ? source (0)->id ().to_s ().c_str () : "", n, from, per, length ());
	if (key != buf || keep.size () != chans) {
		key = buf;
		keep.assign (chans, std::vector<float> (n * 2, 0.f));
		const samplepos_t     a   = (samplepos_t) from;
		const samplecnt_t     cnt = std::min<double> (length () - a, ceil (n * per));
		const samplecnt_t     got = std::min<samplecnt_t> (n, (samplecnt_t) floor (cnt / per));
		std::vector<PeakData> p (n + 1);
		for (uint32_t c = 0; c < chans && got > 0; ++c) {
			std::fill (p.begin (), p.end (), PeakData { 0, 0 });
			if (std::shared_ptr<AudioSource> s = source (c)) {
				s->read_peaks (&p[0], got, a, cnt, per);
			}
			for (samplecnt_t i = 0; i < got; ++i) {
				keep[c][2 * i]     = p[i].min;
				keep[c][2 * i + 1] = p[i].max;
			}
		}
	}
	const double lane = h / chans;
	set_color (cr, col);
	for (uint32_t c = 0; c < chans; ++c) {
		const double mid = y + lane * (c + .5), amp = lane * .47;
		auto         v   = [&] (float s) { return limit (s * zoom, -1, 1) * amp; };
		cairo_move_to (cr, x, mid);
		for (int i = 0; i < n; ++i) {
			cairo_line_to (cr, x + i / scale (), mid - v (keep[c][2 * i + 1]) - .4);
		}
		for (int i = n - 1; i >= 0; --i) {
			cairo_line_to (cr, x + i / scale (), mid - v (keep[c][2 * i]) + .4);
		}
		cairo_close_path (cr);
		cairo_fill (cr);
	}
}

void
FileView::paint (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x222222ff);
	RegionPtr r = region ();
	if (!r || !source (0) || w < side_w + 60 || h < small_h + ruler_h + 2 * row_h + 20) {
		return;
	}
	clamp ();
	const double bw = w - side_w, y0 = small_h + ruler_h, bh = body_h (), all = length ();

	/* the whole file, with a frame round what is seen below */
	fill_rect (cr, side_w, 0, bw, small_h, 0x2b2b2bff);
	fill_rect (cr, side_w + _start / all * bw, 0, (_end - _start) / all * bw, small_h, 0x305c8dff);
	wave (cr, side_w, 1, bw, small_h - 2, 0, all / bw, 1, 0xd8d8d8ff, _small, _small_key);
	const double fx = side_w + _left / all * bw, fw = std::min (bw, bw * _spp / all * bw);
	cairo_set_line_width (cr, 1.5);
	rounded (cr, fx + .75, .75, std::max (6., fw - 1.5), small_h - 1.5, 3);
	set_color (cr, 0xffffffc0);
	cairo_stroke (cr);

	/* samples */
	fill_rect (cr, side_w, small_h, bw, ruler_h, 0x222222ff);
	double step = pow (10, ceil (log10 (std::max (1., _spp * 90))));
	for (double k : { .5, .2 }) {
		if (step * k / _spp >= 90) {
			step *= k;
		}
	}
	for (double s = ceil (_left / step) * step; x_of (s) < w; s += step) {
		std::string n = std::to_string ((long long) s);
		for (int i = (int) n.size () - 3; i > 0; i -= 3) {
			n.insert (i, ",");
		}
		fill_rect (cr, rint (x_of (s)), small_h + ruler_h - 7, 1, 7, 0x777777ff);
		text (cr, n, rint (x_of (s)) + 4, small_h + ruler_h / 2, 10.5, 0xbbbbbbff, Left, 300, 0, Tabular);
	}
	for (double s = ceil (_left / step * 5) * step / 5; x_of (s) < w; s += step / 5) {
		fill_rect (cr, rint (x_of (s)), small_h + ruler_h - 3, 1, 3, 0x5a5a5aff);
	}

	/* the waveform */
	cairo_save (cr);
	cairo_rectangle (cr, side_w, y0, bw, bh);
	cairo_clip (cr);
	fill_rect (cr, side_w, y0, bw, bh, 0x333333ff);
	const uint32_t chans = std::max<uint32_t> (1, r->n_channels ());
	if (any_selected ()) {
		fill_rect (cr, x_of (_from), y0, std::max (1., (_to - _from) / _spp), bh, 0x4d6f94ff);
	} else if (_from > 0) {
		fill_rect (cr, rint (x_of (_from)), y0, 1, bh, 0xffffffa0);
	}
	for (uint32_t c = 0; c < chans; ++c) {
		const double mid = rint (y0 + bh / chans * (c + .5));
		fill_rect (cr, side_w, mid, bw, 1, 0xffffff28);
		if (c) {
			fill_rect (cr, side_w, rint (y0 + bh / chans * c), bw, 1, 0x111111ff);
		}
	}
	wave (cr, side_w, y0, bw, bh, _left, _spp, _tall, 0xf2f2f2ff, _peaks, _peaks_key);
	if (_with_transients) {
		const std::vector<double> v = marks ();
		cairo_save (cr);
		const double dash[] = { 4, 3 };
		cairo_set_dash (cr, dash, 2, 0);
		cairo_set_line_width (cr, 1);
		set_color (cr, c_transient);
		for (double m : v) {
			const double x = rint (x_of (m)) + .5;
			if (x >= side_w && x < w) {
				cairo_move_to (cr, x, y0);
				cairo_line_to (cr, x, y0 + bh);
			}
		}
		cairo_stroke (cr);
		cairo_restore (cr);
		if (v.empty () && Flex::busy ()) {
			text (cr, _("Analyzing transients\u2026"), side_w + bw / 2, y0 + 14, 12, 0xbbbbbbff, Center);
		}
	}
	fill_rect (cr, _line, y0, 1, bh, 0xe8e8e8ff);
	cairo_restore (cr);

	/* 100 to -100 in each channel */
	const double lane = bh / chans;
	for (uint32_t c = 0; c < chans; ++c) {
		const double mid = y0 + lane * (c + .5);
		const int    by  = lane > 230 ? 20 : lane > 90 ? 50 : 100;
		for (int k = -100; k <= 100; k += by) {
			const double y = limit (mid - k / 100. * lane * .47, y0 + 6, y0 + bh - 6);
			char         buf[16];
			snprintf (buf, sizeof (buf), "%g", rint (k / _tall * 10) / 10);
			text (cr, buf, side_w - 9, y, 10, 0x9a9a9aff, Right, 300, 0, Tabular);
			fill_rect (cr, side_w - 5, rint (y), 5, 1, 0x666666ff);
		}
	}

	/* the region and its anchor */
	double y = y0 + bh;
	text (cr, _("Region"), side_w - 7, y + row_h / 2, 10.5, 0xbbbbbbff, Right);
	text (cr, _("Anchor"), side_w - 7, y + row_h * 1.5, 10.5, 0xbbbbbbff, Right);
	fill_rect (cr, 0, y, w, 1, 0x111111ff);
	fill_rect (cr, 0, y + row_h, w, 1, 0x111111ff);
	cairo_save (cr);
	cairo_rectangle (cr, side_w, y, bw, 2 * row_h);
	cairo_clip (cr);
	const double a = x_of (_start), b = x_of (_end), l = std::max (a, side_w - 10.), e = std::min (b, w + 10);
	if (e > l) {
		fill_rounded (cr, l, y + 2, e - l, row_h - 3, 3, 0x366eabff);
		text (cr, r->name (), std::max (a, side_w) + 7, y + row_h / 2, 11, 0xffffffff, Left, 400, std::max (1., e - std::max (a, side_w) - 12));
	}
	const double ax = rint (x_of (_anchor)) + .5;
	cairo_move_to (cr, ax - 5.5, y + 2 * row_h - 4);
	cairo_line_to (cr, ax, y + row_h + 4);
	cairo_line_to (cr, ax + 5.5, y + 2 * row_h - 4);
	cairo_close_path (cr);
	set_color (cr, c_transient);
	cairo_fill (cr);
	cairo_restore (cr);
	fill_rect (cr, side_w - 1, small_h, 1, h, 0x111111ff);
}

/* ---- pointer ---- */

FileView::Grab
FileView::grab_at (double x, double y) const
{
	const double rows = small_h + ruler_h + body_h ();
	if (x < side_w) {
		return Nothing;
	}
	if (y < small_h) {
		return Overview;
	}
	if (y < rows) {
		return Selecting;
	}
	if (y >= rows + row_h) {
		return Anchor;
	}
	const double a = x_of (_start), b = x_of (_end);
	return fabs (x - a) < 6 ? RegionStart : fabs (x - b) < 6 ? RegionEnd : x > a && x < b ? RegionBody : Nothing;
}

bool
FileView::on_button_press_event (GdkEventButton* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	editor_unfocus ();
	if (ev->button != 1 || !region ()) {
		return true;
	}
	if (ev->type == GDK_2BUTTON_PRESS) {
		const std::vector<double> v = _with_transients ? marks () : std::vector<double> ();
		_grab = Nothing;
		if (v.empty ()) {
			select_region ();
		} else {
			/* between two transients */
			const double s = sample_at (x);
			auto         i = std::upper_bound (v.begin (), v.end (), s);
			select (i == v.begin () ? _start : *(i - 1), i == v.end () ? _end : *i);
		}
		return true;
	}
	if (ev->type != GDK_BUTTON_PRESS) {
		return true;
	}
	_grab = grab_at (x, y);
	_gx   = sample_at (x);
	switch (_grab) {
		case Selecting:
			if (ev->state & GDK_SHIFT_MASK) {
				/* the nearest end moves */
				_gx = fabs (_gx - _from) < fabs (_gx - _to) ? _to : _from;
				select (_gx, sample_at (x));
			} else {
				select (_gx, _gx);
			}
			break;
		case RegionBody:
			select_region ();
			_grab = Nothing;
			break;
		default:
			break;
	}
	if (_grab == Overview || _grab == Anchor) {
		GdkEventMotion m = GdkEventMotion ();
		m.x              = ev->x;
		m.y              = ev->y;
		on_motion_notify_event (&m);
	}
	return true;
}

bool
FileView::on_motion_notify_event (GdkEventMotion* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale (), s = sample_at (x);
	if (ev->window) {
		gdk_event_request_motions (ev);
	}
	switch (_grab) {
		case Selecting:
			select (_gx, s);
			return true;
		case Overview:
			_left = (x - side_w) / std::max (1., design_width () - side_w) * length () - (design_width () - side_w) / 2 * _spp;
			clamp ();
			break;
		case RegionStart:
			_start = std::min (s, _end - 16);
			break;
		case RegionEnd:
			_end = std::max (s, _start + 16);
			break;
		case Anchor:
			_anchor = limit (s, _start, _end);
			break;
		default: {
			const Grab g = grab_at (x, y);
			if (get_window ()) {
				GdkCursor* c = gdk_cursor_new (g == RegionStart || g == RegionEnd ? GDK_SB_H_DOUBLE_ARROW : GDK_LEFT_PTR);
				gdk_window_set_cursor (get_window ()->gobj (), c);
				gdk_cursor_unref (c);
			}
			return true;
		}
	}
	queue_draw ();
	return true;
}

bool
FileView::on_button_release_event (GdkEventButton*)
{
	const Grab was = _grab;
	RegionPtr  r   = region ();
	_grab          = Nothing;
	if (r && (was == RegionStart || was == RegionEnd)) {
		trim (_start, _end);
	} else if (r && was == Anchor) {
		/* the sync position of Ardour: what snaps when the region moves */
		_editor.begin_reversible_command (_("Anchor"));
		r->clear_changes ();
		if (_anchor > _start) {
			r->set_sync_position (r->position () + timecnt_t ((samplecnt_t) (_anchor - _start)));
		} else {
			r->clear_sync_position ();
		}
		session ()->add_command (new StatefulDiffCommand (r));
		_editor.commit_reversible_command ();
	}
	return true;
}

bool
FileView::on_scroll_event (GdkEventScroll* ev)
{
	const double way = ev->direction == GDK_SCROLL_UP || ev->direction == GDK_SCROLL_LEFT ? -1 : 1;
	if (ev->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK)) {
		const double x = ev->x / scale (), at = sample_at (x);
		_spp *= way < 0 ? 1 / 1.25 : 1.25;
		_left = at - (x - side_w) * _spp;
		clamp ();
		Zoomed ();
	} else {
		_left += way * 60 * _spp;
		clamp ();
	}
	queue_draw ();
	return true;
}

/* ---- with its bar ---- */

FileEditor::FileEditor (Editor& e)
	: _editor (e)
	, _bar (40, 12, 12, 9)
	, _view (e)
{
	_bar.set_background (0x262626ff);
	_menus = _bar.add (new Group (Group::Segments));
	_menus->add_text (_("Audio File"), "", [this] () { file_menu (); }, true);
	_menus->add_text (_("Edit"), "", [this] () { edit_menu (); }, true);
	_menus->add_text (_("Functions"), "", [this] () { functions_menu (); }, true);
	_menus->add_text (_("View"), "", [this] () { view_menu (); }, true);
	_transients = _bar.add (new Group (Group::Segments));
	_transients->add ("onda", _("Transient Editing Mode\nShows the transients of the file."), [this] () { _view.set_transients (!_view.transients ()); poll (); }, c_transient);
	_transients->add_text ("\u2212", _("Fewer transients"), [this] () { _view.more_transients (-1); poll (); }, false, 24);
	_transients->add_text ("+", _("More transients"), [this] () { _view.more_transients (1); poll (); }, false, 24);
	_catch = _bar.add (new Group (Group::Segments));
	_catch->add ("catch", _("Catch Playhead"), [this] () {
		_catch->set_active (0, !_catch->get_active (0));
		_view.set_catch (_catch->get_active (0));
	}, 0x025ca1ff);
	_catch->set_active (0, true);
	_bar.add_space ();
	_listen = _bar.add (new Group (Group::Segments));
	_listen->add ("altavoz", _("Preview\nPlays what is selected."), [this] () { _view.audition (); poll (); }, 0x025ca1ff);
	_tall = _bar.add (new Slider (Slider::Zoom, _("Vertical Zoom"), "flechasv"));
	_tall->set_value (0);
	_tall->Moved.connect ([this] (double v) { _view.set_height_zoom (v); });
	_wide = _bar.add (new Slider (Slider::Zoom, _("Horizontal Zoom"), "flechash"));
	_wide->set_value (0);
	_wide->Moved.connect ([this] (double v) { _view.set_zoom (v); });
	_view.Zoomed.connect (sigc::track_obj ([this] () { _wide->set_value (_view.zoom ()); }, *this));
	pack_start (_bar, false, false);
	pack_start (_view, true, true);
	_bar.show ();
	_view.show ();
}

void
FileEditor::set_region (std::shared_ptr<Region> r)
{
	_view.set_region (r);
	poll ();
}

void
FileEditor::poll ()
{
	_view.poll ();
	_transients->set_active (0, _view.transients ());
	_listen->set_active (0, _editor.session () && _editor.session ()->is_auditioning ());
}

void
FileEditor::file_menu ()
{
	Gtk::Menu*                                 m = fresh (_menu);
	std::shared_ptr<AudioRegion>               r = _view.region ();
	std::shared_ptr<FileSource>                f = r ? std::dynamic_pointer_cast<FileSource> (r->audio_source (0)) : std::shared_ptr<FileSource> ();
	const std::string                          path = f ? f->path () : std::string ();
	item (*m, _("Show in Explorer"), [path] () {
		gchar* arg = g_strdup_printf ("/select,\"%s\"", path.c_str ());
		gunichar2* w = g_utf8_to_utf16 (arg, -1, 0, 0, 0);
		ShellExecuteW (0, L"open", L"explorer.exe", (wchar_t*) w, 0, SW_SHOWNORMAL);
		g_free (w);
		g_free (arg);
	}, !path.empty ());
	separator (*m);
	action_item (*m, "Region", "export-region", _("Save Region As\u2026"));
	_menus->menu_below (*m, _menus->left_of (0));
}

void
FileEditor::edit_menu ()
{
	Gtk::Menu* m   = fresh (_menu);
	const bool any = _view.any_selected ();
	action_item (*m, "Editing", "undo", _("Undo"));
	action_item (*m, "Editing", "redo", _("Redo"));
	separator (*m);
	item (*m, _("Select All"), [this] () { _view.select_all (); });
	item (*m, _("Select Previous Transient"), [this] () { _view.next_transient (-1); });
	item (*m, _("Select Next Transient"), [this] () { _view.next_transient (1); });
	separator (*m);
	item (*m, _("Region \u2192 Selection"), [this] () { _view.select_region (); });
	item (*m, _("Selection \u2192 Region"), [this] () { _view.region_from_selection (); }, any);
	item (*m, _("Create Region"), [this] () { _view.create_region (); }, any);
	_menus->menu_below (*m, _menus->left_of (1));
}

void
FileEditor::functions_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	action_item (*m, "Region", "normalize-region", _("Normalize"));
	action_item (*m, "Region", "reverse-region", _("Reverse"));
	separator (*m);
	action_item (*m, "Editor", "logic-remove-silence", _("Remove Silence\u2026"));
	_menus->menu_below (*m, _menus->left_of (2));
}

void
FileEditor::view_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	check_item (*m, _("Catch Playhead"), _catch->get_active (0), [this] () {
		_catch->set_active (0, !_catch->get_active (0));
		_view.set_catch (_catch->get_active (0));
	});
	check_item (*m, _("Transients"), _view.transients (), [this] () { _view.set_transients (!_view.transients ()); poll (); });
	separator (*m);
	item (*m, _("Zoom to Fit"), [this] () { _view.set_zoom (0); _wide->set_value (0); });
	_menus->menu_below (*m, _menus->left_of (3));
}

} // namespace Logic
