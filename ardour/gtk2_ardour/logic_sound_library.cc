/*
 * OpenLogic - Sound Library
 *
 * Every folder with sounds is a pack. Its picture is cover.png or cover.jpg and
 * its description info.txt, both inside the folder; without them, one is drawn
 * and the other says what there is.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstdio>
#include <map>
#include <set>

#include <windows.h>
#include <shellapi.h>

#include <glib/gstdio.h>
#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include <ydkmm/pixbuf.h>

#include "ardour/audiofilesource.h"
#include "ardour/filesystem_paths.h"
#include "ardour/session.h"

#include "editor.h"
#include "logic_dialogs.h"
#include "logic_menus.h"
#include "logic_samples.h"
#include "ui_config.h"

#include "pbd/i18n.h"

using namespace ARDOUR;

namespace Logic {

/* ---- folders ---- */

static std::vector<std::string>
added_folders ()
{
	std::vector<std::string> v;
	std::string              all = UIConfiguration::instance ().get_logic_sample_folders ();
	/* a colon is of the drive; a bar can not be in a name */
	for (std::string::size_type i = 0; i < all.size ();) {
		const std::string::size_type e = std::min (all.find ('|', i), all.size ());
		if (e > i) {
			v.push_back (all.substr (i, e - i));
		}
		i = e + 1;
	}
	return v;
}

static void
keep_folders (std::vector<std::string> const& v)
{
	std::string all;
	for (auto const& f : v) {
		all += (all.empty () ? "" : "|") + f;
	}
	UIConfiguration::instance ().set_logic_sample_folders (all);
	UIConfiguration::instance ().save_state ();
}

std::vector<std::string>
sample_folders ()
{
	std::vector<std::string> v   = added_folders ();
	const std::string        own = Glib::build_filename (user_config_directory (), "Sound Library");
	if (Glib::file_test (own, Glib::FILE_TEST_IS_DIR)) {
		v.push_back (own);
	}
	/* the library of Logic, if it is where it is usually kept */
	for (char const* n : { "Logic-Pro-Library-bundle", "Logic Pro Library.bundle" }) {
		const std::string f = Glib::build_filename (Glib::get_user_special_dir (G_USER_DIRECTORY_DOCUMENTS), n);
		if (is_logic_library (f) && std::find (v.begin (), v.end (), f) == v.end ()) {
			v.push_back (f);
		}
	}
	return v;
}

void
add_sample_folder (std::string const& f)
{
	std::vector<std::string> v = added_folders ();
	if (std::find (v.begin (), v.end (), f) == v.end ()) {
		v.push_back (f);
		keep_folders (v);
	}
}

void
remove_sample_folder (std::string const& f)
{
	std::vector<std::string> v = added_folders ();
	v.erase (std::remove (v.begin (), v.end (), f), v.end ());
	keep_folders (v);
}

bool
ask_sample_folder ()
{
	const std::vector<std::string> v = ask_files (ChooseFolder, _("Add Folder to Browser"));
	if (v.empty ()) {
		return false;
	}
	add_sample_folder (v.front ());
	samples (true);
	return true;
}

/* ---- files ---- */

/** An Apple Loop in AIFF has a chunk that says how many beats it lasts */
static bool
has_beats (std::string const& path)
{
	FILE* f = g_fopen (path.c_str (), "rb");
	if (!f) {
		return false;
	}
	unsigned char h[12];
	bool          yes = false;
	if (fread (h, 1, 12, f) == 12 && !memcmp (h, "FORM", 4)) {
		for (int n = 0; n < 64 && fread (h, 1, 8, f) == 8; ++n) {
			const long size = (long) (((uint32_t) h[4] << 24 | h[5] << 16 | h[6] << 8 | h[7]) & 0x7fffffff);
			if (!memcmp (h, "basc", 4)) {
				unsigned char b[8];
				yes = fread (b, 1, 8, f) == 8 && (b[4] | b[5] | b[6] | b[7]);
				break;
			}
			if (fseek (f, size + size % 2, SEEK_CUR)) {
				break;
			}
		}
	}
	fclose (f);
	return yes;
}

/** as Logic does: its place says what it is, and if not, the file */
static bool
is_loop (std::string const& path)
{
	const std::string p = Glib::ustring (path).casefold ();
	for (std::string::size_type e = p.find_last_of ("/\\"); e != std::string::npos && e > 0;) {
		const std::string::size_type b = p.find_last_of ("/\\", e - 1);
		const std::string            d = p.substr (b == std::string::npos ? 0 : b + 1, e - (b == std::string::npos ? 0 : b + 1));
		if (d == "apple loops" || d == "loops") {
			return true;
		}
		if (d == "samples" || d == "one-shots" || d == "one shots") {
			return false;
		}
		e = b;
	}
	return has_beats (path);
}

static std::string
plain_name (std::string const& file)
{
	const std::string::size_type d = file.rfind ('.');
	return d == std::string::npos || d == 0 ? file : file.substr (0, d);
}

static void
look_into (std::string const& dir, std::vector<Sample>& to, int depth)
{
	std::vector<std::string> names;
	try {
		Glib::Dir d (dir);
		names.assign (d.begin (), d.end ());
	} catch (Glib::Error const&) {
		return;
	}
	std::sort (names.begin (), names.end ());
	for (auto const& n : names) {
		if (n.empty () || n[0] == '.' || n == "__MACOSX") {
			continue;
		}
		const std::string p = Glib::build_filename (dir, n);
		if (AudioFileSource::safe_audio_file_extension (n)) {
			to.push_back ({ plain_name (n), p, dir, is_loop (p) });
		} else if (depth < 12 && Glib::file_test (p, Glib::FILE_TEST_IS_DIR)) {
			look_into (p, to, depth + 1);
		}
	}
}

