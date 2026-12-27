/*
 * OpenLogic - Plug-in Manager: what is installed, by manufacturer, which
 * plug-ins are used, those that could not be opened, and the folders
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <set>

#include <windows.h>
#include <shlobj.h>

#include <ydk/gdkkeysyms.h>
#include <ydk/gdkwin32.h>

#include "pbd/basename.h"
#include "pbd/convert.h"

#include "ardour/plugin_manager.h"
#include "ardour/plugin_scan_result.h"
#include "ardour/rc_configuration.h"

#include "ardour_ui.h"
#include "logic_dialogs.h"

#include "pbd/i18n.h"

using namespace ARDOUR;

namespace Logic {

namespace {

std::string
ask_folder (Gtk::Window& over)
{
	gunichar2*  t = g_utf8_to_utf16 (_("Choose the folder with your VST plug-ins"), -1, 0, 0, 0);
	BROWSEINFOW b;
	memset (&b, 0, sizeof (b));
	b.hwndOwner = (HWND) gdk_win32_drawable_get_handle (GDK_DRAWABLE (over.get_window ()->gobj ()));
	b.lpszTitle = (wchar_t const*) t;
	b.ulFlags   = BIF_RETURNONLYFSDIRS | BIF_NEWDIALOGSTYLE | BIF_NONEWFOLDERBUTTON;
	const HRESULT ole = OleInitialize (0);
	PIDLIST_ABSOLUTE p = SHBrowseForFolderW (&b);
	g_free (t);
	std::string r;
	if (p) {
		wchar_t path[MAX_PATH] = { 0 };
		if (SHGetPathFromIDListW (p, path)) {
			char* u = g_utf16_to_utf8 ((gunichar2 const*) path, -1, 0, 0, 0);
			r       = u ? u : "";
			g_free (u);
		}
		CoTaskMemFree (p);
	}
	if (SUCCEEDED (ole)) {
		OleUninitialize ();
	}
	return r;
}

const double wide = 980, high = 620, side_w = 220, row_h = 24, top_y = 40 + 46, foot_h = 62;
const double use_x = side_w + 16, name_x = use_x + 40, kind_x = name_x + 270, maker_x = kind_x + 90, state_x = maker_x + 160;
const double list_y = top_y + row_h;

class PluginSheet : public Sheet
{
public:
	PluginSheet ()
		: Sheet (_("Plug-in Manager"), wide, high)
		, _maker (0)
		, _side_top (0)
		, _top (0)
		, _busy (false)
	{
		const double y = high - 44;
		double       x = 20;
		auto add = [this, y, &x] (std::string const& label, std::function<void ()> f) {
			const double w = text_width (label, 13) + 30;
			_buttons.push_back ({ label, x, y, w, false, f });
			x += w + 10;
		};
		add (_("Reset & Rescan Selection"), [this] () { rescan_selection (); });
		add (_("Full Reset & Rescan"), [this] () {
			busy ([] () {
				PluginManager& m = PluginManager::instance ();
				m.clear_vst_cache ();
				m.clear_vst_blacklist ();
				m.clear_vst3_cache ();
				m.clear_vst3_blacklist ();
				m.refresh (false);
			});
		});
		add (_("Add VST Folder…"), [this] () { add_folder (); });
		const double w = text_width (_("Done"), 13) + 34;
		_buttons.push_back ({ _("Done"), wide - 20 - w, y, w, true, [this] () {
			if (!_busy) {
				response (Gtk::RESPONSE_OK);
			}
		} });
		area ().add_events (Gdk::SCROLL_MASK);
		area ().signal_scroll_event ().connect (sigc::mem_fun (*this, &PluginSheet::scrolled));
		PluginScanMessage.connect_same_thread (_scan, [this] (std::string type, std::string path, bool) {
			if (_busy && type != X_("closeme")) {
				_status = string_compose (_("Scanning %1: %2"), type, PBD::basename_nosuffix (path));
				redraw ();
				ARDOUR_UI::instance ()->gui_idle_handler ();
			}
		});
		load ();
	}

	~PluginSheet ()
	{
		PluginManager::instance ().save_statuses ();
	}

private:
	struct Entry {
		std::string   name, maker, state;
		PluginInfoPtr info; ///< none: it could not be opened
		PluginType    type;
		std::string   path;
	};

	void load ()
	{
		PluginManager& m = PluginManager::instance ();
		_all.clear ();
		std::vector<std::shared_ptr<PluginScanLogEntry> > log;
		m.scan_log (log);
		for (auto const& e : log) {
			if (!e->recent () || (e->type () != Windows_VST && e->type () != VST3)) {
				continue;
			}
			for (auto const& i : e->nfo ()) {
				if (m.get_status (i) != PluginManager::Concealed) {
					_all.push_back ({ i->name, i->creator.size () < 2 ? std::string (_("Unknown")) : i->creator, _("successfully scanned"), i, e->type (), e->path () });
				}
			}
			if (e->nfo ().empty ()) {
				const int         r = e->result ();
				std::string const s = r & PluginScanLogEntry::Incompatible ? _("incompatible (32 bit?)") : r & PluginScanLogEntry::TimeOut ? _("did not answer") : r & (PluginScanLogEntry::Error | PluginScanLogEntry::Blacklisted) ? _("could not be opened") : r ? _("not scanned") : _("not a plug-in");
				_all.push_back ({ PBD::basename_nosuffix (e->path ()), _("Not Available"), s, PluginInfoPtr (), e->type (), e->path () });
			}
		}
		for (PluginInfoList const* l : { &m.lv2_plugin_info (), &m.lua_plugin_info () }) {
			for (auto const& i : *l) {
				if (!i->is_internal () && m.get_status (i) != PluginManager::Concealed) {
					_all.push_back ({ i->name, i->creator.size () < 2 ? std::string (_("Unknown")) : i->creator, _("included"), i, i->type, "" });
				}
			}
		}
		std::sort (_all.begin (), _all.end (), [] (Entry const& a, Entry const& b) { return g_utf8_collate (a.name.c_str (), b.name.c_str ()) < 0; });
		const std::string now = _maker < _makers.size () ? _makers[_maker] : std::string ();
		std::set<std::string> s;
		bool                  bad = false;
		for (auto const& e : _all) {
			e.info ? (void) s.insert (e.maker) : (void) (bad = true);
		}
		_makers = { _("All Manufacturers") };
		_makers.insert (_makers.end (), s.begin (), s.end ());
		if (bad) {
			_makers.push_back (_("Not Available"));
		}
		auto f = std::find (_makers.begin (), _makers.end (), now);
		_maker = f == _makers.end () ? 0 : f - _makers.begin ();
		filter ();
	}

	void filter ()
	{
		const std::string q = Glib::ustring (_find).casefold ();
		_shown.clear ();
		_chosen.clear ();
		for (size_t i = 0; i < _all.size (); ++i) {
			Entry const& e = _all[i];
			if ((_maker == 0 || e.maker == _makers[_maker]) && (q.empty () || (Glib::ustring (e.name + " " + e.maker).casefold ()).find (q) != std::string::npos)) {
				_shown.push_back (i);
			}
		}
		_top = 0;
		redraw ();
	}

	/** nothing else is done meanwhile, but the window says what goes on */
	void busy (std::function<void ()> f)
	{
		if (_busy) {
			return;
		}
		_busy   = true;
		_status = _("Scanning…");
		redraw ();
		ARDOUR_UI::instance ()->gui_idle_handler ();
		f ();
		_busy = false;
		_status.clear ();
		load ();
	}

	void rescan_selection ()
	{
		std::set<std::pair<int, std::string> > files;
		for (size_t i : _chosen) {
			if (!_all[_shown[i]].path.empty ()) {
				files.insert (std::make_pair ((int) _all[_shown[i]].type, _all[_shown[i]].path));
			}
		}
		if (!files.empty ()) {
			busy ([files] () {
				size_t n = 0;
				for (auto const& f : files) {
					PluginManager::instance ().rescan_plugin ((PluginType) f.first, f.second, ++n, files.size () + 1);
				}
				PluginManager::instance ().refresh (true);
			});
		}
	}

	void add_folder ()
	{
		if (_busy) {
			return;
		}
		const std::string dir = ask_folder (*this);
		if (dir.empty ()) {
			return;
		}
		auto with = [&dir] (std::string const& p) { return p.empty () ? dir : (";" + p + ";").find (";" + dir + ";") != std::string::npos ? p : p + ";" + dir; };
		Config->set_plugin_path_vst (with (Config->get_plugin_path_vst ()));
		Config->set_plugin_path_vst3 (with (Config->get_plugin_path_vst3 ()));
		Config->save_state ();
		busy ([] () { PluginManager::instance ().refresh (false); });
	}

	double view_h () const { return high - foot_h - list_y; }

	bool scrolled (GdkEventScroll* ev)
	{
		const double d = ev->direction == GDK_SCROLL_UP ? -72 : ev->direction == GDK_SCROLL_DOWN ? 72 : 0;
		if (ev->x / scale () < side_w) {
			_side_top = std::max (0., std::min (_side_top + d, _makers.size () * row_h - (high - foot_h - top_y)));
		} else {
			_top = std::max (0., std::min (_top + d, _shown.size () * row_h - view_h ()));
		}
		redraw ();
		return true;
	}

	bool on_key_press_event (GdkEventKey* ev)
	{
		if (_busy) {
			return true;
		}
		const guint32 u = gdk_keyval_to_unicode (ev->keyval);
		if (ev->keyval == GDK_BackSpace && !_find.empty ()) {
			_find.erase (_find.size () - 1);
			filter ();
			return true;
		}
		if (ev->keyval == GDK_Escape && !_find.empty ()) {
			_find.clear ();
			filter ();
			return true;
		}
		if (u >= 32 && u != 127 && !(ev->state & (GDK_CONTROL_MASK | GDK_MOD1_MASK))) {
			_find += (gunichar) u;
			filter ();
			return true;
		}
		return Sheet::on_key_press_event (ev);
	}

	void body (cairo_t* cr, double w, double h)
	{
		/* what is being looked for */
		fill_rounded (cr, w - 260, 51, 240, 24, 6, 0x111111ff);
		text (cr, _find.empty () ? std::string (_("Search")) : _find.raw () + "|", w - 250, 63, 13, _find.empty () ? 0x7a7a7aff : 0xffffffff, Left, 300, 220);
		text (cr, string_compose (_("%1 plug-ins"), _shown.size ()), side_w + 16, 63, 12.5, 0x999999ff);

		fill_rect (cr, 0, top_y, side_w, h - foot_h - top_y, 0x232323ff);
		cairo_save (cr);
		cairo_rectangle (cr, 0, top_y, side_w, h - foot_h - top_y);
		cairo_clip (cr);
		for (size_t i = 0; i < _makers.size (); ++i) {
			const double y = top_y + i * row_h - _side_top;
			if (i == _maker) {
				fill_rounded (cr, 6, y + 1, side_w - 12, row_h - 2, 5, 0x2b64f9ff);
			}
			text (cr, _makers[i], 16, y + row_h / 2, 13, 0xecececff, Left, 300, side_w - 30);
		}
		cairo_restore (cr);

		fill_rect (cr, side_w, top_y, w - side_w, row_h, 0x2b2b2bff);
		text (cr, _("Use"), use_x, top_y + row_h / 2, 11.5, 0xbbbbbbff);
		text (cr, _("Name"), name_x, top_y + row_h / 2, 11.5, 0xbbbbbbff);
		text (cr, _("Type"), kind_x, top_y + row_h / 2, 11.5, 0xbbbbbbff);
		text (cr, _("Manufacturer"), maker_x, top_y + row_h / 2, 11.5, 0xbbbbbbff);
		text (cr, _("Compatibility"), state_x, top_y + row_h / 2, 11.5, 0xbbbbbbff);
		cairo_save (cr);
		cairo_rectangle (cr, side_w, list_y, w - side_w, view_h ());
		cairo_clip (cr);
		for (size_t i = std::max (0., floor (_top / row_h)); i < _shown.size () && i * row_h - _top < view_h (); ++i) {
			const double y  = list_y + i * row_h - _top, yc = y + row_h / 2;
			Entry const& e  = _all[_shown[i]];
			const Color  fg = e.info ? 0xecececff : 0x8a8a8aff;
			fill_rect (cr, side_w, y, w - side_w, row_h, _chosen.count (i) ? 0x2b64f9ff : i % 2 ? 0x222222ff : 0x1b1b1bff);
			if (e.info) {
				check_box (cr, use_x, yc - 8, PluginManager::instance ().get_status (e.info) != PluginManager::Hidden);
			}
			text (cr, e.name, name_x, yc, 13, fg, Left, 300, kind_x - name_x - 10);
			text (cr, e.info ? (e.info->is_instrument () ? _("Instrument") : _("Effect")) : "", kind_x, yc, 13, fg);
			text (cr, e.info ? e.maker : std::string (), maker_x, yc, 13, fg, Left, 300, state_x - maker_x - 10);
			text (cr, e.state, state_x, yc, 13, fg, Left, 300, w - state_x - 10);
		}
		cairo_restore (cr);
		fill_rect (cr, 0, h - foot_h, w, 1, 0x333333ff);
		if (_busy) {
			fill_rect (cr, side_w, top_y, w - side_w, h - foot_h - top_y, 0x1b1b1be0);
			text (cr, _status, (side_w + w) / 2, (top_y + h - foot_h) / 2, 14, 0xffffffff, Center, 400, w - side_w - 40);
		}
	}

	void body_press (double x, double y)
	{
		if (_busy || y < top_y || y > high - foot_h) {
			return;
		}
		if (x < side_w) {
			const size_t i = floor ((y - top_y + _side_top) / row_h);
			if (i < _makers.size ()) {
				_maker = i;
				filter ();
			}
			return;
		}
		if (y < list_y) {
			return;
		}
		const size_t i = floor ((y - list_y + _top) / row_h);
		if (i >= _shown.size ()) {
			return;
		}
		Entry const& e = _all[_shown[i]];
		if (x < name_x - 8 && e.info) {
			PluginManager& m = PluginManager::instance ();
			m.set_status (e.info->type, e.info->unique_id, m.get_status (e.info) == PluginManager::Hidden ? PluginManager::Normal : PluginManager::Hidden);
		} else {
			Gdk::ModifierType t;
			int               a, b;
			area ().get_window ()->get_pointer (a, b, t);
			if (!(t & Gdk::CONTROL_MASK)) {
				_chosen.clear ();
			}
			if (!_chosen.insert (i).second) {
				_chosen.erase (i);
			}
		}
		redraw ();
	}

	std::vector<Entry>       _all;
	std::vector<size_t>      _shown;
	std::set<size_t>         _chosen;
	std::vector<std::string> _makers;
	size_t                   _maker;
	Glib::ustring            _find;
	std::string              _status;
	double                   _side_top, _top;
	bool                     _busy;
	PBD::ScopedConnection    _scan;
};

} // namespace

void
plugin_manager ()
{
	PluginSheet ().run ();
}

} // namespace Logic
