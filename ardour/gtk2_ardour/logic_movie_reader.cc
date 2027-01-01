/*
 * OpenLogic - what is inside a movie file, read with Media Foundation
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstring>

#include <windows.h>

#include <mfapi.h>
#include <mferror.h>
#include <mfidl.h>
#include <mfreadwrite.h>
#include <propvarutil.h>

#include "logic_movie_reader.h"

using namespace Logic;

namespace {

template<typename T>
struct Ref {
	T* p = 0;
	Ref () {}
	Ref (Ref const&) = delete;
	Ref& operator= (Ref const&) = delete;
	~Ref () { reset (); }
	void reset ()
	{
		if (p) {
			p->Release ();
			p = 0;
		}
	}
	T** out ()
	{
		reset ();
		return &p;
	}
	T* operator-> () const { return p; }
	explicit operator bool () const { return p != 0; }
};

const DWORD video_stream = (DWORD) MF_SOURCE_READER_FIRST_VIDEO_STREAM;
const DWORD audio_stream = (DWORD) MF_SOURCE_READER_FIRST_AUDIO_STREAM;
const DWORD all_streams  = (DWORD) MF_SOURCE_READER_ALL_STREAMS;

std::wstring
wide (std::string const& s)
{
	const int    n = MultiByteToWideChar (CP_UTF8, 0, s.c_str (), -1, 0, 0);
	std::wstring w (std::max (n, 1), 0);
	MultiByteToWideChar (CP_UTF8, 0, s.c_str (), -1, &w[0], n);
	w.resize (wcslen (w.c_str ()));
	return w;
}

/** COM and Media Foundation, for the thread that has one of these */
struct Started {
	bool com, mf;
	Started ()
	{
		com = SUCCEEDED (CoInitializeEx (0, COINIT_MULTITHREADED));
		mf  = SUCCEEDED (MFStartup (MF_VERSION, MFSTARTUP_LITE));
	}
	~Started ()
	{
		if (mf) {
			MFShutdown ();
		}
		if (com) {
			CoUninitialize ();
		}
	}
};

bool
open (std::string const& path, bool pictures, Ref<IMFSourceReader>& r)
{
	Ref<IMFAttributes> a;
	if (FAILED (MFCreateAttributes (a.out (), 1))) {
		return false;
	}
	if (pictures) {
		a->SetUINT32 (MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, TRUE);
	}
	return SUCCEEDED (MFCreateSourceReaderFromURL (wide (path).c_str (), a.p, r.out ()));
}

/** Where the first track of a kind ("vide", "soun") of an MP4 or MOV begins, in
 * seconds of its own time. It is in the edit list, that Media Foundation does not
 * read: without it the picture is late by the frames that are out of order, and the
 * sound by the silence that its encoder adds. */
class EditList
{
public:
	EditList (std::string const& path, char const* kind)
		: _f (_wfopen (wide (path).c_str (), L"rb"))
		, _kind (kind)
	{
		if (_f) {
			_fseeki64 (_f, 0, SEEK_END);
			boxes (0, _ftelli64 (_f), 0);
			fclose (_f);
		}
	}

	double start () const { return _found ? _start : 0; }

private:
	FILE*       _f;
	std::string _kind, _handler;
	double      _movie = 0, _media = 0, _start = 0;
	int64_t     _time = 0, _empty = 0;
	bool        _found = false;

	uint64_t number (int bytes)
	{
		uint64_t v = 0;
		while (bytes--) {
			const int c = fgetc (_f);
			v           = v << 8 | (c == EOF ? 0 : c);
		}
		return v;
	}

