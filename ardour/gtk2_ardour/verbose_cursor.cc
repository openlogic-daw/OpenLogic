/*
 * Copyright (C) 2011-2012 Carl Hetherington <carl@carlh.net>
 * Copyright (C) 2011-2014 David Robillard <d@drobilla.net>
 * Copyright (C) 2011-2017 Paul Davis <paul@linuxaudiosystems.com>
 * Copyright (C) 2014-2017 Robin Gareus <robin@gareus.org>
 * Copyright (C) 2015 Tim Mayberry <mojofunk@gmail.com>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc.,
 * 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */

#include <algorithm>
#include <string>
#include <vector>

#include "canvas/canvas.h"
#include "canvas/debug.h"
#include "canvas/item.h"
#include "canvas/scroll_group.h"

#include "editing_context.h"
#include "logic_panels.h"
#include "logic_widgets.h"
#include "verbose_cursor.h"

#include "pbd/i18n.h"

using namespace std;
using namespace ARDOUR;
using namespace Temporal;

/** The help tag of Logic: a dark box that says what a drag is doing */
class LogicTag : public ArdourCanvas::Item
{
public:
	LogicTag (ArdourCanvas::Item* parent)
		: ArdourCanvas::Item (parent)
		, _offset (10, 10)
		, _placed (false)
		, _w (0)
		, _h (0)
		, _col (0)
	{
		_canvas->MouseMotion.connect (sigc::mem_fun (*this, &LogicTag::follow));
		set_ignore_events (true);
		hide ();
	}

	void set (std::string const& title, std::vector<VerboseCursor::Row> const& rows)
	{
		if (_title == title && _rows == rows) {
			return;
		}
		begin_change ();
		_title = title;
		_rows  = rows;
		_col   = 0;
		double values = 0;
		for (auto const& r : _rows) {
			if (!r.label.empty ()) {
				_col = std::max (_col, Logic::text_width (r.label, 12) + 7);
			}
		}
		for (auto const& r : _rows) {
			const double v = Logic::text_width (r.value, 12, 300, Logic::Tabular), e = Logic::text_width (r.extra, 12, 300, Logic::Tabular);
			values = std::max (values, (r.label.empty () ? 0 : _col) + v + (e > 0 ? e + 24 : 0));
		}
		_w = ceil (std::max (values, _title.empty () ? 0 : Logic::text_width (_title, 12, 400)) + 20);
		_h = 11 + 16 * (_rows.size () + (_title.empty () ? 0 : 1));
		set_bbox_dirty ();
		end_change ();
	}

	void set_offset (ArdourCanvas::Duple const& d) { _offset = d; }

	void place (ArdourCanvas::Duple const& p)
	{
		_placed = true;
		_tip    = p;
		put ();
	}

	void appear ()
	{
		if (visible ()) {
			return;
		}
		show ();
		ArdourCanvas::Duple p;
		if (!_placed && _canvas->get_mouse_position (p)) {
			follow (p);
		}
	}

	void vanish ()
	{
		hide ();
		_placed = false;
		_offset = ArdourCanvas::Duple (10, 10);
	}

	void compute_bounding_box () const
	{
		const double z = Logic::scale ();
		_bounding_box  = ArdourCanvas::Rect (-2, -8 * z, (_w + 2) * z, (_h + 4) * z);
		set_bbox_clean ();
	}

