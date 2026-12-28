/*
 * OpenLogic - VST2 plug-ins of 32 bits, from the side of the program
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef _openlogic_vst32_h_
#define _openlogic_vst32_h_

#include "ardour/vestige/vestige.h"

#ifdef __cplusplus
extern "C" {
#endif

/** from the thread of the interface, before any plug-in */
void vst32_init (void);
/** a DLL of 32 bits, and the program that can open it is there */
int vst32_can_load (const char* path);
/** opens the plug-in in a process of its own. It is freed by effClose */
AEffect* vst32_new (const char* path, audioMasterCallback amc);

#ifdef __cplusplus
}
#endif

#endif
