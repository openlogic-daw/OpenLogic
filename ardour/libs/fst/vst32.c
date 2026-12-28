/*
 * OpenLogic - VST2 plug-ins of 32 bits, from the side of the program
 *
 * A DLL of 32 bits cannot be loaded by a program of 64. Each one is opened by a
 * process of its own, openlogic-vst32.exe, and here there is an AEffect that looks
 * like that of the plug-in and passes everything to it:
 *
 *  - the calls of the interface go with SendMessage to a window of that process, and
 *    what the plug-in asks comes in the same way. While one waits for the other it
 *    still answers what it is sent, so that calls can be one inside the other.
 *  - the sound goes with events and shared memory to a thread that does only that.
 *
 * If the plug-in crashes its process ends, and from then on it is silent.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <windows.h>

#include <glib.h>

#include "vst32.h"
#include "vst32_protocol.h"

#define HOST L"openlogic-vst32.exe"
#define INSTANCES 1024

typedef struct {
	AEffect             effect; /* the first */
	audioMasterCallback amc;
	int                 instance;
	Vst32Shared*        s;
	HANDLE              map, process, job;
	HANDLE              ask, answer; /* the sound */
	HANDLE              mine;        /* who may ask */
	volatile LONG       dead;
	int                 n_midi; /* waiting for the next block */
	struct {
		short top, left, bottom, right;
	} rect;
	void* chunk;
} Bridge;

static HWND             window        = NULL;
static DWORD            window_thread = 0;
static Bridge* volatile instances[INSTANCES];
static volatile LONG    counter = 0;

/* ---- waiting ---- */

/** Waits for any of them. The thread of the interface answers meanwhile what it is
 * sent: the plug-in may be waiting for it. */
static DWORD
wait_for (DWORD n, HANDLE const* h, DWORD ms)
{
	if (GetCurrentThreadId () != window_thread) {
		return WaitForMultipleObjects (n, h, FALSE, ms);
	}
	const ULONGLONG end = GetTickCount64 () + ms;
	while (1) {
		const ULONGLONG now = GetTickCount64 ();
		const DWORD     r   = MsgWaitForMultipleObjects (n, h, FALSE, ms == INFINITE ? INFINITE : (now < end ? (DWORD) (end - now) : 0), QS_SENDMESSAGE);
		if (r != WAIT_OBJECT_0 + n) {
			return r;
		}
		MSG m;
		PeekMessageW (&m, NULL, 0, 0, PM_NOREMOVE | (QS_SENDMESSAGE << 16));
	}
}

static int
alive (Bridge* b)
{
	if (!b->dead && WaitForSingleObject (b->process, 0) != WAIT_TIMEOUT) {
		InterlockedExchange (&b->dead, 1);
	}
	return !b->dead;
}

/** what the plug-in may change in any call */
static void
refresh (Bridge* b)
{
	Vst32Shared* s        = b->s;
	b->effect.numPrograms = s->programs;
	b->effect.numParams   = s->params;
	b->effect.numInputs   = s->inputs;
	b->effect.numOutputs  = s->outputs;
	b->effect.flags       = s->flags;
	b->effect.uniqueID    = s->id;
	b->effect.version     = s->plugin_version;
	const int32_t delay   = s->delay;
	memcpy (b->effect.empty3, &delay, 4); /* initialDelay */
}

/* ---- what the plug-in asks ---- */

static void
to_events (Vst32Midi const* m, int n, audioMasterCallback amc, AEffect* e)
{
	/* one at a time: there are few */
	struct {
		int   n;
		void* reserved;
		void* event[2];
	} v;
	VstMidiEvent x;
	int          i;
	for (i = 0; i < n; ++i) {
		memcpy (&x, &m[i], sizeof (x));
		v.n        = 1;
		v.reserved = NULL;
		v.event[0] = &x;
		v.event[1] = NULL;
		amc (e, audioMasterProcessEvents, 0, 0, &v, 0);
	}
}

