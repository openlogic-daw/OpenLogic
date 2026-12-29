/*
 * OpenLogic - the sounds of Logic Pro that the user has in a folder of this computer
 *
 * The folder is the library that Logic keeps (Apple Loops, Patches, Samples...).
 * Its packs are in Application Support/Package Definitions: a property list for
 * each one, with its name and its files. Nothing of it comes with the program.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <functional>
#include <map>
#include <set>
#include <thread>

#include <cmath>
#include <sndfile.h>
#include <rubberband/RubberBandStretcher.h>

#include <glib/gstdio.h>
#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include "pbd/compose.h"

#include "ardour/audiofilesource.h"
#include "ardour/filesystem_paths.h"

#include "logic_movie_reader.h"
#include "logic_samples.h"

#include "pbd/i18n.h"

using namespace ARDOUR;

namespace Logic {

/* ---- property lists, in their binary form ---- */

/** only what the definitions of the packs have: names, numbers and one list */
class PropertyListFile
{
public:
	/** @p d: all of the file */
	PropertyListFile (std::string const& d)
		: _d (d)
	{
		if (_d.size () < 40 || _d.compare (0, 8, "bplist00")) {
			return;
		}
		const size_t t = _d.size () - 32;
		_offset_size   = (uint8_t) _d[t + 6];
		_ref_size      = (uint8_t) _d[t + 7];
		_count         = number (t + 8, 8);
		const uint64_t top = number (t + 16, 8);
		_table             = number (t + 24, 8);
		if (!_offset_size || _offset_size > 8 || !_ref_size || _ref_size > 8 || _table >= t || _count > (t - _table) / _offset_size || top >= _count) {
			return;
		}
		_keys = dictionary (top);
		auto o = _keys.find ("$objects");
		if (o != _keys.end ()) {
			_objects = refs (o->second);
		}
	}

	/** of what Logic writes in its sounds: the names below @p kind, as "Source" or "Genres" */
	std::vector<std::string> tags (std::string const& kind) const
	{
		std::vector<std::string> v;
		auto                     top = _keys.find ("$top");
		if (top == _keys.end ()) {
			return v;
		}
		for (auto const& root : dictionary (top->second)) {
			const Dictionary r = archived (archive (root.second));
			auto             t = r.find ("Taggings");
			if (t == r.end ()) {
				continue;
			}
			const Dictionary all = archived (t->second);
			auto             k   = all.find (kind);
			if (k == all.end ()) {
				continue;
			}
			for (uint64_t i : archived_list (k->second)) {
				const Dictionary one = archived (i);
				auto             l   = one.find ("MASKTagLabel");
				if (l != one.end ()) {
					const std::string s = archived_text (l->second);
					if (!s.empty ()) {
						v.push_back (s);
					}
				}
			}
		}
		return v;
	}

	std::string string (std::string const& key) const
	{
		auto i = _keys.find (key);
		return i == _keys.end () ? std::string () : text (i->second);
	}

	uint64_t integer (std::string const& key) const
	{
		auto i = _keys.find (key);
		if (i == _keys.end ()) {
			return 0;
		}
		const size_t o = offset (i->second);
		return o < _d.size () && ((uint8_t) _d[o] >> 4) == 1 ? number (o + 1, 1 << ((uint8_t) _d[o] & 15)) : 0;
	}

	std::vector<std::string> list (std::string const& key) const
	{
		std::vector<std::string> v;
		auto                     i = _keys.find (key);
		if (i != _keys.end ()) {
			for (uint64_t k : refs (i->second)) {
				v.push_back (text (k));
			}
		}
		return v;
	}

private:
	typedef std::map<std::string, uint64_t> Dictionary;

	std::vector<uint64_t> refs (uint64_t object) const
	{
		std::vector<uint64_t> v;
		size_t                at;
		const uint64_t        n = length (offset (object), 0xa, at);
		if (n <= _count && at + n * _ref_size <= _d.size ()) {
			for (uint64_t k = 0; k < n; ++k) {
				v.push_back (number (at + k * _ref_size, _ref_size));
			}
		}
		return v;
	}

	Dictionary dictionary (uint64_t object) const
	{
		Dictionary     v;
		size_t         at;
		const uint64_t n = length (offset (object), 0xd, at);
		if (n <= _count && at + 2 * n * _ref_size <= _d.size ()) {
			for (uint64_t i = 0; i < n; ++i) {
				v[text (number (at + i * _ref_size, _ref_size))] = number (at + (n + i) * _ref_size, _ref_size);
			}
		}
		return v;
	}

