/*
 * OpenLogic - the Channel EQ
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <complex>
#include <map>

#include "ardour/audio_buffer.h"
#include "ardour/automation_control.h"
#include "ardour/buffer_set.h"
#include "ardour/plugin.h"
#include "ardour/plugin_insert.h"
#include "ardour/session.h"

#include "fft.h"
#include "gui_thread.h"
#include "logic_plugin_face.h"
#include "logic_plugins.h"
#include "logic_strip.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

/** Curve with a handle for each band */
class PluginControls::Eq : public PluginControls::Face
{
public:
	Eq (std::shared_ptr<PlugInsertBase> p)
		: Face (p, 720, T + H + V + B)
		, _hover (-1)
		, _grab (-1)
		, _sel (3)
		, _field (Point)
		, _x (0)
		, _y (0)
		, _f0 (0)
		, _g0 (0)
		, _insert (std::dynamic_pointer_cast<PluginInsert> (p))
		, _analyzer (false)
		, _waiting (false)
		, _over (false)
		, _asked (0)
	{
		std::shared_ptr<Plugin> g = p->plugin ();
		std::map<std::string, Control> by;
		for (uint32_t i = 0; i < g->parameter_count (); ++i) {
			bool           ok = false;
			const uint32_t n  = g->nth_parameter (i, ok);
			Control        c  = ok ? std::dynamic_pointer_cast<AutomationControl> (p->control (Evoral::Parameter (PluginAutomation, 0, n))) : Control ();
			if (c) {
				by[c->desc ().label] = c;
				_all.push_back (c);
			}
		}
		for (char const* n : { "LC", "L", "1", "2", "3", "4", "H", "HC" }) {
			const std::string k = n;
			Band              b;
			b.cut   = k == "LC" ? -1 : k == "HC" ? 1 : 0;
			b.shelf = k == "L" ? -1 : k == "H" ? 1 : 0;
			b.f     = by["Frequency " + k];
			b.g     = by[(b.cut ? "Order " : "Gain ") + k];
			b.w     = by[(b.cut ? "Q " : "Bandwidth ") + k];
			b.on    = by[b.cut ? (b.cut < 0 ? "Low Cut" : "High Cut") : "Filter " + k];
			if (b.f && b.g) {
				_bands.push_back (b);
			}
		}
		_master = by["Master Gain"] ? by["Master Gain"] : by["Gain"];
		clear_spectrum ();
		if (_insert) {
			_insert->AnalysisDataGathered.connect (_connection, invalidator (*this), std::bind (&Eq::gathered, this, std::placeholders::_1, std::placeholders::_2), gui_context ());
		}
		_timer = Timers::smooth_connect (sigc::mem_fun (*this, &Eq::analyze));
	}
	~Eq ()
	{
		_timer.disconnect ();
	}

private:
	enum Field { Point, Freq, Gain, Width };
	struct Band {
		Control f, g, w, on;
		int     shelf, cut;
		bool    active () const { return !on || on->get_value () > 0; }
		int     sections () const { return std::max (1, std::min (4, (int) rint (g->get_value ()))); }
		double  db () const { return cut ? 0 : g->get_value (); }
	};
	/* buttons of the bands, graph, values and the foot */
	static constexpr double T = 30, H = 290, V = 58, B = 28, range = 24;
	static constexpr int    points = 180;

	static Color color (int i)
	{
		static Color const c[] = { 0xd84c4cff, 0xe07b39ff, 0xd9a934ff, 0x86bd3dff, 0x3cb984ff, 0x3aa5cfff, 0x5a7ce6ff, 0xa164d8ff };
		return c[i % 8];
	}
	static Color faded (Color c, double a) { return (c & 0xffffff00) | (Color) rint (255 * a); }

	static double pos_of (double f) { return log (f / 20) / log (1000.); }
	static double freq_at (double x) { return 20 * pow (1000., x); }
	double        y_of (double db) const { return T + H / 2 - db / range * H / 2; }

