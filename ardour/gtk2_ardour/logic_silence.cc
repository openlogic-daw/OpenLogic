/*
 * OpenLogic - Remove Silence from Audio Region
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <cmath>

#include <glibmm/main.h>

#include "ardour/audioregion.h"
#include "ardour/dB.h"
#include "ardour/session.h"
#include "ardour/strip_silence.h"

#include "editor.h"
#include "logic_dialogs.h"
#include "region_view.h"
#include "selection.h"

#include "pbd/i18n.h"

using namespace ARDOUR;

namespace Logic {

namespace {

typedef std::shared_ptr<AudioRegion> AudioPtr;

const double wide = 900, wave_x = 60, wave_y = 44, wave_w = 620, wave_h = 250;
const double fields_y = wave_y + wave_h + 24, row_h = 30, value_x = 330, value_w = 150;

/** what was used the last time */
struct Settings {
	double threshold = -31, silence = .1, attack = .006, release = 0;
	bool   zero = true;
} now;

struct Amount {
	char const* label;
	double*     value;
	double      step, min, max;
	char const* format;
};

Amount const amounts[] = {
	{ N_("Threshold"), &now.threshold, 1, -96, 0, "%.0f dB" },
	{ N_("Minimum Time to accept as Silence"), &now.silence, .01, .001, 10, "%.4f sec" },
	{ N_("Pre Attack-Time"), &now.attack, .001, 0, 1, "%.4f sec" },
	{ N_("Post Release-Time"), &now.release, .001, 0, 1, "%.4f sec" },
};

char const* const zero_label = N_("Search Zero Crossing");

class SilenceSheet : public Sheet
{
public:
	SilenceSheet (std::vector<AudioPtr> const& l, samplecnt_t rate)
		: Sheet (_("Remove Silence from Audio Region"), wide, fields_y + 5 * row_h + 60)
		, _regions (l)
		, _rate (rate)
	{
		const double y = sheet_height () - 44, ok = text_width (_("OK"), 13) + 34, no = text_width (_("Cancel"), 13) + 34;
		_buttons.push_back ({ _("Cancel"), wide - 22 - ok - 9 - no, y, no, false, [this] () { response (Gtk::RESPONSE_CANCEL); } });
		_buttons.push_back ({ _("OK"), wide - 22 - ok, y, ok, true, [this] () { response (Gtk::RESPONSE_OK); } });
		read_wave ();
		search ();
	}
	~SilenceSheet () { _later.disconnect (); }

	AudioIntervalMap const& silences ()
	{
		if (_later.connected ()) {
			_later.disconnect ();
			search ();
		}
		return _silences;
	}

private:
	/** loudest sample of each column of the first region */
	void read_wave ()
	{
		AudioRegion const&  r = *_regions.front ();
		const samplecnt_t   n = r.length_samples ();
		std::vector<Sample> buf (65536);
		_wave.assign ((size_t) wave_w, 0.f);
		for (uint32_t c = 0; c < r.n_channels (); ++c) {
			samplecnt_t got;
			for (samplepos_t p = 0; p < n && (got = r.read (buf.data (), p, std::min<samplecnt_t> (buf.size (), n - p), c)) > 0; p += got) {
				for (samplecnt_t i = 0; i < got; ++i) {
					float& top = _wave[(size_t) ((p + i) * _wave.size () / n)];
					top        = std::max (top, fabsf (buf[i]));
				}
			}
		}
	}

	/** the first place at or after @p at (before, with @p step -1) where the wave crosses zero */
	static samplepos_t crossing (AudioRegion const& r, samplepos_t at, int step)
	{
		const samplecnt_t   len = 2048;
		const samplepos_t   a   = std::max<samplepos_t> (0, step > 0 ? at : at - len + 1);
		std::vector<Sample> buf (len);
		const samplecnt_t   got = r.read (buf.data (), a, std::min (len, r.length_samples () - a), 0);
		for (samplepos_t i = at - a; i >= 0 && i < got && i + step >= 0 && i + step < got; i += step) {
			if ((buf[i] < 0) != (buf[i + step] < 0)) {
				return a + i;
			}
		}
		return at;
	}

	void search ()
	{
		_silences.clear ();
		_kept.clear ();
		_count = 0;
		for (auto const& r : _regions) {
			const samplepos_t   first = r->start_sample (), last = first + r->length_samples () - 1;
			InterThreadInfo     itt;
			AudioIntervalResult found;
			for (auto s : r->find_silence (dB_to_coefficient (now.threshold), std::max<samplecnt_t> (1, now.silence * _rate), 0, itt)) {
				/* what sounds begins a bit earlier and ends a bit later */
				if (s.first > first) {
					s.first += now.release * _rate;
					s.first  = now.zero ? first + crossing (*r, s.first - first, 1) : s.first;
				}
				if (s.second < last) {
					s.second -= now.attack * _rate;
					s.second = now.zero ? first + crossing (*r, s.second - first, -1) : s.second;
				}
				if (s.second > s.first) {
					found.push_back (s);
				}
			}
			samplepos_t at = first;
			auto        keep = [&] (samplepos_t to) {
				if (to > at) {
					++_count;
					if (r == _regions.front ()) {
						_kept.push_back ({ at - first, to - first });
					}
				}
			};
			for (auto const& s : found) {
				keep (s.first);
				at = s.second;
			}
			keep (last);
			_silences[r] = found;
		}
		redraw ();
	}

	/** many changes, a single search */
	void changed ()
	{
		if (!_later.connected ()) {
			_later = Glib::signal_idle ().connect ([this] () { search (); return false; });
		}
		redraw ();
	}

