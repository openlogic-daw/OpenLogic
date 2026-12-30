/*
 * OpenLogic - Settings: those of the program, for all the projects
 *
 * Only what does something here is offered. No window of Ardour is opened
 * from here: the devices are chosen in the lists of the page Audio and are
 * used at once.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include <glibmm/main.h>

#include "gtkmm2ext/actions.h"
#include "gtkmm2ext/utils.h"

#include "ardour/audio_backend.h"
#include "ardour/audioengine.h"
#include "ardour/rc_configuration.h"
#include "ardour/session.h"
#include "ardour/session_metadata.h"

#include "control_protocol/control_protocol.h"
#include "ardour/control_protocol_manager.h"

#include "editor.h"
#include "engine_dialog.h"
#include "logic_dialogs.h"
#include "logic_menus.h"
#include "logic_update.h"
#include "logic_version.h"
#include "ui_config.h"

#include "pbd/i18n.h"

using namespace ARDOUR;

namespace Logic {

namespace {

struct Row {
	enum Kind { Head, Check, Choice, Text, Info, Action, Slide } kind;
	std::string                             label;
	std::vector<std::string>                names;
	std::function<int ()>                   get;
	std::function<void (int)>               set;
	std::function<std::string ()>           text;
	std::function<void (std::string const&)> write;
	int                                     limit = 0; ///< of a slider, to both sides of 0
};

Row head (char const* n) { return { Row::Head, _(n), {}, 0, 0, 0, 0 }; }
Row check (char const* n, std::function<int ()> g, std::function<void (int)> s) { return { Row::Check, _(n), {}, g, s, 0, 0 }; }
Row choice (char const* n, std::vector<std::string> const& v, std::function<int ()> g, std::function<void (int)> s) { return { Row::Choice, _(n), v, g, s, 0, 0 }; }
Row field (char const* n, std::function<std::string ()> g, std::function<void (std::string const&)> s) { return { Row::Text, _(n), {}, 0, 0, g, s }; }
Row info (char const* n, std::function<std::string ()> g) { return { Row::Info, _(n), {}, 0, 0, g, 0 }; }
Row action (char const* n, std::function<void ()> f) { return { Row::Action, _(n), {}, 0, [f] (int) { f (); }, 0, 0 }; }
Row slide (char const* n, int limit, char const* unit, std::function<int ()> g, std::function<void (int)> s)
{
	Row r   = { Row::Slide, _(n), {}, g, s, [g, unit] () { return string_compose ("%1%2", g (), _(unit)); }, 0 };
	r.limit = limit;
	return r;
}

/** choices that are numbers: the nearest one is shown */
template<typename T>
Row numbers (char const* n, std::vector<T> const& v, char const* unit, std::function<double ()> g, std::function<void (T)> s)
{
	std::vector<std::string> names;
	for (T const& i : v) {
		names.push_back (string_compose ("%1%2", i, _(unit)));
	}
	return choice (n, names, [v, g] () {
		const double now  = g ();
		int          best = 0;
		for (size_t i = 0; i < v.size (); ++i) {
			best = fabs (v[i] - now) < fabs (v[best] - now) ? i : best;
		}
		return best;
	}, [v, s] (int i) { s (v[i]); });
}

struct SubPage {
	std::string      name;
	std::vector<Row> rows;
};
struct Page {
	char const*          icon;
	std::string          name;
	std::vector<SubPage> parts;
};

#define UI(what) [] () { return (int) UIConfiguration::instance ().get_##what (); }, [] (int v) { UIConfiguration::instance ().set_##what (v); }
#define RC(what) [] () { return (int) Config->get_##what (); }, [] (int v) { Config->set_##what (v); }
#define UI_TEXT(what) [] () { return UIConfiguration::instance ().get_##what (); }, [] (std::string const& v) { UIConfiguration::instance ().set_##what (v); }

