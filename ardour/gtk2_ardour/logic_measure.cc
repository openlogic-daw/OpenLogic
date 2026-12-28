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
 * project is not changed.
 *
 * Besides, a line per second goes to that name and ".audio": how much of its time
 * the audio needs, how many dropouts there were, the longest that the interface was
 * stuck, and the plug-ins that take longest, with their worst case. */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <functional>

#include <glib/gstdio.h>

#include "ardour/audioengine.h"
#include "ardour/plugin_insert.h"
#include "ardour/route.h"
#include "ardour/session.h"

#include "ardour_ui.h"
#include "editor.h"
#include "editor_cursors.h"
#include "timers.h"

using namespace ARDOUR;

static void
measure_audio (std::string const& path)
{
	static gint64 last = 0, stuck = 0;
	Glib::signal_timeout ().connect ([] () {
		const gint64 now = g_get_monotonic_time ();
		stuck = last ? std::max (stuck, now - last) : 0;
		last  = now;
		return true;
	}, 10, Glib::PRIORITY_HIGH);

	Timers::second_connect ([path] () {
		Session* s = ARDOUR_UI::instance ()->the_session ();
		if (!s) {
			return;
		}
		struct Slow {
			PBD::microseconds_t max;
			double              avg;
			std::string         name;
		};
		std::vector<Slow> all;
		std::shared_ptr<RouteList const> routes = s->get_routes ();
		for (auto const& r : *routes) {
			r->foreach_processor ([&all, r] (std::weak_ptr<Processor> w) {
				std::shared_ptr<PluginInsert> p = std::dynamic_pointer_cast<PluginInsert> (w.lock ());
				PBD::microseconds_t           min, max;
				double                        avg, dev;
				if (p && p->get_stats (min, max, avg, dev)) {
					all.push_back ({ max, avg, r->name () + "/" + p->name () + "x" + std::to_string (p->get_count ()) });
					p->clear_stats ();
				}
			});
		}
		std::sort (all.begin (), all.end (), [] (Slow const& a, Slow const& b) { return a.max > b.max; });
		AudioEngine* e = AudioEngine::instance ();
		if (FILE* o = g_fopen (path.c_str (), "a")) {
			fprintf (o, "%8.1f %s dsp %5.1f%% xruns %u stuck %4d ms block %.2f ms |", g_get_monotonic_time () / 1e6, s->transport_rolling () ? "play" : "stop",
			         e->get_dsp_load (), s->get_xrun_count (), int (stuck / 1000), 1000. * e->samples_per_cycle () / e->sample_rate ());
			for (size_t i = 0; i < all.size () && i < 4; ++i) {
				fprintf (o, " %s max %.2f avg %.2f;", all[i].name.c_str (), all[i].max / 1000., all[i].avg / 1000.);
			}
			fprintf (o, "\n");
			fclose (o);
		}
		stuck = 0;
	});
}

void
Editor::logic_measure ()
{
	static const char* const path = g_getenv ("OPENLOGIC_MEASURE");
	static bool              ready = false;
	if (!path || ready) {
		return;
	}
	ready = true;
	measure_audio (std::string (path) + ".audio");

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