static LRESULT CALLBACK
called (HWND w, UINT msg, WPARAM wp, LPARAM lp)
{
	if (msg != VST32_CALL) {
		return DefWindowProcW (w, msg, wp, lp);
	}
	Bridge* b = lp >= 0 && lp < INSTANCES ? instances[lp] : NULL;
	if (!b || wp >= VST32_SLOTS) {
		return 0;
	}
	Vst32Slot* c   = &b->s->slot[wp];
	void*      ptr = c->kind == Vst32Nothing ? NULL : c->data;
	refresh (b);
	c->back = Vst32Nothing;
	switch (c->opcode) {
		case audioMasterGetTime: {
			void* t = (void*) b->amc (&b->effect, c->opcode, c->index, c->value, NULL, c->opt);
			if (t) {
				memcpy (c->data, t, sizeof (Vst32Time));
				c->back = Vst32Bytes;
			}
			c->result = t != NULL;
			break;
		}
		case audioMasterProcessEvents:
			to_events ((Vst32Midi*) c->data, c->index, b->amc, &b->effect);
			c->result = 1;
			break;
		case audioMasterGetVendorString:
		case audioMasterGetProductString:
			c->data[0] = 0;
			c->result  = b->amc (&b->effect, c->opcode, c->index, c->value, c->data, c->opt);
			c->back    = Vst32Text;
			break;
		default:
			c->result = b->amc (&b->effect, c->opcode, c->index, c->value, ptr, c->opt);
			break;
	}
	c->done = 1;
	return 1;
}

void
vst32_init (void)
{
	if (window) {
		return;
	}
	WNDCLASSW c;
	memset (&c, 0, sizeof (c));
	c.lpfnWndProc   = called;
	c.hInstance     = GetModuleHandleW (NULL);
	c.lpszClassName = L"OpenLogicVst32";
	RegisterClassW (&c);
	window        = CreateWindowExW (0, c.lpszClassName, L"", 0, 0, 0, 0, 0, HWND_MESSAGE, NULL, c.hInstance, NULL);
	window_thread = GetCurrentThreadId ();
}

/* ---- calls to the plug-in ---- */

static Vst32Slot*
take (Bridge* b, int* n)
{
	while (1) {
		int i;
		for (i = 0; i < VST32_SLOTS; ++i) {
			if (InterlockedCompareExchange ((volatile LONG*) &b->s->slot[i].busy, 1, 0) == 0) {
				Vst32Slot* c = &b->s->slot[i];
				c->done = c->kind = c->back = 0;
				c->result                   = 0;
				c->size                     = 0;
				*n                          = i;
				return c;
			}
		}
		Sleep (1);
	}
}

static void
give (Vst32Slot* c)
{
	InterlockedExchange ((volatile LONG*) &c->busy, 0);
}

static void
end (Bridge* b)
{
	if (b->instance >= 0) {
		instances[b->instance] = NULL;
	}
	if (b->process) {
		/* it ends by itself after effClose */
		WaitForSingleObject (b->process, b->dead ? 0 : 1000);
	}
	HANDLE h[] = { b->job, b->process, b->ask, b->answer, b->mine };
	size_t i;
	for (i = 0; i < sizeof (h) / sizeof (h[0]); ++i) {
		if (h[i]) {
			CloseHandle (h[i]);
		}
	}
	if (b->s) {
		UnmapViewOfFile (b->s);
	}
	if (b->map) {
		CloseHandle (b->map);
	}
	free (b->chunk);
	free (b);
}

