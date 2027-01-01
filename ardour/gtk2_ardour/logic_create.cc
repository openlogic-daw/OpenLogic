/*
 * OpenLogic - new tracks and new projects
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include <algorithm>
#include <cmath>
#include <cstdlib>

#include <glibmm/main.h>

#include <ydk/gdkkeysyms.h>

#include "gtkmm2ext/actions.h"

#include "ardour/audio_backend.h"
#include "ardour/audio_track.h"
#include "ardour/audioengine.h"
#include "ardour/io.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/midi_source.h"
#include "ardour/midi_track.h"
#include "ardour/monitor_control.h"
#include "ardour/plugin.h"
#include "ardour/port.h"
#include "ardour/session.h"

#include "ardour_ui.h"
#include "editor.h"
#include "instrument_selector.h"
#include "logic_dialogs.h"
#include "logic_library.h"
#include "logic_menus.h"
#include "midi_time_axis.h"
#include "public_editor.h"
#include "ui_config.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

/* ---- Create New Track ---- */

namespace {

/** what was chosen the last time is offered again */
struct Choices {
	int  kind         = 3;
	int  variant[4]   = { 0, 0, 0, 0 };
	int  style[3]     = { 0, 0, 6 };
	bool details      = true;
	bool in_ascending = false, out_ascending = false;
	bool usual        = true;
	bool browser      = false, editor = false;
	bool monitor      = false, record = false;
	bool library      = false, patch = false, multi = false;
	int  input        = 1, output = 0, destination = 0, instrument = -1;
};
Choices last;

struct Kind {
	char const* icon;
	char const* name;
	Color       color, chosen;
	char const* variants[3];
};
Kind const kinds[] = {
	{ "midi", N_("MIDI"), 0x229a3dff, 0x23863aff, { N_("Software Instrument"), N_("External MIDI"), 0 } },
	{ "cuadros", N_("Pattern"), 0x5045bcff, 0x5045bcff, { N_("Software Instrument"), N_("External MIDI"), 0 } },
	{ "teclas", N_("Session Player"), 0xb09125ff, 0x9c7f22ff, { N_("Drummer"), N_("Bass Player"), N_("Keyboard Player") } },
	{ "onda", N_("Audio"), 0x0b68d0ff, 0x286acdff, { N_("Mic or Line"), N_("Guitar or Bass"), 0 } },
};

const double full_h = 546, closed_h = 330;

class TrackSheet : public Sheet
{
public:
	TrackSheet (Editor& e)
		: Sheet (_("Create New Track"), 800, last.details ? full_h : closed_h, true)
		, _e (e)
		, _over (-1)
		, _count (1)
		, _typed (false)
	{
		AudioEngine* a = AudioEngine::instance ();
		a->get_physical_inputs (DataType::AUDIO, _inputs);
		a->get_physical_outputs (DataType::MIDI, _midi_outs);
		if (std::shared_ptr<AudioBackend> b = a->current_backend ()) {
			_device_out = _device_in = b->device_name ();
			if (b->use_separate_input_and_output_devices ()) {
				_device_in  = b->input_device_name ();
				_device_out = b->output_device_name ();
			}
		}
		for (auto const& r : held (e.session ()->get_routes ())) {
			if (r->presentation_info ().flags () & PresentationInfo::AudioBus) {
				_busses.push_back (r);
			}
		}
		for (int i = 0; i < 400; ++i) {
			_selector.set_active (i);
			if (_selector.get_active_row_number () != i) {
				break;
			}
			PluginInfoPtr p = _selector.selected_instrument ();
			_instruments.push_back (p);
		}
		if (last.instrument >= (int) _instruments.size ()) {
			last.instrument = -1;
		}
		InstrumentSelector usual (InstrumentSelector::ForTrackDefault);
		_usual = usual.selected_instrument ();
		last.input       = std::min (last.input, (int) input_names ().size () - 1);
		last.output      = std::min (last.output, (int) _busses.size () + 1);
		last.destination = std::min (last.destination, (int) _midi_outs.size ());
		lay ();
	}

