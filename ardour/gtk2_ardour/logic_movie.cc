/*
 * OpenLogic - the movie of the project
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <atomic>
#include <cmath>

#include <windows.h>
#include <shellapi.h>

#include <glib/gstdio.h>
#include <glibmm/fileutils.h>
#include <glibmm/main.h>
#include <glibmm/miscutils.h>

#include "ardour/session.h"

#include "ardour_ui.h"
#include "logic_dialogs.h"
#include "logic_forms.h"
#include "logic_menus.h"
#include "logic_movie.h"
#include "logic_remote.h"
#include "public_editor.h"
#include "utils.h"
#include "video_timeline.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace Logic;

/* ---- the thread that reads ---- */

struct MovieWorker::Shared {
	/* only used by the interface */
	std::map<void const*, std::pair<uint64_t, Done>> waiting;
};

namespace {

struct Result {
	std::function<void ()> f;
};

/** calls @p f from the interface. It can be used from any thread */
void
in_interface (std::function<void ()> f)
{
	g_idle_add_full (G_PRIORITY_DEFAULT_IDLE, [] (gpointer p) -> gboolean {
		static_cast<Result*> (p)->f ();
		return FALSE;
	}, new Result { f }, [] (gpointer p) { delete static_cast<Result*> (p); });
}

} // namespace

MovieWorker::MovieWorker (std::string const& path)
	: _ok (false)
	, _ready (false)
	, _quit (false)
	, _shared (new Shared)
	, _id (0)
{
	_thread = std::thread ([this, path] () { run (path); });
	std::unique_lock<std::mutex> l (_lock);
	_more.wait (l, [this] () { return _ready; });
}

MovieWorker::~MovieWorker ()
{
	{
		std::lock_guard<std::mutex> l (_lock);
		_quit = true;
	}
	_more.notify_all ();
	_thread.join ();
	_shared->waiting.clear ();
}

void
MovieWorker::ask (void const* who, double seconds, int w, int h, Done done)
{
	const uint64_t id     = ++_id;
	_shared->waiting[who] = std::make_pair (id, done);
	{
		std::lock_guard<std::mutex> l (_lock);
		_jobs[who] = Job { seconds, w, h, id };
	}
	_more.notify_all ();
}

void
MovieWorker::forget (void const* who)
{
	_shared->waiting.erase (who);
	std::lock_guard<std::mutex> l (_lock);
	_jobs.erase (who);
}

void
MovieWorker::run (std::string const& path)
{
	/* never before the sound or the interface */
	SetThreadPriority (GetCurrentThread (), THREAD_PRIORITY_BELOW_NORMAL);

	MovieReader reader (path);
	{
		std::lock_guard<std::mutex> l (_lock);
		_ok    = reader.ok ();
		_info  = reader.info ();
		_ready = true;
	}
	_more.notify_all ();

	double last = 0;
	while (true) {
		void const* who = 0;
		Job         job;
		{
			std::unique_lock<std::mutex> l (_lock);
			_more.wait (l, [this] () { return _quit || !_jobs.empty (); });
			if (_quit) {
				return;
			}
			/* the next one in the movie, to go back as little as possible */
			auto best = _jobs.end (), first = _jobs.begin ();
			for (auto i = _jobs.begin (); i != _jobs.end (); ++i) {
				if (i->second.seconds < first->second.seconds) {
					first = i;
				}
				if (i->second.seconds >= last && (best == _jobs.end () || i->second.seconds < best->second.seconds)) {
					best = i;
				}
			}
			if (best == _jobs.end ()) {
				best = first;
			}
			who = best->first;
			job = best->second;
			_jobs.erase (best);
		}
		last          = job.seconds;
		const Key key = std::make_tuple ((int64_t) llrint (job.seconds * _info.fps), job.w, job.h);
		/* the big ones are not kept */
		const bool keep = job.w * job.h <= 256 * 256;
		Picture    p;
		auto       old = _seen.find (key);
		if (old != _seen.end ()) {
			p = old->second;
		} else {
			std::shared_ptr<MovieFrame> f (new MovieFrame);
			if (reader.read (job.seconds, job.w, job.h, *f)) {
				p = f;
			}
			if (p && keep) {
				if (_seen.size () > 600) {
					_seen.clear ();
				}
				_seen[key] = p;
			}
		}
		std::weak_ptr<Shared> shared = _shared;
		const uint64_t        id     = job.id;
		in_interface ([shared, who, id, p] () {
			std::shared_ptr<Shared> s = shared.lock ();
			if (!s) {
				return;
			}
			auto i = s->waiting.find (who);
			if (i != s->waiting.end () && i->second.first == id) {
				Done done = i->second.second;
				s->waiting.erase (i);
				done (p);
			}
		});
	}
}

