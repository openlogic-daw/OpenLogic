/*
 * OpenLogic - Convert to New Sampler Track
 *
 * An audio region is cut at its transients, each piece goes to a key from C1
 * up, and a region with the notes plays them as they were. The sampler is ACE
 * Fluid Synth, with a SoundFont that is written inside the project.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstring>
#include <map>
#include <string>
#include <vector>

#ifdef PLATFORM_WINDOWS
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#define ENABLE_SNDFILE_WINDOWS_PROTOTYPES 1
#endif
#include <sndfile.h>

#include <glib/gstdio.h>
#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include "pbd/stateful_diff_command.h"

#include "ardour/audiofilesource.h"
#include "ardour/audioregion.h"
#include "ardour/automation_control.h"
#include "ardour/filename_extensions.h"
#include "ardour/flex_dsp.h"
#include "ardour/lv2_plugin.h"
#include "ardour/plugin_insert.h"
#include "ardour/plugin_manager.h"
#include "ardour/route.h"
#include "ardour/session.h"
#include "ardour/session_directory.h"
#include "ardour/source_factory.h"
#include "ardour/resampled_source.h"
#include "ardour/utils.h"

#include "editor.h"
#include "logic_capture.h"
#include "logic_dialogs.h"
#include "logic_samples.h"
#include "logic_track_drop.h"
#include "midi_time_axis.h"
#include "mouse_cursors.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace {

const int first_key  = 36; /* C1 */
const int max_pieces = 64;

struct Piece {
	samplepos_t from, to; ///< in the region
};

/** One preset with one instrument: a key for each piece */
class SoundFont
{
public:
	SoundFont (std::string const& name, uint32_t rate)
		: _name (name)
		, _rate (rate)
	{
	}

	/** @p channels one or two, of the same length. From @p low to @p high it is
	 * played at other speeds; @p root is where it sounds as it is, and @p cents
	 * what it lacks to be in tune */
	void add (int key, std::vector<std::vector<Sample> > const& channels)
	{
		add (key, key, key, 0, true, channels);
	}
	/** @p softest dB of the softest note, less than 0; 0 is the usual of a SoundFont */
	void add (int root, int low, int high, int cents, bool one_shot, std::vector<std::vector<Sample> > const& channels, double softest = 0, int soft = 0, int hard = 127, uint32_t loop_from = 0, uint32_t loop_to = 0)
	{
		const bool loops = loop_to > loop_from + 8 && loop_to <= channels[0].size ();
		const bool stereo = channels.size () > 1;
		for (size_t c = 0; c < channels.size (); ++c) {
			const uint32_t start = _data.size () / 2, own = _samples;
			for (Sample s : channels[c]) {
				u16 (_data, (int16_t) lrintf (std::min (1.f, std::max (-1.f, s)) * 32767));
			}
			const uint32_t end = _data.size () / 2;
			_data.append (46 * 2, '\0'); /* the format asks for these zeros */

			text (_shdr, "Piece " + std::to_string (own + 1));
			for (uint32_t v : { start, end, loops ? start + loop_from : start, loops ? start + loop_to : end, _rate }) {
				u32 (_shdr, v);
			}
			_shdr += (char) root;
			_shdr += '\0';
			u16 (_shdr, stereo ? (c ? own - 1 : own + 1) : 0);
			u16 (_shdr, stereo ? (c ? 2 : 4) : 1); /* right, left, mono */

			bag (_ibag, _igen, _imod);
			if (softest < 0) {
				/* from the velocity to the volume, in place of the 96 dB of the format. As it was measured in Logic */
				u16 (_imod, 0x0502);
				u16 (_imod, 48);
				u16 (_imod, (uint16_t) std::min (960L, lrint (-softest * 15)));
				u16 (_imod, 0);
				u16 (_imod, 0);
			}
			gen (_igen, 43, low | high << 8); /* the keys go first, and then the velocities */
			if (soft > 0 || hard < 127) {
				gen (_igen, 44, soft | hard << 8);
			}
			gen (_igen, 17, stereo ? (c ? 500 : -500) : 0);
			/* one shot: a short note does not cut it. If not, a fifth of a second */
			gen (_igen, 38, one_shot ? 6000 : -2786);
			/* there is room for less than a semitone in the cents: the rest has its own place */
			const int semitones = (int) lrint (cents / 100.);
			if (semitones) {
				gen (_igen, 51, std::max (-120, std::min (120, semitones)));
			}
			if (cents - 100 * semitones) {
				gen (_igen, 52, cents - 100 * semitones);
			}
			if (loops) {
				gen (_igen, 54, 1);
			}
			gen (_igen, 58, root);
			gen (_igen, 53, own); /* the sample goes last */
			++_samples;
		}
	}

