/*
 * OpenLogic - plug-in windows
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <map>
#include <memory>
#include <string>
#include <vector>

#include <ytkmm/box.h>
#include <ytkmm/menu.h>

#include "ardour/plugin.h"

#include "logic_widgets.h"
#include "plugin_ui.h"

namespace ARDOUR {
	class AutomationControl;
	class PlugInsertBase;
	class PluginInsert;
}

namespace Logic {

/** A plug-in that has just been put in a channel strip gets the setting that was
 * saved with Save As Default, if there is one. @return whether there was */
bool load_default (std::shared_ptr<ARDOUR::PlugInsertBase>);

/** Title, power, settings, Compare, Copy and Paste */
class PluginHeader : public Area
{
public:
	Skin skin () const { return NoSkin; }
	PluginHeader (Gtk::Window&, PlugUIBase&, std::shared_ptr<ARDOUR::PlugInsertBase>);
	~PluginHeader ();
	/** the setting after this one (1), or before it (-1) */
	void step (int);
	/** narrower plug-ins leave a gap at their right */
	static constexpr double min_width = 260;

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);

private:
	enum Part { Nothing, Close, Link, Power, Setting, Before, After, Compare, Copy, Paste, More };
	typedef std::map<uint32_t, double> Values;

	Part   part_at (double, double) const;
	double right (Part) const;
	/** there is room for the arrows */
	bool   arrows () const;
	/** of the settings menu, less than usual in a narrow plug-in */
	double setting_width () const;
	/** all the settings, in the order of the menu */
	std::vector<ARDOUR::Plugin::PresetRecord> settings () const;
	void   copy ();
	void   paste ();
	void   settings_menu ();
	void   more_menu ();
	Values values () const;
	void   apply (Values const&);

	Gtk::Window&                            _window;
	PlugUIBase&                             _ui;
	std::shared_ptr<ARDOUR::PlugInsertBase> _pib;
	std::shared_ptr<ARDOUR::PluginInsert>   _pi;
	Part                                    _hover;
	Values                                  _original, _edited;
	bool                                    _comparing;
	size_t                                  _state;
	std::unique_ptr<Gtk::Menu>              _menu;
	sigc::connection                        _timer;

	static Values      _clipboard;
	static std::string _clipboard_id;
};

/** Name of the plug-in; the corner resizes the window */
class PluginFooter : public Area
{
public:
	Skin skin () const { return NoSkin; }
	PluginFooter (Gtk::Window&, std::string const&, bool resizable);

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);

private:
	Gtk::Window& _window;
	std::string  _name;
	bool         _resizable;
};

/** Controls for plug-ins that have no window of their own, and the
 * Channel EQ */
class PluginControls : public PlugUIBase, public Gtk::VBox
{
public:
	PluginControls (std::shared_ptr<ARDOUR::PlugInsertBase>);
	~PluginControls ();

	gint get_preferred_height ();
	gint get_preferred_width ();
	bool resizable () { return false; }
	bool start_updating (GdkEventAny*) { return false; }
	bool stop_updating (GdkEventAny*) { return false; }

private:
	typedef std::shared_ptr<ARDOUR::AutomationControl> Control;
	class Face;
	class Knobs;
	class Eq;

	static Face*       channel_eq (std::shared_ptr<ARDOUR::PlugInsertBase>);
	static std::string value_text (Control);

	Face*            _face;
	sigc::connection _timer;
};

} // namespace Logic