/* ---- its window ---- */

MovieWindow::MovieWindow (std::string const& path)
	: _worker (path)
	, _seconds (-1)
	, _number (-1)
	, _waiting (false)
	, _late (false)
{
	set_title (Glib::path_get_basename (path));
	set_name ("LogicMovie");
	set_app_paintable (true);
	set_type_hint (Gdk::WINDOW_TYPE_HINT_UTILITY);
	set_transient_for (ARDOUR_UI::instance ()->main_window ());
	set_position (Gtk::WIN_POS_CENTER_ON_PARENT);
	if (ok ()) {
		const double f = std::min (1., std::min (640. / _worker.info ().w, 480. / _worker.info ().h));
		set_default_size (std::max (160., _worker.info ().w * f), std::max (90., _worker.info ().h * f));
	}
}

MovieWindow::~MovieWindow ()
{
}

void
MovieWindow::seek (double seconds)
{
	const bool    in = seconds >= 0 && seconds < _worker.info ().seconds;
	const int64_t n  = in ? (int64_t) floor (seconds * _worker.info ().fps + 1e-6) : -1;
	if (n == _number) {
		return;
	}
	_number = n;
	if (n < 0) {
		_worker.forget (this);
		_waiting = _late = false;
		_picture.reset ();
		queue_draw ();
		return;
	}
	_seconds = n / _worker.info ().fps;
	ask ();
}

void
MovieWindow::ask ()
{
	/* one at a time: while it plays, each new one would throw away the one before */
	if (_waiting) {
		_late = true;
		return;
	}
	const Gtk::Allocation a = get_allocation ();
	if (_number < 0 || a.get_width () < 2 || a.get_height () < 2) {
		return;
	}
	const double f = std::min ((double) a.get_width () / _worker.info ().w, (double) a.get_height () / _worker.info ().h);
	_waiting       = true;
	_worker.ask (this, _seconds, std::max (1L, lrint (_worker.info ().w * f)), std::max (1L, lrint (_worker.info ().h * f)), [this] (MovieWorker::Picture p) {
		_waiting = false;
		if (p) {
			_picture = p;
			queue_draw ();
		}
		if (_late) {
			_late = false;
			ask ();
		}
	});
}

void
MovieWindow::on_size_allocate (Gtk::Allocation& a)
{
	Gtk::Window::on_size_allocate (a);
	ask ();
}

bool
MovieWindow::on_expose_event (GdkEventExpose* ev)
{
	cairo_t* cr = gdk_cairo_create (ev->window);
	gdk_cairo_rectangle (cr, &ev->area);
	cairo_clip (cr);
	cairo_set_source_rgb (cr, 0, 0, 0);
	cairo_paint (cr);
	if (_picture) {
		const Gtk::Allocation a = get_allocation ();
		/* one that was made for another size, until the new one comes */
		const double     f = std::min ((double) a.get_width () / _picture->w, (double) a.get_height () / _picture->h);
		cairo_surface_t* s = cairo_image_surface_create_for_data (const_cast<uint8_t*> (_picture->data.data ()), CAIRO_FORMAT_RGB24, _picture->w, _picture->h, _picture->w * 4);
		cairo_translate (cr, floor ((a.get_width () - _picture->w * f) / 2), floor ((a.get_height () - _picture->h * f) / 2));
		if (fabs (f - 1) * std::max (_picture->w, _picture->h) >= 1.5) {
			cairo_scale (cr, f, f);
		}
		cairo_set_source_surface (cr, s, 0, 0);
		cairo_paint (cr);
		cairo_surface_destroy (s);
	}
	cairo_destroy (cr);
	return true;
}

