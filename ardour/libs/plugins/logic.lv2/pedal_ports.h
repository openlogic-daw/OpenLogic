/*
 * OpenLogic - the controls of the effects, in the order of their .ttl files
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

namespace OpenLogic {

/* First the controls, then the meters. After them, if the effect has them: its
 * latency, the tempo, and the audio. A change here goes in the .ttl.in too */

/** Blue Echo */
struct BlueEchoPorts {
	enum {
		Sync, Note, Time, Repeats, Mix, ToneCut, Mute,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "blue-echo"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 1 }, { 0, 17, 0, 11 }, { 1, 2000, 1, 250 }, { 0, 200, 0, 73 }, { 0, 100, 0, 20 },
			{ 0, 2, 0, 1 }, { 0, 1, 0, 0 }
		};
		return all[control][what];
	}
};

/** Spring Box */
struct SpringBoxPorts {
	enum {
		Time, Tone, Style, Mix,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "spring-box"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 2, 0, 1 }, { -50, 50, 0, 0 }, { 0, 4, 0, 0 }, { 0, 100, 0, 38 }
		};
		return all[control][what];
	}
};

/** Tie Dye Delay */
struct TieDyeDelayPorts {
	enum {
		Sync, Note, Time, Feedback, Mix, Tone, Type, InputListen,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "tie-dye-delay"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 1 }, { 0, 17, 0, 10 }, { 1, 2000, 1, 375 }, { 0, 200, 0, 81 }, { 0, 100, 0, 20 },
			{ 0, 100, 0, 65 }, { 0, 1, 0, 1 }, { 0, 1, 0, 0 }
		};
		return all[control][what];
	}
};

/** Tru-Tape Delay */
struct TruTapeDelayPorts {
	enum {
		Sync, Note, Time, Feedback, Mix, HiCut, LoCut, Dirt, Flutter, Mode,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "tru-tape-delay"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 1 }, { 0, 17, 0, 8 }, { 1, 2000, 1, 500 }, { 0, 200, 0, 68 }, { 0, 100, 0, 19.5 },
			{ 200, 20000, 1, 1600 }, { 20, 500, 1, 170 }, { 0, 100, 0, 82 }, { 0, 100, 0, 80 }, { 0, 1, 0, 0 }
		};
		return all[control][what];
	}
};

/** Candy Fuzz */
struct CandyFuzzPorts {
	enum {
		Drive, Level,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "candy-fuzz"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 24, 0, 6 }, { -20, 4, 0, -8.1 }
		};
		return all[control][what];
	}
};

/** Double Dragon */
struct DoubleDragonPorts {
	enum {
		Input, Drive, Tone, Squash, Contour, Mix, Level, Mode,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "double-dragon"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ -20, 20, 0, 0 }, { 0, 32, 0, 19.2 }, { 0, 100, 0, 74 }, { 0, 100, 0, 65 }, { 0, 100, 0, 41 },
			{ 0, 100, 0, 79 }, { -20, 20, 0, 0 }, { 0, 1, 0, 0 }
		};
		return all[control][what];
	}
};

/** Fuzz Machine */
struct FuzzMachinePorts {
	enum {
		Fuzz, Tone, Level,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "fuzz-machine"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 60, 0, 45.6 }, { 0, 1, 0, 0.69 }, { -16, 20, 0, 2 }
		};
		return all[control][what];
	}
};

/** Grinder */
struct GrinderPorts {
	enum {
		Grind, Filter, Level, Mode,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "grinder"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 60, 0, 39.2 }, { 100, 4000, 1, 460 }, { -20, 16, 0, -5 }, { 0, 1, 0, 1 }
		};
		return all[control][what];
	}
};

/** Grit */
struct GritPorts {
	enum {
		Distortion, Filter, Volume,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "grit"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 60, 0, 15 }, { 500, 20000, 1, 5900 }, { -20, 8, 0, -10.4 }
		};
		return all[control][what];
	}
};

