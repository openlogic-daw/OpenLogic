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

/* ---- right panel ---- */

SidePanel::SidePanel (Editor& e)
	: _editor (e)
	, _page (Lists)
	, _tab (0)
	, _notes_tab (0)
	, _edge (1, 10, [] (cairo_t* cr, double w, double h) { fill_rect (cr, 0, 0, w, h, 0x0a0a0aff); })
	, _columns (-1, 24, [this] (cairo_t* cr, double w, double h) {
		static char const* const heads[] = { N_("Position"), N_("Name"), N_("Track"), N_("Length") };
		static char const* const notes[] = { N_("Position"), N_("Note"), N_("Vel"), N_("Length") };
		const bool in  = _tab == 0 && _inside.lock ();
		fill_rect (cr, 0, 0, w, h, 0x222222ff);
		fill_rect (cr, 0, h - 1, w, 1, 0x111111ff);
		const double x[] = { 10, 90, w - 120, w - 76 };
		for (int i = 0; i < 4; ++i) {
			char const* n = in ? notes[i] : heads[i];
			if (_tab == 2 && i == 1) {
				n = N_("Tempo");
			} else if (_tab == 3 && i == 1) {
				n = N_("Signature");
			}
			if (_tab != 0 && i > 1 && !(_tab == 1 && i == 3)) {
				continue;
			}
			text (cr, _(n), x[i], 11.5, 12, 0x999999ff);
		}
		icon (cr, "mas", w - 24, 5, 13, 0xbbbbbbff);
	})
	, _list (23)
	, _files (42)
	, _state (0)
	, _filling (false)
{
	set_size_request (px (336), -1);

	_list.set_background (0x222222ff);
	_files.set_background (0x222222ff);
	_list.set_message (_("Nothing here yet"));
	_files.set_message (_("No audio files"));

	_list.paint_row = [this] (cairo_t* cr, int i, double y, double w, bool hover) {
		Event const& v = _events[i];
		fill_rect (cr, 0, y, w, 23, v.selected ? 0x1451bdff : hover ? 0x2e2e2eff : i % 2 ? 0x222222ff : 0x1b1b1bff);
		const double yc = y + 11.5;
		text (cr, position_text (v.at, false), 10, yc, 12, 0xecececff, Left, 300, 74, Tabular);
		text (cr, v.name, 90, yc, 12, 0xecececff, Left, 300, w - 120 - 90 - 6, Tabular);
		text (cr, v.third, w - 120, yc, 12, 0xecececff, Left, 300, 38, Tabular);
		text (cr, v.length, w - 76, yc, 12, 0xecececff, Left, 300, 66, Tabular);
	};

	_files.paint_row = [this] (cairo_t* cr, int i, double y, double w, bool hover) {
		Event const& v = _events[i];
		fill_rect (cr, 0, y, w, 42, v.selected ? 0x1451bdff : hover ? 0x2e2e2eff : i % 2 ? 0x222222ff : 0x1b1b1bff);
		fill_rounded (cr, 10, y + 6, 74, 30, 4, 0x0e0e0eff);
		std::vector<float>& p = _peaks[v.source->id ()];
		if (p.empty ()) {
			std::shared_ptr<AudioSource> a = std::dynamic_pointer_cast<AudioSource> (v.source);
			const samplecnt_t            n = v.source->length ().samples ();
			std::vector<PeakData>        d (74);
			p.assign (74, 0);
			if (a && n > 74 && a->read_peaks (&d[0], 74, 0, n, n / 74.) == 0) {
				for (int k = 0; k < 74; ++k) {
					p[k] = std::min (1.f, std::max (d[k].max, -d[k].min));
				}
			}
		}
		set_color (cr, v.color);
		for (int k = 0; k < 74; ++k) {
			const double a = std::max (.5, p[k] * 13.);
			cairo_rectangle (cr, 10 + k, y + 21 - a, 1, 2 * a);
		}
		cairo_fill (cr);
		text (cr, v.name, 94, y + 14, 13, 0xecececff, Left, 300, w - 104);
		text (cr, v.third, 94, y + 30, 11, v.selected ? 0xdce6ffff : 0x888888ff, Left, 300, w - 104);
	};
	for (RowList* l : { &_list, &_files }) {
		l->Clicked.connect (sigc::mem_fun (*this, &SidePanel::clicked));
		l->Activated.connect (sigc::mem_fun (*this, &SidePanel::activated));
		l->Context.connect (sigc::mem_fun (*this, &SidePanel::context));
	}
	_columns.add_events (Gdk::BUTTON_PRESS_MASK);
	_columns.signal_button_press_event ().connect ([this] (GdkEventButton* ev) {
		if (ev->x / scale () > _columns.design_width () - 30) {
			add_event ();
		}
		return true;
	}, false);

	_text.set_wrap_mode (Gtk::WRAP_WORD_CHAR);
	_text.modify_base (Gtk::STATE_NORMAL, Gdk::Color ("#161616"));
	_text.modify_base (Gtk::STATE_SELECTED, Gdk::Color ("#1451bd"));
	_text.modify_base (Gtk::STATE_ACTIVE, Gdk::Color ("#1451bd"));
	_text.modify_text (Gtk::STATE_NORMAL, Gdk::Color ("#ffffff"));
	_text.set_left_margin (px (12));
	_text.set_right_margin (px (12));
	_text.set_pixels_above_lines (px (4));
	_text.get_buffer ()->signal_changed ().connect (sigc::mem_fun (*this, &SidePanel::store_notes));
	_scroll.set_policy (Gtk::POLICY_NEVER, Gtk::POLICY_AUTOMATIC);
	_scroll.set_shadow_type (Gtk::SHADOW_NONE);
	_scroll.add (_text);
	Gtk::Alignment* a = Gtk::manage (new Gtk::Alignment (0, 0, 1, 1));
	a->set_padding (px (10), px (10), px (10), px (10));
	a->add (_scroll);
	_note_box.modify_bg (Gtk::STATE_NORMAL, Gdk::Color ("#222222"));
	_note_box.add (*a);
	a->show_all ();

	_box.pack_start (_tabs, false, false);
	_box.pack_start (_columns, false, false);
	_box.pack_start (_list, true, true);
	_box.pack_start (_files, true, true);
	_box.pack_start (_note_box, true, true);
	pack_start (_edge, false, false);
	pack_start (_box, true, true);
	_box.show ();
	_edge.show ();
	_tabs.show ();
	_tabs.Chosen.connect (sigc::mem_fun (*this, &SidePanel::tab));

	set_page (Lists);
	_timer = Timers::rapid_connect (sigc::mem_fun (*this, &SidePanel::poll));
}

