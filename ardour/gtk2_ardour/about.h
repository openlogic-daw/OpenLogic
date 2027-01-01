/*
 * Copyright (C) 2005-2013 Paul Davis <paul@linuxaudiosystems.com>
 * Copyright (C) 2005 Taybin Rutkin <taybin@taybin.com>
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

#pragma once

#include <memory>

#include <ytkmm/window.h>

#include "ardour/session_handle.h"

#include "logic_widgets.h"

/** As the one of Logic Pro 13 */
class About : public Gtk::Window, public ARDOUR::SessionHandlePtr
{
public:
	About ();
	~About ();

private:
	enum { Close = 9 };
	void paint (cairo_t*, double, double);
	bool press (GdkEventButton*);
	int  at (double x, double y) const;
	void hover (int);

	Logic::Painter               _face;
	std::unique_ptr<Gtk::Window> _reader;
	int                          _over;
};
