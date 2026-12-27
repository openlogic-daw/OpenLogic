/*
 * OpenLogic - Audio File Editor, the tab File of the audio editors
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <memory>
#include <vector>

#include <ytkmm/box.h>
#include <ytkmm/menu.h>

#include "logic_widgets.h"

namespace ARDOUR {
	class AudioRegion;
	class AudioSource;
	class Region;
	class Session;
}

class Editor;

namespace Logic {

/** The whole file of a region, with the part that the region uses. Positions
 * are samples of the file */
class FileView : public Area
{
public:
	Skin skin () const { return NoSkin; }
	FileView (Editor&);
	~FileView ();

	void set_region (std::shared_ptr<ARDOUR::Region>);
	void poll ();
	void set_catch (bool yn) { _catch = yn; }
	void set_transients (bool);
	bool transients () const { return _with_transients; }
	void more_transients (int step);
	void set_zoom (double); ///< 0 to 1
	double zoom () const;
	void set_height_zoom (double);

	typedef std::shared_ptr<ARDOUR::AudioRegion> RegionPtr;
	RegionPtr region () const { return _region.lock (); }
	bool any_selected () const { return _to > _from; }
	void select (double from, double to);
	void select_all ();
	void select_region ();
	void region_from_selection ();
	void create_region ();
	void next_transient (int way);
	void audition ();
	sigc::signal<void> Zoomed;

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_button_release_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_scroll_event (GdkEventScroll*);

private:
	enum Grab { Nothing, Selecting, Overview, RegionStart, RegionEnd, RegionBody, Anchor };

	std::shared_ptr<ARDOUR::AudioSource> source (uint32_t channel) const;
	ARDOUR::Session* session () const;
	double length () const;
	double x_of (double s) const;
	double sample_at (double x) const;
	double body_h () const;
	Grab   grab_at (double x, double y) const;
	void   clamp ();
	void   follow ();
	void   trim (double start, double end);
	std::vector<double> marks ();
	void   wave (cairo_t*, double x, double y, double w, double h, double from, double spp, double zoom, Color, std::vector<std::vector<float> >& keep, std::string& key);

	Editor&                             _editor;
	std::weak_ptr<ARDOUR::AudioRegion>  _region;
	double                              _left = 0, _spp = 100, _tall = 1;
	bool                                _placed = false, _catch = true, _with_transients = false;
	double                              _from = 0, _to = 0;       ///< what is selected
	double                              _start = 0, _end = 0;     ///< of the region while it is dragged
	double                              _anchor = 0;
	Grab                                _grab = Nothing;
	double                              _gx = 0, _line = -10;
	double                              _part = 1;                ///< of the transients, the strongest
	std::vector<double>                 _marks;
	std::string                         _marks_key;
	std::vector<std::vector<float> >    _peaks, _small;
	std::string                         _peaks_key, _small_key;
	size_t                              _state = 0;
	sigc::connection                    _timer;
};

class FileEditor : public Gtk::VBox
{
public:
	FileEditor (Editor&);
	void set_region (std::shared_ptr<ARDOUR::Region>);
	void poll ();

private:
	void file_menu ();
	void edit_menu ();
	void functions_menu ();
	void view_menu ();

	Editor&                    _editor;
	Bar                        _bar;
	Group *                    _menus, *_transients, *_catch, *_listen;
	Slider *                   _tall, *_wide;
	FileView                   _view;
	std::unique_ptr<Gtk::Menu> _menu;
};

} // namespace Logic
