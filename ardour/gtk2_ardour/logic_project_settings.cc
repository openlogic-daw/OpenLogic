/*
 * OpenLogic - Project Settings
 *
 * The places and sizes are those of Logic Pro 13 on a screen of 1920 x 1080.
 * What is seen there and does nothing here is shown switched off.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include <glibmm/main.h>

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

/** something of a page, at its place in the window */
struct Thing {
	enum Kind { Head, Line, Label, Note, Check, Radio, List, Number, Field, Push, Slide } kind;
	double                    x, y, w;
	std::string               label;
	std::vector<std::string>  names;
	std::function<double ()>  get;
	std::function<void (double)> set; ///< without it, it is switched off
};
typedef std::vector<Thing> Things;

struct Part {
	std::string name;
	Things      things;
};

struct Page {
	char const*       icon;
	std::string       name;
	double            h; ///< of the window
	std::vector<Part> parts;
};

typedef std::function<double ()>     Get;
typedef std::function<void (double)> Set;

Thing head (double y, char const* s) { return { Thing::Head, 20, y, 0, _(s), {}, 0, 0 }; }
Thing line (double y) { return { Thing::Line, 21, y, 0, "", {}, 0, 0 }; }
/** @p x is where it ends */
Thing label (double x, double y, char const* s) { return { Thing::Label, x, y, 0, _(s), {}, 0, 0 }; }
Thing note (double x, double y, char const* s) { return { Thing::Note, x, y, 0, _(s), {}, 0, 0 }; }
Thing check (double x, double y, char const* s, Get g, Set f) { return { Thing::Check, x, y, 0, _(s), {}, g, f }; }
/** one that does nothing here */
Thing check (double x, double y, char const* s, bool on = false) { return { Thing::Check, x, y, 0, _(s), {}, [on] () { return on; }, 0 }; }
Thing radio (double x, double y, char const* s, Get g, Set f) { return { Thing::Radio, x, y, 0, _(s), {}, g, f }; }
Thing list (double x, double y, double w, std::vector<std::string> const& v, Get g, Set f) { return { Thing::List, x, y, w, "", v, g, f }; }
Thing list (double x, double y, double w, std::string const& s) { return { Thing::List, x, y, w, "", { s }, [] () { return 0; }, 0 }; }
Thing number (double x, double y, double w, std::string const& s) { return { Thing::Number, x, y, w, s, {}, 0, 0 }; }
Thing push (double x, double y, double w, char const* s, Set f) { return { Thing::Push, x, y, w, _(s), {}, 0, f }; }
Thing slide (double x, double y, double w, Get g, Set f) { return { Thing::Slide, x, y, w, "", {}, g, f }; }

const double wide = 1049, edge = 1030, part_y = 128;
const Color  blue = 0x067dffff, dim = 0x5e5e5eff, fg = 0xe6e6e6ff;

const Timecode::TimecodeFormat rates[] = {
	Timecode::timecode_23976, Timecode::timecode_24, Timecode::timecode_24976, Timecode::timecode_25, Timecode::timecode_2997,
	Timecode::timecode_2997drop, Timecode::timecode_30, Timecode::timecode_30drop, Timecode::timecode_5994, Timecode::timecode_60
};

