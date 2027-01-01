/*
 * OpenLogic - reads and writes the projects of Logic Pro (.logicx)
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>
#include <map>
#include <string>
#include <vector>

/* Nothing of Ardour here, so that it can be tried on its own */

namespace Logic {
namespace ProjectFile {

/* All times are quarter notes from bar 1, or from the start of the region
 * for what is inside of one */

struct Note {
	double at, length;
	int    pitch, velocity, channel;
};

struct Control {
	double  at;
	uint8_t status, data1, data2; /* a MIDI message */
};

/** A line of automation. Logic writes the ramps too, point by point: what is
 * in between is only useful for its shape */
struct Automation {
	enum What { Volume, Pan, Mute, SendLevel, PluginValue, Bypass, SendMute, Other }; /* Bypass and SendMute: 1 is off */

	struct Point {
		double at, value; /* dB for a level, 0 to 1 for the rest */
		bool   node;      /* one that can be seen in Logic */
	};

	What               what  = Other;
	int                index = 0; /* which send, from 0, or which value of the plug-in */
	int                plugin = 0; /* its place in Track::plugins */
	std::vector<Point> points;
};

/** Where the audio is fixed to the time: a note of Flex Pitch, or a flex marker */
struct FlexPoint {
	int64_t at     = 0;     /* samples of the file, from the beginning of the region */
	double  heard  = 0;     /* quarter notes from there */
	int64_t length = 0;     /* samples of the file */
	bool    note   = false; /* what follows is only for one */
	float   pitch  = 0;     /* as it was sung, MIDI with decimals */
	float   change = 0;     /* semitones, as the four after it */
	float   drift_in = 0, drift_out = 0, formant = 0;
	float   vibrato = 0;    /* 0 is as it was sung, and 1 twice as much */
	float   gain    = 0;    /* dB */
	int     glide[3] = { 0, 0, 0 }; /* the way to the next note, if it is joined: where it begins, its middle and its end. Samples of the file */
};

struct Region {
	std::string name;
	bool        audio     = false;
	bool        muted     = false;
	double      at        = 0;
	double      length    = 0;  /* MIDI only */
	bool        looped    = false;
	double      loop      = 0;  /* length with its repeats, 0: until the next region */
	int         file      = -1; /* in Project::files */
	int64_t     start     = 0;  /* samples of the file */
	int64_t     frames    = 0;
	double      gain      = 0;  /* dB */
	double      fade_in   = 0;  /* ms */
	double      fade_out  = 0;
	int         curve_in  = 0;  /* -99 to 99 */
	int         curve_out = 0;
	bool        cross_in  = false; /* it fades in over the one before */
	double      cross     = 0;  /* ms with the region after it, 0: no crossfade */
	int         shift     = 0;  /* semitones that Logic adds to the notes, that already have them here. Those of audio need Flex */

	std::vector<Note>       notes;
	std::vector<Control>    controls;
	std::vector<Automation> automation; /* from the beginning of the region */
	std::vector<FlexPoint>  flex;
};

/** Where Flex puts the audio of a region. Between two points it goes at one speed, and those
 * out of the region count too: its edges are often between two of them. Region::frames is what it
 * takes from the file, so what it lasts is heard (frames) */
class FlexMap
{
public:
	/** @p speed: quarter notes for each sample of the file, before the first point and after the last one */
	FlexMap (Region const&, double speed);
	double heard (double sample) const;
	double source (double quarters) const;

private:
	std::vector<std::pair<double, double>> _p;
	double                                 _speed;
};

struct Plugin {
	std::string name;
	bool        apple;      /* it comes with Logic */
	bool        instrument;
	int         slot;
	bool        notes;  /* a MIDI effect */
	bool        off;    /* bypassed */
	std::string state;  /* the record of Logic, as it is */

	/* what a Mac knows it by, if it does not come with Logic: "aufx", "Tgpj", "Crdl" */
	std::string type, code, maker;
	/** the pieces of its preset with the settings, by their name */
	std::map<std::string, std::string> settings;
};

struct Send {
	enum Mode { PostPan, PostFader, PreFader };

	int    slot, bus; /* from 0, from 1 */
	double level;     /* dB */
	Mode   mode;
	bool   off;
};

/** Regions of a track that are not heard: a take, a comp or a track alternative */
struct Lane {
	std::string         name;
	std::vector<Region> regions;
	bool                comp = false; /* made of pieces of the takes */
};

struct Track {
	enum FlexMode { NoFlex = 0, Slicing = 2, Rhythmic = 4, Monophonic = 5, Polyphonic = 6, Tempophone = 8, Speed = 9, FlexPitch = 10 };

	enum Kind { Audio, Instrument, Aux, StereoOut, Folder, Other };
	enum Out { ToStereoOut = 0, ToNothing = -1, ToDevice = -2 };

