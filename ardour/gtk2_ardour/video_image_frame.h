/*
 * Copyright (C) 2013-2017 Paul Davis <paul@linuxaudiosystems.com>
 * Copyright (C) 2013-2017 Robin Gareus <robin@gareus.org>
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

#include <string>
#include <glib.h>

#include <sigc++/signal.h>
#include <pthread.h>

#include "ardour/ardour.h"
#include "pbd/signals.h"

#include "canvas/container.h"
#include "canvas/pixbuf.h"
#include "canvas/image.h"

namespace ARDOUR {
	class TempoSection;
	class MeterSection;
}

class PublicEditor;

namespace Logic {
	class MovieWorker;
}

/** @class VideoImageFrame
 *  @brief a single video-frame to be displayed in the video timeline
 */
class VideoImageFrame : public sigc::trackable
{
public:
	VideoImageFrame (PublicEditor&, ArdourCanvas::Container&, int, int, Logic::MovieWorker&);
	virtual ~VideoImageFrame ();

	void set_position (samplepos_t);
	/** @param seconds where that frame is in the movie */
	void        set_videoframe (samplepos_t, double seconds, int rightend = -1);
	samplepos_t get_video_frame_number () const { return video_frame_number; }
	int         get_rightend () const { return rightend; }

private:
	void put (uint8_t const* picture);

	PublicEditor&            editor;
	ArdourCanvas::Container* _parent;
	ArdourCanvas::Image*     image;
	Logic::MovieWorker&      _worker;

	int         clip_width;
	int         clip_height;
	int         rightend;
	double      unit_position;
	samplepos_t video_frame_number;
};
