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

#include <glib/gstdio.h>
#include <glibmm/main.h>
#include <glibmm/miscutils.h>
#include <ytkmm/filechooserdialog.h>
#include <ytkmm/stock.h>

#include "ardour/audio_track.h"
#include "ardour/export_filename.h"
#include "ardour/export_format_manager.h"
#include "ardour/export_format_specification.h"
#include "ardour/export_formats.h"
#include "ardour/export_profile_manager.h"
#include "ardour/export_status.h"
#include "ardour/location.h"
#include "ardour/profile.h"
#include "ardour/session.h"
#include "ardour/session_directory.h"
#include "ardour/simple_export.h"

#include "editor.h"
#include "gui_thread.h"
#include "logic_dialogs.h"
#include "logic_editors.h"
#include "logic_menus.h"
#include "logic_panels.h"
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
	bool tail;
	BounceSettings () : destination (0), mode (0), normalize (0), type (0), depth (0), rate (0), dither (0), tail (true) {}
};
BounceSettings bounce_now;

class Bouncer : public ARDOUR::SimpleExport
{
public:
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
			f->set_codec_quality (320);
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
};

static const double sheet_w = 683.4;

class BounceSheet : public Sheet
{
public:
	BounceSheet (Session& s, std::string const& name, timepos_t const& a, timepos_t const& b)
		: Sheet (string_compose (_("Bounce \u201c%1\u201d"), name), sheet_w, title_h + 18 + 5 * 31 + 22 + 26 + 18)
		, start (a)
		, end (b)
		, _s (s)
		, _hover (-1)
	{
		const double w = sheet_w, h = sheet_height (), pw = text_width (_("OK"), 13) + 34, cw = text_width (_("Cancel"), 13) + 34;
		_buttons.push_back ({ _("Cancel"), w - 22 - pw - 9 - cw, h - 44, cw, false, [this] () { response (Gtk::RESPONSE_CANCEL); } });
		_buttons.push_back ({ _("OK"), w - 22 - pw, h - 44, pw, true, [this] () { response (Gtk::RESPONSE_OK); } });
		_rows = {
			{ 0, 0, _("Destination"), { _("Uncompressed"), "MP3", "FLAC" }, &bounce_now.destination },
			{ 0, 1, _("Start"), {}, 0 },
			{ 0, 2, _("End"), {}, 0 },
			{ 0, 3, _("Mode"), { _("Offline"), _("Realtime") }, &bounce_now.mode },
			{ 0, 4, _("Normalize"), { _("Overload Protection Only"), _("On"), _("Off") }, &bounce_now.normalize },
			{ 1, 0, _("File Type"), { "WAVE", "AIFF" }, &bounce_now.type },
			{ 1, 1, _("Bit Depth"), { "24-bit", "16-bit", "32-bit float" }, &bounce_now.depth },
			{ 1, 2, _("Sample Rate"), { "44.1 kHz", "48 kHz", "88.2 kHz", "96 kHz", "192 kHz" }, &bounce_now.rate },
			{ 1, 3, _("Dithering"), { _("None"), _("Triangular"), _("Noise Shaping") }, &bounce_now.dither },
		};
	}

	timepos_t start, end;

private:
	struct Row {
		int                      col, row;
		std::string              label;
		std::vector<std::string> names;
		int*                     value;
	};

	double box_x (Row const& r) const { return 22 + r.col * 330.7 + 118 + 10; }
	double box_w (Row const& r) const { return r.value == &bounce_now.normalize ? std::max (148., text_width (r.names[*r.value], 13) + 32) : 148; }
	double box_y (Row const& r) const { return title_h + 18 + r.row * 31 + 3.5; }
	bool   dead (Row const& r) const { return (r.value == &bounce_now.type && bounce_now.destination) || (r.value == &bounce_now.depth && bounce_now.destination == 1) || (r.value == &bounce_now.dither && (bounce_now.destination == 1 || bounce_now.depth == 2)); }
	int    row_at (double x, double y) const
	{
		for (size_t i = 0; i < _rows.size (); ++i) {
			const double bx = box_x (_rows[i]), by = box_y (_rows[i]);
			if (x >= bx && x < bx + box_w (_rows[i]) && y >= by && y < by + 24 && !dead (_rows[i])) {
				return i;
			}
		}
		return -1;
	}