	void boxes (int64_t from, int64_t to, int depth)
	{
		while (!_found && depth < 8 && from + 8 <= to) {
			_fseeki64 (_f, from, SEEK_SET);
			int64_t        size = number (4);
			const uint32_t type = number (4);
			int64_t        in   = from + 8;
			if (size == 1) {
				size = number (8);
				in += 8;
			} else if (size == 0) {
				size = to - from;
			}
			if (size < in - from || size > to - from) {
				return;
			}
			const int64_t end = from + size;
			switch (type) {
				case 0x7472616b: /* trak */
					_handler.clear ();
					_media = _time = _empty = 0;
					boxes (in, end, depth + 1);
					if (_handler == _kind && _media > 0) {
						_start = _time / _media - (_movie > 0 ? _empty / _movie : 0);
						_found = true;
					}
					break;
				case 0x6d6f6f76: /* moov */
				case 0x6d646961: /* mdia */
				case 0x65647473: /* edts */
					boxes (in, end, depth + 1);
					break;
				case 0x6d766864:   /* mvhd */
				case 0x6d646864: { /* mdhd */
					const int version = number (1);
					number (version == 1 ? 19 : 11);
					(type == 0x6d766864 ? _movie : _media) = number (4);
					break;
				}
				case 0x68646c72: { /* hdlr. That of the media, not the one of QuickTime's data */
					number (8);
					std::string h;
					for (int i = 0; i < 4; ++i) {
						h += (char) number (1);
					}
					if (_handler.empty ()) {
						_handler = h;
					}
					break;
				}
				case 0x656c7374: { /* elst: the empty edits, and the first one that is not */
					const int version = number (1);
					number (3);
					for (uint32_t n = number (4); n > 0; --n) {
						const int64_t length = version == 1 ? number (8) : number (4);
						const int64_t time   = version == 1 ? (int64_t) number (8) : (int32_t) number (4);
						number (4);
						if (time >= 0) {
							_time = time;
							break;
						}
						_empty += length;
					}
					break;
				}
			}
			from = end;
		}
	}
};

double
length (IMFSourceReader* r)
{
	PROPVARIANT v;
	PropVariantInit (&v);
	double s = 0;
	if (SUCCEEDED (r->GetPresentationAttribute ((DWORD) MF_SOURCE_READER_MEDIASOURCE, MF_PD_DURATION, &v)) && v.vt == VT_UI8) {
		s = v.uhVal.QuadPart / 1e7;
	}
	PropVariantClear (&v);
	return s;
}

} // namespace

struct MovieReader::Impl {
	Started              started; // first: the last to go
	Ref<IMFSourceReader> reader;
	Ref<IMFSample>       now;  ///< the picture that is seen, and since when
	Ref<IMFSample>       next; ///< the one after it, already read
	LONGLONG             at = -1, next_at = -1;
	bool                 end = false;
	double               start = 0; ///< time of the file where the picture begins
	/* the part of the buffer that is picture */
	int x = 0, y = 0, w = 0, h = 0, stride = 0, rows = 0;

	bool shape ()
	{
		Ref<IMFMediaType> t;
		UINT32            bw = 0, bh = 0;
		if (FAILED (reader->GetCurrentMediaType (video_stream, t.out ())) || FAILED (MFGetAttributeSize (t.p, MF_MT_FRAME_SIZE, &bw, &bh)) || !bw || !bh) {
			return false;
		}
		x = y = 0;
		w    = bw;
		h    = bh;
		rows = bh;
		MFVideoArea area;
		if (SUCCEEDED (t->GetBlob (MF_MT_MINIMUM_DISPLAY_APERTURE, (UINT8*) &area, sizeof (area), 0))
		    && area.Area.cx > 0 && area.Area.cy > 0
		    && area.OffsetX.value >= 0 && area.OffsetY.value >= 0
		    && area.OffsetX.value + area.Area.cx <= (LONG) bw && area.OffsetY.value + area.Area.cy <= (LONG) bh) {
			x = area.OffsetX.value;
			y = area.OffsetY.value;
			w = area.Area.cx;
			h = area.Area.cy;
		}
		UINT32 s = 0;
		stride   = SUCCEEDED (t->GetUINT32 (MF_MT_DEFAULT_STRIDE, &s)) ? (INT32) s : (int) bw * 4;
		return true;
	}

	/** reads the next picture */
	bool step ()
	{
		next.reset ();
		while (!end) {
			DWORD          flags = 0;
			LONGLONG       t     = 0;
			Ref<IMFSample> s;
			if (FAILED (reader->ReadSample (video_stream, 0, 0, &flags, &t, s.out ())) || (flags & MF_SOURCE_READERF_ERROR)) {
				end = true;
				break;
			}
			if (flags & MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED) {
				shape ();
			}
			if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
				end = true;
			}
			if (s) {
				next.p  = s.p;
				s.p     = 0;
				next_at = t;
				return true;
			}
		}
		return false;
	}

	void advance ()
	{
		now.reset ();
		now.p  = next.p;
		at     = next_at;
		next.p = 0;
	}

	bool seek (LONGLONG t)
	{
		now.reset ();
		next.reset ();
		at = next_at = -1;
		end          = false;
		PROPVARIANT v;
		PropVariantInit (&v);
		v.vt            = VT_I8;
		v.hVal.QuadPart = t;
		return SUCCEEDED (reader->SetCurrentPosition (GUID_NULL, v));
	}
};

