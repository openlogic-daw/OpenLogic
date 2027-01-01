/*
 * OpenLogic - the order of the routes, once and not for each plug-in
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <atomic>

#include "ardour/libardour_visibility.h"

namespace ARDOUR {

class Session;

/** While there is one, a change in the plug-ins or the sends does not sort all the
 * routes again nor count the latency of the whole project. It is done when the last
 * one goes. For what adds a lot of them, as opening a project of Logic */
class LIBARDOUR_API GraphHold
{
public:
	GraphHold (Session&);
	~GraphHold ();

	static bool on () { return held.load () > 0; }

private:
	GraphHold (GraphHold const&);
	Session&                _session;
	static std::atomic<int> held;
	static bool             ending;
	friend class Session;
};

} // namespace ARDOUR
