/*
 * OpenLogic - the dialogs of the menus
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <cmath>

#include "pbd/compose.h"
#include "pbd/integer_division.h"

#include "ardour/rc_configuration.h"
#include "ardour/session_directory.h"

#include "ardour_ui.h"
#include "editor.h"
#include "logic_form_dialogs.h"
#include "selection.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace Temporal;

namespace Logic {

void
WorkingForm::update_progress_gui (float p)
{
	_part = p;
	if (!_sheet) {
		_sheet.reset (new ProgressSheet (get_title (), [this] () { return _part; }, [this] () { cancel (); }));
		_sheet->appear ();
	}
	gdk_window_process_all_updates ();
}

/* ---- Normalize ---- */

double NormalizeForm::_peak = 0, NormalizeForm::_rms_to = -9, NormalizeForm::_lufs_to = -14;
bool   NormalizeForm::_rms = false, NormalizeForm::_lufs = false;
int    NormalizeForm::_by = 0, NormalizeForm::_true = 0;

NormalizeForm::NormalizeForm (bool several)
	: WorkingForm (several ? _("Normalize Regions") : _("Normalize Region"), _("Normalize"))
	, _several (several)
{
	number (_("Peak"), &_peak, -112, 0, .1, 1, "dB");
	choice (_("Measured as"), { _("Sample Peak"), _("True Peak") }, &_true);
	check (_("Limit the RMS level"), &_rms);
	number (_("RMS"), &_rms_to, -112, 0, .1, 1, "dB").enabled = [] () { return _rms; };
	check (_("Limit the loudness"), &_lufs);
	number (_("Loudness"), &_lufs_to, -48, 0, .5, 1, "LUFS").enabled = [] () { return _lufs; };
	if (several) {
		choice (_("Level of"), { _("Each Region"), _("All Regions Together") }, &_by);
	}
}

/* ---- Transpose ---- */

TransposeForm::TransposeForm ()
	: Form (_("Transpose"), _("Transpose"), 380, 140)
	, _octaves (0)
	, _semitones (0)
{
	number (_("Octaves"), &_octaves, -4, 4, 1, 0);
	number (_("Semitones"), &_semitones, -12, 12, 1, 0);
}

/* ---- Insert Time, Cut Time ---- */

TimeForm::TimeForm (Editor& e, bool remove)
	: Form (remove ? _("Cut Time") : _("Insert Time"), remove ? _("Cut") : _("Insert"))
	, _cut (0)
	, _all (false)
	, _markers (true)
	, _locked (false)
	, _tempos (false)
{
	if (!e.get_selection ().time.length ().is_zero ()) {
		_from = e.get_selection ().time.start_time ();
		_to   = e.get_selection ().time.end_time ();
	} else {
		const TempoMap::SharedPtr map (TempoMap::use ());
		_from = e.get_preferred_edit_position (Editing::EDIT_IGNORE_MOUSE);
		BBT_Time t (map->bbt_at (_from));
		_to = timepos_t (map->quarters_at (BBT_Argument (t.bars + 1, t.beats, t.ticks)));
	}
	Form::position (_("From"), &_from);
	Form::position (_("To"), &_to);
	if (!remove) {
		choice (_("Regions in between"), { _("Split"), _("Move"), _("Leave in Place") }, &_cut);
		check (_("All track alternatives"), &_all);
	}
	check (_("Move markers"), &_markers);
	check (_("Move locked markers"), &_locked).enabled = [this] () { return _markers; };
	check (_("Move tempo and time signature changes"), &_tempos);
	problem = [this] () { return _to > _from ? std::string () : std::string (_("The end has to be after the beginning")); };
}

Editing::InsertTimeOption
TimeForm::intersected_region_action () const
{
	return _cut == 0 ? Editing::SplitIntersected : _cut == 1 ? Editing::MoveIntersected : Editing::LeaveIntersected;
}

/* ---- Quantize ---- */

bool   QuantizeForm::_start = true, QuantizeForm::_end = false;
int    QuantizeForm::_start_grid = 0, QuantizeForm::_end_grid = 0;
double QuantizeForm::_strength = 100, QuantizeForm::_swing = 0, QuantizeForm::_range = 0;

static int const grid_beats[] = { 0, 1, 2, 4, 8, 16, 32, 3, 6, 12, 5, 10, 20, 7, 14, 28 };

