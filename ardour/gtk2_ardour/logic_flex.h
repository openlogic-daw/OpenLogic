/*
 * OpenLogic - Flex Time and Flex Pitch: tracks, regions and editor
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <functional>
#include <memory>
#include <set>
#include <string>
#include <vector>

#include <ytkmm/box.h>
#include <ytkmm/menu.h>

#include "ardour/flex.h"

#include "canvas/item.h"

#include "logic_widgets.h"

namespace ARDOUR {
	class AudioRegion;
	class Route;
	class Session;
	class Track;
}

class AudioRegionView;
class Editor;
class PublicEditor;

namespace Logic {

/** What has been chosen for a track */
struct FlexTrack {
	bool                    on        = false;
	bool                    automatic = true; ///< the mode is the one that suits the audio
	ARDOUR::FlexState::Mode mode      = ARDOUR::FlexState::Polyphonic;

	bool        pitch () const { return on && mode == ARDOUR::FlexState::Pitch; }
	std::string name () const;
	std::string long_name () const; ///< as in the editor
	std::string header_name () const; ///< while it is off, the mode is seen all the same
};

FlexTrack flex_track (std::shared_ptr<ARDOUR::Route>);
/** Freeze Mode: "Source Only", or "Pre Fader". Flex chooses the first one */
bool freeze_source_only (std::shared_ptr<ARDOUR::Route>);
void set_freeze_source_only (std::shared_ptr<ARDOUR::Route>, bool);
/** also gives it to the new regions, that have none yet */
void set_flex_track (PublicEditor&, std::shared_ptr<ARDOUR::Route>, FlexTrack);
void flex_menu (Gtk::Menu&, PublicEditor&, std::shared_ptr<ARDOUR::Route>, bool in_editor = false);
/** Reset Manual Flex Edits, or all of them */
void flex_reset (PublicEditor&, std::vector<std::shared_ptr<ARDOUR::AudioRegion> > const&, bool both);
/** Time Quantize of some notes. @p grid in quarters, 0 is Off; @p strength 0 to 1 */
void flex_quantize (ARDOUR::FlexState&, std::vector<int> const& which, std::shared_ptr<ARDOUR::AudioRegion>, double grid, double strength);
/** the key of the scale that is nearest. @p root -1: all are good */
int flex_nearest (float key, int root, int scale);
/** what the menu of a region has for Flex. @return false if there is nothing */
bool flex_region_items (Gtk::Menu&, PublicEditor&);
/** Changes a parameter in all the regions of a track, with Undo */
void flex_change (PublicEditor&, std::shared_ptr<ARDOUR::Route>, std::string const& name, std::function<void (ARDOUR::FlexState&)>);
/** asks before it turns on the track. @return true if it is on */
bool ask_flex (PublicEditor&, std::shared_ptr<ARDOUR::Route>);

/** "Show/Hide Flex" of the Tracks area. The edits are heard all the same */
bool flex_shown ();
void show_flex (PublicEditor&, bool);
/** from a timer: what is ready is heard, and the regions follow their track */
void flex_poll (PublicEditor&);

/** The regions with Flex in the playlist of a track */
std::vector<std::shared_ptr<ARDOUR::AudioRegion> > flex_regions (std::shared_ptr<ARDOUR::Route>, bool all = false);

/** The waveform as it is heard. Coordinates are those of the cairo context;
 * the values that have been read are kept */
class FlexWave
{
public:
	struct Look {
		double y, h;         ///< of the body
		double zoom    = 1;  ///< of the amplitude
		bool   stacked = false; ///< all channels in the same place
		Color  plain   = 0x3a6ea5ff;
		bool   marked  = true; ///< other colours where it is stretched
	};
	/** @p x0 start of the region, @p a and @p b the visible part, @p spp samples
	 * in a unit, @p unit pixels in a unit */
	void paint (cairo_t*, std::shared_ptr<ARDOUR::AudioRegion>, double x0, double a, double b, double spp, double unit, Look const&);

private:
	std::string                                 _key;
	int64_t                                     _a = 0, _b = 0;
	std::vector<std::vector<ARDOUR::PeakData> > _peaks;
};

/** Changes in several regions that are undone at once */
class FlexEdit
{
public:
	struct Held {
		std::shared_ptr<ARDOUR::AudioRegion> region;
		ARDOUR::FlexState                    base;
	};
	FlexEdit (PublicEditor& e) : _editor (e) {}
	~FlexEdit ();
	/** something is being dragged */
	static bool any () { return _count > 0; }
	void begin (std::vector<std::shared_ptr<ARDOUR::AudioRegion> > const&);
	void finish (std::string const& name);
	bool active () const { return !held.empty (); }
	std::vector<Held> held;

private:
	PublicEditor&    _editor;
	static int _count;
};