bool
MovieWindow::on_delete_event (GdkEventAny*)
{
	closed (); /* EMIT SIGNAL */
	return true;
}

bool
MovieWindow::on_key_press_event (GdkEventKey* ev)
{
	/* the space bar and the rest do the same as in the main window */
	return ARDOUR_UI_UTILS::relay_key_press (ev, &ARDOUR_UI::instance ()->main_window ());
}

/* ---- the menu ---- */

static VideoTimeLine*
movie ()
{
	VideoTimeLine* v = ARDOUR_UI::instance ()->video_timeline;
	return v && v->get_duration () > 0 ? v : 0;
}

bool
Logic::movie_open ()
{
	return movie () != 0;
}

bool
Logic::movie_window_shown ()
{
	return movie () && movie ()->window_shown ();
}

void
Logic::toggle_movie_window ()
{
	if (VideoTimeLine* v = movie ()) {
		v->show_window (!v->window_shown ());
	}
}

/** its sound, to a new track */
static void
import_audio ()
{
	VideoTimeLine* v = movie ();
	if (!v) {
		return;
	}
	gchar* made = g_dir_make_tmp ("openlogic-XXXXXX", 0);
	if (!made) {
		return;
	}
	const std::string dir = made;
	g_free (made);
	std::string       name = Glib::path_get_basename (v->filename ());
	name                   = name.substr (0, name.rfind ('.')) + ".wav";
	const std::string wav  = Glib::build_filename (dir, name);
	const std::string path = v->filename ();

	std::atomic<double> part (0);
	std::atomic<bool>   stop (false), done (false), good (false);
	std::thread         t ([&] () {
		good = movie_audio (path, wav, [&] (double p) {
			part = p;
			return !stop;
		});
		done = true;
	});
	{
		ProgressSheet bar (_("Import Audio from Movie"), [&part] () { return part.load (); }, [&stop] () { stop = true; });
		bar.appear ();
		while (!done) {
			while (gtk_events_pending ()) {
				gtk_main_iteration ();
			}
			Glib::usleep (5000);
		}
	}
	t.join ();
	if (good && movie () == v) {
		/* it takes the file away when it ends */
		PublicEditor::instance ().embed_audio_from_video (wav, std::max<sampleoffset_t> (0, v->get_offset ()), true);
	} else if (!stop) {
		ask_buttons (_("The audio of the movie cannot be imported."), _("The movie has no audio track, or its format is not known by Windows."), { _("OK") }, 0);
	}
	::g_unlink (wav.c_str ());
	::g_rmdir (dir.c_str ());
}

/** The movie with the sound of the project, in a new file */
static void
export_audio ()
{
	VideoTimeLine* v = movie ();
	Session*       s = ARDOUR_UI::instance ()->the_session ();
	if (!v || !s) {
		return;
	}
	const std::string from = v->filename ();
	std::string       name = Glib::path_get_basename (from);
	name                   = name.substr (0, name.rfind ('.')) + " " + s->snap_name () + ".mp4";
	const std::vector<std::string> to = ask_files (Logic::SaveFile, _("Export Audio to Movie"), "*.mp4", Glib::path_get_dirname (from), name);
	if (to.empty ()) {
		return;
	}
	std::string path = to.front ();
	if (!Glib::str_has_suffix (Glib::ustring (path).lowercase ().raw (), ".mp4")) {
		path += ".mp4";
	}
	if (Glib::ustring (path).casefold () == Glib::ustring (from).casefold ()) {
		notice (_("Choose another name: the movie of the project is not replaced"));
		return;
	}
	const std::string why = movie_from_project (*s, path);
	if (why.empty ()) {
		notice (string_compose (_("%1 has been exported"), Glib::path_get_basename (path)));
	} else {
		ask_buttons (_("The movie cannot be exported."), why, { _("OK") }, 0);
	}
}