class SettingsWindow : public Sheet
{
public:
	SettingsWindow (Editor& e, ProjectPage page)
		: Sheet (string_compose (_("%1 - Project Settings"), e.session ()->snap_name ()), wide, 353)
		, _title (string_compose (_("%1 - Project Settings"), e.session ()->snap_name ()))
		, _page (page)
		, _part (0)
		, _over (false)
	{
		Session*              s = e.session ();
		SessionConfiguration& c = s->config;

		auto chase = [s] (double on) {
			for (auto const& r : held (s->get_tracks ())) {
				if (std::shared_ptr<MidiTrack> t = std::dynamic_pointer_cast<MidiTrack> (r)) {
					t->set_chase_notes (on);
				}
			}
			if (on) {
				Config->set_midi_chase (true);
			}
			s->set_dirty ();
		};
		auto chased = [s] () {
			for (auto const& r : held (s->get_tracks ())) {
				std::shared_ptr<MidiTrack> t = std::dynamic_pointer_cast<MidiTrack> (r);
				if (t && !t->chase_notes ()) {
					return false;
				}
			}
			return Config->get_midi_chase ();
		};
		const std::vector<std::string> bars = { _("1 Bar"), _("2 Bars"), _("3 Bars"), _("4 Bars"), _("5 Bars"), _("6 Bars") };
		const std::vector<std::string> fps  = { "23.976", "24", "24.975", "25", "29.97", "29.97d", "30", "30d", "59.94", "60" };
		const std::vector<std::string> free = { _("Ask After Recording"), FreeTempo::choices ()[0], FreeTempo::choices ()[1], FreeTempo::choices ()[2], FreeTempo::choices ()[3] };

		_pages = {
			{ "engranaje", _("General"), 353, { { "", {
				label (126, 116, N_("Project Type:")), check (135, 116, N_("Use musical grid"), true),
				note (135, 139, N_("The main ruler displays bars and beats. Tempo information is saved in audio files.")),
				line (160),
				head (180, N_("When opening a project")),
				check (135, 210, N_("Only load plug-ins needed for project playback")),
				check (135, 232, N_("Reset record enable state of Software Instrument tracks")),
				line (254),
				head (274, N_("Automation")),
				check (135, 304, N_("Region automation takes priority over track automation")),
				check (135, 326, N_("Use preset parameter value for regions without region automation (if there is no track automation)")) } } } },
			{ "onda", _("Audio"), 232, { { "", {
				label (292, 116, N_("Sample Rate:")), list (301, 116, 172, string_compose ("%1 kHz", s->nominal_sample_rate () / 1000.)),
				label (292, 148, N_("Bit Depth:")), list (301, 148, 172, { _("32-bit float"), _("24-bit"), _("16-bit") }, [&c] () { return c.get_native_file_data_format (); }, [&c] (double v) { c.set_native_file_data_format ((SampleFormat) v); }),
				check (301, 180, N_("Fade regions"), [&c] () { return c.get_use_region_fades (); }, [&c] (double v) { c.set_use_region_fades (v); }),
				check (301, 202, N_("Fade when playback starts and stops"), [&c] () { return c.get_use_transport_fades (); }, [&c] (double v) { c.set_use_transport_fades (v); }) } } } },
			{ "grabar", _("Recording"), 513, { { "", {
				head (115, N_("General")),
				label (124, 147, N_("When beginning:")),
				radio (130, 147, N_("Count-in"), [&c] () { return c.get_count_in (); }, [&c] (double) { c.set_count_in (!c.get_count_in ()); }),
				list (279, 147, 122, bars, [&c] () { return std::max (1, std::min (6, c.get_count_in_bars ())) - 1; }, [&c] (double v) { c.set_count_in_beats (0); c.set_count_in_bars (v + 1); }),
				radio (130, 179, N_("Pre-roll"), [] () { return 0; }, 0), number (279, 179, 70, "0"), note (357, 179, N_("seconds")),
				check (130, 205, N_("Allow tempo change recording")),
				check (130, 227, N_("Auto-colorize takes")),
				line (249),
				head (269, N_("MIDI")),
				check (130, 299, N_("MIDI data reduction")),
				check (130, 321, N_("Automatically erase duplicates")),
				line (343),
				head (363, N_("Audio Recording Path")),
				label (124, 397, N_("Folder:")), { Thing::Field, 129, 397, edge - 129, _("Project"), {}, 0, 0 },
				push (129, 428, 79, N_("Set…"), 0), push (219, 428, 79, N_("Project"), 0),
				push (edge - 162, 482, 162, N_("Recording Settings…"), [] (double) { settings_dialog (RecordingSettings); }) } } } },
			{ "metronomo", _("Smart Tempo"), 192, { { "", {
				label (292, 116, N_("Project Tempo Mode:")), list (301, 116, 330, { _("Keep Project Tempo"), _("Adapt Project Tempo") }, [] () { return PublicEditor::instance ().logic_tempo_adapts (); }, [] (double v) { PublicEditor::instance ().logic_set_tempo_adapts (v); }),
				label (292, 148, N_("Free Tempo Recording:")), list (301, 148, 330, free, [] () { return FreeTempo::choice () + 1; }, [] (double v) { FreeTempo::set_choice (v - 1); }) } } } },
			{ "din", _("MIDI"), 384, {
				{ _("General"), { note (43, 157, N_("There is nothing to set here yet.")) } },
				{ _("Input Filter"), {
					check (43, 157, N_("Notes")), check (43, 179, N_("Program Change")), check (43, 201, N_("Pitch Bend")), check (43, 223, N_("Control Changes")),
					check (43, 245, N_("Aftertouch")), check (43, 267, N_("Polyphonic Aftertouch")), check (43, 289, N_("System Exclusive")) } },
				{ _("Chase"), {
					check (43, 157, N_("Notes"), chased, chase),
					check (43, 179, N_("Program Change")), check (43, 201, N_("Pitch Bend")), check (43, 223, N_("Control Changes")),
					check (43, 245, N_("Aftertouch")), check (43, 267, N_("Polyphonic Aftertouch")), check (43, 289, N_("System Exclusive")), check (43, 311, N_("Text Meta Events")) } },
				{ _("Clip Length"), { note (43, 157, N_("There is nothing to set here yet.")) } } } },
			{ "corcheas", _("Score"), 160, { { "", { note (21, 116, N_("Its options are in the Score editor.")) } } } },
			{ "pelicula", _("Movie"), 329, { { "", {
				head (115, N_("Position")),
				label (131, 148, N_("Movie:")), number (139, 148, 161, "00:00:00:00.00"), label (363, 148, N_("Region:")), number (371, 148, 161, "00:00:00:00.00"),
				line (175),
				head (196, N_("Region Limits")),
				label (131, 231, N_("Start:")), number (139, 231, 161, "00:00:00:00.00"), label (363, 231, N_("End:")), number (371, 231, 161, "00:00:00:00.00"),
				label (608, 231, N_("Length:")), number (616, 231, 161, "00:00:00:00.00"),
				label (131, 261, N_("Movie Volume:")), slide (139, 261, 553, [] () { return 0; }, 0), push (700, 261, 77, N_("Mute"), 0),
				push (edge - 138, 297, 138, N_("Movie Settings…"), [] (double) { settings_dialog (5); }) } } } },
			{ "sincronia", _("Synchronization"), 437, {
				{ _("General"), {
					label (204, 162, N_("Sync Mode:")), list (212, 162, 172, { _("Internal"), _("External") }, [&c] () { return c.get_external_sync (); }, [&c] (double v) { c.set_external_sync (v); }),
					check (213, 189, N_("Start/stop transmitting and receiving")),
					check (213, 215, N_("Auto-enable “External Sync” and “Tap Tempo”")),
					label (204, 242, N_("Frame Rate:")), list (212, 242, 172, fps, [&c] () {
						for (int i = 0; i < 10; ++i) {
							if (rates[i] == c.get_timecode_format ()) {
								return i;
							}
						}
						return 6;
					}, [&c] (double v) { c.set_timecode_format (rates[(int) v]); }), note (392, 242, N_("fps")),
					check (213, 269, N_("Auto-detect format of MTC")),
					label (204, 296, N_("Validate MTC:")), list (212, 296, 172, _("Always")),
					label (204, 328, N_("Bar Position:")), number (212, 328, 151, "1 1 1     1"), note (370, 328, N_("plays at SMPTE")), number (525, 328, 182, "00:00:00:00.00"),
					check (213, 355, N_("Enable separate SMPTE view offset")),
					label (204, 382, N_("Bar Position:")), number (212, 382, 151, "1 1 1     1"), note (370, 382, N_("displayed as SMPTE")), number (525, 382, 182, "00:00:00:00.00") } },
				{ _("Audio"), { note (43, 157, N_("There is nothing to set here yet.")) } },
				{ _("MIDI"), {
					check (43, 157, N_("Transmit MIDI Clock"), [] () { return Config->get_send_midi_clock (); }, [] (double v) { Config->set_send_midi_clock (v); }),
					check (43, 179, N_("Transmit MTC"), [] () { return Config->get_send_mtc (); }, [] (double v) { Config->set_send_mtc (v); }) } },
				{ "Unitor", { note (43, 157, N_("There is nothing to set here yet.")) } } } },
			{ "metronomo", _("Metronome"), 570, { { "", metronome_things () } } },
			{ "afinador", _("Tuning"), 160, { { "", { note (21, 116, N_("There is nothing to set here yet.")) } } } },
			{ "maletin", _("Assets"), 325, { { "", {
				head (115, N_("Project Package")),
				/* here they always are: that is what makes a project open on another computer */
				check (19, 145, N_("Copy audio files into project"), true),
				check (19, 167, N_("Convert audio file sample rate when importing"), true),
				check (19, 189, N_("Copy Sampler audio data into project")),
				check (19, 211, N_("Copy Alchemy audio data into project")),
				check (19, 233, N_("Copy Ultrabeat audio data into project")),
				check (19, 255, N_("Copy Space Designer impulse responses into project")),
				check (19, 277, N_("Copy movie file into project")),
				check (19, 299, N_("Copy Logic Pro library content into project")) } } } },
		};
		/* the red light; without a name, the body paints it */
		_buttons.push_back ({ "", 6, 6, 20, false, [this] () { response (Gtk::RESPONSE_CANCEL); }, 20 });
		lay ();
	}

