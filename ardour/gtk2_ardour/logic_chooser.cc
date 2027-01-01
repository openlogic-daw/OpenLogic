/*
 * OpenLogic - Choose a Project
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <vector>

#include <glibmm.h>

#include <ydk/gdkkeysyms.h>
#include <ytkmm/filechooserdialog.h>
#include <ytkmm/fixed.h>
#include <ytkmm/stock.h>
#include <ytkmm/toggleaction.h>

#include "pbd/id.h" /* before compose.h, which prints it */
#include "pbd/compose.h"
#include "pbd/replace_all.h"

#include "gtkmm2ext/actions.h"
#include "gtkmm2ext/utils.h"

#include "ardour/audio_backend.h"
#include "ardour/audioengine.h"
#include "ardour/filename_extensions.h"
#include "ardour/filesystem_paths.h"
#include "ardour/rc_configuration.h"

#include "logic_bar.h"
#include "logic_dialogs.h"
#include "logic_menus.h"
#include "logic_widgets.h"
#include "session_dialog.h"
#include "utils.h"

#include "pbd/i18n.h"

using namespace std;
using namespace Gtk;
using namespace Glib;
using namespace PBD;
using namespace ARDOUR;
using namespace ARDOUR_UI_UTILS;

/* ---- Choose a Project ----
 * What is seen is painted here. The lists behind it are those of the
 * widgets of this dialog, which stay hidden. */

static char const* const frame_rates[] = { "23.976", "24", "24.975", "25", "29.97", "29.97 df", "30", "30 df", "59.94", "60" };

class SessionDialog::Chooser : public Logic::Area
{
public:
	Logic::Skin skin () const { return Logic::NoSkin; }
	Chooser (SessionDialog& d)
		: Logic::Area (840, 504) /* drawn as 700 x 420, 1.2 times larger */
		, _d (d)
		, _section (0)
		, _sel (1)
		, _hover (-1)
		, _details (false)
		, _scroll (0)
	{
		add_events (Gdk::BUTTON_PRESS_MASK | Gdk::POINTER_MOTION_MASK | Gdk::LEAVE_NOTIFY_MASK | Gdk::SCROLL_MASK);
	}

	static constexpr double Z = 1.2;

	/** what is chosen makes a new one: it has a name, a tempo... */
	bool new_project () const { return _section < 1 || _section > 3; }

	void show_section (int s)
	{
		_section          = s;
		_scroll           = 0;
		_items.clear ();
		if (s == 0) {
			_items.push_back ({ _("Quick Start"), _("A beat-ready setup with drum kit, step sequencer, synth bass and an open audio track"), Gtk::TreeIter () });
			_items.push_back ({ _("Empty Project"), _("Create an empty project"), Gtk::TreeIter () });
			_items.push_back ({ _("Live Loops"), _("A grid of cells to play loops and patterns, without a timeline"), Gtk::TreeIter () });
		} else if (s == 1 && _d.recent_session_model) {
			Gtk::TreeModel::Children c = _d.recent_session_model->children ();
			for (Gtk::TreeIter i = c.begin (); i != c.end (); ++i) {
				const string n = (*i)[_d.recent_session_columns.visible_name], t = (*i)[_d.recent_session_columns.time_formatted], r = (*i)[_d.recent_session_columns.sample_rate], p = (*i)[_d.recent_session_columns.fullpath];
				_items.push_back ({ n, string_compose ("%1    %2    %3", t, r, Glib::path_get_dirname (p)), i });
			}
			std::sort (_items.begin (), _items.end (), [this] (Item const& a, Item const& b) {
				const int64_t x = (*a.it)[_d.recent_session_columns.time_modified], y = (*b.it)[_d.recent_session_columns.time_modified];
				return x > y;
			});
		} else if ((s == 4 || s == 5) && _d.template_model) {
			Gtk::TreeModel::Children c = _d.template_model->children ();
			for (Gtk::TreeIter i = c.begin (); i != c.end (); ++i) {
				const bool   mine = (*i)[_d.session_template_columns.removable];
				const string path = (*i)[_d.session_template_columns.path], n = (*i)[_d.session_template_columns.name];
				string       t = (*i)[_d.session_template_columns.description];
				if (path.empty () || mine != (s == 5)) {
					continue;
				}
				std::replace (t.begin (), t.end (), '\n', ' ');
				_items.push_back ({ n, t, i });
			}
		}
		_sel = s == 0 ? 1 : 0; /* Empty Project */
		apply ();
		lay ();
	}

