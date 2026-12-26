/*
 * Copyright (C) 2022 Robin Gareus <robin@gareus.org>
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

#include "pbd/compose.h"
#include "pbd/error.h"
#include "pbd/file_utils.h"

#include "ardour/filesystem_paths.h"
#include "ardour/zeroconf.h"

#include "pbd/i18n.h"

using namespace ARDOUR;

ZeroConf::ZeroConf (std::string const& type, uint16_t port, std::string const& host)
	: _type (type)
	, _port (port)
	, _host (host)
	, _avahi (NULL)
{
	start ();
}

ZeroConf::~ZeroConf ()
{
	stop ();
}

/* in theory dns_sd API also works on Windows 10+
 * windns.h and dnsapi.dll (mingw does not currently support this),
 * besides we still offer windows 7 compatible binaries.
 *
 * alternatively https://github.com/videolabs/libmicrodns
 * (which will also be handy on Linux, rather than using a shell script)
 */

bool
ZeroConf::start ()
{
	return false;
}

void
ZeroConf::stop ()
{
}