SidePanel::~SidePanel ()
{
	_timer.disconnect ();
}

void
SidePanel::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
	_events.clear ();
	_peaks.clear ();
	_noted.reset ();
	_inside.reset ();
	_state = 0;
	_list.set_count (0);
	_files.set_count (0);
	show_notes ();
}

void
SidePanel::set_page (Page p)
{
	_page = p;
	p == Lists ? _columns.show () : _columns.hide ();
	p == Lists ? _list.show () : _list.hide ();
	p == Files ? _files.show () : _files.hide ();
	p == Notes ? _note_box.show () : _note_box.hide ();
	tab (p == Lists ? _tab : p == Notes ? _notes_tab : _files_tab);
}

void
SidePanel::set_list (int i)
{
	_tab = i;
	set_page (Lists);
}

void
SidePanel::tab (int i)
{
	switch (_page) {
		case Lists:
			_tab = i;
			_tabs.set_tabs ({ _("Event"), _("Marker"), _("Tempo"), _("Signature") }, i);
			break;
		case Notes:
			_notes_tab = i;
			_tabs.set_tabs ({ _("Project"), _("Track") }, i);
			_noted.reset ();
			show_notes ();
			break;
		case Files:
			_files_tab = i;
			_tabs.set_tabs ({ _("Project"), _("All") }, i);
			break;
	}
	_state = 0;
	_events.clear ();
	_list.set_count (0);
	_files.set_count (0);
	_columns.queue_draw ();
	poll ();
}

