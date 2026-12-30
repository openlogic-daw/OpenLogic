/*
 * OpenLogic - Track Stacks
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>

#include "ardour/audio_port.h"
#include "ardour/gain_control.h"
#include "ardour/io.h"
#include "ardour/mute_control.h"
#include "ardour/playlist.h"
#include "ardour/port.h"
#include "ardour/region.h"
#include "ardour/audioregion.h"
#include "ardour/midi_track.h"
#include "ardour/route.h"
#include "ardour/selection.h"
#include "ardour/session.h"
#include "ardour/solo_control.h"
#include "ardour/track.h"
#include "ardour/vca.h"
#include "ardour/vca_manager.h"

#include "editor.h"
#include "logic_buses.h"
#include "logic_dialogs.h"
#include "logic_menus.h"
#include "logic_region.h"
#include "logic_stacks.h"
#include "route_time_axis.h"
#include "selection.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {
namespace Stacks {

static std::string
prop (std::shared_ptr<Route> r, char const* name)
{
	return ARDOUR_UI::instance ()->gui_object_state->get_string (string_compose ("logic %1", r->id ()), name);
}

static void
set_prop (std::shared_ptr<Route> r, char const* name, std::string const& v)
{
	ARDOUR_UI::instance ()->gui_object_state->set_property (string_compose ("logic %1", r->id ()), name, v);
}

Kind
kind (std::shared_ptr<Route> r)
{
	const std::string s = r ? prop (r, X_("stack")) : std::string ();
	return s == X_("sum") ? Summing : s == X_("folder") ? Folder : None;
}

bool
open (std::shared_ptr<Route> r)
{
	return prop (r, X_("closed")).empty ();
}

std::shared_ptr<Route>
parent (std::shared_ptr<Route> r)
{
	const std::string s = r ? prop (r, X_("in")) : std::string ();
	return s.empty () ? std::shared_ptr<Route> () : r->session ().route_by_id (PBD::ID (s));
}

bool
implicitly_muted (std::shared_ptr<Route> r)
{
	if (r->mute_control ()->muted_by_self ()) {
		return false;
	}
	if (r->mute_control ()->muted_by_masters () || r->muted_by_others_soloing ()) {
		return true;
	}
	/* stacks can be inside of others, but not without end */
	std::shared_ptr<Route> p = parent (r);
	for (int i = 0; p && i < 8; ++i, p = parent (p)) {
		if (p->mute_control ()->muted ()) {
			return true;
		}
	}
	return false;
}

std::shared_ptr<MidiTrack>
lead (std::shared_ptr<Route> r)
{
	std::shared_ptr<MidiTrack> t = std::dynamic_pointer_cast<MidiTrack> (r);
	return t && t->logic_stack () ? t : std::shared_ptr<MidiTrack> ();
}

bool
folded (std::shared_ptr<Route> r)
{
	std::shared_ptr<Route> p = parent (r);
	for (int i = 0; p && i < 8; ++i, p = parent (p)) {
		if (!open (p)) {
			return true;
		}
	}
	return false;
}

Routes
children (std::shared_ptr<Route> main)
{
	Routes            v;
	const std::string id = main->id ().to_s ();
	for (auto const& r : held (main->session ().get_routes ())) {
		if (prop (r, X_("in")) == id) {
			v.push_back (r);
		}
	}
	std::sort (v.begin (), v.end (), Stripable::Sorter ());
	return v;
}

void
set_open (std::shared_ptr<Route> r, bool yn)
{
	set_prop (r, X_("closed"), yn ? "" : "1");
	PresentationInfo::ChangeSuspender cs;
	for (auto const& c : children (r)) {
		c->presentation_info ().set_hidden (!yn);
		if (kind (c) != None && open (c)) {
			for (auto const& g : children (c)) {
				g->presentation_info ().set_hidden (!yn);
			}
		}
	}
	r->session ().set_dirty ();
}

static std::shared_ptr<VCA>
vca_of (std::shared_ptr<Route> r)
{
	const std::string n = prop (r, X_("vca"));
	return n.empty () ? std::shared_ptr<VCA> () : r->session ().vca_manager ().vca_by_number (atoi (n.c_str ()));
}

