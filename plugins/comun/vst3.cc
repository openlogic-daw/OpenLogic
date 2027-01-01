/*
 * OpenLogic - the interfaces of VST3 for our instruments
 *
 * One object is the component and its controller. It uses only the interfaces
 * of Steinberg that are in ardour/libs/vst3, under their GPL 3 licence.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#define INIT_CLASS_IID
#include "vst3.h"
#undef INIT_CLASS_IID

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdio>
#include <cstring>

#include "view.h"

using namespace Steinberg;

namespace OL {

/* ---- controls ---- */

double
Param::value (double u) const
{
	u = std::max (0., std::min (1., u));
	if (steps > 0) {
		return lo + std::min<double> (steps, floor (u * (steps + 1)));
	}
	return lo + (hi - lo) * pow (u, curve);
}

double
Param::unit01 (double v) const
{
	v = std::max (lo, std::min (hi, v));
	return steps > 0 ? (v - lo) / steps : pow ((v - lo) / (hi - lo), 1 / curve);
}

std::string
Param::text (double v) const
{
	if (show) {
		return show (v);
	}
	if (names) {
		std::string const s = names;
		size_t            a = 0;
		for (int i = (int) rint (v - lo); i > 0 && a != std::string::npos; --i) {
			a = s.find ('|', a);
			a += a != std::string::npos;
		}
		if (a != std::string::npos) {
			return s.substr (a, s.find ('|', a) - a);
		}
	}
	char b[64];
	if (!strcmp (unit, "ms") && v >= 1000) {
		snprintf (b, sizeof (b), "%.2f s", v / 1000);
	} else {
		snprintf (b, sizeof (b), "%.*f%s%s", decimals, v, *unit ? " " : "", unit);
	}
	return b;
}

namespace {

/* what comes from the wheels of the keyboard, as controls that are not seen */
enum { BendId = 1000, WheelId, TouchId, PedalId };
/* the switch of the whole plug-in, always the last of its controls */
enum { BypassId = 2000 };

void
to16 (Vst::TChar* to, std::string const& s, int most = 128)
{
	const int n = MultiByteToWideChar (CP_UTF8, 0, s.c_str (), -1, (wchar_t*) to, most);
	if (!n) {
		to[0] = 0;
	}
}

void
to8 (char* to, char const* s, size_t most)
{
	strncpy (to, s, most - 1);
	to[most - 1] = 0;
}

class Instrument : public Vst::IComponent, public Vst::IAudioProcessor, public Vst::IEditController, public Vst::IMidiMapping, public Values
{
public:
	Instrument ()
		: _refs (1)
		, _handler (0)
		, _rate (48000)
	{
		_u.reset (new std::atomic<double>[about ().n_params]);
		_v.resize (about ().n_params);
		for (auto& l : _lights) {
			l = 0;
		}
		for (int i = 0; i < about ().n_params; ++i) {
			_u[i] = about ().params[i].unit01 (about ().params[i].def);
			_v[i] = about ().params[i].def;
		}
	}
	virtual ~Instrument ()
	{
		if (_handler) {
			_handler->release ();
		}
	}

	/* ---- FUnknown ---- */

	tresult PLUGIN_API queryInterface (const TUID id, void** obj)
	{
		if (FUnknownPrivate::iidEqual (id, FUnknown::iid) || FUnknownPrivate::iidEqual (id, IPluginBase::iid) || FUnknownPrivate::iidEqual (id, Vst::IComponent::iid)) {
			*obj = static_cast<Vst::IComponent*> (this);
		} else if (FUnknownPrivate::iidEqual (id, Vst::IAudioProcessor::iid)) {
			*obj = static_cast<Vst::IAudioProcessor*> (this);
		} else if (FUnknownPrivate::iidEqual (id, Vst::IEditController::iid)) {
			*obj = static_cast<Vst::IEditController*> (this);
		} else if (FUnknownPrivate::iidEqual (id, Vst::IMidiMapping::iid)) {
			*obj = static_cast<Vst::IMidiMapping*> (this);
		} else {
			*obj = 0;
			return kNoInterface;
		}
		addRef ();
		return kResultOk;
	}
	uint32 PLUGIN_API addRef () { return ++_refs; }
	uint32 PLUGIN_API release ()
	{
		const uint32 n = --_refs;
		if (!n) {
			delete this;
		}
		return n;
	}

