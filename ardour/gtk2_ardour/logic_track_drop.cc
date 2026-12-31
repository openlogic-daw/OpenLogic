/*
 * OpenLogic - what is seen while files are dragged over the Tracks area
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include <glibmm/miscutils.h>
#include <ytkmm/window.h>

#include "ardour/audiofilesource.h"
#include "ardour/session.h"
#include "ardour/smf_source.h"

#include "audio_time_axis.h"
#include "editor.h"
#include "editor_cursors.h"
#include "logic_cursors.h"
#include "logic_dialogs.h"
#include "logic_panels.h"
#include "logic_track_drop.h"
#include "logic_widgets.h"
#include "midi_time_axis.h"
#include "verbose_cursor.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace Temporal;

namespace Logic {

static bool
is_midi (std::string const& path)
{
	return SMFSource::safe_midi_file_extension (path);
}

static std::string
name_of (std::string const& path)
{
	const std::string            n = Glib::path_get_basename (path);
	const std::string::size_type d = n.rfind ('.');
	return d == std::string::npos || d == 0 ? n : n.substr (0, d);
}

/* ---- the region ---- */

class TrackDrop::Ghost : public ArdourCanvas::Rectangle
{
public:
	Ghost (ArdourCanvas::Item* parent)
		: ArdourCanvas::Rectangle (parent)
	{
		set_ignore_events (true);
		set_fill (false);
		set_outline (false);
		hide ();
	}

	std::string name, hint;
	Color       color = 0x366eabff;

	void render (ArdourCanvas::Rect const& area, Cairo::RefPtr<Cairo::Context> ctx) const
	{
		const ArdourCanvas::Rect self = item_to_window (_rect), d = self.intersection (area);
		if (!d) {
			return;
		}
		cairo_t*     cr = ctx->cobj ();
		const double s  = scale ();
		const double L  = std::max (self.x0, area.x0 - 40), R = std::min (self.x1, area.x1 + 40), w = std::max (2., R - L) / s, h = self.height () / s;
		cairo_save (cr);
		cairo_rectangle (cr, d.x0, d.y0, d.width (), d.height ());
		cairo_clip (cr);
		cairo_translate (cr, L, self.y0);
		cairo_scale (cr, s, s);
		/* the colour of the region, 80% over what is below */
		rounded (cr, 0, 0, w, h, std::min (4.5, w / 2));
		set_color (cr, (color & 0xffffff00) | 0xcc);
		cairo_fill (cr);
		const double tx = (std::max (self.x0, 0.) - L) / s + 5;
		if (w - tx > 12) {
			text (cr, name, tx, 8.5, 12, 0xcbe4feb0, Left, 300, w - tx - 5);
		}
		if (!hint.empty () && w > text_width (hint, 12) + 20 && h > 50) {
			text (cr, hint, w / 2, h / 2, 12, 0xffffff38, Center);
		}
		cairo_restore (cr);
	}
};

/* ---- the list ---- */

static char const* const kinds[] = {
	N_("Quick Sampler (Original)"), N_("Quick Sampler (Optimized)"), N_("Drum Machine Designer"), N_("Sample Alchemy"), N_("Sampler (Zone Per Note)")
};

/* there is no granular synthesizer for it */
static bool
possible (int kind)
{
	return kind != TrackDrop::Alchemy;
}

class TrackDrop::List : public Area
{
public:
	static constexpr double head = 34, row = 23, pad = 8;

	List () : Area (100, 100)
	{
		set_no_show_all ();
		/* or it would be below the headers, that have theirs */
		set_visible_window (true);
		set_app_paintable (true);
	}