static intptr_t
dispatcher (AEffect* e, int opcode, int index, intptr_t value, void* ptr, float opt)
{
	Bridge*    b = (Bridge*) e;
	int        n, i;
	HANDLE     chunk = NULL;
	intptr_t   r     = 0;
	Vst32Slot* c;

	switch (opcode) {
		case effEditIdle:
		case effIdle:
			/* it has its own clock */
			return 0;
		case effProcessEvents: {
			/* they go with the block */
			VstEvents* v = (VstEvents*) ptr;
			for (i = 0; v && i < v->numEvents && b->n_midi < VST32_MIDI; ++i) {
				if (((VstMidiEvent*) v->events[i])->type == kVstMidiType) {
					memcpy (&b->s->midi[b->n_midi++], v->events[i], sizeof (Vst32Midi));
				}
			}
			return 1;
		}
	}

	if (!alive (b)) {
		if (opcode == effClose) {
			end (b);
		}
		return 0;
	}

	c         = take (b, &n);
	c->opcode = opcode;
	c->index  = index;
	c->value  = value;
	c->opt    = opt;

	switch (opcode) {
		case 4: /* effSetProgramName */
		case effCanDo:
			if (ptr) {
				c->kind = Vst32Text;
				g_strlcpy (c->data, (char const*) ptr, VST32_DATA);
			}
			break;
		case effEditOpen:
			c->value = (uint32_t) (uintptr_t) ptr;
			break;
		case 24: { /* effSetChunk */
			wchar_t name[64];
			void*   to = NULL;
			swprintf (name, 64, L"Local\\OpenLogic-%lu-%ld-c", GetCurrentProcessId (), InterlockedIncrement (&counter));
			if (ptr && value > 0 && value < 0x7fffffff && (chunk = CreateFileMappingW (INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, (DWORD) value, name))) {
				to = MapViewOfFile (chunk, FILE_MAP_WRITE, 0, 0, 0);
			}
			if (!to) {
				if (chunk) {
					CloseHandle (chunk);
				}
				give (c);
				return 0;
			}
			memcpy (to, ptr, value);
			UnmapViewOfFile (to);
			c->kind = Vst32Chunk;
			c->size = (uint32_t) value;
			memcpy (c->data, name, sizeof (name));
			break;
		}
	}

	SendMessageW ((HWND) (uintptr_t) b->s->host_window, VST32_CALL, n, b->instance);

	if (c->done) {
		r = (intptr_t) c->result;
		refresh (b);
		switch (c->back) {
			case Vst32Text:
				if (ptr) {
					/* the shortest place that is given for a name has 64 */
					g_strlcpy ((char*) ptr, c->data, 64);
				}
				break;
			case Vst32Bytes:
				if (opcode == effEditGetRect && ptr) {
					memcpy (&b->rect, c->data, sizeof (b->rect));
					*(void**) ptr = &b->rect;
				} else if (opcode == effGetParameterProperties && ptr) {
					memcpy (ptr, c->data, sizeof (VstParameterProperties));
				}
				break;
			case Vst32Chunk: {
				HANDLE m    = OpenFileMappingW (FILE_MAP_READ, FALSE, (wchar_t const*) c->data);
				void*  from = m ? MapViewOfFile (m, FILE_MAP_READ, 0, 0, 0) : NULL;
				free (b->chunk);
				b->chunk = from ? malloc (c->size) : NULL;
				r        = 0;
				if (b->chunk) {
					memcpy (b->chunk, from, c->size);
					r = c->size;
				}
				if (ptr) {
					*(void**) ptr = b->chunk;
				}
				if (from) {
					UnmapViewOfFile (from);
				}
				if (m) {
					CloseHandle (m);
				}
				break;
			}
		}
	} else {
		alive (b);
	}
	if (chunk) {
		CloseHandle (chunk);
	}
	give (c);
	if (opcode == effClose) {
		end (b);
	}
	return r;
}

/* ---- the sound ---- */

/** the lock is taken. @return if it was answered */
static int
ask (Bridge* b, int what)
{
	HANDLE h[2] = { b->answer, b->process };
	b->s->what  = what;
	SetEvent (b->ask);
	if (wait_for (2, h, 10000) != WAIT_OBJECT_0) {
		/* it ended, or it does not answer any more: what it left half done is not used again */
		InterlockedExchange (&b->dead, 1);
		return 0;
	}
	return 1;
}

static int
lock (Bridge* b)
{
	return !b->dead && wait_for (1, &b->mine, 10000) == WAIT_OBJECT_0;
}

static void
unlock (Bridge* b)
{
	SetEvent (b->mine);
}

static void
set_parameter (AEffect* e, int index, float v)
{
	Bridge* b = (Bridge*) e;
	if (lock (b)) {
		b->s->index  = index;
		b->s->number = v;
		ask (b, Vst32Set);
		unlock (b);
	}
}

static float
get_parameter (AEffect* e, int index)
{
	Bridge* b = (Bridge*) e;
	float   v = 0;
	if (lock (b)) {
		b->s->index = index;
		if (ask (b, Vst32Get)) {
			v = b->s->number;
		}
		unlock (b);
	}
	return v;
}