	/* ---- of both ---- */

	tresult PLUGIN_API initialize (FUnknown*) { return kResultOk; }
	tresult PLUGIN_API terminate ()
	{
		setComponentHandler (0);
		return kResultOk;
	}
	/** The number of each control and where it is, 0..1 */
	tresult PLUGIN_API getState (IBStream* s)
	{
		if (!s) {
			return kInvalidArgument;
		}
		const int32 head[] = { magic, 1, about ().n_params };
		tresult     r      = s->write (const_cast<int32*> (head), sizeof (head), 0);
		for (int i = 0; i < about ().n_params && r == kResultOk; ++i) {
			double u = _u[i];
			r        = s->write (&u, sizeof (u), 0);
		}
		/* after them, where those made before did not look */
		int32 off = _off;
		return r == kResultOk ? s->write (&off, sizeof (off), 0) : r;
	}
	tresult PLUGIN_API setState (IBStream* s)
	{
		int32 head[3] = { 0, 0, 0 }, got = 0;
		if (!s || s->read (head, sizeof (head), &got) != kResultOk || got != sizeof (head) || head[0] != magic || head[2] < 0 || head[2] > 4096) {
			return kResultFalse;
		}
		/* one made before may have less controls, and one made later, more */
		for (int i = 0; i < head[2]; ++i) {
			double u;
			if (s->read (&u, sizeof (u), &got) != kResultOk || got != sizeof (u)) {
				return kResultFalse;
			}
			if (i < about ().n_params && std::isfinite (u)) {
				_u[i] = std::max (0., std::min (1., u));
			}
		}
		int32 off = 0;
		_off      = s->read (&off, sizeof (off), &got) == kResultOk && got == sizeof (off) && off == 1;
		return kResultOk;
	}

	/* ---- IComponent ---- */

	tresult PLUGIN_API getControllerClassId (TUID id)
	{
		FUID (about ().id.a, about ().id.b, about ().id.c, about ().id.d).toTUID (id);
		return kResultOk;
	}
	tresult PLUGIN_API setIoMode (Vst::IoMode) { return kNotImplemented; }
	int32 PLUGIN_API getBusCount (Vst::MediaType t, Vst::BusDirection d)
	{
		return (t == Vst::kAudio && (d == Vst::kOutput || about ().effect || about ().listens)) || (t == Vst::kEvent && d == Vst::kInput && !about ().effect) ? 1 : 0;
	}
	tresult PLUGIN_API getBusInfo (Vst::MediaType t, Vst::BusDirection d, int32 i, Vst::BusInfo& b)
	{
		if (i != 0 || !getBusCount (t, d)) {
			return kInvalidArgument;
		}
		b.mediaType    = t;
		b.direction    = d;
		b.channelCount = t != Vst::kAudio ? 16 : d == Vst::kInput ? _ins : _outs;
		const bool side = about ().listens && t == Vst::kAudio && d == Vst::kInput;
		b.busType      = side ? Vst::kAux : Vst::kMain;
		b.flags        = side ? 0 : Vst::BusInfo::kDefaultActive;
		to16 (b.name, t != Vst::kAudio ? "MIDI In" : d == Vst::kInput ? (side ? "Side Chain" : "Input") : "Output");
		return kResultOk;
	}
	tresult PLUGIN_API getRoutingInfo (Vst::RoutingInfo&, Vst::RoutingInfo&) { return kNotImplemented; }
	tresult PLUGIN_API activateBus (Vst::MediaType t, Vst::BusDirection d, int32 i, TBool) { return i == 0 && getBusCount (t, d) ? kResultOk : kInvalidArgument; }
	tresult PLUGIN_API setActive (TBool yn)
	{
		if (yn) {
			_sound = make_sound (_rate);
			_sound->set_params (_v.data ());
			_away = _off;
		} else {
			_sound.reset ();
		}
		return kResultOk;
	}

