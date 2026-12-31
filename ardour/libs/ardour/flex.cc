/*
 * OpenLogic - Flex Time and Flex Pitch
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstring>
#include <list>
#include <locale>
#include <map>
#include <set>
#include <sstream>

#include <rubberband/RubberBandStretcher.h>

#include "pbd/mutex.h"
#include "pbd/pthread_utils.h"

#include "ardour/audioregion.h"
#include "ardour/audiosource.h"
#include "ardour/flex.h"

using namespace ARDOUR;

/* ---- state ---- */

float
FlexState::Note::sung () const
{
	return (pitch - rintf (pitch)) * 100;
}

samplepos_t
FlexState::Note::end_before (samplepos_t next_from, samplepos_t next_at) const
{
	return next_from <= until ? next_at : at + llrint ((until - from) * (double) (next_at - at) / (next_from - from));
}

bool
FlexState::Note::loose_end (samplepos_t next_from, samplepos_t next_at) const
{
	return llabs (end - end_before (next_from, next_at)) < 4;
}

bool
FlexState::Note::same_sound () const
{
	return key == (int) rintf (pitch) && fabsf (fine - sung ()) < .5f && fabsf (in) < .5f && fabsf (out) < .5f && fabsf (vibrato - 100) < .5f && fabsf (gain) < .05f && fabsf (formant) < .5f;
}

/* mode automatic lo hi fill decay slice track shift grain cross complex percussive loop offset keep enabled [extra [transpose]] | from to ; ... | from until at end pitch key fine in out vibrato gain formant correct [glide x 3] ; ... */

std::string
FlexState::to_string () const
{
	if (mode == Off && marks.empty () && notes.empty () && enabled && !extra && !transpose) {
		return "";
	}
	std::ostringstream o;
	o.imbue (std::locale::classic ());
	o << (int) mode << ' ' << automatic << ' ' << lo << ' ' << hi << ' ' << fill << ' ' << decay << ' ' << slice << ' ' << formant_track << ' ' << formant_shift << ' ' << grain << ' ' << cross << ' ' << complex << ' '
	  << percussive << ' ' << loop << ' ' << offset << ' ' << keep_unvoiced << ' ' << enabled;
	if (extra || transpose) {
		o << ' ' << extra;
	}
	if (transpose) {
		o << ' ' << transpose;
	}
	o << '|';
	for (Mark const& m : marks) {
		o << m.from << ' ' << m.to << ';';
	}
	o << '|';
	for (Note const& n : notes) {
		o << n.from << ' ' << n.until << ' ' << n.at << ' ' << n.end << ' ' << n.pitch << ' ' << n.key << ' ' << n.fine << ' ' << n.in << ' ' << n.out << ' '
		  << n.vibrato << ' ' << n.gain << ' ' << n.formant << ' ' << n.correct;
		if (n.glide[2]) {
			o << ' ' << n.glide[0] << ' ' << n.glide[1] << ' ' << n.glide[2];
		}
		o << ';';
	}
	return o.str ();
}

FlexState
FlexState::parse (std::string const& s)
{
	FlexState                f;
	std::vector<std::string> part (3);
	size_t                   k = 0;
	for (char c : s) {
		if (c == '|') {
			if (++k == part.size ()) {
				break;
			}
		} else {
			part[k] += c;
		}
	}
	int                mode = 0;
	std::istringstream i (part[0]);
	i.imbue (std::locale::classic ());
	if (!(i >> mode >> f.automatic >> f.lo >> f.hi >> f.fill >> f.decay >> f.slice >> f.formant_track >> f.formant_shift) || mode < Off || mode > Tempophone || f.hi < f.lo) {
		return FlexState ();
	}
	if (!(i >> f.grain >> f.cross >> f.complex)) {
		/* from before they could be chosen */
		f.grain   = 60;
		f.cross   = 100;
		f.complex = false;
	}
	if (!(i >> f.percussive >> f.loop >> f.offset >> f.keep_unvoiced >> f.enabled)) {
		f.percussive = f.keep_unvoiced = false;
		f.loop    = 50;
		f.offset  = 0;
		f.enabled = true;
	}
	if (!(i >> f.extra)) {
		f.extra = 0;
	} else if (!(i >> f.transpose)) {
		f.transpose = 0;
	}
	if (f.end () <= f.lo) {
		f.extra = 0;
	}
	f.transpose = std::max (-3600.f, std::min (3600.f, f.transpose));
	f.loop   = std::max (1.f, std::min (100.f, f.loop));
	f.offset = std::max (0.f, std::min (100.f, f.offset));
	f.grain = std::max (.1f, std::min (500.f, f.grain));
	f.cross = std::max (0.f, std::min (100.f, f.cross));
	f.mode  = (Mode) mode;

	std::string        one;
	std::istringstream m (part[1]);
	while (std::getline (m, one, ';')) {
		std::istringstream e (one);
		e.imbue (std::locale::classic ());
		Mark k;
		if (e >> k.from >> k.to) {
			f.marks.push_back (k);
		}
	}
	std::istringstream n (part[2]);
	while (std::getline (n, one, ';')) {
		std::istringstream e (one);
		e.imbue (std::locale::classic ());
		Note k;
		if ((e >> k.from >> k.until >> k.at >> k.end >> k.pitch >> k.key >> k.fine >> k.in >> k.out >> k.vibrato >> k.gain >> k.formant >> k.correct) && k.until > k.from && k.end > k.at) {
			if (!(e >> k.glide[0] >> k.glide[1] >> k.glide[2])) {
				k.glide[0] = k.glide[1] = k.glide[2] = 0;
			}
			f.notes.push_back (k);
		}
	}
	return f;
}

void
FlexState::stretch (double ratio)
{
	auto at = [&] (samplepos_t p) { return lo + (samplepos_t) llrint ((p - lo) * ratio); };
	const samplepos_t e = at (end ());
	for (Mark& m : marks) {
		m.to = at (m.to);
	}
	for (Note& n : notes) {
		n.at  = at (n.at);
		n.end = at (n.end);
	}
	extra = e - hi;
}