	/* an archive of objects: each one says the number of others in a list */
	uint64_t archive (uint64_t object) const
	{
		const size_t o = offset (object);
		if (o >= _d.size () || (uint8_t) _d[o] >> 4 != 8) {
			return object;
		}
		const uint64_t n = number (o + 1, ((uint8_t) _d[o] & 15) + 1);
		return n < _objects.size () ? _objects[n] : _count;
	}

	std::vector<uint64_t> archived_list (uint64_t object, char const* key = "NS.objects") const
	{
		std::vector<uint64_t> v;
		const Dictionary      d = dictionary (object);
		auto                  i = d.find (key);
		if (i != d.end ()) {
			for (uint64_t k : refs (i->second)) {
				v.push_back (archive (k));
			}
		}
		return v;
	}

	Dictionary archived (uint64_t object) const
	{
		const std::vector<uint64_t> k = archived_list (object, "NS.keys"), o = archived_list (object);
		Dictionary                  v;
		if (k.empty ()) {
			/* an object of its own class, with its fields */
			for (auto const& i : dictionary (object)) {
				v[i.first] = archive (i.second);
			}
			return v;
		}
		for (size_t i = 0; i < k.size () && i < o.size (); ++i) {
			v[archived_text (k[i])] = o[i];
		}
		return v;
	}

	std::string archived_text (uint64_t object) const
	{
		const std::string s = text (object);
		if (s.empty ()) {
			const Dictionary d = dictionary (object);
			auto             i = d.find ("NS.string");
			if (i != d.end ()) {
				return text (archive (i->second));
			}
		}
		return s;
	}

	uint64_t number (size_t at, size_t size) const
	{
		uint64_t v = 0;
		for (size_t i = 0; i < size && at + i < _d.size (); ++i) {
			v = v << 8 | (uint8_t) _d[at + i];
		}
		return v;
	}

	size_t offset (uint64_t object) const
	{
		return object < _count ? number (_table + object * _offset_size, _offset_size) : _d.size ();
	}

	/** how many things an object of @p kind has, and where they begin */
	uint64_t length (size_t o, int kind, size_t& at) const
	{
		at = o + 1;
		if (o >= _d.size () || (uint8_t) _d[o] >> 4 != kind) {
			return 0;
		}
		uint64_t n = (uint8_t) _d[o] & 15;
		if (n == 15 && at < _d.size ()) {
			const size_t s = 1 << ((uint8_t) _d[at] & 15);
			n              = number (at + 1, s);
			at += 1 + s;
		}
		return n;
	}

	std::string text (uint64_t object) const
	{
		const size_t   o = offset (object);
		size_t         at;
		const uint64_t a = length (o, 5, at);
		if (a) {
			return at + a <= _d.size () ? _d.substr (at, a) : std::string ();
		}
		const uint64_t w = length (o, 6, at);
		if (!w || w > _d.size () || at + 2 * w > _d.size ()) {
			return std::string ();
		}
		std::vector<gunichar2> u;
		for (uint64_t i = 0; i < w; ++i) {
			u.push_back ((gunichar2) number (at + 2 * i, 2));
		}
		std::string s;
		if (gchar* c = g_utf16_to_utf8 (&u[0], u.size (), 0, 0, 0)) {
			s = c;
			g_free (c);
		}
		return s;
	}

	std::string                     _d;
	size_t                          _offset_size = 0, _ref_size = 0;
	uint64_t                        _count = 0, _table = 0;
	Dictionary                      _keys;
	std::vector<uint64_t>           _objects;
};

/* ---- parts of a sound file ---- */

static uint64_t
big (unsigned char const* p, int n)
{
	uint64_t v = 0;
	while (n--) {
		v = v << 8 | *p++;
	}
	return v;
}

/** goes through the chunks of an AIFF, WAV or CAF. @p f reads what it wants of
 * each one, and returns false to stop */
static void
chunks (std::string const& path, std::function<bool (std::string const&, uint64_t, FILE*)> f)
{
	FILE* in = g_fopen (path.c_str (), "rb");
	if (!in) {
		return;
	}
	unsigned char h[12];
	if (fread (h, 1, 12, in) == 12) {
		const bool caf = !memcmp (h, "caff", 4), wav = !memcmp (h, "RIFF", 4);
		if (caf || wav || !memcmp (h, "FORM", 4)) {
			int64_t at = caf ? 8 : 12;
			while (!_fseeki64 (in, at, SEEK_SET) && fread (h, 1, caf ? 12 : 8, in) == (size_t) (caf ? 12 : 8)) {
				const int64_t n = caf ? (int64_t) big (h + 4, 8) : wav ? (int64_t) (h[4] | h[5] << 8 | h[6] << 16 | (uint32_t) h[7] << 24) : (int64_t) big (h + 4, 4);
				at += caf ? 12 : 8;
				/* one without size is the last */
				if (!f (std::string ((char*) h, 4), n < 0 ? 0 : n, in) || n < 0) {
					break;
				}
				at += n + (caf ? 0 : n & 1);
			}
		}
	}
	fclose (in);
}

