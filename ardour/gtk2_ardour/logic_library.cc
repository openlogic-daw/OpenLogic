/*
 * OpenLogic - Library: whole sounds for a track, chosen with one click
 *
 * The sounds are those of the plug-ins that are installed, some settings of
 * the effects that come with the program, SoundFonts, and what the user saves.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cstring>
#include <cmath>

#include <glib/gstdio.h>
#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include "pbd/command.h"
#include "pbd/xml++.h"

#include "ardour/automation_control.h"
#include "ardour/filesystem_paths.h"
#include "ardour/internal_send.h"
#include "ardour/lv2_plugin.h"
#include "ardour/plugin_insert.h"
#include "ardour/plugin_manager.h"
#include "ardour/route.h"
#include "ardour/session.h"
#include "ardour/utils.h"

#include "ardour_ui.h"
#include "editor.h"
#include "gui_object.h"
#include "logic_dialogs.h"
#include "logic_library.h"
#include "logic_menus.h"
#include "logic_panels.h"
#include "logic_strip.h"
#include "route_time_axis.h"
#include "timers.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;

namespace Logic {

/* ---- sounds made with the effects of the program ---- */

namespace {

struct Setting {
	char const* effect; ///< of ACE: a-eq, a-comp...
	char const* values; ///< symbol=value ...
};
struct Factory {
	char const* folder; ///< with / between levels
	char const* name;
	char const* icon;
	Setting     effects[4];
};

/* the levels of the EQ are of low, four bells and high shelf */
Factory const factory[] = {
	{ N_("Drums and Percussion/Kick"), N_("Tight Kick"), "bombo", { { "a-eq", "freql=70 gl=3 freq1=320 g1=-5 bw1=1.2 freq3=3500 g3=4" }, { "a-comp", "att=18 rel=90 rat=4 thr=-18 mak=4" } } },
	{ N_("Drums and Percussion/Kick"), N_("Deep Kick"), "bombo", { { "a-eq", "freql=55 gl=6 freq1=250 g1=-4 freqh=8000 gh=-4" }, { "a-comp", "att=30 rel=140 rat=3 thr=-16 mak=3" } } },
	{ N_("Drums and Percussion/Snare"), N_("Bright Snare"), "caja", { { "a-eq", "lcon=1 lcfreq=90 freq1=200 g1=3 freq2=800 g2=-3 freq4=5500 g4=4" }, { "a-comp", "att=8 rel=110 rat=4 thr=-18 mak=4" } } },
	{ N_("Drums and Percussion/Snare"), N_("Room Snare"), "caja", { { "a-eq", "lcon=1 lcfreq=80 freq1=180 g1=3 freq3=2800 g3=2" }, { "a-comp", "att=12 rel=160 rat=3 thr=-20 mak=4" }, { "a-reverb", "blend=0.18 roomsz=0.6" } } },
	{ N_("Drums and Percussion/Hi-Hat"), N_("Clean Hi-Hat"), "charles", { { "a-eq", "lcon=1 lcfreq=350 freq2=1200 g2=-2 freqh=9500 gh=3" } } },
	{ N_("Drums and Percussion/Toms"), N_("Round Toms"), "tom", { { "a-eq", "freql=100 gl=4 freq1=450 g1=-5 freq3=4000 g3=3" }, { "a-comp", "att=15 rel=150 rat=4 thr=-18 mak=4" } } },
	{ N_("Drums and Percussion/Overheads"), N_("Open Overheads"), "platillo", { { "a-eq", "lcon=1 lcfreq=160 freq1=400 g1=-2 freqh=10000 gh=2.5" }, { "a-comp", "att=25 rel=250 rat=2 thr=-20 mak=2" } } },
	{ N_("Drums and Percussion/Percussion"), N_("Dry Percussion"), "percusion", { { "a-eq", "lcon=1 lcfreq=120 freq3=3000 g3=2.5" }, { "a-comp", "att=10 rel=100 rat=3 thr=-18 mak=3" } } },
	{ N_("Drums and Percussion/Stereo Kit"), N_("Punchy Kit"), "bateria", { { "a-eq", "freql=80 gl=2.5 freq1=350 g1=-3 freqh=9000 gh=2.5" }, { "a-comp", "att=20 rel=120 rat=4 thr=-18 mak=4" } } },
	{ N_("Drums and Percussion/Stereo Kit"), N_("Crushed Kit"), "bateria", { { "a-comp", "att=1 rel=60 rat=12 thr=-30 mak=10" }, { "a-eq", "freq1=300 g1=-3 freqh=8000 gh=3" } } },

	{ N_("Voice"), N_("Natural Vocal"), "voz", { { "a-eq", "lcon=1 lcfreq=80 freq1=280 g1=-2 freq3=3500 g3=2" }, { "a-comp", "att=12 rel=120 rat=2.5 thr=-20 mak=3 kn=4" }, { "a-reverb", "blend=0.08 roomsz=0.6" } } },
	{ N_("Voice"), N_("Bright Vocal"), "voz", { { "a-eq", "lcon=1 lcfreq=110 freq1=300 g1=-3 freq3=3800 g3=3 freqh=9500 gh=4" }, { "a-comp", "att=8 rel=100 rat=3 thr=-20 mak=4 kn=3" }, { "a-reverb", "blend=0.1 roomsz=0.65" } } },
	{ N_("Voice"), N_("Warm Vocal"), "voz", { { "a-eq", "lcon=1 lcfreq=60 freql=190 gl=2.5 freq2=900 g2=-1.5 freqh=9000 gh=-2" }, { "a-comp", "att=18 rel=180 rat=2.5 thr=-22 mak=4 kn=5" }, { "a-reverb", "blend=0.1 roomsz=0.7" } } },
	{ N_("Voice"), N_("Compressed Vocal"), "voz", { { "a-eq", "lcon=1 lcfreq=100 freq3=3200 g3=2" }, { "a-comp", "att=3 rel=70 rat=8 thr=-28 mak=9 kn=2" } } },
	{ N_("Voice"), N_("Narration Vocal"), "voz", { { "a-exp", "thr=-48 rat=2 rel=300" }, { "a-eq", "lcon=1 lcfreq=75 freq1=250 g1=-2 freq3=4200 g3=2.5" }, { "a-comp", "att=10 rel=150 rat=3 thr=-22 mak=5 kn=5" } } },
	{ N_("Voice"), N_("Telephone Vocal"), "voz", { { "a-eq", "lcon=1 lcfreq=450 lcorder=4 hcon=1 hcfreq=3200 hcorder=4 freq2=1500 g2=6" }, { "a-comp", "att=2 rel=60 rat=10 thr=-26 mak=6" } } },
	{ N_("Voice"), N_("Tracking Vocal"), "voz", { { "a-eq", "lcon=1 lcfreq=80" }, { "a-comp", "att=15 rel=140 rat=2 thr=-18 mak=2 kn=5" } } },
	{ N_("Voice"), N_("Echo Vocal"), "voz", { { "a-eq", "lcon=1 lcfreq=100 freq3=3500 g3=2" }, { "a-comp", "att=10 rel=110 rat=3 thr=-20 mak=4" }, { "a-delay", "sync=1 div=8 drywet=18 feedback=28 lpf=4500" }, { "a-reverb", "blend=0.1 roomsz=0.7" } } },

	{ N_("Acoustic Guitar"), N_("Natural Strum"), "bajo", { { "a-eq", "lcon=1 lcfreq=90 freq1=220 g1=-3 freqh=8000 gh=2.5" }, { "a-comp", "att=20 rel=160 rat=2.5 thr=-20 mak=3" } } },
	{ N_("Acoustic Guitar"), N_("Finger Pick"), "bajo", { { "a-eq", "lcon=1 lcfreq=70 freq2=700 g2=-1.5 freq3=3000 g3=2" }, { "a-comp", "att=12 rel=200 rat=3 thr=-24 mak=5 kn=5" }, { "a-reverb", "blend=0.12 roomsz=0.65" } } },
	{ N_("Acoustic Guitar"), N_("Thin Strum"), "bajo", { { "a-eq", "lcon=1 lcfreq=280 freq2=900 g2=-3 freqh=9000 gh=3" }, { "a-comp", "att=10 rel=100 rat=3 thr=-20 mak=4" } } },
	{ N_("Acoustic Guitar"), N_("Echo Strum"), "bajo", { { "a-eq", "lcon=1 lcfreq=100 freqh=8000 gh=2" }, { "a-delay", "sync=1 div=8 drywet=22 feedback=30 lpf=5000" }, { "a-reverb", "blend=0.15 roomsz=0.75" } } },

	{ N_("Electric Guitar and Bass/Bass"), N_("Round Bass"), "bajo", { { "a-eq", "freql=80 gl=3 freq1=300 g1=-2 freq2=900 g2=2" }, { "a-comp", "att=20 rel=160 rat=4 thr=-22 mak=5" } } },
	{ N_("Electric Guitar and Bass/Bass"), N_("Pick Bass"), "bajo", { { "a-eq", "freql=70 gl=2 freq2=900 g2=3 freq3=2800 g3=3" }, { "a-comp", "att=6 rel=90 rat=5 thr=-22 mak=6" } } },
	{ N_("Electric Guitar and Bass/Guitar"), N_("Clean Guitar"), "bajo", { { "a-eq", "lcon=1 lcfreq=90 freq1=300 g1=-2 freq3=3000 g3=2.5" }, { "a-comp", "att=12 rel=140 rat=3 thr=-20 mak=4" }, { "a-reverb", "blend=0.14 roomsz=0.65" } } },
	{ N_("Electric Guitar and Bass/Guitar"), N_("Ambient Guitar"), "bajo", { { "a-eq", "lcon=1 lcfreq=130 hcon=1 hcfreq=9000" }, { "a-delay", "sync=1 div=8 dot=1 drywet=35 feedback=45 lpf=4000" }, { "a-reverb", "blend=0.35 roomsz=0.9" } } },

	{ N_("Effects"), N_("Large Hall"), 0, { { "a-reverb", "blend=0.45 roomsz=0.95" } } },
	{ N_("Effects"), N_("Small Room"), 0, { { "a-reverb", "blend=0.22 roomsz=0.5" } } },
	{ N_("Effects"), N_("Quarter Note Echo"), 0, { { "a-delay", "sync=1 div=4 drywet=35 feedback=40 lpf=5000" } } },
	{ N_("Effects"), N_("Dark Slapback"), 0, { { "a-delay", "sync=0 time=110 drywet=30 feedback=5 lpf=2500" } } },
	{ N_("Effects"), N_("Old Radio"), 0, { { "a-eq", "lcon=1 lcfreq=500 lcorder=4 hcon=1 hcfreq=2800 hcorder=4" }, { "a-comp", "att=1 rel=50 rat=15 thr=-30 mak=8" } } },
};
const int n_factory = sizeof (factory) / sizeof (factory[0]);

std::string
patch_dir (bool midi)
{
	return Glib::build_filename (user_config_directory (), "patches", midi ? "instrument" : "audio");
}

std::string
soundfont_dir ()
{
	return Glib::build_filename (user_config_directory (), "soundfonts");
}

PluginInfoPtr
own_plugin (std::string const& id)
{
	for (auto const& i : PluginManager::instance ().lv2_plugin_info ()) {
		if (i->unique_id == id) {
			return i;
		}
	}
	return PluginInfoPtr ();
}

std::string
icon_key (std::shared_ptr<Route> r)
{
	return string_compose ("logic %1", r->id ());
}

/* ---- a channel strip, as text ---- */

/** plug-ins, sends to busses, name and icon */
XMLNode*
strip_state (std::shared_ptr<Route> r)
{
	XMLNode* x = new XMLNode ("LogicPatch");
	x->set_property ("name", r->name ());
	x->set_property ("icon", ARDOUR_UI::instance ()->gui_object_state->get_string (icon_key (r), X_("icon")));
	r->foreach_processor ([x] (std::weak_ptr<Processor> w) {
		std::shared_ptr<Processor>    p = w.lock ();
		std::shared_ptr<InternalSend> s = std::dynamic_pointer_cast<InternalSend> (p);
		if (p && ((p->display_to_user () && std::dynamic_pointer_cast<PluginInsert> (p)) || (s && s->role () == Delivery::Aux))) {
			XMLNode& n = p->get_state ();
			if (s && p->get_pre_fader ()) {
				n.set_property ("logic-pre", true);
			}
			x->add_child_nocopy (n);
		}
	});
	return x;
}

Route::ProcessorList
own_processors (std::shared_ptr<Route> r, bool instrument_too)
{
	Route::ProcessorList l;
	r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
		std::shared_ptr<Processor>    p  = w.lock ();
		std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (p);
		std::shared_ptr<InternalSend> s  = std::dynamic_pointer_cast<InternalSend> (p);
		if ((pi && pi->display_to_user () && (instrument_too || !pi->plugin ()->get_info ()->is_instrument ())) || (s && s->role () == Delivery::Aux)) {
			l.push_back (p);
		}
	});
	return l;
}