std::string
Logic::movie_from_project (Session& s, std::string const& path)
{
	VideoTimeLine* v = movie ();
	if (!v) {
		return _("There is no movie in the project.");
	}
	gchar* made = g_dir_make_tmp ("openlogic-XXXXXX", 0);
	if (!made) {
		return _("There is no room for the audio.");
	}
	const std::string dir = made, wav = Glib::build_filename (dir, "audio.wav"), from = v->filename ();
	g_free (made);
	ExportOrder o;
	o.path          = wav;
	o.depth         = 1;
	o.rate          = 1;
	o.start         = std::max<samplepos_t> (0, v->get_offset ());
	o.end           = std::max<samplepos_t> (o.start + 1, v->get_offset () + v->get_duration ());
	std::string why = remote_bounce (s, o);
	if (why.empty ()) {
		const double        late = std::max (0., -(double) v->get_offset () / s.nominal_sample_rate ());
		std::atomic<double> part (0);
		std::atomic<bool>   stop (false), done (false), good (false);
		std::thread         t ([&] () {
			good = movie_with_audio (from, wav, late, path, [&] (double p) {
				part = p;
				return !stop;
			});
			done = true;
		});
		{
			ProgressSheet bar (_("Export Audio to Movie"), [&part] () { return part.load (); }, [&stop] () { stop = true; });
			bar.appear ();
			while (!done) {
				while (gtk_events_pending ()) {
					gtk_main_iteration ();
				}
				Glib::usleep (5000);
			}
		}
		t.join ();
		if (!good) {
			why = stop ? _("It was canceled.") : _("Windows cannot put the pictures of this movie in an MP4 file.");
		}
	}
	::g_unlink (wav.c_str ());
	::g_rmdir (dir.c_str ());
	return why;
}

void
Logic::movie_items (Gtk::Menu& m)
{
	VideoTimeLine* v = movie ();
	action_item (m, "Main", "OpenVideo", _("Open Movie…"));
	action_item (m, "Main", "CloseVideo", _("Remove Movie"));
	separator (m);
	const std::string path = v ? v->filename () : std::string ();
	item (m, _("Show in Explorer"), [path] () {
		gchar*     arg = g_strdup_printf ("/select,\"%s\"", path.c_str ());
		gunichar2* w   = g_utf8_to_utf16 (arg, -1, 0, 0, 0);
		ShellExecuteW (0, L"open", L"explorer.exe", (wchar_t*) w, 0, SW_SHOWNORMAL);
		g_free (w);
		g_free (arg);
	}, v != 0);
	separator (m);
	item (m, _("Import Audio from Movie"), [] () { import_audio (); }, v != 0 && v->has_audio ());
	item (m, _("Export Audio to Movie\u2026"), [] () { export_audio (); }, v != 0);
}

/* ---- opening and removing it ---- */

void
ARDOUR_UI::add_video ()
{
	if (!_session) {
		return;
	}
	const std::vector<std::string> files = ask_files (Logic::OpenFile, _("Open Movie"), "*.mp4;*.m4v;*.mov;*.avi;*.wmv;*.mkv;*.3gp");
	if (files.empty ()) {
		return;
	}
	if (!video_timeline->open (files.front ())) {
		ask_buttons (_("The movie cannot be opened."), _("The file cannot be read, or its format is not known by Windows."), { _("OK") }, 0);
		return;
	}
	_session->maybe_update_session_range (
	    timepos_t (std::max<sampleoffset_t> (video_timeline->get_offset (), 0)),
	    timepos_t (std::max<sampleoffset_t> (video_timeline->get_offset () + video_timeline->get_duration (), 0)));
	_session->set_dirty ();
	editor->toggle_ruler_video (true);
	video_timeline->show_window (true);
}

void
ARDOUR_UI::remove_video ()
{
	if (!_session) {
		return;
	}
	video_timeline->close_session ();
	video_timeline->set_offset (0);
	editor->toggle_ruler_video (false);

	_session->add_extra_xml (*new XMLNode (X_("Videotimeline")));
	_session->add_extra_xml (*new XMLNode (X_("Videomonitor")));
	_session->set_dirty ();
}

void
ARDOUR_UI::flush_videotimeline_cache ()
{
	video_timeline->flush_local_cache ();
	editor->queue_visual_videotimeline_update ();
}