static void
process (AEffect* e, float** in, float** out, int frames)
{
	Bridge*      b     = (Bridge*) e;
	Vst32Shared* s     = b->s;
	const int    n_in  = MIN (e->numInputs, VST32_CHANNELS);
	const int    n_out = MIN (e->numOutputs, VST32_CHANNELS);
	int          i, at;
	int          ok = lock (b);

	for (at = 0; at < frames; at += VST32_BLOCK) {
		const int n = MIN (frames - at, VST32_BLOCK);
		if (ok) {
			void* t = (void*) b->amc (e, audioMasterGetTime, 0, 0xff00, NULL, 0);
			if ((s->has_time = t != NULL)) {
				memcpy (&s->time, t, sizeof (s->time));
				s->time.position += at;
			}
			for (i = 0; i < n_in; ++i) {
				memcpy (s->in[i], in[i] + at, n * sizeof (float));
			}
			s->frames = n;
			s->n_midi = at == 0 ? b->n_midi : 0;
			s->n_said = 0;
			ok        = ask (b, Vst32Process);
		}
		for (i = 0; i < n_out; ++i) {
			if (ok) {
				memcpy (out[i] + at, s->out[i], n * sizeof (float));
			} else {
				memset (out[i] + at, 0, n * sizeof (float));
			}
		}
		if (ok) {
			const int said = MIN (s->n_said, VST32_QUEUE);
			for (i = 0; i < said; ++i) {
				if (s->said[i].opcode == audioMasterProcessEvents) {
					to_events (&s->said[i].midi, 1, b->amc, e);
				} else {
					b->amc (e, s->said[i].opcode, s->said[i].index, 0, NULL, s->said[i].opt);
				}
			}
		}
	}
	b->n_midi = 0;
	if (ok) {
		refresh (b);
	}
	if (ok || !b->dead) {
		unlock (b);
	}
}

/* ---- opening it ---- */

static int
host_path (wchar_t* path)
{
	const DWORD n = GetEnvironmentVariableW (L"OPENLOGIC_VST32", path, MAX_PATH);
	if (n == 0 || n >= MAX_PATH) {
		wchar_t* s;
		if (!GetModuleFileNameW (NULL, path, MAX_PATH) || !(s = wcsrchr (path, L'\\')) || s - path + wcslen (HOST) + 2 > MAX_PATH) {
			return 0;
		}
		wcscpy (s + 1, HOST);
	}
	return GetFileAttributesW (path) != INVALID_FILE_ATTRIBUTES;
}

int
vst32_can_load (const char* path)
{
	wchar_t    host[MAX_PATH];
	int32_t    at = 0;
	uint8_t    b[6];
	int        r  = 0;
	gunichar2* w  = g_utf8_to_utf16 (path, -1, 0, 0, 0);
	FILE*      f  = w ? _wfopen ((wchar_t*) w, L"rb") : NULL;
	g_free (w);
	if (!f) {
		return 0;
	}
	/* the header of a program for Windows, and its machine: 0x014c */
	if (fread (b, 2, 1, f) == 1 && b[0] == 'M' && b[1] == 'Z' && fseek (f, 60, SEEK_SET) == 0 && fread (&at, 4, 1, f) == 1
	    && fseek (f, at, SEEK_SET) == 0 && fread (b, 6, 1, f) == 1) {
		r = b[0] == 'P' && b[1] == 'E' && b[4] == 0x4c && b[5] == 0x01;
	}
	fclose (f);
	return r && host_path (host);
}

static int
dpi_awareness (void)
{
	typedef HANDLE (WINAPI * Context) (void);
	typedef int (WINAPI * Awareness) (HANDLE);
	HMODULE   u = GetModuleHandleW (L"user32");
	Context   c = (Context) (void*) GetProcAddress (u, "GetThreadDpiAwarenessContext");
	Awareness a = (Awareness) (void*) GetProcAddress (u, "GetAwarenessFromDpiAwarenessContext");
	return c && a ? a (c ()) : 0;
}

