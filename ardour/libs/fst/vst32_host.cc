/*
 * OpenLogic - openlogic-vst32.exe, that has a VST2 plug-in of 32 bits
 *
 * It is opened by the program (vst32.c), one for each plug-in, and ends with it.
 * It is compiled for 32 bits by herramientas/vst32.sh, apart from the rest.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <windows.h>
#include <ole2.h>
#include <shellapi.h>
#include <xmmintrin.h>

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <wchar.h>

#include "ardour/vestige/vestige.h"
#include "vst32_protocol.h"

typedef AEffect* (*Entry) (audioMasterCallback);

static Vst32Shared* s;
static HANDLE       ask, answer, chunk_out;
static void*        chunk_in;
static HWND         window, container;
static AEffect*     effect;
static DWORD        main_thread, sound_thread;
static bool         editor, want_idle, closing;
static int32_t      sample_rate, block_size;
static wchar_t      name[64];
static char         folder[MAX_PATH];
static VstTimeInfo  time_info[2]; /* of the sound, and of the rest */
static UINT_PTR     timer;

static void
refresh ()
{
	if (effect) {
		s->programs       = effect->numPrograms;
		s->params         = effect->numParams;
		s->inputs         = effect->numInputs;
		s->outputs        = effect->numOutputs;
		s->flags          = effect->flags;
		s->id             = effect->uniqueID;
		s->plugin_version = effect->version;
		memcpy ((void*) &s->delay, effect->empty3, 4);
	}
}

/** with room for what plug-ins write beyond what they should */
static void
text (char* to, char const* from)
{
	strncpy (to, from ? from : "", VST32_DATA - 1);
	to[VST32_DATA - 1] = 0;
}

/* ---- what the plug-in asks ---- */

static void
say (int opcode, int index, float opt, VstMidiEvent const* m)
{
	if (s->n_said < VST32_QUEUE) {
		Vst32Said& q = s->said[s->n_said++];
		q.opcode     = opcode;
		q.index      = index;
		q.opt        = opt;
		if (m) {
			memcpy (&q.midi, m, sizeof (q.midi));
		}
	}
}

static intptr_t
tell (int opcode, int index, intptr_t value, void* ptr, float opt)
{
	Vst32Slot* c = 0;
	int        n = 0;
	while (!c) {
		for (n = 0; n < VST32_SLOTS && !c; ++n) {
			if (InterlockedCompareExchange ((volatile LONG*) &s->slot[n].busy, 1, 0) == 0) {
				c = &s->slot[n];
				break;
			}
		}
		if (!c) {
			Sleep (1);
		}
	}
	c->done = c->back = 0;
	c->kind           = Vst32Nothing;
	c->result         = 0;
	c->opcode         = opcode;
	c->index          = index;
	c->value          = value;
	c->opt            = opt;
	if (opcode == audioMasterCanDo) {
		c->kind = Vst32Text;
		text (c->data, (char const*) ptr);
	} else if (opcode == audioMasterProcessEvents) {
		c->kind      = Vst32Bytes;
		c->index     = 0;
		VstEvents* v = (VstEvents*) ptr;
		for (int i = 0; i < v->numEvents && (c->index + 1) * sizeof (Vst32Midi) <= VST32_DATA; ++i) {
			if (((VstMidiEvent*) v->events[i])->type == kVstMidiType) {
				memcpy (c->data + c->index++ * sizeof (Vst32Midi), v->events[i], sizeof (Vst32Midi));
			}
		}
	}
	/* the program may be closing: not for ever */
	DWORD_PTR r = 0;
	SendMessageTimeoutW ((HWND) (uintptr_t) s->program_window, VST32_CALL, n, s->instance, SMTO_NORMAL, 20000, &r);
	const intptr_t result = c->done ? (intptr_t) c->result : 0;
	if (c->done && ptr && c->back == Vst32Text) {
		c->data[63] = 0;
		strcpy ((char*) ptr, c->data);
	} else if (c->done && opcode == audioMasterGetTime && c->back == Vst32Bytes) {
		memcpy (&time_info[1], c->data, sizeof (time_info[1]));
	}
	if (c->done) {
		/* if not, it may still be read: it is lost */
		InterlockedExchange ((volatile LONG*) &c->busy, 0);
	}
	return result;
}

