/*
 * OpenLogic - a very small host, to try our plug-ins without any other program
 *
 *   probador plugin.vst3 out.f32 picture.bmp [scale] [name=value ...] [notes=file]
 *
 * In the file, a note in each line: when, how long (seconds), key and
 * strength (1..127). Then out.f32 has two channels, and not only the left.
 *
 * It plays some notes, saves the state, gives it to another one, opens the
 * window and takes a picture of it.
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#define INIT_CLASS_IID
#include "vst3.h"
#undef INIT_CLASS_IID

#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>
#include <vector>

using namespace Steinberg;

static int faults = 0;
static int taps   = 0; ///< how many times the key goes down in a menu
#define CHECK(x)                                               \
	do {                                                       \
		if (!(x)) {                                            \
			printf ("FALLA, linea %d: %s\n", __LINE__, #x);    \
			++faults;                                          \
		}                                                      \
	} while (0)


class Stream : public IBStream
{
public:
	tresult PLUGIN_API queryInterface (const TUID, void** o) { *o = 0; return kNoInterface; }
	uint32 PLUGIN_API addRef () { return 1; }
	uint32 PLUGIN_API release () { return 1; }
	tresult PLUGIN_API read (void* b, int32 n, int32* got)
	{
		const int32 k = std::min<int64> (n, (int64) d.size () - at);
		memcpy (b, d.data () + at, k);
		at += k;
		if (got) *got = k;
		return kResultOk;
	}
	tresult PLUGIN_API write (void* b, int32 n, int32* got)
	{
		d.insert (d.end (), (char*) b, (char*) b + n);
		if (got) *got = n;
		return kResultOk;
	}
	tresult PLUGIN_API seek (int64 p, int32, int64* r) { at = p; if (r) *r = at; return kResultOk; }
	tresult PLUGIN_API tell (int64* r) { *r = at; return kResultOk; }
	std::vector<char> d;
	int64             at = 0;
};

class Events : public Vst::IEventList
{
public:
	tresult PLUGIN_API queryInterface (const TUID, void** o) { *o = 0; return kNoInterface; }
	uint32 PLUGIN_API addRef () { return 1; }
	uint32 PLUGIN_API release () { return 1; }
	int32 PLUGIN_API getEventCount () { return l.size (); }
	tresult PLUGIN_API getEvent (int32 i, Vst::Event& e) { e = l[i]; return kResultOk; }
	tresult PLUGIN_API addEvent (Vst::Event& e) { l.push_back (e); return kResultOk; }
	std::vector<Vst::Event> l;
};

class Handler : public Vst::IComponentHandler
{
public:
	tresult PLUGIN_API queryInterface (const TUID, void** o) { *o = 0; return kNoInterface; }
	uint32 PLUGIN_API addRef () { return 1; }
	uint32 PLUGIN_API release () { return 1; }
	tresult PLUGIN_API beginEdit (Vst::ParamID) { ++begun; return kResultOk; }
	tresult PLUGIN_API performEdit (Vst::ParamID i, Vst::ParamValue v) { last = i; value = v; ++edits; return kResultOk; }
	tresult PLUGIN_API endEdit (Vst::ParamID) { ++ended; return kResultOk; }
	tresult PLUGIN_API restartComponent (int32) { return kResultOk; }
	int             begun = 0, ended = 0, edits = 0;
	Vst::ParamID    last = 0;
	Vst::ParamValue value = 0;
};

class Frame : public IPlugFrame
{
public:
	tresult PLUGIN_API queryInterface (const TUID, void** o) { *o = 0; return kNoInterface; }
	uint32 PLUGIN_API addRef () { return 1; }
	uint32 PLUGIN_API release () { return 1; }
	tresult PLUGIN_API resizeView (IPlugView* v, ViewRect* r) { return v->onSize (r); }
};

static void
pump (int ms)
{
	const DWORD end = GetTickCount () + ms;
	MSG         m;
	while ((int) (end - GetTickCount ()) > 0) {
		while (PeekMessageW (&m, 0, 0, 0, PM_REMOVE)) {
			TranslateMessage (&m);
			DispatchMessageW (&m);
		}
		Sleep (5);
	}
}

static bool
picture (HWND w, char const* path)
{
	RECT r;
	GetClientRect (w, &r);
	HDC              s = GetDC (w), d = CreateCompatibleDC (s);
	BITMAPINFOHEADER h = { sizeof (h), r.right, -r.bottom, 1, 32, BI_RGB, 0, 0, 0, 0, 0 };
	void*            bits = 0;
	HBITMAP          b    = CreateDIBSection (d, (BITMAPINFO*) &h, DIB_RGB_COLORS, &bits, 0, 0);
	SelectObject (d, b);
	const BOOL ok = PrintWindow (w, d, PW_CLIENTONLY | 2 /* what the graphics card has painted too */);
	GdiFlush ();
	BITMAPFILEHEADER f = { 0x4d42, (DWORD) (sizeof (f) + sizeof (h) + r.right * r.bottom * 4), 0, 0, sizeof (f) + sizeof (h) };
	FILE*            o = fopen (path, "wb");
	fwrite (&f, sizeof (f), 1, o);
	fwrite (&h, sizeof (h), 1, o);
	fwrite (bits, 4, r.right * r.bottom, o);
	fclose (o);
	DeleteDC (d);
	DeleteObject (b);
	ReleaseDC (w, s);
	return ok;
}

