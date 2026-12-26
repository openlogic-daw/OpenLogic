/*
 * OpenLogic - Browser, lists, notes and project files
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include "pbd/controllable.h"

#include "ardour/audiofilesource.h"
#include "ardour/audioregion.h"
#include "ardour/audiosource.h"
#include "ardour/file_source.h"
#include "ardour/location.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/playlist.h"
#include "ardour/plugin_insert.h"
#include "ardour/plugin_manager.h"
#include "ardour/region_factory.h"
#include "ardour/session.h"
#include "ardour/smf_source.h"
#include "ardour/source_factory.h"
#include "ardour/srcfilesource.h"

#include "editor.h"
#include "gui_thread.h"
#include "logic_browser.h"
#include "logic_dialogs.h"
#include "logic_editors.h"
#include "logic_menus.h"
#include "region_view.h"
#include "route_time_axis.h"
#include "selection.h"
#include "tempo_map_change.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

/* ---- list ---- */

RowList::RowList (double rh)
	: Area (-1, 60)
	, _rh (rh)
	, _top (0)
	, _count (0)
	, _hover (-1)
	, _end ([this] () { queue_draw (); })
{
}

void
RowList::set_count (int n)
{
	_count = n;
	queue_draw ();
}

void
RowList::clamp (double h)
{
	_top = std::max (0., std::min (_count * _rh - h, _top));
}

void
RowList::show_row (int i)
{
	const double h = design_height ();
	if (i * _rh < _top) {
		_top = i * _rh;
	} else if ((i + 1) * _rh > _top + h) {
		_top = (i + 1) * _rh - h;
	}
	queue_draw ();
}

void
RowList::paint (cairo_t* cr, double w, double h)
{
	clamp (h);
	if (!_count) {
		text (cr, _message, w / 2, 32, 13, 0x7d7d7dff, Center);
		return;
	}
	const double keep = _top;
	_top += _end.value ();
	for (int i = std::max (0, (int) (_top / _rh)); i < _count && i * _rh < _top + h; ++i) {
		cairo_save (cr);
		cairo_rectangle (cr, 0, i * _rh - _top, w, _rh);
		cairo_clip (cr);
		paint_row (cr, i, i * _rh - _top, w, i == _hover);
		cairo_restore (cr);
	}
	_top = keep;
	if (_count * _rh > h) {
		const double l = std::max (24., h * h / (_count * _rh));
		fill_rounded (cr, w - 9, 2 + (h - 4 - l) * _top / (_count * _rh - h), 6, l, 3, 0xffffff38);
	}
}

bool
RowList::on_button_press_event (GdkEventButton* ev)
{
	const int i = (int) floor ((ev->y / scale () + _top) / _rh);
	editor_unfocus ();
	if (ev->button == 3 && ev->type == GDK_BUTTON_PRESS) {
		Context (i < _count ? i : -1, ev);
	} else if (ev->button == 1 && ev->type == GDK_BUTTON_PRESS) {
		Clicked (i < _count ? i : -1);
	} else if (ev->button == 1 && ev->type == GDK_2BUTTON_PRESS) {
		Activated (i < _count ? i : -1);
	}
	return true;
}

bool
RowList::on_motion_notify_event (GdkEventMotion* ev)
{
	const int i = (int) floor ((ev->y / scale () + _top) / _rh);
	if (i != _hover) {
		_hover = i;
		queue_draw ();
	}
	return false;
}

bool
RowList::on_leave_notify_event (GdkEventCrossing*)
{
	_hover = -1;
	queue_draw ();
	return false;
}

bool
RowList::on_scroll_event (GdkEventScroll* ev)
{
	_end.scroll (_top, (ev->direction == GDK_SCROLL_UP ? -1 : ev->direction == GDK_SCROLL_DOWN ? 1 : 0) * 60, 0, _count * _rh - design_height ());
	clamp (design_height ());
	queue_draw ();
	return true;
}