/** what Logic has written in a sound. Most of the samples are pieces of an
 * instrument, and only those with the mark "Sample" are in its Browser.
 * @return false for the pieces */
static bool
read_tags (Sample& s)
{
	static const unsigned char tags[4] = { 0x04, 0x07, 0x20, 0x18 }, loop[4] = { 0x29, 0x81, 0x92, 0x73 };
	bool                       sample  = false;
	chunks (s.path, [&] (std::string const& id, uint64_t n, FILE* f) {
		if ((id != "uuid" && id != "adLD") || n < 20 || n > 1000000) {
			return true;
		}
		std::string d (n, 0);
		if (fread (&d[0], 1, n, f) != n) {
			return true;
		}
		if (id == "uuid" && !memcmp (d.data (), loop, 4)) {
			/* pairs of texts, after how many there are */
			std::vector<std::string> v;
			for (size_t i = 20; i < d.size ();) {
				const size_t e = std::min (d.find ('\0', i), d.size ());
				v.push_back (d.substr (i, e - i));
				i = e + 1;
			}
			for (size_t i = 0; i + 1 < v.size (); i += 2) {
				if (v[i] == "beat count") {
					s.beats = atoi (v[i + 1].c_str ());
				} else if (v[i] == "key signature") {
					s.key = v[i + 1] + s.key;
				} else if (v[i] == "key type" && v[i + 1] == "minor") {
					s.key += "m";
				}
			}
			return true;
		}
		const size_t p = d.find ("bplist00");
		if ((id == "uuid" && memcmp (d.data (), tags, 4)) || p == std::string::npos) {
			return true;
		}
		const PropertyListFile l (d.substr (p));
		s.tags   = l.tags ("Source");
		s.genres = l.tags ("Genres");
		for (auto const& t : l.tags ("Content Type")) {
			sample = sample || t == "Sample";
			s.type = t == "MIDI Loop" ? Sample::Midi : t == "Pattern Loop" ? Sample::Pattern : t == "Generative Instrument Loop" ? Sample::Player : s.type;
		}
		return true;
	});
	return sample;
}

/* ---- the library ---- */

static char const* const definitions = "Application Support/Package Definitions";

bool
is_logic_library (std::string const& dir)
{
	return Glib::file_test (Glib::build_filename (dir, definitions), Glib::FILE_TEST_IS_DIR);
}

static std::vector<std::string>
names_in (std::string const& dir)
{
	std::vector<std::string> v;
	try {
		Glib::Dir d (dir);
		v.assign (d.begin (), d.end ());
	} catch (Glib::Error const&) {
	}
	std::sort (v.begin (), v.end ());
	return v;
}

static void
find_sounds (std::string const& dir, bool loops, std::vector<Sample>& to)
{
	for (auto const& n : names_in (dir)) {
		const std::string p = Glib::build_filename (dir, n);
		if (AudioFileSource::safe_audio_file_extension (n)) {
			to.push_back ({ n.substr (0, n.rfind ('.')), p, dir, loops });
		} else if (n.find ('.') == std::string::npos && Glib::file_test (p, Glib::FILE_TEST_IS_DIR)) {
			find_sounds (p, loops, to);
		}
	}
}

static std::string
joined (std::vector<std::string> const& v)
{
	std::string s;
	for (auto const& i : v) {
		s += (s.empty () ? "" : "|") + i;
	}
	return s;
}

static std::vector<std::string>
parted (std::string const& s, char by)
{
	std::vector<std::string> v;
	for (size_t i = 0; i <= s.size ();) {
		const size_t e = std::min (s.find (by, i), s.size ());
		v.push_back (s.substr (i, e - i));
		i = e + 1;
	}
	if (v.size () == 1 && v[0].empty ()) {
		v.clear ();
	}
	return v;
}

/** The sounds that the Browser of Logic has. What they say is read once, and
 * kept in the cache: it is in seven thousand files */
