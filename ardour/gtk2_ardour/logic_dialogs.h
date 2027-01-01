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

#include "temporal/timeline.h"

#include "logic_widgets.h"

namespace ARDOUR {
	class PluginInsert;
	class Session;
	class Region;
	class Route;
}

class Editor;

namespace Logic {

/** the project is about to go, and what the menus hold of it must go before */
sigc::signal<void>& project_closing ();

/** Short message near the bottom of the window, that goes away by itself */
void notice (std::string const&);

enum FileWindow { OpenFile, OpenFiles, SaveFile, ChooseFolder };
/** the file window of Windows, to choose files. Empty: cancelled. @p patterns as "*.wav;*.mp3" */
std::vector<std::string> ask_files (FileWindow, std::string const& title, std::string const& patterns = "", std::string const& folder = "", std::string const& name = "");

/** "Creating tracks…  1 of 5", while something long is done */
class Progress
{
public:
	Progress (std::string const& what);
	~Progress ();
	/** it is seen from the second one on, or when the first takes long */
	void at (uint32_t n, uint32_t of);
	/** at once, with the part that is done and what is said at the right */
	void show (double part, std::string const& count);

private:
	std::string                  _what, _count;
	double                       _part;
	std::unique_ptr<Gtk::Window> _window;
};

/** The window for an audio file that takes long: two bars, one that comes and goes
 * and one with the part that is done */
class LongImport
{
public:
	LongImport ();
	~LongImport ();
	void show (double part);

private:
	double                       _part = 0;
	gint64                       _began;
	std::unique_ptr<Gtk::Window> _window;
};

void import_musicxml (Editor&);
void import_final_cut (Editor&);
void import_aaf (Editor&);

/** the sources of a file, already in the project */
bool bring_in (ARDOUR::Session&, std::string const& path, ARDOUR::SourceList& to);

/** A project of Logic Pro is opened as one of its own. If there is another with
 * something in it, that one is closed before. Without @p path, it is asked for */
void import_logic_project (Editor&, std::string path = "");
bool is_logic_project (std::string const& path);
/** The open project, as one of Logic Pro. It never writes over another */
void export_logic_project (Editor&);
/** @p said: what is not in it, or why there is none */
bool write_logic_project (Editor&, std::string const& path, std::string& said);
/** the .logicx that the folder of a project is in, or nothing */
std::string package_of (std::string const& session_dir);
bool        put_back_plugin (std::shared_ptr<ARDOUR::Route>, XMLNode const& state, int at, bool instrument);
bool        save_package (Editor&, std::string const& package, std::string const& own);
std::string own_project (std::string const& package, bool& same);
/** Logic has saved it after the project in @p session_dir */
bool        logic_has_changed (std::string const& session_dir);
/** Where a .logicx is opened. @return true if there is a project of OpenLogic with all of it. If not, it
 * has to be made there, and it is filled if the path is in waiting_project */
bool               place_for (std::string const& path, std::string& dir, std::string& name, bool ours = false);
extern std::string waiting_project;
void               fill_waiting ();
/** the one of some files that is a .logicx, or nothing */
std::string        logic_project_in (std::vector<std::string> const&);

/** Rounded corners and no caption */
void plain_window (Gtk::Window&);
/** the thin line around it. White is the window of a plug-in that has the keyboard */
void edge_window (Gtk::Window&, bool white);

/** Dialog without a caption over the darkened main window. It is dragged
 * by its title. */
class Sheet : public Gtk::Dialog
{
public:
	/** @p flat: all of one grey, without a bar for the title */
	Sheet (std::string const& title, double w, double h, bool flat = false);
	~Sheet ();

	int run ();
	/** as a window of its own: nothing is darkened, and the rest can be used */
	void open_window ();

	/* for logic_remote.cc: the same as with the pointer */
	/** a field: its name, what it has now and, if it is one of several, which */
	struct Field {
		std::string              label, value;
		std::vector<std::string> options;
		bool                     usable;
	};
	std::string const&         sheet_title () const { return _title; }
	std::vector<std::string>   button_labels () const;
	bool                       press_button (std::string const& label);
	/** one is appearing or going away, and a button would not do anything */
	static bool                fading () { return _fading; }
	virtual std::vector<Field> fields () { return std::vector<Field> (); }
	/** @return what is wrong, or nothing */
	virtual std::string        set_field (std::string const& label, std::string const& value);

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
	void   rename_sheet (std::string const& s) { _title = s; redraw (); }
	bool   on_key_press_event (GdkEventKey*);
	Area&  area () { return _area; }
	double sheet_width () const { return _w; }
	double sheet_height () const { return _h; }

