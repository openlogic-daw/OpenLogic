/*
 * Copyright (C) 2011 Carl Hetherington <carl@carlh.net>
 * Copyright (C) 2013-2017 Paul Davis <paul@linuxaudiosystems.com>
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

#include "ardour/types.h"
#include "canvas/canvas.h"

class EditingContext;

namespace ArdourCanvas {
	class Item;
}

class LogicTag;

class VerboseCursor : public sigc::trackable
{
public:
	VerboseCursor (EditingContext&);

	ArdourCanvas::Item* canvas_item () const;
	bool visible () const;

	/** a line of the help tag. What changes is @p hot */
	struct Row {
		std::string label, value, extra;
		bool        hot;
		bool operator== (Row const& o) const { return hot == o.hot && value == o.value && extra == o.extra && label == o.label; }
	};

	void set (std::string const &);
	void set_rows (std::string const& title, std::vector<Row> const&);
	/** below something, with a tip that points to it. In window coordinates */
	void place (double x, double y);
	void set_time (samplepos_t);
	void set_duration (samplepos_t, samplepos_t);
	void set_offset (ArdourCanvas::Duple const&);

	void show ();
	void hide ();

private:
	EditingContext&             _editor;
	LogicTag*                   _canvas_item;
};

