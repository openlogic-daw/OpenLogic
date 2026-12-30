/*
 * OpenLogic - new versions
 *
 * They are the releases of GitHub. The installer is downloaded while the
 * program is used, and it is only run if it is signed with the key of
 * OpenLogic. The network and the signatures are those of Windows.
 *
 * install.ini, next to bin, says how this copy came: Kind is setup or zip. A
 * copy that was compiled here has none, and never looks by itself.
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <map>
#include <mutex>
#include <sstream>
#include <thread>
#include <vector>

#include <boost/property_tree/json_parser.hpp>
#include <boost/property_tree/ptree.hpp>

#include <glib/gstdio.h>
#include <glibmm.h>

#include "gtkmm2ext/application.h"

#include "pbd/basename.h"
#include "pbd/openuri.h"

#include "ardour/filename_extensions.h"
#include "ardour/filesystem_paths.h"
#include "ardour/session.h"

#include "ardour_ui.h"
#include "editor.h"
#include "editor_drag.h"
#include "logic_dialogs.h"
#include "logic_update.h"
#include "logic_update_key.h"
#include "logic_version.h"
#include "opts.h"
#include "ui_config.h"

#include <windows.h>
#include <bcrypt.h>
#include <winhttp.h>
#include <ydk/gdkwin32.h>

#include "pbd/i18n.h"

namespace Logic {

namespace {

char const* const releases_url = "https://api.github.com/repos/openlogic-daw/OpenLogic/releases?per_page=10";
char const* const releases_web = "https://github.com/openlogic-daw/OpenLogic/releases";
char const* const setup_name   = "OpenLogic-Setup.exe";

std::wstring
wide (std::string const& s)
{
	const int n = MultiByteToWideChar (CP_UTF8, 0, s.data (), s.size (), 0, 0);
	std::wstring w (n, 0);
	MultiByteToWideChar (CP_UTF8, 0, s.data (), s.size (), &w[0], n);
	return w;
}

/* ---- how this copy came ---- */

std::map<std::string, std::string> const&
install ()
{
	static std::map<std::string, std::string> m;
	static bool                               read = false;
	if (!read) {
		read = true;
		std::string all;
		try {
			all = Glib::file_get_contents (Glib::build_filename (ARDOUR::windows_package_directory_path (), "install.ini"));
		} catch (...) {
		}
		std::istringstream in (all);
		for (std::string l; std::getline (in, l);) {
			const std::string::size_type e = l.find ('=');
			if (!l.empty () && l.back () == '\r') {
				l.pop_back ();
			}
			if (e != std::string::npos) {
				m[l.substr (0, e)] = l.substr (e + 1);
			}
		}
	}
	return m;
}

std::string
installed (std::string const& what)
{
	auto i = install ().find (what);
	return i == install ().end () ? std::string () : i->second;
}

/** "v0.6.1-alpha" to 0.6.1; false if it is something else */
bool
numbers (std::string s, std::vector<int>& v)
{
	if (!s.empty () && (s[0] == 'v' || s[0] == 'V')) {
		s = s.substr (1);
	}
	s = s.substr (0, s.find ('-'));
	int a, b, c;
	char rest;
	if (sscanf (s.c_str (), "%5d.%5d.%5d%c", &a, &b, &c, &rest) != 3 || a < 0 || b < 0 || c < 0) {
		return false;
	}
	v = { a, b, c };
	return true;
}

std::string
plain (std::vector<int> const& v)
{
	return string_compose ("%1.%2.%3", v[0], v[1], v[2]);
}

/* ---- network ---- */

struct Handle {
	HINTERNET h;
	Handle (HINTERNET i) : h (i) {}
	~Handle () { if (h) { WinHttpCloseHandle (h); } }
	operator HINTERNET () const { return h; }
};

