/*
 * Copyright (C) 2005-2006 Taybin Rutkin <taybin@taybin.com>
 * Copyright (C) 2005-2007 Doug McLain <doug@nostar.net>
 * Copyright (C) 2005-2026 Paul Davis <paul@linuxaudiosystems.com>
 * Copyright (C) 2006-2011 David Robillard <d@drobilla.net>
 * Copyright (C) 2006-2015 Tim Mayberry <mojofunk@gmail.com>
 * Copyright (C) 2006 Nick Mainsbridge <mainsbridge@gmail.com>
 * Copyright (C) 2007-2012 Carl Hetherington <carl@carlh.net>
 * Copyright (C) 2008-2009 Hans Baier <hansfbaier@googlemail.com>
 * Copyright (C) 2013-2017 John Emmas <john@creativepost.co.uk>
 * Copyright (C) 2013-2026 Robin Gareus <robin@gareus.org>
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

#include <cstdlib>
#include <cerrno>
#include <vector>

#include <signal.h>
#include <locale.h>

#include <sigc++/bind.h>
#include <ytkmm/settings.h>

#include <curl/curl.h>

#include "pbd/error.h"
#include "pbd/file_utils.h"
#include "pbd/textreceiver.h"
#include "pbd/failed_constructor.h"
#include "pbd/pathexpand.h"
#include "pbd/pthread_utils.h"
#include "pbd/win_console.h"
#ifdef BOOST_SP_ENABLE_DEBUG_HOOKS
#include "pbd/boost_debug.h"
#endif

#include "ardour/revision.h"
#include "ardour/ardour.h"
#include "ardour/audioengine.h"
#include "ardour/session_utils.h"
#include "ardour/filesystem_paths.h"

#include <ytkmm/main.h>
#include <ytkmm/stock.h>

#include <gtkmm2ext/application.h>
#include <gtkmm2ext/utils.h>

#include "ardour_message.h"
#include "ardour_ui.h"
#include "ui_config.h"
#include "opts.h"
#include "logic_update.h"
#include "enums.h"
#include "bundle_env.h"

#include "pbd/i18n.h"

#include <windows.h>  // CreateMutex
#include <fcntl.h> // Needed for '_fmode'
#include <shellapi.h> // console

#ifdef WAF_BUILD
#include "gtk2ardour-version.h"
#endif

using namespace std;
using namespace Gtk;
using namespace ARDOUR_COMMAND_LINE;
using namespace ARDOUR;
using namespace PBD;

TextReceiver text_receiver (PROGRAM_NAME);

static ARDOUR_UI  *ui = 0;
static string localedir (LOCALEDIR);

void
gui_jack_error ()
{
	ArdourMessageDialog win (string_compose (_("%1 could not connect to the audio backend."), PROGRAM_NAME),
	                         false,
	                         Gtk::MESSAGE_INFO,
	                         Gtk::BUTTONS_NONE);

	win.add_button (Stock::QUIT, RESPONSE_CLOSE);
	win.set_default_response (RESPONSE_CLOSE);

	win.show_all ();
	win.set_position (Gtk::WIN_POS_CENTER);

	if (!no_splash) {
		ui->hide_splash ();
	}

	/* we just don't care about the result, but we want to block */

	win.run ();
}

#ifndef NDEBUG
static void ardour_g_log (const gchar *log_domain, GLogLevelFlags log_level, const gchar *message, gpointer user_data) {

	g_log_default_handler (log_domain, log_level, message, NULL);

	switch (log_level) {
		case G_LOG_FLAG_FATAL:
			fatal << "g_log: " << message << endmsg;
			break;
		case G_LOG_LEVEL_CRITICAL:
		case G_LOG_LEVEL_ERROR:
			error << "g_log: " << message << endmsg;
			break;
		case G_LOG_LEVEL_WARNING:
			warning << "g_log: " << message << endmsg;
			break;
		case G_LOG_LEVEL_MESSAGE:
		case G_LOG_LEVEL_INFO:
		default:
			info << "g_log: " << message << endmsg;
			break;
	}
}
#endif