	void lay ()
	{
		const bool project = new_project ();
		const int  extra   = !_details ? 0 : project ? 158 : 40;
		set_design_size (700 * Z, (420 + extra) * Z);
		_d._logic_new.set_size_request (Logic::px (200 * Z), Logic::px (17 * Z));
		_details && project ? _d._logic_new.show () : _d._logic_new.hide ();
		_details && _section == 1 ? _d._disable_plugins.show () : _d._disable_plugins.hide ();
		queue_draw ();
	}

	/** tell the dialog what is chosen */
	void apply ()
	{
		_setup.use = _section == 0;
		Logic::set_project_setup (_setup);
		Logic::set_project_start (_section == 0 && _sel >= 0 ? (Logic::ProjectStart) (_sel + 1) : Logic::StartNothing);
		if (_section == 1) {
			_d._tabs.set_current_page (1);
			_d.recent_session_display.get_selection ()->unselect_all ();
			if (_sel < (int) _items.size ()) {
				_d.recent_session_display.get_selection ()->select (_items[_sel].it);
			}
		} else {
			_d._tabs.set_current_page (0);
			if (_section == 0) {
				_d.template_chooser.get_selection ()->select (_d.template_model->children ().begin ());
			} else if (_sel < (int) _items.size ()) {
				_d.template_chooser.get_selection ()->select (_items[_sel].it);
			}
		}
		queue_draw ();
	}

	bool ready () const { return _sel < (int) _items.size () && _d.open_button->get_sensitive (); }