/** @p from plays where the outputs of @p to go, or into @p to */
static void
route_into (std::shared_ptr<Route> from, std::shared_ptr<Route> to)
{
	std::shared_ptr<IO> out = from->output (), in = to->input ();
	const uint32_t      n   = in->n_ports ().n_audio ();
	if (!n || !out->n_ports ().n_audio ()) {
		return;
	}
	out->disconnect ();
	for (uint32_t i = 0; i < std::max (n, out->n_ports ().n_audio ()); ++i) {
		std::shared_ptr<Port> o = out->audio (std::min (i, out->n_ports ().n_audio () - 1));
		std::shared_ptr<Port> d = in->audio (std::min (i, n - 1));
		out->connect (o, d->name ());
	}
}

static void
route_like (std::shared_ptr<Route> r, std::shared_ptr<Route> model)
{
	std::shared_ptr<IO> out = r->output (), m = model->output ();
	const uint32_t      n   = m->n_ports ().n_audio ();
	if (!n || !out->n_ports ().n_audio ()) {
		return;
	}
	out->disconnect ();
	for (uint32_t i = 0; i < std::max (n, out->n_ports ().n_audio ()); ++i) {
		std::vector<std::string> to;
		m->audio (std::min (i, n - 1))->get_connections (to);
		for (auto const& c : to) {
			out->connect (out->audio (std::min (i, out->n_ports ().n_audio () - 1)), c);
		}
	}
}

/** the subtracks come right after their main track */
static void
sort (Session& s)
{
	RouteList all = *s.get_routes ();
	all.sort (Stripable::Sorter ());
	Routes v;
	std::function<void (std::shared_ptr<Route>)> put = [&] (std::shared_ptr<Route> r) {
		v.push_back (r);
		if (kind (r) != None) {
			for (auto const& c : children (r)) {
				put (c);
			}
		}
	};
	for (auto const& r : all) {
		if (!r->is_singleton () && !r->is_auditioner () && !parent (r)) {
			put (r);
		}
	}
	PresentationInfo::ChangeSuspender cs;
	PresentationInfo::order_t         n = 0;
	for (auto const& r : v) {
		r->set_presentation_order (n++);
	}
}

void
add (std::shared_ptr<Route> stack, std::shared_ptr<Route> r)
{
	if (stack == r || r->is_singleton () || (kind (r) == Summing && kind (stack) == Summing)) {
		return;
	}
	if (parent (r)) {
		remove (r);
	}
	set_prop (r, X_("in"), stack->id ().to_s ());
	if (kind (stack) == Summing) {
		route_into (r, stack);
		std::shared_ptr<MidiTrack> t = std::dynamic_pointer_cast<MidiTrack> (r), l = lead (stack);
		if (t && l) {
			t->set_logic_lead (l);
		}
	} else if (std::shared_ptr<VCA> v = vca_of (stack)) {
		r->assign (v);
	}
	r->presentation_info ().set_hidden (!open (stack));
	sort (r->session ());
	r->session ().set_dirty ();
}

void
remove (std::shared_ptr<Route> r)
{
	std::shared_ptr<Route> p = parent (r);
	set_prop (r, X_("in"), "");
	if (!p) {
		return;
	}
	if (kind (p) == Summing) {
		route_like (r, p);
		std::shared_ptr<MidiTrack> t = std::dynamic_pointer_cast<MidiTrack> (r);
		if (t && t->logic_lead () == p) {
			t->set_logic_lead (std::shared_ptr<MidiTrack> ());
		}
	} else if (std::shared_ptr<VCA> v = vca_of (p)) {
		r->unassign (v);
	}
	r->presentation_info ().set_hidden (false);
	sort (r->session ());
	r->session ().set_dirty ();
}

