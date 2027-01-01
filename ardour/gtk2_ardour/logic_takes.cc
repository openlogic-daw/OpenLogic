/*
 * OpenLogic - take folders and Quick Swipe Comping
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <set>

#include "ardour/audio_track.h"
#include "ardour/audioregion.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/midi_track.h"
#include "ardour/playlist.h"
#include "ardour/playlist_factory.h"
#include "ardour/region_factory.h"
#include "ardour/record_enable_control.h"
#include "ardour/session.h"
#include "ardour/session_playlists.h"
#include "ardour/track.h"

#include "editor.h"
#include "logic_editors.h"
#include "logic_free_tempo.h"
#include "logic_menu.h"
#include "logic_menus.h"
#include "logic_panels.h"
#include "logic_region.h"
#include "logic_takes.h"
#include "route_time_axis.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {
namespace Takes {

bool quick_swipe = true;

/* What each playlist is: "take", "alternative", or "gone" for one that has been
 * deleted and that Undo can bring back. A take says whose it is */

static std::string
prop (std::shared_ptr<Playlist> p, char const* name)
{
	return ARDOUR_UI::instance ()->gui_object_state->get_string (string_compose ("logic %1", p->id ()), name);
}

static void
set_prop (std::shared_ptr<Playlist> p, char const* name, std::string const& v)
{
	ARDOUR_UI::instance ()->gui_object_state->set_property (string_compose ("logic %1", p->id ()), name, v);
}

static bool
is_take (std::shared_ptr<Playlist> p)
{
	const std::string k = prop (p, X_("kind"));
	/* those from before this was written are known by the name they were given */
	return k.empty () ? p->name ().find (" Take ") != std::string::npos || p->name ().find (" Comp ") != std::string::npos : k == X_("take");
}

static List
playlists (std::shared_ptr<Track> t, std::function<bool (std::shared_ptr<Playlist> const&)> f)
{
	List v;
	for (auto const& p : t->session ().playlists ()->playlists_for_track (t)) {
		if (!p->hidden () && prop (p, X_("kind")) != X_("gone") && f (p)) {
			v.push_back (p);
		}
	}
	std::sort (v.begin (), v.end (), [] (std::shared_ptr<Playlist> const& a, std::shared_ptr<Playlist> const& b) { return a->id () < b->id (); });
	return v;
}

List
of (std::shared_ptr<Track> t)
{
	return playlists (t, [&t] (std::shared_ptr<Playlist> const& p) {
		const std::string whose = prop (p, X_("of"));
		return p != t->playlist () && !p->empty () && is_take (p) && (whose.empty () || whose == t->playlist ()->id ().to_s ());
	});
}

List
alternatives (std::shared_ptr<Track> t)
{
	return playlists (t, [&t] (std::shared_ptr<Playlist> const& p) { return p == t->playlist () || !is_take (p); });
}

List
inactive (std::shared_ptr<Track> t)
{
	List v = alternatives (t);
	v.erase (std::remove (v.begin (), v.end (), t->playlist ()), v.end ());
	return v;
}

std::string
alternative_name (std::shared_ptr<Track> t, std::shared_ptr<Playlist> p)
{
	const std::string n = prop (p, X_("alternative"));
	if (!n.empty ()) {
		return n;
	}
	const List l = alternatives (t);
	return std::string (1, (char) ('A' + std::min<int> (25, std::find (l.begin (), l.end (), p) - l.begin ())));
}

void
rename_alternative (std::shared_ptr<Playlist> p, std::string const& n)
{
	set_prop (p, X_("alternative"), n);
}

/** the first letter that nobody has */
static void
give_letter (std::shared_ptr<Track> t, std::shared_ptr<Playlist> p)
{
	if (!prop (p, X_("alternative")).empty ()) {
		return;
	}
	std::set<std::string> taken;
	for (auto const& o : alternatives (t)) {
		taken.insert (prop (o, X_("alternative")));
	}
	std::string n;
	for (int i = 0; n.empty () || taken.count (n); ++i) {
		n = i < 26 ? std::string (1, (char) ('A' + i)) : string_compose ("%1", i + 1);
	}
	set_prop (p, X_("alternative"), n);
}

void
alternative_from (std::shared_ptr<Track> t, std::shared_ptr<Playlist> before)
{
	for (auto const& p : playlists (t, [&] (std::shared_ptr<Playlist> const& p) { return p != before && p != t->playlist () && is_take (p) && prop (p, X_("of")).empty (); })) {
		set_prop (p, X_("kind"), X_("take"));
		set_prop (p, X_("of"), before->id ().to_s ());
	}
	set_prop (before, X_("kind"), X_("alternative"));
	set_prop (t->playlist (), X_("kind"), X_("alternative"));
	give_letter (t, before);
	give_letter (t, t->playlist ());
}

/** They stay in the project until it is cleaned up, so that Undo can bring them back */
class DeleteCommand : public PBD::Command
{
public:
	DeleteCommand (List const& l, std::string const& name)
		: PBD::Command (name)
	{
		for (auto const& p : l) {
			_all.push_back ({ p, prop (p, X_("kind")) });
		}
	}
	~DeleteCommand () { drop_references (); }

