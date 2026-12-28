/*
 * Copyright (C) 2007-2017 Paul Davis <paul@linuxaudiosystems.com>
 * Copyright (C) 2009-2011 David Robillard <d@drobilla.net>
 * Copyright (C) 2010-2012 Carl Hetherington <carl@carlh.net>
 * Copyright (C) 2015-2019 Robin Gareus <robin@gareus.org>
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

#include <vector>

#include <samplerate.h>

#include "ardour/libardour_visibility.h"
#include "ardour/types.h"
#include "ardour/importable_source.h"

namespace ARDOUR {

class LIBARDOUR_API ResampledImportableSource : public ImportableSource
{
  public:
	ResampledImportableSource (std::shared_ptr<ImportableSource>, samplecnt_t rate, SrcQuality);

	~ResampledImportableSource ();

	samplecnt_t read (Sample* buffer, samplecnt_t nframes);
	float       ratio() const { return _src_data.src_ratio; }
	uint32_t    channels() const { return source->channels(); }
	samplecnt_t length() const { return source->length(); }
	samplecnt_t samplerate() const { return source->samplerate(); }
	void        seek (samplepos_t);
	samplepos_t natural_position() const;

	bool clamped_at_unity () const {
		/* resampling may generate inter-sample peaks with magnitude > 1 */
		return false;
	}

	static const uint32_t blocksize;

   private:
	std::shared_ptr<ImportableSource> source;
	float*          _input;
	int             _src_type;
	SRC_STATE*      _src_state;
	SRC_DATA        _src_data;
	bool            _end_of_input;

	/* OpenLogic: rates whose ratio is a simple fraction, up/down, are converted with a
	 * table of filters, one for each place between two samples. Every output
	 * sample depends only on the input, so all the processors work at once.
	 */
	uint32_t                         _up, _down;
	uint32_t                         _taps;
	std::vector<float>               _table;   ///< _up filters of _taps
	std::vector<std::vector<Sample>> _in;      ///< what is needed of each channel
	int64_t                          _in_from; ///< the sample of the source at _in[][0]
	int64_t                          _in_end;  ///< length of the source, once it is known
	int64_t                          _out_pos;

	void        make_table ();
	bool        fill (int64_t until);
	samplecnt_t read_table (Sample*, samplecnt_t);
};

}

