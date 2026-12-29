/*
 * OpenLogic - orders for the interface that come from outside
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <chrono>

#include "ardour/remote.h"

using namespace ARDOUR;

static std::mutex      handler_lock;
static Remote::Handler handler;

void
RemoteJob::answer (std::string const& text, bool failed)
{
	{
		std::lock_guard<std::mutex> lm (_lock);
		if (_done) {
			return;
		}
		_done   = true;
		_failed = failed;
		_result = text;
	}
	_ready.notify_all ();
}

bool
RemoteJob::wait (int milliseconds)
{
	std::unique_lock<std::mutex> lm (_lock);
	return _ready.wait_for (lm, std::chrono::milliseconds (milliseconds), [this] () { return _done; });
}

bool
RemoteJob::failed () const
{
	std::lock_guard<std::mutex> lm (_lock);
	return _failed;
}

std::string
RemoteJob::result () const
{
	std::lock_guard<std::mutex> lm (_lock);
	return _result;
}

void
Remote::set_handler (Handler h)
{
	std::lock_guard<std::mutex> lm (handler_lock);
	handler = h;
}

std::shared_ptr<RemoteJob>
Remote::post (std::string const& tool, std::string const& arguments)
{
	Handler h;
	{
		std::lock_guard<std::mutex> lm (handler_lock);
		h = handler;
	}
	if (!h) {
		return std::shared_ptr<RemoteJob> ();
	}
	std::shared_ptr<RemoteJob> job (new RemoteJob (tool, arguments));
	h (job);
	return job;
}