const double wide = 900, tabs_y = 40, tab_w = 80, tab_h = 56, row_h = 28, field_x = 440, field_w = 230;

class AppSettings : public Sheet
{
public:
	AppSettings (int page)
		: Sheet (_("Settings"), wide, 400)
		, _page (page)
		, _part (0)
	{
		ARDOUR_UI::instance ()->logic_engine ()->logic_reopened.connect (sigc::mem_fun (*this, &AppSettings::again));
		_pages = {
			{ "configurar", _("General"), {
				{ _("Project Handling"), {
					choice (N_("Startup Action:"), { _("Choose a Template"), _("Open Most Recent Project") }, UI (logic_startup)),
					check (N_("Auto Backup"), RC (periodic_safety_backups)),
					numbers<uint32_t> (N_("Auto Backup Every:"), { 30, 60, 120, 300, 600 }, N_(" seconds"), [] () { return Config->get_periodic_safety_backup_interval (); }, [] (uint32_t v) { Config->set_periodic_safety_backup_interval (v); }),
					numbers<uint32_t> (N_("Recent Items:"), { 5, 10, 15, 20, 30, 40, 50 }, "", [] () { return Config->get_max_recent_sessions (); }, [] (uint32_t v) { Config->set_max_recent_sessions (v); }) } },
				{ _("Editing"), {
					numbers<int32_t> (N_("Number of Undo Steps:"), { 5, 10, 20, 30, 50, 100, 200 }, "", [] () { return Config->get_history_depth (); }, [] (int32_t v) {
						Config->set_history_depth (v);
						Config->set_saved_history_depth (v);
					}),
					check (N_("Select Regions on Track Selection"), UI (logic_track_selects_regions)),
					check (N_("Pointer Tool in Tracks: Marquee Tool Click Zones"), UI (logic_marquee_zones)),
					check (N_("Play Notes When They Are Edited"), UI (sound_midi_notes)),
					check (N_("Record Enable Buttons Work During Playback"), [] () { return !Config->get_disable_disarm_during_roll (); }, [] (int v) { Config->set_disable_disarm_during_roll (!v); }),
					choice (N_("Fades:"), { _("Linear"), _("Constant Power"), _("Symmetric"), _("Slow"), _("Fast") }, [] () {
						switch (Config->get_default_fade_shape ()) {
							case FadeLinear: return 0;
							case FadeSymmetric: return 2;
							case FadeSlow: return 3;
							case FadeFast: return 4;
							default: return 1;
						}
					}, [] (int v) {
						static FadeShape const s[] = { FadeLinear, FadeConstantPower, FadeSymmetric, FadeSlow, FadeFast };
						Config->set_default_fade_shape (s[v]);
					}) } },
				{ _("Cycle"), {
					choice (N_("Cycle Seam:"), { _("No Fade"), _("Fade the End"), _("Fade Both Ends"), _("Crossfade") }, [] () { return (int) Config->get_loop_fade_choice (); }, [] (int v) { Config->set_loop_fade_choice ((LoopFadeChoice) v); }),
					check (N_("Turning On Cycle Starts Playback"), RC (roll_will_loop)) } },
				{ _("Catch"), {
					check (N_("Catch When Playback Starts"), UI (logic_catch_play)),
					check (N_("Catch When Moving the Playhead"), UI (logic_catch_move)) } },
				{ _("Notifications"), {
					check (N_("Ask Before Removing the Last Recording"), RC (verify_remove_last_capture)),
					check (N_("Tell When Plug-ins Are Missing"), UI (show_manager_if_plugins_are_missing)) } },
				{ _("Updates"), {
					info (N_("Version:"), [] () { return std::string (OPENLOGIC_VERSION " " OPENLOGIC_STAGE); }),
					check (N_("Check for Updates Automatically"), UI (logic_updates)),
					action (N_("Check Now\u2026"), [this] () { response (Gtk::RESPONSE_OK); Glib::signal_idle ().connect_once ([] () { check_for_updates (); }); }) } } } },
			{ "audio", _("Audio"), {
				{ _("Devices"), audio_rows () },
				{ _("General"), {
					choice (N_("Software Monitoring:"), { _("Off (by the Interface)"), _("On") }, [] () { return Config->get_monitoring_model () == SoftwareMonitoring; }, [] (int v) { Config->set_monitoring_model (v ? SoftwareMonitoring : ExternalMonitoring); }),
					check (N_("Mark Audio Dropouts"), RC (create_xrun_marker)),
					check (N_("Stop Recording When Audio Drops Out"), RC (stop_recording_on_xrun)),
					check (N_("Plug-ins Stop with Playback"), RC (plugins_stop_with_transport)),
					check (N_("Exclusive Solo"), RC (exclusive_solo)),
					check (N_("Search for New Plug-ins at Startup"), RC (discover_plugins_on_start)),
					numbers<double> (N_("Dim of What Is Not in Solo:"), { -96, -40, -30, -20, -12, -6 }, " dB", [] () { const double g = Config->get_solo_mute_gain (); return g <= 0 ? -96. : 20 * log10 (g); }, [] (double v) { Config->set_solo_mute_gain (v <= -96 ? 0 : pow (10., v / 20)); }) } } } },
			{ "grabar", _("Recording"), {
				{ "", {
					choice (N_("Overlapping Audio Recordings:"), { _("Create Take Folder"), _("Replace"), _("Overlap") }, [] () {
						Session* s = ARDOUR_UI::instance ()->the_session ();
						return s ? (int) s->config.get_record_mode () : 0;
					}, [] (int v) {
						if (Session* s = ARDOUR_UI::instance ()->the_session ()) {
							s->config.set_record_mode ((RecordMode) v);
						}
					}),
					numbers<float> (N_("Pre-roll:"), { 0.f, 1.f, 2.f, 4.f, 8.f }, N_(" seconds"), [] () { return fabs (Config->get_preroll_seconds ()); }, [] (float v) { Config->set_preroll_seconds (v); }),
					check (N_("Keep Tracks Record Enabled After Recording"), RC (latched_record_enable)),
					check (N_("Show Waveforms While Recording"), UI (show_waveforms_while_recording)) } } } },
			{ "midi", _("MIDI"), {
				{ _("General"), {
					check (N_("Selected Track Receives the MIDI Input"), RC (midi_input_follows_selection)),
					check (N_("Chase Notes"), RC (midi_chase)),
					check (N_("Stop Notes When the Cycle Starts Again"), RC (midi_panic_when_looping)),
					check (N_("First Bank Is 0"), RC (first_midi_bank_is_zero)) } },
				{ _("Inputs"), midi_rows () },
				{ _("Sync"), {
					check (N_("Transmit MIDI Time Code (MTC)"), RC (send_mtc)),
					check (N_("Transmit MIDI Clock"), RC (send_midi_clock)),
					check (N_("Transmit MIDI Machine Control (MMC)"), RC (send_mmc)),
					check (N_("Listen to MIDI Machine Control (MMC) Input"), RC (mmc_control)),
					check (N_("Project Takes the Frame Rate of the Input"), RC (timecode_sync_frame_rate)) } } } },
			{ "notas", _("Score"), { { "", { info (N_("Score:"), [] () { return std::string (_("Its options are in the Score editor")); }) } } } },
			{ "cuadros", _("Movie"), {
				{ "", {
					check (N_("Show the Frame While Dragging Regions"), UI (preview_video_frame_on_drag)) } } } },
			{ "automatizacion", _("Automation"), {
				{ "", {
					choice (N_("Move Track Automation with Regions:"), { _("Never"), _("Always") }, RC (automation_follows_regions)),
					check (N_("Add Automation Points with a Click"), UI (new_automation_points_on_lane)),
					numbers<double> (N_("Reduce Points After Writing:"), { 0., 5., 20., 50., 100. }, "", [] () { return Config->get_automation_thinning_factor (); }, [] (double v) { Config->set_automation_thinning_factor (v); }),
					numbers<float> (N_("Write a Point Every:"), { 10.f, 20.f, 30.f, 60.f, 100.f }, " ms", [] () { return Config->get_automation_interval_msecs (); }, [] (float v) { Config->set_automation_interval_msecs (v); }) } } } },
			{ "faders", _("Control Surfaces"), {
				{ "", surface_rows () } } },
			{ "rejilla", _("View"), {
				{ _("General"), {
					choice (N_("Appearance:"), { "Logic Pro 13", "Logic Pro 11" }, [] () { return UIConfiguration::instance ().get_logic_look (); }, [] (int v) {
						UIConfiguration::instance ().set_logic_look (v);
						UIConfiguration::instance ().ColorsChanged ();
						if (GtkWidget* w = GTK_WIDGET (ARDOUR_UI::instance ()->main_window ().gobj ())) {
							gtk_widget_queue_draw (w);
						}
					}),
					check (N_("Show Help Tags"), [] () { return (int) UIConfiguration::instance ().get_use_tooltips (); }, [] (int v) {
						UIConfiguration::instance ().set_use_tooltips (v);
						Gtkmm2ext::enable_tooltips ();
						if (!v) {
							Gtkmm2ext::disable_tooltips ();
						}
					}),
					check (N_("Show Animations"), UI (logic_animations)),
					choice (N_("Display Middle C as:"), { _("C3 (Yamaha)"), _("C4 (Roland)") }, UI (logic_middle_c)) } },
				{ _("Tracks"), {
					check (N_("Regions Have the Color of Their Track"), UI (color_regions_using_track_color)),
					choice (N_("Waveforms:"), { _("Whole"), _("Rectified") }, [] () { return UIConfiguration::instance ().get_waveform_shape () == Rectified; }, [] (int v) { UIConfiguration::instance ().set_waveform_shape (v ? Rectified : Traditional); }),
					check (N_("Show Region Names"), UI (show_region_name)),
					check (N_("Different Color for Each New Track"), UI (use_palette_for_new_track)) } },
				{ _("Mixer"), {
					check (N_("Open Plug-in Window on Insertion"), UI (open_gui_after_adding_plugin)),
					check (N_("Show Recent Plug-ins in the Menu"), UI (logic_recent_plugins)),
					check (N_("Only One Plug-in Window"), UI (one_plugin_window_only)),
					numbers<float> (N_("Peak Hold Time:"), { 0.f, .5f, .8f, 1.5f, 3.f, 5.f }, N_(" seconds"), [] () { return UIConfiguration::instance ().get_logic_meter_hold (); }, [] (float v) { UIConfiguration::instance ().set_logic_meter_hold (v); }),
					numbers<float> (N_("Meter Return Time:"), { 5.f, 8.6f, 11.8f, 20.f, 40.f }, " dB/s", [] () { return UIConfiguration::instance ().get_logic_meter_fall (); }, [] (float v) { UIConfiguration::instance ().set_logic_meter_fall (v); }) } } } },
			{ "voz", _("My Info"), {
				{ "", {
					field (N_("Artist Name:"), UI_TEXT (logic_info_artist)),
					field (N_("Composer Name:"), UI_TEXT (logic_info_composer)),
					field (N_("Album Name:"), UI_TEXT (logic_info_album)),
					info ("", [] () { return std::string (_("New projects get this information")); }) } } } },
			{ "ajustes", _("Advanced"), {
				{ "", {
					action (N_("Plug-in Manager\u2026"), [this] () { response (Gtk::RESPONSE_OK); Glib::signal_idle ().connect_once ([] () { plugin_manager (); }); }),
					action (N_("Key Commands\u2026"), [this] () { response (Gtk::RESPONSE_OK); Glib::signal_idle ().connect_once ([] () { key_commands (); }); }) } } } },
		};
		lay ();
	}

private:
	/** what there is in one of the lists of devices, and what is chosen */
	Row device (char const* label, EngineControl::LogicItem what)
	{
		EngineControl*                 e     = ARDOUR_UI::instance ()->logic_engine ();
		const std::vector<std::string> names = e->logic_names (what);
		std::vector<std::string>       shown = names;
		if (what == EngineControl::LogicBuffer) {
			for (auto& n : shown) {
				n = string_compose (_("%1 Samples"), atoi (n.c_str ()));
			}
		}
		if (names.empty ()) {
			return info (label, [] () { return std::string (_("None")); });
		}
		return choice (label, shown, [e, what, names] () {
			return (int) (std::find (names.begin (), names.end (), e->logic_now (what)) - names.begin ()) % (int) names.size ();
		}, [this, e, what, names] (int i) {
			if (!e->logic_set (what, names[i])) {
				notice (string_compose (_("%1 could not be opened"), names[i]));
			}
			again ();
		});
	}

