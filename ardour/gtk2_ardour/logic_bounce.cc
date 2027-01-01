/*
 * OpenLogic - Bounce
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstring>

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define ENABLE_SNDFILE_WINDOWS_PROTOTYPES 1
#include <sndfile.h>

#include <glib/gstdio.h>
#include <glibmm/main.h>
#include <glibmm/miscutils.h>
#include <ytkmm/stock.h>

#include "ardour/audio_track.h"
#include "ardour/export_filename.h"
#include "ardour/broadcast_info.h"
#include "ardour/audioregion.h"
#include "ardour/export_channel.h"
#include "ardour/export_channel_configuration.h"
#include "ardour/export_format_manager.h"
#include "ardour/export_handler.h"
#include "ardour/export_timespan.h"
#include "ardour/filename_extensions.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/midi_track.h"
#include "ardour/playlist.h"
#include "ardour/utils.h"
#include "ardour/export_format_specification.h"
#include "ardour/export_formats.h"
#include "ardour/export_profile_manager.h"
#include "ardour/export_status.h"
#include "ardour/location.h"
#include "ardour/profile.h"
#include "ardour/session.h"
#include "ardour/session_directory.h"
#include "ardour/simple_export.h"
#include "ardour/varispeed.h"

#include "editor.h"
#include "gui_thread.h"
#include "logic_dialogs.h"
#include "logic_forms.h"
#include "logic_editors.h"
#include "logic_widgets.h"
#include "logic_menus.h"
#include "logic_movie_reader.h"
#include "logic_panels.h"
#include "logic_remote.h"
#include "region_view.h"
#include "route_time_axis.h"
#include "selection.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

namespace {

struct BounceSettings {
	int  destination, mode, normalize, type, depth, rate, dither;
	bool tail, add;
	bool wanted[4]; ///< Uncompressed, MP3, FLAC and M4A: several at once, as in Logic. FLAC is only in Export
	bool tempo = true; ///< it is written in the WAVE file
	int  split = 0;    ///< a file for each side
	int  mp3 = 5, m4a = 3; ///< places in mp3_rates and m4a_rates
	BounceSettings () : destination (0), mode (0), normalize (2), type (0), depth (0), rate (0), dither (0), tail (false), add (false), wanted { true, false, false, false } {}
};
BounceSettings bounce_now;
int const mp3_rates[] = { 96, 128, 160, 192, 256, 320 }, m4a_rates[] = { 96, 128, 160, 192 };

class Bouncer : public ARDOUR::SimpleExport
{
public:
	bool trim = false; ///< without the silence of the end

	bool configure (BounceSettings const& b)
	{
		if (!_manager || _manager->get_formats ().empty ()) {
			return false;
		}
		ExportFormatSpecPtr f = _manager->get_formats ().front ()->format;
		f->set_name ("OpenLogic");
		if (b.destination == 1) {
			f->set_format_id (ExportFormatBase::F_MPEG);
			f->set_type (ExportFormatBase::T_Sndfile);
			f->set_sample_format (ExportFormatBase::SF_MPEG_LAYER_III);
			f->set_format (std::shared_ptr<ExportFormat> (new ExportFormatMPEG ("MP3", "mp3")));
			f->set_extension ("mp3");
			f->set_codec_quality (mp3_rates[b.mp3]);
		} else if (b.destination == 2) {
			f->set_format (std::shared_ptr<ExportFormat> (new ExportFormatFLAC));
			f->set_format_id (ExportFormatBase::F_FLAC);
			f->set_extension ("flac");
			f->set_sample_format (b.depth == 1 ? ExportFormatBase::SF_16 : ExportFormatBase::SF_24);
		} else {
			f->set_format (std::shared_ptr<ExportFormat> (new ExportFormatLinear (b.type ? "AIFF" : "WAV", b.type ? ExportFormatBase::F_AIFF : ExportFormatBase::F_WAV)));
			f->set_format_id (b.type ? ExportFormatBase::F_AIFF : ExportFormatBase::F_WAV);
			f->set_type (ExportFormatBase::T_Sndfile);
			f->set_extension (b.type ? "aiff" : "wav");
			f->set_endianness (ExportFormatBase::E_FileDefault);
			f->set_sample_format (b.depth == 0 ? ExportFormatBase::SF_24 : b.depth == 1 ? ExportFormatBase::SF_16 : ExportFormatBase::SF_Float);
		}
		static ExportFormatBase::SampleRate const rates[] = { ExportFormatBase::SR_44_1, ExportFormatBase::SR_48, ExportFormatBase::SR_88_2, ExportFormatBase::SR_96, ExportFormatBase::SR_192 };
		f->set_sample_rate (rates[b.rate]);
		f->set_src_quality (ExportFormatBase::SRC_SincBest);
		f->set_dither_type (b.dither == 0 ? ExportFormatBase::D_None : b.dither == 1 ? ExportFormatBase::D_Tri : ExportFormatBase::D_Shaped);
		/* Overload Protection Only: turns the peaks down, never up */
		f->set_normalize (b.normalize != 2);
		f->set_normalize_loudness (false);
		f->set_use_tp_limiter (false);
		f->set_normalize_dbfs (0);
		f->set_trim_beginning (false);
		f->set_trim_end (false);
		f->set_analyse (false);
		f->set_reimport (false);
		f->set_soundcloud_upload (false);
		f->set_command ("");
		f->set_tag (true);
		f->set_only_reduce (b.normalize == 0);
		f->set_trim_end (trim);
		for (auto const& fn : _manager->get_filenames ()) {
			/* the name that was typed, and nothing else */
			fn->filename->include_label      = false;
			fn->filename->include_session    = false;
			fn->filename->include_revision   = false;
			fn->filename->include_channel_config = false;
			fn->filename->include_format_name = false;
			fn->filename->include_channel    = false;
			fn->filename->include_timespan   = true;
			fn->filename->include_time       = false;
			fn->filename->include_date       = false;
		}
		return true;
	}

	std::shared_ptr<ExportStatus> status () const { return _status; }

	typedef std::vector<ExportChannelConfigPtr> Parts;
	ExportChannelConfigPtr part () { return _handler->add_channel_config (); }

	/** a file for each of @p parts, with its name */
	bool run_parts (Parts const& parts, std::string const& folder, samplepos_t start, samplepos_t end)
	{
		ExportFilenamePtr   name   = _manager->get_filenames ().front ()->filename;
		ExportFormatSpecPtr format = _manager->get_formats ().front ()->format;
		ExportTimespanPtr   span   = _handler->add_timespan ();
		span->set_name ("OpenLogic");
		span->set_range (start, end);
		_handler->reset ();
		name->set_folder (folder);
		name->set_timespan (span);
		name->include_timespan       = false;
		name->include_channel_config = true;
		for (auto const& p : parts) {
			std::shared_ptr<AudioGrapher::BroadcastInfo> info;
			if (format->has_broadcast_info ()) {
				std::shared_ptr<BroadcastInfo> b (new BroadcastInfo);
				b->set_from_session (*_session, start);
				info = b;
			}
			_handler->add_export_config (span, p, format, name, info);
		}
		try {
			if (_handler->do_export ()) {
				return false;
			}
		} catch (std::exception&) {
			return false;
		}
		while (_status->running ()) {
			GUIIdle ();
			Glib::usleep (10000);
		}
		_status->finish (TRS_UI);
		name->set_channel_config (ExportChannelConfigPtr ());
		return !_status->aborted ();
	}
};

