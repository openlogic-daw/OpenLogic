/*
 * OpenLogic - widgets drawn with the measures of the design mock-up (maqueta/)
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

#include <cairo.h>
#include <sigc++/signal.h>
#include <ytkmm/action.h>
#include <ytkmm/eventbox.h>
#include <ytkmm/menu.h>

#include "gtkmm2ext/colors.h"

namespace Logic {

/** A list that is returned by value, alive for the whole loop:
 * for (x : *f ()) destroys it before the first turn */
template<typename T> struct Held
{
	std::shared_ptr<T> list;
	auto begin () const { return list->begin (); }
	auto end () const { return list->end (); }
};

template<typename T> Held<T>
held (std::shared_ptr<T> p)
{
	return Held<T> { p };
}

typedef Gtkmm2ext::Color Color; /* 0xRRGGBBAA */

/** ui-scale, never below 1 */
double scale ();
int    px (double);

void set_color (cairo_t*, Color);
void fill_rect (cairo_t*, double x, double y, double w, double h, Color);
void rounded (cairo_t*, double x, double y, double w, double h, double r);
void fill_rounded (cairo_t*, double x, double y, double w, double h, double r, Color);

/** Draw one of the mock-up's icons in a square of @p size at x, y.
 * @p hole is the colour used for the parts that show the background,
 * @p stroke overrides the width of the lines (in 24ths of the size). */
void icon (cairo_t*, char const* name, double x, double y, double size, Color fg, Color hole = 0x222222ff, double stroke = 0, double degrees = 0);
bool have_icon (char const* name);
/** the icon of the program, in a square of @p size */
void app_icon (cairo_t*, double x, double y, double size);
/** The metronome of the control bar. @p fill 0..1 is the light of the beat,
 * @p side goes from 0 (needle at the left) to 1 (right) */
void metronome (cairo_t*, double x, double y, double size, Color fg, double fill, double side);

/** For ArdourButton::set_icon(); @p name is a static string */
void button_icon (cairo_t*, int w, int h, uint32_t color, void* name);

/** 16 of side */
void check_box (cairo_t*, double x, double y, bool on);

enum Align { Left, Center, Right };

enum TextFlags {
	Display = 1, ///< the cut of SF Pro for large sizes
	Tabular = 2, ///< all digits have the same width
	Strike  = 4,
};

/** Draw text (SF Pro) of @p size pixels vertically centred on @p yc.
 * @return width in pixels. Text wider than @p max gets an ellipsis. */
double text (cairo_t*, std::string const&, double x, double yc, double size, Color, Align = Left, int weight = 300, double max = 0, unsigned flags = 0);
double text_width (std::string const&, double size, int weight = 300, unsigned flags = 0);

/** Rotary knob; @p v is 0..1, @p bi draws the arc from the centre */
void knob (cairo_t*, double x, double y, double size, double v, bool bi, bool hover, std::string const& label = "");
/** the same with the arc between two values */
void dial (cairo_t*, double x, double y, double size, double v, double from, double to, Color, bool hover, std::string const& label = "");

/** The red light that closes a window, centred at x, y */
void close_light (cairo_t*, double x, double y, bool hover);
/** the buttons of the windows of Windows, in this order */
enum WindowButton { MinimizeButton, MaximizeButton, RestoreButton, CloseButton };
void window_button (cairo_t*, WindowButton, double x, double y, Color, double size = 10);

/** Position of a fader (0..1) with the law of the mock-up */
double db_to_pos (double);
double pos_to_db (double);
std::string db_text (double);

/** The colours that go with the colour of a track */
struct Tones {
	Color body, title, icon, content;
};
Tones tones (Color track);

/** Name of the icon that suits a track, by its name and type */
char const* track_icon (std::string const& name, bool midi, bool bus, bool master);

/** Seconds since it was last asked, at most a tenth. What moves by itself has to
 * go as fast at 60 frames per second as at 144 */