void
logic_library_samples (std::string const& dir, std::vector<Sample>& to)
{
	std::vector<Sample> all;
	find_sounds (Glib::build_filename (dir, "Apple Loops"), true, all);
	find_sounds (Glib::build_filename (dir, "Samples"), false, all);

	char code[40];
	snprintf (code, sizeof (code), "logic-library-%08x.txt", g_str_hash (dir.c_str ()));
	const std::string                               index = Glib::build_filename (user_cache_directory (), code), first = "OpenLogic sounds 1";
	std::map<std::string, std::vector<std::string> > known_ones;
	try {
		const std::vector<std::string> lines = parted (Glib::file_get_contents (index), '\n');
		if (!lines.empty () && lines[0] == first) {
			for (auto const& l : lines) {
				std::vector<std::string> f = parted (l, '\t');
				if (f.size () == 7) {
					known_ones[f[0]] = f;
				}
			}
		}
	} catch (Glib::Error const&) {
		/* the first time */
	}

	std::vector<char>   good (all.size (), 0);
	std::vector<size_t> unread;
	for (size_t i = 0; i < all.size (); ++i) {
		auto k = known_ones.find (all[i].path.substr (dir.size ()));
		if (k == known_ones.end ()) {
			unread.push_back (i);
			continue;
		}
		std::vector<std::string> const& f = k->second;
		good[i]                           = f[1] == "1";
		all[i].type                       = (Sample::Type) (int) std::max (0, std::min (3, atoi (f[2].c_str ())));
		all[i].tags                       = parted (f[3], '|');
		all[i].genres                     = parted (f[4], '|');
		all[i].key                        = f[5];
		all[i].beats                      = atoi (f[6].c_str ());
	}
	if (!unread.empty ()) {
		std::atomic<size_t>      next (0);
		std::vector<std::thread> threads;
		for (int t = 0; t < 8; ++t) {
			threads.push_back (std::thread ([&] () {
				for (size_t n; (n = next++) < unread.size ();) {
					const size_t i = unread[n];
					/* in Apple Loops, all of them are */
					const bool sample = read_tags (all[i]);
					good[i]           = all[i].loop || sample;
				}
			}));
		}
		for (auto& t : threads) {
			t.join ();
		}
	}
	if (!unread.empty () || known_ones.size () != all.size ()) {
		std::string s = first + "\n";
		for (size_t i = 0; i < all.size (); ++i) {
			Sample const& k = all[i];
			s += string_compose ("%1\t%2\t%3\t%4\t%5\t%6\t%7\n", k.path.substr (dir.size ()), good[i] ? 1 : 0, (int) k.type, joined (k.tags), joined (k.genres), k.key, k.beats);
		}
		g_mkdir_with_parents (user_cache_directory ().c_str (), 0755);
		g_file_set_contents (index.c_str (), s.data (), s.size (), 0);
	}
	for (size_t i = 0; i < all.size (); ++i) {
		if (good[i]) {
			to.push_back (all[i]);
		}
	}
}

/** where each pack is in the window of Logic, in the same order, and what it says below */
static struct {
	char const *id, *section, *kind;
} const known[] = {
	{ "0056_afrobeats", N_("Sound Packs"), N_("Afrobeats Pack") },
	{ "0055_moderngarage", N_("Sound Packs"), N_("Modern Garage Pack") },
	{ "0047_dancefloor_drumbass", N_("Sound Packs"), N_("Drum and Bass Pack") },
	{ "0045_modularmelodies", N_("Sound Packs"), N_("Synthesizer Pack") },
	{ "0040_vocalloops", N_("Sound Packs"), N_("Vocal Pack") },
	{ "0030_chiptune", N_("Sound Packs"), N_("Chiptune Pack") },
	{ "0035_beattape", N_("Sound Packs"), N_("Hip Hop Pack") },
	{ "0038_vintagebreaks", N_("Sound Packs"), N_("Breakbeat Pack") },
	{ "0022_ultimate808s", N_("Sound Packs"), N_("Hip Hop Pack") },
	{ "0006_reggaetonpop", N_("Sound Packs"), N_("Reggaeton Pop Pack") },
	{ "0024_modernambient", N_("Sound Packs"), N_("Modern Ambient Pack") },
	{ "0016_newdisco", N_("Sound Packs"), N_("Nu-Disco Pack") },
	{ "", N_("Sound Packs"), N_("Sound Pack") },
	{ "apc0014_sergiogeorge", N_("Artist and Producer Packs"), N_("Producer Pack") },
	{ "apc", N_("Artist and Producer Packs"), N_("Producer Pack") },
	{ "0034_mellotron", N_("Instrument Packs"), N_("Synthesizer Pack") },
	{ "ecp", N_("Essentials and Compatibility Packs"), N_("Essentials Pack") },
};
static const int n_known = sizeof (known) / sizeof (known[0]), unknown_pack = 12;

