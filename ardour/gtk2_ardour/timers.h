/*
 * Copyright (C) 2014 Tim Mayberry <mojofunk@gmail.com>
 * Copyright (C) 2015 Robin Gareus <robin@gareus.org>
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

#ifndef TIMERS_H
#define TIMERS_H

#include <sigc++/sigc++.h>

#include <vector>

namespace Timers
{

sigc::connection blink_connect(const sigc::slot<void,bool>& slot);

sigc::connection second_connect(const sigc::slot<void>& slot);

sigc::connection rapid_connect(const sigc::slot<void>& slot);

sigc::connection super_rapid_connect(const sigc::slot<void>& slot);

void set_fps_interval(unsigned int interval);

unsigned int rapid_interval ();
unsigned int fps_interval ();

sigc::connection fps_connect(const sigc::slot<void>& slot);

/** OpenLogic: once for each frame of the monitor (60, 144... per second), for
 * what moves on the screen. It has to be cheap when nothing changes, and what
 * it moves has to depend on the time that has passed, not on the calls. */
sigc::connection smooth_connect(const sigc::slot<void>& slot);

/** Waits until the system has put on the screen what it was given. Returns at
 * once where that is not possible. */
void wait_for_screen ();

/** What a frame has cost, in milliseconds */
struct Frame {
	double since_last;
	double work; ///< what is done for it, with its painting
};

/** Where the frames are written while there is one (logic_measure.cc) */
extern std::vector<Frame>* frame_log;

class TimerSuspender {
	public:
		TimerSuspender ();
		~TimerSuspender ();
};

};

#endif // TIMERS_H