static intptr_t
master (AEffect* e, int32_t opcode, int32_t index, intptr_t value, void* ptr, float opt)
{
	const DWORD me    = GetCurrentThreadId ();
	const bool  sound = me == sound_thread;
	if (e && !effect && e->magic == kEffectMagic) {
		effect = e; /* it asks before it has returned */
	}
	switch (opcode) {
		case audioMasterVersion:
			return 2400;
		case audioMasterGetTime:
			if (s->has_time) {
				/* that of the block */
				VstTimeInfo& t = time_info[sound ? 0 : 1];
				memcpy (&t, &s->time, sizeof (t));
				return (intptr_t) &t;
			}
			return !sound && tell (opcode, index, value, 0, opt) ? (intptr_t) &time_info[1] : 0;
		case audioMasterGetSampleRate:
			if (sample_rate) {
				return sample_rate;
			}
			break;
		case audioMasterGetBlockSize:
			if (block_size) {
				return block_size;
			}
			break;
		case audioMasterGetCurrentProcessLevel:
			return sound ? 2 : 1;
		case audioMasterGetLanguage:
			return kVstLangEnglish;
		case audioMasterNeedIdle:
			want_idle = true;
			return 1;
		case audioMasterIdle:
			if (editor && me == main_thread) {
				effect->dispatcher (effect, effEditIdle, 0, 0, 0, 0);
			}
			return 0;
		case audioMasterGetDirectory:
			return (intptr_t) folder;
		case audioMasterIOChanged:
			refresh ();
			return 1;
		case audioMasterSizeWindow:
			if (container && me == main_thread) {
				SetWindowPos (container, 0, 0, 0, index, (int) value, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
			}
			break;
		case audioMasterProcessEvents:
			if (!ptr) {
				return 0;
			}
			if (sound) {
				VstEvents* v = (VstEvents*) ptr;
				for (int i = 0; i < v->numEvents; ++i) {
					VstMidiEvent const* m = (VstMidiEvent const*) v->events[i];
					if (m->type == kVstMidiType) {
						say (opcode, 0, 0, m);
					}
				}
				return 1;
			}
			break;
		case audioMasterGetVendorString:
		case audioMasterGetProductString:
		case audioMasterCanDo:
			if (!ptr) {
				return 0;
			}
			break;
		case audioMasterAutomate:
		case audioMasterUpdateDisplay:
		case audioMasterBeginEdit:
		case audioMasterEndEdit:
			if (sound) {
				refresh ();
				say (opcode, index, opt, 0);
				return 1;
			}
			break;
		case audioMasterWantMidi:
		case audioMasterCurrentId:
		case audioMasterPinConnected:
		case audioMasterGetVendorVersion:
			break;
		default:
			/* with things that cannot go from one to the other, or that are not of use */
			return 0;
	}
	if (sound || closing) {
		return 0;
	}
	refresh ();
	return tell (opcode, index, value, ptr, opt);
}

/* ---- what the program asks ---- */

static void CALLBACK
tick (HWND, UINT, UINT_PTR, DWORD)
{
	if (editor) {
		effect->dispatcher (effect, effEditIdle, 0, 0, 0, 0);
	}
	if (want_idle) {
		want_idle = effect->dispatcher (effect, effIdle, 0, 0, 0, 0) != 0;
	}
}

static void
close_editor ()
{
	if (editor) {
		editor = false;
		effect->dispatcher (effect, effEditClose, 0, 0, 0, 0);
	}
	if (container) {
		DestroyWindow (container);
		container = 0;
	}
}

static void
call (Vst32Slot& c)
{
	static char big[65536]; /* names go here first: some are longer than they may be */
	AEffect*    e = effect;
	switch (c.opcode) {
		case 5:  /* effGetProgramName */
		case 6:  /* effGetParamLabel */
		case 7:  /* effGetParamDisplay */
		case 8:  /* effGetParamName */
		case 29: /* effGetProgramNameIndexed */
		case effGetEffectName:
		case effGetVendorString:
		case effGetProductString:
		case effShellGetNextPlugin: {
			char* t = (char*) calloc (1, 4096);
			c.result = e->dispatcher (e, c.opcode, c.index, (intptr_t) c.value, t, c.opt);
			t[4095] = 0;
			text (c.data, t);
			c.back = Vst32Text;
			free (t);
			break;
		}
		case 4: /* effSetProgramName */
		case effCanDo:
			c.result = e->dispatcher (e, c.opcode, c.index, (intptr_t) c.value, c.kind == Vst32Text ? c.data : 0, c.opt);
			break;
		case effGetParameterProperties:
			memset (big, 0, sizeof (VstParameterProperties));
			c.result = e->dispatcher (e, c.opcode, c.index, 0, big, 0);
			memcpy (c.data, big, sizeof (VstParameterProperties));
			c.back = Vst32Bytes;
			break;
		case effEditGetRect: {
			short* r = 0;
			c.result = e->dispatcher (e, c.opcode, 0, 0, &r, 0);
			if (r) {
				memcpy (c.data, r, 8);
				c.back = Vst32Bytes;
			}
			break;
		}
		case effEditOpen: {
			close_editor ();
			HWND  parent = (HWND) (uintptr_t) (uint32_t) c.value;
			short* r     = 0;
			RECT  a;
			GetClientRect (parent, &a);
			e->dispatcher (e, effEditGetRect, 0, 0, &r, 0);
			container = CreateWindowExW (0, L"OpenLogicVst32Editor", L"", WS_CHILD | WS_VISIBLE | WS_CLIPCHILDREN, 0, 0,
			                             r ? r[3] - r[1] : a.right, r ? r[2] - r[0] : a.bottom, parent, 0, GetModuleHandleW (0), 0);
			if (!container) {
				break;
			}
			c.result = e->dispatcher (e, effEditOpen, 0, 0, container, 0);
			editor   = true;
			r        = 0;
			e->dispatcher (e, effEditGetRect, 0, 0, &r, 0);
			if (r) {
				SetWindowPos (container, 0, 0, 0, r[3] - r[1], r[2] - r[0], SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
			}
			c.result = 1;
			break;
		}
		case effEditClose:
			close_editor ();
			break;
		case 23: { /* effGetChunk */
			static LONG count = 0;
			void*       p     = 0;
			const int   n     = (int) e->dispatcher (e, c.opcode, c.index, 0, &p, 0);
			if (chunk_out) {
				/* the last one was copied */
				CloseHandle (chunk_out);
				chunk_out = 0;
			}
			if (n > 0 && p) {
				wchar_t w[64];
				swprintf (w, 64, L"%ls-g%ld", name, ++count);
				chunk_out = CreateFileMappingW (INVALID_HANDLE_VALUE, 0, PAGE_READWRITE, 0, n, w);
				void* to  = chunk_out ? MapViewOfFile (chunk_out, FILE_MAP_WRITE, 0, 0, 0) : 0;
				if (to) {
					memcpy (to, p, n);
					UnmapViewOfFile (to);
					memcpy (c.data, w, sizeof (w));
					c.size   = n;
					c.back   = Vst32Chunk;
					c.result = n;
				}
			}
			break;
		}
		case 24: { /* effSetChunk */
			HANDLE m    = OpenFileMappingW (FILE_MAP_READ, FALSE, (wchar_t const*) c.data);
			void*  from = m ? MapViewOfFile (m, FILE_MAP_READ, 0, 0, 0) : 0;
			if (from) {
				/* some use it after they return: until the next one */
				void* old = chunk_in;
				chunk_in  = malloc (c.size);
				if (chunk_in) {
					memcpy (chunk_in, from, c.size);
					c.result = e->dispatcher (e, c.opcode, c.index, (intptr_t) c.size, chunk_in, 0);
				}
				free (old);
				UnmapViewOfFile (from);
			}
			if (m) {
				CloseHandle (m);
			}
			break;
		}
		case effSetSampleRate:
			sample_rate = (int32_t) c.opt;
			c.result    = e->dispatcher (e, c.opcode, c.index, (intptr_t) c.value, 0, c.opt);
			break;
		case effSetBlockSize:
			block_size = (int32_t) (c.value < VST32_BLOCK ? c.value : VST32_BLOCK);
			c.result   = e->dispatcher (e, c.opcode, c.index, block_size, 0, c.opt);
			break;
		case effClose:
			closing = true;
			close_editor ();
			KillTimer (0, timer);
			s->what = Vst32Quit;
			c.result = e->dispatcher (e, effClose, 0, 0, 0, 0);
			PostQuitMessage (0);
			return;
		default:
			c.result = e->dispatcher (e, c.opcode, c.index, (intptr_t) c.value, 0, c.opt);
			break;
	}
	refresh ();
}

static LRESULT CALLBACK
called (HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
	if (msg == VST32_CALL && wp < VST32_SLOTS && effect && !closing) {
		Vst32Slot& c = s->slot[wp];
		call (c);
		c.done = 1;
		return 1;
	}
	return DefWindowProcW (w, msg, wp, lp);
}

/* ---- the sound ---- */

static DWORD WINAPI
sound (void*)
{
	typedef HANDLE (WINAPI * Characteristics) (LPCWSTR, LPDWORD);
	sound_thread = GetCurrentThreadId ();
	DWORD           task = 0;
	HMODULE         avrt = LoadLibraryW (L"avrt.dll");
	Characteristics set  = avrt ? (Characteristics) GetProcAddress (avrt, "AvSetMmThreadCharacteristicsW") : 0;
	if (!set || !set (L"Pro Audio", &task)) {
		SetThreadPriority (GetCurrentThread (), THREAD_PRIORITY_TIME_CRITICAL);
	}
	_mm_setcsr (_mm_getcsr () | 0x8040); /* no denormals */

	static struct {
		int   n;
		void* reserved;
		void* event[VST32_MIDI];
	} events;
	float *in[VST32_CHANNELS], *out[VST32_CHANNELS];
	for (int i = 0; i < VST32_CHANNELS; ++i) {
		in[i]  = s->in[i];
		out[i] = s->out[i];
	}
	while (WaitForSingleObject (ask, INFINITE) == WAIT_OBJECT_0) {
		AEffect* e = effect;
		switch (s->what) {
			case Vst32Set:
				e->setParameter (e, s->index, s->number);
				break;
			case Vst32Get:
				s->number = e->getParameter (e, s->index);
				break;
			case Vst32Process:
				if (s->n_midi > 0) {
					events.n = s->n_midi < VST32_MIDI ? s->n_midi : VST32_MIDI;
					for (int i = 0; i < events.n; ++i) {
						events.event[i] = &s->midi[i];
					}
					e->dispatcher (e, effProcessEvents, 0, 0, &events, 0);
				}
				if (e->flags & effFlagsCanReplacing) {
					e->processReplacing (e, in, out, s->frames);
				} else {
					/* the old way: it adds to what there is */
					for (int i = 0; i < e->numOutputs && i < VST32_CHANNELS; ++i) {
						memset (out[i], 0, s->frames * sizeof (float));
					}
					e->process (e, in, out, s->frames);
				}
				break;
			case Vst32Quit:
				return 0;
		}
		refresh ();
		SetEvent (answer);
	}
	return 0;
}

/* ---- */

static void
use_dpi (int awareness)
{
	/* as the program: windows of different kinds cannot be one inside the other */
	typedef BOOL (WINAPI * Set) (HANDLE);
	Set f = (Set) GetProcAddress (GetModuleHandleW (L"user32"), "SetProcessDpiAwarenessContext");
	if (f && awareness > 0) {
		if (awareness < 2 || !f ((HANDLE) (intptr_t) -4)) { /* per monitor, version 2 */
			f ((HANDLE) (intptr_t) (awareness == 2 ? -3 : -2));
		}
	}
}

int WINAPI
wWinMain (HINSTANCE instance, HINSTANCE, LPWSTR, int)
{
	int       argc = 0;
	wchar_t** argv = CommandLineToArgvW (GetCommandLineW (), &argc);
	if (argc != 3 || wcslen (argv[1]) >= 48) {
		return 2;
	}
	SetErrorMode (SEM_FAILCRITICALERRORS | SEM_NOGPFAULTERRORBOX | SEM_NOOPENFILEERRORBOX);
	wcscpy (name, argv[1]);
	HANDLE map = OpenFileMappingW (FILE_MAP_ALL_ACCESS, FALSE, name);
	s          = map ? (Vst32Shared*) MapViewOfFile (map, FILE_MAP_ALL_ACCESS, 0, 0, 0) : 0;
	wchar_t w[80];
	swprintf (w, 80, L"%ls-ask", name);
	ask = OpenEventW (EVENT_ALL_ACCESS, FALSE, w);
	swprintf (w, 80, L"%ls-answer", name);
	answer = OpenEventW (EVENT_ALL_ACCESS, FALSE, w);
	if (!s || !ask || !answer || s->version != VST32_VERSION) {
		return 3;
	}
	use_dpi (s->dpi);
	OleInitialize (0);
	main_thread = GetCurrentThreadId ();

	WNDCLASSW c     = {};
	c.lpfnWndProc   = called;
	c.hInstance     = instance;
	c.lpszClassName = L"OpenLogicVst32";
	RegisterClassW (&c);
	c.style         = CS_DBLCLKS;
	c.lpfnWndProc   = DefWindowProcW;
	c.hCursor       = LoadCursor (0, IDC_ARROW);
	c.hbrBackground = (HBRUSH) GetStockObject (BLACK_BRUSH);
	c.lpszClassName = L"OpenLogicVst32Editor";
	RegisterClassW (&c);
	window         = CreateWindowExW (0, L"OpenLogicVst32", L"", 0, 0, 0, 0, 0, HWND_MESSAGE, 0, instance, 0);
	s->host_window = (uint32_t) (uintptr_t) window;

	wchar_t dir[MAX_PATH];
	wcsncpy (dir, argv[2], MAX_PATH - 1);
	dir[MAX_PATH - 1] = 0;
	if (wchar_t* b = wcsrchr (dir, L'\\')) {
		*b = 0;
	}
	WideCharToMultiByte (CP_ACP, 0, dir, -1, folder, MAX_PATH, 0, 0);

	HMODULE dll   = LoadLibraryExW (argv[2], 0, LOAD_WITH_ALTERED_SEARCH_PATH);
	Entry   entry = 0;
	if (dll) {
		entry = (Entry) GetProcAddress (dll, "VSTPluginMain");
		if (!entry) {
			entry = (Entry) GetProcAddress (dll, "main");
		}
	}
	AEffect* e = entry ? entry (master) : 0;
	if (!e || e->magic != kEffectMagic) {
		s->loaded = 2;
		SetEvent (answer);
		return 4;
	}
	effect = e;
	refresh ();
	CreateThread (0, 0, sound, 0, 0, 0);
	while (!sound_thread) {
		Sleep (1);
	}
	timer     = SetTimer (0, 0, 33, tick);
	s->loaded = 1;
	SetEvent (answer);

	MSG m;
	while (GetMessageW (&m, 0, 0, 0) > 0) {
		TranslateMessage (&m);
		DispatchMessageW (&m);
	}
	/* without unloading it: there are some that crash then */
	TerminateProcess (GetCurrentProcess (), 0);
	return 0;
}