	std::vector<Row> audio_rows ()
	{
		auto             backend = [] () { return AudioEngine::instance ()->current_backend (); };
		EngineControl*   e       = ARDOUR_UI::instance ()->logic_engine ();
		std::vector<Row> v;
		v.push_back (device (N_("Audio Driver:"), EngineControl::LogicDriver));
		if (e->logic_two_devices ()) {
			v.push_back (device (N_("Output Device:"), EngineControl::LogicOutput));
			v.push_back (device (N_("Input Device:"), EngineControl::LogicInput));
		} else {
			v.push_back (device (N_("Device:"), EngineControl::LogicDevice));
		}
		v.push_back (device (N_("I/O Buffer Size:"), EngineControl::LogicBuffer));
		v.push_back (info (N_("Resulting Latency:"), [backend] () {
			auto b     = backend ();
			char t[96] = "";
			if (b && b->sample_rate () > 0) {
				const double ms  = 1000. / b->sample_rate ();
				const double out = b->stream_latency (true) * ms, in = b->stream_latency (false) * ms;
				if (out > 0) {
					snprintf (t, sizeof (t), _("%.1f ms Roundtrip (%.1f ms Output)"), in + out, out);
				} else {
					snprintf (t, sizeof (t), "%.1f ms", b->buffer_size () * ms);
				}
			}
			return AudioEngine::instance ()->running () ? std::string (t) : std::string (_("The audio device is not working"));
		}));
		v.push_back (choice (N_("Process Buffer Range:"), { _("Small"), _("Medium"), _("Large") }, [] () { return std::min (2, (int) Config->get_buffering_preset ()); }, [] (int v) { Config->set_buffering_preset ((BufferingPreset) v); }));
		v.push_back (slide (N_("Recording Delay:"), 5000, N_(" Samples"), RC (recording_delay)));
		auto b = backend ();
		if (b && !b->control_app_name ().empty ()) {
			v.push_back (action (N_("Device Control Panel\u2026"), [backend] () { backend ()->launch_control_app (); }));
		}
		v.push_back (action (N_("Look for New Devices"), [this, e] () {
			e->logic_look_for_devices ();
			again ();
		}));
		return v;
	}

