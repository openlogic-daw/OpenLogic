/*
 * OpenLogic - Live Loops
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include <ytkmm/filechooserdialog.h>
#include <ytkmm/stock.h>

#include "ardour/audioregion.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/playlist.h"
#include "ardour/region_factory.h"
#include "ardour/session.h"
#include "ardour/track.h"

#include "editor.h"
#include "logic_editors.h"
#include "logic_loops.h"
#include "logic_menus.h"
#include "logic_tracks.h"
#include "region_selection.h"
#include "region_view.h"
#include "route_time_axis.h"
#include "selection.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

static const double cell_w = 92, divider_w = 34, scene_h = 36;
static const int    n_scenes = 16;

struct Start {
	char const* name;
	int         bars, beats;
};
static Start const starts[] = { { N_("Off"), 0, 0 }, { N_("1 Beat"), 0, 1 }, { N_("1 Bar"), 1, 0 }, { N_("2 Bars"), 2, 0 }, { N_("4 Bars"), 4, 0 }, { N_("8 Bars"), 8, 0 } };

LoopGrid::LoopGrid (Editor& e)
	: Area (5 * cell_w + divider_w, 100)
	, _editor (e)
	, _sx (0)
	, _end ([this] () { queue_draw (); }, 0)
	, _state (0)
	, _hover (Nothing)
	, _hover_row (-1)
	, _hover_col (-1)
	, _q (2)
{
	_timer      = Timers::super_rapid_connect (sigc::mem_fun (*this, &LoopGrid::poll));
	_turn_timer = Timers::smooth_connect (sigc::mem_fun (*this, &LoopGrid::turn));
}

LoopGrid::~LoopGrid ()
{
	_timer.disconnect ();
	_turn_timer.disconnect ();
}

void
LoopGrid::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
	_rings.clear ();
	_clip.reset ();
	_held.reset ();
	_sx = 0;
	queue_draw ();
}

double
LoopGrid::top () const
{
	return RulerHeight + (_editor.logic_globals_shown () ? Ruler::globals_height () : 0);
}

double
LoopGrid::grid_w () const
{
	return design_width () - divider_w;
}

std::vector<LoopGrid::Row>
LoopGrid::rows () const
{
	std::vector<Row> v;
	const double     scroll = _editor.vertical_adjustment.get_value ();
	for (auto const& t : _editor.get_track_views ()) {
		RouteTimeAxisView* r = dynamic_cast<RouteTimeAxisView*> (t);
		if (!r || r->hidden () || r->y_position () < 0) {
			continue;
		}
		v.push_back ({ r, r->route ()->triggerbox (), top () + (r->y_position () - scroll) / scale (), r->current_height () / scale () });
	}
	return v;
}

TriggerPtr
LoopGrid::trigger (Row const& r, int col) const
{
	return r.box && col >= 0 && col < n_scenes ? r.box->trigger (col) : TriggerPtr ();
}

LoopGrid::Part
LoopGrid::part_at (double x, double y, int& row, int& col) const
{
	row = col = -1;
	const double h = design_height ();
	if (y < top ()) {
		return y < 36 ? (x < 150 ? Quantize : x > grid_w () - 40 && x < grid_w () ? Record : Nothing) : Nothing;
	}
	if (x < grid_w ()) {
		col = (int) floor ((x + _sx) / cell_w);
	}
	if (y > h - scene_h) {
		return col >= 0 ? Scene : StopAll;
	}
	const std::vector<Row> v = rows ();
	for (size_t i = 0; i < v.size (); ++i) {
		if (y >= v[i].y && y < v[i].y + v[i].h) {
			row = i;
			return !v[i].box ? Nothing : col >= 0 ? Cell : Divider;
		}
	}
	return Nothing;
}

/** the cells that sound turn with each frame, and only they are painted */
void
LoopGrid::turn ()
{
	if (!_session || _session->deletion_in_progress () || !get_mapped ()) {
		return;
	}
	const Gtk::Allocation a = get_allocation ();
	const double          s = scale ();
	for (auto const& r : rows ()) {
		for (int k = 0; r.box && k < n_scenes; ++k) {
			TriggerPtr t = trigger (r, k);
			if (t && t->active ()) {
				queue_draw_area (a.get_x () + (int) floor ((k * cell_w - _sx) * s), a.get_y () + (int) floor (r.y * s), (int) ceil (cell_w * s) + 1, (int) ceil (r.h * s) + 1);
			}
		}
	}
}