static gboolean
tell_about_backend_death (void* /* ignored */)
{
	if (AudioEngine::instance()->processed_samples() == 0) {
		/* died during startup */
		ArdourMessageDialog msg (string_compose (_("The audio backend (%1) has failed, or terminated"), AudioEngine::instance()->current_backend_name()), false);
		msg.set_position (Gtk::WIN_POS_CENTER);
		msg.set_secondary_text (string_compose (_(
"%2 exited unexpectedly, and without notifying %1.\n\
\n\
This could be due to misconfiguration or to an error inside %2.\n\
\n\
Click OK to exit %1."), PROGRAM_NAME, AudioEngine::instance()->current_backend_name()));

		msg.run ();
		_exit (EXIT_SUCCESS);

	} else {

		/* engine has already run, so this is a mid-session backend death */

		ArdourMessageDialog msg (string_compose (_("The audio backend (%1) has failed, or terminated"), AudioEngine::instance()->current_backend_name()), false);
		msg.set_secondary_text (string_compose (_("%2 exited unexpectedly, and without notifying %1."),
							 PROGRAM_NAME, AudioEngine::instance()->current_backend_name()));
		msg.run ();
	}
	return false; /* do not call again */
}

#if defined WAF_BUILD && defined PLATFORM_WINDOWS

static void command_line_parse_error (int *argc, char** argv[]) {}

#else
static void command_line_parse_error (int *argc, char** argv[]) {}
#endif

#if defined NOMAIN
int nomain (int argc, char *argv[])
#else
/** finds the main window of an OpenLogic that is open already */
static BOOL CALLBACK
another_openlogic (HWND w, LPARAM found)
{
	DWORD pid = 0;
	GetWindowThreadProcessId (w, &pid);
	RECT r;
	if (pid == GetCurrentProcessId () || !IsWindowVisible (w) || !GetWindowRect (w, &r) || r.right - r.left < 300) {
		return TRUE;
	}
	char  mine[MAX_PATH] = "", its[MAX_PATH] = "";
	DWORD size = MAX_PATH;
	GetModuleFileNameA (0, mine, MAX_PATH);
	if (HANDLE p = OpenProcess (PROCESS_QUERY_LIMITED_INFORMATION, FALSE, pid)) {
		QueryFullProcessImageNameA (p, 0, its, &size);
		CloseHandle (p);
	}
	if (_stricmp (mine, its)) {
		return TRUE;
	}
	*(HWND*) found = w;
	return FALSE;
}

