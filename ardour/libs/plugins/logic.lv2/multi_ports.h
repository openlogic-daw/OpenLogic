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

/** Beat Breaker */
struct BeatBreakerPorts {
	enum {
		Pattern, Length, DeClick, Mix, NumberOfSlices, OutputBeat1, InputBeat1, Speed1, Repeats1, Volume1,
		VolumeSlope1, OutputBeat2, InputBeat2, Speed2, Repeats2, Volume2, VolumeSlope2, OutputBeat3, InputBeat3,
		Speed3, Repeats3, Volume3, VolumeSlope3, OutputBeat4, InputBeat4, Speed4, Repeats4, Volume4, VolumeSlope4,
		OutputBeat5, InputBeat5, Speed5, Repeats5, Volume5, VolumeSlope5, OutputBeat6, InputBeat6, Speed6, Repeats6,
		Volume6, VolumeSlope6, OutputBeat7, InputBeat7, Speed7, Repeats7, Volume7, VolumeSlope7, OutputBeat8,
		InputBeat8, Speed8, Repeats8, Volume8, VolumeSlope8,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 1, HasPosition = 1 };
	static char const* name () { return "beat-breaker"; }
};

/** Remix FX */
struct RemixFxPorts {
	enum {
		Filter, FilterMode, FilterCutoff, FilterResonance, FilterDrive, Wobble, WobbleRate, WobbleDepth, Orbit,
		OrbitMode, OrbitRate, OrbitDepth, Repeater, RepeaterRate, RepeaterMix, Reverb, ReverbTone, ReverbTime,
		ReverbMix, Delay, DelayRate, DelayFeedback, Gater, GaterRate, GaterNoise, Downsampler, DownsamplerMode,
		DownsamplerFrequency, Reverse, ReverseRate, Scratch, ScratchRate, TapeStop, TapeStopSpeed,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 1, HasPosition = 1 };
	static char const* name () { return "remix-fx"; }
};

