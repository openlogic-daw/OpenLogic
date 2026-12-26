/*
 * Copyright (C) 2016 Paul Davis <paul@linuxaudiosystems.com>
 * Copyright (C) 2019 Robin Gareus <robin@gareus.org>
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License along
 * with this program; if not, write to the Free Software Foundation, Inc.,
 * 51 Franklin Street, Fifth Floor, Boston, MA 02110-1301 USA.
 */

#include <limits.h>

#include "ardour/meter.h"
#include "ardour/logmeter.h"
#include "ardour/rc_configuration.h"

#include <gtkmm2ext/utils.h>
#include <gtkmm2ext/gui_thread.h>

#include "pbd/fastlog.h"
#include "pbd/i18n.h"

#include "canvas/box.h"
#include "canvas/meter.h"

#include "level_meter.h"
#include "push2.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Gtkmm2ext;
using namespace ArdourSurface;
using namespace ArdourCanvas;

LevelMeter::LevelMeter (Push2& p, Item* parent, int len, Meter::Orientation o)
	: Container (parent)
	, _p2 (p)
	, _meter (0)
	, _meter_orientation(o)
	, _regular_meter_width (6)
	, _meter_length (len)
	, _thin_meter_width(2)
	, _max_peak (minus_infinity())
	, _visible_meter_type (MeterType(0))
	, _midi_count (0)
	, _meter_count (0)
	, _max_visible_meters (0)
{
	Config->ParameterChanged.connect (_parameter_connection, invalidator(*this), std::bind (&LevelMeter::parameter_changed, this, _1), &_p2);

	if (_meter_orientation == Meter::Vertical) {
		_meter_packer = new HBox (this);
	} else {
		_meter_packer = new VBox (this);
	}

	_meter_packer->set_collapse_on_hide (true);
}

LevelMeter::~LevelMeter ()
{
	_configuration_connection.disconnect();
	_meter_type_connection.disconnect();
	_parameter_connection.disconnect();
	for (std::vector<MeterInfo>::iterator i = _meters.begin(); i != _meters.end(); ++i) {
		delete (*i).meter;
	}
	_meters.clear();
}

void
LevelMeter::set_meter (PeakMeter* meter)
{
	_configuration_connection.disconnect();
	_meter_type_connection.disconnect();

	_meter = meter;

	if (_meter) {
		_meter->ConfigurationChanged.connect (_configuration_connection, invalidator(*this), std::bind (&LevelMeter::configuration_changed, this, _1, _2), &_p2);
		_meter->MeterTypeChanged.connect (_meter_type_connection, invalidator (*this), std::bind (&LevelMeter::meter_type_changed, this, _1), &_p2);
	}

	setup_meters (_meter_length, _regular_meter_width, _thin_meter_width);
}

static float meter_lineup_cfg(MeterLineUp lul, float offset) {
	switch (lul) {
		case MeteringLineUp24:
			return offset + 6.0;
		case MeteringLineUp20:
			return offset + 2.0;
		case MeteringLineUp18:
			return offset;
		case MeteringLineUp15:
			return offset - 3.0;
		default:
			break;
	}
	return offset;
}

static float meter_lineup(float offset) {
	return meter_lineup_cfg (MeteringLineUp24, offset);
	//return meter_lineup_cfg (UIConfiguration::instance().get_meter_line_up_level(), offset);
}

static float vu_standard() {
	return 0;
}

float
LevelMeter::update_meters ()
{
	std::vector<MeterInfo>::iterator i;
	uint32_t n;

	if (!_meter) {
		return 0.0f;
	}

	uint32_t nmidi = _meter->input_streams().n_midi();

	for (n = 0, i = _meters.begin(); i != _meters.end(); ++i, ++n) {
		if ((*i).packed) {
			const float mpeak = _meter->meter_level(n, MeterMaxPeak);
			if (mpeak > (*i).max_peak) {
				(*i).max_peak = mpeak;
				//(*i).meter->set_highlight(mpeak >= UIConfiguration::instance().get_meter_peak());
				(*i).meter->set_highlight (mpeak >= 2.0);
			}
			if (mpeak > _max_peak) {
				_max_peak = mpeak;
			}

			if (n < nmidi) {
				(*i).meter->set (_meter->meter_level (n, MeterPeak));
			} else {
				MeterType meter_type = _meter->meter_type ();
				const float peak = _meter->meter_level (n, meter_type);
				if (meter_type == MeterPeak) {
					(*i).meter->set (log_meter (peak));
				} else if (meter_type == MeterPeak0dB) {
					(*i).meter->set (log_meter0dB (peak));
				} else if (meter_type == MeterIEC1NOR) {
					(*i).meter->set (meter_deflect_nordic (peak + meter_lineup(0)));
				} else if (meter_type == MeterIEC1DIN) {
					// (*i).meter->set (meter_deflect_din (peak + meter_lineup_cfg(UIConfiguration::instance().get_meter_line_up_din(), 3.0)));
				} else if (meter_type == MeterIEC2BBC || meter_type == MeterIEC2EBU) {
					(*i).meter->set (meter_deflect_ppm (peak + meter_lineup(0)));
				} else if (meter_type == MeterVU) {
					(*i).meter->set (meter_deflect_vu (peak + vu_standard() + meter_lineup(0)));
				} else if (meter_type == MeterK12) {
					(*i).meter->set (meter_deflect_k (peak, 12), meter_deflect_k(_meter->meter_level(n, MeterPeak), 12));
				} else if (meter_type == MeterK14) {
					(*i).meter->set (meter_deflect_k (peak, 14), meter_deflect_k(_meter->meter_level(n, MeterPeak), 14));
				} else if (meter_type == MeterK20) {
					(*i).meter->set (meter_deflect_k (peak, 20), meter_deflect_k(_meter->meter_level(n, MeterPeak), 20));
				} else { // RMS
					(*i).meter->set (log_meter (peak), log_meter(_meter->meter_level(n, MeterPeak)));
				}
			}
		}
	}

	return _max_peak;
}

