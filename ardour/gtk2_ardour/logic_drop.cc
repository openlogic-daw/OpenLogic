/*
 * OpenLogic - files dragged from other programs
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */

#include <algorithm>
#include <cmath>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

#include <glibmm/main.h>
#include <ytk/ytk.h>
#include <ydk/gdkkeysyms.h>

#include <ydk/gdkwin32.h>
#include <ole2.h>
#include <shellapi.h>
#include <shlobj.h>

#include "logic_glass.h"
#include "logic_lens.h"
#include "logic_widgets.h"
#include "timers.h"

namespace Logic {

class Files : public IDropTarget
{
public:
	Files (HWND w, GtkWidget* c, GtkWidget* s, std::function<void (int, int, bool, Paths const&)> o, std::function<void ()> l, std::function<void (int, int, Paths const&)> d)
	        : _window (w), _canvas (c), _side (s), _over (o), _leave (l), _side_drop (d) {}

	STDMETHODIMP QueryInterface (REFIID id, void** p)
	{
		if (IsEqualIID (id, IID_IUnknown) || IsEqualIID (id, IID_IDropTarget)) {
			*p = static_cast<IDropTarget*> (this);
			return S_OK;
		}
		*p = nullptr;
		return E_NOINTERFACE;
	}

	/* it lives as long as the program */
	STDMETHODIMP_(ULONG) AddRef () { return 1; }
	STDMETHODIMP_(ULONG) Release () { return 1; }

	STDMETHODIMP DragEnter (IDataObject* d, DWORD k, POINTL p, DWORD* e)
	{
		FORMATETC f = format ();
		STGMEDIUM m;
		_files = d->QueryGetData (&f) == S_OK;
		_paths.clear ();
		if (_files && d->GetData (&f, &m) == S_OK) {
			const HDROP h = (HDROP) m.hGlobal;
			const UINT  n = DragQueryFileW (h, 0xffffffff, nullptr, 0);
			for (UINT i = 0; i < n; ++i) {
				std::wstring w (DragQueryFileW (h, i, nullptr, 0) + 1, L'\0');
				DragQueryFileW (h, i, &w[0], w.size ());
				if (gchar* u = g_utf16_to_utf8 ((gunichar2 const*) w.c_str (), -1, nullptr, nullptr, nullptr)) {
					_paths.push_back (u);
					g_free (u);
				}
			}
			ReleaseStgMedium (&m);
		}
		return DragOver (k, p, e);
	}

	STDMETHODIMP DragOver (DWORD, POINTL p, DWORD* e)
	{
		*e = _files ? *e & DROPEFFECT_COPY : DROPEFFECT_NONE;
		if (!_files) {
			return S_OK;
		}
		POINT q;
		if (inside (_canvas, p, q)) {
			_in = true;
			_over (q.x, q.y, false, _paths);
		} else if (inside (_side, p, q)) {
			_in = true;
			_over (q.x, q.y, true, _paths);
		} else {
			out ();
		}
		return S_OK;
	}

	STDMETHODIMP DragLeave ()
	{
		out ();
		return S_OK;
	}

	STDMETHODIMP Drop (IDataObject* d, DWORD, POINTL p, DWORD* e)
	{
		POINT q;
		if (_files && inside (_side, p, q)) {
			/* Windows waits for the other program until this returns */
			const Paths                                  paths = _paths;
			std::function<void (int, int, Paths const&)> drop  = _side_drop;
			out ();
			Glib::signal_idle ().connect_once ([drop, paths, q] () { drop (q.x, q.y, paths); });
			*e &= DROPEFFECT_COPY;
			return S_OK;
		}
		out ();
		FORMATETC f = format ();
		STGMEDIUM m;
		if (!_files || d->GetData (&f, &m) != S_OK) {
			*e = DROPEFFECT_NONE;
			return S_OK;
		}
		/* GDK takes it from here, as if Windows had sent it */
		const SIZE_T n    = GlobalSize (m.hGlobal);
		HGLOBAL      copy = GlobalAlloc (GMEM_MOVEABLE, n);
		void*        from = GlobalLock (m.hGlobal);
		DROPFILES*   to   = copy ? (DROPFILES*) GlobalLock (copy) : nullptr;
		if (from && to) {
			memcpy (to, from, n);
			to->pt.x = p.x;
			to->pt.y = p.y;
			to->fNC  = FALSE;
			ScreenToClient (_window, &to->pt);
			GlobalUnlock (copy);
			if (!PostMessage (_window, WM_DROPFILES, (WPARAM) copy, 0)) {
				GlobalFree (copy);
			}
		} else if (copy) {
			GlobalFree (copy);
		}
		if (from) {
			GlobalUnlock (m.hGlobal);
		}
		ReleaseStgMedium (&m);
		*e &= DROPEFFECT_COPY;
		return S_OK;
	}

private:
	static FORMATETC format ()
	{
		FORMATETC f = { CF_HDROP, nullptr, DVASPECT_CONTENT, -1, TYMED_HGLOBAL };
		return f;
	}

	/** @p q is the place in the widget */
	static bool inside (GtkWidget* g, POINTL p, POINT& q)
	{
		GdkWindow*    w = gtk_widget_get_window (g);
		GtkAllocation a;
		gtk_widget_get_allocation (g, &a);
		q.x = p.x;
		q.y = p.y;
		return w && gtk_widget_get_mapped (g) && ScreenToClient ((HWND) GDK_WINDOW_HWND (w), &q) && q.x >= 0 && q.y >= 0 && q.x < a.width && q.y < a.height;
	}

	void out ()
	{
		if (_in) {
			_in = false;
			_leave ();
		}
	}

	HWND                            _window;
	GtkWidget *                     _canvas, *_side;
	std::function<void (int, int, bool, Paths const&)> _over;
	std::function<void ()>          _leave;
	std::function<void (int, int, Paths const&)> _side_drop;
	Paths                           _paths;
	bool                            _files = false;
	bool                            _in    = false;
};

void
watch_files (GtkWidget* canvas, GtkWidget* side, std::function<void (int, int, bool, Paths const&)> over, std::function<void ()> leave, std::function<void (int, int, Paths const&)> side_drop)
{
	GdkWindow* w = gtk_widget_get_window (gtk_widget_get_toplevel (canvas));
	if (!w || FAILED (OleInitialize (nullptr))) {
		return;
	}
	HWND   h = (HWND) GDK_WINDOW_HWND (w);
	Files* f = new Files (h, canvas, side, over, leave, side_drop);
	if (FAILED (RegisterDragDrop (h, f))) {
		delete f; // files are still taken when dropped
	}
}

} // namespace Logic