	void make ()
	{
		const bool instrument = last.kind == 2 || (last.kind < 2 && last.variant[last.kind] == 0);
		const int  v          = last.variant[last.kind];
		TrackKind  k          = last.kind == 3 ? AudioTracks : last.kind == 1 ? PatternTracks : instrument ? InstrumentTracks : MidiTracks;
		char const* name      = 0;
		Color       color     = 0;
		PluginInfoPtr pi      = instrument ? (last.instrument < 0 ? _usual : _instruments[last.instrument]) : PluginInfoPtr ();
		if (last.kind == 2) {
			name  = v == 0 ? _("Drummer") : v == 1 ? _("Bass Player") : _("Keyboard Player");
			color = 0xc9a227ff;
		} else if (last.kind == 3 && v == 1) {
			name = _("Guitar");
		}
		Session*                            s    = _e.session ();
		/* one instrument, and each track a channel of it */
		const bool    multi = last.multi && instrument && last.kind < 2 && _count > 1 && pi;
		PluginInfoPtr none;
		std::vector<std::shared_ptr<Route>> made = create_tracks (_e, k, multi ? _count - 1 : _count, multi ? &none : &pi, name, color, input_width ());
		if (multi) {
			std::vector<std::shared_ptr<Route>> first = create_tracks (_e, k, 1, &pi, pi->name.c_str (), color);
			if (first.empty ()) {
				return;
			}
			std::shared_ptr<Route> to = first.front ();
			for (size_t i = 0; i < made.size (); ++i) {
				made[i]->output ()->disconnect ();
				made[i]->output ()->connect (made[i]->output ()->nth (0), to->input ()->nth (0)->name ());
			}
			made.insert (made.begin (), to);
			for (size_t i = 0; i < made.size () && i < 16; ++i) {
				std::dynamic_pointer_cast<MidiTrack> (made[i])->set_playback_channel_mode (ForceChannel, 1 << i);
			}
		}
		int                                 n    = 0;
		for (auto const& r : made) {
			if (last.kind == 2) {
				add_player_region (_e, r, v, last.style[v], last.usual);
			}
			if (last.kind == 3) {
				connect_input (r, n);
			}
			if (!instrument && last.kind < 2) {
				r->output ()->disconnect ();
				if (last.destination > 0) {
					r->output ()->connect (r->output ()->nth (0), _midi_outs[last.destination - 1]);
				}
			} else if (last.output > 0 && !(multi && n > 0)) {
				connect_output (r, n);
			}
			if (last.kind == 3 && last.patch) {
				load_default_patch (r);
			}
			if (std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (r)) {
				if (last.monitor && last.kind == 3) {
					t->monitoring_control ()->set_value (MonitorInput, Controllable::NoGroup);
				}
				if (last.record && last.kind == 3) {
					t->rec_enable_control ()->set_value (1, Controllable::NoGroup);
				}
			}
			++n;
		}
		s->set_dirty ();
		if (last.browser && !_e.logic_browser_shown ()) {
			_e.logic_toggle_browser ();
		} else if (last.library && !_e.logic_library_shown ()) {
			_e.logic_toggle_library ();
		}
		if (last.editor && !static_cast<PublicEditor&> (_e).logic_editors_shown ()) {
			static_cast<PublicEditor&> (_e).logic_toggle_editors ();
		}
	}

protected:
	void body (cairo_t* cr, double w, double h)
	{
		for (int i = 0; i < 4; ++i) {
			Kind const&  k  = kinds[i];
			const double x  = 17 + i * 194, y = 39, cx = x + 92;
			const bool   on = i == last.kind;
			fill_rounded (cr, x, y, 184, 195, 22, on ? k.chosen : 0x474747ff);
			const double b = on ? 2 : 1;
			fill_rounded (cr, x + b, y + b, 184 - 2 * b, 195 - 2 * b, 22 - b, 0x3b3b3bff);
			cairo_new_path (cr);
			cairo_arc (cr, cx, 76.5, 24, 0, 2 * M_PI);
			set_color (cr, k.color);
			cairo_fill (cr);
			picture (cr, i, cx, 76.5, last.variant[2]);
			text (cr, _(k.name), cx, 117.5, 15, 0xffffffff, Center, 600);
			for (int v = 0; v < 3 && k.variants[v]; ++v) {
				const double vy = 146.5 + v * 29.5;
				if (last.variant[i] == v) {
					fill_rounded (cr, cx - 75, vy - 12.5, 150, 25, 4, on ? k.chosen : _over == i * 3 + v ? 0x505050ff : 0x474747ff);
				} else if (_over == i * 3 + v) {
					fill_rounded (cr, cx - 75, vy - 12.5, 150, 25, 4, 0x424242ff);
				}
				text (cr, _(k.variants[v]), cx, vy, 13, 0xffffffff, Center, 400);
			}
		}

		/* disclosure */
		cairo_save (cr);
		cairo_translate (cr, 22, 269);
		if (!last.details) {
			cairo_rotate (cr, -M_PI / 2);
		}
		cairo_move_to (cr, -3.5, -1.7);
		cairo_line_to (cr, 0, 1.8);
		cairo_line_to (cr, 3.5, -1.7);
		set_color (cr, 0xd8d8d8ff);
		cairo_set_line_width (cr, 1.5);
		cairo_set_line_cap (cr, CAIRO_LINE_CAP_ROUND);
		cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
		cairo_stroke (cr);
		cairo_restore (cr);
		text (cr, _("Details"), 32, 269, 13, 0xf0f0f0ff, Left, 400);

		if (last.details) {
			for (auto const& f : _fields) {
				text (cr, f.label, f.x + 1, 298, 13, 0xf0f0f0ff, Left, 400);
				fill_rounded (cr, f.x, 311, 370, 25, 5.5, 0x4a4a4aff);
				text (cr, f.value, f.x + 12, 323.5, 13, 0xf0f0f0ff, Left, 400, 330);
				const double ax = f.x + 357;
				set_color (cr, 0xf0f0f0ff);
				cairo_set_line_width (cr, 1.5);
				for (int d = -1; d < 2; d += 2) {
					cairo_move_to (cr, ax - 3.5, 323.5 + d * 2.5);
					cairo_line_to (cr, ax, 323.5 + d * 6);
					cairo_line_to (cr, ax + 3.5, 323.5 + d * 2.5);
				}
				cairo_stroke (cr);
			}
			for (auto const& c : _checks) {
				fill_rounded (cr, c.x, c.y - 6.5, 13, 13, 3.5, *c.on ? 0x2f76f6ff : 0x515151ff);
				if (*c.on) {
					cairo_move_to (cr, c.x + 3.4, c.y + .2);
					cairo_line_to (cr, c.x + 5.6, c.y + 2.8);
					cairo_line_to (cr, c.x + 9.6, c.y - 3);
					set_color (cr, 0xffffffff);
					cairo_set_line_width (cr, 1.7);
					cairo_stroke (cr);
				}
				text (cr, c.label, c.x + 19, c.y, 13, 0xf0f0f0ff, Left, 400);
			}
			for (auto const& d : _devices) {
				const double tw = text (cr, d.second, d.first, _device_y, 13, 0xb4b4b4ff, Left, 400, 330), ax = d.first + tw + 13;
				cairo_new_path (cr);
				cairo_arc (cr, ax, _device_y, 5.3, 0, 2 * M_PI);
				cairo_move_to (cr, ax - 2.4, _device_y);
				cairo_line_to (cr, ax + 2.4, _device_y);
				cairo_move_to (cr, ax + .4, _device_y - 2);
				cairo_line_to (cr, ax + 2.4, _device_y);
				cairo_line_to (cr, ax + .4, _device_y + 2);
				set_color (cr, 0xb4b4b4ff);
				cairo_set_line_width (cr, 1);
				cairo_stroke (cr);
			}
		}

		/* foot */
		const double y = h - 26;
		fill_rect (cr, 1, h - 52, w - 2, 1, 0x232323ff);
		text (cr, _("Number of tracks to create:"), 376, y, 13, 0xf0f0f0ff, Right, 400);
		fill_rounded (cr, 381, y - 12, 39, 24, 6.5, 0x2f6fe0ff);
		fill_rounded (cr, 383, y - 10, 35, 20, 4.5, 0x1a1819ff);
		const std::string n = string_compose ("%1", _count);
		if (!_typed) {
			const double tw = text_width (n, 13, 400, Tabular);
			fill_rect (cr, 400.5 - tw / 2 - .5, y - 7.5, tw + 1, 15, 0x3f638bff);
		}
		text (cr, n, 400.5, y, 13, 0xffffffff, Center, 400, 0, Tabular);
	}

