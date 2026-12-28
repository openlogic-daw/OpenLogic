/*
 * Copyright (C) 2007-2017 Paul Davis <paul@linuxaudiosystems.com>
 * Copyright (C) 2008-2011 David Robillard <d@drobilla.net>
 * Copyright (C) 2010 Carl Hetherington <carl@carlh.net>
 * Copyright (C) 2013-2016 John Emmas <john@creativepost.co.uk>
 * Copyright (C) 2015-2016 Robin Gareus <robin@gareus.org>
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
#include <numeric>
#include <system_error>
#include <thread>

#ifdef ARCH_X86
#include <immintrin.h>
#endif

#include "pbd/error.h"
#include "ardour/resampled_source.h"
#include "pbd/failed_constructor.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;

const uint32_t ResampledImportableSource::blocksize = 524288U;

ResampledImportableSource::ResampledImportableSource (std::shared_ptr<ImportableSource> src, samplecnt_t rate, SrcQuality srcq)
	: source (src)
	, _input (0)
	, _src_state (0)
	, _up (0)
	, _down (0)
	, _taps (0)
	, _in_from (0)
	, _in_end (-1)
	, _out_pos (0)
{
	_src_type = SRC_SINC_BEST_QUALITY;

	switch (srcq) {
	case SrcBest:
		_src_type = SRC_SINC_BEST_QUALITY;
		break;
	case SrcGood:
		_src_type = SRC_SINC_MEDIUM_QUALITY;
		break;
	case SrcQuick:
		_src_type = SRC_SINC_FASTEST;
		break;
	case SrcFast:
		_src_type = SRC_ZERO_ORDER_HOLD;
		break;
	case SrcFastest:
		_src_type = SRC_LINEAR;
		break;
	}

	_src_data.src_ratio = ((float) rate) / source->samplerate();

	const uint32_t from = source->samplerate (), to = rate, common = std::gcd (from, to);
	if (common && to / common <= 1280 && from / common <= 8 * (to / common)) {
		_up   = to / common;
		_down = from / common;
		make_table ();
	} else {
		_input = new float[blocksize];
	}

	seek (0);
}

ResampledImportableSource::~ResampledImportableSource ()
{
	if (_src_state) {
		_src_state = src_delete (_src_state) ;
	}
	delete [] _input;
}

/** Bessel function, for the Kaiser window */
static double
bessel (double x)
{
	double sum = 1, t = 1;
	for (int k = 1; k < 60 && t > sum * 1e-17; ++k) {
		t *= (x / (2 * k)) * (x / (2 * k));
		sum += t;
	}
	return sum;
}

/** Flat up to 93% of the lower Nyquist frequency, and nothing above it: 140 dB */
void
ResampledImportableSource::make_table ()
{
	const double low   = std::min (1., (double) _up / _down); /* the lower Nyquist, 1 is that of the source */
	const double pass  = .93 * low, stop = low, cut = (pass + stop) / 2;
	const double noise = 140, beta = .1102 * (noise - 8.7);

	_taps = 8 * (uint32_t) ceil ((noise - 8) / (2.285 * M_PI * (stop - pass)) / 8);
	_table.resize ((size_t) _up * _taps);

	const double half = _taps / 2., norm = bessel (beta);
	for (uint32_t p = 0; p < _up; ++p) {
		std::vector<double> h (_taps);
		double              sum = 0;
		for (uint32_t k = 0; k < _taps; ++k) {
			const double t = k - (half - 1) - (double) p / _up, w = t / half;
			const double s = fabs (t) < 1e-9 ? cut : sin (M_PI * cut * t) / (M_PI * t);
			h[k] = fabs (w) >= 1 ? 0 : s * bessel (beta * sqrt (1 - w * w)) / norm;
			sum += h[k];
		}
		for (uint32_t k = 0; k < _taps; ++k) {
			_table[(size_t) p * _taps + k] = h[k] / sum;
		}
	}
}

/** reads the source up to @p until, if there is so much. @return false at its end */
bool
ResampledImportableSource::fill (int64_t until)
{
	const uint32_t      n = source->channels ();
	std::vector<Sample> block;
	while (_in_end < 0 && _in_from + (int64_t) _in[0].size () < until) {
		block.resize ((blocksize / n) * n);
		const samplecnt_t got = source->read (block.data (), block.size ()) / n;
		if (got <= 0) {
			_in_end = _in_from + _in[0].size ();
			/* silence after it, for the last filters */
			for (auto& c : _in) {
				c.resize (c.size () + 2 * _taps, 0);
			}
			break;
		}
		for (uint32_t c = 0; c < n; ++c) {
			const size_t at = _in[c].size ();
			_in[c].resize (at + got);
			for (samplecnt_t i = 0; i < got; ++i) {
				_in[c][at + i] = block[i * n + c];
			}
		}
	}
	return _in_end < 0;
}