	void set (Amount const& f, double v)
	{
		*f.value = std::max (f.min, std::min (f.max, v));
		changed ();
	}

	std::vector<Field> fields ()
	{
		std::vector<Field> v;
		for (auto const& a : amounts) {
			v.push_back ({ _(a.label), shown (a), {}, true });
		}
		v.push_back ({ _(zero_label), now.zero ? "true" : "false", { "true", "false" }, true });
		return v;
	}

	std::string set_field (std::string const& label, std::string const& value)
	{
		for (auto const& a : amounts) {
			if (label == _(a.label)) {
				set (a, g_ascii_strtod (value.c_str (), 0));
				return "";
			}
		}
		if (label != _(zero_label)) {
			return "There is no field with that name";
		}
		now.zero = value == "true" || value == "1";
		changed ();
		return "";
	}

	std::string shown (Amount const& f) const
	{
		char buf[32];
		snprintf (buf, sizeof (buf), f.format, *f.value);
		return buf;
	}

	void body (cairo_t* cr, double, double)
	{
		const double mid = wave_y + wave_h / 2, len = _regions.front ()->length_samples ();
		fill_rect (cr, wave_x, wave_y, wave_w, wave_h, 0x0c0c0cff);
		for (int v = -100; v <= 100; v += 50) {
			text (cr, string_compose ("%1", v), wave_x - 8, mid - v * (wave_h / 2 - 6) / 100, 10, 0x999999ff, Right);
		}
		auto wave = [&] (Color c) {
			for (size_t i = 0; i < _wave.size (); ++i) {
				const double h = std::max (.5, std::min (1.f, _wave[i]) * (wave_h / 2 - 6));
				cairo_rectangle (cr, wave_x + i, mid - h, 1, 2 * h);
			}
			set_color (cr, c);
			cairo_fill (cr);
		};
		wave (0x23262eff);
		cairo_save (cr);
		for (auto const& k : _kept) {
			cairo_rectangle (cr, wave_x + k.first * wave_w / len, wave_y, (k.second - k.first) * wave_w / len, wave_h);
		}
		cairo_clip (cr);
		if (!_kept.empty ()) {
			wave (0x4c8dffff);
		}
		cairo_restore (cr);
		for (auto const& k : _kept) {
			cairo_rectangle (cr, floor (wave_x + k.first * wave_w / len) + .5, wave_y + .5, std::max (1., floor ((k.second - k.first) * wave_w / len) - 1), wave_h - 1);
		}
		set_color (cr, 0x2b64f9ff);
		cairo_set_line_width (cr, 1);
		cairo_stroke (cr);

		for (size_t i = 0; i < G_N_ELEMENTS (amounts); ++i) {
			const double yc = fields_y + i * row_h + 12;
			text (cr, _(amounts[i].label), value_x - 12, yc, 13, 0xbbbbbbff, Right);
			fill_rounded (cr, value_x, yc - 12, value_w, 24, 5, 0x333333ff);
			arrow (cr, value_x + 13, yc, -1);
			arrow (cr, value_x + value_w - 13, yc, 1);
			text (cr, shown (amounts[i]), value_x + value_w / 2, yc, 13, 0xffffffff, Center, 300, 0, Tabular);
		}
		const double yc = fields_y + 4 * row_h + 12;
		text (cr, _(zero_label), value_x - 12, yc, 13, 0xbbbbbbff, Right);
		check_box (cr, value_x, yc - 8, now.zero);
		text (cr, string_compose (_("%1 Regions"), _count), wave_x + wave_w + 24, mid, 20, 0xffffffff, Left, 400, 0, Tabular);
	}

	static void arrow (cairo_t* cr, double x, double y, int to)
	{
		cairo_move_to (cr, x - 2 * to, y - 4);
		cairo_line_to (cr, x + 2 * to, y);
		cairo_line_to (cr, x - 2 * to, y + 4);
		set_color (cr, 0xbbbbbbff);
		cairo_set_line_width (cr, 1.5);
		cairo_stroke (cr);
	}

	void body_press (double x, double y)
	{
		const int row = floor ((y - fields_y) / row_h);
		if (x < value_x || x >= value_x + value_w || y < fields_y || row > 4) {
			return;
		}
		if (row == 4) {
			now.zero = !now.zero;
			changed ();
			return;
		}
		Amount const& f = amounts[row];
		if (x < value_x + 26 || x >= value_x + value_w - 26) {
			set (f, *f.value + (x < value_x + 26 ? -f.step : f.step));
			return;
		}
		ask (area (), _(f.label), shown (f), [this, &f] (std::string const& s) { set (f, g_ascii_strtod (s.c_str (), 0)); });
	}

	std::vector<AudioPtr>                            _regions;
	samplecnt_t                                      _rate;
	std::vector<float>                               _wave;
	std::vector<std::pair<samplepos_t, samplepos_t>> _kept; ///< of the first region, from its beginning
	AudioIntervalMap                                 _silences;
	int                                              _count = 0;
	sigc::connection                                 _later;
};

} // namespace
} // namespace Logic

void
Editor::logic_remove_silence ()
{
	using namespace Logic;
	std::vector<AudioPtr> l;
	for (auto const& v : selection->regions) {
		if (AudioPtr r = std::dynamic_pointer_cast<AudioRegion> (v->region ())) {
			l.push_back (r);
		}
	}
	if (l.empty ()) {
		notice (_("Select an audio region first"));
		return;
	}
	SilenceSheet d (l, _session->sample_rate ());
	if (d.run () == Gtk::RESPONSE_OK) {
		StripSilence s (*_session, d.silences (), 0);
		apply_filter (s, _("remove silence"));
	}
}
