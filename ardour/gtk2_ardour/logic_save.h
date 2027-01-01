/*
 * OpenLogic - the window to save a project
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <memory>
#include <string>
#include <vector>

#include <ytkmm/entry.h>
#include <ytkmm/fixed.h>

#include "logic_dialogs.h"

namespace Logic {

/** The one of Logic Pro 13: a name, the folders in columns, and how it is saved */
class SaveSheet : public Sheet
{
public:
	/** @p first: it has no name yet, and all its audio is inside already */
	SaveSheet (std::string const& title, std::string const& name, std::string const& folder, bool first);

	int run ();

	std::string const& new_name () const { return _name; }
	/** where the .logicx goes */
	std::string new_parent_folder () const;
	bool copy_media () const { return _media; }
	/** the project gets a folder of its own, with the .logicx in it */
	bool in_folder () const { return _in_folder; }

	std::vector<Field> fields ();
	std::string        set_field (std::string const& label, std::string const& value);

private:
	struct Item {
		std::string name, path;
		bool        folder;
	};
	struct Column {
		std::string       path; ///< the folder that it lists; empty: the drives
		std::vector<Item> items;
		int               chosen = -1;
		double            top    = 0;
	};
	struct Place {
		char const* icon;
		std::string name, path;
		double      y;
	};

	void body (cairo_t*, double, double);
	void body_press (double, double);
	void body_motion (double, double);
	bool scrolled (GdkEventScroll*);
	void lay_out ();
	void go (std::string const&, bool remember = true);
	void fill ();
	void check ();
	void accept ();
	void new_folder ();
	void locations ();
	double rows_y () const;
	double options_y () const;
	size_t first_column () const;

	std::string              _name, _folder, _why;
	bool                     _first, _media, _in_folder, _open;
	Gtk::Fixed               _fixed;
	Gtk::Entry               _entry, _search;
	std::vector<Column>      _columns;
	std::vector<Place>       _places;
	std::vector<std::string> _back, _forward;
	double                   _places_h;
	int                      _hover;
	double                   _wheel_x;
};

} // namespace Logic
