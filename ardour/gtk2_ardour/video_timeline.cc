/*
 * Copyright (C) 2013-2016 Tim Mayberry <mojofunk@gmail.com>
 * Copyright (C) 2013-2018 Paul Davis <paul@linuxaudiosystems.com>
 * Copyright (C) 2013-2019 Robin Gareus <robin@gareus.org>
 * Copyright (C) 2013 John Emmas <john@creativepost.co.uk>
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
#include <algorithm>
#include <cmath>

#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include "pbd/types_convert.h"

#include "ardour/session.h"
#include "ardour/session_directory.h"

#include "ardour_ui.h"
#include "logic_dialogs.h"
#include "logic_movie.h"
#include "public_editor.h"
#include "video_timeline.h"

#include "pbd/i18n.h"

using namespace std;
using namespace ARDOUR;
using namespace PBD;

VideoTimeLine::VideoTimeLine (PublicEditor* ed, ArdourCanvas::Container* vbg, int initial_height)
	: editor (ed)
	, videotl_group (vbg)
	, bar_height (initial_height)
	, video_offset (0)
	, video_offset_p (0)
	, video_duration (0)
	, video_aspect_ratio (4. / 3)
	, video_file_fps (25)
	, _at (0)
	, _flush_frames (false)
{
}

VideoTimeLine::~VideoTimeLine ()
{
	close_session ();
}

bool
VideoTimeLine::has_audio () const
{
	return _worker && _worker->info ().audio;
}

/* save settings */
void
VideoTimeLine::save_session ()
{
	if (!_session || video_duration == 0) {
		return;
	}

	XMLNode* node = new XMLNode (X_("Videotimeline"));
	node->set_property (X_("id"), id ());
	node->set_property (X_("Filename"), video_filename);
	node->set_property (X_("Height"), editor->get_videotl_bar_height ());
	node->set_property (X_("VideoOffset"), video_offset);
	_session->add_extra_xml (*node);

	node = new XMLNode (X_("Videomonitor"));
	node->set_property (X_("active"), window_shown ());
	_session->add_extra_xml (*node);
}

void
VideoTimeLine::close_session ()
{
	if (video_duration == 0) {
		return;
	}
	_window.reset ();
	remove_frames ();
	_worker.reset ();
	video_filename = "";
	video_duration = 0;
	editor->set_close_video_sensitive (false);
}

/** load settings from session */
void
VideoTimeLine::set_session (ARDOUR::Session* s)
{
	sessionsave.disconnect ();
	SessionHandlePtr::set_session (s);
	video_offset = video_offset_p = 0;
	if (!_session) {
		return;
	}

	_session->SessionSaveUnderway.connect_same_thread (sessionsave, std::bind (&VideoTimeLine::save_session, this));

	XMLNode*    node = _session->extra_xml (X_("Videotimeline"));
	std::string path;

	if (node) {
		set_id (*node);

		int height;
		if (node->get_property (X_("Height"), height)) {
			editor->set_video_timeline_height (height);
		}
		if (node->get_property (X_("VideoOffset"), video_offset)) {
			video_offset_p = video_offset;
		}
		node->get_property (X_("Filename"), path);
	}

	_session->register_with_memento_command_factory (id (), this);

	if (path.empty ()) {
		return;
	}
	if (!Glib::path_is_absolute (path)) {
		path = Glib::build_filename (_session->session_directory ().video_path (), path);
	}
	if (!open (path)) {
		Logic::notice (string_compose (_("The movie “%1” cannot be opened."), Glib::path_get_basename (path)));
		return;
	}
	bool shown = false;
	if ((node = _session->extra_xml (X_("Videomonitor"))) && node->get_property (X_("active"), shown) && shown) {
		show_window (true);
	}
}

void
VideoTimeLine::save_undo ()
{
	if (_session && video_offset_p != video_offset) {
		_session->set_dirty ();
	}
	video_offset_p = video_offset;
}

int
VideoTimeLine::set_state (const XMLNode& node, int /*version*/)
{
	node.get_property (X_("VideoOffset"), video_offset);
	video_offset_p = video_offset;
	ARDOUR_UI::instance ()->flush_videotimeline_cache ();
	seek (_at);
	return 0;
}