	void operator() ()
	{
		for (auto const& a : _all) {
			if (std::shared_ptr<Playlist> p = a.first.lock ()) {
				set_prop (p, X_("kind"), X_("gone"));
			}
		}
	}
	void undo ()
	{
		for (auto const& a : _all) {
			if (std::shared_ptr<Playlist> p = a.first.lock ()) {
				set_prop (p, X_("kind"), a.second);
			}
		}
	}
	XMLNode& get_state () const { return *new XMLNode ("LogicDeleteCommand"); }

private:
	std::vector<std::pair<std::weak_ptr<Playlist>, std::string> > _all;
};

/** with the takes of each one */
static void
delete_these (std::shared_ptr<Track> t, List l, std::string const& name)
{
	if (l.empty ()) {
		return;
	}
	std::set<std::string> gone;
	for (auto const& p : l) {
		gone.insert (p->id ().to_s ());
	}
	for (auto const& p : playlists (t, [] (std::shared_ptr<Playlist> const& p) { return is_take (p); })) {
		if (p != t->playlist () && gone.count (prop (p, X_("of")))) {
			l.push_back (p);
		}
	}
	Session&      s = t->session ();
	PBD::Command* c = new DeleteCommand (l, name);
	(*c) ();
	s.begin_reversible_command (name);
	s.commit_reversible_command (c);
	s.set_dirty ();
}

void
delete_inactive (std::shared_ptr<Track> t)
{
	delete_these (t, inactive (t), _("Delete Inactive"));
}

void
delete_alternative (std::shared_ptr<Track> t, std::shared_ptr<Playlist> p)
{
	if (p != t->playlist ()) {
		delete_these (t, List (1, p), _("Delete Track Alternative"));
	}
}

void
rename_take (std::shared_ptr<Track> t, std::shared_ptr<Playlist> p, std::string const& n)
{
	set_prop (p, X_("kind"), X_("take"));
	p->set_name (t->name () + " " + n);
}

/** without the name of the track in front of it */
std::string
name (std::shared_ptr<Track> t, std::shared_ptr<Playlist> p)
{
	const std::string n = p->name (), r = t->name () + " ";
	return n.compare (0, r.size (), r) == 0 ? n.substr (r.size ()) : n;
}

static std::shared_ptr<Playlist>
new_playlist (std::shared_ptr<Track> t, char const* what)
{
	Session&    s = t->session ();
	std::string n;
	int         i = 1;
	do {
		n = string_compose ("%1 %2 %3", t->name (), what, i++);
	} while (s.playlists ()->by_name (n));
	std::shared_ptr<Playlist> p = PlaylistFactory::create (t->data_type (), s, n, false);
	if (p) {
		p->set_orig_track_id (t->id ());
		set_prop (p, X_("kind"), X_("take"));
		if (prop (t->playlist (), X_("kind")) == X_("alternative")) {
			set_prop (p, X_("of"), t->playlist ()->id ().to_s ());
		}
	}
	return p;
}

void
set_alternative (std::shared_ptr<Playlist> p, std::string const& name)
{
	set_prop (p, X_("kind"), X_("alternative"));
	set_prop (p, X_("alternative"), name);
}

std::shared_ptr<Playlist>
add (std::shared_ptr<Track> t, std::string const& name, bool alternative)
{
	std::shared_ptr<Playlist> p = new_playlist (t, alternative ? "Alternative" : "Take");
	if (p && alternative) {
		set_prop (p, X_("of"), std::string ());
		set_alternative (p, name);
	} else if (p) {
		/* two of them can have the same one */
		std::string n = t->name () + " " + name;
		for (int i = 2; t->session ().playlists ()->by_name (n); ++i) {
			n = string_compose ("%1 %2 (%3)", t->name (), name, i);
		}
		p->set_name (n);
	}
	return p;
}

void
swipe (Editor& e, std::shared_ptr<Track> t, std::shared_ptr<Playlist> take, timepos_t const& a, timepos_t const& b)
{
	if (b <= a) {
		return;
	}
	std::shared_ptr<Playlist> comp = t->playlist ();
	std::list<TimelineRange>  range;
	range.push_back (TimelineRange (a, b, 0));

	e.begin_reversible_command (_("quick swipe comp"));
	comp->clear_changes ();
	comp->clear_owned_changes ();
	std::shared_ptr<Playlist> bits = take->copy (range);
	comp->freeze ();
	comp->cut (range);
	if (bits) {
		comp->paste (bits, a, 1);
	}
	comp->thaw ();
	comp->rdiff_and_add_command (&t->session ());
	e.commit_reversible_command ();
}

void
choose (Editor& e, std::shared_ptr<Track> t, std::shared_ptr<Playlist> take)
{
	const std::pair<timepos_t, timepos_t> x = take->get_extent ();
	swipe (e, t, take, x.first, x.second);
}

void
remove (std::shared_ptr<Track> t, std::shared_ptr<Playlist> p)
{
	if (p != t->playlist ()) {
		p->drop_references ();
		t->session ().set_dirty ();
	}
}