	std::vector<Button> _buttons;
	bool                _veiled;
	bool                _grows; ///< an alert: it grows instead of fading
	static bool         _fading;
	/** As the windows of macOS 26: the title at the left, from here on. 0: the usual one */
	double              _mac = 0;
	/** fields and buttons of those windows */
	static const Color  mac_back = 0x23292cff, mac_field = 0x34393cff, mac_line = 0x393e41ff, mac_blue = 0x007affff, mac_text = 0xdcdddeff;
	void mac_choice (cairo_t*, double x, double y, double w, std::string const&, bool usable = true, bool hover = false);
	void mac_check (cairo_t*, double x, double yc, bool on, std::string const&, bool usable = true, bool round = false);

private:
	class Face : public Area
	{
	public:
	Skin skin () const { return NoSkin; }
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
std::vector<std::shared_ptr<ARDOUR::Route>> create_tracks (Editor&, TrackKind, uint32_t n, ARDOUR::PluginInfoPtr const* instrument = 0, char const* name = 0, Color color = 0, int inputs = 1, std::shared_ptr<ARDOUR::Route> after = std::shared_ptr<ARDOUR::Route> ());

/** Eight bars of a session player at the bar of the playhead */
void add_player_region (Editor&, std::shared_ptr<ARDOUR::Route>, int player, int style, bool usual);

/** Create New Track */
void new_track_dialog (Editor&);

/** What a project begins with, once it has been created */
enum ProjectStart { StartNothing, StartQuick, StartEmpty, StartLoops };
void set_project_start (ProjectStart);
void project_created ();
/** a project of Logic is about to fill it: nothing is asked, and no tracks are made */
extern bool importing_project;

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
int ask_buttons (std::string const& title, std::string const& text, std::vector<std::string> const& buttons, int cancel, bool* dont_ask = 0);

enum ProjectPage { GeneralPage, AudioPage, RecordingPage, SmartTempoPage, MidiPage, ScorePage, MoviePage, SyncPage, MetronomePage, TuningPage, AssetsPage };
void project_settings (Editor&, ProjectPage = GeneralPage);

/** Settings of the program. The names of its pages end with 0 */
extern char const* const settings_pages[];
void settings_dialog (int page = 0);

/** The shortcuts, and how to change them */
void key_commands ();

/** Which plug-ins there are, and the search for more */
void plugin_manager ();
enum { AudioSettings = 1, RecordingSettings = 2, MidiSettings = 3, AutomationSettings = 6, ViewSettings = 8 };
/** My Info, in a project that begins */
void write_my_info ();

/** Bounce the project or the cycle area */
void bounce_dialog (Editor&);
/** Export, All Tracks as Audio Files */
void export_tracks (Editor&, bool selected = false);
/** all the MIDI tracks in one file, or only the selected regions */
void export_midi (Editor&, bool selected);
/** Export, Region as Audio File: a MIDI one is a MIDI file */
void export_region (Editor&);
/** Bounce Regions in Place */
void bounce_in_place (Editor&);
/** Loop of the selected regions, on or off */
void toggle_region_loop (Editor&);
/** the copies that follow a region without a gap: its loop */
std::vector<std::shared_ptr<ARDOUR::Region> > copies_after (std::shared_ptr<ARDOUR::Region>);
/** the region that is repeated, if this is one of its copies */
std::shared_ptr<ARDOUR::Region> loop_head (std::shared_ptr<ARDOUR::Region>);
/** it repeats the region that ends where it starts */
bool is_loop_copy (std::shared_ptr<ARDOUR::Region>);

/** semitones that a region has been moved with Transpose, as its title says. In audio, Flex does it */
int  transposition (std::shared_ptr<ARDOUR::Region>);
void set_transposition (std::shared_ptr<ARDOUR::Region>, int);
/** the copies of a region end there. The last one can be cut */
/** @param own_step false inside of a command that has already begun */
void loop_until (Editor&, std::shared_ptr<ARDOUR::Region>, Temporal::timepos_t const&, bool own_step = true);

/** A sound for the sampler: which file, the keys that play it and the part that is heard */
struct SamplerZone {
	std::string path;
	int         root, low, high, cents;
	double      gain; ///< dB
	int64_t     start, end;
	bool        one_shot;
	double      softest; ///< dB of the softest note, less than 0
	int         soft = 0, hard = 127; ///< the velocities that play it
	bool        loop = false;         ///< while the key is held
	int64_t     loop_start = 0, loop_end = 0;
};
/** Quick Sampler plays this file: a copy goes to the project. @p optimized, without the
 * silence of its ends, as loud as it can be, and in tune */
void quick_sampler_load (std::shared_ptr<ARDOUR::PluginInsert>, std::string const& path, bool optimized);
/** The instrument of the track is changed for the sampler with these sounds. @return what is there now, or nothing */
std::shared_ptr<ARDOUR::Processor> sampler_with (std::shared_ptr<ARDOUR::Route>, std::string const& name, std::vector<SamplerZone> const&);

} // namespace Logic