Layout
layout (Session& s)
{
	Layout    v;
	RouteList all = *s.get_routes ();
	all.sort (Stripable::Sorter ());
	for (auto const& r : all) {
		/* the Stereo Out too: it has its number between those of the tracks */
		if (r->is_auditioner ()) {
			continue;
		}
		std::shared_ptr<Route> const p = parent (r);
		Place                        a;
		a.id     = r->id ();
		a.in     = p ? p->id () : PBD::ID (0);
		a.order  = r->presentation_info ().order ();
		a.hidden = r->presentation_info ().hidden ();
		for (uint32_t i = 0; i < r->output ()->n_ports ().n_audio (); ++i) {
			std::vector<std::string> to;
			r->output ()->audio (i)->get_connections (to);
			a.outputs.push_back (to);
		}
		v.push_back (a);
	}
	return v;
}

static void
arrange (Session& s, Layout const& to)
{
	PresentationInfo::ChangeSuspender cs;
	for (auto const& a : to) {
		std::shared_ptr<Route> r = s.route_by_id (a.id);
		if (!r) {
			continue;
		}
		std::shared_ptr<Route> const now = parent (r);
		if ((now ? now->id () : PBD::ID (0)) == a.in) {
			continue;
		}
		if (now) {
			remove (r);
		}
		if (std::shared_ptr<Route> p = s.route_by_id (a.in)) {
			add (p, r);
		}
		std::shared_ptr<IO> out = r->output ();
		out->disconnect ();
		for (uint32_t i = 0; i < std::min<size_t> (a.outputs.size (), out->n_ports ().n_audio ()); ++i) {
			for (auto const& c : a.outputs[i]) {
				out->connect (out->audio (i), c);
			}
		}
	}
	/* at the end: what was moved in between has changed the list */
	for (auto const& a : to) {
		if (std::shared_ptr<Route> r = s.route_by_id (a.id)) {
			r->set_presentation_order (a.order);
			r->presentation_info ().set_hidden (a.hidden);
		}
	}
	s.set_dirty ();
}

class MoveCommand : public PBD::Command
{
public:
	MoveCommand (Session& s, Layout const& before, Layout const& after, std::string const& name)
		: PBD::Command (name)
		, _session (s)
		, _before (before)
		, _after (after)
	{
	}
	~MoveCommand () { drop_references (); }

	void      operator() () { arrange (_session, _after); }
	void      undo () { arrange (_session, _before); }
	XMLNode&  get_state () const { return *new XMLNode ("LogicMoveCommand"); }

private:
	Session&     _session;
	const Layout _before, _after;
};

void
moved (Editor& e, Layout const& before, std::string const& name)
{
	Session* s = e.session ();
	if (!s) {
		return;
	}
	Layout const after = layout (*s);
	if (after == before) {
		return;
	}
	s->begin_reversible_command (name);
	s->commit_reversible_command (new MoveCommand (*s, before, after, name));
}

static std::shared_ptr<Route>
make (Editor& e, Kind k, Routes const& in, std::string name, int color)
{
	Session* s = e.session ();
	if (!s || in.empty ()) {
		return std::shared_ptr<Route> ();
	}
	int n = 1;
	for (auto const& r : held (s->get_routes ())) {
		n += kind (r) == k;
	}
	if (name.empty ()) {
		name = string_compose (k == Summing ? "Sum %1" : "Folder %1", n);
	}
	const PresentationInfo::order_t order = in[0]->presentation_info ().order ();

	std::shared_ptr<Route> bus;
	if (k == Summing && std::any_of (in.begin (), in.end (), [] (std::shared_ptr<Route> const& r) { return (bool) std::dynamic_pointer_cast<MidiTrack> (r); })) {
		/* what is played in it goes to all of its instruments */
		const ChanCount midi (DataType::MIDI, 1);
		auto            made = s->new_midi_track (midi, midi, true, PluginInfoPtr (), 0, std::shared_ptr<RouteGroup> (), 1, name, order, Normal, true);
		if (made.empty ()) {
			return std::shared_ptr<Route> ();
		}
		made.front ()->set_logic_stack (true);
		bus = made.front ();
		Buses::output_to_master (bus);
	} else {
		RouteList made = s->new_audio_route (2, 2, std::shared_ptr<RouteGroup> (), 1, name, PresentationInfo::AudioBus, order);
		if (made.empty ()) {
			return std::shared_ptr<Route> ();
		}
		bus = made.front ();
	}
	set_prop (bus, X_("stack"), k == Summing ? X_("sum") : X_("folder"));
	set_prop (bus, X_("closed"), "");
	if (prop (bus, X_("icon")).empty ()) {
		set_prop (bus, X_("icon"), k == Summing ? "pistas" : "carpeta");
	}
	bus->presentation_info ().set_color (color);
	if (k == Folder) {
		VCAList v = s->vca_manager ().create_vca (1, name);
		if (!v.empty ()) {
			v.front ()->presentation_info ().set_hidden (true);
			set_prop (bus, X_("vca"), string_compose ("%1", v.front ()->number ()));
		}
	}
	for (auto const& r : in) {
		add (bus, r);
	}
	sort (*s);
	s->selection ().select_stripable_and_maybe_group (bus, SelectionSet);
	s->set_dirty ();
	return bus;
}