	bool key (GdkEventKey* ev)
	{
		int d = 0;
		switch (ev->keyval) {
			case GDK_Escape:
				_d.cancel_button_pressed (0);
				return true;
			case GDK_Return:
			case GDK_KP_Enter:
				if (ready ()) {
					_d.open_button_pressed (0);
				}
				return true;
			case GDK_Left: d = -1; break;
			case GDK_Right: d = 1; break;
			case GDK_Up: d = -4; break;
			case GDK_Down: d = 4; break;
			default: return false;
		}
		if (_d.new_name_entry.has_focus () && _d._logic_new.get_visible ()) {
			return false;
		}
		if (_sel + d >= 0 && _sel + d < (int) _items.size ()) {
			_sel += d;
			const double y = 46 + _sel / 4 * 106 - _scroll;
			if (y < 46) {
				_scroll -= 46 - y;
			} else if (y > 236) {
				_scroll += y - 236;
			}
			apply ();
		}
		return true;
	}

protected:
	void paint (cairo_t* cr, double w, double h)
	{
		using namespace Logic;
		cairo_scale (cr, Z, Z);
		w /= Z;
		h /= Z;
		static char const* const names[] = { N_("New Project"), N_("Recent"), N_("Live Loops Grids"), N_("Demo Projects"), N_("Project Templates"), N_("My Templates") };
		static char const* const icons[] = { "documento", "reciente", "rejilla", "documento", "carpeta", "carpeta" };

		fill_rect (cr, 0, 0, w, h, 0x1c1b1dff);
		fill_rounded (cr, 5, 5, 141, h - 10, 12, 0x2b2a2eff);
		fill_rounded (cr, 6, 6, 139, h - 12, 11, 0x131217ff);
		/* this one has a size of its own: it cannot be made larger */
		window_button (cr, MinimizeButton, w - 62, 17, 0xd0d0d0ff, 8);
		window_button (cr, MaximizeButton, w - 41, 17, 0x5a5a5aff, 8);
		window_button (cr, CloseButton, w - 20, 17, 0xd0d0d0ff, 8);
		for (int i = 0; i < 6; ++i) {
			const double y  = 48 + i * 21.5;
			const Logic::Color c  = i == _section ? 0x2f7bf6ff : 0xe6e6e6ff;
			const Logic::Color bg = i == _section ? 0x1f2026ff : 0x131217ff;
			if (i == _section) {
				fill_rounded (cr, 12, y - 10.5, 129, 21, 5, bg);
			}
			if (i == 1) {
				cairo_new_path (cr);
				cairo_arc (cr, 24.5, y, 5.2, 0, 2 * M_PI);
				cairo_move_to (cr, 24.5, y - 3);
				cairo_line_to (cr, 24.5, y);
				cairo_line_to (cr, 27, y);
				set_color (cr, c);
				cairo_set_line_width (cr, 1.1);
				cairo_stroke (cr);
			} else {
				i == 0 || i == 3 ? page (cr, 24.5, y, c) : icon (cr, icons[i], 18, y - 6.5, 13, c, bg);
			}
			text (cr, _(names[i]), 36, y, 11, c, Left, 400);
		}

		text (cr, _("Choose a Project"), 161, 17, 11.5, 0xffffffff, Left, 600);

		cairo_save (cr);
		cairo_rectangle (cr, 148, 32, w - 148, 318);
		cairo_clip (cr);
		for (size_t i = 0; i < _items.size (); ++i) {
			const double x = 182 + (i % 4) * 134 - (_section == 0 ? 0 : 20), y = 46 + i / 4 * 106 - _scroll;
			if (y > 352 || y < -110) {
				continue;
			}
			const bool on = (int) i == _sel;
			fill_rounded (cr, x, y, 100, 66, 4, on ? 0x2f7bf6ff : 0x5a6167ff);
			fill_rounded (cr, x + (on ? 1.5 : .5), y + (on ? 1.5 : .5), on ? 97 : 99, on ? 63 : 65, 3, _hover == (int) i ? 0x565d63ff : 0x4e555bff);
			picture (cr, x, y, i);
			const string& n  = _items[i].name;
			const double  tw = std::min (118., text_width (n, 9.5, 600));
			if (on) {
				fill_rounded (cr, x + 50 - tw / 2 - 5, y + 73, tw + 10, 12.5, 3, 0x116afaff);
			}
			text (cr, n, x + 50, y + 79.3, 9.5, 0xffffffff, Center, 600, 118);
		}
		cairo_restore (cr);
		if (_items.empty ()) {
			text (cr, _section == 1 ? _("No recent projects") : _section == 5 ? _("No templates. Use File > Save as Template to make one.") : _("Nothing installed"), 424, 180, 12, 0x8a8a8cff, Center);
		}

		/* details */
		fill_rect (cr, 147, 351, w - 148, 1, 0x2f2d30ff);
		cairo_save (cr);
		cairo_translate (cr, 159, 365);
		if (_details) {
			cairo_rotate (cr, M_PI / 2);
		}
		cairo_move_to (cr, -1.2, -2.6);
		cairo_line_to (cr, 1.5, 0);
		cairo_line_to (cr, -1.2, 2.6);
		set_color (cr, 0xb8b8b8ff);
		cairo_set_line_width (cr, 1.1);
		cairo_stroke (cr);
		cairo_restore (cr);
		text (cr, _("Details"), 169, 365, 9.5, 0xf0f0f0ff, Left, 400);
		if (_sel < (int) _items.size ()) {
			text (cr, _items[_sel].text, 248, 365, 9.5, 0xa9a9abff, Left, 400, 440);
		}
		fill_rect (cr, 147, h - 42, w - 148, 1, 0x2f2d30ff);
		if (_details && new_project ()) {
			fill_rect (cr, 147, 378, w - 148, 1, 0x2f2d30ff);
			for (auto const& f : fields ()) {
				if (f.kind == Check) {
					fill_rounded (cr, f.x, f.y - 5, 10, 10, 2.8, f.on ? 0x116afaff : 0x3a3a3dff);
					if (f.on) {
						cairo_move_to (cr, f.x + 2.6, f.y + .1);
						cairo_line_to (cr, f.x + 4.3, f.y + 2);
						cairo_line_to (cr, f.x + 7.4, f.y - 2.3);
						set_color (cr, 0xffffffff);
						cairo_set_line_width (cr, 1.3);
						cairo_stroke (cr);
					}
					text (cr, f.value, f.x + 14, f.y, 10.5, 0xf0f0f0ff, Left, 400);
					continue;
				}
				if (!f.label.empty ()) {
					text (cr, f.label, f.x - 5, f.y, 10.5, 0xf0f0f0ff, Right, 400);
				}
				fill_rounded (cr, f.x, f.y - 8, f.w, 16, 4, f.kind == Button ? 0x343437ff : 0x2a2a2dff);
				set_color (cr, 0xb8b8baff);
				cairo_set_line_width (cr, 1.1);
				if (f.kind == Stepper) {
					for (int d = 0; d < 2; ++d) {
						const double ax = d ? f.x + f.w - 9 : f.x + 9, dy = d ? -1.4 : 1.4;
						cairo_move_to (cr, ax - 2.8, f.y - dy);
						cairo_line_to (cr, ax, f.y + dy);
						cairo_line_to (cr, ax + 2.8, f.y - dy);
					}
					cairo_stroke (cr);
				} else if (f.kind == Popup) {
					const double ax = f.x + f.w - 8;
					for (int d = -1; d < 2; d += 2) {
						cairo_move_to (cr, ax - 2.3, f.y + d * 1.6);
						cairo_line_to (cr, ax, f.y + d * 4);
						cairo_line_to (cr, ax + 2.3, f.y + d * 1.6);
					}
					cairo_stroke (cr);
				}
				f.kind == Popup ? text (cr, f.value, f.x + 7, f.y, 10.5, 0xf0f0f0ff, Left, 400, f.w - 22) : text (cr, f.value, f.x + f.w / 2, f.y, 10.5, 0xf0f0f0ff, Center, 400);
				if (!f.unit.empty ()) {
					text (cr, f.unit, f.x + f.w + 5, f.y, 10.5, 0xf0f0f0ff, Left, 400);
				}
			}
			text (cr, _("Name:"), 276, 501.5, 10.5, 0xf0f0f0ff, Right, 400);
		}
		button (cr, 161, h - 28.5, 126, _("Open an existing project…"), 1, false, true);
		button (cr, 565, h - 28.5, 57, _("Cancel"), 2, false, true);
		button (cr, 629, h - 28.5, 57, _("Choose"), 3, true, ready ());
	}