/** @p sends: only the ones that go to a bus that is there */
std::shared_ptr<Processor>
from_state (Session& s, std::shared_ptr<Route> r, XMLNode const& from)
{
	XMLNode     n (from);
	std::string type;
	n.get_property ("type", type);
	if (type == "intsend") {
		std::shared_ptr<InternalSend> i (new InternalSend (s, r->pannable (), r->mute_master (), r, std::shared_ptr<Route> (), Delivery::Aux));
		{
			PBD::Stateful::ForceIDRegeneration force_ids;
			if (i->set_state (n, Stateful::current_state_version)) {
				return std::shared_ptr<Processor> ();
			}
		}
		if ( !i->target_route () || i->target_route () == r) {
			return std::shared_ptr<Processor> ();
		}
		return i;
	}
	/* like ProcessorBox::paste_processor_state */
	std::shared_ptr<PluginInsert> p (new PluginInsert (s, *r));
	const PBD::ID                 id    = p->id ();
	uint32_t                      count = 0;
	n.remove_nodes_and_delete ("Processor");
	n.get_property ("count", count);
	for (char const* a : { "count", "custom" }) {
		n.remove_property (a);
	}
	for (char const* a : { "ConfiguredInput", "CustomSinks", "ConfiguredOutput", "PresetOutput", "ThruMap" }) {
		n.remove_nodes_and_delete (a);
	}
	for (uint32_t i = 0; i < count; ++i) {
		n.remove_nodes_and_delete (string_compose ("InputMap-%1", i));
		n.remove_nodes_and_delete (string_compose ("OutputMap-%1", i));
	}
	{
		PBD::Stateful::ForceIDRegeneration force_ids;
		if (p->set_state (n, Stateful::current_state_version)) {
			return std::shared_ptr<Processor> ();
		}
	}
	p->update_id (id);
	return p;
}

