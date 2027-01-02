// Capa VST3 común: un solo objeto hace de componente, procesador y controlador.
#include "efecto.hpp"
#include "wav.hpp"
#include <vst3/vst3.h>
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <windowsx.h>
#include <shellapi.h>
#include <commdlg.h>

using namespace Steinberg;
using namespace Steinberg::Vst;
using namespace ol;

namespace Steinberg {
DEF_CLASS_IID (FUnknown)
DEF_CLASS_IID (IBStream)
DEF_CLASS_IID (IPluginBase)
DEF_CLASS_IID (IPluginFactory)
DEF_CLASS_IID (IPluginFactory2)
DEF_CLASS_IID (IPlugView)
DEF_CLASS_IID (IPlugFrame)
namespace Vst {
DEF_CLASS_IID (IComponent)
DEF_CLASS_IID (IAudioProcessor)
DEF_CLASS_IID (IEditController)
DEF_CLASS_IID (IComponentHandler)
DEF_CLASS_IID (IEventList)
DEF_CLASS_IID (IParameterChanges)
DEF_CLASS_IID (IParamValueQueue)
}
}

static HINSTANCE g_dll;

static void a_16 (const std::string& s, String128 d) { MultiByteToWideChar (CP_UTF8, 0, s.c_str (), -1, (wchar_t*) d, 128); d[127] = 0; }

class Ventana;

class Plugin final : public IComponent, public IAudioProcessor, public IEditController {
public:
	Plugin () : ef (crear_efecto ()) { ef->iniciar (); ef->preparar (48000); }
	~Plugin () { if (mano) mano->release (); }

	tresult PLUGIN_API queryInterface (const TUID id, void** o) SMTG_OVERRIDE
	{
		*o = nullptr;
		if (FUnknownPrivate::iidEqual (id, IAudioProcessor::iid)) *o = static_cast<IAudioProcessor*> (this);
		else if (FUnknownPrivate::iidEqual (id, IEditController::iid)) *o = static_cast<IEditController*> (this);
		else if (FUnknownPrivate::iidEqual (id, IComponent::iid) || FUnknownPrivate::iidEqual (id, IPluginBase::iid) || FUnknownPrivate::iidEqual (id, FUnknown::iid)) *o = static_cast<IComponent*> (this);
		if (!*o) return kNoInterface;
		addRef ();
		return kResultOk;
	}
	uint32 PLUGIN_API addRef () SMTG_OVERRIDE { return ++_refs; }
	uint32 PLUGIN_API release () SMTG_OVERRIDE { uint32 r = --_refs; if (!r) delete this; return r; }

	tresult PLUGIN_API initialize (FUnknown*) SMTG_OVERRIDE { return kResultOk; }
	tresult PLUGIN_API terminate () SMTG_OVERRIDE { return kResultOk; }

	// Componente
	tresult PLUGIN_API getControllerClassId (TUID) SMTG_OVERRIDE { return kNotImplemented; }
	tresult PLUGIN_API setIoMode (IoMode) SMTG_OVERRIDE { return kNotImplemented; }
	int32 PLUGIN_API getBusCount (MediaType t, BusDirection d) SMTG_OVERRIDE
	{
		if (t != kAudio) return d == kOutput && ef->da_notas () ? 1 : 0;
		return (d == kInput ? ef->ficha ().lateral : ef->envio ()) ? 2 : 1;
	}
	tresult PLUGIN_API getBusInfo (MediaType t, BusDirection d, int32 i, BusInfo& b) SMTG_OVERRIDE
	{
		if (i < 0 || i >= getBusCount (t, d)) return kInvalidArgument;
		b.mediaType = t;
		b.direction = d;
		if (t != kAudio) {
			b.channelCount = 1;
			a_16 ("Notes", b.name);
			b.busType = kMain;
			b.flags = BusInfo::kDefaultActive;
			return kResultOk;
		}
		b.channelCount = SpeakerArr::getChannelCount (i ? d == kInput ? arr_lat : arr_env : arr);
		a_16 (i ? d == kInput ? ef->lateral_nombre () : "Send" : d == kInput ? "Input" : "Output", b.name);
		b.busType = i ? kAux : kMain;
		b.flags = i ? 0 : BusInfo::kDefaultActive;
		return kResultOk;
	}
	tresult PLUGIN_API getRoutingInfo (RoutingInfo&, RoutingInfo&) SMTG_OVERRIDE { return kNotImplemented; }
	tresult PLUGIN_API activateBus (MediaType t, BusDirection d, int32 i, TBool) SMTG_OVERRIDE { return i >= 0 && i < getBusCount (t, d) ? kResultOk : kInvalidArgument; }
	tresult PLUGIN_API setActive (TBool a) SMTG_OVERRIDE { if (a) ef->limpiar (); return kResultOk; }