/** the time without what was done to the notes */
std::vector<FlexState::Mark>
FlexState::rest () const
{
	FlexState f = *this;
	f.notes.clear ();
	f.enabled = true;
	if (f.mode == Off) {
		f.mode = Polyphonic;
	}
	return f.map ();
}

samplepos_t
FlexState::rest_of (samplepos_t from) const
{
	if ((!extra && marks.empty ()) || hi <= lo || from <= lo) {
		return from;
	}
	return (samplepos_t) llrint (heard_of (rest (), from));
}

std::vector<FlexState::Note>
FlexState::rested (std::vector<Note> all) const
{
	if (extra || !marks.empty ()) {
		const std::vector<Mark> m = rest ();
		for (Note& n : all) {
			n.at  = (samplepos_t) llrint (heard_of (m, n.from));
			n.end = (samplepos_t) llrint (heard_of (m, n.until));
		}
	}
	return all;
}

std::vector<FlexState::Mark>
FlexState::map () const
{
	std::vector<Mark> m;
	if (mode == Off || !enabled || hi <= lo) {
		return m;
	}
	m.push_back ({ lo, lo });
	auto add = [&] (samplepos_t from, samplepos_t to) {
		/* always forward, or there would be nothing to stretch */
		if (from > m.back ().from && to > m.back ().to && from < hi && to < end ()) {
			m.push_back ({ from, to });
		}
	};
	if (time ()) {
		for (Mark const& k : marks) {
			add (k.from, k.to);
		}
	} else {
		for (Note const& n : notes) {
			add (n.from, n.at);
			add (n.until, n.end);
		}
	}
	m.push_back ({ hi, end () });
	if (!time () && !marks.empty ()) {
		std::vector<Mark> both;
		const samplecnt_t least = 8;
		size_t            k     = 0;
		for (Mark const& q : m) {
			for (; k < marks.size () && marks[k].from < q.from; ++k) {
				Mark const& x = marks[k];
				if (!both.empty () && x.from - both.back ().from >= least && x.to - both.back ().to >= least && q.from - x.from >= least && q.to - x.to >= least) {
					both.push_back (x);
				}
			}
			both.push_back (q);
		}
		return both;
	}
	return m;
}

template<double (*A) (FlexState::Mark const&), double (*B) (FlexState::Mark const&)>
static double
through (std::vector<FlexState::Mark> const& m, double x)
{
	if (m.size () < 2 || x <= A (m.front ())) {
		return x;
	}
	if (x >= A (m.back ())) {
		return B (m.back ()) + (x - A (m.back ()));
	}
	auto         i = std::upper_bound (m.begin (), m.end (), x, [] (double v, FlexState::Mark const& k) { return v < A (k); });
	auto const & q = *i, &p = *(i - 1);
	return B (p) + (x - A (p)) * (B (q) - B (p)) / (A (q) - A (p));
}

static double mark_from (FlexState::Mark const& m) { return m.from; }
static double mark_to (FlexState::Mark const& m) { return m.to; }

double
FlexState::source_of (std::vector<Mark> const& m, double heard)
{
	return through<mark_to, mark_from> (m, heard);
}

double
FlexState::heard_of (std::vector<Mark> const& m, double source)
{
	return through<mark_from, mark_to> (m, source);
}

typedef std::vector<std::pair<samplepos_t, samplepos_t> > Spans;

/** the parts that do not sound as in the file, where they are heard */
static Spans
changed (FlexState const& s, std::vector<FlexState::Mark> const& map, samplecnt_t apart)
{
	Spans all;
	if (s.mode == FlexState::Off || map.size () < 2) {
		return all;
	}
	const bool whole = fabsf (s.transpose) > .5f || (s.mode == FlexState::Slicing && s.slice < 99.5f) || ((s.mode == FlexState::Pitch || s.mode == FlexState::Monophonic) && fabsf (s.formant_shift) > .5f);
	if (whole) {
		all.push_back ({ s.lo, s.end () });
		return all;
	}
	for (size_t i = 1; i < map.size (); ++i) {
		if (map[i - 1].from != map[i - 1].to || map[i].from != map[i].to) {
			all.push_back ({ map[i - 1].to, map[i].to });
		}
	}
	if (s.mode == FlexState::Pitch) {
		for (size_t i = 0; i < s.notes.size (); ++i) {
			FlexState::Note const& n    = s.notes[i];
			const bool             same = n.same_sound ();
			if (n.glide[2] && i + 1 < s.notes.size () && (!same || !s.notes[i + 1].same_sound ())) {
				all.push_back ({ n.at, s.notes[i + 1].end }); /* what is done to one is heard on the way */
			} else if (!same) {
				all.push_back ({ n.at, n.end });
			}
		}
	} else {
		/* of what was done to the notes, their gain is heard in any mode, as in Logic */
		for (FlexState::Note const& n : s.notes) {
			if (fabsf (n.gain) >= .05f) {
				const samplepos_t a = std::max (s.lo, (samplepos_t) llrint (FlexState::heard_of (map, n.from))), b = std::min (s.end (), (samplepos_t) llrint (FlexState::heard_of (map, n.until)));
				if (b > a) {
					all.push_back ({ a, b });
				}
			}
		}
	}
	std::sort (all.begin (), all.end ());
	Spans joined;
	for (auto const& a : all) {
		if (!joined.empty () && a.first - joined.back ().second < apart) {
			joined.back ().second = std::max (joined.back ().second, a.second);
		} else {
			joined.push_back (a);
		}
	}
	return joined;
}

bool
FlexState::neutral () const
{
	return changed (*this, map (), 1).empty ();
}

/* ---- sound ---- */