	bool on_button_press_event (GdkEventButton* ev)
	{
		const double x = ev->x / Logic::scale () / Z, y = ev->y / Logic::scale () / Z, h = design_height () / Z;
		if (ev->button != 1 || ev->type == GDK_3BUTTON_PRESS) {
			return true;
		}
		const int c = card_at (x, y);
		if (ev->type == GDK_2BUTTON_PRESS) {
			if (c >= 0 && c == _sel && ready ()) {
				_d.open_button_pressed (ev);
			}
			return true;
		}
		if (c >= 0) {
			_sel = c;
			apply ();
			return true;
		}
		if (_details && new_project ()) {
			for (auto const& f : fields ()) {
				if (x >= f.x && x < f.x + f.w && fabs (y - f.y) < 9) {
					press (f, x);
					return true;
				}
			}
		}
		switch (button_at (x, y)) {
			case 1:
				_d.logic_open_file ();
				return true;
			case 2:
				_d.cancel_button_pressed (ev);
				return true;
			case 3:
				if (ready ()) {
					_d.open_button_pressed (ev);
				}
				return true;
		}
		const double from_right = design_width () / Z - x;
		if (y < 27 && from_right < 73) {
			if (from_right > 51) {
				_d.iconify ();
			} else if (from_right < 31) {
				_d.cancel_button_pressed (ev);
			}
		} else if (x >= 12 && x < 141 && y >= 37 && y < 37.5 + 6 * 21.5) {
			show_section ((int) ((y - 37.5) / 21.5));
		} else if (y > 352 && y < 378 && x > 150 && x < 210) {
			_details = !_details;
			lay ();
		} else if (y < 32 || y > h - 42) {
			_d.begin_move_drag (ev->button, (int) ev->x_root, (int) ev->y_root, ev->time);
		}
		return true;
	}

	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		const double x = ev->x / Logic::scale () / Z, y = ev->y / Logic::scale () / Z;
		const int    b = button_at (x, y), o = b ? -1 - b : card_at (x, y);
		if (o != _hover) {
			_hover = o;
			queue_draw ();
		}
		return true;
	}

	bool on_leave_notify_event (GdkEventCrossing*)
	{
		_hover = -1;
		queue_draw ();
		return false;
	}

	bool on_scroll_event (GdkEventScroll* ev)
	{
		const double most = std::max (0., ((int) _items.size () + 3) / 4 * 106. - 290);
		_scroll           = std::min (most, std::max (0., _scroll + (ev->direction == GDK_SCROLL_UP ? -40 : 40)));
		queue_draw ();
		return true;
	}