/** the packs of the library of Logic, that are read with the sounds */
static std::vector<Pack> logic_packs;

std::vector<Sample> const&
samples (bool again)
{
	static std::vector<Sample> all;
	static bool                read = false;
	if (!read || again) {
		read = true;
		all.clear ();
		logic_packs.clear ();
		for (auto const& f : sample_folders ()) {
			if (is_logic_library (f)) {
				std::vector<Sample> s;
				logic_library_samples (f, s);
				const std::vector<Pack> p = logic_library_packs (f, s);
				logic_packs.insert (logic_packs.end (), p.begin (), p.end ());
				all.insert (all.end (), s.begin (), s.end ());
			} else {
				look_into (f, all, 0);
			}
		}
	}
	return all;
}

std::vector<Pack>
packs ()
{
	std::vector<Pack>             v;
	std::map<std::string, size_t> at;
	std::set<std::string>         in_logic;
	samples ();
	v = logic_packs;
	for (auto const& p : v) {
		in_logic.insert (p.files.begin (), p.files.end ());
	}
	for (auto const& s : samples ()) {
		if (in_logic.count (s.path)) {
			continue;
		}
		auto i = at.find (s.folder);
		if (i == at.end ()) {
			Pack p;
			p.path = s.folder;
			p.name = Glib::path_get_basename (s.folder);
			for (auto const& f : sample_folders ()) {
				/* the folder just below the one that was added */
				if (s.folder.compare (0, f.size (), f) == 0) {
					std::string rest = s.folder.substr (f.size ());
					rest.erase (0, rest.find_first_not_of ("/\\"));
					const std::string::size_type e = rest.find_first_of ("/\\");
					p.section = e == std::string::npos ? Glib::path_get_basename (f) : rest.substr (0, e);
					break;
				}
			}
			for (char const* c : { "cover.png", "cover.jpg" }) {
				const std::string k = Glib::build_filename (s.folder, c);
				if (p.cover.empty () && Glib::file_test (k, Glib::FILE_TEST_EXISTS)) {
					p.cover = k;
				}
			}
			try {
				p.info = Glib::file_get_contents (Glib::build_filename (s.folder, "info.txt"));
			} catch (Glib::Error const&) {
			}
			if (!g_utf8_validate (p.info.c_str (), -1, 0)) {
				p.info.clear ();
			}
			i = at.insert ({ s.folder, v.size () }).first;
			v.push_back (p);
		}
		GStatBuf st;
		v[i->second].files.push_back (s.path);
		if (!g_stat (s.path.c_str (), &st)) {
			v[i->second].bytes += st.st_size;
		}
	}
	return v;
}

/* ---- window ---- */

static const Color back = 0x21292bff, tile = 0x242c2eff;
static const double banner_w = 392, banner_h = 219, banner_step = 413, hero_h = banner_h + 26;
static const double card = 124, card_step = 144, card_h = 176, margin = 48;

class LibrarySheet : public Sheet
{
	static constexpr double left_mw = 14, search_w = 366; ///< where "Manage Packs" begins
public:
	LibrarySheet (Editor& e, double w, double h)
		: Sheet (_("Sound Library"), w, h)
		, _editor (e)
	{
		load ();
		area ().signal_scroll_event ().connect (sigc::mem_fun (*this, &LibrarySheet::scroll), false);
	}

	~LibrarySheet ()
	{
		_watch.disconnect ();
		quiet ();
		for (auto const& c : _covers) {
			if (c.second) {
				cairo_surface_destroy (c.second);
			}
		}
	}

	bool changed () const { return _changed; }

	/** it is opened another time */
	void again ()
	{
		_changed = false;
		_find.clear ();
		_y = 0;
		load ();
	}

	/** the green button: as large as the screen lets, and back */
	void zoom ()
	{
		Gdk::Rectangle g;
		int            x, y;
		if (_small_w > 0) {
			resize_sheet (_small_w, _small_h);
			move (_small_x, _small_y);
			_small_w = 0;
		} else {
			get_position (x, y);
			_small_w = sheet_width ();
			_small_h = sheet_height ();
			_small_x = x;
			_small_y = y;
			get_screen ()->get_monitor_geometry (get_screen ()->get_monitor_at_window (get_window ()), g);
			resize_sheet (g.get_width () / scale () - 20, g.get_height () / scale () - 70);
			move (g.get_x () + px (10), g.get_y () + px (10));
		}
		/* they follow the right edge, in the order of load () */
		for (size_t i = 0; i < 3 && _buttons.size () > 3; ++i) {
			_buttons[i + 1].x = sheet_width () - (i == 0 ? 33 : i == 1 ? 81 : 57);
		}
		redraw ();
	}

