/*
 * OpenLogic - Undo History
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "ardour/session.h"

#include "editor.h"
#include "logic_dialogs.h"

#include "pbd/i18n.h"

namespace Logic {
namespace {

const double wide = 420, high = 480, row_h = 24, list_y = 40, foot_h = 58;

/** All the steps, the oldest first. A click takes the project to that point */
class UndoSheet : public Sheet
{
public:
	/** @p go gets how many steps to undo, or to redo if it is less than 0 */
	UndoSheet (PBD::UndoHistory const& h, std::function<void (int)> go)
		: Sheet (_("Undo History"), wide, high)
		, _history (h)
		, _go (go)
	{
		_buttons.push_back ({ _("Done"), wide - 20 - 74, high - 42, 74, true, [this] () { response (Gtk::RESPONSE_OK); } });
		area ().add_events (Gdk::SCROLL_MASK);
		area ().signal_scroll_event ().connect (sigc::mem_fun (*this, &UndoSheet::scrolled));
		load ();
	}

private:
	void load ()
	{
		_rows = _history.names (false);
		std::reverse (_rows.begin (), _rows.end ());
		_done = _rows.size ();
		const std::vector<std::string> later = _history.names (true);
		_rows.insert (_rows.end (), later.begin (), later.end ());
		for (std::string& r : _rows) {
			/* some commands are named in lower case */
			if (!r.empty () && r[0] >= 'a' && r[0] <= 'z') {
				r[0] += 'A' - 'a';
			}
		}
		/* the present one is seen */
		const double y = (_done - 1) * row_h;
		if (y < _top || y + row_h > _top + view_h ()) {
			_top = y - view_h () / 2;
		}
		limit_top ();
	}
	double view_h () const { return high - foot_h - list_y; }
	void   limit_top () { _top = std::max (0., std::min (_top, _rows.size () * row_h - view_h ())); }
	bool   scrolled (GdkEventScroll* ev)
	{
		_top += ev->direction == GDK_SCROLL_UP ? -72 : ev->direction == GDK_SCROLL_DOWN ? 72 : 0;
		limit_top ();
		redraw ();
		return true;
	}
	void body (cairo_t* cr, double w, double h)
	{
		cairo_save (cr);
		cairo_rectangle (cr, 0, list_y, w, view_h ());
		cairo_clip (cr);
		fill_rect (cr, 0, list_y, w, view_h (), 0x1b1b1bff);
		for (size_t i = (size_t) (_top / row_h); i < _rows.size () && i * row_h - _top < view_h (); ++i) {
			const double y   = list_y + i * row_h - _top;
			const bool   now = (int) i + 1 == _done;
			fill_rect (cr, 0, y, w, row_h, now ? 0x2b64f9ff : i % 2 ? 0x222222ff : 0x1b1b1bff);
			text (cr, _rows[i], 20, y + row_h / 2, 13, (int) i < _done ? 0xecececff : 0x808080ff, Left, 300, w - 40);
		}
		if (_rows.empty ()) {
			text (cr, _("There is nothing to undo"), w / 2, list_y + view_h () / 2, 13, 0x888888ff, Center);
		}
		cairo_restore (cr);
		fill_rect (cr, 0, h - foot_h, w, 1, 0x333333ff);
	}
	void body_press (double, double y)
	{
		const int i = (int) floor ((y - list_y + _top) / row_h);
		if (y < list_y || y > high - foot_h || i < 0 || i >= (int) _rows.size () || i + 1 == _done) {
			return;
		}
		_go (_done - (i + 1));
		load ();
		redraw ();
	}

	PBD::UndoHistory const&   _history;
	std::function<void (int)> _go;
	std::vector<std::string>  _rows; ///< and the ones that were undone after them
	int                       _done = 0;
	double                    _top  = 0;
};

} // namespace
} // namespace Logic

void
Editor::logic_undo_history ()
{
	if (_session && !_session->actively_recording ()) {
		Logic::UndoSheet (_session->history (), [this] (int n) {
			if (n > 0) {
				do_undo (n);
			} else {
				do_redo (-n);
			}
		}).run ();
	}
}

void
Editor::logic_delete_undo_history ()
{
	if (_session && Logic::ask_buttons (_("Do you want to delete the undo history?"), _("The steps that have been taken can no longer be undone."), { _("Delete"), _("Cancel") }, 1) == 0) {
		_session->history ().clear ();
	}
}
