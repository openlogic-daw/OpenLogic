/*
 * OpenLogic - File, Import: MusicXML and Final Cut Pro XML
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <atomic>
#include <cmath>
#include <cstdlib>
#include <cstring>
#include <map>
#include <thread>

#include <windows.h>
#include <shobjidl.h>
#undef near
#undef far

#include <ydk/gdkwin32.h>
#include <glib/gstdio.h>
#include <glibmm/convert.h>
#include <glibmm/fileutils.h>
#include <glibmm/miscutils.h>
#include <ytkmm/main.h>
#include <ytkmm/window.h>

#include "pbd/basename.h"
#include "pbd/file_archive.h"
#include "pbd/file_utils.h"
#include "pbd/xml++.h"

#include "ardour/audio_track.h"
#include "ardour/audioregion.h"
#include "ardour/import_status.h"
#include "ardour/midi_model.h"
#include "ardour/midi_region.h"
#include "ardour/midi_track.h"
#include "ardour/playlist.h"
#include "ardour/region_factory.h"
#include "ardour/session.h"
#include "ardour/source.h"
#include "ardour/source_factory.h"

#include "ardour_ui.h"
#include "editor.h"
#include "logic_dialogs.h"
#include "midi_time_axis.h"

#include "pbd/i18n.h"

using namespace ARDOUR;
using namespace PBD;
using namespace Temporal;

namespace Logic {

/** The Finder of the user (WacOS), a program of its own beside OpenLogic: it
 * is asked for a file by its command line and leaves the answer in another.
 * @return false if it is not there */
static bool
ask_finder (FileWindow what, std::wstring const& title, std::wstring const& patterns, std::wstring const& folder, std::wstring const& name, HWND owner, std::vector<std::wstring>& chosen)
{
	std::vector<wchar_t> me (32768, 0);
	GetModuleFileNameW (0, me.data (), me.size ());
	std::wstring home (me.data ());
	home = home.substr (0, home.find_last_of (L'\\')) + L"\\Finder";
	const std::wstring exe = home + L"\\WacOSFinder.exe";
	if (GetFileAttributesW (exe.c_str ()) == INVALID_FILE_ATTRIBUTES) {
		return false;
	}

	/* backslashes before a quote are doubled: "D:\\" */
	auto q = [] (std::wstring const& w) {
		std::wstring o = L"\"";
		size_t       n = 0;
		for (wchar_t c : w) {
			if (c == L'\\') {
				++n;
				continue;
			}
			o.append (c == L'"' ? n * 2 + 1 : n, L'\\');
			n = 0;
			o += c;
		}
		o.append (n * 2, L'\\');
		return o + L"\"";
	};

	wchar_t temp[MAX_PATH], answer[MAX_PATH];
	GetTempPathW (MAX_PATH, temp);
	if (!GetTempFileNameW (temp, L"olf", 0, answer)) {
		return false;
	}
	std::wstring cmd = q (exe) + L" " + (folder.empty () ? L"shell:Personal" : q (folder)) + L" --lista --escolher " + (what == ChooseFolder ? L"pasta" : what == SaveFile ? L"salvar" : L"abrir");
	if (what == OpenFiles) {
		cmd += L" --multi";
	}
	if (!patterns.empty ()) {
		cmd += L" --tipos " + q (title + L"|" + patterns) + L" --tipo 0";
	}
	if (!name.empty ()) {
		cmd += L" --nome " + q (name);
	}
	cmd += L" --resultado " + q (answer);
	if (owner) {
		cmd += L" --pai " + std::to_wstring ((ULONG_PTR) owner);
	}

	/* its settings are those of the folder Finder: in English and dark,
	 * whatever the user has for the rest of WacOS */
	std::wstring env;
	if (wchar_t* all = GetEnvironmentStringsW ()) {
		for (wchar_t* e = all; *e; e += wcslen (e) + 1) {
			if (_wcsnicmp (e, L"APPDATA=", 8)) {
				env.append (e, wcslen (e) + 1);
			}
		}
		FreeEnvironmentStringsW (all);
	}
	env += L"APPDATA=" + home + L"\\config";
	env.push_back (0);
	env.push_back (0);

	STARTUPINFOW si;
	memset (&si, 0, sizeof (si));
	si.cb = sizeof (si);
	PROCESS_INFORMATION  pi;
	std::vector<wchar_t> line (cmd.begin (), cmd.end ());
	line.push_back (0);
	if (!CreateProcessW (exe.c_str (), line.data (), 0, 0, FALSE, CREATE_UNICODE_ENVIRONMENT, &env[0], home.c_str (), &si, &pi)) {
		DeleteFileW (answer);
		return false;
	}
	AllowSetForegroundWindow (pi.dwProcessId);
	WaitForSingleObject (pi.hProcess, INFINITE);
	DWORD code = 1;
	GetExitCodeProcess (pi.hProcess, &code);
	CloseHandle (pi.hThread);
	CloseHandle (pi.hProcess);

	FILE* f = code == 0 ? _wfopen (answer, L"r, ccs=UTF-8") : 0;
	if (f) {
		std::vector<wchar_t> l (32768, 0);
		while (fgetws (l.data (), l.size (), f)) {
			std::wstring w (l.data ());
			while (!w.empty () && (w.back () == L'\n' || w.back () == L'\r')) {
				w.pop_back ();
			}
			if (!w.empty () && w.compare (0, 5, L"tipo=")) {
				chosen.push_back (w);
			}
		}
		fclose (f);
	}
	DeleteFileW (answer);
	return true;
}