/* the places of the one of Logic Pro 13 */
static const double sheet_w = 793, sheet_h = 500;

class BounceSheet : public Sheet
{
public:
	BounceSheet (Session& s, std::string const& name, timepos_t const& a, timepos_t const& b)
		: Sheet (string_compose (_("Bounce \u201c%1\u201d"), name), sheet_w, sheet_h)
		, start (a)
		, end (b)
		, _s (s)
		, _shown (0)
		, _hover (-1)
	{
		_mac = 19;
		_buttons.push_back ({ _("Cancel"), 605, 457, 78, false, [this] () { response (Gtk::RESPONSE_CANCEL); }, 24 });
		_buttons.push_back ({ _("OK"), 695, 457, 78, true, [this] () { response (Gtk::RESPONSE_OK); }, 24 });
		lay_out ();
	}

	timepos_t start, end;

private:
	struct Row {
		enum Kind { Choice, Check, Place } kind;
		double                   x, y, w; ///< of the field
		std::string              label;
		std::vector<std::string> names;
		int*                     value;
		bool*                    on;
		timepos_t*               at;
		bool                     usable;
	};

	static double right_x () { return 522; }

	void lay_out ()
	{
		_rows.clear ();
		auto choice = [this] (double x, double y, double w, std::string const& l, std::vector<std::string> const& n, int* v, bool usable = true) { _rows.push_back ({ Row::Choice, x, y, w, l, n, v, 0, 0, usable }); };
		auto check  = [this] (double x, double y, std::string const& l, bool* v, bool usable = true) { _rows.push_back ({ Row::Check, x, y, 16, l, {}, 0, v, 0, usable }); };
		static bool never = false;
		_rows.push_back ({ Row::Place, 94, 185, 258, _("Start:"), {}, 0, 0, &start, true });
		_rows.push_back ({ Row::Place, 94, 219, 258, _("End:"), {}, 0, 0, &end, true });
		choice (94, 253, 258, _("Mode:"), { _("Automatic"), _("Realtime"), _("Offline") }, &bounce_now.mode);
		check (94, 283, _("Bounce 2nd Cycle Pass"), &never, false);
		check (94, 305, _("Include Audio Tail"), &bounce_now.tail);
		check (94, 327, _("Include Tempo Information"), &bounce_now.tempo, bounce_now.wanted[0] && !bounce_now.type);
		choice (94, 349, 258, _("Normalize:"), { _("Overload Protection Only"), _("On"), _("Off") }, &bounce_now.normalize);

		const double x = right_x ();
		const bool   on = bounce_now.wanted[_shown];
		const std::vector<std::string> rates = { "44.1 kHz", "48 kHz", "88.2 kHz", "96 kHz", "192 kHz" };
		if (_shown == 0) {
			choice (x, 53, 250, _("File Type:"), { "WAVE", "AIFF" }, &bounce_now.type, on);
			choice (x, 87, 250, _("Bit Depth:"), { _("24-bit"), _("16-bit"), _("32-bit float") }, &bounce_now.depth, on);
			choice (x, 121, 250, _("Sample Rate:"), rates, &bounce_now.rate, on);
			choice (x, 155, 250, _("Format:"), { _("Interleaved"), _("Split") }, &bounce_now.split, on);
			choice (x, 189, 250, _("Dithering:"), { _("None"), _("Triangular"), _("Noise Shaping") }, &bounce_now.dither, on && bounce_now.depth != 2);
			check (x, 221, _("Surround Bounce"), &never, false);
			check (x, 253, _("Add to Project"), &bounce_now.add);
			check (x, 275, _("Add to Apple Music Library"), &never, false);
		} else {
			const bool               mp3 = _shown == 1;
			std::vector<std::string> n;
			if (mp3) {
				for (int k : mp3_rates) {
					n.push_back (string_compose (_("%1 kbps"), k));
				}
			} else {
				for (int k : m4a_rates) {
					n.push_back (string_compose (_("%1 kbps"), k));
				}
			}
			choice (x, 53, 250, _("Bit Rate (Stereo):"), n, mp3 ? &bounce_now.mp3 : &bounce_now.m4a, on);
			choice (x, 87, 250, _("Sample Rate:"), rates, &bounce_now.rate, on);
			check (x, 121, _("Add to Project"), &bounce_now.add);
			check (x, 143, _("Add to Apple Music Library"), &never, false);
		}
	}

	int row_at (double x, double y) const
	{
		for (size_t i = 0; i < _rows.size (); ++i) {
			Row const&   r = _rows[i];
			const double w = r.kind == Row::Check ? 22 + text_width (r.label, 13, 500) : r.w, h = r.kind == Row::Check ? 16 : 24;
			if (r.usable && x >= r.x && x < r.x + w && y >= r.y && y < r.y + h) {
				return i;
			}
		}
		return -1;
	}

	/* the list of the left: what each row is of the settings. The last one is not here */
	static int of_row (int i) { return i == 2 ? 3 : i; }