class Stopwatch
{
public:
	double lap ();
private:
	gint64 _last = 0;
};

/** true once per period, for what does not need every frame */
class Every
{
public:
	Every (double seconds) : _period (seconds * 1e6) {}
	bool operator() ();
private:
	gint64 _period, _next = 0;
};

/** what blinks does it at once everywhere */
bool blink_on (double period);

/* measured in Logic, docs/videos-logic11.md */
double meter_fall (); ///< dB per second, 11.8 unless Settings says other
/** Settings, View, Appearance: Logic Pro 11 */
bool  logic11 ();
/** of the title bar and the control bar */
Color bar_color ();

double meter_hold (); ///< seconds that the mark of the peak stays, .8
static constexpr double mute_period = 1.49; ///< the M of what is silenced by something else

/** Text of the element below the pointer, for the Quick Help panel */
extern sigc::signal<void, std::string> HelpChanged;
void set_help (std::string const&);

/** EventBox that paints itself with cairo. All coordinates are unscaled
 * design pixels, the ui-scale is applied by the base class. */
/** what set_color does with the greys while something is painted */
enum Skin { NoSkin, PanelSkin, ToolSkin };
/** @return the one there was */
Skin set_skin (Skin);
/** what a colour of a panel is with the look that is chosen, for what GTK paints */
Color panel_color (Color);

class Area : public Gtk::EventBox
{
public:
	Area (double w, double h);
	void set_design_size (double w, double h);
	void set_background (Color c) { _bg = c; queue_draw (); }
	double design_width () const;
	double design_height () const;
	/** repaints from x to the right edge, or only w */
	void draw_part (double x, double w = 1e4);

protected:
	virtual void paint (cairo_t*, double w, double h) = 0;
	virtual bool on_expose_event (GdkEventExpose*);
	void set_tip (std::string const&);
	/** how it looks in Logic Pro 11. The editors and the dialogs are as dark there */
	virtual Skin skin () const { return PanelSkin; }

private:
	Color       _bg;
	std::string _tip;
};

/** Plain painted area with a function */
class Painter : public Area
{
public:
	typedef std::function<void (cairo_t*, double, double)> Paint;
	Painter (double w, double h, Paint p) : Area (w, h), _paint (p) {}

protected:
	void paint (cairo_t* cr, double w, double h) { _paint (cr, w, h); }

private:
	Paint _paint;
};

/** how far beyond its narrowest width a panel is dragged before it goes */
static constexpr double hide_beyond = 40;

/** The black line at the right of a panel, that is dragged to change its width.
 * It is 2 wide, and it is taken from a little beyond it */
class PanelEdge : public Area
{
public:
	/** @param width what the panel measures now
	 *  @param move the width the pointer asks for: true if the panel has gone
	 *  @param done it has been released */
	PanelEdge (std::function<double ()> width, std::function<bool (double)> move, std::function<void ()> done);
	~PanelEdge ();

protected:
	void paint (cairo_t*, double, double);
	void on_realize ();
	void on_unrealize ();
	void on_map ();
	void on_unmap ();
	void on_size_allocate (Gtk::Allocation&);
	bool on_button_press_event (GdkEventButton*);
	bool on_button_release_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);

private:
	void place ();

	std::function<double ()>     _width;
	std::function<bool (double)> _move;
	std::function<void ()>       _done;
	GdkWindow*                   _reach = 0; ///< takes the pointer at both sides of the line
	bool                         _held  = false;
	double                       _x = 0, _from = 0;
};

class Bar;

/** What a list gives way when it is pulled beyond its end: less and less, and
 * it comes back by itself. @p max is how far it goes; 0, as in the editors of
 * Logic for the Mac, is not at all */
