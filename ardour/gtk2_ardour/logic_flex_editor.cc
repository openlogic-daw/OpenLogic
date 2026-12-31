/*
 * OpenLogic - the editor of Flex Time and Flex Pitch
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdio>

#include "ardour/audio_track.h"
#include "ardour/audioregion.h"
#include "ardour/region_factory.h"
#include "ardour/session.h"
#include "ardour/tempo.h"

#include "editor.h"
#include "logic_flex.h"
#include "logic_menus.h"
#include "logic_notes.h"
#include "logic_panels.h"
#include "region_selection.h"
#include "route_time_axis.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

/* one editor only: the vertical zoom changes the height of its keys */
static double       key_h  = 16;
static const double scale_w = 38;
static const double side_w = 230, keys_w = 46, ruler_h = 22, title_h = 17;
/* rows of the inspector of the notes */
static const double y_quant = 90, y_strength = 123, y_scale = 180, y_correct = 240, y_gain = 290;

struct FlexGrid {
	char const* name;
	double      beats;
};
static FlexGrid const grids[] = {
	{ N_("Off"), 0 },
	{ "1/1 Note", 4 }, { "1/2 Note", 2 }, { "1/4 Note", 1 }, { "1/8 Note", .5 }, { "1/16 Note", .25 }, { "1/32 Note", .125 }, { "1/64 Note", .0625 },
	{ "1/4 Triplet (1/6)", 2 / 3. }, { "1/8 Triplet (1/12)", 1 / 3. }, { "1/16 Triplet (1/24)", 1 / 6. }, { "1/32 Triplet (1/48)", 1 / 12. }
};
static const int n_grids = sizeof (grids) / sizeof (grids[0]);

static NoteScale const* const scales   = note_scales;
static int const&             n_scales = n_note_scales;

static bool
black_key (int n)
{
	n %= 12;
	return n == 1 || n == 3 || n == 6 || n == 8 || n == 10;
}

static void
paint_slider (cairo_t* cr, double x, double y, double w, double p)
{
	p = limit (p, 0, 1);
	fill_rounded (cr, x, y + 7, w, 4, 2, 0x444444ff);
	fill_rounded (cr, x, y + 7, std::max (4., w * p), 4, 2, 0x3b7cf5ff);
	fill_rounded (cr, x + p * (w - 19), y + 3, 19, 14, 7, 0x00000060);
	fill_rounded (cr, x + p * (w - 19), y + 2, 19, 14, 7, 0xf1f1f1ff);
}

FlexView::FlexView (Editor& e)
	: Area (-1, 100)
	, _editor (e)
	, _marks (e)
	, _edit (e)
{
	_timer = Timers::smooth_connect (sigc::mem_fun (*this, &FlexView::follow));
}

FlexView::~FlexView ()
{
	_timer.disconnect ();
}

Session*
FlexView::session () const
{
	return _editor.session ();
}

bool
FlexView::pitch () const
{
	std::shared_ptr<Track> t = _track.lock ();
	return t && flex_track (t).pitch ();
}

double
FlexView::left () const
{
	return pitch () ? side_w + keys_w : scale_w;
}

double
FlexView::y_of (double key) const
{
	return body_y () + (_top - key + .5) * key_h;
}

double
FlexView::heard_at (RegionPtr r, double sample)
{
	return sample - r->position_sample () + r->start ().samples ();
}

double
FlexView::sample_of (RegionPtr r, double heard)
{
	return heard - r->start ().samples () + r->position_sample ();
}

std::vector<FlexState::Note>
FlexView::notes (RegionPtr r)
{
	std::shared_ptr<FlexState const> f = r->flex ();
	if (!f->notes.empty ()) {
		return f->notes;
	}
	std::shared_ptr<FlexAnalysis const> a = Flex::analysis (r);
	return a ? f->rested (a->notes) : std::vector<Note> ();
}

/** notes that sound in the region: it may have been cut */
static bool
inside (std::shared_ptr<AudioRegion> const& r, FlexState::Note const& n)
{
	const samplepos_t a = r->start ().samples ();
	return n.end > a && n.at < a + r->length_samples ();
}

/* ---- view ---- */

void
FlexView::set_track (std::shared_ptr<Track> t, std::shared_ptr<Region> r)
{
	if (_track.lock () != t) {
		_edit.finish (_("Flex"));
		_marks.release ();
		_grab = Nothing;
		_selected.clear ();
		_waves.clear ();
		_hover = Hit ();
		_track  = t;
		_placed = _found = false;
	}
	_focus = r;
	if (r && t) {
		/* the region that has been chosen can be seen */
		const double w = std::max (100., design_width () - left ()), a = r->position_sample (), b = a + r->length_samples ();
		if (_placed && (b < _left || a > _left + w * _spp)) {
			_left = std::max (0., a - .05 * w * _spp);
			show_notes ();
		}
	}
	_state = 0;
	queue_draw ();
}

/** the first time that it is seen, the whole region */
void
FlexView::place ()
{
	std::shared_ptr<Region> r = _focus.lock ();
	if (_placed || !r || !get_mapped () || design_width () < left () + 100) {
		return;
	}
	const double len = r->length_samples ();
	_spp    = limit (len * 1.1 / (design_width () - left ()), 2, 20000);
	_left   = std::max (0., r->position_sample () - .05 * len);
	_placed = true;
	Zoomed ();
	queue_draw ();
}

/** up or down to the notes that are in the view */
void
FlexView::show_notes ()
{
	std::shared_ptr<Track> t = _track.lock ();
	if (!t || !pitch ()) {
		return;
	}
	double lo = 1000, hi = 0;
	for (auto const& r : flex_regions (t)) {
		for (Note const& n : notes (r)) {
			if (inside (r, n) && x_of (sample_of (r, n.end)) > left () && x_of (sample_of (r, n.at)) < design_width ()) {
				lo = std::min<double> (lo, n.key);
				hi = std::max<double> (hi, n.key);
			}
		}
	}
	if (hi > 0) {
		const double rows = std::max (4., (design_height () - body_y ()) / key_h);
		_top = limit (rint ((lo + hi) / 2 + rows / 2), rows - 1, 127);
	}
}

void
FlexView::set_zoom (double v)
{
	/* the place in the middle stays */
	const double w = std::max (1., design_width () - left ()), mid = _left + w / 2 * _spp;
	_spp  = 20000 * pow (1e-4, limit (v, 0, 1)); /* 20000 to 2 samples in a pixel */
	_left = std::max (0., mid - w / 2 * _spp);
	queue_draw ();
}

double
FlexView::zoom () const
{
	return limit (log (_spp / 20000) / log (1e-4), 0, 1);
}

void
FlexView::poll ()
{
	std::shared_ptr<Track> t = _track.lock ();
	if (!t || !session ()) {
		return;
	}
	place ();
	if (!pitch ()) {
		_found = false;
	}
	size_t h = 1;
	mix (h, t->presentation_info ().color ());
	mix (h, (int) flex_track (t).mode);
	mix (h, t->name ());
	bool known = false;
	for (auto const& r : flex_regions (t, true)) {
		std::string                      text;
		std::shared_ptr<FlexSound const> sound;
		r->flex (text, sound);
		mix (h, text);
		mix (h, r->position_sample ());
		mix (h, r->start ().samples ());
		mix (h, r->length_samples ());
		mix (h, r->name ());
		mix (h, r->scale_amplitude ());
		if (!text.empty ()) {
			const bool yes = Flex::analysis (r) != 0;
			mix (h, yes);
			known = known || yes;
		}
	}
	for (auto const& v : _editor.get_selection ().regions) {
		mix (h, v->region ().get ());
	}
	if (h != _state) {
		if (_placed && !_found && known && pitch ()) {
			/* the notes have just been found */
			show_notes ();
			_found = true;
		}
		_state = h;
		queue_draw ();
	}
}

void
FlexView::follow ()
{
	if (!session () || session ()->deletion_in_progress () || !get_mapped ()) {
		return;
	}
	const double w = design_width (), now = _editor.playhead_cursor_sample ();
	if (_catch && _grab == Nothing && session ()->transport_rolling () && (x_of (now) > w || x_of (now) < left ())) {
		_left = std::max (0., now - 10 * _spp);
		queue_draw ();
	}
	double x = rint (x_of (now) * scale ()) / scale ();
	if (x < left () || x > w) {
		x = -10;
	}
	if (x != _line) {
		draw_part (_line - 2, 5);
		draw_part (x - 2, 5);
		_line = x;
	}
}

/* ---- what is below the pointer ---- */

