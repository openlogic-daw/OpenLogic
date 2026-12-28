/*
 * Copyright (C) 2013-2015 Tim Mayberry <mojofunk@gmail.com>
 * Copyright (C) 2013-2018 Paul Davis <paul@linuxaudiosystems.com>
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
#include <algorithm>
#include <cstring>

#include <sigc++/bind.h>

#include "canvas/container.h"

#include "logic_movie.h"
#include "public_editor.h"
#include "video_image_frame.h"

#include "pbd/i18n.h"

VideoImageFrame::VideoImageFrame (PublicEditor& ed, ArdourCanvas::Container& parent, int w, int h, Logic::MovieWorker& worker)
	: editor (ed)
	, _parent (&parent)
	, _worker (worker)
	, clip_width (std::max (1, w))
	, clip_height (std::max (1, h))
	, rightend (-1)
	, video_frame_number (-1)
{
	unit_position = editor.sample_to_pixel (0);
	image         = new ArdourCanvas::Image (_parent, Cairo::FORMAT_ARGB32, clip_width, clip_height);
	put (0);
	image->Event.connect (sigc::bind (sigc::mem_fun (editor, &PublicEditor::canvas_videotl_bar_event), _parent));
}

VideoImageFrame::~VideoImageFrame ()
{
	_worker.forget (this);
	delete image;
}

void
VideoImageFrame::set_position (samplepos_t sample)
{
	const double p = editor.sample_to_pixel (sample);
	image->move (ArdourCanvas::Duple (p - unit_position, 0.0));
	unit_position = p;
}

void
VideoImageFrame::set_videoframe (samplepos_t n, double seconds, int re)
{
	if (video_frame_number == n && rightend == re) {
		return;
	}
	video_frame_number = n;
	rightend           = re;
	put (0);
	_worker.ask (this, seconds, clip_width, clip_height, [this] (Logic::MovieWorker::Picture p) {
		if (p) {
			put (p->data.data ());
		}
	});
}

/** @param picture none: dark, until it comes */
void
VideoImageFrame::put (uint8_t const* picture)
{
	std::shared_ptr<ArdourCanvas::Image::Data> img = image->get_image ();
	const int                                  end = rightend < 0 ? clip_width : std::min (rightend, clip_width);
	for (int y = 0; y < clip_height; ++y) {
		uint8_t* p = img->data + y * img->stride;
		memset (p, 0, img->stride);
		if (picture) {
			memcpy (p, picture + (size_t) y * clip_width * 4, end * 4);
		} else {
			for (int x = 0; x < end; ++x) {
				p[x * 4] = p[x * 4 + 1] = p[x * 4 + 2] = 0x1c;
				p[x * 4 + 3]                          = 255;
			}
		}
	}
	image->put_image (img);
}
