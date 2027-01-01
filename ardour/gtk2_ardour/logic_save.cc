/*
 * OpenLogic - the window to save a project
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include <glib/gstdio.h>
#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include <windows.h>

#include "ardour/session.h"

#include "logic_forms.h"
#include "logic_save.h"

#include "pbd/i18n.h"

using namespace ARDOUR;

namespace Logic {

/* the places of the one of Logic Pro 13, without the field of the tags: Windows has none */
static const double save_w = 879, list_x = 168, rows_h = 132, row_h = 22, side_x = 9, side_w = 158, tool_y = 92;
static const int    shown_columns = 3;

static bool
is_dir (std::string const& p)
{
	return Glib::file_test (p, Glib::FILE_TEST_IS_DIR);
}

static bool
is_project (std::string const& n)
{
	return n.size () > 7 && !g_ascii_strcasecmp (n.c_str () + n.size () - 7, ".logicx");
}

/** with the same slashes, and none at the end but that of a drive */
static std::string
tidy (std::string p)
{
	std::replace (p.begin (), p.end (), '/', '\\');
	while (p.size () > 3 && p.back () == '\\') {
		p.erase (p.size () - 1);
	}
	return p;
}

static std::string
label_of (std::string const& p)
{
	return p.empty () ? std::string (_("Computer")) : p.size () <= 3 ? p.substr (0, 2) : Glib::path_get_basename (p);
}

SaveSheet::SaveSheet (std::string const& title, std::string const& name, std::string const& folder, bool first)
	: Sheet (title, save_w, 590)
	, _name (name)
	, _first (first)
	, _media (true)
	, _in_folder (false)
	, _open (true)
	, _places_h (0)
	, _hover (-1)
	, _wheel_x (0)
{
	_mac = 183;
	_fixed.set_has_window (false);
	area ().add (_fixed);
	_fixed.show ();
	for (Gtk::Entry* e : { &_entry, &_search }) {
		style_entry (*e);
		e->modify_base (Gtk::STATE_NORMAL, Gdk::Color (e == &_entry ? "#1e1e1e" : "#1f2427"));
		e->set_size_request (px (e == &_entry ? 212 : 160), px (18));
		e->show ();
	}
	_fixed.put (_entry, px (418), px (44));
	_fixed.put (_search, px (692), px (tool_y + 3));
	_entry.set_text (_name);
	_entry.signal_changed ().connect ([this] () {
		_name = _entry.get_text ();
		check ();
	});
	_search.signal_changed ().connect ([this] () { fill (); });
	_search.signal_expose_event ().connect ([this] (GdkEventExpose* ev) {
		if (_search.get_text_length () == 0) {
			cairo_t* cr = gdk_cairo_create (ev->window);
			cairo_scale (cr, scale (), scale ());
			text (cr, _("Search"), 2, gdk_window_get_height (ev->window) / scale () / 2, 13, 0x9a9a9aff, Left, 500);
			cairo_destroy (cr);
		}
		return false;
	});
	area ().signal_scroll_event ().connect (sigc::mem_fun (*this, &SaveSheet::scrolled), false);

	double y     = 62;
	auto   place = [&] (char const* icon, std::string const& n, std::string const& p) {
                if (!p.empty () && is_dir (p)) {
                        _places.push_back ({ icon, n, tidy (p), y });
                        y += 32;
                }
	};
	_places.push_back ({ 0, _("Favorites"), "", y });
	y += 22;
	auto special = [] (GUserDirectory d) { char const* p = g_get_user_special_dir (d); return std::string (p ? p : ""); };
	place ("rejilla", _("Desktop"), special (G_USER_DIRECTORY_DESKTOP));
	place ("documento", _("Documents"), special (G_USER_DIRECTORY_DOCUMENTS));
	place ("flechav", _("Downloads"), special (G_USER_DIRECTORY_DOWNLOAD));
	place ("notas", _("Music"), special (G_USER_DIRECTORY_MUSIC));
	y += 10;
	_places.push_back ({ 0, _("Locations"), "", y });
	y += 22;
	place ("carpeta", Glib::path_get_basename (Glib::get_home_dir ()), Glib::get_home_dir ());
	const DWORD drives = GetLogicalDrives ();
	for (int i = 0; i < 26; ++i) {
		const std::string d = std::string (1, 'A' + i) + ":\\";
		if ((drives >> i & 1) && GetDriveTypeA (d.c_str ()) == DRIVE_FIXED) {
			place ("disco", d.substr (0, 2), d);
		}
	}
	go (is_dir (folder) ? folder : Glib::get_home_dir (), false);
	lay_out ();
}