	bool empty () const { return !_samples; }

	std::string file () const
	{
		std::string phdr, pbag, pgen, inst, ibag = _ibag, igen = _igen, imod = _imod, shdr = _shdr;
		preset (phdr, _name, 0);
		preset (phdr, "EOP", 1);
		bag (pbag, pgen);
		gen (pgen, 41, 0);
		bag (pbag, pgen);
		gen (pgen, 0, 0);
		text (inst, _name);
		u16 (inst, 0);
		text (inst, "EOI");
		u16 (inst, ibag.size () / 4);
		bag (ibag, igen, imod);
		gen (igen, 0, 0);
		text (shdr, "EOS");
		shdr.append (26, '\0');

		std::string version;
		u16 (version, 2);
		u16 (version, 1);
		const std::string no_mod (10, '\0');
		return chunk ("RIFF", "sfbk"
		              + chunk ("LIST", "INFO" + chunk ("ifil", version) + chunk ("isng", zeroed ("EMU8000")) + chunk ("INAM", zeroed (_name)))
		              + chunk ("LIST", "sdta" + chunk ("smpl", _data))
		              + chunk ("LIST", "pdta" + chunk ("phdr", phdr) + chunk ("pbag", pbag) + chunk ("pmod", no_mod) + chunk ("pgen", pgen)
		                       + chunk ("inst", inst) + chunk ("ibag", ibag) + chunk ("imod", imod + no_mod) + chunk ("igen", igen) + chunk ("shdr", shdr)));
	}

private:
	static void u16 (std::string& s, uint16_t v)
	{
		s += (char) (v & 0xff);
		s += (char) (v >> 8);
	}
	static void u32 (std::string& s, uint32_t v)
	{
		u16 (s, v & 0xffff);
		u16 (s, v >> 16);
	}
	/** 20 bytes, the last one is a zero */
	static void text (std::string& s, std::string t)
	{
		t.resize (std::min<size_t> (t.size (), 19));
		t.resize (20, '\0');
		s += t;
	}
	/** text with its zero, of even length */
	static std::string zeroed (std::string t)
	{
		t.resize (std::min<size_t> (t.size (), 200));
		t.append (2 - t.size () % 2, '\0');
		return t;
	}
	static void gen (std::string& s, uint16_t what, int amount)
	{
		u16 (s, what);
		u16 (s, (uint16_t) amount);
	}
	static void bag (std::string& bags, std::string const& gens, std::string const& mods = std::string ())
	{
		u16 (bags, gens.size () / 4);
		u16 (bags, mods.size () / 10);
	}
	static void preset (std::string& s, std::string const& name, uint16_t bag)
	{
		text (s, name);
		u16 (s, 0);
		u16 (s, 0);
		u16 (s, bag);
		s.append (12, '\0');
	}
	static std::string chunk (char const* id, std::string const& body)
	{
		std::string s (id);
		u32 (s, body.size ());
		return s + body;
	}

	std::string _name;
	uint32_t    _rate, _samples = 0;
	std::string _data, _shdr, _ibag, _igen, _imod;
};

/** From one transient to the next, not shorter than 50 ms */
std::vector<Piece>
pieces_of (AudioRegion& r, samplecnt_t rate)
{
	const samplecnt_t  length = r.length_samples (), least = rate / 20;
	std::vector<Piece> l (1, Piece { 0, length });
	AnalysisFeatureList at = r.transients ();
	at.sort ();
	for (samplepos_t t : at) {
		const samplepos_t p = t - r.position_sample ();
		if (p - l.back ().from >= least && length - p >= least && (int) l.size () < max_pieces) {
			l.back ().to = p;
			l.push_back ({ p, length });
		}
	}
	return l;
}

