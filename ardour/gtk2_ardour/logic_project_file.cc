/*
 * OpenLogic - reads the projects of Logic Pro (.logicx)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * Apple does not document this format. Where things are comes from the
 * projects that come with Logic and from PROJECTDATA_FORMAT.md of
 * LogicProFormatWriter (https://github.com/jonkubis/LogicProFormatWriter,
 * MIT License, Copyright (c) its author).
 */

#include <algorithm>
#include <array>
#include <climits>
#include <cmath>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>
#include <map>
#include <set>
#include <sstream>

#include "logic_project_file.h"

namespace Logic {
namespace ProjectFile {

FlexMap::FlexMap (Region const& r, double speed)
	: _speed (speed > 0 ? speed : 1)
{
	auto add = [this] (double at, double heard) {
		if (_p.empty () || (at > _p.back ().first && heard > _p.back ().second)) {
			_p.push_back ({ at, heard });
		}
	};
	for (auto const& x : r.flex) {
		if (x.at < 0 && x.heard < 0) {
			add (x.at, x.heard);
		}
	}
	add (0, 0);
	for (auto const& x : r.flex) {
		if (x.at > 0 && x.heard > 0) {
			add (x.at, x.heard);
		}
	}
}

double
FlexMap::heard (double s) const
{
	auto i = std::upper_bound (_p.begin (), _p.end (), s, [] (double v, std::pair<double, double> const& k) { return v < k.first; });
	if (i == _p.begin () || i == _p.end ()) {
		auto const& k = i == _p.begin () ? _p.front () : _p.back ();
		return k.second + (s - k.first) * _speed;
	}
	auto const &b = *i, &a = *(i - 1);
	return a.second + (s - a.first) * (b.second - a.second) / (b.first - a.first);
}

double
FlexMap::source (double q) const
{
	auto i = std::upper_bound (_p.begin (), _p.end (), q, [] (double v, std::pair<double, double> const& k) { return v < k.second; });
	if (i == _p.begin () || i == _p.end ()) {
		auto const& k = i == _p.begin () ? _p.front () : _p.back ();
		return k.first + (q - k.second) / _speed;
	}
	auto const &b = *i, &a = *(i - 1);
	return a.first + (q - a.second) * (b.first - a.first) / (b.second - a.second);
}

namespace {

const double   ppq           = 960;
const int64_t  region_origin = 34560; /* where bar 1 is, for a region */
const int64_t  event_origin  = 38400; /* and for all the others */
const uint32_t none          = 0xffffffff;
const uint32_t last_event    = 0x3fffffff;

/** Some bytes. What is out of them is 0: a file may be broken */
struct Bytes {
	uint8_t const* p = 0;
	size_t         n = 0;

	uint8_t  u8 (size_t o) const { return o < n ? p[o] : 0; }
	int      s8 (size_t o) const { return (int8_t) u8 (o); }
	uint16_t u16 (size_t o) const { return u8 (o) | u8 (o + 1) << 8; }
	uint32_t u32 (size_t o) const { return u16 (o) | (uint32_t) u16 (o + 2) << 16; }
	uint32_t u24 (size_t o) const { return u32 (o) & 0xffffff; }

	Bytes from (size_t o, size_t length = SIZE_MAX) const
	{
		Bytes b;
		if (o < n) {
			b.p = p + o;
			b.n = std::min (length, n - o);
		}
		return b;
	}
	/** up to the first 0 */
	std::string text (size_t o, size_t most) const
	{
		std::string s;
		for (size_t i = o; i < o + most && u8 (i); ++i) {
			s += (char) p[i];
		}
		return s;
	}
	size_t find (char const* what, size_t length) const
	{
		uint8_t const* e = p + n;
		uint8_t const* f = std::search (p, e, (uint8_t const*) what, (uint8_t const*) what + length);
		return f == e ? SIZE_MAX : f - p;
	}
};

void
add_utf8 (std::string& s, uint32_t c)
{
	if (c < 0x80) {
		s += (char) c;
	} else if (c < 0x800) {
		s += (char) (0xc0 | c >> 6);
		s += (char) (0x80 | (c & 63));
	} else if (c < 0x10000) {
		s += (char) (0xe0 | c >> 12);
		s += (char) (0x80 | (c >> 6 & 63));
		s += (char) (0x80 | (c & 63));
	} else {
		s += (char) (0xf0 | c >> 18);
		s += (char) (0x80 | (c >> 12 & 63));
		s += (char) (0x80 | (c >> 6 & 63));
		s += (char) (0x80 | (c & 63));
	}
}

std::string
from_utf16 (std::vector<uint16_t> const& w)
{
	std::string s;
	for (size_t i = 0; i < w.size (); ++i) {
		uint32_t c = w[i];
		if (c >= 0xd800 && c < 0xdc00 && i + 1 < w.size () && w[i + 1] >= 0xdc00 && w[i + 1] < 0xe000) {
			c = 0x10000 + ((c - 0xd800) << 10) + (w[++i] - 0xdc00);
		} else if (c >= 0xd800 && c < 0xe000) {
			c = 0xfffd;
		}
		add_utf8 (s, c);
	}
	return s;
}

/** the names are UTF-8, or Latin-1 in old projects */
std::string
clean (std::string const& s)
{
	for (size_t i = 0; i < s.size ();) {
		const uint8_t c    = s[i];
		const int     more = c < 0x80 ? 0 : (c & 0xe0) == 0xc0 ? 1 : (c & 0xf0) == 0xe0 ? 2 : (c & 0xf8) == 0xf0 ? 3 : -1;
		bool          good = more >= 0;
		for (int k = 1; good && k <= more; ++k) {
			good = i + k < s.size () && ((uint8_t) s[i + k] & 0xc0) == 0x80;
		}
		if (!good) {
			std::string r;
			for (uint8_t b : s) {
				add_utf8 (r, b);
			}
			return r;
		}
		i += more + 1;
	}
	return s;
}

std::string
trimmed (std::string s)
{
	while (!s.empty () && (uint8_t) s.back () <= ' ') {
		s.pop_back ();
	}
	size_t a = 0;
	while (a < s.size () && (uint8_t) s[a] <= ' ') {
		++a;
	}
	return s.substr (a);
}

/* ---- the text of a marker ---- */

std::string
rtf_text (Bytes const& b)
{
	const size_t at = b.find ("{\\rtf", 5);
	if (at == SIZE_MAX) {
		return "";
	}
	std::vector<uint16_t> out;
	std::vector<bool>     groups;
	bool                  hidden = false;
	int                   drop   = 0; /* what follows \u, for old readers */
	int                   stands = 1;
	for (size_t i = at; i < b.n;) {
		const char c = b.p[i++];
		if (c == '{') {
			groups.push_back (hidden);
		} else if (c == '}') {
			if (groups.empty ()) {
				break;
			}
			hidden = groups.back ();
			groups.pop_back ();
			if (groups.empty ()) {
				break;
			}
		} else if (c == '\\') {
			const char k = b.u8 (i);
			if (isalpha ((uint8_t) k)) {
				std::string w, v;
				while (isalpha (b.u8 (i))) {
					w += (char) b.p[i++];
				}
				while (b.u8 (i) == '-' || isdigit (b.u8 (i))) {
					v += (char) b.p[i++];
				}
				if (b.u8 (i) == ' ') {
					++i;
				}
				if (w == "fonttbl" || w == "colortbl" || w == "stylesheet" || w == "info" || w == "pict") {
					hidden = true;
				} else if (hidden) {
					continue;
				} else if (w == "uc") {
					stands = atoi (v.c_str ());
				} else if (w == "u") {
					out.push_back ((uint16_t) atoi (v.c_str ()));
					drop = stands;
				} else if (w == "par" || w == "line" || w == "tab") {
					out.push_back (' ');
				}
			} else if (k == '\'') {
				const int v = strtol (b.text (i + 1, 2).c_str (), 0, 16);
				i += 3;
				if (!hidden && drop-- <= 0) {
					drop = 0;
					/* the ones of Windows that are not Latin-1 */
					static const uint16_t w[32] = { 0x20ac, 0x81, 0x201a, 0x192, 0x201e, 0x2026, 0x2020, 0x2021, 0x2c6, 0x2030, 0x160, 0x2039, 0x152, 0x8d, 0x17d, 0x8f,
						                        0x90, 0x2018, 0x2019, 0x201c, 0x201d, 0x2022, 0x2013, 0x2014, 0x2dc, 0x2122, 0x161, 0x203a, 0x153, 0x9d, 0x17e, 0x178 };
					out.push_back (v >= 0x80 && v < 0xa0 ? w[v - 0x80] : v);
				}
			} else {
				++i;
				if (k == '*') {
					hidden = true;
				} else if (!hidden) {
					out.push_back (k == '\n' || k == '\r' || k == '~' ? ' ' : k);
				}
			}
		} else if (!hidden && c != '\n' && c != '\r') {
			if (drop > 0) {
				--drop;
			} else {
				out.push_back ((uint8_t) c);
			}
		}
	}
	return trimmed (from_utf16 (out));
}

/* ---- the preset of an Audio Unit ---- */

std::string
from_base64 (std::string const& s)
{
	std::string out;
	uint32_t    v = 0;
	int         n = 0;
	for (unsigned char c : s) {
		int k;
		if (c >= 'A' && c <= 'Z') {
			k = c - 'A';
		} else if (c >= 'a' && c <= 'z') {
			k = c - 'a' + 26;
		} else if (c >= '0' && c <= '9') {
			k = c - '0' + 52;
		} else if (c == '+') {
			k = 62;
		} else if (c == '/') {
			k = 63;
		} else if (c == '=') {
			break;
		} else {
			continue; /* it is in several lines */
		}
		v = v << 6 | k;
		n += 6;
		if (n >= 8) {
			n -= 8;
			out.push_back ((char) (v >> n & 255));
		}
	}
	return out;
}

/** the binary ones of its first level. Logic writes it as text, after "46ia" and its length */
std::map<std::string, std::string>
preset_data (Bytes const& b)
{
	std::map<std::string, std::string> all;
	const size_t                       from = b.find ("<plist", 6);
	if (from == SIZE_MAX) {
		return all;
	}
	std::string const s = std::string ((char const*) b.p + from, b.n - from);
	const size_t      z = s.find ("</plist>");
	int               depth = 0; /* of the dictionaries */
	std::string       key;
	for (size_t i = 0; i < std::min (z, s.size ());) {
		const size_t a = s.find ('<', i), e = a == std::string::npos ? a : s.find ('>', a);
		if (e == std::string::npos) {
			break;
		}
		const std::string t = s.substr (a + 1, e - a - 1);
		i                   = e + 1;
		if (t == "dict" || t == "array") {
			++depth;
		} else if (t == "/dict" || t == "/array") {
			--depth;
		} else if (depth == 1 && (t == "key" || t == "data")) {
			const size_t c = s.find ('<', i);
			if (c == std::string::npos) {
				break;
			}
			if (t == "key") {
				key = s.substr (i, c - i);
			} else {
				all[key] = from_base64 (s.substr (i, c - i));
			}
			i = c;
		}
	}
	return all;
}

/* ---- records ---- */

struct Record {
	std::string tag; /* "MSeq" */
	Bytes       raw; /* with its header of 36 bytes */