MovieReader::MovieReader (std::string const& path)
	: _i (new Impl)
	, _ok (false)
{
	Impl& i = *_i;
	if (!i.started.mf || !open (path, true, i.reader)) {
		return;
	}
	IMFSourceReader* r = i.reader.p;
	Ref<IMFMediaType> sound;
	_info.audio = SUCCEEDED (r->GetNativeMediaType (audio_stream, 0, sound.out ()));

	Ref<IMFMediaType> native, type;
	if (FAILED (r->GetNativeMediaType (video_stream, 0, native.out ())) || FAILED (MFCreateMediaType (type.out ()))) {
		return;
	}
	r->SetStreamSelection (all_streams, FALSE);
	r->SetStreamSelection (video_stream, TRUE);
	type->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Video);
	type->SetGUID (MF_MT_SUBTYPE, MFVideoFormat_RGB32);
	if (FAILED (r->SetCurrentMediaType (video_stream, 0, type.p)) || !i.shape ()) {
		return;
	}
	UINT32 a = 0, b = 0;
	if (SUCCEEDED (MFGetAttributeRatio (native.p, MF_MT_FRAME_RATE, &a, &b)) && a && b) {
		_info.fps = (double) a / b;
	} else {
		_info.fps = 25;
	}
	_info.w = i.w;
	_info.h = i.h;
	if (SUCCEEDED (MFGetAttributeRatio (native.p, MF_MT_PIXEL_ASPECT_RATIO, &a, &b)) && a && b) {
		_info.w = lrint (_info.w * (double) a / b);
	}
	_info.seconds = length (r);
	i.start       = EditList (path, "vide").start ();
	_ok           = _info.seconds > 0 && _info.w > 0;
}

MovieReader::~MovieReader ()
{
}

bool
MovieReader::read (double seconds, int w, int h, MovieFrame& f)
{
	Impl& i = *_i;
	if (!_ok || w < 1 || h < 1) {
		return false;
	}
	/* a bit later, so that a time that was rounded down is of its own picture */
	const LONGLONG t = std::max<LONGLONG> (0, llrint ((std::max (0., std::min (seconds, _info.seconds)) + i.start) * 1e7) + 5000);

	if (!i.now || t < i.at || t > i.at + 20000000) {
		/* from the key picture before it */
		if (!i.seek (t) || !i.step ()) {
			/* nothing there: near the end of some files */
			if (!i.seek (std::max<LONGLONG> (0, t - 20000000)) || !i.step ()) {
				return false;
			}
		}
		i.advance ();
		i.step ();
	}
	while (i.next && i.next_at <= t) {
		i.advance ();
		i.step ();
	}
	if (!i.now) {
		return false;
	}

	Ref<IMFMediaBuffer> buffer;
	if (FAILED (i.now->ConvertToContiguousBuffer (buffer.out ()))) {
		return false;
	}
	Ref<IMF2DBuffer> flat;
	BYTE*            p      = 0;
	LONG             stride = 0;
	const bool       two    = SUCCEEDED (buffer->QueryInterface (IID_IMF2DBuffer, (void**) flat.out ())) && SUCCEEDED (flat->Lock2D (&p, &stride));
	if (!two) {
		DWORD n = 0;
		if (FAILED (buffer->Lock (&p, 0, &n))) {
			return false;
		}
		stride = i.stride;
		if ((size_t) std::abs (stride) * i.rows > n) {
			buffer->Unlock ();
			return false;
		}
		if (stride < 0) {
			p -= (ptrdiff_t) stride * (i.rows - 1);
		}
	}

	/* the average of what each point covers */
	f.w = w;
	f.h = h;
	f.data.resize ((size_t) w * h * 4);
	for (int y = 0; y < h; ++y) {
		const int y0 = i.y + (int64_t) y * i.h / h;
		const int y1 = std::max<int> (y0 + 1, i.y + (int64_t) (y + 1) * i.h / h);
		uint8_t*  d  = &f.data[(size_t) y * w * 4];
		for (int x = 0; x < w; ++x, d += 4) {
			const int x0 = i.x + (int64_t) x * i.w / w;
			const int x1 = std::max<int> (x0 + 1, i.x + (int64_t) (x + 1) * i.w / w);
			uint32_t  s[3] = { 0, 0, 0 };
			for (int v = y0; v < y1; ++v) {
				uint8_t const* q = p + (ptrdiff_t) v * stride + x0 * 4;
				for (int u = x0; u < x1; ++u, q += 4) {
					s[0] += q[0];
					s[1] += q[1];
					s[2] += q[2];
				}
			}
			const uint32_t n = (y1 - y0) * (x1 - x0);
			d[0]             = s[0] / n;
			d[1]             = s[1] / n;
			d[2]             = s[2] / n;
			d[3]             = 255;
		}
	}
	if (two) {
		flat->Unlock2D ();
	} else {
		buffer->Unlock ();
	}
	return true;
}