	tresult PLUGIN_API setState (IBStream* s) SMTG_OVERRIDE
	{
		int32 cab[2] = { 0, 0 }, n = 0;
		if (!s || s->read (cab, 8, &n) != kResultOk || n != 8 || cab[0] != MARCA || cab[1] < 0) return kResultFalse;
		for (int i = 0; i < cab[1]; i++) {
			double v;
			if (s->read (&v, 8, &n) != kResultOk || n != 8) break;
			if (i < (int) ef->params ().size () && std::isfinite (v)) ef->pon (i, v);
		}
		int32 k = 0;
		if (s->read (&k, 4, &n) == kResultOk && n == 4 && k > 0 && k < 1 << 26) {
			std::vector<uint8_t> d (k);
			if (s->read (d.data (), k, &n) == kResultOk && n == k) ef->cargar (d.data (), d.size ());
		}
		if (mano) mano->restartComponent (kParamValuesChanged | (ef->latencia () != _latencia ? kLatencyChanged : 0));
		return kResultOk;
	}
	tresult PLUGIN_API getState (IBStream* s) SMTG_OVERRIDE
	{
		int32 cab[2] = { MARCA, (int32) ef->params ().size () };
		if (!s || s->write (cab, 8, nullptr) != kResultOk) return kResultFalse;
		for (int i = 0; i < cab[1]; i++) { double v = ef->val (i); s->write (&v, 8, nullptr); }
		std::vector<uint8_t> d;
		ef->guardar (d);
		int32 k = (int32) d.size ();
		if (k) { s->write (&k, 4, nullptr); s->write (d.data (), k, nullptr); }
		return kResultOk;
	}

