/*
 * OpenLogic - the window of our VST3 plug-ins, painted with Direct2D
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 */

#include "view.h"

#include <windowsx.h>

#include <d2d1.h>
#include <dwrite.h>

#include <algorithm>
#include <atomic>
#include <cmath>
#include <map>

using namespace Steinberg;

namespace OL {
namespace {

HINSTANCE
own_module ()
{
	HMODULE m = 0;
	GetModuleHandleExW (GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT, (LPCWSTR) &own_module, &m);
	return m;
}

template<typename T>
void
drop (T*& p)
{
	if (p) {
		p->Release ();
		p = 0;
	}
}

D2D1_COLOR_F
color_of (Color c)
{
	return D2D1::ColorF ((c >> 24) / 255.f, ((c >> 16) & 255) / 255.f, ((c >> 8) & 255) / 255.f, (c & 255) / 255.f);
}

std::wstring
wide (std::string const& s)
{
	std::wstring w (s.size () + 1, 0);
	w.resize (std::max (0, MultiByteToWideChar (CP_UTF8, 0, s.c_str (), (int) s.size (), &w[0], (int) w.size ())));
	return w;
}

class D2DCanvas : public Canvas
{
public:
	D2DCanvas () : _d2d (0), _dw (0), _t (0), _brush (0)
	{
		D2D1CreateFactory (D2D1_FACTORY_TYPE_SINGLE_THREADED, __uuidof (ID2D1Factory), 0, (void**) &_d2d);
		DWriteCreateFactory (DWRITE_FACTORY_TYPE_SHARED, __uuidof (IDWriteFactory), (IUnknown**) &_dw);
	}
	~D2DCanvas ()
	{
		forget ();
		for (auto& f : _formats) {
			f.second->Release ();
		}
		drop (_dw);
		drop (_d2d);
	}

	/** @return false if nothing can be painted now */
	bool begin (HWND w, double sx, double sy)
	{
		RECT r;
		GetClientRect (w, &r);
		const D2D1_SIZE_U s = D2D1::SizeU (std::max<LONG> (1, r.right), std::max<LONG> (1, r.bottom));
		if (!_t) {
			/* one point is one pixel: the scale is ours */
			if (!_d2d || !_dw || FAILED (_d2d->CreateHwndRenderTarget (D2D1::RenderTargetProperties (D2D1_RENDER_TARGET_TYPE_DEFAULT, D2D1::PixelFormat (), 96, 96), D2D1::HwndRenderTargetProperties (w, s), &_t))) {
				return false;
			}
			_t->CreateSolidColorBrush (D2D1::ColorF (0, 0, 0), &_brush);
		} else if (_t->GetPixelSize ().width != s.width || _t->GetPixelSize ().height != s.height) {
			_t->Resize (s);
		}
		_t->BeginDraw ();
		_sx = sx;
		_sy = sy;
		_t->SetTextAntialiasMode (D2D1_TEXT_ANTIALIAS_MODE_GRAYSCALE); /* without colours at the sides */
		_t->SetTransform (base ());
		_t->Clear (D2D1::ColorF (0, 0, 0));
		return true;
	}
	void end ()
	{
		if (_t->EndDraw () == (HRESULT) D2DERR_RECREATE_TARGET) {
			forget ();
		}
	}