private:
	struct Item {
		std::string   name, text;
		Gtk::TreeIter it;
	};

	enum FieldKind { Check, Stepper, Popup, Button };
	enum What { Grid, TempoValue, Tap, Key, Metre, In, Out, Rate, Frames, Place };
	struct Field {
		FieldKind   kind;
		What        what;
		double      x, y, w;
		std::string label, value, unit;
		bool        on;
	};

	std::vector<Field> fields () const
	{
		char                buf[32];
		std::vector<Field>  r;
		std::string         key = _setup.key.substr (0, _setup.key.length () - 3) + (_setup.key.find ("min") != std::string::npos ? " Minor" : " Major");
		r.push_back ({ Check, Grid, 281, 395, 130, "", _("Use musical grid"), "", _d.timebase_chooser.get_active_row_number () == 1 });
		snprintf (buf, sizeof (buf), "%g", _setup.tempo);
		r.push_back ({ Stepper, TempoValue, 281, 411.5, 63, _("Tempo:"), buf, "", false });
		r.push_back ({ Button, Tap, 350, 411.5, 57, "", _("Tap Tempo"), "", false });
		r.push_back ({ Popup, Key, 281, 430, 78, _("Key Signature:"), key, "", false });
		snprintf (buf, sizeof (buf), "%d/%d", _setup.num, _setup.den);
		r.push_back ({ Stepper, Metre, 281, 448.5, 63, _("Time Signature:"), buf, "", false });
		r.push_back ({ Popup, Frames, 281, AudioEngine::instance ()->running () ? 483 : 466., 63, _("Frame Rate:"), _setup.fps < 0 ? "30" : frame_rates[_setup.fps], _("fps"), false });
		if (std::shared_ptr<AudioBackend> b = AudioEngine::instance ()->current_backend ()) {
			if (AudioEngine::instance ()->running ()) {
				const bool two = b->use_separate_input_and_output_devices ();
				r.push_back ({ Popup, In, 281, 466, 135, _("Input Device:"), two ? b->input_device_name () : b->device_name (), "", false });
				r.push_back ({ Popup, Out, 491, 466, 136, _("Output Device:"), two ? b->output_device_name () : b->device_name (), "", false });
				snprintf (buf, sizeof (buf), "%g", b->sample_rate () / 1000.);
				r.push_back ({ Popup, Rate, 491, 483, 63, _("Sample Rate:"), buf, _("kHz"), false });
			}
		}
		r.push_back ({ Popup, Place, 281, 520, 200, _("Location:"), Glib::path_get_basename (_d._logic_folder), "", false });
		return r;
	}

	void press (Field const& f, double x)
	{
		static int const metres[][2] = { { 2, 4 }, { 3, 4 }, { 4, 4 }, { 5, 4 }, { 6, 4 }, { 7, 4 }, { 3, 8 }, { 5, 8 }, { 6, 8 }, { 7, 8 }, { 9, 8 }, { 12, 8 } };
		const int        d            = x < f.x + 18 ? -1 : x > f.x + f.w - 18 ? 1 : 0;
		switch (f.what) {
			case Grid:
				_d.timebase_chooser.set_active (_d.timebase_chooser.get_active_row_number () == 1 ? 0 : 1);
				break;
			case TempoValue:
				if (d) {
					_setup.tempo = std::min (990., std::max (5., rint (_setup.tempo) + d));
				} else {
					Logic::ask (*this, _("Tempo"), f.value, [this] (std::string const& s) {
						const double v = atof (s.c_str ());
						if (v >= 5 && v <= 990) {
							_setup.tempo = v;
							apply ();
						}
					});
				}
				break;
			case Tap: {
				const gint64 now = g_get_monotonic_time ();
				if (!_taps.empty () && now - _taps.back () > 2500000) {
					_taps.clear ();
				}
				_taps.push_back (now);
				if (_taps.size () > 8) {
					_taps.erase (_taps.begin ());
				}
				if (_taps.size () > 1) {
					_setup.tempo = std::min (990., std::max (5., rint (60e6 * (_taps.size () - 1) / (_taps.back () - _taps.front ()))));
				}
				break;
			}
			case Metre: {
				int n = 2;
				for (int i = 0; i < 12; ++i) {
					if (metres[i][0] == _setup.num && metres[i][1] == _setup.den) {
						n = i;
					}
				}
				n          = std::min (11, std::max (0, n + (d ? d : 1)));
				_setup.num = metres[n][0];
				_setup.den = metres[n][1];
				break;
			}
			case Key: {
				Gtk::Menu* m = Logic::fresh (_menu);
				for (int i = 0; Logic::key_name (i); ++i) {
					const std::string k = Logic::key_name (i);
					if (i == 12) {
						Logic::separator (*m);
					}
					Logic::check_item (*m, k.substr (0, k.length () - 3) + (i < 12 ? _(" Major") : _(" Minor")), k == _setup.key, [this, k] () { _setup.key = k; apply (); });
				}
				Logic::popup_below (*m, *this, f.x * Z, (f.y + 8) * Z);
				return;
			}
			case Frames: {
				Gtk::Menu* m = Logic::fresh (_menu);
				for (int i = 0; i < 10; ++i) {
					Logic::check_item (*m, frame_rates[i], i == (_setup.fps < 0 ? 6 : _setup.fps), [this, i] () { _setup.fps = i; apply (); });
				}
				Logic::popup_below (*m, *this, f.x * Z, (f.y + 8) * Z);
				return;
			}
			case In:
			case Out:
			case Rate:
				Logic::settings_dialog (Logic::AudioSettings);
				queue_draw ();
				return;
			case Place: {
				const std::vector<std::string> f = Logic::ask_files (Logic::ChooseFolder, _("Location"), "", _d._logic_folder);
				if (!f.empty ()) {
					_d._logic_folder = f.front ();
				}
				break;
			}
		}
		apply ();
	}

	SessionDialog&             _d;
	std::vector<Item>          _items;
	Logic::ProjectSetup        _setup;
	std::vector<gint64>        _taps;
	std::unique_ptr<Gtk::Menu> _menu;
	int               _section, _sel, _hover; /* _hover: a card, or -1 - button */
	bool              _details;
	double            _scroll;

	int card_at (double x, double y) const
	{
		x -= _section == 0 ? 182 : 162;
		if (x < 0 || y < 32 || y > 350 || fmod (x, 134) > 100 || x > 4 * 134) {
			return -1;
		}
		y += _scroll - 46;
		if (y < 0 || fmod (y, 106) > 88) {
			return -1;
		}
		const int i = (int) (y / 106) * 4 + (int) (x / 134);
		return i < (int) _items.size () ? i : -1;
	}

	int button_at (double x, double y) const
	{
		if (fabs (y - (design_height () / Z - 21)) > 8.5) {
			return 0;
		}
		return x >= 161 && x < 287 ? 1 : x >= 565 && x < 622 ? 2 : x >= 629 && x < 686 ? 3 : 0;
	}

	void button (cairo_t* cr, double x, double y, double w, std::string const& s, int n, bool primary, bool on)
	{
		const bool hot = on && _hover == -1 - n;
		Logic::fill_rounded (cr, x, y, w, 15.5, 4, primary && on ? (hot ? 0x3a84ffff : 0x116afaff) : hot ? 0x38383aff : 0x2a2a2cff);
		Logic::text (cr, s, x + w / 2, y + 7.75, 9.5, on ? 0xf4f4f4ff : 0x707072ff, Logic::Center, 400);
	}

	static void page (cairo_t* cr, double cx, double cy, Logic::Color c)
	{
		cairo_new_path (cr);
		cairo_move_to (cr, cx + .8, cy - 5.2);
		cairo_line_to (cr, cx - 3.9, cy - 5.2);
		cairo_line_to (cr, cx - 3.9, cy + 5.2);
		cairo_line_to (cr, cx + 3.9, cy + 5.2);
		cairo_line_to (cr, cx + 3.9, cy - 2);
		cairo_close_path (cr);
		cairo_move_to (cr, cx + .8, cy - 5.2);
		cairo_line_to (cr, cx + .8, cy - 2);
		cairo_line_to (cr, cx + 3.9, cy - 2);
		Logic::set_color (cr, c);
		cairo_set_line_width (cr, 1.1);
		cairo_set_line_join (cr, CAIRO_LINE_JOIN_ROUND);
		cairo_stroke (cr);
	}

	void picture (cairo_t* cr, double x, double y, size_t i)
	{
		using namespace Logic;
		if (_section != 0) {
			icon (cr, _section == 1 ? "onda" : "pistas", x + 36, y + 19, 28, 0xffffffff, 0x4e555bff);
			return;
		}
		if (i == 0) {
			static char const* const grid[] = { "#.#.#.#.", "..#...#.", "...#...#", ".....#..", "#..#...." };
			for (int r = 0; r < 5; ++r) {
				for (int c = 0; c < 8; ++c) {
					fill_rounded (cr, x + 20 + c * 7.5, y + 14.8 + r * 7.4, 6, 5.4, 1, grid[r][c] == '#' ? 0xffffffff : 0x84898dff);
				}
			}
		} else if (i == 1) {
			static double const b[][3] = { { 0, 0, 20 }, { 22, 0, 37 }, { 0, 1, 37 }, { 39, 1, 20 }, { 0, 2, 59 } };
			for (auto const& q : b) {
				fill_rounded (cr, x + 20 + q[0], y + 14 + q[1] * 12.8, q[2], 10.2, 2.5, 0xffffffff);
			}
		} else {
			for (int r = 0; r < 3; ++r) {
				for (int c = 0; c < 4; ++c) {
					fill_rounded (cr, x + 26.5 + c * 12.8, y + 14 + r * 12.8, 10.2, 10.2, 2.5, 0xffffffff);
				}
			}
		}
		cairo_new_path (cr);
		cairo_arc (cr, x + 76, y + 49, 10.3, 0, 2 * M_PI);
		set_color (cr, 0x7a8085ff);
		cairo_fill (cr);
		cairo_move_to (cr, x + 70.8, y + 49);
		cairo_line_to (cr, x + 81.2, y + 49);
		cairo_move_to (cr, x + 76, y + 43.8);
		cairo_line_to (cr, x + 76, y + 54.2);
		set_color (cr, 0xffffffff);
		cairo_set_line_width (cr, 1.4);
		cairo_stroke (cr);
	}
};