	void body (cairo_t* cr, double, double)
	{
		const double x = 19, y = 52, w = 332;
		fill_rect (cr, x, y, w, 118, 0x565656ff);
		fill_rect (cr, x + 1, y + 1, w - 2, 116, mac_back);
		fill_rect (cr, x + 30, y + 7, 1, 15, 0x4a4f52ff);
		fill_rect (cr, x + 286, y + 7, 1, 15, 0x4a4f52ff);
		text (cr, _("Destination"), x + 39, y + 15, 11, 0xececf0ff, Left, 600);
		static char const* const names[] = { N_("Uncompressed"), "MP3", "M4A: AAC", N_("Burn to CD/DVD") };
		for (int i = 0; i < 4; ++i) {
			const double ry = y + 29 + i * 22;
			const bool   on = i < 3 && of_row (i) == _shown;
			if (on || i % 2) {
				fill_rect (cr, x + 1, ry, w - 2, 22, on ? 0x0059d1ff : 0x2d3336ff);
			}
			mac_check (cr, x + 9, ry + 11, i < 3 && bounce_now.wanted[of_row (i)], "", i < 3);
			text (cr, _(names[i]), x + 37, ry + 11, 13, i < 3 ? 0xffffffff : 0xffffff66, Left, 500);
		}
		for (size_t i = 0; i < _rows.size (); ++i) {
			Row const&  r = _rows[i];
			const Color a = r.usable ? 0xff : 0x55;
			if (r.kind == Row::Check) {
				mac_check (cr, r.x, r.y + 8, *r.on, r.label, r.usable);
				continue;
			}
			text (cr, r.label, r.x - 5, r.y + 12, 13, 0xdcddde00 | a, Right, 500);
			if (r.kind == Row::Choice) {
				mac_choice (cr, r.x, r.y, r.w, r.names[*r.value], r.usable, _hover == (int) i);
				continue;
			}
			fill_rounded (cr, r.x, r.y, r.w, 24, 6, mac_field);
			icon (cr, "abajo", r.x + 5, r.y + 7, 10, 0xa0a4a6ff, 0, 2.4);
			icon (cr, "arriba", r.x + r.w - 15, r.y + 7, 10, 0xa0a4a6ff, 0, 2.4);
			/* each number has its place, at the right */
			int n[4] = { 1, 1, 1, 1 };
			sscanf (position_text (*r.at, false).c_str (), "%d %d %d %d", n, n + 1, n + 2, n + 3);
			static double const places[] = { 55, 69, 83, 113 };
			for (int k = 0; k < 4; ++k) {
				char b[16];
				snprintf (b, sizeof (b), "%d", n[k]);
				text (cr, b, r.x + places[k], r.y + 12, 13, 0xffffffff, Right, 500, 0, Tabular);
			}
		}
		/* as fast as it is heard */
		static int const rates[] = { 44100, 48000, 88200, 96000, 192000 }, bytes[] = { 3, 2, 4 };
		const double     s       = start.distance (end).samples () / (double) _s.nominal_sample_rate () / (Varispeed::on () ? Varispeed::ratio () : 1);
		const double     mb      = ((bounce_now.wanted[0] ? s * 2 * rates[bounce_now.rate] * bytes[bounce_now.depth] : 0) + (bounce_now.wanted[1] ? s * mp3_rates[bounce_now.mp3] * 125 : 0) + (bounce_now.wanted[3] ? s * m4a_rates[bounce_now.m4a] * 125 : 0)) / 1e6;
		char             buf[32], room[32];
		snprintf (buf, sizeof (buf), "%d:%02d", (int) (s / 60), (int) s % 60);
		snprintf (room, sizeof (room), "%.1f", mb);
		text (cr, string_compose (_("Requires %1 MB of free disk space (Duration %2)"), room, buf), 19, 429, 13, mac_text, Left, 500);
	}

	void body_press (double x, double y)
	{
		if (x >= 19 && x < 351 && y >= 81 && y < 81 + 3 * 22) {
			const int i = of_row ((int) ((y - 81) / 22));
			if (x < 50) {
				bounce_now.wanted[i] = !bounce_now.wanted[i];
				if (!bounce_now.wanted[0] && !bounce_now.wanted[1] && !bounce_now.wanted[3]) {
					bounce_now.wanted[i] = true; /* there has to be one */
				}
			}
			_shown = i;
			lay_out ();
			redraw ();
			return;
		}
		const int i = row_at (x, y);
		if (i < 0) {
			return;
		}
		Row const& r = _rows[i];
		if (r.kind == Row::Check) {
			*r.on = !*r.on;
			redraw ();
		} else if (r.kind == Row::Choice) {
			int* v = r.value;
			popup_over (r.names, *v, r.x, r.y + 12, r.w, {}, [this, v] (int n) {
				*v = n;
				lay_out ();
			});
		} else if (x < r.x + 20 || x > r.x + r.w - 20) {
			const TempoMap::SharedPtr map (TempoMap::use ());
			BBT_Time                  b (map->bbt_at (*r.at));
			b.bars = std::max (1, b.bars + (x < r.x + 20 ? -1 : 1));
			put (r.at == &start, timepos_t (map->quarters_at (BBT_Argument (b))));
		} else {
			const bool first = r.at == &start;
			ask (area (), first ? _("Start") : _("End"), position_text (*r.at, false), [this, first] (std::string const& s) {
				int b = 1, t = 1, d = 1, k = 1;
				if (sscanf (s.c_str (), "%d%*[^0-9]%d%*[^0-9]%d%*[^0-9]%d", &b, &t, &d, &k) < 1 || b < 1) {
					return;
				}
				const TempoMap::SharedPtr map (TempoMap::use ());
				t = std::max (1, std::min (t, (int) map->meter_at (BBT_Argument (b, 1, 0)).divisions_per_bar ()));
				put (first, timepos_t (map->quarters_at (BBT_Argument (b, t, std::max (0, std::min (1919, (d - 1) * 480 + (k - 1) * 2))))));
			});
		}
	}

	void put (bool first, timepos_t const& p)
	{
		const TempoMap::SharedPtr map (TempoMap::use ());
		(first ? start : end) = p;
		if (end <= start) {
			end = timepos_t (map->quarters_at (BBT_Argument (map->bbt_at (start).bars + 1, 1, 0)));
		}
		redraw ();
	}

	void body_motion (double x, double y)
	{
		const int i = row_at (x, y);
		if (i != _hover) {
			_hover = i;
			redraw ();
		}
	}

	Session&         _s;
	std::vector<Row> _rows;
	int              _shown, _hover;
};

class BounceProgress : public Sheet
{
public:
	BounceProgress (std::shared_ptr<ExportStatus> st, std::string const& title = _("Bouncing\u2026"))
		: Sheet (title, 420, title_h + 18 + 30 + 18 + 26 + 18)
		, _st (st)
	{
		const double cw = text_width (_("Cancel"), 13) + 34;
		_buttons.push_back ({ _("Cancel"), 420 - 22 - cw, sheet_height () - 44, cw, false, [this] () { _st->abort (); } });
		_timer = Timers::smooth_connect ([this] () { redraw (); });
	}
	~BounceProgress () { _timer.disconnect (); }

private:
	void body (cairo_t* cr, double w, double)
	{
		double f = 0;
		if (_st->active_job == ExportStatus::Normalizing) {
			f = _st->total_postprocessing_cycles ? (double) _st->current_postprocessing_cycle / _st->total_postprocessing_cycles : 0;
		} else if (_st->total_samples) {
			f = (double) _st->processed_samples / _st->total_samples;
		}
		fill_rounded (cr, 22, title_h + 30, w - 44, 6, 3, 0x0f0f0fff);
		fill_rounded (cr, 22, title_h + 30, std::max (6., (w - 44) * std::min (1., f)), 6, 3, 0x2b64f9ff);
	}

	std::shared_ptr<ExportStatus> _st;
	sigc::connection              _timer;
};

} // namespace

/** where the last region of the project ends */
static samplepos_t
last_sample (Session& s)
{
	samplepos_t last = 0;
	for (auto const& r : held (s.get_tracks ())) {
		std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (r);
		if (t && t->playlist () && !t->playlist ()->empty ()) {
			last = std::max (last, t->playlist ()->get_extent ().second.samples ());
		}
	}
	return last;
}

static void
usual_rate (Session& s)
{
	static bool first = true;
	if (first) {
		static int const rates[] = { 44100, 48000, 88200, 96000, 192000 };
		for (int i = 0; i < 5; ++i) {
			if (s.nominal_sample_rate () == rates[i]) {
				bounce_now.rate = i;
			}
		}
		first = false;
	}
}