std::shared_ptr<Route>
create (Editor& e, Kind k, Routes const& in, std::string const& name)
{
	return make (e, k, in, name, 0x2f9b5bff);
}

void
create (Editor& e, Kind k)
{
	Routes v;
	for (auto const& t : e.get_selection ().tracks) {
		RouteTimeAxisView* r = dynamic_cast<RouteTimeAxisView*> (t);
		/* a folder can contain summing stacks, nothing else can be nested */
		if (r && !r->route ()->is_singleton () && !parent (r->route ()) && (kind (r->route ()) == None || (k == Folder && kind (r->route ()) == Summing))) {
			v.push_back (r->route ());
		}
	}
	std::sort (v.begin (), v.end (), [] (std::shared_ptr<Route> const& a, std::shared_ptr<Route> const& b) { return a->presentation_info ().order () < b->presentation_info ().order (); });
	if (v.empty ()) {
		notice (_("Select tracks that aren\u2019t already in a Track Stack"));
		return;
	}
	make (e, k, v, "", 0x2f9b5bff);
}

void
create_dialog (Editor& e)
{
	if (!e.session ()) {
		return;
	}
	CardDialog d (_("Track Stack"), {
		{ "carpeta", _("Folder Stack"), _("Mute, Solo and Volume"), 0x3d8bffff },
		{ "pistas", _("Summing Stack"), _("Plays through one bus"), 0x35c04fff },
	}, 1, false);
	if (d.run () == Gtk::RESPONSE_OK) {
		create (e, d.chosen () ? Summing : Folder);
	}
}

void
flatten (std::shared_ptr<Route> main)
{
	if (kind (main) == None) {
		notice (_("Select the main track of a Track Stack"));
		return;
	}
	Session&             s = main->session ();
	std::shared_ptr<VCA> v = vca_of (main);
	for (auto const& r : children (main)) {
		remove (r);
	}
	set_prop (main, X_("stack"), "");
	set_prop (main, X_("vca"), "");
	if (v) {
		s.vca_manager ().remove_vca (v);
	}
	s.remove_route (main);
}

void
convert (Editor& e, std::shared_ptr<Route> main)
{
	const Kind        k = kind (main);
	const Routes      v = children (main);
	const std::string n = main->name ();
	const int         c = main->presentation_info ().color ();
	if (k == None) {
		return;
	}
	flatten (main);
	make (e, k == Summing ? Folder : Summing, v, n, c);
}

void
poll (Session& s)
{
	if (s.deletion_in_progress ()) {
		return;
	}
	for (auto const& r : held (s.get_routes ())) {
		if (kind (r) != Folder) {
			continue;
		}
		std::shared_ptr<VCA> v = vca_of (r);
		if (!v) {
			continue;
		}
		if (fabs (v->gain_control ()->get_value () - r->gain_control ()->get_value ()) > 1e-5) {
			v->gain_control ()->set_value (r->gain_control ()->get_value (), Controllable::NoGroup);
		}
		if (v->mute_control ()->muted () != r->mute_control ()->muted ()) {
			v->mute_control ()->set_value (r->mute_control ()->muted () ? 1 : 0, Controllable::NoGroup);
		}
		if (v->solo_control ()->self_soloed () != r->solo_control ()->self_soloed ()) {
			v->solo_control ()->set_value (r->solo_control ()->self_soloed () ? 1 : 0, Controllable::NoGroup);
		}
	}
}

} // namespace Stacks