QuantizeForm::QuantizeForm (EditingContext& ec)
	: Form (_("Quantize"), _("Quantize"))
	, _ec (ec)
{
	const std::vector<std::string> names = {
		_("Snap Value"), _("1/4 Note"), _("1/8 Note"), _("1/16 Note"), _("1/32 Note"), _("1/64 Note"), _("1/128 Note"),
		_("1/8 Triplet (1/12)"), _("1/16 Triplet (1/24)"), _("1/32 Triplet (1/48)"),
		_("1/8 Quintuplet"), _("1/16 Quintuplet"), _("1/32 Quintuplet"),
		_("1/8 Septuplet"), _("1/16 Septuplet"), _("1/32 Septuplet"),
	};
	check (_("Note starts"), &_start);
	choice (_("Quantize"), names, &_start_grid).enabled = [] () { return _start; };
	check (_("Note ends"), &_end);
	choice (_("Quantize"), names, &_end_grid).enabled = [] () { return _end; };
	number (_("Q-Strength"), &_strength, 0, 100, 1, 0, "%");
	number (_("Q-Swing"), &_swing, -250, 250, 1, 0, "%");
	number (_("Q-Range"), &_range, -ticks_per_beat, ticks_per_beat, 1, 0);
	problem = [] () { return _start || _end ? std::string () : std::string (_("Choose note starts or note ends")); };
}

Beats
QuantizeForm::grid (int i) const
{
	if (!i) {
		bool  ok;
		Beats b = _ec.get_grid_type_as_beats (ok, timepos_t (0));
		return ok ? b : Beats (1, 0);
	}
	return Beats::ticks (int_div_round (Beats::PPQN, (int32_t) grid_beats[i]));
}

/* ---- MIDI Transform ---- */

int    TransformForm::_property = 1, TransformForm::_source = 0, TransformForm::_other = 1, TransformForm::_operator = 0;
double TransformForm::_value = 64, TransformForm::_max = 127, TransformForm::_operand = 1;

/* the order of what is offered */
static Transform::Value::Source const sources[] = {
	Transform::Value::LITERAL, Transform::Value::RANDOM, Transform::Value::NOWHERE, Transform::Value::THIS_NOTE,
	Transform::Value::PREV_NOTE, Transform::Value::INDEX, Transform::Value::N_NOTES
};

TransformForm::TransformForm ()
	: Form (_("MIDI Transform"), _("Select and Operate"), 470)
{
	const std::vector<std::string> what = { _("Pitch"), _("Velocity"), _("Position"), _("Length"), _("Channel") };
	choice (_("Set"), what, &_property).changed = [this] () { limits (); };
	choice (_("To"), { _("Fixed Value"), _("Random Between"), _("Crescendo"), _("Value of This Note"), _("Value of the Previous Note"), _("Number of the Note"), _("Number of Notes") }, &_source);
	choice (_("Value of"), what, &_other).enabled = [] () { return _source == 3 || _source == 4; };
	_first          = &number (_("Value"), &_value, 1, 127, 1, 0);
	_first->enabled = [] () { return _source < 3; };
	_last           = &number (_("Up to"), &_max, 1, 127, 1, 0);
	_last->enabled  = [] () { return _source == 1 || _source == 2; };
	choice (_("Then"), { _("Thru"), _("Add"), _("Subtract"), _("Multiply"), _("Divide"), _("Remainder") }, &_operator);
	number (_("By"), &_operand, -1024, 1024, 1, 2).enabled = [] () { return _operator > 0; };
	limits ();
}

void
TransformForm::limits ()
{
	static struct {
		double lo, hi, step;
		int    digits;
	} const of[] = { { 0, 127, 1, 0 }, { 1, 127, 1, 0 }, { 0, 1024, .125, 3 }, { 1 / 64., 32, 1 / 64., 3 }, { 1, 16, 1, 0 } };
	for (Row* r : { _first, _last }) {
		r->lo      = of[_property].lo;
		r->hi      = of[_property].hi;
		r->step    = of[_property].step;
		r->digits  = of[_property].digits;
		*r->number = std::max (r->lo, std::min (r->hi, *r->number));
	}
}

Transform::Program
TransformForm::get () const
{
	typedef Transform::Operation Op;
	typedef Transform::Value     Value;
	Transform::Program           p;
	p.prop = (MidiModel::NoteDiffCommand::Property) _property;

	const double off = p.prop == MidiModel::NoteDiffCommand::Channel ? -1 : 0, a = _value + off, b = _max + off;
	const Value::Source s = sources[_source];
	if (s == Value::RANDOM) {
		p.ops.push_back (Op (Op::PUSH, Value (Value::RANDOM)));
		p.ops.push_back (Op (Op::PUSH, Value (fabs (b - a))));
		p.ops.push_back (Op (Op::MULT));
		p.ops.push_back (Op (Op::PUSH, Value (std::min (a, b))));
		p.ops.push_back (Op (Op::ADD));
	} else if (s == Value::NOWHERE) {
		/* index * (b - a) / (notes - 1) + a */
		p.ops.push_back (Op (Op::PUSH, Value (Value::INDEX)));
		p.ops.push_back (Op (Op::PUSH, Value (b - a)));
		p.ops.push_back (Op (Op::MULT));
		p.ops.push_back (Op (Op::PUSH, Value (Value::N_NOTES)));
		p.ops.push_back (Op (Op::PUSH, Value (1.)));
		p.ops.push_back (Op (Op::SUB));
		p.ops.push_back (Op (Op::DIV));
		p.ops.push_back (Op (Op::PUSH, Value (a)));
		p.ops.push_back (Op (Op::ADD));
	} else {
		Value v (s);
		if (s == Value::THIS_NOTE || s == Value::PREV_NOTE) {
			v.prop = (MidiModel::NoteDiffCommand::Property) _other;
		} else if (s == Value::LITERAL) {
			v.value = Variant (MidiModel::NoteDiffCommand::value_type (p.prop), a);
		}
		p.ops.push_back (Op (Op::PUSH, v));
	}
	if (_operator) {
		p.ops.push_back (Op (Op::PUSH, Value (_operand)));
		p.ops.push_back (Op ((Op::Operator) _operator));
	}
	return p;
}