	void body_motion (double x, double y)
	{
		const int o = variant_at (x, y);
		if (o != _over) {
			_over = o;
			redraw ();
		}
	}

	void body_press (double x, double y)
	{
		const int v = variant_at (x, y);
		if (v >= 0) {
			last.variant[v / 3] = v % 3;
		}
		if (y >= 39 && y < 234 && x >= 17 && fmod (x - 17, 194) < 184) {
			last.kind = std::min (3, (int) ((x - 17) / 194));
			lay ();
			return;
		}
		if (fabs (y - 269) < 11 && x > 14 && x < 90) {
			last.details = !last.details;
			resize_sheet (800, last.details ? full_h : closed_h);
			lay ();
			return;
		}
		if (!last.details) {
			return;
		}
		for (auto const& f : _fields) {
			if (x >= f.x && x < f.x + 370 && y >= 311 && y < 336) {
				choose (f.what, f.x);
				return;
			}
		}
		for (auto const& c : _checks) {
			if (fabs (y - c.y) < 9.5 && x >= c.x && x < c.x + 24 + text_width (c.label, 13, 400)) {
				*c.on = !*c.on;
				if (*c.on && (c.on == &last.library || c.on == &last.browser)) {
					/* they share the place */
					(c.on == &last.library ? last.browser : last.library) = false;
				}
				if (c.on == &last.multi && last.multi && _count == 1) {
					_count = 16;
				}
				redraw ();
				return;
			}
		}
		for (auto const& d : _devices) {
			const double ax = d.first + std::min (330., text_width (d.second, 13, 400)) + 13;
			if (hypot (x - ax, y - _device_y) < 9) {
				Glib::signal_idle ().connect_once ([] () {
					settings_dialog (AudioSettings);
				});
				response (Gtk::RESPONSE_CANCEL);
				return;
			}
		}
	}