void
SidePanel::show_notes ()
{
	std::string s;
	if (_session) {
		if (_notes_tab == 0) {
			s = ARDOUR_UI::instance ()->gui_object_state->get_string (X_("logic project"), X_("notes"));
		} else if (RouteTimeAxisView* t = selected_track (_editor)) {
			_noted = t->route ();
			s      = t->route ()->comment ();
		}
	}
	_filling = true;
	_text.get_buffer ()->set_text (s);
	_text.set_sensitive (_session != 0);
	_filling = false;
}

void
SidePanel::store_notes ()
{
	if (_filling || !_session) {
		return;
	}
	const std::string s = _text.get_buffer ()->get_text ();
	if (_notes_tab == 0) {
		ARDOUR_UI::instance ()->gui_object_state->set_property (X_("logic project"), X_("notes"), s);
		_session->set_dirty ();
	} else if (std::shared_ptr<Route> r = _noted.lock ()) {
		r->set_comment (s, this);
	}
}

static std::string
tempo_text (double bpm)
{
	char b[32];
	snprintf (b, sizeof (b), "%.4f", bpm);
	return b;
}

void
SidePanel::collect (std::vector<Event>& v) const
{
	auto row = [&v] (timepos_t const& at, std::string const& a, std::string const& b = "", std::string const& c = "") -> Event& {
		v.push_back ({ at, a, b, c, false, std::shared_ptr<Region> (), 0, std::shared_ptr<Source> (), 0, 0x8fb4ffff });
		return v.back ();
	};
	if (_page == Files) {
		/* Project: what the regions of the tracks use, with the colour of the track. All: everything that was recorded or imported */
		std::set<std::string>           seen;
		std::map<std::string, uint32_t> used;
		for (auto const& t : _editor.get_track_views ()) {
			RouteTimeAxisView* r = dynamic_cast<RouteTimeAxisView*> (t);
			if (!r || !r->track () || !r->track ()->playlist ()) {
				continue;
			}
			const uint32_t c = tones ((Color) r->route ()->presentation_info ().color () | 0xff).icon;
			r->track ()->playlist ()->foreach_region ([&] (std::shared_ptr<Region> x) {
				for (auto const& s : x->sources ()) {
					if (std::shared_ptr<FileSource> f = std::dynamic_pointer_cast<FileSource> (s)) {
						used.insert ({ f->path (), c });
					}
				}
			});
		}
		char                  rate[16];
		_session->foreach_source ([&] (std::shared_ptr<Source> s) {
			std::shared_ptr<AudioFileSource> f = std::dynamic_pointer_cast<AudioFileSource> (s);
			if (!f || f->empty () || f->path ().empty () || !seen.insert (f->path ()).second) {
				return;
			}
			auto u = used.find (f->path ());
			if (u == used.end () && _files_tab == 0) {
				return;
			}
			snprintf (rate, sizeof (rate), "%g kHz", rint (f->sample_rate () / 100.) / 10);
			/* this is asked several times a second, the file is read once */
			static std::map<std::string, std::string> bits;
			auto                                      b = bits.find (f->path ());
			if (b == bits.end ()) {
				SoundFileInfo info;
				std::string   err, n;
				if (AudioFileSource::get_soundfile_info (f->path (), info, err)) {
					n = info.format_name.find ("24") != std::string::npos ? " \u00b7 24 bits"
					  : info.format_name.find ("16") != std::string::npos ? " \u00b7 16 bits"
					  : info.format_name.find ("loat") != std::string::npos ? " \u00b7 32 bits float" : "";
				}
				b = bits.insert ({ f->path (), n }).first;
			}
			std::string sub = rate + b->second;
			char bpm[24];
			snprintf (bpm, sizeof (bpm), " \u00b7 %g BPM", rint (TempoMap::use ()->tempo_at (timepos_t ()).note_types_per_minute () * 100) / 100);
			Event& e = row (timepos_t (), Glib::path_get_basename (f->path ()), sub + bpm);
			e.source = s;
			if (u != used.end ()) {
				e.color = u->second;
			}
		});
		std::sort (v.begin (), v.end (), [] (Event const& a, Event const& b) { return a.name < b.name; });
		return;
	}
	if (_tab == 0) {
		if (std::shared_ptr<MidiRegion> m = std::dynamic_pointer_cast<MidiRegion> (_inside.lock ())) {
			static char const* const names[] = { "C", "C\u266f", "D", "D\u266f", "E", "F", "F\u266f", "G", "G\u266f", "A", "A\u266f", "B" };
			MidiModel::ReadLock lock (m->model ()->read_lock ());
			for (auto const& n : m->model ()->notes ()) {
				const Beats at = m->position ().beats () + (n->time () - m->start ().beats ());
				if (n->time () < m->start ().beats () || n->time () >= m->start ().beats () + m->length ().beats ()) {
					continue;
				}
				row (timepos_t (at), string_compose ("%1%2", names[n->note () % 12], n->note () / 12 - 2), string_compose ("%1", (int) n->velocity ()), position_text (timepos_t (at + n->length ()), true, timepos_t (at)));
			}
			return;
		}
		int n = 0;
		for (auto const& t : _editor.get_track_views ()) {
			RouteTimeAxisView* r = dynamic_cast<RouteTimeAxisView*> (t);
			if (!r) {
				continue;
			}
			++n;
			if (!r->track () || !r->track ()->playlist ()) {
				continue;
			}
			r->track ()->playlist ()->foreach_region ([&] (std::shared_ptr<Region> x) {
				Event& e = row (x->position (), x->name (), string_compose ("%1", n), position_text (x->end_position (), true, x->position ()));
				e.region = x;
			});
		}
		for (auto& e : v) {
			for (auto const& s : _editor.get_selection ().regions) {
				e.selected = e.selected || s->region () == e.region;
			}
		}
	} else if (_tab == 1) {
		for (auto const& l : _session->locations ()->list ()) {
			if (l->is_hidden () || l->is_session_range () || l->is_auto_loop () || l->is_auto_punch () || l->is_section () || l->is_clock_origin () || l->is_xrun ()) {
				continue;
			}
			if (l->is_mark () || l->is_range_marker ()) {
				row (l->start (), l->name (), "", l->is_mark () ? "" : position_text (l->end (), true, l->start ())).loc = l;
			}
		}
	} else {
		TempoMap::SharedPtr map (TempoMap::use ());
		TempoMap::Metrics   m;
		map->get_metrics (m);
		for (auto const& p : m) {
			Temporal::TempoPoint const* t = dynamic_cast<Temporal::TempoPoint const*> (p);
			Temporal::MeterPoint const* q = dynamic_cast<Temporal::MeterPoint const*> (p);
			if (_tab == 2 && t) {
				row (timepos_t (t->beats ()), tempo_text (t->note_types_per_minute ())).point = t;
			} else if (_tab == 3 && q) {
				row (timepos_t (q->beats ()), string_compose ("%1/%2", (int) q->divisions_per_bar (), (int) q->note_value ())).point = q;
			}
		}
		if (_tab == 3) {
			row (timepos_t (Beats ()), string_compose (_("Key: %1"), _editor.logic_key ()));
		}
	}
	std::stable_sort (v.begin (), v.end (), [] (Event const& a, Event const& b) { return a.at < b.at; });
}

