/*
 * OpenLogic - Live Loops
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <map>
#include <memory>
#include <vector>

#include <ytkmm/menu.h>

#include "pbd/id.h"

#include "ardour/session_handle.h"
#include "ardour/triggerbox.h"

#include "logic_widgets.h"

class Editor;
class RouteTimeAxisView;

namespace Logic {

/** Cells of the tracks in rows and scenes in columns, next to the Tracks area */
class LoopGrid : public Area, public ARDOUR::SessionHandlePtr
{
public:
	LoopGrid (Editor&);
	~LoopGrid ();

	void set_session (ARDOUR::Session*);

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_button_release_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);
	bool on_scroll_event (GdkEventScroll*);

private:
	struct Row {
		RouteTimeAxisView*                    view;
		std::shared_ptr<ARDOUR::TriggerBox>   box;
		double                                y, h;
	};
	enum Part { Nothing, Cell, Divider, Scene, StopAll, Quantize, Record };

	std::vector<Row> rows () const;
	double           top () const;
	double           grid_w () const;
	Part             part_at (double x, double y, int& row, int& col) const;
	void             paint_cell (cairo_t*, Row const&, int col, double x, double y, double w, double h);
	void             cell_menu (Row const&, int col, GdkEventButton*);
	void             quantize_menu ();
	void             poll ();
	void             turn ();
	ARDOUR::TriggerPtr trigger (Row const&, int col) const;

	Editor&                                    _editor;
	double                                     _sx;
	Elastic                                    _end;
	size_t                                     _state;
	Part                                       _hover;
	int                                        _hover_row, _hover_col;
	int                                        _q;
	std::shared_ptr<ARDOUR::Region>            _clip;
	std::map<PBD::ID, std::vector<float> >     _rings;
	ARDOUR::TriggerPtr                         _held;
	std::unique_ptr<Gtk::Menu>                 _menu;
	sigc::connection                           _timer, _turn_timer;
};

} // namespace Logic