int
main (int argc, char** argv)
{
	if (argc < 4) {
		return 2;
	}
	CoInitialize (0);
	HMODULE lib = LoadLibraryA (argv[1]);
	if (!lib) {
		printf ("no se carga: %lu\n", GetLastError ());
		return 1;
	}
	typedef bool (*Init) ();
	typedef IPluginFactory* (PLUGIN_API * Get) ();
	if (Init i = (Init) (void*) GetProcAddress (lib, "InitDll")) {
		CHECK (i ());
	}
	Get get = (Get) (void*) GetProcAddress (lib, "GetPluginFactory");
	CHECK (get);
	IPluginFactory* f = get ();
	PClassInfo      c;
	PClassInfo2     c2;
	IPluginFactory2* f2 = 0;
	CHECK (f->countClasses () == 1 && f->getClassInfo (0, &c) == kResultOk);
	CHECK (f->queryInterface (IPluginFactory2::iid, (void**) &f2) == kResultOk && f2->getClassInfo2 (0, &c2) == kResultOk);
	const bool effect = !strncmp (c2.subCategories, "Fx", 2);
	printf ("%s, %s\n", c.name, c2.subCategories);

	Vst::IComponent *a = 0, *b = 0;
	CHECK (f->createInstance (c.cid, Vst::IComponent::iid, (void**) &a) == kResultOk && a);
	CHECK (f->createInstance (c.cid, Vst::IComponent::iid, (void**) &b) == kResultOk && b);
	CHECK (a->initialize (0) == kResultOk && b->initialize (0) == kResultOk);
	Vst::IAudioProcessor* p = 0;
	Vst::IEditController *e = 0, *e2 = 0;
	CHECK (a->queryInterface (Vst::IAudioProcessor::iid, (void**) &p) == kResultOk);
	CHECK (a->queryInterface (Vst::IEditController::iid, (void**) &e) == kResultOk);
	CHECK (b->queryInterface (Vst::IEditController::iid, (void**) &e2) == kResultOk);
	Handler h;
	e->setComponentHandler (&h);

	std::map<std::string, Vst::ParameterInfo> by;
	for (int32 i = 0; i < e->getParameterCount (); ++i) {
		Vst::ParameterInfo q;
		CHECK (e->getParameterInfo (i, q) == kResultOk);
		char s[128], v[128];
		WideCharToMultiByte (CP_UTF8, 0, (wchar_t*) q.title, -1, s, 128, 0, 0);
		Vst::String128 t;
		e->getParamStringByValue (q.id, e->getParamNormalized (q.id), t);
		WideCharToMultiByte (CP_UTF8, 0, (wchar_t*) t, -1, v, 128, 0, 0);
		Vst::ParamValue back = -1;
		if (q.flags & Vst::ParameterInfo::kCanAutomate) {
			printf ("  %-18s %s\n", s, v);
			CHECK (e->getParamValueByString (q.id, t, back) == kResultOk && back >= 0 && back <= 1);
			const double x = e->normalizedParamToPlain (q.id, .37), y = e->normalizedParamToPlain (q.id, e->plainParamToNormalized (q.id, x));
			CHECK (fabs (x - y) < 1e-6 * (1 + fabs (x)));
		}
		by[s] = q;
	}
	double      scale = 0;
	std::string score;
	for (int i = 4; i < argc; ++i) {
		const std::string s = argv[i];
		const size_t      k = s.find ('=');
		if (k == std::string::npos) {
			scale = atof (argv[i]);
		} else {
			if (s.substr (0, k) == "notes") {
				score = s.substr (k + 1);
				continue;
			}
			CHECK (by.count (s.substr (0, k)));
			const Vst::ParamID id = by[s.substr (0, k)].id;
			e->setParamNormalized (id, e->plainParamToNormalized (id, atof (s.c_str () + k + 1)));
		}
	}

	/* the state goes from one to the other */
	Stream st;
	CHECK (a->getState (&st) == kResultOk);
	st.at = 0;
	CHECK (b->setState (&st) == kResultOk);
	for (auto const& q : by) {
		CHECK (fabs (e->getParamNormalized (q.second.id) - e2->getParamNormalized (q.second.id)) < 1e-12);
	}
	Stream bad;
	bad.d.assign (7, 'x');
	CHECK (b->setState (&bad) != kResultOk);

	/* sound */
	Vst::ProcessSetup ps = { Vst::kRealtime, Vst::kSample32, 512, 48000 };
	CHECK (p->setupProcessing (ps) == kResultOk);
	CHECK (a->activateBus (Vst::kAudio, Vst::kOutput, 0, true) == kResultOk);
	CHECK (a->setActive (true) == kResultOk);
	p->setProcessing (true);
	if (effect) {
		CHECK (a->getBusCount (Vst::kAudio, Vst::kInput) == 1 && a->getBusCount (Vst::kEvent, Vst::kInput) == 0);
		CHECK (a->activateBus (Vst::kAudio, Vst::kInput, 0, true) == kResultOk);
	}
	std::vector<float> l (512), r (512), out, side (512);
	float*             ch[] = { l.data (), r.data () };
	float*             by_side[] = { side.data (), side.data () };
	/* an instrument with a side chain hears a buzz that comes and goes, twice in a second */
	const bool listens = !effect && a->getBusCount (Vst::kAudio, Vst::kInput) == 1;
	if (listens) {
		CHECK (a->activateBus (Vst::kAudio, Vst::kInput, 0, true) == kResultOk);
	}
	struct Note { int64_t at; int on, key; double velocity; };
	std::vector<Note> notes = { { 0, 1, 36, 1 }, { 43200, 0, 36, 1 }, { 48000, 1, 48, 1 }, { 86400, 1, 51, 1 }, { 91200, 0, 48, 1 }, { 129600, 0, 51, 1 } };
	int64_t           end   = 48000 * 4;
	if (!score.empty ()) {
		notes.clear ();
		end          = 0;
		FILE*  g     = fopen (score.c_str (), "r");
		double at, last, key, velocity;
		CHECK (g);
		while (g && fscanf (g, "%lf %lf %lf %lf", &at, &last, &key, &velocity) == 4) {
			notes.push_back ({ (int64_t) (at * 48000), 1, (int) key, velocity / 127 });
			notes.push_back ({ (int64_t) ((at + last) * 48000), 0, (int) key, 0 });
			end = std::max (end, (int64_t) ((at + last + 1) * 48000));
		}
		if (g) {
			fclose (g);
		}
	}
	const DWORD t0 = GetTickCount ();
	for (int64_t now = 0; now < end; now += 512) {
		Events ev;
		for (auto const& n : notes) {
			if (n.at >= now && n.at < now + 512) {
				Vst::Event x;
				memset (&x, 0, sizeof (x));
				x.sampleOffset = n.at - now;
				x.type         = n.on ? Vst::Event::kNoteOnEvent : Vst::Event::kNoteOffEvent;
				if (n.on) {
					x.noteOn.pitch    = n.key;
					x.noteOn.velocity = n.velocity;
				} else {
					x.noteOff.pitch = n.key;
				}
				ev.addEvent (x);
			}
		}
		Vst::AudioBusBuffers o;
		o.numChannels      = 2;
		o.silenceFlags     = 0;
		o.channelBuffers32 = ch;
		/* an effect gets a click, in the same place where it writes */
		if (effect && now == 0) {
			l[0] = r[0] = .5;
		}
		Vst::ProcessData d;
		d.numInputs          = effect;
		d.inputs             = effect ? &o : 0;
		Vst::AudioBusBuffers s;
		if (listens) {
			for (int i = 0; i < 512; ++i) {
				const int64_t t = now + i;
				side[i]         = (t / 12000) % 2 ? 0 : .4 * ((t % 400) / 200. - 1);
			}
			s.numChannels      = 2;
			s.silenceFlags     = 0;
			s.channelBuffers32 = by_side;
			d.numInputs        = 1;
			d.inputs           = &s;
		}
		d.processMode        = Vst::kRealtime;
		d.symbolicSampleSize = Vst::kSample32;
		d.numSamples         = 512;
		d.numOutputs         = 1;
		d.outputs            = &o;
		d.inputEvents        = &ev;
		CHECK (p->process (d) == kResultOk);
		if (score.empty ()) {
			out.insert (out.end (), l.begin (), l.end ());
		} else {
			for (int i = 0; i < 512; ++i) {
				out.push_back (l[i]);
				out.push_back (r[i]);
			}
		}
		if (effect) {
			std::fill (l.begin (), l.end (), 0.f);
			std::fill (r.begin (), r.end (), 0.f);
		}
	}
	float top = 0, tail = 0;
	bool  ok = true;
	for (size_t i = 0; i < out.size (); ++i) {
		ok  = ok && std::isfinite (out[i]);
		top = std::max (top, fabsf (out[i]));
		if (score.empty () ? i > 48000 * 3.5 : i + 9600 > out.size ()) {
			tail = std::max (tail, fabsf (out[i]));
		}
	}
	printf ("pico %.3f, al final %.6f, %.0f s en %lu ms\n", top, tail, end / 48000., GetTickCount () - t0);
	CHECK (ok && top > .05 && tail < (effect ? 5e-3 : 1e-3));
	FILE* w = fopen (argv[2], "wb");
	fwrite (out.data (), 4, out.size (), w);
	fclose (w);

	/* the window */
	IPlugView* v = e->createView (Vst::ViewType::kEditor);
	CHECK (v && v->isPlatformTypeSupported (kPlatformTypeHWND) == kResultTrue);
	Frame    fr;
	ViewRect size;
	v->setFrame (&fr);
	v->getSize (&size);
	if (scale > 0) {
		size.right  = size.getWidth () * scale;
		size.bottom = size.getHeight () * scale;
		v->checkSizeConstraint (&size);
		v->onSize (&size);
	}
	WNDCLASSW k = {};
	k.lpfnWndProc   = DefWindowProcW;
	k.lpszClassName = L"probador";
	RegisterClassW (&k);
	RECT q = { 0, 0, size.getWidth (), size.getHeight () };
	AdjustWindowRect (&q, WS_OVERLAPPEDWINDOW, FALSE);
	HWND top_w = CreateWindowExW (WS_EX_NOACTIVATE, L"probador", L"Probador de OpenLogic", WS_OVERLAPPEDWINDOW, 60, 60, q.right - q.left, q.bottom - q.top, 0, 0, 0, 0);
	ShowWindow (top_w, SW_SHOWNOACTIVATE);
	CHECK (v->attached (top_w, kPlatformTypeHWND) == kResultTrue);
	pump (600);
	HWND in = GetWindow (top_w, GW_CHILD);
	CHECK (in);
	CHECK (picture (in, argv[3]));

	/* a knob is dragged, as with the mouse: Cutoff */
	const bool   esm = !strcmp (c.name, "ES M");
	const double s   = size.getWidth () / (esm ? 441. : 506.);
	const int    x   = (esm ? 196 : 251) * s, y = (esm ? 77 : 54) * s;
	const int    n0 = h.edits;
	if (esm || !strcmp (c.name, "ES P")) {
		SendMessageW (in, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM (x, y));
		SendMessageW (in, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM (x, y - 40));
		SendMessageW (in, WM_LBUTTONUP, 0, MAKELPARAM (x, y - 40));
		CHECK (h.edits > n0 && h.last == by["Cutoff"].id && h.begun == h.ended);
		printf ("arrastre: Cutoff a %.3f\n", h.value);
		SendMessageW (in, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM ((int) (20 * s), (int) ((esm ? 134 : 137) * s)));
		CHECK (h.last == by["Octave"].id && fabs (e->normalizedParamToPlain (h.last, h.value) - 2) < 1e-9);
	}
	/* a menu drops down, and the next one of its choices is taken with the keys */
	static const struct { char const *plugin, *control; double wide, x, y, to; } menus[] = {
		{ "Vintage Electric Piano", "Model", 768, 130, 46, 2 }, { "Vintage Clav", "Model", 768, 130, 40, 2 }, { "ES2", "Osc 1 Wave", 720, 234, 84, 3 },
		{ "EVOC 20 PolySynth", "Wave 1", 632, 50, 107, 2 }, { "Drum Synth", "Family", 768, 130, 40, 1 }
	};
	for (auto const& m : menus) {
		if (strcmp (c.name, m.plugin)) {
			continue;
		}
		const double z = size.getWidth () / m.wide;
		struct Keys {
			static DWORD WINAPI press (void*)
			{
				for (int i = 0; i < 40 && !FindWindowW (L"#32768", 0); ++i) {
					Sleep (50);
				}
				Sleep (150);
				if (HWND o = FindWindowW (L"#32768", 0)) {
					/* from the first one that is marked, or from the first */
					for (int i = 0; i < taps; ++i) {
						PostMessageW (o, WM_KEYDOWN, VK_DOWN, 0);
					}
					PostMessageW (o, WM_KEYDOWN, VK_RETURN, 0);
				}
				return 0;
			}
		};
		taps     = (int) m.to + 1;
		HANDLE t = CreateThread (0, 0, &Keys::press, 0, 0, 0);
		SendMessageW (in, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM ((int) (m.x * z), (int) (m.y * z)));
		WaitForSingleObject (t, 4000);
		CloseHandle (t);
		CHECK (h.last == by[m.control].id && h.begun == h.ended);
		printf ("menu: %s a %.0f\n", m.control, e->normalizedParamToPlain (h.last, h.value));
		CHECK (fabs (e->normalizedParamToPlain (h.last, h.value) - m.to) < 1e-6);
	}
	/* a pad moves two controls */
	if (!strcmp (c.name, "ES2")) {
		const double z = size.getWidth () / 720.;
		SendMessageW (in, WM_LBUTTONDOWN, MK_LBUTTON, MAKELPARAM ((int) (677 * z), (int) (128 * z)));
		SendMessageW (in, WM_MOUSEMOVE, MK_LBUTTON, MAKELPARAM ((int) (709 * z), (int) (96 * z)));
		SendMessageW (in, WM_LBUTTONUP, 0, MAKELPARAM ((int) (709 * z), (int) (96 * z)));
		CHECK (h.begun == h.ended && e->getParamNormalized (by["Square X"].id) > .97 && e->getParamNormalized (by["Square Y"].id) > .97);
		printf ("cuadro: %.2f, %.2f\n", e->getParamNormalized (by["Square X"].id), e->getParamNormalized (by["Square Y"].id));
	}
	CHECK (v->removed () == kResultOk);
	v->release ();
	DestroyWindow (top_w);
	p->setProcessing (false);
	a->setActive (false);
	e->setComponentHandler (0);
	a->terminate ();
	b->terminate ();
	e->release ();
	e2->release ();
	p->release ();
	CHECK (a->release () == 0);
	CHECK (b->release () == 0);
	printf (faults ? "%d fallos\n" : "todo bien\n", faults);
	return faults ? 1 : 0;
}