static int
place_of (std::string const& id)
{
	for (int i = 0; i < n_known; ++i) {
		if (*known[i].id && !id.compare (0, strlen (known[i].id), known[i].id)) {
			return i;
		}
	}
	return unknown_pack;
}

static bool
ends (std::string const& s, char const* with)
{
	const size_t n = strlen (with);
	return s.size () >= n && !s.compare (s.size () - n, n, with);
}

/** "./Patches/Audio/Aux/A.patch" in this computer: Windows has no folder that is called Aux */
static std::string
local_path (std::string const& dir, std::string s)
{
	if (!s.compare (0, 2, "./")) {
		s.erase (0, 2);
	}
	const std::string::size_type a = s.find ("/Aux/");
	if (a != std::string::npos) {
		s.insert (a + 1, "_");
	}
	std::replace (s.begin (), s.end (), '/', G_DIR_SEPARATOR);
	return Glib::build_filename (dir, s);
}

std::vector<Pack>
logic_library_packs (std::string const& dir, std::vector<Sample> const& all)
{
	/* how a path is written can change, but not its letters */
	std::map<std::string, Sample const*> there;
	for (auto const& s : all) {
		there[Glib::ustring (s.path).casefold ()] = &s;
	}

	std::vector<std::pair<int, Pack> > found;
	std::map<std::string, int>         owners;
	const std::string                  from = Glib::build_filename (dir, definitions);
	for (auto const& n : names_in (from)) {
		if (!ends (n, ".plist")) {
			continue;
		}
		const std::string      file = Glib::build_filename (from, n);
		std::string            d;
		try {
			d = Glib::file_get_contents (file);
		} catch (Glib::Error const&) {
			continue;
		}
		const PropertyListFile l (d);
		const int              k = place_of (l.string ("Bundle Identifier"));
		Pack                   p;
		p.name    = l.string ("Bundle Name");
		p.section = _(known[k].section);
		p.kind    = _(known[k].kind);
		p.path    = file;
		p.bytes   = l.integer ("InstalledSize");
		p.logic   = true;
		if (p.name.empty ()) {
			continue;
		}
		for (char const* c : { ".png", ".jpg" }) {
			const std::string i = Glib::build_filename (dir, "Covers", p.name + c);
			if (p.cover.empty () && Glib::file_test (i, Glib::FILE_TEST_EXISTS)) {
				p.cover = i;
			}
		}
		std::vector<std::string> demos;
		for (auto const& f : l.list ("FileChecks")) {
			const std::string path = local_path (dir, f);
			p.all.push_back (path);
			++owners[path];
			auto s = there.find (Glib::ustring (path).casefold ());
			if (s != there.end ()) {
				p.files.push_back (s->second->path);
				++(s->second->loop ? p.loops : p.shots);
			} else if (ends (f, ".patch")) {
				++(f.find ("/Patches/Instrument/") != std::string::npos ? p.instruments : p.effects);
				demos.push_back (Glib::build_filename (path, "prelisten.caf"));
			} else if (ends (f, ".logicx")) {
				++p.grids;
			} else if (f.find ("/Plug-In Settings/") != std::string::npos) {
				++p.settings;
			} else if (f.find ("/Impulse Responses/") != std::string::npos) {
				++p.spaces;
			}
		}
		/* loops say more of a pack than a single drum */
		for (auto const& f : p.files) {
			auto s = there.find (Glib::ustring (f).casefold ());
			if (s->second->loop) {
				p.previews.push_back (f);
			}
		}
		if (p.previews.empty ()) {
			p.previews = demos.empty () ? p.files : demos;
		}
		found.push_back ({ k, p });
	}
	std::stable_sort (found.begin (), found.end (), [] (std::pair<int, Pack> const& a, std::pair<int, Pack> const& b) { return a.first < b.first; });

	std::vector<Pack> v;
	for (auto& f : found) {
		Pack& p = f.second;
		/* what other packs use stays when this one is removed */
		p.all.erase (std::remove_if (p.all.begin (), p.all.end (), [&owners] (std::string const& s) { return owners[s] > 1; }), p.all.end ());
		p.all.push_back (p.path);
		v.push_back (p);
	}
	return v;
}

/* ---- AAC ---- */

/** the sound of a CAF with AAC as a file that Windows knows how to read. @return
 * false if it is of another kind */
