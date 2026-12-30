// Anfitrión mínimo de Windows para probar un .vst3 sin abrir OpenLogic:
//   anfitrion efecto.vst3 entrada.wav salida.wav ventana.bmp [i=normal …]
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstdint>
#include <vector>
#include "pluginterfaces/base/ipluginbase.h"
#include "pluginterfaces/gui/iplugview.h"
#include "pluginterfaces/vst/ivstaudioprocessor.h"
#include "pluginterfaces/vst/ivstcomponent.h"
#include "pluginterfaces/vst/ivsteditcontroller.h"
using namespace Steinberg;
using namespace Steinberg::Vst;

namespace Steinberg {
DEF_CLASS_IID (FUnknown)
DEF_CLASS_IID (IPluginBase)
DEF_CLASS_IID (IPluginFactory)
DEF_CLASS_IID (IPlugView)
namespace Vst {
DEF_CLASS_IID (IComponent)
DEF_CLASS_IID (IAudioProcessor)
DEF_CLASS_IID (IEditController)
}
}

static int falla (const char* t) { printf ("FALLO: %s\n", t); return 1; }

int main (int c, char** v)
{
	if (c < 5) return 1;
	HMODULE m = LoadLibraryA (v[1]);
	if (!m) { printf ("%s: error %lu\n", v[1], GetLastError ()); return falla ("LoadLibrary"); }
	if (auto i = (bool (*) ()) GetProcAddress (m, "InitDll")) i ();
	auto g = (IPluginFactory* (PLUGIN_API*) ()) GetProcAddress (m, "GetPluginFactory");
	if (!g) return falla ("GetPluginFactory");
	IPluginFactory* f = g ();
	PClassInfo ci;
	if (f->countClasses () != 1 || f->getClassInfo (0, &ci) != kResultOk) return falla ("clase");
	printf ("%s (%s)\n", ci.name, ci.category);
	IComponent* co = nullptr;
	if (f->createInstance (ci.cid, IComponent::iid, (void**) &co) != kResultOk || !co) return falla ("createInstance");
	if (co->initialize (nullptr) != kResultOk) return falla ("initialize");
	IAudioProcessor* p = nullptr;
	IEditController* e = nullptr;
	co->queryInterface (IAudioProcessor::iid, (void**) &p);
	co->queryInterface (IEditController::iid, (void**) &e);
	if (!p || !e) return falla ("interfaces");
	int np = e->getParameterCount ();
	for (int i = 0; i < np; i++) {
		ParameterInfo q = {};
		String128 t = {};
		e->getParameterInfo (i, q);
		e->getParamStringByValue (q.id, q.defaultNormalizedValue, t);
		printf ("  %d %ls = %ls %ls\n", i, (wchar_t*) q.title, (wchar_t*) t, (wchar_t*) q.units);
	}
	for (int i = 5; i < c; i++) { int k; double x; if (sscanf (v[i], "%d=%lf", &k, &x) == 2) e->setParamNormalized (k, x); }

	FILE* in = fopen (v[2], "rb");
	if (!in) return falla ("entrada");
	char id[4]; uint32_t n = 0, sr = 48000;
	fseek (in, 12, SEEK_SET);
	while (fread (id, 1, 4, in) == 4 && fread (&n, 4, 1, in) == 1 && memcmp (id, "data", 4)) fseek (in, n, SEEK_CUR);
	std::vector<float> d (n / 4);
	fread (d.data (), 4, d.size (), in);
	fclose (in);
	ProcessSetup s = { kRealtime, kSample32, 512, (double) sr };
	if (p->setupProcessing (s) != kResultOk) return falla ("setupProcessing");
	int nb = co->getBusCount (kAudio, kInput);
	co->activateBus (kAudio, kInput, 0, true);
	co->activateBus (kAudio, kOutput, 0, true);
	co->setActive (true);
	p->setProcessing (true);
	const size_t N = d.size () / 2, lat = p->getLatencySamples ();
	std::vector<float> L (512), R (512), l (512), r (512), o (2 * N);
	for (size_t i = 0; i < N + lat; i += 512) {
		for (size_t k = 0; k < 512; k++) { L[k] = i + k < N ? d[2 * (i + k)] : 0; R[k] = i + k < N ? d[2 * (i + k) + 1] : 0; }
		float* a[2] = { L.data (), R.data () }; float* b[2] = { l.data (), r.data () };
		AudioBusBuffers bi[2], bo;
		bi[0].numChannels = 2; bi[0].channelBuffers32 = a; bo.numChannels = 2; bo.channelBuffers32 = b;
		ProcessData pd;
		pd.processMode = kRealtime; pd.symbolicSampleSize = kSample32; pd.numSamples = 512;
		pd.numInputs = nb; pd.numOutputs = 1; pd.inputs = bi; pd.outputs = &bo;
		if (p->process (pd) != kResultOk) return falla ("process");
		for (size_t k = 0; k < 512; k++) if (i + k >= lat && i + k - lat < N) { o[2 * (i + k - lat)] = l[k]; o[2 * (i + k - lat) + 1] = r[k]; }
	}
	FILE* f2 = fopen (v[3], "wb");
	uint32_t h[11] = { 0x46464952, 36 + (uint32_t) (N * 8), 0x45564157, 0x20746d66, 16, 0x00020003, sr, sr * 8, 0x00200008, 0x61746164, (uint32_t) (N * 8) };
	fwrite (h, 4, 11, f2);
	fwrite (o.data (), 4, o.size (), f2);
	fclose (f2);
	printf ("entradas %d, latencia %zu, audio hecho\n", nb, lat);

	IPlugView* w = e->createView (ViewType::kEditor);
	ViewRect z;
	if (!w || w->getSize (&z) != kResultOk) return falla ("ventana");
	int W = z.getWidth (), H = z.getHeight ();
	HWND pa = CreateWindowA ("STATIC", ci.name, WS_POPUP | WS_VISIBLE, 40, 40, W, H, nullptr, nullptr, nullptr, nullptr);
	if (w->attached (pa, kPlatformTypeHWND) != kResultOk) return falla ("attached");
	for (DWORD t = GetTickCount (); GetTickCount () - t < 600;) { MSG q; while (PeekMessage (&q, nullptr, 0, 0, PM_REMOVE)) DispatchMessage (&q); Sleep (10); }
	HWND hijo = GetWindow (pa, GW_CHILD);
	HDC dc = GetDC (hijo), mdc = CreateCompatibleDC (dc);
	BITMAPINFO bi = {};
	bi.bmiHeader = { sizeof (BITMAPINFOHEADER), W, H, 1, 24, BI_RGB };
	void* px;
	HBITMAP bm = CreateDIBSection (dc, &bi, DIB_RGB_COLORS, &px, nullptr, 0);
	SelectObject (mdc, bm);
	BitBlt (mdc, 0, 0, W, H, dc, 0, 0, SRCCOPY);
	GdiFlush ();
	uint32_t tam = ((W * 3 + 3) & ~3) * H;
	BITMAPFILEHEADER bf = { 0x4d42, 54 + tam, 0, 0, 54 };
	f2 = fopen (v[4], "wb");
	fwrite (&bf, 1, 14, f2); fwrite (&bi.bmiHeader, 1, 40, f2); fwrite (px, 1, tam, f2);
	fclose (f2);
	w->removed ();
	w->release ();
	p->setProcessing (false);
	co->setActive (false);
	p->release (); e->release (); co->terminate (); co->release ();
	printf ("ventana %dx%d, cerrado bien\n", W, H);
	return 0;
}