/** @p got is called with each piece and the whole size, 0 if it is not known */
bool
fetch (std::string const& url, std::function<bool (char const*, size_t, uint64_t)> got)
{
	const std::wstring w = wide (url);
	URL_COMPONENTS     c;
	memset (&c, 0, sizeof (c));
	c.dwStructSize     = sizeof (c);
	c.dwHostNameLength = c.dwUrlPathLength = c.dwExtraInfoLength = (DWORD) -1;
	if (!WinHttpCrackUrl (w.c_str (), 0, 0, &c)) {
		return false;
	}
	const std::wstring host (c.lpszHostName, c.dwHostNameLength), path (c.lpszUrlPath, c.dwUrlPathLength + c.dwExtraInfoLength);
	const bool         safe = c.nScheme == INTERNET_SCHEME_HTTPS;
	if (!safe && host != L"127.0.0.1") {
		return false; /* without encryption, only the tests in this computer */
	}
	Handle s (WinHttpOpen (L"OpenLogic", WINHTTP_ACCESS_TYPE_AUTOMATIC_PROXY, WINHTTP_NO_PROXY_NAME, WINHTTP_NO_PROXY_BYPASS, 0));
	if (!s) {
		return false;
	}
	WinHttpSetTimeouts (s, 15000, 15000, 15000, 30000);
	Handle k (WinHttpConnect (s, host.c_str (), c.nPort, 0));
	Handle r (k ? WinHttpOpenRequest (k, L"GET", path.c_str (), 0, WINHTTP_NO_REFERER, WINHTTP_DEFAULT_ACCEPT_TYPES, safe ? WINHTTP_FLAG_SECURE : 0) : 0);
	if (!r || !WinHttpSendRequest (r, WINHTTP_NO_ADDITIONAL_HEADERS, 0, WINHTTP_NO_REQUEST_DATA, 0, 0, 0) || !WinHttpReceiveResponse (r, 0)) {
		return false;
	}
	DWORD status = 0, size = sizeof (status);
	if (!WinHttpQueryHeaders (r, WINHTTP_QUERY_STATUS_CODE | WINHTTP_QUERY_FLAG_NUMBER, WINHTTP_HEADER_NAME_BY_INDEX, &status, &size, WINHTTP_NO_HEADER_INDEX) || status != 200) {
		return false;
	}
	wchar_t  text[32];
	uint64_t whole = 0, sum = 0;
	size           = sizeof (text);
	if (WinHttpQueryHeaders (r, WINHTTP_QUERY_CONTENT_LENGTH, WINHTTP_HEADER_NAME_BY_INDEX, text, &size, WINHTTP_NO_HEADER_INDEX)) {
		whole = _wcstoui64 (text, 0, 10);
	}
	std::vector<char> b (65536);
	while (true) {
		DWORD n = 0;
		if (!WinHttpReadData (r, b.data (), b.size (), &n)) {
			return false;
		}
		if (!n) {
			return !whole || sum == whole; /* it may have been cut */
		}
		sum += n;
		if (!got (b.data (), n, whole)) {
			return false;
		}
	}
}

bool
fetch_text (std::string const& url, size_t most, std::string& to)
{
	to.clear ();
	return fetch (url, [&] (char const* p, size_t n, uint64_t) {
		to.append (p, n);
		return to.size () <= most;
	});
}

/* ---- signature ---- */

/** SHA-256 of a file that is open, from its beginning */
bool
hash (HANDLE f, std::vector<UCHAR>& to)
{
	BCRYPT_ALG_HANDLE  a = 0;
	BCRYPT_HASH_HANDLE h = 0;
	LARGE_INTEGER      zero;
	zero.QuadPart = 0;
	bool ok       = SetFilePointerEx (f, zero, 0, FILE_BEGIN) && BCryptOpenAlgorithmProvider (&a, BCRYPT_SHA256_ALGORITHM, 0, 0) == 0 && BCryptCreateHash (a, &h, 0, 0, 0, 0, 0) == 0;
	std::vector<UCHAR> b (1 << 20);
	while (ok) {
		DWORD n = 0;
		ok      = ReadFile (f, b.data (), b.size (), &n, 0) && (!n || BCryptHashData (h, b.data (), n, 0) == 0);
		if (!n) {
			break;
		}
	}
	to.assign (32, 0);
	ok = ok && BCryptFinishHash (h, to.data (), to.size (), 0) == 0;
	if (h) {
		BCryptDestroyHash (h);
	}
	if (a) {
		BCryptCloseAlgorithmProvider (a, 0);
	}
	return ok;
}

