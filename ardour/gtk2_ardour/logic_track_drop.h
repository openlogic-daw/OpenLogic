/*
 * OpenLogic - what is seen while files are dragged over the Tracks area
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include "ardour/types.h"

typedef struct _cairo cairo_t;

class Editor;

namespace Gtk {
	class Window;
}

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

	/** An instrument of the Browser goes with the pointer, in a blue pill with its
	 * name; @p icon paints its picture, of 17. The places are of the screen */
	void carry (int x, int y, std::string const& name, std::function<void (cairo_t*, double, double)> icon);
	void carry_to (int x, int y);
	/** @return true if it has been left where a new track is made */
	bool let_go (int x, int y);

	/** A sound of the Browser goes with the pointer after carry (): the region that it
	 * would make is seen. When it is let go, it is there */
	void carry_sound (int x, int y, std::string const& path);
	void let_sound_go (int x, int y, std::string const& path);
	/** that place of the screen is in the Tracks area */
	bool would_take (int x, int y) const { bool side; return place_in (x, y, side); }

private:
	class Ghost;
	class List;

	void   over_canvas (int x, int y);
	void   over_side (int x, int y);
	int    zone_at (int x, int y) const;
	/** from the screen to the canvas or, if @p side, to the headers. @return false out of both */
	bool   place_in (int& x, int& y, bool& side) const;
	void   show_frame (bool);
	/** the pointer has a green + where it can be let go. It stays grabbed */
	void   point (bool plus);
	void   unpoint ();
	double end_of_tracks () const;
	/** of the first file, at the rate of the project; 0 if it is not known */
	ARDOUR::samplecnt_t length_of (std::string const&);

	Editor&                                    _editor;
	Ghost*                                     _ghost;
	List*                                      _list;
	std::unique_ptr<Gtk::Window>               _pill, _frame[4];
	GdkWindow*                                 _grab = 0; ///< where the drag began
	int                                        _plus = -1;
	std::vector<std::string>                   _paths;
	std::map<std::string, ARDOUR::samplecnt_t> _lengths;
};

} // namespace Logic
