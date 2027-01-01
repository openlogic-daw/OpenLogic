/*
 * OpenLogic - how regions and lanes are painted
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <deque>
#include <vector>

#include <ydkmm/cursor.h>

#include "ardour/types.h"

#include "canvas/rectangle.h"

class TimeAxisViewItem;
class StreamView;
class Editor;
class PublicEditor;

namespace Logic {

/** Height of the title of a region, in canvas pixels */
double region_title ();

/** Bars of the visible part of the timeline, in timeline pixels */
struct BarLine {
	double x;
	Color  color;
	bool   operator== (BarLine const& o) const { return x == o.x && color == o.color; }
};
std::vector<BarLine> const& bar_lines ();
/** What is drawn of the time, with bars of this width in the ruler and in the tracks */
struct BarSteps {
	BarSteps (double bar, int beats);
	int  number, line;    ///< bars between two numbers, and between two lines
	int  parts;           ///< of a beat, in the ruler. 0: there are no beats
	bool beats_in_tracks;
	bool half_number;     ///< "3 3", in the middle of the bar
};
/** the back of a track, with the lines. @p stack is the colour of an open one, or 0 */
void paint_lane (cairo_t*, double x0, ArdourCanvas::Rect const&, double bottom, bool selected, Color stack = 0);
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
	/** in an open stack: its colour, and its name if it is the main track. 0: none */
	void set_stack (uint32_t color, std::string const& name);

private:
	StreamView const& _view;
	uint32_t          _stack = 0;
	std::string       _name;
};

/** Waveform of the last seconds that are being recorded */
class LiveWave : public ArdourCanvas::Item
{
public:
	LiveWave (ArdourCanvas::Item* parent, PublicEditor&);
	/** @p peak since the last time, until @p at. Before @p done there is a region */
	void add (ARDOUR::samplepos_t at, float peak, ARDOUR::samplepos_t done, double height);
	void render (ArdourCanvas::Rect const&, Cairo::RefPtr<Cairo::Context>) const;
	void compute_bounding_box () const;

private:
	PublicEditor&                                      _editor;
	std::deque<std::pair<ARDOUR::samplepos_t, float> > _peaks; ///< each until its time
	ARDOUR::samplepos_t                                _from;
	double                                             _height;
};

/** The copies of a region while its upper right edge is dragged */
class LoopGhost : public ArdourCanvas::Item
{
public:
	LoopGhost (ArdourCanvas::Item* parent, PublicEditor&, uint32_t color, double height);
	/** @p joints: where each copy begins. Until @p there there are copies already, and
	 * now they end at @p end */
	void set (std::vector<ARDOUR::samplepos_t> const& joints, ARDOUR::samplepos_t there, ARDOUR::samplepos_t end);
	void render (ArdourCanvas::Rect const&, Cairo::RefPtr<Cairo::Context>) const;
	void compute_bounding_box () const;

private:
	PublicEditor&                    _editor;
	uint32_t                         _color;
	double                           _height;
	std::vector<ARDOUR::samplepos_t> _joints;
	ARDOUR::samplepos_t              _there, _end;
};


} // namespace Logic
