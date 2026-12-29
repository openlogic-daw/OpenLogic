/*
 * OpenLogic - forms, and how the rest of the windows look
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

#include <ytkmm/entry.h>
#include <ytkmm/fixed.h>
#include <ytkmm/stockid.h>

#include "temporal/timeline.h"

#include "logic_dialogs.h"
#include "progress_reporter.h"

namespace Logic {

/** Title bar of Logic, rounded corners and no caption for a window made of
 * widgets. Nothing happens if it draws itself already */
void dress (Gtk::Window&);

/** dark field without a frame */
void style_entry (Gtk::Entry&, double size = 13);

/** Labels at the left and fields at the right. What is written goes to the
 * variables when it is accepted */
class Form : public Sheet
{
public:
	Form (std::string const& title, std::string const& ok, double width = 440, double field_x = 170);
	~Form ();

	struct Row {
		enum Kind { Number, Choice, Check, Text, Folder, Position, Note } kind;
		std::string              label;
		double                   y = 0;
		double*                  number = 0;
		double                   lo = 0, hi = 0, step = 1;
		int                      digits = 0;
		std::string              unit;
		std::vector<std::string> names;
		int*                     choice = 0;
		bool*                    on     = 0;
		std::string*             text   = 0;
		Temporal::timepos_t*     pos    = 0;
		std::function<bool ()>   enabled;
		std::function<void ()>   changed;
		std::unique_ptr<Gtk::Entry> entry;
	};

	Row& number (std::string const& label, double*, double lo, double hi, double step, int digits, std::string const& unit = "");
	Row& choice (std::string const& label, std::vector<std::string> const&, int*);
	Row& check (std::string const& label, bool*);
	Row& entry (std::string const& label, std::string*);
	Row& folder (std::string const& label, std::string*);
	Row& position (std::string const& label, Temporal::timepos_t*);
	void note (std::string const&);

	/** why it cannot be accepted yet; empty if it can */
	std::function<std::string ()> problem;

	int  run ();
	/** the fields show the variables again */
	void refresh ();

	std::vector<Field> fields ();
	std::string        set_field (std::string const& label, std::string const& value);

protected:
	void body (cairo_t*, double, double);
	void body_press (double, double);
	void body_motion (double, double);
	void set_ok (std::string const&);
	void set_field_x (double x) { _x = x; }

private:
	Row&   push (Row::Kind, std::string const& label);
	void   lay_out ();
	void   commit (Row&);
	void   accept ();
	void   update ();
	bool   usable (Row const& r) const { return !r.enabled || r.enabled (); }
	double field_w (Row const&) const;
	Row*   row_at (double x, double y) const;
	std::string shown (Row const&) const;

	std::vector<std::unique_ptr<Row>> _rows;
	Gtk::Fixed                        _fixed;
	std::string                       _ok, _why;
	double                            _x;
	Row*                              _hover;
	bool                              _busy, _laid;
};

/** A bar while something is done, with Cancel */
class ProgressSheet : public Sheet
{
public:
	ProgressSheet (std::string const& title, std::function<double ()> part, std::function<void ()> cancel);
	~ProgressSheet ();
	void appear ();

private:
	void body (cairo_t*, double, double);
	std::function<double ()> _part;
	sigc::connection         _timer;
};

/** Asks for a name */
class Prompter : public Form
{
public:
	Prompter (bool modal = true, bool with_cancel = true);

	void set_title (std::string const&);
	void set_prompt (std::string const&);
	void set_initial_text (std::string const&, bool = false);
	void set_default_text (std::string const&) {}
	void set_allow_empty (bool yn = true) { _empty = yn; }
	void add_button (std::string const& label, int);
	void add_button (Gtk::StockID const& s, int id) { add_button (s.get_string (), id); }
	void get_result (std::string&, bool strip = true);
	Row& name_row () { return *_name; }

private:
	std::string _text;
	Row*        _name;
	bool        _empty;
};

} // namespace Logic