namespace {

/** what is common to all that is exported */
class ExportForm : public Form
{
public:
	ExportForm (std::string const& title, bool tracks)
		: Form (title, _("Export"), 460, 150)
	{
		kind = bounce_now.destination ? bounce_now.destination + 1 : bounce_now.type;
		choice (_("Save Format"), { "WAVE", "AIFF", "MP3", "FLAC" }, &kind);
		choice (_("Bit Depth"), { "24-bit", "16-bit", "32-bit float" }, &bounce_now.depth).enabled = [this] () { return kind != 2; };
		choice (_("Normalize"), { _("Overload Protection Only"), _("On"), _("Off") }, &bounce_now.normalize);
		if (tracks) {
			choice (_("Range"), { _("Trim Silence at File End"), _("Export Cycle Range Only"), _("Extend File Length to Project End") }, &range);
			check (_("Bypass Effect Plug-ins"), &bypass);
			check (_("Include Audio Tail"), &tail).enabled = [this] () { return range != 1; };
			check (_("Add to Project"), &add);
			entry (_("Pattern"), &pattern);
			folder (_("Where"), &where);
			note (_("In the pattern: %t is the name of the track, %n its number and %p the name of the project"));
		}
	}
	BounceSettings const& settings () const
	{
		bounce_now.type        = kind == 1;
		bounce_now.destination = kind > 1 ? kind - 1 : 0;
		return bounce_now;
	}
	char const* extension () const
	{
		static char const* const x[] = { ".wav", ".aiff", ".mp3", ".flac" };
		return x[kind];
	}
	int         kind;
	std::string where;
	bool        bypass = false;
	static int         range;
	static bool        tail, add;
	static std::string pattern;
};
int         ExportForm::range   = 0;
bool        ExportForm::tail    = false;
bool        ExportForm::add     = false;
std::string ExportForm::pattern = "%t";

/** With sound after the end of the last region: it is asked for later than that, and
 * the silence is taken out */
const int tail_seconds = 10;

} // namespace

static bool
run_parts (Bouncer& x, Bouncer::Parts const& parts, std::string const& folder, samplepos_t a, samplepos_t b)
{
	BounceProgress p (x.status (), _("Exporting\u2026"));
	p.set_transient_for (ARDOUR_UI::instance ()->main_window ());
	p.set_position (Gtk::WIN_POS_CENTER_ON_PARENT);
	p.show ();
	const bool ok = x.run_parts (parts, folder, a, b);
	p.hide ();
	return ok;
}

static void
run_export (Bouncer& x, Bouncer::Parts const& parts, std::string const& folder, samplepos_t a, samplepos_t b, std::string const& done)
{
	const bool ok = run_parts (x, parts, folder, a, b);
	notice (ok ? done : x.status ()->aborted () ? std::string (_("Export canceled")) : std::string (_("It could not be exported")));
}

/** the tracks that have something to be heard, as they are in the project */
static RouteList
heard_tracks (Session& s)
{
	RouteList tracks;
	for (auto const& r : held (s.get_tracks ())) {
		std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (r);
		if (t && t->playlist () && !t->playlist ()->empty () && !r->muted () && r->active ()) {
			tracks.push_back (r);
		}
	}
	tracks.sort (Stripable::Sorter ());
	return tracks;
}

static Bouncer::Parts
track_parts (Bouncer& x, RouteList const& tracks, bool bypass, std::string const& pattern = "%t", std::string const& project = "")
{
	std::set<std::string> used;
	Bouncer::Parts        parts;
	for (auto const& r : tracks) {
		ExportChannelConfigPtr c = x.part ();
		if (bypass && std::dynamic_pointer_cast<AudioTrack> (r)) {
			std::list<ExportChannelPtr> l;
			RouteExportChannel::create_from_route (l, r);
			c->register_channels (l);
		} else {
			for (uint32_t i = 0; i < r->n_outputs ().n_audio (); ++i) {
				if (std::shared_ptr<AudioPort> port = r->output ()->audio (i)) {
					PortExportChannel* p = new PortExportChannel;
					p->add_port (port);
					c->register_channel (ExportChannelPtr (p));
				}
			}
		}
		if (!c->get_n_chans ()) {
			continue;
		}
		std::string base = pattern.empty () ? std::string ("%t") : pattern;
		auto        put  = [&base] (char const* what, std::string const& with) {
                        for (size_t i = 0; (i = base.find (what, i)) != std::string::npos; i += with.size ()) {
                                base.replace (i, 2, with);
                        }
		};
		put ("%n", std::to_string (parts.size () + 1));
		put ("%p", project);
		put ("%t", r->name ());
		base = legalize_for_path (base);
		std::string       name = base;
		for (int n = 2; !used.insert (name).second; ++n) {
			name = string_compose ("%1 %2", base, n);
		}
		c->set_name (name);
		parts.push_back (c);
	}
	return parts;
}

/** what has been written goes to the list of files of the project */
static void
add_to_project (Session& s, std::vector<std::string> const& files)
{
	for (auto const& f : files) {
		SourceList l;
		if (Glib::file_test (f, Glib::FILE_TEST_EXISTS)) {
			bring_in (s, f, l);
		}
	}
}

/** the tracks that are selected, those of a stack too */
static RouteList
selected_tracks (Editor& e, Session& s)
{
	RouteList      some;
	std::set<Route*> in;
	for (auto const& t : e.get_selection ().tracks) {
		if (RouteTimeAxisView* v = dynamic_cast<RouteTimeAxisView*> (t)) {
			in.insert (v->route ().get ());
		}
	}
	for (auto const& r : heard_tracks (s)) {
		if (in.count (r.get ())) {
			some.push_back (r);
		}
	}
	return some;
}

void
export_tracks (Editor& e, bool selected)
{
	Session* s = e.session ();
	if (!s || s->actively_recording ()) {
		return;
	}
	const samplepos_t last = last_sample (*s);
	if (!last) {
		notice (_("There is nothing to export"));
		return;
	}
	usual_rate (*s);
	const RouteList tracks = selected ? selected_tracks (e, *s) : heard_tracks (*s);
	if (tracks.empty ()) {
		notice (selected ? _("Select a track with something to be heard") : _("There is nothing to export"));
		return;
	}
	ExportForm f (selected ? _("Export Track as Audio File") : _("Export All Tracks as Audio Files"), true);
	f.where = s->session_directory ().export_path ();
	if (f.run () != Gtk::RESPONSE_ACCEPT) {
		return;
	}
	samplepos_t from = 0, to = last;
	Location*   loop = s->locations ()->auto_loop_location ();
	if (f.range == 1) {
		if (!loop) {
			notice (_("There is no cycle area"));
			return;
		}
		from = loop->start_sample ();
		to   = loop->end_sample ();
	} else if (f.tail) {
		to += tail_seconds * s->nominal_sample_rate ();
	}
	Bouncer x;
	x.trim = f.range == 0 || (f.range == 2 && f.tail);
	x.set_session (s);
	if (!x.configure (f.settings ())) {
		notice (_("It could not be exported"));
		return;
	}
	const Bouncer::Parts parts = track_parts (x, tracks, f.bypass, f.pattern, s->snap_name ());
	if (parts.empty ()) {
		notice (_("There is nothing to export"));
		return;
	}
	int there = 0;
	for (auto const& c : parts) {
		there += Glib::file_test (Glib::build_filename (f.where, c->name () + f.extension ()), Glib::FILE_TEST_EXISTS);
	}
	if (there && ask_buttons (string_compose (_("%1 of the files already exist. Do you want to replace them?"), there), _("Replacing them will overwrite their current contents."), { _("Replace"), _("Cancel") }, 1)) {
		return;
	}
	g_mkdir_with_parents (f.where.c_str (), 0755);
	run_export (x, parts, f.where, from, to, string_compose (_("%1 tracks exported"), parts.size ()));
	if (f.add) {
		std::vector<std::string> made;
		for (auto const& c : parts) {
			made.push_back (Glib::build_filename (f.where, c->name () + f.extension ()));
		}
		add_to_project (*s, made);
	}
}