void
LoopGrid::poll ()
{
	if (!_session || _session->deletion_in_progress () || !get_mapped ()) {
		return;
	}
	/* everything that paint() shows; without changes there is nothing to do */
	size_t h = 0;
	mix (h, top ());
	mix (h, TriggerBox::cue_recording ());
	for (auto const& r : rows ()) {
		mix (h, r.y);
		mix (h, r.h);
		mix (h, (Color) r.view->route ()->presentation_info ().color ());
		if (!r.box) {
			continue;
		}
		mix (h, (int) r.box->record_enabled ());
		mix (h, r.box->armed ());
		mix (h, r.box->currently_playing () != 0);
		for (int k = 0; k < n_scenes; ++k) {
			TriggerPtr t = trigger (r, k);
			if (!t) {
				continue;
			}
			std::shared_ptr<Region> const g = t->the_region ();
			mix (h, (void const*) g.get ());
			mix (h, t->armed ());
			if (!g) {
				if (t->armed () && r.box->armed ()) {
					mix (h, blink_on (1));
				}
				continue;
			}
			const Trigger::State st = t->state ();
			mix (h, g->name ());
			mix (h, (int) st);
			mix (h, t->active ());
			if (st == Trigger::WaitingToStart || st == Trigger::WaitingToStop || st == Trigger::WaitingForRetrigger) {
				mix (h, blink_on (.4));
			}
		}
	}
	if (h != _state) {
		_state = h;
		queue_draw ();
	}
}

static double
number (Beats const& b)
{
	return DoubleableBeats (b).to_double ();
}

/** the content of a cell goes around a circle */
static void
make_ring (std::shared_ptr<Region> r, std::vector<float>& v)
{
	v.assign (96, .06f);
	if (std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (r)) {
		std::vector<PeakData> p (v.size ());
		const samplecnt_t     got = a->read_peaks (&p[0], v.size (), 0, a->length_samples (), 0, (double) a->length_samples () / v.size ());
		for (samplecnt_t i = 0; i < std::min<samplecnt_t> (got, v.size ()); ++i) {
			v[i] = std::max (.06f, std::min (1.f, std::max (p[i].max, -p[i].min)));
		}
	} else if (std::shared_ptr<MidiRegion> m = std::dynamic_pointer_cast<MidiRegion> (r)) {
		MidiModel::ReadLock lock (m->model ()->read_lock ());
		const double        len = std::max (.01, number (m->length ().beats ())), s = number (m->start ().beats ());
		for (auto const& n : m->model ()->notes ()) {
			const double a = (number (n->time ()) - s) / len, b = a + number (n->length ()) / len;
			for (int i = std::max (0, (int) (a * v.size ())); i < std::min<int> (v.size (), (int) ceil (b * v.size ())); ++i) {
				v[i] = std::max (v[i], .25f + n->note () / 170.f);
			}
		}
	}
}

