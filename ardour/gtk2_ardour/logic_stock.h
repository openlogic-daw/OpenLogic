/*
 * OpenLogic - the plug-ins of Logic Pro that OpenLogic has too
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include <functional>
#include <memory>
#include <string>
#include <vector>

#include "ardour/types.h"

#include "logic_project_file.h"

namespace ARDOUR {
class AutomationControl;
class PluginInsert;
class Processor;
}

namespace Logic {

/** One that comes with OpenLogic, and not another with the same name */
bool is_stock (ARDOUR::PluginInfoPtr const&);
/** That of OpenLogic for one that comes with Logic. Nothing if there is none, or if @p p is of somebody else */
ARDOUR::PluginInfoPtr stock_plugin (ProjectFile::Plugin const& p, bool instrument);

enum StockSettings { NoSettings, SomeSettings, AllSettings };
/** Gives it what was written in Logic. @return how much of it is understood */
StockSettings load_stock (std::shared_ptr<ARDOUR::PluginInsert>, ProjectFile::Plugin const&);
/** What has been changed here goes to the settings of Logic */
void save_stock (std::shared_ptr<ARDOUR::PluginInsert>, ProjectFile::Plugin&);
/** The control for the number @p n of the automation of Logic. @p to: from 0..1, as it is there, to its value */
std::shared_ptr<ARDOUR::AutomationControl> stock_control (std::shared_ptr<ARDOUR::PluginInsert>, std::string const& name, int n, std::function<double (double)>& to);

} // namespace Logic