void
SessionDialog::logic_open_file ()
{
	const std::vector<std::string> f = Logic::ask_files (Logic::OpenFile, _("Projects"),
	                                                     string_compose (X_("*%1;*%2;*%3"), ARDOUR::statefile_suffix, ARDOUR::session_archive_suffix, ARDOUR::advanced_authoring_format_suffix),
	                                                     poor_mans_glob (Config->get_default_session_parent_dir ()));
	if (!f.empty ()) {
		logic_open (f.front ());
	} else if (_initial_tab == Open) {
		response (RESPONSE_CANCEL);
	}
}

/** a project, or a .logicx */
void
SessionDialog::logic_open (std::string const& path)
{
	Logic::set_project_start (Logic::StartNothing);
	std::string dir, name;
	if (Logic::is_logic_project (path) && !Logic::place_for (path, dir, name)) {
		/* it gets a project here */
		Logic::waiting_project = path;
		_logic_dir             = dir;
		new_name_entry.set_text (name);
		_tabs.set_current_page (0);
	} else {
		_logic_file = dir.empty () ? path : Glib::build_filename (dir, name + ARDOUR::statefile_suffix);
		_tabs.set_current_page (2);
	}
	response (RESPONSE_ACCEPT);
}

void
SessionDialog::logic_dropped (Glib::RefPtr<Gdk::DragContext> const& context, int, int, Gtk::SelectionData const& data, guint, guint time)
{
	std::vector<std::string> paths;
	const std::string        path = ARDOUR_UI_UTILS::convert_drop_to_paths (paths, data) ? Logic::logic_project_in (paths) : std::string ();
	context->drag_finish (!path.empty (), false, time);
	if (!path.empty ()) {
		Glib::signal_idle ().connect_once ([this, path] () { logic_open (path); });
	}
}