void
FlexSound::lay (Sample* buf, samplepos_t start, samplecnt_t cnt, uint32_t channel) const
{
	for (auto const& p : pieces) {
		const samplepos_t a = std::max (start, p->at), b = std::min (start + cnt, p->at + p->length);
		if (a < b && !p->audio.empty ()) {
			std::vector<Sample> const& c = p->audio[channel % p->audio.size ()];
			memcpy (buf + (a - start), &c[a - p->at], (b - a) * sizeof (Sample));
		}
	}
}

typedef std::vector<std::vector<Sample> > Audio;

static samplecnt_t
length_of (Flex::Sources const& s)
{
	return s.empty () ? 0 : s.front ()->length ().samples ();
}

/** always gives @p cnt samples, with silence out of the file */
static std::vector<Sample>
read_source (std::shared_ptr<AudioSource> s, samplepos_t start, samplecnt_t cnt)
{
	std::vector<Sample> v (std::max<samplecnt_t> (0, cnt), 0.f);
	const samplepos_t   a = std::max<samplepos_t> (0, start), b = std::min<samplepos_t> (start + cnt, s->length ().samples ());
	/* in blocks: while one is read, nothing else can read that file */
	for (samplepos_t p = a; p < b;) {
		const samplecnt_t n = std::min<samplecnt_t> (32768, b - p);
		if (s->read (&v[p - start], p, n) != n) {
			break;
		}
		p += n;
	}
	return v;
}

static void
with_rubberband (Audio const& in, samplecnt_t n, std::vector<std::pair<samplepos_t, samplepos_t> > const& points, samplecnt_t out_n, double rate, bool fine, Audio& out, double pitch = 1)
{
	using RubberBand::RubberBandStretcher;
	out.assign (in.size (), std::vector<Sample> ());
	int                 options = RubberBandStretcher::OptionProcessOffline | RubberBandStretcher::OptionThreadingNever | RubberBandStretcher::OptionChannelsTogether
	                  | RubberBandStretcher::OptionTransientsMixed;
#ifdef HAVE_RUBBERBAND_3_0_0
	if (fine) {
		options |= RubberBandStretcher::OptionEngineFiner;
	}
#endif
	RubberBandStretcher r ((size_t) rint (rate), in.size (), options, (double) out_n / n, pitch);
	std::map<size_t, size_t> keys;
	for (auto const& p : points) {
		if (p.first > 0 && p.first < n && p.second > 0 && p.second < out_n) {
			keys[p.first] = p.second;
		}
	}
	const samplecnt_t block = 4096;
	r.setExpectedInputDuration (n);
	r.setMaxProcessSize (block);
	if (!keys.empty ()) {
		r.setKeyFrameMap (keys);
	}
	std::vector<float const*> ptr (in.size ());
	auto                      feed = [&] (samplepos_t at) {
		for (size_t c = 0; c < in.size (); ++c) {
			ptr[c] = &in[c][at];
		}
	};
	auto take = [&] () {
		int got;
		while ((got = r.available ()) > 0) {
			const size_t        had = out[0].size ();
			std::vector<float*> to (out.size ());
			for (size_t c = 0; c < out.size (); ++c) {
				out[c].resize (had + got);
				to[c] = &out[c][had];
			}
			const size_t real = r.retrieve (&to[0], got);
			for (auto& c : out) {
				c.resize (had + real);
			}
			if (!real) {
				break;
			}
		}
	};
	for (samplepos_t p = 0; p < n; p += block) {
		feed (p);
		r.study (&ptr[0], std::min (block, n - p), p + block >= n);
	}
	for (samplepos_t p = 0; p < n; p += block) {
		feed (p);
		r.process (&ptr[0], std::min (block, n - p), p + block >= n);
		take ();
	}
	take ();
	for (auto& c : out) {
		c.resize (out_n, 0.f);
	}
}

/** the way from a note to the next one is known */
static bool
glides (FlexState const& s, size_t k, double rate)
{
	if (k + 1 >= s.notes.size ()) {
		return false;
	}
	FlexState::Note const& n = s.notes[k];
	return n.glide[2] > n.glide[0] && n.glide[1] >= n.glide[0] && n.glide[1] <= n.glide[2] && llabs (s.notes[k + 1].from - n.until) < rate * .025 && llabs (n.from + n.glide[1] - n.until) < rate * .05;
}

FlexDSP::Vibrato
FlexAnalysis::vibrato (FlexState const& s, size_t i) const
{
	if (i >= s.notes.size ()) {
		return FlexDSP::Vibrato ();
	}
	const bool in = i && glides (s, i - 1, track.rate), out = glides (s, i, track.rate);
	auto joined = [&] (size_t k) { return k + 1 < s.notes.size () && s.notes[k + 1].from - s.notes[k].until < track.rate * .025; };
	FlexState::Note const& n = s.notes[i];
	if (fabsf (n.vibrato - 100) < .5f && !in && !out) {
		return FlexDSP::Vibrato ();
	}
	return FlexDSP::Vibrato (track, n.from - from, n.until - from, n.pitch, i && !in && joined (i - 1), !out && joined (i));
}

float
FlexAnalysis::semitones (FlexState const& s, size_t k, FlexDSP::Vibrato const& wave, double at) const
{
	FlexState::Note const& n = s.notes[k];
	const float            u = (float) std::max (0., std::min (1., (at - n.from) / (n.until - n.from)));
	auto                   own = [] (FlexState::Note const& x) { return x.key + x.fine / 100 - x.pitch; };
	float                  semis = own (n) + n.in / 100 * std::max (0.f, 1 - 2 * u) + n.out / 100 * std::max (0.f, 2 * u - 1);
	float                  more = n.vibrato / 100 - 1, centre = 0, keep = 1;
	/* On the way to another note, what is changed goes from the one to the other, and so does
	 * the centre of the vibrato. In the middle it is left as it was sung. Measured in Logic:
	 * 3 cents out of its sound, and 10 on the way */
	auto way = [&] (FlexState::Note const& a, FlexState::Note const& other, bool next) {
		const double t = at - a.from, half = t < a.glide[1] ? (t - a.glide[0]) / std::max (1, a.glide[1] - a.glide[0]) : 1 + (t - a.glide[1]) / std::max (1, a.glide[2] - a.glide[1]);
		if (next ? half <= 0 : half >= 2) {
			return;
		}
		const double x = std::max (0., std::min (1., half / 2));
		float        w = (float) (.5 - .5 * cos (M_PI * x));
		w              = next ? w : 1 - w;
		semis += w * (own (other) - own (n));
		centre += w * (other.pitch - n.pitch);
		more += w * (other.vibrato - n.vibrato) / 100;
		keep *= (float) (1 - sin (M_PI * x));
	};
	if (glides (s, k, track.rate)) {
		way (n, s.notes[k + 1], true);
	}
	if (k && glides (s, k - 1, track.rate)) {
		way (s.notes[k - 1], s.notes[k - 1], false);
	}
	return semis + more * keep * (wave.at (at - from) - centre);
}

