/*
 * Copyright (C) 2013-2017 Paul Davis <paul@linuxaudiosystems.com>
 * Copyright (C) 2013-2018 Robin Gareus <robin@gareus.org>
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
#pragma once

#include <memory>
#include <string>

#include <sigc++/signal.h>
#include "ardour/ardour.h"
#include "ardour/session.h"
#include "ardour/session_handle.h"
#include "video_image_frame.h"
#include "pbd/signals.h"
#include "canvas/container.h"

namespace ARDOUR {
	class Session;
}

class PublicEditor;

namespace Logic {
	class MovieWindow;
	class MovieWorker;
}

/** @class VideoTimeLine
 *  @brief the movie of the project: its pictures over the tracks, and its window
 *
 *  OpenLogic: the movie is read by the program itself (logic_movie.h), without the
 *  video server and the separate monitor of Ardour.
 */
class VideoTimeLine : public sigc::trackable, public ARDOUR::SessionHandlePtr, public PBD::ScopedConnectionList, public PBD::StatefulDestructible
{
public:
	VideoTimeLine (PublicEditor*, ArdourCanvas::Container*, int);
	virtual ~VideoTimeLine ();

	void set_session (ARDOUR::Session* s);
	void update_video_timeline ();
	void set_height (int);

	void     save_undo (void);
	XMLNode& get_state () const;
	int      set_state (const XMLNode&, int version);

	bool               open (std::string const& path);
	std::string const& filename () const { return video_filename; }
	double             get_video_file_fps () const { return video_file_fps; }
	bool               has_audio () const;

	bool window_shown () const;
	void show_window (bool);
	/** the picture of the window, at a position of the project */
	void seek (samplepos_t);

	void flush_local_cache ();
	void save_session ();
	void close_session ();

	float                  get_apv () const; /* audio samples per video frame; */
	ARDOUR::samplecnt_t    get_duration () const { return video_duration; }
	ARDOUR::sampleoffset_t get_offset () const { return video_offset; }
	ARDOUR::sampleoffset_t quantify_samples_to_apv (ARDOUR::sampleoffset_t offset) const { return rint (offset / get_apv ()) * get_apv (); }
	/** this does not update video_offset_p: call save_undo() to finalize changes to this */
	void set_offset (ARDOUR::sampleoffset_t offset) { video_offset = get_apv () > 0 ? quantify_samples_to_apv (offset) : offset; }

private:
	PublicEditor*            editor;
	ArdourCanvas::Container* videotl_group;
	int                      bar_height;

	ARDOUR::sampleoffset_t video_offset;   /**< unit: audio-samples - session */
	ARDOUR::sampleoffset_t video_offset_p; /**< used for undo from editor_drag.cc */
	samplepos_t            video_duration; /**< unit: audio-samples */
	std::string            video_filename;
	double                 video_aspect_ratio;
	double                 video_file_fps;
	samplepos_t            _at;

	typedef std::list<VideoImageFrame*> VideoFrames;
	VideoFrames      video_frames;
	VideoImageFrame* get_video_frame (samplepos_t vfn, int cut = 0, int rightend = -1);

	void remove_frames ();
	bool _flush_frames;

	std::unique_ptr<Logic::MovieWorker> _worker;
	std::unique_ptr<Logic::MovieWindow> _window;

	PBD::ScopedConnection sessionsave;
};