int
SaveSheet::run ()
{
	check ();
	_entry.grab_focus ();
	_entry.select_region (0, -1);
	return Sheet::run ();
}

double
SaveSheet::rows_y () const
{
	return tool_y + 37;
}

double
SaveSheet::options_y () const
{
	return _open ? rows_y () + rows_h + 30 : tool_y + 54;
}

void
SaveSheet::lay_out ()
{
	const double h = options_y () + 8 * 25 + 8 + 77;
	resize_sheet (save_w, h);
	_buttons.clear ();
	_buttons.push_back ({ _("New Folder"), 188, h - 38, 112, false, [this] () { new_folder (); }, 24 });
	_buttons.push_back ({ _("Cancel"), 680, h - 38, 86, false, [this] () { response (Gtk::RESPONSE_CANCEL); }, 24 });
	_buttons.push_back ({ _("Save"), 774, h - 38, 86, true, [this] () { accept (); }, 24 });
	redraw ();
}

size_t
SaveSheet::first_column () const
{
	return _columns.size () > shown_columns ? _columns.size () - shown_columns : 0;
}

/* ---- the folders ---- */

void
SaveSheet::go (std::string const& to, bool remember)
{
	if (remember && to != _folder) {
		_back.push_back (_folder);
		_forward.clear ();
	}
	_folder = to.empty () ? to : tidy (to);
	if (_search.get_text_length ()) {
		_search.set_text (""); /* it fills them */
	} else {
		fill ();
	}
	check ();
}

void
SaveSheet::fill ()
{
	/* from the drive to the one that is chosen */
	std::vector<std::string> chain;
	for (std::string p = _folder; !p.empty ();) {
		chain.push_back (p);
		const std::string up = p.size () <= 3 ? std::string () : tidy (Glib::path_get_dirname (p));
		p = up == p ? std::string () : up;
	}
	chain.push_back ("");
	std::reverse (chain.begin (), chain.end ());

	std::string look = Glib::ustring (_search.get_text ()).casefold ();
	_columns.clear ();
	const size_t skip = chain.size () > shown_columns ? chain.size () - shown_columns : 0;
	for (size_t i = skip; i < chain.size (); ++i) {
		Column c;
		c.path = chain[i];
		if (c.path.empty ()) {
			const DWORD drives = GetLogicalDrives ();
			for (int d = 0; d < 26; ++d) {
				if (drives >> d & 1) {
					const std::string n (1, 'A' + d);
					c.items.push_back ({ n + ":", n + ":\\", true });
				}
			}
		} else {
			try {
				Glib::Dir d (c.path);
				for (std::string const& n : d) {
					const std::string p = Glib::build_filename (c.path, n);
					gunichar2*        w = g_utf8_to_utf16 (p.c_str (), -1, 0, 0, 0);
					const DWORD       a = w ? GetFileAttributesW ((wchar_t const*) w) : INVALID_FILE_ATTRIBUTES;
					g_free (w);
					if (a == INVALID_FILE_ATTRIBUTES || !(a & FILE_ATTRIBUTE_DIRECTORY) || (a & (FILE_ATTRIBUTE_HIDDEN | FILE_ATTRIBUTE_SYSTEM))) {
						continue;
					}
					if (i + 1 == chain.size () && !look.empty () && std::string (Glib::ustring (n).casefold ()).find (look) == std::string::npos) {
						continue;
					}
					c.items.push_back ({ n, tidy (p), !is_project (n) });
				}
			} catch (Glib::Error const&) {
				/* it cannot be read: nothing is listed */
			}
			std::sort (c.items.begin (), c.items.end (), [] (Item const& a, Item const& b) { return g_utf8_collate (a.name.c_str (), b.name.c_str ()) < 0; });
		}
		if (i + 1 < chain.size ()) {
			for (size_t k = 0; k < c.items.size (); ++k) {
				if (!g_ascii_strcasecmp (c.items[k].path.c_str (), chain[i + 1].c_str ())) {
					c.chosen = k;
					c.top    = std::max (0., std::min (c.items.size () * row_h - rows_h, k * row_h - rows_h / 2 + row_h / 2));
				}
			}
		}
		_columns.push_back (c);
	}
	redraw ();
}

