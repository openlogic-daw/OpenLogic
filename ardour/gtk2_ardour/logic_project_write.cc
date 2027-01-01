/*
 * OpenLogic - writes projects of Logic Pro (.logicx)
 *
 * The records are those that Logic 13 writes (docs/logicx-campos.md), and what
 * is known of the format besides comes from LogicProFormatWriter, by Jon
 * Kubis (MIT license, https://github.com/jonkubis/LogicProFormatWriter).
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <random>
#include <set>

#include "logic_project_file.h"

/* Nothing of Ardour here either */

namespace Logic {
namespace ProjectFile {

namespace {

const uint32_t event_origin = 38400, region_origin = 34560;
const double   ppq = 960;

/** what a project has: a tag, a header of 24 bytes and the rest */
struct Item {
	std::string tag, head, body;

	uint16_t type () const { return get16 (head, 2); }
	uint32_t index () const { return get32 (head, 4); }
	void     index (uint32_t v) { put32 (head, 4, v); }

	static uint16_t get16 (std::string const& s, size_t o) { return o + 2 <= s.size () ? (uint8_t) s[o] | (uint8_t) s[o + 1] << 8 : 0; }
	static uint32_t get32 (std::string const& s, size_t o) { return get16 (s, o) | (uint32_t) get16 (s, o + 2) << 16; }
	static void     put16 (std::string& s, size_t o, uint32_t v)
	{
		if (o + 2 <= s.size ()) {
			s[o]     = (char) v;
			s[o + 1] = (char) (v >> 8);
		}
	}
	static void put32 (std::string& s, size_t o, uint32_t v)
	{
		put16 (s, o, v);
		put16 (s, o + 2, v >> 16);
	}
	static void put8 (std::string& s, size_t o, int v)
	{
		if (o < s.size ()) {
			s[o] = (char) v;
		}
	}
	uint8_t  u8 (size_t o) const { return o < body.size () ? (uint8_t) body[o] : 0; }
	uint16_t u16 (size_t o) const { return get16 (body, o); }
	uint32_t u32 (size_t o) const { return get32 (body, o); }
	void     p8 (size_t o, int v) { put8 (body, o, v); }
	void     p16 (size_t o, uint32_t v) { put16 (body, o, v); }
	void     p32 (size_t o, uint32_t v) { put32 (body, o, v); }
};

typedef std::vector<Item> Items;

std::string
little (uint32_t v)
{
	std::string s (4, '\0');
	Item::put32 (s, 0, v);
	return s;
}

Items
read_items (std::string const& s, size_t from)
{
	Items all;
	for (size_t o = from; o + 36 <= s.size ();) {
		const uint64_t n = Item::get32 (s, o + 28) | (uint64_t) Item::get32 (s, o + 32) << 32;
		if (n > s.size () - o - 36) {
			break;
		}
		all.push_back ({ std::string ({ s[o + 3], s[o + 2], s[o + 1], s[o] }), s.substr (o + 4, 24), s.substr (o + 36, n) });
		o += 36 + n;
	}
	return all;
}

std::string
to_base64 (std::string const& s)
{
	static char const* const k = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
	std::string              out;
	for (size_t i = 0; i < s.size (); i += 3) {
		const uint32_t v = (uint8_t) s[i] << 16 | (i + 1 < s.size () ? (uint8_t) s[i + 1] : 0) << 8 | (i + 2 < s.size () ? (uint8_t) s[i + 2] : 0);
		out += k[v >> 18];
		out += k[v >> 12 & 63];
		out += i + 1 < s.size () ? k[v >> 6 & 63] : '=';
		out += i + 2 < s.size () ? k[v & 63] : '=';
	}
	return out;
}

/** a name with its length before it, that takes an even number of bytes */
size_t
set_name (std::string& body, size_t at, std::string const& name)
{
	const size_t old = Item::get16 (body, at);
	std::string  s (2, '\0');
	Item::put16 (s, 0, name.size ());
	s += name;
	s.resize ((s.size () + 1) & ~(size_t) 1);
	body.replace (at, std::min (body.size () - at, 2 + old + (old & 1)), s);
	return at + s.size ();
}

std::string
utf16 (std::string const& s)
{
	std::string out;
	for (size_t i = 0; i < s.size ();) {
		const unsigned char c = s[i];
		const int           n = c < 0x80 ? 1 : c < 0xe0 ? 2 : c < 0xf0 ? 3 : 4;
		uint32_t            v = n == 1 ? c : c & (0xff >> (n + 1));
		for (int k = 1; k < n && i + k < s.size (); ++k) {
			v = v << 6 | (s[i + k] & 63);
		}
		i += n;
		auto unit = [&] (uint32_t u) { out += (char) u, out += (char) (u >> 8); };
		if (v > 0xffff) {
			unit (0xd800 + ((v - 0x10000) >> 10));
			unit (0xdc00 + ((v - 0x10000) & 1023));
		} else {
			unit (v);
		}
	}
	return out;
}

/** not in the middle of a letter */
std::string
cut (std::string const& s)
{
	size_t n = std::min<size_t> (s.size (), 120);
	while (n && n < s.size () && ((uint8_t) s[n] & 0xc0) == 0x80) {
		--n;
	}
	return s.substr (0, n);
}

/** the text of a marker, as a Mac writes it */
std::string
rtf (std::string const& s)
{
	std::string const w = utf16 (s);
	std::string       out;
	for (size_t i = 0; i + 1 < w.size (); i += 2) {
		const uint32_t c = Item::get16 (w, i);
		if (c == '\\' || c == '{' || c == '}') {
			out += '\\';
			out += (char) c;
		} else if (c >= 32 && c < 127) {
			out += (char) c;
		} else if (c >= 0xa0 && c < 0x100) {
			char b[8];
			snprintf (b, sizeof (b), "\\'%02x", c);
			out += b;
		} else if (c >= 0x100) {
			out += "\\uc0\\u" + std::to_string (c) + " ";
		}
	}
	return out;
}

uint32_t
level (double db)
{
	return db <= -140 ? 0 : (uint32_t) llrint (std::min (127., 90 * pow (10, db / 40)) * 16777216);
}

double
position (double pan)
{
	return pan <= .5 ? pan * 128 : 64 + (pan - .5) * 126;
}

const std::string end_of_events ("\xf1\0\0\0\xff\xff\xff\x3f\0\0\0\0\0\0\0\0", 16);

class Writer
{
public:
	Writer (std::string const& seed, Project const& p) : _p (p)
	{
		_top = seed.substr (0, 24);
		/* the parts come after the empty project, between two marks */
		Items all = read_items (seed, 24);
		std::string part;
		for (auto& i : all) {
			if (i.tag == "PART") {
				part = i.body;
			} else if (part.empty ()) {
				_r.push_back (i);
			} else {
				_part[part].push_back (i);
			}
		}
	}

	std::string run ();

private:
	enum Type { Audio = 0x40, Aux = 0x42, Inst = 0x43, Mono = 0x44, Bus = 0x45, Main = 0x46, Inputs = 0x49, Outputs = 0x4c };

	typedef std::vector<Item> Strip; /* the channel, and what is in its slots */

	/** a channel that is written, with what is known of it later */
	struct Made {
		Track const* t;
		int          type;
		bool         only_mixer;
		size_t       strip = 0; /* in _strips */
		uint32_t     slot  = 0;
		int          row   = 0; /* in the arrangement, from 1 */
		std::string  id;
		std::vector<Region> plain;       /* what is not in a take folder */
		std::string         row_id;
		int                 first = 0;   /* its row in the Track Alternatives, from 1 */
	};