/** a plug-in that makes the sound takes the place of the one that is there,
 * so the outputs of the track stay connected */
bool
put_in (std::shared_ptr<Route> r, std::shared_ptr<Processor> p, bool pre = true)
{
	if (std::dynamic_pointer_cast<InternalSend> (p)) {
		return r->add_processor (p, pre ? PreFader : PostFader) == 0;
	}
	std::shared_ptr<PluginInsert> pi  = std::dynamic_pointer_cast<PluginInsert> (p);
	std::shared_ptr<Processor>    now = r->the_instrument ();
	if (replace_absent (r, p)) {
		return true;
	}
	if (pi && pi->plugin () && pi->plugin ()->get_info ()->is_instrument () && now) {
		return r->replace_processor (now, p) == 0;
	}
	return r->add_processor (p, PreFader) == 0;
}

void
set_face (std::shared_ptr<Route> r, std::string const& name, std::string const& ic)
{
	if (!name.empty () && r->name () != name) {
		r->set_name (r->session ().route_name_unique (name) ? name : name + " " + r->id ().to_s ().substr (0, 3));
	}
	ARDOUR_UI::instance ()->gui_object_state->set_property (icon_key (r), X_("icon"), ic);
}

bool
apply_state (std::shared_ptr<Route> r, XMLNode const& x, bool with_name)
{
	Session&                                 s = r->session ();
	std::vector<std::pair<std::shared_ptr<Processor>, bool> > l;
	bool                                     instrument = false, all = true;
	for (XMLNode* n : x.children ()) {
		std::shared_ptr<Processor> p;
		try {
			p = from_state (s, r, *n);
		} catch (...) {
		}
		if (!p) {
			all = false;
			continue;
		}
		std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (p);
		instrument |= pi && pi->plugin () && pi->plugin ()->get_info ()->is_instrument ();
		bool pre = false;
		n->get_property ("logic-pre", pre);
		l.push_back (std::make_pair (p, pre));
	}
	r->remove_processors (own_processors (r, !instrument && r->the_instrument () == 0));
	for (auto const& p : l) {
		all &= put_in (r, p.first, p.second);
	}
	std::string name, ic;
	x.get_property ("name", name);
	x.get_property ("icon", ic);
	set_face (r, with_name ? name : std::string (), ic);
	return all;
}