	/** gain of a band at a frequency, from the usual second order filters */
	static double gain (Band const& b, double f, double sr)
	{
		if (!b.active ()) {
			return 0;
		}
		if (b.cut) {
			const int    n = b.sections ();
			const double r = tan (M_PI * f / sr) / tan (M_PI * std::min (b.f->get_value (), sr * .49) / sr);
			double       sum = 0;
			for (int i = 0; i < n; ++i) {
				const double               q = 1 / (2 * cos ((2 * i + 1) * M_PI / (4. * n))) * (i == n - 1 && b.w ? b.w->get_value () / .7071068 : 1);
				const std::complex<double> d (1 - r * r, r / q);
				sum += 20 * log10 (std::max (1e-9, (b.cut < 0 ? r * r : 1) / std::abs (d)));
			}
			return sum;
		}
		const double db = b.g->get_value ();
		if (fabs (db) < .01) {
			return 0;
		}
		const double A = pow (10, db / 40), w0 = 2 * M_PI * std::min (b.f->get_value (), sr * .49) / sr, cw = cos (w0), sw = sin (w0);
		double       b0, b1, b2, a0, a1, a2;
		if (b.shelf) {
			const double al = sw / 2 * M_SQRT2, q = 2 * sqrt (A) * al, k = b.shelf < 0 ? 1 : -1;
			b0 = A * ((A + 1) - k * (A - 1) * cw + q);
			b1 = k * 2 * A * ((A - 1) - k * (A + 1) * cw);
			b2 = A * ((A + 1) - k * (A - 1) * cw - q);
			a0 = (A + 1) + k * (A - 1) * cw + q;
			a1 = -k * 2 * ((A - 1) + k * (A + 1) * cw);
			a2 = (A + 1) + k * (A - 1) * cw - q;
		} else {
			const double bw = b.w ? b.w->get_value () : 1, al = sw * sinh (M_LN2 / 2 * bw * w0 / std::max (1e-6, sw));
			b0 = 1 + al * A;
			b1 = a1 = -2 * cw;
			b2 = 1 - al * A;
			a0 = 1 + al / A;
			a2 = 1 - al / A;
		}
		const std::complex<double> z = std::polar (1., -2 * M_PI * f / sr);
		return 20 * log10 (std::max (1e-9, std::abs ((b0 + z * (b1 + z * b2)) / (a0 + z * (a1 + z * a2)))));
	}

	double column () const { return design_width () / std::max<size_t> (1, _bands.size ()); }

	/** the band at a place and what of it */
	int at (double x, double y, Field& f) const
	{
		const double w = design_width ();
		f              = Point;
		if (y < T || (y >= T + H && y < T + H + V)) {
			f = y < T ? Point : y < T + H + 21 ? Freq : y < T + H + 38 ? Gain : Width;
			return std::max (0, std::min<int> (_bands.size () - 1, x / column ()));
		}
		if (y >= T + H) {
			return -1;
		}
		int    best = -1;
		double d    = 16;
		for (int i = 0; i < (int) _bands.size (); ++i) {
			const double k = hypot (x - pos_of (_bands[i].f->get_value ()) * w, y - y_of (_bands[i].db ()));
			if (_bands[i].active () && k < d) {
				d    = k;
				best = i;
			}
		}
		return best;
	}

	void curve (cairo_t* cr, double w, std::function<double (double)> f) const
	{
		cairo_new_path (cr);
		for (int i = 0; i <= 240; ++i) {
			cairo_line_to (cr, i / 240. * w, std::max (T - 4., std::min (T + H + 4, y_of (f (freq_at (i / 240.))))));
		}
	}

