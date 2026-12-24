/*
 * OpenLogic - how regions and lanes are painted
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <vector>

#include "canvas/rectangle.h"

class TimeAxisViewItem;
class StreamView;
class Editor;

namespace Logic {

/** Height of the title of a region, in canvas pixels */
double region_title ();

/** Bars of the visible part of the timeline, in timeline pixels */
std::vector<double> const& bar_lines ();
/** @return true if they have changed */
bool update_bar_lines (Editor&);

/** The region below the pointer is a bit brighter, 0 for none */
void set_hovered (TimeAxisViewItem*);

/** Body, title and border of a region */
class RegionFrame : public ArdourCanvas::Rectangle
{
public:
	RegionFrame (ArdourCanvas::Item* parent, ArdourCanvas::Rect const& r, TimeAxisViewItem const& v) : Rectangle (parent, r), _view (v) {}
	~RegionFrame ();
	void render (ArdourCanvas::Rect const&, Cairo::RefPtr<Cairo::Context>) const;

private:
	TimeAxisViewItem const& _view;
};

/** Background of a track in the Tracks area */
class Lane : public ArdourCanvas::Rectangle
{
public:
	Lane (ArdourCanvas::Item* parent, StreamView const& v) : Rectangle (parent), _view (v) {}
	void render (ArdourCanvas::Rect const&, Cairo::RefPtr<Cairo::Context>) const;

private:
	StreamView const& _view;
};

} // namespace Logic