/** the semitones, the gain and the formants that the notes ask for at a sample of the file */
class NoteShape
{
public:
	NoteShape (FlexState const& s, FlexAnalysis const& a)
		: _s (s)
		, _a (a)
	{
		for (size_t i = 0; i < s.notes.size (); ++i) {
			_waves.push_back (a.vibrato (s, i));
		}
	}

	FlexDSP::Shape operator() (double at) const
	{
		/* the average around, so that nothing jumps */
		const double w = _a.track.rate * .006;
		float        semis = 0, db = 0, cents = 0;
		for (int i = -2; i <= 2; ++i) {
			float d, g, f;
			ask (at + i * w, d, g, f);
			semis += d / 5;
			db += g / 5;
			cents += f / 5;
		}
		semis += _s.transpose / 100;
		FlexDSP::Shape r;
		r.ratio   = powf (2, semis / 12);
		r.gain    = powf (10, db / 20);
		r.formant = powf (2, (cents + _s.formant_shift) / 1200 + _s.formant_track * semis / 12);
		return r;
	}

private:
	void ask (double at, float& semis, float& db, float& cents) const
	{
		semis = db = cents = 0;
		auto i = std::upper_bound (_s.notes.begin (), _s.notes.end (), at, [] (double v, FlexState::Note const& n) { return v < n.from; });
		if (i == _s.notes.begin ()) {
			return;
		}
		--i;
		FlexState::Note const& n = *i;
		if (at >= n.until) {
			return;
		}
		const size_t k = i - _s.notes.begin ();
		one (k, at, semis, db, cents);
		/* two that were sung in one breath: from one to the other as slowly as a voice does */
		const double reach = _a.track.rate * .03;
		size_t       other = k;
		double       edge  = 0;
		if (k + 1 < _s.notes.size () && n.until - at < reach && !glides (_s, k, _a.track.rate) && tied (n, _s.notes[k + 1])) {
			other = k + 1;
			edge  = n.until;
		} else if (k > 0 && at - n.from < reach && !glides (_s, k - 1, _a.track.rate) && tied (_s.notes[k - 1], n)) {
			other = k - 1;
			edge  = n.from;
		}
		if (other != k) {
			float s2, g2, f2;
			one (other, at, s2, g2, f2);
			const float w = (float) (.5 * (.5 + .5 * cos (M_PI * std::min (1., fabs (at - edge) / reach))));
			semis += (s2 - semis) * w;
			db += (g2 - db) * w;
			cents += (f2 - cents) * w;
		}
	}

	bool tied (FlexState::Note const& a, FlexState::Note const& b) const
	{
		return b.from - a.until < _a.track.rate * .02 && _a.track.at (a.until - _a.from - _a.track.rate * .01) > 0 && _a.track.at (b.from - _a.from + _a.track.rate * .01) > 0;
	}

	void one (size_t k, double at, float& semis, float& db, float& cents) const
	{
		FlexState::Note const& n = _s.notes[k];
		semis = _a.semitones (_s, k, _waves[k], at);
		db    = n.gain;
		cents = n.formant;
	}

	FlexState const&              _s;
	FlexAnalysis const&           _a;
	std::vector<FlexDSP::Vibrato> _waves;
};

/** Percussive: what is around the transients keeps its speed, and the rest of
 * the stretch makes up for it */
static std::vector<FlexState::Mark>
with_attacks (std::vector<FlexState::Mark> const& map, std::vector<samplepos_t> const& transients, double rate)
{
	std::vector<FlexState::Mark> m;
	const samplecnt_t            before = (samplecnt_t) (rate * .005), after = (samplecnt_t) (rate * .03);
	for (size_t i = 0; i < map.size (); ++i) {
		if (i) {
			FlexState::Mark const& p = map[i - 1];
			FlexState::Mark const& q = map[i];
			if (q.from - p.from != q.to - p.to) {
				for (samplepos_t t : transients) {
					/* all of it has to fit, with something at the sides that can be stretched */
					const samplepos_t a = std::max (p.from, t - before), b = t + after;
					if (t < p.from || b + after >= q.from) {
						continue;
					}
					const samplepos_t to = a == p.from ? p.to : (samplepos_t) rint (FlexState::heard_of (map, t)) - (t - a);
					FlexState::Mark const& last = m.back ();
					if (a < last.from || (a > last.from && to <= last.to) || to + (b - a) + before >= q.to) {
						continue;
					}
					if (a > last.from) {
						m.push_back ({ a, to });
					}
					m.push_back ({ b, to + (b - a) });
				}
			}
		}
		m.push_back (map[i]);
	}
	return m;
}