	// Procesador
	tresult PLUGIN_API setBusArrangements (SpeakerArrangement* in, int32 ni, SpeakerArrangement* out, int32 no) SMTG_OVERRIDE
	{
		auto vale = [] (SpeakerArrangement a) { return a == SpeakerArr::kMono || a == SpeakerArr::kStereo; };
		if (ni < 1 || no < 1 || in[0] != out[0] || !vale (in[0])) return kResultFalse;
		arr = in[0];
		if (ni > 1 && vale (in[1])) arr_lat = in[1];
		if (no > 1 && vale (out[1])) arr_env = out[1];
		return kResultTrue;
	}
	tresult PLUGIN_API getBusArrangement (BusDirection d, int32 i, SpeakerArrangement& a) SMTG_OVERRIDE
	{
		if (i < 0 || i >= getBusCount (kAudio, d)) return kInvalidArgument;
		a = i ? d == kInput ? arr_lat : arr_env : arr;
		return kResultOk;
	}
	tresult PLUGIN_API canProcessSampleSize (int32 t) SMTG_OVERRIDE { return t == kSample32 ? kResultTrue : kResultFalse; }
	uint32 PLUGIN_API getLatencySamples () SMTG_OVERRIDE { return _latencia = ef->latencia (); }
	tresult PLUGIN_API setupProcessing (ProcessSetup& s) SMTG_OVERRIDE { muestreo = s.sampleRate; ef->preparar (s.sampleRate); return kResultOk; }
	tresult PLUGIN_API setProcessing (TBool) SMTG_OVERRIDE { return kResultOk; }
	uint32 PLUGIN_API getTailSamples () SMTG_OVERRIDE { return (uint32) (ef->latencia () + ef->cola () * muestreo); }
	tresult PLUGIN_API process (ProcessData& d) SMTG_OVERRIDE
	{
		if (d.inputParameterChanges) {
			for (int32 i = 0, k = d.inputParameterChanges->getParameterCount (); i < k; i++) {
				IParamValueQueue* q = d.inputParameterChanges->getParameterData (i);
				int32 n = q ? q->getPointCount () : 0, off;
				ParamValue v;
				ParamID id = q ? q->getParameterId () : 0;
				if (n > 0 && id < ef->params ().size () && q->getPoint (n - 1, off, v) == kResultOk) ef->pon (id, ef->params ()[id].a_valor (v));
			}
		}
		if (const ProcessContext* c = d.processContext) {
			if ((c->state & ProcessContext::kTempoValid) && c->tempo > 1 && ef->tempo.exchange (c->tempo) != c->tempo) ef->cambios++;
			if (c->state & ProcessContext::kProjectTimeMusicValid) ef->posicion = c->projectTimeMusic;
			ef->suena = (c->state & ProcessContext::kPlaying) != 0;
		}
		if (d.numSamples <= 0 || d.numInputs < 1 || d.numOutputs < 1 || !d.outputs[0].numChannels || !d.inputs[0].numChannels) return kResultOk;
		const int ci = d.inputs[0].numChannels, co = d.outputs[0].numChannels;
		const bool lat = d.numInputs > 1 && d.inputs[1].numChannels > 0 && d.inputs[1].channelBuffers32 && d.inputs[1].channelBuffers32[0];
		const bool env = ef->envio ();
		float** sale = env && d.numOutputs > 1 && d.outputs[1].numChannels > 0 ? d.outputs[1].channelBuffers32 : nullptr;
		float tmp[2][BLOQUE], tmp2[2][BLOQUE];
		for (int32 p = 0; p < d.numSamples; p += BLOQUE) {
			int n = std::min<int> (BLOQUE, d.numSamples - p);
			const float* in[2] = { d.inputs[0].channelBuffers32[0] + p, d.inputs[0].channelBuffers32[ci > 1] + p };
			const float* sc[2] = { nullptr, nullptr };
			if (lat) { sc[0] = d.inputs[1].channelBuffers32[0] + p; sc[1] = d.inputs[1].channelBuffers32[d.inputs[1].numChannels > 1] + p; }
			float* out[2] = { tmp[0], tmp[1] };
			if (env) for (int c = 0; c < 2; c++) memset (ef->envia[c] = tmp2[c], 0, n * sizeof (float));
			ef->procesar (in, out, lat ? sc : nullptr, n);
			if (sale) for (int c = 0; c < d.outputs[1].numChannels; c++) if (sale[c]) memcpy (sale[c] + p, tmp2[std::min (c, 1)], n * sizeof (float));
			for (const Nota& q : ef->notas) {
				Event e = {};
				e.sampleOffset = p + q.cuando;
				e.type = q.suena ? Event::kNoteOnEvent : Event::kNoteOffEvent;
				if (q.suena) { e.noteOn.pitch = (int16) q.nota; e.noteOn.velocity = q.fuerza; e.noteOn.noteId = -1; }
				else { e.noteOff.pitch = (int16) q.nota; e.noteOff.noteId = -1; }
				if (d.outputEvents) d.outputEvents->addEvent (e);
			}
			ef->notas.clear ();
			if (ef->suena) ef->posicion = ef->posicion + n * ef->tempo / 60 / muestreo;
			for (int c = 0; c < co; c++) memcpy (d.outputs[0].channelBuffers32[c] + p, tmp[std::min (c, 1)], n * sizeof (float));
		}
		d.outputs[0].silenceFlags = 0;
		if (sale) d.outputs[1].silenceFlags = 0;
		return kResultOk;
	}

	// Controlador
	tresult PLUGIN_API setComponentState (IBStream* s) SMTG_OVERRIDE { return setState (s); }
	int32 PLUGIN_API getParameterCount () SMTG_OVERRIDE { return ef->params ().size (); }
	tresult PLUGIN_API getParameterInfo (int32 i, ParameterInfo& f) SMTG_OVERRIDE
	{
		if (i < 0 || i >= getParameterCount ()) return kInvalidArgument;
		const Param& p = ef->params ()[i];
		f.id = i;
		a_16 (p.nombre, f.title);
		a_16 (p.nombre, f.shortTitle);
		a_16 (p.unidad, f.units);
		f.stepCount = p.escala == Escala::Pasos ? (int32) std::lround (p.max - p.min) : 0;
		f.defaultNormalizedValue = p.a_normal (p.def);
		f.unitId = 0;
		f.flags = ParameterInfo::kCanAutomate | (f.stepCount > 1 ? ParameterInfo::kIsList : 0);
		return kResultOk;
	}
	tresult PLUGIN_API getParamStringByValue (ParamID i, ParamValue v, String128 s) SMTG_OVERRIDE
	{
		if (i >= ef->params ().size ()) return kInvalidArgument;
		a_16 (ef->params ()[i].texto (ef->params ()[i].a_valor (v), false), s);
		return kResultOk;
	}
	tresult PLUGIN_API getParamValueByString (ParamID i, TChar* s, ParamValue& v) SMTG_OVERRIDE
	{
		if (i >= ef->params ().size () || !s) return kInvalidArgument;
		const Param& p = ef->params ()[i];
		char b[256] = "";
		WideCharToMultiByte (CP_UTF8, 0, (const wchar_t*) s, -1, b, sizeof b - 1, nullptr, nullptr);
		for (size_t k = 0; k < p.pasos.size (); k++) if (!strcmp (b, p.pasos[k])) { v = p.a_normal (p.min + k); return kResultOk; }
		char* fin;
		double x = strtod (b, &fin);
		if (fin == b) return kResultFalse;
		v = p.a_normal (x);
		return kResultOk;
	}
	ParamValue PLUGIN_API normalizedParamToPlain (ParamID i, ParamValue v) SMTG_OVERRIDE { return i < ef->params ().size () ? ef->params ()[i].a_valor (v) : v; }
	ParamValue PLUGIN_API plainParamToNormalized (ParamID i, ParamValue v) SMTG_OVERRIDE { return i < ef->params ().size () ? ef->params ()[i].a_normal (v) : v; }
	ParamValue PLUGIN_API getParamNormalized (ParamID i) SMTG_OVERRIDE { return i < ef->params ().size () ? ef->params ()[i].a_normal (ef->val (i)) : 0; }
	tresult PLUGIN_API setParamNormalized (ParamID i, ParamValue v) SMTG_OVERRIDE
	{
		if (i >= ef->params ().size ()) return kInvalidArgument;
		ef->pon (i, ef->params ()[i].a_valor (v));
		return kResultOk;
	}
	tresult PLUGIN_API setComponentHandler (IComponentHandler* m) SMTG_OVERRIDE
	{
		if (m) m->addRef ();
		if (mano) mano->release ();
		mano = m;
		return kResultOk;
	}
	IPlugView* PLUGIN_API createView (FIDString n) SMTG_OVERRIDE;