void
flatten (std::shared_ptr<Track> t)
{
	for (auto const& p : of (t)) {
		remove (t, p);
	}
}

/** the comp of now stays as one more take */
void
new_comp (std::shared_ptr<Track> t)
{
	std::shared_ptr<Playlist> now = t->playlist (), p = new_playlist (t, "Comp");
	if (!p) {
		return;
	}
	now->foreach_region ([&] (std::shared_ptr<Region> r) {
		p->add_region (RegionFactory::create (std::shared_ptr<Region const> (r), true), r->position ());
	});
	t->session ().set_dirty ();
}

void
unpack (Editor& e, std::shared_ptr<Track> t)
{
	Session& s = t->session ();
	for (auto const& p : of (t)) {
		const std::string      n = string_compose ("%1 %2", t->name (), name (t, p));
		std::shared_ptr<Track> k;
		if (t->data_type () == DataType::MIDI) {
			auto l = s.new_midi_track (t->input ()->n_ports (), t->output ()->n_ports (), true, std::shared_ptr<PluginInfo> (), 0, std::shared_ptr<RouteGroup> (), 1, n, t->presentation_info ().order () + 1, Normal, true);
			if (!l.empty ()) {
				k = l.front ();
			}
		} else {
			auto l = s.new_audio_track (t->input ()->n_ports ().n_audio (), 2, std::shared_ptr<RouteGroup> (), 1, n, t->presentation_info ().order () + 1);
			if (!l.empty ()) {
				k = std::dynamic_pointer_cast<Track> (l.front ());
			}
		}
		if (!k) {
			continue;
		}
		p->foreach_region ([&] (std::shared_ptr<Region> r) {
			k->playlist ()->add_region (RegionFactory::create (std::shared_ptr<Region const> (r), true), r->position ());
		});
		remove (t, p);
	}
}

/* ---- after recording ---- */

static bool                                     was_recording = false;
static int                                      settle        = 0;
static std::map<PBD::ID, std::set<PBD::ID> >    before;

void
fold (Editor& e, std::shared_ptr<Track> t, std::set<PBD::ID> const& old)
{
	std::shared_ptr<Playlist>             pl = t->playlist ();
	std::vector<std::shared_ptr<Region> > fresh, covered;
	pl->foreach_region ([&] (std::shared_ptr<Region> r) {
		if (!old.count (r->id ())) {
			fresh.push_back (r);
		}
	});
	if (fresh.empty ()) {
		return;
	}
	std::sort (fresh.begin (), fresh.end (), [] (std::shared_ptr<Region> const& a, std::shared_ptr<Region> const& b) { return a->layer () < b->layer (); });
	auto touches = [] (std::shared_ptr<Region> const& a, std::shared_ptr<Region> const& b) {
		return a != b && a->position () < b->end_position () && b->position () < a->end_position ();
	};
	pl->foreach_region ([&] (std::shared_ptr<Region> r) {
		if (old.count (r->id ()) && std::any_of (fresh.begin (), fresh.end (), [&] (std::shared_ptr<Region> const& f) { return touches (f, r); })) {
			covered.push_back (r);
		}
	});
	bool passes = false;
	for (auto const& f : fresh) {
		passes = passes || touches (f, fresh.back ());
	}
	if (covered.empty () && !passes) {
		return; /* there is only one */
	}

	auto copy_to = [] (std::shared_ptr<Playlist> p, std::shared_ptr<Region> r) {
		std::shared_ptr<Region> c = RegionFactory::create (std::shared_ptr<Region const> (r), true);
		c->set_name (r->name ());
		p->add_region (c, r->position ());
	};

	/* what was there before is a take too, unless it already is the comp of some */
	bool known = false;
	for (auto const& p : of (t)) {
		p->foreach_region ([&] (std::shared_ptr<Region> r) {
			for (auto const& c : covered) {
				known = known || (r->source (0) == c->source (0) && touches (r, c));
			}
		});
	}
	if (!covered.empty () && !known) {
		if (std::shared_ptr<Playlist> p = new_playlist (t, "Take")) {
			for (auto const& c : covered) {
				copy_to (p, c);
			}
		}
	}
	/* passes: regions that lie over each other. The ones that do not, such as
	 * those of a recording with punches, belong to the same take */
	std::vector<std::vector<std::shared_ptr<Region> > > takes;
	for (auto const& f : fresh) {
		if (takes.empty () || std::any_of (takes.back ().begin (), takes.back ().end (), [&] (std::shared_ptr<Region> const& r) { return touches (r, f); })) {
			takes.push_back (std::vector<std::shared_ptr<Region> > ());
		}
		takes.back ().push_back (f);
	}
	for (auto const& k : takes) {
		if (std::shared_ptr<Playlist> p = new_playlist (t, "Take")) {
			for (auto const& r : k) {
				copy_to (p, r);
			}
		}
	}

	/* the comp has the last take, and no layers below it */
	const std::vector<std::shared_ptr<Region> > last = takes.back ();
	const std::shared_ptr<Playlist>             all  = of (t).back ();
	pl->clear_changes ();
	pl->freeze ();
	for (auto const& f : fresh) {
		pl->remove_region (f);
	}
	for (auto const& r : last) {
		std::list<TimelineRange> range;
		range.push_back (TimelineRange (r->position (), r->end_position (), 0));
		pl->cut (range);
		copy_to (pl, r);
	}
	pl->thaw ();

	if (RouteTimeAxisView* v = dynamic_cast<RouteTimeAxisView*> (static_cast<PublicEditor&> (e).time_axis_view_from_stripable (t))) {
		v->logic_show_takes (true);
	}
	t->session ().set_dirty ();
}

