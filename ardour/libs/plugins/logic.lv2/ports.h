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

/** Compressor */
struct CompressorPorts {
	enum {
		Model, Threshold, Ratio, MakeUp, Knee, Attack, Release, AutoRelease, AutoGain, InputGain, OutputGain, Mix,
		Limiter, LimiterThreshold, Distortion, SideChain, SideChainLowCut,
		Controls
	};
	enum { MeterReduction, MeterInput, MeterOutput, Meters };
	enum { HasSide = 1, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "compressor"; }
};

/** Expander */
struct ExpanderPorts {
	enum {
		Threshold, Ratio, Attack, Release, Gain, Knee, AutoGain, OutputClip, Mode, SideChain,
		Controls
	};
	enum { MeterExpansion, Meters };
	enum { HasSide = 1, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "expander"; }
};

/** Limiter */
struct LimiterPorts {
	enum {
		Gain, Release, OutputLevel, Lookahead, TruePeakDetection,
		Controls
	};
	enum { MeterReduction, MeterOutput, Meters };
	enum { HasSide = 0, HasLatency = 1, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "limiter"; }
};

/** Adaptive Limiter */
struct AdaptiveLimiterPorts {
	enum {
		Gain, OutCeiling, Lookahead, RemoveDCOffset, TruePeakDetection,
		Controls
	};
	enum { MeterInput, MeterReduction, MeterOutput, Meters };
	enum { HasSide = 0, HasLatency = 1, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "adaptive-limiter"; }
};

/** Noise Gate */
struct NoiseGatePorts {
	enum {
		Mode, Threshold, Reduction, Attack, Hold, Release, Hysteresis, Lookahead, Characteristics, HighCutoff,
		LowCutoff, Monitor, SideChain,
		Controls
	};
	enum { MeterOpen, MeterReductionNow, Meters };
	enum { HasSide = 1, HasLatency = 1, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "noise-gate"; }
};

/** Enveloper */
struct EnveloperPorts {
	enum {
		Threshold, AttackGain, AttackTime, ReleaseGain, ReleaseTime, OutLevel, Lookahead,
		Controls
	};
	enum { MeterGainNow, Meters };
	enum { HasSide = 0, HasLatency = 1, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "enveloper"; }
};

/** DeEsser 2 */
struct Deesser2Ports {
	enum {
		Threshold, MaxReduction, Frequency, Mode, Range, Filter, FilterSolo,
		Controls
	};
	enum { MeterDetection, MeterReduction, Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "deesser-2"; }
};

/** Multipressor */
struct MultipressorPorts {
	enum {
		Crossover1, Crossover2, Crossover3, GainMakeUp1, ComprThreshold1, ComprRatio1, PeakRMS1, Attack1, Release1,
		ExpndThreshold1, ExpndRatio1, ExpndReduction1, Bypass1, Solo1, GainMakeUp2, ComprThreshold2, ComprRatio2,
		PeakRMS2, Attack2, Release2, ExpndThreshold2, ExpndRatio2, ExpndReduction2, Bypass2, Solo2, GainMakeUp3,
		ComprThreshold3, ComprRatio3, PeakRMS3, Attack3, Release3, ExpndThreshold3, ExpndRatio3, ExpndReduction3,
		Bypass3, Solo3, GainMakeUp4, ComprThreshold4, ComprRatio4, PeakRMS4, Attack4, Release4, ExpndThreshold4,
		ExpndRatio4, ExpndReduction4, Bypass4, Solo4, Autogain, Lookahead, Out,
		Controls
	};
	enum { MeterReduction1, MeterReduction2, MeterReduction3, MeterReduction4, Meters };
	enum { HasSide = 0, HasLatency = 1, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "multipressor"; }
};

/** Single Band EQ */
struct SingleBandEqPorts {
	enum {
		Mode, Frequency, Gain, Slope, Q,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "single-band-eq"; }
};

/** Vintage Console EQ */
struct VintageConsoleEqPorts {
	enum {
		In, LowCut, LowGain, LowFreq, MidGain, MidFreq, HighGain, Drive, OutputModel, Volume,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "vintage-console-eq"; }
};

