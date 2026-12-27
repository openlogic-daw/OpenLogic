/*
 * OpenLogic - how smoothly the Tracks area moves
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

/* With OPENLOGIC_MEASURE set to the path of a file, each time that a file with
 * that name and ".go" appears, the project is played, scrolled and zoomed for
 * a few seconds and the time of each frame is written to the first one. The
 * project is not changed. */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>

#include <glib/gstdio.h>

#include "ardour/session.h"

#include "editor.h"
#include "editor_cursors.h"
#include "timers.h"

using namespace ARDOUR;

void
Editor::logic_measure ()
{
	static const char* const path = g_getenv ("OPENLOGIC_MEASURE");
	static bool              ready = false;
	if (!path || ready) {
		return;
	}
	ready = true;

	struct Part {
		const char*                  name;
		std::function<void ()>       begin;
		std::function<void (double)> step; ///< with the seconds since it began
		std::function<void ()>       end;
	};
	struct Run {
		std::vector<Part> parts;
		int               at = -1;
		gint64            since = 0;
		samplepos_t       left = 0;
		size_t            moved = 0; ///< frames in which something was at another place
		double            place[4] = { 0, 0, 0, 0 };
		samplecnt_t       spp = 0;
		double            top = 0;
		sigc::connection  frame;
	};
	static Run run;
	const double seconds = 6;

	auto nothing = [] () {};
	auto still   = [] (double) {};
	auto play    = [this] () { _session->request_locate (0, false, MustRoll); };
	auto stop    = [this] () { _session->request_stop (); };
	auto scroll  = [this] (double t) {
		const double w = current_page_samples ();
		reset_x_origin (w * (1 - cos (t * 1.5))); // from the beginning, where the music is
	};
	run.parts = {
		{ "still", nothing, still, nothing },
		{ "playing", play, still, stop },
		{ "scrolling", nothing, scroll, [this] () { reset_x_origin (0); } },
		{ "scrolling up and down", nothing, [this] (double t) {
			 const double most = std::max (0., vertical_adjustment.get_upper () - vertical_adjustment.get_page_size ());
			 vertical_adjustment.set_value (most * .5 * (1 - cos (t * 2)));
		 }, [this] () { vertical_adjustment.set_value (run.top); } },
		{ "zooming", nothing, [this] (double t) { reset_zoom (std::max<samplecnt_t> (1, run.spp * exp2 (1.5 * sin (t * 1.5)))); }, [this] () { reset_zoom (run.spp); reset_x_origin (0); } },
		{ "playing and scrolling", play, scroll, [this, stop] () { stop (); reset_x_origin (0); } },
	};

	auto report = [] (const char* name) {
		std::vector<Timers::Frame> f = *Timers::frame_log;
		Timers::frame_log->clear ();
		if (f.size () < 10) {
			return;
		}
		f.erase (f.begin (), f.begin () + 3); // what the start costs
		std::vector<double> every, work;
		for (auto const& x : f) {
			every.push_back (x.since_last);
			work.push_back (x.work);
		}
		double sum = 0;
		for (double x : every) {
			sum += x;
		}
		std::sort (every.begin (), every.end ());
		std::sort (work.begin (), work.end ());
		auto at = [] (std::vector<double> const& v, double q) { return v[std::min (v.size () - 1, size_t (v.size () * q))]; };
		const double period = at (every, .1); // that of the monitor, or near it
		size_t       late   = 0;
		for (double x : every) {
			late += x > at (every, .5) * 1.6;
		}
		if (FILE* o = g_fopen (path, "a")) {
			fprintf (o, "%-24s %6.1f fps | frame: p10 %5.2f p50 %5.2f p95 %5.2f p99 %5.2f max %6.2f ms | work: p50 %5.2f p95 %5.2f p99 %5.2f max %6.2f ms | late %zu of %zu | moved %zu\n",
			         name, 1000 * every.size () / sum, period, at (every, .5), at (every, .95), at (every, .99), every.back (),
			         at (work, .5), at (work, .95), at (work, .99), work.back (), late, every.size (), run.moved);
			fclose (o);
		}
	};

	Timers::second_connect ([this, seconds, report] () {
		const std::string go = std::string (path) + ".go";
		if (!_session || run.at >= 0 || !g_file_test (go.c_str (), G_FILE_TEST_EXISTS)) {
			return;
		}
		g_unlink (go.c_str ());
		run.left = _leftmost_sample;
		run.spp  = samples_per_pixel;
		run.top  = vertical_adjustment.get_value ();
		run.at   = 0;
		run.moved = 0;
		reset_x_origin (0);
		run.since = g_get_monotonic_time ();
		Timers::frame_log = new std::vector<Timers::Frame>;
		run.parts[0].begin ();
		run.frame = Timers::smooth_connect ([this, seconds, report] () {
			const double t = (g_get_monotonic_time () - run.since) / 1e6;
			if (_session) {
				const double now[4] = { (double) _leftmost_sample, vertical_adjustment.get_value (), (double) samples_per_pixel, (double) _playhead_cursor->current_sample () };
				run.moved += !std::equal (now, now + 4, run.place);
				std::copy (now, now + 4, run.place);
			}
			if (_session && t < seconds) {
				run.parts[run.at].step (t);
				return;
			}
			if (_session) {
				run.parts[run.at].end ();
			}
			report (run.parts[run.at].name);
			run.moved = 0;
			if (_session && ++run.at < (int) run.parts.size ()) {
				run.since = g_get_monotonic_time ();
				run.parts[run.at].begin ();
				return;
			}
			run.at = -1;
			reset_x_origin (run.left);
			delete Timers::frame_log;
			Timers::frame_log = 0;
			if (FILE* o = g_fopen (path, "a")) {
				fprintf (o, "done\n");
				fclose (o);
			}
			run.frame.disconnect ();
		});
	});
}