	void body (cairo_t* cr, double, double h)
	{
		for (size_t i = 0; i < _rows.size (); ++i) {
			Row const&   r = _rows[i];
			const double x = box_x (r), y = box_y (r);
			const Color  a = dead (r) ? 0x66 : 0xff;
			text (cr, r.label, x - 10, y + 12, 13, 0xbbbbbb00 | a, Right);
			if (r.value) {
				fill_rounded (cr, x, y, box_w (r), 24, 5, (_hover == (int) i ? 0x40404000 : 0x33333300) | a);
				text (cr, r.names[*r.value], x + 8, y + 12, 13, 0xffffff00 | a, Left, 300, box_w (r) - 30);
				icon (cr, "sube_baja", x + box_w (r) - 20, y + 6, 12, 0xbbbbbb00 | a);
			} else {
				fill_rounded (cr, x, y, 148, 24, 4, 0x0f0f0fff);
				text (cr, position_text (r.row == 1 ? start : end, false), x + 9, y + 12, 13, 0xffffffff, Left, 300, 0, Tabular);
			}
		}
		char buf[32];
		snprintf (buf, sizeof (buf), "%.1f", start.distance (end).samples () / (double) _s.nominal_sample_rate ());
		text (cr, string_compose (_("Time %1 s"), buf), 22, h - 31, 11.5, 0x999999ff);
	}

	void body_press (double x, double y)
	{
		const int i = row_at (x, y);
		if (i < 0) {
			return;
		}
		Row const& r = _rows[i];
		if (r.value) {
			int* v = r.value;
			popup (r.names, *v, box_x (r), box_y (r) + 24, [v] (int n) { *v = n; });
			return;
		}
		const bool first = r.row == 1;
		ask (area (), first ? _("Start") : _("End"), position_text (first ? start : end, false), [this, first] (std::string const& s) {
			int b = 1, t = 1, d = 1;
			if (sscanf (s.c_str (), "%d%*[^0-9]%d%*[^0-9]%d", &b, &t, &d) < 1 || b < 1) {
				return;
			}
			const TempoMap::SharedPtr map (TempoMap::use ());
			const timepos_t           p (map->quarters_at (BBT_Argument (b, std::max (1, std::min (t, map->meter_at (BBT_Argument (b, 1, 0)).divisions_per_bar ())), 0)));
			(first ? start : end) = p;
			if (end <= start) {
				end = timepos_t (map->quarters_at (BBT_Argument (map->bbt_at (start).bars + 1, 1, 0)));
			}
			redraw ();
		});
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
	int              _hover;
};

class BounceProgress : public Sheet
{
public:
	BounceProgress (std::shared_ptr<ExportStatus> st)
		: Sheet (_("Bouncing\u2026"), 420, title_h + 18 + 30 + 18 + 26 + 18)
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
		samplepos_t last = 0;
		for (auto const& r : held (s->get_tracks ())) {
			if (std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (r)) {
				if (t->playlist () && !t->playlist ()->empty ()) {
					last = std::max (last, t->playlist ()->get_extent ().second.samples ());
				}
			}
		}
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
	static bool first = true;
	if (first) {
		static int const rates[] = { 44100, 48000, 88200, 96000, 192000 };
		for (int i = 0; i < 5; ++i) {
			if (s->nominal_sample_rate () == rates[i]) {
				bounce_now.rate = i;
			}
		}
		first = false;
	}
	BounceSheet d (*s, s->snap_name (), a, b);
	if (d.run () != Gtk::RESPONSE_OK) {
		return;
	}

	Gtk::FileChooserDialog save (_("Bounce"), Gtk::FILE_CHOOSER_ACTION_SAVE);
	save.add_button (Gtk::Stock::CANCEL, Gtk::RESPONSE_CANCEL);
	save.add_button (_("Bounce"), Gtk::RESPONSE_OK);
	save.set_default_response (Gtk::RESPONSE_OK);
	save.set_current_folder (s->session_directory ().export_path ());
	save.set_current_name (s->snap_name ());
	save.set_do_overwrite_confirmation (true);
	if (save.run () != Gtk::RESPONSE_OK) {
		return;
	}
	save.hide ();
	std::string       name = Glib::path_get_basename (save.get_filename ());
	std::string const dir  = Glib::path_get_dirname (save.get_filename ());
	for (char const* x : { ".wav", ".aiff", ".mp3", ".flac" }) {
		const size_t l = strlen (x);
		if (name.size () > l && !g_ascii_strcasecmp (name.c_str () + name.size () - l, x)) {
			name.resize (name.size () - l);
		}
	}

	Bouncer x;
	x.set_session (s);
	x.set_name (name);
	x.set_folder (dir);
	x.set_range (d.start.samples (), d.end.samples ());
	x.set_realtime (bounce_now.mode == 1);
	if (!x.configure (bounce_now)) {
		notice (_("The project could not be bounced"));
		return;
	}
	BounceProgress p (x.status ());
	p.set_transient_for (ARDOUR_UI::instance ()->main_window ());
	p.set_position (Gtk::WIN_POS_CENTER_ON_PARENT);
	p.show ();
	const bool ok      = x.run_export ();
	const bool aborted = x.status ()->aborted ();
	p.hide ();
	notice (ok ? string_compose (_("Bounced \u201c%1\u201d"), name) : aborted ? std::string (_("Bounce canceled")) : std::string (_("The project could not be bounced")));
}

} // namespace Logic