	/* ---- IAudioProcessor ---- */

	tresult PLUGIN_API setBusArrangements (Vst::SpeakerArrangement* ins, int32 in, Vst::SpeakerArrangement* outs, int32 out)
	{
		if (about ().effect) {
			/* one or two, at each side */
			const auto good = [] (Vst::SpeakerArrangement a) { return a == Vst::SpeakerArr::kStereo || a == Vst::SpeakerArr::kMono || a == 1; };
			if (in != 1 || out != 1 || !good (ins[0]) || !good (outs[0])) {
				return kResultFalse;
			}
			_ins  = ins[0] == Vst::SpeakerArr::kStereo ? 2 : 1;
			_outs = outs[0] == Vst::SpeakerArr::kStereo ? 2 : 1;
			return kResultTrue;
		}
		if (about ().listens && in == 1 && out == 1 && outs[0] == Vst::SpeakerArr::kStereo) {
			_ins = ins[0] == Vst::SpeakerArr::kStereo ? 2 : 1;
			return kResultTrue;
		}
		return in == 0 && out == 1 && outs[0] == Vst::SpeakerArr::kStereo ? kResultTrue : kResultFalse;
	}
	tresult PLUGIN_API getBusArrangement (Vst::BusDirection d, int32 i, Vst::SpeakerArrangement& a)
	{
		if (i != 0 || !getBusCount (Vst::kAudio, d)) {
			return kInvalidArgument;
		}
		a = (d == Vst::kInput ? _ins : _outs) == 1 ? Vst::SpeakerArr::kMono : Vst::SpeakerArr::kStereo;
		return kResultOk;
	}
	tresult PLUGIN_API canProcessSampleSize (int32 s) { return s == Vst::kSample32 ? kResultTrue : kResultFalse; }
	uint32 PLUGIN_API getLatencySamples () { return 0; }
	tresult PLUGIN_API setupProcessing (Vst::ProcessSetup& s)
	{
		_rate = s.sampleRate;
		_own.resize (2 * std::max<int32> (1, s.maxSamplesPerBlock));
		_dry.resize (_own.size ());
		return s.symbolicSampleSize == Vst::kSample32 ? kResultOk : kResultFalse;
	}
	tresult PLUGIN_API setProcessing (TBool yn)
	{
		if (!yn && _sound) {
			_sound->silence ();
		}
		return kResultOk;
	}
	uint32 PLUGIN_API getTailSamples () { return about ().effect ? Vst::kInfiniteTail : Vst::kNoTail; }