static bool
write_adts (std::string const& caf, std::string const& to, int64_t& valid, int64_t& priming, uint32_t& channels)
{
	static const int rates[] = { 96000, 88200, 64000, 48000, 44100, 32000, 24000, 22050, 16000, 12000, 11025, 8000 };
	std::string      table, data;
	double           rate = 0;
	channels              = 0;
	chunks (caf, [&] (std::string const& id, uint64_t n, FILE* f) {
		if (id == "desc" && n >= 32) {
			unsigned char d[32];
			if (fread (d, 1, 32, f) != 32 || memcmp (d + 8, "aac ", 4)) {
				return false;
			}
			const uint64_t r = big (d, 8);
			memcpy (&rate, &r, 8);
			channels = big (d + 24, 4);
		} else if ((id == "pakt" || id == "data") && channels) {
			if (!n) {
				/* until the end */
				const int64_t here = _ftelli64 (f);
				_fseeki64 (f, 0, SEEK_END);
				n = _ftelli64 (f) - here;
				_fseeki64 (f, here, SEEK_SET);
			}
			if (n > 500000000) {
				return false;
			}
			std::string& s = id == "pakt" ? table : data;
			s.resize (n);
			return fread (&s[0], 1, n, f) == n;
		}
		return true;
	});
	int index = -1;
	for (int i = 0; i < 12; ++i) {
		index = rates[i] == (int) rate ? i : index;
	}
	if (index < 0 || channels < 1 || channels > 6 || table.size () < 24 || data.size () < 5) {
		return false;
	}
	unsigned char const* t = (unsigned char const*) table.data ();
	const uint64_t       n = big (t, 8);
	valid                  = big (t + 8, 8);
	priming                = big (t + 16, 4);
	FILE* out = g_fopen (to.c_str (), "wb");
	if (!out) {
		return false;
	}
	bool   ok = true;
	size_t at = 24, from = 4;
	for (uint64_t i = 0; ok && i < n; ++i) {
		size_t size = 0;
		for (bool more = true; more && at < table.size (); ++at) {
			size = size << 7 | (t[at] & 127);
			more = t[at] & 128;
		}
		const size_t        l    = size + 7;
		const unsigned char h[7] = { 0xff, 0xf1, (unsigned char) (1 << 6 | index << 2 | channels >> 2), (unsigned char) ((channels & 3) << 6 | l >> 11), (unsigned char) (l >> 3 & 255), (unsigned char) ((l & 7) << 5 | 31), 0xfc };
		ok = size && l < 8192 && from + size <= data.size () && fwrite (h, 1, 7, out) == 7 && fwrite (data.data () + from, 1, size, out) == size;
		from += size;
	}
	return !fclose (out) && ok && n;
}

/** The same file with only the parts that make it sound. libsndfile gets lost
 * among all those that Logic adds: of a fifth of the Apple Lossless, and of some
 * others, nothing or not all is read */
static bool
write_plain (std::string const& from, std::string const& to, bool caf, bool lossless)
{
	const std::vector<std::string>     all_parts = caf ? std::vector<std::string> { "desc", "kuki", "pakt", "data" } : std::vector<std::string> { "FVER", "COMM", "SSND" };
	std::map<std::string, std::string> parts;
	chunks (from, [&parts, &all_parts] (std::string const& id, uint64_t n, FILE* f) {
		if (std::find (all_parts.begin (), all_parts.end (), id) == all_parts.end ()) {
			return true;
		}
		if (!n) {
			const int64_t here = _ftelli64 (f);
			_fseeki64 (f, 0, SEEK_END);
			n = _ftelli64 (f) - here;
			_fseeki64 (f, here, SEEK_SET);
		}
		if (n > 1000000000) {
			return false;
		}
		std::string& s = parts[id];
		s.resize (n);
		return fread (&s[0], 1, n, f) == n;
	});
	std::string all ("caff\0\1\0\0", 8);
	auto        number = [&all] (uint64_t v, int bytes) {
		while (bytes--) {
			all += (char) (v >> 8 * bytes & 255);
		}
	};
	if (!caf) {
		/* AIFC says its version, and AIFF has none */
		all = parts["FVER"].empty () ? "FORM....AIFF" : "FORM....AIFC";
	}
	for (auto const& id : all_parts) {
		std::string const& s = parts[id];
		if (s.empty ()) {
			if (id == "FVER" || (!lossless && (id == "kuki" || id == "pakt"))) {
				continue;
			}
			return false;
		}
		all += id;
		number (s.size (), caf ? 8 : 4);
		all += s;
		if (!caf && s.size () & 1) {
			all += '\0';
		}
	}
	if (!caf) {
		const uint32_t n = all.size () - 8;
		for (int i = 0; i < 4; ++i) {
			all[4 + i] = (char) (n >> 8 * (3 - i) & 255);
		}
	}
	FILE* f = g_fopen (to.c_str (), "wb");
	if (!f) {
		return false;
	}
	const bool ok = fwrite (all.data (), 1, all.size (), f) == all.size ();
	return !fclose (f) && ok;
}