	/** Desde la ventana. Avisa también de un cambio de latencia. */
	void editar (int i, double normal)
	{
		ef->pon (i, ef->params ()[i].a_valor (normal));
		if (!mano) return;
		mano->performEdit (i, getParamNormalized (i));
		if (ef->latencia () != _latencia) mano->restartComponent (kLatencyChanged);
	}
	/** La latencia también puede cambiar sin tocar ningún mando. */
	void vigila () { if (mano && ef->latencia () != _latencia) mano->restartComponent (kLatencyChanged); }
	/** Un cambio completo desde la ventana, con los que arrastra. */
	void editar_uno (int i, double valor)
	{
		if (mano) mano->beginEdit (i);
		editar (i, ef->params ()[i].a_normal (valor));
		if (mano) mano->endEdit (i);
	}

	std::unique_ptr<Efecto> ef;
	IComponentHandler* mano = nullptr;

private:
	enum { MARCA = 0x314c4f45, BLOQUE = 512 };
	std::atomic<uint32> _refs { 1 };
	double muestreo = 48000;
	SpeakerArrangement arr = SpeakerArr::kStereo, arr_lat = SpeakerArr::kStereo, arr_env = SpeakerArr::kStereo;
	int _latencia = 0;
};

class Ventana final : public IPlugView {
public:
	explicit Ventana (Plugin* p) : _p (p) { _p->addRef (); }
	~Ventana () { removed (); _p->release (); }