	bool on_key_press_event (GdkEventKey* ev)
	{
		const int k = ev->keyval, d = k >= GDK_0 && k <= GDK_9 ? k - GDK_0 : k >= GDK_KP_0 && k <= GDK_KP_9 ? k - GDK_KP_0 : -1;
		if (d >= 0) {
			const int n = _typed ? _count * 10 + d : d;
			if (n >= 1 && n <= 255) {
				_count = n;
				_typed = true;
			}
		} else if (k == GDK_BackSpace || k == GDK_Delete) {
			_count = std::max (1, _count / 10);
			_typed = _count > 1;
		} else if (k == GDK_Up || k == GDK_Down) {
			_count = std::min (255, std::max (1, _count + (k == GDK_Up ? 1 : -1)));
			_typed = false;
		} else if (k == GDK_Left || k == GDK_Right) {
			last.kind = (last.kind + (k == GDK_Right ? 1 : 3)) % 4;
			lay ();
		} else {
			return Sheet::on_key_press_event (ev);
		}
		redraw ();
		return true;
	}

private:
	enum What { Input, Output, Destination, Instrument, Style };
	struct Field {
		What        what;
		double      x;
		std::string label, value;
	};
	struct Check {
		double      x, y;
		std::string label;
		bool*       on;
	};

	Editor&                                     _e;
	int                                         _over, _count;
	bool                                        _typed;
	double                                      _device_y;
	std::vector<Field>                          _fields;
	std::vector<Check>                          _checks;
	std::vector<std::pair<double, std::string>> _devices;
	std::vector<std::string>                    _inputs, _midi_outs;
	std::vector<std::shared_ptr<Route>>         _busses;
	std::vector<PluginInfoPtr>                  _instruments;
	PluginInfoPtr                               _usual;
	InstrumentSelector                          _selector { InstrumentSelector::ForTrackSelector };
	std::string                                 _device_in, _device_out;