/** Phat FX */
struct PhatFxPorts {
	enum {
		Bandpass, BandpassLowCutoff, BandpassHighCutoff, BandpassLowResonance, BandpassHighResonance,
		BandpassRejectMix, BandpassType, Distortion, DistortionType1, DistortionDrive1, DistortionType2,
		DistortionDrive2, DistortionType3, DistortionDrive3, Filter, FilterType, FilterCutoff, FilterResonance,
		FilterDrive, FilterMix, ModFX, ModFXMode, ModFXMix, ModFXRate, BassEnhancer, BassEnhancerMode,
		BassEnhancerAmount, BassEnhancerTune, Compressor, CompressorMode, CompressorAmount, CompressorRelease,
		MasterInputGain, MasterMix, MasterOutput, MasterLimiter, XYPadXOn, XYPadX, XYPadXTarget1, XYPadXDepth1,
		XYPadXTarget2, XYPadXDepth2, XYPadYOn, XYPadY, XYPadYTarget1, XYPadYDepth1, XYPadYTarget2, XYPadYDepth2,
		Envelope, EnvelopeTarget, EnvelopeAttack, EnvelopeRelease, EnvelopeDepth, SideChain, LFO1, LFO1Target,
		LFO1Shape, LFO1Sync, LFO1Note, LFO1Rate, LFO1Depth, LFO2, LFO2Target, LFO2Shape, LFO2Sync, LFO2Note,
		LFO2Rate, LFO2Depth,
		Controls
	};
	enum { MeterReduction, MeterOutput, Meters };
	enum { HasSide = 1, HasLatency = 0, HasTempo = 1, IsWide = 0, HasPosition = 1 };
	static char const* name () { return "phat-fx"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ 0, 1, 0, 1 }, { 20, 20000, 1, 20 }, { 20, 20000, 1, 20000 }, { 0, 100, 0, 35 }, { 0, 100, 0, 35 },
			{ 0, 100, 0, 0 }, { 0, 5, 0, 0 }, { 0, 1, 0, 1 }, { 0, 10, 0, 8 }, { 0, 100, 0, 0 }, { 0, 10, 0, 0 },
			{ 0, 100, 0, 15 }, { 0, 10, 0, 4 }, { 0, 100, 0, 5 }, { 0, 1, 0, 0 }, { 0, 28, 0, 2 },
			{ 20, 20000, 1, 632.5 }, { 0, 100, 0, 0 }, { 0, 100, 0, 0 }, { 0, 100, 0, 100 }, { 0, 1, 0, 0 },
			{ 0, 3, 0, 1 }, { 0, 100, 0, 50 }, { 0.02, 4, 0, 0.4 }, { 0, 1, 0, 1 }, { 0, 2, 0, 0 },
			{ 0, 100, 0, 50 }, { 40, 200, 1, 90 }, { 0, 1, 0, 1 }, { 0, 8, 0, 6 }, { -12, 0, 0, -6 },
			{ 20, 1000, 1, 150 }, { -30, 30, 0, 0 }, { 0, 100, 0, 100 }, { -50, 10, 0, -7.4 }, { 0, 2, 0, 2 },
			{ 0, 1, 0, 1 }, { 0, 100, 0, 0 }, { 0, 21, 0, 1 }, { -100, 100, 0, 75 }, { 0, 21, 0, 0 },
			{ -100, 100, 0, 0 }, { 0, 1, 0, 1 }, { 0, 100, 0, 0 }, { 0, 21, 0, 2 }, { -100, 100, 0, -75 },
			{ 0, 21, 0, 0 }, { -100, 100, 0, 0 }, { 0, 1, 0, 0 }, { 0, 21, 0, 9 }, { 0.001, 2, 0, 0.25 },
			{ 0.001, 2, 0, 0.5 }, { -400, 400, 0, 200 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 21, 0, 9 },
			{ 0, 5, 0, 0 }, { 0, 1, 0, 1 }, { 0, 17, 0, 8 }, { 0.05, 20, 1, 2 }, { -100, 100, 0, 100 },
			{ 0, 1, 0, 0 }, { 0, 21, 0, 10 }, { 0, 5, 0, 0 }, { 0, 1, 0, 1 }, { 0, 17, 0, 8 }, { 0.05, 20, 1, 2 },
			{ -100, 100, 0, 100 }
		};
		return all[control][what];
	}
};

