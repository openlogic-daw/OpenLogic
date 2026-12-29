/*
 * OpenLogic - the tuner
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

namespace Logic {

/** opens and closes the window. It listens to the input of the selected audio track */
void toggle_tuner ();
bool tuner_shown ();

/** @return the frequency of what sounds in @p x, 0 if there is none that is clear */
double tuner_pitch (float const* x, int n, double rate);

} // namespace Logic