	static void picture (cairo_t* cr, int kind, double cx, double cy, int player)
	{
		if (kind == 2 && player < 2) {
			icon (cr, player ? "bajo" : "bateria", cx - 15, cy - 15, 30, 0xffffffff, kinds[2].color);
			return;
		}
		if (kind == 3) {
			icon (cr, "onda", cx - 14, cy - 14, 28, 0xffffffff, kinds[3].color);
		} else if (kind == 0) {
			/* two notes with a beam */
			set_color (cr, 0xffffffff);
			for (int i = 0; i < 2; ++i) {
				cairo_save (cr);
				cairo_translate (cr, cx - 6.6 + i * 11.4, cy + 8.6 - i * 2.4);
				cairo_rotate (cr, -.35);
				cairo_scale (cr, 4.3, 3.3);
				cairo_new_path (cr);
				cairo_arc (cr, 0, 0, 1, 0, 2 * M_PI);
				cairo_fill (cr);
				cairo_restore (cr);
				fill_rect (cr, cx - 4.3 + i * 11.4, cy - 10 - i * 2.4, 2, 18.4, 0xffffffff);
			}
			cairo_move_to (cr, cx - 4.3, cy - 10.4);
			cairo_line_to (cr, cx + 9.1, cy - 13.2);
			cairo_line_to (cr, cx + 9.1, cy - 7.6);
			cairo_line_to (cr, cx - 4.3, cy - 4.8);
			cairo_close_path (cr);
			set_color (cr, 0xffffffff);
			cairo_fill (cr);
		} else if (kind == 1) {
			rounded (cr, cx - 12, cy - 12, 24, 24, 4);
			set_color (cr, 0xffffffff);
			cairo_set_line_width (cr, 2);
			cairo_stroke (cr);
			for (int i = 0; i < 9; ++i) {
				fill_rounded (cr, cx - 8.2 + i % 3 * 6.1, cy - 8.2 + i / 3 * 6.1, 4.2, 4.2, .8, 0xffffffff);
			}
		} else {
			/* seven white keys */
			fill_rounded (cr, cx - 17.5, cy - 9.5, 35, 19, 2, 0xffffffff);
			for (int i = 1; i < 7; ++i) {
				fill_rect (cr, cx - 17.5 + i * 5 - .4, cy - 9.5, .8, 19, kinds[2].color);
				if (i != 3) {
					fill_rect (cr, cx - 17.5 + i * 5 - 1.6, cy - 9.5, 3.2, 11, kinds[2].color);
				}
			}
		}
	}

	static int variant_at (double x, double y)
	{
		for (int i = 0; i < 4; ++i) {
			const double cx = 17 + i * 194 + 92;
			for (int v = 0; v < 3 && kinds[i].variants[v]; ++v) {
				if (fabs (x - cx) < 75 && fabs (y - (146.5 + v * 29.5)) < 12.5) {
					return i * 3 + v;
				}
			}
		}
		return -1;
	}

	/** the inputs one by one, then by pairs */
	std::vector<std::string> input_names () const
	{
		std::vector<std::string> r (1, _("No Input"));
		for (size_t i = 0; i < _inputs.size (); ++i) {
			r.push_back (string_compose (_("Input %1"), i + 1));
		}
		for (size_t i = 0; i + 1 < _inputs.size (); i += 2) {
			r.push_back (string_compose (_("Input %1-%2"), i + 1, i + 2));
		}
		return r;
	}
	int input_width () const { return last.input > (int) _inputs.size () ? 2 : 1; }

	std::vector<std::string> output_names () const
	{
		std::vector<std::string> r (1, _("Stereo Output"));
		for (auto const& b : _busses) {
			r.push_back (b->name ());
		}
		r.push_back (_("No Output"));
		return r;
	}

	void connect_input (std::shared_ptr<Route> r, int n)
	{
		r->input ()->disconnect ();
		if (last.input <= 0) {
			return;
		}
		const int w = input_width (), first = w == 2 ? (last.input - (int) _inputs.size () - 1) * 2 : last.input - 1;
		for (int c = 0; c < w; ++c) {
			const size_t p = first + (last.in_ascending ? n * w : 0) + c;
			if (p < _inputs.size () && r->input ()->nth (c)) {
				r->input ()->connect (r->input ()->nth (c), _inputs[p]);
			}
		}
	}

	void connect_output (std::shared_ptr<Route> r, int n)
	{
		size_t o = last.output - 1;
		if (o < _busses.size () && last.out_ascending && last.kind != 2) {
			o = std::min (o + n, _busses.size () - 1);
		}
		r->output ()->disconnect ();
		if (o >= _busses.size ()) {
			return;
		}
		std::shared_ptr<IO> in = _busses[o]->input ();
		const uint32_t      to = in->n_ports ().n_audio ();
		uint32_t            i  = 0;
		for (uint32_t k = 0; k < r->output ()->n_ports ().n_total () && to; ++k) {
			std::shared_ptr<Port> p = r->output ()->nth (k);
			if (p->type () == DataType::AUDIO) {
				r->output ()->connect (p, in->nth (i++ % to)->name ());
			}
		}
	}