/** the marks of the periods in a part of the file, from its beginning */
static FlexDSP::Epochs
part_of (FlexAnalysis const& a, samplepos_t from, samplecnt_t n, double rate)
{
	FlexDSP::Epochs     e;
	const samplecnt_t   still = std::max<samplecnt_t> (8, (samplecnt_t) (rate * .005));
	auto const&         at    = a.epochs.at;
	size_t              i     = std::upper_bound (at.begin (), at.end (), (int64_t) (from - a.from)) - at.begin ();
	samplepos_t         next  = i < at.size () ? at[i] + a.from - from : n;
	for (samplepos_t p = 0; p < std::min<samplepos_t> (next, n); p += still) {
		e.at.push_back (p);
		e.voiced.push_back (0);
	}
	for (; i < at.size () && at[i] + a.from - from < n; ++i) {
		const samplepos_t p = at[i] + a.from - from;
		if (e.at.empty () || p > e.at.back ()) {
			e.at.push_back (p);
			e.voiced.push_back (a.epochs.voiced[i]);
		}
	}
	while (e.at.empty () || e.at.back () + still < n) {
		e.at.push_back (e.at.empty () ? 0 : e.at.back () + still);
		e.voiced.push_back (0);
	}
	return e;
}

std::shared_ptr<FlexSound const>
Flex::make (Sources const& src, FlexState const& s, std::string const& text, std::shared_ptr<FlexSound const> before)
{
	std::shared_ptr<FlexSound> sound (new FlexSound);
	sound->state = text;
	const samplecnt_t len = length_of (src);
	if (len <= 0) {
		return sound;
	}
	const double                       rate   = src.front ()->sample_rate ();
	const samplecnt_t                  margin = (samplecnt_t) (rate * .25), fade = (samplecnt_t) (rate * .01);
	std::vector<FlexState::Mark>       map    = s.map ();
	const bool                         voice  = s.mode == FlexState::Pitch || s.mode == FlexState::Monophonic;

	const Spans spans = changed (s, map, (samplecnt_t) (rate * .6));
	/* a stretched region ends where its sound does, before or after the end of the file */
	const samplepos_t limit = s.extra ? s.end () : len;
	if (s.mode == FlexState::Monophonic && s.percussive && !spans.empty ()) {
		map = with_attacks (map, analyse (src, s.lo, s.hi)->transients, rate);
	}

	for (auto const& span : spans) {
		const samplepos_t A = std::max<samplepos_t> (0, span.first - margin), B = std::min<samplepos_t> (limit, span.second + margin);
		const samplecnt_t out_n = B - A;
		if (out_n <= 0) {
			continue;
		}

		/* the same piece as before, if nothing of it has changed */
		FlexState own = s;
		own.automatic = false;
		own.marks.clear ();
		own.notes.clear ();
		for (FlexState::Mark const& m : map) {
			if (m.to >= A && m.to <= B) {
				own.marks.push_back (m);
			}
		}
		for (FlexState::Note const& n : s.notes) {
			if (s.time () ? fabsf (n.gain) >= .05f : n.at < B && n.end > A) {
				own.notes.push_back (n);
			}
		}
		std::ostringstream key;
		key << A << ' ' << B << ' ' << own.to_string ();
		if (before) {
			auto i = std::find_if (before->pieces.begin (), before->pieces.end (), [&] (std::shared_ptr<FlexSound::Piece const> const& p) { return p->key == key.str (); });
			if (i != before->pieces.end ()) {
				sound->pieces.push_back (*i);
				continue;
			}
		}

		std::shared_ptr<FlexSound::Piece> piece (new FlexSound::Piece);
		piece->key    = key.str ();
		piece->at     = A;
		piece->length = out_n;

		const double      first = FlexState::source_of (map, A), end = FlexState::source_of (map, B);
		const samplecnt_t pad   = s.mode == FlexState::Polyphonic ? 0 : (samplecnt_t) (rate * .1);
		const samplepos_t from  = (samplepos_t) floor (first) - pad;
		const samplecnt_t n     = std::max<samplecnt_t> (1, (samplepos_t) ceil (end) + pad - from);
		Audio             in;
		for (auto const& c : src) {
			in.push_back (read_source (c, from, n));
		}
		auto warp = [&] (double o) { return FlexState::source_of (map, A + o) - from; };

		Audio& out = piece->audio;
		if (voice) {
			std::shared_ptr<FlexAnalysis const> a = analyse (src, s.lo, s.hi);
			std::vector<float const*>           ptr;
			for (auto const& c : in) {
				ptr.push_back (&c[0]);
			}
			std::function<FlexDSP::Shape (double)> shape;
			if (s.mode == FlexState::Pitch) {
				NoteShape notes (s, *a);
				shape = [notes, from] (double at) { return notes (at + from); };
			} else {
				FlexDSP::Shape same;
				same.ratio   = powf (2, s.transpose / 1200);
				same.formant = powf (2, s.formant_shift / 1200);
				shape        = [same] (double) { return same; };
			}
			const FlexDSP::Epochs marks = part_of (*a, from, n, rate);
			if (s.mode == FlexState::Pitch && s.keep_unvoiced) {
				const std::function<FlexDSP::Shape (double)> all = shape;
				shape = [all, &marks] (double at) {
					FlexDSP::Shape r = all (at);
					const size_t   i = std::lower_bound (marks.at.begin (), marks.at.end (), (int64_t) at) - marks.at.begin ();
					if (i < marks.voiced.size () && !marks.voiced[i]) {
						r.formant = 1;
					}
					return r;
				};
			}
			FlexDSP::psola (ptr, n, marks, warp, shape, out_n, out);
		} else if (s.mode == FlexState::Polyphonic) {
			std::vector<std::pair<samplepos_t, samplepos_t> > points;
			for (FlexState::Mark const& m : map) {
				points.push_back ({ m.from - from, m.to - A });
			}
			with_rubberband (in, n, points, out_n, rate, s.complex, out, pow (2, s.transpose / 1200));
		} else {
			if (fabsf (s.transpose) > .5f) {
				/* these play the file as it is, piece by piece: it is transposed before */
				Audio moved;
				with_rubberband (in, n, {}, n, rate, true, moved, pow (2, s.transpose / 1200));
				in.swap (moved);
			}
			out.assign (in.size (), std::vector<Sample> (out_n, 0.f));
			if (s.mode == FlexState::Speed) {
				for (samplepos_t o = 0; o < out_n; ++o) {
					const double t = warp (o);
					for (size_t c = 0; c < in.size (); ++c) {
						out[c][o] = FlexDSP::between (&in[c][0], n, t);
					}
				}
			} else if (s.mode == FlexState::Tempophone) {
				/* the machine: heads of a fixed length that take the tape where it is */
				const samplecnt_t half = std::max<samplecnt_t> (8, (samplecnt_t) (rate * s.grain / 2000));
				const samplecnt_t melt = (samplecnt_t) (half * s.cross / 100), hop = 2 * half - melt;
				for (samplepos_t g = 0; g <= out_n + half; g += hop) {
					const samplepos_t t = llrint (warp (g));
					for (samplepos_t d = -half; d < half; ++d) {
						const samplepos_t o = g + d, i = t + d;
						if (o >= 0 && o < out_n && i >= 0 && i < n) {
							/* what one loses the next one gains */
							const samplepos_t e = half - (d < 0 ? -d : d);
							const float       w = e >= melt ? 1.f : (float) (.5 - .5 * cos (M_PI * e / melt));
							for (size_t c = 0; c < in.size (); ++c) {
								out[c][o] += w * in[c][i];
							}
						}
					}
				}
			} else {
				/* Slicing and Rhythmic: every part at its speed, from one transient to the
				 * next, and what is missing is made with its end */
				std::vector<FlexState::Mark> cuts, all;
				cuts.push_back ({ from + pad, A });
				for (samplepos_t t : analyse (src, s.lo, s.hi)->transients) {
					all.push_back ({ t, (samplepos_t) rint (FlexState::heard_of (map, t)) });
				}
				const samplecnt_t close = (samplecnt_t) (rate * .03);
				for (FlexState::Mark const& m : map) {
					/* a marker is worth more than the transient that is next to it */
					all.erase (std::remove_if (all.begin (), all.end (), [&] (FlexState::Mark const& t) { return std::abs (t.from - m.from) < close; }), all.end ());
				}
				all.insert (all.end (), map.begin (), map.end ());
				std::sort (all.begin (), all.end (), [] (FlexState::Mark const& x, FlexState::Mark const& y) { return x.from < y.from; });
				for (FlexState::Mark const& m : all) {
					if (m.to > cuts.back ().to && m.from > cuts.back ().from && m.to < B) {
						cuts.push_back (m);
					}
				}
				cuts.push_back ({ (samplepos_t) rint (end), B });
				if (s.mode == FlexState::Rhythmic) {
					std::vector<float const*>                 ptr;
					std::vector<std::pair<int64_t, int64_t> > at;
					for (auto const& c : in) {
						ptr.push_back (&c[0]);
					}
					for (FlexState::Mark const& m : cuts) {
						at.push_back ({ m.from - from, m.to - A });
					}
					FlexDSP::loop_slices (ptr, n, at, rate, s.loop, s.decay, (int64_t) (rate * s.offset / 1000), out_n, out);
					cuts.clear ();
				}
				const samplecnt_t soft = std::max<samplecnt_t> (1, (samplecnt_t) (rate * .003));
				for (size_t k = 1; k < cuts.size (); ++k) {
					const samplecnt_t room = cuts[k].to - cuts[k - 1].to, own_n = cuts[k].from - cuts[k - 1].from;
					const samplecnt_t play = std::max<samplecnt_t> (1, (samplecnt_t) (own_n * std::min (100.f, std::max (1.f, s.slice)) / 100));
					const samplecnt_t tail = std::max<samplecnt_t> (1, std::min<samplecnt_t> (play, (samplecnt_t) (rate * .06)));
					const bool        cut  = room != own_n || play < own_n;
					for (samplepos_t o = 0; o < room; ++o) {
						samplepos_t i = o;
						float       g = 1;
						if (o >= play) {
							if (!s.fill) {
								break;
							}
							/* there and back over the end of the slice */
							const samplecnt_t over = o - play, turn = over % (2 * tail);
							i = play - 1 - (turn < tail ? turn : 2 * tail - 1 - turn);
							g = s.decay > 0 ? (float) exp (-6.9 * over / (std::max (.01f, s.decay) * rate)) : 1.f;
						} else if (!s.fill && play - o < soft) {
							g = (float) (play - o) / soft;
						}
						if (cut && room - o < soft) {
							g *= (float) (room - o) / soft;
						}
						const samplepos_t q = cuts[k - 1].from - from + i, to = cuts[k - 1].to - A + o;
						if (q >= 0 && q < n && to >= 0 && to < out_n) {
							for (size_t c = 0; c < in.size (); ++c) {
								out[c][to] = g * in[c][q];
							}
						}
					}
				}
			}
		}

		if (s.time ()) {
			const samplecnt_t soft = std::max<samplecnt_t> (1, (samplecnt_t) (rate * .006));
			for (FlexState::Note const& k : s.notes) {
				if (fabsf (k.gain) < .05f) {
					continue;
				}
				const samplepos_t a = llrint (FlexState::heard_of (map, k.from)) - A, b = llrint (FlexState::heard_of (map, k.until)) - A;
				const float       more = powf (10, k.gain / 20) - 1;
				for (samplepos_t o = std::max<samplepos_t> (0, a); o < std::min<samplepos_t> (out_n, b); ++o) {
					const float w = std::min (1.f, (float) std::min (o - a + 1, b - o) / soft);
					for (auto& c : out) {
						c[o] *= 1 + more * w;
					}
				}
			}
		}

		/* the ends melt with the file, which is the same there */
		for (size_t c = 0; c < src.size () && c < out.size (); ++c) {
			const samplecnt_t f = std::min (fade, out_n / 2);
			if (A > 0) {
				const std::vector<Sample> o = read_source (src[c], A, f);
				for (samplecnt_t i = 0; i < f; ++i) {
					out[c][i] = o[i] + (out[c][i] - o[i]) * i / f;
				}
			}
			if (B < len && !s.extra) {
				const std::vector<Sample> o = read_source (src[c], B - f, f);
				for (samplecnt_t i = 0; i < f; ++i) {
					Sample& x = out[c][out_n - f + i];
					x += (o[i] - x) * (i + 1) / f;
				}
			}
		}
		sound->pieces.push_back (piece);
	}
	return sound;
}