	/** its shape, on the button above */
	void shape (cairo_t* cr, Band const& b, double x, double y, Color c) const
	{
		cairo_new_path (cr);
		if (b.cut || b.shelf) {
			const double k = b.cut ? b.cut : b.shelf, l = b.cut ? 5 : 4;
			cairo_move_to (cr, x + k * 10, y + (b.cut ? l : -l));
			cairo_curve_to (cr, x + k * 3, y + (b.cut ? -l : -l), x + k * 2, y + (b.cut ? -l : l), x - k * 10, y + (b.cut ? -l : l));
		} else {
			cairo_move_to (cr, x - 10, y + 4);
			cairo_curve_to (cr, x - 3, y + 4, x - 4, y - 5, x, y - 5);
			cairo_curve_to (cr, x + 4, y - 5, x + 3, y + 4, x + 10, y + 4);
		}
		set_color (cr, c);
		cairo_set_line_width (cr, 1.6);
		cairo_stroke (cr);
	}

	void paint (cairo_t* cr, double w, double h)
	{
		const double sr = _all.empty () ? 48000 : _all[0]->session ().nominal_sample_rate ();
		const double cw = column ();
		fill_rect (cr, 0, 0, w, h, 0x121212ff);
		cairo_pattern_t* p = cairo_pattern_create_linear (0, T, 0, T + H);
		cairo_pattern_add_color_stop_rgb (p, 0, 0x0e / 255., 0x1a / 255., 0x2c / 255.);
		cairo_pattern_add_color_stop_rgb (p, 1, 0x0a / 255., 0x11 / 255., 0x1c / 255.);
		cairo_rectangle (cr, 0, T, w, H);
		cairo_set_source (cr, p);
		cairo_fill (cr);
		cairo_pattern_destroy (p);

		cairo_save (cr);
		cairo_rectangle (cr, 0, T, w, H);
		cairo_clip (cr);
		if (_analyzer) {
			cairo_new_path (cr);
			cairo_move_to (cr, 0, T + H);
			for (int i = 0; i < points; ++i) {
				cairo_line_to (cr, i / (points - 1.) * w, T + H - std::max (0., std::min (1., (_spectrum[i] + 84) / 90.)) * H);
			}
			cairo_line_to (cr, w, T + H);
			cairo_close_path (cr);
			set_color (cr, 0x5fd0b02e);
			cairo_fill_preserve (cr);
			set_color (cr, 0x7fe3c78c);
			cairo_set_line_width (cr, 1);
			cairo_stroke (cr);
		}
		for (double f : { 50., 100., 200., 500., 1000., 2000., 5000., 10000. }) {
			char b[16];
			snprintf (b, sizeof (b), f >= 1000 ? "%gk" : "%g", f >= 1000 ? f / 1000 : f);
			fill_rect (cr, rint (pos_of (f) * w), T, 1, H, 0xffffff14);
			text (cr, b, pos_of (f) * w + 4, T + H - 9, 10.5, 0x8093adff);
		}
		for (int g : { -18, -12, -6, 0, 6, 12, 18 }) {
			fill_rect (cr, 0, rint (y_of (g)), w, 1, g ? 0xffffff14 : 0xffffff3a);
			text (cr, g > 0 ? string_compose ("+%1", g) : g < 0 ? string_compose ("\u2212%1", -g) : std::string ("0"), w - 8, y_of (g) - 7, 10.5, 0x8093adff, Right);
		}

		/* what the band under the pointer does alone, in its colour */
		const int lit = _grab >= 0 ? _grab : _hover >= 0 ? _hover : _sel;
		if (lit >= 0 && lit < (int) _bands.size () && _bands[lit].active ()) {
			Band const& b = _bands[lit];
			const Color c = color (lit);
			curve (cr, w, [&] (double f) { return gain (b, std::min (f, sr * .49), sr); });
			cairo_line_to (cr, w, y_of (0));
			cairo_line_to (cr, 0, y_of (0));
			cairo_close_path (cr);
			set_color (cr, faded (c, .30));
			cairo_fill (cr);
			const double     x = pos_of (b.f->get_value ()) * w;
			cairo_pattern_t* s = cairo_pattern_create_linear (x - 26, 0, x + 26, 0);
			for (int k = 0; k < 3; ++k) {
				cairo_pattern_add_color_stop_rgba (s, k / 2., (c >> 24) / 255., ((c >> 16) & 0xff) / 255., ((c >> 8) & 0xff) / 255., k == 1 ? .26 : 0);
			}
			cairo_rectangle (cr, x - 26, T, 52, H);
			cairo_set_source (cr, s);
			cairo_fill (cr);
			cairo_pattern_destroy (s);
		}

		curve (cr, w, [&] (double f) {
			double g = 0;
			for (auto const& b : _bands) {
				g += gain (b, std::min (f, sr * .49), sr);
			}
			return g;
		});
		cairo_path_t* line = cairo_copy_path (cr);
		cairo_line_to (cr, w, y_of (0));
		cairo_line_to (cr, 0, y_of (0));
		cairo_close_path (cr);
		set_color (cr, 0x4a94f52c);
		cairo_fill (cr);
		cairo_append_path (cr, line);
		cairo_path_destroy (line);
		set_color (cr, 0xcfe4ffff);
		cairo_set_line_width (cr, 2);
		cairo_stroke (cr);

		for (size_t i = 0; i < _bands.size (); ++i) {
			Band const& b = _bands[i];
			if (!b.active ()) {
				continue;
			}
			const double x = pos_of (b.f->get_value ()) * w, y = y_of (b.db ());
			const bool   on = (int) i == lit;
			if (on) {
				cairo_new_path (cr);
				cairo_arc (cr, x, y, 14, 0, 2 * M_PI);
				set_color (cr, faded (color (i), .35));
				cairo_fill (cr);
			}
			cairo_new_path (cr);
			cairo_arc (cr, x, y, on ? 7.5 : 6, 0, 2 * M_PI);
			set_color (cr, on ? 0xffffffff : color (i));
			cairo_fill_preserve (cr);
			set_color (cr, on ? color (i) : 0x00000080);
			cairo_set_line_width (cr, on ? 3 : 1);
			cairo_stroke (cr);
		}
		cairo_restore (cr);

		for (size_t i = 0; i < _bands.size (); ++i) {
			Band const&  b  = _bands[i];
			const bool   on = b.active (), sel = (int) i == lit;
			const Color  c  = color (i);
			const double x = i * cw, cx = x + cw / 2, f = b.f->get_value ();
			fill_rounded (cr, cx - 19, 5, 38, 20, 5, on ? faded (c, .85) : 0x2c2c2cff);
			shape (cr, b, cx, 15, on ? 0xffffffff : 0x8a8a8aff);
			if (sel) {
				fill_rect (cr, x + 2, T + H, cw - 4, V, faded (c, .16));
			}
			char s[32];
			snprintf (s, sizeof (s), f >= 1000 ? "%.2f kHz" : "%.1f Hz", f >= 1000 ? f / 1000 : f);
			text (cr, s, cx, T + H + 12, 11, on ? c : 0x6a6a6aff, Center, 400);
			if (b.cut) {
				snprintf (s, sizeof (s), "%d dB/Oct", 12 * b.sections ());
			} else {
				snprintf (s, sizeof (s), "%+.1f dB", b.g->get_value ());
			}
			text (cr, s, cx, T + H + 29, 11, on ? 0xdcdcdcff : 0x6a6a6aff, Center);
			if (b.w) {
				const double v = b.w->get_value (), q = b.cut ? v : sqrt (pow (2, v)) / (pow (2, v) - 1);
				snprintf (s, sizeof (s), "%.2f", q);
				text (cr, s, cx, T + H + 46, 11, on ? 0xbbbbbbff : 0x6a6a6aff, Center);
			}
		}

		fill_rounded (cr, 8, h - B + 4, 74, 20, 5, _analyzer ? 0x025ca1ff : _over ? 0x3d3d3dff : 0x2c2c2cff);
		text (cr, _("Analyzer"), 45, h - B + 14, 11.5, 0xecececff, Center);
		text (cr, _("Frequency, Gain / Slope and Q: drag up or down"), w - 10, h - B + 14, 11, 0x7d7d7dff, Right);
		veil (cr, w, h);
	}