	tresult PLUGIN_API process (Vst::ProcessData& d)
	{
		if (!_sound) {
			return kResultFalse;
		}
		if (d.inputParameterChanges) {
			for (int32 i = 0; i < d.inputParameterChanges->getParameterCount (); ++i) {
				Vst::IParamValueQueue* q = d.inputParameterChanges->getParameterData (i);
				int32                  at;
				Vst::ParamValue        u;
				if (q && q->getPointCount () > 0 && q->getPoint (q->getPointCount () - 1, at, u) == kResultOk) {
					change (q->getParameterId (), u);
				}
			}
		}
		for (int i = 0; i < about ().n_params; ++i) {
			_v[i] = about ().params[i].value (_u[i]);
		}
		if (d.processContext && (d.processContext->state & Vst::ProcessContext::kTempoValid)) {
			_sound->tempo (d.processContext->tempo);
		}
		if (about ().effect) {
			return through (d);
		}
		if (d.numSamples <= 0 || d.numOutputs < 1 || d.outputs[0].numChannels < 2) {
			return kResultOk;
		}
		float *l = d.outputs[0].channelBuffers32[0], *r = d.outputs[0].channelBuffers32[1];
		int32  at = 0;
		float const *a = 0, *b = 0;
		if (about ().listens && d.numInputs > 0 && d.inputs && d.inputs[0].numChannels > 0 && d.inputs[0].channelBuffers32) {
			a = d.inputs[0].channelBuffers32[0];
			b = d.inputs[0].channelBuffers32[d.inputs[0].numChannels > 1];
			if (a && b) { /* it may be the same place where we write */
				_side.assign (a, a + d.numSamples);
				_side.insert (_side.end (), b, b + d.numSamples);
				a = _side.data ();
				b = a + d.numSamples;
			}
		}
		for (int32 i = 0, n = d.inputEvents ? d.inputEvents->getEventCount () : 0; i < n; ++i) {
			Vst::Event e;
			if (d.inputEvents->getEvent (i, e) != kResultOk) {
				continue;
			}
			const int32 t = std::max (at, std::min (d.numSamples, e.sampleOffset));
			if (t > at) {
				_sound->hear (a ? a + at : 0, b ? b + at : 0);
				_sound->run (l + at, r + at, t - at);
				at = t;
			}
			if (e.type == Vst::Event::kNoteOnEvent && e.noteOn.velocity > 0) {
				_sound->note_on (e.noteOn.pitch, e.noteOn.velocity);
			} else if (e.type == Vst::Event::kNoteOnEvent) {
				_sound->note_off (e.noteOn.pitch);
			} else if (e.type == Vst::Event::kNoteOffEvent) {
				_sound->note_off (e.noteOff.pitch);
			}
		}
		if (at < d.numSamples) {
			_sound->hear (a ? a + at : 0, b ? b + at : 0);
			_sound->run (l + at, r + at, d.numSamples - at);
		}
		leave (0, 0, l, r, d.numSamples);
		d.outputs[0].silenceFlags = 0;
		return kResultOk;
	}

	/* ---- IEditController ---- */