/** @p from has to last until it is exported */
static ExportChannelConfigPtr
region_part (Bouncer& x, RegionExportChannelFactory& from, AudioRegion const& a, std::string const& name)
{
	ExportChannelConfigPtr c = x.part ();
	c->set_region_processing_type (RegionExportChannelFactory::Fades);
	for (uint32_t i = 0; i < a.n_channels (); ++i) {
		c->register_channel (from.create (i));
	}
	c->set_name (name);
	return c;
}

/** a file for each region that is selected, audio or MIDI, in a folder */
static void
export_regions (Editor& e)
{
	Session* s = e.session ();
	usual_rate (*s);
	bool audio = false;
	for (auto const& v : e.get_selection ().regions) {
		audio = audio || v->region ()->data_type () == DataType::AUDIO;
	}
	ExportForm f (_("Export Regions as Audio Files"), false);
	if (audio && f.run () != Gtk::RESPONSE_ACCEPT) {
		return;
	}
	const std::vector<std::string> to = ask_files (ChooseFolder, _("Export Regions"), "", s->session_directory ().export_path ());
	if (to.empty ()) {
		return;
	}
	std::set<std::string> used;
	int                   done = 0, wrong = 0;
	for (auto const& v : e.get_selection ().regions) {
		std::shared_ptr<Region>     r = v->region ();
		std::shared_ptr<MidiRegion> m = std::dynamic_pointer_cast<MidiRegion> (r);
		const std::string           tail = m ? ".mid" : f.extension (), base = legalize_for_path (r->name ());
		std::string                 name = base;
		for (int n = 2; !used.insert (name + tail).second || Glib::file_test (Glib::build_filename (to.front (), name + tail), Glib::FILE_TEST_EXISTS); ++n) {
			name = string_compose ("%1 %2", base, n);
		}
		if (m) {
			++(m->do_export (Glib::build_filename (to.front (), name + tail)) ? done : wrong);
			continue;
		}
		std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (r);
		RouteTimeAxisView*           t = dynamic_cast<RouteTimeAxisView*> (&v->get_time_axis_view ());
		AudioTrack*                  k = t ? dynamic_cast<AudioTrack*> (t->route ().get ()) : 0;
		Bouncer                      x;
		x.set_session (s);
		if (!a || !k || !x.configure (f.settings ())) {
			++wrong;
			continue;
		}
		RegionExportChannelFactory from (s, *a, *k, RegionExportChannelFactory::Fades);
		if (!run_parts (x, { region_part (x, from, *a, name) }, to.front (), r->position_sample (), r->position_sample () + r->length_samples ())) {
			if (x.status ()->aborted ()) {
				notice (_("Export canceled"));
				return;
			}
			++wrong;
			continue;
		}
		++done;
	}
	notice (wrong ? string_compose (_("%1 regions exported, and %2 could not be"), done, wrong) : string_compose (_("%1 regions exported"), done));
}

/** A Standard MIDI File with a track for each one of the project, or only with the
 * regions that are selected */
void
export_midi (Editor& e, bool selected)
{
	Session* s = e.session ();
	if (!s) {
		return;
	}
	typedef std::pair<int64_t, std::string> Event; /* ticks, and the message */
	auto big = [] (std::string& o, uint32_t v, int n) {
		while (n--) {
			o += (char) (v >> 8 * n & 0xff);
		}
	};
	auto length = [] (std::string& o, uint32_t v) {
		for (int k = 21; k > 0; k -= 7) {
			if (v >> k) {
				o += (char) ((v >> k & 0x7f) | 0x80);
			}
		}
		o += (char) (v & 0x7f);
	};
	auto chunk = [&] (std::string const& name, std::vector<Event>& l) {
		std::string b;
		if (!name.empty ()) {
			b += std::string ("\0\xff\x03", 3);
			length (b, name.size ());
			b += name;
		}
		/* where a note ends and another begins, the end goes first */
		std::stable_sort (l.begin (), l.end (), [] (Event const& a, Event const& b) {
			const bool x = (a.second[0] & 0xf0) == 0x80, y = (b.second[0] & 0xf0) == 0x80;
			return a.first != b.first ? a.first < b.first : x && !y;
		});
		int64_t at = 0;
		for (auto const& i : l) {
			length (b, i.first - at);
			b += i.second;
			at = i.first;
		}
		b += std::string ("\0\xff\x2f\0", 4);
		std::string o = "MTrk";
		big (o, b.size (), 4);
		return o + b;
	};
	const TempoMap::SharedPtr map (TempoMap::use ());
	std::vector<std::string>  tracks;
	{
		std::vector<Event> l;
		for (auto const& t : map->tempos ()) {
			std::string m ("\xff\x51\x03", 3);
			big (m, llrint (60e6 / t.quarter_notes_per_minute ()), 3);
			l.push_back ({ std::max<int64_t> (0, t.beats ().to_ticks ()), m });
		}
		for (auto const& t : map->meters ()) {
			std::string m ("\xff\x58\x04", 3);
			m += (char) t.divisions_per_bar ();
			m += (char) llrint (log2 (t.note_value ()));
			m += std::string ("\x18\x08", 2);
			l.push_back ({ std::max<int64_t> (0, t.beats ().to_ticks ()), m });
		}
		tracks.push_back (chunk (s->snap_name (), l));
	}
	std::set<Region*> chosen;
	for (auto const& v : e.get_selection ().regions) {
		chosen.insert (v->region ().get ());
	}
	RouteList all;
	for (auto const& r : held (s->get_tracks ())) {
		all.push_back (r);
	}
	all.sort (Stripable::Sorter ());
	for (auto const& r : all) {
		std::shared_ptr<MidiTrack> t = std::dynamic_pointer_cast<MidiTrack> (r);
		if (!t || !t->playlist ()) {
			continue;
		}
		std::vector<Event> l;
		const std::shared_ptr<RegionList> regions = t->playlist ()->region_list (); /* it has to last as long as the loop */
		for (auto const& g : *regions) {
			std::shared_ptr<MidiRegion> m = std::dynamic_pointer_cast<MidiRegion> (g);
			if (!m || m->muted () || !m->model () || (selected && !chosen.count (m.get ()))) {
				continue;
			}
			/* the notes are from the beginning of the source: only what is heard of it */
			const int64_t from = m->start ().beats ().to_ticks (), at = m->position ().beats ().to_ticks () - from, to = from + m->length ().beats ().to_ticks ();
			for (auto const& n : m->model ()->notes ()) {
				const int64_t a = n->time ().to_ticks ();
				if (a < from || a >= to) {
					continue;
				}
				const char c = n->channel () & 15;
				l.push_back ({ at + a, std::string ({ (char) (0x90 | c), (char) n->note (), (char) n->velocity () }) });
				l.push_back ({ at + std::min (to, a + std::max<int64_t> (1, n->length ().to_ticks ())), std::string ({ (char) (0x80 | c), (char) n->note (), (char) 64 }) });
			}
			for (auto const& c : m->model ()->controls ()) {
				const Evoral::Parameter p = c.first;
				if (!c.second->list () || (p.type () != MidiCCAutomation && p.type () != MidiPitchBenderAutomation)) {
					continue;
				}
				for (auto const& q : *c.second->list ()) {
					const int64_t a = q->when.beats ().to_ticks ();
					const int     v = llrint (q->value);
					if (a >= from && a < to) {
						const bool bend = p.type () == MidiPitchBenderAutomation;
						l.push_back ({ at + a, bend ? std::string ({ (char) (0xe0 | p.channel ()), (char) (v & 127), (char) (v >> 7 & 127) }) : std::string ({ (char) (0xb0 | p.channel ()), (char) p.id (), (char) (v & 127) }) });
					}
				}
			}
		}
		if (!l.empty ()) {
			tracks.push_back (chunk (r->name (), l));
		}
	}
	if (tracks.size () < 2) {
		notice (selected ? _("Select a MIDI region first") : _("There are no MIDI regions to export"));
		return;
	}
	const std::vector<std::string> to = ask_files (SaveFile, selected ? _("Export Selection as MIDI File") : _("Export All MIDI Tracks as MIDI File"), "*.mid", s->session_directory ().export_path (), s->snap_name () + ".mid");
	if (to.empty ()) {
		return;
	}
	std::string file ("MThd\0\0\0\6\0\1", 10);
	big (file, tracks.size (), 2);
	big (file, ticks_per_beat, 2);
	for (auto const& t : tracks) {
		file += t;
	}
	std::string path = to.front ();
	if (path.size () < 4 || g_ascii_strcasecmp (path.c_str () + path.size () - 4, ".mid")) {
		path += ".mid";
	}
	const bool ok = g_file_set_contents (path.c_str (), file.data (), file.size (), 0);
	notice (ok ? string_compose (_("Exported \u201c%1\u201d"), Glib::path_get_basename (path)) : std::string (_("It could not be exported")));
}