static std::weak_ptr<Track> enabled_by_record;

void
enable_selected (Editor& e)
{
	Session* s = e.session ();
	if (!s || FreeTempo::on ()) {
		/* that one chooses its own track */
		return;
	}
	for (auto const& r : held (s->get_tracks ())) {
		std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (r);
		if (t && t->rec_enable_control ()->get_value () > 0) {
			return;
		}
	}
	RouteTimeAxisView*     v = selected_track (e);
	std::shared_ptr<Track> t = v ? v->track () : std::shared_ptr<Track> ();
	if (t && t->can_be_record_enabled ()) {
		t->rec_enable_control ()->set_value (1, Controllable::NoGroup);
		enabled_by_record = t;
	}
}

void
poll (Editor& e)
{
	Session* s = e.session ();
	if (!s || s->deletion_in_progress ()) {
		was_recording = false;
		return;
	}
	if (!s->get_record_enabled () && !s->transport_state_rolling ()) {
		if (std::shared_ptr<Track> t = enabled_by_record.lock ()) {
			t->rec_enable_control ()->set_value (0, Controllable::NoGroup);
		}
		enabled_by_record.reset ();
	}
	const bool now = s->actively_recording ();
	if (now && !was_recording) {
		before.clear ();
		for (auto const& r : held (s->get_tracks ())) {
			std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (r);
			if (t && t->rec_enable_control ()->get_value () > 0 && t->playlist ()) {
				std::set<PBD::ID>& ids = before[t->id ()];
				t->playlist ()->foreach_region ([&] (std::shared_ptr<Region> x) { ids.insert (x->id ()); });
			}
		}
	}
	if (was_recording && !now) {
		settle = 6; /* the regions are made when the transport has stopped */
	}
	was_recording = now;
	if (settle > 1 && !now && !s->transport_rolling () && !before.empty ()) {
		/* no need to wait if all the tracks have theirs */
		bool all = true;
		for (auto const& b : before) {
			std::shared_ptr<Track> t    = std::dynamic_pointer_cast<Track> (s->route_by_id (b.first));
			bool                   some = !t;
			if (t) {
				t->playlist ()->foreach_region ([&] (std::shared_ptr<Region> r) { some = some || !b.second.count (r->id ()); });
			}
			all = all && some;
		}
		if (all) {
			settle = 1;
		}
	}
	if (settle && !now && !s->transport_rolling () && --settle == 0) {
		std::shared_ptr<Region> last;
		std::set<PBD::ID>       made;
		for (auto const& b : before) {
			if (std::shared_ptr<Track> t = std::dynamic_pointer_cast<Track> (s->route_by_id (b.first))) {
				const std::set<PBD::ID>& old = b.second;
				/* Logic calls them like their track, not "Take6_Inst 1-4.1" */
				t->playlist ()->foreach_region ([&] (std::shared_ptr<Region> r) {
					if (!old.count (r->id ())) {
						r->set_name (t->name ());
					}
				});
				fold (e, t, old);
				t->playlist ()->foreach_region ([&] (std::shared_ptr<Region> r) {
					if (!old.count (r->id ())) {
						last = r;
						made.insert (r->id ());
					}
				});
			}
		}
		before.clear ();
		e.logic_recorded (last, made);
		/* the copy that Ardour made when the recording ended has no takes yet */
		s->maybe_write_autosave ();
	}
}

} // namespace Takes

/* ---- lanes ---- */

TakeLanes::TakeLanes (ArdourCanvas::Item* parent, TakesView& v)
	: Item (parent)
	, _view (v)
	, _grab (None)
	, _lane (-1)
	, _left (false)
{
	Event.connect (sigc::mem_fun (*this, &TakeLanes::event));
}

void
TakeLanes::compute_bounding_box () const
{
	_bounding_box = ArdourCanvas::Rect (0, 0, ArdourCanvas::COORD_MAX, std::max<size_t> (1, _view.takes ().size ()) * px (TakesView::lane_height ()));
	set_bbox_clean ();
}

void
TakeLanes::changed ()
{
	_used = parts ();
	begin_change ();
	set_bbox_dirty ();
	end_change ();
	redraw ();
}