	void go_to (ProjectPage p)
	{
		_page = p;
		_part = 0;
		lay ();
	}

private:
	static Things metronome_things ()
	{
		Things t = {
			head (115, N_("Options")),
			check (19, 145, N_("Simple Mode")),
			check (19, 167, N_("Click while recording"), [] () { return Config->get_clicking (); }, [] (double v) { Config->set_clicking (v); }),
			check (39, 189, N_("Only during count-in")),
			check (19, 211, N_("Click while playing"), [] () { return Config->get_clicking () && !Config->get_click_record_only (); }, [] (double v) {
				Config->set_click_record_only (!v);
				if (v) {
					Config->set_clicking (true);
				}
			}),
			check (19, 233, N_("Polyphonic clicks")),
			line (255),
			head (275, N_("Source")),
			check (99, 305, N_("Audio Click"), true), note (328, 305, N_("MIDI Click")),
			note (119, 333, N_("Note")), note (186, 333, N_("Velocity")), note (345, 333, N_("Channel")), note (430, 333, N_("Note")), note (497, 333, N_("Velocity")),
			check (19, 360, N_("Bar"), [] () { return Config->get_use_click_emphasis (); }, [] (double v) { Config->set_use_click_emphasis (v); }),
			check (19, 392, N_("Group")), check (19, 424, N_("Beat"), true), check (19, 456, N_("Division")),
			label (90, 486, N_("Tone:")), slide (99, 486, 152, [] () { return .5; }, 0), label (320, 486, N_("Port:")), list (328, 486, 234, _("Off")),
			label (90, 511, N_("Volume:")), slide (99, 511, 152, [] () {
				const double g = Config->get_click_gain ();
				return g <= 0 ? 0 : std::min (1., std::max (0., (20 * log10 (g) + 30) / 36));
			}, [] (double v) { Config->set_click_gain (v <= 0 ? 0 : pow (10., (36 * v - 30) / 20)); }),
			label (90, 539, N_("Output:")), list (99, 539, 152, "1-2") };
		static char const* const row[][5] = { { "G5", "127", "10", "C#1", "112" }, { "D#5", "119", "10", "C#1", "88" }, { "C5", "112", "10", "C#1", "68" }, { "C2", "60", "10", "C#1", "52" } };
		static double const      at[]     = { 99, 181, 328, 410, 492 };
		for (int r = 0; r < 4; ++r) {
			for (int k = 0; k < 5; ++k) {
				t.push_back (number (at[k], 360 + 32 * r, 70, row[r][k]));
			}
		}
		return t;
	}