	/** nothing is heard any more */
	void quiet ()
	{
		if (playing ()) {
			_editor.session ()->cancel_audition ();
		}
		_played = false;
	}

protected:
	bool on_key_press_event (GdkEventKey* ev)
	{
		if (_open >= 0) {
			if (ev->keyval == GDK_Escape) {
				close_pack ();
			}
			return true;
		}
		if (_manage && ev->keyval == GDK_Escape) {
			_manage = false;
			redraw ();
			return true;
		}
		std::string& find = _manage ? _manage_find : _find;
		if (ev->keyval == GDK_Escape) {
			if (!_find.empty ()) {
				_find.clear ();
				arrange ();
				return true;
			}
			return true; /* as any window, it has its button to go away */
		}
		/* what is typed is searched */
		if (ev->keyval == GDK_BackSpace) {
			if (!find.empty ()) {
				find.erase (g_utf8_find_prev_char (find.c_str (), find.c_str () + find.size ()) - find.c_str ());
				_manage_y = 0;
				_manage ? redraw () : arrange ();
			}
			return true;
		}
		const gunichar u = gdk_keyval_to_unicode (ev->keyval);
		if (u >= 32 && !(ev->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK))) {
			char b[8] = { 0 };
			b[g_unichar_to_utf8 (u, b)] = 0;
			find += b;
			_manage_y = 0;
			_manage ? redraw () : arrange ();
			return true;
		}
		return Sheet::on_key_press_event (ev);
	}

	void body (cairo_t* cr, double w, double h)
	{
		fill_rect (cr, 0, 0, w, h, back);
		text (cr, _("Sound Library"), w / 2, 20, 13, 0xf0f0f0ff, Center, 700);
		cairo_save (cr);
		cairo_rectangle (cr, 0, title_h, w, h - title_h);
		cairo_clip (cr);
		double y = title_h + 12 - _y;
		if (!_hero.empty ()) {
			paint_hero (cr, title_h + 1 - _y, w);
			y += hero_h;
		}
		for (size_t i = 0; i < _sections.size (); ++i) {
			Section& s = _sections[i];
			s.top      = y;
			s.height   = 48 + (s.all ? card_h * ceil (s.packs.size () / (double) in_row (w)) : card_h + 14);
			if (y + s.height > title_h && y < h) {
				paint_section (cr, s, w);
			}
			y += s.height + 14;
			if (i + 1 < _sections.size ()) {
				fill_rect (cr, margin, rint (y - 8), w - 2 * margin, 1, 0x313639ff);
			}
		}
		_total = y + _y - title_h;
		if (_sections.empty ()) {
			text (cr, _find.empty () ? _("Add a folder with sounds in Manage Packs") : _("No Results"), w / 2, h / 2, 14, 0x8a8a8aff, Center);
		}
		if (_total > h - title_h) {
			const double room = h - title_h - 8, l = std::max (30., room * (h - title_h) / _total);
			fill_rounded (cr, w - 12, title_h + 4 + (room - l) * _y / std::max (1., _total - (h - title_h)), 8, l, 4, 0x9f9d9eff);
		}
		cairo_restore (cr);

		/* bar */
		const double mw = text_width (_("Manage Packs"), 13, 500) + 24;
		fill_rounded (cr, left_mw, 6, mw, 28, 14, _manage || (over (left_mw, 6, mw, 28) && _open < 0) ? 0x3c4446ff : 0x2b3335ff);
		text (cr, _("Manage Packs"), left_mw + mw / 2, 20, 13, 0xffffffff, Center, 500);
		fill_rounded (cr, w - search_w, 6, 260, 28, 14, tile);
		icon (cr, "lupa", w - search_w + 10, 13, 14, 0x9a9a9aff, tile);
		text (cr, _find.empty () ? _("Search") : _find, w - search_w + 31, 20, 13, _find.empty () ? 0x8a8a8aff : 0xffffffff, Left, 400, 220);
		window_button (cr, MinimizeButton, w - 69, 20, 0xd0d0d0ff);
		window_button (cr, MaximizeButton, w - 45, 20, 0xd0d0d0ff);
		window_button (cr, CloseButton, w - 21, 20, 0xd0d0d0ff);

		if (_manage) {
			paint_manage (cr, w, h);
		}
		if (_open >= 0) {
			fill_rect (cr, 0, 0, w, h, 0x141a1bd0);
			paint_pack (cr, w, h);
		}
	}

	void body_press (double x, double y)
	{
		_x = x;
		_yy = y;
		const double w = sheet_width (), h = sheet_height ();
		if (_manage && _open < 0) {
			press_manage (w, h);
			return;
		}
		if (_open >= 0) {
			const double x0 = (w - pack_w) / 2, y0 = pack_y (h), py = y0 + 220;
			Pack const&  p = _packs[_open];
			if (over (x0 + pack_w - 46, y0 + 16, 30, 30) || !over (x0, y0, pack_w, pack_h)) {
				close_pack ();
			} else if (over (_preview_x, py, _preview_w, 32)) {
				if (playing ()) {
					quiet ();
				} else {
					/* another one each time */
					std::vector<std::string> const& v = p.previews.empty () ? p.files : p.previews;
					if (!v.empty ()) {
						/* far from each other in the list, or they would be the same thing */
						audition_file (_editor, v[(_next++ * 37) % v.size ()]);
						_played = true;
						/* it begins and ends by itself, and the button has to say so */
						_watch.disconnect ();
						_watch = Glib::signal_timeout ().connect ([this] () {
							redraw ();
							return _played && _open >= 0;
						}, 200);
					}
				}
				redraw ();
			} else if (over (_remove_x, py, _remove_w, 32)) {
				remove (p);
			}
			return;
		}
		if (y < title_h + 1) {
			return;
		}
		if (const int i = hero_at (x, y); i >= 0) {
			_open = _hero[i];
			_next = 0;
			redraw ();
			return;
		}
		for (auto& s : _sections) {
			if (y < s.top || y >= s.top + s.height) {
				continue;
			}
			if (over (w - margin - 74, s.top + 2, 74, 28)) {
				s.all = !s.all;
				s.x   = 0;
				redraw ();
				return;
			}
			const int i = card_at (s, x, y);
			if (i >= 0) {
				_open = s.packs[i];
				_next = 0;
				redraw ();
			}
			return;
		}
	}

	void body_motion (double x, double y)
	{
		_x  = x;
		_yy = y;
		redraw ();
	}