	Bytes    body () const { return raw.from (0x24); }
	uint16_t type () const { return raw.u16 (0x06); }
	uint32_t index () const { return raw.u32 (0x08); }
};

/** @return the events of a sequence. One is 16 bytes, and all the next ones that go on with it */
std::vector<Bytes>
events (Record const& r)
{
	const Bytes        b = r.body ();
	std::vector<Bytes> all;
	for (size_t i = 0; i + 16 <= b.n && b.u32 (i + 4) != last_event;) {
		size_t j = i + 16;
		while (j + 16 <= b.n && b.u8 (j + 7) & 0x80) {
			j += 16;
		}
		all.push_back (b.from (i, j - i));
		i = j;
	}
	return all;
}

/** a position or a length: ticks, with what is less than one before them */
double
ticks (Bytes const& e, size_t whole, size_t part)
{
	return (int32_t) e.u32 (whole) + e.u16 (part) / 65536.;
}

struct Row {
	uint32_t    number; /* from 1 */
	int         kind;   /* 1: track or take, 3: master, 6: comp */
	uint32_t    channel;
	std::string id;
	int         depth;
	int         alternative; /* from 1 */
	uint32_t    name;        /* the text with the name of that alternative */
};

struct Placement {
	bool     audio;
	uint32_t track, flags, channel, child, file, piece;
	double   at; /* ticks */
	Bytes    e;

	bool muted () const { return flags & 1; }
	bool active () const { return !(flags & 0x10); }
};

struct Sequence {
	std::string            name;
	double                 length = -1; /* ticks */
	int                    delay  = 0;  /* ticks */
	/* how its notes are played: they are written as they were recorded */
	int                    grid = 0, swing = 0, flam = 0, strength = 0, range = 0;
	std::vector<Row>       rows;
	std::vector<Placement> placements;
	Record                 content;
};

/** The quantization of a region. @p at: where it begins, quarter notes like those of the notes.
 * @return false if it is a grid that is not known */
bool
quantize (std::vector<Note>& notes, double at, double length, Sequence const& s)
{
	/* 1/1, 1/2, 1/2 T... to 1/32. Those of -13, -10, -9, -7 and -6 have been seen in Logic */
	static double const grids[] = { 4, 2, 4 / 3., 1, 2 / 3., .5, 1 / 3., .25, 1 / 6., .125 };
	double              step    = 0;
	if (!s.grid) {
		return true;
	}
	if (s.grid >= -13 && s.grid <= -4) {
		step = grids[s.grid + 13];
	} else if (s.grid == -15) {
		step = .25; /* 1/16 Swing A, that is 50 % */
	} else {
		return false;
	}
	const double tick = 1 / ppq, late = std::max (-49, std::min (49, s.swing / 10)) / 50. * step + (s.swing % 10) / 500. * step;
	for (Note& n : notes) {
		const double now = at + n.at, first = floor (now / (2 * step)) * 2 * step;
		/* one of every two points is the one that swings */
		double to = first;
		for (double const p : { first + step + late, first + 2 * step }) {
			if (fabs (p - now) < fabs (to - now)) {
				to = p;
			}
		}
		const double off = fabs (to - now) / tick;
		if ((s.range > 0 && off <= s.range) || (s.range < 0 && off > -s.range)) {
			continue;
		}
		n.at = std::max (0., std::min (length - tick, now + (to - now) * std::max (0, std::min (100, s.strength)) / 100. - at));
	}
	std::stable_sort (notes.begin (), notes.end (), [] (Note const& a, Note const& b) { return a.at < b.at; });
	if (s.flam) {
		/* the notes of a chord, one after another: from below, or from above if it is negative */
		for (size_t i = 0; i < notes.size ();) {
			size_t k = i + 1;
			while (k < notes.size () && notes[k].at - notes[i].at < tick / 2) {
				++k;
			}
			std::stable_sort (notes.begin () + i, notes.begin () + k, [&] (Note const& a, Note const& b) { return s.flam > 0 ? a.pitch < b.pitch : a.pitch > b.pitch; });
			for (size_t m = i; m < k; ++m) {
				notes[m].at = std::min (length - tick, notes[m].at + (m - i) * abs (s.flam) * tick);
			}
			i = k;
		}
	}
	return true;
}

/** Dynamics and Gate, as they are written. @return 0 for one that is not known */
double
percent (int code)
{
	static double const all[] = { 0, .25, .5, .75, .88, .94, 1 };
	return code > 0 && code <= 6 ? all[code] : 0;
}

bool
is_placement (Bytes const& e)
{
	return e.n >= 0x50 && (e.u8 (0) == 0x24 || e.u8 (0) == 0x20) && !e.u8 (1) && e.u8 (0x17) == 0x89 && e.u8 (0x37) == 0x8a && e.u8 (0x47) == (e.u8 (0) == 0x24 ? 0x89 : 0x88);
}

/** 50 is the channel, 51 its first plug-in… */
bool
is_automation (Bytes const& e)
{
	return e.n >= 16 && e.u8 (0) >= 0x50 && e.u8 (0) < 0x70 && !e.u8 (1);
}

struct Strip {
	int                 type;
	bool                stereo;
	double              volume, pan;
	uint32_t            number;
	bool                muted, solo;
	int                 output, input; /* as they are written: see Reader::bus () */
	bool                stereo_in;
	std::string         ids; /* what is after the slots: the buses it is connected to */
	std::vector<Plugin> plugins;
	std::vector<Send>   sends;
};

/** The arrangement is a tree of sequences: a region, a folder or a take folder is a row of another */
class Reader
{
public:
	Reader (Project& p) : _p (p) {}

	std::string run (std::string const& data);

private:
	enum Role { Nothing, MidiRegion, Folder, TakeFolder, Lane };

	Role   role (Placement const&) const;
	void   sequences ();
	void   timeline ();
	void   mixer ();
	void   sound_files ();
	void   channel (uint32_t, Track&) const;
	void   automation ();
	void   tracks ();
	void   walk (Sequence const&, double base, bool muted, std::map<uint32_t, uint32_t> const* rows, double end, std::set<uint32_t> inside);
	void   takes (Placement const&, uint32_t track, double base, bool muted, double end);
	std::vector<Region> unheard (std::function<void ()> const&);
	std::string         alternative_name (Row const&) const;
	void   place (Placement const&, uint32_t track, double base, bool muted, double end);
	double seconds (double a, double b) const;
	void   lines (Bytes const* first, Bytes const* last, double end, std::vector<Automation>&, uint32_t slot);
	uint32_t slot_of (uint32_t track) const;
	double seconds_to_ticks (double from, double seconds) const;
	int    bus (int written, int before) const;

