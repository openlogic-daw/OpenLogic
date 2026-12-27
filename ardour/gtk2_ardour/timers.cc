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

#include <atomic>

#include <windows.h>

#include <ydk/gdk.h>

#include "timers.h"

#include "pbd/atomic.h"
#include "pbd/timer.h"
#include "pbd/debug.h"
#include "pbd/compose.h"

#include "debug.h"

namespace Timers { std::vector<Frame>* frame_log = 0; }

namespace {

class StandardTimer : public PBD::StandardTimer
{
public:
	StandardTimer (unsigned int interval)
		: PBD::StandardTimer(interval)
	{ }

	virtual bool on_elapsed () {
		DEBUG_TIMING_ADD_ELAPSED(PBD::DEBUG::GUITiming, timing_interval_data);
		DEBUG_TIMING_START(PBD::DEBUG::GUITiming, timing_exec_data);

		bool ret_val = PBD::StandardTimer::on_elapsed ();

		DEBUG_TIMING_ADD_ELAPSED(PBD::DEBUG::GUITiming, timing_exec_data);
		DEBUG_TIMING_START(PBD::DEBUG::GUITiming, timing_interval_data);
		return ret_val;
	}

#ifndef NDEBUG
	PBD::TimingData timing_interval_data;
	PBD::TimingData timing_exec_data;
#endif
};

class BlinkTimer : public PBD::BlinkTimer
{
public:
	BlinkTimer (unsigned int interval)
		: PBD::BlinkTimer(interval)
	{ }

	virtual bool on_elapsed () {
		DEBUG_TIMING_ADD_ELAPSED(PBD::DEBUG::GUITiming, timing_interval_data);
		DEBUG_TIMING_START(PBD::DEBUG::GUITiming, timing_exec_data);

		bool ret_val = PBD::BlinkTimer::on_elapsed ();

		DEBUG_TIMING_ADD_ELAPSED(PBD::DEBUG::GUITiming, timing_exec_data);
		DEBUG_TIMING_START(PBD::DEBUG::GUITiming, timing_interval_data);
		return ret_val;
	}

#ifndef NDEBUG
	PBD::TimingData timing_interval_data;
	PBD::TimingData timing_exec_data;
#endif
};


/** OpenLogic: one tick for each frame of the monitor, at whatever rate it has.
 *
 * A thread waits for the screen and asks the GUI for a tick, which comes after
 * the previous one has been painted (its priority is just below redrawing).
 * The next one is not asked for until the GUI has nothing else left to do: when
 * painting takes too long there are fewer ticks, but they never pile up nor
 * keep other work waiting. */
class FrameTimer
{
public:
	sigc::connection connect (const sigc::slot<void>& slot)
	{
		if (!_running) {
			_running = true;
			g_thread_unref (g_thread_new ("frames", &FrameTimer::wait, this));
		}
		return _signal.connect (slot);
	}

	void suspend () { _suspended = true; }
	void resume () { _suspended = false; }

private:
	static gpointer wait (gpointer p)
	{
		FrameTimer* self = static_cast<FrameTimer*> (p);
		while (true) {
			const gint64 from = g_get_monotonic_time ();
			Timers::wait_for_screen ();
			if (g_get_monotonic_time () - from < 1000) {
				/* there is no screen to wait for: it is off, or not composed */
				g_usleep (10000);
			}
			if (!self->_busy.exchange (true)) {
				g_idle_add_full (GDK_PRIORITY_REDRAW + 1, &FrameTimer::tick, self, 0);
			}
		}
		return 0;
	}

	static gboolean tick (gpointer p)
	{
		FrameTimer* self = static_cast<FrameTimer*> (p);
		if (Timers::frame_log) {
			const gint64 now = g_get_monotonic_time ();
			self->_gap   = now - self->_began;
			self->_began = now;
		}
		g_idle_add_full (G_PRIORITY_DEFAULT_IDLE, &FrameTimer::done, self, 0);
		if (!self->_suspended) {
			self->_signal ();
		}
		return G_SOURCE_REMOVE;
	}

	static gboolean done (gpointer p)
	{
		FrameTimer* self = static_cast<FrameTimer*> (p);
		if (Timers::frame_log) {
			Timers::frame_log->push_back ({ self->_gap / 1000., (g_get_monotonic_time () - self->_began) / 1000. });
		}
		self->_busy = false;
		return G_SOURCE_REMOVE;
	}

	sigc::signal<void> _signal;
	std::atomic<bool>  _busy { false }; ///< a tick is on its way, or what it caused
	gint64             _began = 0;
	gint64             _gap   = 0;
	bool               _running   = false;
	bool               _suspended = false;
};

class UITimers
{

public:

	UITimers ()
		: blink(240)
		, second(1000)
		, rapid(100)
		, super_rapid(40)
		, fps(40)
	{
	_suspend_counter.store (0);
#ifndef NDEBUG
		second.connect (sigc::mem_fun (*this, &UITimers::on_second_timer));
#endif
	}