FlexView::RegionPtr
FlexView::region_at (double x) const
{
	std::shared_ptr<Track> t = _track.lock ();
	RegionPtr              found;
	if (t && x >= left ()) {
		const double s = sample_at (x);
		for (auto const& r : flex_regions (t, true)) {
			if (s >= r->position_sample () && s < r->position_sample () + r->length_samples () && (!found || r->layer () > found->layer ())) {
				found = r;
			}
		}
	}
	return found;
}

/* the six points: on the corners and in the middle of the edges */
static const double dot = 3.5;

FlexView::Hit
FlexView::hit (double x, double y) const
{
	Hit                    h;
	std::shared_ptr<Track> t = _track.lock ();
	if (!t || !pitch () || x < left () || y < body_y ()) {
		return h;
	}
	for (auto const& r : flex_regions (t)) {
		const std::vector<Note> all = notes (r);
		for (size_t i = 0; i < all.size (); ++i) {
			Note const&  n  = all[i];
			const double x0 = x_of (sample_of (r, n.at)), x1 = x_of (sample_of (r, n.end));
			if (x < x0 - 6 || x > x1 + 6 || !inside (r, n)) {
				continue;
			}
			const double yc = y_of (n.key + n.fine / 100), top = yc - key_h / 2, bottom = yc + key_h / 2;
			if (y < top - 7 || y > bottom + 7) {
				continue;
			}
			const bool body = x >= x0 && x <= x1 && y >= top && y <= bottom;
			/* the points only answer in the note that shows them */
			const bool shows = _hover.region == r && _hover.note == (int) i;
			Handle     k     = NoHandle;
			if (shows && x1 - x0 >= 10) {
				const double xs[] = { x0, (x0 + x1) / 2, x1 };
				for (int j = 0; j < 6; ++j) {
					if (j % 3 != 1 && x1 - x0 < 34) {
						continue; /* they would be on top of each other */
					}
					if (hypot (x - xs[j % 3], y - (j < 3 ? top : bottom)) <= 6) {
						k = (Handle) (DriftIn + j);
					}
				}
			}
			if (k != NoHandle || body || shows) {
				h.region = r;
				h.note   = i;
				h.body   = body;
				h.handle = k;
				h.edge   = !k && body && x1 - x0 > 16 ? (x - x0 < 4 ? -1 : x1 - x < 4 ? 1 : 0) : 0;
				if (k != NoHandle || body) {
					return h;
				}
			}
		}
	}
	return h;
}

/* ---- changes ---- */

std::vector<int>
FlexView::chosen (RegionPtr r, std::vector<Note> const& all) const
{
	std::vector<int> v;
	for (size_t i = 0; i < all.size (); ++i) {
		if (_selected.empty () ? inside (r, all[i]) : _selected.count (Key (r.get (), all[i].from)) > 0) {
			v.push_back (i);
		}
	}
	return v;
}

std::vector<FlexView::RegionPtr>
FlexView::targets () const
{
	std::vector<RegionPtr> v;
	std::shared_ptr<Track> t = _track.lock ();
	if (t) {
		for (auto const& r : flex_regions (t)) {
			if (!chosen (r, notes (r)).empty ()) {
				v.push_back (r);
			}
		}
	}
	return v;
}

void
FlexView::begin_notes ()
{
	_edit.begin (targets ());
}

/** always from how it was when the pointer was pressed */
void
FlexView::change (Change const& what)
{
	for (auto const& h : _edit.held) {
		FlexState f = h.base;
		if (f.notes.empty ()) {
			std::shared_ptr<FlexAnalysis const> a = Flex::analysis (h.region);
			if (!a) {
				continue;
			}
			f.notes = f.rested (a->notes);
		}
		const std::vector<int> which = chosen (h.region, f.notes);
		if (!which.empty () && what (f, which, h.region)) {
			h.region->set_flex (f);
		}
	}
	queue_draw ();
}

void
FlexView::apply (std::string const& name, Change const& what)
{
	begin_notes ();
	change (what);
	_edit.finish (name);
}

void
FlexView::select_all ()
{
	_selected.clear ();
	if (std::shared_ptr<Track> t = _track.lock ()) {
		for (auto const& r : flex_regions (t)) {
			for (Note const& n : notes (r)) {
				if (inside (r, n)) {
					_selected.insert (Key (r.get (), n.from));
				}
			}
		}
	}
	queue_draw ();
}

static bool
fits (int key, int root, int scale)
{
	return root < 0 || (scales[scale].degrees >> ((key - root + 120) % 12) & 1);
}

int
flex_nearest (float key, int root, int scale)
{
	int   best = (int) rintf (key);
	float dist = 1000;
	for (int k = best - 6; k <= best + 6; ++k) {
		if (k >= 0 && k <= 127 && fits (k, root, scale) && fabsf (k - key) <= dist) { /* the upper one if it is halfway */
			dist = fabsf (k - key);
			best = k;
		}
	}
	return best;
}

bool
FlexView::in_scale (int key) const
{
	return fits (key, _root, _scale);
}

/** the key of the scale that is nearest */
int
FlexView::nearest (float key) const
{
	return flex_nearest (key, _root, _scale);
}

void
flex_quantize (FlexState& f, std::vector<int> const& which, std::shared_ptr<AudioRegion> r, double grid, double strength)
{
	typedef FlexState::Note Note;
	const samplecnt_t least = 64;
	const size_t      count = f.notes.size ();
	std::vector<char> touch (count, 0);
	for (size_t i = 0; i + 1 < count; ++i) {
		touch[i] = f.notes[i + 1].at - f.notes[i].end < 256;
	}
	for (int i : which) {
		Note&             n   = f.notes[i];
		const samplepos_t was = f.rest_of (n.from);
		const samplecnt_t len = std::max (least, f.rest_of (n.until) - was);
		samplepos_t       at  = was;
		if (grid > 0) {
			const samplepos_t now = (samplepos_t) (was - r->start ().samples () + r->position_sample ());
			const double      b   = DoubleableBeats (timepos_t (std::max<samplepos_t> (0, now)).beats ()).to_double ();
			const samplepos_t to  = timepos_t (Beats::from_double (rint (b / grid) * grid)).samples ();
			at += (samplepos_t) rint ((to - now) * strength);
		}
		n.at  = at;
		n.end = at + len;
	}
	/* in order, and in their place: what is between them stretches */
	samplepos_t last = f.lo;
	for (size_t i = 0; i < count; ++i) {
		Note& n = f.notes[i];
		n.at    = std::min (std::max (n.at, last + (i ? least : 0)), f.end () - (samplecnt_t) (count - i) * 2 * least);
		if (i && (touch[i - 1] || f.notes[i - 1].end > n.at)) {
			f.notes[i - 1].end = n.at;
		}
		n.end = std::max (n.end, n.at + least);
		last  = n.at;
	}
	if (count) {
		f.notes.back ().end = std::min (f.notes.back ().end, f.end ());
	}
}

void
FlexView::quantize ()
{
	const double grid = grids[_q].beats, strength = _strength / 100;
	change ([grid, strength] (FlexState& f, std::vector<int> const& which, RegionPtr r) {
		flex_quantize (f, which, r, grid, strength);
		return true;
	});
}

void
FlexView::scale_quantize ()
{
	apply (_("Scale Quantize"), [this] (FlexState& f, std::vector<int> const& which, RegionPtr) {
		for (int i : which) {
			f.notes[i].key = nearest (f.notes[i].pitch);
		}
		return true;
	});
}

void
FlexView::correct (double percent)
{
	change ([percent] (FlexState& f, std::vector<int> const& which, RegionPtr) {
		for (int i : which) {
			f.notes[i].correct = percent;
			f.notes[i].fine    = f.notes[i].sung () * (1 - percent / 100);
		}
		return true;
	});
}

void
FlexView::gain (double db)
{
	change ([db] (FlexState& f, std::vector<int> const& which, RegionPtr) {
		for (int i : which) {
			f.notes[i].gain = db;
		}
		return true;
	});
}

/** The note alone, as it is now. Only while the project is stopped */
void
FlexView::preview (RegionPtr r, Note const& n)
{
	if (!session () || session ()->transport_rolling () || session ()->actively_recording ()) {
		return;
	}
	std::shared_ptr<AudioRegion> one = std::dynamic_pointer_cast<AudioRegion> (RegionFactory::create (std::shared_ptr<Region const> (r), false));
	if (!one) {
		return;
	}
	FlexState f = flex_state (r);
	Note      k = n;
	k.at  = k.from; /* a stretch says nothing about the pitch, and would take longer */
	k.end = k.until;
	f.notes.assign (1, k);
	f.marks.clear ();
	f.formant_shift = 0;
	f.extra         = 0;
	one->set_flex (f);
	one->set_flex_sound (Flex::make (one->flex_sources (), f, f.to_string (), std::shared_ptr<FlexSound const> ()));
	one->set_locked (false);
	one->set_position_locked (false);
	one->set_length (timecnt_t (k.until - k.from)); /* first, or it would end after the file */
	one->set_start (timepos_t (k.from));
	one->set_fade_in_length (64);
	one->set_fade_out_length (64);
	session ()->audition_region (one);
}