/** What is signed is "OpenLogic 0.6.1 <SHA-256>": an old installer cannot pass for a new one */
bool
is_signed (HANDLE file, std::string const& version, std::string const& signature)
{
	std::vector<UCHAR> sum;
	if (!hash (file, sum)) {
		return false;
	}
	std::string said = "OpenLogic " + version + " ";
	for (UCHAR c : sum) {
		char x[3];
		snprintf (x, sizeof (x), "%02x", c);
		said += x;
	}
	const std::string  raw = Glib::Base64::decode (signature);
	std::vector<UCHAR> digest (32), key (sizeof (BCRYPT_ECCKEY_BLOB) + sizeof (update_key));
	if (raw.size () != 64) {
		return false;
	}
	BCRYPT_ECCKEY_BLOB head;
	head.dwMagic = BCRYPT_ECDSA_PUBLIC_P256_MAGIC;
	head.cbKey   = 32;
	memcpy (key.data (), &head, sizeof (head));
	memcpy (key.data () + sizeof (head), update_key, sizeof (update_key));

	BCRYPT_ALG_HANDLE  sha = 0, ec = 0;
	BCRYPT_HASH_HANDLE h   = 0;
	BCRYPT_KEY_HANDLE  k   = 0;
	const bool         ok  = BCryptOpenAlgorithmProvider (&sha, BCRYPT_SHA256_ALGORITHM, 0, 0) == 0
	                && BCryptCreateHash (sha, &h, 0, 0, 0, 0, 0) == 0
	                && BCryptHashData (h, (PUCHAR) said.data (), said.size (), 0) == 0
	                && BCryptFinishHash (h, digest.data (), digest.size (), 0) == 0
	                && BCryptOpenAlgorithmProvider (&ec, BCRYPT_ECDSA_P256_ALGORITHM, 0, 0) == 0
	                && BCryptImportKeyPair (ec, 0, BCRYPT_ECCPUBLIC_BLOB, &k, key.data (), key.size (), 0) == 0
	                && BCryptVerifySignature (k, 0, digest.data (), digest.size (), (PUCHAR) raw.data (), raw.size (), 0) == 0;
	if (k) {
		BCryptDestroyKey (k);
	}
	if (h) {
		BCryptDestroyHash (h);
	}
	if (ec) {
		BCryptCloseAlgorithmProvider (ec, 0);
	}
	if (sha) {
		BCryptCloseAlgorithmProvider (sha, 0);
	}
	return ok;
}

/** Nobody can change the file while this is open */
HANDLE
hold (std::string const& path)
{
	return CreateFileW (wide (path).c_str (), GENERIC_READ, FILE_SHARE_READ, 0, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, 0);
}

/* ---- the search ---- */

enum State { Idle, Busy, Latest, Found, Ready, Failed };

/** Never deleted: the thread may still be downloading when the program ends */
struct Search {
	std::atomic<int> state { Idle };
	std::atomic<int> percent { -1 };
	std::mutex       lock;
	std::string      version, page, file, signature;
};

Search&
search ()
{
	static Search* s = new Search;
	return *s;
}

std::string
folder ()
{
	return Glib::build_filename (ARDOUR::user_config_directory (), "updates");
}

/** @p here only installs what is newer; @p get downloads it too */
void
look (Search& s, std::string url, std::string dir, std::vector<int> here, bool get)
{
	std::string text;
	if (!fetch_text (url, 8 << 20, text)) {
		s.state = Failed;
		return;
	}
	std::vector<int> best = here;
	std::string      setup, sig, page;
	try {
		boost::property_tree::ptree all;
		std::istringstream          in (text);
		boost::property_tree::read_json (in, all);
		for (auto const& i : all) {
			std::vector<int> v;
			if (i.second.get<bool> ("draft", false) || !numbers (i.second.get<std::string> ("tag_name", ""), v) || !(v > best)) {
				continue;
			}
			std::string a, b;
			for (auto const& f : i.second.get_child ("assets")) {
				const std::string n = f.second.get<std::string> ("name", "");
				if (n == setup_name) {
					a = f.second.get<std::string> ("browser_download_url", "");
				} else if (n == std::string (setup_name) + ".sig") {
					b = f.second.get<std::string> ("browser_download_url", "");
				}
			}
			if (a.empty () || b.empty ()) {
				continue;
			}
			best  = v;
			setup = a;
			sig   = b;
			page  = i.second.get<std::string> ("html_url", releases_web);
		}
	} catch (...) {
		s.state = Failed;
		return;
	}
	if (best == here) {
		s.state = Latest;
		return;
	}
	const std::string version = plain (best);
	{
		std::lock_guard<std::mutex> lm (s.lock);
		s.version = version;
		s.page    = page;
	}
	if (!get) {
		s.state = Found;
		return;
	}
	const std::string file = Glib::build_filename (dir, "OpenLogic-Setup-" + version + ".exe"), part = file + ".part";
	std::string       signature;
	if (g_mkdir_with_parents (dir.c_str (), 0755) || !fetch_text (sig, 4096, signature)) {
		s.state = Failed;
		return;
	}
	auto good = [&] () {
		HANDLE     h  = hold (file);
		const bool ok = h != INVALID_HANDLE_VALUE && is_signed (h, version, signature);
		if (h != INVALID_HANDLE_VALUE) {
			CloseHandle (h);
		}
		return ok;
	};
	if (!good ()) { /* it may be there from the last time */
		FILE* f = g_fopen (part.c_str (), "wb");
		if (!f) {
			s.state = Failed;
			return;
		}
		uint64_t sum = 0;
		bool     ok  = fetch (setup, [&] (char const* p, size_t n, uint64_t whole) {
			sum += n;
			s.percent = whole ? (int) (sum * 100 / whole) : -1;
			return sum < (uint64_t (1) << 31) && fwrite (p, 1, n, f) == n;
		});
		ok        = fclose (f) == 0 && ok;
		s.percent = -1;
		g_unlink (file.c_str ());
		if (!ok || g_rename (part.c_str (), file.c_str ()) || !good ()) {
			g_unlink (part.c_str ());
			g_unlink (file.c_str ());
			s.state = Failed;
			return;
		}
	}
	{
		std::lock_guard<std::mutex> lm (s.lock);
		s.file      = file;
		s.signature = signature;
	}
	s.state = Ready;
}