	/** only the hint, or the list with the row below @p y; in design pixels */
	void set (bool open, double y)
	{
		int now = -1;
		if (open) {
			const int i = (int) floor ((y - head - pad) / row);
			now         = i >= 0 && i < n_kinds && possible (i) ? i : -1;
		}
		if (open != _open || now != _now) {
			_open = open;
			_now  = now;
			queue_draw ();
		}
	}
	int now () const { return _open ? _now : -1; }
	/** the two lines of the hint */
	void say (std::string const& a, std::string const& b)
	{
		if (a != _said[0] || b != _said[1]) {
			_said[0] = a;
			_said[1] = b;
			queue_draw ();
		}
	}
	static double tall () { return head + 2 * pad + n_kinds * row + 6; }

protected:
	void paint (cairo_t* cr, double w, double h)
	{
		if (!_open) {
			fill_rect (cr, 0, 0, w, h, 0x262626ff);
			text (cr, _said[0], w / 2, h / 2 - 8, 12, 0x6c6c6cff, Center);
			text (cr, _said[1], w / 2, h / 2 + 8, 12, 0x6c6c6cff, Center);
			return;
		}
		fill_rect (cr, 0, 0, w, h, 0x3a3a3aff);
		text (cr, _("Create New Track using:"), 14, 17, 12.5, 0xffffffff);
		fill_rounded (cr, 7, head, w - 14, 2 * pad + n_kinds * row, 6, 0x2d2d2dff);
		for (int i = 0; i < n_kinds; ++i) {
			const double y = head + pad + i * row;
			if (i == _now) {
				fill_rect (cr, 7, y, w - 14, row, 0x1b4d7dff);
			}
			text (cr, _(kinds[i]), 14, y + row / 2, 12.5, possible (i) ? 0xffffffff : 0x777777ff);
		}
	}

private:
	bool        _open = false;
	int         _now  = -1;
	std::string _said[2];
};

/* ---- */

TrackDrop::TrackDrop (Editor& e)
	: _editor (e)
	, _ghost (new Ghost (e.get_trackview_group ()))
	, _list (new List)
{
	_editor.controls_layout.put (*_list, 0, 0);
}

TrackDrop::~TrackDrop ()
{
	delete _list;
}

double
TrackDrop::end_of_tracks () const
{
	double y = 0;
	for (auto const& t : _editor.get_track_views ()) {
		if (!t->hidden ()) {
			y = std::max<double> (y, t->y_position () + t->effective_height ());
		}
	}
	return y;
}

samplecnt_t
TrackDrop::length_of (std::string const& path)
{
	auto i = _lengths.find (path);
	if (i == _lengths.end ()) {
		samplecnt_t   n = 0;
		SoundFileInfo info;
		std::string   err;
		if (!is_midi (path) && AudioFileSource::safe_audio_file_extension (path) && AudioFileSource::get_soundfile_info (path, info, err) && info.samplerate > 0) {
			n = (samplecnt_t) rint ((double) info.length * _editor.session ()->sample_rate () / info.samplerate);
		}
		i = _lengths.insert ({ path, n }).first;
	}
	return i->second;
}

void
TrackDrop::over (int x, int y, bool side, std::vector<std::string> const& paths)
{
	if (!_editor.session ()) {
		return;
	}
	_paths = paths;
	side ? over_side (x, y) : over_canvas (x, y);
}