/** The Finder, or the file window of the system without it. It has its own
 * thread: meanwhile the playhead and the meters go on */
std::vector<std::string>
ask_files (FileWindow what, std::string const& title, std::string const& patterns, std::string const& folder, std::string const& name)
{
	auto wide = [] (std::string const& u) {
		gunichar2*   w = g_utf8_to_utf16 (u.c_str (), -1, 0, 0, 0);
		std::wstring r (w ? (wchar_t const*) w : L"");
		g_free (w);
		return r;
	};
	auto utf8 = [] (wchar_t const* w) {
		char*       u = g_utf16_to_utf8 ((gunichar2 const*) w, -1, 0, 0, 0);
		std::string r = u ? u : "";
		g_free (u);
		return r;
	};

	const std::wstring w_title = wide (title), w_patterns = wide (patterns);
	std::wstring       w_name = wide (name);
	/* a region can have in its name what a file cannot */
	for (wchar_t& c : w_name) {
		c = wcschr (L"\\/:*?\"<>|", c) ? L'-' : c;
	}
	std::wstring       w_folder = wide (folder);
	std::replace (w_folder.begin (), w_folder.end (), L'/', L'\\');

	Gtk::Window* top = Gtk::Main::instance () ? &ARDOUR_UI::instance ()->main_window () : 0;
	for (Gtk::Window* w : Gtk::Window::list_toplevels ()) {
		if (gtk_window_is_active (w->gobj ())) {
			top = w;
		}
	}
	const HWND owner = top && top->get_window () ? (HWND) gdk_win32_drawable_get_handle (GDK_DRAWABLE (top->get_window ()->gobj ())) : 0;

	std::vector<std::string> chosen;
	std::atomic<bool>        ready (false);

	std::thread t ([&] () {
		std::vector<std::wstring> found;
		if (ask_finder (what, w_title, w_patterns, w_folder, w_name, owner, found)) {
			for (std::wstring const& f : found) {
				/* a whole path written as the name comes after that of the folder */
				size_t from = what == SaveFile ? f.rfind (L":\\") : std::wstring::npos;
				if (from == std::wstring::npos || from < 3 || f[from - 2] != L'\\') {
					from = 1;
				}
				chosen.push_back (utf8 (f.c_str () + from - 1));
			}
			ready = true;
			return;
		}
		const HRESULT com = CoInitializeEx (0, COINIT_APARTMENTTHREADED | COINIT_DISABLE_OLE1DDE);
		IFileDialog*  d   = 0;
		if (SUCCEEDED (CoCreateInstance (what == SaveFile ? CLSID_FileSaveDialog : CLSID_FileOpenDialog, 0, CLSCTX_INPROC_SERVER, what == SaveFile ? IID_IFileSaveDialog : IID_IFileOpenDialog, (void**) &d))) {
			DWORD o = 0;
			d->GetOptions (&o);
			o |= FOS_FORCEFILESYSTEM | FOS_NOCHANGEDIR;
			o |= what == ChooseFolder ? FOS_PICKFOLDERS : what == OpenFiles ? FOS_ALLOWMULTISELECT : 0;
			d->SetOptions (o);
			d->SetTitle (w_title.c_str ());
			if (!w_patterns.empty ()) {
				const COMDLG_FILTERSPEC f = { w_title.c_str (), w_patterns.c_str () };
				d->SetFileTypes (1, &f);
			}
			if (!w_name.empty ()) {
				d->SetFileName (w_name.c_str ());
			}
			IShellItem* at = 0;
			if (!w_folder.empty () && SUCCEEDED (SHCreateItemFromParsingName (w_folder.c_str (), 0, IID_IShellItem, (void**) &at))) {
				d->SetFolder (at);
				at->Release ();
			}
			auto take = [&] (IShellItem* i) {
				wchar_t* p = 0;
				if (i && SUCCEEDED (i->GetDisplayName (SIGDN_FILESYSPATH, &p))) {
					chosen.push_back (utf8 (p));
					CoTaskMemFree (p);
				}
			};
			if (SUCCEEDED (d->Show (owner))) {
				IShellItemArray* all = 0;
				IShellItem*      one = 0;
				if (what == OpenFiles && SUCCEEDED (static_cast<IFileOpenDialog*> (d)->GetResults (&all))) {
					DWORD n = 0;
					all->GetCount (&n);
					for (DWORD k = 0; k < n; ++k) {
						if (SUCCEEDED (all->GetItemAt (k, &one))) {
							take (one);
							one->Release ();
						}
					}
					all->Release ();
				} else if (what != OpenFiles && SUCCEEDED (d->GetResult (&one))) {
					take (one);
					one->Release ();
				}
			}
			d->Release ();
		}
		if (SUCCEEDED (com)) {
			CoUninitialize ();
		}
		ready = true;
	});

	/* a loop of its own, with the windows of OpenLogic deaf to the user */
	Gtk::Window     deaf (Gtk::WINDOW_POPUP);
	gtk_grab_add (GTK_WIDGET (deaf.gobj ()));
	sigc::connection c = Glib::signal_timeout ().connect ([&ready] () {
		if (ready) {
			Gtk::Main::quit ();
			return false;
		}
		return true;
	}, 15);
	Gtk::Main::run ();
	c.disconnect ();
	gtk_grab_remove (GTK_WIDGET (deaf.gobj ()));
	t.join ();
	if (owner) {
		SetForegroundWindow (owner);
	}
	return chosen;
}