	std::vector<Row> midi_rows ()
	{
		EngineControl*   e = ARDOUR_UI::instance ()->logic_engine ();
		std::vector<Row> v;
		for (auto const& d : e->logic_midi_devices ()) {
			const std::string name = d.first;
			Row               r    = check ("", [e, name] () {
				for (auto const& i : e->logic_midi_devices ()) {
					if (i.first == name) {
						return (int) i.second;
					}
				}
				return 0;
			}, [e, name] (int yn) { e->logic_enable_midi_device (name, yn); });
			r.label = name;
			v.push_back (r);
		}
		if (v.empty ()) {
			v.push_back (info (N_("MIDI Devices:"), [] () { return std::string (_("None is connected")); }));
		}
		return v;
	}

	/** those in use, and a list to add another one */
	std::vector<Row> surface_rows ()
	{
		std::vector<Row> v = {
			check (N_("Turn On New Control Surfaces"), RC (auto_enable_surfaces)),
			check (N_("Send Changes to MIDI Controllers"), RC (midi_feedback)),
		};
		std::vector<std::string>                                     names (1, _("Choose\u2026"));
		std::vector<std::pair<ControlProtocolInfo*, std::string> > which (1);
		for (ControlProtocolInfo* i : ControlProtocolManager::instance ().control_protocol_infos ()) {
			if (!i->descriptor || !i->descriptor->enumerate) {
				continue;
			}
			for (auto const& maker : i->descriptor->enumerate ()) {
				std::vector<std::string> l = maker.second;
				if (l.empty ()) {
					l.push_back ("");
				}
				for (auto const& d : l) {
					const std::string config = d.empty () ? maker.first : d;
					const std::string name   = d.empty () || d.find (maker.first) == 0 ? config : maker.first + " " + d;
					if (i->protocol && (d.empty () || d == i->config)) {
						Row r   = check ("", [i] () { return i->protocol != 0; }, [this, i] (int) {
							ControlProtocolManager::instance ().deactivate (*i);
							again ();
						});
						r.label = name;
						v.push_back (r);
					} else {
						names.push_back (name);
						which.push_back (std::make_pair (i, config));
					}
				}
			}
		}
		v.push_back (choice (N_("Add Control Surface:"), names, [] () { return 0; }, [this, which, names] (int n) {
			if (n > 0) {
				ControlProtocolManager& m = ControlProtocolManager::instance ();
				if (which[n].first->protocol) {
					m.deactivate (*which[n].first);
				}
				if (m.activate (*which[n].first, which[n].second)) {
					notice (string_compose (_("%1 could not be opened"), names[n]));
				}
				again ();
			}
		}));
		return v;
	}

