/*
 * OpenLogic - the window of our VST3 plug-ins
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#pragma once

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>

#include "vst3.h"

#include "plugin.h"

namespace OL {

/** the controls, as the window sees them. What moves is 0..1 */
class Values
{
public:
	virtual ~Values () {}
	virtual double get (int) const    = 0;
	virtual double unit01 (int) const = 0;
	virtual double light (int) const  = 0;
	virtual void   begin (int)        = 0;
	virtual void   set (int, double)  = 0;
	virtual void   end (int)          = 0;
	virtual void   hold ()            = 0;
	virtual void   let_go ()          = 0;
};

Steinberg::IPlugView* make_view (Values*);

} // namespace OL