	tresult PLUGIN_API setComponentState (IBStream* s) { return setState (s); }
	int32 PLUGIN_API getParameterCount () { return about ().n_params + (about ().effect ? 0 : 4) + 1; }
	tresult PLUGIN_API getParameterInfo (int32 i, Vst::ParameterInfo& p)
	{
		memset (&p, 0, sizeof (p));
		if (i < 0 || i >= getParameterCount ()) {
			return kInvalidArgument;
		}
		if (i == getParameterCount () - 1) {
			p.id = BypassId;
			to16 (p.title, "Bypass");
			to16 (p.shortTitle, "Bypass");
			p.stepCount = 1;
			p.flags     = Vst::ParameterInfo::kCanAutomate | Vst::ParameterInfo::kIsBypass;
			return kResultOk;
		}
		if (i >= about ().n_params) {
			static char const* const n[] = { "Pitch Bend", "Mod Wheel", "Aftertouch", "Sustain" };
			p.id                         = BendId + i - about ().n_params;
			to16 (p.title, n[p.id - BendId]);
			to16 (p.shortTitle, n[p.id - BendId]);
			p.defaultNormalizedValue = p.id == BendId ? .5 : 0;
			p.flags                  = 1 << 4; /* kIsHidden, that this SDK does not have yet */
			return kResultOk;
		}
		Param const& q = about ().params[i];
		p.id           = i;
		to16 (p.title, q.name);
		to16 (p.shortTitle, q.name);
		to16 (p.units, q.unit);
		p.stepCount              = q.steps;
		p.defaultNormalizedValue = q.unit01 (q.def);
		p.flags                  = Vst::ParameterInfo::kCanAutomate | (q.names ? Vst::ParameterInfo::kIsList : 0);
		return kResultOk;
	}
	tresult PLUGIN_API getParamStringByValue (Vst::ParamID id, Vst::ParamValue u, Vst::String128 s)
	{
		if (id == BypassId) {
			to16 (s, u > .5 ? "On" : "Off");
			return kResultOk;
		}
		if (id >= (Vst::ParamID) about ().n_params) {
			to16 (s, std::to_string (u));
			return kResultOk;
		}
		to16 (s, about ().params[id].text (about ().params[id].value (u)));
		return kResultOk;
	}
	tresult PLUGIN_API getParamValueByString (Vst::ParamID id, Vst::TChar* s, Vst::ParamValue& u)
	{
		if (id == BypassId && s) {
			u = s[0] == 'O' && s[1] == 'n' ? 1 : 0;
			return kResultOk;
		}
		if (id >= (Vst::ParamID) about ().n_params) {
			return kResultFalse;
		}
		char b[128];
		if (!WideCharToMultiByte (CP_UTF8, 0, (wchar_t const*) s, -1, b, sizeof (b), 0, 0)) {
			return kResultFalse;
		}
		Param const& q = about ().params[id];
		if (q.show) {
			/* the nearest of what it can say */
			double best = 1e30;
			for (int i = 0; i <= 1000; ++i) {
				const std::string t = q.text (q.value (i / 1000.));
				const double      e = t == b ? -1 : fabs (atof (t.c_str ()) - atof (b));
				if (e < best) {
					best = e;
					u    = i / 1000.;
				}
			}
			return best < 1e30 ? kResultOk : kResultFalse;
		}
		if (q.names) {
			for (int i = 0; i <= q.steps; ++i) {
				if (q.text (q.lo + i) == b) {
					u = q.unit01 (q.lo + i);
					return kResultOk;
				}
			}
		}
		u = q.unit01 (atof (b));
		return kResultOk;
	}
	Vst::ParamValue PLUGIN_API normalizedParamToPlain (Vst::ParamID id, Vst::ParamValue u) { return id < (Vst::ParamID) about ().n_params ? about ().params[id].value (u) : u; }
	Vst::ParamValue PLUGIN_API plainParamToNormalized (Vst::ParamID id, Vst::ParamValue v) { return id < (Vst::ParamID) about ().n_params ? about ().params[id].unit01 (v) : v; }
	Vst::ParamValue PLUGIN_API getParamNormalized (Vst::ParamID id) { return id < (Vst::ParamID) about ().n_params ? (double) _u[id] : id == BendId ? .5 : id == BypassId && _off ? 1 : 0; }
	tresult PLUGIN_API setParamNormalized (Vst::ParamID id, Vst::ParamValue u)
	{
		if (id < (Vst::ParamID) about ().n_params) {
			_u[id] = std::max (0., std::min (1., u));
		} else if (id == BypassId) {
			_off = u > .5;
		}
		return kResultOk;
	}
	tresult PLUGIN_API setComponentHandler (Vst::IComponentHandler* h)
	{
		if (h) {
			h->addRef ();
		}
		if (_handler) {
			_handler->release ();
		}
		_handler = h;
		return kResultOk;
	}
	IPlugView* PLUGIN_API createView (FIDString name) { return !name || !strcmp (name, Vst::ViewType::kEditor) ? make_view (this) : 0; }

	/* ---- IMidiMapping ---- */

	tresult PLUGIN_API getMidiControllerAssignment (int32 bus, int16, Vst::CtrlNumber c, Vst::ParamID& id)
	{
		if (bus != 0 || about ().effect) {
			return kResultFalse;
		}
		switch (c) {
			case Vst::kPitchBend: id = BendId; break;
			case Vst::kCtrlModWheel: id = WheelId; break;
			case Vst::kAfterTouch: id = TouchId; break;
			case Vst::kCtrlSustainOnOff: id = PedalId; break;
			default: return kResultFalse;
		}
		return kResultTrue;
	}