bool
Logic::movie_audio (std::string const& path, std::string const& wav, std::function<bool (double)> part)
{
	Started              started;
	Ref<IMFSourceReader> r;
	Ref<IMFMediaType>    type, full;
	if (!started.mf || !open (path, false, r) || FAILED (MFCreateMediaType (type.out ()))) {
		return false;
	}
	r->SetStreamSelection (all_streams, FALSE);
	if (FAILED (r->SetStreamSelection (audio_stream, TRUE))) {
		return false;
	}
	type->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Audio);
	type->SetGUID (MF_MT_SUBTYPE, MFAudioFormat_Float);
	UINT32 channels = 0, rate = 0;
	if (FAILED (r->SetCurrentMediaType (audio_stream, 0, type.p)) || FAILED (r->GetCurrentMediaType (audio_stream, full.out ()))
	    || FAILED (full->GetUINT32 (MF_MT_AUDIO_NUM_CHANNELS, &channels)) || FAILED (full->GetUINT32 (MF_MT_AUDIO_SAMPLES_PER_SECOND, &rate)) || !channels || !rate) {
		return false;
	}
	FILE* f = _wfopen (wide (wav).c_str (), L"wb");
	if (!f) {
		return false;
	}
	const double   all   = std::max (.001, length (r.p));
	const uint32_t block = channels * 4;
	const double   start = EditList (path, "soun").start ();
	uint64_t       done  = 0;
	int64_t        skip  = -1; ///< bytes before the beginning, once it is known
	uint8_t        head[44];
	auto           header = [&] () {
		auto u32 = [&] (int at, uint32_t v) { memcpy (head + at, &v, 4); };
		auto u16 = [&] (int at, uint16_t v) { memcpy (head + at, &v, 2); };
		memcpy (head, "RIFF", 4);
		u32 (4, 36 + (uint32_t) done);
		memcpy (head + 8, "WAVEfmt ", 8);
		u32 (16, 16);
		u16 (20, 3); /* float */
		u16 (22, channels);
		u32 (24, rate);
		u32 (28, rate * block);
		u16 (32, block);
		u16 (34, 32);
		memcpy (head + 36, "data", 4);
		u32 (40, (uint32_t) done);
		return fwrite (head, 44, 1, f) == 1;
	};
	bool ok = header ();
	while (ok) {
		DWORD          flags = 0;
		LONGLONG       t     = 0;
		Ref<IMFSample> s;
		if (FAILED (r->ReadSample (audio_stream, 0, 0, &flags, &t, s.out ())) || (flags & MF_SOURCE_READERF_ERROR)) {
			ok = false;
			break;
		}
		if (s) {
			if (skip < 0) {
				/* silence where the sound begins later than the movie, and without what is before it */
				const int64_t              from = llrint ((t / 1e7 - start) * rate) * block;
				const std::vector<uint8_t> none (block * 1024, 0);
				skip = std::max<int64_t> (0, -from);
				while (ok && (int64_t) done < from) {
					const size_t n = std::min<int64_t> (none.size (), from - done);
					ok             = fwrite (none.data (), 1, n, f) == n;
					done += n;
				}
			}
			Ref<IMFMediaBuffer> b;
			BYTE*               p = 0;
			DWORD               n = 0;
			if (SUCCEEDED (s->ConvertToContiguousBuffer (b.out ())) && SUCCEEDED (b->Lock (&p, 0, &n))) {
				const DWORD not_yet = std::min<int64_t> (skip, n);
				skip -= not_yet;
				n -= not_yet;
				ok = ok && fwrite (p + not_yet, 1, n, f) == n;
				done += n;
				b->Unlock ();
			}
			ok = ok && done < 0xffffff00u && part (std::min (1., t / 1e7 / all));
		}
		if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
			break;
		}
	}
	ok = ok && done > 0 && fseek (f, 0, SEEK_SET) == 0 && header ();
	fclose (f);
	if (!ok) {
		DeleteFileW (wide (wav).c_str ());
	}
	return ok;
}

