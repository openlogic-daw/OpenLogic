/*
 * OpenLogic - Track Stacks
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

#include "canvas/item.h"

#include "logic_widgets.h"

namespace ARDOUR {
	class MidiTrack;
	class Region;
	class Route;
	class Session;
}

class Editor;
class RouteTimeAxisView;

namespace Logic {

/** A summing stack is a bus that its subtracks play through. A folder stack is
 * a bus without a signal whose controls lead a hidden VCA. */
namespace Stacks {

enum Kind { None, Summing, Folder };

typedef std::vector<std::shared_ptr<ARDOUR::Route> > Routes;

Kind                           kind (std::shared_ptr<ARDOUR::Route>);
bool                           open (std::shared_ptr<ARDOUR::Route>);
void                           set_open (std::shared_ptr<ARDOUR::Route>, bool);
std::shared_ptr<ARDOUR::Route> parent (std::shared_ptr<ARDOUR::Route>);
Routes                         children (std::shared_ptr<ARDOUR::Route>);

/** not heard because of a solo or of the stack it is in, and not muted itself */
bool implicitly_muted (std::shared_ptr<ARDOUR::Route>);

/** a summing stack of instruments: its main track has regions, that its subtracks play */
std::shared_ptr<ARDOUR::MidiTrack> lead (std::shared_ptr<ARDOUR::Route>);
/** in a stack that is closed, or that is inside of a closed one */
bool folded (std::shared_ptr<ARDOUR::Route>);

/** asks for the kind, and makes a stack with the selected tracks */
void create_dialog (Editor&);
void create (Editor&, Kind);
/** the same with these tracks. @return its main track */
std::shared_ptr<ARDOUR::Route> create (Editor&, Kind, Routes const&, std::string const& name);
void flatten (std::shared_ptr<ARDOUR::Route>);
void convert (Editor&, std::shared_ptr<ARDOUR::Route>);
void add (std::shared_ptr<ARDOUR::Route> stack, std::shared_ptr<ARDOUR::Route>);
void remove (std::shared_ptr<ARDOUR::Route>);

/** Where each track is: its place in the list, the stack it is in and where it plays */
struct Place {
	PBD::ID                                id, in;
	uint32_t                               order;
	bool                                   hidden;
	std::vector<std::vector<std::string> > outputs;
	bool operator== (Place const& o) const { return id == o.id && in == o.in && order == o.order; }
};
typedef std::vector<Place> Layout;

Layout layout (ARDOUR::Session&);
/** one step of Undo for what has been moved since @p before, if anything */
void moved (Editor&, Layout const& before, std::string const& name);

/** the VCAs follow the controls of the folders */
void poll (ARDOUR::Session&);

} // namespace Stacks

/** 13% of the colour of the stack, for the lanes of the tracks inside of an open one */
Color lane_color (Color stack);
/** the name of an open stack, that is repeated along its lane. @p x: where bar 1 is, in pixels */
void lane_title (cairo_t*, std::string const&, Color stack, double x, double y, double from, double to);

/** Lane of the main track: its name, or an overview of the subtracks */
class StackLane : public ArdourCanvas::Item
{
public:
	StackLane (ArdourCanvas::Item* parent, RouteTimeAxisView&);
	void render (ArdourCanvas::Rect const&, Cairo::RefPtr<Cairo::Context>) const;
	void compute_bounding_box () const;
	void poll ();

private:
	/** a region of a subtrack, in samples */
	struct Bit {
		int64_t a, b;
		int     row;
		Color   color;
		std::weak_ptr<ARDOUR::Region> region;
	};
	RouteTimeAxisView& _view;
	size_t             _state;
	std::vector<Bit>   _bits; ///< by position, empty while the stack is open
	int                _rows;
};

} // namespace Logic