Color
lane_color (Color stack)
{
	const Color c = tones (stack).body, d = 0x1b1b1cff;
	Color       o = 0xff;
	for (int s = 8; s <= 24; s += 8) {
		o |= (Color) rint (((c >> s) & 255) * .13 + ((d >> s) & 255) * .87) << s;
	}
	return o;
}

void
lane_title (cairo_t* cr, std::string const& name, Color stack, double x, double y, double from, double to)
{
	const double s = scale (), step = 960 * s;
	for (double k = std::max (0., floor ((from - x) / step)); x + k * step < to; ++k) {
		cairo_save (cr);
		cairo_translate (cr, x + k * step, y);
		cairo_scale (cr, s, s);
		text (cr, name, 5, 0, 12.5, tones (stack).title, Left, 500);
		cairo_restore (cr);
	}
}

StackLane::StackLane (ArdourCanvas::Item* parent, RouteTimeAxisView& v)
	: Item (parent)
	, _view (v)
	, _state (0)
	, _rows (0)
{
	set_ignore_events (true);
	poll ();
}

void
StackLane::compute_bounding_box () const
{
	_bounding_box = ArdourCanvas::Rect (0, 0, ArdourCanvas::COORD_MAX, std::max<uint32_t> (1, _view.current_height ()));
	set_bbox_clean ();
}

void
StackLane::poll ()
{
	std::shared_ptr<Route> r = _view.route ();
	std::vector<Bit>       bits;
	int                    rows = 0;

	std::function<void (std::shared_ptr<Route>)> collect = [&] (std::shared_ptr<Route> c) {
		if (Stacks::kind (c) != Stacks::None) {
			for (auto const& g : Stacks::children (c)) {
				collect (g);
			}
			return;
		}
		std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (c);
		if (t && t->playlist ()) {
			const Color col = (Color) c->presentation_info ().color () | 0xff;
			t->playlist ()->foreach_region ([&] (std::shared_ptr<Region> x) {
				bits.push_back ({ x->position_sample (), x->position_sample () + x->length_samples (), rows, col, x });
			});
		}
		++rows;
	};
	const bool open = Stacks::open (r);
	if (!open) {
		collect (r);
		std::sort (bits.begin (), bits.end (), [] (Bit const& a, Bit const& b) { return a.a < b.a; });
	}

	size_t h = open;
	mix (h, _view.current_height ());
	mix (h, r->name ());
	mix (h, r->presentation_info ().color ());
	mix (h, r->is_selected ());
	mix (h, (int) Stacks::kind (r));
	mix (h, rows);
	for (auto const& b : bits) {
		mix (h, b.a);
		mix (h, b.b);
		mix (h, b.row);
		mix (h, b.color);
	}
	if (h != _state) {
		_state = h;
		_rows  = rows;
		_bits.swap (bits);
		begin_change ();
		set_bbox_dirty ();
		end_change ();
		redraw ();
	}
}

