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
	Files (HWND w, GtkWidget* c, std::function<void (int, int)> o, std::function<void ()> l)
	        : _window (w), _canvas (c), _over (o), _leave (l) {}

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
		_files      = d->QueryGetData (&f) == S_OK;
		return DragOver (k, p, e);
	}

	STDMETHODIMP DragOver (DWORD, POINTL p, DWORD* e)
	{
		*e = _files ? *e & DROPEFFECT_COPY : DROPEFFECT_NONE;
		if (!_files) {
			return S_OK;
		}
		POINT        q = { p.x, p.y };
		GdkWindow*   w = gtk_widget_get_window (_canvas);
		GtkAllocation a;
		gtk_widget_get_allocation (_canvas, &a);
		if (w && gtk_widget_get_mapped (_canvas) && ScreenToClient ((HWND) GDK_WINDOW_HWND (w), &q) && q.x >= 0 && q.y >= 0 && q.x < a.width && q.y < a.height) {
			_in = true;
			_over (q.x, q.y);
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

	void out ()
	{
		if (_in) {
			_in = false;
			_leave ();
		}
	}

	HWND                            _window;
	GtkWidget*                      _canvas;
	std::function<void (int, int)>  _over;
	std::function<void ()>          _leave;
	bool                            _files = false;
	bool                            _in    = false;
};

void
watch_files (GtkWidget* canvas, std::function<void (int, int)> over, std::function<void ()> leave)
{
	GdkWindow* w = gtk_widget_get_window (gtk_widget_get_toplevel (canvas));
	if (!w || FAILED (OleInitialize (nullptr))) {
		return;
	}
	HWND   h = (HWND) GDK_WINDOW_HWND (w);
	Files* f = new Files (h, canvas, over, leave);
	if (FAILED (RegisterDragDrop (h, f))) {
		delete f; // files are still taken when dropped
	}
}

} // namespace Logic