	Things const& things () const { return _pages[_page].parts[_part].things; }

	void lay ()
	{
		resize_sheet (wide, _pages[_page].h);
		redraw ();
	}

	/** left and width of the names of the parts */
	std::vector<std::pair<double, double> > parts () const
	{
		std::vector<std::pair<double, double> > v;
		double                                  all = 0;
		for (auto const& p : _pages[_page].parts) {
			v.push_back ({ all, text_width (p.name, 13, 400) + 24 });
			all += v.back ().second;
		}
		for (auto& p : v) {
			p.first += (wide - all) / 2;
		}
		return v;
	}

	double tab_half (Page const& p) const { return std::max (27., text_width (p.name, 11, 400) / 2 + 6); }

	/** the centres of the tabs: one after another, in the middle of the window */
	std::vector<double> tabs () const
	{
		std::vector<double> v;
		double              all = 0;
		for (auto const& p : _pages) {
			v.push_back (all + tab_half (p));
			all += 2 * tab_half (p) + 2;
		}
		for (auto& x : v) {
			x += (wide - all + 2) / 2;
		}
		return v;
	}

	void body (cairo_t* cr, double w, double h)
	{
		fill_rect (cr, 0, 0, w, h, 0x1e1e1eff);
		static Color const lights[] = { 0xff5f57ff, 0x4b4b4bff, 0x4b4b4bff };
		for (int i = 0; i < 3; ++i) {
			set_color (cr, lights[i]);
			cairo_arc (cr, 16 + 23 * i, 16, 7, 0, 2 * M_PI);
			cairo_fill (cr);
		}
		if (_over) {
			set_color (cr, 0x00000099);
			cairo_set_line_width (cr, 1.3);
			cairo_move_to (cr, 13, 13);
			cairo_line_to (cr, 19, 19);
			cairo_move_to (cr, 19, 13);
			cairo_line_to (cr, 13, 19);
			cairo_stroke (cr);
		}
		const double tw = text_width (_title, 13, 600);
		icon (cr, "documento", w / 2 - tw / 2 - 10, 9, 14, 0xb0b0b0ff, 0x1e1e1eff);
		text (cr, _title, w / 2 + 8, 16, 13, 0xb8b8b8ff, Center, 600);

		const std::vector<double> at = tabs ();
		for (size_t i = 0; i < _pages.size (); ++i) {
			Page const&  p  = _pages[i];
			const double x  = at[i];
			const bool   on = (int) i == _page;
			const Color  c  = on ? blue : 0xb4b4b4ff;
			const double m  = tab_half (p);
			if (on) {
				fill_rounded (cr, x - m, 32, 2 * m, 48, 7, 0x3f3f3fff);
				fill_rounded (cr, x - m + 1, 33, 2 * m - 2, 46, 6, 0x262626ff);
			}
			if (i == SmartTempoPage) {
				text (cr, "120", x, 43, 14, c, Center, 500);
				text (cr, "AUTO", x, 55, 9, c, Center, 500);
			} else if (i == RecordingPage) {
				cairo_new_path (cr);
				cairo_arc (cr, x, 47, 8.6, 0, 2 * M_PI);
				set_color (cr, c);
				cairo_set_line_width (cr, 1.6);
				cairo_stroke (cr);
				cairo_arc (cr, x, 47, 3.8, 0, 2 * M_PI);
				cairo_fill (cr);
			} else if (have_icon (p.icon)) {
				icon (cr, p.icon, x - 11, 36, 22, c, on ? 0x262626ff : 0x1e1e1eff);
			}
			text (cr, p.name, x, 68, 11, c, Center, 400);
		}
		fill_rect (cr, 1, 87, w - 2, 1, 0x232323ff);

		if (_pages[_page].parts.size () > 1) {
			fill_rounded (cr, 20, part_y, edge - 20, h - part_y - 20, 5, 0x404040ff);
			fill_rounded (cr, 21, part_y + 1, edge - 22, h - part_y - 22, 4, 0x252525ff);
			const auto l = parts ();
			fill_rounded (cr, l.front ().first, 116, l.back ().first + l.back ().second - l.front ().first, 24, 6, 0x303030ff);
			for (size_t i = 0; i < l.size (); ++i) {
				if ((int) i == _part) {
					fill_rounded (cr, l[i].first, 116, l[i].second, 24, 6, blue);
				} else if (i && (int) i != _part + 1) {
					fill_rect (cr, l[i].first, 121, 1, 14, 0x4a4a4aff);
				}
				text (cr, _pages[_page].parts[i].name, l[i].first + l[i].second / 2, part_y, 13, 0xf2f2f2ff, Center, 400);
			}
		}
		for (auto const& t : things ()) {
			paint_thing (cr, t);
		}
	}

