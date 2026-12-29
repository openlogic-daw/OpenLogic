/*
 * OpenLogic - orders for the interface that come from outside
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <condition_variable>
#include <functional>
#include <memory>
#include <mutex>
#include <string>

#include "ardour/libardour_visibility.h"

namespace ARDOUR {

/** One order. It is made in the thread of the MCP server, done in that of the
 * interface, and it belongs to both */
class LIBARDOUR_API RemoteJob
{
public:
	RemoteJob (std::string const& name, std::string const& args) : tool (name), arguments (args) {}

	const std::string tool;
	const std::string arguments; ///< JSON

	/** only the first answer counts. @p text is JSON, or what went wrong */
	void answer (std::string const& text, bool failed = false);
	/** @return true if there is an answer */
	bool wait (int milliseconds);
	bool        failed () const;
	std::string result () const;

private:
	mutable std::mutex      _lock;
	std::condition_variable _ready;
	bool                    _done   = false;
	bool                    _failed = false;
	std::string             _result;
};

/** The interface says here who does the orders */
class LIBARDOUR_API Remote
{
public:
	typedef std::function<void (std::shared_ptr<RemoteJob>)> Handler;

	static void set_handler (Handler);
	/** null if there is no interface */
	static std::shared_ptr<RemoteJob> post (std::string const& tool, std::string const& arguments);
};

} // namespace ARDOUR