/** Flex markers, for the regions of the Tracks area and for the editor */
class FlexMarks
{
public:
	enum What { Nothing, One, Three, Marker };
	struct Spot {
		What                                                     what = Nothing;
		int                                                      mark = -1;
		std::vector<ARDOUR::FlexState::Mark>                     made; ///< the ones that a click makes
		ARDOUR::samplepos_t                                      at = 0;   ///< where it is heard
		bool operator== (Spot const& o) const { return what == o.what && mark == o.mark && at == o.at && made.size () == o.made.size (); }
	};

	FlexMarks (PublicEditor& e) : _edit (e) {}
	/** @p heard is a sample of the source, @p near how far something is caught */
	static Spot spot (std::shared_ptr<ARDOUR::AudioRegion>, double heard, double near, bool lower);
	void press (std::shared_ptr<ARDOUR::AudioRegion>, Spot const&);
	void drag (double samples);
	void release ();
	void erase (std::shared_ptr<ARDOUR::AudioRegion>, int mark);
	/** the marker that is held in that region, or -1 */
	int  held (std::shared_ptr<ARDOUR::AudioRegion>) const;
	bool active () const { return _edit.active (); }

private:
	FlexEdit          _edit;
	ARDOUR::FlexState _state;
	int               _mark = -1;
	bool              _made = false;
};

/** Makes a region longer or shorter with the Flex mode of its track, that has to be on.
 * With @p fixed_end its end stays where it is. @return false if it can not be done */
bool flex_stretch (PublicEditor&, std::vector<std::shared_ptr<ARDOUR::AudioRegion> > const&, double ratio, bool fixed_end);

/** the state of a region with room for all of it */
ARDOUR::FlexState flex_state (std::shared_ptr<ARDOUR::AudioRegion>);

/** paints the transients and the markers of a region */
void paint_flex_marks (cairo_t*, std::shared_ptr<ARDOUR::AudioRegion>, double x0, double a, double b, double y, double h, double spp, double size, int held, FlexMarks::Spot const& hover);

/** What Flex shows over a region of the Tracks area */
class FlexItem : public ArdourCanvas::Item
{
public:
	FlexItem (ArdourCanvas::Item* parent, AudioRegionView&, PublicEditor&);

	void render (ArdourCanvas::Rect const&, Cairo::RefPtr<Cairo::Context>) const;
	void compute_bounding_box () const;

	/** the size, the zoom or the state may be others. @return true if it
	 * paints the waveform, so that the usual one is not needed */
	bool update (double w, double h, double spp, bool stacked, Color wave);

private:
	enum Kind { Hidden, Plain, New, Time, Pitch };
	bool event (GdkEvent*);

	AudioRegionView&  _view;
	PublicEditor&           _editor;
	Kind              _kind = Hidden;
	double            _w = 0, _h = 0, _spp = 1;
	bool              _stacked = true;
	Color             _color   = 0;
	mutable FlexWave  _wave;
	FlexMarks         _marks;
	FlexMarks::Spot   _hover;
	double            _grab_x = 0;
	bool              _moved  = false;
};

/** All the regions of a track, with their markers or their notes */
class FlexView : public Area
{
public:
	Skin skin () const { return NoSkin; }
	FlexView (Editor&);
	~FlexView ();

	void set_track (std::shared_ptr<ARDOUR::Track>, std::shared_ptr<ARDOUR::Region>);
	void poll ();
	void set_catch (bool yn) { _catch = yn; }
	void   set_zoom (double); ///< 0 to 1
	double zoom () const;
	void select_all ();
	bool any_selected () const { return !_selected.empty (); }
	sigc::signal<void> Zoomed;
	void set_height_zoom (double); ///< 0 to 1
	void zoom_to_fit ();
	/** Flex Pitch is on */
	bool pitch () const;
	void quantize ();
	void scale_quantize ();
	void correct (double);

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_button_release_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);
	bool on_scroll_event (GdkEventScroll*);