	/* ---- analyzer ---- */

	/** The engine gives a spectrum about ten times per second. The curve goes
	 * to it in between: up at once, down at 26 dB per second */
	void analyze ()
	{
		if (!_analyzer || !_insert || !get_mapped ()) {
			return;
		}
		const gint64 now    = g_get_monotonic_time ();
		const double passed = _clock.lap ();
		if (!_waiting) {
			_waiting = true;
			_asked   = now;
			_insert->collect_signal_for_analysis (4096);
		} else if (now - _asked > 400000) {
			/* the engine is not running */
			std::fill (_target, _target + points, -120.f);
		}
		bool moved = false;
		for (int i = 0; i < points; ++i) {
			const float was = _spectrum[i], to = _target[i];
			_spectrum[i]    = to > was ? was + (to - was) * (1 - exp (-passed / .03)) : std::max<float> (to, was - 26 * passed);
			/* below -84 it is not seen */
			moved = moved || (fabs (_spectrum[i] - was) > .01 && std::max (was, _spectrum[i]) > -84);
		}
		if (moved) {
			queue_draw ();
		}
	}
	void gathered (BufferSet*, BufferSet* out)
	{
		_waiting = false;
		if (!_analyzer || !_insert) {
			return;
		}
		GTKArdour::FFT& t = *_fft;
		t.reset ();
		for (uint32_t i = 0; i < _insert->output_streams ().n_audio (); ++i) {
			t.analyze (out->get_audio (i).data (), GTKArdour::FFT::HANN);
		}
		t.calculate ();
		const double hz = _insert->session ().nominal_sample_rate () / 4096.;
		for (int i = 0; i < points; ++i) {
			const int a = std::max (1, (int) rint (freq_at ((i - .5) / (points - 1)) / hz)), b = std::min<int> (t.bins () - 2, std::max<int> (a, rint (freq_at ((i + .5) / (points - 1)) / hz)));
			float     m = 1e-12;
			for (int k = a; k <= b; ++k) {
				m = std::max (m, t.power_at_bin (k));
			}
			/* treble has less energy: 3 dB for each octave, as usual */
			_target[i] = 10 * log10f (m) + 6 + 3 * log2 (freq_at (i / (points - 1.)) / 1000);
		}
	}
	void clear_spectrum ()
	{
		std::fill (_spectrum, _spectrum + points, -120.f);
		std::fill (_target, _target + points, -120.f);
	}