std::string
SaveSheet::new_parent_folder () const
{
	return _in_folder ? Glib::build_filename (_folder, _name) : _folder;
}

void
SaveSheet::check ()
{
	_why.clear ();
	std::string const& bad = Session::session_name_is_legal (_name);
	if (_name.find_first_not_of (' ') == std::string::npos) {
		_why = _("Write a name");
	} else if (!bad.empty ()) {
		_why = string_compose (_("A name cannot have \u201c%1\u201d"), bad);
	} else if (_folder.empty ()) {
		_why = _("Choose a folder");
	} else if (Glib::file_test (Glib::build_filename (_folder, _in_folder ? _name : _name + ".logicx"), Glib::FILE_TEST_EXISTS)) {
		_why = _("There is already a project with this name");
	}
	redraw ();
}

void
SaveSheet::accept ()
{
	check ();
	if (_why.empty ()) {
		response (Gtk::RESPONSE_ACCEPT);
	} else {
		gdk_beep ();
	}
}

void
SaveSheet::new_folder ()
{
	if (_folder.empty ()) {
		return;
	}
	ask (area (), _("New Folder"), _("untitled folder"), [this] (std::string const& n) {
		const std::string p = Glib::build_filename (_folder, n);
		if (n.empty () || !std::string (Session::session_name_is_legal (n)).empty ()) {
			gdk_beep ();
		} else if (is_dir (p) || !g_mkdir (p.c_str (), 0755)) {
			go (p);
		} else {
			_why = _("The folder could not be created");
			redraw ();
		}
	});
}

void
SaveSheet::locations ()
{
	std::vector<std::string> names, paths;
	for (std::string p = _folder; !p.empty ();) {
		names.push_back (label_of (p));
		paths.push_back (p);
		const std::string up = p.size () <= 3 ? std::string () : tidy (Glib::path_get_dirname (p));
		p = up == p ? std::string () : up;
	}
	names.push_back (_("Computer"));
	paths.push_back ("");
	popup_over (names, 0, 411, tool_y + 12, 195, {}, [this, paths] (int i) { go (paths[i]); });
}

/* ---- picture and pointer ---- */

struct Option {
	char const* name;
	bool        on, usable;
};