/* ---- Save As ---- */

SaveAsForm::SaveAsForm (std::string const& name, bool copy)
	: Form (copy ? _("Save A Copy As") : _("Save As"), _("Save"), 480, 110)
	, _name (copy ? string_compose (_("%1 copy"), name) : name)
	, _folder (Config->get_default_session_parent_dir ())
	, _media (true)
	, _external (false)
{
	entry (_("Save As"), &_name);
	folder (_("Where"), &_folder);
	check (_("Copy the audio files into the project"), &_media);
	check (_("Copy also the files that are in other folders"), &_external).enabled = [this] () { return _media; };
	problem = [this] () -> std::string {
		if (_name.find_first_not_of (' ') == std::string::npos) {
			return _("Write a name");
		}
		std::string const& bad = Session::session_name_is_legal (_name);
		if (!bad.empty ()) {
			return string_compose (_("A name cannot have “%1”"), bad);
		}
		return Glib::file_test (Glib::build_filename (_folder, _name), Glib::FILE_TEST_EXISTS) ? std::string (_("There is already a project with this name")) : std::string ();
	};
}

/* ---- Time and Pitch ---- */

static int last_mode = 4;

TimeFXForm::TimeFXForm (Editor& e, bool pitch, ratio_t const& r, timepos_t const& at, bool fixed)
	: WorkingForm (pitch ? _("Pitch Shift") : _("Time Stretch"), pitch ? _("Transpose") : _("Stretch"))
	, editor (e)
	, pitching (pitch)
	, status (0)
	, fixed_end (fixed)
	, _ratio (r)
	, _semitones (0)
	, _cents (0)
	, _percent (100 * r.to_double ())
	, _from (TempoMap::use ()->quarters_per_minute_at (at))
	, _to (_from / r.to_double ())
	, _mode (last_mode)
	, _precise (false)
	, _formants (false)
	, _done (0)
{
	if (pitching) {
		number (_("Semitones"), &_semitones, -48, 48, 1, 0);
		number (_("Cents"), &_cents, -99, 99, 1, 0);
		check (_("Preserve Formants"), &_formants);
		return;
	}
	/* the length is known if the edge of a region was dragged */
	const bool free = r == ratio_t (1, 1);
	Row&       p    = number (_("Length"), &_percent, 10, 1000, 1, 2, "%");
	Row&       a    = number (_("Source Tempo"), &_from, 5, 990, 1, 2, "BPM");
	Row&       b    = number (_("Destination Tempo"), &_to, 5, 990, 1, 2, "BPM");
	if (free) {
		p.changed = [this] () { _to = _from * 100 / _percent; };
		a.changed = b.changed = [this] () { _percent = std::max (10., std::min (1000., 100 * _from / _to)); };
	} else {
		p.enabled = a.enabled = b.enabled = [] () { return false; };
	}
	_mode = std::min<int> (_mode, e.timefx_opt_strings.size () - 1);
	choice (_("Algorithm"), e.timefx_opt_strings, &_mode).changed = [this] () { last_mode = _mode; };
	check (_("Minimize time distortion"), &_precise).enabled = [this] () { return _mode != 7; };
}

ratio_t
TimeFXForm::get_time_fraction () const
{
	if (pitching) {
		return ratio_t (1, 1);
	}
	return _ratio != ratio_t (1, 1) ? _ratio : ratio_t (llrint (_percent * 1000), 100000);
}

float
TimeFXForm::get_pitch_fraction () const
{
	return pitching ? pow (2, (_semitones + _cents / 100) / 12) : 1;
}

void
TimeFXForm::begin ()
{
	_done = 0;
	_bar.reset (new ProgressSheet (get_title (), [this] () { return _done; }, [this] () { request.cancel = true; }));
	_bar->appear ();
}

/* ---- a number ---- */

bool
ask_number (std::string const& title, std::string const& label, std::string const& ok, double& v, double lo, double hi, int digits)
{
	double n = v;
	Form   f (title, ok, 380, std::max (120., text_width (label, 13) + 34));
	f.number (label, &n, lo, hi, 1, digits);
	if (f.run () != Gtk::RESPONSE_ACCEPT) {
		return false;
	}
	v = n;
	return true;
}

} // namespace Logic