/* ---- painting ---- */

/** what is being painted, from side to side: only a strip while the playhead moves */
static std::pair<double, double>
strip (cairo_t* cr)
{
	double x0, y0, x1, y1;
	cairo_clip_extents (cr, &x0, &y0, &x1, &y1);
	return { x0 - 12, x1 + 12 };
}

void
FlexView::paint (cairo_t* cr, double w, double h)
{
	fill_rect (cr, 0, 0, w, h, 0x141618ff);
	std::shared_ptr<Track> t = _track.lock ();
	if (!t || !session () || h < body_y () + 20) {
		return;
	}
	const bool   notes = pitch ();
	const double x0 = left (), y0 = body_y ();

	cairo_save (cr);
	cairo_rectangle (cr, x0, 0, w - x0, h);
	cairo_clip (cr);
	if (notes) {
		for (int k = 0; k < 128; ++k) {
			const double y = y_of (k) - key_h / 2;
			if (y < h && y + key_h > y0) {
				fill_rect (cr, x0, std::max (y0, y), w - x0, std::min (key_h, y + key_h - y0), black_key (k) ? 0x0d0d0dff : 0x222222ff);
			}
		}
	}

	std::vector<std::pair<std::weak_ptr<AudioRegion>, std::shared_ptr<FlexWave> > > waves;
	RegionSelection const& rs = _editor.get_selection ().regions;
	for (auto const& r : flex_regions (t, true)) {
		const double a = x_of (r->position_sample ()), b = x_of (r->position_sample () + r->length_samples ());
		std::shared_ptr<FlexWave> wave;
		for (auto const& i : _waves) {
			if (i.first.lock () == r) {
				wave = i.second;
			}
		}
		if (!wave) {
			wave.reset (new FlexWave);
		}
		waves.push_back ({ r, wave });
		if (b < x0 || a > w) {
			continue;
		}
		const double left_edge = std::max (a, x0 - 8), width = std::max (1., std::min (b, w + 8) - left_edge - 1);
		const bool   sel = std::any_of (rs.begin (), rs.end (), [&] (RegionView* v) { return v->region () == r; });
		cairo_save (cr);
		cairo_rectangle (cr, left_edge, ruler_h, width, h - ruler_h);
		cairo_clip (cr);
		const Color title = sel ? 0xc4defbff : 0x2c4463ff;
		fill_rect (cr, left_edge, ruler_h, width, title_h, title);
		text (cr, r->name (), std::max (a, x0) + 7, ruler_h + title_h / 2, 11.5, sel ? 0x101a1cff : 0xd8e2ecff, Left, 400, std::max (1., b - std::max (a, x0) - 14));
		std::shared_ptr<FlexState const> f = r->flex ();
		if (f->mode == FlexState::Off) {
			fill_rect (cr, left_edge, y0, width, h - y0, sel ? 0x25405eff : 0x1c2f45ff);
			FlexWave::Look look;
			look.y      = y0;
			look.h      = h - y0;
			look.zoom   = _tall;
			look.plain  = sel ? 0xcbe4feff : 0x7ea6d0ff;
			look.marked = false;
			wave->paint (cr, r, a, std::max (a, x0), std::min (b, w), _spp, scale (), look);
		} else if (f->time ()) {
			paint_time (cr, r, *wave, w, h);
		} else {
			paint_pitch (cr, r, *wave, w, h);
		}
		cairo_restore (cr);
	}
	_waves.swap (waves);

	if (_grab == Rubber) {
		const double a = std::min (_gx, _x), b = std::max (_gx, _x), c = std::min (_gy, _y), d = std::max (_gy, _y);
		fill_rect (cr, a, c, b - a, d - c, 0x5aa5fa30);
		fill_rect (cr, a, c, b - a, 1, 0x5aa5faff);
		fill_rect (cr, a, d, b - a, 1, 0x5aa5faff);
		fill_rect (cr, a, c, 1, d - c, 0x5aa5faff);
		fill_rect (cr, b, c, 1, d - c, 0x5aa5faff);
	}
	paint_ruler (cr, w);
	const double p = rint (x_of (_editor.playhead_cursor_sample ()) * scale ()) / scale ();
	fill_rect (cr, p, 0, 1, h, session ()->actively_recording () ? 0xff4545ff : session ()->soloing () ? 0xe2b322ff : 0xe8e8e8ff);
	paint_tag (cr, w);
	cairo_restore (cr);

	if (strip (cr).first > x0) {
		/* nothing of what is on the left */
	} else if (notes) {
		paint_keys (cr, h);
		paint_side (cr, h);
	} else {
		/* 100 to -100 */
		fill_rect (cr, 0, 0, x0, h, 0x222222ff);
		fill_rect (cr, x0 - 1, 0, 1, h, 0x0c0c0cff);
		const double mid = (y0 + h) / 2, amp = (h - y0) / 2;
		const int    by  = h - y0 > 240 ? 20 : h - y0 > 110 ? 50 : 100;
		for (int k = -100; k <= 100; k += by) {
			const double y = limit (mid - k / 100. * amp, y0 + 6, h - 6);
			text (cr, std::to_string ((int) rint (k / _tall)), x0 - 8, y, 10, 0x9a9a9aff, Right, 300, 0, Tabular);
			fill_rect (cr, x0 - 5, rint (y), 4, 1, 0x666666ff);
		}
	}
}

/** 0 to 1, of the keys or of the waveform */
void
FlexView::set_height_zoom (double v)
{
	const double rows = std::max (1., design_height () - body_y ()), mid = _top - rows / 2 / key_h;
	key_h = 16 * pow (2.5, limit (v, 0, 1));
	_tall = pow (16, limit (v, 0, 1));
	_top  = limit (mid + rows / 2 / key_h, std::min (127., rows / key_h - 1), 127);
	queue_draw ();
}

/** the regions that are selected, or all, from side to side */
void
FlexView::zoom_to_fit ()
{
	std::shared_ptr<Track> t = _track.lock ();
	if (!t) {
		return;
	}
	double                 a = 1e18, b = 0;
	RegionSelection const& rs = _editor.get_selection ().regions;
	for (int any = 0; any < 2 && b <= 0; ++any) {
		for (auto const& r : flex_regions (t, true)) {
			if (any || std::any_of (rs.begin (), rs.end (), [&] (RegionView* v) { return v->region () == r; })) {
				a = std::min<double> (a, r->position_sample ());
				b = std::max<double> (b, r->position_sample () + r->length_samples ());
			}
		}
	}
	if (b > a) {
		_spp  = limit ((b - a) * 1.04 / std::max (100., design_width () - left ()), 2, 20000);
		_left = std::max (0., a - .02 * (b - a));
		Zoomed ();
		show_notes ();
		queue_draw ();
	}
}

void
FlexView::paint_ruler (cairo_t* cr, double w)
{
	const double x0 = left ();
	fill_rect (cr, x0, 0, w - x0, ruler_h, 0x222222ff);
	fill_rect (cr, x0, ruler_h - 1, w - x0, 1, 0x0c0c0cff);
	TempoMap::SharedPtr map (TempoMap::use ());
	auto                x_at = [&] (int bar) { return x_of (timepos_t (map->quarters_at (BBT_Argument (bar, 1, 0))).samples ()); };
	int                 bar  = std::max (1, (int) map->bbt_at (timepos_t ((samplepos_t) std::max (0., _left))).bars);
	int                 step = 1;
	while ((x_at (bar + 1) - x_at (bar)) * step < 44 && step < 4096) {
		step *= 2;
	}
	for (bar = (bar - 1) / step * step + 1;; bar += step) {
		const double x = rint (x_at (bar));
		if (x > w) {
			break;
		}
		fill_rect (cr, x, ruler_h - 9, 1, 8, 0x777777ff);
		text (cr, std::to_string (bar), x + 4, ruler_h / 2 - 1, 11, 0xbbbbbbff, Left, 300, 0, Tabular);
		fill_rect (cr, x, body_y (), 1, 4000, 0xffffff14);
	}
}