/** the installers that are not newer than this program */
void
clean ()
{
	std::vector<int> here, v;
	numbers (OPENLOGIC_VERSION, here);
	const std::string head = "OpenLogic-Setup-";
	GDir*             d    = g_dir_open (folder ().c_str (), 0, 0);
	if (!d) {
		return;
	}
	std::vector<std::string> old;
	while (char const* n = g_dir_read_name (d)) {
		const std::string s = n;
		if (s.compare (0, head.size (), head)) {
			continue;
		}
		const std::string::size_type e = s.find (".exe");
		if (e != std::string::npos && numbers (s.substr (head.size (), e - head.size ()), v) && (!(v > here) || s.substr (e) == ".exe.part")) {
			old.push_back (s);
		}
	}
	g_dir_close (d);
	for (auto const& s : old) {
		g_unlink (Glib::build_filename (folder (), s).c_str ());
	}
}

bool        asked   = false; ///< Later: not again until the program is opened again
bool        by_hand = false; ///< somebody waits for the answer
bool        install_at_end = false;
std::string open_after;
sigc::connection waiting;

Editor*
editor ()
{
	return dynamic_cast<Editor*> (&PublicEditor::instance ());
}

/** nothing is being played, recorded, dragged or asked */
bool
quiet ()
{
	ARDOUR_UI*       ui = ARDOUR_UI::instance ();
	ARDOUR::Session* s  = ui->the_session ();
	if (!s || ui->loading_session () || s->transport_state_rolling () || s->actively_recording () || s->get_record_enabled ()) {
		return false;
	}
	Editor* e = editor ();
	return !gtk_grab_get_current () && !gdk_pointer_is_grabbed () && !Sheet::fading () && !(e && e->drags ()->active ());
}

void
restart ()
{
	ARDOUR_UI*       ui = ARDOUR_UI::instance ();
	ARDOUR::Session* s  = ui->the_session ();
	open_after          = s ? Glib::build_filename (s->path (), s->snap_name () + ARDOUR::statefile_suffix) : std::string ();
	install_at_end      = true;
	ui->finish ();
	if (ui->the_session ()) {
		/* Cancel, when it asked whether to save */
		install_at_end = false;
	}
}

void
offer ()
{
	Search&     s = search ();
	std::string version, page;
	{
		std::lock_guard<std::mutex> lm (s.lock);
		version = s.version;
		page    = s.page;
	}
	asked            = true;
	const bool setup = s.state == Ready;
	while (true) {
		std::vector<std::string> buttons;
		buttons.push_back (setup ? _("Restart and Update") : _("Open Download Page"));
		if (setup) {
			buttons.push_back (_("What’s New"));
		}
		buttons.push_back (_("Later"));
		const int r = ask_buttons (string_compose (_("OpenLogic %1 is available"), version),
		                           setup ? string_compose (_("You have %1. OpenLogic will close, update and open again. Windows will ask for your permission."), OPENLOGIC_VERSION)
		                                 : string_compose (_("You have %1. This copy does not update itself: download the new one and install it."), OPENLOGIC_VERSION),
		                           buttons, buttons.size () - 1);
		if (r == 0) {
			setup ? restart () : (void) PBD::open_uri (page);
		} else if (setup && r == 1) {
			PBD::open_uri (page);
			continue;
		}
		return;
	}
}