/** Vintage Graphic EQ */
struct VintageGraphicEqPorts {
	enum {
		In, F31Hz, F63Hz, F125Hz, F250Hz, F500Hz, F1KHz, F2KHz, F4KHz, F8KHz, F16KHz, Tune, Drive, OutputModel,
		Volume,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "vintage-graphic-eq"; }
};

/** Vintage Tube EQ */
struct VintageTubeEqPorts {
	enum {
		InUpper, LowBoost, LowAtten, LowFreq, HighBoost, HighBandwidth, HighFreq, HighAtten, HighAttenSel, InLower,
		LowPeakFreq, LowPeak, DipFreq, Dip, HighPeakFreq, HighPeak, Drive, OutputModel, Volume,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "vintage-tube-eq"; }
};

/** Echo */
struct EchoPorts {
	enum {
		Note, Feedback, Color, Dry, Wet,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "echo"; }
};

/** Sample Delay */
struct SampleDelayPorts {
	enum {
		DelayLeft, DelayRight, LinkLR, Unit,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "sample-delay"; }
};

/** Stereo Delay */
struct StereoDelayPorts {
	enum {
		LeftInput, LeftDelayTime, LeftNote, LeftDeviation, LeftLowCut, LeftHighCut, LeftFeedback, LeftFeedbackPhase,
		LeftCrossfeed, LeftCrossfeedPhase, RightInput, RightDelayTime, RightNote, RightDeviation, RightLowCut,
		RightHighCut, RightFeedback, RightFeedbackPhase, RightCrossfeed, RightCrossfeedPhase, TempoSync, LeftMix,
		RightMix,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "stereo-delay"; }
};

/** Tape Delay */
struct TapeDelayPorts {
	enum {
		TempoSync, DelayTime, Note, Deviation, Smoothing, ClipThreshold, Spread, TapeHeadMode, LowCut, HighCut,
		LFORate, LFOIntensity, FlutterRate, FlutterIntensity, Feedback, Freeze, Dry, Wet,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "tape-delay"; }
};

/** Delay Designer */
struct DelayDesignerPorts {
	enum {
		Sync, Grid, Feedback, FeedbackTap, Dry, Wet, TapA, TimeA, LevelA, PanA, HighPassA, LowPassA, TransposeA,
		TapB, TimeB, LevelB, PanB, HighPassB, LowPassB, TransposeB, TapC, TimeC, LevelC, PanC, HighPassC, LowPassC,
		TransposeC, TapD, TimeD, LevelD, PanD, HighPassD, LowPassD, TransposeD, TapE, TimeE, LevelE, PanE, HighPassE,
		LowPassE, TransposeE, TapF, TimeF, LevelF, PanF, HighPassF, LowPassF, TransposeF, TapG, TimeG, LevelG, PanG,
		HighPassG, LowPassG, TransposeG, TapH, TimeH, LevelH, PanH, HighPassH, LowPassH, TransposeH,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "delay-designer"; }
};

/** Bitcrusher */
struct BitcrusherPorts {
	enum {
		Mode, Drive, Resolution, Downsampling, ClipLevel, Mix,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "bitcrusher"; }
};

/** ChromaGlow */
struct ChromaglowPorts {
	enum {
		Model, Style, Drive, BypassBelow, BypassFrequency, LevelIn, LevelOut, LowCut, LowCutFrequency,
		LowCutResonance, LowCutPosition, HighCut, HighCutFrequency, HighCutResonance, HighCutPosition, Mix,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "chromaglow"; }
};

/** Clip Distortion */
struct ClipDistortionPorts {
	enum {
		InputGain, Drive, Tone, ClipFilter, Symmetry, Mix, LPFilter, HighShelving, HighShelvingGain, OutputGain,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "clip-distortion"; }
};

/** Distortion */
struct DistortionPorts {
	enum {
		Drive, Output, Tone, LevelCompensation,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "distortion"; }
};

/** Distortion II */
struct DistortionIiPorts {
	enum {
		PreGain, Drive, Tone, Type,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "distortion-ii"; }
};