	tresult PLUGIN_API queryInterface (const TUID id, void** o) SMTG_OVERRIDE
	{
		if (FUnknownPrivate::iidEqual (id, IPlugView::iid) || FUnknownPrivate::iidEqual (id, FUnknown::iid)) { *o = this; addRef (); return kResultOk; }
		*o = nullptr;
		return kNoInterface;
	}
	uint32 PLUGIN_API addRef () SMTG_OVERRIDE { return ++_refs; }
	uint32 PLUGIN_API release () SMTG_OVERRIDE { uint32 r = --_refs; if (!r) delete this; return r; }
	tresult PLUGIN_API isPlatformTypeSupported (FIDString t) SMTG_OVERRIDE { return strcmp (t, kPlatformTypeHWND) ? kResultFalse : kResultTrue; }
	tresult PLUGIN_API attached (void* padre, FIDString t) SMTG_OVERRIDE
	{
		if (isPlatformTypeSupported (t) != kResultTrue || _w) return kResultFalse;
		static ATOM clase = 0;
		if (!clase) {
			WNDCLASSEXW c = {};
			c.cbSize = sizeof c;
			c.style = CS_DBLCLKS;
			c.lpfnWndProc = proc;
			c.hInstance = g_dll;
			c.hCursor = LoadCursor (nullptr, IDC_ARROW);
			wchar_t n[64];
			wsprintfW (n, L"OpenLogicEfecto%p", (void*) g_dll);
			c.lpszClassName = n;
			clase = RegisterClassExW (&c);
		}
		_w = CreateWindowExW (0, MAKEINTATOM (clase), L"", WS_CHILD | WS_VISIBLE, 0, 0, ancho (), alto (), (HWND) padre, nullptr, g_dll, this);
		if (!_w) return kResultFalse;
		SetTimer (_w, 1, 33, nullptr);
		DragAcceptFiles (_w, TRUE);
		return kResultOk;
	}
	tresult PLUGIN_API removed () SMTG_OVERRIDE
	{
		if (_w) { soltar (); KillTimer (_w, 1); SetWindowLongPtrW (_w, GWLP_USERDATA, 0); DestroyWindow (_w); _w = nullptr; }
		return kResultOk;
	}
	tresult PLUGIN_API onWheel (float d) SMTG_OVERRIDE { POINT q; GetCursorPos (&q); if (_w) ScreenToClient (_w, &q); rueda (q.x, q.y, d); return kResultOk; }
	tresult PLUGIN_API onKeyDown (char16, int16, int16) SMTG_OVERRIDE { return kResultFalse; }
	tresult PLUGIN_API onKeyUp (char16, int16, int16) SMTG_OVERRIDE { return kResultFalse; }
	tresult PLUGIN_API getSize (ViewRect* r) SMTG_OVERRIDE { *r = ViewRect (0, 0, ancho (), alto ()); return kResultOk; }
	tresult PLUGIN_API onSize (ViewRect*) SMTG_OVERRIDE { return kResultOk; }
	tresult PLUGIN_API onFocus (TBool) SMTG_OVERRIDE { return kResultOk; }
	tresult PLUGIN_API setFrame (IPlugFrame*) SMTG_OVERRIDE { return kResultOk; }
	tresult PLUGIN_API canResize () SMTG_OVERRIDE { return kResultFalse; }
	tresult PLUGIN_API checkSizeConstraint (ViewRect* r) SMTG_OVERRIDE { return getSize (r); }

private:
	Plugin* _p;
	std::atomic<uint32> _refs { 1 };
	HWND _w = nullptr;
	float _esc = 1;
	Zona _z {};
	bool _arrastra = false;
	int _my = 0, _mx = 0;
	double _n = 0, _n2 = 0;
	uint32 _visto = 0;
	UINT _cada = 33;

	int ancho () const { return (int) std::lround (_p->ef->ficha ().ancho * _esc); }
	int alto () const { return (int) std::lround (_p->ef->ficha ().alto * _esc); }

