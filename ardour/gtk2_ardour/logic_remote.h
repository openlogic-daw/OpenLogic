/*
 * OpenLogic - what can be ordered from the MCP server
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

#include "ardour/types.h"

namespace ARDOUR {
	class Region;
	class Route;
	class Session;
}

namespace Logic {

/** from now on the interface does the orders of ARDOUR::Remote */
void remote_start ();

/** something is going to wait for the user: whoever gave the order is told now */
void remote_waits (std::string const& what);
/** @return true if the files of the next file window had been given already */
bool remote_files (std::vector<std::string>&);

/** What is asked in the windows of Bounce and Export. The numbers are places in their lists */
struct ExportOrder {
	int  format    = 0; ///< WAVE, AIFF, MP3, FLAC
	int  depth     = 0; ///< 24-bit, 16-bit, 32-bit float
	int  rate      = -1; ///< 44.1, 48, 88.2, 96, 192 kHz; -1: that of the project
	int  normalize = 0; ///< Overload Protection Only, On, Off
	int  dither    = 0; ///< None, Triangular, Noise Shaping
	bool realtime  = false;
	bool bypass    = false; ///< without the effects
	bool replace   = false; ///< files that exist already
	ARDOUR::samplepos_t start = 0, end = 0; ///< end 0: until the last region
	std::string         path; ///< a file; for the tracks, a folder
	std::vector<std::shared_ptr<ARDOUR::Route> > tracks; ///< empty: all that are heard
	std::vector<std::string>                     made;   ///< the files, once it is done
};
/* they ask nothing. @return what went wrong, or nothing */
std::string remote_bounce (ARDOUR::Session&, ExportOrder&);
std::string remote_export_tracks (ARDOUR::Session&, ExportOrder&);
std::string remote_export_region (ARDOUR::Session&, ExportOrder&, std::shared_ptr<ARDOUR::Route>, std::shared_ptr<ARDOUR::Region>);

} // namespace Logic