void
SidePanel::poll ()
{
	if (!_session || _session->deletion_in_progress () || !get_mapped ()) {
		return;
	}
	if (_page == Notes) {
		RouteTimeAxisView* t = selected_track (_editor);
		if (_notes_tab == 1 && t && t->route () != _noted.lock ()) {
			show_notes ();
		}
		return;
	}
	std::vector<Event> v;
	collect (v);
	size_t h = v.size () + 1;
	for (auto const& e : v) {
		mix (h, e.at.samples ());
		mix (h, e.name);
		mix (h, e.third);
		mix (h, e.length);
		mix (h, e.selected);
	}
	if (h == _state) {
		return;
	}
	if (_page == Files) {
		for (size_t i = 0; i < v.size () && i < _events.size (); ++i) {
			v[i].selected = _events[i].source == v[i].source && _events[i].selected;
		}
	}
	_state = h;
	_events.swap (v);
	(_page == Files ? _files : _list).set_count (_events.size ());
	_columns.queue_draw ();
}

void
SidePanel::clicked (int i)
{
	if (i < 0 || !_session) {
		return;
	}
	Event const e = _events[i];
	if (_page == Files) {
		for (size_t k = 0; k < _events.size (); ++k) {
			_events[k].selected = (int) k == i;
		}
		_files.queue_draw ();
		return;
	}
	if (!_session->actively_recording ()) {
		_session->request_locate (e.at.samples (), false);
	}
	if (e.region) {
		if (RegionView* rv = _editor.regionview_from_region (e.region)) {
			_editor.get_selection ().set (rv);
		}
	}
}