/* @p n is a multiple of 8 */
static float
dot_plain (float const* a, float const* b, uint32_t n)
{
	float s[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
	for (uint32_t k = 0; k < n; k += 8) {
		for (int j = 0; j < 8; ++j) {
			s[j] += a[k + j] * b[k + j];
		}
	}
	return s[0] + s[1] + s[2] + s[3] + s[4] + s[5] + s[6] + s[7];
}

#ifdef ARCH_X86
__attribute__ ((target ("avx2,fma"))) static float
dot_avx (float const* a, float const* b, uint32_t n)
{
	/* the stack of Windows is not aligned for this: only unaligned access */
	__m256   s = _mm256_setzero_ps (), t = _mm256_setzero_ps ();
	uint32_t k = 0;
	for (; k + 16 <= n; k += 16) {
		s = _mm256_fmadd_ps (_mm256_loadu_ps (a + k), _mm256_loadu_ps (b + k), s);
		t = _mm256_fmadd_ps (_mm256_loadu_ps (a + k + 8), _mm256_loadu_ps (b + k + 8), t);
	}
	if (k < n) {
		s = _mm256_fmadd_ps (_mm256_loadu_ps (a + k), _mm256_loadu_ps (b + k), s);
	}
	s        = _mm256_add_ps (s, t);
	__m128 q = _mm_add_ps (_mm256_castps256_ps128 (s), _mm256_extractf128_ps (s, 1));
	q        = _mm_add_ps (q, _mm_movehl_ps (q, q));
	q        = _mm_add_ss (q, _mm_shuffle_ps (q, q, 1));
	return _mm_cvtss_f32 (q);
}
#endif

samplecnt_t
ResampledImportableSource::read_table (Sample* output, samplecnt_t samples)
{
	const uint32_t n     = source->channels ();
	const int64_t  half  = _taps / 2;
	int64_t        count = samples / n;

	fill ((_out_pos + count) * _down / _up + half + 1);
	if (_in_end >= 0) {
		count = std::min (count, (_in_end * _up + _down - 1) / _down - _out_pos);
	}
	if (count <= 0) {
		return 0;
	}

	float (*dot) (float const*, float const*, uint32_t) = dot_plain;
#ifdef ARCH_X86
	if (__builtin_cpu_supports ("avx2") && __builtin_cpu_supports ("fma")) {
		dot = dot_avx;
	}
#endif

	auto work = [&] (int64_t from, int64_t to) {
		for (uint32_t c = 0; c < n; ++c) {
			Sample const* const in = _in[c].data ();
			for (int64_t i = from; i < to; ++i) {
				const int64_t       at = (_out_pos + i) * _down;
				float const* const  h  = &_table[(size_t) (at % _up) * _taps];
				Sample const* const x  = in + (at / _up - (half - 1) - _in_from);
				output[i * n + c] = dot (x, h, _taps);
			}
		}
	};

	const int64_t            parts = std::max<int64_t> (1, std::min<int64_t> (count / 4096, std::thread::hardware_concurrency ()));
	std::vector<std::thread> threads;
	int64_t                  mine = 0; /* what the others could not take is done here */
	for (int64_t p = parts - 1; p > 0; --p) {
		try {
			threads.push_back (std::thread (work, count * p / parts, count * (p + 1) / parts));
		} catch (std::system_error const&) {
			mine = p;
			break;
		}
	}
	work (0, count * (mine + 1) / parts);
	for (auto& t : threads) {
		t.join ();
	}

	_out_pos += count;

	/* what no filter needs any more */
	const int64_t old = std::min<int64_t> (_out_pos * _down / _up - (half - 1) - _in_from, _in[0].size ());
	if (old > 0) {
		for (auto& c : _in) {
			c.erase (c.begin (), c.begin () + old);
		}
		_in_from += old;
	}
	return count * n;
}

samplecnt_t
ResampledImportableSource::read (Sample* output, samplecnt_t nframes)
{
	if (_up) {
		return read_table (output, nframes);
	}

	int err;
	size_t bs = floor ((float)(blocksize / source->channels())) *  source->channels();

	/* If the input buffer is empty, refill it. */
	if (_src_data.input_frames == 0) {

		_src_data.input_frames = source->read (_input, bs);

		/* The last read will not be a full buffer, so set end_of_input. */
		if ((size_t) _src_data.input_frames < bs) {
			_end_of_input = true;
		}

		_src_data.input_frames /= source->channels();
		_src_data.data_in = _input;
	}

	_src_data.data_out = output;
	_src_data.output_frames = nframes / source->channels();

	if (_end_of_input && _src_data.input_frames * _src_data.src_ratio <= _src_data.output_frames) {
		/* only set src_data.end_of_input for the last cycle.
		 *
		 * The flag only affects writing out remaining data in the
		 * internal buffer of src_state.
		 * SRC is not aware of data bufered here in _src_data.input
		 * which needs to be processed first.
		 */
		_src_data.end_of_input = true;
	}

	if ((err = src_process (_src_state, &_src_data))) {
		error << string_compose(_("Import: %1"), src_strerror (err)) << endmsg ;
		return 0 ;
	}

	/* Terminate if at end */
	if (_src_data.end_of_input && _src_data.output_frames_gen == 0) {
		return 0;
	}

	_src_data.data_in += _src_data.input_frames_used * source->channels();
	_src_data.input_frames -= _src_data.input_frames_used ;

	return _src_data.output_frames_gen * source->channels();
}

void
ResampledImportableSource::seek (samplepos_t pos)
{
	source->seek (pos);

	/* and reset things so that we start from scratch with the conversion */

	if (_up) {
		/* silence before it, for the first filters */
		_in.assign (source->channels (), std::vector<Sample> (_taps, 0));
		_in_from = -(int64_t) _taps;
		_in_end  = -1;
		_out_pos = 0;
		return;
	}

	if (_src_state) {
		src_delete (_src_state);
	}

	int err;

	if ((_src_state = src_new (_src_type, source->channels(), &err)) == 0) {
		error << string_compose(_("Import: src_new() failed : %1"), src_strerror (err)) << endmsg ;
		throw failed_constructor ();
	}

	_src_data.input_frames = 0;
	_src_data.data_in = _input;
	_src_data.end_of_input = 0;
	_end_of_input = false;
}

samplepos_t
ResampledImportableSource::natural_position () const
{
        return source->natural_position() * ratio ();
}