void
export_region (Editor& e)
{
	Session* s = e.session ();
	if (!s || e.get_selection ().regions.empty ()) {
		notice (_("Select a region first"));
		return;
	}
	if (e.get_selection ().regions.size () > 1) {
		export_regions (e);
		return;
	}
	RegionView*             v = e.get_selection ().regions.front ();
	std::shared_ptr<Region> r = v->region ();
	if (std::shared_ptr<MidiRegion> m = std::dynamic_pointer_cast<MidiRegion> (r)) {
		const std::vector<std::string> to = ask_files (SaveFile, _("Export Region as MIDI File"), "*.mid", s->session_directory ().export_path (), r->name () + ".mid");
		if (!to.empty ()) {
			/* it is not written over a file that exists */
			::g_unlink (to.front ().c_str ());
			notice (m->do_export (to.front ()) ? string_compose (_("Exported \u201c%1\u201d"), r->name ()) : std::string (_("It could not be exported")));
		}
		return;
	}
	std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (r);
	RouteTimeAxisView*           t = dynamic_cast<RouteTimeAxisView*> (&v->get_time_axis_view ());
	AudioTrack*                  k = t ? dynamic_cast<AudioTrack*> (t->route ().get ()) : 0;
	if (!a || !k) {
		return;
	}
	usual_rate (*s);
	ExportForm f (_("Export Region as Audio File"), false);
	if (f.run () != Gtk::RESPONSE_ACCEPT) {
		return;
	}
	const std::vector<std::string> to = ask_files (SaveFile, _("Export Region as Audio File"), "", s->session_directory ().export_path (), r->name () + f.extension ());
	if (to.empty ()) {
		return;
	}
	std::string name = Glib::path_get_basename (to.front ());
	if (Glib::str_has_suffix (name, f.extension ())) {
		name.resize (name.size () - strlen (f.extension ()));
	}
	Bouncer x;
	x.set_session (s);
	if (!x.configure (f.settings ())) {
		notice (_("It could not be exported"));
		return;
	}
	RegionExportChannelFactory from (s, *a, *k, RegionExportChannelFactory::Fades);
	ExportChannelConfigPtr     c = region_part (x, from, *a, name);
	run_export (x, { c }, Glib::path_get_dirname (to.front ()), r->position_sample (), r->position_sample () + r->length_samples (), string_compose (_("Exported \u201c%1\u201d"), name));
}

static std::string
without_extension (std::string name)
{
	for (char const* x : { ".wav", ".aiff", ".aif", ".mp3", ".flac" }) {
		const size_t l = strlen (x);
		if (name.size () > l && !g_ascii_strcasecmp (name.c_str () + name.size () - l, x)) {
			name.resize (name.size () - l);
		}
	}
	return name;
}

/** The silence is taken out also before the end that was asked for: it is put back.
 * Only in the files without compression */
static void
fill_up (std::string const& path, sf_count_t frames)
{
	SF_INFO    i;
	gunichar2* w = g_utf8_to_utf16 (path.c_str (), -1, 0, 0, 0);
	memset (&i, 0, sizeof (i));
	SNDFILE* f = w ? sf_wchar_open ((wchar_t const*) w, SFM_RDWR, &i) : 0;
	g_free (w);
	if (!f) {
		return;
	}
	if (i.frames < frames && sf_seek (f, 0, SF_SEEK_END) >= 0) {
		const std::vector<float> none (4096 * i.channels);
		for (sf_count_t left = frames - i.frames; left > 0; left -= 4096) {
			sf_writef_float (f, none.data (), std::min<sf_count_t> (4096, left));
		}
	}
	sf_close (f);
}

static bool
bounce (Session& s, BounceSettings const& b, std::string const& name, std::string const& folder, samplepos_t start, samplepos_t end, bool& aborted)
{
	Bouncer x;
	x.set_session (&s);
	x.set_name (name);
	x.set_folder (folder);
	x.set_range (start, end);
	x.set_realtime (b.mode == 1);
	x.trim = b.tail;
	if (!x.configure (b)) {
		return false;
	}
	BounceProgress p (x.status ());
	p.set_transient_for (ARDOUR_UI::instance ()->main_window ());
	p.set_position (Gtk::WIN_POS_CENTER_ON_PARENT);
	p.show ();
	const bool ok = x.run_export ();
	aborted       = x.status ()->aborted ();
	p.hide ();
	return ok;
}