bool
wait_for_it ()
{
	Search&   s  = search ();
	const int st = s.state;
	if (st == Busy) {
		return true;
	}
	if (st == Found || st == Ready) {
		if (!by_hand && !quiet ()) {
			return true; /* it can wait */
		}
		const bool now = by_hand || !asked;
		by_hand        = false;
		if (now) {
			Glib::signal_idle ().connect_once (sigc::ptr_fun (&offer));
		}
		return false;
	}
	if (by_hand) {
		by_hand = false;
		Glib::signal_idle ().connect_once ([st] () {
			if (st == Latest) {
				ask_buttons (_("OpenLogic is up to date"), string_compose (_("You have version %1, the latest one."), OPENLOGIC_VERSION), { _("OK") }, 0);
			} else if (ask_buttons (_("The update could not be checked"), _("Check your internet connection and try again, or look at the download page."), { _("OK"), _("Open Download Page") }, 0) == 1) {
				PBD::open_uri (releases_web);
			}
		});
	}
	s.state = Idle;
	return false;
}

void
start ()
{
	Search& s = search ();
	if (s.state != Busy && s.state != Ready) {
		std::vector<int> here;
		numbers (OPENLOGIC_VERSION, here);
		char const*       test = g_getenv ("OPENLOGIC_UPDATE_URL"); /* what comes from there has to be signed too */
		const std::string url  = test ? test : releases_url;
		const std::string dir  = folder ();
		const bool        get  = installed ("Kind") == "setup";
		UIConfiguration::instance ().set_logic_updates_last (PBD::to_string ((int64_t) time (0)));
		s.state = Busy;
		std::thread ([&s, url, dir, here, get] () {
			try {
				look (s, url, dir, here, get);
			} catch (...) {
				s.state = Failed;
			}
		}).detach ();
	}
	if (!waiting.connected ()) {
		waiting = Glib::signal_timeout ().connect (sigc::ptr_fun (&wait_for_it), 1000);
	}
}

/** once a day */
bool
daily ()
{
	if (!UIConfiguration::instance ().get_logic_updates () || asked) {
		return true;
	}
	const int64_t last = atoll (UIConfiguration::instance ().get_logic_updates_last ().c_str ()), now = time (0);
	if (now - last >= 24 * 3600 || now < last || g_getenv ("OPENLOGIC_UPDATE_URL")) {
		start ();
	}
	return true;
}

} // namespace

void
begin_updates ()
{
	static bool begun = false;
	if (begun || installed ("Kind").empty ()) {
		return;
	}
	begun = true;
	/* what was chosen in the installer counts once; from then on, Settings */
	UIConfiguration&  c     = UIConfiguration::instance ();
	const std::string stamp = installed ("Stamp");
	if (!stamp.empty () && stamp != c.get_logic_updates_stamp ()) {
		c.set_logic_updates (installed ("Updates") != "0");
		c.set_logic_updates_stamp (stamp);
		c.save_state ();
	}
	clean ();
	/* not while the project is still settling down */
	Glib::signal_timeout ().connect_once ([] () {
		daily ();
		Glib::signal_timeout ().connect_seconds (sigc::ptr_fun (&daily), 1800);
	}, 15000);
}

void
check_for_updates ()
{
	const bool busy = search ().state == Busy;
	by_hand         = true;
	const int p     = search ().percent;
	notice (busy && p >= 0 ? string_compose (_("Downloading the update: %1%%"), p) : std::string (_("Checking for updates…")));
	start ();
}

void
install_update ()
{
	if (!install_at_end) {
		return;
	}
	Search& s = search ();
	HANDLE  h = hold (s.file);
	if (h == INVALID_HANDLE_VALUE) {
		return;
	}
	if (is_signed (h, s.version, s.signature)) {
		/* Started without permissions: the installer asks for them by itself, and so
		 * it can open OpenLogic again as the user and not as the administrator */
		std::wstring line = L"\"" + wide (s.file) + L"\" /SILENT /SUPPRESSMSGBOXES /NORESTART /UPDATE=1";
		/* over this same copy, and not another one beside it */
		line += installed ("Scope") == "user" ? L" /CURRENTUSER" : L" /ALLUSERS";
		if (Glib::file_test (open_after, Glib::FILE_TEST_EXISTS)) {
			line += L" \"/OPEN=" + wide (open_after) + L"\"";
		}
		STARTUPINFOW        si;
		PROCESS_INFORMATION pi;
		memset (&si, 0, sizeof (si));
		si.cb = sizeof (si);
		if (CreateProcessW (wide (s.file).c_str (), &line[0], 0, 0, FALSE, 0, 0, 0, &si, &pi)) {
			CloseHandle (pi.hThread);
			CloseHandle (pi.hProcess);
		}
	}
	CloseHandle (h);
}