class Elastic
{
public:
	Elastic (std::function<void ()> redraw, double max = 28);
	~Elastic ();
	void   push (double); ///< design pixels, positive: beyond the end
	double value () const { return _v; }
	void   reset ();
	/** moves @p pos by @p d within the limits, the rest goes to the elastic */
	void   scroll (double& pos, double d, double lo, double hi);

private:
	void step ();
	std::function<void ()> _redraw;
	double                 _max, _v, _from;
	gint64                 _t0;
	sigc::connection       _timer;
};

/** Something that lives in a Bar. Coordinates are relative to the piece. */
class Piece
{
public:
	Piece () : _bar (0), _x (0), _w (0), _gap (0), _dy (0), _min (0), _shown (true) {}
	virtual ~Piece () {}

	virtual double width () const = 0;
	virtual double height () const = 0;
	virtual void   paint (cairo_t*, double w, double h) = 0;
	virtual bool   press (double, double, GdkEventButton*) { return false; }
	virtual void   drag (double, double, GdkEventMotion*) {}
	virtual void   release (double, double, GdkEventButton*) {}
	virtual void   hover (double, double) {} ///< -1, -1 when the pointer has gone
	virtual bool   scroll (double, double, GdkEventScroll*) { return false; }
	virtual std::string tip () const { return ""; }

	void redraw ();
	void resized ();
	void set_shown (bool);
	/** hide the piece when the bar is narrower than @p w */
	void set_min_bar (double w) { _min = w; }
	/** when there is no room it goes to the menu of Bar::set_overflow; the lowest number, first */
	void set_yield (int n) { _yield = n; }
	bool away () const { return _away; }
	void set_offset (double dy) { _dy = dy; }
	void menu_below (Gtk::Menu&, double x = 0);
	Bar* bar () const { return _bar; }
	double x () const { return _x; }

protected:
	friend class Bar;
	Bar*   _bar;
	double _x, _w, _gap, _dy, _min;
	bool   _shown;
	int    _yield = 0;
	bool   _away  = false;
};

/** A row of buttons which share one body */
class Group : public Piece
{
public:
	enum Look {
		Capsule,  ///< control bar
		Segments, ///< tracks bar
		Tiles,    ///< ruler corner: every button has its own body
	};

	Group (Look);

	/** @p width 0 means the default for the look, or the width of the text
	 * @return index of the button */
	int add (std::string const& icon, std::string const& tip, std::function<void ()> clicked, Color on = 0, double width = 0);
	int add (std::string const& icon, std::string const& tip, Glib::RefPtr<Gtk::Action>, Color on = 0, double width = 0);
	int add_text (std::string const& text, std::string const& tip, std::function<void ()> clicked, bool arrow, double width = 0);

	void set_active (int, bool);
	bool get_active (int) const;
	void set_on_color (int, Color);
	void set_icon_color (int, Color normal, Color active);
	void set_icon (int, std::string const&);
	void set_text (int, std::string const&);
	void set_enabled (int, bool);
	void set_arrow (int, bool);
	/** right button */
	void set_context (int, std::function<void ()>);
	/** paints the icon of a button: x, y, size and colour */
	void set_painter (int, std::function<void (cairo_t*, double, double, double, Color)>);
	double left_of (int) const;
	void   set_visible (int, bool);
	bool   any_visible () const;
	/** its buttons as items of a menu, with the first line of their tips */
	void   menu_items (Gtk::Menu&) const;

	double width () const;
	double height () const;
	void   paint (cairo_t*, double, double);
	bool   press (double, double, GdkEventButton*);
	void   release (double, double, GdkEventButton*);
	void   hover (double, double);
	std::string tip () const;

private:
	struct Item {
		std::string               icon, text, tip;
		std::function<void ()>    clicked, context;
		Glib::RefPtr<Gtk::Action> action;
		Color                     on, fg, fg_on;
		double                    width;
		bool                      active, arrow, enabled;
		bool                      hidden = false;
		sigc::connection          c1, c2;
		std::function<void (cairo_t*, double, double, double, Color)> painter;
	};