/** Undo gives back the channel strip as it was */
class PatchCommand : public PBD::Command
{
public:
	PatchCommand (std::shared_ptr<Route> r, XMLNode* before)
		: PBD::Command (_("Library"))
		, _route (r)
		, _before (before)
		, _after (strip_state (r))
	{
	}
	~PatchCommand () { drop_references (); }
	void operator() () { set (*_after); }
	void undo () { set (*_before); }
	XMLNode& get_state () const { return *new XMLNode ("LogicPatchCommand"); }

private:
	void set (XMLNode const& x)
	{
		if (std::shared_ptr<Route> r = _route.lock ()) {
			apply_state (r, x, true);
			dynamic_cast<Editor&> (PublicEditor::instance ()).queue_draw_logic_headers ();
		}
	}
	std::weak_ptr<Route>     _route;
	std::unique_ptr<XMLNode> _before, _after;
};

std::shared_ptr<PluginInsert>
add_plugin (std::shared_ptr<Route> r, PluginInfoPtr info)
{
	PluginPtr p = info ? info->load (r->session ()) : PluginPtr ();
	if (!p) {
		return std::shared_ptr<PluginInsert> ();
	}
	std::shared_ptr<PluginInsert> pi (new PluginInsert (r->session (), *r, p));
	return put_in (r, pi) ? pi : std::shared_ptr<PluginInsert> ();
}

void
set_values (std::shared_ptr<PluginInsert> pi, std::string values)
{
	std::shared_ptr<LV2Plugin> p = std::dynamic_pointer_cast<LV2Plugin> (pi->plugin ());
	std::istringstream         all (values);
	std::string                one;
	while (p && all >> one) {
		const size_t e = one.find ('=');
		if (std::shared_ptr<AutomationControl> c = pi->automation_control (Evoral::Parameter (PluginAutomation, 0, p->port_index (one.substr (0, e).c_str ())))) {
			c->set_value (g_ascii_strtod (one.c_str () + e + 1, 0), Controllable::NoGroup);
		}
	}
}

} // namespace

/* ---- the picture of the track ---- */

class Library::Face : public Area
{
public:
	Face (Library& l) : Area (-1, 132), _l (l), _over (-1) {}

private:
	void paint (cairo_t* cr, double w, double h)
	{
		fill_rect (cr, 0, 0, w, h, 0x222222ff);
		std::shared_ptr<Route> r = _l._route.lock ();
		if (!r) {
			text (cr, _("No Selection"), w / 2, h / 2, 13, 0x7d7d7dff, Center);
			return;
		}
		const Tones t = tones ((Color) r->presentation_info ().color () | 0xff);
		icon (cr, route_icon (r).c_str (), w / 2 - 34, 14, 68, t.icon, 0x222222ff, 1.2);
		if (_over >= 0) {
			for (int i = 0; i < 2; ++i) {
				const double x = w / 2 + (i ? 66 : -66);
				fill_rounded (cr, x - 13, 35, 26, 26, 13, _over == i ? 0x555555ff : 0x3a3a3aff);
				icon (cr, "derecha", x - 6, 42, 12, 0xecececff, 0x3a3a3aff, 0, i ? 0 : 180);
			}
		}
		text (cr, _l._chosen ? _l._chosen->name : route_name (r), w / 2, 108, 14, 0xecececff, Center, 500, w - 30);
	}
	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		const double x = ev->x / scale () - design_width () / 2, y = ev->y / scale ();
		const int    o = fabs (y - 48) < 15 && fabs (fabs (x) - 66) < 15 ? x > 0 : 2;
		if (o != _over) {
			_over = o;
			set_tip (o == 0 ? _("Previous Patch") : o == 1 ? _("Next Patch") : "");
			queue_draw ();
		}
		return false;
	}
	bool on_leave_notify_event (GdkEventCrossing*)
	{
		_over = -1;
		queue_draw ();
		return false;
	}
	bool on_button_press_event (GdkEventButton* ev)
	{
		if (ev->type == GDK_BUTTON_PRESS && ev->button == 1 && _l._route.lock () && (_over == 0 || _over == 1)) {
			_l.step (_over ? 1 : -1);
		}
		return true;
	}

	Library& _l;
	int      _over;
};

/* ---- two columns: a third level slides them ---- */

class Library::Columns : public Area
{
public:
	Columns (Library& l) : Area (-1, 100), _l (l), _hover (-1), _hover_col (0) { reset (); }

	void reset ()
	{
		_top[0] = _top[1] = 0;
		queue_draw ();
	}

private:
	static constexpr double row = 23;

	/** what each column lists */
	Node* folder (int c) const
	{
		if (!_l._open) {
			return 0;
		}
		if (_l._found) {
			return c ? 0 : _l._found.get ();
		}
		return c ? _l._open : _l._open->up ? _l._open->up : 0;
	}
	/** at the beginning the root is at the left and nothing at the right */
	Node* column (int c) const
	{
		if (!_l._found && _l._open && !_l._open->up) {
			return c ? 0 : _l._open;
		}
		return folder (c);
	}
	double col_w () const { return _l._found ? design_width () : design_width () / 2; }