void
TrackDrop::over_canvas (int x, int y)
{
	_editor.logic_drop_guide (x, y);

	const double end   = end_of_tracks ();
	const bool   audio = std::any_of (_paths.begin (), _paths.end (), [] (std::string const& p) { return !is_midi (p) && AudioFileSource::safe_audio_file_extension (p); });

	/* the hint of the headers, where a new track would be */
	const double top = _editor.vertical_adjustment.get_value (), room = _editor.controls_layout.get_height () - (end - top);
	if (audio && room > px (44)) {
		_list->set (false, 0);
		_list->say (_("Drag audio files here"), _("to create instrument tracks."));
		_list->set_size_request (_editor.controls_layout.get_width (), std::min<double> (room, px (92)));
		_editor.controls_layout.move (*_list, 0, end);
		_list->show ();
	} else {
		_list->hide ();
	}

	if (_paths.empty ()) {
		_ghost->hide ();
		return;
	}
	std::string const& path = _paths.front ();
	const bool         midi = is_midi (path);
	if (!midi && !AudioFileSource::safe_audio_file_extension (path)) {
		_ghost->hide ();
		return;
	}

	GdkEvent ev;
	double   cx, cy;
	ev.type         = GDK_MOTION_NOTIFY;
	ev.motion.x     = x;
	ev.motion.y     = y;
	ev.motion.state = Gdk::BUTTON1_MASK;
	timepos_t where (_editor.window_event_sample (&ev, &cx, &cy));
	_editor.snap_to (where);

	/* on a track of its kind, or below the last one */
	double       y0 = end, h = TimeAxisView::preset_height (HeightNormal);
	TimeAxisView* const tv = _editor.trackview_by_y_position (cy, false).first;
	if (tv) {
		if (midi ? !dynamic_cast<MidiTimeAxisView*> (tv) : !dynamic_cast<AudioTimeAxisView*> (tv)) {
			_ghost->hide ();
			return;
		}
		y0 = tv->y_position ();
		h  = tv->effective_height ();
	}
	TempoMap::SharedPtr map (TempoMap::use ());
	samplecnt_t         n = length_of (path);
	if (n <= 0) {
		const BBT_Time b = map->bbt_at (where);
		n                = timepos_t (map->quarters_at (BBT_Argument (b.bars + 1, 1, 0))).samples () - timepos_t (map->quarters_at (BBT_Argument (b.bars, 1, 0))).samples ();
	}
	const double x0 = _editor.sample_to_pixel_unrounded (where.samples ()), x1 = _editor.sample_to_pixel_unrounded (where.samples () + n);
	_ghost->name    = name_of (path);
	_ghost->hint    = tv ? "" : midi ? _("Drag MIDI files here to create instrument tracks.") : _("Drag audio files here to create audio tracks.");
	_ghost->color   = tv ? (Color) tv->color ().get_red () / 257 << 24 | (Color) tv->color ().get_green () / 257 << 16 | (Color) tv->color ().get_blue () / 257 << 8 | 0xff : midi ? 0x35c04fff : 0x366eabff;
	_ghost->set (ArdourCanvas::Rect (x0, y0, std::max (x0 + 3, x1), y0 + h - 1));
	_ghost->show ();
	_ghost->raise_to_top ();

	const ArdourCanvas::Duple below = _ghost->item_to_window (ArdourCanvas::Duple (x0, y0 + h));
	_editor.verbose_cursor ().set_rows ("", {
		{ _("Position:"), position_text (where, false), "", false },
		{ _("Length:"), position_text (where + timecnt_t (n), true, where), "", false },
	});
	_editor.verbose_cursor ().place (below.x, below.y + 8);
	_editor.verbose_cursor ().show ();
}

void
TrackDrop::over_side (int, int y)
{
	_ghost->hide ();
	_editor.logic_drop_leave (Glib::RefPtr<Gdk::DragContext> (), 0);
	if (std::none_of (_paths.begin (), _paths.end (), [] (std::string const& p) { return !is_midi (p) && AudioFileSource::safe_audio_file_extension (p); })) {
		_list->hide ();
		return;
	}
	/* below the tracks, or over the last ones if it does not fit */
	const double top = _editor.vertical_adjustment.get_value (), all = _editor.controls_layout.get_height (), h = px (List::tall ());
	const double at  = std::max (top, std::min (end_of_tracks (), top + all - h));
	_list->set_size_request (_editor.controls_layout.get_width (), h);
	_editor.controls_layout.move (*_list, 0, at);
	_list->set (true, (y - (at - top)) / scale ());
	_list->show ();
	if (GdkWindow* w = _list->get_window () ? _list->get_window ()->gobj () : 0) {
		gdk_window_raise (w);
	}
}

void
TrackDrop::leave ()
{
	_ghost->hide ();
	_list->hide ();
	_list->set (false, 0);
	_editor.logic_drop_leave (Glib::RefPtr<Gdk::DragContext> (), 0);
}

