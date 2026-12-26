/*
 * OpenLogic - plug-in windows
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <functional>
#include <map>
#include <memory>
#include <string>
#include <vector>

#include <ytkmm/box.h>
#include <ytkmm/menu.h>

#include "logic_widgets.h"
#include "plugin_ui.h"

namespace ARDOUR {
	class AutomationControl;
	class PlugInsertBase;
	class Plugin;
	class PluginInsert;
	class Session;
}

namespace Logic {

/** Title, power, settings, Compare, Copy and Paste */
class PluginHeader : public Area
{
public:
	PluginHeader (Gtk::Window&, PlugUIBase&, std::shared_ptr<ARDOUR::PlugInsertBase>);
	~PluginHeader ();

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);

private:
	enum Part { Nothing, Close, Link, Power, Setting, Compare, Copy, Paste, More };
	typedef std::map<uint32_t, double> Values;

	Part   part_at (double, double) const;
	double right (Part) const;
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
	static Face*       knobs (std::shared_ptr<ARDOUR::PlugInsertBase>);
	static std::string value_text (Control);

	Face*            _face;
	sigc::connection _timer;
};

/** The effects by families, as in the Audio FX menu of Logic. @p insert has the
 * unique id of the chosen one, the one for two channels */
void effects_menu (Gtk::Menu&, std::function<void (std::string const&)> insert);
/** as in the MIDI FX menu of Logic */
void midi_effects_menu (Gtk::Menu&, std::function<void (std::string const&)> insert);
/** @param id what one of the menus has given
 * @param mono there is only one channel
 * @return 0 if it is not installed */
std::shared_ptr<ARDOUR::Plugin> load_effect (ARDOUR::Session&, std::string const& id, bool mono);

} // namespace Logic