	void picture (Picture const& p, double x, double y, double w, double h)
	{
		if (ID2D1Bitmap* b = bitmap (p)) {
			_t->DrawBitmap (b, D2D1::RectF (x, y, x + w, y + h), 1, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR);
		}
	}
	void part (Picture const& p, double u, double v, double du, double dv, double w, double h)
	{
		if (ID2D1Bitmap* b = bitmap (p)) {
			_t->DrawBitmap (b, D2D1::RectF (u * w, v * h, (u + du) * w, (v + dv) * h), 1, D2D1_BITMAP_INTERPOLATION_MODE_LINEAR, D2D1::RectF (u * p.w, v * p.h, (u + du) * p.w, (v + dv) * p.h));
		}
	}
	void rect (double x, double y, double w, double h, Color c, double radius)
	{
		_brush->SetColor (color_of (c));
		_t->FillRoundedRectangle (D2D1::RoundedRect (D2D1::RectF (x, y, x + w, y + h), radius, radius), _brush);
	}
	void frame (double x, double y, double w, double h, Color c, double line, double radius)
	{
		_brush->SetColor (color_of (c));
		_t->DrawRoundedRectangle (D2D1::RoundedRect (D2D1::RectF (x, y, x + w, y + h), radius, radius), _brush, line);
	}
	void circle (double x, double y, double r, Color c)
	{
		_brush->SetColor (color_of (c));
		_t->FillEllipse (D2D1::Ellipse (D2D1::Point2F (x, y), r, r), _brush);
	}
	void ring (double x, double y, double r, Color c, double line)
	{
		_brush->SetColor (color_of (c));
		_t->DrawEllipse (D2D1::Ellipse (D2D1::Point2F (x, y), r, r), _brush, line);
	}
	void line (double x0, double y0, double x1, double y1, Color c, double width)
	{
		_brush->SetColor (color_of (c));
		_t->DrawLine (D2D1::Point2F (x0, y0), D2D1::Point2F (x1, y1), _brush, width);
	}
	void text (std::string const& s, double x, double y, double size, Color c, Align a, char const* font, bool italic, bool bold, double turn, double wide_by)
	{
		const std::string   key = std::string (font ? font : "Segoe UI") + (italic ? "/i" : "/") + (bold ? "/b" : "/") + std::to_string (size);
		IDWriteTextFormat*& f   = _formats[key];
		if (!f) {
			/* a name that ends in Condensed is of a family with several widths */
			std::string       n = font ? font : "Segoe UI";
			const std::string k = " Condensed";
			const bool        narrow = n.size () > k.size () && n.compare (n.size () - k.size (), k.size (), k) == 0;
			if (narrow) {
				n.resize (n.size () - k.size ());
			}
			if (FAILED (_dw->CreateTextFormat (wide (n).c_str (), 0, bold ? DWRITE_FONT_WEIGHT_SEMI_BOLD : DWRITE_FONT_WEIGHT_NORMAL, italic ? DWRITE_FONT_STYLE_ITALIC : DWRITE_FONT_STYLE_NORMAL, narrow ? DWRITE_FONT_STRETCH_CONDENSED : DWRITE_FONT_STRETCH_NORMAL, size, L"en-us", &f))) {
				return;
			}
			f->SetWordWrapping (DWRITE_WORD_WRAPPING_NO_WRAP);
			f->SetParagraphAlignment (DWRITE_PARAGRAPH_ALIGNMENT_CENTER);
		}
		f->SetTextAlignment (a == Left ? DWRITE_TEXT_ALIGNMENT_LEADING : a == Center ? DWRITE_TEXT_ALIGNMENT_CENTER : DWRITE_TEXT_ALIGNMENT_TRAILING);
		_brush->SetColor (color_of (c));
		const bool moved = turn || wide_by != 1;
		if (moved) {
			_t->SetTransform (D2D1::Matrix3x2F::Scale (wide_by, 1, D2D1::Point2F (x, y)) * D2D1::Matrix3x2F::Rotation (turn, D2D1::Point2F (x, y)) * base ());
		}
		const std::wstring w = wide (s);
		const double       l = a == Left ? x : a == Center ? x - 500 : x - 1000;
		_t->DrawText (w.c_str (), (UINT32) w.size (), f, D2D1::RectF (l, y - size, l + 1000, y + size), _brush);
		if (moved) {
			_t->SetTransform (base ());
		}
	}

private:
	ID2D1Bitmap* bitmap (Picture const& p)
	{
		ID2D1Bitmap*& b = _bitmaps[&p];
		if (!b) {
			_t->CreateBitmap (D2D1::SizeU (p.w, p.h), p.bgra.data (), p.w * 4, D2D1::BitmapProperties (D2D1::PixelFormat (DXGI_FORMAT_B8G8R8A8_UNORM, D2D1_ALPHA_MODE_IGNORE)), &b);
		}
		return b;
	}
	D2D1::Matrix3x2F base () const { return D2D1::Matrix3x2F::Scale (_sx, _sy); }
	void             forget ()
	{
		for (auto& b : _bitmaps) {
			drop (b.second);
		}
		_bitmaps.clear ();
		drop (_brush);
		drop (_t);
	}