void
FlexView::paint_time (cairo_t* cr, RegionPtr r, FlexWave& wave, double w, double h)
{
	const double x0 = x_of (r->position_sample ()), a = std::max (0., x0), b = std::min (w, x_of (r->position_sample () + r->length_samples ())), y0 = body_y ();
	fill_rect (cr, a, y0, b - a, h - y0, 0x142130ff);
	FlexWave::Look look;
	look.y = y0;
	look.h = h - y0;
	look.plain = 0x326093ff;
	look.zoom  = _tall;
	const std::pair<double, double> now = strip (cr);
	wave.paint (cr, r, x0, std::max (a, now.first), std::min (b, now.second), _spp, scale (), look);

	const FlexMarks::Spot hover = _spot_region.lock () == r ? _spot : FlexMarks::Spot ();
	const int             held  = _marks.held (r);
	paint_flex_marks (cr, r, x0, a, b, y0, h - y0, _spp, 1, held, hover);
	const int                        k = held >= 0 ? held : hover.what == FlexMarks::Marker ? hover.mark : -1;
	std::shared_ptr<FlexState const> f = r->flex ();
	if (k >= 0 && k < (int) f->marks.size ()) {
		const double x = x_of (sample_of (r, f->marks[k].to)) + .5, y = ruler_h + title_h / 2, was = x_of (sample_of (r, f->marks[k].from)) + .5;
		if (fabs (x - was) >= 1) {
			/* how far it is from its place */
			const double p0 = std::max (a, std::min (x, was) - 5), p1 = std::min (b, std::max (x, was) + 5);
			if (p1 > p0) {
				fill_rounded (cr, p0, y - 5, p1 - p0, 10, std::min (5., (p1 - p0) / 2), 0x6f6f6fa0);
			}
		}
		fill_rounded (cr, x - 6.5, y - 6.5, 13, 13, 6.5, 0x151e28ff);
		text (cr, "\u00d7", x, y, 12, 0xffffffff, Center, 500);
	}
}

void
FlexView::paint_pitch (cairo_t* cr, RegionPtr r, FlexWave& wave, double w, double h)
{
	const double x0 = x_of (r->position_sample ()), a = std::max (left (), x0), b = std::min (w, x_of (r->position_sample () + r->length_samples ())), y0 = body_y ();
	cairo_rectangle (cr, 0, y0, w, h - y0); /* the highest notes stay below the title */
	cairo_clip (cr);
	for (int k = 0; k < 128; ++k) {
		const double y = y_of (k) - key_h / 2;
		if (y < h && y + key_h > y0) {
			fill_rect (cr, a, std::max (y0, y), b - a, std::min (key_h, y + key_h - y0), black_key (k) ? 0x0d1115ff : 0x1e2226ff);
		}
	}
	/* always at the same height, whatever the notes are */
	FlexWave::Look look;
	look.h      = std::min (h - y0, 60. + 60 * std::max<uint32_t> (1, r->n_channels ()));
	look.y      = y0 + (h - y0 - look.h) / 2;
	look.plain  = 0x384350ff;
	look.marked = false;
	const std::pair<double, double> now = strip (cr);
	wave.paint (cr, r, x0, std::max (a, now.first), std::min (b, now.second), _spp, scale (), look);

	std::shared_ptr<FlexState const> f   = r->flex ();
	const std::vector<Note>          all = notes (r);
	if (all.empty () && !Flex::analysis (r)) {
		text (cr, _("Analyzing\u2026"), (a + b) / 2, y0 + 20, 12, 0xbbbbbbff, Center);
		return;
	}
	if (_grab == Notes && _axis == 2 && _hover.region == r && _hover.note < (int) all.size ()) {
		/* where it will be, from side to side */
		Note const& n = all[_hover.note];
		fill_rect (cr, a, y_of (n.key) - key_h / 2, b - a, key_h, 0xffffff14);
		fill_rect (cr, rint (x_of (sample_of (r, n.at))), y0, 1, h - y0, 0xffffff50);
		fill_rect (cr, rint (x_of (sample_of (r, n.end))), y0, 1, h - y0, 0xffffff50);
	}
	std::shared_ptr<Track> track = _track.lock ();
	const Tones            t     = tones (track ? (Color) track->presentation_info ().color () | 0xff : 0x3b7cf5ff);
	for (size_t i = 0; i < all.size (); ++i) {
		Note const&  n  = all[i];
		const double xa = x_of (sample_of (r, n.at)), xb = x_of (sample_of (r, n.end));
		if (xb < a || xa > b) {
			continue;
		}
		const bool   sel = _selected.count (Key (r.get (), n.from)) > 0;
		const double y   = y_of (n.key + n.fine / 100) - key_h / 2, l = std::max (xa, a - 10), ww = std::max (2., std::min (xb, b + 10) - l);
		fill_rounded (cr, l, y, ww, key_h, 2, sel ? 0xffffffff : 0x000000ff);
		fill_rounded (cr, l + 1, y + 1, std::max (1., ww - 2), key_h - 2, 1.5, sel ? t.icon : t.body);
		if (fabsf (n.fine) >= 3) {
			/* the edge of its key */
			const double edge = y_of (n.key) + (n.fine > 0 ? -key_h / 2 : key_h / 2);
			fill_rect (cr, l + 1, edge - .5, std::max (1., ww - 2), 1, 0x000000c0);
		}
	}
	paint_curve (cr, r, *f, all, w);

	if (_hover.region == r && _hover.note >= 0 && _hover.note < (int) all.size () && (_grab == Nothing || _grab == OneHandle)) {
		Note const&  n  = all[_hover.note];
		const double xa = x_of (sample_of (r, n.at)), xb = x_of (sample_of (r, n.end)), yc = y_of (n.key + n.fine / 100);
		if (xb - xa >= 4) {
			const double xs[] = { xa, (xa + xb) / 2, xb };
			for (int j = 0; j < 6; ++j) {
				if (j % 3 != 1 && xb - xa < 44) {
					continue;
				}
				const double x = xs[j % 3], y = yc + (j < 3 ? -key_h / 2 : key_h / 2);
				const bool   on = _hover.handle == DriftIn + j;
				fill_rounded (cr, x - dot - 1, y - dot - 1, 2 * dot + 2, 2 * dot + 2, dot + 1, 0x000000ff);
				fill_rounded (cr, x - dot, y - dot, 2 * dot, 2 * dot, dot, on ? 0xffffffff : 0xb9d6f8ff);
			}
		}
	}
}

/** the pitch that is heard, over the notes */
void
FlexView::paint_curve (cairo_t* cr, RegionPtr r, FlexState const& f, std::vector<Note> const& all, double w)
{
	std::shared_ptr<FlexAnalysis const> a = Flex::analysis (r);
	if (!a) {
		return;
	}
	const std::vector<FlexState::Mark> map = f.map ();
	/* until something is edited the region has no notes of its own: they are those of the analysis */
	FlexState shown = f;
	shown.notes     = all;
	cairo_set_line_width (cr, 1.2);
	set_color (cr, 0xb9d6f8ff);
	const std::pair<double, double> now = strip (cr);
	for (Note const& n : all) {
		if (x_of (sample_of (r, n.at)) > now.second || x_of (sample_of (r, n.end)) < now.first) {
			continue;
		}
		const FlexDSP::Vibrato wave = a->vibrato (shown, &n - &all[0]);
		const double xa = std::max (left () - 4, x_of (sample_of (r, n.at))), xb = std::min (std::min (w + 4, now.second), x_of (sample_of (r, n.end)));
		bool         pen = false;
		/* at the same places as when all of it is painted */
		for (double x = xa + 1.5 * std::max (0., floor ((now.first - xa) / 1.5)); x < xb; x += 1.5) {
			const double s = FlexState::source_of (map, heard_at (r, sample_at (x)));
			const float  m = a->track.at (s - a->from);
			if (m <= 0) {
				pen = false;
				continue;
			}
			const double u = (s - n.from) / std::max<double> (1, n.until - n.from);
			const double k = n.key + n.fine / 100 + m - n.pitch + wave.at (s - a->from) * (n.vibrato / 100 - 1) + n.in / 100 * std::max (0., 1 - 2 * u) + n.out / 100 * std::max (0., 2 * u - 1);
			pen ? cairo_line_to (cr, x, y_of (k)) : cairo_move_to (cr, x, y_of (k));
			pen = true;
		}
	}
	cairo_stroke (cr);
}