namespace {

/** @p patterns as "*.xml;*.mxl" */
std::string
ask_file (std::string const& title, std::string const& patterns)
{
	const std::vector<std::string> f = ask_files (OpenFile, title, patterns);
	return f.empty () ? "" : f.front ();
}

std::string
words (XMLNode const& n, char const* child)
{
	XMLNode* c = n.child (child);
	return c ? c->child_content () : std::string ();
}

double
number (XMLNode const& n, char const* child, double otherwise = 0)
{
	const std::string s = words (n, child);
	return s.empty () ? otherwise : g_ascii_strtod (s.c_str (), 0);
}

std::string
attribute (XMLNode const& n, char const* name)
{
	XMLProperty const* p = n.property (name);
	return p ? p->value () : std::string ();
}

/* ---- MusicXML ---- */

struct Note {
	double at, length; ///< quarters
	int    pitch, velocity, channel;
};

struct Part {
	std::string       name;
	std::vector<Note> notes;
	double            length = 0;
};

struct SheetMusic {
	std::vector<Part> parts;
	double            tempo = 0;
	int               num = 0, den = 0;
	bool              has_key = false, minor = false;
	int               fifths = 0;
};

void
read_part (XMLNode const& x, Part& part, SheetMusic& score)
{
	double                     divisions = 1, now = 0, last = 0;
	int                        velocity = 80, transpose = 0;
	std::map<int, size_t>      tied; ///< pitch and voice, the note that goes on
	for (XMLNode const* m : x.children ("measure")) {
		double end = now;
		for (XMLNode const* n : m->children ()) {
			const std::string& k = n->name ();
			if (k == "attributes") {
				divisions = std::max (1., number (*n, "divisions", divisions));
				if (XMLNode* t = n->child ("time")) {
					if (!score.num) {
						score.num = number (*t, "beats");
						score.den = number (*t, "beat-type");
					}
				}
				if (XMLNode* t = n->child ("key")) {
					if (!score.has_key) {
						score.has_key = true;
						score.fifths  = number (*t, "fifths");
						score.minor   = words (*t, "mode") == "minor";
					}
				}
				if (XMLNode* t = n->child ("transpose")) {
					transpose = number (*t, "chromatic") + 12 * number (*t, "octave-change");
				}
			} else if (k == "backup") {
				now = std::max (0., now - number (*n, "duration") / divisions);
			} else if (k == "forward") {
				now += number (*n, "duration") / divisions;
			} else if (k == "sound" || k == "direction") {
				XMLNode const* s = k == "sound" ? n : n->child ("sound");
				if (s) {
					const std::string t = attribute (*s, "tempo"), d = attribute (*s, "dynamics");
					if (!t.empty () && score.tempo <= 0) {
						score.tempo = g_ascii_strtod (t.c_str (), 0);
					}
					if (!d.empty ()) {
						/* per cent of a forte, 90 */
						velocity = std::max (1, std::min (127, (int) lrint (g_ascii_strtod (d.c_str (), 0) * .9)));
					}
				}
			} else if (k == "note") {
				if (n->child ("grace")) {
					continue;
				}
				const double length = number (*n, "duration") / divisions;
				const double at     = n->child ("chord") ? last : now;
				if (!n->child ("chord")) {
					last = now;
					now += length;
				}
				XMLNode* p = n->child ("pitch");
				XMLNode* u = n->child ("unpitched");
				int      pitch;
				if (p) {
					static int const semitones[] = { 9, 11, 0, 2, 4, 5, 7 }; /* A to G */
					const std::string step = words (*p, "step");
					if (step.empty () || step[0] < 'A' || step[0] > 'G') {
						continue;
					}
					pitch = 12 * (number (*p, "octave") + 1) + semitones[step[0] - 'A'] + lrint (number (*p, "alter")) + transpose;
				} else if (u) {
					pitch = 38;
				} else {
					continue; /* a rest */
				}
				if (pitch < 0 || pitch > 127 || length <= 0) {
					continue;
				}
				bool start = false, stop = false;
				for (XMLNode const* t : n->children ("tie")) {
					start = start || attribute (*t, "type") == "start";
					stop  = stop || attribute (*t, "type") == "stop";
				}
				const int id = pitch + 128 * (int) number (*n, "voice", 1);
				auto      t  = tied.find (id);
				if (stop && t != tied.end ()) {
					part.notes[t->second].length += length;
				} else {
					part.notes.push_back ({ at, length, pitch, velocity, u ? 9 : 0 });
					t = tied.insert (std::make_pair (id, 0)).first;
					t->second = part.notes.size () - 1;
				}
				if (!start) {
					tied.erase (t);
				}
			}
			end = std::max (end, now);
		}
		now = end;
	}
	part.length = now;
}

/** an .mxl is a zip with the score inside */
std::string
unpacked (std::string const& path, std::string& dir)
{
	char* tmp = g_dir_make_tmp ("musicxml-XXXXXX", 0);
	if (!tmp) {
		return "";
	}
	dir = tmp;
	g_free (tmp);
	FileArchive a (path);
	if (a.inflate (dir)) {
		return "";
	}
	XMLTree c;
	if (c.read (Glib::build_filename (dir, "META-INF", "container.xml")) && c.root ()) {
		if (XMLNode* r = c.root ()->child ("rootfiles")) {
			if (XMLNode* f = r->child ("rootfile")) {
				const std::string p = Glib::build_filename (dir, attribute (*f, "full-path"));
				if (PBD::path_is_within (dir, p) && Glib::file_test (p, Glib::FILE_TEST_IS_REGULAR)) {
					return p;
				}
			}
		}
	}
	return "";
}

/* ---- Final Cut ---- */

/** "1001/30000s", "5s" */
double
seconds (std::string const& s)
{
	char*        end;
	const double a = g_ascii_strtod (s.c_str (), &end);
	if (*end == '/') {
		const double b = g_ascii_strtod (end + 1, 0);
		return b > 0 ? a / b : 0;
	}
	return a;
}

std::string
local_file (std::string const& url)
{
	if (url.compare (0, 5, "file:")) {
		return url;
	}
	/* file://localhost/C:/… is the same as file:///C:/… */
	std::string u = url;
	if (u.compare (0, 17, "file://localhost/") == 0) {
		u.erase (7, 9);
	}
	try {
		return Glib::filename_from_uri (u);
	} catch (...) {
		return "";
	}
}

struct Clip {
	std::string name, file, track;
	double      at, start, length; ///< seconds
	double      gain;              ///< dB
};

struct Asset {
	std::string file;
	double      start;
	bool        audio;
};

struct Cut {
	std::map<std::string, Asset> assets;
	std::vector<Clip>            clips;
};

/** What is in @p x begins at @p at, where its own time is @p zero */
void
read_story (XMLNode const& x, double at, double zero, Cut& cut)
{
	double next = at;
	for (XMLNode const* n : x.children ()) {
		const std::string& k = n->name ();
		if (k != "asset-clip" && k != "clip" && k != "audio" && k != "video" && k != "gap" && k != "spine" && k != "sync-clip" && k != "title" && k != "ref-clip" && k != "mc-clip") {
			continue;
		}
		const std::string offset = attribute (*n, "offset");
		const double      begin  = offset.empty () ? next : at + seconds (offset) - zero;
		const double      length = seconds (attribute (*n, "duration"));
		const double      start  = seconds (attribute (*n, "start"));
		if (k == "spine") {
			/* its clips count from its beginning */
			read_story (*n, begin, 0, cut);
			continue;
		}
		next = begin + length;
		if (attribute (*n, "enabled") == "0") {
			continue;
		}
		auto a = cut.assets.find (attribute (*n, "ref"));
		if ((k == "asset-clip" || k == "audio") && a != cut.assets.end () && a->second.audio && length > 0) {
			Clip c;
			c.name = attribute (*n, "name");
			c.file = a->second.file;
			/* Dialogue, Music, Effects… and the lane */
			std::string role = attribute (*n, "audioRole");
			if (role.empty ()) {
				role = attribute (*n, "role");
			}
			role    = role.empty () ? _("Audio") : role.substr (0, role.find_first_of (".?"));
			role[0] = g_ascii_toupper (role[0]);
			const std::string lane = attribute (*n, "lane");
			c.track  = lane.empty () || lane == "0" ? role : role + " " + lane;
			c.at     = begin;
			c.start  = attribute (*n, "start").empty () ? 0 : std::max (0., start - a->second.start);
			c.length = length;
			c.gain   = 0;
			if (XMLNode* v = n->child ("adjust-volume")) {
				c.gain = g_ascii_strtod (attribute (*v, "amount").c_str (), 0);
			}
			cut.clips.push_back (c);
		}
		/* those that hang from it use its time */
		read_story (*n, begin, start, cut);
	}
}

/** the first one of that name, at any depth */
XMLNode const*
find (XMLNode const& x, char const* name)
{
	if (x.name () == name) {
		return &x;
	}
	for (XMLNode const* n : x.children ()) {
		if (XMLNode const* f = find (*n, name)) {
			return f;
		}
	}
	return 0;
}

bool
read_fcpxml (XMLNode const& root, Cut& cut)
{
	if (XMLNode* r = root.child ("resources")) {
		for (XMLNode const* a : r->children ("asset")) {
			std::string src = attribute (*a, "src");
			if (src.empty ()) {
				if (XMLNode* m = a->child ("media-rep")) {
					src = attribute (*m, "src");
				}
			}
			cut.assets[attribute (*a, "id")] = { local_file (src), seconds (attribute (*a, "start")), attribute (*a, "hasAudio") == "1" };
		}
	}
	XMLNode const* q = find (root, "sequence");
	XMLNode const* s = q ? q->child ("spine") : 0;
	if (s) {
		read_story (*s, 0, 0, cut);
	}
	return s;
}

/** the one of Final Cut Pro 7, that others also write */
bool
read_xmeml (XMLNode const& root, Cut& cut)
{
	XMLNode const* q = find (root, "sequence");
	XMLNode const* m = q ? q->child ("media") : 0;
	XMLNode const* a = m ? m->child ("audio") : 0;
	if (!a) {
		return false;
	}
	auto rate = [] (XMLNode const& n, double otherwise) {
		XMLNode* r = n.child ("rate");
		if (!r) {
			return otherwise;
		}
		const double t = number (*r, "timebase", 25);
		return words (*r, "ntsc") == "TRUE" ? t * 1000 / 1001 : t;
	};
	const double                       fps = rate (*q, 25);
	std::map<std::string, std::string> files; /* it is written whole only once */
	int                                n = 0;
	for (XMLNode const* t : a->children ("track")) {
		++n;
		const XMLNodeList clips = t->children ("clipitem");
		for (XMLNode const* c : clips) {
			std::string file;
			if (XMLNode* f = c->child ("file")) {
				const std::string id = attribute (*f, "id"), url = words (*f, "pathurl");
				if (!url.empty ()) {
					files[id] = local_file (url);
				}
				file = files[id];
			}
			const double in = number (*c, "in"), out = number (*c, "out"), start = number (*c, "start", -1), r = rate (*c, fps);
			if (words (*c, "enabled") == "FALSE" || file.empty () || start < 0 || out <= in) {
				continue;
			}
			cut.clips.push_back ({ words (*c, "name"), file, string_compose (_("Audio %1"), n), start / fps, in / r, (out - in) / r, 0 });
		}
	}
	return true;
}

/** the sources of a file, already in the project */
bool
bring_in (Session& s, std::string const& path, SourceList& to)
{
	ImportStatus st;
	st.clear ();
	st.current                 = 1;
	st.total                   = 1;
	st.freeze                  = false;
	st.quality                 = SrcBest;
	st.replace_existing_source = false;
	st.split_midi_channels     = false;
	st.import_markers          = false;
	st.all_done                = false;
	st.done                    = false;
	st.cancel                  = false;
	st.progress                = 0;
	st.paths.push_back (path);
	s.import_files (st);
	if (st.cancel || st.sources.empty ()) {
		return false;
	}
	to = st.sources;

	/* so that it is in the list of files of the project */
	PropertyList p;
	p.add (ARDOUR::Properties::start, timepos_t (0));
	p.add (ARDOUR::Properties::length, timecnt_t (to[0]->length (), timepos_t (0)));
	p.add (ARDOUR::Properties::name, basename_nosuffix (path));
	p.add (ARDOUR::Properties::layer, 0);
	p.add (ARDOUR::Properties::whole_file, true);
	p.add (ARDOUR::Properties::external, true);
	RegionFactory::create (to, p);
	for (auto const& x : to) {
		SourceFactory::setup_peakfile (x, true);
	}
	return true;
}

} // namespace