/* ---- browser ---- */

static char const* const kind_all = N_("All");

class Browser::Categories : public Area
{
public:
	Categories (Browser& b) : Area (142, 100), _b (b), _hover (-1) {}

private:
	struct Row {
		char const* name;
		char const* icon; /* null: a line, empty: a title */
	};
	static std::vector<Row> const& rows ()
	{
		static const std::vector<Row> v = {
			{ kind_all, "cuadros" }, { "", 0 }, { N_("Instruments"), "teclas" }, { N_("Effects"), "perilla" }, { "", 0 }, { N_("Plug-in Presets"), "ajustes" }, { "", 0 },
			{ N_("Locations"), "" }, { N_("Project"), "carpeta" }, { N_("Home"), "carpeta" }, { N_("Desktop"), "carpeta" }, { N_("Music"), "carpeta" },
		};
		return v;
	}
	static double height_of (Row const& r) { return !r.icon ? 17 : !*r.icon ? 22 : 25; }

	int at (double yy) const
	{
		double y = 8;
		int    i = 0;
		for (auto const& r : rows ()) {
			if (yy >= y && yy < y + height_of (r)) {
				return r.icon && *r.icon ? i : -1;
			}
			y += height_of (r);
			++i;
		}
		return -1;
	}

	void paint (cairo_t* cr, double w, double h)
	{
		double y = 8;
		int    i = 0;
		fill_rect (cr, 0, 0, w, h, 0x222222ff);
		fill_rect (cr, w - 1, 0, 1, h, 0x151515ff);
		for (auto const& r : rows ()) {
			if (!r.icon) {
				fill_rect (cr, 10, y + 8, w - 21, 1, 0x353535ff);
			} else if (!*r.icon) {
				text (cr, _(r.name), 14, y + 8, 11.5, 0x888888ff);
			} else {
				const bool on = _b._cat == r.name;
				if (on || _hover == i) {
					fill_rounded (cr, 6, y, w - 13, 25, 5, on ? 0x3a3a3aff : 0xffffff0d);
				}
				icon (cr, r.icon, 14, y + 5.5, 14, 0xecececff, 0x222222ff);
				text (cr, _(r.name), 36, y + 12.5, 13, 0xecececff);
			}
			y += height_of (r);
			++i;
		}
	}
	bool on_button_press_event (GdkEventButton* ev)
	{
		const int i = at (ev->y / scale ());
		if (i >= 0) {
			_b.choose (rows ()[i].name);
			queue_draw ();
		}
		return true;
	}
	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		const int i = at (ev->y / scale ());
		if (i != _hover) {
			_hover = i;
			queue_draw ();
		}
		return false;
	}
	bool on_leave_notify_event (GdkEventCrossing*)
	{
		_hover = -1;
		queue_draw ();
		return false;
	}

	Browser& _b;
	int      _hover;
};

class Browser::Tags : public Area
{
public:
	Tags (Browser& b) : Area (-1, 1), _b (b), _hover (-1) {}