/* ---- projects from another OpenLogic ---- */

static const ULONG_PTR project_message = 0x4f4c5031; /* OLP1 */

/** PBD::equivalent_paths takes all the files of a disk for the same one in Windows */
static bool
same_file (std::string const& a, std::string const& b)
{
	BY_HANDLE_FILE_INFORMATION i[2];
	std::string const*         p[2] = { &a, &b };
	for (int k = 0; k < 2; ++k) {
		HANDLE     h  = CreateFileW (wide (*p[k]).c_str (), 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, 0, OPEN_EXISTING, 0, 0);
		const bool ok = h != INVALID_HANDLE_VALUE && GetFileInformationByHandle (h, &i[k]);
		if (h != INVALID_HANDLE_VALUE) {
			CloseHandle (h);
		}
		if (!ok) {
			return false;
		}
	}
	return i[0].dwVolumeSerialNumber == i[1].dwVolumeSerialNumber && i[0].nFileIndexHigh == i[1].nFileIndexHigh && i[0].nFileIndexLow == i[1].nFileIndexLow;
}

static void
open_project (std::string const& path)
{
	ARDOUR_UI*       ui = ARDOUR_UI::instance ();
	ARDOUR::Session* s  = ui->the_session ();
	if (s && same_file (Glib::build_filename (s->path (), s->snap_name () + ARDOUR::statefile_suffix), path)) {
		return;
	}
	if (ui->loading_session ()) {
		/* it was clicked while another one was opening: after it */
		Glib::signal_timeout ().connect_once ([path] () { open_project (path); }, 500);
		return;
	}
	if (s && (gtk_grab_get_current () || s->actively_recording ())) {
		notice (_("Finish what is open before opening another project"));
		return;
	}
	if (s) {
		/* as Open Recent: it asks whether to save the one that is open */
		ui->load_session (Glib::path_get_dirname (path), PBD::basename_nosuffix (path));
		return;
	}
	ARDOUR_COMMAND_LINE::session_name.clear ();
	Gtkmm2ext::Application::instance ()->ShouldLoad (path); /* EMIT SIGNAL */
}

static GdkFilterReturn
project_filter (GdkXEvent* x, GdkEvent*, gpointer)
{
	MSG const* m = (MSG const*) x;
	if (m->message != WM_COPYDATA) {
		return GDK_FILTER_CONTINUE;
	}
	COPYDATASTRUCT const* c = (COPYDATASTRUCT const*) m->lParam;
	if (!c || c->dwData != project_message || !c->lpData || c->cbData > 65536) {
		return GDK_FILTER_CONTINUE;
	}
	const std::string path ((char const*) c->lpData, c->cbData);
	if (path.size () > strlen (ARDOUR::statefile_suffix) && Glib::path_is_absolute (path) && g_utf8_validate (path.data (), path.size (), 0) && Glib::file_test (path, Glib::FILE_TEST_IS_REGULAR)) {
		Glib::signal_idle ().connect_once ([path] () { open_project (path); });
	}
	return GDK_FILTER_REMOVE;
}

void
listen_for_projects ()
{
	static bool yes = false;
	if (!yes) {
		yes = true;
		gdk_window_add_filter (0, project_filter, 0);
	}
}

bool
send_project (void* window, std::string const& path)
{
	char name[64] = "";
	if (!GetClassNameA ((HWND) window, name, sizeof (name)) || strncmp (name, "gdkWindow", 9)) {
		return false;
	}
	COPYDATASTRUCT c;
	c.dwData = project_message;
	c.cbData = path.size ();
	c.lpData = (void*) path.data ();
	DWORD_PTR r;
	return SendMessageTimeoutW ((HWND) window, WM_COPYDATA, 0, (LPARAM) &c, SMTO_ABORTIFHUNG, 5000, &r) != 0;
}

} // namespace Logic