/** The tempo, as the loops of Acid have it: Logic, Live and others read it */
static void
write_tempo (std::string const& path, double tempo, Meter const& m, double beats)
{
	FILE* f = g_fopen (path.c_str (), "r+b");
	if (!f) {
		return;
	}
	char     head[12];
	uint32_t size = 0;
	if (fread (head, 1, 12, f) == 12 && !memcmp (head, "RIFF", 4) && !memcmp (head + 8, "WAVE", 4) && !fseek (f, 0, SEEK_END)) {
		const long     end    = ftell (f);
		const uint32_t flags  = 1, length = 24, zero = 0, n = std::max (1., rint (beats));
		const uint16_t root   = 60, high = 0x8000, den = m.note_value (), num = m.divisions_per_bar ();
		const float    bpm    = tempo;
		if (end & 1) {
			fputc (0, f);
		}
		fwrite ("acid", 1, 4, f);
		fwrite (&length, 4, 1, f);
		fwrite (&flags, 4, 1, f);
		fwrite (&root, 2, 1, f);
		fwrite (&high, 2, 1, f);
		fwrite (&zero, 4, 1, f);
		fwrite (&n, 4, 1, f);
		fwrite (&den, 2, 1, f);
		fwrite (&num, 2, 1, f);
		fwrite (&bpm, 4, 1, f);
		size = ftell (f) - 8;
		fseek (f, 4, SEEK_SET);
		fwrite (&size, 4, 1, f);
	}
	fclose (f);
}

static SNDFILE*
open_sound (std::string const& path, int mode, SF_INFO& i)
{
	gunichar2* w = g_utf8_to_utf16 (path.c_str (), -1, 0, 0, 0);
	SNDFILE*   f = w ? sf_wchar_open ((wchar_t const*) w, mode, &i) : 0;
	g_free (w);
	return f;
}

/** "Song.L.wav" and "Song.R.wav", and the one with both goes. @return them, or the one there was */
static std::vector<std::string>
split_sides (std::string const& path)
{
	const size_t             dot = path.rfind ('.');
	std::vector<std::string> to  = { path.substr (0, dot) + ".L" + path.substr (dot), path.substr (0, dot) + ".R" + path.substr (dot) };
	SF_INFO                  i;
	memset (&i, 0, sizeof (i));
	SNDFILE* in = open_sound (path, SFM_READ, i);
	if (!in || i.channels != 2) {
		if (in) {
			sf_close (in);
		}
		return { path };
	}
	SF_INFO o[2] = { i, i };
	o[0].channels = o[1].channels = 1;
	SNDFILE* out[2] = { open_sound (to[0], SFM_WRITE, o[0]), open_sound (to[1], SFM_WRITE, o[1]) };
	bool     ok     = out[0] && out[1];
	const bool real = (i.format & SF_FORMAT_SUBMASK) == SF_FORMAT_FLOAT;
	std::vector<int>   both (8192), one (4096);
	std::vector<float> fboth (8192), fone (4096);
	for (sf_count_t n; ok && (n = real ? sf_readf_float (in, fboth.data (), 4096) : sf_readf_int (in, both.data (), 4096)) > 0;) {
		for (int c = 0; c < 2; ++c) {
			for (sf_count_t k = 0; k < n; ++k) {
				real ? (void) (fone[k] = fboth[2 * k + c]) : (void) (one[k] = both[2 * k + c]);
			}
			ok = ok && (real ? sf_writef_float (out[c], fone.data (), n) : sf_writef_int (out[c], one.data (), n)) == n;
		}
	}
	sf_close (in);
	for (int c = 0; c < 2; ++c) {
		if (out[c]) {
			ok = sf_close (out[c]) == 0 && ok;
		}
	}
	for (std::string const& f : ok ? std::vector<std::string> ({ path }) : to) {
		::g_unlink (f.c_str ());
	}
	return ok ? to : std::vector<std::string> ({ path });
}

/** there is no encoder in what exports: a WAVE file first, and then that one */
static bool
bounce_m4a (Session& s, BounceSettings b, std::string const& name, std::string const& folder, samplepos_t start, samplepos_t end, bool& aborted)
{
	gchar* t = g_dir_make_tmp ("openlogic-XXXXXX", 0);
	if (!t) {
		return false;
	}
	const std::string dir (t), wav = Glib::build_filename (dir, "sound.wav");
	g_free (t);
	b.destination = b.type = 0;
	b.depth       = 1;
	b.rate        = std::min (b.rate, 1); /* it has no more than 48 kHz */
	const bool ok = bounce (s, b, "sound", dir, start, end, aborted) && wav_to_m4a (wav, Glib::build_filename (folder, name + ".m4a"), m4a_rates[b.m4a]);
	::g_unlink (wav.c_str ());
	::g_rmdir (dir.c_str ());
	return ok;
}

void
bounce_dialog (Editor& e)
{
	Session* s = e.session ();
	if (!s || s->actively_recording ()) {
		return;
	}
	/* the cycle area, or everything */
	timepos_t a = timepos_t (Beats ()), b;
	Location* loop = s->locations ()->auto_loop_location ();
	if (loop && s->get_play_loop ()) {
		a = loop->start ();
		b = loop->end ();
	} else {
		const samplepos_t last = last_sample (*s);
		if (!last) {
			notice (_("There is nothing to bounce"));
			return;
		}
		const TempoMap::SharedPtr map (TempoMap::use ());
		BBT_Time                  end (map->bbt_at (timepos_t (last)));
		if (end.beats != 1 || end.ticks) {
			end = BBT_Time (end.bars + 1, 1, 0);
		}
		b = timepos_t (map->quarters_at (BBT_Argument (end)));
	}
	usual_rate (*s);
	BounceSheet d (*s, s->snap_name (), a, b);
	if (d.run () != Gtk::RESPONSE_OK) {
		return;
	}

	const std::vector<std::string> to = ask_files (SaveFile, _("Bounce"), "", s->session_directory ().export_path (), s->snap_name ());
	if (to.empty ()) {
		return;
	}
	const std::string name = without_extension (Glib::path_get_basename (to.front ()));
	const std::string folder = Glib::path_get_dirname (to.front ());
	bool              aborted = false, ok = true;
	/* where it ended was not touched: the sound that is left after it is included too */
	const samplepos_t end = d.end.samples () + (bounce_now.tail ? tail_seconds * s->nominal_sample_rate () : 0);
	static char const* const tails[] = { ".wav", ".mp3", ".flac", ".m4a" };
	std::vector<std::string> made, there;
	for (int i = 0; i < 4; ++i) {
		const std::string f = Glib::build_filename (folder, name + (!i && bounce_now.type ? ".aiff" : tails[i]));
		if (bounce_now.wanted[i] && Glib::path_get_basename (to.front ()) != Glib::path_get_basename (f) && Glib::file_test (f, Glib::FILE_TEST_EXISTS)) {
			there.push_back (Glib::path_get_basename (f));
		}
	}
	if (!there.empty () && ask_buttons (string_compose (_("\u201c%1\u201d already exists. Do you want to replace it?"), there.front ()), _("Replacing it will overwrite its current contents."), { _("Replace"), _("Cancel") }, 1)) {
		return;
	}
	for (int i = 0; i < 4 && ok; ++i) {
		if (!bounce_now.wanted[i]) {
			continue;
		}
		BounceSettings one = bounce_now;
		one.destination    = i;
		const std::string f = Glib::build_filename (folder, name + (!i && one.type ? ".aiff" : tails[i]));
		ok = i == 3 ? bounce_m4a (*s, one, name, folder, d.start.samples (), end, aborted) : bounce (*s, one, name, folder, d.start.samples (), end, aborted);
		if (!ok) {
			break;
		}
		if (i) {
			made.push_back (f);
			continue;
		}
		if (one.tail) {
			static int const rates[] = { 44100, 48000, 88200, 96000, 192000 };
			fill_up (f, llrint ((d.end.samples () - d.start.samples ()) / (double) s->nominal_sample_rate () * rates[one.rate] / (Varispeed::on () ? Varispeed::ratio () : 1)));
		}
		const std::vector<std::string> sides = one.split ? split_sides (f) : std::vector<std::string> ({ f });
		const TempoMap::SharedPtr      map (TempoMap::use ());
		if (one.tempo && !one.type && map->n_tempos () == 1) {
			const double beats = DoubleableBeats (d.end.beats () - d.start.beats ()).to_double () * map->meter_at (d.start).note_value () / 4;
			for (auto const& w : sides) {
				write_tempo (w, map->tempo_at (d.start).quarter_notes_per_minute () * (Varispeed::on () ? Varispeed::ratio () : 1), map->meter_at (d.start), beats);
			}
		}
		made.insert (made.end (), sides.begin (), sides.end ());
	}
	if (ok && bounce_now.add) {
		add_to_project (*s, made);
	}
	notice (ok ? string_compose (_("Bounced \u201c%1\u201d"), name) : aborted ? std::string (_("Bounce canceled")) : std::string (_("The project could not be bounced")));
}

