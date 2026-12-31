/*
 * OpenLogic - Big Dipper: where the taps are, in ms
 *
 * With rom.h, that is not in the repository, they are those of the machine.
 * Without it, the long reverb and Room 3 are those of the expired patent
 * US 4268717, and the others are ours.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <cstdint>

#if __has_include("rom.h") && !defined(OPENLOGIC_PUBLIC)
#include "rom.h"
#else
namespace BigDipper {

static const uint8_t reverb_taps[3][15] = {
	{ 21, 44, 64, 88, 107, 122, 136, 153, 170, 186, 199, 211, 222, 233, 243 },
	{ 47, 120, 134, 146, 158, 169, 180, 190, 200, 209, 217, 225, 233, 240, 244 },
	{ 34, 51, 58, 72, 83, 95, 108, 121, 137, 154, 175, 195, 212, 226, 241 },
};
static const uint8_t programs[16][8] = {
	{ 13, 34, 41, 23, 71, 57, 83, 95 },         { 31, 41, 68, 53, 97, 82, 122, 146 },       { 60, 77, 137, 112, 175, 160, 190, 212 },   { 71, 97, 162, 133, 203, 182, 226, 251 },
	{ 24, 27, 30, 33, 36, 39, 42, 45 },         { 20, 25, 30, 35, 40, 45, 50, 55 },         { 11, 22, 33, 44, 55, 66, 77, 88 },         { 19, 38, 57, 76, 95, 114, 133, 152 },
	{ 3, 6, 16, 12, 24, 20, 29, 32 },           { 15, 21, 34, 28, 47, 42, 54, 61 },         { 21, 28, 54, 44, 72, 66, 81, 91 },         { 89, 94, 111, 104, 126, 118, 141, 151 },
	{ 204, 211, 227, 222, 238, 234, 245, 254 }, { 120, 123, 247, 125, 251, 248, 127, 254 }, { 82, 86, 171, 89, 246, 173, 254, 248 },    { 62, 66, 127, 125, 190, 194, 254, 251 },
};
/* in each of 32 turns, which of the eight pairs take a step. The periods are those of the patent */
static const uint8_t steps[32] = {
	0x31, 0x02, 0x05, 0x08, 0x02, 0x11, 0x04, 0x2a, 0x01, 0x14, 0x42, 0x09, 0x00, 0x24, 0x93, 0x08,
	0x04, 0x03, 0x10, 0x28, 0x47, 0x00, 0x00, 0x1f, 0x00, 0x00, 0x23, 0x0c, 0x10, 0x01, 0x86, 0x48,
};

} // namespace BigDipper
#endif