PluginInfoPtr
fluid_synth ()
{
	for (auto const& i : PluginManager::instance ().lv2_plugin_info ()) {
		if (i->unique_id == "urn:ardour:a-fluidsynth") {
			return i;
		}
	}
	return PluginInfoPtr ();
}

/** The pieces as they are: without the reverb and the chorus it comes with */
void
load (std::shared_ptr<PluginInsert> pi, std::string const& path)
{
	std::shared_ptr<LV2Plugin> p = std::dynamic_pointer_cast<LV2Plugin> (pi->plugin ());
	if (!p) {
		return;
	}
	for (char const* off : { "rev_enable", "chorus_enable" }) {
		if (std::shared_ptr<AutomationControl> c = pi->automation_control (Evoral::Parameter (PluginAutomation, 0, p->port_index (off)))) {
			c->set_value (0, Controllable::NoGroup);
		}
	}
	for (auto const& d : p->get_supported_properties (false)) {
		if (d.second.datatype == Variant::PATH) {
			p->set_property (d.first, Variant (Variant::PATH, path));
		}
	}
}

} // namespace

void
Editor::logic_to_sampler ()
{
	std::shared_ptr<AudioRegion> a = logic_audio_region ();
	if (!a) {
		return;
	}
	const PluginInfoPtr synth = fluid_synth ();
	if (!synth) {
		Logic::notice (_("ACE Fluid Synth is not installed"));
		return;
	}

	const std::string dir = Glib::build_filename (_session->session_directory ().root_path (), "samplers");
	std::string       path;
	for (int n = 1; path.empty () || Glib::file_test (path, Glib::FILE_TEST_EXISTS); ++n) {
		path = Glib::build_filename (dir, legalize_for_path (a->name ()) + "-" + std::to_string (n) + ".sf2");
	}

	Logic::Capture::Pass notes;
	{
		CursorRAII  wait (*this, _cursors->wait);
		SoundFont   font (a->name (), _session->sample_rate ());
		const float gain = a->scale_amplitude ();
		int         key  = first_key;
		for (auto const& p : pieces_of (*a, _session->sample_rate ())) {
			std::vector<std::vector<Sample> > channels (std::min<uint32_t> (2, a->n_channels ()), std::vector<Sample> (p.to - p.from));
			for (size_t c = 0; c < channels.size (); ++c) {
				a->read (channels[c].data (), p.from, p.to - p.from, c);
				for (Sample& s : channels[c]) {
					s *= gain;
				}
			}
			font.add (key, channels);
			notes.notes.push_back ({ a->position_sample () + p.from, a->position_sample () + p.to, 0, (uint8_t) key, 127 });
			++key;
		}
		g_mkdir_with_parents (dir.c_str (), 0755);
		const std::string file = font.file ();
		if (!g_file_set_contents (path.c_str (), file.data (), file.size (), 0)) {
			Logic::notice (_("The samples could not be written"));
			return;
		}
	}

	MidiTimeAxisView* v = logic_track_from (*a, notes, &synth, _("convert to new sampler track"), [&] () {
		/* or it would sound twice */
		a->clear_changes ();
		a->set_muted (true);
		_session->add_command (new StatefulDiffCommand (a));
	});
	if (v) {
		if (std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (v->route ()->the_instrument ())) {
			::load (pi, path);
		}
	}
}

/* ---- files left over the headers ---- */