	void paint_thing (cairo_t* cr, Thing const& t)
	{
		const bool   live = (bool) t.set;
		const Color  c    = live ? fg : dim;
		const double v    = t.get ? t.get () : 0;
		switch (t.kind) {
			case Thing::Head:
				text (cr, t.label, t.x, t.y, 13, 0xf0f0f0ff, Left, 600);
				break;
			case Thing::Line:
				fill_rect (cr, t.x, t.y, edge - t.x, 1, 0x343434ff);
				break;
			case Thing::Label:
				text (cr, t.label, t.x, t.y, 13, fg, Right, 400);
				break;
			case Thing::Note:
				text (cr, t.label, t.x, t.y, t.x == 135 ? 11 : 13, fg, Left, 400);
				break;
			case Thing::Check:
				fill_rounded (cr, t.x, t.y - 8, 16, 16, 4, v ? (live ? blue : 0x1d4a7cff) : live ? 0x3a3a3aff : 0x2a2a2aff);
				if (v) {
					cairo_move_to (cr, t.x + 4, t.y + .4);
					cairo_line_to (cr, t.x + 7, t.y + 3.6);
					cairo_line_to (cr, t.x + 12, t.y - 3.6);
					set_color (cr, live ? 0xffffffff : 0xa8a8a8ff);
					cairo_set_line_width (cr, 1.9);
					cairo_stroke (cr);
				}
				text (cr, t.label, t.x + 22, t.y, 13, c, Left, 400);
				break;
			case Thing::Radio:
				fill_rounded (cr, t.x, t.y - 8, 16, 16, 8, v ? blue : live ? 0x3a3a3aff : 0x2a2a2aff);
				if (v) {
					fill_rounded (cr, t.x + 5, t.y - 3, 6, 6, 3, 0xffffffff);
				}
				text (cr, t.label, t.x + 22, t.y, 13, c, Left, 400);
				break;
			case Thing::List: {
				const int i = std::max (0, std::min ((int) t.names.size () - 1, (int) v));
				fill_rounded (cr, t.x, t.y - 12, t.w, 24, 5, live ? 0x303030ff : 0x282828ff);
				text (cr, t.names[i], t.x + 12, t.y, 13, c, Left, 400, t.w - 36);
				icon (cr, "sube_baja", t.x + t.w - 20, t.y - 6, 12, c);
				break;
			}
			case Thing::Number:
				fill_rounded (cr, t.x, t.y - 12, t.w, 24, 5, 0x262626ff);
				text (cr, t.label, t.x + t.w / 2, t.y, 13, c, Center, 400, 0, Tabular);
				for (double s : { -1., 1. }) {
					const double x = t.x + t.w / 2 + s * (t.w / 2 - 10);
					cairo_move_to (cr, x - 4, t.y + 2 * s);
					cairo_line_to (cr, x, t.y - 2 * s);
					cairo_line_to (cr, x + 4, t.y + 2 * s);
					set_color (cr, c);
					cairo_set_line_width (cr, 1.2);
					cairo_stroke (cr);
				}
				break;
			case Thing::Field:
				fill_rounded (cr, t.x, t.y - 13, t.w, 26, 5, 0x282828ff);
				fill_rounded (cr, t.x + 1, t.y - 12, t.w - 2, 24, 4, 0x1e1e1eff);
				text (cr, t.label, t.x + 9, t.y, 13, 0x9a9a9aff, Left, 400);
				break;
			case Thing::Push:
				fill_rounded (cr, t.x, t.y - 12, t.w, 24, 5, live ? 0x303030ff : 0x262626ff);
				text (cr, t.label, t.x + t.w / 2, t.y, 13, c, Center, 400);
				break;
			case Thing::Slide:
				fill_rounded (cr, t.x, t.y - 3, t.w, 6, 3, 0x343434ff);
				if (live) {
					fill_rounded (cr, t.x, t.y - 3, std::max (6., t.w * v), 6, 3, blue);
				}
				fill_rounded (cr, t.x + (t.w - 20) * v, t.y - 8, 20, 16, 8, live ? 0xddddddff : 0x777777ff);
				break;
		}
	}