/** a copy of a MIDI region can have a source of its own: then what tells is its notes */
static bool
same_notes (std::shared_ptr<Region> const& a, std::shared_ptr<Region> const& b)
{
	std::shared_ptr<MidiRegion> x = std::dynamic_pointer_cast<MidiRegion> (a), y = std::dynamic_pointer_cast<MidiRegion> (b);
	if (!x || !y || !x->model () || !y->model () || x->model () == y->model ()) {
		return x && y && x->model () == y->model ();
	}
	MidiModel::ReadLock l (x->model ()->read_lock ()), m (y->model ()->read_lock ());
	auto const &        p = x->model ()->notes (), &q = y->model ()->notes ();
	return !p.empty () && p.size () == q.size () && std::equal (p.begin (), p.end (), q.begin (), [] (MidiModel::NotePtr const& i, MidiModel::NotePtr const& k) {
		return i->time () == k->time () && i->note () == k->note () && i->length () == k->length () && i->velocity () == k->velocity ();
	});
}

static bool
same_material (std::shared_ptr<Region> const& a, std::shared_ptr<Region> const& b)
{
	if (a->source (0) != b->source (0) && !same_notes (a, b)) {
		return false;
	}
	if (a->data_type () == DataType::MIDI) {
		return llabs (((a->start ().beats () - a->position ().beats ()) - (b->start ().beats () - b->position ().beats ())).to_ticks ()) < 4;
	}
	return llabs ((a->start_sample () - a->position_sample ()) - (b->start_sample () - b->position_sample ())) < 4;
}

std::vector<TakeLanes::Part>
TakeLanes::parts () const
{
	std::vector<Part>      v;
	std::shared_ptr<Track> t = _view.track ();
	if (!t || _view.alternatives ()) {
		return v;
	}
	t->playlist ()->foreach_region ([&] (std::shared_ptr<Region> c) {
		for (size_t i = 0; i < _view.takes ().size (); ++i) {
			bool found = false;
			_view.takes ()[i]->foreach_region ([&] (std::shared_ptr<Region> r) {
				const timepos_t a = std::max (r->position (), c->position ()), b = std::min (r->end_position (), c->end_position ());
				if (!found && a < b && same_material (r, c)) {
					v.push_back ({ (int) i, a, b });
					found = true;
				}
			});
			if (found) {
				break;
			}
		}
	});
	return v;
}

std::shared_ptr<Region>
TakeLanes::region_at (int lane, timepos_t const& t) const
{
	std::shared_ptr<Region> found;
	if (lane >= 0 && lane < (int) _view.takes ().size ()) {
		_view.takes ()[lane]->foreach_region ([&] (std::shared_ptr<Region> r) {
			if (r->position () <= t && t < r->end_position ()) {
				found = r;
			}
		});
	}
	return found;
}