/** without the silence that the encoder puts at both ends: a loop has to last what it lasts */
static bool
cut_ends (std::string const& from, std::string const& to, int64_t valid, int64_t priming, uint32_t channels)
{
	std::string s;
	try {
		s = Glib::file_get_contents (from);
	} catch (Glib::Error const&) {
		return false;
	}
	const size_t frame = channels * 4; /* as movie_audio () writes it */
	if (s.size () <= 44 + frame) {
		return false;
	}
	const int64_t got   = (s.size () - 44) / frame;
	const int64_t first = std::max<int64_t> (0, std::min (priming, got - valid)), n = std::min (valid, got - first);
	std::string   w     = s.substr (0, 44) + s.substr (44 + first * frame, n * frame);
	const uint32_t bytes = n * frame, all = bytes + 36;
	memcpy (&w[4], &all, 4);
	memcpy (&w[40], &bytes, 4);
	FILE* f = g_fopen (to.c_str (), "wb");
	if (!f) {
		return false;
	}
	const bool ok = fwrite (w.data (), 1, w.size (), f) == w.size ();
	return !fclose (f) && ok;
}

/** those of before, when they are too many */
static void
clean_cache (std::string const& dir)
{
	static bool done = false;
	if (done) {
		return;
	}
	done = true;
	uint64_t                 bytes = 0;
	std::vector<std::string> files, dirs;
	for (auto const& d : names_in (dir)) {
		const std::string p = Glib::build_filename (dir, d);
		dirs.push_back (p);
		for (auto const& f : names_in (p)) {
			GStatBuf st;
			files.push_back (Glib::build_filename (p, f));
			bytes += g_stat (files.back ().c_str (), &st) ? 0 : st.st_size;
		}
	}
	if (bytes > 1000000000) {
		for (auto const& f : files) {
			g_unlink (f.c_str ());
		}
		for (auto const& d : dirs) {
			g_rmdir (d.c_str ());
		}
	}
}

std::string
readable_sound (std::string const& path)
{
	const std::string::size_type dot = path.rfind ('.');
	const std::string            ext = dot == std::string::npos ? "" : Glib::ustring (path.substr (dot)).casefold ().raw ();
	const bool                   caf = ext == ".caf";
	if (!caf && ext != ".aif" && ext != ".aiff") {
		return path;
	}
	bool aac = false, lossless = false, plain = false;
	chunks (path, [&] (std::string const& id, uint64_t n, FILE* f) {
		char d[12];
		if (!caf) {
			/* one of these that is long, and it is not read */
			plain = plain || (id == "APPL" && n > 4096);
			return !plain;
		}
		if (id == "desc" && n >= 32 && fread (d, 1, 12, f) == 12) {
			aac      = !memcmp (d + 8, "aac ", 4);
			lossless = !memcmp (d + 8, "alac", 4);
			plain    = lossless || !memcmp (d + 8, "lpcm", 4);
		}
		return false;
	});
	if (!aac && !plain) {
		return path;
	}
	const std::string all = Glib::build_filename (user_cache_directory (), "sounds");
	clean_cache (all);
	char code[24];
	snprintf (code, sizeof (code), "%08x", g_str_hash (path.c_str ()));
	std::string name       = Glib::path_get_basename (path);
	name                   = name.substr (0, name.rfind ('.'));
	const std::string dir  = Glib::build_filename (all, code);
	const std::string wav  = Glib::build_filename (dir, name + (aac ? ".wav" : caf ? ".caf" : ".aif"));
	if (Glib::file_test (wav, Glib::FILE_TEST_EXISTS)) {
		return wav;
	}
	if (g_mkdir_with_parents (dir.c_str (), 0755)) {
		return "";
	}
	if (plain) {
		if (write_plain (path, wav, caf, lossless)) {
			return wav;
		}
		g_unlink (wav.c_str ());
		return "";
	}
	const std::string adts = Glib::build_filename (dir, "sound.aac"), whole = Glib::build_filename (dir, "sound.tmp");
	int64_t           valid = 0, priming = 0;
	uint32_t          channels = 0;
	bool              ok = write_adts (path, adts, valid, priming, channels);
	if (ok) {
		/* Media Foundation, out of the thread of the interface */
		std::thread t ([&] () { ok = movie_audio (adts, whole, [] (double) { return true; }); });
		t.join ();
		ok = ok && cut_ends (whole, wav, valid, priming, channels);
	}
	g_unlink (adts.c_str ());
	g_unlink (whole.c_str ());
	if (!ok) {
		g_unlink (wav.c_str ());
	}
	return ok ? wav : std::string ();
}

