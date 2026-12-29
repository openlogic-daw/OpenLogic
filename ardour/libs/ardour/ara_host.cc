/*
 * OpenLogic: plug-ins with ARA (Audio Random Access), as Melodyne.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

/* What ARA calls things, and what they are here:
 *
 *   document            the project; one for each kind of plug-in
 *   musical context     its tempo and time signatures
 *   region sequence     a track
 *   audio source        the files of a region, one for each channel
 *   audio modification  what has been edited of a source in a track. The
 *                       regions of the track with the same files share it, so
 *                       that a region that is split goes on being the same
 *   playback region     the part of a region that is heard
 *
 * Nothing is told to the document from where it changes: ten times per second
 * it is compared with the project, in the thread of the interface.
 */

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <mutex>
#include <set>
#include <thread>

#include <glibmm.h>

#include "pbd/compose.h"
#include "pbd/convert.h"
#include "pbd/error.h"
#include "pbd/id.h"
#include "pbd/mutex.h"
#include "pbd/xml++.h"

#include "pluginterfaces/base/funknown.h"

#include "ARA_API/ARAInterface.h"
#include "ARA_API/ARAVST3.h"
#include "ARA_Library/Dispatch/ARAHostDispatch.h"

#include "temporal/tempo.h"

#include "ardour/ara_host.h"
#include "ardour/audio_track.h"
#include "ardour/audioregion.h"
#include "ardour/audiosource.h"
#include "ardour/automation_list.h"
#include "ardour/location.h"
#include "ardour/playlist.h"
#include "ardour/session.h"

#include "pbd/i18n.h"

using namespace PBD;
using namespace Temporal;

namespace ARDOUR {

namespace {

struct AudioFiles {
	std::string                                id;
	std::string                                name;
	std::vector<std::shared_ptr<AudioSource> > files;
	samplecnt_t                                length   = 0;
	ARA::ARAAudioSourceRef                     ref      = 0;
	bool                                       readable = false; ///< the plug-in may read it
	bool                                       fresh    = false; ///< has no state yet
};

struct Modification {
	std::string                   id;
	AudioFiles*                       source = 0;
	ARA::ARAAudioModificationRef  ref    = 0;
};

/** a part of a region that is heard */
struct Piece {
	std::shared_ptr<AudioRegion> region;
	int                          nth      = 0; ///< of those of its region
	Modification*                mod      = 0;
	samplepos_t                  position = 0;
	samplecnt_t                  length   = 0;
	samplepos_t                  start    = 0; ///< in the source
	std::string                  name;
	ARA::ARAPlaybackRegionRef    ref      = 0;

	bool same_place (Piece const& o) const
	{
		return position == o.position && length == o.length && start == o.start && name == o.name;
	}
};

/** the gain of a piece; from point to point it goes in a straight line */
struct Gain {
	samplepos_t                                 start;
	samplepos_t                                 end;
	std::vector<std::pair<samplepos_t, float> > points;
};

typedef std::vector<Gain> Gains;

/** state that waits for its regions */
struct Archive {
	std::string                        type;
	std::string                        bytes;
	std::map<std::string, std::string> mods; ///< source, modification
};

struct ArchiveReader {
	Archive const* archive;
};

struct ArchiveWriter {
	std::string bytes;
};

struct Reader {
	AudioFiles* source;
	bool    wide; ///< 64 bits
};

struct Timeline {
	std::vector<ARA::ARAContentTempoEntry>   tempos;
	std::vector<ARA::ARAContentBarSignature> bars;

	bool operator== (Timeline const& o) const
	{
		return std::equal (tempos.begin (), tempos.end (), o.tempos.begin (), o.tempos.end (), [] (ARA::ARAContentTempoEntry const& a, ARA::ARAContentTempoEntry const& b) {
			return a.timePosition == b.timePosition && a.quarterPosition == b.quarterPosition;
		}) && std::equal (bars.begin (), bars.end (), o.bars.begin (), o.bars.end (), [] (ARA::ARAContentBarSignature const& a, ARA::ARAContentBarSignature const& b) {
			return a.numerator == b.numerator && a.denominator == b.denominator && a.position == b.position;
		});
	}
};

struct ContentReader {
	ARA::ARAContentType type;
	Timeline            time;
};

ARA_MAP_HOST_REF (AudioFiles, ARA::ARAAudioSourceHostRef)
ARA_MAP_HOST_REF (Modification, ARA::ARAAudioModificationHostRef)
ARA_MAP_HOST_REF (Piece, ARA::ARAPlaybackRegionHostRef)
ARA_MAP_HOST_REF (Reader, ARA::ARAAudioReaderHostRef)
ARA_MAP_HOST_REF (ArchiveReader, ARA::ARAArchiveReaderHostRef)
ARA_MAP_HOST_REF (ArchiveWriter, ARA::ARAArchiveWriterHostRef)
ARA_MAP_HOST_REF (ContentReader, ARA::ARAContentReaderHostRef)

ARA::ARAAssertFunction no_assert = 0;

/** how many documents each plug-in has: it is started with the first one */
std::map<ARA::ARAFactory const*, int> started;

Timeline
project_time (Session& s)
{
	Timeline            t;
	const double        rate = s.nominal_sample_rate ();
	TempoMap::SharedPtr map (TempoMap::use ());
	auto                add = [&] (Beats const& b) {
		const ARA::ARAContentTempoEntry e = { map->sample_at (b) / rate, DoubleableBeats (b).to_double () };
		if (t.tempos.empty () || (e.quarterPosition > t.tempos.back ().quarterPosition && e.timePosition > t.tempos.back ().timePosition)) {
			t.tempos.push_back (e);
		}
	};
	add (Beats ());
	Tempos const& tempos (map->tempos ());
	for (auto i = tempos.begin (); i != tempos.end (); ++i) {
		add (i->beats ());
		auto next = i;
		if (i->ramped () && ++next != tempos.end ()) {
			/* it changes little by little: a point in each beat */
			for (Beats b = i->beats () + Beats (1, 0); b < next->beats (); b += Beats (1, 0)) {
				add (b);
			}
		}
	}
	/* the last tempo is the one between the last two points; far apart, the
	 * rounding to samples does not count */
	add (tempos.back ().beats () + Beats (1024, 0));

	for (auto const& m : map->meters ()) {
		t.bars.push_back ({ m.divisions_per_bar (), m.note_value (), DoubleableBeats (m.beats ()).to_double () });
	}
	return t;
}

/** the gain of a region from @p a to @p b, in the time of the project */
Gain
region_gain (std::shared_ptr<AudioRegion> r, samplepos_t a, samplepos_t b)
{
	Gain              g;
	const samplepos_t p    = r->position_sample ();
	const samplecnt_t len  = r->length_samples ();
	const bool        in   = r->fade_in_active () && r->session ().config.get_use_region_fades ();
	const bool        out  = r->fade_out_active () && r->session ().config.get_use_region_fades ();
	const bool        env  = r->envelope_active ();
	/* copies: to read a curve writes in it, and the disk may be reading it */
	const Evoral::ControlList fi (*r->fade_in ()), fo (*r->fade_out ()), en (*r->envelope ());
	const samplecnt_t li = in ? fi.when (false).samples () : 0;
	const samplecnt_t lo = out ? fo.when (false).samples () : 0;

	std::set<samplepos_t> at = { a, b };
	auto                  many = [&] (samplepos_t x, samplepos_t y, int n) {
		for (int i = 0; i <= n; ++i) {
			const samplepos_t s = x + (y - x) * i / n;
			if (s > a && s < b) {
				at.insert (s);
			}
		}
	};
	if (li > 0) {
		many (p, p + li, 32);
	}
	if (lo > 0) {
		many (p + len - lo, p + len, 32);
	}
	if (env) {
		samplepos_t last = p;
		for (auto const& e : en.events ()) {
			const samplepos_t s = p + e->when.samples ();
			many (last, s, 8);
			last = s;
		}
	}
	for (samplepos_t s : at) {
		const samplepos_t o = s - p;
		double            v = r->scale_amplitude ();
		if (li > 0 && o < li) {
			v *= fi.eval (timepos_t (o));
		}
		if (lo > 0 && o > len - lo) {
			v *= fo.eval (timepos_t (o - (len - lo)));
		}
		if (env) {
			v *= en.eval (timepos_t (o));
		}
		g.points.push_back (std::make_pair (s, (float) v));
	}
	g.start = a;
	g.end   = b;
	return g;
}

} // namespace

struct ARAPlugin::Impl {
	std::shared_ptr<ARADocument>             doc;
	Pause                                    pause;
	std::unique_ptr<ARA::Host::PlaybackRenderer> player;
	std::unique_ptr<ARA::Host::EditorRenderer>   previewer;
	std::unique_ptr<ARA::Host::EditorView>       view;