	BlinkTimer      blink;
	StandardTimer   second;
	StandardTimer   rapid;
	StandardTimer   super_rapid;
	StandardTimer   fps;
	FrameTimer      smooth;

	std::atomic<int> _suspend_counter;

#ifndef NDEBUG
	std::vector<int64_t> rapid_eps_count;
	std::vector<int64_t> super_rapid_eps_count;
	std::vector<int64_t> fps_eps_count;

private:

	void debug_rapid_timer () {
		DEBUG_TRACE(PBD::DEBUG::GUITiming, string_compose ("Rapid Connections: %1\n", rapid.connection_count ()));

		rapid_eps_count.push_back (rapid.timing_exec_data.size());

		DEBUG_TRACE(PBD::DEBUG::GUITiming, string_compose ("Rapid Exec Totals: %1", PBD::timing_summary (rapid_eps_count)));

		DEBUG_TRACE(PBD::DEBUG::GUITiming, string_compose ("Rapid Interval: %1", rapid.timing_interval_data.summary()));
		DEBUG_TRACE(PBD::DEBUG::GUITiming, string_compose ("Rapid Exec: %1", rapid.timing_exec_data.summary()));
		DEBUG_TIMING_RESET(PBD::DEBUG::GUITiming, rapid.timing_interval_data);
		DEBUG_TIMING_RESET(PBD::DEBUG::GUITiming, rapid.timing_exec_data);
	}

	void debug_super_rapid_timer () {
		// we don't use this timer on windows so don't display empty data for it
	}

	void debug_fps_timer () {
		DEBUG_TRACE(PBD::DEBUG::GUITiming, string_compose ("FPS Connections: %1\n", fps.connection_count ()));

		fps_eps_count.push_back (fps.timing_exec_data.size());

		DEBUG_TRACE(PBD::DEBUG::GUITiming, string_compose ("FPS Exec Totals: %1", PBD::timing_summary (fps_eps_count)));

		DEBUG_TRACE(PBD::DEBUG::GUITiming, string_compose ("FPS Interval: %1", fps.timing_interval_data.summary()));
		DEBUG_TRACE(PBD::DEBUG::GUITiming, string_compose ("FPS Exec: %1", fps.timing_exec_data.summary()));
		DEBUG_TIMING_RESET(PBD::DEBUG::GUITiming, fps.timing_interval_data);
		DEBUG_TIMING_RESET(PBD::DEBUG::GUITiming, fps.timing_exec_data);
	}

	void on_second_timer () {
		debug_rapid_timer ();
		debug_super_rapid_timer ();
		debug_fps_timer ();
	}
#endif
};

UITimers&
get_timers ()
{
	/* never destroyed: the thread of FrameTimer uses it until the end */
	static UITimers& timers = *new UITimers;
	return timers;
}

} // anon namespace

namespace Timers {

sigc::connection
blink_connect(const sigc::slot<void,bool>& slot)
{
	return get_timers().blink.connect (slot);
}

sigc::connection
second_connect(const sigc::slot<void>& slot)
{
	return get_timers().second.connect (slot);
}

sigc::connection
rapid_connect(const sigc::slot<void>& slot)
{
	return get_timers().rapid.connect (slot);
}

sigc::connection
super_rapid_connect(const sigc::slot<void>& slot)
{
	return get_timers().fps.connect (slot);
}

void
set_fps_interval (unsigned int interval)
{
	get_timers().fps.set_interval (interval);
}

unsigned int fps_interval()  { return get_timers().fps.get_interval(); }
unsigned int rapid_interval()  { return get_timers().rapid.get_interval(); }

sigc::connection
fps_connect(const sigc::slot<void>& slot)
{
	return get_timers().fps.connect (slot);
}

sigc::connection
smooth_connect(const sigc::slot<void>& slot)
{
	return get_timers().smooth.connect (slot);
}

void
wait_for_screen ()
{
	typedef HRESULT (WINAPI * Flush) ();
	static HMODULE const lib   = LoadLibraryA ("dwmapi.dll");
	static Flush const   flush = lib ? (Flush) (void*) GetProcAddress (lib, "DwmFlush") : 0;
	if (flush) {
		flush ();
	}
}

TimerSuspender::TimerSuspender ()
{
	if (get_timers()._suspend_counter.fetch_add (1) == 0) {
		get_timers().rapid.suspend();
		get_timers().super_rapid.suspend();
		get_timers().fps.suspend();
		get_timers().smooth.suspend();
	}
}

TimerSuspender::~TimerSuspender ()
{
	if (PBD::atomic_dec_and_test (get_timers()._suspend_counter)) {
		get_timers().rapid.resume();
		get_timers().super_rapid.resume();
		get_timers().fps.resume();
		get_timers().smooth.resume();
	}
}

} // namespace Timers