AEffect*
vst32_new (const char* path, audioMasterCallback amc)
{
	wchar_t              host[MAX_PATH], name[64], event[80];
	wchar_t*             line = NULL;
	gunichar2*           dll  = NULL;
	STARTUPINFOW         si;
	PROCESS_INFORMATION  pi;
	Bridge*              b;
	int                  i;

	vst32_init ();
	if (!window || !host_path (host) || !(b = (Bridge*) calloc (1, sizeof (Bridge)))) {
		return NULL;
	}
	b->amc      = amc;
	b->instance = -1;
	for (i = 0; i < INSTANCES && b->instance < 0; ++i) {
		if (InterlockedCompareExchangePointer ((PVOID volatile*) &instances[i], b, NULL) == NULL) {
			b->instance = i;
		}
	}

	swprintf (name, 64, L"Local\\OpenLogic-%lu-%ld", GetCurrentProcessId (), InterlockedIncrement (&counter));
	b->map  = CreateFileMappingW (INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, 0, sizeof (Vst32Shared), name);
	b->s    = b->map && GetLastError () != ERROR_ALREADY_EXISTS ? (Vst32Shared*) MapViewOfFile (b->map, FILE_MAP_ALL_ACCESS, 0, 0, 0) : NULL;
	b->mine = CreateEventW (NULL, FALSE, TRUE, NULL);
	swprintf (event, 80, L"%ls-ask", name);
	b->ask = CreateEventW (NULL, FALSE, FALSE, event);
	swprintf (event, 80, L"%ls-answer", name);
	b->answer = CreateEventW (NULL, FALSE, FALSE, event);
	b->job    = CreateJobObjectW (NULL, NULL);
	dll       = g_utf8_to_utf16 (path, -1, 0, 0, 0);
	if (b->instance < 0 || !b->s || !b->mine || !b->ask || !b->answer || !b->job || !dll) {
		g_free (dll);
		end (b);
		return NULL;
	}
	b->s->version        = VST32_VERSION;
	b->s->program_window = (uint32_t) (uintptr_t) window;
	b->s->instance       = b->instance;
	b->s->dpi            = dpi_awareness ();

	/* it never stays alone, however this program ends */
	JOBOBJECT_EXTENDED_LIMIT_INFORMATION limit;
	memset (&limit, 0, sizeof (limit));
	limit.BasicLimitInformation.LimitFlags = JOB_OBJECT_LIMIT_KILL_ON_JOB_CLOSE | JOB_OBJECT_LIMIT_SILENT_BREAKAWAY_OK;
	SetInformationJobObject (b->job, JobObjectExtendedLimitInformation, &limit, sizeof (limit));

	const size_t size = wcslen (host) + wcslen (name) + wcslen ((wchar_t*) dll) + 16;
	line              = (wchar_t*) malloc (size * sizeof (wchar_t));
	swprintf (line, size, L"\"%ls\" %ls \"%ls\"", host, name, (wchar_t*) dll);
	g_free (dll);
	memset (&si, 0, sizeof (si));
	si.cb       = sizeof (si);
	const int ok = CreateProcessW (host, line, NULL, NULL, FALSE, CREATE_SUSPENDED, NULL, NULL, &si, &pi);
	free (line);
	if (!ok) {
		fprintf (stderr, "VST32: cannot start the host (%lu)\n", GetLastError ());
		end (b);
		return NULL;
	}
	b->process = pi.hProcess;
	AssignProcessToJobObject (b->job, pi.hProcess);
	ResumeThread (pi.hThread);
	CloseHandle (pi.hThread);

	/* some ask things to the user while they open: no limit but its end */
	HANDLE h[2] = { b->answer, b->process };
	if (wait_for (2, h, INFINITE) != WAIT_OBJECT_0 || b->s->loaded != 1 || b->s->inputs > VST32_CHANNELS || b->s->outputs > VST32_CHANNELS) {
		fprintf (stderr, "VST32: %s could not be opened\n", path);
		b->dead = 1;
		end (b);
		return NULL;
	}
	b->effect.magic            = kEffectMagic;
	b->effect.dispatcher       = dispatcher;
	b->effect.process          = process;
	b->effect.processReplacing = process;
	b->effect.setParameter     = set_parameter;
	b->effect.getParameter     = get_parameter;
	b->effect.unkown_float     = 1.f;
	refresh (b);
	return &b->effect;
}