	/* ---- Values, for the window ---- */

	double get (int i) const { return about ().params[i].value (_u[i]); }
	double unit01 (int i) const { return _u[i]; }
	double light (int i) const { return _lights[i]; }
	void   begin (int i)
	{
		if (_handler) {
			_handler->beginEdit (i);
		}
	}
	void set (int i, double u)
	{
		u     = std::max (0., std::min (1., u));
		_u[i] = u;
		if (_handler) {
			_handler->performEdit (i, u);
		}
	}
	void end (int i)
	{
		if (_handler) {
			_handler->endEdit (i);
		}
	}
	void hold () { addRef (); }
	void let_go () { release (); }

private:
	static const int32 magic = 0x504C4F31; /* 1OLP */

	/** Sound that goes in and comes out. The host may give the same place for both */
	tresult through (Vst::ProcessData& d)
	{
		if (d.numSamples <= 0 || d.numOutputs < 1 || d.outputs[0].numChannels < 1) {
			return kResultOk;
		}
		const int ins = d.numInputs > 0 ? d.inputs[0].numChannels : 0, outs = d.outputs[0].numChannels, most = _own.size () / 2;
		for (int32 at = 0; at < d.numSamples;) {
			const int32 n = std::min<int32> (most, d.numSamples - at);
			float*      p[2] = { _own.data (), _own.data () + most };
			for (int c = 0; c < 2; ++c) {
				if (ins > 0) {
					memcpy (p[c], d.inputs[0].channelBuffers32[std::min (c, ins - 1)] + at, n * sizeof (float));
				} else {
					memset (p[c], 0, n * sizeof (float));
				}
			}
			if (_off || _away > 0) {
				_dry.assign (_own.begin (), _own.end ()); /* the size is the one of before: nothing is asked for */
			}
			_sound->run (p[0], p[1], n);
			leave (_dry.data (), _dry.data () + most, p[0], p[1], n);
			if (outs == 1) {
				for (int32 i = 0; i < n; ++i) {
					d.outputs[0].channelBuffers32[0][at + i] = .5f * (p[0][i] + p[1][i]);
				}
			}
			for (int c = 0; c < outs && outs > 1; ++c) {
				if (c < 2) {
					memcpy (d.outputs[0].channelBuffers32[c] + at, p[c], n * sizeof (float));
				} else {
					memset (d.outputs[0].channelBuffers32[c] + at, 0, n * sizeof (float));
				}
			}
			at += n;
		}
		for (int i = 0; i < n_lights; ++i) {
			_lights[i] = _sound->light (i);
		}
		d.outputs[0].silenceFlags = 0;
		return kResultOk;
	}
	/** When it is off, what came in is what goes out, and an instrument has nothing. In 5 ms, without a
	 * click. It is running all the time, so that it is ready when it comes back */
	void leave (float const* a, float const* b, float* l, float* r, int n)
	{
		const float to = _off, step = 1 / (.005f * (float) _rate);
		if (to <= 0 && _away <= 0) {
			return;
		}
		for (int i = 0; i < n; ++i) {
			_away = to > _away ? std::min (to, _away + step) : std::max (to, _away - step);
			l[i] += ((a ? a[i] : 0) - l[i]) * _away;
			r[i] += ((b ? b[i] : 0) - r[i]) * _away;
		}
	}
	void change (Vst::ParamID id, double u)
	{
		if (id < (Vst::ParamID) about ().n_params) {
			_u[id] = std::max (0., std::min (1., u));
		} else if (id == BendId) {
			_sound->bend (u * 2 - 1);
		} else if (id == WheelId) {
			_sound->wheel (u);
		} else if (id == TouchId) {
			_sound->touch (u);
		} else if (id == PedalId) {
			_sound->pedal (u >= .5);
		} else if (id == BypassId) {
			_off = u > .5;
		}
	}