void
FlexView::paint_keys (cairo_t* cr, double h)
{
	const double x0 = side_w, y0 = body_y ();
	fill_rect (cr, x0, 0, keys_w, y0, 0x222222ff);
	cairo_save (cr);
	cairo_rectangle (cr, x0, y0, keys_w, h - y0);
	cairo_clip (cr);
	fill_rect (cr, x0, y0, keys_w, h - y0, 0xd9d9d9ff);
	std::set<int>          lit;
	std::shared_ptr<Track> t = _track.lock ();
	if (t && !_selected.empty ()) {
		for (auto const& r : flex_regions (t)) {
			const std::vector<Note> all = notes (r);
			for (int i : chosen (r, all)) {
				lit.insert (all[i].key);
			}
		}
	}
	for (int k = 0; k < 128; ++k) {
		const double y = y_of (k) - key_h / 2;
		if (y > h || y + key_h < y0) {
			continue;
		}
		const bool on = lit.count (k) > 0;
		if (black_key (k)) {
			fill_rect (cr, x0, y + 1, keys_w * .6, key_h - 2, on ? 0x5e86b6ff : 0x1c1c1cff);
			fill_rect (cr, x0, y + key_h / 2, keys_w, 1, 0x00000030);
		} else {
			if (on) {
				fill_rect (cr, x0, y, keys_w, key_h, 0x5e86b6ff);
			}
			if (k % 12 == 0 || k % 12 == 5) {
				fill_rect (cr, x0, y + key_h - 1, keys_w, 1, 0x00000050);
			}
			if (k % 12 == 0) {
				text (cr, note_name (k), x0 + keys_w - 4, y + key_h / 2, 10.5, 0x333333ff, Right);
			}
		}
	}
	cairo_restore (cr);
	fill_rect (cr, x0 + keys_w - 1, 0, 1, h, 0x0c0c0cff);
}

void
FlexView::paint_side (cairo_t* cr, double h)
{
	std::shared_ptr<Track> t = _track.lock ();
	fill_rect (cr, 0, 0, side_w, h, 0x222222ff);
	fill_rect (cr, side_w - 1, 0, 1, h, 0x111111ff);
	if (!t) {
		return;
	}
	auto over = [&] (double x, double y, double w, double hh) { return _grab == Nothing && _x >= x && _x < x + w && _y >= y && _y < y + hh; };
	auto drop = [&] (double x, double y, double w, std::string const& s) {
		fill_rounded (cr, x, y, w, 23, 5, over (x, y, w, 23) ? 0x404040ff : 0x333333ff);
		text (cr, s, x + 8, y + 11.5, 12, fg_text, Left, 300, w - 26);
		icon (cr, "sube_baja", x + w - 15, y + 6, 11, fg_dim, 0x333333ff);
	};
	auto q = [&] (double y) {
		fill_rounded (cr, 187, y, 32, 23, 5, over (187, y, 32, 23) ? 0x404040ff : 0x333333ff);
		text (cr, "Q", 203, y + 11.5, 12, fg_text, Center, 400);
	};
	char buf[32];

	text (cr, _selected.empty () ? route_name (t) : _selected.size () == 1 ? std::string (_("One note selected")) : string_compose (_("%1 notes selected"), _selected.size ()), 10, 17, 13, fg_text, Left, 500, 206);
	text (cr, _selected.empty () ? std::string (_("All Regions Selected")) : string_compose (_("in %1"), route_name (t)), 10, 37, 11, fg_dim, Left, 300, 206);
	fill_rect (cr, 10, 50, 209, 1, 0x333333ff);

	text (cr, _("Time Quantize"), 10, 68, 11, fg_dim);
	drop (10, y_quant - 11, 171, _(grids[_q].name));
	q (y_quant - 11);
	text (cr, _("Strength"), 10, y_strength + 9, 11, fg_dim);
	paint_slider (cr, 72, y_strength, 112, _strength / 100);
	snprintf (buf, sizeof (buf), "%.0f", _strength);
	text (cr, buf, 219, y_strength + 9, 12, fg_text, Right, 300, 0, Tabular);

	text (cr, _("Scale Quantize"), 10, y_scale - 22, 11, fg_dim);
	drop (10, y_scale - 11, 56, _root < 0 ? std::string (_("Off")) : std::string (note_names[_root]));
	drop (70, y_scale - 11, 111, _(scales[_scale].name));
	q (y_scale - 11);

	text (cr, _("Pitch Correction"), 10, y_correct - 14, 11, fg_dim);
	paint_slider (cr, 10, y_correct, 174, _correct / 100);
	snprintf (buf, sizeof (buf), "%.0f", _correct);
	text (cr, buf, 219, y_correct + 9, 12, fg_text, Right, 300, 0, Tabular);

	text (cr, _("Gain"), 10, y_gain - 14, 11, fg_dim);
	paint_slider (cr, 10, y_gain, 174, (_gain + 30) / 60);
	snprintf (buf, sizeof (buf), "%.1f", _gain);
	text (cr, buf, 219, y_gain + 9, 12, fg_text, Right, 300, 0, Tabular);
}

/** what is being changed, next to the pointer */
void
FlexView::paint_tag (cairo_t* cr, double w)
{
	if (_tag.empty ()) {
		return;
	}
	if (_grab == Notes && _hover.region) {
		const std::vector<Note> all = notes (_hover.region);
		if (_hover.note >= 0 && _hover.note < (int) all.size ()) {
			/* below the note, with a tip that points to it */
			Note const& n = all[_hover.note];
			std::vector<std::pair<std::string, std::string> > rows;
			double names = 0, values = 0;
			for (std::string const* s : { &_tag_top, &_tag }) {
				const std::string::size_type c = s->find (": ");
				if (!s->empty ()) {
					rows.push_back (c == std::string::npos ? std::make_pair (std::string (), *s) : std::make_pair (s->substr (0, c + 1), s->substr (c + 2)));
					names  = std::max (names, text_width (rows.back ().first, 12));
					values = std::max (values, text_width (rows.back ().second, 12, 500, Tabular));
				}
			}
			const double tw = names + values + 26, th = 10 + 17 * rows.size ();
			const double xc = limit ((x_of (sample_of (_hover.region, n.at)) + x_of (sample_of (_hover.region, n.end))) / 2, left () + 14, w - 14);
			const double x = limit (xc - tw / 2, left () + 4, std::max (left () + 4, w - tw - 4)), y = y_of (n.key + n.fine / 100) + key_h / 2 + 9;
			cairo_move_to (cr, xc - 7, y + .5);
			cairo_line_to (cr, xc, y - 6);
			cairo_line_to (cr, xc + 7, y + .5);
			set_color (cr, 0x121212ff);
			cairo_fill (cr);
			fill_rounded (cr, x, y, tw, th, 6, 0x121212ff);
			for (size_t i = 0; i < rows.size (); ++i) {
				/* what stays as it was is yellow */
				const Color c = _axis == 2 && &rows[i] != &rows.back () ? 0xe6c32eff : 0xffffffff;
				text (cr, rows[i].first, x + 9 + names, y + 13.5 + 17 * i, 12, c, Right);
				text (cr, rows[i].second, x + 17 + names, y + 13.5 + 17 * i, 12, c, Left, 500, 0, Tabular);
			}
			return;
		}
	}
	const double tw = std::max (text_width (_tag, 12), text_width (_tag_top, 12)) + 16, th = _tag_top.empty () ? 22 : 38;
	const double x  = std::min (_x + 16, w - tw - 4), y = std::max (ruler_h + 2, _y - th - 14);
	fill_rounded (cr, x, y, tw, th, 5, 0x0a0a0ae6);
	if (!_tag_top.empty ()) {
		text (cr, _tag_top, x + 8, y + 11, 12, fg_text, Left, 300, 0, Tabular);
	}
	text (cr, _tag, x + 8, y + th - 11, 12, fg_text, Left, 300, 0, Tabular);
}

/* ---- pointer ---- */

/** moves the notes @p which as much as their neighbours let them */
static void
move_notes (FlexState& f, std::vector<int> const& which, double d, bool start, bool end)
{
	const samplecnt_t least = 256;
	std::vector<char> own (f.notes.size (), 0);
	for (int i : which) {
		own[i] = 1;
	}
	const int n = f.notes.size ();
	double    lo = -1e12, hi = 1e12;
	for (int i : which) {
		FlexState::Note const& k = f.notes[i];
		if (start) {
			lo = std::max<double> (lo, i == 0 ? f.lo - k.at : own[i - 1] && end ? -1e12 : f.notes[i - 1].at + least - k.at);
		}
		if (end) {
			hi = std::min<double> (hi, i + 1 == n ? f.end () - k.end : own[i + 1] && start ? 1e12 : f.notes[i + 1].end - least - k.end);
		}
		if (start && !end) {
			hi = std::min<double> (hi, k.end - least - k.at);
		} else if (end && !start) {
			lo = std::max<double> (lo, k.at + least - k.end);
		}
	}
	if (lo > hi) {
		return;
	}
	const samplecnt_t by = (samplecnt_t) rint (std::max (lo, std::min (hi, d)));
	std::vector<char> touch (n, 0), loose (n, 0);
	for (int i = 0; i + 1 < n; ++i) {
		touch[i] = f.notes[i + 1].at - f.notes[i].end < 256;
		loose[i] = f.notes[i].loose_end (f.notes[i + 1].from, f.notes[i + 1].at);
	}
	for (int i : which) {
		if (start) {
			f.notes[i].at += by;
		}
		if (end) {
			f.notes[i].end += by;
		}
	}
	/* the ones next to them give way, or follow if they were together */
	for (int i = 0; i + 1 < n; ++i) {
		FlexState::Note &a = f.notes[i], &b = f.notes[i + 1];
		const bool       left = own[i] && end, right = own[i + 1] && start;
		if (left == right) {
			if (a.end > b.at) {
				b.at = a.end;
			}
		} else if (right && (touch[i] || a.end > b.at)) {
			a.end = b.at;
		} else if (right && loose[i]) {
			/* as in Logic, all that there is from one beginning to the next one stretches */
			a.end = a.end_before (b.from, b.at);
		} else if (left && (touch[i] || a.end > b.at)) {
			b.at = a.end;
		}
	}
}