private:
	typedef std::shared_ptr<ARDOUR::AudioRegion> RegionPtr;
	typedef ARDOUR::FlexState::Note              Note;
	typedef std::pair<ARDOUR::AudioRegion*, ARDOUR::samplepos_t> Key; ///< and where the note begins in the file

	enum Handle { NoHandle, DriftIn, Fine, DriftOut, Gain, Vibrato, Formant };
	enum Grab { Nothing, Notes, NoteStart, NoteEnd, OneHandle, Rubber, Marks, CorrectSlider, GainSlider, StrengthSlider };
	struct Hit {
		RegionPtr region;
		int       note   = -1;
		Handle    handle = NoHandle;
		int       edge   = 0; ///< -1 its start, 1 its end
		bool      body   = false; ///< and not only near it
	};
	typedef std::function<bool (ARDOUR::FlexState&, std::vector<int> const&, RegionPtr)> Change;

	ARDOUR::Session* session () const;
	double left () const;           ///< x of the start of the timeline
	double body_y () const { return 39; }
	double x_of (double sample) const { return left () + (sample - _left) / _spp; }
	double sample_at (double x) const { return _left + (x - left ()) * _spp; }
	double y_of (double key) const; ///< centre of that key
	static double heard_at (RegionPtr, double sample); ///< timeline to source
	static double sample_of (RegionPtr, double heard);

	static std::vector<Note> notes (RegionPtr);
	Hit    hit (double x, double y) const;
	RegionPtr region_at (double x) const;
	void   show_notes ();
	bool   in_scale (int key) const;
	int    nearest (float key) const;
	std::vector<RegionPtr> targets () const; ///< regions with something selected, or all
	std::vector<int> chosen (RegionPtr, std::vector<Note> const&) const;
	void   begin_notes ();
	void   change (Change const&);
	void   apply (std::string const&, Change const&);
	void   gain (double);
	void   preview (RegionPtr, Note const&);
	void   follow ();
	void   place ();
	void   grid_menu ();
	void   root_menu ();
	void   scale_menu ();
	void   note_menu (Hit const&);
	void   put_back ();
	bool   side_press (double, double, GdkEventButton*);
	void   side_drag (double);

	void paint_ruler (cairo_t*, double w);
	void paint_time (cairo_t*, RegionPtr, FlexWave&, double w, double h);
	void paint_pitch (cairo_t*, RegionPtr, FlexWave&, double w, double h);
	void paint_curve (cairo_t*, RegionPtr, ARDOUR::FlexState const&, std::vector<Note> const&, double w);
	void paint_keys (cairo_t*, double h);
	void paint_side (cairo_t*, double h);
	void paint_tag (cairo_t*, double w);

	Editor&                      _editor;
	std::weak_ptr<ARDOUR::Track> _track;
	double                       _tall = 1; ///< of the waveform
	double                       _left = 0, _spp = 400, _top = 72; ///< the key at the top
	bool                         _catch = true, _placed = false, _found = false; ///< at its region, and at its notes
	std::weak_ptr<ARDOUR::Region> _focus;
	std::set<Key>                _selected;
	Hit                          _hover;
	FlexMarks                    _marks;
	FlexMarks::Spot              _spot;
	std::weak_ptr<ARDOUR::AudioRegion> _spot_region;
	FlexEdit                     _edit;
	Grab                         _grab = Nothing;
	double                       _gx = 0, _gy = 0, _x = -1, _y = -1;
	int                          _axis = 0; ///< 1 across, 2 up and down
	int                          _semis = 0;
	int                          _q = 5;
	double                       _strength = 100;
	int                          _root = -1, _scale = 0;
	double                       _correct = 0, _gain = 0;
	size_t                       _state = 0;
	double                       _line = -10;
	std::string                  _tag, _tag_top;
	std::vector<std::pair<std::weak_ptr<ARDOUR::AudioRegion>, std::shared_ptr<FlexWave> > > _waves;
	std::unique_ptr<Gtk::Menu>   _menu;
	sigc::connection             _timer;
};

/** With its bar. Without Flex, the waveform of the regions */
class FlexEditor : public Gtk::VBox
{
public:
	FlexEditor (Editor&);
	void set_track (std::shared_ptr<ARDOUR::Track>, std::shared_ptr<ARDOUR::Region>);
	void poll ();

private:
	void flex_clicked ();
	void edit_menu ();
	void functions_menu ();
	void view_menu ();

	Editor&                      _editor;
	std::weak_ptr<ARDOUR::Track> _track;
	Bar                          _bar;
	Group *                      _menus, *_flex, *_mode, *_catch, *_fit;
	Slider *                     _height, *_zoom;
	FlexView                     _view;
	std::unique_ptr<Gtk::Menu>   _menu;
};

} // namespace Logic