	void render (ArdourCanvas::Rect const&, Cairo::RefPtr<Cairo::Context> context) const
	{
		cairo_t*                  cr = context->cobj ();
		const ArdourCanvas::Duple o  = item_to_window (ArdourCanvas::Duple (0, 0));
		cairo_save (cr);
		cairo_translate (cr, o.x, o.y);
		cairo_scale (cr, Logic::scale (), Logic::scale ());

		Logic::fill_rounded (cr, -1, 1, _w + 2, _h + 2, 6, 0x00000060);
		Logic::fill_rounded (cr, 0, 0, _w, _h, 5, 0x4a4d4cff);
		const double t = std::min (_w - 12., std::max (12., _tip_x));
		for (int i = 0; _placed && i < 2; ++i) {
			cairo_new_path (cr);
			cairo_move_to (cr, t - 6 + i, .5 + i);
			cairo_line_to (cr, t, -5 + 1.4 * i);
			cairo_line_to (cr, t + 6 - i, .5 + i);
			Logic::set_color (cr, i ? 0x141414ff : 0x4a4d4cff);
			cairo_fill (cr);
		}
		Logic::fill_rounded (cr, 1, 1, _w - 2, _h - 2, 4, 0x141414ff);
		if (_placed) {
			/* no line under the tip */
			Logic::fill_rect (cr, t - 4.6, 0, 9.2, 2, 0x141414ff);
		}

		double y = 13.5;
		if (!_title.empty ()) {
			Logic::text (cr, _title, 10, y, 12, 0xffffffff, Logic::Left, 400);
			y += 16;
		}
		for (auto const& r : _rows) {
			if (r.label.empty ()) {
				Logic::text (cr, r.value, 10, y, 12, 0xffffffff, Logic::Left, 300, 0, Logic::Tabular);
			} else {
				Logic::text (cr, r.label, 10 + _col - 7, y, 12, 0x9c9c9cff, Logic::Right);
				Logic::text (cr, r.value, 10 + _col, y, 12, r.hot ? 0xffffffff : 0xebe3a0ff, Logic::Left, 300, 0, Logic::Tabular);
				Logic::text (cr, r.extra, _w - 10, y, 12, r.hot ? 0xffffffff : 0xebe3a0ff, Logic::Right, 300, 0, Logic::Tabular);
			}
			y += 16;
		}
		cairo_restore (cr);
	}

private:
	std::string                     _title;
	std::vector<VerboseCursor::Row> _rows;
	ArdourCanvas::Duple             _offset, _tip;
	bool                            _placed;
	double                          _w, _h, _col;
	double                          _tip_x = 0;

	void follow (ArdourCanvas::Duple const& p)
	{
		if (visible () && !_placed) {
			_tip = ArdourCanvas::Duple (p.x + _offset.x, p.y + _offset.y);
			put ();
		}
	}

	void put ()
	{
		const double z = Logic::scale (), w = _w * z, h = _h * z;
		const double x = _placed ? _tip.x - w / 2 : _tip.x, y = _tip.y;
		const double px = rint (std::max (4., std::min (_canvas->width () - w - 6., x)));
		const double py = rint (std::max (4., std::min (_canvas->height () - h - 6., y)));
		_tip_x = (_tip.x - px) / z;
		begin_change ();
		set_position (_parent->window_to_item (ArdourCanvas::Duple (px, py)));
		set_bbox_dirty ();
		end_change ();
	}
};

VerboseCursor::VerboseCursor (EditingContext& editor)
	: _editor (editor)
{
	_canvas_item = new LogicTag (_editor.get_noscroll_group ());
	CANVAS_DEBUG_NAME (_canvas_item, "verbose canvas cursor");
}

ArdourCanvas::Item*
VerboseCursor::canvas_item () const
{
	return _canvas_item;
}

/** Set the contents of the cursor.
 */
void
VerboseCursor::set (string const& text)
{
	std::vector<Row>  rows;
	string::size_type a = 0;
	while (a <= text.length ()) {
		const string::size_type b = std::min (text.find ('\n', a), text.length ());
		if (b > a) {
			rows.push_back ({ "", text.substr (a, b - a), "", true });
		}
		a = b + 1;
	}
	_canvas_item->set ("", rows);
}

void
VerboseCursor::set_rows (string const& title, std::vector<Row> const& rows)
{
	_canvas_item->set (title, rows);
}

void
VerboseCursor::place (double x, double y)
{
	_canvas_item->place (ArdourCanvas::Duple (x, y));
}

void
VerboseCursor::show ()
{
	_canvas_item->appear ();
	_canvas_item->parent ()->raise_to_top ();
}

void
VerboseCursor::hide ()
{
	/* it also goes back to a sensible place for the next time */
	_canvas_item->vanish ();
	_canvas_item->parent ()->lower_to_bottom ();
}

void
VerboseCursor::set_offset (ArdourCanvas::Duple const& d)
{
	_canvas_item->set_offset (d);
}

void
VerboseCursor::set_time (samplepos_t sample)
{
	if (_editor.session () == 0) {
		return;
	}
	set_rows ("", { { _("Position:"), Logic::position_text (timepos_t (sample), false), "", true } });
}

void
VerboseCursor::set_duration (samplepos_t start, samplepos_t end)
{
	if (_editor.session () == 0) {
		return;
	}
	set_rows ("", {
		{ _("Position:"), Logic::position_text (timepos_t (start), false), "", false },
		{ _("Length:"), Logic::position_text (timepos_t (std::max (start, end)), true, timepos_t (start)), "", true },
	});
}

bool
VerboseCursor::visible () const
{
	return _canvas_item->visible ();
}
