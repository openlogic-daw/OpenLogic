/*
 * OpenLogic - what is inside a movie file, read with Media Foundation
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>
#include <functional>
#include <memory>
#include <string>
#include <vector>

namespace Logic {

struct MovieInfo {
	double fps     = 0;
	double seconds = 0;
	int    w       = 0; ///< as it is seen, with square pixels
	int    h       = 0;
	bool   audio   = false;
};

/** a picture, as Cairo's ARGB32 without space between rows */
struct MovieFrame {
	int                  w = 0, h = 0;
	std::vector<uint8_t> data;
};

/** Reads one movie. It is made, used and destroyed by one thread, that is not
 * the one of the interface. */
class MovieReader
{
public:
	MovieReader (std::string const& path);
	~MovieReader ();

	bool             ok () const { return _ok; }
	MovieInfo const& info () const { return _info; }
	/** the picture that is seen at @p seconds, made to fit @p w x @p h */
	bool read (double seconds, int w, int h, MovieFrame&);

private:
	struct Impl;
	std::unique_ptr<Impl> _i;
	MovieInfo             _info;
	bool                  _ok;
};

/** Writes the sound of a movie to a WAV file. @p part is told how much is done, and says whether to go on */
bool movie_audio (std::string const& path, std::string const& wav, std::function<bool (double)> part);

/** A copy of a movie with another sound, that of a WAV file of 16 bits and two channels
 * at 44.1 or 48 kHz. It begins @p late seconds after the movie. The pictures stay as
 * they are, they are not compressed again. @p to ends with .mp4 */
bool movie_with_audio (std::string const& path, std::string const& wav, double late, std::string const& to, std::function<bool (double)> part);

/** The same sound in an M4A, with AAC at @p kbps: 96, 128, 160 or 192. It has to be a WAV file as the one above */
bool wav_to_m4a (std::string const& wav, std::string const& to, int kbps);

} // namespace Logic
