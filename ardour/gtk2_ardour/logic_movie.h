/*
 * OpenLogic - the movie of the project
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <condition_variable>
#include <functional>
#include <map>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <tuple>

#include <ytkmm/menu.h>
#include <ytkmm/window.h>

#include "logic_movie_reader.h"

namespace ARDOUR {
	class Session;
}

namespace Logic {

/** Reads the pictures of a movie in a thread of its own */
class MovieWorker
{
public:
	typedef std::shared_ptr<MovieFrame const> Picture;
	typedef std::function<void (Picture)>     Done;

	/** it opens the movie before it returns: see ok() */
	MovieWorker (std::string const& path);
	~MovieWorker ();

	bool             ok () const { return _ok; }
	MovieInfo const& info () const { return _info; }

	/** @p done is called from the interface. What the same @p who asked before and is not
	 * done yet is forgotten. */
	void ask (void const* who, double seconds, int w, int h, Done done);
	void forget (void const* who);

private:
	struct Job {
		double   seconds;
		int      w, h;
		uint64_t id;
	};
	struct Shared; ///< what the calls from the interface need, if this is gone
	typedef std::tuple<int64_t, int, int> Key;

	void run (std::string const& path);

	MovieInfo                    _info;
	bool                         _ok, _ready, _quit;
	std::mutex                   _lock;
	std::condition_variable      _more;
	std::map<void const*, Job>   _jobs;
	std::map<Key, Picture>       _seen;
	std::shared_ptr<Shared>      _shared;
	uint64_t                     _id;
	std::thread                  _thread;
};

/** The movie, over the main window */
class MovieWindow : public Gtk::Window
{
public:
	MovieWindow (std::string const& path);
	~MovieWindow ();

	bool ok () const { return _worker.ok (); }
	/** the picture at @p seconds of the movie; none before it or after it */
	void seek (double seconds);
	/** closed by the user */
	sigc::signal<void> closed;

private:
	bool on_expose_event (GdkEventExpose*);
	void on_size_allocate (Gtk::Allocation&);
	bool on_delete_event (GdkEventAny*);
	bool on_key_press_event (GdkEventKey*);
	void ask ();

	MovieWorker          _worker;
	MovieWorker::Picture _picture;
	double               _seconds;
	int64_t              _number;
	bool                 _waiting, _late;
};

/** Writes the movie with the sound of the project. @return what went wrong, or nothing */
std::string movie_from_project (ARDOUR::Session&, std::string const& path);
/** File > Movie */
void movie_items (Gtk::Menu&);
bool movie_open ();
bool movie_window_shown ();
void toggle_movie_window ();

} // namespace Logic