void
SaveSheet::body (cairo_t* cr, double w, double h)
{
	/* the list at the left */
	fill_rounded (cr, side_x, 39, side_w, h - 47, 10, 0x2b3337ff);
	fill_rounded (cr, side_x + 1, 40, side_w - 2, h - 49, 9, 0x1c2022ff);
	for (size_t i = 0; i < _places.size (); ++i) {
		Place const& p = _places[i];
		if (p.y > h - 30) {
			break;
		}
		if (!p.icon) {
			text (cr, p.name, 24, p.y, 11, 0x8d9193ff, Left, 600);
			continue;
		}
		const bool on = p.path == _folder;
		if (on || _hover == (int) i) {
			fill_rounded (cr, side_x + 9, p.y - 14, side_w - 18, 30, 7, on ? 0x34383aff : 0x262b2eff);
		}
		std::string (p.icon) == "flechav" ? icon (cr, "abajo", 29, p.y - 6, 14, 0xe4e4e4ff, 0, 2) : icon (cr, p.icon, 27, p.y - 8, 17, 0xe4e4e4ff, 0x1c2022ff);
		text (cr, p.name, 54, p.y + 1, 13, 0xececf0ff, Left, 500, side_w - 62);
	}

	/* the name */
	text (cr, _("Save As:"), 401, 53, 13, 0xb9bcbeff, Right, 500);
	fill_rounded (cr, 406, 38, 236, 30, 8, 0x1d658fff);
	fill_rounded (cr, 410, 42, 228, 22, 5, 0x1e1e1eff);

	/* back, forward, where it is, and the search */
	fill_rounded (cr, 189, tool_y, 45, 24, 6, mac_field);
	icon (cr, "derecha", 196, tool_y + 7, 10, _back.empty () ? 0x6d7274ff : 0xe8e8e8ff, 0, 2.6, 180);
	icon (cr, "derecha", 217, tool_y + 7, 10, _forward.empty () ? 0x6d7274ff : 0xe8e8e8ff, 0, 2.6);
	fill_rect (cr, 211, tool_y + 5, 1, 14, 0x4b5053ff);
	fill_rounded (cr, 411, tool_y, 195, 24, 6, mac_field);
	icon (cr, "carpeta", 420, tool_y + 4, 16, 0x4ea9e8ff, 0x4ea9e8ff);
	text (cr, label_of (_folder), 441, tool_y + 12, 13, 0xececf0ff, Left, 500, 140);
	icon (cr, "sube_baja", 587, tool_y + 6, 12, 0xd0d0d0ff);
	fill_rounded (cr, 616, tool_y, 22, 24, 6, mac_field);
	icon (cr, _open ? "arriba" : "abajo", 622, tool_y + 7, 10, 0xe8e8e8ff, 0, 2.6);
	fill_rounded (cr, 664, tool_y, 196, 24, 6, 0x34393cff);
	fill_rounded (cr, 665, tool_y + 1, 194, 22, 5, 0x1f2427ff);
	icon (cr, "lupa", 671, tool_y + 5, 14, 0xb0b0b0ff, 0x1f2427ff);

	if (_open) {
		const double y = rows_y (), cw = (w - list_x) / shown_columns;
		fill_rect (cr, list_x, y - 6, w - list_x, 1, mac_line);
		for (size_t i = 0; i < _columns.size (); ++i) {
			Column const& c = _columns[i];
			const double  x = list_x + i * cw, all = c.items.size () * row_h;
			cairo_save (cr);
			cairo_rectangle (cr, x, y, cw, rows_h);
			cairo_clip (cr);
			for (size_t k = (size_t) (c.top / row_h); k < c.items.size () && k * row_h - c.top < rows_h; ++k) {
				Item const&  t  = c.items[k];
				const double ry = y + k * row_h - c.top;
				if (c.chosen == (int) k) {
					fill_rounded (cr, x + 10, ry, cw - 30, row_h, 5, 0x464646ff);
				}
				icon (cr, t.folder ? "carpeta" : "documento", x + 17, ry + 3, 16, t.folder ? 0x4ea9e8ff : 0x70757755, t.folder ? 0x4ea9e8ff : 0);
				text (cr, t.name, x + 38, ry + 11, 13, t.folder ? 0xe8e8eaff : 0x8a8e9088, Left, 500, cw - 78);
				if (t.folder) {
					icon (cr, "derecha", x + cw - 33, ry + 7, 8, 0x8d9193ff, 0, 2.6);
				}
			}
			cairo_restore (cr);
			if (i) {
				fill_rect (cr, x, y - 5, 1, rows_h + 10, mac_line);
			}
			if (all > rows_h) {
				const double l = std::max (18., rows_h * rows_h / all);
				fill_rounded (cr, x + cw - 14, y + (rows_h - l) * c.top / (all - rows_h), 9, l, 4.5, 0x9a9da0ff);
			}
		}
		fill_rect (cr, list_x, y + rows_h + 6, w - list_x, 1, mac_line);
	}

	/* how it is saved */
	double y = options_y ();
	text (cr, _("Organize my project as:"), 509, y, 13, mac_text, Right, 500);
	mac_check (cr, 516, y, !_in_folder, _("Package"), true, true);
	mac_check (cr, 516, y + 25, _in_folder, _("Folder"), true, true);
	y += 58;
	text (cr, _("Copy the following files into your project:"), 509, y, 13, mac_text, Right, 500);
	/* what this program always does, or does not have, is off */
	const Option options[] = {
		{ N_("Audio files"), _media, !_first },
		{ N_("Sampler audio data"), true, false },
		{ N_("Alchemy audio data"), false, false },
		{ N_("Ultrabeat audio data"), false, false },
		{ N_("Space Designer impulse responses"), false, false },
		{ N_("Movie file"), false, false },
		{ N_("Include Logic Pro library content"), false, false },
	};
	for (Option const& o : options) {
		mac_check (cr, 516, y, o.on, _(o.name), o.usable);
		y += 25;
	}
	fill_rect (cr, list_x, h - 58, w - list_x, 1, mac_line);
	text (cr, _why, 312, h - 26, 12, 0xe8a33dff, Left, 500, 358);
}