/* ---- tempo ---- */

std::string
fitted_sound (std::string const& path, int beats, double bpm, bool fine)
{
	const std::string from = readable_sound (path);
	if (from.empty () || beats <= 0 || bpm <= 0) {
		return from;
	}
	SF_INFO in;
	memset (&in, 0, sizeof (in));
	std::vector<float> all;
	{
		SNDFILE* f = sf_open (from.c_str (), SFM_READ, &in);
		if (!f) {
			return from;
		}
		const double own = beats * 60. * in.samplerate / std::max<sf_count_t> (1, in.frames);
		if (own < 30 || own > 400 || fabs (own / bpm - 1) < .0005 || own / bpm > 4 || bpm / own > 4 || in.frames > 40000000) {
			sf_close (f);
			return from;
		}
		all.resize (in.frames * in.channels);
		const sf_count_t n = sf_readf_float (f, &all[0], in.frames);
		sf_close (f);
		if (n != in.frames) {
			return from;
		}
	}
	const size_t      frames = in.frames, want = (size_t) llrint (beats * 60. * in.samplerate / bpm), ch = in.channels;
	char              code[64];
	snprintf (code, sizeof (code), "%08x-%d-%d", g_str_hash (path.c_str ()), (int) rint (bpm * 1000), fine);
	const std::string dir = Glib::build_filename (user_cache_directory (), "sounds", code);
	std::string       name = Glib::path_get_basename (path);
	const std::string wav  = Glib::build_filename (dir, name.substr (0, name.rfind ('.')) + ".wav");
	if (Glib::file_test (wav, Glib::FILE_TEST_EXISTS)) {
		return wav;
	}

	typedef RubberBand::RubberBandStretcher Stretcher;
	Stretcher r (in.samplerate, ch, Stretcher::OptionProcessOffline | Stretcher::OptionChannelsTogether | (fine ? Stretcher::OptionEngineFiner : Stretcher::OptionEngineFaster), want / (double) frames);
	r.setExpectedInputDuration (frames);
	std::vector<std::vector<float> > part (ch, std::vector<float> (frames));
	std::vector<float*>              to (ch);
	for (size_t c = 0; c < ch; ++c) {
		for (size_t i = 0; i < frames; ++i) {
			part[c][i] = all[i * ch + c];
		}
	}
	std::vector<float>              out;
	std::vector<std::vector<float> > got (ch, std::vector<float> (8192));
	auto take = [&] () {
		int n;
		while ((n = r.available ()) > 0) {
			std::vector<float*> g (ch);
			for (size_t c = 0; c < ch; ++c) {
				g[c] = &got[c][0];
			}
			const size_t k = r.retrieve (&g[0], std::min (n, 8192));
			if (!k) {
				break;
			}
			for (size_t i = 0; i < k; ++i) {
				for (size_t c = 0; c < ch; ++c) {
					out.push_back (got[c][i]);
				}
			}
		}
	};
	const size_t block = 8192;
	for (int pass = 0; pass < 2; ++pass) {
		for (size_t i = 0; i < frames; i += block) {
			const size_t n = std::min (block, frames - i);
			for (size_t c = 0; c < ch; ++c) {
				to[c] = &part[c][i];
			}
			pass ? r.process (&to[0], n, i + n >= frames) : r.study (&to[0], n, i + n >= frames);
			if (pass) {
				take ();
			}
		}
	}
	take ();
	/* to the sample: it is repeated after itself */
	out.resize (want * ch, 0.f);

	if (g_mkdir_with_parents (dir.c_str (), 0755)) {
		return from;
	}
	SF_INFO w;
	memset (&w, 0, sizeof (w));
	w.samplerate = in.samplerate;
	w.channels   = ch;
	w.format     = SF_FORMAT_WAV | SF_FORMAT_FLOAT;
	SNDFILE* f   = sf_open (wav.c_str (), SFM_WRITE, &w);
	if (!f) {
		return from;
	}
	const bool ok = sf_writef_float (f, &out[0], want) == (sf_count_t) want;
	sf_close (f);
	if (!ok) {
		g_unlink (wav.c_str ());
	}
	return ok ? wav : from;
}

} // namespace Logic