/** Overdrive */
struct OverdrivePorts {
	enum {
		Drive, Output, Tone, LevelCompensation,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "overdrive"; }
};

/** Phase Distortion */
struct PhaseDistortionPorts {
	enum {
		Monitor, Cutoff, Resonance, Intensity, PhaseReverse, Delay, Mix,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "phase-distortion"; }
};

/** Exciter */
struct ExciterPorts {
	enum {
		Frequency, DrySignal, Harmonics, Color,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "exciter"; }
};

/** SubBass */
struct SubbassPorts {
	enum {
		HighRatio, HighCenter, HighBandwidth, LowRatio, LowCenter, LowBandwidth, FreqMix, Dry, Wet,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "subbass"; }
};

/** AutoFilter */
struct AutofilterPorts {
	enum {
		Filter, Cutoff, Resonance, Fatness, Spread, FilterEnvelope, FilterLFO, Type, Distortion, PreFilter,
		PostFilter, Threshold, Dynamic, Attack, Decay, Sustain, Release, LFOSync, LFORate, LFONote, StereoPhase,
		Retrigger, Waveform, PulseWidth, DrySignal, MainOut, SideChain,
		Controls
	};
	enum { MeterEnvelope, Meters };
	enum { HasSide = 1, HasLatency = 0, HasTempo = 1, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "autofilter"; }
};

/** Fuzz-Wah */
struct FuzzWahPorts {
	enum {
		Wah, WahType, WahLevel, AutoGain, RelativeQ, PedalPosition, Depth, Attack, Release, Comp, CompRatio, Fuzz,
		FuzzGain, FuzzTone, Order, SideChain,
		Controls
	};
	enum { Meters };
	enum { HasSide = 1, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "fuzz-wah"; }
};

/** EVOC 20 Filterbank */
struct Evoc20FilterbankPorts {
	enum {
		Lowest, Highest, Bands, CurveA, CurveB, FadeAB, Slope, Resonance, FormantShift, BoostA, BoostB,
		LFOShiftIntensity, LFOShiftNote, LFOFadeIntensity, LFOFadeNote, Overdrive, StereoWidth, Level,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "evoc-20-filterbank"; }
};

/** EVOC 20 TrackOscillator */
struct Evoc20TrackoscillatorPorts {
	enum {
		SynthesisIn, Pitch, TrackPitch, PitchQuantize, Glide, FMRatio, FMInt, Tune, Attack, Release, Freeze, Lowest,
		Highest, Bands, FormantStretch, FormantShift, Resonance, UVLevel, UVSensitivity, Signal, StereoWidth, Level,
		Controls
	};
	enum { MeterPitchNow, Meters };
	enum { HasSide = 1, HasLatency = 0, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "evoc-20-trackoscillator"; }
};

/** Direction Mixer */
struct DirectionMixerPorts {
	enum {
		Input, Split, Crossover, Direction, Spread, LowDirection, LowSpread,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "direction-mixer"; }
};

/** Stereo Spread */
struct StereoSpreadPorts {
	enum {
		LowerInt, UpperInt, LowerFreq, UpperFreq, Order,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "stereo-spread"; }
};

/** Chorus */
struct ChorusPorts {
	enum {
		Rate, Intensity, DMode, Mix,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "chorus"; }
};

/** Ensemble */
struct EnsemblePorts {
	enum {
		LFO1, LFO1Rate, LFO1Intensity, LFO2, LFO2Rate, LFO2Intensity, Random, RandomRate, RandomIntensity, Voices,
		Phase, StereoSpread, VolumeCompensation, OutputMix,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "ensemble"; }
};

/** Flanger */
struct FlangerPorts {
	enum {
		Sync, Rate, Note, Intensity, Feedback, Mix,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "flanger"; }
};

/** Microphaser */
struct MicrophaserPorts {
	enum {
		Sync, Rate, Note, Intensity, Feedback,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "microphaser"; }
};

