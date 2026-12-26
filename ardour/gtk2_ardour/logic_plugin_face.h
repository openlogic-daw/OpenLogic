/*
 * OpenLogic - what the windows of our own plug-ins have in common
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#pragma once

#include "ardour/automation_control.h"
#include "ardour/plugin_insert.h"
#include "ardour/session.h"

#include "logic_menus.h"
#include "logic_plugins.h"

namespace Logic {

class PluginControls::Face : public Area
{
public:
	Face (std::shared_ptr<ARDOUR::PlugInsertBase> p, double w, double h) : Area (w, h), _pib (p), _state (0) {}

	void poll ()
	{
		std::shared_ptr<ARDOUR::PluginInsert> pi = std::dynamic_pointer_cast<ARDOUR::PluginInsert> (_pib);
		size_t                        h  = pi && pi->enabled ();
		for (auto const& c : _all) {
			mix (h, c->get_value ());
		}
		measure (h);
		if (h != _state) {
			_state = h;
			queue_draw ();
		}
	}

protected:
	/** adds to the state what else is painted */
	virtual void measure (size_t&) {}
	/** switched off: grey and darker, like .apagado in the mock-up */
	void veil (cairo_t* cr, double w, double h)
	{
		std::shared_ptr<ARDOUR::PluginInsert> pi = std::dynamic_pointer_cast<ARDOUR::PluginInsert> (_pib);
		if (pi && !pi->enabled ()) {
			cairo_save (cr);
			cairo_set_operator (cr, CAIRO_OPERATOR_HSL_SATURATION);
			fill_rect (cr, 0, 0, w, h, 0x808080ff);
			cairo_restore (cr);
			fill_rect (cr, 0, 0, w, h, 0x00000066);
		}
	}
	void touch (Control c, bool yn)
	{
		const Temporal::timepos_t now (c->session ().transport_sample ());
		yn ? c->start_touch (now) : c->stop_touch (now);
	}

	std::shared_ptr<ARDOUR::PlugInsertBase> _pib;
	std::vector<Control>            _all;
	size_t                          _state;
};

} // namespace Logic