	/** a take, or a comp, in a folder */
	struct Row {
		bool                comp = false, heard = false;
		int                 number = 0;
		std::vector<Region> regions;
	};
	struct Folder {
		Made*            m;
		double           at, length;
		bool             muted;
		std::vector<Row> rows;
		std::string      events; /* of audio */
	};
	/** what a piece of a file says of its folder */
	struct Place {
		int    number = 0, own = 0, source = 0, comp = 0;
		bool   heard = true;
		double from = 0, to = 0; /* of the song */
	};
	struct Named {
		int      number;
		uint32_t text;
	};
	std::vector<Folder>                        _folders;
	std::map<Track const*, std::vector<Named>> _named; /* the alternatives: the one in use, and the others */
	std::vector<std::pair<double, std::string>> _others;

	double end_of (Region const& r) const;
	void   fold (Made&);
	void   name_alternatives (Items& texts);

	std::string id ()
	{
		std::string s;
		for (int i = 0; i < 16; ++i) {
			s += (char) (_random () & 255);
		}
		s[6] = '\x11';
		s[7] = '\xf2';
		return s;
	}
	static size_t      id_at (Item const& c) { return 0x84 + 4 * c.u16 (0x1a) + 21; }
	static std::string strip_id (Item const& c) { return c.body.size () > 0x90 ? c.body.substr (id_at (c), 16) : std::string (); }
	static bool        is_channel (Item const& e) { return e.tag == "Envi" && e.body.size () > 0xa2 && e.u16 (0x5a) == 4; }
	static size_t      after_name (Item const& e) { return 0xa2 - 2 + e.u16 (0x9e) + (e.u16 (0x9e) & 1); }

	Item& find (char const* tag, int type, uint32_t index)
	{
		for (auto& i : _r) {
			if (i.tag == tag && i.type () == type && i.index () == index) {
				return i;
			}
		}
		return _none;
	}
	Strip& bus (int n)
	{
		for (auto& s : _strips) {
			if (s[0].u8 (4) == Bus && s[0].u8 (6) == n - 1) {
				return s;
			}
		}
		return _strips.front ();
	}
	std::string bus_id (int n)
	{
		/* it gets one of its own when somebody uses it */
		Item& c = bus (n)[0];
		if (!_used.count (n)) {
			_used.insert (n);
			c.body.replace (id_at (c), 16, id ());
		}
		return strip_id (c);
	}
	int count (int type) const
	{
		return std::count_if (_strips.begin (), _strips.end (), [type] (Strip const& s) { return s[0].u8 (4) == type; });
	}

	void timeline ();
	void mixer ();
	void channel (Made&);
	Item audio_unit (Plugin const&, int channels);
	std::vector<int> fill_slots (Strip&, Track const&, bool instrument);
	/** which places are used, and the five more that are always there */
	static std::string flags (std::vector<int> const& places)
	{
		std::string s;
		for (int i = 0; i < (places.empty () ? 0 : places.back () + 1) + 5; ++i) {
			s += little (std::find (places.begin (), places.end (), i) != places.end ());
		}
		return s;
	}
	void sequences ();
	std::string lines (std::vector<Automation> const&) const;
	std::string notes (Region const&) const;
	void files (std::vector<std::pair<double, std::string>>& events);