/** Happy Face Fuzz */
struct HappyFaceFuzzPorts {
	enum {
		Fuzz, Volume,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "happy-face-fuzz"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 30, 0, 30 }, { -40, 0, 0, -20 }
		};
		return all[control][what];
	}
};

/** Hi-Drive */
struct HiDrivePorts {
	enum {
		Level, BoostMode,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "hi-drive"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 20, 0, 16.4 }, { 0, 1, 0, 0 }
		};
		return all[control][what];
	}
};

/** Monster Fuzz */
struct MonsterFuzzPorts {
	enum {
		Roar, Growl, Tone, Texture, Grain, Level,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "monster-fuzz"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 40, 0, 37 }, { 0, 20, 0, 14.6 }, { 0, 100, 0, 35 }, { 0, 100, 0, 23 }, { 0, 100, 0, 47 },
			{ -30, 20, 0, -9 }
		};
		return all[control][what];
	}
};

/** OctaFuzz */
struct OctafuzzPorts {
	enum {
		Fuzz, Level, Tone,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "octafuzz"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 30, 0, 28.6 }, { -10, 30, 0, -5.1 }, { 0, 100, 0, 46 }
		};
		return all[control][what];
	}
};

/** Rawk! Distortion */
struct RawkDistortionPorts {
	enum {
		Crunch, Tone, Level,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "rawk-distortion"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 50, 0, 32 }, { 0, 100, 0, 38 }, { -5, 30, 0, 2 }
		};
		return all[control][what];
	}
};

/** Tube Burner */
struct TubeBurnerPorts {
	enum {
		Drive, Low, MidFreq, MidGain, High, Tone, Bias, Squash, Fat, Output,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "tube-burner"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 30, 0, 22.7 }, { -15, 15, 0, -3.7 }, { 400, 8000, 1, 530 }, { -15, 15, 0, 3.2 },
			{ -15, 15, 0, -5.7 }, { 1000, 18000, 1, 4721.6 }, { 0, 100, 0, 0 }, { 0, 100, 0, 10 }, { 0, 1, 0, 1 },
			{ -30, 15, 0, -6 }
		};
		return all[control][what];
	}
};

/** Vintage Drive */
struct VintageDrivePorts {
	enum {
		Drive, Tone, Level, Fat,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "vintage-drive"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 60, 0, 30 }, { 300, 5000, 1, 2000 }, { -20, 20, 0, -1 }, { 0, 1, 0, 1 }
		};
		return all[control][what];
	}
};

/** Squash Compressor */
struct SquashCompressorPorts {
	enum {
		Sustain, Level, Attack,
		Controls
	};
	enum { MeterReduction, Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "squash-compressor"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ -60, 0, 0, -16.5 }, { -20, 10, 0, 4 }, { 0, 1, 0, 1 }
		};
		return all[control][what];
	}
};

/** Auto-Funk */
struct AutoFunkPorts {
	enum {
		Cutoff, Sensitivity, BPLP, UpDown, HiLo,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "auto-funk"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 100, 0, 26 }, { -16, 20, 0, -16 }, { 0, 1, 0, 1 }, { 0, 1, 0, 0 }, { 0, 1, 0, 1 }
		};
		return all[control][what];
	}
};

/** Classic Wah */
struct ClassicWahPorts {
	enum {
		PedalPosition,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "classic-wah"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 0.517 }
		};
		return all[control][what];
	}
};

/** Graphic EQ */
struct GraphicEqPorts {
	enum {
		F01KHz, F02KHz, F04KHz, F08KHz, F16KHz, F32KHz, F64KHz, Level,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "graphic-eq"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ -12, 12, 0, -2.52 }, { -12, 12, 0, -0.84 }, { -12, 12, 0, 1.656 }, { -12, 12, 0, -1.128 },
			{ -12, 12, 0, 1.944 }, { -12, 12, 0, 2.496 }, { -12, 12, 0, 5.016 }, { -12, 12, 0, 2.496 }
		};
		return all[control][what];
	}
};