	Node* at (double x, double y, int& c) const
	{
		c             = x >= col_w () ? 1 : 0;
		Node*     f   = column (c);
		const int i   = (int) floor ((y + _top[c]) / row);
		return f && i >= 0 && i < (int) f->inside.size () ? f->inside[i].get () : 0;
	}

	void paint (cairo_t* cr, double w, double h)
	{
		fill_rect (cr, 0, 0, w, h, 0x161616ff);
		for (int c = 0; c < 2; ++c) {
			Node* f = column (c);
			if (!f) {
				continue;
			}
			const double x = c * col_w (), cw = col_w ();
			_top[c]        = std::max (0., std::min (f->inside.size () * row - h, _top[c]));
			cairo_save (cr);
			cairo_rectangle (cr, x, 0, cw, h);
			cairo_clip (cr);
			for (int i = (int) (_top[c] / row); i < (int) f->inside.size () && i * row - _top[c] < h; ++i) {
				Node const*  n = f->inside[i].get ();
				const double y = i * row - _top[c];
				const bool   on = n == _l._chosen, open = n->folder () && n == _l._open;
				if (on || open || (_hover_col == c && _hover == i)) {
					fill_rect (cr, x, y, cw, row, on ? 0x1451bdff : open ? 0x3a3a3aff : 0x242424ff);
				}
				text (cr, n->name, x + 12, y + row / 2, 13, 0xecececff, Left, 300, cw - (n->folder () ? 34 : 20));
				if (n->folder ()) {
					icon (cr, "derecha", x + cw - 18, y + row / 2 - 5, 10, 0x999999ff, 0x161616ff);
				}
			}
			cairo_restore (cr);
			if (c) {
				fill_rect (cr, x, 0, 1, h, 0x2c2c2cff);
			}
		}
		if (_l._found && _l._found->inside.empty ()) {
			text (cr, _("No Results"), w / 2, 32, 13, 0x7d7d7dff, Center);
		}
	}
	bool on_button_press_event (GdkEventButton* ev)
	{
		int   c;
		Node* n = at (ev->x / scale (), ev->y / scale (), c);
		if (!n || ev->type != GDK_BUTTON_PRESS || ev->button != 1) {
			return true;
		}
		if (n->folder ()) {
			if (c && column (1) == _l._open) {
				_top[0] = _top[1];
			}
			_l._open = n;
			_top[1]  = 0;
			_l._foot.queue_draw ();
			queue_draw ();
		} else {
			_l.choose (n);
		}
		return true;
	}
	bool on_motion_notify_event (GdkEventMotion* ev)
	{
		int       c;
		Node*     n = at (ev->x / scale (), ev->y / scale (), c);
		const int i = n ? (int) floor ((ev->y / scale () + _top[c]) / row) : -1;
		if (i != _hover || c != _hover_col) {
			_hover     = i;
			_hover_col = c;
			/* a name that does not fit is read here */
			set_tip (n && text_width (n->name, 13) > col_w () - 34 ? n->name : "");
			queue_draw ();
		}
		return false;
	}
	bool on_leave_notify_event (GdkEventCrossing*)
	{
		_hover = -1;
		queue_draw ();
		return false;
	}
	bool on_scroll_event (GdkEventScroll* ev)
	{
		if (!_l._found && _l._open && ev->direction == GDK_SCROLL_LEFT && _l._open->up) {
			_l._open = _l._open->up;
		} else {
			_top[ev->x / scale () >= col_w ()] += ev->direction == GDK_SCROLL_UP ? -3 * row : 3 * row;
		}
		queue_draw ();
		return true;
	}

	Library& _l;
	int      _hover, _hover_col;
	double   _top[2];
};

/* ---- the panel ---- */

static Library* the_library = 0;

static const double foot_h = 58;

/** false when one of the plug-ins is not installed */
static bool
put_effects (std::shared_ptr<Route> r, Factory const& f)
{
	bool good = true;
	r->remove_processors (own_processors (r, false));
	for (Setting const& s : f.effects) {
		if (!s.effect) {
			break;
		}
		const std::string id     = std::string ("urn:ardour:") + s.effect;
		const bool        stereo = r->input ()->n_ports ().n_audio () > 1;
		PluginInfoPtr     info   = stereo ? own_plugin (id + "#stereo") : PluginInfoPtr ();
		std::shared_ptr<PluginInsert> pi = add_plugin (r, info ? info : own_plugin (id));
		if (pi) {
			set_values (pi, s.values);
		} else {
			good = false;
		}
	}
	return good;
}

void
load_default_patch (std::shared_ptr<Route> r)
{
	for (Factory const& f : factory) {
		if (!strcmp (f.name, "Natural Vocal")) {
			put_effects (r, f);
			return;
		}
	}
}


