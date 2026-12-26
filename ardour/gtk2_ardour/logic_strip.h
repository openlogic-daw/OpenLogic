/*
 * OpenLogic - channel strips of the inspector and the Mixer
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

#include <ytkmm/adjustment.h>
#include <ytkmm/box.h>
#include <ytkmm/scrolledwindow.h>

#include "ardour/session_handle.h"

#include "logic_pan.h"
#include "logic_widgets.h"

namespace ARDOUR {
	class AutomationControl;
	class GainControl;
	class PluginInsert;
	class Processor;
	class Route;
	class Send;
}

class MixerStrip;

namespace Logic {

/** One channel strip. Menus and dialogs are those of the MixerStrip that
 * Ardour's Mixer keeps for the same route. */

class Strip : public Area
{
public:
	enum Where { Inspector, Mixer };

	Strip (Where, bool divider = false);
	~Strip ();

	/** @param master show the Master channel instead of the route itself */
	void set_route (std::shared_ptr<ARDOUR::Route>, bool master = false);
	std::shared_ptr<ARDOUR::Route> route () const { return _route.lock (); }
	bool is_master_channel () const { return _master; }

	/** how many places there are for the effects and the sends. Without instrument
	 * tracks there is none for MIDI effects */
	struct Slots {
		int  midi, fx, sends;
		bool operator== (Slots const& o) const { return midi == o.midi && fx == o.fx && sends == o.sends; }
	};
	void set_rows (Slots const&);
	/** makes room for what this channel strip has */
	static void count (std::shared_ptr<ARDOUR::Route>, Slots&);
	static double height_for (Where, Slots const&);
	static void reset_peaks ();
	/** Open the Channel EQ of a channel strip, inserting it if there is none */
	static void open_channel_eq (std::shared_ptr<ARDOUR::Route>);

	/** vertical positions, shared with the labels of the Mixer */
	struct Rows {
		double setting, eq, midi, input, fx, sends, output, group, mode, icon, pan, db, fader, rec, mute, name, end;
	};
	static Rows rows (Where, Slots const&);
	static constexpr double fader_h = 146, cap_h = 36;
	/** height of a level in the meter, 0 to 1 */
	static double meter_pos (double db);

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_button_release_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);
	bool on_scroll_event (GdkEventScroll*);

private:
	enum Part { Nothing, Setting, Eq, MidiFx, MidiFxEmpty, Input, Fx, FxEmpty, SendSlot, SendPower, SendKnob, SendEmpty, Output, GroupSlot, Mode, Icon, Pan, Db, Peak, Fader, Rec, Monitor, Bounce, Mute, Solo, Stack, Name };
	struct Hit {
		Part part;
		int  index;
		bool operator== (Hit const& o) const { return part == o.part && index == o.index; }
	};

	Hit    at (double x, double y) const;
	void   update ();
	void   update_meter ();
	void   draw_slot (cairo_t*, double y, double w, std::string const&, Color bg, Color top, Color fg, bool hover, bool strike = false);
	friend class MixerPanel;
	void   draw_empty (cairo_t*, double y, double h, std::string const&, bool hover);
	void   draw_fader (cairo_t*, double y);
	void   draw_meter (cairo_t*, double y);
	void   help (Hit const&) const;
	double left () const { return _where == Mixer ? 5 : 23; }
	double inner () const;
	double fader_left () const;
	void   mode_menu ();
	void   fx_menu (std::shared_ptr<ARDOUR::Processor>);
	/** @param midi those that go before the instrument */
	void   plugin_menu (guint32 time, bool midi);
	/** the place, for the ProcessorBox, that comes after the MIDI effects */
	int    after_midi () const;
	void   other_plugins ();
	void   insert_effect (std::string const&);
	void   send_menu (std::shared_ptr<ARDOUR::Processor>);
	void   output_menu ();
	void   set_db (double);
	MixerStrip* backend () const;
	std::shared_ptr<ARDOUR::GainControl> gain () const;
	/** what the fader of a channel strip moves: with Sends on Faders, the level of its send, or nothing */
	std::shared_ptr<ARDOUR::GainControl> fader_of (std::shared_ptr<ARDOUR::Route>) const;
	/** Sends on Faders is on and concerns this channel strip */
	bool   shows_send () const;
	std::shared_ptr<ARDOUR::AutomationControl> send_pan () const;
	std::string send_name (std::shared_ptr<ARDOUR::Processor>) const;
	std::string output_name () const;
	std::vector<std::shared_ptr<ARDOUR::Processor> > effects () const;
	std::vector<std::shared_ptr<ARDOUR::Processor> > midi_effects () const;
	std::vector<std::shared_ptr<ARDOUR::Processor> > sends () const;
	std::shared_ptr<ARDOUR::Processor> equalizer () const;
	std::shared_ptr<ARDOUR::AutomationControl> send_level (int) const;

	Where                         _where;
	bool                          _divider, _master;
	std::weak_ptr<ARDOUR::Route>  _route;
	Slots                         _slots;
	Hit                           _hover, _grab;
	PanKnob                       _pan;
	double                        _grab_y, _grab_value;
	std::vector<std::pair<std::weak_ptr<ARDOUR::Route>, double> > _grab_db;
	std::shared_ptr<ARDOUR::AutomationControl> _grab_control;
	double                        _level[2], _peak;
	double                        _held[2];    ///< the mark of the peak in the meter
	gint64                        _held_at[2]; ///< when it was reached
	Stopwatch                     _clock;
	size_t                        _state;
	std::unique_ptr<Gtk::Menu>    _menu;
	sigc::connection              _timer, _meter_timer;
};

/** The Mixer at the bottom of the main window */
class MixerPanel : public Gtk::VBox, public ARDOUR::SessionHandlePtr
{
public:
	MixerPanel ();
	~MixerPanel ();

	void set_session (ARDOUR::Session*);

private:
	enum View { Single, Tracks, All };

	void update ();
	void rebuild ();
	void edit_menu ();
	void options_menu ();
	void view_menu ();
	void sends_menu ();
	/** by kind, colour… Adds nothing of what is not shown */
	void select (std::function<bool (std::shared_ptr<ARDOUR::Route>)>);
	void on_map ();
	bool wheel (GdkEventScroll*);

	Bar                        _bar;
	Group *                    _menus, *_sends, *_view_group, *_filters;
	Gtk::ScrolledWindow        _vscroll, _hscroll;
	Gtk::HBox                  _row, _strips_box;
	Painter                    _labels;
	/** the level of every channel at a glance */
	class Overview;
	Overview*                  _overview;
	std::vector<Strip*>        _strips;
	Strip::Slots               _slots;
	View                       _view;
	size_t                     _shape;
	bool                       _bottom;
	std::unique_ptr<Gtk::Menu> _menu;
	std::weak_ptr<ARDOUR::Route> _last_send; ///< for the button that turns Sends on Faders on again
	sigc::connection           _timer;
};

/** the value of a level in decibels */
double control_db (std::shared_ptr<ARDOUR::AutomationControl>);
bool   is_strip_track (std::shared_ptr<ARDOUR::Route>);

} // namespace Logic