void
import_musicxml (Editor& e)
{
	Session* s = e.session ();
	if (!s || !s->writable () || s->actively_recording ()) {
		return;
	}
	const std::string path = ask_file (_("MusicXML"), "*.musicxml;*.mxl;*.xml");
	if (path.empty ()) {
		return;
	}
	std::string dir, file = path;
	if (Glib::ustring (path).lowercase ().find (".mxl") != Glib::ustring::npos) {
		file = unpacked (path, dir);
	}
	XMLTree    t;
	const bool good = !file.empty () && t.read (file) && t.root ();
	if (!dir.empty ()) {
		PBD::remove_directory (dir); /* made by unpacked () */
	}
	if (!good || t.root ()->name () != "score-partwise") {
		notice (good && t.root ()->name () == "score-timewise" ? _("This score is written by measures; only scores written by parts can be opened") : _("This file is not a MusicXML score"));
		return;
	}
	SheetMusic score;
	std::map<std::string, std::string> names;
	if (XMLNode* l = t.root ()->child ("part-list")) {
		for (XMLNode const* p : l->children ("score-part")) {
			names[attribute (*p, "id")] = words (*p, "part-name");
		}
	}
	for (XMLNode const* p : t.root ()->children ("part")) {
		Part part;
		part.name = names[attribute (*p, "id")];
		if (part.name.empty ()) {
			part.name = _("Inst");
		}
		read_part (*p, part, score);
		if (!part.notes.empty ()) {
			score.parts.push_back (part);
		}
	}
	if (score.parts.empty ()) {
		notice (_("The score has no notes"));
		return;
	}

	/* its tempo and signature, only where there was no music yet */
	PublicEditor& pe (e);
	if (s->get_tracks ()->empty ()) {
		if (score.tempo > 0) {
			pe.logic_set_tempo (score.tempo);
		}
		if (score.num > 0 && score.den > 0) {
			pe.logic_set_meter (score.num, score.den);
		}
		if (score.has_key) {
			const int tonic = (((score.fifths * 7) % 12) + 12) % 12;
			if (char const* k = key_name (score.minor ? 12 + (tonic + 9) % 12 : tonic)) {
				pe.logic_set_key (k);
			}
		}
	}
	const TempoMap::SharedPtr map (TempoMap::use ());
	const Beats               from (map->quarters_at (BBT_Argument (map->bbt_at (timepos_t (s->transport_sample ())).round_down_to_bar ())));
	Progress                  progress (_("Importing MusicXML…"));
	uint32_t                  n = 0;
	/* each new track goes below the selected one, which is the one before */
	for (auto p = score.parts.begin (); p != score.parts.end (); ++p) {
		progress.at (++n, score.parts.size ());
		for (auto const& r : create_tracks (e, InstrumentTracks, 1, 0, p->name.c_str ())) {
			MidiTimeAxisView* v = dynamic_cast<MidiTimeAxisView*> (pe.time_axis_view_from_stripable (r));
			if (!v) {
				continue;
			}
			std::shared_ptr<MidiRegion> m = v->add_region (timepos_t (from), timecnt_t (Beats::from_double (p->length), timepos_t (from)), true);
			if (!m || !m->model ()) {
				continue;
			}
			MidiModel::NoteDiffCommand* c = m->model ()->new_note_diff_command (_("import MusicXML"));
			for (auto const& i : p->notes) {
				c->add (std::shared_ptr<Evoral::Note<Beats>> (new Evoral::Note<Beats> (i.channel, Beats::from_double (i.at), Beats::from_double (i.length), i.pitch, i.velocity)));
			}
			m->model ()->apply_diff_command_as_commit (*s, c);
			std::static_pointer_cast<Region> (m)->set_name (r->name ());
		}
	}
	s->set_dirty ();
}