namespace {

typedef std::vector<std::vector<Sample> > Channels;

const samplecnt_t longest = 120; /* seconds: more does not belong in a sampler */

/** sound that is already in memory, for the converter of Import: as good as the usual
 * one, and with all the processors */
class InMemory : public ImportableSource
{
public:
	InMemory (Channels const& c, samplecnt_t rate) : _c (c), _rate (rate), _at (0) {}
	samplecnt_t read (Sample* to, samplecnt_t n)
	{
		const size_t all = std::min (_c[0].size (), _c.back ().size ()), k = std::min<size_t> (n / _c.size (), all - _at);
		for (size_t i = 0; i < k; ++i) {
			for (auto const& c : _c) {
				*to++ = c[_at + i];
			}
		}
		_at += k;
		return k * _c.size ();
	}
	uint32_t    channels () const { return _c.size (); }
	samplecnt_t length () const { return _c[0].size (); }
	samplecnt_t samplerate () const { return _rate; }
	void        seek (samplepos_t p) { _at = p; }
	samplepos_t natural_position () const { return 0; }
	bool        clamped_at_unity () const { return false; }

private:
	Channels const& _c;
	samplecnt_t     _rate;
	size_t          _at;
};

void
convert (Channels& all, samplecnt_t from, samplecnt_t to)
{
	const size_t              n = all.size ();
	ResampledImportableSource r (std::shared_ptr<ImportableSource> (new InMemory (all, from)), to, SrcBest);
	Channels                  out (n);
	std::vector<Sample>       block (ResampledImportableSource::blocksize / n * n);
	for (samplecnt_t got; (got = r.read (block.data (), block.size ())) > 0;) {
		for (samplecnt_t i = 0; i < got; ++i) {
			out[i % n].push_back (block[i]);
		}
	}
	all.swap (out);
}

/** one or two channels at the rate of the project. Empty if it can not be read */
Channels
read_file (Session& s, std::string const& path, samplecnt_t seconds = longest)
{
	Channels      all;
	SoundFileInfo info;
	std::string   err;
	if (!AudioFileSource::get_soundfile_info (path, info, err)) {
		return all;
	}
	const bool old = AudioSource::get_build_peakfiles ();
	AudioSource::set_build_peakfiles (false);
	double rate = s.nominal_sample_rate ();
	try {
		for (int c = 0; c < std::min<int> (2, info.channels); ++c) {
			std::shared_ptr<AudioFileSource> f = std::dynamic_pointer_cast<AudioFileSource> (SourceFactory::createExternal (DataType::AUDIO, s, path, c, Source::Flag (AudioFileSource::NoPeakFile), false));
			rate = f->sample_rate ();
			const samplecnt_t   n = std::min<samplecnt_t> (f->length ().samples (), seconds * (samplecnt_t) rate);
			std::vector<Sample> v (n);
			samplecnt_t         got = 0;
			while (got < n) {
				const samplecnt_t k = f->read (&v[got], got, std::min<samplecnt_t> (65536, n - got));
				if (k <= 0) {
					break;
				}
				got += k;
			}
			v.resize (got);
			all.push_back (v);
		}
	} catch (failed_constructor&) {
		all.clear ();
	}
	AudioSource::set_build_peakfiles (old);
	if (all.size () == 2) {
		const size_t n = std::min (all[0].size (), all[1].size ());
		all[0].resize (n);
		all[1].resize (n);
	}
	if (all.empty () || all[0].empty ()) {
		all.clear ();
	} else if (rate > 0 && rate != s.nominal_sample_rate ()) {
		convert (all, rate, s.nominal_sample_rate ());
	}
	return all;
}

/** without the silence of the ends, and as loud as it can be */
void
optimize (Channels& all, samplecnt_t rate)
{
	float top = 0;
	for (auto const& c : all) {
		for (Sample s : c) {
			top = std::max (top, fabsf (s));
		}
	}
	if (top < 1e-5) {
		return;
	}
	const float quiet = top * .003f; /* 50 dB below */
	size_t      a = all[0].size (), b = 0;
	for (auto const& c : all) {
		for (size_t i = 0; i < c.size (); ++i) {
			if (fabsf (c[i]) > quiet) {
				a = std::min (a, i);
				b = std::max (b, i + 1);
			}
		}
	}
	a = a > (size_t) rate / 1000 ? a - rate / 1000 : 0;
	b = std::min (all[0].size (), b + rate / 100);
	for (auto& c : all) {
		c.assign (c.begin () + a, c.begin () + b);
		for (Sample& s : c) {
			s *= .98f / top;
		}
	}
}

/** the note that sounds for longer, with decimals; 0 if there is none */
float
note_of (Channels const& all, samplecnt_t rate)
{
	std::vector<float> mono (std::min<size_t> (all[0].size (), rate * 20));
	for (auto const& c : all) {
		for (size_t i = 0; i < mono.size (); ++i) {
			mono[i] += c[i] / all.size ();
		}
	}
	const FlexDSP::Track t = FlexDSP::follow (mono.data (), mono.size (), rate);
	std::vector<float>   heard;
	for (float p : t.pitch) {
		if (p > 0) {
			heard.push_back (p);
		}
	}
	/* a drum has moments with a pitch too */
	if (heard.size () < 8 || heard.size () * 4 < t.pitch.size ()) {
		return 0;
	}
	std::nth_element (heard.begin (), heard.begin () + heard.size () / 2, heard.end ());
	return heard[heard.size () / 2];
}

} // namespace