void
TakeLanes::render (ArdourCanvas::Rect const& area, Cairo::RefPtr<Cairo::Context> ctx) const
{
	const double             s    = scale (), lh = px (TakesView::lane_height ());
	const size_t             n    = _view.takes ().size ();
	const ArdourCanvas::Rect self = item_to_window (ArdourCanvas::Rect (0, 0, ArdourCanvas::COORD_MAX, std::max<size_t> (1, n) * lh));
	const ArdourCanvas::Rect d    = self.intersection (area);
	std::shared_ptr<Track>   t    = _view.track ();
	if (!d || !t) {
		return;
	}
	cairo_t*          cr   = ctx->cobj ();
	PublicEditor&     e    = _view.editor ();
	const Tones       c    = tones ((Color) t->presentation_info ().color () | 0xff);
	std::vector<Part> used = _used;
	auto              x_of = [&] (timepos_t const& p) { return self.x0 + e.sample_to_pixel (p.samples ()); };

	cairo_save (cr);
	cairo_rectangle (cr, d.x0, d.y0, d.width (), d.height ());
	cairo_clip (cr);
	fill_rect (cr, d.x0, d.y0, d.width (), d.height (), 0x0f0f0fff);
	for (BarLine const& b : bar_lines ()) {
		fill_rect (cr, b.x + self.x0, d.y0, 1, d.height (), b.color);
	}

	if (_grab != None) {
		/* what the comp will be when the button is released */
		const timepos_t   a = std::min (_from, _to), b = std::max (_from, _to);
		std::vector<Part> v;
		for (auto const& p : used) {
			if (p.a < a) {
				v.push_back ({ p.lane, p.a, std::min (p.b, a) });
			}
			if (p.b > b) {
				v.push_back ({ p.lane, std::max (p.a, b), p.b });
			}
		}
		v.push_back ({ _lane, a, b });
		used.swap (v);
	}

	for (size_t i = 0; i < n; ++i) {
		const double y = self.y0 + i * lh, h = lh - 2 * s;
		_view.takes ()[i]->foreach_region ([&] (std::shared_ptr<Region> r) {
			const double x0 = x_of (r->position ()), x1 = x_of (r->end_position ()) - s;
			const double a = std::max (x0, area.x0 - 20), b = std::min (x1, area.x1 + 20);
			if (b <= a) {
				return;
			}
			cairo_save (cr);
			rounded (cr, a, y, b - a, h, 4 * s);
			cairo_clip (cr);
			fill_rect (cr, a, y, b - a, h, 0x343434ff);
			for (auto const& p : used) {
				if (p.lane == (int) i) {
					const double p0 = std::max (a, x_of (p.a)), p1 = std::min (b, x_of (p.b));
					if (p1 > p0) {
						fill_rect (cr, p0, y, p1 - p0, h, c.body);
						fill_rect (cr, p0, y, p1 - p0, 2 * s, c.title);
					}
				}
			}
			const double mid = y + h / 2 + s, amp = h * .42;
			set_color (cr, (c.content & 0xffffff00) | 0xd0);
			if (std::shared_ptr<AudioRegion> ar = std::dynamic_pointer_cast<AudioRegion> (r)) {
				const double          spp = e.get_current_zoom ();
				const samplecnt_t     off = std::max<samplecnt_t> (0, (samplecnt_t) ((a - x0) * spp));
				const int             np  = (int) (b - a);
				std::vector<PeakData> pk (np + 1);
				const samplecnt_t     cnt = std::min<samplecnt_t> ((samplecnt_t) (np * spp), ar->length_samples () - off);
				const samplecnt_t     got = np > 0 && cnt > 0 ? ar->read_peaks (&pk[0], np, off, cnt, 0, spp) : 0;
				for (samplecnt_t k = 0; k < got; ++k) {
					const double t1 = std::min (1.f, pk[k].max) * amp, b1 = std::max (-1.f, pk[k].min) * amp;
					cairo_rectangle (cr, a + k, mid - t1, 1, std::max (1., t1 - b1));
				}
				cairo_fill (cr);
			} else if (std::shared_ptr<MidiRegion> mr = std::dynamic_pointer_cast<MidiRegion> (r)) {
				MidiModel::ReadLock lock (mr->model ()->read_lock ());
				int                 lo = 127, hi = 0;
				for (auto const& k : mr->model ()->notes ()) {
					lo = std::min<int> (lo, k->note ());
					hi = std::max<int> (hi, k->note ());
				}
				for (auto const& k : mr->model ()->notes ()) {
					const Beats  b0 = mr->position ().beats () + (k->time () - mr->start ().beats ());
					const double k0 = x_of (timepos_t (b0)), k1 = x_of (timepos_t (b0 + k->length ()));
					cairo_rectangle (cr, k0, y + h - 5 * s - (k->note () - lo) * (h - 10 * s) / std::max (1, hi - lo), std::max (1., k1 - k0 - 1), 2 * s);
				}
				cairo_fill (cr);
			}
			if (b - a > 30 * s) {
				cairo_translate (cr, std::max (x0, 0.), y);
				cairo_scale (cr, s, s);
				text (cr, _view.alternatives () ? r->name () : Takes::name (t, _view.takes ()[i]), 6, 9, 10.5, _view.alternatives () ? (c.content | 0xff) : 0xf3f6f7ff, Left, 300, (b - std::max (x0, 0.)) / s - 10);
			}
			cairo_restore (cr);
		});
	}
	/* borders between takes */
	for (auto const& p : used) {
		const double y = self.y0 + p.lane * lh, h = lh - 2 * s;
		fill_rect (cr, x_of (p.a), y, s, h, 0xffffffb0);
		fill_rect (cr, x_of (p.b) - s, y, s, h, 0xffffffb0);
	}
	cairo_restore (cr);
}

