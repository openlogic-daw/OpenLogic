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

#include "plugin_interest.h"
#include "logic_pan.h"
#include "logic_widgets.h"

namespace ARDOUR {
	class AutomationControl;
	class AutomationList;
	class GainControl;
	class PluginInsert;
	class Processor;
	class Route;
	class Send;
}

class MixerStrip;

namespace Logic {

class VcaStrip;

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

	/** how many slots there are of each kind, the same for all the strips of a row */
	struct Count {
		int fx    = 2;
		int sends = 1;
		int midi  = 1;
		bool operator== (Count const& o) const { return fx == o.fx && sends == o.sends && midi == o.midi; }
	};
	void set_rows (Count const&);
	/** in the inspector: what it has of the panel */
	void set_panel_width (double);
	static void count (std::shared_ptr<ARDOUR::Route>, Count&);
	static double height_for (Where, Count const&);
	static void reset_peaks ();
	/** Open the Channel EQ of a channel strip, inserting it if there is none */
	static void open_channel_eq (std::shared_ptr<ARDOUR::Route>);

	/** vertical positions, shared with the labels of the Mixer */
	struct Rows {
		double device, setting, reduction, eq, midi, input, fx, sends, output, group, mode, icon, pan, vca, db, fader, rec, mute, number, name, end;
	};
	/** a part that is not shown is far above */
	static Rows rows (Where, Count const&);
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
	enum Part { Nothing, Device, Setting, Eq, MidiFx, MidiEmpty, Input, Fx, FxBetween, FxEmpty, SendSlot, SendKnob, SendEmpty, Output, GroupSlot, VcaSlot, Mode, Icon, Pan, Db, Peak, Fader, Rec, Monitor, Bounce, Mute, Solo, Stack, Name };
	struct Hit {
		Part part;
		int  index;
		bool operator== (Hit const& o) const { return part == o.part && index == o.index; }
	};

	Hit    at (double x, double y) const;
	Rows   rows () const { return rows (_where, _count); }
	double strip_width () const;
	void   update ();
	void   update_meter ();
	void   draw_slot (cairo_t*, double y, double w, std::string const&, Color bg, Color top, Color fg, bool hover, bool strike = false, double dx = 0);
	friend class MixerPanel;
	void   draw_empty (cairo_t*, double y, double h, std::string const&, bool hover);
	void   draw_fader (cairo_t*, double y);
	void   draw_meter (cairo_t*, double y);
	void   help (Hit const&) const;
	double left () const;
	double inner () const;
	double fader_left () const;
	void   mode_menu ();
	void   setting_menu ();
	void   output_menu ();
	void   aux_input_menu ();
	void   strip_menu ();
	void   group_menu ();
	void   vca_menu ();
	void   midi_menu (guint32 time, std::shared_ptr<ARDOUR::Processor> instead_of);
	/** Trim: what the fader adds to the automation that there was */
	void   start_trim ();
	void   run_trim ();
	void   stop_trim ();
	void   fx_menu (std::shared_ptr<ARDOUR::Processor>);
	void   absent_menu (std::shared_ptr<ARDOUR::Processor>);
	void   draw_absent (cairo_t*, double y, double w, std::shared_ptr<ARDOUR::Processor>, bool hover);
	void   plugin_menu (guint32 time, bool instruments = false);
	/** @p at is where it goes, and @p instead_of what it takes the place of */
	void   plugin_menu_at (guint32 time, std::shared_ptr<ARDOUR::Processor> at, bool instead_of);
	/** which button of a slot is there: on and off, open, choose another one */
	int    slot_zone (double x) const;
	void   draw_slot_buttons (cairo_t*, double y, bool on, Color bg, Color fg);
	void   drag_fx (double x, double y);
	void   drop_fx ();
	void   redraw_fx ();
	void   send_menu (std::shared_ptr<ARDOUR::Processor>);
	void   set_db (double);
	MixerStrip* backend () const;
	std::shared_ptr<ARDOUR::GainControl> gain () const;
	std::vector<std::shared_ptr<ARDOUR::Processor> > effects () const;
	std::vector<std::shared_ptr<ARDOUR::Processor> > sends () const;
	std::shared_ptr<ARDOUR::Processor> equalizer () const;
	std::vector<std::shared_ptr<ARDOUR::Processor> > midi_effects () const;
	std::shared_ptr<ARDOUR::AutomationControl> send_level (int) const;
	/** the fader and the Pan are those of a send: Sends on Faders */
	bool send_mode () const;
	std::shared_ptr<ARDOUR::Processor> fader_send () const;
	std::shared_ptr<ARDOUR::AutomationControl> send_pan () const;
	std::shared_ptr<ARDOUR::GainControl> trim_control () const;
	std::string shown_name (std::string const&) const;