/* ---- in the background ---- */

namespace {

struct Search {
	std::string                             key;
	std::vector<std::weak_ptr<AudioSource>> sources;
	samplepos_t                             from, until;
};

PBD::Mutex                                                                     queue_lock;  ///< of all this
PBD::Cond                                                                      something;
PBD::Mutex                                                                     work_lock;   ///< while something is made
std::list<std::weak_ptr<AudioRegion>>                                          to_make;
std::list<Search>                                                              to_find;
std::list<std::pair<std::string, std::shared_ptr<FlexAnalysis const>>>         found;       ///< the last ones used, first
std::vector<std::pair<std::shared_ptr<AudioRegion>, std::shared_ptr<FlexSound const>>> made;
std::atomic<bool>                                                              ready (false), working (false);
bool                                                                           run = false;
PBD::Thread*                                                                   thread = 0;

std::string
key_of (Flex::Sources const& s, samplepos_t from, samplepos_t until)
{
	std::ostringstream o;
	for (auto const& i : s) {
		o << i->id ().to_s () << ' ' << i->length ().samples () << ' ';
	}
	o << from << ' ' << until;
	return o.str ();
}

/** with the lock */
std::shared_ptr<FlexAnalysis const>
known (std::string const& key)
{
	for (auto i = found.begin (); i != found.end (); ++i) {
		if (i->first == key) {
			found.splice (found.begin (), found, i);
			return found.front ().second;
		}
	}
	return std::shared_ptr<FlexAnalysis const> ();
}

} // namespace