	ID2D1Factory*                              _d2d;
	IDWriteFactory*                            _dw;
	ID2D1HwndRenderTarget*                     _t;
	ID2D1SolidColorBrush*                      _brush;
	double                                     _sx = 1, _sy = 1;
	std::map<Picture const*, ID2D1Bitmap*>     _bitmaps;
	std::map<std::string, IDWriteTextFormat*>  _formats;
};

class View : public IPlugView
{
public:
	View (Values* v)
		: _refs (1)
		, _values (v)
		, _frame (0)
		, _window (0)
		, _spots (spots ())
		, _seen (about ().n_params, -1)
		, _now (about ().n_params)
	{
		_values->hold ();
		_w = (int) lrint (about ().width * about ().first_scale);
		_h = (int) lrint (about ().height * about ().first_scale);
	}
	virtual ~View ()
	{
		removed ();
		_values->let_go ();
	}

	tresult PLUGIN_API queryInterface (const TUID id, void** obj)
	{
		if (FUnknownPrivate::iidEqual (id, FUnknown::iid) || FUnknownPrivate::iidEqual (id, IPlugView::iid)) {
			*obj = this;
			addRef ();
			return kResultOk;
		}
		*obj = 0;
		return kNoInterface;
	}
	uint32 PLUGIN_API addRef () { return ++_refs; }
	uint32 PLUGIN_API release ()
	{
		const uint32 n = --_refs;
		if (!n) {
			delete this;
		}
		return n;
	}

	tresult PLUGIN_API isPlatformTypeSupported (FIDString t) { return !strcmp (t, kPlatformTypeHWND) ? kResultTrue : kResultFalse; }
	tresult PLUGIN_API attached (void* parent, FIDString t)
	{
		if (isPlatformTypeSupported (t) != kResultTrue || _window) {
			return kResultFalse;
		}
		/* each plug-in has its own class: two of them may be open at once */
		const std::wstring name = L"OpenLogic " + wide (about ().name);
		WNDCLASSEXW        c    = {};
		c.cbSize                = sizeof (c);
		c.style                 = CS_DBLCLKS;
		c.lpfnWndProc           = &View::proc;
		c.hInstance             = own_module ();
		c.hCursor               = LoadCursor (0, IDC_ARROW);
		c.lpszClassName         = name.c_str ();
		RegisterClassExW (&c);
		_window = CreateWindowExW (0, name.c_str (), L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS, 0, 0, _w, _h, (HWND) parent, 0, own_module (), this);
		if (!_window) {
			return kResultFalse;
		}
		SetTimer (_window, 1, 16, 0);
		return kResultOk;
	}
	tresult PLUGIN_API removed ()
	{
		if (_window) {
			release_knob ();
			KillTimer (_window, 1);
			SetWindowLongPtrW (_window, GWLP_USERDATA, 0);
			DestroyWindow (_window);
			_window = 0;
			UnregisterClassW ((L"OpenLogic " + wide (about ().name)).c_str (), own_module ());
		}
		return kResultOk;
	}
	tresult PLUGIN_API onWheel (float) { return kResultFalse; }
	tresult PLUGIN_API onKeyDown (char16, int16, int16) { return kResultFalse; }
	tresult PLUGIN_API onKeyUp (char16, int16, int16) { return kResultFalse; }
	tresult PLUGIN_API getSize (ViewRect* r)
	{
		*r = ViewRect (0, 0, _w, _h);
		return kResultOk;
	}
	tresult PLUGIN_API onSize (ViewRect* r)
	{
		_w = r->getWidth ();
		_h = r->getHeight ();
		if (_window) {
			SetWindowPos (_window, 0, 0, 0, _w, _h, SWP_NOMOVE | SWP_NOZORDER | SWP_NOACTIVATE);
			InvalidateRect (_window, 0, FALSE);
		}
		return kResultOk;
	}
	tresult PLUGIN_API onFocus (TBool) { return kResultOk; }
	tresult PLUGIN_API setFrame (IPlugFrame* f)
	{
		_frame = f;
		return kResultOk;
	}
	tresult PLUGIN_API canResize () { return kResultTrue; }
	tresult PLUGIN_API checkSizeConstraint (ViewRect* r)
	{
		const double s = std::max (.5, std::min (3., (double) r->getWidth () / about ().width));
		r->right       = r->left + (int32) lrint (about ().width * s);
		r->bottom      = r->top + (int32) lrint (about ().height * s);
		return kResultTrue;
	}

private:
	/** The host may give a bit more or less than what was asked for: it is filled.
	 * If it is much, what is painted keeps its shape */
	double scale () const { return std::min (_w / about ().width, _h / about ().height); }
	bool   fills () const { return fabs (_w / about ().width - _h / about ().height) < .05 * scale (); }
	double sx () const { return fills () ? _w / about ().width : scale (); }
	double sy () const { return fills () ? _h / about ().height : scale (); }