	Project const&               _p;
	std::string                  _top;
	Items                        _r;
	std::map<std::string, Items> _part;
	std::vector<Strip>           _strips;
	std::vector<Made>            _made;
	std::set<int>                _used;
	Item                         _none;
	std::mt19937                 _random { std::random_device () () };
};

/* ---- tempo, time signature and markers ---- */

void
Writer::timeline ()
{
	Items& r = _r;
	std::string s;
	double      seconds = 0;
	for (size_t i = 0; i < _p.tempos.size (); ++i) {
		Tempo const& t = _p.tempos[i];
		if (i) {
			seconds += (t.at - _p.tempos[i - 1].at) * 60 / _p.tempos[i - 1].bpm;
		}
		std::string e (32, '\0');
		Item::put32 (e, 0, 0x60);
		Item::put32 (e, 4, event_origin + llrint (t.at * ppq));
		e[12] = 0x7f;
		e[15] = i > 0;
		Item::put32 (e, 0x10, llrint (t.bpm * 10000));
		Item::put32 (e, 0x14, 0x88400000);
		/* from an hour, in half milliseconds */
		Item::put32 (e, 0x18, 7200000 + llrint (seconds * 2000));
		s += e;
	}
	std::string m;
	for (size_t i = 1; i < _p.meters.size (); ++i) {
		Meter const& t = _p.meters[i];
		std::string  e (48, '\0');
		Item::put32 (e, 0, 0x30);
		Item::put32 (e, 4, event_origin + llrint (t.at * ppq));
		e[0x0b] = (char) lrint (log2 (t.den));
		e[0x0c] = (char) t.num;
		e[0x0f] = i + 1 == _p.meters.size () ? '\x80' : 0;
		e[0x10] = 0x30;
		e[0x17] = '\x88';
		e[0x18] = (char) (2 * i - 1);
		Item::put32 (e, 0x1c, event_origin + llrint (t.at * ppq));
		e[0x27] = '\x88';
		m += e;
	}
	for (auto& i : r) {
		if (i.tag != "EvSq") {
			continue;
		}
		if (i.u32 (0) == 0x60) {
			i.body = s + end_of_events;
		} else if (i.u32 (0) == 0x30 && i.body.size () >= 96) {
			i.body.resize (80);
			i.p8 (0x0b, lrint (log2 (_p.meters.front ().den)));
			i.p8 (0x0c, _p.meters.front ().num);
			i.p8 (0x3c, key_number (_p.key)); /* the key goes after the first time signature */
			i.p8 (0x0f, m.empty () ? 0x80 : 0);
			i.body += m + end_of_events;
		}
	}
	/* the first tempo is in the song too, where the 120 of the empty one was */
	std::string&      g   = r.front ().body;
	std::string const was = little (1200000), now = little (llrint (_p.tempos.front ().bpm * 10000));
	for (size_t o = 0; (o = g.find (was, o)) != std::string::npos; o += 4) {
		g.replace (o, 4, now);
	}
	if (_p.rate == 44100) {
		Item::put16 (g, 0x11e, 0xe970);
		Item::put16 (g, 0x120, 0xe970);
	}

	Items       texts;
	std::string e;
	for (size_t i = 0; i < _p.markers.size (); ++i) {
		std::string v (48, '\0');
		Item::put32 (v, 0, 0x12);
		Item::put32 (v, 4, event_origin + llrint (_p.markers[i].at * ppq));
		Item::put32 (v, 0x10, (i + 1) * 4);
		v[0x17] = '\x88';
		v[0x1c] = 1;
		v[0x27] = '\x88';
		e += v;
		Item         t = _part["text"].at (1);
		const size_t k = t.body.rfind ("\\cf2 ");
		if (k != std::string::npos) {
			t.body = t.body.substr (0, k + 5) + rtf (_p.markers[i].name) + "}";
		}
		t.p32 (0, t.body.size ());
		t.p32 (0x14, t.body.size ());
		Item::put16 (t.head, 6, (i + 1) * 4);
		texts.push_back (t);
	}
	find ("EvSq", 0x16, 0x40000).body = e + end_of_events;
	name_alternatives (texts);
	if (!texts.empty ()) {
		texts.insert (texts.begin (), _part["text"].at (0));
		for (size_t i = r.size (); i-- > 0;) {
			if (r[i].tag == "GenM") {
				r.insert (r.begin () + i + 1, texts.begin (), texts.end ());
				break;
			}
		}
	}
}

/* ---- the Mixer ---- */

/** its sends and its plug-ins. @return the place of each one */
std::vector<int>
Writer::fill_slots (Strip& s, Track const& t, bool instrument)
{
	const int        monos = count (Mono);
	std::vector<int> places;
	s.resize (1);
	auto put = [&] (Item i, int place) {
		Item::put16 (i.head, 14, place);
		places.push_back (place);
		s.push_back (i);
	};
	int n = 0;
	for (auto const& q : t.sends) {
		if (n > 7) {
			break;
		}
		Item i = _part["send"].at (0);
		i.p16 (6, n);
		i.p8 (0x10, q.mode == Send::PostPan);
		i.p8 (0x12, q.mode == Send::PreFader);
		i.p8 (0x13, q.off);
		i.p16 (0x14, q.bus + monos - 1);
		i.p32 (0x18, level (q.level));
		i.body.replace (0x2c, 16, id ());
		i.body.replace (0x3c, 16, bus_id (q.bus));
		put (i, n++);
	}
	int place = 1 + std::max (1, n), fx = 0, notes = 0;
	for (auto const& q : t.plugins) {
		Item  i;
		Items one = read_items (q.state, 0);
		if (one.size () == 1 && one[0].tag == "AuCU" && one[0].body.size () > 0x90) {
			i = one[0];
		} else if (q.code.size () == 4 && q.maker.size () == 4) {
			i = audio_unit (q, instrument || t.stereo || t.kind != Track::Audio ? 2 : 1);
		} else {
			continue;
		}
		/* the instrument is the first one of its channel */
		if (instrument && !fx && !q.instrument && !q.notes) {
			++fx;
			++place;
		}
		i.p16 (6, q.notes ? notes++ : fx++);
		i.p8 (0x70, q.off);
		put (i, place++);
	}
	if (!places.empty ()) {
		put (_part["send"].at (1), std::max (8, place));
	}
	return places;
}

/** one that does not come with Logic: who it is, and its preset */
Item
Writer::audio_unit (Plugin const& p, int channels)
{
	Item        i = _part["effect"].at (0);
	std::string name (p.name.substr (0, 11)), x;
	name.resize (12);
	auto code = [] (std::string const& c) { return std::string ({ c[3], c[2], c[1], c[0] }); };
	auto number = [] (std::string const& c) {
		uint32_t v = 0;
		for (unsigned char k : c) {
			v = v << 8 | k;
		}
		return std::to_string (v);
	};
	i.body += name + code (p.maker) + code (p.type) + code (p.code);
	i.body.resize (0xac);
	for (size_t o = 0x0c; o < 0x50; ++o) {
		i.p8 (o, 0); /* the name of a setting */
	}
	x = "<?xml version=\"1.0\" encoding=\"UTF-8\"?>\n<!DOCTYPE plist PUBLIC \"-//Apple//DTD PLIST 1.0//EN\" \"http://www.apple.com/DTDs/PropertyList-1.0.dtd\">\n<plist version=\"1.0\">\n<dict>\n";
	for (auto const& d : p.settings) {
		x += "\t<key>" + d.first + "</key>\n\t<data>\n\t" + to_base64 (d.second) + "\n\t</data>\n";
	}
	x += "\t<key>manufacturer</key>\n\t<integer>" + number (p.maker) + "</integer>\n\t<key>name</key>\n\t<string>Untitled</string>\n\t<key>subtype</key>\n\t<integer>" + number (p.code)
	     + "</integer>\n\t<key>type</key>\n\t<integer>" + number (p.type) + "</integer>\n\t<key>version</key>\n\t<integer>0</integer>\n</dict>\n</plist>\n";
	/* as Logic 13 writes it. What is not in its place, Logic takes as if it was not there */
	const size_t size = (x.size () + 2 + 3) / 4 * 4;
	x.resize (size);
	for (size_t o = 0x90; o < 0xac; ++o) {
		i.p8 (o, 0);
	}
	i.p32 (0, 0x1a8);
	for (size_t o : { 0x51, 0x54, 0x76, 0x77, 0x9c, 0xaa }) {
		i.p8 (o, channels);
	}
	i.p8 (0x9d, channels == 2 ? 2 : 0);
	i.p32 (0x94, 1);
	i.p32 (0x98, size);
	i.body.replace (0xa6, 4, "46ia");
	i.body += x + id () + std::string (4, '\0');
	return i;
}

void
Writer::channel (Made& m)
{
	Track const&           t      = *m.t;
	Strip&                 s      = _strips[m.strip];
	const bool             stereo = m.type != Audio || t.stereo;
	const int              pairs = count (Outputs), inputs = count (Inputs);
	std::vector<int> const places = fill_slots (s, t, m.type == Inst);

	Item&             c = s[0];
	const std::string none (16, '\0'), stereo_out ("\xee\0\0\0\0\0\x80\0\x80\x0c\0\0\0\0\0\0", 16), first_input ("\xee\0\0\0\0\0\x80\0\x80\x01\0\0\0\0\0\0", 16);
	m.id = id ();
	const int   slots = places.empty () ? 0 : places.back () + 1;
	std::string tail  = flags (places);
	tail += '\xff';
	tail += m.id;
	tail += t.output > 0 ? bus_id (t.output) : t.output == Track::ToNothing ? none : stereo_out;
	tail += m.type == Aux && t.bus > 0 ? bus_id (t.bus) : m.type == Audio && !stereo ? first_input : none;
	c.body.resize (0x84);
	c.body += tail;
	c.p16 (0x1a, slots);
	c.p8 (0x18, 1);
	c.p8 (0x19, 1);
	c.p8 (0x4e, stereo ? 0xd7 : 0xd3);
	c.p8 (0x56, stereo);
	c.p8 (0x7b, stereo ? 2 : 1);
	c.p16 (0x5c, t.output > 0 ? t.output + pairs - 1 : t.output == Track::ToNothing ? 0xffff : 0);
	c.p16 (0x5e, m.type == Aux && t.bus > 0 ? t.bus + inputs - 1 : m.type == Audio && !stereo ? 0 : 0xffff);
	const uint32_t v = level (t.volume);
	c.p32 (0x74, v);
	c.p8 (0x55, v >> 24);
	c.p8 (0x59, lrint (position (t.pan)));
	c.p8 (0x58, t.solo);
	c.p8 (0x5a, t.muted);
	c.p8 (0x6e, 0);
}

void
Writer::mixer ()
{
	/* the second list of channels is that of the project */
	size_t from = 0, to;
	int    lists = 0;
	for (size_t i = 0; i < _r.size (); ++i) {
		if (_r[i].tag == "AuCn" && ++lists == 2) {
			from = i;
			break;
		}
	}
	for (to = from + 1; to < _r.size () && _r[to].tag != "AuCn"; ++to) {
		if (_r[to].tag == "AuCO") {
			_strips.push_back (Strip ());
		}
		_strips.back ().push_back (_r[to]);
	}
	/* those that the project already uses: the metronome, the browser… */
	std::set<std::string> taken;
	for (auto const& e : _r) {
		if (is_channel (e)) {
			taken.insert (e.body.substr (after_name (e) + 287, 16));
		}
	}
	for (int type : { Audio, Aux, Inst, Main }) {
		size_t want = 0;
		for (auto const& m : _made) {
			want += m.type == type;
		}
		/* free ones first, and then copies after the last */
		std::vector<size_t> all;
		size_t              last = 0;
		auto look = [&] () {
			all.clear ();
			for (size_t i = 0; i < _strips.size (); ++i) {
				if (_strips[i][0].u8 (4) == type) {
					last = i;
					if (!taken.count (strip_id (_strips[i][0]))) {
						all.push_back (i);
					}
				}
			}
		};
		look ();
		while (all.size () < want) {
			Strip s (1, type == Main ? _part["folder strip"].at (0) : _strips[last][0]);
			s[0].body.replace (id_at (s[0]), 16, id ());
			_strips.insert (_strips.begin () + last + 1, s);
			look ();
		}
		int  n = 0;
		char b[16];
		for (auto& s : _strips) {
			if (s[0].u8 (4) == type) {
				s[0].p16 (6, n++);
				if (type != Main) {
					snprintf (b, sizeof (b), "%s %d", type == Audio ? "Audio" : type == Aux ? "Aux" : "Inst", n);
					std::string name (b);
					name.resize (15);
					s[0].body.replace (0x3d, 15, name);
				}
			}
		}
	}
	/* all of them are there: their places do not change any more */
	for (int type : { Audio, Aux, Inst, Main }) {
		std::vector<size_t> all;
		for (size_t i = 0; i < _strips.size (); ++i) {
			if (_strips[i][0].u8 (4) == type && !taken.count (strip_id (_strips[i][0]))) {
				all.push_back (i);
			}
		}
		size_t n = 0;
		for (auto& m : _made) {
			if (m.type == type) {
				m.strip = all[n++];
			}
		}
	}
	int folder = 0, inside = 0, depth = 0;
	for (auto& m : _made) {
		channel (m);
		/* what is in a folder says its number */
		if (m.type == Main) {
			inside = ++folder;
			depth  = m.t->depth;
		} else if (inside && !m.only_mixer && m.t->depth > depth) {
			_strips[m.strip][0].p8 (0x6e, inside);
		} else {
			inside = 0;
		}
	}
	for (auto& s : _strips) {
		Item& c = s[0];
		if (c.u8 (4) == Outputs && !c.u8 (6)) {
			for (auto const& t : _p.tracks) {
				if (t.kind == Track::StereoOut) {
					c.p32 (0x74, level (t.volume));
					c.p8 (0x55, level (t.volume) >> 24);
					c.p8 (0x5a, t.muted);
					if (t.plugins.empty ()) {
						continue;
					}
					Track only;
					only.plugins                  = t.plugins;
					std::vector<int> const places = fill_slots (s, only, false);
					if (!places.empty ()) {
						const std::string rest = s[0].body.substr (id_at (s[0]) - 1);
						s[0].body.resize (0x84);
						s[0].body += flags (places) + rest;
						s[0].p16 (0x1a, places.back () + 1);
					}
				}
			}
		} else if (c.u8 (4) == Main && !c.u8 (6)) {
			c.p32 (0x74, level (_p.master));
			c.p8 (0x55, level (_p.master) >> 24);
		}
	}
	/* their order is their number */
	Items out;
	std::map<std::string, size_t> number;
	for (size_t i = 0; i < _strips.size (); ++i) {
		number[strip_id (_strips[i][0])] = i + 1;
		for (auto x : _strips[i]) {
			Item::put16 (x.head, 10, i);
			out.push_back (x);
		}
	}
	Item& l = _r[from];
	l.p16 (0x1a, _strips.size () - 1);
	l.p16 (0x1c, count (Audio));
	l.p16 (0x20, count (Aux));
	l.p16 (0x22, count (Inst));
	l.p16 (0x28, count (Main));
	l.body.resize (0x80);
	for (size_t i = 0; i < _strips.size (); ++i) {
		l.body += little (i > 0);
	}
	_r.erase (_r.begin () + from + 1, _r.begin () + to);
	_r.insert (_r.begin () + from + 1, out.begin (), out.end ());

	/* the objects with their names */
	Items    names;
	uint32_t slot  = 0x54;
	int      audio = 0, place = 0;
	for (auto& m : _made) {
		Item e = _part[m.type == Audio ? "audio" : m.type == Aux ? "aux" : m.type == Inst ? "instrument" : "folder"].at (0);
		m.slot = slot += 4;
		e.index (slot << 16);
		e.p32 (0x10, slot);
		e.p32 (0x18, m.t->group > 0 && m.t->group <= 32 ? 1u << (m.t->group - 1) : 0);
		e.p8 (0x2d, m.only_mixer ? 0 : m.type == Inst ? 1 : 2);
		e.p8 (0x50, 0);
		e.p16 (0x52, 9 + 0x42 * place);
		if (m.t->color > 0) {
			e.p8 (0x9b, m.t->color);
		}
		const size_t a = set_name (e.body, 0x9e, cut (m.t->name));
		if (m.t->icon > 0) {
			e.p16 (0x94, m.t->icon);
		}
		if (m.t->note_in >= 0) {
			e.p8 (0x60, 0x80);
			e.p8 (0x62, m.t->note_in);
			e.p8 (0x63, m.t->note_out);
		}
		e.p16 (a, number[m.id]);
		e.p8 (a + 3, m.type == Audio ? audio++ : 0xff);
		if (m.t->flex) {
			const int f = m.t->flex;
			e.p8 (a + 242, f);
			e.p8 (a + 243, f == Track::Polyphonic ? m.t->flex_automatic : f == Track::Monophonic || f == Track::Speed ? 0 : f == Track::Tempophone ? 2 : 3);
			e.p8 (a + 244, f);
			for (int i = 0; i < 3; ++i) {
				e.p32 (a + 246 + 4 * i, f == Track::Monophonic ? 0 : m.t->flex_values[i]);
			}
			if (f == Track::Monophonic) {
				e.p8 (0x9a, ((uint8_t) e.body[0x9a] & ~0x20) | (m.t->flex_values[0] ? 0 : 0x20));
			}
		}
		e.body.replace (a + 287, 16, m.id);
		names.push_back (e);
		++place;
		/* without this, Logic does not know the values of the plug-ins that move */
		for (auto const& a : m.t->automation) {
			const bool off = a.what == Automation::Bypass || a.what == Automation::SendMute;
			if ((!off && a.what != Automation::PluginValue) || a.points.empty () || a.index > (a.what == Automation::SendMute ? 11 : 255) || a.plugin > (off ? 15 : 29)) {
				continue;
			}
			Item v;
			v.tag  = "AuEv";
			v.head = std::string ("\x01\0\0\0\0\0\xff\xff\xff\xff\0\0\0\0\0\0\0\0\x02\0\0\0\x02\0", 24);
			v.body.assign (52, '\0');
			Item::put16 (v.head, 10, off ? 0x50 : 0x51 + a.plugin);
			Item::put16 (v.head, 14, a.what == Automation::SendMute ? 72 + a.index : off ? 56 + a.plugin : a.index);
			const uint32_t most = off ? 1 : 127;
			const uint32_t now  = std::max (0., std::min (1., a.points.front ().value)) * most * 16777216;
			v.p32 (0x00, now);
			v.p32 (0x08, most << 24);
			v.p32 (0x0c, now);
			v.p32 (0x14, event_origin);
			v.p32 (0x1c, 0x3fffffff);
			v.p32 (0x28, 0x7fffffff);
			v.p32 (0x2c, 3);
			v.p32 (0x30, now);
			names.push_back (v);
		}
	}
	size_t at = 0;
	for (size_t i = 0; i < _r.size (); ++i) {
		if (is_channel (_r[i])) {
			const size_t a = after_name (_r[i]);
			auto         n = number.find (_r[i].body.substr (a + 287, 16));
			if (n != number.end ()) {
				_r[i].p16 (a, n->second);
			}
		}
		if (_r[i].tag == "Envi") {
			at = i + 1;
		}
	}
	_r.insert (_r.begin () + at, names.begin (), names.end ());
	Item::put32 (_r.front ().body, 0x5c, slot << 16);
	if ((_p.varispeed || _p.speed != 1) && _r.front ().body.size () > 0x1cc) {
		std::string& b = _r.front ().body;
		const float  x = _p.speed;
		uint32_t     v;
		memcpy (&v, &x, 4);
		Item::put8 (b, 0x1c3, _p.varispeed);
		Item::put32 (b, 0x1c4, v);
		Item::put8 (b, 0x1c8, _p.varispeed);
		Item::put8 (b, 0x1c9, _p.speed_mode);
	}
}

/* ---- what is played ---- */

std::string
Writer::lines (std::vector<Automation> const& all) const
{
	struct Event {
		double   at;
		int      what;
		uint32_t value;
		bool     node;
		int      where; /* 0 the channel, and then its plug-ins */
	};
	std::vector<Event> v;
	for (auto const& a : all) {
		const int what = a.what == Automation::Volume ? 7 : a.what == Automation::Pan ? 10 : a.what == Automation::Mute ? 9 : a.what == Automation::SendLevel ? 28 + a.index : a.what == Automation::Bypass && a.plugin < 16 ? 56 + a.plugin : a.what == Automation::SendMute && a.index < 12 ? 72 + a.index : a.what == Automation::PluginValue && a.index < 256 && a.plugin < 30 ? a.index : -1;
		const int where = a.what == Automation::PluginValue ? a.plugin + 1 : 0;
		if (what < 0) {
			continue;
		}
		for (auto const& q : a.points) {
			v.push_back ({ q.at, what, where ? (uint32_t) llrint (std::max (0., std::min (1., q.value)) * 127 * 16777216) : what == 10 ? (uint32_t) llrint (position (q.value) * 16777216) : what == 9 || a.what == Automation::Bypass || a.what == Automation::SendMute ? (q.value > .5 ? 1u << 24 : 0) : level (q.value), q.node, where });
		}
	}
	std::stable_sort (v.begin (), v.end (), [] (Event const& a, Event const& b) { return a.at < b.at; });
	std::string s;
	for (auto const& i : v) {
		const double t = std::max (0., i.at) * ppq, whole = floor (t);
		std::string  e (16, '\0');
		e[0] = (char) (0x50 + i.where);
		Item::put16 (e, 2, std::min (65535., (t - whole) * 65536));
		Item::put32 (e, 4, event_origin + (uint32_t) whole);
		Item::put32 (e, 8, i.value);
		e[12] = (char) i.what;
		e[15] = i.node ? 0 : 0x40;
		s += e;
	}
	return s + end_of_events;
}

std::string
Writer::notes (Region const& r) const
{
	std::vector<std::pair<double, std::string>> v;
	auto when = [] (std::string& e, double at) {
		const double t = at * ppq, whole = floor (t);
		Item::put16 (e, 2, std::min (65535., (t - whole) * 65536));
		Item::put32 (e, 4, event_origin + (uint32_t) whole);
	};
	for (auto const& c : r.controls) {
		std::string e (16, '\0');
		e[0] = (char) c.status;
		when (e, c.at);
		e[0x0b] = (char) c.data2;
		e[0x0c] = (char) c.data1;
		v.push_back ({ c.at, e });
	}
	for (auto const& n : r.notes) {
		std::string e (32, '\0');
		e[0] = (char) (0x90 | (n.channel & 15));
		when (e, n.at);
		e[0x0b] = (char) n.velocity;
		e[0x0c] = (char) std::max (0, std::min (127, n.pitch - r.shift));
		e[0x0f] = 1;
		e[0x10] = 0x40;
		e[0x17] = '\x89';
		const double t = n.length * ppq, whole = floor (t);
		Item::put16 (e, 0x1a, std::min (65535., (t - whole) * 65536));
		Item::put32 (e, 0x1c, (uint32_t) whole);
		v.push_back ({ n.at, e });
	}
	std::stable_sort (v.begin (), v.end (), [] (std::pair<double, std::string> const& a, std::pair<double, std::string> const& b) { return a.first < b.first; });
	std::string s;
	for (size_t i = 0; i < v.size (); ++i) {
		if (i + 1 == v.size () && (uint8_t) v[i].second[0] < 0xa0) {
			v[i].second[0x0f] |= '\x80';
		}
		s += v[i].second;
	}
	return s + end_of_events;
}

/** the names of the alternatives are texts, numbered after those of the markers */
void
Writer::name_alternatives (Items& texts)
{
	for (auto const& t : _p.tracks) {
		if (t.alternatives.empty ()) {
			continue;
		}
		std::vector<std::string> names = { t.alternative };
		for (auto const& l : t.alternatives) {
			names.push_back (l.name);
		}
		std::set<int> taken;
		auto          letter = [] (std::string const& n) { return n.size () == 1 && n[0] >= 'A' && n[0] <= 'Z' ? n[0] - 'A' + 1 : 0; };
		for (auto const& n : names) {
			taken.insert (letter (n));
		}
		std::set<int> used;
		int           next = 1;
		for (auto const& n : names) {
			int k = letter (n);
			if (!k || !used.insert (k).second) {
				while (taken.count (next) || used.count (next)) {
					++next;
				}
				used.insert (k = next);
			}
			const uint32_t text = (texts.size () + 1) * 4;
			Item           i    = _part["text"].at (0);
			i.body              = i.body.substr (0, 0x62) + (n.empty () ? std::string (1, (char) ('A' + (k - 1) % 26)) : n) + std::string (1, '\0');
			i.body.resize (i.body.size () + (i.body.size () & 1), '\0');
			i.p32 (0, i.body.size ());
			i.p32 (0x14, i.body.size ());
			i.p8 (0x1b, 1);
			Item::put16 (i.head, 6, text);
			texts.push_back (i);
			_named[&t].push_back ({ k, text });
		}
	}
}

/** quarter notes */
double
Writer::end_of (Region const& r) const
{
	return r.at + std::max (r.length, 1 / ppq);
}

/** Logic has the takes in folders, and here they are all along the track: there is a folder
 * where they lie over each other */
void
Writer::fold (Made& m)
{
	Track const& t = *m.t;
	m.plain        = t.regions;
	std::vector<std::pair<double, double>> spans;
	for (auto const& l : t.takes) {
		for (auto const& r : l.regions) {
			spans.push_back ({ r.at, end_of (r) });
		}
	}
	std::sort (spans.begin (), spans.end ());
	std::vector<std::pair<double, double>> joined;
	for (auto const& i : spans) {
		if (!joined.empty () && i.first < joined.back ().second - 1e-3) {
			joined.back ().second = std::max (joined.back ().second, i.second);
		} else {
			joined.push_back (i);
		}
	}
	auto same = [] (Region const& a, Region const& b) {
		return a.audio == b.audio && fabs (a.at - b.at) < 1e-3 && (a.audio ? a.file == b.file && llabs (a.start - b.start) < 4 && llabs (a.frames - b.frames) < 4
		                                                                   : a.notes.size () == b.notes.size () && std::equal (a.notes.begin (), a.notes.end (), b.notes.begin (), [] (Note const& x, Note const& y) { return x.pitch == y.pitch && fabs (x.at - y.at) < 1e-3; }));
	};
	for (auto const& span : joined) {
		auto   in = [&] (Region const& r) { return r.at >= span.first - 1e-3 && r.at < span.second - 1e-3; };
		Folder f  = { &m, span.first, span.second - span.first, false, {}, "" };
		Row    comp;
		comp.comp = comp.heard = true;
		for (auto const& r : m.plain) {
			if (in (r)) {
				comp.regions.push_back (r);
			}
		}
		int n = 0;
		for (auto const& l : t.takes) {
			Row w;
			w.comp = l.comp;
			for (auto const& r : l.regions) {
				if (in (r)) {
					w.regions.push_back (r);
				}
			}
			if (!w.regions.empty ()) {
				const int said = l.name.compare (0, 5, "Take ") == 0 ? atoi (l.name.c_str () + 5) : 0;
				++n;
				w.number = w.comp ? 0 : said > 0 ? said : n;
				f.rows.push_back (w);
			}
		}
		if (f.rows.size () < 2 && comp.regions.size () == 1 && !f.rows.empty () && same (comp.regions[0], f.rows[0].regions[0])) {
			continue; /* only the one that is heard */
		}
		std::stable_partition (f.rows.begin (), f.rows.end (), [] (Row const& w) { return !w.comp; });
		bool found = false;
		for (auto& w : f.rows) {
			if (!found && w.regions.size () == comp.regions.size () && std::equal (w.regions.begin (), w.regions.end (), comp.regions.begin (), same)) {
				w.regions = comp.regions; /* with its gain and its fades */
				w.heard = found = true;
			}
		}
		if (comp.regions.empty ()) {
			f.muted           = true;
			f.rows[0].heard   = true;
		} else if (!found) {
			f.rows.push_back (comp);
		}
		f.muted = f.muted || std::all_of (comp.regions.begin (), comp.regions.end (), [] (Region const& r) { return r.muted; });
		m.plain.erase (std::remove_if (m.plain.begin (), m.plain.end (), in), m.plain.end ());
		_folders.push_back (f);
	}
}

void
Writer::files (std::vector<std::pair<double, std::string>>& events)
{
	Items               bin;
	std::map<int, int>  number, pieces; /* of the files that are used */
	std::map<int, std::pair<size_t, size_t>> count_at; /* where each one says how many pieces it has */
	auto piece_of = [&] (Made const& m, Region const& r, int row, Place const* pl) -> std::string {
			if (!r.audio || r.file < 0 || r.file >= (int) _p.files.size ()) {
				return std::string ();
			}
			File const& f = _p.files[r.file];
			if (!number.count (r.file)) {
				const int k      = number.size ();
				number[r.file]   = k;
				Item         i   = _part["file"].at (0);
				const size_t old = i.u16 (8);
				std::string  w   = utf16 (f.name), n (2, '\0');
				Item::put16 (n, 0, w.size () / 2);
				i.body.replace (8, 2 + 2 * old, n + w);
				i.index (k << 18);
				const size_t e = i.body.find ("EVAW");
				if (e == std::string::npos || e < 0x32) {
					return std::string ();
				}
				i.p32 (e - 0x32, f.size);
				i.p32 (e + 0x08, f.offset);
				i.p32 (e + 0x0c, f.frames);
				i.p32 (e + 0x14, f.rate);
				i.p16 (e + 0x18, f.channels);
				i.p16 (e + 0x1a, f.bits);
				i.p16 (e + 0x38, f.channels);
				i.p32 (e + 0x4a, 0);
				count_at[r.file] = { bin.size (), i.body.find ("LFUA") + 0x1fc };
				bin.push_back (i);
			}
			const int k = number[r.file], piece = pieces[r.file]++;
			bin[count_at[r.file].first].p16 (count_at[r.file].second, piece + 1); /* Logic forgets those that are not counted */
			Item      i = _part["piece"].at (0);
			i.index (k << 18);
			Item::put16 (i.head, 10, piece);
			Item::put16 (i.head, 8, 0);
			if (m.t->color > 0) {
				i.p8 (3, m.t->color); /* a region here has the color of its track */
			}
			i.p32 (0x06, r.start);
			i.p32 (0x16, r.frames);
			const size_t a = i.body.find (_part["piece id"].at (0).body);
			if (a != std::string::npos) {
				i.body.replace (a, 16, id ());
			}
			const size_t tail = set_name (i.body, 0x4a, cut (r.name));
			if (pl && tail + 0x72 <= i.body.size ()) {
				/* it is in a take folder */
				i.p16 (4, pl->number | 0x1000 | (pl->comp ? 0x8000 : 0) | (pl->heard ? 0 : 0x200));
				i.p8 (tail + 0x21, 1);
				i.p32 (tail + 0x6a, pl->source);
				i.p32 (tail + 0x6e, pl->own);
				if (pl->comp) {
					i.p32 (tail + 0x30, pl->comp);
					i.p32 (tail + 0x36, event_origin + llrint (pl->from * ppq));
					i.p32 (tail + 0x3e, event_origin + llrint (pl->to * ppq));
				}
			}
			bin.push_back (i);

			std::string e = _part["audio event"].at (0).body;
			Item::put32 (e, 0x28, piece);
			Item::put32 (e, 0x2c, k * 4);
			const long tenths = lrint (std::max (-60., std::min (30., r.gain)) * 10);
			long       whole = lrint (tenths / 10.), part = tenths - whole * 10;
			Item::put8 (e, 0x34, whole);
			Item::put8 (e, 0x30, ((uint8_t) e[0x30] & ~31) | (part & 31));
			auto ms = [&] (size_t o, double v) {
				const uint32_t x = std::max (0., v);
				Item::put16 (e, o, x);
				Item::put8 (e, o + 2, x >> 16);
			};
			ms (0x4c, r.fade_in);
			ms (0x48, r.fade_out);
			Item::put8 (e, 0x35, r.shift);
			Item::put8 (e, 0x4f, r.curve_in);
			Item::put8 (e, 0x4b, r.curve_out);
			if (r.cross > 0) {
				ms (0x48, r.cross);
				Item::put8 (e, 0x43, 5);
			}
			if (r.cross_in) {
				Item::put8 (e, 0x42, (uint8_t) e[0x42] | 0x80);
			}
			Item::put32 (e, 0x0c, r.muted | (r.looped ? 0x200 : 0) | (pl && !pl->heard ? 0x10 : 0));
			if (r.looped && r.loop > 0) {
				Item::put32 (e, 0x1c, llrint (r.loop * ppq));
			}
			const double t = r.at * ppq, w = floor (t);
			Item::put16 (e, 2, std::min (65535., (t - w) * 65536));
			Item::put32 (e, 4, region_origin + (uint32_t) w);
			Item::put32 (e, 0x10, m.slot);
			Item::put16 (e, 0x14, row);
			if (!r.flex.empty ()) {
				Item::put8 (e, 0x0e, 1);
				Item::put8 (e, 0x0f, 0xa0);
				Item::put8 (e, 0x30, (uint8_t) e[0x30] | 0x80);
			}
			for (auto const& x : r.flex) {
				std::string  v (80, '\0');
				auto         real = [&v] (size_t o, float f) {
					uint32_t u;
					memcpy (&u, &f, 4);
					Item::put32 (v, o, u);
				};
				const double tick = x.heard * ppq, whole_tick = floor (tick);
				Item::put32 (v, 0, (uint32_t) (int32_t) x.at);
				Item::put8 (v, 5, x.note ? 0x40 : 0);
				Item::put8 (v, 7, 0xaa);
				Item::put16 (v, 0x0a, std::min (65535., (tick - whole_tick) * 65536));
				Item::put32 (v, 0x0c, (uint32_t) (int32_t) whole_tick);
				for (size_t o = 0x17; o < 80; o += 16) {
					Item::put8 (v, o, 0x88);
				}
				if (x.note) {
					Item::put32 (v, 0x10, x.length);
					Item::put16 (v, 0x14, (uint16_t) (int16_t) lrint (x.gain * 10));
					real (0x20, x.change);
					real (0x28, x.pitch);
					real (0x30, x.vibrato);
					real (0x40, x.drift_in);
					real (0x48, x.formant);
					real (0x4c, x.drift_out);
					if (x.glide[2]) {
						Item::put8 (v, 5, 0x60);
						for (int k = 0; k < 3; ++k) {
							const int block = std::max (0, std::min (65535, (x.glide[k] + 32) / 64));
							Item::put8 (v, 0x25 + 16 * k, block >> 8);
							Item::put8 (v, 0x26 + 16 * k, block & 255);
						}
					}
				}
				e += v;
			}
			return e;
	};
	for (auto& m : _made) {
		if (m.only_mixer) {
			continue;
		}
		const size_t before = _folders.size ();
		fold (m);
		for (auto const& r : m.plain) {
			const std::string e = r.audio ? piece_of (m, r, m.row, 0) : std::string ();
			if (!e.empty ()) {
				events.push_back ({ r.at, e });
			}
		}
		for (size_t n = before; n < _folders.size (); ++n) {
			Folder&                                     f = _folders[n];
			std::vector<std::pair<double, std::string>> in;
			int                                         comps = 0;
			for (size_t k = 0; k < f.rows.size (); ++k) {
				Row const& w = f.rows[k];
				comps += w.comp;
				for (auto r : w.regions) {
					if (!r.audio) {
						continue;
					}
					Place q;
					q.heard = w.heard;
					q.own   = w.comp ? 0 : k + 1;
					q.comp  = w.comp ? comps : 0;
					q.from  = r.at;
					q.to    = end_of (r);
					q.number = w.number;
					/* which take a piece of a comp was cut from */
					for (size_t z = 0; w.comp && z < f.rows.size (); ++z) {
						for (auto const& o : f.rows[z].regions) {
							if (!f.rows[z].comp && !q.source && o.file == r.file && o.at < q.to && end_of (o) > q.from) {
								q.source = z + 1;
								q.number = f.rows[z].number;
							}
						}
					}
					r.at -= f.at;
					r.muted = false; /* the folder is */
					const std::string e = piece_of (m, r, k + 1, &q);
					if (!e.empty ()) {
						in.push_back ({ r.at, e });
					}
				}
			}
			std::stable_sort (in.begin (), in.end (), [] (std::pair<double, std::string> const& a, std::pair<double, std::string> const& b) { return a.first < b.first; });
			for (auto const& e : in) {
				f.events += e.second;
			}
		}
		for (size_t k = 0; k < m.t->alternatives.size (); ++k) {
			for (auto const& r : m.t->alternatives[k].regions) {
				const std::string e = r.audio ? piece_of (m, r, m.first + k, 0) : std::string ();
				if (!e.empty ()) {
					_others.push_back ({ r.at, e });
				}
			}
		}
	}
	for (size_t i = 0; i < _r.size (); ++i) {
		if (_r[i].tag == "Styl") {
			/* a file, and all of its pieces */
			std::stable_sort (bin.begin (), bin.end (), [] (Item const& a, Item const& b) { return a.index () < b.index (); });
			_r.insert (_r.begin () + i, bin.begin (), bin.end ());
			break;
		}
	}
}

void
Writer::sequences ()
{
	Items rows, all, seqs, others;
	Item  master;
	for (auto const& i : _r) {
		if (i.tag == "Trak" && !i.body.empty () && i.type () == 0x17) {
			if (i.index () == 0x40000 && i.u8 (0) == 3) {
				master = i;
			} else if (i.index () == 0x80000 && i.u32 (8) <= 0x54) {
				all.push_back (i);
			}
		}
	}
	/* a sequence for the automation of each channel, and one of the Stereo Out */
	Items const empty = _part["sequence"];
	uint32_t    next  = 5;
	std::string root;
	Items       channels;
	int         n = 0;
	auto lane = [&] (uint32_t slot, std::vector<Automation> const& a) {
		for (auto i : empty) {
			i.index (next << 18);
			if (i.tag == "EvSq") {
				i.body = lines (a);
			}
			seqs.push_back (i);
		}
		std::string e = _part["lane event"].at (0).body;
		Item::put32 (e, 0x10, slot);
		Item::put32 (e, 0x20, next * 4);
		int row = channels.size ();
		if (slot == 0x50) {
			for (size_t k = 0; k < all.size (); ++k) {
				row = all[k].u32 (8) == 0x50 ? _made.size () + k + 1 : row;
			}
		}
		Item::put16 (e, 0x14, row);
		root += e;
		++next;
	};
	for (auto& m : _made) {
		Item r = _part["channel row"].at (0);
		r.p32 (8, m.slot);
		r.body.replace (0x18, 16, id ());
		channels.push_back (r);
		lane (m.slot, m.t->automation);
		if (!m.only_mixer) {
			m.row = ++n;
			Item w = _part["row"].at (0);
			w.p32 (8, m.slot);
			w.p8 (2, 0); /* 1 is the selected one */
			w.p8 (0x0e, m.t->depth);
			w.p8 (0x28, 0);
			w.p8 (0x2b, 0);
			m.row_id = id ();
			w.body.replace (0x18, 16, m.row_id);
			auto named = _named.find (m.t);
			if (named != _named.end ()) {
				w.p16 (0x0c, named->second[0].number);
				w.p32 (0x34, named->second[0].text);
				m.first = others.size () + 1;
				for (size_t k = 1; k < named->second.size (); ++k) {
					Item o = _part["row"].at (0);
					o.p32 (8, m.slot);
					o.p8 (2, 0x14);
					o.p16 (0x0c, named->second[k].number);
					o.p32 (0x34, named->second[k].text);
					o.p8 (0x2b, 0x18);
					o.body.replace (0x18, 16, m.row_id);
					others.push_back (o);
				}
			}
			rows.push_back (w);
		}
	}
	std::vector<Automation> out;
	for (auto const& t : _p.tracks) {
		if (t.kind == Track::StereoOut) {
			out = t.automation;
		}
	}
	lane (0x50, out);
	channels.insert (channels.end (), all.begin (), all.end ());
	rows.push_back (master);

	std::vector<std::pair<double, std::string>> events;
	files (events);
	/* @p parent: the sequence it is in */
	auto notes_of = [&] (Made const& m, Region const& r, int row, uint32_t off, uint32_t parent) {
			for (auto i : _part["region"]) {
				i.index (next << 18);
				if (i.tag == "MSeq") {
					const size_t a = set_name (i.body, 0x10, cut (r.name));
					i.p32 (a + 0x3c, llrint (r.length * ppq));
					if (a + 0xdc <= i.body.size ()) {
						i.p32 (a + 0xcc, m.slot);
						i.p16 (a + 0xd4, (uint16_t) -row);
						i.p32 (a + 0xd8, parent * 4);
					}
					if (m.t->color > 0) {
						i.p8 (a + 9, m.t->color);
					}
				} else if (i.tag == "EvSq") {
					i.body = notes (r);
				}
				seqs.push_back (i);
			}
			std::string  e = _part["region event"].at (0).body;
			const double t = r.at * ppq, w = floor (t);
			Item::put16 (e, 2, std::min (65535., (t - w) * 65536));
			Item::put32 (e, 4, region_origin + (uint32_t) w);
			Item::put32 (e, 0x0c, 0x400 | r.muted | (r.looped ? 0x200 : 0) | off);
			if (r.looped && r.loop > 0) {
				Item::put32 (e, 0x1c, llrint (r.loop * ppq));
			}
			Item::put32 (e, 0x10, m.slot);
			Item::put16 (e, 0x14, row);
			Item::put32 (e, 0x20, next * 4);
			Item::put8 (e, 0x35, r.shift);
			++next;
			return e;
	};
	for (auto const& m : _made) {
		if (m.only_mixer) {
			continue;
		}
		for (auto const& r : m.plain) {
			if (!r.audio) {
				events.push_back ({ r.at, notes_of (m, r, m.row, 0, 1) });
			}
		}
		for (size_t k = 0; k < m.t->alternatives.size (); ++k) {
			for (auto const& r : m.t->alternatives[k].regions) {
				if (!r.audio) {
					_others.push_back ({ r.at, notes_of (m, r, m.first + k, 0, 3) });
				}
			}
		}
	}
	/* the takes: a sequence whose tracks are they */
	for (auto& f : _folders) {
		std::vector<std::pair<double, std::string>> in;
		uint32_t                                    own = next;
		for (auto const& w : f.rows) {
			own += std::count_if (w.regions.begin (), w.regions.end (), [] (Region const& r) { return !r.audio; });
		}
		const bool midi = own > next;
		for (size_t k = 0; k < f.rows.size (); ++k) {
			for (auto r : f.rows[k].regions) {
				if (!r.audio) {
					r.at -= f.at;
					r.muted = false;
					in.push_back ({ r.at, notes_of (*f.m, r, k + 1, f.rows[k].heard ? 0 : 0x10, own) });
				}
			}
		}
		std::stable_sort (in.begin (), in.end (), [] (std::pair<double, std::string> const& a, std::pair<double, std::string> const& b) { return a.first < b.first; });
		for (auto const& e : in) {
			f.events += e.second;
		}
		for (auto i : _part["region"]) {
			i.index (next << 18);
			if (i.tag == "MSeq") {
				const size_t a = set_name (i.body, 0x10, cut (f.m->t->name));
				i.p32 (a + 0x3c, llrint (f.length * ppq));
				i.p32 (a + 10, 60 * f.rows.size ());
				if (f.m->t->color > 0) {
					i.p8 (a + 9, f.m->t->color);
				}
				if (a + 0xfc <= i.body.size ()) {
					i.p32 (a + 0xcc, f.m->slot);
					i.p16 (a + 0xd4, (uint16_t) -f.m->row);
					i.p32 (a + 0xd8, 4);
					/* what makes it one of takes, and not a common folder: as Logic writes it */
					i.p8 (a + 0x08, midi ? 0 : 0x20);
					i.p8 (a + 0x44, midi ? 0x22 : 0x42);
					i.p8 (a + 0x7b, 0x54);
					i.p16 (a + 0x7e, midi ? 0x400 : 0x10);
					i.p8 (a + 0xc0, !midi);
					i.p8 (a + 0xd2, 1);
					i.p8 (a + 0xfa, 1);
				}
			} else if (i.tag == "EvSq") {
				i.body = f.events + end_of_events;
			} else if (i.tag == "Trak") {
				for (size_t k = 0; k < f.rows.size (); ++k) {
					Row const& w = f.rows[k];
					Item       o = _part["row"].at (0);
					o.index (next << 18);
					Item::put32 (o.head, 14, k);
					o.p8 (0, w.comp ? 6 : 1);
					o.p8 (2, 0x14);
					o.p8 (3, w.heard ? 0 : 8);
					o.p32 (8, f.m->slot);
					o.body.replace (0x18, 16, id ());
					o.p8 (0x28, w.comp || midi ? 2 : 0);
					o.p8 (0x2b, w.heard ? 4 : 0);
					o.p32 (0x2c, 0);
					o.p32 (0x30, 0);
					o.p32 (0x34, 0);
					o.p8 (0x38, 0xff);
					seqs.push_back (o);
				}
			}
			seqs.push_back (i);
		}
		std::string  e = _part["region event"].at (0).body;
		const double t = f.at * ppq, w = floor (t);
		Item::put16 (e, 2, std::min (65535., (t - w) * 65536));
		Item::put32 (e, 4, region_origin + (uint32_t) w);
		Item::put32 (e, 0x0c, 0x200000 | (uint32_t) f.muted | (f.m->t->takes_open ? 0x100 : 0));
		Item::put32 (e, 0x10, f.m->slot);
		Item::put16 (e, 0x14, f.m->row);
		Item::put32 (e, 0x20, next * 4);
		events.push_back ({ f.at, e });
		++next;
	}
	std::stable_sort (events.begin (), events.end (), [] (std::pair<double, std::string> const& a, std::pair<double, std::string> const& b) { return a.first < b.first; });
	std::string play;
	for (auto const& e : events) {
		play += e.second;
	}

	auto fill = [&] (uint32_t index, Items v, std::string const& e) {
		for (size_t i = 0; i < v.size (); ++i) {
			v[i].index (index);
			Item::put32 (v[i].head, 14, i);
		}
		for (size_t i = 0; i < _r.size (); ++i) {
			if (_r[i].tag == "MSeq" && _r[i].type () == 0x17 && _r[i].index () == index) {
				size_t k = i + 1;
				while (k < _r.size () && _r[k].tag == "Trak" && !_r[k].body.empty ()) {
					++k;
				}
				_r.erase (_r.begin () + i + 1, _r.begin () + k);
				_r.insert (_r.begin () + i + 1, v.begin (), v.end ());
				break;
			}
		}
		find ("EvSq", 0x17, index).body = e + end_of_events;
	};
	/* the height of the list: without it, the ones that do not fit are not seen */
	auto height = [&] (uint32_t index, size_t n) {
		Item& list = find ("MSeq", 0x17, index);
		list.p32 (0x12 + list.u16 (0x10) + (list.u16 (0x10) & 1) + 10, 60 * n);
	};
	height (0x40000, rows.size ());
	/* here, the automation of those that do not fit goes to another channel */
	height (0x80000, channels.size ());
	fill (0x40000, rows, play);
	fill (0x80000, channels, root);
	if (!others.empty ()) {
		std::stable_sort (_others.begin (), _others.end (), [] (std::pair<double, std::string> const& a, std::pair<double, std::string> const& b) { return a.first < b.first; });
		std::string e;
		for (auto const& i : _others) {
			e += i.second;
		}
		height (0xc0000, others.size ());
		fill (0xc0000, others, e);
	}

	size_t a = 0;
	while (a < _r.size () && !(_r[a].type () == 0x17 && _r[a].index () == 5 << 18)) {
		++a;
	}
	size_t b = a;
	while (b < _r.size () && _r[b].type () == 0x17) {
		++b;
	}
	_r.erase (_r.begin () + a, _r.begin () + b);
	_r.insert (_r.begin () + a, seqs.begin (), seqs.end ());
}

std::string
Writer::run ()
{
	if (_r.empty () || _part.empty () || _p.tempos.empty () || _p.meters.empty ()) {
		return "";
	}
	auto add = [&] (Track const& t, bool only) {
		const int type = t.kind == Track::Audio ? Audio : t.kind == Track::Instrument ? Inst : t.kind == Track::Aux ? Aux : t.kind == Track::Folder ? Main : 0;
		if (type) {
			Made m;
			m.t          = &t;
			m.type       = type;
			m.only_mixer = only;
			_made.push_back (m);
		}
	};
	for (auto const& t : _p.tracks) {
		add (t, false);
	}
	for (auto const& t : _p.auxes) {
		add (t, true);
	}
	/* the tracks of the empty one leave */
	_r.erase (std::remove_if (_r.begin (), _r.end (), [] (Item const& i) { return i.tag == "Envi" && i.index () >= 0x580000; }), _r.end ());
	timeline ();
	mixer ();
	sequences ();

	std::string out = _top;
	for (auto const& i : _r) {
		out += std::string ({ i.tag[3], i.tag[2], i.tag[1], i.tag[0] });
		out += i.head;
		out += little (i.body.size ()) + little (0);
		out += i.body;
	}
	return out;
}

} // namespace

std::string
compose (std::string const& seed, Project const& p)
{
	return Writer (seed, p).run ();
}

} // namespace ProjectFile
} // namespace Logic