bool
FlexView::on_button_press_event (GdkEventButton* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale ();
	editor_unfocus ();
	if (ev->button == 3 && ev->type == GDK_BUTTON_PRESS && session () && pitch () && x >= left () && y >= body_y () && !_edit.active ()) {
		note_menu (hit (x, y));
		return true;
	}
	if (ev->button != 1 || !session ()) {
		return true;
	}
	_x = _gx = x;
	_y = _gy = y;
	if (x < left ()) {
		return pitch () && x < side_w ? side_press (x, y, ev) : true;
	}
	if (y < ruler_h) {
		if (ev->type == GDK_BUTTON_PRESS) {
			session ()->request_locate ((samplepos_t) std::max (0., sample_at (x)));
		}
		return true;
	}

	if (!pitch ()) {
		RegionPtr r = region_at (x);
		if (!r || ev->type != GDK_BUTTON_PRESS || !r->flex ()->time ()) {
			return true;
		}
		std::shared_ptr<FlexState const> f = r->flex ();
		if (y < body_y ()) {
			/* the cross over a marker */
			for (size_t i = 0; i < f->marks.size (); ++i) {
				if (fabs (x_of (sample_of (r, f->marks[i].to)) - x) < 8) {
					_marks.erase (r, i);
					_spot = FlexMarks::Spot ();
					queue_draw ();
					break;
				}
			}
			return true;
		}
		const FlexMarks::Spot s = FlexMarks::spot (r, heard_at (r, sample_at (x)), 5 * _spp, y > (body_y () + design_height ()) / 2);
		if (s.what != FlexMarks::Nothing) {
			_marks.press (r, s);
			_spot = FlexMarks::Spot ();
			_grab = Marks;
			_axis = 0;
			queue_draw ();
		}
		return true;
	}

	const Hit h = hit (x, y);
	_hover      = h;
	if (h.note < 0 || (h.handle == NoHandle && !h.body)) {
		if (ev->type == GDK_BUTTON_PRESS) {
			if (!(ev->state & GDK_SHIFT_MASK)) {
				_selected.clear ();
			}
			_grab = Rubber;
			queue_draw ();
		}
		return true;
	}
	const std::vector<Note> all = notes (h.region);
	const Key               key (h.region.get (), all[h.note].from);
	if (ev->type == GDK_2BUTTON_PRESS && h.handle != NoHandle) {
		/* as it was sung */
		_edit.finish (_("Flex Pitch"));
		_grab = Nothing;
		_tag.clear ();
		const Handle k = h.handle;
		apply (_("Reset Flex Pitch"), [k] (FlexState& f, std::vector<int> const& which, RegionPtr) {
			for (int i : which) {
				Note& n = f.notes[i];
				switch (k) {
					case DriftIn: n.in = 0; break;
					case Fine: n.fine = n.sung (); n.correct = 0; break;
					case DriftOut: n.out = 0; break;
					case Gain: n.gain = 0; break;
					case Vibrato: n.vibrato = 100; break;
					case Formant: n.formant = 0; break;
					default: break;
				}
			}
			return true;
		});
		return true;
	}
	if (ev->type != GDK_BUTTON_PRESS) {
		return true;
	}
	if (ev->state & GDK_SHIFT_MASK) {
		if (!_selected.erase (key)) {
			_selected.insert (key);
		}
		queue_draw ();
		return true;
	}
	if (!_selected.count (key)) {
		_selected.clear ();
		_selected.insert (key);
	}
	_correct = all[h.note].correct;
	_gain    = all[h.note].gain;
	_grab    = h.handle ? OneHandle : h.edge < 0 ? NoteStart : h.edge > 0 ? NoteEnd : Notes;
	_axis    = 0;
	_semis   = 0;
	begin_notes ();
	if (_grab == Notes) {
		preview (h.region, all[h.note]);
	}
	queue_draw ();
	return true;
}

bool
FlexView::on_motion_notify_event (GdkEventMotion* ev)
{
	const double x = ev->x / scale (), y = ev->y / scale (), dx = x - _gx, dy = _gy - y;
	_x = x;
	_y = y;
	gdk_event_request_motions (ev);

	char buf[64];
	auto first = [&] (FlexState const& f, std::vector<int> const& which) -> Note const& {
		return _hover.note >= 0 && _hover.note < (int) f.notes.size () ? f.notes[_hover.note] : f.notes[which.front ()];
	};
	switch (_grab) {
		case Marks:
			if (_axis || fabs (dx) > 2) {
				_axis = 1;
				_marks.drag (dx * _spp);
				if (RegionPtr r = region_at (_gx)) {
					std::shared_ptr<FlexState const> f = r->flex ();
					const int                        k = _marks.held (r);
					if (k >= 0 && k < (int) f->marks.size ()) {
						_tag = string_compose (_("Position: %1"), position_text (timepos_t ((samplepos_t) sample_of (r, f->marks[k].to)), false));
					}
				}
			}
			queue_draw ();
			return true;
		case Notes: {
			if (!_axis && std::max (fabs (dx), fabs (dy)) > 4) {
				_axis = fabs (dx) > fabs (dy) ? 1 : 2;
			}
			if (!_axis) {
				return true;
			}
			const int semis = _axis == 2 ? (int) rint (dy / key_h) : 0;
			if (_axis == 2 && semis == _semis) {
				queue_draw ();
				return true;
			}
			Note now;
			bool any = false;
			change ([&] (FlexState& f, std::vector<int> const& which, RegionPtr r) {
				if (_axis == 1) {
					move_notes (f, which, dx * _spp, true, true);
				} else {
					for (int i : which) {
						/* only the keys of the scale, if there is one */
						int k = f.notes[i].key + semis;
						const int step = semis < 0 ? -1 : 1;
						while (_root >= 0 && semis && k > 0 && k < 127 && !in_scale (k)) {
							k += step;
						}
						f.notes[i].key = std::max (0, std::min (127, k));
					}
				}
				if (r == _hover.region) {
					now = first (f, which);
					any = true;
				}
				return true;
			});
			if (any) {
				_tag_top = string_compose (_("Position: %1"), position_text (timepos_t ((samplepos_t) std::max (0., sample_of (_hover.region, now.at))), false));
				_tag     = string_compose (_("Pitch: %1"), note_name (now.key));
				if (_axis == 2) {
					preview (_hover.region, now);
				}
			}
			_semis = semis;
			return true;
		}
		case NoteStart:
		case NoteEnd: {
			const bool start = _grab == NoteStart;
			change ([&] (FlexState& f, std::vector<int> const&, RegionPtr r) {
				if (r != _hover.region || _hover.note >= (int) f.notes.size ()) {
					return false;
				}
				move_notes (f, { _hover.note }, dx * _spp, start, !start);
				Note const& n = f.notes[_hover.note];
				_tag = string_compose (_("Position: %1"), position_text (timepos_t ((samplepos_t) std::max (0., sample_of (r, start ? n.at : n.end))), false));
				return true;
			});
			return true;
		}
		case OneHandle: {
			const Handle k = _hover.handle;
			change ([&] (FlexState& f, std::vector<int> const& which, RegionPtr r) {
				const double cents = dy / key_h * 100, drift = dy * 2;
				for (int i : which) {
					Note& n = f.notes[i];
					switch (k) {
						case DriftIn: n.in = limit (n.in + drift, -2400, 2400); break;
						case Fine: n.fine = limit (n.fine + cents, -50, 50); break;
						case DriftOut: n.out = limit (n.out + drift, -2400, 2400); break;
						case Gain: n.gain = limit (n.gain + dy * .1, -30, 30); break;
						case Vibrato: n.vibrato = limit (n.vibrato + dy * 2, -400, 600); break;
						case Formant: n.formant = limit (n.formant + dy * 2, -1200, 1200); break;
						default: break;
					}
				}
				if (r == _hover.region) {
					Note const& n = first (f, which);
					switch (k) {
						case DriftIn: snprintf (buf, sizeof (buf), _("Pitch Drift %.2f"), n.in / 100); break;
						case DriftOut: snprintf (buf, sizeof (buf), _("Pitch Drift %.2f"), n.out / 100); break;
						case Fine: snprintf (buf, sizeof (buf), _("Fine Pitch %.0f"), n.fine); break;
						case Gain: snprintf (buf, sizeof (buf), _("Gain %+.1f dB"), n.gain); break;
						case Vibrato: snprintf (buf, sizeof (buf), _("Vibrato %.0f%%"), n.vibrato); break;
						default: snprintf (buf, sizeof (buf), _("Formant Shift %.0f"), n.formant); break;
					}
					_tag  = buf;
					_gain = n.gain;
				}
				return true;
			});
			return true;
		}
		case Rubber: {
			if (!(ev->state & GDK_SHIFT_MASK)) {
				_selected.clear ();
			}
			if (std::shared_ptr<Track> t = _track.lock ()) {
				const double a = std::min (_gx, x), b = std::max (_gx, x), c = std::min (_gy, y), d = std::max (_gy, y);
				for (auto const& r : flex_regions (t)) {
					for (Note const& n : notes (r)) {
						const double yc = y_of (n.key + n.fine / 100);
						if (inside (r, n) && x_of (sample_of (r, n.end)) > a && x_of (sample_of (r, n.at)) < b && yc + key_h / 2 > c && yc - key_h / 2 < d) {
							_selected.insert (Key (r.get (), n.from));
						}
					}
				}
			}
			queue_draw ();
			return true;
		}
		case StrengthSlider:
		case CorrectSlider:
		case GainSlider:
			side_drag (x);
			return true;
		default:
			break;
	}

	if (x < left () && !pitch ()) {
		return true;
	}
	if (x < left ()) {
		_hover = Hit ();
		draw_part (0, side_w);
		return true;
	}
	GdkCursorType cursor = GDK_LEFT_PTR;
	if (pitch ()) {
		const Hit h = hit (x, y);
		if (h.region != _hover.region || h.note != _hover.note || h.handle != _hover.handle || h.edge != _hover.edge) {
			_hover = h;
			queue_draw ();
		}
		cursor = h.handle ? GDK_SB_V_DOUBLE_ARROW : h.edge ? GDK_SB_H_DOUBLE_ARROW : h.body ? GDK_HAND1 : GDK_LEFT_PTR;
	} else {
		RegionPtr       r = region_at (x);
		FlexMarks::Spot s;
		if (r && !r->flex ()->time ()) {
			r.reset (); /* without Flex there is nothing to take */
		}
		if (r && y >= body_y ()) {
			s = FlexMarks::spot (r, heard_at (r, sample_at (x)), 5 * _spp, y > (body_y () + design_height ()) / 2);
		} else if (r && _spot_region.lock () == r && _spot.what == FlexMarks::Marker) {
			s = _spot; /* on the way to its cross */
		}
		if (!(s == _spot) || _spot_region.lock () != r) {
			_spot        = s;
			_spot_region = r;
			queue_draw ();
		}
		cursor = s.what == FlexMarks::Marker ? GDK_SB_H_DOUBLE_ARROW : GDK_LEFT_PTR;
	}
	if (get_window ()) {
		GdkCursor* c = gdk_cursor_new (cursor);
		gdk_window_set_cursor (get_window ()->gobj (), c);
		gdk_cursor_unref (c);
	}
	return true;
}