std::shared_ptr<Processor>
Logic::sampler_with (std::shared_ptr<Route> r, std::string const& name, std::vector<SamplerZone> const& zones)
{
	Session&                         s     = r->session ();
	const PluginInfoPtr              synth = fluid_synth ();
	const samplecnt_t                rate  = s.nominal_sample_rate ();
	std::shared_ptr<Processor> const now   = r->the_instrument ();
	if (!synth || !now) {
		return std::shared_ptr<Processor> ();
	}
	SoundFont font (name, rate);
	/* many zones may be parts of the same file */
	std::map<std::string, std::pair<Channels, int>> files;
	std::vector<std::pair<SamplerZone const*, std::pair<Channels, std::pair<int64_t, int64_t>>>> cut;
	double top = 0;
	for (auto const& z : zones) {
		auto known = files.find (z.path);
		if (known == files.end ()) {
			SoundFileInfo     info;
			std::string       err;
			const std::string f = readable_sound (z.path);
			known               = files.insert ({ z.path, { Channels (), 0 } }).first;
			if (!f.empty () && AudioFileSource::get_soundfile_info (f, info, err) && info.samplerate > 0) {
				known->second = { read_file (s, f, 900), (int) info.samplerate };
			}
		}
		Channels const& whole = known->second.first;
		if (whole.empty ()) {
			continue;
		}
		const double  ratio = rate / (double) known->second.second;
		const int64_t n     = whole[0].size (), a = std::max<int64_t> (0, llrint (z.start * ratio)), b = z.end > z.start ? std::min<int64_t> (n, llrint (z.end * ratio)) : n;
		if (b - a < 2) {
			continue;
		}
		const float gain = dB_to_coefficient (z.gain);
		Channels    part;
		for (auto const& c : whole) {
			part.push_back (std::vector<ARDOUR::Sample> (c.begin () + a, c.begin () + b));
			for (ARDOUR::Sample& x : part.back ()) {
				x *= gain;
				top = std::max (top, (double) fabsf (x));
			}
		}
		std::pair<int64_t, int64_t> loop (0, 0);
		if (z.loop) {
			loop = { std::max<int64_t> (0, llrint (z.loop_start * ratio) - a), std::min<int64_t> (b - a, llrint (z.loop_end * ratio) - a) };
		}
		cut.push_back ({ &z, { std::move (part), loop } });
	}
	/* what is over 0 dB would be cut in the SoundFont: all of it goes lower, and the
	 * output of the synth gives it back */
	const double over = std::min (20., top > 1 ? 20 * log10 (top) : 0.);
	for (auto& i : cut) {
		if (over > 0) {
			const float less = dB_to_coefficient (-over);
			for (auto& c : i.second.first) {
				for (ARDOUR::Sample& x : c) {
					x *= less;
				}
			}
		}
		SamplerZone const& z = *i.first;
		font.add (z.root, z.low, z.high, z.cents, z.one_shot, i.second.first, z.softest, z.soft, z.hard, i.second.second.first, i.second.second.second);
	}
	if (font.empty ()) {
		return std::shared_ptr<Processor> ();
	}
	const std::string dir = Glib::build_filename (s.session_directory ().root_path (), "samplers");
	std::string       path;
	for (int n = 1; path.empty () || Glib::file_test (path, Glib::FILE_TEST_EXISTS); ++n) {
		path = Glib::build_filename (dir, legalize_for_path (name) + "-" + std::to_string (n) + ".sf2");
	}
	g_mkdir_with_parents (dir.c_str (), 0755);
	const std::string file = font.file ();
	if (!g_file_set_contents (path.c_str (), file.data (), file.size (), 0)) {
		return std::shared_ptr<Processor> ();
	}
	std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (now);
	if (!pi || pi->plugin ()->unique_id () != synth->unique_id) {
		PluginPtr p = synth->load (s);
		if (!p) {
			return std::shared_ptr<Processor> ();
		}
		pi.reset (new PluginInsert (s, *r, p));
		if (r->replace_processor (now, pi)) {
			return std::shared_ptr<Processor> ();
		}
	}
	::load (pi, path);
	if (std::shared_ptr<LV2Plugin> p = std::dynamic_pointer_cast<LV2Plugin> (pi->plugin ())) {
		if (std::shared_ptr<AutomationControl> c = pi->automation_control (Evoral::Parameter (PluginAutomation, 0, p->port_index ("level")))) {
			c->set_value (over, Controllable::NoGroup);
		}
	}
	return pi;
}

