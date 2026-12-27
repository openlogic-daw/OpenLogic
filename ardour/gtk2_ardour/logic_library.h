/*
 * OpenLogic - Library: whole sounds for a track, chosen with one click
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include <ytkmm/box.h>
#include <ytkmm/entry.h>
#include <ytkmm/eventbox.h>

#include "ardour/plugin.h"
#include "ardour/session_handle.h"

#include "logic_widgets.h"

namespace ARDOUR {
	class Route;
}

class Editor;

namespace Logic {

/** EQ, compression and a little of room, for an audio track */
void load_default_patch (std::shared_ptr<ARDOUR::Route>);

/** Channel strip settings: the patches of the Library, from any strip */
namespace Settings {

enum What { All, Plugins, Sends };

void copy (std::shared_ptr<ARDOUR::Route>);
bool can_paste ();
void paste (std::shared_ptr<ARDOUR::Route>, What);
/** what @p f does to the strip can be undone */
void change (std::shared_ptr<ARDOUR::Route>, std::function<void ()> f);
void step (std::shared_ptr<ARDOUR::Route>, int);
void save (Gtk::Widget&, std::shared_ptr<ARDOUR::Route>);
bool can_remove (std::shared_ptr<ARDOUR::Route>);
void remove (std::shared_ptr<ARDOUR::Route>);

} // namespace Settings

class Library : public Gtk::HBox, public ARDOUR::SessionHandlePtr
{
public:
	Library (Editor&);
	~Library ();

	void set_session (ARDOUR::Session*);

	static Library* instance ();
	/** the list is for this track, although the panel is closed */
	void aim (std::shared_ptr<ARDOUR::Route>);
	void step (int);
	void save_from (Gtk::Widget&);
	bool can_remove () const;
	void remove ();

	/** one of the folders has things inside, one of the leaves is a sound */
	struct Node {
		std::string                      name;
		std::vector<std::unique_ptr<Node> > inside;
		int                              factory = -1; ///< in the table of effects
		ARDOUR::PluginInfoPtr            plugin;
		ARDOUR::Plugin::PresetRecord     preset;
		std::string                      file; ///< patch of the user, or SoundFont
		Node*                            up = 0;
		bool folder () const { return !inside.empty (); }
	};

private:
	class Face;
	class Columns;

	void poll ();
	void load ();
	void choose (Node*);
	void revert ();

	Editor&                      _editor;
	Gtk::VBox                    _box;
	Face*                        _face;
	Gtk::EventBox                _search_box;
	Gtk::HBox                    _search;
	Painter                      _glass;
	Gtk::Entry                   _entry;
	Columns*                     _columns;
	Painter                      _foot, _edge;
	std::unique_ptr<Node>        _root, _found;
	Node*                        _open;   ///< the folder of the column at the left
	Node*                        _chosen; ///< the sound of the track, if it came from here
	std::weak_ptr<ARDOUR::Route> _route;
	bool                         _midi;
	sigc::connection             _timer;
};

} // namespace Logic