XMLNode&
VideoTimeLine::get_state () const
{
	XMLNode* node = new XMLNode (X_("Videotimeline"));
	node->set_property (X_("VideoOffset"), video_offset_p);
	return *node;
}

void
VideoTimeLine::remove_frames ()
{
	for (VideoFrames::iterator i = video_frames.begin(); i != video_frames.end(); ++i ) {
		VideoImageFrame* frame = (*i);
		delete frame;
		(*i) = 0;
	}
	video_frames.clear();
}

VideoImageFrame*
VideoTimeLine::get_video_frame (samplepos_t vfn, int cut, int rightend)
{
	if (vfn==0) cut=0;
	for (VideoFrames::iterator i = video_frames.begin(); i != video_frames.end(); ++i) {
		VideoImageFrame* frame = (*i);
		if (abs(frame->get_video_frame_number()-vfn)<=cut
		    && frame->get_rightend() == rightend) { return frame; }
	}
	return 0;
}

float
VideoTimeLine::get_apv () const
{
	return _session && video_file_fps > 0 ? _session->sample_rate () / video_file_fps : -1;
}

void
VideoTimeLine::update_video_timeline()
{
	if (!_session || !_worker || video_duration <= 0) {
		return;
	}

	const double samples_per_pixel = editor->get_current_zoom();
	const samplepos_t leftmost_sample =  editor->leftmost_sample();

	/* Outline:
	 * 1) calculate how many frames there should be in current zoom (plus 1 page on each side)
	 * 2) calculate first frame and distance between video-frames (according to zoom)
	 * 3) destroy/add frames
	 * 4) reposition existing frames
	 * 5) assign framenumber to frames -> request/decode video.
	 */

	/* video-file and session properties */
	double display_vframe_width; /* unit: pixels ; width of one thumbnail in the timeline */
	float apv; /* audio samples per video frame; */
	samplepos_t leftmost_video_frame; /* unit: video-frame number ; temporary var -> vtl_start */

	/* variables needed to render videotimeline -- what needs to computed first */
	samplepos_t vtl_start; /* unit: audio-samples ; first displayed video-frame */
	samplepos_t vtl_dist;  /* unit: audio-samples ; distance between displayed video-frames */
	unsigned int visible_video_frames; /* number of frames that fit on current canvas */

	apv = get_apv ();

	display_vframe_width = bar_height * video_aspect_ratio;

	if (apv > samples_per_pixel * display_vframe_width) {
		/* high-zoom: need space between successive video-frames */
		vtl_dist = rint(apv);
	} else {
		/* continuous timeline: skip video-frames */
		vtl_dist = ceil(display_vframe_width * samples_per_pixel / apv) * apv;
	}

	assert (vtl_dist > 0);
	assert (apv > 0);

	leftmost_video_frame = floor (floor((long double)(leftmost_sample - video_offset ) / vtl_dist) * vtl_dist / apv);

	vtl_start = rint (video_offset + leftmost_video_frame * apv);
	visible_video_frames = 2 + ceil((double)editor->current_page_samples() / vtl_dist); /* +2 left+right partial frames */

	/* expand timeline (cache next/prev page images) */
	vtl_start -= visible_video_frames * vtl_dist;
	visible_video_frames *=3;

	/* don't request frames that are too far to the right */
	if (vtl_start < video_offset) {
		visible_video_frames = std::max((double)0.0, (double)visible_video_frames + ceil((double)(vtl_start - video_offset)/vtl_dist));
		vtl_start = video_offset;
	}

	/* apply video-file constraints
	 */
	if (vtl_start > video_duration + video_offset ) {
		visible_video_frames = 0;
	}
	/* trim end.
	 * end = position on timeline (video-offset)  minus  video-file's first frame position
	 * TODO optimize: compute rather than iterate */
	while (visible_video_frames > 0 && vtl_start + (visible_video_frames-1) * vtl_dist >= video_duration + video_offset) {
		--visible_video_frames;
	}

	if (_flush_frames) {
		remove_frames ();
		_flush_frames = false;
	}

	while (video_frames.size() < visible_video_frames) {
		VideoImageFrame *frame;
		frame = new VideoImageFrame(*editor, *videotl_group, display_vframe_width, bar_height, *_worker);
		video_frames.push_back(frame);
	}

	VideoFrames outdated_video_frames;
	std::list<int> remaining;

	outdated_video_frames = video_frames;

	/* when zoomed out, ignore shifts by +-1 sample
	 * which can occur due to rounding errors when
	 * scrolling to a new leftmost-audio sample.
	 */
	int cut =1;
	if (vtl_dist/apv < 3.0) cut =0;

	for (unsigned int vfcount=0; vfcount < visible_video_frames; ++vfcount){
		samplepos_t vfpos = vtl_start + vfcount * vtl_dist; /* unit: audio-samples */
		samplepos_t vframeno = rint ( (vfpos - video_offset) / apv); /* unit: video-frames */
		vfpos = (vframeno * apv ) + video_offset; /* audio-sample  corresponding to /rounded/ video-frame */

		int rightend = -1; /* unit: pixels */
		if (vfpos + vtl_dist > video_duration + video_offset) {
			rightend = display_vframe_width * (video_duration + video_offset - vfpos) / vtl_dist;
			//printf("lf(e): %lu\n", vframeno); // XXX
		}
		VideoImageFrame* frame = get_video_frame(vframeno, cut, rightend);
		if (frame) {
		  frame->set_position(vfpos);
			outdated_video_frames.remove (frame);
		} else {
			remaining.push_back(vfcount);
		}
	}

	for (VideoFrames::iterator i = outdated_video_frames.begin(); i != outdated_video_frames.end(); ++i ) {
		VideoImageFrame* frame = (*i);
		if (remaining.empty()) {
		  frame->set_position(-2 * vtl_dist + leftmost_sample); /* move off screen */
		} else {
			int vfcount = remaining.front();
			remaining.pop_front();
			samplepos_t vfpos = vtl_start + vfcount * vtl_dist; /* unit: audio-samples */
			samplepos_t vframeno = rint ((vfpos - video_offset) / apv);  /* unit: video-frames */
			int rightend = -1; /* unit: pixels */
			if (vfpos + vtl_dist > video_duration + video_offset) {
				rightend = display_vframe_width * (video_duration + video_offset - vfpos) / vtl_dist;
				//printf("lf(n): %lu\n", vframeno); // XXX
			}
			frame->set_position(vfpos);
			frame->set_videoframe(vframeno, vframeno / video_file_fps, rightend);
		}
	}
}