	bool busca (int x, int y, Zona& z) const
	{
		float X = x / _esc, Y = y / _esc;
		auto& v = _p->ef->zonas;
		for (auto i = v.rbegin (); i != v.rend (); ++i) if (X >= i->x && X < i->x + i->w && Y >= i->y && Y < i->y + i->h) { z = *i; return true; }
		return false;
	}
	void ratonea (int fase, int x, int y, bool mayus, bool alt)
	{
		_p->ef->raton (_z.param, fase, x / _esc, y / _esc, mayus, alt);
		manda ();
	}
	void manda ()
	{
		std::vector<std::pair<int, double>> v;
		v.swap (_p->ef->mandar);
		for (auto& o : v) _p->editar_uno (o.first, o.second);
		InvalidateRect (_w, nullptr, FALSE);
	}
	void editar (int i, double n)
	{
		if (_p->mano && !_arrastra) _p->mano->beginEdit (i);
		_p->editar (i, std::clamp (n, 0., 1.));
		if (_p->mano && !_arrastra) _p->mano->endEdit (i);
		for (auto& o : _p->ef->seguir (i)) _p->editar_uno (o.first, o.second);
		InvalidateRect (_w, nullptr, FALSE);
	}
	void soltar ()
	{
		if (!_arrastra) return;
		_arrastra = false;
		if (_z.tipo == Zona::Raton) {
			ratonea (2, _mx, _my, false, false);
			if (GetCapture () == _w) ReleaseCapture ();
			return;
		}
		if (_p->mano) _p->mano->endEdit (_z.param);
		if (_p->mano && _z.tipo == Zona::Plano) _p->mano->endEdit (_z.param2);
		if (GetCapture () == _w) ReleaseCapture ();
	}
	void pulsar (int x, int y)
	{
		if (!busca (x, y, _z)) return;
		if (_z.tipo == Zona::Accion) return acciones ();
		if (_z.tipo == Zona::Guardar) return guardar ();
		if (_z.tipo == Zona::Raton) {
			_mx = x; _my = y;
			ratonea (0, x, y, GetKeyState (VK_SHIFT) < 0, GetKeyState (VK_MENU) < 0);
			_arrastra = true;
			SetCapture (_w);
			return;
		}
		const Param& p = _p->ef->params ()[_z.param];
		if (GetKeyState (VK_MENU) < 0) return editar (_z.param, p.a_normal (p.def)); // Alt clic: valor de fábrica
		if (_z.tipo == Zona::Opcion) return editar (_z.param, p.a_normal (_z.valor));
		if (_z.tipo == Zona::Boton) {
			double v = _p->ef->val (_z.param) + 1;
			return editar (_z.param, p.a_normal (v > p.max ? p.min : v));
		}
		if (_z.tipo == Zona::Menu) return menu (p);
		_n = p.a_normal (_p->ef->val (_z.param));
		_mx = x; _my = y;
		if (_p->mano) _p->mano->beginEdit (_z.param);
		if (_z.tipo == Zona::Plano) {
			_n2 = _p->ef->params ()[_z.param2].a_normal (_p->ef->val (_z.param2));
			if (_p->mano) _p->mano->beginEdit (_z.param2);
		}
		_arrastra = true;
		SetCapture (_w);
	}
	void acciones ()
	{
		const int id = _z.param;
		auto v = _p->ef->acciones (id);
		HMENU m = CreatePopupMenu ();
		for (size_t i = 0; i < v.size (); i++) {
			wchar_t t[128];
			MultiByteToWideChar (CP_UTF8, 0, v[i], -1, t, 128);
			AppendMenuW (m, MF_STRING, i + 1, t);
		}
		POINT q = { (LONG) (_z.x * _esc), (LONG) ((_z.y + _z.h) * _esc) };
		ClientToScreen (_w, &q);
		int r = TrackPopupMenu (m, TPM_RETURNCMD | TPM_NONOTIFY, q.x, q.y, 0, _w, nullptr);
		DestroyMenu (m);
		if (r && _p->ef->accion (id, r - 1)) {
			wchar_t ruta[1024] = L"";
			OPENFILENAMEW o = {};
			o.lStructSize = sizeof o;
			o.hwndOwner = _w;
			o.lpstrFilter = L"WAV\0*.wav\0";
			o.lpstrFile = ruta;
			o.nMaxFile = 1024;
			o.Flags = OFN_FILEMUSTEXIST | OFN_NOCHANGEDIR;
			if (GetOpenFileNameW (&o)) abrir (id, ruta);
		}
		manda ();
		InvalidateRect (_w, nullptr, FALSE);
	}
	void guardar ()
	{
		wchar_t ruta[1024], ext[16];
		MultiByteToWideChar (CP_UTF8, 0, _p->ef->archivo.c_str (), -1, ruta, 1024);
		MultiByteToWideChar (CP_UTF8, 0, _p->ef->extension (), -1, ext, 16);
		wchar_t filtro[64] = {};
		wsprintfW (filtro, L"%s", ext);
		wsprintfW (filtro + lstrlenW (ext) + 1, L"*.%s", ext);
		OPENFILENAMEW o = {};
		o.lStructSize = sizeof o;
		o.hwndOwner = _w;
		o.lpstrFilter = filtro;
		o.lpstrFile = ruta;
		o.nMaxFile = 1024;
		o.lpstrDefExt = ext;
		o.Flags = OFN_OVERWRITEPROMPT | OFN_PATHMUSTEXIST | OFN_NOCHANGEDIR;
		const int id = _z.param;
		if (GetSaveFileNameW (&o)) {
			char t[3072] = "";
			WideCharToMultiByte (CP_UTF8, 0, ruta, -1, t, sizeof t, nullptr, nullptr);
			_p->ef->destino (id, t);
		}
		InvalidateRect (_w, nullptr, FALSE);
	}
	void abrir (int id, const wchar_t* ruta)
	{
		std::vector<float> v[2];
		int sr = 0;
		const wchar_t* n = ruta;
		for (const wchar_t* p = ruta; *p; p++) if (*p == L'\\' || *p == L'/') n = p + 1;
		char t[512] = "";
		WideCharToMultiByte (CP_UTF8, 0, n, -1, t, sizeof t, nullptr, nullptr);
		_p->ef->archivo = t;
		if (leer_wav (_wfopen (ruta, L"rb"), v, sr)) _p->ef->audio (id, v, sr);
	}
	void soltado (HDROP h)
	{
		POINT q;
		wchar_t ruta[1024];
		DragQueryPoint (h, &q);
		if (DragQueryFileW (h, 0, ruta, 1024)) for (const Zona& z : _p->ef->zonas) {
			const float X = q.x / _esc, Y = q.y / _esc;
			if (z.tipo == Zona::Accion && X >= z.x && X < z.x + z.w && Y >= z.y && Y < z.y + z.h) { abrir (z.param, ruta); break; }
		}
		DragFinish (h);
		manda ();
		InvalidateRect (_w, nullptr, FALSE);
	}
	void menu (const Param& p)
	{
		HMENU m = CreatePopupMenu ();
		for (size_t i = 0; i < p.pasos.size (); i++) {
			wchar_t t[128];
			MultiByteToWideChar (CP_UTF8, 0, p.pasos[i], -1, t, 128);
			AppendMenuW (m, MF_STRING | (p.min + i == _p->ef->val (_z.param) ? MF_CHECKED : 0), i + 1, t);
		}
		POINT q = { (LONG) (_z.x * _esc), (LONG) ((_z.y + _z.h) * _esc) };
		ClientToScreen (_w, &q);
		int r = TrackPopupMenu (m, TPM_RETURNCMD | TPM_NONOTIFY, q.x, q.y, 0, _w, nullptr);
		DestroyMenu (m);
		if (r) editar (_z.param, p.a_normal (p.min + r - 1));
	}
	void mover (int x, int y)
	{
		if (!_arrastra) return;
		if (_z.tipo == Zona::Raton) {
			_mx = x; _my = y;
			ratonea (1, x, y, GetKeyState (VK_SHIFT) < 0, false);
			return;
		}
		float d = _z.tipo == Zona::Horizontal || _z.tipo == Zona::Plano ? x - _mx : _my - y, e = _my - y;
		if (GetKeyState (VK_SHIFT) < 0) { d /= 10; e /= 10; } // Mayúsculas: ajuste fino
		_mx = x; _my = y;
		_n = std::clamp (_n + d / (_z.recorrido * _esc), 0., 1.);
		editar (_z.param, _n);
		if (_z.tipo == Zona::Plano) {
			_n2 = std::clamp (_n2 + e / (_z.recorrido2 * _esc), 0., 1.);
			editar (_z.param2, _n2);
		}
	}
	void rueda (int x, int y, float d)
	{
		Zona z;
		if (_arrastra || !busca (x, y, z) || z.tipo == Zona::Boton || z.tipo == Zona::Opcion || z.tipo >= Zona::Raton) return;
		const Param& p = _p->ef->params ()[z.param];
		editar (z.param, p.a_normal (_p->ef->val (z.param)) + (z.recorrido < 0 ? -d : d) * (p.escala == Escala::Pasos ? 1 / std::max (1., p.max - p.min) : .02));
	}
	void pintar ()
	{
		const DWORD t0 = GetTickCount ();
		_visto = _p->ef->cambios.load (std::memory_order_relaxed);
		PAINTSTRUCT ps;
		HDC dc = BeginPaint (_w, &ps);
		Lienzo l (_p->ef->ficha ().ancho, _p->ef->ficha ().alto, _esc, &fuente_comun ());
		_p->ef->zonas.clear ();
		_p->ef->pintar (l);
		BITMAPINFO b = {};
		b.bmiHeader.biSize = sizeof b.bmiHeader;
		b.bmiHeader.biWidth = l.w;
		b.bmiHeader.biHeight = -l.h;
		b.bmiHeader.biPlanes = 1;
		b.bmiHeader.biBitCount = 32;
		SetDIBitsToDevice (dc, 0, 0, l.w, l.h, 0, 0, 0, l.h, l.px.data (), &b, DIB_RGB_COLORS);
		EndPaint (_w, &ps);
		// Si dibujar cuesta, se espacia: la ventana nunca ocupa más de un tercio de un núcleo
		const UINT c = std::max<UINT> (33, 3 * (UINT) (GetTickCount () - t0));
		if (c > _cada * 5 / 4 || c < _cada * 3 / 4) SetTimer (_w, 1, _cada = c, nullptr);
	}
	static LRESULT CALLBACK proc (HWND w, UINT m, WPARAM a, LPARAM b)
	{
		if (m == WM_NCCREATE) SetWindowLongPtrW (w, GWLP_USERDATA, (LONG_PTR) ((CREATESTRUCTW*) b)->lpCreateParams);
		Ventana* v = (Ventana*) GetWindowLongPtrW (w, GWLP_USERDATA);
		if (!v || m == WM_NCCREATE) return DefWindowProcW (w, m, a, b);
		v->_w = w;
		switch (m) {
			case WM_PAINT: v->pintar (); return 0;
			case WM_ERASEBKGND: return 1;
			case WM_DROPFILES: v->soltado ((HDROP) a); return 0;
			case WM_TIMER: v->_p->vigila (); if (v->_p->ef->animado () || v->_visto != v->_p->ef->cambios.load (std::memory_order_relaxed)) InvalidateRect (w, nullptr, FALSE); return 0;
			case WM_LBUTTONDOWN: case WM_LBUTTONDBLCLK: v->pulsar (GET_X_LPARAM (b), GET_Y_LPARAM (b)); return 0;
			case WM_MOUSEMOVE: v->mover (GET_X_LPARAM (b), GET_Y_LPARAM (b)); return 0;
			case WM_LBUTTONUP: case WM_CAPTURECHANGED: v->soltar (); return 0;
			case WM_MOUSEWHEEL: { POINT q = { GET_X_LPARAM (b), GET_Y_LPARAM (b) }; ScreenToClient (w, &q); v->rueda (q.x, q.y, GET_WHEEL_DELTA_WPARAM (a) / 120.f); return 0; }
		}
		return DefWindowProcW (w, m, a, b);
	}
};

