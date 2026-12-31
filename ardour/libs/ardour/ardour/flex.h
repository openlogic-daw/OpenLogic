/*
 * OpenLogic - Flex Time and Flex Pitch
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <memory>
#include <string>
#include <vector>

#include "ardour/flex_dsp.h"
#include "ardour/libardour_visibility.h"
#include "ardour/types.h"

namespace ARDOUR {

class AudioRegion;
class AudioSource;
struct PeakData;

/** What has been done with Flex in a region. It is one more of its properties,
 * so it is saved, copied and undone with it, and the audio file is never touched.
 *
 * All positions are samples of the source. "from" is the place in the file,
 * "to" where it is heard. Out of lo..hi nothing changes, unless all of it was stretched:
 * then hi is heard at end (), and there is nothing after it. */
struct LIBARDOUR_API FlexState {
	enum Mode { Off, Pitch, Monophonic, Slicing, Rhythmic, Polyphonic, Speed, Tempophone };

	/** a flex marker */
	struct Mark {
		samplepos_t from, to;
	};

	struct Note {
		samplepos_t from, until;    ///< in the file
		samplepos_t at, end;        ///< where it is heard
		float       pitch;          ///< as it was sung, MIDI with decimals
		int         key;            ///< the note it is now
		float       fine    = 0;    ///< cents out of the centre of that note
		float       in      = 0;    ///< pitch drift at the start, cents
		float       out     = 0;    ///< and at the end
		float       vibrato = 100;  ///< percent
		float       gain    = 0;    ///< dB
		float       formant = 0;    ///< cents
		float       correct = 0;    ///< the slider: percent
		/** Sung in one breath with the next one: where the way to it begins, its middle and
		 * its end, in samples of the file from here. All 0 if it is not known */
		int32_t     glide[3] = { 0, 0, 0 };

		/** cents out of the centre when it was sung */
		float sung () const;
		bool  same_sound () const;
		/** where it ends when only the beginnings are held, as in Logic: this one's, and that
		 * of what comes next */
		samplepos_t end_before (samplepos_t next_from, samplepos_t next_at) const;
		bool        loose_end (samplepos_t next_from, samplepos_t next_at) const;
	};

	Mode              mode      = Off;
	bool              automatic = false; ///< the mode was chosen by the program
	samplepos_t       lo = 0, hi = 0;
	samplecnt_t       extra = 0;            ///< how much later than hi its sound ends, because the region was stretched
	bool              fill          = true; ///< Slicing: Fill Gaps
	float             decay         = 0;    ///< Slicing and Rhythmic, seconds; 0: it does not fade
	float             slice         = 100;  ///< percent
	float             formant_track = 0;    ///< how much the formants go with the pitch, 0 to 1
	float             formant_shift = 0;    ///< cents
	float             grain         = 49;   ///< Tempophone: Grain Size, ms
	float             cross         = 100;  ///< and Crossfade, percent
	bool              complex       = true; ///< Polyphonic: the slower engine of RubberBand
	bool              percussive    = false; ///< Monophonic: what is around a transient is not stretched
	float             loop          = 50;   ///< Rhythmic: Loop Length, percent of the slice
	float             offset        = 0;    ///< and Loop Offset, ms to the left
	bool              keep_unvoiced = false; ///< Pitch: the formants of the consonants stay as they are
	float             transpose     = 0;    ///< cents: all of the region, in any mode
	bool              enabled       = true; ///< the "Flex" of the region: without it nothing of this is heard
	std::vector<Mark> marks;                ///< in order, both by from and by to
	std::vector<Note> notes;                ///< in order; empty while they are as they were found

	std::string      to_string () const;
	static FlexState parse (std::string const&);

	bool time () const { return mode > Pitch; }
	/** where hi is heard */
	samplepos_t end () const { return hi + extra; }
	/** the region has another length than its part of the file, and that is heard */
	bool stretched () const { return extra && mode != Off && enabled; }
	/** all of it, from lo on, takes @p ratio times what it takes now */
	void stretch (double ratio);
	/** the notes of an analysis, where they are heard while nobody has moved them */
	std::vector<Note> rested (std::vector<Note>) const;
	/** the same for one place of the file: only the markers and the length of the region count */
	samplepos_t rest_of (samplepos_t from) const;
	/** the time of the region while nobody has touched its notes */
	std::vector<Mark> rest () const;
	/** the points that fix the time in this mode, lo and hi among them. In Flex Pitch, as in
	 * Logic, the markers hold it too, where the notes leave room for them */
	std::vector<Mark> map () const;
	/** the audio sounds as it is in the file */
	bool neutral () const;

	static double source_of (std::vector<Mark> const& map, double heard);
	static double heard_of (std::vector<Mark> const& map, double source);
};

/** What the program finds in the audio, from the sample @p from on */
struct LIBARDOUR_API FlexAnalysis {
	samplepos_t               from = 0, until = 0;
	FlexDSP::Track            track;
	FlexDSP::Epochs           epochs;
	std::vector<FlexState::Note> notes;
	std::vector<samplepos_t>  transients;
	FlexState::Mode           best = FlexState::Polyphonic;

	/** what Vibrato changes in a note */
	FlexDSP::Vibrato vibrato (FlexState const&, size_t note) const;
	/** semitones that a note asks for at a sample of the file. @p wave: vibrato () of it */
	float semitones (FlexState const&, size_t note, FlexDSP::Vibrato const& wave, double at) const;
};

/** Pieces that are not heard as they are in the file */
class FlexSound
{
public:
	struct Piece {
		std::string                      key; ///< what it is made from
		samplepos_t                      at = 0;
		samplecnt_t                      length = 0;
		std::vector<std::vector<Sample>> audio;
	};
	std::vector<std::shared_ptr<Piece const>> pieces;
	std::string                               state;

	/** puts them over what was read of the source from @p start on */
	void lay (Sample*, samplepos_t start, samplecnt_t, uint32_t channel) const;
};

class LIBARDOUR_API Flex
{
public:
	typedef std::vector<std::shared_ptr<AudioSource> > Sources;

	/** ends the thread; called when the library is closed */
	static void terminate ();
	/** forgets everything; called when a project is closed */
	static void flush ();

	/** the sound of a region has to be made again, in the background */
	static void request (std::shared_ptr<AudioRegion>);
	/** what was found in that part of the audio; null, and it is looked for, if it is not known yet */
	static std::shared_ptr<FlexAnalysis const> analysis (std::shared_ptr<AudioRegion const>);

	/** Gives the regions the sound that is ready. The interface calls it
	 * regularly from its own thread. @return true if something has changed */
	static bool deliver ();
	/** something is being made or looked for */
	static bool busy ();

	static std::shared_ptr<FlexSound const> make (Sources const&, FlexState const&, std::string const& text, std::shared_ptr<FlexSound const> before);

	/** The waveform between two samples of what is heard, with Flex applied.
	 * @p peaks gets @p n values */
	static void peaks (std::shared_ptr<AudioRegion const>, std::vector<FlexState::Mark> const& map, uint32_t channel,
	                   double start, double per_pixel, int n, std::vector<PeakData>& peaks);

private:
	static void work ();
	static std::shared_ptr<FlexAnalysis const> analyse (Sources const&, samplepos_t from, samplepos_t until);
};

} // namespace ARDOUR