Library::Library (Editor& e)
	: _editor (e)
	, _face (0)
	, _glass (27, 26, [] (cairo_t* cr, double, double) {
		fill_rounded (cr, 0, 0, 40, 26, 13, 0x111111ff);
		icon (cr, "lupa", 9, 6, 14, 0x999999ff, 0x111111ff);
	})
	, _columns (0)
	, _foot (-1, foot_h, [this] (cairo_t* cr, double w, double h) {
		fill_rect (cr, 0, 0, w, h, 0x222222ff);
		fill_rect (cr, 0, 0, w, 1, 0x111111ff);
		std::string path;
		for (Node* n = _open; n && n->up; n = n->up) {
			path = path.empty () ? n->name : n->name + " \u203a " + path;
		}
		text (cr, path.empty () ? std::string (_("Library")) : path, 12, 14, 11.5, 0x999999ff, Left, 300, w - 24);
		const bool can[] = { _chosen != 0, _chosen && _chosen->factory < 0 && !_chosen->plugin && _chosen->up && _chosen->up->name == _("User Patches"), _route.lock () != 0 };
		char const* const names[] = { N_("Revert"), N_("Delete\u2026"), N_("Save\u2026") };
		for (int i = 0; i < 3; ++i) {
			const double bw = (w - 32) / 3, x = 12 + i * (bw + 4);
			fill_rounded (cr, x, 27, bw, 23, 5, 0x3c3c3cff);
			text (cr, _(names[i]), x + bw / 2, 38.5, 12, can[i] ? 0xecececff : 0x777777ff, Center, 400);
		}
	})
	, _edge (2, 10, [] (cairo_t* cr, double w, double h) { fill_rect (cr, 0, 0, w, h, 0x000000ff); })
	, _open (0)
	, _chosen (0)
	, _midi (false)
{
	the_library = this;
	_face    = Gtk::manage (new Face (*this));
	_columns = Gtk::manage (new Columns (*this));
	set_size_request (px (340), -1);

	_entry.set_has_frame (false);
	_entry.modify_base (Gtk::STATE_NORMAL, Gdk::Color ("#111111"));
	_entry.modify_base (Gtk::STATE_SELECTED, Gdk::Color ("#1451bd"));
	_entry.modify_base (Gtk::STATE_ACTIVE, Gdk::Color ("#1451bd"));
	_entry.modify_text (Gtk::STATE_NORMAL, Gdk::Color ("#ffffff"));
	_entry.signal_changed ().connect ([this] () {
		const std::string q = Glib::ustring (_entry.get_text ()).casefold ();
		_found.reset ();
		if (!q.empty () && _root) {
			_found.reset (new Node);
			std::function<void (Node const&)> walk = [&] (Node const& n) {
				for (auto const& i : n.inside) {
					if (i->folder ()) {
						walk (*i);
					} else if (Glib::ustring (i->name).casefold ().find (q) != Glib::ustring::npos) {
						std::unique_ptr<Node> k (new Node);
						k->name    = i->name;
						k->factory = i->factory;
						k->plugin  = i->plugin;
						k->preset  = i->preset;
						k->file    = i->file;
						k->up      = i->up;
						_found->inside.push_back (std::move (k));
					}
				}
			};
			walk (*_root);
		}
		/* the chosen one could be of a search that is no longer there */
		_chosen = 0;
		_columns->reset ();
	});
	_search.pack_start (_glass, false, false);
	_search.pack_start (_entry, true, true);
	_search.pack_start (*Gtk::manage (new Painter (13, 26, [] (cairo_t* cr, double w, double) { fill_rounded (cr, w - 40, 0, 40, 26, 13, 0x111111ff); })), false, false);
	Gtk::Alignment* a = Gtk::manage (new Gtk::Alignment (0, 0, 1, 1));
	a->set_padding (0, px (8), px (8), px (8));
	a->add (_search);
	_search_box.modify_bg (Gtk::STATE_NORMAL, Gdk::Color ("#222222"));
	_search_box.add (*a);

	_foot.add_events (Gdk::BUTTON_PRESS_MASK);
	_foot.signal_button_press_event ().connect ([this] (GdkEventButton* ev) {
		if (ev->y / scale () > 26 && ev->type == GDK_BUTTON_PRESS) {
			const int i = (int) (ev->x / scale () / _foot.design_width () * 3);
			i == 0 ? revert () : i == 1 ? remove () : save_from (*this);
		}
		return true;
	}, false);

	_box.pack_start (*_face, false, false);
	_box.pack_start (_search_box, false, false);
	_box.pack_start (*_columns, true, true);
	_box.pack_start (_foot, false, false);
	pack_start (_box, true, true);
	pack_start (_edge, false, false);
	_box.show_all ();
	_edge.show ();
	signal_map ().connect ([this] () { poll (); });
	_timer = Timers::rapid_connect (sigc::mem_fun (*this, &Library::poll));
}

Library::~Library ()
{
	_timer.disconnect ();
}

void
Library::set_session (Session* s)
{
	SessionHandlePtr::set_session (s);
	_route.reset ();
	_chosen = 0;
	_open   = _root.get ();
}

Library*
Library::instance ()
{
	return the_library;
}

void
Library::aim (std::shared_ptr<Route> r)
{
	if (r == _route.lock () && _root) {
		return;
	}
	const bool midi = r && plays_notes (r);
	_route          = r;
	_chosen         = 0;
	if (midi != _midi || !_root) {
		_midi = midi;
		load ();
	}
	/* the one that gave its name to the track */
	std::function<void (Node&)> walk = [&] (Node& n) {
		for (auto const& i : n.inside) {
			if (i->folder ()) {
				walk (*i);
			} else if (!_chosen && r && i->name == r->name ()) {
				_chosen = i.get ();
			}
		}
	};
	walk (*_root);
	_face->queue_draw ();
	_columns->queue_draw ();
	_foot.queue_draw ();
}

/** the list is that of the selected track */
void
Library::poll ()
{
	if (!get_mapped ()) {
		return;
	}
	RouteTimeAxisView*     t = _session ? selected_track (_editor) : 0;
	std::shared_ptr<Route> r = t ? t->route () : std::shared_ptr<Route> ();
	aim (r);
}