int main (int argc, char *argv[])
#endif
{
	console_madness_begin();

	/* OpenLogic: the arguments in UTF-8, or a project with accents in its name
	 * could not be opened from the Explorer */
	static std::vector<std::string> utf8_args;
	static std::vector<char*>       utf8_argv;
	{
		int     n = 0;
		LPWSTR* w = CommandLineToArgvW (GetCommandLineW (), &n);
		if (w && n == argc) {
			for (int i = 0; i < n; ++i) {
				char* s = g_utf16_to_utf8 ((gunichar2 const*) w[i], -1, 0, 0, 0);
				utf8_args.push_back (s ? s : argv[i]);
				g_free (s);
			}
			for (auto& s : utf8_args) {
				utf8_argv.push_back (&s[0]);
			}
			utf8_argv.push_back (0);
			argv = utf8_argv.data ();
		}
		LocalFree (w);
	}

	ARDOUR::check_for_old_configuration_files();

	/* global init is not thread safe.*/
	if (curl_global_init (CURL_GLOBAL_DEFAULT)) {
		cerr << "curl_global_init() failed. The web is gone. We're all doomed." << endl;
	}

	fixup_bundle_environment (argc, argv, localedir);

	load_custom_fonts(); /* needs to happen before any gtk and pango init calls */

#if ENABLE_NLS
	/* initialize C locale to user preference */
	if (ARDOUR::translations_are_enabled ()) {
		if (!setlocale (LC_ALL, "")) {
			std::cerr << "localization call failed, " << PROGRAM_NAME << " will not be translated\n";
		}
	} else {
		/* Force-disable localization if the user wishes so;
		 * but leave system locale in place, for various user-provided names/paths.
		 *
		 * Using the "C" locale implies that only strict ASCII characters are valid
		 * and causes various issues, notablt `g_convert_error` exceptions.
		 * "C.utf8" works on system where it is supported but is not widely adopted.
		 *
		 * Setting "LANG" "LC_CTYPE" or "LC_ALL" to "C" will break various aspects,
		 * but at least try to not translate some other system messages.
		 */
		const char* p = g_getenv ("ARDOUR_LOCALE_DEBUG");
		int nls_debug = 0x06;
		if (p && *p) {
			nls_debug = atoi (p);
		}

		if (nls_debug & 0x01) {
#ifndef NDEBUG
			std::cerr << "Setting LC_ALL = C\n";
#endif
			Glib::setenv ("LC_ALL", "C", true);
		}
		if (nls_debug & 0x02) {
#ifndef NDEBUG
			std::cerr << "Setting LANG = C\n";
#endif
			Glib::setenv ("LANG", "C", true);
		}
		if (nls_debug & 0x04) {
#ifndef NDEBUG
			std::cerr << "Setting LC_MESSAGES = C\n";
#endif
			Glib::setenv ("LC_MESSAGES", "C", true);
		}
		if (nls_debug & 0x08) {
#ifndef NDEBUG
			std::cerr << "Calling setlocale\n";
#endif
			if (!setlocale (LC_ALL, "")) {
				std::cerr << "localization call failed\n";
			}
		}
	}
#endif

#if ENABLE_NLS

#ifndef NDEBUG
	cerr << "bind txt domain [" << PACKAGE << "] to " << localedir << endl;
#endif

	(void) bindtextdomain (PACKAGE, localedir.c_str());
	/* our i18n translations are all in UTF-8, so make sure
	   that even if the user locale doesn't specify UTF-8,
	   we use that when handling them.
	*/
	(void) bind_textdomain_codeset (PACKAGE,"UTF-8");
#endif

	pthread_setcanceltype (PTHREAD_CANCEL_ASYNCHRONOUS, 0);

	// catch error message system signals ();

	text_receiver.listen_to (debug);
	text_receiver.listen_to (info);
	text_receiver.listen_to (warning);
	text_receiver.listen_to (error);
	text_receiver.listen_to (fatal);

#ifdef BOOST_SP_ENABLE_DEBUG_HOOKS
	if (g_getenv ("BOOST_DEBUG")) {
		boost_debug_shared_ptr_show_live_debugging (true);
	}
#endif

	/* This is horrible, but ... we don't want to init GTK until it is
	 * really time (during a Gtkmm2ext::UI constructor. However, this will
	 * try to load GTK modules too, so do this only if it appears that need
	 * to do this.
	 */

	for (int n = 1; n < argc; ++n) {
		if (!strncmp (argv[n], "--gtk", 5) || !strncmp (argv[n], "--gdk", 5)) {
			gtk_parse_args (&argc, &argv);
			break;
		}
	}

	if (parse_opts (argc, argv)) {
		command_line_parse_error (&argc, &argv);
		exit (EXIT_FAILURE);
	}

	cout << PROGRAM_NAME
	     << VERSIONSTRING
	     << _(" (built using ")
	     << revision
#ifdef __GNUC__
	     << _(" and GCC version ") << __VERSION__
#endif
	     << ')'
	     << endl;

	if (just_version) {
		exit (EXIT_SUCCESS);
	}

	if (no_splash) {
		cout << _("Copyright (C) 1999-2026 Paul Davis") << endl
		     << _("Some portions Copyright (C) Steve Harris, Ari Johnson, Brett Viren, Joel Baker, Robin Gareus") << endl
		     << endl
		     << string_compose (_("%1 comes with ABSOLUTELY NO WARRANTY"), PROGRAM_NAME) << endl
		     << _("not even for MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.") << endl
		     << _("This is free software, and you are welcome to redistribute it ") << endl
		     << _("under certain conditions; see the source for copying conditions.")
		     << endl;
	}

	/* OpenLogic: only one at a time. The one that is open comes to the front;
	 * if it is closing it is waited for. With settings of its own (XDG_CONFIG_HOME)
	 * it is another one, to try things without touching the first */
	const char* const own_settings = getenv ("XDG_CONFIG_HOME");
	const std::string only_one     = string_compose ("%1%2", PROGRAM_NAME, PROGRAM_VERSION) + (own_settings ? string_compose ("-%1", g_str_hash (own_settings)) : std::string ());
	for (int tries = 0;; ++tries) {
		HANDLE mine = CreateMutexA (0, 1, only_one.c_str ());
		if (GetLastError () != ERROR_ALREADY_EXISTS) {
			break;
		}
		CloseHandle (mine);
		HWND other = 0;
		EnumWindows (&another_openlogic, (LPARAM) &other);
		if (other && own_settings) {
			exit (EXIT_FAILURE);
		}
		if (other) {
			SetForegroundWindow (other);
			if (!session_name.empty ()) {
				/* that one opens the project */
				EnumWindows ([] (HWND w, LPARAM mate) -> BOOL {
					DWORD a = 0, b = 0;
					GetWindowThreadProcessId (w, &a);
					GetWindowThreadProcessId ((HWND) mate, &b);
					return !(a == b && Logic::send_project (w, session_name));
				}, (LPARAM) other);
			}
			exit (EXIT_SUCCESS);
		}
		if (tries == 100) {
			MessageBoxW (0, L"OpenLogic is still closing. Try again in a moment.", L"OpenLogic", MB_OK | MB_SETFOREGROUND);
			exit (EXIT_FAILURE);
		}
		Sleep (100);
	}

#ifdef HAVE_DRMINGW
	/* prevent missing libs popups */
	UINT prev_error_mode = SetErrorMode (SEM_FAILCRITICALERRORS);
	SetErrorMode (prev_error_mode | SEM_FAILCRITICALERRORS);
	HMODULE exchndl = LoadLibraryA ("exchndl.dll");

	if (exchndl) {
		/* %localappdata%\Ardour<X>\CrashLog\ */
		string crash_dir = Glib::build_filename (Glib::get_user_data_dir (), string_compose ("%1%2", PROGRAM_NAME, PROGRAM_VERSION), "CrashLog");
		g_mkdir_with_parents (crash_dir.c_str(), 0700);

		Glib::DateTime tm (g_date_time_new_now_local ());
		string crash_file = string_compose ("%1-%2-crash-%3.txt", PROGRAM_NAME, VERSIONSTRING, tm.format ("%s"));
		string crash_path = Glib::build_filename (crash_dir, crash_file);

		typedef void (*exc_init_fn_t) (void);
		typedef bool (*exc_path_fn_t) (const char *);

		exc_init_fn_t exchndl_init = (exc_init_fn_t) GetProcAddress (exchndl, "ExcHndlInit");
		exc_path_fn_t exchndl_path = (exc_path_fn_t) GetProcAddress (exchndl, "ExcHndlSetLogFileNameA");

		if (exchndl_init && exchndl_path) {
			exchndl_init ();
			exchndl_path (crash_path.c_str());
			cout << "Crash Log: " << crash_path << endl;
		} else {
			cout << "Cannot initialize crash reporter" << endl;
		}
	} else {
		cout << "Crash reporter is not compatible with this system" << endl;
	}
	SetErrorMode (prev_error_mode);
#endif

	if (!ARDOUR::init (ARDOUR_COMMAND_LINE::try_hw_optimization, localedir.c_str(), true)) {
		error << string_compose (_("could not initialize %1."), PROGRAM_NAME) << endmsg;
		Gtk::Main main (argc, argv);
		Gtk::MessageDialog msg (string_compose (_("Could not initialize %1 (likely due to corrupt config files).\n"
		                                          "Run %1 from a commandline for more information."), PROGRAM_NAME),
		                        false, Gtk::MESSAGE_ERROR , Gtk::BUTTONS_OK, true);
		msg.run ();
		exit (EXIT_FAILURE);
	}

	DEBUG_TRACE (DEBUG::Locale, string_compose ("main() locale '%1'\n", setlocale (LC_NUMERIC, NULL)));

	setup_gtk_ardour_enums ();

	if (UIConfiguration::instance().pre_gui_init ()) {
		error << _("Could not complete pre-GUI initialization") << endmsg;
		exit (EXIT_FAILURE);
	}

	try {
		ui = new ARDOUR_UI (&argc, &argv, localedir.c_str());
	} catch (failed_constructor& err) {
		error << string_compose (_("could not create %1 GUI"), PROGRAM_NAME) << endmsg;
		exit (EXIT_FAILURE);
	}

#ifndef NDEBUG
	g_log_set_default_handler (&ardour_g_log, NULL);
#endif

	ui->run (text_receiver);
	Gtkmm2ext::Application::instance()->cleanup();
	delete ui;
	ui = 0;

	ARDOUR::cleanup ();
#ifndef NDEBUG
	if (getenv ("ARDOUR_RUNNING_UNDER_VALGRIND")) {
		Glib::usleep(100000);
		sched_yield();
	}
#endif

	pthread_cancel_all ();

#ifndef NDEBUG
	if (getenv ("ARDOUR_RUNNING_UNDER_VALGRIND")) {
		Glib::usleep(100000);
		sched_yield();
	}
#endif

	console_madness_end ();

	Logic::install_update (); /* only if it was asked for */

	return 0;
}