void
SessionDialog::setup_chooser ()
{
	drag_dest_set (std::vector<Gtk::TargetEntry> (1, Gtk::TargetEntry ("text/uri-list")), Gtk::DEST_DEFAULT_ALL, Gdk::ACTION_COPY);
	signal_drag_data_received ().connect (sigc::mem_fun (*this, &SessionDialog::logic_dropped));
	set_name ("LogicSheet");
	Logic::plain_window (*this);
	set_resizable (false);
	set_border_width (0);
	get_vbox ()->set_border_width (0);
	get_vbox ()->set_spacing (0);
	_open_table.set_no_show_all ();
	_open_table.hide ();
	get_action_area ()->set_no_show_all ();
	get_action_area ()->hide ();
	set_has_separator (false);

	_chooser          = manage (new Chooser (*this));
	Gtk::Fixed* fixed = manage (new Gtk::Fixed);
	fixed->put (*_chooser, 0, 0);
	fixed->put (_logic_new, Logic::px (281 * Chooser::Z), Logic::px (493 * Chooser::Z));
	fixed->put (_disable_plugins, Logic::px (163 * Chooser::Z), Logic::px (386 * Chooser::Z));
	_logic_new.set_spacing (4);
	_disable_plugins.show_all ();
	for (auto const& c : _logic_new.get_children ()) {
		c->show_all ();
	}
	_chooser->show ();
	fixed->show ();
	_logic_new.set_no_show_all ();
	_disable_plugins.set_no_show_all ();
	get_vbox ()->pack_start (*fixed, true, true);
	signal_key_press_event ().connect ([this] (GdkEventKey* ev) { return _chooser->key (ev); }, false);
}

void
SessionDialog::show_chooser (int section)
{
	_chooser->show_section (section);
}