	static LRESULT CALLBACK proc (HWND w, UINT m, WPARAM a, LPARAM b)
	{
		if (m == WM_NCCREATE) {
			SetWindowLongPtrW (w, GWLP_USERDATA, (LONG_PTR) ((CREATESTRUCTW*) b)->lpCreateParams);
		}
		View* v = (View*) GetWindowLongPtrW (w, GWLP_USERDATA);
		return v ? v->message (w, m, a, b) : DefWindowProcW (w, m, a, b);
	}
	LRESULT message (HWND w, UINT m, WPARAM a, LPARAM b)
	{
		const double x = GET_X_LPARAM (b) / sx (), y = GET_Y_LPARAM (b) / sy ();
		switch (m) {
			case WM_PAINT: {
				PAINTSTRUCT p;
				BeginPaint (w, &p);
				draw (w);
				EndPaint (w, &p);
				return 0;
			}
			case WM_ERASEBKGND: return 1;
			case WM_TIMER: follow (); return 0;
			case WM_LBUTTONDOWN: press (x, y); return 0;
			case WM_LBUTTONDBLCLK: {
				const int i = at (x, y);
				if (i >= 0 && _spots[i].kind != Spot::Choice && _spots[i].kind != Spot::Menu) {
					const int q = which (i, y);
					once (q, about ().params[q].unit01 (about ().params[q].def));
					if (_spots[i].kind == Spot::Pad) {
						const int o = _spots[i].also;
						once (o, about ().params[o].unit01 (about ().params[o].def));
					}
				} else {
					press (x, y);
				}
				return 0;
			}
			case WM_LBUTTONUP:
				if (_grab >= 0) {
					release_knob ();
					ReleaseCapture ();
				}
				return 0;
			case WM_CAPTURECHANGED: release_knob (); return 0;
			case WM_MOUSEMOVE: move (x, y, a & MK_SHIFT); return 0;
			case WM_MOUSELEAVE: hover (-1); return 0;
			case WM_MOUSEWHEEL: {
				POINT p = { GET_X_LPARAM (b), GET_Y_LPARAM (b) };
				ScreenToClient (w, &p);
				const int i = at (p.x / sx (), p.y / sy ());
				if (i >= 0 && _spots[i].kind != Spot::Choice) {
					const int    q    = which (i, p.y / sy ()), steps = about ().params[q].steps;
					const double part = steps > 0 && steps < 50 ? 1. / steps : a & MK_SHIFT ? .002 : .02;
					once (q, _values->unit01 (q) + GET_WHEEL_DELTA_WPARAM (a) / 120. * part);
				}
				return 0;
			}
			case WM_RBUTTONUP: sizes (w); return 0;
		}
		return DefWindowProcW (w, m, a, b);
	}