void
LoopGrid::paint_cell (cairo_t* cr, Row const& row, int col, double x, double y, double w, double h)
{
	TriggerPtr              t     = trigger (row, col);
	std::shared_ptr<Region> r     = t ? t->the_region () : std::shared_ptr<Region> ();
	const bool              hover = _hover == Cell && _hover_col == col;
	const Tones             c     = tones ((Color) row.view->route ()->presentation_info ().color () | 0xff);

	if (!r) {
		fill_rounded (cr, x, y, w, h, 6, hover ? 0x353535ff : 0x2a2a2aff);
		if (row.box->armed () && t && t->armed ()) {
			cairo_arc (cr, x + w / 2, y + h / 2, 7, 0, 2 * M_PI);
			set_color (cr, blink_on (1) ? 0xe5352dff : 0x7a1d19ff);
			if (row.box->record_enabled () == Recording) {
				cairo_new_path (cr);
				fill_rounded (cr, x, y, w, h, 6, 0xb3262bff);
				cairo_arc (cr, x + w / 2, y + h / 2, 7, 0, 2 * M_PI);
				set_color (cr, 0xffffffff);
			}
			cairo_fill (cr);
		} else if (hover) {
			icon (cr, "mas", x + w / 2 - 7, y + h / 2 - 7, 14, 0x8f8f8fff, 0x353535ff);
		}
		return;
	}
	const Trigger::State st      = t->state ();
	const bool           playing = t->active (), queued = st == Trigger::WaitingToStart || st == Trigger::WaitingToStop || st == Trigger::WaitingForRetrigger;
	const bool           blink   = queued && blink_on (.4);

	cairo_save (cr);
	rounded (cr, x, y, w, h, 6);
	cairo_clip (cr);
	const bool recording = t->armed () && row.box->record_enabled () == Recording;
	fill_rect (cr, x, y, w, h, recording ? 0xb3262bff : c.body);
	fill_rect (cr, x, y, w, 1, 0xffffff26);

	auto ring = _rings.find (r->id ());
	if (ring == _rings.end ()) {
		ring = _rings.insert ({ r->id (), std::vector<float> () }).first;
		make_ring (r, ring->second);
	}
	const bool   name = h > 44;
	const double cx = x + w / 2, cy = y + (h - (name ? 14 : 0)) / 2, rad = std::max (6., std::min (w, h - (name ? 14 : 0)) / 2 - 5), in = rad * .38;
	if (playing) {
		const double f = t->position_as_fraction ();
		cairo_move_to (cr, cx, cy);
		cairo_arc (cr, cx, cy, rad + 2, -M_PI / 2, -M_PI / 2 + 2 * M_PI * std::min (1., std::max (0., f)));
		cairo_close_path (cr);
		set_color (cr, 0xffffff38);
		cairo_fill (cr);
	}
	set_color (cr, c.content);
	cairo_set_line_width (cr, std::max (1., 2 * M_PI * in / 96 * 1.1));
	for (size_t i = 0; i < ring->second.size (); ++i) {
		const double a = -M_PI / 2 + 2 * M_PI * i / ring->second.size (), l = in + (rad - in) * ring->second[i];
		cairo_move_to (cr, cx + in * cos (a), cy + in * sin (a));
		cairo_line_to (cr, cx + l * cos (a), cy + l * sin (a));
	}
	cairo_stroke (cr);
	if (hover || playing || blink) {
		icon (cr, playing && hover ? "parar" : "reproducir", cx - in * .6, cy - in * .6, in * 1.2, 0xffffffff, c.body);
	}
	if (name) {
		text (cr, r->name (), cx, y + h - 9, 10.5, 0xf3f6f7ff, Center, 300, w - 8);
	}
	cairo_restore (cr);
	if (playing || blink) {
		rounded (cr, x + .75, y + .75, w - 1.5, h - 1.5, 6);
		set_color (cr, c.title);
		cairo_set_line_width (cr, 1.5);
		cairo_stroke (cr);
	}
}