	Project&                                 _p;
	std::vector<Record>                      _records;
	std::map<uint32_t, Sequence>             _sequences;
	std::map<uint32_t, int>                  _files;   /* its number in the project, and in Project::files */
	std::map<std::pair<uint32_t, uint32_t>, Record> _pieces; /* of audio: file and number */
	std::map<uint32_t, std::string>          _channel_names;
	std::vector<Region>*                     _into = 0; /* where the regions go, if not to their track */
	std::map<uint32_t, Strip>                _channels;
	std::map<uint32_t, int>                  _groups;
	std::map<uint32_t, int>                  _colors;
	std::map<uint32_t, std::pair<int, int>>  _flex; /* the mode, and what goes with it */
	mutable std::map<uint32_t, std::array<int, 3>> _flex_values;
	std::map<std::array<uint32_t, 3>, int>   _most;   /* what 1 is in the automation of a channel, a plug-in and a value */
	std::map<uint32_t, std::array<int, 3>>   _kit;    /* note in, note out and icon */
	std::map<int, int>                       _count;    /* how many there are of each type of channel */
	std::map<std::string, int>               _bus_ids;
};

Reader::Role
Reader::role (Placement const& p) const
{
	auto i = _sequences.find (p.child);
	if (p.audio || i == _sequences.end ()) {
		return Nothing;
	}
	Sequence const& s = i->second;
	/* its name is in the language of Logic: "*Automatización" */
	if (!s.name.empty () && s.name[0] == '*' && s.rows.empty ()) {
		const Bytes b = s.content.body ();
		if (b.n <= 16 || is_automation (b) || s.name.compare (0, 11, "*Automation") == 0) {
			return Lane;
		}
	}
	if (s.rows.empty ()) {
		return MidiRegion;
	}
	bool own = true;
	for (auto const& r : s.rows) {
		if (r.kind == 6) {
			return TakeFolder;
		}
		own = own && r.channel == p.channel;
	}
	return own ? TakeFolder : Folder;
}

void
Reader::sequences ()
{
	/* others use the same numbers: a row is of the sequence that it follows */
	bool ours = false;
	for (auto const& r : _records) {
		const uint32_t n = r.index () >> 18;
		if (r.tag == "MSeq") {
			ours = r.type () == 0x17;
			if (!ours) {
				continue;
			}
			Sequence&    s = _sequences[n];
			const size_t l = r.raw.u16 (0x34), end = 0x36 + l + (l & 1);
			if (s.name.empty ()) {
				s.name = clean (r.raw.text (0x36, l));
			}
			if (end + 0x40 <= r.raw.n) {
				s.length = r.raw.u32 (end + 0x3c);
			}
			if (end + 0x64 <= r.raw.n) {
				s.delay    = (int16_t) r.raw.u16 (end + 0x62);
				s.grid     = (int16_t) r.raw.u16 (end + 0x48);
				s.swing    = (int16_t) r.raw.u16 (end + 0x52); /* tenths, from 50 % */
				s.flam     = (int8_t) r.raw.u8 (end + 0x54);
				s.strength = (int8_t) r.raw.u8 (end + 0x56) + 100;
				s.range    = (int8_t) r.raw.u8 (end + 0x58);
			}
		} else if (r.tag == "Trak") {
			const uint32_t row = r.raw.u32 (0x12);
			if (ours && r.raw.n >= 0x4c && row != 0x7fffffff && row != none) {
				_sequences[n].rows.push_back ({ row + 1, r.raw.u8 (0x24), r.raw.u32 (0x2c), std::string ((char const*) r.raw.p + 0x3c, 16), r.raw.u8 (0x32), r.raw.u16 (0x30), r.raw.n >= 0x5c ? r.raw.u32 (0x58) : 0 });
			}
		} else if (r.tag == "EvSq" && r.type () == 0x17) {
			Sequence& s = _sequences[n];
			s.content   = r;
			for (auto const& e : events (r)) {
				if (is_placement (e)) {
					Placement p;
					p.audio   = e.u8 (0) == 0x24;
					p.at      = ticks (e, 0x04, 0x02) - region_origin;
					p.flags   = e.u32 (0x0c);
					p.channel = e.u32 (0x10);
					p.track   = e.u16 (0x14);
					p.child   = e.u32 (0x20) == none ? none : e.u32 (0x20) / 4;
					p.piece   = e.u32 (0x28);
					p.file    = e.u32 (0x2c) / 4;
					p.e       = e;
					s.placements.push_back (p);
				}
			}
		}
	}
}

void
Reader::timeline ()
{
	bool                               tempo = false, meter = false, marker = false;
	std::vector<std::pair<int, double>> marks;
	std::map<int, std::string>         names;
	for (auto const& r : _records) {
		const Bytes b = r.body ();
		if (r.tag == "Song" && b.n > 0x1cc) {
			const uint32_t v = b.u32 (0x1c4);
			float          x;
			memcpy (&x, &v, 4);
			if (std::isfinite (x) && x >= .25 && x <= 4) {
				_p.varispeed  = b.u8 (0x1c3) == 1;
				_p.speed      = x;
				_p.speed_mode = std::min<int> (2, b.u8 (0x1c9));
			}
		}
		if (r.tag == "TxSq") {
			const std::string s = rtf_text (b);
			if (!s.empty ()) {
				names[r.raw.u16 (0x0a)] = s;
			}
		}
		if (r.tag != "EvSq" || r.type () == 0x17) {
			continue;
		}
		const uint32_t kind = b.u32 (0);
		if (kind == 0x60 && !tempo) {
			tempo = true;
			for (size_t i = 0; i + 32 <= b.n && b.u32 (i) == 0x60; i += 32) {
				const double bpm = b.u32 (i + 0x10) / 10000.;
				if (bpm >= 1 && bpm <= 2000) {
					_p.tempos.push_back ({ ((int32_t) b.u32 (i + 4) - event_origin) / ppq, bpm });
				}
			}
		} else if (kind == 0x30 && !meter) {
			meter    = true;
			auto add = [&] (double at, size_t o) {
				const int num = b.u8 (o + 0x0c), den = b.u8 (o + 0x0b);
				if (num > 0 && den < 7) {
					_p.meters.push_back ({ at, num, 1 << den });
				}
			};
			/* the first one has no position */
			add (0, 0);
			for (size_t i = 80; i + 48 <= b.n && b.u32 (i) == 0x30; i += 48) {
				add (((int32_t) b.u32 (i + 4) - event_origin) / ppq, i);
			}
		} else if (kind == 0x12 && !marker) {
			marker = true;
			for (size_t i = 0; i + 48 <= b.n && b.u32 (i) == 0x12; i += 48) {
				marks.push_back ({ (int) b.u32 (i + 0x10), ((int32_t) b.u32 (i + 4) - event_origin) / ppq });
			}
		}
	}
	for (auto const& m : marks) {
		/* "Marker ##": Logic puts its number there */
		std::string  s = names[m.first];
		const size_t o = s.find ("##");
		if (o != std::string::npos) {
			s.replace (o, 2, std::to_string (_p.markers.size () + 1));
		}
		_p.markers.push_back ({ m.second, s });
	}
	if (_p.tempos.empty ()) {
		_p.tempos.push_back ({ 0, 120 });
	}
	if (_p.meters.empty ()) {
		_p.meters.push_back ({ 0, 4, 4 });
	}
}

/** from a tick to another */
double
Reader::seconds (double a, double b) const
{
	double s = 0;
	for (size_t i = 0; i < _p.tempos.size (); ++i) {
		const double from = i ? _p.tempos[i].at * ppq : -1e15, to = i + 1 < _p.tempos.size () ? _p.tempos[i + 1].at * ppq : 1e15;
		s += std::max (0., std::min (b, to) - std::max (a, from)) / ppq * 60 / _p.tempos[i].bpm;
	}
	return s;
}

/** how much @p s seconds are from @p a */
double
Reader::seconds_to_ticks (double a, double s) const
{
	double lo = 0, hi = 4096 * ppq;
	while (hi < 1e12 && seconds (a, a + hi) < s) {
		hi *= 2;
	}
	for (int i = 0; i < 60; ++i) {
		const double m = (lo + hi) / 2;
		(seconds (a, a + m) < s ? lo : hi) = m;
	}
	return hi;
}

void
Reader::mixer ()
{
	const std::string            zero (16, '\0');
	std::map<std::string, Strip> strips;
	std::map<uint32_t, Strip>    numbered;
	std::map<uint32_t, std::vector<Plugin>> plugins;
	std::map<uint32_t, std::vector<std::pair<Send, std::string>>> sends;
	for (auto const& r : _records) {
		const Bytes b = r.body ();
		if (r.tag == "AuCO" && b.n >= 0x7c + 16 && b.u16 (0x0a) == 0x1235 && b.u8 (4) != 0xff) {
			Strip s;
			s.type           = b.u8 (4);
			s.stereo         = b.u8 (0x7b) == 2 || b.u8 (0x56) == 1;
			const double v   = b.u32 (0x74) / 16777216.;
			s.volume         = v > 0 ? 40 * log10 (v / 90) : -200;
			const int    pan = b.u8 (0x59);
			s.pan            = pan <= 64 ? pan / 128. : .5 + (pan - 64) / 126.;
			s.number         = r.raw.u32 (0x0c) >> 16;
			s.muted          = b.u8 (0x5a) & 1; /* 2 is by the solo of another */
			s.solo           = b.u8 (0x58) & 1;
			s.output         = b.u16 (0x5c);
			s.input          = b.u16 (0x5e);
			s.stereo_in      = b.u8 (0x56);
			++_count[s.type];
			/* after the places for its plug-ins. It was the end, until Logic 11.1 wrote more */
			size_t o = 0x84 + 4 * b.u16 (0x1a) + 20;
			if (b.u8 (o) != 0xff || o + 17 > b.n) {
				o = b.n - 17;
			}
			const std::string id ((char const*) b.p + o + 1, 16);
			if (id != zero) {
				strips.insert ({ id, s });
			}
			if (o + 17 < b.n) {
				s.ids = std::string ((char const*) b.p + o + 17, b.n - o - 17);
			}
			if (s.type == 0x45 && id != zero) {
				_bus_ids[id] = b.u8 (6) + 1;
			}
			if (s.type == 0x46 && b.u8 (6) == 0) {
				_p.master = s.volume;
			}
			numbered.insert ({ s.number, s });
		} else if (r.tag == "AuCU" && b.u16 (4) == 0 && (b.n == 44 || b.n == 76)) {
			Send         s;
			const double v = b.u32 (0x18) / 16777216.;
			s.slot         = b.u16 (6);
			s.level        = v > 0 ? 40 * log10 (v / 90) : -200;
			s.mode         = b.u8 (0x10) ? Send::PostPan : b.u8 (0x12) ? Send::PreFader : Send::PostFader;
			s.off          = b.u8 (0x13);
			s.bus          = b.u16 (0x14); /* until all the channels have been counted */
			if (s.bus) {
				sends[r.raw.u32 (0x0c) >> 16].push_back ({ s, b.n == 76 ? b.text (0x3c, 16) : std::string () });
			}
		} else if (r.tag == "AuCU" && b.n >= 0x90 && (b.u16 (4) == 1 || b.u16 (4) == 2)) {
			auto           code  = [&] (size_t o) { return std::string ({ (char) b.u8 (o + 3), (char) b.u8 (o + 2), (char) b.u8 (o + 1), (char) b.u8 (o) }); };
			const bool     apple = b.text (0x84, 4) == "GAME" || code (0x84) == "CLEM";
			const std::string kind = code (0x88);
			if (!apple && kind != "aufx" && kind != "aumu" && kind != "aumf" && kind != "augn" && kind != "aumi") {
				continue;
			}
			const std::string name = trimmed (clean (b.text (0x78, 12)));
			if (!name.empty ()) {
				Plugin more;
				if (!apple) {
					more.type     = kind;
					more.code     = code (0x8c);
					more.maker    = code (0x84);
					more.settings = preset_data (b);
				}
				plugins[r.raw.u32 (0x0c) >> 16].push_back ({ name, apple, (b.u16 (4) == 1 && b.u16 (6) == 0) || kind == "aumu" || kind == "augn", r.raw.u16 (0x12), b.u16 (4) == 2 || kind == "aumi", b.u8 (0x70) == 1, std::string ((char const*) r.raw.p, r.raw.n), more.type, more.code, more.maker, more.settings });
			}
		}
	}
	uint32_t last = 0;
	for (auto const& r : _records) {
		if (r.tag == "AuEv") {
			/* it goes after its channel */
			if (const int most = r.body ().u32 (0x08) >> 24) {
				_most[{ last, (uint32_t) std::max (0, r.raw.u16 (0x0e) - 0x50), r.raw.u16 (0x12) }] = most;
			}
			continue;
		}
		if (r.tag != "Envi") {
			continue;
		}
		last = r.index () >> 16;
		const Bytes  b = r.body ();
		const size_t l = b.u16 (0x9e), end = 0xa0 + l;
		if (l > 1024 || end > b.n) {
			continue;
		}
		const uint32_t slot   = r.index () >> 16;
		_channel_names[slot]  = clean (b.text (0xa0, l));
		_colors[slot]         = b.u8 (0x9b);
		_kit[slot]            = { b.u8 (0x62), b.u8 (0x63), b.u16 (0x94) };
		if (end + (l & 1) + 244 <= b.n) {
			_flex[slot] = { b.u8 (end + (l & 1) + 242), b.u8 (end + (l & 1) + 243) };
			for (size_t i = 0; i < 3 && end + (l & 1) + 258 <= b.n; ++i) {
				_flex_values[slot][i] = b.u32 (end + (l & 1) + 246 + 4 * i);
			}
			if (_flex[slot].first == Track::Monophonic) {
				_flex_values[slot][0] = !(b.u8 (0x9a) & 0x20); /* Percussive has its own place */
			}
		}
		/* one bit for each. Only one can be used here */
		for (int i = 0; i < 32 && !_groups.count (slot); ++i) {
			if (b.u32 (0x18) >> i & 1) {
				_groups[slot] = i + 1;
			}
		}
		if (b.u16 (0x5a) != 4 && b.u16 (0x5a) != 5) {
			continue; /* not a channel */
		}
		/* its strip: the number after the name, from 1. If not, the one with the same 16 bytes */
		const size_t after = end + (l & 1);
		Strip const* k     = 0;
		auto         n     = numbered.find (b.u16 (after) - 1);
		if (n != numbered.end ()) {
			k = &n->second;
		}
		for (size_t o = after; !k && o + 16 <= b.n && o < after + 0x140; ++o) {
			auto i = strips.find (std::string ((char const*) b.p + o, 16));
			k      = i == strips.end () ? 0 : &i->second;
		}
		if (k) {
			Strip& to  = _channels[slot] = *k;
			to.plugins = plugins[k->number];
			if (k->type != 0x43) {
				/* the first one is the instrument only where there can be one */
				for (auto& p : to.plugins) {
					p.instrument = false;
				}
			}
			std::sort (to.plugins.begin (), to.plugins.end (), [] (Plugin const& x, Plugin const& y) { return x.slot < y.slot; });
			for (auto const& q : sends[k->number]) {
				Send s = q.first;
				auto i = _bus_ids.find (q.second);
				s.bus  = i != _bus_ids.end () ? i->second : bus (s.bus, _count[0x44]);
				if (s.bus > 0) {
					to.sends.push_back (s);
				}
			}
			std::sort (to.sends.begin (), to.sends.end (), [] (Send const& x, Send const& y) { return x.slot < y.slot; });
		}
	}
}

/** The places that a channel can be connected to are in one list: first the
 * @p before of the audio device, from 0, and then the buses */
int
Reader::bus (int written, int before) const
{
	return written != 0xffff && written >= before && written < before + 256 ? written - before + 1 : 0;
}

/** all but its name and what is played in it */
void
Reader::channel (uint32_t slot, Track& t) const
{
	auto c = _channels.find (slot);
	if (c == _channels.end ()) {
		return;
	}
	Strip const& s     = c->second;
	auto         count = [this] (int type) {
                auto i = _count.find (type);
                return i == _count.end () ? 0 : i->second;
	};
	t.kind    = s.type == 0x40 ? Track::Audio : s.type == 0x42 ? Track::Aux : s.type == 0x43 ? Track::Instrument : s.type == 0x46 ? Track::Folder : Track::Other;
	t.stereo  = s.stereo;
	t.has_mix = true;
	t.volume  = s.volume;
	t.pan     = s.pan;
	t.muted   = s.muted;
	t.solo    = s.solo;
	t.plugins = s.plugins;
	t.sends   = s.sends;
	auto k    = _colors.find (slot);
	t.color   = k == _colors.end () || k->second > 96 ? 0 : k->second;
	auto q    = _kit.find (slot);
	if (q != _kit.end ()) {
		t.icon = q->second[2];
		if (t.kind == Track::Instrument && q->second[0] < 128 && q->second[1] > 0 && q->second[1] < 128) {
			t.note_in  = q->second[0];
			t.note_out = q->second[1];
		}
	}
	auto f    = _flex.find (slot);
	if (f != _flex.end () && t.kind == Track::Audio) {
		t.flex           = f->second.first;
		t.flex_automatic = t.flex == Track::Polyphonic && f->second.second == 1;
		std::copy_n (_flex_values[slot].begin (), 3, t.flex_values);
	}
	auto g    = _groups.find (slot);
	t.group   = g == _groups.end () ? 0 : g->second;
	const int b = bus (s.output, count (0x4c));
	t.output  = s.output == 0xffff ? (int) Track::ToNothing : s.output == 0 ? (int) Track::ToStereoOut : b ? b : (int) Track::ToDevice;
	if (t.kind == Track::Aux) {
		/* the identifier of its bus is the one that is not of its output */
		for (size_t o = 0; o + 16 <= s.ids.size () && !t.bus; ++o) {
			auto i = _bus_ids.find (s.ids.substr (o, 16));
			if (i != _bus_ids.end () && i->second != t.output) {
				t.bus = i->second;
			}
		}
		if (!t.bus) {
			t.bus = bus (s.input, count (s.stereo_in ? 0x49 : 0x41));
		}
	}
}

uint32_t
Reader::slot_of (uint32_t track) const
{
	auto s = _sequences.find (1);
	if (s != _sequences.end ()) {
		for (auto const& r : s->second.rows) {
			if (r.number == track) {
				return r.channel;
			}
		}
	}
	return 0;
}

/** the lines of automation of some events */
void
Reader::lines (Bytes const* first, Bytes const* last, double end, std::vector<Automation>& to, uint32_t slot)
{
	std::map<std::pair<int, int>, Automation> all;
	for (Bytes const* v = first; v != last; ++v) {
		if (!is_automation (*v)) {
			continue;
		}
		const double t = ticks (*v, 0x04, 0x02) - event_origin;
		if (t < 0 || t > end) {
			continue;
		}
		const int    k = v->u8 (0) - 0x50, n = v->u8 (0x0c);
		const double x = v->u32 (0x08) / 16777216.;
		Automation&  a = all[{ k, n }];
		double       y = x;
		if (!k && (n == 7 || (n >= 28 && n < 40))) {
			a.what  = n == 7 ? Automation::Volume : Automation::SendLevel;
			a.index = n == 7 ? 0 : n - 28;
			y       = x > 0 ? 40 * log10 (x / 90) : -200;
		} else if (!k && n == 10) {
			a.what = Automation::Pan;
			y      = x <= 64 ? x / 128 : .5 + (x - 64) / 126;
		} else if (!k && n == 9) {
			a.what = Automation::Mute;
			y      = x > 0;
		} else if (!k && n >= 56 && n < 72) {
			a.what   = Automation::Bypass;
			a.plugin = n - 56;
			y        = x > 0;
		} else if (!k && n >= 72 && n < 84) {
			a.what  = Automation::SendMute;
			a.index = n - 72;
			y       = x > 0;
		} else if (k > 0) {
			a.what   = Automation::PluginValue;
			a.plugin = k - 1;
			a.index  = n;
			auto m   = _most.find ({ slot, (uint32_t) k, (uint32_t) n });
			y        = std::min (1., x / (m == _most.end () ? 127 : m->second));
		}
		a.points.push_back ({ t / ppq, y, !(v->u8 (0x0f) & 0x40) });
	}
	for (auto const& a : all) {
		if (a.second.what == Automation::Other) {
			++_p.automation;
		} else {
			to.push_back (a.second);
		}
	}
}

/** that of a channel is in a sequence of its own, below any of its rows */
void
Reader::automation ()
{
	std::map<uint32_t, Track*> of;
	for (auto const& r : _sequences[1].rows) {
		if (r.number <= _p.tracks.size () && _p.tracks[r.number - 1].has_mix) {
			of.insert ({ r.channel, &_p.tracks[r.number - 1] });
		}
	}
	size_t n = 0;
	for (auto const& c : _channels) {
		if (c.second.type == 0x42 && !of.count (c.first) && n < _p.auxes.size ()) {
			of[c.first] = &_p.auxes[n++];
		}
	}
	std::set<uint32_t> seen;
	for (auto const& i : _sequences) {
		for (auto const& p : i.second.placements) {
			if (role (p) != Lane || _sequences[p.child].content.body ().n <= 16 || !seen.insert (p.child).second) {
				continue;
			}
			for (auto const& r : i.second.rows) {
				auto t = of.find (r.channel);
				if (r.number == p.track && t != of.end ()) {
					std::vector<Bytes> const e = events (_sequences[p.child].content);
					lines (e.data (), e.data () + e.size (), 1e15, t->second->automation, r.channel);
					break;
				}
			}
		}
	}
}

void
Reader::sound_files ()
{
	for (auto const& r : _records) {
		if (r.index () % 0x40000) {
			continue;
		}
		const uint32_t n = r.index () >> 18;
		if (r.tag == "AuRg" && r.raw.u16 (0x0c) == 0) {
			_pieces[{ n, r.raw.u32 (0x0c) >> 16 }] = r;
		} else if (r.tag == "AuFl" && !_files.count (n)) {
			const Bytes           b = r.body ();
			std::vector<uint16_t> w;
			const size_t          l = b.u16 (0x08);
			for (size_t i = 0; i < l && 0x0c + i * 2 <= b.n && b.u16 (0x0a + i * 2); ++i) {
				w.push_back (b.u16 (0x0a + i * 2));
			}
			File f;
			f.name = from_utf16 (w);
			for (char const* kind : { "EVAW", "FFIA", "ffac", " A4M" }) {
				const size_t d = b.find (kind, 4);
				if (d != SIZE_MAX) {
					f.rate     = b.u32 (d + 0x14);
					f.channels = b.u16 (d + 0x18);
					f.frames   = b.u32 (d + 0x0c);
					if (d >= 0x13e) {
						f.folder = clean (b.text (d - 0x13e, 220));
					}
					break;
				}
			}
			if (f.rate < 4000 || f.rate > 768000) {
				f.rate = 0;
			}
			_files[n] = _p.files.size ();
			_p.files.push_back (f);
		}
	}
}

/** @p base: where the sequence it is in begins. @p end: where what holds it is cut */
void
Reader::place (Placement const& p, uint32_t track, double base, bool muted, double end)
{
	if (track < 1 || track > _p.tracks.size ()) {
		return;
	}
	Bytes const& e = p.e;
	const double at = base + p.at;
	if (at >= end) {
		return;
	}
	Region r;
	r.audio  = p.audio;
	r.at     = at / ppq;
	r.muted  = muted || p.muted ();
	r.looped = p.flags & 0x200;
	if (r.looped && e.u32 (0x1c) != last_event) {
		r.loop = e.u32 (0x1c) / ppq;
	}
	if (p.audio) {
		auto f = _files.find (p.file);
		auto q = _pieces.find ({ p.file, p.piece & 0xffff });
		if (f == _files.end () || q == _pieces.end ()) {
			return;
		}
		const Bytes b = q->second.body ();
		r.file   = f->second;
		r.start  = b.u32 (0x06);
		r.frames = b.u32 (0x16);
		r.name   = clean (b.text (0x4c, b.u16 (0x4a)));
		const int tenths = e.u8 (0x30) & 31;
		r.gain           = e.s8 (0x34) + (tenths > 15 ? tenths - 32 : tenths) / 10.;
		r.fade_in        = e.u24 (0x4c);
		r.curve_in       = e.s8 (0x4f);
		r.fade_out       = e.u24 (0x48);
		r.curve_out      = e.s8 (0x4b);
		if (e.u8 (0x43) >= 4 && e.u8 (0x43) <= 6) {
			/* into the next region */
			++_p.crossfades;
			r.cross    = r.fade_out;
			r.fade_out = 0;
		}
		if (e.u8 (0x42) & 0x80) {
			r.fade_in = 0;
		}
		_p.curves += (r.fade_in > 0 && r.curve_in) + ((r.fade_out > 0 || r.cross > 0) && r.curve_out);
		const double rate = _p.files[r.file].rate ? _p.files[r.file].rate : 44100;
		/* the notes of Flex Pitch and the flex markers go after its place, 80 bytes each */
		auto real = [&] (size_t o) {
			const uint32_t v = e.u32 (o);
			float          f;
			memcpy (&f, &v, 4);
			return std::isfinite (f) ? f : 0.f;
		};
		for (size_t o = 0x50; o + 0x50 <= e.n; o += 0x50) {
			if (e.u8 (o + 0x17) != 0x88 || e.u8 (o + 0x47) != 0x88) {
				break;
			}
			FlexPoint x;
			x.at        = (int32_t) e.u32 (o);
			x.heard     = ((int32_t) e.u32 (o + 0x0c) + e.u16 (o + 0x0a) / 65536.) / ppq;
			x.length    = e.u32 (o + 0x10);
			x.note      = e.u8 (o + 5) & 0x40;
			x.gain      = (int16_t) e.u16 (o + 0x14) / 10.;
			/* what was moved, and what Pitch Correction and Scale Quantize brought it to its place */
			x.change    = real (o + 0x20) + real (o + 0x1c);
			x.pitch     = real (o + 0x28);
			x.vibrato   = real (o + 0x30);
			x.drift_in  = real (o + 0x40);
			x.formant   = real (o + 0x48);
			x.drift_out = real (o + 0x4c);
			if (e.u8 (o + 5) & 0x20) {
				/* in blocks of 64 samples */
				for (int k = 0; k < 3; ++k) {
					x.glide[k] = (e.u8 (o + 0x25 + 16 * k) << 8 | e.u8 (o + 0x26 + 16 * k)) * 64;
				}
			}
			r.flex.push_back (x);
		}
		double lasts = seconds_to_ticks (at, r.frames / rate);
		if (_p.tracks[track - 1].flex && !r.flex.empty ()) {
			const FlexMap map (r, seconds_to_ticks (at, 1) / ppq / rate);
			lasts = map.heard (r.frames) * ppq;
			if (end < 1e14 && lasts > end + 2 - at) {
				r.frames   = llrint (map.source ((end - at) / ppq));
				r.fade_out = 0;
				lasts      = end - at;
			}
		} else if (end < 1e14 && r.frames > seconds (at, end + 2) * rate) {
			r.frames   = llrint (seconds (at, end) * rate);
			r.fade_out = 0;
			lasts      = end - at;
		}
		if (r.frames < 1) {
			return;
		}
		if (p.child != none && _sequences.count (p.child)) {
			std::vector<Bytes> const v = events (_sequences[p.child].content);
			lines (v.data (), v.data () + v.size (), lasts, r.automation, slot_of (track));
		}
		r.shift = e.s8 (0x35);
		if (const int delay = (int16_t) e.u16 (0x3c)) {
			/* ticks. Logic paints it where it was; here it goes where it is heard */
			r.at = (at + delay) / ppq;
			if (r.at < 0 && at >= 0 && r.looped) {
				r.at = 0; /* to cut it would change its repeats */
			} else if (r.at < 0 && at >= 0) {
				/* nothing is heard before the beginning */
				const double  q     = seconds_to_ticks (at, 1) / ppq / rate, by = -r.at;
				const Region  whole = r;
				const int64_t less  = _p.tracks[track - 1].flex && !r.flex.empty () ? llrint (FlexMap (whole, q).source (by)) : llrint (by / q);
				if (less >= r.frames) {
					return;
				}
				r.at = 0;
				r.start += less;
				r.frames -= less;
				for (auto& x : r.flex) {
					x.at -= less;
					x.heard -= by;
				}
			}
		}
	} else {
		Sequence const& s = _sequences[p.child];
		r.name            = s.name;
		const double l    = std::min (s.length < 1 ? 0 : s.length, end - at);
		r.length          = l / ppq;
		if (l < 1) {
			return;
		}
		r.shift = e.s8 (0x35);
		const int                shift = r.shift, louder = e.s8 (0x34);
		/* both at 0 are not set. Alone, 0 is Fixed: that of Dynamics is 64 */
		const bool               none_set = !e.u8 (0x31) && !e.u8 (0x36);
		const double             dynamics = percent (e.u8 (0x31)), gate = percent (e.u8 (0x36));
		const bool               soft = !none_set && (dynamics > 0 || !e.u8 (0x31)), cut = !none_set && gate > 0;
		std::vector<Bytes> const all   = events (s.content);
		lines (all.data (), all.data () + all.size (), l, r.automation, slot_of (track));
		for (auto const& v : all) {
			const int    status = v.u8 (0);
			const double t      = ticks (v, 0x04, 0x02) - event_origin;
			if (status < 0x80 || status >= 0xf0 || t < 0 || t >= l) {
				continue; /* what is out of the region was cut */
			}
			if ((status & 0xf0) == 0x90) {
				if (v.n < 32) {
					continue;
				}
				if (v.u8 (0x0f) & 0x10) {
					++_p.muted_notes;
					continue;
				}
				const int pitch = v.u8 (0x0c) + shift;
				if (v.u8 (0x0b) && pitch >= 0 && pitch < 128) {
					const int force = soft ? (int) lrint (64 + (v.u8 (0x0b) - 64) * dynamics) : v.u8 (0x0b);
					r.notes.push_back ({ t / ppq, std::max (1., ticks (v, 0x1c, 0x1a) * (cut ? gate : 1)) / ppq, pitch, std::max (1, std::min (127, force + louder)), status & 15 });
				}
			} else if (status >= 0xa0) {
				r.controls.push_back ({ t / ppq, (uint8_t) status, (uint8_t) (v.u8 (0x0c) & 127), (uint8_t) (v.u8 (0x0b) & 127) });
			}
		}
		const bool known = quantize (r.notes, at / ppq, r.length, s);
		if (!r.notes.empty () && (!known || (!none_set && (!soft || !cut)))) {
			++_p.adjustments;
		}
		if (s.delay) {
			/* ticks, as in one of audio */
			r.at = (at + s.delay) / ppq;
			if (r.at < 0 && at >= 0) {
				const double by = r.looped ? 0 : -r.at;
				r.at            = 0;
				if (by >= r.length) {
					return;
				}
				r.length -= by;
				for (auto& n : r.notes) {
					n.at -= by;
					if (n.at < 0) {
						n.length += n.at; /* what is left of it */
						n.at = 0;
					}
				}
				r.notes.erase (std::remove_if (r.notes.begin (), r.notes.end (), [] (Note const& n) { return n.length <= 0; }), r.notes.end ());
				for (auto& c : r.controls) {
					c.at = std::max (0., c.at - by);
				}
				for (auto& a : r.automation) {
					for (auto& q : a.points) {
						q.at -= by;
					}
				}
			}
		}
	}
	(_into ? *_into : _p.tracks[track - 1].regions).push_back (r);
}

/** Some regions that are not heard. What is lost of them is not told */
std::vector<Region>
Reader::unheard (std::function<void ()> const& f)
{
	std::vector<Region>  all, *before = _into;
	const int            crossfades = _p.crossfades, curves = _p.curves, adjustments = _p.adjustments, muted = _p.muted_notes;
	_into = &all;
	f ();
	_into           = before;
	_p.crossfades   = crossfades;
	_p.curves       = curves;
	_p.adjustments  = adjustments;
	_p.muted_notes  = muted;
	std::stable_sort (all.begin (), all.end (), [] (Region const& a, Region const& b) { return a.at < b.at; });
	return all;
}

/** what is heard, the active comp or the active take, and the rest apart */
void
Reader::takes (Placement const& p, uint32_t track, double base, bool muted, double end)
{
	Sequence const& s    = _sequences[p.child];
	uint32_t        lane = 0;
	bool            comp = false;
	int             some = 0;
	for (auto const& r : s.rows) {
		bool on = false, any = false;
		for (auto const& q : s.placements) {
			any = any || q.track == r.number;
			on  = on || (q.track == r.number && q.active ());
		}
		some += any;
		if (on && (!lane || (r.kind == 6 && !comp))) {
			lane = r.number;
			comp = r.kind == 6;
		}
	}
	if (s.length > 0) {
		end = std::min (end, base + p.at + s.length);
	}
	for (auto const& q : s.placements) {
		if (lane && q.track == lane && q.active () && (q.audio || role (q) == MidiRegion)) {
			place (q, track, base + p.at, muted || p.muted (), end);
		}
	}
	if (some < 2 || _into || track < 1 || track > _p.tracks.size ()) {
		return; /* those of an alternative are not kept */
	}
	/* The takes of all the folders of a track share its lanes: the first ones, the first lane... */
	Track& t     = _p.tracks[track - 1];
	size_t takes = 0, comps = 0;
	t.takes_open = t.takes_open || p.flags & 0x100;
	for (auto const& r : s.rows) {
		const bool is_comp = r.kind == 6;
		if (is_comp && r.number == lane) {
			continue; /* the track plays it */
		}
		int                       number = 0;
		std::vector<Region> const all = unheard ([&] () {
			for (auto const& q : s.placements) {
				if (q.track == r.number && (q.audio || role (q) == MidiRegion)) {
					auto a = q.audio ? _pieces.find ({ q.file, q.piece & 0xffff }) : _pieces.end ();
					number = a == _pieces.end () ? number : a->second.body ().u8 (0x04);
					place (q, track, base + p.at, muted || p.muted (), end);
				}
			}
		});
		if (all.empty ()) {
			continue;
		}
		const std::string kind = is_comp ? "Comp " : "Take ";
		size_t            k = 0, n = is_comp ? comps++ : takes++;
		while (k < t.takes.size () && !(t.takes[k].name.compare (0, 5, kind) == 0 && n-- == 0)) {
			++k;
		}
		if (k == t.takes.size ()) {
			/* as Logic names them. The kind goes in front until the end: see tracks () */
			t.takes.push_back ({ kind + (is_comp ? all.front ().name : std::to_string (number ? number : (int) takes) + ": " + all.front ().name), {}, is_comp });
		}
		t.takes[k].regions.insert (t.takes[k].regions.end (), all.begin (), all.end ());
	}
}

void
Reader::walk (Sequence const& s, double base, bool muted, std::map<uint32_t, uint32_t> const* rows, double end, std::set<uint32_t> inside)
{
	for (auto const& p : s.placements) {
		uint32_t track = p.track;
		if (rows) {
			auto i = rows->find (track);
			track  = i == rows->end () ? 0 : i->second;
		}
		if (p.audio) {
			place (p, track, base, muted, end);
			continue;
		}
		switch (role (p)) {
			case MidiRegion:
				place (p, track, base, muted, end);
				break;
			case TakeFolder:
				takes (p, track, base, muted, end);
				break;
			case Folder: {
				if (inside.count (p.child)) {
					break;
				}
				/* its rows are tracks, that are looked for by their channel */
				Sequence const&              c = _sequences[p.child];
				std::map<uint32_t, uint32_t> to;
				for (auto const& r : c.rows) {
					to[r.number] = track;
					for (auto const& a : _sequences[1].rows) {
						if (a.channel == r.channel) {
							to[r.number] = a.number;
							break;
						}
					}
				}
				std::set<uint32_t> in (inside);
				in.insert (p.child);
				walk (c, base + p.at, muted || p.muted (), &to, end, in);
				break;
			}
			default: /* automation (): an empty one is always there */
				break;
		}
	}
}

/** the one that the user gave it, or its letter */
std::string
Reader::alternative_name (Row const& r) const
{
	for (auto const& i : _records) {
		if (i.tag == "TxSq" && i.type () == 0x20 && r.name && i.index () >> 16 == r.name) {
			const Bytes  b = i.body ();
			const size_t o = b.u32 (0x10);
			if (o < b.n) {
				std::string s = clean (b.text (o, b.n - o));
				s             = s.substr (0, s.find ('\0'));
				if (!s.empty ()) {
					return s;
				}
			}
		}
	}
	return r.alternative > 26 ? std::to_string (r.alternative) : std::string (1, (char) ('A' + std::max (1, r.alternative) - 1));
}

void
Reader::tracks ()
{
	Sequence const& song = _sequences[1];
	uint32_t        most = 0;
	for (auto const& r : song.rows) {
		if (r.number <= 100000) {
			most = std::max (most, r.number);
		}
	}
	_p.tracks.resize (most);
	std::set<std::string> ids;
	for (auto const& r : song.rows) {
		if (r.number > most) {
			continue;
		}
		Track& t = _p.tracks[r.number - 1];
		ids.insert (r.id);
		auto n = _channel_names.find (r.channel);
		if (n != _channel_names.end ()) {
			t.name = n->second;
		}
		channel (r.channel, t);
		t.depth = r.depth;
		if (r.kind == 3) {
			/* its channel can have the name of a setting */
			t.name = "Stereo Out";
			t.kind = Track::StereoOut;
		}
	}
	for (size_t i = 0; i + 1 < _p.tracks.size (); ++i) {
		_p.tracks[i].stack = _p.tracks[i + 1].depth > _p.tracks[i].depth;
	}
	/* those of the other rows that nobody sees */
	std::set<uint32_t> shown;
	for (auto const& r : song.rows) {
		shown.insert (r.channel);
	}
	for (auto const& c : _channels) {
		if (c.second.type == 0x42 && !shown.count (c.first)) {
			Track t;
			t.name = _channel_names[c.first];
			channel (c.first, t);
			_p.auxes.push_back (t);
		}
	}
	walk (song, 0, false, 0, 1e15, { 1 });
	for (auto& t : _p.tracks) {
		std::stable_sort (t.regions.begin (), t.regions.end (), [] (Region const& a, Region const& b) { return a.at < b.at; });
		/* a kind of channel that is not known, but with something to play */
		for (auto& l : t.takes) {
			if (l.name.compare (0, 5, "Comp ") == 0 && l.name.size () > 5) {
				l.name.erase (0, 5); /* it is in the name of its regions */
			}
			std::stable_sort (l.regions.begin (), l.regions.end (), [] (Region const& a, Region const& b) { return a.at < b.at; });
		}
		if (t.kind == Track::Other && !t.regions.empty ()) {
			t.kind = t.regions.front ().audio ? Track::Audio : Track::Instrument;
		}
	}
	for (auto const& s : _sequences) {
		if (s.second.name == "Track Alternatives") {
			for (auto const& r : s.second.rows) {
				if (!ids.count (r.id)) {
					continue; /* of a track that was deleted */
				}
				auto own = std::find_if (song.rows.begin (), song.rows.end (), [&] (Row const& o) { return o.id == r.id && o.channel == r.channel; });
				if (own == song.rows.end () || own->number > most) {
					++_p.alternatives;
					continue;
				}
				Track&                             t   = _p.tracks[own->number - 1];
				const std::map<uint32_t, uint32_t> one = { { r.number, own->number } };
				t.alternative                          = alternative_name (*own);
				t.alternatives.push_back ({ alternative_name (r), unheard ([&] () { walk (s.second, 0, false, &one, 1e15, { 1, s.first }); }) });
			}
		}
	}
}

std::string
Reader::run (std::string const& data)
{
	Bytes b;
	b.p = (uint8_t const*) data.data ();
	b.n = data.size ();
	if (b.n < 24 || b.u32 (0) != 0xabc04723) {
		return "This is not a project of Logic Pro X";
	}
	for (size_t o = 24; o + 36 <= b.n;) {
		const uint64_t length = b.u32 (o + 28) | (uint64_t) b.u32 (o + 32) << 32;
		if (length > b.n - o - 36) {
			return "The project is damaged, or not complete";
		}
		Record r;
		r.tag = { (char) b.p[o + 3], (char) b.p[o + 2], (char) b.p[o + 1], (char) b.p[o] };
		r.raw = b.from (o, 36 + length);
		_records.push_back (r);
		o += 36 + length;
	}
	sequences ();
	if (!_sequences.count (1) || _sequences[1].rows.empty ()) {
		return "The project has no tracks";
	}
	timeline ();
	mixer ();
	sound_files ();
	tracks ();
	automation ();
	return "";
}

/* ---- the lists of properties beside it ---- */

/** The first level of a list of properties, as text. Both kinds: Logic writes the binary one */
std::map<std::string, std::string>
properties (std::string const& data)
{
	std::map<std::string, std::string> all;
	if (data.compare (0, 8, "bplist00")) {
		for (size_t i = 0; (i = data.find ("<key>", i)) != std::string::npos;) {
			const size_t e = data.find ("</key>", i);
			const size_t a = data.find ('<', e == std::string::npos ? e : e + 6), b = data.find ('>', a);
			if (e == std::string::npos || a == std::string::npos || b == std::string::npos) {
				break;
			}
			const std::string kind = data.substr (a + 1, b - a - 1);
			if (kind == "string" || kind == "integer" || kind == "real") {
				all.insert ({ data.substr (i + 5, e - i - 5), data.substr (b + 1, data.find ('<', b) - b - 1) });
			}
			i = b;
		}
		return all;
	}
	if (data.size () < 40) {
		return all;
	}
	uint8_t const* d   = (uint8_t const*) data.data ();
	const size_t   n   = data.size ();
	auto           big = [&] (size_t o, int size) {
                uint64_t v = 0;
                for (int i = 0; i < size && o + i < n; ++i) {
                        v = v << 8 | d[o + i];
                }
                return v;
	};
	const int      wide = d[n - 26], ref = d[n - 25];
	const uint64_t top = big (n - 16, 8), table = big (n - 8, 8);
	if (wide < 1 || wide > 8 || ref < 1 || ref > 8 || table >= n) {
		return all;
	}
	auto place = [&] (uint64_t object) { return object < n ? (size_t) big (table + object * wide, wide) : n; };
	auto count = [&] (size_t& o) {
		uint64_t c = d[o++] & 15;
		if (c == 15 && o < n) {
			const int size = 1 << (d[o++] & 3);
			c              = big (o, size);
			o += size;
		}
		return c;
	};
	auto text = [&] (uint64_t object) {
		size_t o = place (object);
		if (o >= n) {
			return std::string ();
		}
		switch (d[o] >> 4) {
			case 1:
				return std::to_string ((long long) big (o + 1, 1 << (d[o] & 3)));
			case 5: {
				const uint64_t c = count (o);
				return o < n ? data.substr (o, c) : std::string ();
			}
			case 6: {
				const uint64_t        c = count (o);
				std::vector<uint16_t> w;
				for (uint64_t i = 0; i < c && o + 2 <= n; ++i, o += 2) {
					w.push_back (big (o, 2));
				}
				return from_utf16 (w);
			}
			default:
				return std::string ();
		}
	};
	size_t o = place (top);
	if (o >= n || d[o] >> 4 != 13) {
		return all;
	}
	const uint64_t c = count (o);
	for (uint64_t i = 0; i < c && o + (c + i + 1) * ref <= n; ++i) {
		all[text (big (o + i * ref, ref))] = text (big (o + (c + i) * ref, ref));
	}
	return all;
}

std::string
contents (std::filesystem::path const& p)
{
	std::ifstream      f (p, std::ios::binary);
	std::ostringstream s;
	s << f.rdbuf ();
	return s.str ();
}

} // namespace

std::string
active_alternative (std::string const& package)
{
	namespace fs = std::filesystem;
	std::error_code ec;
	const fs::path  root = fs::u8path (package), all = root / "Alternatives";
	if (!fs::is_directory (all, ec)) {
		return "";
	}
	std::map<std::string, std::string> info = properties (contents (root / "Resources" / "ProjectInformation.plist"));
	char                               name[16];
	snprintf (name, sizeof (name), "%03d", atoi (info["ActiveVariant"].c_str ()));
	if (fs::is_regular_file (all / name / "ProjectData", ec)) {
		return (all / name).u8string ();
	}
	std::string first;
	for (fs::directory_iterator i (all, ec), e; !ec && i != e; i.increment (ec)) {
		std::error_code   no;
		const std::string s = i->path ().u8string ();
		if (fs::is_regular_file (i->path () / "ProjectData", no) && (first.empty () || s < first)) {
			first = s;
		}
	}
	return first;
}

std::string
parse (std::string const& data, Project& p)
{
	return Reader (p).run (data);
}

/** where they are in the record, and how many */
static size_t
place_of_settings (std::string const& state, uint32_t& n)
{
	const size_t at = state.find ("GAMETSPP");
	if (at == std::string::npos || at < 4 || at + 12 > state.size ()) {
		return 0;
	}
	Bytes b;
	b.p = (uint8_t const*) state.data ();
	b.n = state.size ();
	n   = b.u32 (at - 4);
	return n && n < 4096 && at + 12 + 4 * (size_t) n <= state.size () ? at + 12 : 0;
}

std::vector<float>
settings_of (Plugin const& p)
{
	std::vector<float> v;
	uint32_t           n = 0;
	const size_t       o = place_of_settings (p.state, n);
	if (o) {
		v.resize (n);
		memcpy (v.data (), p.state.data () + o, n * sizeof (float));
	}
	return v;
}

std::vector<Zone>
zones_of (Plugin const& p, bool kit)
{
	/* the instrument as it is in a file .exs: pieces with a name. 1 is a zone, 3 a sample */
	std::vector<Zone> all;
	if (p.name != "Sampler" && p.name != "Q-Sampler") {
		return all;
	}
	Bytes b;
	b.p = (uint8_t const*) p.state.data ();
	b.n = p.state.size ();
	std::vector<std::string>                 samples;
	int                                      volume = 0, softest = 0, tune = 0;
	std::vector<std::pair<std::string, Zone>> found;
	std::vector<uint32_t>                    which;
	for (size_t i = p.state.find ("TBOS"); i != std::string::npos; i = p.state.find ("TBOS", i + 4)) {
		if (i < 16) {
			continue;
		}
		const size_t a = i - 16;
		if (b.u16 (a) != 0x0101 || b.u8 (a + 2)) {
			continue;
		}
		const int         kind = b.u8 (a + 3) & 15; /* 0x40 is of the projects that were saved with their sounds in one file */
		const std::string name = clean (b.text (i + 4, 64));
		if (kind == 4 && b.u32 (a + 84) == 100 && a + 388 <= b.n) {
			/* a hundred numbers, and then the values of each one */
			for (int k = 0; k < 100; ++k) {
				const int v = (int16_t) b.u16 (a + 188 + 2 * k);
				switch (b.u8 (a + 88 + k)) {
					case 7: volume = v; break;
					case 14: tune += 100 * v; break; /* of all the instrument: semitones and cents */
					case 15: tune += v; break;
					case 90: softest = std::max (-60, std::min (0, v)); break;
					default: break;
				}
			}
		} else if (kind == 3) {
			samples.push_back (name);
		} else if (kind == 1 && a + 180 <= b.n) {
			const size_t o = a + 84;
			Zone         z;
			z.one_shot = b.u8 (o) & 1;
			z.root     = b.u8 (o + 1);
			z.cents    = b.s8 (o + 2) + 100 * b.s8 (a + 164);
			z.gain     = b.s8 (o + 4);
			z.low      = b.u8 (o + 6);
			z.high     = b.u8 (o + 7);
			z.start    = b.u32 (o + 12);
			z.end      = b.u32 (o + 16);
			if (b.u8 (o) & 8 && b.u8 (o + 9) <= b.u8 (o + 10) && b.u8 (o + 10) < 128) {
				z.soft = b.u8 (o + 9);
				z.hard = b.u8 (o + 10);
			}
			z.loop       = b.u8 (o + 33) & 1;
			z.loop_start = b.u32 (o + 20);
			z.loop_end   = b.u32 (o + 24);
			if (z.root < 128 && z.low <= z.high && z.high < 128) {
				found.push_back ({ name, z });
				which.push_back (b.u32 (a + 176));
			}
		}
	}
	const std::string mode = kit ? "OneShot Zone" : "Classic Zone";
	const bool        quick = p.name == "Q-Sampler";
	for (size_t i = 0; i < found.size (); ++i) {
		/* the quick one has a zone for each of its modes */
		if (which[i] < samples.size () && (!quick || found[i].first == mode)) {
			all.push_back (found[i].second);
			all.back ().file     = samples[which[i]];
			all.back ().one_shot = all.back ().one_shot || kit;
			all.back ().gain += volume;
			all.back ().cents += tune;
			all.back ().softest = softest;
		}
	}
	return all;
}

void
put_settings (Plugin& p, std::vector<float> const& v, int channels)
{
	if (p.state.empty ()) {
		std::string s ("UCuA\x02\0\x0e\0\0\0\0\0\0\0\0\0\0\0\x06\0\0\0\x02\0\0\0\x02\0", 28);
		std::string b (408, '\0');
		auto        put = [&b] (size_t o, uint32_t x) { memcpy (&b[o], &x, 4); };
		s += std::string ("\x98\x01\0\0\0\0\0\0", 8);
		put (0x00, 0x128);
		put (0x04, 0x20001);
		put (0x08, 0x12350000);
		b.replace (0x0e, 12, "#default.pst");
		b[0x52] = b[0x53] = 1;
		for (size_t o : { 0x51, 0x54, 0x76, 0x77, 0x9c }) {
			b[o] = (char) channels;
		}
		b.replace (0x78, 10, "Channel EQ");
		b.replace (0x84, 4, "GAME");
		put (0x8c, 0xec);
		b.replace (0x92, 1, "Q");
		put (0x98, 0xec);
		put (0xac, 0xec);
		put (0xb0, 1);
		put (0xb4, 51);
		b.replace (0xb8, 8, "GAMETSPP");
		put (0xc0, 0xec);
		static const float usual[51] = { 0, 0, 20, 2, .71, 1, 75, 0, 1, 1, 100, 0, .6, 1, 250, 0, .3, 1, 750, 0, .3, 1, 2500, 0, .2, 1, 7500, 0, 1, 0, 20000, 4, .71, 0, 1, 12.2, 0, 2, 0, 2, 0, 10, 1, -1, 0, 1, 0, 1, 30, 0, 60 };
		memcpy (&b[0xc4], usual, sizeof (usual));
		b.replace (0x190, 5, std::string ("x8PL\x08", 5));
		p.state = s + b;
	}
	uint32_t     n = 0;
	const size_t o = place_of_settings (p.state, n);
	if (o) {
		memcpy (&p.state[o], v.data (), std::min<size_t> (n, v.size ()) * sizeof (float));
	}
}

std::string
read (std::string const& package, Project& p)
{
	namespace fs = std::filesystem;
	const std::string dir = active_alternative (package);
	if (dir.empty ()) {
		return "This is not a project of Logic Pro X";
	}
	const std::string wrong = parse (contents (fs::u8path (dir) / "ProjectData"), p);
	if (wrong.empty ()) {
		std::map<std::string, std::string> m = properties (contents (fs::u8path (dir) / "MetaData.plist"));
		const std::string                  k = m["SongKey"];
		if (!k.empty ()) {
			p.key = k + (m["SongGenderKey"] == "minor" ? "min" : "maj");
		}
	}
	return wrong;
}

int
key_number (std::string const& k)
{
	static char const* const letters = "FCGDAEB"; /* a fifth from each one to the next */
	char const* const        l       = k.empty () ? 0 : strchr (letters, k[0]);
	if (!l) {
		return 7;
	}
	const bool minor = k.size () > 3 && k.compare (k.size () - 3, 3, "min") == 0;
	int        n     = (int) (l - letters) - 1 - (minor ? 3 : 0);
	if (k.size () > 1 && (k[1] == '#' || k[1] == 'b')) {
		n += k[1] == '#' ? 7 : -7;
	}
	/* more than seven sharps or flats: the same key by its other name */
	n += n > 7 ? -12 : n < -7 ? 12 : 0;
	return (minor ? 23 : 7) + n;
}

/* ---- the palette ---- */

/* as it is on the screen. The first row of the window has the last numbers */
static const uint32_t colors[96] = {
	0xa23919, 0xa15018, 0xa2691a, 0xa28818, 0xa2a319, 0x87a219, 0x6ba419, 0x4fa118, 0x19a42f, 0x19a250, 0x19a26c, 0x19a286,
	0x19a3a3, 0x1987a2, 0x297ca4, 0x346fa9, 0x3c5bad, 0x4141af, 0x523ead, 0x6637a8, 0x7932aa, 0x871aa3, 0xa21aa2, 0xa41a89,
	0x7b351c, 0x7e441e, 0x7c551c, 0x7c6a1d, 0x7c7e1d, 0x697d1c, 0x577c1c, 0x447d1e, 0x1c7d2c, 0x1e7e45, 0x1d7d57, 0x1e7d69,
	0x1e7c7c, 0x1e6b7c, 0x29627f, 0x305a82, 0x354b84, 0x393983, 0x463883, 0x533481, 0x602f81, 0x69207c, 0x7c1f7a, 0x7e1e68,
	0x57291a, 0x56341b, 0x563e1c, 0x564c1b, 0x56561a, 0x4b561a, 0x3e581b, 0x33571a, 0x1b5723, 0x1a5632, 0x1b573e, 0x1a5748,
	0x1b5755, 0x1b4b57, 0x224759, 0x28425b, 0x2a395a, 0x2e2c5b, 0x342d59, 0x3d295a, 0x432758, 0x4a1c54, 0x561c56, 0x551b4b,
	0xc83b0e, 0xc85a0f, 0xc97c10, 0xc8a40e, 0xc9c90f, 0xa5c90f, 0x7fca0e, 0x5bc910, 0x10c92e, 0x0ec958, 0x0fca7d, 0x0fc9a2,
	0x10cac7, 0x0ea4c7, 0x2396cd, 0x3482d2, 0x3d67d5, 0x4542d6, 0x5d40d5, 0x7639d2, 0x8e2ece, 0xa50fc9, 0xc810c8, 0xc413a7,
};

uint32_t
color_of (int n)
{
	return n >= 1 && n <= 96 ? colors[n - 1] : 0;
}

int
nearest_color (uint32_t rgb)
{
	int best = 0, how = INT_MAX;
	for (int i = 0; i < 96; ++i) {
		int d = 0;
		for (int b = 0; b < 24; b += 8) {
			const int x = (int) (rgb >> b & 255) - (int) (colors[i] >> b & 255);
			d += x * x;
		}
		if (d < how) {
			how  = d;
			best = i + 1;
		}
	}
	return best;
}

} // namespace ProjectFile
} // namespace Logic