	/** other devices, other lists. Not while one of the rows is still being used */
	void again ()
	{
		Glib::signal_idle ().connect_once (sigc::mem_fun (*this, &AppSettings::fill_devices));
	}

	void fill_devices ()
	{
		_pages[AudioSettings].parts[0].rows = audio_rows ();
		_pages[MidiSettings].parts[1].rows  = midi_rows ();
		_pages[7].parts[0].rows             = surface_rows ();
		lay ();
	}

	std::vector<Row> const& rows () const { return _pages[_page].parts[_part].rows; }
	double tabs_x () const { return (wide - _pages.size () * tab_w) / 2; }
	double rows_y () const { return tabs_y + tab_h + (_pages[_page].parts.size () > 1 ? 58 : 26); }

	/** the height is that of what there is */
	void lay ()
	{
		_part          = std::min (_part, (int) _pages[_page].parts.size () - 1);
		const double h = rows_y () + rows ().size () * row_h + 64, w = text_width (_("Done"), 13) + 34;
		resize_sheet (wide, h);
		_buttons.clear ();
		_buttons.push_back ({ _("Done"), wide - 22 - w, h - 42, w, true, [this] () { response (Gtk::RESPONSE_OK); } });
		redraw ();
	}

	std::vector<std::pair<double, double> > pills () const
	{
		std::vector<std::pair<double, double> > v;
		double                                  all = 0;
		for (auto const& p : _pages[_page].parts) {
			v.push_back ({ all, text_width (p.name, 12.5) + 26 });
			all += v.back ().second;
		}
		for (auto& p : v) {
			p.first += (wide - all) / 2;
		}
		return v;
	}