void
LoopGrid::paint (cairo_t* cr, double w, double h)
{
	const double gw = grid_w (), y0 = top ();
	_sx = std::max (0., std::min (n_scenes * cell_w - gw, _sx));
	const double keep = _sx;
	_sx += _end.value ();
	fill_rect (cr, 0, 0, w, h, 0x1c1c1cff);

	const std::vector<Row> v = rows ();
	cairo_save (cr);
	cairo_rectangle (cr, 0, y0, w, h - y0 - scene_h);
	cairo_clip (cr);
	double left, above, right, below;
	cairo_clip_extents (cr, &left, &above, &right, &below);
	for (size_t i = 0; i < v.size (); ++i) {
		Row const& r = v[i];
		if (r.y > below || r.y + r.h < above) {
			continue;
		}
		if (r.box) {
			const int keep = _hover_col;
			if (_hover_row != (int) i) {
				_hover_col = -1;
			}
			for (int k = std::max (0, (int) ((_sx + left) / cell_w)); k < n_scenes && k * cell_w - _sx < std::min (gw, right); ++k) {
				paint_cell (cr, r, k, k * cell_w - _sx + 1.5, r.y + 1.5, cell_w - 3, r.h - 3);
			}
			_hover_col = keep;
		}
		/* what is heard: the cell, or the regions of the track */
		fill_rect (cr, gw, r.y, divider_w, r.h - 1, 0x262626ff);
		if (r.box) {
			const bool cell = r.box->currently_playing () != 0;
			const bool hot  = _hover == Divider && _hover_row == (int) i;
			if (cell) {
				/* the regions of this track are silent */
				fill_rounded (cr, gw + 5, r.y + r.h / 2 - 13, 24, 26, 6, hot ? 0xffffff40 : 0xffffff24);
			}
			icon (cr, cell ? "parar" : "derecha", gw + divider_w / 2 - 7, r.y + r.h / 2 - 7, 14, hot ? 0xffffffff : cell ? tones ((Color) r.view->route ()->presentation_info ().color () | 0xff).icon : 0x8a8a8aff, 0x262626ff);
		}
		fill_rect (cr, 0, r.y + r.h - 1, w, 1, 0x111111ff);
	}
	cairo_restore (cr);
	fill_rect (cr, gw, 0, 1, h, 0x0c0c0cff);
	fill_rect (cr, w - 1, 0, 1, h, 0x0c0c0cff);

	/* Quantize Start, and recording of what is played with the cells */
	fill_rect (cr, 0, 0, w - 1, y0, 0x222222ff);
	fill_rect (cr, 0, y0 - 1, w, 1, 0x0c0c0cff);
	text (cr, _("Quantize Start:"), 8, 20, 11.5, 0xa3a3a3ff);
	fill_rounded (cr, 88, 9, 74, 22, 5, _hover == Quantize ? 0x404040ff : 0x333333ff);
	text (cr, _(starts[_q].name), 96, 20.5, 12, 0xecececff);
	icon (cr, "sube_baja", 146, 14, 12, 0xbbbbbbff);
	const bool rec = TriggerBox::cue_recording ();
	fill_rounded (cr, gw - 36, 9, 28, 22, 5, rec ? 0x8f1f1aff : _hover == Record ? 0x404040ff : 0x333333ff);
	icon (cr, "grabar", gw - 29, 13, 14, rec ? 0xffffffff : 0xff5a5aff, 0x333333ff);

	/* scenes */
	const double sy = h - scene_h;
	fill_rect (cr, 0, sy, w - 1, scene_h, 0x222222ff);
	fill_rect (cr, 0, sy, w, 1, 0x0c0c0cff);
	cairo_save (cr);
	cairo_rectangle (cr, 0, sy, gw, scene_h);
	cairo_clip (cr);
	for (int k = std::max (0, (int) (_sx / cell_w)); k < n_scenes && k * cell_w - _sx < gw; ++k) {
		const double x   = k * cell_w - _sx;
		const bool   hot = _hover == Scene && _hover_col == k;
		bool         on  = false;
		for (auto const& r : v) {
			TriggerPtr t = trigger (r, k);
			on           = on || (t && t->active ());
		}
		fill_rounded (cr, x + 4, sy + 6, cell_w - 8, 24, 5, on ? 0x025ca1ff : hot ? 0x404040ff : 0x333333ff);
		icon (cr, "reproducir", x + 11, sy + 12, 12, 0xecececff, 0x333333ff);
		text (cr, string_compose (_("Scene %1"), k + 1), x + 28, sy + 18.5, 11.5, 0xecececff, Left, 300, cell_w - 34);
	}
	cairo_restore (cr);
	_sx = keep;
	fill_rounded (cr, gw + 5, sy + 6, 24, 24, 5, _hover == StopAll ? 0x404040ff : 0x333333ff);
	icon (cr, "parar", gw + 11, sy + 12, 12, 0xecececff, 0x333333ff);
}

void
LoopGrid::quantize_menu ()
{
	Gtk::Menu* m = fresh (_menu);
	for (int i = 0; i < 6; ++i) {
		check_item (*m, _(starts[i].name), i == _q, [this, i] () {
			_q = i;
			for (auto const& r : rows ()) {
				if (r.box) {
					r.box->set_all_quantization (BBT_Offset (starts[i].bars, starts[i].beats, 0));
				}
			}
		});
	}
	popup_below (*m, *this, 88, 31);
}

void
LoopGrid::cell_menu (Row const& row, int col, GdkEventButton* ev)
{
	std::shared_ptr<TriggerBox> box = row.box;
	TriggerPtr                  t   = trigger (row, col);
	if (!t) {
		return;
	}
	std::shared_ptr<Region> r  = t->the_region ();
	std::shared_ptr<Track>  tr = row.view->track ();
	std::shared_ptr<Region> chosen;
	if (!_editor.get_selection ().regions.empty ()) {
		chosen = _editor.get_selection ().regions.front ()->region ();
		if (chosen->data_type () != box->data_type ()) {
			chosen.reset ();
		}
	}
	Gtk::Menu* m = fresh (_menu);
	item (*m, _("Add Selected Region"), [box, col, chosen] () { box->set_from_selection (col, chosen); }, chosen != 0);
	item (*m, _("Add File\u2026"), [this, box, col] () {
		Gtk::FileChooserDialog d (_("Add File"), Gtk::FILE_CHOOSER_ACTION_OPEN);
		d.add_button (Gtk::Stock::CANCEL, Gtk::RESPONSE_CANCEL);
		d.add_button (Gtk::Stock::OPEN, Gtk::RESPONSE_OK);
		if (d.run () == Gtk::RESPONSE_OK) {
			box->set_from_path (col, d.get_filename ());
		}
	});
	item (*m, _("Record into Cell"), [t] () { t->armed () ? t->disarm () : t->arm (); });
	separator (*m);
	item (*m, _("Copy"), [this, r] () { _clip = r; }, r != 0);
	item (*m, _("Paste"), [this, box, col] () { box->set_from_selection (col, _clip); }, _clip && _clip->data_type () == box->data_type ());
	item (*m, _("Copy to Tracks at Playhead"), [this, r, tr] () {
		std::shared_ptr<Playlist> p = tr->playlist ();
		_editor.begin_reversible_command (_("copy cell to tracks"));
		p->clear_changes ();
		p->add_region (RegionFactory::create (std::shared_ptr<Region const> (r), true), timepos_t (_session->transport_sample ()));
		_editor.add_command (new StatefulDiffCommand (p));
		_editor.commit_reversible_command ();
	}, r && tr);
	if (r) {
		separator (*m);
		struct {
			char const*          n;
			Trigger::LaunchStyle s;
		} const styles[] = { { _("Start / Stop"), Trigger::Toggle }, { _("Momentary"), Trigger::Gate }, { _("Retrigger"), Trigger::ReTrigger }, { _("One Shot"), Trigger::OneShot } };
		for (auto const& s : styles) {
			const Trigger::LaunchStyle v = s.s;
			check_item (*m, s.n, t->launch_style () == v, [t, v] () { t->set_launch_style (v); });
		}
	}
	separator (*m);
	item (*m, _("Delete"), [t] () { t->set_region (std::shared_ptr<Region> ()); }, r != 0);
	m->popup (ev->button, ev->time);
}