	/* ---- mouse ---- */

	static void put (Control c, double v) { c->set_value (std::max (c->lower (), std::min (c->upper (), v)), Controllable::NoGroup); }

	bool on_button_press_event (GdkEventButton* ev)
	{
		const double x = ev->x / scale (), y = ev->y / scale (), h = T + H + V + B;
		Field        f;
		const int    i = at (x, y, f);
		if (ev->button != 1) {
			return true;
		}
		if (y > h - B) {
			if (ev->type == GDK_BUTTON_PRESS && x > 8 && x < 82) {
				_analyzer = !_analyzer;
				if (_analyzer && !_fft) {
					_fft.reset (new GTKArdour::FFT (4096));
				}
				clear_spectrum ();
				queue_draw ();
			}
			return true;
		}
		if (i < 0) {
			return true;
		}
		Band& b = _bands[i];
		_sel    = i;
		if (y < T) {
			if (ev->type == GDK_BUTTON_PRESS && b.on) {
				put (b.on, b.active () ? 0 : 1);
			}
		} else if (ev->type == GDK_2BUTTON_PRESS) {
			release ();
			Control c = f == Freq ? b.f : f == Width ? b.w : b.cut && f == Point ? Control () : b.g;
			if (c) {
				put (c, c->normal ());
			}
		} else if (ev->type == GDK_BUTTON_PRESS) {
			_grab  = i;
			_field = f;
			_x     = x;
			_y     = y;
			_f0    = pos_of (b.f->get_value ());
			_g0    = f == Width && b.w ? b.w->get_value () : b.g->get_value ();
			for (Control c : used (b)) {
				touch (c, true);
			}
		}
		queue_draw ();
		return true;
	}
	/** the controls that move */
	std::vector<Control> used (Band const& b) const
	{
		if (_field == Point) {
			return b.cut ? std::vector<Control> { b.f } : std::vector<Control> { b.f, b.g };
		}
		Control c = _field == Freq ? b.f : _field == Gain ? b.g : b.w;
		return c ? std::vector<Control> { c } : std::vector<Control> ();
	}
	void release ()
	{
		if (_grab >= 0) {
			for (Control c : used (_bands[_grab])) {
				touch (c, false);
			}
			_grab = -1;
		}
	}
	bool on_button_release_event (GdkEventButton*)
	{
		release ();
		queue_draw ();
		return true;
	}
	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		const double x = ev->x / scale (), y = ev->y / scale ();
		if (_grab >= 0) {
			Band&        b  = _bands[_grab];
			const double k  = ev->state & GDK_SHIFT_MASK ? .15 : 1, up = (_y - y) * k;
			switch (_field) {
				case Point:
					put (b.f, freq_at (_f0 + (x - _x) * k / design_width ()));
					if (!b.cut) {
						put (b.g, _g0 + up / (H / 2) * range);
					}
					break;
				case Freq:
					put (b.f, freq_at (_f0 + up / 300));
					break;
				case Gain:
					put (b.g, b.cut ? rint (_g0 + up / 24) : _g0 + up * .1);
					break;
				case Width:
					if (b.w) {
						/* up is narrower: more Q */
						put (b.w, _g0 * pow (2, (b.cut ? up : -up) / 50));
					}
					break;
			}
			return true;
		}
		Field      f;
		const int  i    = at (x, y, f);
		const bool over = y > T + H + V && x > 8 && x < 82;
		if (i != _hover || over != _over) {
			_hover = i;
			_over  = over;
			queue_draw ();
		}
		return false;
	}
	bool on_leave_notify_event (GdkEventCrossing*)
	{
		_hover = -1;
		_over  = false;
		queue_draw ();
		return false;
	}
	/** width of the band */
	bool on_scroll_event (GdkEventScroll* ev)
	{
		Field     f;
		const int i = _grab >= 0 ? _grab : at (ev->x / scale (), ev->y / scale (), f);
		if (i >= 0 && _bands[i].w) {
			const bool up = ev->direction == GDK_SCROLL_UP;
			put (_bands[i].w, _bands[i].w->get_value () * (up != (bool) _bands[i].cut ? 1.1 : 1 / 1.1));
		}
		return true;
	}

	std::vector<Band>               _bands;
	Control                         _master;
	int                             _hover, _grab, _sel;
	Field                           _field;
	double                          _x, _y, _f0, _g0;
	std::shared_ptr<PluginInsert>   _insert;
	std::unique_ptr<GTKArdour::FFT> _fft;
	PBD::ScopedConnection           _connection;
	sigc::connection                _timer;
	bool                            _analyzer, _waiting, _over;
	gint64                          _asked;
	float                           _spectrum[points], _target[points];
	Stopwatch                       _clock;
};