bool
FlexView::on_button_release_event (GdkEventButton*)
{
	const Grab was = _grab;
	_grab          = Nothing;
	_axis          = 0;
	_tag.clear ();
	_tag_top.clear ();
	switch (was) {
		case Marks:
			_marks.release ();
			break;
		case Notes:
			_edit.finish (_("Move Flex Pitch Notes"));
			break;
		case NoteStart:
		case NoteEnd:
			_edit.finish (_("Resize Flex Pitch Note"));
			break;
		case OneHandle:
			_edit.finish (_("Flex Pitch"));
			break;
		case StrengthSlider:
			_edit.finish (_("Time Quantize"));
			break;
		case CorrectSlider:
			_edit.finish (_("Pitch Correction"));
			break;
		case GainSlider:
			_edit.finish (_("Gain"));
			break;
		default:
			break;
	}
	queue_draw ();
	return true;
}

bool
FlexView::on_leave_notify_event (GdkEventCrossing*)
{
	if (_grab == Nothing) {
		_hover = Hit ();
		_spot  = FlexMarks::Spot ();
		_x = _y = -1;
		queue_draw ();
	}
	return false;
}

bool
FlexView::on_scroll_event (GdkEventScroll* ev)
{
	const bool alt = ev->state & GDK_MOD1_MASK, shift = ev->state & GDK_SHIFT_MASK, ctrl = ev->state & GDK_CONTROL_MASK;
	const int  d   = ev->direction == GDK_SCROLL_UP || ev->direction == GDK_SCROLL_LEFT ? -1 : 1;
	if (_grab != Nothing) {
		return true; /* what is held is measured from where it was */
	}
	if ((alt && shift) || ctrl) {
		/* around the pointer */
		const double x = std::max (0., ev->x / scale () - left ()), s = _left + x * _spp;
		_spp  = limit (_spp * (d < 0 ? 1 / 1.12 : 1.12), 2, 20000);
		_left = std::max (0., s - x * _spp);
		Zoomed ();
	} else if (!pitch () || shift || ev->direction == GDK_SCROLL_LEFT || ev->direction == GDK_SCROLL_RIGHT) {
		_left = std::max (0., _left + d * 60 * _spp);
	} else {
		_top = limit (_top - d * 3, (design_height () - body_y ()) / key_h - 1, 127);
	}
	queue_draw ();
	return true;
}

/** over a note, for the ones that are selected; in an empty place, for all */
void
FlexView::note_menu (Hit const& h)
{
	const bool one = h.note >= 0 && (h.body || h.handle);
	if (one) {
		const std::vector<Note> all = notes (h.region);
		const Key               key (h.region.get (), all[h.note].from);
		if (!_selected.count (key)) {
			_selected.clear ();
			_selected.insert (key);
		}
	} else {
		_selected.clear (); /* nothing selected means all of them */
	}
	queue_draw ();
	auto original = [this] () {
		apply (_("Set to Original Pitch"), [] (FlexState& f, std::vector<int> const& which, RegionPtr) {
			for (int i : which) {
				Note& n   = f.notes[i];
				n.key     = (int) rintf (n.pitch);
				n.fine    = n.sung ();
				n.correct = 0;
			}
			return true;
		});
	};
	auto perfect = [this] () {
		apply (_("Set to Perfect Pitch"), [] (FlexState& f, std::vector<int> const& which, RegionPtr) {
			for (int i : which) {
				f.notes[i].fine    = 0;
				f.notes[i].correct = 100;
			}
			return true;
		});
	};
	auto curve = [this] () {
		apply (_("Reset Pitch Curve"), [] (FlexState& f, std::vector<int> const& which, RegionPtr) {
			for (int i : which) {
				Note& n   = f.notes[i];
				n.in      = n.out = 0;
				n.vibrato = 100;
			}
			return true;
		});
	};
	auto reset = [this] () {
		begin_notes ();
		change ([] (FlexState& f, std::vector<int> const& which, RegionPtr) {
			for (int i : which) {
				Note& n   = f.notes[i];
				n.key     = (int) rintf (n.pitch);
				n.fine    = n.sung ();
				n.in      = n.out = n.gain = n.formant = n.correct = 0;
				n.vibrato = 100;
			}
			return true;
		});
		put_back ();
		_edit.finish (_("Reset All"));
	};
	Gtk::Menu* m = fresh (_menu);
	if (one) {
		item (*m, _("Set to Original Pitch"), original);
		item (*m, _("Set to Perfect Pitch"), perfect);
		item (*m, _("Reset Pitch Curve"), curve);
	} else {
		item (*m, _("Set all to Perfect Pitch"), perfect);
		item (*m, _("Set all to Original Pitch"), original);
	}
	item (*m, _("Reset All"), reset);
	m->popup (3, gtk_get_current_event_time ());
}

/** The chosen notes go where they were sung. A neighbour that was moved stays
 * in its place, so the note takes only the room there is */
void
FlexView::put_back ()
{
	for (auto const& h : _edit.held) {
		FlexState              f     = *h.region->flex ();
		const std::vector<int> which = chosen (h.region, f.notes);
		const int              count = f.notes.size ();
		std::vector<char>      own (count, 0);
		for (int i : which) {
			own[i]         = 1;
			f.notes[i].at  = f.rest_of (f.notes[i].from);
			f.notes[i].end = f.rest_of (f.notes[i].until);
		}
		bool fits = !which.empty ();
		for (int i = 0; i + 1 < count; ++i) {
			Note &a = f.notes[i], &b = f.notes[i + 1];
			if (a.end > b.at) {
				if (own[i]) {
					a.end = b.at;
				} else {
					b.at = a.end;
				}
			}
		}
		for (Note const& n : f.notes) {
			fits = fits && n.end - n.at >= 64;
		}
		if (fits) {
			h.region->set_flex (f);
		}
	}
}