bool
LoopGrid::on_button_press_event (GdkEventButton* ev)
{
	editor_unfocus ();
	int        row, col;
	const Part p = part_at (ev->x / scale (), ev->y / scale (), row, col);
	if (!_session || ev->type != GDK_BUTTON_PRESS) {
		return true;
	}
	const std::vector<Row> v = rows ();
	switch (p) {
		case Cell: {
			TriggerPtr t = trigger (v[row], col);
			if (!t) {
				break;
			}
			if (ev->button != 1 || !t->the_region ()) {
				cell_menu (v[row], col, ev);
			} else if (t->active () && t->launch_style () != Trigger::Gate) {
				t->stop_quantized ();
			} else {
				_held = t;
				t->bang ();
			}
			break;
		}
		case Divider:
			v[row].box->stop_all_quantized ();
			break;
		case Scene:
			if (col < n_scenes) {
				_session->trigger_cue_row (col);
			}
			break;
		case StopAll:
			_session->trigger_stop_all (false);
			break;
		case Quantize:
			quantize_menu ();
			break;
		case Record:
			TriggerBox::set_cue_recording (!TriggerBox::cue_recording ());
			break;
		case Nothing:
			break;
	}
	queue_draw ();
	return true;
}

bool
LoopGrid::on_button_release_event (GdkEventButton*)
{
	if (_held) {
		_held->unbang ();
		_held.reset ();
	}
	return true;
}

bool
LoopGrid::on_motion_notify_event (GdkEventMotion* ev)
{
	const Part old = _hover;
	_hover         = part_at (ev->x / scale (), ev->y / scale (), _hover_row, _hover_col);
	const std::vector<Row> v = _hover == Divider ? rows () : std::vector<Row> ();
	const bool             silent = _hover_row >= 0 && _hover_row < (int) v.size () && v[_hover_row].box && v[_hover_row].box->currently_playing ();
	set_tip (_hover != Divider ? "" : silent ? _("A cell is playing: the regions of this track are silent. Click to hear them again.") : _("The regions of this track are heard."));
	if (old != _hover) {
		set_help (_hover == Scene ? _("Scene Trigger\nStarts all cells of the scene.") : _hover == Divider ? _("Track Activation\nStops the cell, and the regions of the track are heard again.") : _("Cell\nClick to start or stop the cell. Right-click for more options."));
	}
	queue_draw ();
	return false;
}

bool
LoopGrid::on_leave_notify_event (GdkEventCrossing*)
{
	_hover     = Nothing;
	_hover_row = _hover_col = -1;
	queue_draw ();
	return false;
}

bool
LoopGrid::on_scroll_event (GdkEventScroll* ev)
{
	if (ev->direction == GDK_SCROLL_LEFT || ev->direction == GDK_SCROLL_RIGHT || (ev->state & GDK_SHIFT_MASK)) {
		_end.scroll (_sx, (ev->direction == GDK_SCROLL_LEFT || ev->direction == GDK_SCROLL_UP ? -1 : 1) * 46, 0, n_scenes * cell_w - grid_w ());
		queue_draw ();
		return true;
	}
	return _editor.control_layout_scroll (ev);
}

} // namespace Logic