void
StackLane::render (ArdourCanvas::Rect const& area, Cairo::RefPtr<Cairo::Context> ctx) const
{
	const double             hh   = _view.current_height ();
	const ArdourCanvas::Rect self = item_to_window (ArdourCanvas::Rect (0, 0, ArdourCanvas::COORD_MAX, hh));
	const ArdourCanvas::Rect d    = self.intersection (area);
	std::shared_ptr<Route>   r    = _view.route ();
	if (!d || !r || Stacks::kind (r) == Stacks::None) {
		return;
	}
	cairo_t*     cr   = ctx->cobj ();
	const double s    = scale ();
	const bool   open = Stacks::open (r);
	cairo_save (cr);
	cairo_rectangle (cr, d.x0, d.y0, d.width (), d.height ());
	cairo_clip (cr);
	fill_rect (cr, d.x0, d.y0, d.width (), d.height (), open ? lane_color ((Color) r->presentation_info ().color () | 0xff) : r->is_selected () ? 0x303030ff : 0x2a2a2aff);
	for (double b : bar_lines ()) {
		fill_rect (cr, b + self.x0, d.y0, 1, d.height (), 0x0a0a0aff);
	}
	fill_rect (cr, d.x0, self.y1 - 1, d.width (), 1, 0x1d1d1dff);

	const double h = hh / s;
	if (open) {
		lane_title (cr, route_name (r), (Color) r->presentation_info ().color () | 0xff, self.x0, self.y0 + hh / 2 - 1, d.x0, d.x1);
		cairo_restore (cr);
		return;
	}

	/* stretches of the timeline with regions of any subtrack */
	struct Span {
		double  a, b;
		size_t  first, last;
		int64_t end;
	};
	std::vector<Span> spans;
	auto              x_of = [&] (samplepos_t p) { return self.x0 + _view.editor ().sample_to_pixel (p); };
	for (size_t i = 0; i < _bits.size (); ++i) {
		const double x0 = x_of (_bits[i].a), x1 = x_of (_bits[i].b);
		if (!spans.empty () && _bits[i].a < spans.back ().end) {
			/* they sound together: one box */
			spans.back ().end  = std::max (spans.back ().end, _bits[i].b);
			spans.back ().b    = std::max (spans.back ().b, x1);
			spans.back ().last = i;
		} else {
			spans.push_back ({ x0, x1, i, i, _bits[i].b });
		}
	}
	const double title = std::min (17., h - 2);
	for (auto const& p : spans) {
		const double a = std::max (p.a, area.x0 - 40), b = std::min (p.b - s, area.x1 + 40);
		if (b <= a) {
			continue;
		}
		cairo_save (cr);
		cairo_translate (cr, a, self.y0);
		cairo_scale (cr, s, s);
		const double w = (b - a) / s;
		rounded (cr, 0, 0, w, h - 2, std::min (4.5, w / 2));
		cairo_clip (cr);
		/* what is inside gives it its colour, and not the stack */
		const Tones own = tones (_bits[p.first].color);
		set_color (cr, own.body);
		cairo_paint_with_alpha (cr, .85);
		fill_rect (cr, 0, 0, w, 1, 0xffffff26);
		const double tx = (std::max (p.a, 0.) - a) / s + 5;
		if (w - tx > 12) {
			text (cr, "*" + r->name (), tx, title / 2, 12, 0xf3f6f7ff, Left, 300, w - tx - 5);
		}
		const double room = h - 4 - title;
		std::shared_ptr<AudioRegion> const one = p.first == p.last ? std::dynamic_pointer_cast<AudioRegion> (_bits[p.first].region.lock ()) : std::shared_ptr<AudioRegion> ();
		if (room > 3 && one) {
			/* a region alone has its wave */
			const double          x0  = x_of (_bits[p.first].a), spp = _view.editor ().get_current_zoom ();
			const int             n   = std::max (1, (int) (b - a));
			const samplecnt_t     off = std::max<samplecnt_t> (0, (samplecnt_t) ((a - x0) * spp)), cnt = std::min<samplecnt_t> ((samplecnt_t) (n * spp), one->length_samples () - off);
			std::vector<PeakData> pk (n + 1);
			const samplecnt_t     got = cnt > 0 ? one->read_peaks (&pk[0], n, off, cnt, 0, spp) : 0;
			set_color (cr, (own.content & 0xffffff00) | 0xe0);
			for (samplecnt_t k = 0; k < got; ++k) {
				const double top = std::min (1.f, pk[k].max) * room / 2, low = std::max (-1.f, pk[k].min) * room / 2;
				cairo_rectangle (cr, k / s, title + room / 2 - top, 1 / s, std::max (1., top - low));
			}
			cairo_fill (cr);
		} else if (room > 3 && _rows) {
			const double lane = room / _rows;
			for (size_t i = p.first; i <= p.last; ++i) {
				Bit const&   k  = _bits[i];
				const double x0 = x_of (k.a), x1 = x_of (k.b);
				if (x1 > a && x0 < b) {
					fill_rect (cr, (x0 - a) / s + 1, title + k.row * lane, std::max (1., (x1 - x0) / s - 2), std::max (1., lane - 1), 0x00000044);
				}
			}
		}
		cairo_restore (cr);
	}
	cairo_restore (cr);
}

} // namespace Logic
