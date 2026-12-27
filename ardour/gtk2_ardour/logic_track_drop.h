/*
 * OpenLogic - what is seen while files are dragged over the Tracks area
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <map>
#include <string>
#include <vector>

#include "ardour/types.h"

class Editor;

namespace Logic {

/** The region that the files would make, and over the headers the list of
 * what can be made with them */
class TrackDrop
{
public:
	/** rows of "Create New Track using:" */
	enum Kind { QuickOriginal, QuickOptimized, DrumMachine, Alchemy, ZonePerNote, n_kinds };

	TrackDrop (Editor&);
	~TrackDrop ();

	/** the pointer, in the canvas or, if @p side, in the column of the headers */
	void over (int x, int y, bool side, std::vector<std::string> const& paths);
	void leave ();
	/** they have been left over the headers */
	void drop (int x, int y, std::vector<std::string> const& paths);

private:
	class Ghost;
	class List;

	void   over_canvas (int x, int y);
	void   over_side (int x, int y);
	double end_of_tracks () const;
	/** of the first file, at the rate of the project; 0 if it is not known */
	ARDOUR::samplecnt_t length_of (std::string const&);

	Editor&                                    _editor;
	Ghost*                                     _ghost;
	List*                                      _list;
	std::vector<std::string>                   _paths;
	std::map<std::string, ARDOUR::samplecnt_t> _lengths;
};

} // namespace Logic