bool
VideoTimeLine::open (std::string const& path)
{
	if (!_session || !Glib::file_test (path, Glib::FILE_TEST_IS_REGULAR)) {
		return false;
	}
	std::unique_ptr<Logic::MovieWorker> w (new Logic::MovieWorker (path));
	if (!w->ok ()) {
		return false;
	}
	const bool shown = window_shown ();
	_window.reset ();
	remove_frames ();
	_worker            = std::move (w);
	video_filename     = path;
	video_file_fps     = _worker->info ().fps;
	video_aspect_ratio = (double) _worker->info ().w / _worker->info ().h;
	video_duration     = _worker->info ().seconds * _session->sample_rate ();
	editor->set_close_video_sensitive (true);
	editor->queue_visual_videotimeline_update ();
	if (shown) {
		show_window (true);
	}
	return true;
}

bool
VideoTimeLine::window_shown () const
{
	return _window != 0;
}

void
VideoTimeLine::show_window (bool yn)
{
	if (yn == window_shown () || video_duration == 0) {
		return;
	}
	if (yn) {
		_window.reset (new Logic::MovieWindow (video_filename));
		if (!_window->ok ()) {
			_window.reset ();
			return;
		}
		/* later: it cannot go while it is telling it */
		_window->closed.connect ([this] () {
			Glib::signal_idle ().connect_once (sigc::bind (sigc::mem_fun (*this, &VideoTimeLine::show_window), false));
		});
		_window->show ();
		seek (_at);
	} else {
		_window.reset ();
	}
	_session->set_dirty ();
}

void
VideoTimeLine::seek (samplepos_t p)
{
	_at = p;
	if (_window && _session) {
		_window->seek ((double) (p - video_offset) / _session->sample_rate ());
	}
}

void
VideoTimeLine::set_height (int height)
{
	if (_session && bar_height != height) {
		_session->set_dirty ();
	}
	bar_height = height;
	flush_local_cache ();
}

void
VideoTimeLine::flush_local_cache ()
{
	_flush_frames = true;
}