	void set (std::vector<std::string> const& v)
	{
		_names = v;
		_hover = -1;
		/* 380 - 142 of the categories - the line at the right */
		double x = 8, y = 8;
		_boxes.clear ();
		for (auto const& n : _names) {
			const double w = text_width (n, 11.5) + 14;
			if (x > 8 && x + w > 237 - 8) {
				x = 8;
				y += 24;
			}
			_boxes.push_back ({ x, y, w });
			x += w + 4;
		}
		if (_names.size () > 1) {
			set_design_size (-1, y + 28);
			show ();
		} else {
			hide ();
		}
		queue_draw ();
	}

private:
	struct Box {
		double x, y, w;
	};
	int at (double x, double y) const
	{
		for (size_t i = 0; i < _boxes.size (); ++i) {
			if (x >= _boxes[i].x && x < _boxes[i].x + _boxes[i].w && y >= _boxes[i].y && y < _boxes[i].y + 20) {
				return i;
			}
		}
		return -1;
	}
	void paint (cairo_t* cr, double w, double h)
	{
		static Color const cols[] = { 0xc85a12ff, 0x8b35b8ff, 0x1f8a57ff, 0x2a68c8ff, 0xb02c6dff, 0x8a7412ff, 0x3c7f8fff, 0x6d5ad0ff };
		fill_rect (cr, 0, 0, w, h, 0x161616ff);
		for (size_t i = 0; i < _boxes.size (); ++i) {
			const Color c  = cols[i % 8];
			const bool  on = _b._on.count (_names[i]);
			Color       fg = 0xff;
			for (int s = 8; s <= 24; s += 8) {
				fg |= (Color) rint (((c >> s) & 255) * .65 + 255 * .35) << s;
			}
			fill_rounded (cr, _boxes[i].x, _boxes[i].y, _boxes[i].w, 20, 4.5, on ? c : _hover == (int) i ? 0x2a2a2aff : 0x0f0f0fff);
			text (cr, _names[i], _boxes[i].x + 7, _boxes[i].y + 10, 11.5, on ? 0xffffffff : fg);
		}
	}
	bool on_button_press_event (GdkEventButton* ev)
	{
		const int i = at (ev->x / scale (), ev->y / scale ());
		if (i >= 0) {
			if (!_b._on.erase (_names[i])) {
				_b._on.insert (_names[i]);
			}
			_b.filter ();
			queue_draw ();
		}
		return true;
	}
	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		const int i = at (ev->x / scale (), ev->y / scale ());
		if (i != _hover) {
			_hover = i;
			queue_draw ();
		}
		return false;
	}
	bool on_leave_notify_event (GdkEventCrossing*)
	{
		_hover = -1;
		queue_draw ();
		return false;
	}

	Browser&                 _b;
	std::vector<std::string> _names;
	std::vector<Box>         _boxes;
	int                      _hover;
};

static void
dark_entry (Gtk::Entry& e, char const* bg)
{
	e.set_has_frame (false);
	e.modify_base (Gtk::STATE_NORMAL, Gdk::Color (bg));
	e.modify_base (Gtk::STATE_SELECTED, Gdk::Color ("#1451bd"));
	e.modify_base (Gtk::STATE_ACTIVE, Gdk::Color ("#1451bd"));
	e.modify_text (Gtk::STATE_NORMAL, Gdk::Color ("#ffffff"));
}