/** 32 bit floats */
static bool
write_wav (std::string const& path, Channels const& all, samplecnt_t rate)
{
	SF_INFO info;
	memset (&info, 0, sizeof (info));
	info.samplerate = rate;
	info.channels   = all.size ();
	info.format     = SF_FORMAT_WAV | SF_FORMAT_FLOAT;
#ifdef PLATFORM_WINDOWS
	gunichar2* w = g_utf8_to_utf16 (path.c_str (), -1, 0, 0, 0);
	SNDFILE*   f = w ? sf_wchar_open ((wchar_t const*) w, SFM_WRITE, &info) : 0;
	g_free (w);
#else
	SNDFILE* f = sf_open (path.c_str (), SFM_WRITE, &info);
#endif
	if (!f) {
		return false;
	}
	const size_t       n = all[0].size (), c = all.size ();
	std::vector<float> buf (4096 * c);
	bool               ok = true;
	for (size_t i = 0; ok && i < n; i += 4096) {
		const size_t k = std::min<size_t> (4096, n - i);
		for (size_t j = 0; j < k * c; ++j) {
			buf[j] = all[j % c][i + j / c];
		}
		ok = sf_writef_float (f, buf.data (), k) == (sf_count_t) k;
	}
	return sf_close (f) == 0 && ok;
}

void
Logic::quick_sampler_load (std::shared_ptr<PluginInsert> pi, std::string const& path, bool optimized)
{
	std::shared_ptr<LV2Plugin> p = std::dynamic_pointer_cast<LV2Plugin> (pi->plugin ());
	Session&                   s = pi->session ();
	if (!p) {
		return;
	}
	const samplecnt_t rate = s.nominal_sample_rate ();
	Channels          all  = read_file (s, path);
	if (all.empty ()) {
		notice (_("This file could not be read"));
		return;
	}
	double root = 60, cents = 0;
	if (optimized) {
		optimize (all, rate);
		const float note = note_of (all, rate);
		if (note > 0) {
			root  = std::min (127., std::max (0., rint ((double) note)));
			cents = std::max (-50., std::min (50., rint ((root - note) * 100)));
		}
	}
	std::string name = Glib::path_get_basename (path);
	if (name.rfind ('.') != std::string::npos && name.rfind ('.') > 0) {
		name.resize (name.rfind ('.'));
	}
	name = legalize_for_path (name);
	const std::string dir = Glib::build_filename (s.session_directory ().root_path (), "samplers");
	std::string       to  = Glib::build_filename (dir, name + ".wav");
	for (int n = 2; Glib::file_test (to, Glib::FILE_TEST_EXISTS); ++n) {
		to = Glib::build_filename (dir, name + "-" + std::to_string (n) + ".wav");
	}
	g_mkdir_with_parents (dir.c_str (), 0755);
	if (!write_wav (to, all, rate)) {
		notice (_("The samples could not be written"));
		return;
	}
	/* another sound has other places */
	for (auto const& v : std::vector<std::pair<char const*, double>> { { "start", 0 }, { "end", 1 }, { "loop_start", 0 }, { "loop_end", 1 }, { "fade_in", 0 }, { "fade_out", 0 }, { "crossfade", 0 }, { "root", root }, { "tune", cents } }) {
		if (std::shared_ptr<AutomationControl> c = pi->automation_control (Evoral::Parameter (PluginAutomation, 0, p->port_index (v.first)))) {
			c->set_value (v.second, Controllable::NoGroup);
		}
	}
	for (auto const& d : p->get_supported_properties (false)) {
		if (d.second.datatype == Variant::PATH) {
			p->set_property (d.first, Variant (Variant::PATH, to));
		}
	}
}

