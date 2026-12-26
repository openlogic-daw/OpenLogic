/*
 * OpenLogic - session players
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
#include "logic_menus.h"
#include "midi_time_axis.h"
#include "public_editor.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

namespace {

struct Chord {
	double           at; /* quarters from the beginning of the region */
	int              root, bass;
	std::vector<int> tones; /* above the root */
};

int
pitch_class (std::string const& s, size_t& i)
{
	static int const steps[] = { 9, 11, 0, 2, 4, 5, 7 };
	if (i >= s.length () || s[i] < 'A' || s[i] > 'G') {
		return -1;
	}
	int r = steps[s[i++] - 'A'];
	for (; i < s.length (); ++i) {
		if (s[i] == '#') {
			++r;
		} else if (s[i] == 'b') {
			--r;
		} else {
			break;
		}
	}
	return (r + 12) % 12;
}

Chord
parse_chord (std::string const& s, double at)
{
	Chord     c;
	size_t    i  = 0;
	const int r  = pitch_class (s, i);
	c.at         = at;
	c.root       = c.bass = std::max (0, r);
	size_t      b = s.find ('/', i);
	std::string q = s.substr (std::min (i, s.length ()), b == std::string::npos ? b : b - i);
	if (b != std::string::npos) {
		const int p = pitch_class (s, ++b);
		if (p >= 0) {
			c.bass = p;
		}
	}
	const bool major7 = q.find ("maj7") != std::string::npos || q.find ("M7") != std::string::npos;
	const bool dim    = q.find ("dim") != std::string::npos;
	const bool minor  = !major7 && !dim && !q.empty () && q[0] == 'm' && q.compare (0, 3, "maj");
	const bool four   = q.find ("sus4") != std::string::npos, two = q.find ("sus2") != std::string::npos;
	c.tones           = { 0, four ? 5 : two ? 2 : minor || dim ? 3 : 4, dim ? 6 : q.find ("aug") != std::string::npos ? 8 : 7 };
	if (major7) {
		c.tones.push_back (11);
	} else if (q.find ('7') != std::string::npos) {
		c.tones.push_back (dim ? 9 : 10);
	} else if (q.find ('6') != std::string::npos) {
		c.tones.push_back (9);
	}
	return c;
}

/** The chords from @p from: those of the chord track, or a progression */
std::vector<Chord>
chords_of (Session* s, double from, double length, double bar, bool usual)
{
	std::vector<Chord> r;
	XMLNode*           n = usual ? 0 : s->extra_xml ("LogicChords");
	if (n) {
		std::vector<std::pair<double, std::string>> all;
		for (auto const& c : n->children ()) {
			Beats       at;
			std::string name;
			if (c->get_property ("at", at) && c->get_property ("name", name)) {
				all.push_back (std::make_pair (DoubleableBeats (at).to_double (), name));
			}
		}
		std::sort (all.begin (), all.end ());
		for (auto const& c : all) {
			if (c.first >= from + length) {
				break;
			}
			if (c.first <= from) {
				r.clear ();
			}
			r.push_back (parse_chord (c.second, std::max (0., c.first - from)));
		}
		if (!r.empty ()) {
			r.front ().at = 0;
			return r;
		}
	}
	static char const* const names[] = { "C", "Am", "F", "G" };
	for (int i = 0; i * 2 * bar < length; ++i) {
		r.push_back (parse_chord (names[i % 4], i * 2 * bar));
	}
	return r;
}

struct Played {
	double at, length;
	int    pitch, velocity;
};