Browser::Browser (Editor& e)
	: _editor (e)
	, _head (-1, 40, [] (cairo_t* cr, double w, double h) {
		fill_rect (cr, 0, 0, w, h, 0x222222ff);
		text (cr, _("Browser"), w / 2, h / 2, 13, 0xffffffff, Center, 400);
	})
	, _glass (27, 26, [] (cairo_t* cr, double, double) {
		fill_rounded (cr, 0, 0, 40, 26, 13, 0x111111ff);
		icon (cr, "lupa", 9, 6, 14, 0x999999ff, 0x111111ff);
	})
	, _cats (0)
	, _tags (0)
	, _list (23)
	, _foot (-1, 29, [this] (cairo_t* cr, double w, double h) {
		fill_rect (cr, 0, 0, w, h, 0x161616ff);
		fill_rect (cr, 0, 0, w, 1, 0x262626ff);
		text (cr, _shown.size () == 1 ? std::string (_("1 item")) : string_compose (_("%1 items"), _shown.size ()), 10, h / 2, 11, 0x888888ff);
	})
	, _edge (1, 10, [] (cairo_t* cr, double w, double h) { fill_rect (cr, 0, 0, w, h, 0x0a0a0aff); })
	, _cat (kind_all)
	, _selected (-1)
	, _loaded (false)
{
	_cats = new Categories (*this);
	_tags = new Tags (*this);
	set_size_request (px (380), -1);

	dark_entry (_entry, "#111111");
	_entry.signal_changed ().connect (sigc::mem_fun (*this, &Browser::filter));
	_search.pack_start (_glass, false, false);
	_search.pack_start (_entry, true, true);
	_search.pack_start (*Gtk::manage (new Painter (13, 26, [] (cairo_t* cr, double w, double) { fill_rounded (cr, w - 40, 0, 40, 26, 13, 0x111111ff); })), false, false);
	Gtk::Alignment* a = Gtk::manage (new Gtk::Alignment (0, 0, 1, 1));
	a->set_padding (0, px (8), px (8), px (8));
	a->add (_search);
	_search_box.modify_bg (Gtk::STATE_NORMAL, Gdk::Color ("#222222"));
	_search_box.add (*a);

	_list.set_background (0x161616ff);
	_list.paint_row = [this] (cairo_t* cr, int i, double y, double w, bool hover) {
		static Color const dots[] = { 0x35c04fff, 0x3d7ff0ff, 0xe6c32eff, 0, 0x3063e8ff };
		Entry const&       x = _shown[i];
		fill_rect (cr, 0, y, w, 23, i == _selected ? 0x1451bdff : hover ? 0x2a2a2aff : i % 2 ? 0x1b1b1bff : 0x161616ff);
		if (x.kind == 3) {
			icon (cr, "carpeta", 8, y + 5, 13, 0x8fb4ffff, 0x161616ff);
		} else {
			cairo_new_path (cr);
			cairo_arc (cr, 14.5, y + 11.5, 4.5, 0, 2 * M_PI);
			set_color (cr, dots[x.kind]);
			cairo_fill (cr);
		}
		text (cr, x.name, 28, y + 11.5, 13, 0xecececff, Left, 300, w - 40);
	};
	_list.Clicked.connect ([this] (int i) {
		_selected = i;
		_list.queue_draw ();
		if (i >= 0 && _shown[i].kind == 4) {
			audition (_shown[i].path);
		} else if (_editor.session () && _editor.session ()->is_auditioning ()) {
			_editor.session ()->cancel_audition ();
		}
	});
	_list.Activated.connect (sigc::mem_fun (*this, &Browser::put));

	_right.pack_start (*Gtk::manage (_tags), false, false);
	_right.pack_start (_list, true, true);
	_right.pack_start (_foot, false, false);
	_columns.pack_start (*Gtk::manage (_cats), false, false);
	_columns.pack_start (_right, true, true);
	_box.pack_start (_head, false, false);
	_box.pack_start (_search_box, false, false);
	_box.pack_start (_columns, true, true);
	pack_start (_box, true, true);
	pack_start (_edge, false, false);
	_box.show_all ();
	_edge.show ();

	signal_map ().connect ([this] () {
		if (!_loaded) {
			_loaded = true;
			load ();
		}
	});
}

void
Browser::choose (std::string const& c)
{
	_cat = c;
	_folder.clear ();
	_on.clear ();
	load ();
}