/** @p kind is one of Logic::TrackDrop::Kind */
void
Editor::logic_files_to_sampler (std::vector<std::string> const& paths, int kind)
{
	const PluginInfoPtr synth = fluid_synth ();
	if (!synth) {
		Logic::notice (_("ACE Fluid Synth is not installed"));
		return;
	}
	if (!_session || paths.empty ()) {
		return;
	}
	const samplecnt_t rate = _session->nominal_sample_rate ();
	const std::string dir  = Glib::build_filename (_session->session_directory ().root_path (), "samplers");

	/* a track for each one, or one for all of them */
	const bool                             kit = kind == Logic::TrackDrop::DrumMachine || kind == Logic::TrackDrop::ZonePerNote;
	std::vector<std::vector<std::string> > tracks;
	for (auto const& p : paths) {
		if (tracks.empty () || !kit) {
			tracks.push_back (std::vector<std::string> ());
		}
		tracks.back ().push_back (p);
	}
	for (auto const& files : tracks) {
		std::string name = Glib::path_get_basename (files.front ());
		if (name.rfind ('.') != std::string::npos && name.rfind ('.') > 0) {
			name.resize (name.rfind ('.'));
		}
		std::string path;
		{
			CursorRAII wait (*this, _cursors->wait);
			SoundFont  font (name, rate);
			int        key = first_key;
			for (auto const& f : files) {
				Channels all = read_file (*_session, f);
				if (all.empty () || key > 127) {
					continue;
				}
				if (kind == Logic::TrackDrop::QuickOriginal) {
					font.add (60, 0, 127, 0, false, all);
				} else if (kind == Logic::TrackDrop::QuickOptimized) {
					optimize (all, rate);
					const float note = note_of (all, rate);
					const int   root = note > 0 ? std::min (127, std::max (0, (int) rintf (note))) : 60;
					font.add (root, 0, 127, note > 0 ? (int) rintf ((root - note) * 100) : 0, false, all);
				} else if (kind == Logic::TrackDrop::DrumMachine) {
					font.add (key++, all);
				} else {
					/* the notes of the file, each one on its key */
					std::vector<float> mono (all[0].size ());
					for (auto const& c : all) {
						for (size_t i = 0; i < mono.size (); ++i) {
							mono[i] += c[i] / all.size ();
						}
					}
					std::vector<int64_t> cuts (1, 0);
					for (int64_t t : FlexDSP::onsets (mono.data (), mono.size (), rate)) {
						if (t - cuts.back () >= rate / 20 && (int64_t) mono.size () - t >= rate / 20 && (int) cuts.size () < max_pieces) {
							cuts.push_back (t);
						}
					}
					cuts.push_back (mono.size ());
					for (size_t i = 0; i + 1 < cuts.size () && key < 128; ++i) {
						Channels part;
						for (auto const& c : all) {
							part.push_back (std::vector<Sample> (c.begin () + cuts[i], c.begin () + cuts[i + 1]));
						}
						font.add (key++, part);
					}
				}
			}
			if (font.empty ()) {
				Logic::notice (_("This file could not be read"));
				continue;
			}
			for (int n = 1; path.empty () || Glib::file_test (path, Glib::FILE_TEST_EXISTS); ++n) {
				path = Glib::build_filename (dir, legalize_for_path (name) + "-" + std::to_string (n) + ".sf2");
			}
			g_mkdir_with_parents (dir.c_str (), 0755);
			const std::string file = font.file ();
			if (!g_file_set_contents (path.c_str (), file.data (), file.size (), 0)) {
				Logic::notice (_("The samples could not be written"));
				return;
			}
		}
		for (auto const& r : Logic::create_tracks (*this, Logic::InstrumentTracks, 1, &synth, name.c_str ())) {
			if (std::shared_ptr<PluginInsert> pi = std::dynamic_pointer_cast<PluginInsert> (r->the_instrument ())) {
				::load (pi, path);
			}
		}
	}
}
