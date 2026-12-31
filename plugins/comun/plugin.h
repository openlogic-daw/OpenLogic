/*
 * OpenLogic - what our VST3 plug-ins have in common
 *
 * An instrument gives a table of controls, its sound and how its window is
 * painted. The rest, with the interfaces of VST3 and the window, is in vst3.cc.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace OL {

struct Param {
	char const* name;
	char const* unit;
	double      lo, hi, def;
	double      curve;  ///< 1 is even; with 3 the low ones have more room
	int         steps;  ///< 0 is a number, 1 on and off, n that there are n + 1 choices
	char const* names;  ///< of the choices, with | between them
	int         decimals;
	std::string (*show) (double) = 0; ///< when it is not read as a number and its unit

	double value (double unit01) const;
	double unit01 (double value) const;
	std::string text (double value) const;
};

struct Id {
	uint32_t a, b, c, d;
};

struct About {
	char const*  name;
	char const*  version;
	Id           id;
	Param const* params;
	int          n_params;
	double       width, height; ///< of the window at 100 %, in its own points
	double       first_scale;   ///< when it opens
	bool         effect = false; ///< it takes sound instead of notes
	char const*  kind   = "Instrument|Synth";
	bool         listens = false; ///< an instrument that also hears a side chain
};

class Sound
{
public:
	virtual ~Sound () {}
	/** what each control is worth, for as long as the sound lives */
	virtual void set_params (double const*)                 = 0;
	virtual void note_on (int key, double velocity)         = 0;
	virtual void note_off (int key)                         = 0;
	virtual void bend (double)                              = 0; ///< -1..1
	virtual void silence ()                                 = 0;
	/** An effect finds in them what comes in */
	virtual void run (float* left, float* right, uint32_t n) = 0;
	/** what comes by the side chain for the next run (), or nothing */
	virtual void hear (float const* /*left*/, float const* /*right*/) {}
	virtual double light (int) const { return 0; } ///< what the window may show, 0..n_lights - 1
	virtual void wheel (double) {}   ///< 0..1
	virtual void pedal (bool) {}
	virtual void touch (double) {}   ///< 0..1
	virtual void tempo (double) {}
};

typedef uint32_t Color; /* 0xRRGGBBAA */

struct Picture {
	int                   w = 0, h = 0;
	std::vector<uint32_t> bgra; ///< without transparency
};

enum Align { Left, Center, Right };

/** Everything is painted in the points of the window at 100 % */
class Canvas
{
public:
	virtual ~Canvas () {}
	virtual void picture (Picture const&, double x, double y, double w, double h)                           = 0;
	/** Only a part of a picture that takes @p w by @p h from the corner: its place there, 0..1 */
	virtual void part (Picture const&, double u, double v, double du, double dv, double w, double h) = 0;
	virtual void rect (double x, double y, double w, double h, Color, double radius = 0)                     = 0;
	virtual void frame (double x, double y, double w, double h, Color, double line, double radius = 0)       = 0;
	virtual void circle (double x, double y, double r, Color)                                               = 0;
	virtual void ring (double x, double y, double r, Color, double line)                                    = 0;
	virtual void line (double x0, double y0, double x1, double y1, Color, double width)                      = 0;
	/** @p turn degrees around x, y. The text is centred up and down on y */
	virtual void text (std::string const&, double x, double y, double size, Color, Align = Center, char const* font = 0, bool italic = false, bool bold = false, double turn = 0, double wide = 1) = 0;
};

/** Something that is taken with the pointer */
struct Spot {
	enum Kind { Knob, Choice, Fader, Menu, Pad } kind; ///< a menu drops down with all that the control can be; a pad moves two at once, param from side to side and also up
	double x, y, r; ///< a knob; of a fader, r is how far its handle goes
	int    param;
	double w = 0, h = 0; ///< a choice or a fader: a box from x, y
	double worth = 0;    ///< what the control gets from a choice
	bool   again = false; ///< when it is chosen again, it goes to its lowest value
	double (*then) (double now, double worth) = 0; ///< a choice that depends on what there was
	int    also = -1; ///< of a fader with two handles, the other control: the nearest one is taken
	bool   across = false; ///< a fader that goes from side to side
	bool (*when) (double const* values) = 0; ///< it is only there when this says so
	void (*act) (double* values) = 0; ///< a choice that moves several controls at once
};

enum { n_lights = 8 };

struct Look {
	double const* values;
	int           hover, grab; ///< of the spots, or -1
	double const* lights;
	int           held = -1; ///< the control that is being moved, or -1
};

/** what each plug-in defines */
About const&           about ();
std::unique_ptr<Sound> make_sound (double rate);
std::vector<Spot>      spots ();
void                   paint (Canvas&, Look const&);

} // namespace OL