	std::string         name;
	Kind                kind    = Other;
	bool                stereo  = false;
	bool                has_mix = false;
	double              volume  = 0; /* dB, below -140 is silence */
	double              pan     = .5;
	bool                muted   = false;
	bool                solo    = false;
	int                 group   = 0;  /* from 1 */
	int                 output  = ToStereoOut; /* or a bus, from 1 */
	int                 bus     = 0;  /* that an Aux listens to */
	int                 color   = 0;  /* from 1: see color_of () */
	int                 flex    = NoFlex;
	bool                flex_automatic = false; /* the mode was chosen by the program */
	int                 flex_values[3] = { 0, 0, 0 }; /* the three controls of the mode, as they are written */
	bool                stack   = false; /* the ones after it are inside, */
	int                 depth   = 0;     /* those that are deeper */
	int                 note_in = -1;    /* in a kit, the only note it plays of the main track, */
	int                 note_out = -1;   /* and as which one */
	int                 icon    = 0;     /* as Logic numbers them, 0: none */
	std::vector<Plugin> plugins;
	std::vector<Send>   sends;
	std::vector<Region> regions;
	std::vector<Lane>   takes;        /* all the takes, and the comps that are not in use */
	bool                takes_open = false; /* they are seen */
	std::string         alternative;  /* the name of the one in use, if there are others */
	std::vector<Lane>   alternatives; /* the others */
	std::vector<Automation> automation;
};

struct File {
	std::string name, folder; /* as Logic wrote them; the folder is inside of Media, or of a Mac */
	int         rate = 0, channels = 0;
	/* these are only for writing one */
	uint32_t    size = 0, offset = 0, frames = 0;
	int         bits = 0;
};

struct Tempo {
	double at, bpm;
};

struct Meter {
	double at;
	int    num, den;
};

struct Marker {
	double      at;
	std::string name;
};

struct Project {
	std::vector<Tempo>  tempos;
	std::vector<Meter>  meters;
	std::vector<Marker> markers;
	std::vector<File>   files;
	std::vector<Track>  tracks;
	std::vector<Track>  auxes;   /* those that are only in the Mixer */
	double              master = 0; /* dB */
	int                 rate   = 48000;
	std::string         key; /* "Cmaj", "F#min", or nothing */
	bool                varispeed = false;
	int                 speed_mode = 1; /* 0 only the speed, 1 the pitch too, 2 the notes too */
	double              speed = 1;

	/* what is in the project and is not given */
	int crossfades = 0, muted_notes = 0, automation = 0, alternatives = 0, takes = 0;
	int curves = 0;      /* fades that are not straight */
	int adjustments = 0; /* MIDI regions with a quantization, a Dynamics or a Gate that is not known */
};

/** The one that Logic would open. @return its folder, or nothing if @p package is not of Logic.
 * All paths are UTF-8 */
std::string active_alternative (std::string const& package);

/** @return what is wrong, or nothing */
std::string read (std::string const& package, Project&);

/** ProjectData alone. @return what is wrong, or nothing */
std::string parse (std::string const& data, Project&);

/** A new ProjectData. @p seed: that of logic_project_seed.h, @return nothing if it is not good.
 * Of a File, its size, offset, frames and bits must be there; of a Plugin, its record or its codes */
std::string compose (std::string const& seed, Project const&);

/** The settings of a plug-in that comes with Logic, as numbers. Nothing if they are written in another way */
std::vector<float> settings_of (Plugin const&);

/** A sound of a Sampler or a Quick Sampler, and the keys that play it */
struct Zone {
	std::string file; /* its name, without a folder */
	int         root = 60, low = 0, high = 127;
	int         cents = 0; /* that it has to be moved */
	double      gain = 0;  /* dB */
	int64_t     start = 0, end = 0; /* samples of the file */
	bool        one_shot = false;
	double      softest = 0; /* dB of the softest note */
	int         soft = 0, hard = 127; /* the velocities that play it */
	bool        loop = false;
	int64_t     loop_start = 0, loop_end = 0;
};

/** @p kit: it is one of the sounds of a drum kit, that are played whole */
std::vector<Zone> zones_of (Plugin const&, bool kit);

/** Writes the first of them in its record. One of a new Channel EQ is made if it had none */
void put_settings (Plugin&, std::vector<float> const&, int channels);

/** The number that Logic gives to a key ("Cmaj", "F#min"): 7 is C major and 23 is
 * A minor, one more for each sharp and one less for each flat */
int key_number (std::string const&);

/** the color of the palette of Logic, 0xRRGGBB, and the nearest one to another */
uint32_t color_of (int number);
int      nearest_color (uint32_t rgb);

} // namespace ProjectFile
} // namespace Logic