PluginControls::Face*
PluginControls::channel_eq (std::shared_ptr<PlugInsertBase> p)
{
	return new Eq (p);
}

/* ---- the Channel EQ of a project of Logic ----
 * For each band: on, frequency, gain (or slope), and Q. The slope is in steps of
 * 6 dB for each octave, and here in steps of 12 */

static char const* const eq_bands[] = { "LC", "L", "1", "2", "3", "4", "H", "HC" };

typedef std::map<std::string, std::shared_ptr<AutomationControl>> EqControls;

static EqControls
eq_controls (std::shared_ptr<PluginInsert> p)
{
	EqControls                    by;
	std::shared_ptr<Plugin> const g = p->plugin ();
	for (uint32_t i = 0; i < g->parameter_count (); ++i) {
		bool           ok = false;
		const uint32_t n  = g->nth_parameter (i, ok);
		if (std::shared_ptr<AutomationControl> c = ok ? std::dynamic_pointer_cast<AutomationControl> (p->control (Evoral::Parameter (PluginAutomation, 0, n))) : std::shared_ptr<AutomationControl> ()) {
			by[c->desc ().label] = c;
		}
	}
	return by;
}

std::shared_ptr<AutomationControl>
eq_control (std::shared_ptr<PluginInsert> p, int number)
{
	EqControls by = eq_controls (p);
	if (number == 33) {
		return by["Master Gain"];
	}
	if (number < 1 || number > 32) {
		return std::shared_ptr<AutomationControl> ();
	}
	const int         band = (number - 1) / 4;
	const bool        cut  = band == 0 || band == 7;
	const std::string k    = eq_bands[band];
	switch ((number - 1) % 4) {
		case 0: return by[cut ? (band ? "High Cut" : "Low Cut") : "Filter " + k];
		case 1: return by["Frequency " + k];
		case 2: return by[(cut ? "Order " : "Gain ") + k];
		default: return by[(cut ? "Q " : "Bandwidth ") + k];
	}
}