	void body (cairo_t* cr, double w, double)
	{
		const double x0 = tabs_x ();
		for (size_t i = 0; i < _pages.size (); ++i) {
			const double x  = x0 + i * tab_w;
			const bool   on = (int) i == _page;
			const Color  fg = on ? 0x5b8dffff : 0xbbbbbbff;
			if (on) {
				fill_rounded (cr, x + 3, tabs_y, tab_w - 6, tab_h, 7, 0x303030ff);
			}
			if (have_icon (_pages[i].icon)) {
				icon (cr, _pages[i].icon, x + tab_w / 2 - 11, tabs_y + 8, 22, fg);
			}
			text (cr, _pages[i].name, x + tab_w / 2, tabs_y + 44, 10.5, fg, Center, 300, tab_w - 6);
		}
		fill_rect (cr, 0, tabs_y + tab_h + 8, w, 1, 0x333333ff);

		if (_pages[_page].parts.size () > 1) {
			const auto   l = pills ();
			const double y = tabs_y + tab_h + 20;
			fill_rounded (cr, l.front ().first - 2, y - 2, l.back ().first + l.back ().second - l.front ().first + 4, 26, 13, 0x303030ff);
			for (size_t i = 0; i < l.size (); ++i) {
				if ((int) i == _part) {
					fill_rounded (cr, l[i].first, y, l[i].second, 22, 11, 0x5a5a5aff);
				}
				text (cr, _pages[_page].parts[i].name, l[i].first + l[i].second / 2, y + 11, 12.5, 0xffffffff, Center);
			}
		}

		for (size_t i = 0; i < rows ().size (); ++i) {
			Row const&   r  = rows ()[i];
			const double yc = rows_y () + i * row_h + 12;
			switch (r.kind) {
				case Row::Head:
					text (cr, r.label, field_x - 12, yc, 13, 0xffffffff, Right, 600);
					break;
				case Row::Check:
					check_box (cr, field_x, yc - 8, r.get ());
					text (cr, r.label, field_x + 24, yc, 13, 0xddddddff);
					break;
				case Row::Info:
					text (cr, r.label, field_x - 12, yc, 13, 0xddddddff, Right);
					text (cr, r.text (), field_x, yc, 13, 0x999999ff, Left, 300, wide - field_x - 20);
					break;
				case Row::Action: {
					const double bw = text_width (r.label, 13) + 28;
					fill_rounded (cr, field_x, yc - 12, bw, 24, 5, 0x4a4a4aff);
					text (cr, r.label, field_x + bw / 2, yc, 13, 0xffffffff, Center);
					break;
				}
				case Row::Slide: {
					const double at = (r.get () + r.limit) / (2. * r.limit);
					text (cr, r.label, field_x - 12, yc, 13, 0xddddddff, Right);
					fill_rounded (cr, field_x, yc - 2, field_w, 4, 2, 0x4a4a4aff);
					fill_rounded (cr, field_x + at * (field_w - 16), yc - 8, 16, 16, 8, 0xd8d8d8ff);
					text (cr, r.text (), field_x + field_w + 12, yc, 13, 0xffffffff);
					break;
				}
				default:
					text (cr, r.label, field_x - 12, yc, 13, 0xddddddff, Right);
					fill_rounded (cr, field_x, yc - 12, field_w, 24, 5, r.kind == Row::Text ? 0x161616ff : 0x333333ff);
					if (r.kind == Row::Text) {
						text (cr, r.text (), field_x + 8, yc, 13, 0xffffffff, Left, 300, field_w - 16);
					} else {
						const int v = std::max (0, std::min ((int) r.names.size () - 1, r.get ()));
						text (cr, r.names[v], field_x + 8, yc, 13, 0xffffffff, Left, 300, field_w - 30);
						icon (cr, "sube_baja", field_x + field_w - 20, yc - 6, 12, 0xbbbbbbff);
					}
					break;
			}
		}
	}

