/*
 * OpenLogic - loops, one-shots and sound packs in the folders of the user
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>
#include <functional>
#include <string>
#include <vector>

class Editor;

namespace Logic {

struct Sample {
	std::string name, path, folder;
	bool        loop; ///< and not a one-shot
	enum Type { Audio, Midi, Pattern, Player } type = Audio; ///< of a loop
	std::vector<std::string> tags;   ///< instruments, from the general one to the exact one
	std::vector<std::string> genres;
	std::string              key;    ///< of the scale
	int                      beats = 0;
};

/** Files of one folder that go together */
struct Pack {
	std::string              name, section, path, info, cover;
	std::vector<std::string> files; ///< paths
	uint64_t                 bytes = 0;

	/* of the library of Logic */
	bool                     logic = false;
	std::string              kind;     ///< what it says below its name
	std::vector<std::string> all;      ///< what goes away with it
	std::vector<std::string> previews; ///< what is heard of it
	size_t                   loops = 0, shots = 0, instruments = 0, effects = 0, settings = 0, spaces = 0, grids = 0;
};

/** The folders with samples: those that were added, and "Sound Library" in the
 * folder of the settings */
std::vector<std::string> sample_folders ();
void add_sample_folder (std::string const&);
void remove_sample_folder (std::string const&);
/** asks which one. @return false if it was cancelled */
bool ask_sample_folder ();

/** they are read again only if @p again */
std::vector<Sample> const& samples (bool again = false);
std::vector<Pack> packs ();

/* logic_library_apple.cc */
bool is_logic_library (std::string const& folder);
void logic_library_samples (std::string const& folder, std::vector<Sample>&);
std::vector<Pack> logic_library_packs (std::string const& folder, std::vector<Sample> const&);
/** a file with the same sound that the engine can read: Apple keeps most of its
 * loops as AAC. It is the same path if it can already. @return nothing if it fails */
std::string readable_sound (std::string const& path);
/** the same at another tempo and with its own pitch, for a loop that lasts @p beats.
 * @p fine: slower and better, for what stays in the project */
std::string fitted_sound (std::string const& path, int beats, double bpm, bool fine);

void audition_file (Editor&, std::string const& path);

/** the window of the packs. @p changed when some have been added or removed */
void sound_library (Editor&, std::function<void ()> changed);

} // namespace Logic
