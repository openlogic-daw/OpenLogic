/*
 * OpenLogic - Track Stacks
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <memory>
#include <string>
#include <vector>

#include "canvas/item.h"

#include "logic_widgets.h"

namespace ARDOUR {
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

/** asks for the kind, and makes a stack with the selected tracks */
void create_dialog (Editor&);
void create (Editor&, Kind);
void flatten (std::shared_ptr<ARDOUR::Route>);
void convert (Editor&, std::shared_ptr<ARDOUR::Route>);
void add (std::shared_ptr<ARDOUR::Route> stack, std::shared_ptr<ARDOUR::Route>);
void remove (std::shared_ptr<ARDOUR::Route>);

/** the VCAs follow the controls of the folders */
void poll (ARDOUR::Session&);

/** Background of the lanes of a stack, 0 for any other track */
Color lane_color (std::shared_ptr<ARDOUR::Route>);

} // namespace Stacks

/** Lane of the main track: its name, or an overview of the subtracks */
class StackLane : public ArdourCanvas::Item
{
public:
	StackLane (ArdourCanvas::Item* parent, RouteTimeAxisView&);
	void render (ArdourCanvas::Rect const&, Cairo::RefPtr<Cairo::Context>) const;
	void compute_bounding_box () const;
	void poll ();

private:
	RouteTimeAxisView& _view;
	size_t             _state;
};

} // namespace Logic
