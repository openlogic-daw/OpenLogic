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
#include <string>
#include <vector>

#include <glib/gstdio.h>
#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>

#include "pbd/stateful_diff_command.h"

#include "ardour/audioregion.h"
#include "ardour/automation_control.h"
#include "ardour/filename_extensions.h"
#include "ardour/lv2_plugin.h"
#include "ardour/plugin_insert.h"
#include "ardour/plugin_manager.h"
#include "ardour/route.h"
#include "ardour/session.h"
#include "ardour/session_directory.h"
#include "ardour/utils.h"

#include "editor.h"
#include "logic_capture.h"
#include "logic_dialogs.h"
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

	/** @p channels one or two, of the same length */
	void add (int key, std::vector<std::vector<Sample> > const& channels)
	{
		const bool stereo = channels.size () > 1;
		for (size_t c = 0; c < channels.size (); ++c) {
			const uint32_t start = _data.size () / 2, own = _samples;
			for (Sample s : channels[c]) {
				u16 (_data, (int16_t) lrintf (std::min (1.f, std::max (-1.f, s)) * 32767));
			}
			const uint32_t end = _data.size () / 2;
			_data.append (46 * 2, '\0'); /* the format asks for these zeros */

			text (_shdr, "Piece " + std::to_string (own + 1));
			for (uint32_t v : { start, end, start, end, _rate }) {
				u32 (_shdr, v);
			}
			_shdr += (char) key;
			_shdr += '\0';
			u16 (_shdr, stereo ? (c ? own - 1 : own + 1) : 0);
			u16 (_shdr, stereo ? (c ? 2 : 4) : 1); /* right, left, mono */

			bag (_ibag, _igen);
			gen (_igen, 43, key | key << 8); /* only this key: it goes first */
			gen (_igen, 17, stereo ? (c ? 500 : -500) : 0);
			gen (_igen, 38, 6000); /* one shot: a short note does not cut it */
			gen (_igen, 58, key);
			gen (_igen, 53, own); /* the sample goes last */
			++_samples;
		}
	}

	std::string file () const
	{
		std::string phdr, pbag, pgen, inst, ibag = _ibag, igen = _igen, shdr = _shdr;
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
		bag (ibag, igen);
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
		                       + chunk ("inst", inst) + chunk ("ibag", ibag) + chunk ("imod", no_mod) + chunk ("igen", igen) + chunk ("shdr", shdr)));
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
	static void bag (std::string& bags, std::string const& gens)
	{
		u16 (bags, gens.size () / 4);
		u16 (bags, 0);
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
	std::string _data, _shdr, _ibag, _igen;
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