/* ---- without windows (logic_remote.cc) ---- */

static char const* const extensions[] = { ".wav", ".aiff", ".mp3", ".flac" };

static BounceSettings
settings_of (Session& s, ExportOrder const& o)
{
	static int const rates[] = { 44100, 48000, 88200, 96000, 192000 };
	BounceSettings   b;
	b.type        = o.format == 1;
	b.destination = o.format > 1 ? o.format - 1 : 0;
	b.depth       = o.depth;
	b.normalize   = o.normalize;
	b.dither      = o.dither;
	b.mode        = o.realtime;
	b.rate        = 1;
	b.tail        = false;
	for (int i = 0; i < 5; ++i) {
		if (o.rate < 0 ? s.nominal_sample_rate () == rates[i] : i == o.rate) {
			b.rate = i;
		}
	}
	return b;
}

/** what all of them need. @return what is wrong */
static std::string
ready_to_export (Session& s, ExportOrder& o)
{
	if (s.actively_recording ()) {
		return "It is recording";
	}
	if (!Glib::path_is_absolute (o.path)) {
		return "The path must be absolute";
	}
	if (!o.end) {
		o.end = last_sample (s);
	}
	return o.end > o.start ? "" : "There is nothing to export";
}

/** @return what is wrong with writing these files */
static std::string
can_write (ExportOrder const& o)
{
	for (auto const& f : o.made) {
		if (!o.replace && Glib::file_test (f, Glib::FILE_TEST_EXISTS)) {
			return "It exists already: " + f;
		}
	}
	return "";
}

/** only the files that are there now */
static std::string
ended (ExportOrder& o, bool ok, bool aborted)
{
	o.made.erase (std::remove_if (o.made.begin (), o.made.end (), [] (std::string const& f) { return !Glib::file_test (f, Glib::FILE_TEST_EXISTS); }), o.made.end ());
	return aborted ? "It was canceled" : !ok || o.made.empty () ? "It could not be exported" : "";
}

std::string
remote_bounce (Session& s, ExportOrder& o)
{
	std::string why = ready_to_export (s, o);
	if (!why.empty ()) {
		return why;
	}
	const std::string folder = Glib::path_get_dirname (o.path), name = without_extension (Glib::path_get_basename (o.path));
	o.made = { Glib::build_filename (folder, name + extensions[o.format]) };
	if (!(why = can_write (o)).empty ()) {
		return why;
	}
	bool       aborted = false;
	const bool ok      = bounce (s, settings_of (s, o), name, folder, o.start, o.end, aborted);
	return ended (o, ok, aborted);
}

std::string
remote_export_tracks (Session& s, ExportOrder& o)
{
	std::string why = ready_to_export (s, o);
	if (!why.empty ()) {
		return why;
	}
	Bouncer x;
	x.set_session (&s);
	if (!x.configure (settings_of (s, o))) {
		return "It could not be exported";
	}
	const Bouncer::Parts parts = track_parts (x, o.tracks.empty () ? heard_tracks (s) : RouteList (o.tracks.begin (), o.tracks.end ()), o.bypass);
	if (parts.empty ()) {
		return "There is nothing to export";
	}
	for (auto const& c : parts) {
		o.made.push_back (Glib::build_filename (o.path, c->name () + extensions[o.format]));
	}
	if (!(why = can_write (o)).empty ()) {
		return why;
	}
	g_mkdir_with_parents (o.path.c_str (), 0755);
	const bool ok = run_parts (x, parts, o.path, o.start, o.end);
	return ended (o, ok, x.status ()->aborted ());
}

std::string
remote_export_region (Session& s, ExportOrder& o, std::shared_ptr<Route> r, std::shared_ptr<Region> region)
{
	o.start         = region->position_sample ();
	o.end           = o.start + region->length_samples ();
	std::string why = ready_to_export (s, o);
	if (!why.empty ()) {
		return why;
	}
	const std::string folder = Glib::path_get_dirname (o.path);
	if (std::shared_ptr<MidiRegion> m = std::dynamic_pointer_cast<MidiRegion> (region)) {
		if (o.path.size () < 4 || g_ascii_strcasecmp (o.path.c_str () + o.path.size () - 4, ".mid")) {
			o.path += ".mid";
		}
		o.made = { o.path };
		if (!(why = can_write (o)).empty ()) {
			return why;
		}
		g_mkdir_with_parents (folder.c_str (), 0755);
		/* it is not written over a file that exists */
		::g_unlink (o.path.c_str ());
		return ended (o, m->do_export (o.path), false);
	}
	std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (region);
	std::shared_ptr<AudioTrack>  t = std::dynamic_pointer_cast<AudioTrack> (r);
	if (!a || !t) {
		return "This region cannot be exported";
	}
	const std::string name = without_extension (Glib::path_get_basename (o.path));
	o.made                 = { Glib::build_filename (folder, name + extensions[o.format]) };
	if (!(why = can_write (o)).empty ()) {
		return why;
	}
	Bouncer x;
	x.set_session (&s);
	if (!x.configure (settings_of (s, o))) {
		return "It could not be exported";
	}
	g_mkdir_with_parents (folder.c_str (), 0755);
	RegionExportChannelFactory from (&s, *a, *t, RegionExportChannelFactory::Fades);
	const bool                 ok = run_parts (x, { region_part (x, from, *a, name) }, folder, o.start, o.end);
	return ended (o, ok, x.status ()->aborted ());
}

} // namespace Logic