namespace {

/** what is after the header of a WAV file, as a movie takes it */
class Sound
{
public:
	Sound (std::string const& path, double late)
		: _f (_wfopen (wide (path).c_str (), L"rb"))
	{
		uint8_t b[12];
		if (!_f || fread (b, 12, 1, _f) != 1 || memcmp (b, "RIFF", 4) || memcmp (b + 8, "WAVE", 4)) {
			return;
		}
		uint8_t h[8];
		while (fread (h, 8, 1, _f) == 1) {
			uint32_t n;
			memcpy (&n, h + 4, 4);
			if (!memcmp (h, "data", 4)) {
				_left   = n / 4;
				_silent = std::max<int64_t> (0, llrint (late * _rate));
				_ok     = _rate == 44100 || _rate == 48000;
				return;
			}
			uint8_t      f[16] = { 0 };
			const size_t k     = !memcmp (h, "fmt ", 4) ? std::min<uint32_t> (16, n) : 0;
			if (k && fread (f, k, 1, _f) != 1) {
				return;
			}
			if (k) {
				uint16_t channels, bits;
				memcpy (&channels, f + 2, 2);
				memcpy (&_rate, f + 4, 4);
				memcpy (&bits, f + 14, 2);
				if (channels != 2 || bits != 16) {
					return;
				}
			}
			_fseeki64 (_f, n - k + (n & 1), SEEK_CUR);
		}
	}
	~Sound ()
	{
		if (_f) {
			fclose (_f);
		}
	}

	bool     ok () const { return _ok; }
	uint32_t rate () const { return _rate; }
	bool     over () const { return !_silent && !_left; }
	double   at () const { return (double) _done / _rate; }

	/** the next piece, into the movie */
	bool write (IMFSinkWriter* w, DWORD stream)
	{
		const DWORD          n = std::min<int64_t> (4096, _silent ? _silent : _left);
		Ref<IMFMediaBuffer> b;
		Ref<IMFSample>      s;
		BYTE*               p = 0;
		if (FAILED (MFCreateMemoryBuffer (n * 4, b.out ())) || FAILED (MFCreateSample (s.out ())) || FAILED (b->Lock (&p, 0, 0))) {
			return false;
		}
		bool good = true;
		if (_silent) {
			memset (p, 0, n * 4);
			_silent -= n;
		} else {
			good = fread (p, 4, n, _f) == n;
			_left -= n;
		}
		b->Unlock ();
		b->SetCurrentLength (n * 4);
		s->AddBuffer (b.p);
		s->SetSampleTime (_done * 10000000 / _rate);
		s->SetSampleDuration ((int64_t) n * 10000000 / _rate);
		_done += n;
		return good && SUCCEEDED (w->WriteSample (stream, s.p));
	}

private:
	FILE*    _f;
	bool     _ok   = false;
	uint32_t _rate = 0;
	int64_t  _left = 0, _silent = 0, _done = 0;
};

} // namespace