/** Modern Wah */
struct ModernWahPorts {
	enum {
		PedalPosition, Mode, Q,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "modern-wah"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 0.172 }, { 0, 4, 0, 1 }, { -50, 50, 0, 0 }
		};
		return all[control][what];
	}
};

/** Flange Factory */
struct FlangeFactoryPorts {
	enum {
		Sync, Note, Rate, Depth, Reso, Mix, Wave, Shape, Curve, Manual, Low, High,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "flange-factory"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 0 }, { 0, 17, 0, 3 }, { 0.01, 5, 1, 0.69 }, { 0, 100, 0, 10 }, { 0, 100, 0, 0 },
			{ 0, 100, 0, 59.7 }, { 0, 3, 0, 0 }, { -100, 100, 0, 0 }, { -100, 100, 0, 0 }, { 0.1, 30, 0, 2.8 },
			{ 20, 2000, 1, 20 }, { 200, 20000, 1, 6000 }
		};
		return all[control][what];
	}
};

/** Heavenly Chorus */
struct HeavenlyChorusPorts {
	enum {
		Sync, Note, Rate, Depth, Feedback, Density, Bright,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "heavenly-chorus"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 0 }, { 0, 17, 0, 1 }, { 0.05, 5, 1, 0.17 }, { 0, 100, 0, 67 }, { 0, 100, 0, 0 },
			{ 0, 100, 0, 71 }, { 0, 1, 0, 1 }
		};
		return all[control][what];
	}
};

/** Phase Tripper */
struct PhaseTripperPorts {
	enum {
		Sync, Note, Rate, Feedback, Depth,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "phase-tripper"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 0 }, { 0, 17, 0, 1 }, { 0.01, 6, 1, 0.14 }, { 0, 100, 0, 30 }, { 0, 100, 0, 67 }
		};
		return all[control][what];
	}
};

/** Phaze 2 */
struct Phaze2Ports {
	enum {
		Sync, Phaser1Note, Phaser1Rate, Phaser1Order, Phaser1Feedback, Phaser1SweepFloor, Phaser1SweepCeiling,
		Phaser1Tone, Phaser2Note, Phaser2Rate, Phaser2Order, Phaser2Feedback, Phaser2SweepFloor, Phaser2SweepCeiling,
		Phaser2Tone, OutputMix,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "phaze-2"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 1 }, { 0, 17, 0, 3 }, { 0.01, 10, 1, 0.055 }, { 4, 12, 0, 9 }, { 0, 100, 0, 29 },
			{ 20, 20000, 1, 66 }, { 20, 20000, 1, 550 }, { -100, 100, 0, 1 }, { 0, 17, 0, 5 },
			{ 0.01, 10, 1, 0.22 }, { 4, 12, 0, 7 }, { 0, 100, 0, 20 }, { 20, 20000, 1, 650 },
			{ 20, 20000, 1, 20000 }, { -100, 100, 0, -1 }, { 0, 100, 0, 55 }
		};
		return all[control][what];
	}
};

/** Retro Chorus */
struct RetroChorusPorts {
	enum {
		Sync, Note, Rate, Depth,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "retro-chorus"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 0 }, { 0, 17, 0, 14 }, { 0.1, 15, 1, 5.4 }, { 0, 100, 0, 67 }
		};
		return all[control][what];
	}
};

/** Robo Flanger */
struct RoboFlangerPorts {
	enum {
		Sync, Note, Rate, Depth, Feedback, Manual,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "robo-flanger"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 0 }, { 0, 17, 0, 3 }, { 0.01, 3, 1, 0.37 }, { 0, 100, 0, 28.5 }, { 0, 100, 0, 32 },
			{ 0.1, 30, 0, 7.4 }
		};
		return all[control][what];
	}
};