IPlugView* PLUGIN_API Plugin::createView (FIDString n) { return n && !strcmp (n, ViewType::kEditor) ? new Ventana (this) : nullptr; }

class Fabrica final : public IPluginFactory2 {
public:
	tresult PLUGIN_API queryInterface (const TUID id, void** o) SMTG_OVERRIDE
	{
		if (FUnknownPrivate::iidEqual (id, IPluginFactory2::iid) || FUnknownPrivate::iidEqual (id, IPluginFactory::iid) || FUnknownPrivate::iidEqual (id, FUnknown::iid)) { *o = this; return kResultOk; }
		*o = nullptr;
		return kNoInterface;
	}
	uint32 PLUGIN_API addRef () SMTG_OVERRIDE { return 1; }
	uint32 PLUGIN_API release () SMTG_OVERRIDE { return 1; }
	tresult PLUGIN_API getFactoryInfo (PFactoryInfo* i) SMTG_OVERRIDE
	{
		memset (i, 0, sizeof *i);
		strcpy (i->vendor, "OpenLogic");
		strcpy (i->url, "https://github.com/openlogic-daw/OpenLogic");
		i->flags = PFactoryInfo::kUnicode;
		return kResultOk;
	}
	int32 PLUGIN_API countClasses () SMTG_OVERRIDE { return 1; }
	tresult PLUGIN_API getClassInfo (int32 n, PClassInfo* i) SMTG_OVERRIDE
	{
		if (n) return kInvalidArgument;
		memset (i, 0, sizeof *i);
		uid (i->cid);
		i->cardinality = PClassInfo::kManyInstances;
		strcpy (i->category, kVstAudioEffectClass);
		strcpy (i->name, ficha ().nombre);
		return kResultOk;
	}
	tresult PLUGIN_API getClassInfo2 (int32 n, PClassInfo2* i) SMTG_OVERRIDE
	{
		if (n) return kInvalidArgument;
		memset (i, 0, sizeof *i);
		uid (i->cid);
		i->cardinality = PClassInfo::kManyInstances;
		strcpy (i->category, kVstAudioEffectClass);
		strcpy (i->name, ficha ().nombre);
		strcpy (i->subCategories, ficha ().categoria);
		strcpy (i->vendor, "OpenLogic");
		strcpy (i->version, "1.0.0");
		strcpy (i->sdkVersion, "VST 3.7");
		return kResultOk;
	}
	tresult PLUGIN_API createInstance (FIDString cid, FIDString iid, void** o) SMTG_OVERRIDE
	{
		TUID u;
		uid (u);
		*o = nullptr;
		if (memcmp (cid, u, 16)) return kNoInterface;
		Plugin* p = new Plugin;
		tresult r = p->queryInterface (iid, o);
		p->release ();
		return r;
	}

private:
	static const Ficha& ficha () { static std::unique_ptr<Efecto> e = crear_efecto (); return e->ficha (); }
	static void uid (TUID t) { const uint32_t* u = ficha ().uid; const TUID i = INLINE_UID (u[0], u[1], u[2], u[3]); memcpy (t, i, 16); }
};

extern "C" __declspec (dllexport) IPluginFactory* PLUGIN_API GetPluginFactory () { static Fabrica f; return &f; }
extern "C" __declspec (dllexport) bool InitDll () { return true; }
extern "C" __declspec (dllexport) bool ExitDll () { return true; }
BOOL WINAPI DllMain (HINSTANCE h, DWORD r, LPVOID) { if (r == DLL_PROCESS_ATTACH) g_dll = h; return TRUE; }