bool
Logic::movie_with_audio (std::string const& path, std::string const& wav, double late, std::string const& to, std::function<bool (double)> part)
{
	/* the pictures that are out of order make them begin a little later than zero.
	 * To move them back would lose the first ones, so the sound waits as much */
	const double         start = EditList (path, "vide").start ();
	Started              started;
	Ref<IMFSourceReader> r;
	Sound                sound (wav, late + start);
	if (!started.mf || !sound.ok () || !open (path, false, r)) {
		return false;
	}
	r->SetStreamSelection (all_streams, FALSE);
	Ref<IMFMediaType> pictures, aac, pcm;
	if (FAILED (r->SetStreamSelection (video_stream, TRUE)) || FAILED (r->GetNativeMediaType (video_stream, 0, pictures.out ())) || FAILED (r->SetCurrentMediaType (video_stream, 0, pictures.p))) {
		return false;
	}
	const double all = std::max (.001, length (r.p));
	bool         ok  = false;
	{
		Ref<IMFSinkWriter> w;
		DWORD              video = 0, audio = 0;
		if (FAILED (MFCreateSinkWriterFromURL (wide (to).c_str (), 0, 0, w.out ()))) {
			return false;
		}
		auto kind = [&] (Ref<IMFMediaType>& t, GUID const& what) {
			if (FAILED (MFCreateMediaType (t.out ()))) {
				return false;
			}
			t->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Audio);
			t->SetGUID (MF_MT_SUBTYPE, what);
			t->SetUINT32 (MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
			t->SetUINT32 (MF_MT_AUDIO_SAMPLES_PER_SECOND, sound.rate ());
			t->SetUINT32 (MF_MT_AUDIO_NUM_CHANNELS, 2);
			return true;
		};
		ok = kind (aac, MFAudioFormat_AAC) && kind (pcm, MFAudioFormat_PCM);
		if (ok) {
			aac->SetUINT32 (MF_MT_AUDIO_AVG_BYTES_PER_SECOND, 24000);
			pcm->SetUINT32 (MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
			pcm->SetUINT32 (MF_MT_AUDIO_AVG_BYTES_PER_SECOND, sound.rate () * 4);
		}
		/* the same kind on both sides: they go in as they come */
		ok = ok && SUCCEEDED (w->AddStream (pictures.p, &video)) && SUCCEEDED (w->SetInputMediaType (video, pictures.p, 0)) && SUCCEEDED (w->AddStream (aac.p, &audio)) && SUCCEEDED (w->SetInputMediaType (audio, pcm.p, 0)) && SUCCEEDED (w->BeginWriting ());
		double last = 0;
		while (ok) {
			DWORD          flags = 0;
			LONGLONG       t     = 0;
			Ref<IMFSample> s;
			if (FAILED (r->ReadSample (video_stream, 0, 0, &flags, &t, s.out ())) || (flags & MF_SOURCE_READERF_ERROR)) {
				ok = false;
				break;
			}
			if (s) {
				last = std::max (last, t / 1e7);
				while (ok && !sound.over () && sound.at () < last) {
					ok = sound.write (w.p, audio);
				}
				ok = ok && SUCCEEDED (w->WriteSample (video, s.p)) && part (std::min (1., last / all));
			}
			if (flags & MF_SOURCE_READERF_ENDOFSTREAM) {
				break;
			}
		}
		/* the sound does not go on after the pictures */
		while (ok && !sound.over () && sound.at () < all + start) {
			ok = sound.write (w.p, audio);
		}
		ok = ok && SUCCEEDED (w->Finalize ());
	}
	if (!ok) {
		DeleteFileW (wide (to).c_str ());
	}
	return ok;
}

bool
Logic::wav_to_m4a (std::string const& wav, std::string const& to, int kbps)
{
	Started started;
	Sound   sound (wav, 0);
	bool    ok = false;
	if (!started.mf || !sound.ok ()) {
		return false;
	}
	{
		Ref<IMFSinkWriter> w;
		Ref<IMFMediaType>  aac, pcm;
		DWORD              audio = 0;
		if (FAILED (MFCreateSinkWriterFromURL (wide (to).c_str (), 0, 0, w.out ())) || FAILED (MFCreateMediaType (aac.out ())) || FAILED (MFCreateMediaType (pcm.out ()))) {
			return false;
		}
		for (IMFMediaType* t : { aac.p, pcm.p }) {
			t->SetGUID (MF_MT_MAJOR_TYPE, MFMediaType_Audio);
			t->SetGUID (MF_MT_SUBTYPE, t == aac.p ? MFAudioFormat_AAC : MFAudioFormat_PCM);
			t->SetUINT32 (MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
			t->SetUINT32 (MF_MT_AUDIO_SAMPLES_PER_SECOND, sound.rate ());
			t->SetUINT32 (MF_MT_AUDIO_NUM_CHANNELS, 2);
			t->SetUINT32 (MF_MT_AUDIO_AVG_BYTES_PER_SECOND, t == aac.p ? kbps * 125 : sound.rate () * 4);
		}
		pcm->SetUINT32 (MF_MT_AUDIO_BLOCK_ALIGNMENT, 4);
		ok = SUCCEEDED (w->AddStream (aac.p, &audio)) && SUCCEEDED (w->SetInputMediaType (audio, pcm.p, 0)) && SUCCEEDED (w->BeginWriting ());
		while (ok && !sound.over ()) {
			ok = sound.write (w.p, audio);
		}
		ok = ok && SUCCEEDED (w->Finalize ());
	}
	if (!ok) {
		DeleteFileW (wide (to).c_str ());
	}
	return ok;
}