void
SidePanel::activated (int i)
{
	if (!_session) {
		return;
	}
	if (i < 0) {
		_inside.reset ();
		_state = 0;
		poll ();
		return;
	}
	Event const e = _events[i];
	Gtk::Widget& w = _page == Files ? _files : _list;
	if (_page == Files) {
		/* the whole file at the playhead of the selected track */
		RouteTimeAxisView* t = selected_track (_editor);
		if (!t || !t->track () || t->track ()->data_type () != DataType::AUDIO) {
			notice (_("Choose an audio track"));
			return;
		}
		PropertyList p;
		p.add (Properties::start, timepos_t (0));
		p.add (Properties::length, e.source->length ());
		p.add (Properties::name, Glib::path_get_basename (e.name));
		std::shared_ptr<Playlist> pl = t->track ()->playlist ();
		_editor.begin_reversible_command (_("add audio file"));
		pl->clear_changes ();
		pl->add_region (RegionFactory::create (e.source, p, true), timepos_t (_session->transport_sample ()));
		_editor.add_command (new StatefulDiffCommand (pl));
		_editor.commit_reversible_command ();
	} else if (_tab == 0 && _inside.lock ()) {
		_inside.reset ();
		_state = 0;
		poll ();
	} else if (_tab == 0) {
		if (std::dynamic_pointer_cast<MidiRegion> (e.region)) {
			_inside = e.region;
			_state  = 0;
			poll ();
		}
	} else if (_tab == 1) {
		Location* l = e.loc;
		ask (w, _("Marker Name"), l->name (), [this, l] (std::string const& s) {
			Locations::LocationList const& all = _session->locations ()->list ();
			if (std::find (all.begin (), all.end (), l) != all.end ()) {
				l->set_name (s);
			}
		});
	} else if (_tab == 2) {
		const timepos_t at = e.at;
		ask (w, _("Tempo"), e.name, [this, at] (std::string const& s) { _editor.logic_set_tempo_at (at, atof (s.c_str ())); });
	} else if (e.point) {
		const timepos_t at = e.at;
		ask (w, _("Signature"), e.name, [this, at] (std::string const& s) {
			int n = 0, d = 0;
			if (sscanf (s.c_str (), "%d/%d", &n, &d) == 2 && n > 0 && n < 33 && (d == 1 || d == 2 || d == 4 || d == 8 || d == 16)) {
				TempoMapChange tmc (_editor, _("set time signature"));
				tmc.map ().set_meter (Meter (n, d), at);
			}
		});
	}
}