void
import_final_cut (Editor& e)
{
	Session* s = e.session ();
	if (!s || !s->writable () || s->actively_recording ()) {
		return;
	}
	std::string path = ask_file (_("Final Cut Pro XML"), "*.fcpxml;*.fcpxmld;*.xml");
	if (path.empty ()) {
		return;
	}
	if (Glib::file_test (path, Glib::FILE_TEST_IS_DIR)) {
		path = Glib::build_filename (path, "Info.fcpxml");
	}
	XMLTree t;
	Cut     cut;
	if (!t.read (path) || !t.root () || !(t.root ()->name () == "fcpxml" ? read_fcpxml (*t.root (), cut) : t.root ()->name () == "xmeml" && read_xmeml (*t.root (), cut))) {
		notice (_("This file is not a Final Cut Pro XML"));
		return;
	}
	if (cut.clips.empty ()) {
		notice (_("There is no audio in this file"));
		return;
	}

	std::map<std::string, SourceList> have;
	std::vector<std::string>          tracks, lost;
	{
		Progress progress (_("Importing files…"));
		std::vector<std::string> files;
		for (auto const& c : cut.clips) {
			if (std::find (files.begin (), files.end (), c.file) == files.end ()) {
				files.push_back (c.file);
			}
		}
		for (size_t i = 0; i < files.size (); ++i) {
			progress.at (i + 1, files.size ());
			std::string f = files[i];
			if (!Glib::file_test (f, Glib::FILE_TEST_IS_REGULAR)) {
				/* it comes from another computer: next to the XML? */
				const std::string beside = Glib::build_filename (Glib::path_get_dirname (path), Glib::path_get_basename (f));
				f                      = Glib::file_test (beside, Glib::FILE_TEST_IS_REGULAR) ? beside : std::string ();
			}
			SourceList l;
			if (!f.empty () && bring_in (*s, f, l)) {
				have[files[i]] = l;
			} else {
				lost.push_back (Glib::path_get_basename (files[i]));
			}
		}
	}
	for (auto const& c : cut.clips) {
		if (have.count (c.file) && std::find (tracks.begin (), tracks.end (), c.track) == tracks.end ()) {
			tracks.push_back (c.track);
		}
	}
	const double rate = s->nominal_sample_rate ();
	for (auto t = tracks.begin (); t != tracks.end (); ++t) {
		size_t wide = 1;
		for (auto const& c : cut.clips) {
			if (c.track == *t && have.count (c.file)) {
				wide = std::max (wide, have[c.file].size ());
			}
		}
		for (auto const& r : create_tracks (e, AudioTracks, 1, 0, t->c_str (), 0, std::min<size_t> (2, wide))) {
			std::shared_ptr<Playlist> pl = std::dynamic_pointer_cast<Track> (r)->playlist ();
			for (auto const& c : cut.clips) {
				if (c.track != *t || !have.count (c.file)) {
					continue;
				}
				SourceList const& src   = have[c.file];
				const samplepos_t start = llrint (c.start * rate), all = src[0]->length ().samples ();
				const samplecnt_t length = std::min<samplecnt_t> (llrint (c.length * rate), all - start);
				if (length <= 0) {
					continue;
				}
				PropertyList p;
				p.add (ARDOUR::Properties::start, timepos_t (start));
				p.add (ARDOUR::Properties::length, timecnt_t (length));
				p.add (ARDOUR::Properties::name, c.name.empty () ? std::string (basename_nosuffix (c.file)) : c.name);
				p.add (ARDOUR::Properties::layer, 0);
				p.add (ARDOUR::Properties::whole_file, false);
				p.add (ARDOUR::Properties::external, true);
				std::shared_ptr<Region> g = RegionFactory::create (src, p);
				if (c.gain) {
					if (std::shared_ptr<AudioRegion> a = std::dynamic_pointer_cast<AudioRegion> (g)) {
						a->set_scale_amplitude (pow (10., c.gain / 20));
					}
				}
				pl->add_region (g, timepos_t (llrint (std::max (0., c.at) * rate)));
			}
		}
	}
	s->set_dirty ();
	if (!lost.empty ()) {
		std::string l;
		for (size_t i = 0; i < lost.size () && i < 8; ++i) {
			l += "\n" + lost[i];
		}
		ask_buttons (_("Some files could not be opened"), string_compose (_("They are missing, or they are a kind of movie that can not be read here. Their clips have been left out:%1%2"), l, lost.size () > 8 ? "\n…" : ""), { _("OK") }, 0);
	}
}

/** An AAF is a project of its own: this one is closed */
void
import_aaf (Editor&)
{
	const std::string path = ask_file (_("AAF"), "*.aaf");
	if (path.empty ()) {
		return;
	}
	Glib::signal_idle ().connect_once ([path] () {
		std::string dir, name;
		if (ARDOUR_UI::instance ()->new_session_from_aaf (path, Config->get_default_session_parent_dir (), dir, name) < 0) {
			notice (_("The AAF could not be opened. If a project with its name exists already, rename the file"));
		}
	});
}

} // namespace Logic
