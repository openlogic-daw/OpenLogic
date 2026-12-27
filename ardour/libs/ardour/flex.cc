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

bool
FlexState::Note::same_sound () const
{
	return key == (int) rintf (pitch) && fabsf (fine - sung ()) < .5f && fabsf (in) < .5f && fabsf (out) < .5f && fabsf (vibrato - 100) < .5f && fabsf (gain) < .05f && fabsf (formant) < .5f;
}

/* mode automatic lo hi fill decay slice track shift | from to ; ... | from until at end pitch key fine in out vibrato gain formant correct ; ... */

std::string
FlexState::to_string () const
{
	if (mode == Off && marks.empty () && notes.empty ()) {
		return "";
	}
	std::ostringstream o;
	o.imbue (std::locale::classic ());
	o << (int) mode << ' ' << automatic << ' ' << lo << ' ' << hi << ' ' << fill << ' ' << decay << ' ' << slice << ' ' << formant_track << ' ' << formant_shift << '|';
	for (Mark const& m : marks) {
		o << m.from << ' ' << m.to << ';';
	}
	o << '|';
	for (Note const& n : notes) {
		o << n.from << ' ' << n.until << ' ' << n.at << ' ' << n.end << ' ' << n.pitch << ' ' << n.key << ' ' << n.fine << ' ' << n.in << ' ' << n.out << ' '
		  << n.vibrato << ' ' << n.gain << ' ' << n.formant << ' ' << n.correct << ';';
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
	f.mode = (Mode) mode;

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
			f.notes.push_back (k);
		}
	}
	return f;
}