	AudioTrack*             track    = 0;
	ARA::ARARegionSequenceRef sequence = 0;
	std::string             track_name;
	uint32_t                track_color = 0;

	std::map<std::string, std::unique_ptr<Modification> > mods; ///< by their source
	std::vector<std::unique_ptr<Piece> >                  pieces;
	std::unique_ptr<Archive>                              waiting;
	std::string                                           gain_key;

	/* read while it processes, changed only in a pause */
	std::shared_ptr<Gains const> gains;

	/* the project is not always saved from the thread of the interface */
	mutable PBD::Mutex               last_lock;
	mutable std::unique_ptr<XMLNode> last_state;

	void remember (XMLNode* n) const
	{
		std::unique_ptr<XMLNode> now (n);
		if (now) {
			PBD::Mutex::Lock lm (last_lock);
			last_state.swap (now);
		}
	}
};

/** what one kind of plug-in knows of the project */
class ARADocument : public ARA::Host::AudioAccessControllerInterface
                  , public ARA::Host::ArchivingControllerInterface
                  , public ARA::Host::ContentAccessControllerInterface
                  , public ARA::Host::ModelUpdateControllerInterface
                  , public ARA::Host::PlaybackControllerInterface
{
public:
	static std::shared_ptr<ARADocument> get (Session&, ARA::ARAFactory const*);

	ARADocument (Session&, ARA::ARAFactory const*);
	~ARADocument ();

	bool valid () const { return (bool) _doc; }
	bool here () const { return std::this_thread::get_id () == _thread; }

	ARA::ARADocumentControllerRef ref () const { return _doc->getRef (); }

	/** what is done to the plug-ins from other threads waits for the clock */
	std::mutex& lock () { return _lock; }
	void        bury (std::shared_ptr<ARAPlugin>, std::function<void ()>);

	void     add (ARAPlugin*);
	void     remove (ARAPlugin*);
	void     select (std::list<std::shared_ptr<Region> > const&);
	void     show (ARAPlugin*);
	XMLNode* store (ARAPlugin const*);

	static std::vector<std::weak_ptr<ARADocument> > all;

	/* AudioAccessControllerInterface */
	ARA::ARAAudioReaderHostRef createAudioReaderForSource (ARA::ARAAudioSourceHostRef, bool) noexcept override;
	bool readAudioSamples (ARA::ARAAudioReaderHostRef, ARA::ARASamplePosition, ARA::ARASampleCount, void* const[]) noexcept override;
	void destroyAudioReader (ARA::ARAAudioReaderHostRef) noexcept override;

	/* ArchivingControllerInterface */
	ARA::ARASize getArchiveSize (ARA::ARAArchiveReaderHostRef) noexcept override;
	bool readBytesFromArchive (ARA::ARAArchiveReaderHostRef, ARA::ARASize, ARA::ARASize, ARA::ARAByte[]) noexcept override;
	bool writeBytesToArchive (ARA::ARAArchiveWriterHostRef, ARA::ARASize, ARA::ARASize, ARA::ARAByte const[]) noexcept override;
	void notifyDocumentArchivingProgress (float) noexcept override {}
	void notifyDocumentUnarchivingProgress (float) noexcept override {}
	ARA::ARAPersistentID getDocumentArchiveID (ARA::ARAArchiveReaderHostRef) noexcept override;

	/* ContentAccessControllerInterface */
	bool isMusicalContextContentAvailable (ARA::ARAMusicalContextHostRef, ARA::ARAContentType) noexcept override;
	ARA::ARAContentGrade getMusicalContextContentGrade (ARA::ARAMusicalContextHostRef, ARA::ARAContentType) noexcept override;
	ARA::ARAContentReaderHostRef createMusicalContextContentReader (ARA::ARAMusicalContextHostRef, ARA::ARAContentType, ARA::ARAContentTimeRange const*) noexcept override;
	bool isAudioSourceContentAvailable (ARA::ARAAudioSourceHostRef, ARA::ARAContentType) noexcept override { return false; }
	ARA::ARAContentGrade getAudioSourceContentGrade (ARA::ARAAudioSourceHostRef, ARA::ARAContentType) noexcept override { return ARA::kARAContentGradeInitial; }
	ARA::ARAContentReaderHostRef createAudioSourceContentReader (ARA::ARAAudioSourceHostRef, ARA::ARAContentType, ARA::ARAContentTimeRange const*) noexcept override { return 0; }
	ARA::ARAInt32 getContentReaderEventCount (ARA::ARAContentReaderHostRef) noexcept override;
	void const* getContentReaderDataForEvent (ARA::ARAContentReaderHostRef, ARA::ARAInt32) noexcept override;
	void destroyContentReader (ARA::ARAContentReaderHostRef) noexcept override;

	/* ModelUpdateControllerInterface */
	void notifyAudioSourceAnalysisProgress (ARA::ARAAudioSourceHostRef, ARA::ARAAnalysisProgressState, float) noexcept override {}
	void notifyAudioSourceContentChanged (ARA::ARAAudioSourceHostRef, ARA::ARAContentTimeRange const*, ARA::ContentUpdateScopes) noexcept override { _changed = 1; }
	void notifyAudioModificationContentChanged (ARA::ARAAudioModificationHostRef, ARA::ARAContentTimeRange const*, ARA::ContentUpdateScopes) noexcept override { _changed = 1; _session.set_dirty (); }
	void notifyPlaybackRegionContentChanged (ARA::ARAPlaybackRegionHostRef, ARA::ARAContentTimeRange const*, ARA::ContentUpdateScopes) noexcept override {}
	void notifyDocumentDataChanged () noexcept override { _changed = 1; _session.set_dirty (); }

	/* PlaybackControllerInterface */
	void requestStartPlayback () noexcept override { _session.request_roll (); }
	void requestStopPlayback () noexcept override { _session.request_stop (); }
	void requestSetPlaybackPosition (ARA::ARATimePosition) noexcept override;
	void requestSetCycleRange (ARA::ARATimePosition, ARA::ARATimeDuration) noexcept override;
	void requestEnableCycle (bool) noexcept override;

private:
	bool    tick ();
	void    empty_graves ();
	std::shared_ptr<ARADocument> held ();
	void    sync ();
	AudioFiles* source_of (std::shared_ptr<AudioRegion>);
	void    wanted (ARAPlugin*, std::vector<Piece>&);
	void    update_sequence (ARAPlugin*, int);
	void    update_gains (ARAPlugin*);
	void    drop (ARAPlugin*, Piece*);
	void    restore (ARAPlugin*);

	ARA::ARAAudioSourceProperties    properties (AudioFiles const&) const;
	ARA::ARAPlaybackRegionProperties properties (ARAPlugin*, Piece const&) const;

	Session&                                        _session;
	ARA::ARAFactory const*                          _factory;
	std::thread::id                                 _thread;
	double                                          _rate;
	ARA::Host::DocumentControllerHostInstance       _host;
	std::unique_ptr<ARA::Host::DocumentController>  _doc;
	ARA::ARAMusicalContextRef                       _context;
	Timeline                                        _time;
	std::map<std::string, std::unique_ptr<AudioFiles> > _sources;
	std::vector<ARAPlugin*>                         _plugins;
	sigc::connection                                _timer;
	bool                                            _busy;
	std::mutex                                      _lock;
	PBD::ScopedConnection                           _session_gone;
	std::vector<std::pair<std::shared_ptr<ARAPlugin>, std::function<void ()> > > _graves;
	int                                             _changed; ///< since when there is something to remember, in ticks
};

std::vector<std::weak_ptr<ARADocument> > ARADocument::all;

std::shared_ptr<ARADocument>
ARADocument::get (Session& s, ARA::ARAFactory const* f)
{
	all.erase (std::remove_if (all.begin (), all.end (), [] (std::weak_ptr<ARADocument> const& w) { return w.expired (); }), all.end ());
	for (auto const& w : all) {
		std::shared_ptr<ARADocument> d = w.lock ();
		if (d && &d->_session == &s && !strcmp (d->_factory->factoryID, f->factoryID)) {
			return d;
		}
	}
	std::shared_ptr<ARADocument> d (new ARADocument (s, f));
	if (!d->valid ()) {
		return std::shared_ptr<ARADocument> ();
	}
	all.push_back (d);
	return d;
}

ARADocument::ARADocument (Session& s, ARA::ARAFactory const* f)
	: _session (s)
	, _factory (f)
	, _thread (std::this_thread::get_id ())
	, _rate (s.nominal_sample_rate ())
	, _host (this, this, this, this, this)
	, _context (0)
	, _busy (false)
	, _changed (1)
{
	if (started[f]++ == 0) {
		const ARA::SizedStruct<ARA_STRUCT_MEMBER (ARAInterfaceConfiguration, assertFunctionAddress)> c {
			std::min<ARA::ARAAPIGeneration> (f->highestSupportedApiGeneration, ARA::kARAAPIGeneration_2_3_Final), &no_assert
		};
		f->initializeARAWithConfiguration (&c);
	}
	const std::string name = s.name ();
	const ARA::SizedStruct<ARA_STRUCT_MEMBER (ARADocumentProperties, name)> p { name.c_str () };
	ARA::ARADocumentControllerInstance const* i = f->createDocumentControllerWithDocument (&_host, &p);
	if (!i) {
		return;
	}
	_doc.reset (new ARA::Host::DocumentController (i));
	_time = project_time (s);

	_doc->beginEditing ();
	const ARA::SizedStruct<ARA_STRUCT_MEMBER (ARAMusicalContextProperties, color)> m { name.c_str (), 0, nullptr };
	_context = _doc->createMusicalContext (0, &m);
	_doc->endEditing ();

	s.DropReferences.connect_same_thread (_session_gone, [this] () {
		_timer.disconnect ();
		if (here ()) {
			std::shared_ptr<ARADocument> self = held ();
			empty_graves ();
		}
	});
	_timer = Glib::signal_timeout ().connect (sigc::mem_fun (*this, &ARADocument::tick), 100);
}

ARADocument::~ARADocument ()
{
	_timer.disconnect ();
	if (_doc) {
		_doc->beginEditing ();
		for (auto const& s : _sources) {
			_doc->destroyAudioSource (s.second->ref);
		}
		_doc->destroyMusicalContext (_context);
		_doc->endEditing ();
		_doc->destroyDocumentController ();
	}
	if (--started[_factory] == 0) {
		_factory->uninitializeARA ();
	}
}

/* ---- the project is compared with the document ---- */

/** so that it is still there when its last plug-in goes */
std::shared_ptr<ARADocument>
ARADocument::held ()
{
	for (auto const& w : all) {
		std::shared_ptr<ARADocument> d = w.lock ();
		if (d.get () == this) {
			return d;
		}
	}
	return std::shared_ptr<ARADocument> ();
}

bool
ARADocument::tick ()
{
	std::shared_ptr<ARADocument> self = held ();
	empty_graves ();
	std::lock_guard<std::mutex> lm (_lock);
	if (_busy || _session.loading () || _session.deletion_in_progress ()) {
		return true;
	}
	_busy = true;
	sync ();
	_doc->notifyModelUpdates ();
	/* once it has been still for a second: it may take a while */
	if (_changed && ++_changed > 10) {
		_changed = 0;
		for (auto const& p : _plugins) {
			p->_i->remember (store (p));
		}
	}
	_busy = false;
	return true;
}

void
ARADocument::bury (std::shared_ptr<ARAPlugin> p, std::function<void ()> gone)
{
	std::lock_guard<std::mutex> lm (_lock);
	_graves.push_back (std::make_pair (p, gone));
}

void
ARADocument::empty_graves ()
{
	std::vector<std::pair<std::shared_ptr<ARAPlugin>, std::function<void ()> > > g;
	{
		std::lock_guard<std::mutex> lm (_lock);
		g.swap (_graves);
	}
	for (auto& k : g) {
		/* its regions go after the plug-in that plays them */
		k.second ();
		k.first->unbind ();
	}
}

void
ARADocument::add (ARAPlugin* p)
{
	_plugins.push_back (p);
}

void
ARADocument::remove (ARAPlugin* p)
{
	auto i = std::find (_plugins.begin (), _plugins.end (), p);
	if (i == _plugins.end ()) {
		return;
	}
	_plugins.erase (i);
	/* the plug-in is gone, so that nothing plays them */
	_doc->beginEditing ();
	for (auto const& k : p->_i->pieces) {
		_doc->destroyPlaybackRegion (k->ref);
	}
	for (auto const& m : p->_i->mods) {
		_doc->destroyAudioModification (m.second->ref);
	}
	if (p->_i->sequence) {
		_doc->destroyRegionSequence (p->_i->sequence);
	}
	p->_i->pieces.clear ();
	p->_i->mods.clear ();
	p->_i->sequence = 0;
	_doc->endEditing ();
}

ARA::ARAAudioSourceProperties
ARADocument::properties (AudioFiles const& s) const
{
	ARA::SizedStruct<ARA_STRUCT_MEMBER (ARAAudioSourceProperties, channelArrangement)> p;
	p.name                       = s.name.c_str ();
	p.persistentID               = s.id.c_str ();
	p.sampleCount                = s.length;
	p.sampleRate                 = _rate; /* a file is read as if it had the rate of the project */
	p.channelCount               = s.files.size ();
	p.merits64BitSamples         = ARA::kARAFalse;
	p.channelArrangementDataType = ARA::kARAChannelArrangementUndefined;
	p.channelArrangement         = nullptr;
	return p;
}

ARA::ARAPlaybackRegionProperties
ARADocument::properties (ARAPlugin* g, Piece const& k) const
{
	ARA::SizedStruct<ARA_STRUCT_MEMBER (ARAPlaybackRegionProperties, color)> p;
	p.transformationFlags        = ARA::kARAPlaybackTransformationNoChanges;
	p.startInModificationTime    = k.start / _rate;
	p.durationInModificationTime = k.length / _rate;
	p.startInPlaybackTime        = k.position / _rate;
	p.durationInPlaybackTime     = k.length / _rate;
	p.regionSequenceRef          = g->_i->sequence;
	p.name                       = k.name.c_str ();
	p.color                      = nullptr;
	return p;
}

/** the source of a region, made if it is new. Only while editing */
AudioFiles*
ARADocument::source_of (std::shared_ptr<AudioRegion> r)
{
	std::string id;
	for (uint32_t i = 0; i < r->n_channels (); ++i) {
		id += (id.empty () ? "" : "-") + r->audio_source (i)->id ().to_s ();
	}
	std::unique_ptr<AudioFiles>& s = _sources[id];
	if (!s) {
		s.reset (new AudioFiles);
		s->id    = id;
		s->name  = r->audio_source ()->name ();
		s->fresh = true;
		for (uint32_t i = 0; i < r->n_channels (); ++i) {
			s->files.push_back (r->audio_source (i));
		}
		s->length = s->files[0]->readable_length_samples ();
		const ARA::ARAAudioSourceProperties p = properties (*s);
		s->ref = _doc->createAudioSource (toHostRef (s.get ()), &p);
	}
	return s.get ();
}

/** what is heard of each region: where another one is on top, that one */
void
ARADocument::wanted (ARAPlugin* p, std::vector<Piece>& v)
{
	std::shared_ptr<Playlist> pl = p->_i->track ? p->_i->track->playlist () : std::shared_ptr<Playlist> ();
	if (!pl) {
		return;
	}
	std::vector<std::shared_ptr<AudioRegion> > all;
	const std::shared_ptr<RegionList> l = pl->region_list (); /* held: the loop would not */
	for (auto const& r : *l) {
		std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (r);
		if (a && !a->muted () && a->n_channels () && a->length_samples () > 0 && a->audio_source ()->readable_length_samples () > 0) {
			all.push_back (a);
		}
	}
	std::sort (all.begin (), all.end (), [] (std::shared_ptr<AudioRegion> const& a, std::shared_ptr<AudioRegion> const& b) { return a->layer () > b->layer (); });

	std::vector<std::pair<samplepos_t, samplepos_t> > covered;
	for (auto const& r : all) {
		const samplepos_t                                 at = r->position_sample ();
		std::vector<std::pair<samplepos_t, samplepos_t> > left (1, std::make_pair (at, at + r->length_samples ()));
		for (auto const& c : covered) {
			std::vector<std::pair<samplepos_t, samplepos_t> > rest;
			for (auto const& l : left) {
				if (c.second <= l.first || c.first >= l.second) {
					rest.push_back (l);
					continue;
				}
				if (l.first < c.first) {
					rest.push_back (std::make_pair (l.first, c.first));
				}
				if (c.second < l.second) {
					rest.push_back (std::make_pair (c.second, l.second));
				}
			}
			left.swap (rest);
		}
		int n = 0;
		for (auto const& l : left) {
			Piece k;
			k.region   = r;
			k.nth      = n++;
			k.position = l.first;
			k.length   = l.second - l.first;
			k.start    = r->start_sample () + l.first - at;
			k.name     = r->name ();
			v.push_back (k);
		}
		if (r->opaque ()) {
			covered.push_back (std::make_pair (at, at + r->length_samples ()));
		}
	}
	std::sort (v.begin (), v.end (), [] (Piece const& a, Piece const& b) { return a.position < b.position; });
}

void
ARADocument::update_sequence (ARAPlugin* p, int order)
{
	ARAPlugin::Impl& i     = *p->_i;
	const uint32_t   c     = i.track->presentation_info ().color ();
	const ARA::ARAColor color = { ((c >> 24) & 0xff) / 255.f, ((c >> 16) & 0xff) / 255.f, ((c >> 8) & 0xff) / 255.f };
	i.track_name  = i.track->name ();
	i.track_color = c;
	const ARA::SizedStruct<ARA_STRUCT_MEMBER (ARARegionSequenceProperties, color)> s { i.track_name.c_str (), order, _context, &color };
	if (i.sequence) {
		_doc->updateRegionSequenceProperties (i.sequence, &s);
		return;
	}
	i.sequence = _doc->createRegionSequence (0, &s);
	if (i.previewer->isProvided ()) {
		i.previewer->addRegionSequence (i.sequence);
	}
}

void
ARADocument::drop (ARAPlugin* p, Piece* k)
{
	if (p->_i->player->isProvided ()) {
		p->_i->player->removePlaybackRegion (k->ref);
	}
	_doc->destroyPlaybackRegion (k->ref);
}

void
ARADocument::update_gains (ARAPlugin* p)
{
	/* the curves are drawn again only if something of them has changed */
	std::string key;
	for (auto const& k : p->_i->pieces) {
		AudioRegion& r = *k->region;
		key += string_compose ("%1 %2 %3 %4 %5 ", k->position, k->length, r.position_sample (), r.length_samples (), r.scale_amplitude ());
		key += string_compose ("%1 %2 %3 %4 %5 ", r.fade_in_active () ? r.fade_in ()->when (false).samples () : -1, r.fade_out_active () ? r.fade_out ()->when (false).samples () : -1,
		                       r.fade_in ()->size (), r.fade_out ()->size (), r.envelope_active () ? (int64_t) r.envelope_timestamp () : -1);
	}
	if (key == p->_i->gain_key) {
		return;
	}
	p->_i->gain_key = key;
	std::shared_ptr<Gains> g (new Gains);
	for (auto const& k : p->_i->pieces) {
		g->push_back (region_gain (k->region, k->position, k->position + k->length));
	}
	std::shared_ptr<Gains const> now (g);
	p->_i->pause ([&] () { p->_i->gains.swap (now); }, false);
}

void
ARADocument::sync ()
{
	struct Change {
		ARAPlugin*         plugin;
		std::vector<Piece> want;
		bool               regions; ///< some appear or disappear
	};
	std::vector<Change> changes;
	std::vector<ARAPlugin*> renamed;

	for (auto const& p : _plugins) {
		ARAPlugin::Impl& i = *p->_i;
		if (!i.track) {
			continue;
		}
		if (!i.sequence || i.track_name != i.track->name () || i.track_color != i.track->presentation_info ().color ()) {
			renamed.push_back (p);
		}
		Change c;
		c.plugin = p;
		wanted (p, c.want);
		bool same = c.want.size () == i.pieces.size ();
		c.regions = !same;
		for (size_t n = 0; n < c.want.size () && n < i.pieces.size (); ++n) {
			Piece const &a = c.want[n], &b = *i.pieces[n];
			if (a.region != b.region || a.nth != b.nth) {
				same = false;
				c.regions = true;
			}
			same = same && a.same_place (b);
		}
		/* new regions, or a state for the ones that there are */
		const bool restorable = i.waiting && std::any_of (i.waiting->mods.begin (), i.waiting->mods.end (), [&] (std::pair<std::string const, std::string> const& m) { return i.mods.count (m.first) > 0; });
		if (!same || restorable) {
			changes.push_back (c);
		}
	}

	/* what has been recorded further, or loaded late */
	std::vector<AudioFiles*> grown;
	for (auto const& s : _sources) {
		if (s.second->length != s.second->files[0]->readable_length_samples ()) {
			grown.push_back (s.second.get ());
		}
	}

	Timeline   time    = project_time (_session);
	const bool retimed = !(time == _time);

	if (changes.empty () && renamed.empty () && grown.empty () && !retimed) {
		for (auto const& p : _plugins) {
			update_gains (p);
		}
		return;
	}

	for (auto const& s : grown) {
		if (s->readable) {
			_doc->enableAudioSourceSamplesAccess (s->ref, false);
			s->readable = false;
		}
	}

	_changed = 1;
	_doc->beginEditing ();
	if (retimed) {
		_time = time;
		_doc->updateMusicalContextContent (_context, nullptr, ARA::ContentUpdateScopes::timelineIsAffected ());
	}
	for (auto const& s : grown) {
		s->length = s->files[0]->readable_length_samples ();
		const ARA::ARAAudioSourceProperties p = properties (*s);
		_doc->updateAudioSourceProperties (s->ref, &p);
	}
	for (auto const& p : renamed) {
		update_sequence (p, std::find (_plugins.begin (), _plugins.end (), p) - _plugins.begin ());
	}
	for (auto& c : changes) {
		ARAPlugin*       p = c.plugin;
		ARAPlugin::Impl& i = *p->_i;
		auto             f = [&] () {
			std::vector<std::unique_ptr<Piece> > now;
			for (auto& w : c.want) {
				AudioFiles*                        s = source_of (w.region);
				std::unique_ptr<Modification>& m = i.mods[s->id];
				if (!m) {
					m.reset (new Modification);
					m->source = s;
					m->id     = s->id + "@" + PBD::ID ().to_s ();
					const ARA::SizedStruct<ARA_STRUCT_MEMBER (ARAAudioModificationProperties, persistentID)> q { nullptr, m->id.c_str () };
					m->ref    = _doc->createAudioModification (s->ref, toHostRef (m.get ()), &q);
				}
				w.mod = m.get ();

				auto had = std::find_if (i.pieces.begin (), i.pieces.end (), [&] (std::unique_ptr<Piece> const& k) {
					return k && k->region == w.region && k->nth == w.nth && k->mod == w.mod;
				});
				if (had != i.pieces.end ()) {
					std::unique_ptr<Piece> k = std::move (*had);
					if (!k->same_place (w)) {
						w.ref = k->ref;
						*k    = w;
						const ARA::ARAPlaybackRegionProperties q = properties (p, *k);
						_doc->updatePlaybackRegionProperties (k->ref, &q);
					}
					now.push_back (std::move (k));
					continue;
				}
				std::unique_ptr<Piece> k (new Piece (w));
				const ARA::ARAPlaybackRegionProperties q = properties (p, *k);
				k->ref = _doc->createPlaybackRegion (w.mod->ref, toHostRef (k.get ()), &q);
				if (i.player->isProvided ()) {
					i.player->addPlaybackRegion (k->ref);
				}
				now.push_back (std::move (k));
			}
			for (auto const& k : i.pieces) {
				if (k) {
					drop (p, k.get ());
				}
			}
			i.pieces.swap (now);
		};
		/* the regions that are played can only change while it is stopped */
		if (c.regions) {
			i.pause (f, true);
		} else {
			f ();
		}
	}
	for (auto& c : changes) {
		restore (c.plugin);
	}
	_doc->endEditing ();

	for (auto const& s : _sources) {
		s.second->fresh = false;
		if (!s.second->readable) {
			s.second->readable = true;
			_doc->enableAudioSourceSamplesAccess (s.second->ref, true);
		}
	}
	for (auto const& p : _plugins) {
		update_gains (p);
	}
}

/* ---- the state that goes with the project ---- */

/** gives the modifications that have appeared what was saved of them. Only
 * while editing */
void
ARADocument::restore (ARAPlugin* p)
{
	Archive* a = p->_i->waiting.get ();
	if (!a) {
		return;
	}
	bool known = a->type == _factory->documentArchiveID;
	for (size_t i = 0; i < _factory->compatibleDocumentArchiveIDsCount; ++i) {
		known = known || a->type == _factory->compatibleDocumentArchiveIDs[i];
	}
	if (!known) {
		error << string_compose (_("What was edited with %1 was saved by a version that this one can not read"), _factory->plugInName) << endmsg;
		p->_i->waiting.reset ();
		return;
	}
	std::vector<ARA::ARAPersistentID> sources, saved, current;
	std::vector<std::string>          done;
	for (auto const& m : a->mods) {
		auto now = p->_i->mods.find (m.first);
		if (now == p->_i->mods.end ()) {
			continue; /* its region is not there, or not yet */
		}
		/* another track may have given its state to the source already */
		if (now->second->source->fresh) {
			now->second->source->fresh = false;
			sources.push_back (now->second->source->id.c_str ());
		}
		saved.push_back (m.second.c_str ());
		current.push_back (now->second->id.c_str ());
		done.push_back (m.first);
	}
	if (done.empty ()) {
		return;
	}
	ArchiveReader r = { a };
	const ARA::SizedStruct<ARA_STRUCT_MEMBER (ARARestoreObjectsFilter, audioModificationCurrentIDs)> f {
		ARA::kARAFalse, sources.size (), sources.empty () ? nullptr : sources.data (), nullptr, saved.size (), saved.data (), current.data ()
	};
	if (!_doc->restoreObjectsFromArchive (toHostRef (&r), &f)) {
		error << string_compose (_("Not all that was edited with %1 could be read"), _factory->plugInName) << endmsg;
	}
	for (auto const& d : done) {
		a->mods.erase (d);
	}
	if (a->mods.empty ()) {
		p->_i->waiting.reset ();
	}
}

static XMLNode*
archive_node (Archive const& a, std::string const& plugin)
{
	XMLNode* n = new XMLNode (X_("ARA"));
	n->set_property (X_("plugin"), plugin);
	n->set_property (X_("archive"), a.type);
	for (auto const& m : a.mods) {
		XMLNode* c = new XMLNode (X_("Modification"));
		c->set_property (X_("source"), m.first);
		c->set_property (X_("id"), m.second);
		n->add_child_nocopy (*c);
	}
	if (!a.bytes.empty ()) {
		XMLNode* d    = new XMLNode (X_("Data"));
		gchar*   text = g_base64_encode ((guchar const*) a.bytes.data (), a.bytes.size ());
		d->add_content (text);
		g_free (text);
		n->add_child_nocopy (*d);
	}
	return n;
}

XMLNode*
ARADocument::store (ARAPlugin const* p)
{
	ARAPlugin::Impl const& i    = *p->_i;
	const std::string      name = _factory->plugInName ? _factory->plugInName : "";
	/* its regions have not come yet: what was read is what there is */
	if (i.mods.empty () && i.waiting) {
		return archive_node (*i.waiting, name);
	}
	std::set<Modification*> used;
	for (auto const& k : i.pieces) {
		used.insert (k->mod);
	}
	if (i.track && i.track->playlist ()) {
		/* also those that are not heard */
		const std::shared_ptr<RegionList> l = i.track->playlist ()->region_list ();
		for (auto const& r : *l) {
			std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (r);
			for (auto const& m : i.mods) {
				if (a && a->n_channels () == m.second->source->files.size () && a->audio_source () == m.second->source->files[0]) {
					used.insert (m.second.get ());
				}
			}
		}
	}
	Archive a;
	a.type = _factory->documentArchiveID;
	std::vector<ARA::ARAAudioSourceRef>       sources;
	std::vector<ARA::ARAAudioModificationRef> mods;
	for (auto const& m : used) {
		a.mods[m->source->id] = m->id;
		sources.push_back (m->source->ref);
		mods.push_back (m->ref);
	}
	if (!mods.empty ()) {
		ArchiveWriter w;
		const ARA::SizedStruct<ARA_STRUCT_MEMBER (ARAStoreObjectsFilter, audioModificationRefs)> f {
			ARA::kARAFalse, sources.size (), sources.data (), mods.size (), mods.data ()
		};
		if (!_doc->storeObjectsToArchive (toHostRef (&w), &f)) {
			error << string_compose (_("What was edited with %1 could not be saved"), name) << endmsg;
			return 0;
		}
		a.bytes.swap (w.bytes);
	}
	return archive_node (a, name);
}

/* ---- the windows of the plug-ins ---- */

void
ARADocument::show (ARAPlugin* p)
{
	if (!p->_i->view->isProvided () || !p->_i->sequence) {
		return;
	}
	std::vector<ARA::ARAPlaybackRegionRef> r;
	for (auto const& k : p->_i->pieces) {
		r.push_back (k->ref);
	}
	const ARA::SizedStruct<ARA_STRUCT_MEMBER (ARAViewSelection, timeRange)> v {
		r.size (), r.empty () ? nullptr : r.data (), (ARA::ARASize) 1, &p->_i->sequence, nullptr
	};
	p->_i->view->notifySelection (&v);
}

void
ARADocument::select (std::list<std::shared_ptr<Region> > const& l)
{
	std::vector<ARA::ARAPlaybackRegionRef> r;
	std::vector<ARA::ARARegionSequenceRef> t;
	for (auto const& p : _plugins) {
		const size_t had = r.size ();
		for (auto const& k : p->_i->pieces) {
			if (std::find (l.begin (), l.end (), k->region) != l.end ()) {
				r.push_back (k->ref);
			}
		}
		if (r.size () > had) {
			t.push_back (p->_i->sequence);
		}
	}
	if (r.empty ()) {
		return;
	}
	const ARA::SizedStruct<ARA_STRUCT_MEMBER (ARAViewSelection, timeRange)> v { r.size (), r.data (), t.size (), t.data (), nullptr };
	for (auto const& p : _plugins) {
		if (p->_i->view->isProvided ()) {
			p->_i->view->notifySelection (&v);
		}
	}
}

/* ---- what the plug-in asks for ---- */

ARA::ARAAudioReaderHostRef
ARADocument::createAudioReaderForSource (ARA::ARAAudioSourceHostRef s, bool wide) noexcept
{
	AudioFiles* from = fromHostRef (s);
	return toHostRef (new Reader { from, wide });
}

void
ARADocument::destroyAudioReader (ARA::ARAAudioReaderHostRef r) noexcept
{
	Reader* gone = fromHostRef (r);
	delete gone;
}

bool
ARADocument::readAudioSamples (ARA::ARAAudioReaderHostRef ref, ARA::ARASamplePosition at, ARA::ARASampleCount n, void* const to[]) noexcept
{
	Reader*            r  = fromHostRef (ref);
	const samplecnt_t  chunk = 65536;
	bool               ok = true;
	std::vector<float> narrow (r->wide ? std::min<samplecnt_t> (chunk, std::max<samplecnt_t> (n, 1)) : 0);
	for (size_t c = 0; c < r->source->files.size (); ++c) {
		AudioSource& f = *r->source->files[c];
		for (samplecnt_t done = 0; done < n;) {
			const samplepos_t p   = at + done;
			samplecnt_t       now = std::min<samplecnt_t> (chunk, n - done);
			float*            out = r->wide ? narrow.data () : (float*) to[c] + done;
			samplecnt_t       got = 0;
			if (p < 0) {
				now = std::min<samplecnt_t> (now, -p);
			} else if (p < r->source->length) {
				now = std::min<samplecnt_t> (now, r->source->length - p);
				got = f.read (out, p, now);
				ok  = ok && got == now;
				got = std::max<samplecnt_t> (0, std::min (got, now));
			}
			std::fill (out + got, out + now, 0.f);
			if (r->wide) {
				std::copy (out, out + now, (double*) to[c] + done);
			}
			done += now;
		}
	}
	return ok;
}

ARA::ARASize
ARADocument::getArchiveSize (ARA::ARAArchiveReaderHostRef r) noexcept
{
	return fromHostRef (r)->archive->bytes.size ();
}

bool
ARADocument::readBytesFromArchive (ARA::ARAArchiveReaderHostRef r, ARA::ARASize at, ARA::ARASize n, ARA::ARAByte to[]) noexcept
{
	std::string const& b = fromHostRef (r)->archive->bytes;
	if (at > b.size () || n > b.size () - at) {
		return false;
	}
	memcpy (to, b.data () + at, n);
	return true;
}

bool
ARADocument::writeBytesToArchive (ARA::ARAArchiveWriterHostRef w, ARA::ARASize at, ARA::ARASize n, ARA::ARAByte const from[]) noexcept
{
	std::string& b = fromHostRef (w)->bytes;
	try {
		if (b.size () < at + n) {
			b.resize (at + n);
		}
	} catch (...) {
		return false;
	}
	memcpy (&b[at], from, n);
	return true;
}

ARA::ARAPersistentID
ARADocument::getDocumentArchiveID (ARA::ARAArchiveReaderHostRef r) noexcept
{
	return fromHostRef (r)->archive->type.c_str ();
}

bool
ARADocument::isMusicalContextContentAvailable (ARA::ARAMusicalContextHostRef, ARA::ARAContentType t) noexcept
{
	return t == ARA::kARAContentTypeTempoEntries || t == ARA::kARAContentTypeBarSignatures;
}

ARA::ARAContentGrade
ARADocument::getMusicalContextContentGrade (ARA::ARAMusicalContextHostRef c, ARA::ARAContentType t) noexcept
{
	return isMusicalContextContentAvailable (c, t) ? ARA::kARAContentGradeAdjusted : ARA::kARAContentGradeInitial;
}

ARA::ARAContentReaderHostRef
ARADocument::createMusicalContextContentReader (ARA::ARAMusicalContextHostRef c, ARA::ARAContentType t, ARA::ARAContentTimeRange const*) noexcept
{
	if (!isMusicalContextContentAvailable (c, t)) {
		return 0;
	}
	return toHostRef (new ContentReader { t, _time });
}

ARA::ARAInt32
ARADocument::getContentReaderEventCount (ARA::ARAContentReaderHostRef ref) noexcept
{
	ContentReader* r = fromHostRef (ref);
	return r->type == ARA::kARAContentTypeTempoEntries ? r->time.tempos.size () : r->time.bars.size ();
}

void const*
ARADocument::getContentReaderDataForEvent (ARA::ARAContentReaderHostRef ref, ARA::ARAInt32 n) noexcept
{
	ContentReader* r = fromHostRef (ref);
	if (r->type == ARA::kARAContentTypeTempoEntries) {
		return &r->time.tempos[n];
	}
	return &r->time.bars[n];
}

void
ARADocument::destroyContentReader (ARA::ARAContentReaderHostRef ref) noexcept
{
	ContentReader* gone = fromHostRef (ref);
	delete gone;
}

void
ARADocument::requestSetPlaybackPosition (ARA::ARATimePosition t) noexcept
{
	_session.request_locate (std::max<samplepos_t> (0, llrint (t * _rate)));
}

void
ARADocument::requestSetCycleRange (ARA::ARATimePosition t, ARA::ARATimeDuration d) noexcept
{
	Location* l = _session.locations ()->auto_loop_location ();
	const samplepos_t a = std::max<samplepos_t> (0, llrint (t * _rate)), b = llrint ((t + d) * _rate);
	if (l && b > a) {
		l->set (timepos_t (a), timepos_t (b));
	}
}

void
ARADocument::requestEnableCycle (bool yn) noexcept
{
	if (!yn || _session.locations ()->auto_loop_location ()) {
		_session.request_play_loop (yn, _session.transport_rolling ());
	}
}

/* ---- the plug-in ---- */

ARAPlugin::ARAPlugin ()
	: _i (new Impl)
{
}

ARAPlugin::~ARAPlugin ()
{
	unbind ();
}

std::shared_ptr<ARAPlugin>
ARAPlugin::bind (Session& s, Steinberg::FUnknown* component, Pause pause)
{
	if (!g_main_context_is_owner (g_main_context_default ())) {
		error << _("A plug-in can only be opened with ARA from the interface") << endmsg;
		return std::shared_ptr<ARAPlugin> ();
	}
	Steinberg::FUnknownPtr<ARA::IPlugInEntryPoint>  one (component);
	Steinberg::FUnknownPtr<ARA::IPlugInEntryPoint2> two (component);
	ARA::ARAFactory const*                          f = one && two ? one->getFactory () : 0;
	if (!f || f->highestSupportedApiGeneration < ARA::kARAAPIGeneration_2_0_Final || f->lowestSupportedApiGeneration > ARA::kARAAPIGeneration_2_3_Final) {
		return std::shared_ptr<ARAPlugin> ();
	}
	std::shared_ptr<ARADocument> d = ARADocument::get (s, f);
	if (!d) {
		return std::shared_ptr<ARAPlugin> ();
	}
	const ARA::ARAPlugInInstanceRoleFlags all = ARA::kARAPlaybackRendererRole | ARA::kARAEditorRendererRole | ARA::kARAEditorViewRole;
	ARA::ARAPlugInExtensionInstance const* x = two->bindToDocumentControllerWithRoles (d->ref (), all, all);
	if (!x) {
		return std::shared_ptr<ARAPlugin> ();
	}
	std::shared_ptr<ARAPlugin> p (new ARAPlugin);
	p->_i->doc   = d;
	p->_i->pause = pause;
	p->_i->player.reset (new ARA::Host::PlaybackRenderer (x));
	p->_i->previewer.reset (new ARA::Host::EditorRenderer (x));
	p->_i->view.reset (new ARA::Host::EditorView (x));
	d->add (p.get ());
	return p;
}

void
ARAPlugin::unbind ()
{
	if (_i->doc) {
		_i->doc->remove (this);
		_i->doc.reset ();
	}
}

void
ARAPlugin::bury (std::shared_ptr<ARAPlugin> p, std::function<void ()> gone)
{
	std::shared_ptr<ARADocument> d = p->_i->doc;
	p->set_owner (0);
	if (d && !d->here ()) {
		d->bury (p, gone);
		return;
	}
	gone ();
	p->unbind ();
}

void
ARAPlugin::set_owner (SessionObject* o)
{
	std::unique_lock<std::mutex> lm;
	if (_i->doc && !_i->doc->here ()) {
		lm = std::unique_lock<std::mutex> (_i->doc->lock ());
	}
	_i->track = dynamic_cast<AudioTrack*> (o);
}

void
ARAPlugin::shown ()
{
	if (_i->doc) {
		_i->doc->show (this);
	}
}

void
ARAPlugin::select (Session& s, std::list<std::shared_ptr<Region> > const& l)
{
	for (auto const& w : ARADocument::all) {
		if (std::shared_ptr<ARADocument> d = w.lock ()) {
			d->select (l);
		}
	}
}

XMLNode*
ARAPlugin::state () const
{
	if (_i->doc && _i->doc->here ()) {
		_i->remember (_i->doc->store (this));
	}
	PBD::Mutex::Lock lm (_i->last_lock);
	return _i->last_state ? new XMLNode (*_i->last_state) : new XMLNode (X_("ARA"));
}

void
ARAPlugin::set_state (XMLNode const& n)
{
	std::unique_ptr<Archive> a (new Archive);
	n.get_property (X_("archive"), a->type);
	for (auto const& c : n.children ()) {
		std::string source, id;
		if (c->name () == X_("Modification") && c->get_property (X_("source"), source) && c->get_property (X_("id"), id)) {
			a->mods[source] = id;
		} else if (c->name () == X_("Data")) {
			for (auto const& t : c->children ()) {
				if (t->is_content ()) {
					gsize   size = 0;
					guchar* data = g_base64_decode (t->content ().c_str (), &size);
					a->bytes.assign ((char const*) data, size);
					g_free (data);
				}
			}
		}
	}
	if (!a->mods.empty ()) {
		_i->waiting = std::move (a);
		_i->remember (new XMLNode (n));
	}
}

bool
ARAPlugin::passes_through () const
{
	return _i->track && (_i->track->monitoring_state () & MonitoringInput);
}

void
ARAPlugin::adjust (float** outs, uint32_t n_outs, samplepos_t start, pframes_t n) const
{
	Gains const* g = _i->gains.get ();
	if (!g) {
		return;
	}
	const samplepos_t end = start + n;
	samplepos_t       to  = start; /* two at once: only the first one counts */
	for (auto const& k : *g) {
		if (k.start >= end) {
			break;
		}
		const samplepos_t a = std::max (to, k.start), b = std::min (end, k.end);
		if (a >= b) {
			continue;
		}
		to = b;
		auto q = std::upper_bound (k.points.begin (), k.points.end (), a, [] (samplepos_t s, std::pair<samplepos_t, float> const& p) { return s < p.first; });
		if (q == k.points.begin () || q == k.points.end ()) {
			continue;
		}
		for (samplepos_t s = a; s < b;) {
			auto const&       p0   = *(q - 1);
			auto const&       p1   = *q;
			const samplepos_t stop = std::min (b, p1.first);
			if (p0.second != 1.f || p1.second != 1.f) {
				const float step = (p1.second - p0.second) / (p1.first - p0.first);
				for (; s < stop; ++s) {
					const float v = p0.second + step * (s - p0.first);
					for (uint32_t c = 0; c < n_outs; ++c) {
						outs[c][s - start] *= v;
					}
				}
			}
			s = stop;
			if (++q == k.points.end ()) {
				break;
			}
		}
	}
}

} // namespace ARDOUR