bool
TakeLanes::event (GdkEvent* ev)
{
	double wx = 0, wy = 0;
	gdk_event_get_coords (ev, &wx, &wy);
	const ArdourCanvas::Duple i = canvas_to_item (ArdourCanvas::Duple (wx, wy));
	Editor*                   e = dynamic_cast<Editor*> (&_view.editor ());
	std::shared_ptr<Track>    t = _view.track ();
	if (!e || !t) {
		return false;
	}
	const timepos_t at (e->pixel_to_sample (std::max (0., i.x)));
	const int       lane = (int) floor (i.y / px (TakesView::lane_height ()));
	const timecnt_t reach (e->pixel_to_sample (5 * scale ()));

	/* an edge of a part that is in use */
	auto edge_at = [&] (Part& found, bool& left) {
		for (auto const& p : _used) {
			if (p.lane != lane) {
				continue;
			}
			if (p.a.distance (at).abs () < reach) {
				found = p;
				left  = true;
				return true;
			}
			if (p.b.distance (at).abs () < reach) {
				found = p;
				left  = false;
				return true;
			}
		}
		return false;
	};
	Part part;
	bool left = false;

	if (_view.alternatives ()) {
		/* they are only looked at here */
		if (ev->type == GDK_BUTTON_PRESS) {
			editor_unfocus ();
		} else if (ev->type == GDK_2BUTTON_PRESS && ev->button.button == 1) {
			_view.activate (lane);
		}
		return ev->type == GDK_BUTTON_PRESS || ev->type == GDK_2BUTTON_PRESS;
	}

	switch (ev->type) {
		case GDK_BUTTON_PRESS:
			editor_unfocus ();
			if (ev->button.button != 1) {
				return false;
			}
			_region = region_at (lane, at);
			_lane   = lane;
			if (edge_at (part, left)) {
				_grab  = Edge;
				_left  = left;
				_from  = left ? part.a : part.b;
				_to    = _from;
				_fixed = left ? part.b : part.a;
				if (!_region) {
					_region = region_at (lane, part.a);
				}
			} else if (_region && Takes::quick_swipe) {
				_grab = Swipe;
				_from = _to = at;
			} else if (_region) {
				Takes::choose (*e, t, _view.takes ()[lane]);
				return true;
			} else {
				return true;
			}
			grab ();
			return true;
		case GDK_MOTION_NOTIFY:
			if (_grab == None) {
				e->logic_ruler_cursor (edge_at (part, left));
				return true;
			}
			_to = std::max (_region->position (), std::min (_region->end_position (), at));
			if (_grab == Edge && _to != _from && (_left ? _to >= _fixed : _to <= _fixed)) {
				_to = _fixed;
			}
			redraw ();
			gdk_event_request_motions ((GdkEventMotion*) ev);
			return true;
		case GDK_BUTTON_RELEASE: {
			if (_grab == None) {
				return true;
			}
			ungrab ();
			const int       kind = _grab;
			const timepos_t a = std::min (_from, _to), b = std::max (_from, _to);
			_grab = None;
			if (kind == Swipe && a.distance (b) < reach) {
				/* a click: the whole region of the take */
				Takes::swipe (*e, t, _view.takes ()[_lane], _region->position (), _region->end_position ());
			} else if (kind == Swipe) {
				Takes::swipe (*e, t, _view.takes ()[_lane], a, b);
			} else if (a < b) {
				const bool grows = _left ? _to < _from : _to > _from;
				int        other = _lane;
				if (!grows) {
					/* the neighbour takes the place, there are no gaps */
					for (auto const& p : _used) {
						if (p.lane != _lane && (_left ? p.b : p.a).distance (_from).abs () < reach) {
							other = p.lane;
						}
					}
				}
				if (grows || other != _lane) {
					Takes::swipe (*e, t, _view.takes ()[other], a, b);
				}
			}
			_region.reset ();
			_view.poll ();
			redraw ();
			return true;
		}
		case GDK_LEAVE_NOTIFY:
			if (_grab == None) {
				e->logic_ruler_cursor (false);
			}
			return true;
		default:
			break;
	}
	return false;
}

/* ---- header ---- */

TakesHeader::TakesHeader (TakesView& v)
	: Area (HeaderWidth, 20)
	, _view (v)
	, _hover (-1)
{
	set_size_request (px (HeaderWidth), -1);
}

void
TakesHeader::paint (cairo_t* cr, double w, double h)
{
	const double lh = TakesView::lane_height ();
	fill_rect (cr, 0, 0, w, h, 0x1e1e1eff);
	fill_rect (cr, w - 1, 0, 1, h, 0x0c0c0cff);
	fill_rect (cr, 20, 0, 8, h, 0x333333ff);
	std::shared_ptr<Track> t = _view.track ();
	if (!t) {
		return;
	}
	for (size_t i = 0; i < _view.takes ().size (); ++i) {
		const double y = i * lh, yc = y + lh / 2 - 1;
		if (_hover == (int) i) {
			fill_rect (cr, 28, y, w - 29, lh - 1, 0x272727ff);
		}
		fill_rect (cr, 28, y + lh - 1, w - 29, 1, 0x353535ff);
		if (!_view.alternatives ()) {
			icon (cr, _view.takes ()[i]->data_type () == DataType::MIDI ? "midi" : "onda", 38, yc - 9, 18, 0x8f8f8fff, 0x1e1e1eff);
		}
		if (_view.alternatives ()) {
			cairo_arc (cr, 38, y + 10, 6, 0, 2 * M_PI);
			set_color (cr, _hover == (int) i ? 0xffffffff : 0xd0d0d0ff);
			cairo_fill (cr);
			text (cr, "\u00d7", 38, y + 10, 11, 0x1e1e1eff, Center, 700);
			text (cr, Takes::alternative_name (t, _view.takes ()[i]), 80, yc, 12.5, 0xecececff, Left, 400, w - 126);
			fill_rounded (cr, w - 34, yc - 10, 21, 20, 4.5, _hover == (int) i ? 0x4a4a4aff : 0x333333ff);
			text (cr, "\u2191", w - 23.5, yc, 13, 0xe6e6e6ff, Center);
			continue;
		}
		text (cr, Takes::name (t, _view.takes ()[i]), 70, yc, 12.5, 0xecececff, Left, 300, w - 106);
		text (cr, "\u00d7", w - 18, yc, 14, _hover == (int) i ? 0xffffffff : 0x777777ff, Center);
	}
}

