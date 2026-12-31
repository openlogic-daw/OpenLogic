/*
 * OpenLogic - Vintage Electric Piano: what makes each of its pianos different
 *
 * A tine or a reed that moves in front of a pickup. These numbers were found
 * by listening to Logic Pro 13: see docs/electric-piano.md
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

namespace EP {

struct Model {
	char const* name;
	double      off, power;       ///< the pickup: where it is, and how narrow
	double      swing[3];         ///< how far the tine goes, by key: exp (a + b u + c u^2), u = (key - 60) / 24
	double      loud[3], fade[3]; ///< the same for its volume, and for how much of it goes in a second
	double      touch, dull;      ///< what the strength does to the swing, and the first pole in Hz
	double      bell;             ///< the higher tones of the tine
};
static const int n_models = 19;
static Model const models[n_models] = {
	{ "Attack Piano", 0.7024, 0.1353, { 0.7576, -0.8914, -0.1578 }, { -0.4768, 1.132, -0.4086 }, { -0.091, 0.225, 0.215 }, 2.011, 35768, 0.0018 },
	{ "Deluxe Classic", 0.3561, 2.109, { 0.1856, -1.269, -0.3204 }, { -2.229, 1.42, 0.3975 }, { -0.912, 2.007, -0.537 }, 2.141, 1343, 0.0005 },
	{ "Deluxe Modern", 0.4326, 1.903, { -0.0645, -1.324, 0.0468 }, { -2.132, 1.471, 0.3546 }, { -0.777, 0.724, 0.365 }, 1.672, 2192, 0.0005 },
	{ "Electra Piano", 1.023, 0.9626, { 0.2044, -0.891, 0.4976 }, { -1.455, 1.189, -0.5084 }, { -0.036, 0.424, 0.337 }, 1.121, 2679, 0.0005 },
	{ "Suitcase Mark I", 0.7208, 0.1359, { 1.229, -1.251, 0.0059 }, { -1.166, 1.609, 0.1466 }, { -1.100, 0.379, 0.550 }, 2.035, 1097, 0.0005 },
	{ "Suitcase Mark I Bright", 0.1506, 1.834, { 1.009, -1.246, -0.4558 }, { -2.185, 1.503, 0.2234 }, { -0.815, 0.441, 0.308 }, 1, 4189, 0.0005 },
	{ "Suitcase Mark II", 0.5388, 0.5884, { 1.296, -1.493, -0.3723 }, { -1.762, 1.883, 0.3612 }, { -0.826, 0.359, 0.470 }, 1.23, 36033, 0.0005 },
	{ "Suitcase Mark IV", 1.011, 1.293, { -0.3441, -1.057, 0.207 }, { -1.006, 1.14, -0.1049 }, { -0.943, 0.971, -0.025 }, 2.076, 1454, 0.0005 },
	{ "Stage Mark I", 0.7678, 0.1353, { 1.027, -0.5414, -0.2224 }, { -0.6498, 0.9376, 0.0975 }, { -1.060, 0.722, 0.308 }, 1.776, 1131, 0.0005 },
	{ "Stage Mark II", 0.4971, 0.1353, { 0.794, -0.748, 0.2279 }, { -0.4545, 1.063, -0.5966 }, { -1.137, 0.581, 0.554 }, 1.779, 2301, 0.0005 },
	{ "Stage Mark II Bright", 0.1357, 4.048, { -0.3182, -0.9537, -0.2655 }, { -2.466, 0.999, 0.8514 }, { -0.826, 0.816, 0.097 }, 2.11, 2624, 0.0005 },
	{ "Stage Mark II Hard", 0.1801, 1.002, { 0.8193, -0.9042, -0.1119 }, { -2.058, 1.239, 0.0789 }, { -0.447, 0.512, 0.246 }, 2.104, 1097, 0.0005 },
	{ "Metal Piano", 1.567, 0.1353, { 1.293, -0.4329, 0.258 }, { -1.464, 0.6169, -0.0913 }, { -0.659, 0.634, 0.205 }, 0.4352, 1813, 0.0009 },
	{ "Wurlitzer 200A", 0.5555, 0.6164, { 0.935, -0.5743, -0.1578 }, { -1.802, 1.055, -0.1622 }, { 0.041, 1.035, -0.273 }, 1.858, 16252, 0.0002 },
	{ "Wurlitzer 240V", 1.001, 2.568, { 0.829, -0.7365, -0.6275 }, { -2.658, 1.251, 0.8933 }, { 0.038, 0.765, -0.092 }, 0.9732, 3566, 0.0002 },
	{ "Wurlitzer Classic", 1.17, 1.099, { 0.6432, -1.064, 0.2555 }, { -1.933, 1.141, -0.2642 }, { -0.266, 0.854, -0.046 }, 1.707, 2501, 0.0002 },
	{ "Wurlitzer Funk", 0.7712, 0.2922, { 1.28, -0.614, -0.303 }, { -1.366, 0.8198, -0.113 }, { 0.293, -0.695, 0.178 }, 1.016, 1259, 0.0002 },
	{ "Wurlitzer Modern", 1.047, 1.418, { 0.9057, -1.282, 0.2771 }, { -2.141, 1.175, -0.2865 }, { -0.297, 0.074, 0.414 }, 2.099, 3947, 0.0002 },
	{ "Wurlitzer Soft", 0.5071, 0.1353, { -0.3913, -1.083, 0.113 }, { 0.4589, 1.064, 0.3165 }, { -0.183, 0.659, 0.024 }, 2.155, 2571, 0.0002 },
};

} // namespace EP