static Library::Node*
child (Library::Node& n, std::string const& name)
{
	for (auto const& i : n.inside) {
		if (i->name == name) {
			return i.get ();
		}
	}
	n.inside.emplace_back (new Library::Node);
	Library::Node* k = n.inside.back ().get ();
	k->name          = name;
	k->up            = &n;
	return k;
}

static std::vector<std::string>
files_in (std::string const& dir, char const* ending)
{
	std::vector<std::string> v;
	try {
		Glib::Dir d (dir);
		for (auto const& n : d) {
			const std::string low = Glib::ustring (n).lowercase ();
			if (low.size () > strlen (ending) && low.compare (low.size () - strlen (ending), std::string::npos, ending) == 0) {
				v.push_back (Glib::build_filename (dir, n));
			}
		}
	} catch (Glib::Error const&) {
	}
	std::sort (v.begin (), v.end ());
	return v;
}

static std::string
bare_name (std::string const& path)
{
	const std::string n = Glib::path_get_basename (path);
	return n.substr (0, n.rfind ('.'));
}

void
Library::load ()
{
	_chosen = 0;
	_found.reset ();
	_root.reset (new Node);
	_open = _root.get ();

	for (auto const& f : files_in (patch_dir (_midi), ".patch")) {
		child (*child (*_root, _("User Patches")), bare_name (f))->file = f;
	}
	if (_midi) {
		PluginManager& m = PluginManager::instance ();
		PluginInfoList l;
		for (PluginInfoList const* p : { &m.vst3_plugin_info (), &m.windows_vst_plugin_info (), &m.lv2_plugin_info (), &m.lua_plugin_info () }) {
			l.insert (l.end (), p->begin (), p->end ());
		}
		for (auto const& i : l) {
			const PluginManager::PluginStatusType st = m.get_status (i);
			if (!i->is_instrument () || st == PluginManager::Hidden || st == PluginManager::Concealed || i->is_internal ()) {
				continue;
			}
			std::vector<Plugin::PresetRecord> presets;
			if (i->type == ARDOUR::LV2 || i->type == ARDOUR::Lua) {
				/* a VST would have to be opened to know its own */
				for (auto const& p : i->get_presets (true)) {
					if (p.valid) {
						presets.push_back (p);
					}
				}
			}
			Node* n   = child (*child (*_root, _("Instruments")), i->name);
			n->plugin = i;
			for (auto const& p : presets) {
				Node* k   = child (*n, p.label);
				k->plugin = i;
				k->preset = p;
			}
		}
		std::vector<std::string> fonts = files_in (soundfont_dir (), ".sf2");
		for (auto const& f : files_in (soundfont_dir (), ".sf3")) {
			fonts.push_back (f);
		}
		for (auto const& f : fonts) {
			child (*child (*_root, _("SoundFonts")), bare_name (f))->file = f;
		}
	} else {
		for (int i = 0; i < n_factory; ++i) {
			Node*              n = _root.get ();
			std::istringstream all (_(factory[i].folder));
			std::string        one;
			while (std::getline (all, one, '/')) {
				n = child (*n, one);
			}
			child (*n, _(factory[i].name))->factory = i;
		}
	}
	_columns->reset ();
	_foot.queue_draw ();
}

/** all the sound of the track changes: name, icon, plug-ins and sends */
void
Library::choose (Node* n)
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r || !_session) {
		return;
	}
	std::unique_ptr<XMLNode> before (strip_state (r));
	bool                     good = true;
	const bool               font = !n->file.empty () && Glib::ustring (n->file).lowercase ().find (".sf") != Glib::ustring::npos;

	if (!n->file.empty () && !font) {
		XMLTree t;
		if (!t.read (n->file) || !t.root ()) {
			notice (_("This patch could not be read"));
			return;
		}
		good = apply_state (r, *t.root (), false);
		std::string ic;
		t.root ()->get_property ("icon", ic);
		set_face (r, n->name, ic);
	} else if (n->plugin || font) {
		const PluginInfoPtr info = font ? own_plugin ("urn:ardour:a-fluidsynth") : n->plugin;
		r->remove_processors (own_processors (r, false));
		std::shared_ptr<PluginInsert> pi = add_plugin (r, info);
		good                             = pi != 0;
		if (pi && font) {
			for (auto const& d : pi->plugin ()->get_supported_properties (false)) {
				if (d.second.datatype == Variant::PATH) {
					pi->plugin ()->set_property (d.first, Variant (Variant::PATH, n->file));
				}
			}
		} else if (pi && n->preset.valid) {
			pi->load_preset (n->preset);
		}
		set_face (r, n->name, "");
	} else if (n->factory >= 0) {
		Factory const& f = factory[n->factory];
		good             = put_effects (r, f);
		set_face (r, _(f.name), f.icon ? f.icon : "");
	} else {
		return;
	}
	_chosen = n;
	_session->begin_reversible_command (_("Library"));
	_session->add_command (new PatchCommand (r, before.release ()));
	_session->commit_reversible_command ();
	_session->set_dirty ();
	if (!good) {
		notice (_("Some plug-ins of this patch are missing"));
	}
	_editor.queue_draw_logic_headers ();
	_face->queue_draw ();
	_columns->queue_draw ();
	_foot.queue_draw ();
}

