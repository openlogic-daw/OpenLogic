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
};

/** Files of one folder that go together */
struct Pack {
	std::string              name, section, path, info, cover;
	std::vector<std::string> files; ///< paths
	uint64_t                 bytes = 0;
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

void audition_file (Editor&, std::string const& path);

/** the window of the packs. @p changed when some have been added or removed */
void sound_library (Editor&, std::function<void ()> changed);

} // namespace Logic