	Where                         _where;
	bool                          _divider, _master;
	double                        _panel_w = 89;
	std::weak_ptr<ARDOUR::Route>  _route;
	Count                         _count;
	Hit                           _hover, _grab;
	int                           _zone;       ///< the button of the slot below the pointer
	bool                          _moving;     ///< an effect goes with the pointer
	double                        _press_x, _move_x, _move_y;
	int                           _drop;       ///< before which one, or over which one
	bool                          _drop_over;
	std::unique_ptr<PluginInterestedObject> _replacer;
	PanKnob                       _pan;
	double                        _grab_y, _grab_value;
	std::vector<std::pair<std::weak_ptr<ARDOUR::Route>, double> > _grab_db;
	double                        _level[2], _peak;
	double                        _held[2];    ///< the mark of the peak in the meter
	gint64                        _held_at[2]; ///< when it was reached
	Stopwatch                     _clock;
	size_t                        _state, _size = 0;
	std::unique_ptr<Gtk::Menu>    _menu;
	double                        _reduction;  ///< of the first plug-in that tells it, dB
	std::unique_ptr<ARDOUR::AutomationList> _trim_list;
	double                        _trim_by;    ///< dB
	sigc::connection              _timer, _meter_timer, _trim_timer;
};

/** what the strips of the Mixer show: Channel Strip Components */
struct StripParts
{
	enum Part {
		Device = 1, Setting = 2, Reduction = 4, Eq = 8, MidiFx = 0x10, Input = 0x20, Fx = 0x40, Sends = 0x80,
		Output = 0x100, Group = 0x200, Automation = 0x400, Icon = 0x800, Pan = 0x1000, Color = 0x2000, Number = 0x4000, Vca = 0x8000
	};
	static bool has (Part);
	static void toggle (Part);
	static bool wide ();
	static void set_wide (bool);
	/** entries to show and hide them */
	static void menu (Gtk::Menu&);
};

/** A plug-in that is not in this computer: it has its slot, in dark grey, and
 * the sound goes through it as it is */
bool is_absent (std::shared_ptr<ARDOUR::Processor>);
/** the instrument of a track, if it is not in this computer */
std::shared_ptr<ARDOUR::Processor> absent_instrument (std::shared_ptr<ARDOUR::Route>);
/** @p p goes in its place, if @p p is an instrument. @return false if there is nothing to replace */
bool replace_absent (std::shared_ptr<ARDOUR::Route>, std::shared_ptr<ARDOUR::Processor> p);

/** Trim, chosen in the Automation slot. The mode of the engine is Touch or Latch */
bool trim_mode (std::shared_ptr<ARDOUR::Route>);
/** Relative: the fader writes a second curve, that is added to the one there was */
bool relative_mode (std::shared_ptr<ARDOUR::Route>);
/** Read, Touch, Latch or Write, of the curve that the fader writes */
ARDOUR::AutoState automation_mode (std::shared_ptr<ARDOUR::Route>);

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
	void select (std::function<bool (std::shared_ptr<ARDOUR::Route>)>, bool add = false);
	void scroll_to (int kind);
	std::vector<std::shared_ptr<ARDOUR::Route> > chosen () const;
	void on_map ();
	bool wheel (GdkEventScroll*);

	Bar                        _bar;
	Group *                    _menus, *_view_group, *_filters, *_sends, *_widths;
	Gtk::ScrolledWindow        _vscroll, _hscroll;
	Gtk::HBox                  _row, _strips_box;
	Painter                    _labels;
	/** the level of every channel at a glance */
	class Overview;
	Overview*                  _overview;
	std::vector<Strip*>        _strips;
	std::vector<VcaStrip*>     _vcas; ///< after the Master
	Strip::Count               _count;
	View                       _view;
	size_t                     _shape;
	bool                       _bottom, _legend, _follow, _only_sends, _folders;
	std::string                _seen; ///< the selected one, to scroll to it
	std::unique_ptr<Gtk::Menu> _menu;
	sigc::connection           _timer;
};

/** the value of a level in decibels */
double control_db (std::shared_ptr<ARDOUR::AutomationControl>);
bool   is_strip_track (std::shared_ptr<ARDOUR::Route>);
/** it has an instrument, or it can have one: not the main track of a stack */
bool        plays_notes (std::shared_ptr<ARDOUR::Route>);
/** that of Logic, if this one plays in its place */
std::string instrument_name (std::shared_ptr<ARDOUR::Processor>);

/** the Channel EQ, that is not in the route yet */
std::shared_ptr<ARDOUR::PluginInsert> new_channel_eq (std::shared_ptr<ARDOUR::Route>);
bool                                  is_channel_eq (std::shared_ptr<ARDOUR::Processor>);
/** its settings as Logic numbers them: from 1, four for each band, and 33 is Gain */
std::shared_ptr<ARDOUR::AutomationControl> eq_control (std::shared_ptr<ARDOUR::PluginInsert>, int number);
double                                     eq_value (int number, double, bool to_logic);
/** of the automation, that goes from 0 to 1 */
double                                     eq_from_unit (int number, double);
double                                     eq_to_unit (int number, double);
void                                       set_eq_values (std::shared_ptr<ARDOUR::PluginInsert>, std::vector<float> const&);
/** @p v: those that it had in Logic */
std::vector<float>                         eq_values (std::shared_ptr<ARDOUR::PluginInsert>, std::vector<float> v);

} // namespace Logic