	int    push (Item const&);
	int    at (double x) const;
	double item_width (size_t) const;

	Look              _look;
	std::vector<Item> _items;
	int               _hover;
	int               _pressed;
};

class Label : public Piece
{
public:
	Label (std::string const& t, Color c, double size = 13, int weight = 300) : _text (t), _color (c), _size (size), _weight (weight) {}
	double width () const { return text_width (_text, _size, _weight); }
	double height () const { return 26; }
	void   paint (cairo_t*, double, double);

private:
	std::string _text;
	Color       _color;
	double      _size;
	int         _weight;
};

/** Horizontal slider: volume pill (control bar) or zoom */
class Slider : public Piece
{
public:
	enum Look { Volume, Zoom };

	Slider (Look, std::string const& tip, std::string const& icon = "");

	void   set_value (double); ///< 0..1, does not emit
	double value () const { return _value; }
	void   set_default (double v) { _default = v; }
	void   set_level (double); ///< meter inside the pill, 0..1
	bool   dragging () const { return _drag; }

	sigc::signal<void, double> Moved;
	sigc::signal<void>         Grabbed;
	sigc::signal<void>         Released;

	double width () const;
	double height () const;
	void   paint (cairo_t*, double, double);
	bool   press (double, double, GdkEventButton*);
	void   drag (double, double, GdkEventMotion*);
	void   release (double, double, GdkEventButton*);
	void   hover (double, double);
	bool   scroll (double, double, GdkEventScroll*);
	std::string tip () const { return _tip; }

private:
	void   move_to (double);
	double left () const;
	double track_width () const;
	double knob_width () const;

	Look        _look;
	std::string _tip, _icon;
	double      _value, _default, _level;
	bool        _drag, _hover;
	double      _grab_x, _grab_value;
};

/** Horizontal volume pill, shared by the control bar and track headers */
void volume_pill (cairo_t*, double x, double y, double w, double value, double level, Color body, bool hover, bool drag);

/** Row of pieces: exact fractional positions, flexible spaces */
class Bar : public Area
{
public:
	Skin skin () const { return ToolSkin; }
	Bar (double height, double pad_left, double pad_right, double gap);
	~Bar ();

	/** the bar takes ownership */
	template<typename T> T* add (T* p) { push (p); return p; }
	void add_space ();
	void relayout ();

	void set_edges (Color top, Color bottom) { _top = top; _bottom = bottom; }
	/** the button that is seen while something does not fit */
	void set_overflow (Piece* p) { _more = p; relayout (); }
	/** this one is always in the middle of the bar, and what is next to it goes along */
	void set_middle (Piece* p) { _middle = p; relayout (); }
	/** natural width without spaces */
	double natural_width () const;

protected:
	void paint (cairo_t*, double, double);
	bool on_button_press_event (GdkEventButton*);
	bool on_button_release_event (GdkEventButton*);
	bool on_motion_notify_event (GdkEventMotion*);
	bool on_leave_notify_event (GdkEventCrossing*);
	bool on_scroll_event (GdkEventScroll*);
	void on_size_allocate (Gtk::Allocation&);

private:
	friend class Piece;
	void   push (Piece*);
	Piece* at (double x);
	double top_of (Piece*) const;
	void   centre ();

	std::vector<Piece*> _pieces; /* null: flexible space */
	double              _pad_l, _pad_r, _gap;
	Color               _top, _bottom;
	Piece*              _over;
	Piece*              _grab;
	Piece*              _more = 0;
	Piece*              _middle = 0;
};

/** Dark menu below a widget, @p x in design pixels */
void popup_below (Gtk::Menu&, Gtk::Widget&, double x = 0, double bottom = -1);

/** Small window to type a value, below @p w */
void ask (Gtk::Widget& w, std::string const& title, std::string const& value, std::function<void (std::string const&)>);

} // namespace Logic