/** Modulation Delay */
struct ModulationDelayPorts {
	enum {
		ModIntensity, Time, Feedback, DeWarble, ConstantMod, LowCut, HighCut, Rate1Left, Rate1Right, Rate2Left,
		Rate2Right, LFOMix, LinkLR, Phase, VolumeMod, OutputMix,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "modulation-delay"; }
};

/** Phaser */
struct PhaserPorts {
	enum {
		Stages, Ceiling, Floor, SweepMode, Sync, Rate1, Rate2, Note, LFOMix, Phase, Feedback, Warmth, FeedbackFilter,
		LowCut, HighCut, Mix,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "phaser"; }
};

/** Ringshifter */
struct RingshifterPorts {
	enum {
		Mode, Frequency, EnvFollow, LFODepth, DelayTime, DelayLevel, Feedback, StereoWidth, DryWet, FollowerAttack,
		FollowerDecay, LFOSync, LFORate, LFONote, LFOSymmetry, LFOSmooth,
		Controls
	};
	enum { Meters };
	enum { HasSide = 1, HasLatency = 0, HasTempo = 1, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "ringshifter"; }
};

/** Rotor Cabinet */
struct RotorCabinetPorts {
	enum {
		Rotation, Type, Deflector, MicPosition, HornWidth, DrumWidth, Balance, Acceleration, MaxRate, Mix,
		Controls
	};
	enum { MeterHornSpeed, MeterDrumSpeed, Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "rotor-cabinet"; }
};

/** Scanner Vibrato */
struct ScannerVibratoPorts {
	enum {
		Type, Depth, StereoPhase, RateLeft, RateRight,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "scanner-vibrato"; }
};

/** Spreader */
struct SpreaderPorts {
	enum {
		Rate, Intensity, ChannelDelay, Mix,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "spreader"; }
};

/** Tremolo */
struct TremoloPorts {
	enum {
		Sync, Rate, Note, Depth, Smoothing, Offset, Symmetry, Phase,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 1, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "tremolo"; }
};

/** Pitch Shifter */
struct PitchShifterPorts {
	enum {
		SemiTones, Cents, Mix, StereoLink, Timing, Delay, Crossfade,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "pitch-shifter"; }
};

/** Vocal Transformer */
struct VocalTransformerPorts {
	enum {
		Pitch, Formant, Robotize, PitchBase, Mix,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 1, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "vocal-transformer"; }
};

/** Pitch Correction */
struct PitchCorrectionPorts {
	enum {
		RootNote, Scale, PitchRange, Response, Tolerance, Reference, Detune,
		Controls
	};
	enum { MeterPitchInput, MeterCorrection, Meters };
	enum { HasSide = 0, HasLatency = 1, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "pitch-correction"; }
};

/** SilverVerb */
struct SilververbPorts {
	enum {
		Predelay, Reflectivity, Size, DensityTime, LowCut, HighCut, Modulation, Rate, Phase, Intensity, Dry, Wet,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "silververb"; }
};

/** ChromaVerb */
struct ChromaverbPorts {
	enum {
		RoomType, Attack, Size, Density, Predelay, Decay, Freeze, Distance, DampingLowFrequency, DampingLow,
		DampingHighFrequency, DampingHigh, Dry, Wet,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "chromaverb"; }
};

/** EnVerb */
struct EnverbPorts {
	enum {
		DrySignalDelay, Predelay, Attack, Decay, Sustain, Hold, Release, Density, Spread, HighCut, Crossover,
		LowFreqLevel, Dry, Wet,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 1, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "enverb"; }
};

/** Space Designer */
struct SpaceDesignerPorts {
	enum {
		Predelay, Length, InitLevel, Attack, Decay, EndLevel, Envelope, DensityStart, DensityEnd, Filter,
		FilterStart, FilterEnd, XOver, LoSpread, HiSpread, Reverse, Dry, Wet,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 1, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "space-designer"; }
};

/** Linear Phase EQ */
struct LinearPhaseEqPorts {
	enum {
		LowCut, FrequencyLC, QLC, OrderLC, FilterL, FrequencyL, GainL, Filter1, Frequency1, Gain1, Bandwidth1,
		Filter2, Frequency2, Gain2, Bandwidth2, Filter3, Frequency3, Gain3, Bandwidth3, Filter4, Frequency4, Gain4,
		Bandwidth4, FilterH, FrequencyH, GainH, HighCut, FrequencyHC, QHC, OrderHC, MasterGain,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 1, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "linear-phase-eq"; }
};