	void body_motion (double x, double y)
	{
		const bool o = x >= 6 && x < 26 && y >= 6 && y < 26;
		if (o != _over) {
			_over = o;
			redraw ();
		}
		if (_slider >= 0) {
			int              px, py;
			Gdk::ModifierType state;
			area ().get_window ()->get_pointer (px, py, state);
			if (state & Gdk::BUTTON1_MASK) {
				slide_to (x);
			} else {
				_slider = -1;
			}
		}
	}

	void slide_to (double x)
	{
		Thing const& t = things ()[_slider];
		t.set (std::min (1., std::max (0., (x - t.x - 10) / (t.w - 20))));
		redraw ();
	}

	void body_press (double x, double y)
	{
		_slider = -1;
		if (y < 84) {
			const std::vector<double> at = tabs ();
			for (size_t i = 0; i < _pages.size (); ++i) {
				if (fabs (x - at[i]) < tab_half (_pages[i])) {
					go_to ((ProjectPage) i);
					return;
				}
			}
			return;
		}
		if (_pages[_page].parts.size () > 1 && fabs (y - part_y) < 12) {
			const auto l = parts ();
			for (size_t i = 0; i < l.size (); ++i) {
				if (x >= l[i].first && x < l[i].first + l[i].second) {
					_part = i;
					lay ();
				}
			}
			return;
		}
		for (size_t i = 0; i < things ().size (); ++i) {
			const Thing t = things ()[i];
			if (!t.set || fabs (y - t.y) > 12) {
				continue;
			}
			const double r = t.kind == Thing::Check || t.kind == Thing::Radio ? 24 + text_width (t.label, 13, 400) : t.w;
			if (x < t.x || x >= t.x + r) {
				continue;
			}
			if (t.kind == Thing::Check || t.kind == Thing::Radio) {
				t.set (!t.get ());
			} else if (t.kind == Thing::List) {
				popup_over (t.names, t.get (), t.x, t.y, t.w, {}, [t] (int v) { t.set (v); });
			} else if (t.kind == Thing::Slide) {
				_slider = i;
				slide_to (x);
			} else if (t.kind == Thing::Push) {
				/* not from inside of the click: it opens another window */
				Glib::signal_idle ().connect_once ([t] () { t.set (0); });
			}
			redraw ();
			return;
		}
	}

	std::string       _title;
	std::vector<Page> _pages;
	int               _page, _part;
	int               _slider = -1;
	bool              _over;
};

std::unique_ptr<SettingsWindow> window;

} // namespace

/** A window of its own, as in Logic: the project can be used while it is open */
void
project_settings (Editor& e, ProjectPage page)
{
	if (!e.session ()) {
		return;
	}
	if (window && window->is_visible ()) {
		window->go_to (page);
		window->present ();
		return;
	}
	static bool once = false;
	if (!once) {
		once = true;
		/* it holds the settings of the project */
		project_closing ().connect ([] () { window.reset (); });
	}
	window.reset (new SettingsWindow (e, page));
	window->signal_response ().connect ([] (int) { window->hide (); });
	window->signal_delete_event ().connect ([] (GdkEventAny*) {
		window->hide ();
		return true;
	}, false);
	window->open_window ();
}

} // namespace Logic