	void lay ()
	{
		const double h = sheet_height ();
		_buttons.clear ();
		_buttons.push_back ({ "?", 16.5, h - 36, 20, false, [this] () { static_cast<PublicEditor&> (_e).logic_toggle_quick_help (); }, 20, true });
		_buttons.push_back ({ _("Cancel"), 651, h - 36.5, 62, false, [this] () { response (Gtk::RESPONSE_CANCEL); }, 21 });
		_buttons.push_back ({ _("Create"), 721, h - 36.5, 62, true, [this] () { response (Gtk::RESPONSE_OK); }, 21 });

		_fields.clear ();
		_checks.clear ();
		_devices.clear ();
		const double l = 17, r = 413;
		const int    v = last.variant[last.kind];
		int          left = 0, right = 0;
		auto         check = [&] (double x, std::string const& s, bool* on) {
			int& n = x == l ? left : right;
			_checks.push_back ({ x, 348. + 19 * n++, s, on });
		};
		auto library = [&] () {
			if (logic11 ()) {
				check (l, _("Open Library"), &last.library);
			} else {
				check (l, _("Open Browser"), &last.browser);
			}
		};
		const std::string device_in = string_compose (_("Device: %1"), _device_in), device_out = string_compose (_("Device: %1"), _device_out);

		if (last.kind == 3) {
			_fields.push_back ({ Input, l, _("Audio Input:"), input_names ()[last.input] });
			check (l, _("Ascending"), &last.in_ascending);
			check (l, _("Load Default Patch"), &last.patch);
			library ();
			check (r, _("Ascending"), &last.out_ascending);
			check (r, _("Input Monitoring"), &last.monitor);
			check (r, _("Record Enable"), &last.record);
			_devices.push_back (std::make_pair (l + 3, device_in));
		} else if (last.kind == 2) {
			_fields.push_back ({ Style, l, _("Style:"), styles (v)[last.style[v]] });
			if (v) {
				check (l, _("Use Default Chord Progression for New Regions"), &last.usual);
			}
			library ();
			check (l, _("Open Editor"), &last.editor);
		} else {
			if (v == 0) {
				PluginInfoPtr p = last.instrument < 0 ? _usual : _instruments[last.instrument];
				_fields.push_back ({ Instrument, l, _("Instrument:"), p ? p->name : std::string (_("Empty Channel Strip")) });
			} else {
				_fields.push_back ({ Destination, l, _("MIDI Destination:"), last.destination ? port (last.destination - 1) : std::string (_("None")) });
			}
			library ();
			check (l, _("Open Editor"), &last.editor);
			if (v == 0) {
				check (r, _("Multi-timbral"), &last.multi);
				check (r, _("Ascending"), &last.out_ascending);
			}
		}
		if (last.kind > 1 || v == 0) {
			_fields.push_back ({ Output, r, _("Audio Output:"), output_names ()[last.output] });
			_devices.push_back (std::make_pair (r + 3, device_out));
		}
		_device_y = 348 + 19 * std::max (last.kind == 2 ? 0 : right, last.kind == 3 ? left : 0) + 1;
		redraw ();
	}

	std::string port (int i) const
	{
		std::string n = AudioEngine::instance ()->get_pretty_name_by_name (_midi_outs[i]);
		return n.empty () ? _midi_outs[i] : n;
	}

	static std::vector<std::string> styles (int player)
	{
		switch (player) {
			case 0:
				return { "Rock", "Pop", "Electronic", "Hip Hop" };
			case 1:
				return { "Root Notes", "Pump Bass", "Octaves", "Walking" };
			default:
				return { "Simple Pad", "Modulated Pad", "Rhythmic Chords", "Freely", "Broken Chords", "Block Chords", "Arpeggiated" };
		}
	}

	void choose (What what, double x)
	{
		std::vector<std::string> names;
		std::vector<std::pair<int, std::string>> heads;
		int                      now = 0;
		int*                     to  = 0;
		int                      base = 0;
		switch (what) {
			case Input:
				names = input_names ();
				to    = &last.input;
				break;
			case Output:
				names = output_names ();
				to    = &last.output;
				break;
			case Destination:
				names.push_back (_("None"));
				for (size_t i = 0; i < _midi_outs.size (); ++i) {
					names.push_back (port (i));
				}
				to = &last.destination;
				break;
			case Instrument:
				names.push_back (string_compose (_("Default Instrument (%1)"), _usual ? _usual->name : std::string (_("none"))));
				for (auto const& p : _instruments) {
					names.push_back (p ? p->name : std::string (_("Empty Channel Strip")));
				}
				to   = &last.instrument;
				base = -1;
				break;
			case Style: {
				const int v = last.variant[2];
				names       = styles (v);
				to          = &last.style[v];
				if (v == 2) {
					heads = { { 0, _("Synth") }, { 3, _("Piano") } };
				}
				break;
			}
		}
		now = *to - base;
		popup_over (names, now, x, 323.5, 370, heads, [this, to, base] (int i) {
			*to = i + base;
			lay ();
		});
	}
};

} // namespace

