/*
 * OpenLogic - Browser, lists, notes and project files
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <map>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <ytkmm/adjustment.h>
#include <ytkmm/box.h>
#include <ytkmm/entry.h>
#include <ytkmm/menu.h>
#include <ytkmm/scrolledwindow.h>
#include <ytkmm/textview.h>

#include "ardour/plugin.h"
#include "ardour/session_handle.h"

#include "logic_panels.h"
#include "logic_widgets.h"

namespace ARDOUR {
	class Location;
	class Region;
	class Source;
}

class Editor;

namespace Logic {

/** List with rows that are painted when they are seen */
class RowList : public Area
{
public:
	RowList (double row_height);

	sigc::signal<void, int>                  Clicked, Activated;
	sigc::signal<void, int, GdkEventButton*> Context;
	/** a row has been pressed and the pointer goes away with it */
	sigc::signal<void, int, GdkEventMotion*> Dragged;
	/** from Dragged: what is carried is ours, and not of the system. @p Carried has
	 * the place in the screen, and when the button is released the third is true */
	void carry () { _carried = true; }
	sigc::signal<void, int, int, bool> Carried;
	std::function<void (cairo_t*, int, double y, double w, bool hover)> paint_row;

	void set_count (int);
	void set_message (std::string const& s) { _message = s; queue_draw (); }
	void show_row (int);

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_button_release_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);
	bool on_scroll_event (GdkEventScroll*);

private:
	void   clamp (double h);
	int    _pressed = -1;
	bool   _carried = false;
	double _px = 0, _py = 0;
	bool   _bar     = false; ///< the scroll bar is held
	double _rh, _top;
	int    _count, _hover;
	std::string _message;
	Elastic _end;
};

/** Plug-ins by category, their settings, and files */
class Browser : public Gtk::HBox, public ARDOUR::SessionHandlePtr
{
public:
	Browser (Editor&);
	~Browser ();
	/** the file that is being dragged from the list, or nothing */
	std::string const& dragged () const { return _dragged; }

private:
	struct Entry {
		std::string                  name, tag;
		int                          kind; ///< 0 instrument, 1 effect, 2 setting, 3 loop, 4 one-shot
		ARDOUR::PluginInfoPtr        info;
		ARDOUR::Plugin::PresetRecord preset;
		std::string                  path, pack;
		std::vector<std::string>     tags, more; ///< of a sound: its instruments, and the rest that can be searched
		int                          type = 0;   ///< Sample::Type
		int                          beats = 0;  ///< of a loop
	};
	class Categories;
	class Tags;
	class Kinds;
	class Chips;
	class Hints;
	/** one of the things that are searched for: all of them have to be there */
	struct Term {
		enum What { Name, Property, SoundPack } what;
		std::string text;
	};

	void load ();
	void filter ();
	void set_tags ();
	std::vector<std::string> tags_of (Entry const&) const;
	std::string sound_of (Entry const&, bool fine) const;
	void add_term (Term const&);
	std::vector<Term> suggestions () const;
	static void term_icon (cairo_t*, Term::What, double x, double y, uint32_t color, uint32_t bg);
	void choose (std::string const&);
	void window_size (Gtk::Allocation&);
	void fit_window ();
	void put (int);
	void put_in_new_track (Entry const&);
	void head_press (double x);
	void folder_menu ();
	void more_menu ();
	void set_width (double);

	Editor&               _editor;
	Gtk::VBox             _box, _right;
	Painter               _head;
	Gtk::EventBox         _search_box;
	Gtk::HBox             _search;
	Painter               _glass;
	Gtk::Entry            _entry;
	Gtk::HBox             _columns;
	Categories*           _cats;
	Tags*                 _tags;
	Kinds*                _kinds;
	PanelEdge*            _edge;
	Chips*                _chips;
	std::unique_ptr<Hints> _hints;
	std::vector<Term>     _terms;
	std::vector<std::string> _pack_names;
	RowList               _list;
	Painter               _filter, _foot, _plus;
	std::vector<Entry>    _all, _shown;
	std::set<std::string> _on;
	std::string           _cat, _dragged;
	int                   _instrument = -1; ///< the one that is being carried
	bool                  _loops = false, _shots = false; ///< only those
	bool                  _with_tags = false, _by_kind = true, _listen = true;
	double                _width = 512;
	int                   _window = 0;
	std::unique_ptr<Gtk::Menu> _menu;
	int                   _selected;
	bool                  _loaded;
	bool                  _narrow = false;
};

/** List Editors, Note Pad and Project Files */
class SidePanel : public Gtk::HBox, public ARDOUR::SessionHandlePtr
{
public:
	enum Page { Lists, Notes, Files };
	SidePanel (Editor&);
	~SidePanel ();

	void set_session (ARDOUR::Session*);
	void set_page (Page);
	void set_list (int);
	Page page () const { return _page; }

private:
	struct Event {
		Temporal::timepos_t              at, end; ///< with a length if it ends later
		std::string                      name, third;
		bool                             selected;
		std::shared_ptr<ARDOUR::Region>  region;
		ARDOUR::Location*                loc;
		std::shared_ptr<ARDOUR::Source>  source;
		void const*                      point;
		uint32_t                         color;
	};
	void poll ();
	int  _files_tab = 0;
	void collect (std::vector<Event>&) const;
	void clicked (int);
	void activated (int);
	void context (int, GdkEventButton*);
	void tab (int);
	void show_notes ();
	void store_notes ();
	void add_event ();

	Editor&             _editor;
	Page                _page;
	int                 _tab, _notes_tab;
	Painter             _edge;
	Gtk::VBox           _box;
	Tabs                _tabs;
	Painter             _columns;
	RowList             _list, _files;
	Gtk::EventBox       _note_box;
	Gtk::ScrolledWindow _scroll;
	Gtk::TextView       _text;
	std::vector<Event>  _events;
	size_t              _state;
	bool                _filling;
	std::weak_ptr<ARDOUR::Route>  _noted;
	std::weak_ptr<ARDOUR::Region> _inside; ///< region whose notes are listed
	mutable std::map<PBD::ID, std::vector<float> > _peaks;
	std::unique_ptr<Gtk::Menu>    _menu;
	sigc::connection              _timer;
};

} // namespace Logic