/* ---- inspector of the notes ---- */

bool
FlexView::side_press (double x, double y, GdkEventButton* ev)
{
	if (ev->type != GDK_BUTTON_PRESS) {
		return true;
	}
	auto row = [&] (double at) { return y >= at - 11 && y < at + 12; };
	if (row (y_quant)) {
		if (x >= 187) {
			begin_notes ();
			quantize ();
			_edit.finish (_("Time Quantize"));
		} else if (x >= 10) {
			grid_menu ();
		}
	} else if (row (y_scale)) {
		if (x >= 187) {
			scale_quantize ();
		} else if (x >= 70) {
			scale_menu ();
		} else if (x >= 10) {
			root_menu ();
		}
	} else if (y >= y_strength && y < y_strength + 18 && x >= 68 && x < 190) {
		_grab = StrengthSlider;
	} else if (y >= y_correct && y < y_correct + 18 && x < 190) {
		_grab = CorrectSlider;
	} else if (y >= y_gain && y < y_gain + 18 && x < 190) {
		_grab = GainSlider;
	}
	if (_grab != Nothing) {
		begin_notes ();
		side_drag (x);
	}
	return true;
}

void
FlexView::side_drag (double x)
{
	const double at = _grab == StrengthSlider ? limit ((x - 72 - 9.5) / (112 - 19), 0, 1) : limit ((x - 10 - 9.5) / (174 - 19), 0, 1);
	if (_grab == StrengthSlider) {
		_strength = rint (at * 100);
		quantize ();
	} else if (_grab == CorrectSlider) {
		_correct = rint (at * 100);
		correct (_correct);
	} else {
		_gain = rint ((at * 60 - 30) * 2) / 2;
		if (fabs (_gain) < 1) {
			_gain = 0; /* the middle is easy to find */
		}
		gain (_gain);
	}
	queue_draw ();
}

void
FlexView::grid_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	for (int i = 0; i < n_grids; ++i) {
		if (i == 1 || i == 8) {
			separator (*m);
		}
		check_item (*m, _(grids[i].name), i == _q, [this, i] () {
			_q = i;
			begin_notes ();
			quantize ();
			_edit.finish (_("Time Quantize"));
		});
	}
	popup_below (*m, *this, 10, y_quant + 13);
}

void
FlexView::root_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	for (int i = -1; i < 12; ++i) {
		check_item (*m, i < 0 ? std::string (_("Off")) : std::string (note_names[i]), i == _root, [this, i] () {
			_root = i;
			queue_draw ();
		});
		if (i < 0) {
			separator (*m);
		}
	}
	popup_below (*m, *this, 10, y_scale + 13);
}

void
FlexView::scale_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	for (int i = 0; i < n_scales; ++i) {
		check_item (*m, _(scales[i].name), i == _scale, [this, i] () {
			_scale = i;
			queue_draw ();
		});
	}
	popup_below (*m, *this, 70, y_scale + 13);
}

/* ---- the bar ---- */

FlexEditor::FlexEditor (Editor& e)
	: _editor (e)
	, _bar (40, 12, 12, 9)
	, _view (e)
{
	_bar.set_background (0x262626ff);
	_menus = _bar.add (new Group (Group::Segments));
	_menus->add_text (_("Edit"), "", [this] () { edit_menu (); }, true);
	_menus->add_text (_("Functions"), "", [this] () { functions_menu (); }, true);
	_menus->add_text (_("View"), "", [this] () { view_menu (); }, true);
	_flex = _bar.add (new Group (Group::Segments));
	_flex->add ("flex", _("Show/Hide Flex\nStretch audio in time, or edit the pitch of its notes."), [this] () { flex_clicked (); }, c_on);
	_mode = _bar.add (new Group (Group::Segments));
	_mode->add_text (_("Off"), _("Flex Mode"), [this] () {
		if (std::shared_ptr<Track> t = _track.lock ()) {
			Gtk::Menu* m = fresh (_menu);
			flex_menu (*m, _editor, t, true);
			_mode->menu_below (*m);
		}
	}, true, 190);
	_catch = _bar.add (new Group (Group::Segments));
	_catch->add ("catch", _("Catch Playhead"), [this] () {
		_catch->set_active (0, !_catch->get_active (0));
		_view.set_catch (_catch->get_active (0));
	}, c_on);
	_catch->set_active (0, true);
	_bar.add_space ();
	_fit = _bar.add (new Group (Group::Segments));
	_fit->add ("autoh", _("Zoom to Fit\nShows the whole region."), [this] () { _view.zoom_to_fit (); });
	_height = _bar.add (new Slider (Slider::Zoom, _("Vertical Zoom"), "flechasv"));
	_height->set_value (0);
	_height->Moved.connect ([this] (double v) { _view.set_height_zoom (v); });
	_zoom = _bar.add (new Slider (Slider::Zoom, _("Horizontal Zoom"), "flechash"));
	_zoom->set_value (_view.zoom ());
	_zoom->Moved.connect ([this] (double v) { _view.set_zoom (v); });
	_view.Zoomed.connect (sigc::track_obj ([this] () { _zoom->set_value (_view.zoom ()); }, *this));
	pack_start (_bar, false, false);
	pack_start (_view, true, true);
	_bar.show ();
	_view.show ();
}

void
FlexEditor::set_track (std::shared_ptr<Track> t, std::shared_ptr<Region> r)
{
	_track = t;
	_view.set_track (t, r);
	poll ();
}

void
FlexEditor::flex_clicked ()
{
	std::shared_ptr<Track> t = _track.lock ();
	if (!t) {
		return;
	}
	const FlexTrack now = flex_track (t);
	if (!now.on) {
		if (!ask_flex (_editor, t)) {
			return;
		}
	} else {
		FlexTrack off = now;
		off.on        = false;
		set_flex_track (_editor, t, off);
	}
	poll ();
}

void
FlexEditor::poll ()
{
	std::shared_ptr<Track> t   = _track.lock ();
	const FlexTrack        now = t ? flex_track (t) : FlexTrack ();
	_flex->set_active (0, now.on);
	_mode->set_visible (0, now.on); /* there is no menu while it is off */
	_mode->set_text (0, now.long_name ());
	_view.poll ();
}

void
FlexEditor::edit_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	action_item (*m, "Editing", "undo", _("Undo"));
	action_item (*m, "Editing", "redo", _("Redo"));
	separator (*m);
	item (*m, _("Select All"), [this] () { _view.select_all (); }, _view.pitch ());
	separator (*m);
	action_item (*m, "Region", "split-region", _("Split at Playhead"));
	action_item (*m, "Editor", "logic-join", _("Join"));
	if (_view.pitch ()) {
		separator (*m);
		action_item (*m, "Editor", "logic-flex-to-midi", _("Create MIDI Track from Flex Pitch Data"));
	}
	_menus->menu_below (*m, _menus->left_of (0));
}

void
FlexEditor::functions_menu ()
{
	Gtk::Menu* m     = fresh (_menu);
	const bool notes = _view.pitch ();
	item (*m, _("Time Quantize"), [this] () { _view.quantize (); }, notes);
	item (*m, _("Scale Quantize"), [this] () { _view.scale_quantize (); }, notes);
	item (*m, _("Set to Perfect Pitch"), [this] () { _view.correct (100); }, notes);
	item (*m, _("Set to Original Pitch"), [this] () { _view.correct (0); }, notes);
	separator (*m);
	action_item (*m, "Region", "normalize-region", _("Normalize Region Gain"));
	action_item (*m, "Region", "reverse-region", _("Reverse"));
	action_item (*m, "Editor", "logic-remove-silence", _("Remove Silence from Audio Region\u2026"));
	_menus->menu_below (*m, _menus->left_of (1));
}

void
FlexEditor::view_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	std::shared_ptr<Track> t = _track.lock ();
	check_item (*m, _("Show Flex"), t && flex_track (t).on, [this] () { flex_clicked (); });
	check_item (*m, _("Catch Playhead"), _catch->get_active (0), [this] () {
		_catch->set_active (0, !_catch->get_active (0));
		_view.set_catch (_catch->get_active (0));
	});
	separator (*m);
	item (*m, _("Zoom to Fit"), [this] () { _view.zoom_to_fit (); });
	_menus->menu_below (*m, _menus->left_of (2));
}

} // namespace Logic
