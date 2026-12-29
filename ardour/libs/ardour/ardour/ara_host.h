/*
 * OpenLogic: plug-ins with ARA (Audio Random Access), as Melodyne.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#ifndef _ardour_ara_host_h_
#define _ardour_ara_host_h_

#include <functional>
#include <list>
#include <memory>
#include <string>
#include <vector>

#include "ardour/libardour_visibility.h"
#include "ardour/types.h"

class XMLNode;

namespace Steinberg {
class FUnknown;
}

namespace ARDOUR {

class ARADocument;
class AudioTrack;
class Region;
class Session;
class SessionObject;

/** One plug-in with ARA, in one track.
 *
 * Instead of the sound that comes to it, it is given the regions of the track:
 * it reads their files by itself, and what it plays takes their place.
 *
 * All but adjust (), passes_through (), state () and bury () is for the thread of the interface. */
class LIBARDOUR_API ARAPlugin
{
public:
	/** Runs what it is given while the plug-in does not process. The second
	 * parameter says whether it has to be deactivated too. */
	typedef std::function<void (std::function<void ()>, bool)> Pause;

	/** @p component goes to ARA for good, which has to be done before it is
	 * activated or given its state. Null if it has no ARA */
	static std::shared_ptr<ARAPlugin> bind (Session&, Steinberg::FUnknown* component, Pause);

	/** the regions chosen in the project, for the windows of the plug-ins */
	static void select (Session&, std::list<std::shared_ptr<Region> > const&);

	~ARAPlugin ();

	void set_owner (SessionObject*);

	/** its window has just been opened */
	void shown ();

	/** The end: @p gone destroys the plug-in itself. ARA wants it in the thread of
	 * the interface; if this is another one, it is done there a little later */
	static void bury (std::shared_ptr<ARAPlugin>, std::function<void ()> gone);

	XMLNode* state () const;
	void     set_state (XMLNode const&);

	/** what comes from an input is heard as it is */
	bool passes_through () const;

	/** Gain and fades of the regions, on what the plug-in has played */
	void adjust (float** outs, uint32_t n_outs, samplepos_t start, pframes_t n) const;

private:
	friend class ARADocument;
	struct Impl;

	ARAPlugin ();
	void unbind ();
	ARAPlugin (ARAPlugin const&) = delete;

	std::unique_ptr<Impl> _i;
};

} // namespace ARDOUR

#endif