	void draw (HWND w)
	{
		if (!_canvas) {
			_canvas.reset (new D2DCanvas);
		}
		for (int i = 0; i < about ().n_params; ++i) {
			_now[i]  = _values->get (i);
			_seen[i] = _now[i];
		}
		for (int i = 0; i < n_lights; ++i) {
			_lights[i] = _values->light (i);
		}
		if (_canvas->begin (w, sx (), sy ())) {
			Look l = { _now.data (), _hover, _grab, _lights, _held };
			paint (*_canvas, l);
			_canvas->end ();
		}
	}
	/** the host moves them too */
	void follow ()
	{
		for (int i = 0; i < about ().n_params; ++i) {
			if (_seen[i] != _values->get (i)) {
				InvalidateRect (_window, 0, FALSE);
				return;
			}
		}
		for (int i = 0; i < n_lights; ++i) {
			if (_lights[i] != _values->light (i)) {
				InvalidateRect (_window, 0, FALSE);
				return;
			}
		}
	}

	int at (double x, double y) const
	{
		for (size_t i = 0; i < _spots.size (); ++i) {
			Spot const& s = _spots[i];
			if (s.when && !s.when (_now.data ())) {
				continue;
			}
			if (s.kind == Spot::Knob ? hypot (x - s.x, y - s.y) < s.r : x >= s.x && x < s.x + s.w && y >= s.y && y < s.y + s.h) {
				return i;
			}
		}
		return -1;
	}
	/** the control of a spot, or the nearest of the two that it has */
	int which (int i, double y) const
	{
		Spot const& s = _spots[i];
		if (s.also < 0 || s.kind == Spot::Pad) {
			return s.param;
		}
		const double u = 1 - (y - s.y) / s.h, a = _values->unit01 (s.param), b = _values->unit01 (s.also);
		return a == b ? (u < a ? s.param : s.also) : fabs (u - a) < fabs (u - b) ? s.param : s.also;
	}
	void once (int p, double u)
	{
		_values->begin (p);
		_values->set (p, u);
		_values->end (p);
	}
	void press (double x, double y)
	{
		const int i = at (x, y);
		if (i < 0) {
			return;
		}
		if (_spots[i].act) {
			std::vector<double> to (_now);
			_spots[i].act (to.data ());
			for (int q = 0; q < about ().n_params; ++q) {
				if (to[q] != _now[q]) {
					once (q, about ().params[q].unit01 (to[q]));
				}
			}
			InvalidateRect (_window, 0, FALSE);
			return;
		}
		const int p = which (i, y);
		if (_spots[i].kind == Spot::Choice) {
			const bool off = _spots[i].again && fabs (_values->get (p) - _spots[i].worth) < 1e-6;
			const double to = _spots[i].then ? _spots[i].then (_values->get (p), _spots[i].worth) : _spots[i].worth;
			once (p, off ? 0 : about ().params[p].unit01 (to));
		} else if (_spots[i].kind == Spot::Menu) {
			choose (_spots[i], p);
		} else if (GetKeyState (VK_MENU) < 0) {
			once (p, about ().params[p].unit01 (about ().params[p].def));
		} else {
			_grab = i;
			_held = p;
			_x    = x;
			_y    = y;
			_u    = _values->unit01 (p);
			_values->begin (p);
			if (_spots[i].kind == Spot::Pad) {
				_values->begin (_spots[i].also);
				move (x, y, false);
			}
			SetCapture (_window);
		}
		InvalidateRect (_window, 0, FALSE);
	}
	void release_knob ()
	{
		if (_grab >= 0) {
			const int p = _held;
			if (_spots[_grab].kind == Spot::Pad) {
				_values->end (_spots[_grab].also);
			}
			_grab       = -1;
			_held       = -1;
			_values->end (p);
			if (_window) {
				InvalidateRect (_window, 0, FALSE);
			}
		}
	}
	void move (double x, double y, bool fine)
	{
		if (_grab >= 0 && _spots[_grab].kind == Spot::Pad) {
			Spot const& s = _spots[_grab];
			_values->set (s.param, std::max (0., std::min (1., (x - s.x) / s.w)));
			_values->set (s.also, std::max (0., std::min (1., 1 - (y - s.y) / s.h)));
			InvalidateRect (_window, 0, FALSE);
			return;
		}
		if (_grab >= 0) {
			/* step by step, so that Shift does not make it jump */
			_u = std::max (0., std::min (1., _u + (_spots[_grab].across ? x - _x : _y - y) * (_spots[_grab].kind == Spot::Fader ? 1 / _spots[_grab].r : scale () / 200) * (fine ? .1 : 1)));
			_x = x;
			_y = y;
			_values->set (_held, _u);
			InvalidateRect (_window, 0, FALSE);
			return;
		}
		TRACKMOUSEEVENT t = { sizeof (t), TME_LEAVE, _window, 0 };
		TrackMouseEvent (&t);
		hover (at (x, y));
	}
	void hover (int i)
	{
		if (i != _hover) {
			_hover = i;
			InvalidateRect (_window, 0, FALSE);
		}
	}
	/** all that a control can be, with a mark in what it is */
	void choose (Spot const& s, int p)
	{
		Param const& q = about ().params[p];
		HMENU        m = CreatePopupMenu ();
		const int    n = (int) lrint (_values->get (p) - q.lo);
		for (int i = 0; i <= q.steps; ++i) {
			AppendMenuW (m, MF_STRING | (i == n ? MF_CHECKED : 0) | (i && i % 32 == 0 ? MF_MENUBARBREAK : 0), i + 1, wide (q.text (q.lo + i)).c_str ());
		}
		POINT o = { (LONG) lrint (s.x * sx ()), (LONG) lrint ((s.y + s.h) * sy ()) };
		ClientToScreen (_window, &o);
		const int k = TrackPopupMenu (m, TPM_RETURNCMD | TPM_NONOTIFY, o.x, o.y, 0, _window, 0);
		DestroyMenu (m);
		if (k) {
			once (p, q.unit01 (q.lo + k - 1));
		}
	}
	/** the sizes of the View menu of Logic */
	void sizes (HWND w)
	{
		static const int each[] = { 50, 75, 100, 125, 150, 175, 200, 250, 300 };
		HMENU            m      = CreatePopupMenu ();
		for (int s : each) {
			AppendMenuW (m, MF_STRING | (fabs (sx () * 100 - s) < 1 ? MF_CHECKED : 0), s, (std::to_wstring (s) + L" %").c_str ());
		}
		POINT p;
		GetCursorPos (&p);
		const int s = TrackPopupMenu (m, TPM_RETURNCMD | TPM_NONOTIFY, p.x, p.y, 0, w, 0);
		DestroyMenu (m);
		if (s && _frame) {
			ViewRect r (0, 0, (int32) lrint (about ().width * s / 100), (int32) lrint (about ().height * s / 100));
			if (_frame->resizeView (this, &r) == kResultTrue) {
				onSize (&r);
			}
		}
	}

	std::atomic<uint32>        _refs;
	Values*                    _values;
	IPlugFrame*                _frame;
	HWND                       _window;
	int                        _w, _h;
	std::vector<Spot>          _spots;
	std::vector<double>        _seen, _now;
	std::unique_ptr<D2DCanvas> _canvas;
	int                        _hover = -1, _grab = -1, _held = -1;
	double                     _x = 0, _y = 0, _u = 0;
	double                     _lights[n_lights] = {};
};

} // namespace

IPlugView*
make_view (Values* v)
{
	return new View (v);
}

} // namespace OL