	std::atomic<uint32>                    _refs;
	Vst::IComponentHandler*                _handler;
	double                                 _rate;
	std::unique_ptr<Sound>                 _sound;
	std::unique_ptr<std::atomic<double>[]> _u; ///< 0..1
	std::vector<double>                    _v; ///< what the sound reads
	std::atomic<double>                    _lights[n_lights];
	std::vector<float>                     _side;
	std::vector<float>                     _own  = std::vector<float> (2 * 512); ///< of an effect
	std::vector<float>                     _dry  = std::vector<float> (2 * 512); ///< what came in, while it is off
	std::atomic<bool>                      _off { false };
	float                                  _away = 0; ///< 1 is off
	int                                    _ins = 2, _outs = 2;
};

/* ---- factory ---- */

class Factory : public IPluginFactory2
{
public:
	tresult PLUGIN_API queryInterface (const TUID id, void** obj)
	{
		if (FUnknownPrivate::iidEqual (id, FUnknown::iid) || FUnknownPrivate::iidEqual (id, IPluginFactory::iid) || FUnknownPrivate::iidEqual (id, IPluginFactory2::iid)) {
			*obj = this;
			return kResultOk;
		}
		*obj = 0;
		return kNoInterface;
	}
	/* it lives as long as the library */
	uint32 PLUGIN_API addRef () { return 1; }
	uint32 PLUGIN_API release () { return 1; }

	tresult PLUGIN_API getFactoryInfo (PFactoryInfo* i)
	{
		memset ((void*) i, 0, sizeof (*i));
		to8 (i->vendor, "OpenLogic", sizeof (i->vendor));
		to8 (i->url, "https://github.com/openlogic-daw/OpenLogic", sizeof (i->url));
		i->flags = PFactoryInfo::kUnicode;
		return kResultOk;
	}
	int32 PLUGIN_API countClasses () { return 1; }
	tresult PLUGIN_API getClassInfo (int32 n, PClassInfo* i)
	{
		if (n != 0) {
			return kInvalidArgument;
		}
		memset ((void*) i, 0, sizeof (*i));
		fill (*i);
		return kResultOk;
	}
	tresult PLUGIN_API getClassInfo2 (int32 n, PClassInfo2* i)
	{
		if (n != 0) {
			return kInvalidArgument;
		}
		memset ((void*) i, 0, sizeof (*i));
		fill (*i);
		to8 (i->subCategories, about ().kind, sizeof (i->subCategories));
		to8 (i->vendor, "OpenLogic", sizeof (i->vendor));
		to8 (i->version, about ().version, sizeof (i->version));
		to8 (i->sdkVersion, kVstVersionString, sizeof (i->sdkVersion));
		return kResultOk;
	}
	tresult PLUGIN_API createInstance (FIDString cid, FIDString iid, void** obj)
	{
		TUID own;
		FUID (about ().id.a, about ().id.b, about ().id.c, about ().id.d).toTUID (own);
		*obj = 0;
		if (memcmp (cid, own, sizeof (TUID))) {
			return kNoInterface;
		}
		Instrument*   p = new Instrument;
		const tresult r = p->queryInterface (iid, obj);
		p->release ();
		return r;
	}

private:
	template<typename T> static void fill (T& i)
	{
		FUID (about ().id.a, about ().id.b, about ().id.c, about ().id.d).toTUID (i.cid);
		i.cardinality = PClassInfo::kManyInstances;
		to8 (i.category, kVstAudioEffectClass, sizeof (i.category));
		to8 (i.name, about ().name, sizeof (i.name));
	}
};

} // namespace
} // namespace OL

extern "C" {
__declspec (dllexport) IPluginFactory* PLUGIN_API
GetPluginFactory ()
{
	static OL::Factory f;
	return &f;
}
__declspec (dllexport) bool
InitDll ()
{
	return true;
}
__declspec (dllexport) bool
ExitDll ()
{
	return true;
}
}