std::vector<FlexState::Mark>
FlexState::map () const
{
	std::vector<Mark> m;
	if (mode == Off || hi <= lo) {
		return m;
	}
	m.push_back ({ lo, lo });
	auto add = [&] (samplepos_t from, samplepos_t to) {
		/* always forward, or there would be nothing to stretch */
		if (from > m.back ().from && to > m.back ().to && from < hi && to < hi) {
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
	m.push_back ({ hi, hi });
	return m;
}

template<double (*A) (FlexState::Mark const&), double (*B) (FlexState::Mark const&)>
static double
through (std::vector<FlexState::Mark> const& m, double x)
{
	if (m.size () < 2 || x <= A (m.front ()) || x >= A (m.back ())) {
		return x;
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
	const bool whole = (s.mode == FlexState::Slicing && s.slice < 99.5f) || ((s.mode == FlexState::Pitch || s.mode == FlexState::Monophonic) && fabsf (s.formant_shift) > .5f);
	if (whole) {
		all.push_back ({ s.lo, s.hi });
		return all;
	}
	for (size_t i = 1; i < map.size (); ++i) {
		if (map[i - 1].from != map[i - 1].to || map[i].from != map[i].to) {
			all.push_back ({ map[i - 1].to, map[i].to });
		}
	}
	if (s.mode == FlexState::Pitch) {
		for (FlexState::Note const& n : s.notes) {
			if (!n.same_sound ()) {
				all.push_back ({ n.at, n.end });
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
with_rubberband (Audio const& in, samplecnt_t n, std::vector<std::pair<samplepos_t, samplepos_t> > const& points, samplecnt_t out_n, double rate, bool crisp, Audio& out)
{
	using RubberBand::RubberBandStretcher;
	out.assign (in.size (), std::vector<Sample> ());
	const int           options = RubberBandStretcher::OptionProcessOffline | RubberBandStretcher::OptionThreadingNever | RubberBandStretcher::OptionChannelsTogether
	                  | (crisp ? RubberBandStretcher::OptionTransientsCrisp | RubberBandStretcher::OptionDetectorPercussive : RubberBandStretcher::OptionTransientsMixed);
	RubberBandStretcher r ((size_t) rint (rate), in.size (), options, (double) out_n / n, 1.0);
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

/** the semitones, the gain and the formants that the notes ask for at a sample of the file */
class NoteShape
{
public:
	NoteShape (FlexState const& s, FlexAnalysis const& a) : _s (s), _a (a) {}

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
		FlexState::Note const& n = *--i;
		if (at >= n.until) {
			return;
		}
		const float m = _a.track.at (at - _a.from);
		const float u = (float) ((at - n.from) / (n.until - n.from));
		const float e = m > 0 ? m - n.pitch : 0;
		semis = n.key + n.fine / 100 - n.pitch + e * (n.vibrato / 100 - 1) + n.in / 100 * std::max (0.f, 1 - 2 * u) + n.out / 100 * std::max (0.f, 2 * u - 1);
		db    = n.gain;
		cents = n.formant;
	}

	FlexState const&    _s;
	FlexAnalysis const& _a;
};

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
	const std::vector<FlexState::Mark> map    = s.map ();
	const bool                         voice  = s.mode == FlexState::Pitch || s.mode == FlexState::Monophonic;

	for (auto const& span : changed (s, map, (samplecnt_t) (rate * .6))) {
		const samplepos_t A = std::max<samplepos_t> (0, span.first - margin), B = std::min<samplepos_t> (len, span.second + margin);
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
		if (s.mode == FlexState::Pitch) {
			for (FlexState::Note const& n : s.notes) {
				if (n.at < B && n.end > A) {
					own.notes.push_back (n);
				}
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
		const samplecnt_t pad   = s.mode == FlexState::Rhythmic || s.mode == FlexState::Polyphonic ? 0 : (samplecnt_t) (rate * .1);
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
				same.formant = powf (2, s.formant_shift / 1200);
				shape        = [same] (double) { return same; };
			}
			FlexDSP::psola (ptr, n, part_of (*a, from, n, rate), warp, shape, out_n, out);
		} else if (s.mode == FlexState::Rhythmic || s.mode == FlexState::Polyphonic) {
			std::vector<std::pair<samplepos_t, samplepos_t> > points;
			for (FlexState::Mark const& m : map) {
				points.push_back ({ m.from - from, m.to - A });
			}
			with_rubberband (in, n, points, out_n, rate, s.mode == FlexState::Rhythmic, out);
		} else {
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
				const samplecnt_t hop = std::max<samplecnt_t> (1, (samplecnt_t) (rate * .03));
				for (samplepos_t g = 0; g <= out_n + hop; g += hop) {
					const samplepos_t t = llrint (warp (g));
					for (samplepos_t d = -hop + 1; d < hop; ++d) {
						const samplepos_t o = g + d, i = t + d;
						if (o >= 0 && o < out_n && i >= 0 && i < n) {
							const float w = (float) (.5 + .5 * cos (M_PI * d / hop));
							for (size_t c = 0; c < in.size (); ++c) {
								out[c][o] += w * in[c][i];
							}
						}
					}
				}
			} else {
				/* Slicing: every part at its speed, and what is missing is made with its tail */
				std::vector<FlexState::Mark> cuts;
				cuts.push_back ({ from + pad, A });
				for (FlexState::Mark const& m : map) {
					if (m.to > A && m.to < B) {
						cuts.push_back (m);
					}
				}
				cuts.push_back ({ (samplepos_t) rint (end), B });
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
							g = (float) exp (-6.9 * over / (std::max (.01f, s.decay) * rate));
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

		/* the ends melt with the file, which is the same there */
		for (size_t c = 0; c < src.size () && c < out.size (); ++c) {
			const samplecnt_t f = std::min (fade, out_n / 2);
			if (A > 0) {
				const std::vector<Sample> o = read_source (src[c], A, f);
				for (samplecnt_t i = 0; i < f; ++i) {
					out[c][i] = o[i] + (out[c][i] - o[i]) * i / f;
				}
			}
			if (B < len) {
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
		if (loud && sung > .55 * loud) {
			a->best = FlexState::Monophonic;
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

	for (int i = 0; i < n;) {
		/* the pixels that are stretched the same */
		const double heard = start + i * per_pixel;
		double       slope = 1;
		int          j     = n;
		if (map.size () > 1) {
			auto k = std::upper_bound (map.begin (), map.end (), heard, [] (double v, FlexState::Mark const& m) { return v < m.to; });
			if (k != map.end ()) {
				j = (int) std::min<double> (n, ceil ((k->to - start) / per_pixel));
				if (k != map.begin ()) {
					slope = (double) (k->from - (k - 1)->from) / (k->to - (k - 1)->to);
				}
			}
		}
		j                    = std::max (i + 1, j);
		const double each    = per_pixel * slope;
		const double from    = FlexState::source_of (map, heard);
		int          a       = i, m = j - i;
		double       at      = from;
		if (at < 0) {
			const int skip = std::min (m, (int) ceil (-at / each));
			a += skip;
			m -= skip;
			at += skip * each;
		}
		m = (int) std::min<double> (m, floor ((len - at) / each));
		if (m > 0) {
			if (each >= 2) {
				s->read_peaks (&out[a], m, (samplepos_t) at, std::max<samplecnt_t> (1, llrint (m * each)), each);
			} else {
				const samplepos_t         b = (samplepos_t) at;
				const std::vector<Sample> v = read_source (s, b, (samplecnt_t) (m * each) + 3);
				for (int p = 0; p < m; ++p) {
					const Sample y = FlexDSP::between (&v[0], v.size (), at - b + p * each);
					out[a + p].min = out[a + p].max = y;
				}
			}
		}
		i = j;
	}
	for (PeakData& p : out) {
		p.min *= g;
		p.max *= g;
		if (p.min > p.max) {
			std::swap (p.min, p.max);
		}
	}
}
