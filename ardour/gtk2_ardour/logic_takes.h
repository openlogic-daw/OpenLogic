/*
 * OpenLogic - take folders and Quick Swipe Comping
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

#include "pbd/id.h"

#include "canvas/item.h"

#include "logic_widgets.h"
#include "time_axis_view.h"

namespace ARDOUR {
	class Playlist;
	class Region;
	class Session;
	class Track;
}

class Editor;
class RouteTimeAxisView;

namespace Logic {

/** The takes of a track are its other playlists, the comp is the one in use */
namespace Takes {

typedef std::vector<std::shared_ptr<ARDOUR::Playlist> > List;

List        of (std::shared_ptr<ARDOUR::Track>);
std::string name (std::shared_ptr<ARDOUR::Track>, std::shared_ptr<ARDOUR::Playlist>);

/** the comp plays @p take between two times */
void swipe (Editor&, std::shared_ptr<ARDOUR::Track>, std::shared_ptr<ARDOUR::Playlist> take, Temporal::timepos_t const& a, Temporal::timepos_t const& b);
void choose (Editor&, std::shared_ptr<ARDOUR::Track>, std::shared_ptr<ARDOUR::Playlist> take);
void flatten (std::shared_ptr<ARDOUR::Track>);
void new_comp (std::shared_ptr<ARDOUR::Track>);
void unpack (Editor&, std::shared_ptr<ARDOUR::Track>);
/** a take in a track of its own, below. @return false if it could not be made */
bool export_take (std::shared_ptr<ARDOUR::Track>, std::shared_ptr<ARDOUR::Playlist>);
void remove (std::shared_ptr<ARDOUR::Track>, std::shared_ptr<ARDOUR::Playlist>);

/** the regions that are not @p old become takes, if they lie over others */
void fold (Editor&, std::shared_ptr<ARDOUR::Track>, std::set<PBD::ID> const& old);

/** passes that were recorded over each other become takes */
void poll (Editor&);

extern bool quick_swipe;

} // namespace Takes

class TakesView;

class TakeLanes : public ArdourCanvas::Item
{
public:
	TakeLanes (ArdourCanvas::Item* parent, TakesView&);
	void render (ArdourCanvas::Rect const&, Cairo::RefPtr<Cairo::Context>) const;
	void compute_bounding_box () const;
	void changed ();

private:
	struct Part {
		int                 lane;
		Temporal::timepos_t a, b;
	};
	bool              event (GdkEvent*);
	std::vector<Part> parts () const;
	std::shared_ptr<ARDOUR::Region> region_at (int lane, Temporal::timepos_t const&) const;

	TakesView&          _view;
	enum { None, Swipe, Edge } _grab;
	int                 _lane;
	Temporal::timepos_t _from, _to, _fixed;
	bool                _left;
	std::vector<Part>   _used; ///< what the comp uses of each take
	std::shared_ptr<ARDOUR::Region> _region;
};

class TakesHeader : public Area
{
public:
	TakesHeader (TakesView&);

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);

private:
	TakesView&                 _view;
	int                        _hover;
	std::unique_ptr<Gtk::Menu> _menu;
};

/** Lanes with the takes, below their track */
class TakesView : public TimeAxisView
{
public:
	TakesView (ARDOUR::Session*, PublicEditor&, RouteTimeAxisView& parent, ArdourCanvas::Canvas&);
	~TakesView ();

	std::string                        name () const;
	Gdk::Color                         color () const;
	std::shared_ptr<ARDOUR::Stripable> stripable () const;
	ARDOUR::PresentationInfo const&    presentation_info () const;
	std::string                        state_id () const;
	void                               set_samples_per_pixel (double);

	RouteTimeAxisView&             route_view () const { return _route; }
	std::shared_ptr<ARDOUR::Track> track () const;
	Takes::List const&             takes () const { return _takes; }
	void                           poll ();

	static double lane_height () { return 40; }

private:
	RouteTimeAxisView& _route;
	Takes::List        _takes;
	TakesHeader        _header;
	TakeLanes*         _lanes;
	size_t             _state;
};

} // namespace Logic