void
TrackDrop::drop (int x, int y, std::vector<std::string> const& paths)
{
	over (x, y, true, paths);
	const int kind = _list->now ();
	leave ();
	if (kind >= 0) {
		std::vector<std::string> audio;
		for (auto const& p : paths) {
			if (!is_midi (p) && AudioFileSource::safe_audio_file_extension (p)) {
				audio.push_back (p);
			}
		}
		_editor.logic_files_to_sampler (audio, kind);
	}
}

/* ---- an instrument of the Browser ---- */

/** 0: not in the Tracks area, 1: over a track, 2: below the last one */
int
TrackDrop::zone_at (int x, int y) const
{
	Gtk::Widget* const parts[] = { &_editor.controls_layout, _editor._track_canvas };
	for (Gtk::Widget* w : parts) {
		if (!w->get_mapped () || !w->get_window ()) {
			continue;
		}
		int ox = 0, oy = 0;
		w->get_window ()->get_origin (ox, oy);
		const Gtk::Allocation a = w->get_allocation ();
		if (x < ox || y < oy || x >= ox + a.get_width () || y >= oy + a.get_height ()) {
			continue;
		}
		/* the canvas has the ruler above */
		int sx = 0, sy = 0;
		_editor.controls_layout.get_window ()->get_origin (sx, sy);
		if (y < sy) {
			return 0;
		}
		return y - sy + _editor.vertical_adjustment.get_value () >= end_of_tracks () ? 2 : 1;
	}
	return 0;
}

/** the blue border of the Tracks area: whatever is carried would fall there */
void
TrackDrop::show_frame (bool yn)
{
	if (!yn) {
		for (auto& f : _frame) {
			f.reset ();
		}
		return;
	}
	/* from the menus of the area to its end, without the editors below */
	Gtk::VBox& all = _editor.content_main_vbox;
	if (_frame[0] || !all.get_window ()) {
		return;
	}
	int x = 0, y = 0;
	all.get_window ()->get_origin (x, y);
	const Gtk::Allocation a = all.get_allocation ();
	const int             t = px (2), w = a.get_width (), h = a.get_height ();
	x += a.get_x ();
	y += a.get_y ();
	const int box[4][4] = { { x, y, w, t }, { x, y + h - t, w, t }, { x, y, t, h }, { x + w - t, y, t, h } };
	for (int i = 0; i < 4; ++i) {
		_frame[i].reset (new Gtk::Window (Gtk::WINDOW_POPUP));
		_frame[i]->modify_bg (Gtk::STATE_NORMAL, Gdk::Color ("#3f79b4"));
		_frame[i]->set_size_request (box[i][2], box[i][3]);
		_frame[i]->resize (box[i][2], box[i][3]);
		_frame[i]->move (box[i][0], box[i][1]);
		_frame[i]->show ();
	}
}

void
TrackDrop::point (bool plus)
{
	if (!_grab || _plus == (int) plus) {
		return;
	}
	_plus = plus;
	static Gdk::Cursor arrow (Gdk::LEFT_PTR);
	/* the grab of the button has no pointer of its own: one that has it takes its place */
	gdk_pointer_grab (_grab, FALSE, GdkEventMask (GDK_POINTER_MOTION_MASK | GDK_BUTTON_MOTION_MASK | GDK_BUTTON_RELEASE_MASK), 0,
	                  (plus ? cursor (CopyCursor) : &arrow)->gobj (), GDK_CURRENT_TIME);
}

void
TrackDrop::unpoint ()
{
	if (_grab && _plus >= 0) {
		gdk_pointer_ungrab (GDK_CURRENT_TIME);
	}
	_grab = 0;
	_plus = -1;
}