void
LevelMeter::parameter_changed (std::string p)
{
	if (p == "meter-hold") {
		std::vector<MeterInfo>::iterator i;

		for (i = _meters.begin(); i != _meters.end(); ++i) {
			//(*i).meter->set_hold_count ((uint32_t) floor(UIConfiguration::instance().get_meter_hold()));
			(*i).meter->set_hold_count (20);
		}
	}
	else if (p == "meter-line-up-level") {
		setup_meters (_meter_length, _regular_meter_width, _thin_meter_width);
	}
	else if (p == "meter-style-led") {
		setup_meters (_meter_length, _regular_meter_width, _thin_meter_width);
	}
	else if (p == "meter-peak") {
		std::vector<MeterInfo>::iterator i;

		for (i = _meters.begin(); i != _meters.end(); ++i) {
			(*i).max_peak = minus_infinity();
		}
	}
}

void
LevelMeter::configuration_changed (ChanCount /*in*/, ChanCount /*out*/)
{
	setup_meters (_meter_length, _regular_meter_width, _thin_meter_width);
}

void
LevelMeter::meter_type_changed (MeterType t)
{
	setup_meters (_meter_length, _regular_meter_width, _thin_meter_width);
}

void
LevelMeter::hide_all_meters ()
{
	for (std::vector<MeterInfo>::iterator i = _meters.begin(); i != _meters.end(); ++i) {
		if ((*i).packed) {
			_meter_packer->remove ((*i).meter);
			(*i).packed = false;
		}
	}
	_meter_count = 0;
}

void
LevelMeter::set_max_audio_meter_count (uint32_t cnt)
{
	if (cnt == _max_visible_meters) {
		return;
	}

	_max_visible_meters = cnt;
	setup_meters (_meter_length, _regular_meter_width, _thin_meter_width);
}

void
LevelMeter::setup_meters (int len, int initial_width, int thin_width)
{
	if (!_meter) {
		hide_all_meters ();
		return; /* do it later or never */
	}

	MeterType meter_type = _meter->meter_type ();
	uint32_t nmidi = _meter->input_streams().n_midi();
	uint32_t nmeters = _meter->input_streams().n_total();
	_regular_meter_width = initial_width;
	_thin_meter_width = thin_width;
	_meter_length = len;

	guint16 width;

	if (nmeters == 0) {
		hide_all_meters ();
		return;
	}

	if (nmeters <= 2) {
		width = _regular_meter_width;
	} else {
		width = _thin_meter_width;
	}

	if (_meters.size() > 0
	    && nmidi == _midi_count
	    && nmeters == _meter_count
	    && _meters[0].width == width
	    && _meters[0].length == len
	    && meter_type == _visible_meter_type) {
		return;
	}

	double total_width = 0.;
	double total_height = 0.;

	hide_all_meters ();
	while (_meters.size() < nmeters) {
		_meters.push_back (MeterInfo());
	}

	for (int32_t n = nmeters-1; nmeters && n >= 0 ; --n) {
		if (_meters[n].width != width || _meters[n].length != len || meter_type != _visible_meter_type || nmidi != _midi_count) {
			bool hl = _meters[n].meter ? _meters[n].meter->get_highlight() : false;
			_meters[n].packed = false;
			delete _meters[n].meter;
			_meters[n].meter = new Meter (this->canvas(), 32, width, _meter_orientation, len);
			_meters[n].meter->set_highlight(hl);
			_meters[n].width = width;
			_meters[n].length = len;
		}

		_meter_packer->add (_meters[n].meter);
		_meters[n].packed = true;

		total_width += _meters[n].width;
		total_height += _meters[n].length;

		if (_max_visible_meters == 0 || (uint32_t) n < _max_visible_meters + nmidi) {
			_meters[n].meter->show ();
		} else {
			_meters[n].meter->hide ();
		}
	}

	_meter_packer->set (ArdourCanvas::Rect (0., 0., total_width, total_height));
	_meter_packer->size_allocate (_meter_packer->get());

	_visible_meter_type = meter_type;
	_midi_count = nmidi;
	_meter_count = nmeters;
}

void LevelMeter::clear_meters (bool reset_highlight)
{
	for (std::vector<MeterInfo>::iterator i = _meters.begin(); i < _meters.end(); ++i) {
		(*i).meter->clear();
		(*i).max_peak = minus_infinity();
		if (reset_highlight)
			(*i).meter->set_highlight(false);
	}
	_max_peak = minus_infinity();
}

void LevelMeter::hide_meters ()
{
	hide_all_meters();
}