void
Browser::load ()
{
	_all.clear ();
	const bool all = _cat == kind_all, ins = _cat == "Instruments", fx = _cat == "Effects", pre = _cat == "Plug-in Presets";
	if (all || ins || fx || pre) {
		PluginManager& m = PluginManager::instance ();
		PluginInfoList l;
		for (PluginInfoList const* p : { &m.windows_vst_plugin_info (), &m.lxvst_plugin_info (), &m.vst3_plugin_info (), &m.lv2_plugin_info (), &m.lua_plugin_info (), &m.ladspa_plugin_info () }) {
			l.insert (l.end (), p->begin (), p->end ());
		}
		for (auto const& i : l) {
			const PluginManager::PluginStatusType st = m.get_status (i);
			if (st == PluginManager::Hidden || st == PluginManager::Concealed || i->is_internal ()) {
				continue;
			}
			const int   k = i->is_instrument () ? 0 : 1;
			std::string t = i->type == ARDOUR::Windows_VST || i->type == ARDOUR::LXVST ? "VST" : i->type == ARDOUR::VST3 ? "VST3" : k == 0 ? _("Synthesizer") : i->category.empty () || i->category == "Unknown" ? std::string (_("Other")) : i->category;
			if (all || (ins && k == 0) || (fx && k == 1)) {
				_all.push_back ({ i->name, t, k, i, Plugin::PresetRecord (), "" });
			}
			/* VSTs would have to be loaded to know theirs */
			if ((all || pre) && t != "VST" && t != "VST3") {
				for (auto const& p : i->get_presets (true)) {
					if (p.valid || !p.uri.empty ()) {
						_all.push_back ({ p.label, i->name, 2, i, p, "" });
					}
				}
			}
		}
	} else {
		std::string dir = _folder;
		if (dir.empty ()) {
			Session* s = _editor.session ();
			dir = _cat == "Project" ? (s ? s->path () : "") : _cat == "Desktop" ? Glib::get_user_special_dir (G_USER_DIRECTORY_DESKTOP) : _cat == "Music" ? Glib::get_user_special_dir (G_USER_DIRECTORY_MUSIC) : Glib::get_home_dir ();
			_folder = dir;
		} else {
			_all.push_back ({ "..", "", 3, PluginInfoPtr (), Plugin::PresetRecord (), Glib::path_get_dirname (dir) });
		}
		try {
			Glib::Dir d (dir);
			for (auto const& n : d) {
				const std::string p = Glib::build_filename (dir, n);
				if (n.empty () || n[0] == '.') {
					continue;
				}
				if (Glib::file_test (p, Glib::FILE_TEST_IS_DIR)) {
					_all.push_back ({ n, "", 3, PluginInfoPtr (), Plugin::PresetRecord (), p });
				} else if (AudioFileSource::safe_audio_file_extension (n) || SMFSource::safe_midi_file_extension (n)) {
					_all.push_back ({ n, "", 4, PluginInfoPtr (), Plugin::PresetRecord (), p });
				}
			}
		} catch (Glib::Error const&) {
		}
	}
	std::stable_sort (_all.begin (), _all.end (), [] (Entry const& a, Entry const& b) {
		if (a.kind != b.kind) {
			return a.kind < b.kind;
		}
		return a.kind == 3 && (a.name == ".." || b.name == "..") ? a.name == ".." && b.name != ".." : g_ascii_strcasecmp (a.name.c_str (), b.name.c_str ()) < 0;
	});

	std::vector<std::string> tags;
	for (auto const& e : _all) {
		if (e.kind != 2 && !e.tag.empty () && std::find (tags.begin (), tags.end (), e.tag) == tags.end ()) {
			tags.push_back (e.tag);
		}
	}
	_tags->set (tags);
	filter ();
}

void
Browser::filter ()
{
	const std::string q = Glib::ustring (_entry.get_text ()).casefold ();
	_shown.clear ();
	for (auto const& e : _all) {
		if ((q.empty () || Glib::ustring (e.name).casefold ().find (q) != Glib::ustring::npos) && (_on.empty () || _on.count (e.tag))) {
			_shown.push_back (e);
		}
	}
	_selected = -1;
	_list.set_message (q.empty () ? _("Empty Folder") : _("No Results"));
	_list.set_count (_shown.size ());
	_foot.queue_draw ();
}