std::shared_ptr<FlexAnalysis const>
Flex::analyse (Sources const& s, samplepos_t from, samplepos_t until)
{
	const std::string key = key_of (s, from, until);
	{
		PBD::Mutex::Lock lm (queue_lock);
		if (std::shared_ptr<FlexAnalysis const> a = known (key)) {
			return a;
		}
	}
	std::shared_ptr<FlexAnalysis> a (new FlexAnalysis);
	a->from             = from;
	a->until            = until;
	const samplecnt_t n = until - from;
	if (n > 0 && !s.empty ()) {
		const double       rate = s.front ()->sample_rate ();
		std::vector<float> x (n, 0.f);
		for (auto const& c : s) {
			const std::vector<Sample> v = read_source (c, from, n);
			for (samplecnt_t i = 0; i < n; ++i) {
				x[i] += v[i] / s.size ();
			}
		}
		a->track  = FlexDSP::follow (&x[0], n, rate);
		a->epochs = FlexDSP::epochs (&x[0], n, a->track);
		for (FlexDSP::Found const& f : FlexDSP::notes (a->track, n)) {
			FlexState::Note k;
			k.from = k.at = from + f.from;
			k.until = k.end = from + f.to;
			k.pitch         = f.pitch;
			k.key           = std::max (0, std::min (127, (int) rintf (f.pitch)));
			k.fine          = k.sung ();
			a->notes.push_back (k);
		}
		for (int64_t t : FlexDSP::onsets (&x[0], n, rate)) {
			a->transients.push_back (from + t);
		}
		/* what kind of sound it is */
		float top = -120;
		for (float l : a->track.level) {
			top = std::max (top, l);
		}
		int loud = 0, sung = 0;
		for (size_t i = 0; i < a->track.level.size (); ++i) {
			if (a->track.level[i] > top - 35) {
				++loud;
				sung += a->track.pitch[i] > 0;
			}
		}
		/* Logic takes Polyphonic for a voice too, and never Monophonic by itself */
		if (loud && sung > .55 * loud) {
			a->best = FlexState::Polyphonic;
		} else if (a->transients.size () > 1.2 * n / rate) {
			a->best = FlexState::Slicing;
		}
	}
	PBD::Mutex::Lock lm (queue_lock);
	if (!known (key)) {
		found.push_front ({ key, a });
		if (found.size () > 512) {
			found.pop_back ();
		}
	}
	return a;
}

std::shared_ptr<FlexAnalysis const>
Flex::analysis (std::shared_ptr<AudioRegion const> r)
{
	std::shared_ptr<FlexState const> f = r->flex ();
	Search                           s;
	s.from  = f->hi > f->lo ? f->lo : r->start ().samples ();
	s.until = f->hi > f->lo ? f->hi : s.from + r->length_samples ();
	const Sources src = r->flex_sources ();
	s.key             = key_of (src, s.from, s.until);

	PBD::Mutex::Lock lm (queue_lock);
	if (std::shared_ptr<FlexAnalysis const> a = known (s.key)) {
		return a;
	}
	if (std::none_of (to_find.begin (), to_find.end (), [&] (Search const& o) { return o.key == s.key; })) {
		s.sources.assign (src.begin (), src.end ());
		to_find.push_back (s);
		if (!run) {
			run    = true;
			thread = PBD::Thread::create (&Flex::work, "Flex");
		}
		something.signal ();
	}
	return std::shared_ptr<FlexAnalysis const> ();
}

void
Flex::request (std::shared_ptr<AudioRegion> r)
{
	PBD::Mutex::Lock lm (queue_lock);
	for (auto const& w : to_make) {
		if (w.lock () == r) {
			return; /* the thread reads the state when its turn comes */
		}
	}
	to_make.push_back (r);
	if (!run) {
		run    = true;
		thread = PBD::Thread::create (&Flex::work, "Flex");
	}
	something.signal ();
}