void
SidePanel::add_event ()
{
	if (!_session) {
		return;
	}
	const timepos_t now (_session->transport_sample ());
	if (_tab == 1) {
		ActionManager::do_action ("Common", "add-location-from-playhead");
	} else if (_tab == 2) {
		ask (_list, _("Tempo"), tempo_text (TempoMap::use ()->tempo_at (now).note_types_per_minute ()), [this, now] (std::string const& s) {
			const double bpm = atof (s.c_str ());
			if (bpm >= 5 && bpm <= 990) {
				TempoMapChange tmc (_editor, _("add tempo"));
				tmc.map ().set_tempo (Tempo (bpm, tmc.map ().tempo_at (now).note_type ()), timepos_t (now.beats ().round_to_beat ()));
			}
		});
	} else if (_tab == 3) {
		ask (_list, _("Signature"), "3/4", [this, now] (std::string const& s) {
			int n = 0, d = 0;
			if (sscanf (s.c_str (), "%d/%d", &n, &d) == 2 && n > 0 && n < 33 && (d == 1 || d == 2 || d == 4 || d == 8 || d == 16)) {
				TempoMapChange tmc (_editor, _("add time signature"));
				const BBT_Time b = tmc.map ().bbt_at (now).round_down_to_bar ();
				tmc.map ().set_meter (Meter (n, d), timepos_t (tmc.map ().quarters_at (BBT_Argument (b))));
			}
		});
	}
}

void
SidePanel::context (int i, GdkEventButton* ev)
{
	Gtk::Menu* m = fresh (_menu);
	if (i < 0 || !_session) {
		if (_page == Lists && _tab) {
			item (*m, _("Create"), [this] () { add_event (); });
			m->popup (ev->button, ev->time);
		}
		return;
	}
	Event const e = _events[i];
	clicked (i);
	if (_page == Files) {
		item (*m, _("Play"), [this, e] () {
			PropertyList p;
			p.add (Properties::start, timepos_t (0));
			p.add (Properties::length, e.source->length ());
			p.add (Properties::name, e.name);
			_session->audition_region (RegionFactory::create (e.source, p, false));
		});
		item (*m, _("Stop"), [this] () { _session->cancel_audition (); });
		item (*m, _("Add to Tracks at Playhead"), [this, i] () { activated (i); });
		separator (*m);
		action_item (*m, "Main", "CleanupUnusedSources", _("Delete Unused Files\u2026"));
	} else if (_tab == 0) {
		if (e.region) {
			item (*m, _("Open Notes"), [this, i] () { activated (i); }, std::dynamic_pointer_cast<MidiRegion> (e.region) != 0);
			action_item (*m, "Editing", "editor-delete", _("Delete"));
		}
	} else {
		item (*m, _tab == 1 ? _("Rename\u2026") : _("Edit\u2026"), [this, i] () { activated (i); });
		if (_tab == 1) {
			item (*m, _("Delete"), [this, e] () { _session->locations ()->remove (e.loc); });
		} else if (e.point) {
			const int  tab  = _tab;
			const bool keep = i == 0 || e.at.beats () == Beats ();
			item (*m, _("Delete"), [this, tab, e] () {
				TempoMapChange tmc (_editor, tab == 2 ? _("remove tempo") : _("remove time signature"));
				if (tab == 2) {
					tmc.map ().remove_tempo (tmc.map ().tempo_at (e.at));
				} else {
					tmc.map ().remove_meter (tmc.map ().meter_at (e.at));
				}
			}, !keep);
		}
	}
	m->popup (ev->button, ev->time);
}

} // namespace Logic