/** Step FX */
struct StepFxPorts {
	enum {
		Pan, Filter, FilterType, FilterCutoff, FilterResonance, FilterMix, Distortion, DistortionExciter,
		DistortionDirt, ModFX, ModFXDelay, ModFXRate, ModFXDepth, ModFXFeedback, ModFXMix, Delay, DelayMode,
		DelaySync, DelayLNote, DelayLTime, DelayRNote, DelayRTime, DelayFeedback, DelayCutoff, DelayMix, Reverb,
		ReverbMode, ReverbTime, ReverbMix, MasterInputGain, MasterMix, MasterOutput, XYPadXOn, XYPadX, XYPadXTarget1,
		XYPadXDepth1, XYPadXTarget2, XYPadXDepth2, XYPadYOn, XYPadY, XYPadYTarget1, XYPadYDepth1, XYPadYTarget2,
		XYPadYDepth2, StepMod1, StepMod1Target, StepMod1Depth, StepMod1Rate, StepMod1Swing, StepMod1Attack,
		StepMod1Hold, StepMod1Release, StepMod1NumSteps, StepMod1Value1, StepMod1Value2, StepMod1Value3,
		StepMod1Value4, StepMod1Value5, StepMod1Value6, StepMod1Value7, StepMod1Value8, StepMod1Value9,
		StepMod1Value10, StepMod1Value11, StepMod1Value12, StepMod1Value13, StepMod1Value14, StepMod1Value15,
		StepMod1Value16, StepMod1Tie1, StepMod1Tie2, StepMod1Tie3, StepMod1Tie4, StepMod1Tie5, StepMod1Tie6,
		StepMod1Tie7, StepMod1Tie8, StepMod1Tie9, StepMod1Tie10, StepMod1Tie11, StepMod1Tie12, StepMod1Tie13,
		StepMod1Tie14, StepMod1Tie15, StepMod1Tie16, StepMod2, StepMod2Target, StepMod2Depth, StepMod2Rate,
		StepMod2Swing, StepMod2Attack, StepMod2Hold, StepMod2Release, StepMod2NumSteps, StepMod2Value1,
		StepMod2Value2, StepMod2Value3, StepMod2Value4, StepMod2Value5, StepMod2Value6, StepMod2Value7,
		StepMod2Value8, StepMod2Value9, StepMod2Value10, StepMod2Value11, StepMod2Value12, StepMod2Value13,
		StepMod2Value14, StepMod2Value15, StepMod2Value16, StepMod2Tie1, StepMod2Tie2, StepMod2Tie3, StepMod2Tie4,
		StepMod2Tie5, StepMod2Tie6, StepMod2Tie7, StepMod2Tie8, StepMod2Tie9, StepMod2Tie10, StepMod2Tie11,
		StepMod2Tie12, StepMod2Tie13, StepMod2Tie14, StepMod2Tie15, StepMod2Tie16, StepMod3, StepMod3Target,
		StepMod3Depth, StepMod3Rate, StepMod3Swing, StepMod3Attack, StepMod3Hold, StepMod3Release, StepMod3NumSteps,
		StepMod3Value1, StepMod3Value2, StepMod3Value3, StepMod3Value4, StepMod3Value5, StepMod3Value6,
		StepMod3Value7, StepMod3Value8, StepMod3Value9, StepMod3Value10, StepMod3Value11, StepMod3Value12,
		StepMod3Value13, StepMod3Value14, StepMod3Value15, StepMod3Value16, StepMod3Tie1, StepMod3Tie2, StepMod3Tie3,
		StepMod3Tie4, StepMod3Tie5, StepMod3Tie6, StepMod3Tie7, StepMod3Tie8, StepMod3Tie9, StepMod3Tie10,
		StepMod3Tie11, StepMod3Tie12, StepMod3Tie13, StepMod3Tie14, StepMod3Tie15, StepMod3Tie16,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 1, HasPosition = 1 };
	static char const* name () { return "step-fx"; }
	/** the lowest and the highest value of a control, if it goes by octaves, and
	 * its first value */
	static double limit_of (int control, int what)
	{
		static const double all[][4] = {
			{ -100, 100, 0, 0 }, { 0, 1, 0, 1 }, { 0, 28, 0, 6 }, { 20, 20000, 1, 20 }, { 0, 100, 0, 30 },
			{ 0, 100, 0, 100 }, { 0, 1, 0, 0 }, { 0, 100, 0, 0 }, { 0, 100, 0, 0 }, { 0, 1, 0, 0 },
			{ 0.5, 30, 0, 15.1 }, { 0.02, 4, 0, 0.4 }, { 0, 100, 0, 50 }, { 0, 100, 0, 0 }, { 0, 100, 0, 50 },
			{ 0, 1, 0, 0 }, { 0, 3, 0, 0 }, { 0, 1, 0, 1 }, { 0, 17, 0, 8 }, { 1, 2000, 1, 500 },
			{ 0, 17, 0, 10 }, { 1, 2000, 1, 375 }, { 0, 100, 0, 0 }, { 20, 20000, 1, 6223 }, { 0, 100, 0, 50 },
			{ 0, 1, 0, 1 }, { 0, 3, 0, 2 }, { 200, 5000, 0, 1250 }, { 0, 100, 0, 25 }, { -30, 30, 0, 0 },
			{ 0, 100, 0, 100 }, { -50, 10, 0, 5 }, { 0, 1, 0, 1 }, { 0, 100, 0, 0 }, { 0, 23, 0, 21 },
			{ -100, 100, 0, -40 }, { 0, 23, 0, 0 }, { -100, 100, 0, 0 }, { 0, 1, 0, 1 }, { 0, 100, 0, 0 },
			{ 0, 23, 0, 4 }, { -100, 100, 0, 25 }, { 0, 23, 0, 0 }, { -100, 100, 0, 0 }, { 0, 1, 0, 1 },
			{ 0, 23, 0, 3 }, { -100, 100, 0, 100 }, { 0, 17, 0, 14 }, { 50, 100, 0, 50 }, { 0, 100, 0, 2 },
			{ 0, 100, 0, 20 }, { 0, 100, 0, 75 }, { 1, 16, 0, 16 }, { 0, 100, 0, 100 }, { 0, 100, 0, 67.7 },
			{ 0, 100, 0, 44.9 }, { 0, 100, 0, 100 }, { 0, 100, 0, 65.3 }, { 0, 100, 0, 44.2 }, { 0, 100, 0, 100 },
			{ 0, 100, 0, 47.1 }, { 0, 100, 0, 100 }, { 0, 100, 0, 62.4 }, { 0, 100, 0, 46.2 }, { 0, 100, 0, 100 },
			{ 0, 100, 0, 62.7 }, { 0, 100, 0, 41 }, { 0, 100, 0, 100 }, { 0, 100, 0, 45.7 }, { 0, 1, 0, 0 },
			{ 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 1 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 },
			{ 0, 1, 0, 0 }, { 0, 1, 0, 1 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 },
			{ 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 23, 0, 1 },
			{ -100, 100, 0, 100 }, { 0, 17, 0, 14 }, { 50, 100, 0, 50 }, { 0, 100, 0, 50 }, { 0, 100, 0, 0 },
			{ 0, 100, 0, 50 }, { 1, 16, 0, 16 }, { 0, 100, 0, 100 }, { 0, 100, 0, 100 }, { 0, 100, 0, 100 },
			{ 0, 100, 0, 100 }, { 0, 100, 0, 100 }, { 0, 100, 0, 100 }, { 0, 100, 0, 100 }, { 0, 100, 0, 100 },
			{ 0, 100, 0, 100 }, { 0, 100, 0, 100 }, { 0, 100, 0, 100 }, { 0, 100, 0, 100 }, { 0, 100, 0, 100 },
			{ 0, 100, 0, 100 }, { 0, 100, 0, 100 }, { 0, 100, 0, 100 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 },
			{ 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 },
			{ 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 },
			{ 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 23, 0, 2 }, { -100, 100, 0, 100 },
			{ 0, 17, 0, 14 }, { 50, 100, 0, 50 }, { 0, 100, 0, 50 }, { 0, 100, 0, 0 }, { 0, 100, 0, 50 },
			{ 1, 16, 0, 16 }, { 0, 100, 0, 50 }, { 0, 100, 0, 69.1 }, { 0, 100, 0, 85.4 }, { 0, 100, 0, 96.2 },
			{ 0, 100, 0, 100 }, { 0, 100, 0, 96.2 }, { 0, 100, 0, 85.4 }, { 0, 100, 0, 69.1 }, { 0, 100, 0, 50 },
			{ 0, 100, 0, 30.9 }, { 0, 100, 0, 14.6 }, { 0, 100, 0, 3.8 }, { 0, 100, 0, 0 }, { 0, 100, 0, 3.8 },
			{ 0, 100, 0, 14.6 }, { 0, 100, 0, 30.9 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 },
			{ 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 },
			{ 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 }, { 0, 1, 0, 0 },
			{ 0, 1, 0, 0 }
		};
		return all[control][what];
	}
};

} // namespace OpenLogic