double
eq_value (int number, double v, bool to_logic)
{
	const int  band = (number - 1) / 4, what = (number - 1) % 4;
	const bool cut  = band == 0 || band == 7;
	if (number < 1 || number > 32) {
		return v;
	}
	if (cut && what == 2) {
		return to_logic ? v * 2 : std::max (1., std::min (4., ceil (v / 2)));
	}
	if (!cut && what == 3) {
		/* from the Q of a bell to its width in octaves */
		return to_logic ? 1 / (2 * sinh (M_LN2 / 2 * v)) : 2 / M_LN2 * asinh (1 / (2 * std::max (.05, v)));
	}
	return v;
}

/** the range of each one in Logic, and if it is even in the ear */
static bool
eq_range (int number, double& lo, double& hi)
{
	const int  band = (number - 1) / 4, what = (number - 1) % 4;
	const bool cut  = band == 0 || band == 7;
	lo = 0;
	hi = 1;
	if (number == 33) {
		lo = -24;
		hi = 24;
		return false;
	}
	if (what == 1) {
		lo = 20;
		hi = 20000;
		return true;
	}
	if (what == 2) {
		lo = cut ? 1 : -24;
		hi = cut ? 8 : 24;
		return false;
	}
	if (what == 3) {
		lo = .1;
		hi = 100;
		return true;
	}
	return false;
}

double
eq_from_unit (int number, double v)
{
	double     lo, hi;
	const bool ear = eq_range (number, lo, hi);
	return ear ? lo * pow (hi / lo, v) : lo + v * (hi - lo);
}

double
eq_to_unit (int number, double v)
{
	double     lo, hi;
	const bool ear = eq_range (number, lo, hi);
	return ear ? log (v / lo) / log (hi / lo) : (v - lo) / (hi - lo);
}

void
set_eq_values (std::shared_ptr<PluginInsert> p, std::vector<float> const& v)
{
	for (int i = 1; i <= 33 && i < (int) v.size (); ++i) {
		if (std::shared_ptr<AutomationControl> c = eq_control (p, i)) {
			c->set_value (std::max (c->lower (), std::min (c->upper (), eq_value (i, v[i], false))), Controllable::NoGroup);
		}
	}
}

std::vector<float>
eq_values (std::shared_ptr<PluginInsert> p, std::vector<float> v)
{
	v.resize (std::max<size_t> (v.size (), 34));
	for (int i = 1; i <= 33; ++i) {
		if (std::shared_ptr<AutomationControl> c = eq_control (p, i)) {
			const double now = c->get_value ();
			/* what was not changed stays as it was, also if it is not the same here */
			if (fabs (eq_value (i, v[i], false) - now) > 1e-4 * std::max (1., fabs (now))) {
				v[i] = eq_value (i, now, true);
			}
		}
	}
	return v;
}

} // namespace Logic