/** Roswell Ringer */
struct RoswellRingerPorts {
	enum {
		Type, FreqCoarse, FreqFine, Feedback, Mix,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "roswell-ringer"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 1 }, { -100, 100, 0, -48 }, { -1, 1, 0, -0.2 }, { 0, 100, 0, 48 }, { 0, 100, 0, 100 }
		};
		return all[control][what];
	}
};

/** Roto Phase */
struct RotoPhasePorts {
	enum {
		Sync, Note, Rate, Intensity, Type,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "roto-phase"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 0 }, { 0, 17, 0, 8 }, { 0.05, 8, 1, 2.1 }, { 0, 100, 0, 49 }, { 0, 1, 0, 0 }
		};
		return all[control][what];
	}
};

/** Spin Box */
struct SpinBoxPorts {
	enum {
		Speed, Response, FastRate, Drive, Cabinet, Bright,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "spin-box"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 2, 0, 2 }, { 0.5, 3, 0, 1.35 }, { 3, 7, 0, 6 }, { 0, 12, 0, 7.1 }, { 0, 3, 0, 1 },
			{ 0, 1, 0, 0 }
		};
		return all[control][what];
	}
};

/** The Vibe */
struct TheVibePorts {
	enum {
		Sync, Note, Rate, Depth, Type,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "the-vibe"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 0 }, { 0, 17, 0, 8 }, { 0.1, 10, 0, 1.7 }, { 0, 100, 0, 100 }, { 0, 5, 0, 2 }
		};
		return all[control][what];
	}
};

/** Total Tremolo */
struct TotalTremoloPorts {
	enum {
		Sync, Note, Rate, Depth, Wave, Smoothing, Volume, Speed, SpeedUp, SlowDown,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 0, HasPosition = 1 };
	static char const* name () { return "total-tremolo"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 1 }, { 0, 17, 0, 9 }, { 0.1, 20, 1, 4 }, { 0, 100, 0, 80 }, { 0, 100, 0, 8 },
			{ 0, 100, 0, 30 }, { -12, 12, 0, 3 }, { 0, 2, 0, 2 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }
		};
		return all[control][what];
	}
};

/** Trem-O-Tone */
struct TremOTonePorts {
	enum {
		Sync, Note, Rate, Depth, Level,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 0, HasPosition = 1 };
	static char const* name () { return "trem-o-tone"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 1 }, { 0, 17, 0, 11 }, { 0.1, 20, 1, 4 }, { 0, 100, 0, 100 }, { -12, 12, 0, 2 }
		};
		return all[control][what];
	}
};

/** Dr. Octave */
struct DrOctavePorts {
	enum {
		Direct, Octave1, Octave2, Drive,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "dr-octave"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 100, 0, 61.7 }, { 0, 100, 0, 76.9 }, { 0, 100, 0, 37.1 }, { 0, 100, 0, 68.6 }
		};
		return all[control][what];
	}
};

/** Wham */
struct WhamPorts {
	enum {
		PedalPosition, Tune, Mix,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "wham"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 1 }, { 0, 31, 0, 31 }, { 0, 100, 0, 100 }
		};
		return all[control][what];
	}
};

/** Pedalboard */
struct PedalboardPorts {
	enum {
		Pedal1, On1, KnobA1, KnobB1, KnobC1, Bus1, Pedal2, On2, KnobA2, KnobB2, KnobC2, Bus2, Pedal3, On3, KnobA3,
		KnobB3, KnobC3, Bus3, Pedal4, On4, KnobA4, KnobB4, KnobC4, Bus4, Pedal5, On5, KnobA5, KnobB5, KnobC5, Bus5,
		Pedal6, On6, KnobA6, KnobB6, KnobC6, Bus6, Pedal7, On7, KnobA7, KnobB7, KnobC7, Bus7, Pedal8, On8, KnobA8,
		KnobB8, KnobC8, Bus8, MixerAB, Output,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 1, HasPosition = 1 };
	static char const* name () { return "pedalboard"; }
};

} // namespace OpenLogic
