/*
 * OpenLogic - Project Settings
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include "ardour/midi_track.h"
#include "ardour/rc_configuration.h"
#include "ardour/session.h"

#include "editor.h"
#include "logic_dialogs.h"
#include "logic_free_tempo.h"
#include "logic_menus.h"

#include "pbd/i18n.h"

using namespace ARDOUR;

namespace Logic {

namespace {

/** a check box, or a menu when it has names */
struct Setting {
	std::string              label;
	std::vector<std::string> names;
	std::function<int ()>    get;
	std::function<void (int)> set;
};

struct Page {
	char const*          icon;
	std::string          name;
	std::vector<Setting> settings;
};

const double wide = 720, tabs_y = 40, tab_w = 92, tab_h = 56, rows_y = tabs_y + tab_h + 24, row_h = 32, field_x = 290, field_w = 200;

const Timecode::TimecodeFormat rates[] = {
	Timecode::timecode_23976, Timecode::timecode_24, Timecode::timecode_24976, Timecode::timecode_25, Timecode::timecode_2997,
	Timecode::timecode_2997drop, Timecode::timecode_30, Timecode::timecode_30drop, Timecode::timecode_5994, Timecode::timecode_60
};

class SettingsSheet : public Sheet
{
public:
	SettingsSheet (Editor& e, ProjectPage page)
		: Sheet (string_compose (_("%1 - Project Settings"), e.session ()->snap_name ()), wide, rows_y + 5 * row_h + 60)
		, _page (page)
	{
		Session*              s = e.session ();
		SessionConfiguration& c = s->config;
		const double          w = text_width (_("Done"), 13) + 34;
		_buttons.push_back ({ _("Done"), wide - 22 - w, sheet_height () - 44, w, true, [this] () { response (Gtk::RESPONSE_OK); } });

		auto chase = [s] (bool on) {
			for (auto const& r : held (s->get_tracks ())) {
				if (std::shared_ptr<MidiTrack> t = std::dynamic_pointer_cast<MidiTrack> (r)) {
					t->set_chase_notes (on);
				}
			}
			s->set_dirty ();
		};
		_pages = {
			{ "configurar", _("General"), {
				{ _("Region automation follows regions"), {}, [] () { return Config->get_automation_follows_regions (); }, [] (int v) { Config->set_automation_follows_regions (v); } },
				{ _("Fade regions"), {}, [&c] () { return c.get_use_region_fades (); }, [&c] (int v) { c.set_use_region_fades (v); } } } },
			{ "audio", _("Audio"), {
				{ _("Bit Depth"), { "32-bit float", "24-bit", "16-bit" }, [&c] () { return (int) c.get_native_file_data_format (); }, [&c] (int v) { c.set_native_file_data_format ((SampleFormat) v); } },
				{ _("Fade when playback starts and stops"), {}, [&c] () { return c.get_use_transport_fades (); }, [&c] (int v) { c.set_use_transport_fades (v); } } } },
			{ "grabar", _("Recording"), {
				{ _("Count-in"), {}, [&c] () { return c.get_count_in (); }, [&c] (int v) { c.set_count_in (v); } },
				{ _("Auto Input Monitoring"), {}, [&c] () { return c.get_auto_input (); }, [&c] (int v) { c.set_auto_input (v); } },
				{ _("Replace"), {}, [&c] () { return c.get_record_mode () == RecNonLayered; }, [&c] (int v) { c.set_record_mode (v ? RecNonLayered : RecLayered); } } } },
			{ "metronomo", _("Smart Tempo"), {
				{ _("Project Tempo Mode"), { _("Keep Project Tempo"), _("Adapt Project Tempo") }, [] () { return PublicEditor::instance ().logic_tempo_adapts (); }, [] (int v) { PublicEditor::instance ().logic_set_tempo_adapts (v); } },
				{ _("Free Tempo Recording"), { _("Ask After Recording"), FreeTempo::choices ()[0], FreeTempo::choices ()[1], FreeTempo::choices ()[2], FreeTempo::choices ()[3] }, [] () { return FreeTempo::choice () + 1; }, [] (int v) { FreeTempo::set_choice (v - 1); } } } },
			{ "notas", _("MIDI"), {
				{ _("Chase Notes"), {}, [s] () {
					for (auto const& r : held (s->get_tracks ())) {
						std::shared_ptr<MidiTrack> t = std::dynamic_pointer_cast<MidiTrack> (r);
						if (t && !t->chase_notes ()) {
							return 0;
						}
					}
					return (int) Config->get_midi_chase ();
				}, [chase] (int v) {
					if (v) {
						Config->set_midi_chase (true);
					}
					chase (v);
				} } } },
			{ "metronomo", _("Metronome"), {
				{ _("Click"), {}, [] () { return Config->get_clicking (); }, [] (int v) { Config->set_clicking (v); } },
				{ _("Only while recording"), {}, [] () { return Config->get_click_record_only (); }, [] (int v) { Config->set_click_record_only (v); } },
				{ _("Accent the first beat of the bar"), {}, [] () { return Config->get_use_click_emphasis (); }, [] (int v) { Config->set_use_click_emphasis (v); } },
				{ _("Volume"), { "+6 dB", "0 dB", "\u22126 dB", "\u221212 dB", "\u221218 dB", "\u221224 dB" }, [] () {
					const double g = Config->get_click_gain ();
					return g <= 0 ? 5 : (int) std::min (5., std::max (0., rint (1 - 20 * log10 (g) / 6)));
				}, [] (int v) { Config->set_click_gain (pow (10., (6 - 6 * v) / 20.)); } } } },
			{ "enlace", _("Sync"), {
				{ _("Frame Rate"), { "23.976 fps", "24 fps", "24.975 fps", "25 fps", "29.97 fps", "29.97 drop fps", "30 fps", "30 drop fps", "59.94 fps", "60 fps" }, [&c] () {
					for (int i = 0; i < 10; ++i) {
						if (rates[i] == c.get_timecode_format ()) {
							return i;
						}
					}
					return 6;
				}, [&c] (int v) { c.set_timecode_format (rates[v]); } },
				{ _("Sync Mode"), { _("Internal"), _("External") }, [&c] () { return (int) c.get_external_sync (); }, [&c] (int v) { c.set_external_sync (v); } },
				{ _("Transmit MTC"), {}, [] () { return Config->get_send_mtc (); }, [] (int v) { Config->set_send_mtc (v); } },
				{ _("Transmit MIDI Clock"), {}, [] () { return Config->get_send_midi_clock (); }, [] (int v) { Config->set_send_midi_clock (v); } } } },
		};
	}

private:
	void body (cairo_t* cr, double w, double)
	{
		const double x0 = tabs_x ();
		for (size_t i = 0; i < _pages.size (); ++i) {
			const double x  = x0 + i * tab_w;
			const Color  fg = (int) i == _page ? 0x5b8dffff : 0xbbbbbbff;
			if ((int) i == _page) {
				fill_rounded (cr, x + 4, tabs_y, tab_w - 8, tab_h, 7, 0x303030ff);
			}
			if (have_icon (_pages[i].icon)) {
				icon (cr, _pages[i].icon, x + tab_w / 2 - 11, tabs_y + 8, 22, fg);
			}
			text (cr, _pages[i].name, x + tab_w / 2, tabs_y + 44, 11.5, fg, Center);
		}
		fill_rect (cr, 0, tabs_y + tab_h + 8, w, 1, 0x333333ff);

		std::vector<Setting> const& l = _pages[_page].settings;
		for (size_t i = 0; i < l.size (); ++i) {
			const double yc = rows_y + i * row_h + 12;
			const int    v  = l[i].get ();
			text (cr, l[i].label, field_x - 12, yc, 13, 0xddddddff, Right);
			if (l[i].names.empty ()) {
				check_box (cr, field_x, yc - 8, v);
			} else {
				fill_rounded (cr, field_x, yc - 12, field_w, 24, 5, 0x333333ff);
				text (cr, l[i].names[v], field_x + 8, yc, 13, 0xffffffff, Left, 300, field_w - 30);
				icon (cr, "sube_baja", field_x + field_w - 20, yc - 6, 12, 0xbbbbbbff);
			}
		}
	}

	void body_press (double x, double y)
	{
		const int tab = floor ((x - tabs_x ()) / tab_w);
		if (y >= tabs_y && y < tabs_y + tab_h && tab >= 0 && tab < (int) _pages.size ()) {
			_page = tab;
			redraw ();
			return;
		}
		std::vector<Setting> const& l   = _pages[_page].settings;
		const int                   row = floor ((y - rows_y) / row_h);
		if (row < 0 || row >= (int) l.size () || x < field_x || x >= field_x + field_w) {
			return;
		}
		Setting const& s = l[row];
		if (s.names.empty ()) {
			s.set (!s.get ());
			redraw ();
		} else {
			popup (s.names, s.get (), field_x, rows_y + row * row_h + 24, s.set);
		}
	}

	double tabs_x () const { return (wide - _pages.size () * tab_w) / 2; }

	std::vector<Page> _pages;
	int               _page;
};

} // namespace

void
project_settings (Editor& e, ProjectPage page)
{
	if (e.session ()) {
		SettingsSheet (e, page).run ();
	}
}

} // namespace Logic