void
Browser::audition (std::string const& path)
{
	Session* s = _editor.session ();
	if (!s || !AudioFileSource::safe_audio_file_extension (path)) {
		return;
	}
	SoundFileInfo info;
	std::string   err;
	if (!AudioFileSource::get_soundfile_info (path, info, err)) {
		notice (_("This file could not be read"));
		return;
	}
	SourceList src;
	const bool old = AudioSource::get_build_peakfiles ();
	AudioSource::set_build_peakfiles (false);
	try {
		for (int n = 0; n < info.channels; ++n) {
			std::shared_ptr<AudioFileSource> a = std::dynamic_pointer_cast<AudioFileSource> (SourceFactory::createExternal (DataType::AUDIO, *s, path, n, Source::Flag (AudioFileSource::NoPeakFile), false));
			if (a->sample_rate () != s->nominal_sample_rate ()) {
				src.push_back (std::shared_ptr<Source> (new SrcFileSource (*s, a, SrcGood)));
			} else {
				src.push_back (a);
			}
		}
	} catch (failed_constructor&) {
		src.clear ();
	}
	AudioSource::set_build_peakfiles (old);
	if (src.empty ()) {
		return;
	}
	PropertyList p;
	p.add (Properties::start, timepos_t (0));
	p.add (Properties::length, src[0]->length ());
	p.add (Properties::name, Glib::path_get_basename (path));
	p.add (Properties::layer, 0);
	std::shared_ptr<AudioRegion> r = std::dynamic_pointer_cast<AudioRegion> (RegionFactory::create (src, p, false));
	if (r) {
		r->set_scale_amplitude (1);
		r->set_position (timepos_t (0));
		s->audition_region (r);
	}
}

/** the plug-in goes to the selected track, a file to the playhead */
void
Browser::put (int i)
{
	Session* s = _editor.session ();
	if (i < 0 || !s) {
		return;
	}
	const Entry e = _shown[i];
	if (e.kind == 3) {
		_folder = e.path;
		load ();
		return;
	}
	if (s->is_auditioning ()) {
		s->cancel_audition ();
	}
	RouteTimeAxisView* t = selected_track (_editor);
	if (e.kind == 4) {
		timepos_t                at (s->transport_sample ());
		std::vector<std::string> paths (1, e.path);
		std::shared_ptr<Track>   to = t ? t->track () : std::shared_ptr<Track> ();
		const bool               midi = SMFSource::safe_midi_file_extension (e.path);
		if (to && (to->data_type () == DataType::MIDI) != midi) {
			to.reset ();
		}
		_editor.do_import (paths, Editing::ImportDistinctFiles, to ? Editing::ImportToTrack : Editing::ImportAsTrack, SrcBest, SMFFileAndTrackName, SMFTempoIgnore, at, PluginInfoPtr (), to);
		return;
	}
	std::shared_ptr<Route> r = t ? t->route () : s->master_out ();
	if (!r) {
		return;
	}
	const bool inst = e.info->is_instrument ();
	if (inst && !(r->presentation_info ().flags () & PresentationInfo::MidiTrack)) {
		notice (_("Choose a software instrument track"));
		return;
	}
	if (e.kind == 2) {
		/* the plug-in may be there already */
		for (uint32_t n = 0; ; ++n) {
			std::shared_ptr<Processor> p = r->nth_plugin (n);
			if (!p) {
				break;
			}
			std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (p);
			if (pi && pi->plugin ()->get_info ()->unique_id == e.info->unique_id) {
				pi->load_preset (e.preset);
				notice (string_compose ("%1 \u2192 %2", e.name, r->name ()));
				return;
			}
		}
	}
	PluginPtr p = e.info->load (*s);
	if (!p) {
		notice (_("The plug-in could not be loaded"));
		return;
	}
	std::shared_ptr<Processor> now = r->the_instrument (), neu (new PluginInsert (*s, *r, p));
	int                        err = 0;
	if (inst && now) {
		err = r->replace_processor (now, neu);
	} else {
		err = r->add_processor (neu, PreFader);
	}
	if (err) {
		notice (_("The plug-in does not fit in this channel strip"));
		return;
	}
	if (e.kind == 2) {
		std::dynamic_pointer_cast<PluginInsert> (neu)->load_preset (e.preset);
	}
	notice (string_compose ("%1 \u2192 %2", e.name, r->name ()));
}

} // namespace Logic
