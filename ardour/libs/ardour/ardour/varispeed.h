/*
 * OpenLogic - Varispeed: all the project faster or slower
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include "ardour/libardour_visibility.h"
#include "ardour/types.h"

namespace ARDOUR {

class BufferSet;
class Session;

/** The engine already plays at any speed, as a tape does. What is here keeps
 * the pitch when only the speed has to change, and says what is chosen. The
 * tempo of the project never changes. */
class LIBARDOUR_API Varispeed
{
public:
	enum Mode { SpeedOnly, SpeedAndPitch, WithMidi };

	/** from the interface. @p ratio 1 is the speed of the project, .5 to 2 */
	static void   set (Session&, bool on, Mode, double ratio);
	static bool   on () { return _on; }
	static Mode   mode () { return _mode; }
	static double ratio () { return _ratio; } ///< also while it is off
	static void   drop (); ///< the session goes away

	/** in the process thread, before the main output */
	static void run (Session&, BufferSet&, pframes_t);
	/** semitones for the notes that go out to other devices */
	static int  semitones () { return _semitones; }

private:
	static bool   _on;
	static Mode   _mode;
	static double _ratio;
	static int    _semitones;
};

} // namespace ARDOUR
