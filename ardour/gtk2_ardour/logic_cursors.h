/*
 * OpenLogic - the pointers of the Tracks area
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef __gtk2_ardour_logic_cursors_h__
#define __gtk2_ardour_logic_cursors_h__

#include <ydkmm/cursor.h>

namespace Logic {

enum CursorShape {
	HandCursor,       ///< the header of a track is being moved
	CopyCursor,       ///< the arrow with a green +
	TrimLeftCursor,
	TrimRightCursor,
	LoopCursor,       ///< the upper part of the right edge of a region
	StretchLeftCursor,
	StretchRightCursor,
	RowCursor,        ///< the height of a track
	SidewaysCursor,   ///< the ruler
	FadeInCursor,
	FadeOutCursor,
	CursorShapes
};

/** a new one. The caller has to delete it */
Gdk::Cursor* make_cursor (CursorShape);
/** always the same one */
Gdk::Cursor* cursor (CursorShape);

} // namespace Logic

#endif