void
Flex::work ()
{
	while (true) {
		std::shared_ptr<AudioRegion> region;
		Search                       search;
		{
			PBD::Mutex::Lock lm (queue_lock);
			working = false;
			while (run && to_make.empty () && to_find.empty ()) {
				something.wait (queue_lock);
			}
			if (!run) {
				return;
			}
			working = true;
			if (!to_make.empty ()) {
				region = to_make.front ().lock ();
				to_make.pop_front ();
			} else {
				search = to_find.front (); /* it leaves the list when it is known */
			}
		}
		PBD::Mutex::Lock wl (work_lock);
		if (region) {
			std::string                      text;
			std::shared_ptr<FlexSound const> before;
			std::shared_ptr<FlexState const> state = region->flex (text, before);
			std::shared_ptr<FlexSound const> sound = make (region->flex_sources (), *state, text, before);
			PBD::Mutex::Lock                 lm (queue_lock);
			made.push_back ({ region, sound });
			ready = true;
		} else if (!search.key.empty ()) {
			Sources s;
			for (auto const& w : search.sources) {
				if (std::shared_ptr<AudioSource> i = w.lock ()) {
					s.push_back (i);
				}
			}
			if (!s.empty () && s.size () == search.sources.size ()) {
				analyse (s, search.from, search.until);
			}
			PBD::Mutex::Lock lm (queue_lock);
			to_find.remove_if ([&] (Search const& o) { return o.key == search.key; });
			ready = true;
		}
		region.reset (); /* flush () waits until nothing of the project is in use */
	}
}

bool
Flex::deliver ()
{
	if (!ready.exchange (false)) {
		return false;
	}
	std::vector<std::pair<std::shared_ptr<AudioRegion>, std::shared_ptr<FlexSound const>>> all;
	{
		PBD::Mutex::Lock lm (queue_lock);
		all.swap (made);
	}
	/* if nobody else has the region any more, it goes away here and not in the thread */
	for (auto const& i : all) {
		i.first->set_flex_sound (i.second);
	}
	return true;
}

bool
Flex::busy ()
{
	return working;
}

void
Flex::flush ()
{
	{
		PBD::Mutex::Lock lm (queue_lock);
		to_make.clear ();
		to_find.clear ();
	}
	PBD::Mutex::Lock wl (work_lock); /* what it was doing is finished */
	PBD::Mutex::Lock lm (queue_lock);
	made.clear ();
	found.clear ();
	ready = false;
}

void
Flex::terminate ()
{
	{
		PBD::Mutex::Lock lm (queue_lock);
		if (!run) {
			return;
		}
		run = false;
		something.broadcast ();
	}
	thread->join ();
}

/* ---- to paint it ---- */

void
Flex::peaks (std::shared_ptr<AudioRegion const> r, std::vector<FlexState::Mark> const& map, uint32_t channel, double start, double per_pixel, int n, std::vector<PeakData>& out)
{
	out.assign (std::max (0, n), PeakData { 0, 0 });
	if (n <= 0 || channel >= r->n_channels () || per_pixel <= 0) {
		return;
	}
	std::shared_ptr<AudioSource> s   = r->audio_source (channel);
	const samplecnt_t            len = s->length ().samples ();
	const float                  g   = r->scale_amplitude ();

	/* where each pixel begins in the file */
	std::vector<double> at (n + 1);
	size_t              k = 0;
	for (int i = 0; i <= n; ++i) {
		const double heard = start + i * per_pixel;
		if (map.size () < 2 || heard <= map.front ().to) {
			at[i] = heard;
			continue;
		}
		if (heard >= map.back ().to) {
			at[i] = heard - map.back ().to + map.back ().from;
			continue;
		}
		while (k + 2 < map.size () && map[k + 1].to <= heard) {
			++k;
		}
		FlexState::Mark const &p = map[k], &q = map[k + 1];
		at[i] = p.from + (heard - p.to) * (q.from - p.from) / (q.to - p.to);
	}

	/* the file is read once: to open its peaks for each note is too slow while zooming */
	const samplepos_t from = std::max<samplepos_t> (0, (samplepos_t) floor (at.front ()));
	const samplepos_t end  = std::min<samplepos_t> (len, (samplepos_t) ceil (at.back ()) + 2);
	if (end <= from) {
		return;
	}
	const bool            samples = per_pixel < 16;
	const double          bin     = samples ? 1 : per_pixel / 2;
	std::vector<Sample>   v;
	std::vector<PeakData> fine;
	int64_t               bins;
	if (samples) {
		v    = read_source (s, from, end - from);
		bins = v.size ();
	} else {
		bins = (int64_t) floor ((end - from) / bin);
		if (bins < 1) {
			return;
		}
		fine.assign (bins, PeakData { 0, 0 });
		s->read_peaks (&fine[0], bins, from, std::max<samplecnt_t> (1, llrint (bins * bin)), bin);
	}
	for (int i = 0; i < n; ++i) {
		if (at[i + 1] <= 0 || at[i] >= len) {
			continue;
		}
		const double a = std::max (0., (at[i] - from) / bin), b = (at[i + 1] - from) / bin;
		if (samples && b - a < 2) {
			out[i].min = out[i].max = FlexDSP::between (&v[0], v.size (), a);
			continue;
		}
		const int64_t first = std::min<int64_t> (bins - 1, (int64_t) a), last = std::min<int64_t> (bins, std::max<int64_t> (first + 1, (int64_t) ceil (b)));
		float         lo = 1e9, hi = -1e9;
		for (int64_t m = first; m < last; ++m) {
			const float x = samples ? v[m] : fine[m].min, y = samples ? v[m] : fine[m].max;
			/* one without data comes as 1 to -1 */
			if (x <= y) {
				lo = std::min (lo, x);
				hi = std::max (hi, y);
			}
		}
		if (lo <= hi) {
			out[i].min = lo;
			out[i].max = hi;
		} else if (i) {
			out[i] = out[i - 1];
		}
	}
	for (PeakData& p : out) {
		p.min *= g;
		p.max *= g;
		if (p.min > p.max) {
			std::swap (p.min, p.max);
		}
	}
}