std::vector<Played>
play (int player, int style, std::vector<Chord> const& chords, double length, double bar)
{
	std::vector<Played> r;
	auto                hit = [&] (double at, double len, int pitch, int v) {
		if (at < length - .01) {
			r.push_back ({ at, std::min (len, length - at), pitch, v });
		}
	};

	if (player == 0) {
		enum { Kick = 36, Snare = 38, Clap = 39, Closed = 42, Open = 46, Crash = 49 };
		for (int b = 0; b * bar < length; ++b) {
			const double o    = b * bar;
			const bool   last = b % 4 == 3;
			if (b % 8 == 0 && style < 2) {
				hit (o, .5, Crash, 100);
			}
			const double grid = style == 3 ? .25 : .5;
			for (double t = 0; t < bar - .01; t += grid) {
				const bool strong = fmod (t, 1) < .01, off = fabs (fmod (t, 1) - .5) < .01;
				hit (o + t, .2, style == 2 && off ? Open : Closed, strong ? 88 : off ? 70 : 48);
			}
			for (double t = 0; t < bar - .01; t += 1) {
				const int beat = (int) rint (t);
				if (style == 2 || beat % 2 == 0) {
					hit (o + t, .3, Kick, 108);
				}
				if (beat % 2 == 1) {
					hit (o + t, .3, style == 2 ? Clap : Snare, 104);
				}
			}
			if (style == 0 && bar > 2.6) {
				hit (o + 2.5, .3, Kick, 92);
			} else if (style == 1 && bar > 1.6) {
				hit (o + 1.5, .3, Kick, 88);
			} else if (style == 3 && bar > 2.8) {
				hit (o + .75, .3, Kick, 84);
				hit (o + 2.75, .3, Kick, 90);
			}
			if (last && style != 2) {
				for (int i = 0; i < 3; ++i) {
					hit (o + bar - .75 + i * .25, .2, i == 2 ? 45 : Snare, 72 + i * 12);
				}
			}
		}
		return r;
	}

	for (size_t i = 0; i < chords.size (); ++i) {
		Chord const& c   = chords[i];
		const double end = i + 1 < chords.size () ? chords[i + 1].at : length;
		if (player == 1) {
			const int low = 28 + (c.bass - 4 + 12) % 12;
			if (style == 0) {
				for (double t = c.at; t < end - .01; t += 2) {
					hit (t, std::min (1.9, end - t), low, 96);
				}
			} else if (style < 3) {
				for (int k = 0; c.at + k * .5 < end - .01; ++k) {
					hit (c.at + k * .5, .42, low + (style == 2 && k % 2 ? 12 : 0), k % 2 ? 80 : 98);
				}
			} else {
				const int walk[] = { 0, c.tones[1], c.tones[2], c.tones[1] + (c.tones.size () > 3 ? 0 : 0) };
				for (int k = 0; c.at + k < end - .01; ++k) {
					const bool approach = c.at + k + 1 >= end - .01 && i + 1 < chords.size ();
					hit (c.at + k, .92, approach ? 28 + (chords[i + 1].bass - 4 + 12) % 12 - 1 : low + walk[k % 4], 92);
				}
			}
			continue;
		}

		/* the voicing stays around middle C */
		std::vector<int> keys;
		for (int t : c.tones) {
			keys.push_back (55 + (c.root + t - 7 + 24) % 12);
		}
		std::sort (keys.begin (), keys.end ());
		const int low = 36 + c.bass;
		auto      all = [&] (double at, double len, int v) {
			for (int k : keys) {
				hit (at, len, k, v);
			}
		};
		switch (style) {
			case 0:
				hit (c.at, end - c.at, low, 74);
				all (c.at, end - c.at, 70);
				break;
			case 1:
				hit (c.at, end - c.at, low, 74);
				for (double t = c.at; t < end - .01; t += 1) {
					all (t, std::min (1., end - t), 52 + (int) (22 * (1 + sin ((t - c.at) * M_PI / 4)) / 2));
				}
				break;
			case 2:
				for (double b = c.at; b < end - .01; b += 4) {
					hit (b, .9, low, 90);
					for (double t : { 0., .75, 1.5, 2.5, 3. }) {
						if (b + t < end - .01) {
							all (b + t, .35, t == 0 ? 92 : 78);
						}
					}
				}
				break;
			case 3:
				hit (c.at, end - c.at, low, 72);
				for (size_t k = 0; k < keys.size (); ++k) {
					hit (c.at + k * .06, std::min (3., end - c.at), keys[k], 66 + 4 * k);
				}
				for (double t = c.at + 3; t < end - .01; t += 4) {
					hit (t, .5, keys.back () + (c.tones[1] == 3 ? 3 : 2), 60);
					hit (t + .5, .5, keys.back (), 64);
				}
				break;
			case 4:
				for (int k = 0; c.at + k * .5 < end - .01; ++k) {
					static int const order[] = { 0, 2, 1, 2 };
					if (k % 8 == 0) {
						hit (c.at + k * .5, 3.9, low, 80);
					}
					hit (c.at + k * .5, .48, keys[order[k % 4] % keys.size ()], k % 4 ? 70 : 82);
				}
				break;
			case 5:
				for (double t = c.at; t < end - .01; t += 1) {
					hit (t, .85, low, 80);
					all (t, .85, fmod (t - c.at, 4) < .01 ? 88 : 76);
				}
				break;
			default:
				for (int k = 0; c.at + k * .25 < end - .01; ++k) {
					const int n = keys.size (), run = 2 * n, p = k % (2 * run - 2);
					const int j = p < run ? p : 2 * run - 2 - p;
					if (k % 16 == 0) {
						hit (c.at + k * .25, 3.9, low, 78);
					}
					hit (c.at + k * .25, .24, keys[j % n] + 12 * (j / n), k % 4 ? 68 : 84);
				}
		}
	}
	return r;
}

} // namespace

/** eight bars of a session player at the bar of the playhead */
void
add_player_region (Editor& e, std::shared_ptr<Route> t, int player, int style, bool usual)
{
	Session*          s   = e.session ();
	MidiTimeAxisView* mtv = dynamic_cast<MidiTimeAxisView*> (static_cast<PublicEditor&> (e).time_axis_view_from_stripable (t));
	if (!mtv) {
		return;
	}
	const TempoMap::SharedPtr map (TempoMap::use ());
	const BBT_Time            b0 = map->bbt_at (timepos_t (s->transport_sample ())).round_down_to_bar ();
	const Beats               a (map->quarters_at (BBT_Argument (b0))), a1 (map->quarters_at (BBT_Argument (b0.bars + 1, 1, 0))), b (map->quarters_at (BBT_Argument (b0.bars + 8, 1, 0)));
	std::shared_ptr<MidiRegion> r = mtv->add_region (timepos_t (a), timecnt_t (b - a, timepos_t (a)), true);
	if (!r || !r->model ()) {
		return;
	}
	const double from = DoubleableBeats (a).to_double (), length = DoubleableBeats (b).to_double () - from, bar = DoubleableBeats (a1).to_double () - from;

	std::shared_ptr<MidiModel>  m = r->model ();
	MidiModel::NoteDiffCommand* c = m->new_note_diff_command (_("session player"));
	for (auto const& n : play (player, style, chords_of (s, from, length, bar, usual), length, bar)) {
		c->add (std::shared_ptr<Evoral::Note<Beats>> (new Evoral::Note<Beats> (player ? 0 : 9, Beats::from_double (n.at), Beats::from_double (n.length), n.pitch, n.velocity)));
	}
	m->apply_diff_command_as_commit (*s, c);
	std::static_pointer_cast<Region> (r)->set_name (t->name ());
}

} // namespace Logic