bool
TakesHeader::on_button_press_event (GdkEventButton* ev)
{
	const int              i = (int) floor (ev->y / scale () / TakesView::lane_height ());
	Editor*                e = dynamic_cast<Editor*> (&_view.editor ());
	std::shared_ptr<Track> t = _view.track ();
	if (!t || !e || i < 0 || i >= (int) _view.takes ().size () || ev->type != GDK_BUTTON_PRESS) {
		return true;
	}
	std::shared_ptr<Playlist> p = _view.takes ()[i];
	if (_view.alternatives ()) {
		const double x = ev->x / scale (), y = ev->y / scale () - i * TakesView::lane_height ();
		if (ev->button == 1 && x > design_width () - 36) {
			_view.activate (i);
		} else if (ev->button == 1 && fabs (x - 38) < 9 && y < 19) {
			Takes::delete_alternative (t, p);
		} else if (ev->button == 3) {
			Menus::alternatives (*fresh (_menu), _view.route_view ());
			_menu->popup (ev->button, ev->time);
		}
		return true;
	}
	if (ev->button == 1) {
		if (ev->x / scale () > design_width () - 30) {
			Takes::remove (t, p);
		} else {
			Takes::choose (*e, t, p);
		}
		return true;
	}
	Gtk::Menu* m = fresh (_menu);
	item (*m, _("Rename Take\u2026"), [this, t, p] () {
		ask (*this, _("Rename Take"), Takes::name (t, p), [t, p] (std::string const& s) { Takes::rename_take (t, p, s); });
	});
	item (*m, _("Delete Take"), [t, p] () { Takes::remove (t, p); });
	separator (*m);
	check_item (*m, _("Quick Swipe Comping"), Takes::quick_swipe, [] () { Takes::quick_swipe = !Takes::quick_swipe; });
	item (*m, _("New Comp"), [t] () { Takes::new_comp (t); });
	item (*m, _("Flatten"), [t] () { Takes::flatten (t); });
	item (*m, _("Unpack to New Tracks"), [e, t] () { Takes::unpack (*e, t); });
	m->popup (ev->button, ev->time);
	return true;
}

bool
TakesHeader::on_motion_notify_event (GdkEventMotion* ev)
{
	const int n = (int) floor (ev->y / scale () / TakesView::lane_height ());
	if (n != _hover) {
		_hover = n;
		queue_draw ();
		set_help (_view.alternatives () ? _("Inactive Track Alternative\nClick the arrow to make it the active one.") : _("Take\nClick to use the whole take. Drag over the takes to choose the best parts of each one."));
	}
	return false;
}

bool
TakesHeader::on_leave_notify_event (GdkEventCrossing*)
{
	_hover = -1;
	queue_draw ();
	return false;
}

/* ---- view ---- */

TakesView::TakesView (Session* s, PublicEditor& e, RouteTimeAxisView& parent, ArdourCanvas::Canvas& c, bool alternatives)
	: SessionHandlePtr (s)
	, TimeAxisView (s, e, &parent, c)
	, _route (parent)
	, _alternatives (alternatives)
	, _header (*this)
	, _lanes (new TakeLanes (_canvas_display, *this))
	, _state (0)
{
	logic_set_header (_header);
	poll ();
}

TakesView::~TakesView ()
{
	CatchDeletion (this);
}

std::string
TakesView::name () const
{
	return _alternatives ? _("Track Alternatives") : _("Takes");
}

Gdk::Color
TakesView::color () const
{
	return _route.color ();
}

std::shared_ptr<Stripable>
TakesView::stripable () const
{
	return _route.stripable ();
}

PresentationInfo const&
TakesView::presentation_info () const
{
	return _route.stripable ()->presentation_info ();
}

std::string
TakesView::state_id () const
{
	return string_compose (_alternatives ? "logic alternatives %1" : "logic takes %1", _route.stripable ()->id ());
}

void
TakesView::set_samples_per_pixel (double spp)
{
	TimeAxisView::set_samples_per_pixel (spp);
	_lanes->redraw ();
}

std::shared_ptr<Track>
TakesView::track () const
{
	return _route.track ();
}

void
TakesView::activate (int lane)
{
	if (track () && lane >= 0 && lane < (int) _takes.size ()) {
		Menus::use_alternative (track (), _takes[lane]);
		poll ();
	}
}

void
TakesView::poll ()
{
	std::shared_ptr<Track> t = track ();
	if (!t || !t->playlist ()) {
		return;
	}
	const Takes::List l = _alternatives ? Takes::inactive (t) : Takes::of (t);
	size_t            h = t->presentation_info ().color ();
	auto              count = [&h] (std::shared_ptr<Playlist> const& p) {
		mix (h, p->name ());
		p->foreach_region ([&h] (std::shared_ptr<Region> r) {
			mix (h, r->id ().to_s ());
			mix (h, r->position_sample ());
			mix (h, r->length_samples ());
		});
	};
	count (t->playlist ());
	for (auto const& p : l) {
		count (p);
	}
	if (h == _state && l == _takes) {
		return;
	}
	const bool size = l.size () != _takes.size () || !_state;
	_state          = h;
	_takes          = l;
	if (size) {
		set_height (std::max<size_t> (1, l.size ()) * px (lane_height ()));
		_route.request_redraw ();
	}
	_lanes->changed ();
	_header.queue_draw ();
}

} // namespace Logic
