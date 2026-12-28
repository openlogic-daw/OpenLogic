/*
 * OpenLogic - VST2 plug-ins of 32 bits
 *
 * What the program (64 bits) and openlogic-vst32.exe (32 bits), that has the
 * plug-in, share. Only types that are the same in both.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef _openlogic_vst32_protocol_h_
#define _openlogic_vst32_protocol_h_

#include <stdint.h>

#define VST32_VERSION  1
#define VST32_CHANNELS 64
#define VST32_BLOCK    8192
#define VST32_SLOTS    64
#define VST32_DATA     4096
#define VST32_MIDI     4096
#define VST32_QUEUE    1024

/* sent from one window to the other: wParam is the slot, lParam the instance of the program */
#define VST32_CALL (WM_APP + 71)

/* what is in the data of a slot */
enum { Vst32Nothing = 0, Vst32Text, Vst32Bytes, Vst32Chunk };
/* what is asked to the thread of the sound */
enum { Vst32Process = 1, Vst32Set, Vst32Get, Vst32Quit };

/** a call, in either direction */
typedef struct {
	volatile int32_t busy;
	volatile int32_t done;
	int32_t          opcode;
	int32_t          index;
	int64_t          value;
	int64_t          result;
	float            opt;
	int32_t          kind;
	int32_t          back; /**< what comes back in the data */
	uint32_t         size; /**< of the data, or of the chunk */
	char             data[VST32_DATA];
} Vst32Slot;

typedef struct {
	int32_t type, bytes, delta, flags, length, offset;
	uint8_t midi[4];
	uint8_t rest[4];
} Vst32Midi;

/** what the plug-in says while it makes sound: it is told after the block */
typedef struct {
	int32_t   opcode;
	int32_t   index;
	float     opt;
	Vst32Midi midi;
} Vst32Said;

typedef struct {
	double  position, rate, nanoseconds, ppq, tempo, bar, cycle_start, cycle_end;
	int32_t numerator, denominator, smpte, frame_rate, next_clock, flags;
} Vst32Time;

typedef struct {
	int32_t version;
	/* who is who */
	uint32_t program_window; /**< a window handle has 32 bits in both */
	uint32_t host_window;
	int32_t  instance;
	int32_t  dpi; /**< DPI_AWARENESS of the program */
	int32_t  loaded; /**< 1: there is a plug-in, 2: it could not be loaded */

	/* of the AEffect, after each call */
	volatile int32_t programs, params, inputs, outputs, flags, delay, id, plugin_version;

	Vst32Slot slot[VST32_SLOTS];

	/* the sound */
	int32_t   what, index;
	float     number;
	int32_t   frames;
	int32_t   n_midi, n_said;
	int32_t   has_time;
	int32_t   pad;
	Vst32Time time;
	Vst32Midi midi[VST32_MIDI];
	Vst32Said said[VST32_QUEUE];
	float     in[VST32_CHANNELS][VST32_BLOCK];
	float     out[VST32_CHANNELS][VST32_BLOCK];
} Vst32Shared;

/* both compilers must agree */
typedef char vst32_check_slot[sizeof (Vst32Slot) == 48 + VST32_DATA ? 1 : -1];
typedef char vst32_check_midi[sizeof (Vst32Midi) == 32 ? 1 : -1];
typedef char vst32_check_time[sizeof (Vst32Time) == 88 ? 1 : -1];
typedef char vst32_check_said[sizeof (Vst32Said) == 44 ? 1 : -1];

#endif