/** the one before or after, in its folder */
void
Library::step (int d)
{
	Node* f = _found ? _found.get () : _chosen ? _chosen->up : _open;
	/* the first folder with something to choose */
	while (f && !f->inside.empty () && std::all_of (f->inside.begin (), f->inside.end (), [] (std::unique_ptr<Node> const& i) { return i->folder (); })) {
		f = f->inside.front ().get ();
	}
	if (!f) {
		return;
	}
	std::vector<Node*> v;
	int                now = d > 0 ? -1 : 0;
	for (auto const& i : f->inside) {
		if (!i->folder ()) {
			if (i.get () == _chosen) {
				now = v.size ();
			}
			v.push_back (i.get ());
		}
	}
	if (!v.empty ()) {
		choose (v[(now + d + v.size ()) % v.size ()]);
	}
}

void
Library::save_from (Gtk::Widget& w)
{
	std::shared_ptr<Route> r = _route.lock ();
	if (!r) {
		return;
	}
	ask (w, _("Save Patch as"), r->name (), [this] (std::string const& name) {
		std::shared_ptr<Route> r = _route.lock ();
		if (!r || name.empty ()) {
			return;
		}
		const std::string dir = patch_dir (_midi), path = Glib::build_filename (dir, legalize_for_path (name) + ".patch");
		g_mkdir_with_parents (dir.c_str (), 0755);
		XMLTree t;
		t.set_root (strip_state (r));
		if (!t.write (path)) {
			notice (_("The patch could not be saved"));
			return;
		}
		load ();
		for (auto const& i : _root->inside) {
			if (i->name == _("User Patches")) {
				_open = i.get ();
				for (auto const& k : i->inside) {
					_chosen = k->file == path ? k.get () : _chosen;
				}
			}
		}
		_columns->reset ();
		_face->queue_draw ();
	});
}

void
Library::remove ()
{
	if (!can_remove ()) {
		return;
	}
	const std::string file = _chosen->file;
	if (ask_buttons (string_compose (_("Do you want to delete \u201c%1\u201d?"), _chosen->name), _("You can\u2019t undo this action."), { _("Delete"), _("Cancel") }, 1) == 0) {
		::g_unlink (file.c_str ());
		load ();
	}
}

bool
Library::can_remove () const
{
	return _chosen && _chosen->up && _chosen->up->name == _("User Patches");
}

/* ---- from the strips ---- */

namespace Settings {

static std::unique_ptr<XMLNode> copied;

static bool
is_send (XMLNode const& n)
{
	std::string t;
	n.get_property ("type", t);
	return t == "intsend";
}

void
copy (std::shared_ptr<Route> r)
{
	copied.reset (strip_state (r));
}

bool
can_paste ()
{
	return (bool) copied;
}

void
change (std::shared_ptr<Route> r, std::function<void ()> f)
{
	std::unique_ptr<XMLNode> before (strip_state (r));
	f ();
	Session& s = r->session ();
	s.begin_reversible_command (_("Channel Strip Setting"));
	s.add_command (new PatchCommand (r, before.release ()));
	s.commit_reversible_command ();
	s.set_dirty ();
}

void
paste (std::shared_ptr<Route> r, What w)
{
	if (!copied) {
		return;
	}
	bool good = true;
	change (r, [&] () {
		/* what is not pasted stays as it is in this strip */
		std::unique_ptr<XMLNode> own (strip_state (r));
		XMLNode                  x ("LogicPatch");
		std::string              ic;
		own->get_property ("icon", ic);
		x.set_property ("icon", ic);
		for (XMLNode* n : copied->children ()) {
			if (w == All || is_send (*n) == (w == Sends)) {
				x.add_child_copy (*n);
			}
		}
		for (XMLNode* n : own->children ()) {
			if (w != All && is_send (*n) != (w == Sends)) {
				x.add_child_copy (*n);
			}
		}
		good = apply_state (r, x, false);
	});
	if (!good) {
		notice (_("Some plug-ins or sends could not be pasted here"));
	}
}

void
step (std::shared_ptr<Route> r, int d)
{
	if (Library* l = Library::instance ()) {
		l->aim (r);
		l->step (d);
	}
}

void
save (Gtk::Widget& w, std::shared_ptr<Route> r)
{
	if (Library* l = Library::instance ()) {
		l->aim (r);
		l->save_from (w);
	}
}

bool
can_remove (std::shared_ptr<Route> r)
{
	Library* l = Library::instance ();
	if (l) {
		l->aim (r);
	}
	return l && l->can_remove ();
}

void
remove (std::shared_ptr<Route> r)
{
	if (can_remove (r)) {
		Library::instance ()->remove ();
	}
}

} // namespace Settings

/** the patch again, without what was changed by hand */
void
Library::revert ()
{
	if (_chosen) {
		choose (_chosen);
	}
}

/** One that was kept for a project that Logic has changed. @p at: how many there were before it */
bool
put_back_plugin (std::shared_ptr<Route> r, XMLNode const& state, int at, bool instrument)
{
	XMLNode                    n (state);
	std::shared_ptr<Processor> p = from_state (r->session (), r, n);
	if (!p) {
		return false;
	}
	if (instrument) {
		return put_in (r, p);
	}
	std::shared_ptr<Processor> before;
	int                        k = 0;
	r->foreach_processor ([&] (std::weak_ptr<Processor> w) {
		std::shared_ptr<Processor> o = w.lock ();
		if (o && o->display_to_user () && (std::dynamic_pointer_cast<PluginInsert> (o) || std::dynamic_pointer_cast<UnknownProcessor> (o)) && k++ == at) {
			before = o;
		}
	});
	return (before ? r->add_processor (p, before) : r->add_processor (p, PreFader)) == 0;
}

} // namespace Logic