void
new_track_dialog (Editor& e)
{
	Session* s = e.session ();
	if (!s || !s->writable () || s->actively_recording ()) {
		return;
	}
	TrackSheet d (e);
	if (d.run () == Gtk::RESPONSE_OK) {
		d.make ();
	}
}

/* ---- a new project ---- */

static ProjectStart start = StartNothing;
static ProjectSetup setup;

void
set_project_setup (ProjectSetup const& p)
{
	setup = p;
}

char const*
key_name (int i)
{
	static char const* const names[] = { "Cmaj", "D♭maj", "Dmaj", "E♭maj", "Emaj", "Fmaj", "F♯maj", "Gmaj", "A♭maj", "Amaj", "B♭maj", "Bmaj",
	                                     "Cmin", "C♯min", "Dmin", "E♭min", "Emin", "Fmin", "F♯min", "Gmin", "G♯min", "Amin", "B♭min", "Bmin" };
	return i >= 0 && i < 24 ? names[i] : 0;
}

void
set_project_start (ProjectStart p)
{
	start = p;
}

static void
begin_project (int tries)
{
	Editor*  e = dynamic_cast<Editor*> (&PublicEditor::instance ());
	Session* s = e ? e->session () : 0;
	if (!s || !ARDOUR_UI::instance ()->main_window ().get_mapped ()) {
		/* it is still loading */
		if (tries > 0) {
			Glib::signal_timeout ().connect_once ([tries] () { begin_project (tries - 1); }, 150);
		}
		return;
	}
	write_my_info ();
	const ProjectStart p = start;
	start                = StartNothing;
	if (setup.use) {
		PublicEditor& pe (*e);
		if (setup.tempo != 120) {
			pe.logic_set_tempo (setup.tempo);
		}
		if (setup.num != 4 || setup.den != 4) {
			pe.logic_set_meter (setup.num, setup.den);
		}
		pe.logic_set_key (setup.key);
		if (e->snap_mode () == Editing::SnapOff) {
			e->set_snap_mode (Editing::SnapMagnetic);
		}
		if (setup.fps >= 0) {
			static int const formats[] = { Timecode::timecode_23976, Timecode::timecode_24, Timecode::timecode_24976, Timecode::timecode_25, Timecode::timecode_2997, Timecode::timecode_2997drop, Timecode::timecode_30, Timecode::timecode_30drop, Timecode::timecode_5994, Timecode::timecode_60 };
			s->config.set_timecode_format ((Timecode::TimecodeFormat) formats[setup.fps]);
		}
		setup.use = false;
	}
	if (p == StartEmpty) {
		new_track_dialog (*e);
	} else if (p == StartLoops) {
		create_tracks (*e, InstrumentTracks, 2);
		create_tracks (*e, AudioTracks, 2);
		if (!e->logic_loops_shown ()) {
			e->logic_toggle_loops ();
		}
	} else if (p == StartQuick) {
		for (auto const& r : create_tracks (*e, InstrumentTracks, 1, 0, _("Drum Kit"), 0xc9a227ff)) {
			add_player_region (*e, r, 0, 1, true);
		}
		create_tracks (*e, PatternTracks, 1, 0, _("Step Sequencer"));
		for (auto const& r : create_tracks (*e, InstrumentTracks, 1, 0, _("Synth Bass"), 0xc9a227ff)) {
			add_player_region (*e, r, 1, 1, true);
		}
		for (auto const& r : create_tracks (*e, AudioTracks, 1)) {
			if (std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (r)) {
				t->rec_enable_control ()->set_value (1, Controllable::NoGroup);
			}
		}
	}
}

bool importing_project = false;

void
project_created ()
{
	if (importing_project) {
		return;
	}
	if (start != StartNothing || setup.use || !UIConfiguration::instance ().get_logic_info_artist ().empty () || !UIConfiguration::instance ().get_logic_info_composer ().empty () || !UIConfiguration::instance ().get_logic_info_album ().empty ()) {
		Glib::signal_timeout ().connect_once ([] () { begin_project (100); }, 150);
	}
}

} // namespace Logic
