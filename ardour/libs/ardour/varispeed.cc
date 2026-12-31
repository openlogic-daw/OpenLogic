/*
 * OpenLogic - Varispeed: all the project faster or slower
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <memory>
#include <vector>

#include <rubberband/RubberBandLiveShifter.h>

#include "pbd/mutex.h"

#include "ardour/audio_buffer.h"
#include "ardour/buffer_set.h"
#include "ardour/session.h"
#include "ardour/varispeed.h"

using namespace ARDOUR;
using RubberBand::RubberBandLiveShifter;

bool            Varispeed::_on        = false;
Varispeed::Mode Varispeed::_mode      = Varispeed::SpeedAndPitch;
double          Varispeed::_ratio     = 1;
int             Varispeed::_semitones = 0;

namespace {

/** the sound goes out one block later, whatever the size of the cycles is */
struct Shifter
{
	static const int channels = 2;

	Shifter (size_t rate)
		: live (rate, channels, RubberBandLiveShifter::OptionWindowMedium | RubberBandLiveShifter::OptionChannelsTogether)
		, block (live.getBlockSize ())
		, fill (0)
	{
		for (int c = 0; c < channels; ++c) {
			in[c].assign (block, 0.f);
			out[c].assign (block, 0.f);
			pi[c] = in[c].data ();
			po[c] = out[c].data ();
		}
	}

	RubberBandLiveShifter live;
	size_t                block, fill;
	std::vector<float>    in[channels], out[channels];
	float const*          pi[channels];
	float*                po[channels];
};

PBD::Mutex               lock;
std::unique_ptr<Shifter> shifter;

}

void
Varispeed::set (Session& s, bool yn, Mode m, double r)
{
	_on        = yn;
	_mode      = m;
	_ratio     = std::max (.5, std::min (2., r));
	_semitones = yn && m == WithMidi ? (int) rint (12 * log2 (_ratio)) : 0;

	/* made here, it is long; the thread of the sound only finds it */
	std::unique_ptr<Shifter> next;
	const bool               need = yn && m == SpeedOnly && _ratio != 1;
	if (need && !shifter) {
		next.reset (new Shifter (s.nominal_sample_rate ()));
	}
	if (next || (!need && shifter)) {
		PBD::Mutex::Lock lm (lock);
		shifter.swap (next);
	}
	s.request_default_play_speed (yn ? _ratio : 1);
}

void
Varispeed::drop ()
{
	std::unique_ptr<Shifter> old;
	{
		PBD::Mutex::Lock lm (lock);
		shifter.swap (old);
	}
	_on        = false;
	_ratio     = 1;
	_semitones = 0;
}

void
Varispeed::run (Session& s, BufferSet& bufs, pframes_t n)
{
	if (!_on || _mode != SpeedOnly) {
		return;
	}
	PBD::Mutex::Lock lm (lock, PBD::Mutex::TryLock);
	if (!lm.locked () || !shifter) {
		return;
	}
	const uint32_t have = std::min<uint32_t> (Shifter::channels, bufs.count ().n_audio ());
	if (!have) {
		return;
	}
	/* an export goes at its normal speed, and it is made faster at the end: see ExportGraphBuilder */
	const double speed = s.exporting () ? _ratio : fabs (s.actual_speed ());
	if (speed > 0) {
		shifter->live.setPitchScale (std::max (.25, std::min (4., 1 / speed)));
	}
	Sample* d[Shifter::channels];
	for (int c = 0; c < Shifter::channels; ++c) {
		d[c] = bufs.get_audio (std::min<uint32_t> (c, have - 1)).data ();
	}
	for (pframes_t i = 0; i < n; ++i) {
		for (int c = 0; c < Shifter::channels; ++c) {
			shifter->in[c][shifter->fill] = d[c][i];
		}
		for (uint32_t c = 0; c < have; ++c) {
			d[c][i] = shifter->out[c][shifter->fill];
		}
		if (++shifter->fill == shifter->block) {
			shifter->live.shift (shifter->pi, shifter->po);
			shifter->fill = 0;
		}
	}
}