void
TrackDrop::carry (int x, int y, std::string const& name, std::function<void (cairo_t*, double, double)> picture)
{
	const double w = std::min (260., 32 + text_width (name, 13, 600) + 10);
	_pill.reset (new Gtk::Window (Gtk::WINDOW_POPUP));
	plain_window (*_pill);
	Painter* p = Gtk::manage (new Painter (w, 26, [name, picture] (cairo_t* cr, double w, double h) {
		fill_rect (cr, 0, 0, w, h, 0x0c4a7bff);
		picture (cr, 6, 4.5);
		text (cr, name, 32, h / 2, 13, 0xd6e6f4ff, Left, 600, w - 38);
	}));
	GdkEvent* ev = gtk_get_current_event ();
	_grab        = ev ? ev->any.window : 0;
	_plus        = -1;
	if (ev) {
		gdk_event_free (ev);
	}
	_pill->add (*p);
	p->show ();
	_pill->resize (px (w), px (26));
	_pill->set_opacity (.85);
	carry_to (x, y);
	_pill->show ();
}

void
TrackDrop::carry_to (int x, int y)
{
	if (!_pill) {
		return;
	}
	_pill->move (x + px (8), y - px (13));
	const int  zone = zone_at (x, y);
	const bool in   = zone > 0;
	show_frame (in);
	point (zone == 2);

	const double end = end_of_tracks (), top = _editor.vertical_adjustment.get_value (), room = _editor.controls_layout.get_height () - (end - top);
	if (in && room > px (44)) {
		_list->set (false, 0);
		_list->say (_("Drag here to create"), _("a new track."));
		_list->set_size_request (_editor.controls_layout.get_width (), std::min<double> (room, px (92)));
		_editor.controls_layout.move (*_list, 0, end);
		_list->show ();
	} else {
		_list->hide ();
	}
}

bool
TrackDrop::let_go (int x, int y)
{
	unpoint ();
	const bool there = _pill && zone_at (x, y) == 2;
	_pill.reset ();
	show_frame (false);
	_list->hide ();
	return there;
}

/* ---- a sound of the Browser ---- */

bool
TrackDrop::place_in (int& x, int& y, bool& side) const
{
	Gtk::Widget* const parts[] = { &_editor.controls_layout, _editor._track_canvas };
	for (int i = 0; i < 2; ++i) {
		if (!parts[i]->get_mapped () || !parts[i]->get_window ()) {
			continue;
		}
		int ox = 0, oy = 0;
		parts[i]->get_window ()->get_origin (ox, oy);
		const Gtk::Allocation a = parts[i]->get_allocation ();
		if (x >= ox && y >= oy && x < ox + a.get_width () && y < oy + a.get_height ()) {
			x -= ox;
			y -= oy;
			side = i == 0;
			return true;
		}
	}
	return false;
}

void
TrackDrop::carry_sound (int x, int y, std::string const& path)
{
	if (!_pill) {
		return;
	}
	int        cx = x, cy = y;
	bool       side = false;
	const bool in   = place_in (cx, cy, side);
	in ? over (cx, cy, side, std::vector<std::string> (1, path)) : leave ();
	show_frame (in);
	point (in);
	/* over the tracks there is already the region, with its name */
	_pill->set_opacity (in && !side ? .01 : .85);
	_pill->move (x + px (8), y - px (13));
}

void
TrackDrop::let_sound_go (int x, int y, std::string const& path)
{
	unpoint ();
	const bool carried = _pill != 0;
	_pill.reset ();
	show_frame (false);
	bool side = false;
	if (!carried || !place_in (x, y, side) || !_editor.session ()) {
		leave ();
		return;
	}
	const std::vector<std::string> paths (1, path);
	if (side) {
		drop (x, y, paths);
		return;
	}
	GdkEvent ev;
	double   cx, cy;
	ev.type         = GDK_MOTION_NOTIFY;
	ev.motion.x     = x;
	ev.motion.y     = y;
	ev.motion.state = Gdk::BUTTON1_MASK;
	timepos_t where (_editor.window_event_sample (&ev, &cx, &cy));
	_editor.snap_to (where);
	leave ();
	Editor* e = &_editor;
	/* not from inside of the release: an import can show its progress */
	Glib::signal_idle ().connect_once ([e, paths, where, cy] () { e->drop_paths_part_two (paths, where, cy, true, false); });
}

} // namespace Logic