private:
	struct Section {
		std::string      name;
		std::vector<int> packs;
		double           x = 0, top = 0, height = 0;
		bool             all = false; ///< in rows, and not in one that moves
	};
	static constexpr double pack_w = 624, pack_h = 640;

	double pack_y (double h) const { return std::max (10., (h - pack_h) / 2); }
	bool   over (double x, double y, double w, double h) const { return _x >= x && _x < x + w && _yy >= y && _yy < y + h; }
	static int in_row (double w) { return std::max (1, (int) floor ((w - 2 * margin + card_step - card) / card_step)); }
	bool   playing () const { return _played && _editor.session () && _editor.session ()->is_auditioning (); }

	void close_pack ()
	{
		quiet ();
		_open = -1;
		redraw ();
	}

	void load ()
	{
		_packs  = packs ();
		_open   = -1;
		_manage = false;
		arrange ();

		/* the title bar moves the window, so its buttons have to be real ones */
		const double mw = text_width (_("Manage Packs"), 13, 500) + 24;
		_buttons.clear ();
		_buttons.push_back ({ "", left_mw, 6, mw, false, [this] () { manage (); }, 0 });
		_buttons.push_back ({ "", sheet_width () - 33, 6, 24, false, [this] () { response (Gtk::RESPONSE_CANCEL); }, 0 });
		_buttons.push_back ({ "", sheet_width () - 81, 6, 24, false, [this] () { iconify (); }, 0 });
		_buttons.push_back ({ "", sheet_width () - 57, 6, 24, false, [this] () { zoom (); }, 0 });
		for (auto& b : _buttons) {
			b.h = 30;
		}
	}

	void arrange ()
	{
		const std::string q = Glib::ustring (_find).casefold ();
		_sections.clear ();
		for (size_t i = 0; i < _packs.size (); ++i) {
			Pack const& p = _packs[i];
			if (!q.empty () && Glib::ustring (p.name + " " + p.section + " " + p.kind).casefold ().raw ().find (q) == std::string::npos) {
				continue;
			}
			auto s = std::find_if (_sections.begin (), _sections.end (), [&] (Section const& k) { return k.name == p.section; });
			if (s == _sections.end ()) {
				_sections.push_back (Section ());
				s       = _sections.end () - 1;
				s->name = p.section;
			}
			s->packs.push_back (i);
		}
		/* the large ones: first those of people, as Logic does */
		_hero.clear ();
		_hero_x = 0;
		if (q.empty ()) {
			for (int pass = 0; pass < 2; ++pass) {
				for (size_t i = 0; i < _packs.size () && _hero.size () < 6; ++i) {
					if (_packs[i].logic && (_packs[i].section == _("Artist and Producer Packs")) == (pass == 0)) {
						_hero.push_back (i);
					}
				}
			}
		}
		_y = 0;
		redraw ();
	}

	void manage ()
	{
		if (_open >= 0) {
			return;
		}
		_manage   = !_manage;
		_manage_y = 0;
		_manage_find.clear ();
		redraw ();
	}

	/** it has changed what there is */
	void folders_changed ()
	{
		_changed = true;
		load ();
		_manage = true;
		redraw ();
	}

	/* ---- the list of Manage Packs ---- */

	static constexpr double manage_w = 450, manage_x = 14, manage_top = 48, manage_head = 92;

	double manage_h (double h) const { return std::min (750., h - manage_top - 12); }

	static std::string size_text (uint64_t b)
	{
		char s[32];
		snprintf (s, sizeof (s), b < 1000000000 ? "%.0f MB" : "%.2f GB", b < 1000000000 ? std::max (1., b / 1e6) : b / 1e9);
		return s;
	}

	void paint_manage (cairo_t* cr, double w, double h)
	{
		const double x = manage_x, y0 = manage_top, mh = manage_h (h), r = x + manage_w - 28;
		fill_rounded (cr, x - 1, y0 - 1, manage_w + 2, mh + 2, 17, 0x4b5355ff);
		const double tip = left_mw + text_width (_("Manage Packs"), 13, 500) / 2 + 12;
		cairo_new_path (cr);
		cairo_move_to (cr, tip - 9, y0);
		cairo_line_to (cr, tip, y0 - 9);
		cairo_line_to (cr, tip + 9, y0);
		set_color (cr, 0x4b5355ff);
		cairo_fill (cr);
		fill_rounded (cr, x, y0, manage_w, mh, 16, 0x262c2efa);
		text (cr, _("Manage Packs"), x + manage_w / 2, y0 + 24, 13, 0xf0f0f0ff, Center, 700);
		fill_rounded (cr, x + 12, y0 + 48, manage_w - 40, 26, 6, 0x353c3eff);
		icon (cr, "lupa", x + 20, y0 + 54, 13, 0x9a9a9aff, 0x353c3eff);
		text (cr, _manage_find.empty () ? _("Search") : _manage_find, x + 40, y0 + 61, 13, _manage_find.empty () ? 0x8f9698ff : 0xffffffff, Left, 400, 300);

		cairo_save (cr);
		cairo_rectangle (cr, x, y0 + manage_head - 8, manage_w, mh - manage_head);
		cairo_clip (cr);
		_hits.clear ();
		double            y = y0 + manage_head - _manage_y;
		const std::string q = Glib::ustring (_manage_find).casefold ();
		auto heading = [&] (std::string const& s) {
			text (cr, Glib::ustring (s).uppercase (), x + 14, y + 12, 10.5, 0xa9b0b2ff, Left, 500);
			y += 28;
		};
		auto button = [&] (std::string const& s, double yc, std::function<void ()> f) {
			const double bw = 95;
			fill_rounded (cr, r - bw, yc - 12, bw, 24, 12, over (r - bw, yc - 12, bw, 24) ? 0x4a5254ff : 0x3a4143ff);
			text (cr, s, r - bw / 2, yc, 12.5, 0x0a84ffff, Center, 600);
			_hits.push_back ({ r - bw, yc - 12, bw, 24, f });
		};
		if (q.empty ()) {
			uint64_t all = 0;
			for (auto const& p : _packs) {
				all += p.bytes;
			}
			heading (_("Sound Library"));
			text (cr, _("All Installed Packs"), x + 16, y + 22, 13, 0xf0f0f0ff, Left, 500);
			text (cr, size_text (all), r, y + 22, 13, 0x8f9698ff, Right, 400);
			y += 48;
			fill_rect (cr, x + 16, y - 2, r - x - 16, 1, 0x3b4244ff);
			text (cr, _("Folders with Sounds"), x + 16, y + 22, 13, 0xf0f0f0ff, Left, 500);
			button (_("Add\u2026"), y + 22, [this] () {
				if (ask_sample_folder ()) {
					folders_changed ();
				}
			});
			y += 46;
			for (auto const& f : added_folders ()) {
				text (cr, Glib::path_get_basename (f), x + 28, y + 14, 12.5, 0xc6cbccff, Left, 400, r - x - 140);
				button (_("Take Out"), y + 14, [this, f] () {
					remove_sample_folder (f);
					samples (true);
					folders_changed ();
				});
				y += 32;
			}
			y += 10;
		}
		std::string section;
		for (size_t i = 0; i < _packs.size (); ++i) {
			Pack const& p = _packs[i];
			if (!q.empty () && Glib::ustring (p.name + " " + p.kind).casefold ().raw ().find (q) == std::string::npos) {
				continue;
			}
			if (p.section != section) {
				section = p.section;
				y += 6;
				heading (section);
			}
			if (y > y0 && y < y0 + mh) {
				paint_cover (cr, p, x + 16, y + 7, 41, 41, 4, false, 20);
				text (cr, p.name, x + 72, y + 19, 13, 0xf0f0f0ff, Left, 500, 180);
				text (cr, p.kind.empty () ? _("Sounds") : p.kind, x + 72, y + 36, 11.5, 0x9aa1a3ff, Left, 400, 180);
				text (cr, size_text (p.bytes), r - 108, y + 27, 12.5, 0x8f9698ff, Right, 400);
				button (_("Remove"), y + 27, [this, p] () {
					remove (p);
					_manage = true;
					redraw ();
				});
				fill_rect (cr, x + 72, y + 54, r - x - 72, 1, 0x3b4244ff);
			}
			y += 55;
		}
		_manage_total = y + _manage_y - y0 - manage_head + 12;
		cairo_restore (cr);
		const double room = mh - manage_head - 8;
		if (_manage_total > room) {
			const double l = std::max (30., (room - 8) * room / _manage_total);
			fill_rounded (cr, x + manage_w - 13, y0 + manage_head + (room - 8 - l) * _manage_y / (_manage_total - room), 8, l, 4, 0x9fa3a4ff);
		}
	}

	void press_manage (double, double h)
	{
		if (!over (manage_x, manage_top, manage_w, manage_h (h))) {
			_manage = false;
			redraw ();
			return;
		}
		if (_yy < manage_top + manage_head - 8) {
			return;
		}
		for (auto const& k : _hits) {
			if (over (k.x, k.y, k.w, k.h)) {
				/* it can change the list */
				const std::function<void ()> f = k.run;
				f ();
				return;
			}
		}
	}

	/* ---- the large ones ---- */

	int hero_at (double x, double y) const
	{
		const double dx = x - 9 + _hero_x, dy = y - (title_h + 1 - _y);
		if (_hero.empty () || dx < 0 || dy < 0 || dy >= banner_h || fmod (dx, banner_step) > banner_w) {
			return -1;
		}
		const int i = (int) (dx / banner_step);
		return i < (int) _hero.size () ? i : -1;
	}

	double hero_room (double w) const { return std::max (0., _hero.size () * banner_step - (banner_step - banner_w) + 18 - w); }

	void paint_hero (cairo_t* cr, double y, double w)
	{
		if (y + hero_h < title_h) {
			return;
		}
		const int hot = _open < 0 && !_manage ? hero_at (_x, _yy) : -1;
		for (size_t i = 0; i < _hero.size (); ++i) {
			const double x = 9 + i * banner_step - _hero_x;
			if (x > w || x + banner_w < 0) {
				continue;
			}
			Pack const& p = _packs[_hero[i]];
			paint_cover (cr, p, x, y, banner_w, banner_h, 14, false, 90, .28);
			if (hot == (int) i) {
				fill_rounded (cr, x, y, banner_w, banner_h, 14, 0xffffff14);
			}
			text (cr, p.name, x + banner_w * .72, y + 102, 21, 0xffffffff, Center, 700, banner_w * .52);
			text (cr, p.kind, x + banner_w * .72, y + 124, 11, 0xffffffc0, Center, 500, banner_w * .52);
		}
		if (hero_room (w) > 0) {
			const double all = w - 16, l = all * w / (w + hero_room (w));
			fill_rounded (cr, 2, y + banner_h + 7, all, 8, 4, 0x2a3234ff);
			fill_rounded (cr, 2 + (all - l) * _hero_x / hero_room (w), y + banner_h + 7, l, 8, 4, 0xa0a1a3ff);
		}
	}

	/** to the Recycle Bin, after asking. Only its sounds: there may be other
	 * packs in folders inside */
	void remove (Pack const p)
	{
		quiet ();
		/* of the library of Logic, also its patches and its settings, but not what other packs use */
		std::vector<std::string> gone;
		for (auto const& f : p.logic ? p.all : p.files) {
			if (Glib::file_test (f, Glib::FILE_TEST_EXISTS)) {
				gone.push_back (f);
			}
		}
		if (ask_buttons (string_compose (_("Do you want to remove \u201c%1\u201d?"), p.name), string_compose (_("Its %1 files will go to the Recycle Bin."), gone.size ()), { _("Remove"), _("Cancel") }, 1) != 0) {
			return;
		}
		std::wstring from;
		for (auto f : gone) {
			std::replace (f.begin (), f.end (), '/', '\\');
			if (gunichar2* u = g_utf8_to_utf16 (f.c_str (), -1, 0, 0, 0)) {
				from += (wchar_t*) u;
				from += L'\0';
				g_free (u);
			}
		}
		from += L'\0';
		SHFILEOPSTRUCTW op = SHFILEOPSTRUCTW ();
		op.wFunc           = FO_DELETE;
		op.pFrom           = from.c_str ();
		op.fFlags          = FOF_ALLOWUNDO | FOF_NOCONFIRMATION | FOF_SILENT | FOF_WANTNUKEWARNING;
		if (SHFileOperationW (&op) || op.fAnyOperationsAborted) {
			notice (_("Some files could not be removed"));
		}
		_changed = true;
		samples (true);
		load ();
	}

	bool scroll (GdkEventScroll* ev)
	{
		if (_open >= 0) {
			return true;
		}
		const double w = sheet_width (), y = ev->y / scale ();
		const bool   side = (ev->state & GDK_SHIFT_MASK) || ev->direction == GDK_SCROLL_LEFT || ev->direction == GDK_SCROLL_RIGHT;
		const double d    = (ev->direction == GDK_SCROLL_UP || ev->direction == GDK_SCROLL_LEFT ? -1 : 1) * 90;
		if (_manage) {
			_manage_y = std::max (0., std::min (_manage_total - (manage_h (sheet_height ()) - manage_head - 8), _manage_y + d));
			redraw ();
			return true;
		}
		if (side && !_hero.empty () && y < title_h + 1 - _y + hero_h) {
			_hero_x = std::max (0., std::min (hero_room (w), _hero_x + d * 2));
			redraw ();
			return true;
		}
		if (side) {
			for (auto& s : _sections) {
				if (y >= s.top && y < s.top + s.height && !s.all) {
					s.x = std::max (0., std::min (s.packs.size () * card_step - (card_step - card) - (w - 2 * margin), s.x + d));
				}
			}
		} else {
			_y = std::max (0., std::min (_total - (sheet_height () - title_h), _y + d));
		}
		redraw ();
		return true;
	}

	int card_at (Section const& s, double x, double y) const
	{
		const double w = sheet_width (), dx = x - margin + (s.all ? 0 : s.x), dy = y - s.top - 44;
		if (x < margin || x >= w - margin || dx < 0 || dy < 0 || fmod (dx, card_step) > card) {
			return -1;
		}
		const int c = (int) floor (dx / card_step);
		if (s.all && c >= in_row (w)) {
			return -1;
		}
		const size_t i = s.all ? (size_t) (floor (dy / card_h) * in_row (w) + c) : dy < card_h ? c : s.packs.size ();
		return i < s.packs.size () ? (int) i : -1;
	}

	void paint_section (cairo_t* cr, Section const& s, double w)
	{
		text (cr, s.name, margin, s.top + 16, 17, 0xecececff, Left, 600);
		fill_rounded (cr, w - margin - 74, s.top + 2, 74, 28, 14, over (w - margin - 74, s.top + 2, 74, 28) ? 0x3e4c55ff : 0x303e47ff);
		text (cr, s.all ? _("Show Less") : _("See All"), w - margin - 37, s.top + 16, 12, 0x0a84ffff, Center, 600);
		const int n = in_row (w), hot = _open < 0 && !_manage ? card_at (s, _x, _yy) : -1;
		cairo_save (cr);
		cairo_rectangle (cr, margin - 4, s.top + 36, w - 2 * margin + 8, s.height);
		cairo_clip (cr);
		for (size_t i = 0; i < s.packs.size (); ++i) {
			const double x = margin + (s.all ? (i % n) * card_step : i * card_step - s.x), y = s.top + 44 + (s.all ? floor (i / (double) n) * card_h : 0);
			if (x > w || x + card < 0) {
				continue;
			}
			Pack const& p = _packs[s.packs[i]];
			paint_cover (cr, p, x, y, card, card, 9, false);
			if (hot == (int) i) {
				fill_rounded (cr, x, y, card, card, 9, 0xffffff18);
			}
			text (cr, p.name, x + card / 2, y + card + 15, 12, 0xecececff, Center, 500, card + 12);
			text (cr, _("Installed"), x + card / 2, y + card + 31, 12, 0x9a9a9aff, Center, 400);
		}
		const double all = s.packs.size () * card_step - (card_step - card), room = w - 2 * margin;
		if (!s.all && all > room) {
			const double l = room * room / all;
			fill_rounded (cr, margin, s.top + 44 + card_h, room, 8, 4, 0x2a3234ff);
			fill_rounded (cr, margin + (room - l) * s.x / (all - room), s.top + 44 + card_h, l, 8, 4, 0xa0a1a3ff);
		}
		cairo_restore (cr);
	}

	/** the picture of the folder, or one made from its name */
	void paint_cover (cairo_t* cr, Pack const& p, double x, double y, double w, double h, double r, bool banner, double mark = 46, double at = .5)
	{
		cairo_save (cr);
		if (banner) {
			/* round above only */
			rounded (cr, x, y, w, h + r, r);
			cairo_clip (cr);
			cairo_rectangle (cr, x, y, w, h);
		} else {
			rounded (cr, x, y, w, h, r);
		}
		cairo_clip (cr);
		cairo_surface_t* s = p.cover.empty () ? 0 : picture (p.cover);
		if (s) {
			const double iw = cairo_image_surface_get_width (s), ih = cairo_image_surface_get_height (s), k = std::max (w / iw, h / ih);
			cairo_translate (cr, x + (w - iw * k) / 2, y + (h - ih * k) / 2);
			cairo_scale (cr, k, k);
			cairo_set_source_surface (cr, s, 0, 0);
			cairo_paint (cr);
			cairo_restore (cr);
			return;
		}
		static Color const pairs[][2] = {
			{ 0xe0459bff, 0x5b2a86ff }, { 0xf5a623ff, 0xb0323cff }, { 0x2ad1c9ff, 0x20509eff }, { 0x7d5cf0ff, 0x1e2a78ff },
			{ 0xff7a59ff, 0x7a1f5cff }, { 0x9bd64aff, 0x146a5aff }, { 0x4aa8ffff, 0x3a2a8cff }, { 0xf2d16bff, 0xc2571aff },
		};
		uint32_t seed = 2166136261u;
		for (unsigned char c : p.name) {
			seed = (seed ^ c) * 16777619u;
		}
		Color const*     c = pairs[seed % 8];
		cairo_pattern_t* g = cairo_pattern_create_linear (x, y, x + w, y + h);
		for (int i = 0; i < 2; ++i) {
			cairo_pattern_add_color_stop_rgb (g, i, (c[i] >> 24) / 255., (c[i] >> 16 & 255) / 255., (c[i] >> 8 & 255) / 255.);
		}
		cairo_set_source (cr, g);
		cairo_paint (cr);
		cairo_pattern_destroy (g);
		for (int i = 0; i < 4; ++i) {
			seed           = seed * 1664525u + 1013904223u;
			const double d = h * (.35 + (seed >> 8 & 255) / 255. * .6);
			fill_rounded (cr, x + (seed >> 16 & 255) / 255. * w - d / 2, y + (seed >> 24) / 255. * h - d / 2, d, d, d / 2, i % 2 ? 0xffffff20 : 0x00000028);
		}
		const double k = banner ? 74 : mark;
		icon (cr, pack_icon (p), x + w * (banner ? .25 : at) - k / 2, y + (h - k) / 2, k, 0xffffffe0, c[0]);
		cairo_restore (cr);
	}

	static char const* pack_icon (Pack const& p)
	{
		if (!p.logic) {
			return track_icon (p.name + " " + p.section, false, false, false);
		}
		static struct { char const *in, *icon; } const all[] = {
			{ "Vocal", "voz" }, { "Synthesizer", "sinte" }, { "Breakbeat", "bateria" }, { "Drum", "bateria" }, { "808", "bombo" }, { "Hip Hop", "bombo" }, { "Beat", "caja" }, { "Afro", "percusion" }, { "Reggaeton", "percusion" },
			{ "Sergio", "piano" }, { "Producer", "sinte" }, { "Ambient", "onda" }, { "Disco", "disco" }, { "Chiptune", "cuadros" }, { "Garage", "charles" }
		};
		for (auto const& i : all) {
			if ((p.name + " " + p.kind).find (i.in) != std::string::npos && have_icon (i.icon)) {
				return i.icon;
			}
		}
		return "onda";
	}

	cairo_surface_t* picture (std::string const& path)
	{
		auto i = _covers.find (path);
		if (i == _covers.end ()) {
			cairo_surface_t* s = 0;
			try {
				Glib::RefPtr<Gdk::Pixbuf> b = Gdk::Pixbuf::create_from_file (path);
				s                           = cairo_image_surface_create (CAIRO_FORMAT_ARGB32, b->get_width (), b->get_height ());
				cairo_t* cr                 = cairo_create (s);
				gdk_cairo_set_source_pixbuf (cr, b->gobj (), 0, 0);
				cairo_paint (cr);
				cairo_destroy (cr);
			} catch (Glib::Error const&) {
				/* without it */
			}
			i = _covers.insert ({ path, s }).first;
		}
		return i->second;
	}

	static void close_mark (cairo_t* cr, double x, double y)
	{
		fill_rounded (cr, x - 13, y - 13, 26, 26, 13, 0x77717bff);
		cairo_set_line_width (cr, 1.8);
		cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
		cairo_move_to (cr, x - 4, y - 4);
		cairo_line_to (cr, x + 4, y + 4);
		cairo_move_to (cr, x + 4, y - 4);
		cairo_line_to (cr, x - 4, y + 4);
		set_color (cr, 0xffffffff);
		cairo_stroke (cr);
	}

	void paint_pack (cairo_t* cr, double w, double h)
	{
		Pack const&  p = _packs[_open];
		const double x = (w - pack_w) / 2, y = pack_y (h), l = x + 40, r = x + pack_w - 40;
		fill_rounded (cr, x - 1, y - 1, pack_w + 2, pack_h + 2, 23, 0x4a4a4aff);
		fill_rounded (cr, x, y, pack_w, pack_h, 22, 0x232323ff);
		paint_cover (cr, p, x, y, pack_w, 190, 22, true);
		text (cr, p.name, x + pack_w * .73, y + 88, 22, 0xffffffff, Center, 700, pack_w * .5);
		text (cr, p.logic ? p.kind : p.section, x + pack_w * .73, y + 110, 11, 0xffffffc0, Center, 500, pack_w * .5);
		close_mark (cr, x + pack_w - 31, y + 31);

		auto button = [&] (double bx, double by, double bw, std::string const& s) {
			fill_rounded (cr, bx, by, bw, 32, 16, over (bx, by, bw, 32) ? 0x454545ff : 0x343434ff);
			text (cr, s, bx + bw / 2, by + 16, 14, 0x0a84ffff, Center, 600);
		};
		double yy = y + 220;
		_preview_x = l + text (cr, _("Installed"), l, yy + 16, 14, 0xb0b0b0ff, Left, 400) + 20;
		const std::string pre = playing () ? _("\u25a0  Stop") : _("\u25b6  Preview");
		_preview_w = text_width (pre, 14, 600) + 44;
		button (_preview_x, yy, _preview_w, pre);
		_remove_w = text_width (_("Remove"), 14, 600) + 44;
		_remove_x = r - _remove_w;
		button (_remove_x, yy, _remove_w, _("Remove"));

		yy += 60;
		text (cr, p.name, l, yy, 14, 0xf2f2f2ff, Left, 600, r - l);
		text (cr, p.logic ? p.kind : p.section, l, yy + 23, 13, 0xb0b0b0ff, Left, 400, r - l);
		fill_rect (cr, l, yy + 48, r - l, 1, 0x3c3c3cff);
		yy += 76;
		text (cr, _("Description"), l, yy, 14, 0xf2f2f2ff, Left, 600);
		yy += 23;
		int lines = 0;
		for (auto const& t : wrap (p.info.empty () ? string_compose (_("%1 sounds of \u201c%2\u201d that are in your computer."), p.files.size (), p.name) : p.info, r - l)) {
			if (++lines > 6) {
				break;
			}
			text (cr, t, l, yy, 13, 0xb0b0b0ff);
			yy += 18;
		}
		fill_rect (cr, l, yy + 8, r - l, 1, 0x3c3c3cff);
		yy += 34;
		text (cr, _("Contents"), l, yy, 14, 0xf2f2f2ff, Left, 600);
		yy += 23;
		size_t loops = p.loops;
		for (auto const& s : samples ()) {
			loops += !p.logic && s.folder == p.path && s.loop;
		}
		const double first = yy;
		double       cx    = l + 30;
		auto count = [&] (size_t n, char const* one, char const* many) {
			if (n) {
				if (yy > first + 3 * 18) {
					/* a second column */
					yy = first;
					cx = l + 290;
				}
				text (cr, "\u2022 " + std::to_string (n) + " " + (n == 1 ? one : many), cx, yy, 13, 0xb0b0b0ff);
				yy += 18;
			}
		};
		count (loops, p.logic ? _("Apple Loop") : _("loop"), p.logic ? _("Apple Loops") : _("loops"));
		count (p.files.size () - loops, _("one-shot"), _("one-shots"));
		count (p.instruments, _("instrument patch"), _("instrument patches"));
		count (p.effects, _("audio patch"), _("audio patches"));
		count (p.settings, _("plug-in setting"), _("plug-in settings"));
		count (p.spaces, _("impulse response"), _("impulse responses"));
		count (p.grids, _("Live Loops grid"), _("Live Loops grids"));
		if (cx > l + 30) {
			yy = first + 4 * 18;
		}
		fill_rect (cr, l, yy + 8, r - l, 1, 0x3c3c3cff);
		yy += 34;
		text (cr, _("Information"), l, yy, 14, 0xf2f2f2ff, Left, 600);
		char size[48];
		snprintf (size, sizeof (size), p.bytes < 100e6 ? "%.1f MB" : "%.0f MB", p.bytes / 1e6);
		text (cr, string_compose (_("Size: %1"), size), l, yy + 23, 13, 0xb0b0b0ff);
	}

	static std::vector<std::string> wrap (std::string const& s, double w)
	{
		std::vector<std::string> v (1);
		std::string              word;
		for (size_t i = 0; i <= s.size (); ++i) {
			if (i < s.size () && !g_ascii_isspace (s[i])) {
				word += s[i];
				continue;
			}
			if (!word.empty ()) {
				const std::string more = v.back ().empty () ? word : v.back () + " " + word;
				if (!v.back ().empty () && text_width (more, 13) > w) {
					v.push_back (word);
				} else {
					v.back () = more;
				}
				word.clear ();
			}
		}
		return v;
	}

	Editor&                                 _editor;
	std::vector<Pack>                       _packs;
	std::vector<Section>                    _sections;
	std::map<std::string, cairo_surface_t*> _covers;
	std::string                             _find, _manage_find;
	std::vector<int>                        _hero; ///< those that are seen large, above
	double                                  _hero_x = 0;
	bool                                    _manage = false; ///< its list is open
	double                                  _manage_y = 0, _manage_total = 0;
	struct Hit {
		double                 x, y, w, h;
		std::function<void ()> run;
	};
	std::vector<Hit>                        _hits; ///< buttons of that list
	double                                  _y = 0, _total = 0, _x = -1, _yy = -1;
	int                                     _open = -1;
	double                                  _small_w = 0, _small_h = 0;
	int                                     _small_x = 0, _small_y = 0;
	size_t                                  _next = 0;
	bool                                    _played = false, _changed = false;
	sigc::connection                        _watch;
	double                                  _preview_x = 0, _preview_w = 0, _remove_x = 0, _remove_w = 0;
};

void
sound_library (Editor& e, std::function<void ()> changed)
{
	/* one for all the time: it goes away with the program */
	static LibrarySheet* window = 0;
	static std::function<void ()> tell;
	tell = changed;
	if (!window) {
		int w, h;
		ARDOUR_UI::instance ()->main_window ().get_size (w, h);
		window = new LibrarySheet (e, std::max (720., std::min (1200., w / scale () - 80)), std::max (660., std::min (900., h / scale () - 60)));
		window->signal_response ().connect ([] (int) {
			window->hide ();
			window->quiet ();
			if (window->changed ()) {
				tell ();
			}
		});
		window->signal_delete_event ().connect ([] (GdkEventAny*) {
			window->response (Gtk::RESPONSE_CANCEL);
			return true;
		}, false);
	} else if (!window->is_visible ()) {
		window->again ();
	}
	window->open_window ();
}

} // namespace Logic