void
SaveSheet::body_press (double x, double y)
{
	if (x < list_x) {
		for (auto const& p : _places) {
			if (p.icon && fabs (y - p.y) < 15 && p.y < sheet_height () - 30) {
				go (p.path);
				return;
			}
		}
		return;
	}
	if (y >= tool_y && y < tool_y + 24) {
		if (x >= 189 && x < 234) {
			std::vector<std::string>&from = x < 211 ? _back : _forward, &to = x < 211 ? _forward : _back;
			if (!from.empty ()) {
				const std::string p = from.back ();
				from.pop_back ();
				to.push_back (_folder);
				go (p, false);
			}
		} else if (x >= 411 && x < 606) {
			locations ();
		} else if (x >= 616 && x < 638) {
			_open = !_open;
			lay_out ();
		}
		return;
	}
	if (_open && y >= rows_y () && y < rows_y () + rows_h) {
		const double cw = (sheet_width () - list_x) / shown_columns;
		const size_t i  = (size_t) ((x - list_x) / cw);
		if (i >= _columns.size ()) {
			return;
		}
		Column&      c = _columns[i];
		const double in = x - list_x - i * cw, all = c.items.size () * row_h;
		if (in > cw - 18) {
			c.top = std::max (0., std::min (all - rows_h, (y - rows_y ()) / rows_h * all - rows_h / 2));
			redraw ();
			return;
		}
		const size_t k = (size_t) ((y - rows_y () + c.top) / row_h);
		if (k >= c.items.size ()) {
			go (c.path);
		} else if (c.items[k].folder) {
			const double      top = c.top;
			const std::string in  = c.path;
			go (c.items[k].path);
			/* the list that was pressed does not jump */
			for (auto& n : _columns) {
				if (n.path == in) {
					n.top = top;
				}
			}
		} else {
			/* a project: its name, as a beginning */
			_entry.set_text (c.items[k].name.substr (0, c.items[k].name.size () - 7));
		}
		return;
	}
	const double o = options_y ();
	if (x >= 516) {
		if (fabs (y - o) < 12 || fabs (y - o - 25) < 12) {
			_in_folder = y > o + 12;
			check ();
		} else if (fabs (y - o - 58) < 12 && !_first) {
			_media = !_media;
			redraw ();
		}
	}
}

void
SaveSheet::body_motion (double x, double y)
{
	_wheel_x = x;
	int now  = -1;
	if (x >= 0 && x < list_x) {
		for (size_t i = 0; i < _places.size (); ++i) {
			if (_places[i].icon && fabs (y - _places[i].y) < 15) {
				now = i;
			}
		}
	}
	if (now != _hover) {
		_hover = now;
		redraw ();
	}
}

bool
SaveSheet::scrolled (GdkEventScroll* ev)
{
	const double cw = (sheet_width () - list_x) / shown_columns;
	const int    i  = (int) floor ((_wheel_x - list_x) / cw);
	if (_open && i >= 0 && i < (int) _columns.size () && (ev->direction == GDK_SCROLL_UP || ev->direction == GDK_SCROLL_DOWN)) {
		Column& c = _columns[i];
		c.top     = std::max (0., std::min (std::max (0., c.items.size () * row_h - rows_h), c.top + (ev->direction == GDK_SCROLL_UP ? -44 : 44)));
		redraw ();
	}
	return true;
}

/* ---- without the pointer ---- */

std::vector<Sheet::Field>
SaveSheet::fields ()
{
	return {
		{ _("Save As"), _name, {}, true },
		{ _("Where"), _folder, {}, true },
		{ _("Organize my project as"), _in_folder ? _("Folder") : _("Package"), { _("Package"), _("Folder") }, true },
		{ _("Audio files"), _media ? "true" : "false", { "true", "false" }, !_first },
	};
}

std::string
SaveSheet::set_field (std::string const& label, std::string const& value)
{
	if (label == _("Save As")) {
		_entry.set_text (value);
	} else if (label == _("Where")) {
		if (!is_dir (value)) {
			return "There is no such folder";
		}
		go (value);
	} else if (label == _("Organize my project as")) {
		_in_folder = value == _("Folder");
		check ();
	} else if (label == _("Audio files") && !_first) {
		_media = value == "true" || value == "1";
		redraw ();
	} else {
		return "There is no field with that name";
	}
	return "";
}

} // namespace Logic
