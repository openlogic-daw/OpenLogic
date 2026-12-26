/*
 * OpenLogic - the controls of the MIDI effects, in the order of midi.ttl
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

namespace OpenLogicMidi {

/* First the controls, then the meters and the keys that sound. After them: the
 * tempo, the switch, and the MIDI input and output. A change here goes in
 * midi.ttl.in too */

/** Arpeggiator */
struct ArpeggiatorPorts {
	enum {
		Play, SilentCapture, Latch, LatchMode, DeleteLast, Clear, Rate, DoubleRate, HalveRate, InputSnap, NoteOrder,
		NoteOrderVariation, OctaveRange, OctavingMode, NoteLength, NoteLengthRandom, Swing, CycleLength,
		VelocityBase, VelocityRange, VelocityAlteration, VelocityRandom, DeCrescendo, Key, ScaleType, KeyboardSplit,
		ArpeggioRangeStart, ArpeggioRangeEnd, RemoteRangeStart, RemoteRangeEnd, MidiControllerA,
		ControllerDestinationA, MidiControllerB, ControllerDestinationB, MidiControllerC, ControllerDestinationC,
		MidiControllerD, ControllerDestinationD, GridControl, GridLength, Step1, Step2, Step3, Step4, Step5, Step6,
		Step7, Step8, Step9, Step10, Step11, Step12, Step13, Step14, Step15, Step16, Tie1, Tie2, Tie3, Tie4, Tie5,
		Tie6, Tie7, Tie8, Tie9, Tie10, Tie11, Tie12, Tie13, Tie14, Tie15, Tie16, Chord1, Chord2, Chord3, Chord4,
		Chord5, Chord6, Chord7, Chord8, Chord9, Chord10, Chord11, Chord12, Chord13, Chord14, Chord15, Chord16,
		Controls
	};
	enum { MeterStep, Meters };
	enum { HasKeys = 1 };
	static char const* name () { return "arpeggiator"; }
};

/** Chord Trigger */
struct ChordTriggerPorts {
	enum {
		Mode, RangeLow, RangeHigh, Learn, LearnRemote, Clear, ClearAll, ChordTranspose,
		Controls
	};
	enum { MeterLearning, MeterTriggerKey, Meters };
	enum { HasKeys = 1 };
	static char const* name () { return "chord-trigger"; }
};

/** Modifier */
struct ModifierPorts {
	enum {
		Thru, InputEvent, ReAssignTo, Scale, Add,
		Controls
	};
	enum { Meters };
	enum { HasKeys = 0 };
	static char const* name () { return "modifier"; }
};

/** Modulator */
struct ModulatorPorts {
	enum {
		LfoOn, LfoShape, LfoSymmetry, LfoSync, LfoRate, LfoSpeed, StepsPerLfoCycle, LfoTrigger, LfoTriggerPhase,
		LfoTo, LfoOutputLevel, LfoOutputOffset, EnvOn, EnvDelay, EnvAttack, EnvHold, EnvRelease, EnvSync, EnvTrigger,
		StepsPerEnvPass, EnvToLfoRate, EnvToLfoAmp, EnvTo, EnvOutputLevel, EnvOutputOffset, MidiChannel,
		Controls
	};
	enum { MeterLfoOutput, MeterEnvOutput, Meters };
	enum { HasKeys = 0 };
	static char const* name () { return "modulator"; }
};

/** Note Repeater */
struct NoteRepeaterPorts {
	enum {
		Thru, Sync, Delay, DelayTime, Repeats, Transpose, VelocityRamp, NoteRangeMin, NoteRangeMax,
		Controls
	};
	enum { Meters };
	enum { HasKeys = 1 };
	static char const* name () { return "note-repeater"; }
};

/** Randomizer */
struct RandomizerPorts {
	enum {
		EventType, InputRangeLow, InputRangeHigh, RandomAmount, Weight, OutputOffset, Probability, Seed,
		Controls
	};
	enum { Meters };
	enum { HasKeys = 1 };
	static char const* name () { return "randomizer"; }
};

/** Transposer */
struct TransposerPorts {
	enum {
		Transpose, Root, Scale, ProcessingOrder, RetriggerHeldNotes, C, CSharp, D, DSharp, E, F, FSharp, G, GSharp,
		A, ASharp, B,
		Controls
	};
	enum { Meters };
	enum { HasKeys = 1 };
	static char const* name () { return "transposer"; }
};

/** Velocity Processor */
struct VelocityProcessorPorts {
	enum {
		NoteOn, NoteOff, Mode, NoteRangeMin, NoteRangeMax, Threshold, Ratio, MakeUp, AutoGain, ValueOrRange, Value,
		Minimum, Maximum, Scale, Add,
		Controls
	};
	enum { MeterInput, MeterOutput, Meters };
	enum { HasKeys = 0 };
	static char const* name () { return "velocity-processor"; }
};

} // namespace OpenLogicMidi