	void body_press (double x, double y)
	{
		const int tab = floor ((x - tabs_x ()) / tab_w);
		if (y >= tabs_y && y < tabs_y + tab_h) {
			if (tab >= 0 && tab < (int) _pages.size ()) {
				_page = tab;
				_part = 0;
				lay ();
			}
			return;
		}
		if (_pages[_page].parts.size () > 1 && fabs (y - (tabs_y + tab_h + 31)) < 13) {
			const auto l = pills ();
			for (size_t i = 0; i < l.size (); ++i) {
				if (x >= l[i].first && x < l[i].first + l[i].second) {
					_part = i;
					lay ();
					return;
				}
			}
			return;
		}
		const int n = floor ((y - rows_y ()) / row_h);
		if (n < 0 || n >= (int) rows ().size () || x < field_x) {
			return;
		}
		Row const& r = rows ()[n];
		if (r.kind == Row::Slide && x < field_x + field_w) {
			_slide = n;
			slide_to (x);
		} else if (r.kind == Row::Slide) {
			/* the number: it can be written */
			ask (*this, r.label, PBD::to_string (r.get ()), [this, r] (std::string const& s) {
				int v;
				if (PBD::string_to_int32 (s, v)) {
					r.set (std::max (-r.limit, std::min (r.limit, v)));
				}
				redraw ();
			});
		} else if (r.kind == Row::Check && x < field_x + 30 + text_width (r.label, 13)) {
			r.set (!r.get ());
			redraw ();
		} else if (r.kind == Row::Action && x < field_x + text_width (r.label, 13) + 28) {
			r.set (0);
		} else if (r.kind == Row::Choice && x < field_x + field_w) {
			popup (r.names, r.get (), field_x, rows_y () + n * row_h + 24, [this, r] (int i) {
				r.set (i);
				redraw ();
			});
		} else if (r.kind == Row::Text && x < field_x + field_w) {
			ask (*this, r.label, r.text (), [this, r] (std::string const& s) {
				r.write (s);
				redraw ();
			});
		}
	}

