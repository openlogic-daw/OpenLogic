/*
 * OpenLogic - dialogs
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
#include <ytkmm/dialog.h>
#include <ytkmm/menu.h>

#include "ardour/plugin.h"

#include "logic_widgets.h"

namespace ARDOUR {
	class Session;
	class Route;
}

class Editor;

namespace Logic {

/** Short message near the bottom of the window, that goes away by itself */
void notice (std::string const&);

/** Rounded corners and no caption */
void plain_window (Gtk::Window&);

/** Dialog without a caption over the darkened main window. It is dragged
 * by its title. */
class Sheet : public Gtk::Dialog
{
public:
	/** @p flat: all of one grey, without a bar for the title */
	Sheet (std::string const& title, double w, double h, bool flat = false);
	~Sheet ();

	int run ();

protected:
	static constexpr double title_h = 40;

	/** what is below the title bar; buttons come from add_button_at */
	virtual void body (cairo_t*, double w, double h) = 0;
	virtual void body_press (double, double) {}
	virtual void body_motion (double, double) {}

	struct Button {
		std::string            label;
		double                 x, y, w;
		bool                   primary;
		std::function<void ()> run;
		double                 h;
		bool                   small;

		Button (std::string const& l, double x_, double y_, double w_, bool p, std::function<void ()> f, double h_ = 26, bool s = false)
			: label (l), x (x_), y (y_), w (w_), primary (p), run (f), h (h_), small (s) {}
	};
	void   redraw () { _area.queue_draw (); }
	void   popup (std::vector<std::string> const&, int now, double x, double y, std::function<void (int)>);
	/** menu over a field, with the current one on top of it. @p heads are titles before some of them */
	void   popup_over (std::vector<std::string> const&, int now, double x, double yc, double w, std::vector<std::pair<int, std::string>> const& heads, std::function<void (int)>);
	void   resize_sheet (double w, double h);
	bool   on_key_press_event (GdkEventKey*);
	Area&  area () { return _area; }
	double sheet_width () const { return _w; }
	double sheet_height () const { return _h; }

	std::vector<Button> _buttons;
	bool                _veiled;
	bool                _grows; ///< an alert: it grows instead of fading

private:
	class Face : public Area
	{
	public:
		Face (Sheet&, double w, double h);
		/** what it looks like, at its size on the screen */
		cairo_surface_t* picture (int w, int h);

	protected:
		void paint (cairo_t*, double, double);
		bool on_button_press_event (GdkEventButton*);
		bool on_motion_notify_event (GdkEventMotion*);
		bool on_leave_notify_event (GdkEventCrossing*);

	private:
		int    at (double, double) const;
		Sheet& _s;
		int    _hover;
	};
	friend class Face;

	double                       _w, _h;
	bool                         _flat;
	std::string                  _title;
	Face                         _area;
	std::unique_ptr<Gtk::Window> _veil;
	std::unique_ptr<Gtk::Menu>   _menu;

	void fade (double from, double to, int ms);
};

/** Cards to choose from, and how many */
class CardDialog : public Sheet
{
public:
	struct Card {
		char const* icon;
		std::string name, text;
		Color       color;
	};
	CardDialog (std::string const& title, std::vector<Card> const&, int chosen, bool count, std::string const& ok = "Create");
	int chosen () const { return _chosen; }
	int count () const { return _count; }

protected:
	void body (cairo_t*, double, double);
	void body_press (double, double);
	void body_motion (double, double);

private:
	double            area_width () const;
	int               card_at (double, double) const;
	std::vector<Card> _cards;
	int               _chosen, _hover, _count;
	bool              _with_count;
};

enum TrackKind { InstrumentTracks, PatternTracks, AudioTracks, Busses, MidiTracks };

/** @p n new tracks below the selected one. Without @p instrument it is the default one. */
std::vector<std::shared_ptr<ARDOUR::Route>> create_tracks (Editor&, TrackKind, uint32_t n, ARDOUR::PluginInfoPtr const* instrument = 0, char const* name = 0, Color color = 0, int inputs = 1);

/** Eight bars of a session player at the bar of the playhead */
void add_player_region (Editor&, std::shared_ptr<ARDOUR::Route>, int player, int style, bool usual);

/** Create New Track */
void new_track_dialog (Editor&);

/** What a project begins with, once it has been created */
enum ProjectStart { StartNothing, StartQuick, StartEmpty, StartLoops };
void set_project_start (ProjectStart);
void project_created ();

/** What Details says in Choose a Project */
struct ProjectSetup {
	bool        use    = false;
	double      tempo  = 120;
	int         num    = 4, den = 4;
	std::string key    = "Cmaj";
	int         fps    = -1; /* place in the list, -1: the usual one */
};
void set_project_setup (ProjectSetup const&);
char const* key_name (int); /* "Cmaj" to "Bmin", 0 when there are no more */

/** Question of the system. @return the number of the button; the first is the usual one */
int ask_buttons (std::string const& title, std::string const& text, std::vector<std::string> const& buttons, int cancel);

enum ProjectPage { GeneralPage, AudioPage, RecordingPage, SmartTempoPage, MidiPage };
void project_settings (Editor&, ProjectPage = GeneralPage);

/** Bounce the project or the cycle area */
void bounce_dialog (Editor&);

} // namespace Logic
