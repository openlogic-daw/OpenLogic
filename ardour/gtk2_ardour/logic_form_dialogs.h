/*
 * OpenLogic - the dialogs of the menus
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include "ardour/session.h"
#include "ardour/timefx_request.h"
#include "ardour/transform.h"

#include "editing.h"
#include "logic_forms.h"

class Editor;
class EditingContext;

namespace Logic {

/** what it does is shown by a ProgressSheet, that can cancel it */
class WorkingForm : public Form, public ProgressReporter
{
public:
	using Form::Form;

private:
	void update_progress_gui (float);
	std::unique_ptr<ProgressSheet> _sheet;
	float                          _part = 0;
};

class NormalizeForm : public WorkingForm
{
public:
	NormalizeForm (bool several);
	bool   normalize_individually () const { return !_several || !_by; }
	bool   constrain_rms () const { return _rms; }
	bool   constrain_lufs () const { return _lufs; }
	bool   use_true_peak () const { return _true; }
	double target_peak () const { return _peak; }
	double target_rms () const { return _rms_to; }
	double target_lufs () const { return _lufs_to; }

private:
	bool          _several;
	static double _peak, _rms_to, _lufs_to;
	static bool   _rms, _lufs;
	static int    _by, _true;
};

class TransposeForm : public Form
{
public:
	TransposeForm ();
	int semitones () const { return 12 * _octaves + _semitones; }

private:
	double _octaves, _semitones;
};

class TimeForm : public Form
{
public:
	TimeForm (Editor&, bool remove);
	Temporal::timepos_t position () const { return _from; }
	Temporal::timecnt_t distance () const { return _from.distance (_to); }
	Editing::InsertTimeOption intersected_region_action () const;
	bool all_playlists () const { return _all; }
	bool move_markers () const { return _markers; }
	bool move_locked_markers () const { return _markers && _locked; }
	bool move_tempos () const { return _tempos; }

private:
	Temporal::timepos_t _from, _to;
	int                 _cut;
	bool                _all, _markers, _locked, _tempos;
};

class QuantizeForm : public Form
{
public:
	QuantizeForm (EditingContext&);
	bool            snap_start () const { return _start; }
	bool            snap_end () const { return _end; }
	Temporal::Beats start_grid_size () const { return grid (_start_grid); }
	Temporal::Beats end_grid_size () const { return grid (_end_grid); }
	float           strength () const { return _strength; }
	float           swing () const { return _swing; }
	Temporal::Beats threshold () const { return Temporal::Beats::ticks (_range); }

private:
	Temporal::Beats grid (int) const;
	EditingContext& _ec;
	static bool     _start, _end;
	static int      _start_grid, _end_grid;
	static double   _strength, _swing, _range;
};

class TransformForm : public Form
{
public:
	TransformForm ();
	ARDOUR::Transform::Program get () const;

private:
	void          limits ();
	Row *         _first, *_last;
	static int    _property, _source, _other, _operator;
	static double _value, _max, _operand;
};

class SaveAsForm : public Form
{
public:
	/** @p copy: the project that is open stays the one there was */
	SaveAsForm (std::string const& name, bool copy);
	std::string const& new_name () const { return _name; }
	std::string const& new_parent_folder () const { return _folder; }
	bool copy_media () const { return _media; }
	bool copy_external () const { return _external; }

private:
	std::string _name, _folder;
	bool        _media, _external;
};

/** Time Stretch and Pitch Shift */
class TimeFXForm : public WorkingForm
{
public:
	TimeFXForm (Editor&, bool pitching, Temporal::ratio_t const&, Temporal::timepos_t const&, bool fixed_end);

	Temporal::ratio_t get_time_fraction () const;
	float             get_pitch_fraction () const;
	int               mode () const { return _mode; }
	bool              precise () const { return _precise; }
	bool              preserve_formants () const { return _formants; }
	/** the work is done in another thread */
	void              begin ();
	void              finish () { _bar.reset (); }

	Editor&               editor;

	ARDOUR::TimeFXRequest request;
	bool                  pitching;
	ARDOUR::RegionList    regions;
	int                   status;
	bool                  fixed_end;

private:
	void update_progress_gui (float p) { _done = p; }

	Temporal::ratio_t              _ratio;
	double                         _semitones, _cents, _percent, _from, _to;
	int                            _mode;
	bool                           _precise, _formants;
	float                          _done;
	std::unique_ptr<ProgressSheet> _bar;
};

/** @return whether it was accepted */
bool ask_number (std::string const& title, std::string const& label, std::string const& ok, double&, double lo, double hi, int digits = 0);

} // namespace Logic