	void body_motion (double x, double)
	{
		if (_slide < 0) {
			return;
		}
		int             px, py;
		GdkModifierType m = GdkModifierType (0);
		if (GdkWindow* w = gtk_widget_get_window (GTK_WIDGET (area ().gobj ()))) {
			gdk_window_get_pointer (w, &px, &py, &m);
		}
		if (!(m & GDK_BUTTON1_MASK) || _slide >= (int) rows ().size () || rows ()[_slide].kind != Row::Slide) {
			_slide = -1;
		} else if (x >= 0) {
			slide_to (x);
		}
	}

	void slide_to (double x)
	{
		Row const&   r  = rows ()[_slide];
		const double at = std::max (0., std::min (1., (x - field_x - 8) / (field_w - 16)));
		r.set ((int) lrint ((at * 2 - 1) * r.limit));
		redraw ();
	}

	int               _slide = -1; ///< the row that is being dragged
	std::vector<Page> _pages;
	int               _page, _part;
};

} // namespace

char const* const settings_pages[] = {
	N_("General…"), N_("Audio…"), N_("Recording…"), N_("MIDI…"), N_("Score…"), N_("Movie…"), N_("Automation…"), N_("Control Surfaces…"), N_("View…"), N_("My Info…"), N_("Advanced…"), 0
};

void
settings_dialog (int page)
{
	AppSettings (page).run ();
	UIConfiguration::instance ().save_state ();
	Config->save_state ();
}

/** what My Info says, in a project that begins */
void
write_my_info ()
{
	UIConfiguration& c (UIConfiguration::instance ());
	SessionMetadata* d = SessionMetadata::Metadata ();
	if (!c.get_logic_info_artist ().empty () && d->artist ().empty ()) {
		d->set_artist (c.get_logic_info_artist ());
	}
	if (!c.get_logic_info_composer ().empty () && d->composer ().empty ()) {
		d->set_composer (c.get_logic_info_composer ());
	}
	if (!c.get_logic_info_album ().empty () && d->album ().empty ()) {
		d->set_album (c.get_logic_info_album ());
	}
}

} // namespace Logic