/** Spectral Gate */
struct SpectralGatePorts {
	enum {
		Threshold, Speed, CFModulation, BWModulation, CenterFreq, Bandwidth, LowLevel, SuperEnergy, SubEnergy,
		HighLevel, Gain,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 1, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "spectral-gate"; }
};

/** Amp Designer */
struct AmpDesignerPorts {
	enum {
		Amp, Cabinet, Mic, MicDistance, Gain, Bass, Mids, Treble, EQVoice, Presence, Master, Reverb, ReverbType,
		ReverbLevel, Effects, Effect, EffectDepth, EffectSpeed, Output,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "amp-designer"; }
};

/** Bass Amp Designer */
struct BassAmpDesignerPorts {
	enum {
		Model, Cabinet, Channel, Bright, Gain, Bass, Mid, MidFreq, Treble, GraphicEQ, F40Hz, F100Hz, F250Hz, F625Hz,
		F1560Hz, F3900Hz, F6600Hz, Compressor, Comp, CompGain, AmpDirect, Master, Output,
		Controls
	};
	enum { MeterReduction, Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "bass-amp-designer"; }
};

/** Gain */
struct GainPorts {
	enum {
		Gain, PhaseInvertL, PhaseInvertR, Balance, SwapLR, Mono,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "gain"; }
};

/** Test Oscillator */
struct TestOscillatorPorts {
	enum {
		Waveform, Frequency, Decorrelated, AntiAliased, SweepEnd, SweepTime, Level, Dim,
		Controls
	};
	enum { Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 1, HasPosition = 0 };
	static char const* name () { return "test-oscillator"; }
};

/** Correlation Meter */
struct CorrelationMeterPorts {
	enum {
		Controls
	};
	enum { MeterCorrelation, MeterBalance, Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "correlation-meter"; }
};

/** Level Meter */
struct LevelMeterPorts {
	enum {
		Level,
		Controls
	};
	enum { MeterLeft, MeterRight, MeterHighest, Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "level-meter"; }
};

/** Loudness Meter */
struct LoudnessMeterPorts {
	enum {
		Start, Reset,
		Controls
	};
	enum { MeterMomentary, MeterShortTerm, MeterIntegrated, MeterLURange, Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "loudness-meter"; }
};

/** Tuner */
struct TunerPorts {
	enum {
		Reference, Tuning, Mute,
		Controls
	};
	enum { MeterNoteNumber, MeterCents, MeterFrequencyNow, Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "tuner"; }
};

/** BPM Counter */
struct BpmCounterPorts {
	enum {
		Reset,
		Controls
	};
	enum { MeterBPM, Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "bpm-counter"; }
};

/** Match EQ */
struct MatchEqPorts {
	enum {
		CurrentLearn, ReferenceLearn, ReferenceSource, Match, ApplyAmount, ChannelLink, Smoothing, Phase,
		FadeExtremes, FadeLFBottom, FadeLFTop, FadeHFBottom, FadeHFTop,
		Controls
	};
	enum { MeterCurrentMaterial, MeterReferenceMaterial, Meters };
	enum { HasSide = 1, HasLatency = 1, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "match-eq"; }
};

/** MultiMeter */
struct MultimeterPorts {
	enum {
		Detection, Mode, ReturnRate, Reset,
		Controls
	};
	enum { MeterF31Hz, MeterF63Hz, MeterF125Hz, MeterF250Hz, MeterF500Hz, MeterF1KHz, MeterF2KHz, MeterF4KHz, MeterF8KHz, MeterF16KHz, MeterLeft, MeterRight, MeterLUS, MeterLUI, MeterCorrelation, MeterBalance, Meters };
	enum { HasSide = 0, HasLatency = 0, HasTempo = 0, IsWide = 0, HasPosition = 0 };
	static char const* name () { return "multimeter"; }
};

} // namespace OpenLogic
