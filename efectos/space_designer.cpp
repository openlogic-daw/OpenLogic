// Space Designer: reverberación por convolución, con una respuesta sintetizada o la de un archivo, y sus envolventes.
#include "nucleo/convlarga.hpp"
#include "nucleo/eq_salida.hpp"
#include "nucleo/respuesta.hpp"
#include <array>
#include <chrono>
#include <condition_variable>
#include <mutex>
#include <thread>
using namespace ol;

namespace {

enum { MODO, SECO, MOJADO, PREVIO, P_NOTA, P_FIG, LARGO, PARTE, TAMANO, ENTRADA, CALIDAD, DESDE, REVES, LATENCIA, COMPENSA,
	VOL, V_INI, V_ATA, V_DEC, V_FIN, V_EXP, V_ASA, FIL = V_ASA + 8, F_TIPO, F_RES, F_INI, F_ATA, F_MED, F_DEC, F_FIN, F_ASA,
	DEN = F_ASA + 8, D_INI, D_RAMPA, D_FIN, D_FORMA, CRUCE, LO, HI, EQ, BANDA, TOTAL = BANDA + 24 };
enum { Z_BANDA = 100, Z_PESTANA = 120, Z_VISTA = 130, Z_NUDO = 140, Z_ASA = 150, Z_MENU = 200, Z_ARCHIVO };
enum { V_VOL, V_FIL, V_DEN, V_EQ };

const Color VIVO = Color::hex (0xf0714e), TINTA = Color::hex (0x2b2c2d), PAPEL = Color::hex (0xdedede), EJE = Color::hex (0x5c6168), GRIS = Color::hex (0xa3a6a9);
const uint32_t TINTE[4] = { 0x7fc6fc, 0xe4d265, 0x8bd37d, 0xf0714e };
constexpr float GX0 = 28, GX1 = 998, GY0 = 107, GY1 = 343;

struct Figura { const char* t; double redondas; };
const std::vector<Figura>& figuras ()
{
	static const std::vector<Figura> f = { { "None", 0 }, { "1/128", 1 / 128. }, { "1/64t", 1 / 96. }, { "1/64", 1 / 64. }, { "1/32t", 1 / 48. }, { "1/64d", 3 / 128. }, { "1/32", 1 / 32. }, { "1/16t", 1 / 24. }, { "1/32d", 3 / 64. }, { "1/16", 1 / 16. }, { "1/8t", 1 / 12. }, { "1/16d", 3 / 32. }, { "1/8", 1 / 8. }, { "1/4t", 1 / 6. }, { "1/8d", 3 / 16. }, { "1/4", 1 / 4. }, { "1/2t", 1 / 3. }, { "1/4d", 3 / 8. }, { "1/2", 1 / 2. } };
	return f;
}
/** Recorrido de Dry y Wet: -10 dB a media altura y silencio abajo. */
std::vector<double> niveles () { std::vector<double> p; for (int i = 0; i <= 40; i++) p.push_back (i ? 34.4 * std::log10 (i / 40.) : -100); return p; }

class SpaceDesigner final : public Efecto {
public:
	SpaceDesigner () : _eq (*this, BANDA, EQ, Z_BANDA, { 110.5f, 260.5f, 4.72f, 128, 394, 396, 426.5f }) {}
	~SpaceDesigner () { parar (); }

	const Ficha& ficha () const override
	{
		static const Ficha f = { "Space Designer", "Fx|Reverb", { 0x4f4c5370, 0x61636544, 0x65736967, 0x20200001 }, 1028, 706, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = [] {
			const std::vector<const char*> si = { "Off", "On" };
			std::vector<const char*> notas;
			for (auto& q : figuras ()) notas.push_back (q.t);
			auto pct = [] (const char* n, double d) { return Param { n, "%", 0, 100, d, Escala::Lineal, 0 }; };
			std::vector<Param> v = {
				{ "IR Mode", "", 0, 1, 1, Escala::Pasos, 0, { "Sampled IR", "Synthesized IR" } },
				{ "Dry", "dB", -100, 0, 0, Escala::Lineal, 1, {}, 1, niveles () },
				{ "Wet", "dB", -100, 0, -10, Escala::Lineal, 1, {}, 1, niveles () },
				{ "Predelay", "ms", 0, 1000, 12, Escala::Lineal, 0 },
				{ "Predelay Sync", "", 0, 1, 0, Escala::Pasos, 0, si },
				{ "Predelay Note", "", 0, (double) notas.size () - 1, 0, Escala::Pasos, 0, notas },
				{ "Length", "s", .01, 10, 2.3, Escala::Lineal, 2 },
				{ "Sample Length", "%", 1, 100, 100, Escala::Lineal, 0 },
				{ "Size", "%", 10, 1000, 100, Escala::Log, 0 },
				{ "Input", "%", 0, 100, 100, Escala::Lineal, 0 },
				{ "Quality", "", 0, 3, 3, Escala::Pasos, 0, { "Lo-Fi", "Low", "Medium", "High" } },
				{ "IR Offset", "%", 0, 99, 0, Escala::Lineal, 1 },
				{ "Reverse", "", 0, 1, 0, Escala::Pasos, 0, si },
				{ "Latency Compensation", "", 0, 1, 0, Escala::Pasos, 0, si },
				{ "Volume Compensation", "", 0, 1, 1, Escala::Pasos, 0, si },
				{ "Volume Envelope", "", 0, 1, 1, Escala::Pasos, 0, si },
				pct ("Volume Init Level", 10), { "Volume Attack", "%", 0, 100, 0, Escala::Lineal, 1 }, { "Volume Decay End", "%", 0, 100, 100, Escala::Lineal, 1 }, pct ("Volume End Level", 0),
				{ "Volume Decay Mode", "", 0, 1, 1, Escala::Pasos, 0, { "LIN", "EXP" } },
				pct ("Volume Attack Handle 1 X", 0), pct ("Volume Attack Handle 1 Y", 30), pct ("Volume Attack Handle 2 X", 0), pct ("Volume Attack Handle 2 Y", 70),
				pct ("Volume Decay Handle 1 X", 40), pct ("Volume Decay Handle 1 Y", 60), pct ("Volume Decay Handle 2 X", 60), pct ("Volume Decay Handle 2 Y", 40),
				{ "Filter Envelope", "", 0, 1, 1, Escala::Pasos, 0, si },
				{ "Filter Type", "", 0, 3, 0, Escala::Pasos, 0, { "LP 6dB", "LP 12dB", "BP", "HP" } },
				{ "Filter Resonance", "", .1, 10, .6, Escala::Log, 2 },
				{ "Filter Init Level", "%", 0, 100, 100, Escala::Lineal, 1 }, { "Filter Attack", "%", 0, 100, 10, Escala::Lineal, 1 }, { "Filter Break Level", "%", 0, 100, 93, Escala::Lineal, 1 }, { "Filter Decay End", "%", 0, 100, 100, Escala::Lineal, 1 }, { "Filter End Level", "%", 0, 100, 68, Escala::Lineal, 1 },
				pct ("Filter Attack Handle 1 X", 2.5), pct ("Filter Attack Handle 1 Y", 71), pct ("Filter Attack Handle 2 X", 7.5), pct ("Filter Attack Handle 2 Y", 64),
				pct ("Filter Decay Handle 1 X", 40), pct ("Filter Decay Handle 1 Y", 40), pct ("Filter Decay Handle 2 X", 60), pct ("Filter Decay Handle 2 Y", 35),
				{ "Density Envelope", "", 0, 1, 0, Escala::Pasos, 0, si },
				pct ("Init Density", 88), pct ("Density Ramp Time", 1), pct ("End Density", 100), pct ("Reflection Shape", 2),
				{ "X-Over", "Hz", 200, 16000, 710, Escala::Log, 0 },
				pct ("Lo Spread", 10), pct ("Hi Spread", 0),
				{ "Output EQ", "", 0, 1, 0, Escala::Pasos, 0, si },
			};
			EqSalida::params (v);
			return v;
		} ();
		return p;
	}
	int latencia () const override { return val (LATENCIA) > .5 ? retraso () : 0; }
	double cola () const override { return _largo.load () + 3.1; }

	void preparar (double sr) override
	{
		parar ();
		_sr = sr;
		_conv.preparar ((size_t) ((Espacio::MAX + .2) * sr));
		_linea.assign ((size_t) (3.02 * sr) + 4, { 0.f, 0.f });
		_recto.assign (4096, { 0.f, 0.f });
		_clave.clear ();
		rehacer ();
		_sigue = true;
		_hilo = std::thread ([this] {
			while (true) {
				{ std::unique_lock<std::mutex> l (_mh); _aviso.wait_for (l, std::chrono::milliseconds (25), [this] { return !_sigue; }); if (!_sigue) return; }
				rehacer ();
			}
		});
		limpiar ();
	}
	void limpiar () override
	{
		if (_linea.empty ()) return;
		rehacer ();
		_conv.limpiar ();
		_eq.limpiar ();
		_hp.limpiar ();
		std::fill (_linea.begin (), _linea.end (), Par { 0.f, 0.f });
		std::fill (_recto.begin (), _recto.end (), Par { 0.f, 0.f });
		_p = 0;
		_toma[0] = _toma[1] = espera ();
		_cruza = 1;
		mezcla_ (_mz);
	}
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		double q[4];
		mezcla_ (q);
		const double k = 1 - std::exp (-1 / (.01 * _sr)), paso = 1 / (.02 * _sr);
		const bool eq = _eq.listo (_sr);
		const size_t lat = (size_t) latencia (), L = _linea.size ();
		const double e = espera ();
		const bool graves = val (MODO) < .5 && val (ENTRADA) > 99.9; // un archivo con la entrada recta lleva un corte a 20 Hz
		if (graves) _hp.paso_alto1 (20.4, _sr);
		for (int i = 0; i < n; i++) {
			const float x = std::isfinite (in[0][i]) ? in[0][i] : 0, y = std::isfinite (in[1][i]) ? in[1][i] : 0;
			for (int j = 0; j < 4; j++) _mz[j] += k * (q[j] - _mz[j]);
			_linea[_p % L] = { (float) (_mz[2] * x + _mz[3] * y), (float) (_mz[2] * y + _mz[3] * x) };
			_recto[_p % 4096] = { x, y };
			if (_cruza >= 1 && e != _toma[1]) { _toma[0] = _toma[1]; _toma[1] = e; _cruza = 0; }
			const Par b = _linea[(_p + L - (size_t) _toma[1]) % L];
			float w[2] = { b[0], b[1] };
			if (_cruza < 1) {
				const Par a = _linea[(_p + L - (size_t) _toma[0]) % L];
				for (int c = 0; c < 2; c++) w[c] = (float) (a[c] + (b[c] - a[c]) * _cruza);
				_cruza += paso;
			}
			float z[2];
			_conv.tic (w, z);
			if (graves) for (int c = 0; c < 2; c++) z[c] = (float) _hp.tic (z[c], c);
			const Par s = _recto[(_p + 4096 - lat) % 4096];
			for (int c = 0; c < 2; c++) out[c][i] = (float) (_mz[0] * s[c] + _mz[1] * (eq ? _eq.tic (z[c], c) : z[c]));
			_p++;
		}
	}

	void guardar (std::vector<uint8_t>& d) const override
	{
		std::lock_guard<std::mutex> g (_mm);
		if (!_m) return;
		const uint32_t cab[4] = { 1, (uint32_t) _m->nombre.size (), (uint32_t) _m->v[0].size (), (uint32_t) (_m->mono ? 1 : 2) };
		auto mete = [&] (const void* p, size_t n) { d.insert (d.end (), (const uint8_t*) p, (const uint8_t*) p + n); };
		mete (cab, sizeof cab);
		mete (&_m->sr, 8);
		mete (_m->nombre.data (), _m->nombre.size ());
		for (uint32_t c = 0; c < cab[3]; c++) mete (_m->v[c].data (), 4 * _m->v[c].size ());
	}
	void cargar (const uint8_t* d, size_t n) override
	{
		uint32_t cab[4];
		auto m = std::make_shared<Muestra> ();
		if (n < 24) return;
		memcpy (cab, d, 16); memcpy (&m->sr, d + 16, 8);
		if (cab[0] != 1 || cab[1] > 1024 || cab[3] < 1 || cab[3] > 2 || cab[2] < 1 || (uint64_t) 24 + cab[1] + (uint64_t) 4 * cab[2] * cab[3] > n || !(m->sr >= 8000 && m->sr < 1e6)) return;
		m->nombre.assign ((const char*) d + 24, cab[1]);
		m->mono = cab[3] == 1;
		for (int c = 0; c < 2; c++) {
			m->v[c].resize (cab[2]);
			memcpy (m->v[c].data (), d + 24 + cab[1] + (size_t) 4 * cab[2] * (m->mono ? 0 : c), (size_t) 4 * cab[2]);
			for (float& x : m->v[c]) if (!std::isfinite (x)) x = 0;
		}
		cambia_muestra (m);
	}
	std::vector<const char*> acciones (int id) override
	{
		if (id == Z_ARCHIVO) return { "Load IR...", "Load IR & Init..." };
		return { "Reset Selected Envelope", "Reset All Envelopes", "Reset EQ", val (LATENCIA) > .5 ? "✓ Latency Compensation" : "Latency Compensation", val (COMPENSA) > .5 ? "✓ Volume Compensation" : "Volume Compensation", _asas ? "✓ Show Bezier Handles" : "Show Bezier Handles" };
	}
	bool accion (int id, int k) override
	{
		if (id == Z_ARCHIVO) { _inicia = k == 1; return true; }
		auto fabrica = [&] (int a, int b) { for (int i = a; i < b; i++) mandar.push_back ({ i, params ()[i].def }); };
		if ((k == 0 && _vista == V_VOL) || k == 1) fabrica (V_INI, FIL);
		if ((k == 0 && _vista == V_FIL) || k == 1) fabrica (F_TIPO, DEN);
		if ((k == 0 && _vista == V_DEN) || k == 1) fabrica (D_INI, CRUCE);
		if (k == 2) fabrica (BANDA, TOTAL);
		if (k == 3) mandar.push_back ({ LATENCIA, 1 - val (LATENCIA) });
		if (k == 4) mandar.push_back ({ COMPENSA, 1 - val (COMPENSA) });
		if (k == 5) { _asas = !_asas; cambios++; }
		return false;
	}
	void audio (int, const std::vector<float>* v, double sr) override
	{
		auto m = std::make_shared<Muestra> ();
		const size_t n = std::min (v[0].size (), (size_t) (Espacio::MAX * sr));
		if (n < 2) return;
		for (int c = 0; c < 2; c++) { m->v[c].assign (v[c].begin (), v[c].begin () + (long) n); for (float& x : m->v[c]) if (!std::isfinite (x)) x = 0; }
		m->mono = m->v[0] == m->v[1];
		m->sr = sr;
		m->nombre = archivo;
		cambia_muestra (m);
		mandar.push_back ({ MODO, 0 });
		if (!_inicia) return;
		_inicia = false;
		for (int i : { PARTE, TAMANO, DESDE, REVES }) mandar.push_back ({ i, params ()[i].def });
		for (int i : { LO, HI }) mandar.push_back ({ i, 100 });
		for (int i : { VOL, FIL }) mandar.push_back ({ i, 0 });
	}

	bool animado () const override { return false; }
	void pintar (Lienzo& l) override;
	void raton (int z, int fase, float x, float y, bool mayus, bool alt) override;

private:
	using Par = std::array<float, 2>;
	double _sr = 48000, _mz[4] = {}, _toma[2] = {}, _cruza = 1;
	ConvLarga _conv;
	EqSalida _eq;
	Biquad _hp;
	std::vector<Par> _linea, _recto;
	size_t _p = 0;

	// la respuesta se hace en otro hilo
	std::thread _hilo;
	std::mutex _mh, _mr;
	mutable std::mutex _mm;       // la muestra y el dibujo
	std::condition_variable _aviso;
	bool _sigue = false;
	std::vector<double> _clave;
	std::shared_ptr<const Muestra> _m;
	std::vector<Punto> _onda;     // mínimo y máximo de cada columna
	std::atomic<double> _largo { 0 };

	// ventana
	int _vista = V_VOL;
	bool _asas = false, _inicia = false;
	float _rx = 0, _ry = 0, _fin = 0;
	double _ra = 0, _rb = 0;

	void parar ()
	{
		if (!_hilo.joinable ()) return;
		{ std::lock_guard<std::mutex> g (_mh); _sigue = false; }
		_aviso.notify_all ();
		_hilo.join ();
	}
	void cambia_muestra (std::shared_ptr<const Muestra> m) { { std::lock_guard<std::mutex> g (_mm); _m = m; } cambios++; }
	std::shared_ptr<const Muestra> muestra () const { std::lock_guard<std::mutex> g (_mm); return _m; }
	/** Muestras que llega tarde lo mojado según la calidad. */
	int retraso () const { static const int R[4] = { 1330, 735, 446, 128 }; return R[(int) val (CALIDAD)]; }
	double espera () const { return std::floor (std::min (3., val (P_NOTA) > .5 ? figuras ()[(size_t) val (P_FIG)].redondas * 240 / std::max (20., tempo.load ()) : val (PREVIO) / 1000) * _sr); }
	static double nivel (double d) { return d <= -99.9 ? 0 : db (d); }
	void mezcla_ (double* q) const
	{
		const double c = val (ENTRADA) / 100;
		q[0] = nivel (val (SECO)); q[1] = nivel (val (MOJADO));
		q[2] = val (MODO) > .5 ? 1 : c; q[3] = val (MODO) > .5 ? 1 : 1 - c;
	}
	static void envuelve (Envolvente& e, double a, double ta, double pico, double tz, double z, const double* asa)
	{
		e.a = a / 100; e.ta = ta / 100; e.pico = pico / 100; e.tz = std::max (tz, ta) / 100; e.z = z / 100;
		for (int i = 0; i < 8; i++) e.asas[i] = asa[i] / 100;
		e.lista ();
	}
	Espacio espacio () const
	{
		Espacio e;
		double v[8];
		e.sint = val (MODO) > .5;
		e.tamano = val (TAMANO) / 100;
		e.segundos = val (LARGO) * e.tamano;
		e.parte = val (PARTE) / 100; e.desde = val (DESDE) / 100;
		e.reves = val (REVES) > .5; e.compensa = val (COMPENSA) > .5;
		e.vol = val (VOL) > .5; e.expo = val (V_EXP) > .5; e.fil = val (FIL) > .5; e.den = val (DEN) > .5;
		e.calidad = 3 - (int) val (CALIDAD);
		e.cruce = val (CRUCE); e.lo = val (LO) / 100; e.hi = val (HI) / 100;
		for (int i = 0; i < 8; i++) v[i] = val (V_ASA + i);
		envuelve (e.ev, val (V_INI), val (V_ATA), 100, val (V_DEC), val (V_FIN), v);
		for (int i = 0; i < 8; i++) v[i] = val (F_ASA + i);
		envuelve (e.ef, val (F_INI), val (F_ATA), val (F_MED), val (F_DEC), val (F_FIN), v);
		e.tipo = (int) val (F_TIPO); e.q = val (F_RES);
		e.d0 = val (D_INI) / 100; e.d1 = val (D_FIN) / 100; e.rampa = val (D_RAMPA) / 100; e.forma = e.den ? val (D_FORMA) : 0;
		e.m = muestra ();
		return e;
	}
	/** Si algo de lo que da forma a la respuesta ha cambiado, la hace de nuevo. */
	void rehacer ()
	{
		std::lock_guard<std::mutex> g (_mr);
		std::vector<double> c = { _sr, (double) (uintptr_t) muestra ().get () };
		for (int i = 0; i < EQ; i++) if (i == MODO || (i >= LARGO && i != ENTRADA && i != LATENCIA)) c.push_back (val (i));
		if (c == _clave) return;
		_clave = c;
		const Espacio e = espacio ();
		std::vector<float> h[2];
		e.hacer (_sr, retraso () - ConvLarga::B, h);
		_largo = e.largo ();
		const int W = (int) (GX1 - GX0);
		std::vector<Punto> o;
		float tope = 0;
		const size_t n = h[0].empty () ? 0 : (size_t) (e.largo () * _sr), i0 = (size_t) (retraso () - ConvLarga::B + e.demora () * _sr);
		for (int x = 0; n && x < W; x++) {
			float a = 0, b = 0;
			for (size_t i = i0 + n * x / W; i < i0 + std::max (n * (x + 1) / W, n * x / W + 1) && i < h[0].size (); i++) { const float v = .5f * (h[0][i] + h[1][i]); a = std::min (a, v); b = std::max (b, v); }
			tope = std::max ({ tope, -a, b });
			o.push_back ({ a, b });
		}
		if (tope > 0) for (Punto& p : o) { p.x /= tope; p.y /= tope; }
		{ std::lock_guard<std::mutex> q (_mm); _onda.swap (o); }
		_conv.poner (ConvLarga::hacer (h));
		cambios++;
	}

	void fondo (Lienzo& l);
	void grafica (Lienzo& l, const Espacio& e);
	void lecturas (Lienzo& l, const Espacio& e);
	void barra (Lienzo& l, const Espacio& e);
	void mandos (Lienzo& l, const Espacio& e);
	void dato (Lienzo& l, const char* n, const std::string& v, float x, float xv, int p, Color c);
	void cifra (Lienzo& l, const std::string& t, const char* u, float x, Color c);
	void perilla (Lienzo& l, int i, const char* t, float x, float r, const std::string& v, const char* u);
	void corredera (Lienzo& l, int i, const char* t, float x, float xt);
};

std::string tiempo (double s)
{
	char t[32];
	if (s <= 0) return "0.00 s";
	if (s < .1) snprintf (t, sizeof t, "%.1f ms", s * 1000); else if (s < 1) snprintf (t, sizeof t, "%.0f ms", s * 1000); else snprintf (t, sizeof t, "%.2f s", s);
	return t;
}

void encendido (Lienzo& l, float x, float y, Color c)
{
	l.arco (x, y + .7f, 6.4f, -PI_F / 2 + .5f, PI_F * 1.5f - .5f, 1.3f, c);
	l.rect (x - .65f, y - 7.4f, 1.3f, 7.4f, c);
}
void flechas (Lienzo& l, float x, float y, Color c, float k = 1)
{
	l.trazar ({ { x - 3.1f * k, y - 1.9f }, { x, y - 4.6f }, { x + 3.1f * k, y - 1.9f } }, 1, c);
	l.trazar ({ { x - 3.1f * k, y + 1.9f }, { x, y + 4.6f }, { x + 3.1f * k, y + 1.9f } }, 1, c);
}

void SpaceDesigner::fondo (Lienzo& l)
{
	static thread_local std::vector<uint32_t> hecho;
	static thread_local float escala = 0;
	if (escala == l.s && hecho.size () == l.px.size ()) { l.px = hecho; return; }
	l.rect (0, 0, 1028, 706, PAPEL);
	l.rect (0, 38, 1028, 411, Pintura::funcion ([] (float x, float y) {
		auto suave = [] (float t) { t = std::clamp (t, 0.f, 1.f); return t * t * (3 - 2 * t); };
		const float dx = x < 100 ? (100 - x) / 108 : x > 945 ? (x - 945) / 95 : 0, dy = y < 100 ? (100 - y) / 78 : y > 372 ? (y - 372) / 90 : 0;
		return mezcla (mezcla (Color::hex (0x121619), Color::hex (0x16171b), y / 449), Color::hex (0x252a2e), suave (1 - std::hypot (dx, dy)));
	}));
	l.rect (0, 669.5f, 1028, 36.5f, Color::hex (0x1c1c1c));
	l.texto ("Space Designer", 514, 690.5f, 19.4f, Color::hex (0xf2f2f2), Centro);
	hecho = l.px;
	escala = l.s;
}

void SpaceDesigner::dato (Lienzo& l, const char* n, const std::string& v, float x, float xv, int p, Color c)
{
	x = std::max (x, _fin + 10);
	xv = std::max (xv, x + l.ancho (n, 15) + 4.5f);
	l.texto (n, x, 384, 15, Color::hex (0x777b80));
	l.texto (v, xv, 384, 15, c);
	_fin = xv + l.ancho (v, 15);
	zonas.push_back ({ Zona::Vertical, p, x, 367, _fin - x + 4, 24, 0, 260 });
}

void SpaceDesigner::grafica (Lienzo& l, const Espacio& e)
{
	const float W = GX1 - GX0, H = GY1 - GY0;
	const double T = std::max (e.largo (), .001);
	auto X = [&] (double t) { return GX0 + W * (float) t; };
	auto Y = [&] (double v) { return GY1 - H * (float) std::clamp (v, 0., 1.); };
	// eje del tiempo, en milisegundos
	double paso = std::pow (10., std::floor (std::log10 (T * 1000 / 5)));
	for (double k : { 1., 2., 5., 10. }) if (T * 1000 / (paso * k) <= 12.5) { paso *= k; break; }
	for (int i = 0; i * paso <= T * 1000 * 1.0001; i++) {
		const float x = X (i * paso / (T * 1000));
		if (i) l.rect (x - .5f, GY0, 1, H, Color (1, 1, 1, .05f));
		char t[24];
		snprintf (t, sizeof t, "%.1f", i * paso);
		l.texto (t, x, 361.5f, 11, EJE, Centro);
	}
	// las envolventes que no se ven van debajo, apagadas en gris
	std::vector<Punto> c[3];
	for (int i = 0; i <= 400; i++) {
		const double t = i / 400.;
		c[V_VOL].push_back ({ X (t), Y (e.ev.en (t)) });
		c[V_FIL].push_back ({ X (t), Y (e.ef.en (t)) });
	}
	if (e.ev.ta <= 0) c[V_VOL].insert (c[V_VOL].begin (), { GX0, Y (e.ev.a) });
	c[V_DEN] = { { GX0, Y (e.d0) }, { X (e.rampa), Y (e.d1) }, { GX1, Y (e.d1) } };
	auto relleno = [&] (const std::vector<Punto>& v, Color k) {
		Trazado t;
		t.mover (GX0, GY1);
		for (const Punto& p : v) t.linea (p.x, p.y);
		t.linea (GX1, GY1);
		l.rellenar (t, k);
	};
	const bool on[3] = { e.vol, e.fil, e.den };
	std::vector<Punto> o;
	{ std::lock_guard<std::mutex> g (_mm); o = _onda; }
	if (!o.empty ()) {
		Trazado t;
		const float m = (GY0 + GY1) / 2, k = H / 2 * .97f;
		for (size_t i = 0; i < o.size (); i++) { const float y = m - k * o[i].y; i ? t.linea (GX0 + i, y) : t.mover (GX0, y); }
		for (size_t i = o.size (); i-- > 0;) t.linea (GX0 + i, m - k * o[i].x + .6f);
		l.rellenar (t, Color::hex (0x0a0a0a));
	}
	for (int i = 0; i < 3; i++) {
		if (i == _vista || (i == V_DEN && !e.sint)) continue;
		if (on[i]) relleno (c[i], Color::hex (TINTE[i], .1f));
		else if (i == V_VOL) relleno (c[i], Color (1, 1, 1, .06f));
		else l.rect (GX0, GY0, W, H, Color (1, 1, 1, i == V_DEN || !e.sint ? .075f : .04f));
	}
	l.rect (GX0, (GY0 + GY1) / 2 - .5f, W, 1, Color (0, 0, 0, .6f));
	const Color viva = on[_vista] ? Color::hex (TINTE[_vista]) : Color::hex (0xd2d2d4);
	relleno (c[_vista], viva.alfa (on[_vista] ? .4f : .28f));
	l.trazar (c[_vista], 2, viva);
	// nudos
	auto nudo = [&] (int k, float x, float y) { l.circulo (x, y, 7, viva); zonas.push_back ({ Zona::Raton, Z_NUDO + k, x - 11, y - 11, 22, 22 }); };
	if (_vista == V_DEN) { nudo (1, X (e.rampa), Y (e.d1)); nudo (0, GX0, Y (e.d0)); return; }
	const Envolvente& v = _vista == V_VOL ? e.ev : e.ef;
	nudo (2, X (v.tz), Y (v.z));
	nudo (1, X (v.ta), _vista == V_VOL ? GY1 : Y (v.pico));
	nudo (0, GX0, Y (v.a));
	if (!_asas) return;
	auto asa = [&] (int k, double x0, double y0, double x1, double y1, bool sale) {
		const double ax = v.asas[2 * k], ay = v.asas[2 * k + 1];
		const float px = X (x0 + (x1 - x0) * ax), py = Y (k < 2 ? y0 + (y1 - y0) * ay : y1 + (y0 - y1) * ay);
		l.linea (X (sale ? x0 : x1), Y (sale ? y0 : y1), px, py, 1, viva.alfa (.6f));
		l.circulo (px, py, 4.5f, viva); l.circulo (px, py, 3.2f, Color::hex (0x25292d));
		zonas.push_back ({ Zona::Raton, Z_ASA + k, px - 9, py - 9, 18, 18 });
	};
	asa (0, 0, v.a, v.ta, v.pico, true); asa (1, 0, v.a, v.ta, v.pico, false);
	asa (2, v.ta, v.pico, v.tz, v.z, true); asa (3, v.ta, v.pico, v.tz, v.z, false);
}

void SpaceDesigner::lecturas (Lienzo& l, const Espacio& e)
{
	const double T = e.largo ();
	const bool on[3] = { e.vol, e.fil, e.den };
	const Color c = on[_vista] ? Color::hex (TINTE[_vista]) : Color::hex (0xd2d2d4);
	_fin = 0;
	auto pc = [&] (int p) { return params ()[p].texto (std::round (val (p))); };
	auto hz = [&] (int p) { const double f = e.corte (val (p) / 100); char t[32]; snprintf (t, sizeof t, f < 1000 ? "%.1f Hz" : "%.0f Hz", f); return std::string (t); };
	if (_vista == V_VOL) {
		dato (l, "Init Level:", pc (V_INI), 22, 91, V_INI, c);
		dato (l, "Attack:", tiempo (e.ev.ta * T), 152, 204.5f, V_ATA, c);
		dato (l, "Decay:", tiempo ((e.ev.tz - e.ev.ta) * T), 291, 343.5f, V_DEC, c);
		dato (l, "End Level:", pc (V_FIN), 531, 606.5f, V_FIN, c);
		for (int k = 0; k < 2; k++) {
			const float x = k ? 470 : 426;
			const bool si = (val (V_EXP) > .5) == (k == 1);
			l.redondo (x, 366, 43, 25, 2, Color::hex (si ? 0x1b1f22 : 0x2b2e33));
			l.texto (k ? "EXP" : "LIN", x + 21.5f, 384, 15, si ? c : GRIS, Centro);
			zonas.push_back ({ Zona::Opcion, V_EXP, x, 366, 43, 25, (double) k });
		}
	} else if (_vista == V_FIL) {
		dato (l, "Init Freq:", hz (F_INI), 22, 87, F_INI, c);
		dato (l, "Attack:", tiempo (e.ef.ta * T), 169, 222, F_ATA, c);
		dato (l, "Break Level:", hz (F_MED), 304, 391.5f, F_MED, c);
		dato (l, "Decay:", tiempo ((e.ef.tz - e.ef.ta) * T), 472, 524.5f, F_DEC, c);
		dato (l, "End Freq:", hz (F_FIN), 592, 663, F_FIN, c);
		l.redondo (801, 365.5f, 115, 28, 2.5f, Color::hex (0x2b2e33));
		const int t = (int) val (F_TIPO);
		if (t == 2) l.trazar ({ { 810, 384 }, { 813.5f, 381 }, { 816.5f, 376.5f }, { 819.5f, 381 }, { 823, 384 } }, 1.1f, GRIS);
		else { const float d = t == 3 ? -1 : 1, x = 816.5f; l.trazar ({ { x - 7 * d, 376 }, { x - 2.5f * d, 376.3f }, { x + .5f * d, 377.8f }, { x + 7 * d, 384.5f } }, 1.1f, GRIS); }
		l.texto (params ()[F_TIPO].texto (t), 859, 384, 15, c, Centro);
		flechas (l, 906, 380, GRIS);
		zonas.push_back ({ Zona::Menu, F_TIPO, 801, 365, 115, 29 });
		dato (l, "Res:", params ()[F_RES].texto (val (F_RES)), 935, 969, F_RES, c);
	} else {
		dato (l, "Init Density:", pc (D_INI), 21.5f, 105, D_INI, c);
		dato (l, "Ramp Time:", tiempo (e.rampa * T), 166.5f, 252, D_RAMPA, c);
		dato (l, "End Density:", pc (D_FIN), 309.5f, 399, D_FIN, c);
		dato (l, "Reflection Shape:", pc (D_FORMA), 458.5f, 581, D_FORMA, c);
	}
}

void SpaceDesigner::barra (Lienzo& l, const Espacio& e)
{
	l.rect (0, 407, 1028, 42, Color::hex (0xd2d2d4));
	l.texto ("Quality:", 16, 433, 15, TINTA);
	const std::string q = params ()[CALIDAD].texto (val (CALIDAD));
	l.texto (q, 72.5f, 433, 15, VIVO);
	flechas (l, 72.5f + l.ancho (q, 15) + 8.5f, 428.5f, VIVO, .8f);
	zonas.push_back ({ Zona::Menu, CALIDAD, 70, 416, 62, 24 });
	const double T = e.m && !e.sint ? e.m->v[0].size () / e.m->sr * e.tamano * e.desde : 0;
	char t[24];
	snprintf (t, sizeof t, "%.2f", T);
	const float k = e.sint ? .5f : 1;
	l.texto ("IR Offset:", 153, 433, 15, TINTA.alfa (e.sint ? .5f : 1.f));
	l.texto (t, 221, 433, 15, VIVO.alfa (k));
	l.texto ("s", 221 + l.ancho (t, 15) + 3, 433, 12, VIVO.alfa (k));
	if (!e.sint) zonas.push_back ({ Zona::Vertical, DESDE, 153, 416, 108, 24, 0, 260 });
	const bool r = e.reves;
	l.redondo (284.5f, 414.5f, 78, 27, 3, Color (0, 0, 0, .1f));
	l.redondo (285, 414, 77, 26, 3, r ? Pintura (VIVO) : Pintura::lineal (0, 414, 0, 440, { { 0, Color::hex (0xf6f6f6) }, { 1, Color::hex (0xe8e8e8) } }));
	l.texto ("Reverse", 323.5f, 432.5f, 15, r ? Color::hex (0xffffff) : Color::hex (0x7f7f7f), Centro);
	zonas.push_back ({ Zona::Boton, REVES, 285, 414, 77, 26 });
	// engranaje
	const Color g = Color::hex (0x3c3c3d);
	l.arco (977, 427.5f, 4.3f, 0, 2 * PI_F, 2.6f, g);
	for (int i = 0; i < 8; i++) { const float a = PI_F / 4 * i; l.linea (977 + 5 * std::cos (a), 427.5f + 5 * std::sin (a), 977 + 7.8f * std::cos (a), 427.5f + 7.8f * std::sin (a), 2.2f, g); }
	flechas (l, 999, 427.5f, g, .8f);
	zonas.push_back ({ Zona::Accion, Z_MENU, 966, 416, 42, 24 });
}

void SpaceDesigner::cifra (Lienzo& l, const std::string& t, const char* u, float x, Color c)
{
	const float a = l.ancho (t, 19.4f), b = *u ? l.ancho (u, 15) + 4.5f : 0, x0 = x - (a + b) / 2;
	l.texto (t, x0, 507.6f, 19.4f, c);
	if (*u) l.texto (u, x0 + a + 4.5f, 507.6f, 15, c);
}

void SpaceDesigner::perilla (Lienzo& l, int i, const char* t, float x, float r, const std::string& v, const char* u)
{
	const Param& p = params ()[i];
	const float y = 556, A0 = PI_F * 2 / 3, AR = PI_F * 5 / 3, a = A0 + AR * (float) p.a_normal (val (i));
	l.texto (t, x - 1, 483.4f, 15.3f, TINTA, Centro);
	cifra (l, v, u, x, VIVO);
	l.circulo (x, y + 1.2f, r, Color (1, 1, 1, .55f));
	l.circulo (x, y, r, Color::hex (0xc9c9cb));
	l.circulo (x, y, r - 1, Pintura::lineal (0, y - r, 0, y + r, { { 0, Color::hex (0xf7f7f7) }, { 1, Color::hex (0xe7e7e9) } }));
	l.arco (x, y, r - .4f, A0, A0 + AR, 2, Color::hex (0x858585));
	if (a > A0 + .01f) l.arco (x, y, r + .4f, A0, a, 4.6f, VIVO);
	l.linea (x, y, x + (r + .5f) * std::cos (a), y + (r + .5f) * std::sin (a), 1.3f, VIVO);
	zonas.push_back ({ Zona::Perilla, i, x - r, y - r, 2 * r, 2 * r, 0, 260 });
	zonas.push_back ({ Zona::Vertical, i, x - 36, 489, 72, 24, 0, 260 });
}

void SpaceDesigner::corredera (Lienzo& l, int i, const char* t, float x, float xt)
{
	const float y0 = 519, y1 = 642.5f, n = (float) params ()[i].a_normal (val (i)), y = y1 - (y1 - y0) * n;
	l.texto (t, xt, 483.4f, 15.3f, TINTA, Centro);
	l.rect (x - 1.1f, y0, 2.2f, y1 - y0, Color::hex (0x868686));
	l.rect (x - 2, y, 4, y1 - y, VIVO);
	l.redondo (x - 15, y - 4, 30, 9, 1, Color (0, 0, 0, .1f));
	l.redondo (x - 14.5f, y - 5, 29, 9.5f, 1, Pintura::lineal (0, y - 5, 0, y + 5, { { 0, Color::hex (0xfbfbfb) }, { 1, Color::hex (0xededed) } }));
	l.rect (x - 11, y - .8f, 22, 1.3f, VIVO);
	zonas.push_back ({ Zona::Vertical, i, x - 20, y0 - 8, 40, y1 - y0 + 16, 0, y1 - y0 });
	if (i != ENTRADA) zonas.push_back ({ Zona::Vertical, i, x - 36, 489, 72, 24, 0, 260 });
}

void separa (Lienzo& l, float x) { l.rect (x - .5f, 460, 1, 200, Color::hex (0xc1c1c1)); l.rect (x + .5f, 460, 1, 200, Color::hex (0xe7e7e7)); }

void SpaceDesigner::mandos (Lienzo& l, const Espacio& e)
{
	corredera (l, ENTRADA, "Input", 47.5f, 55.5f);
	const Color g = Color::hex (0x4a4a4b);
	for (float y : { 518.f, 522.5f }) l.linea (72, y, 90, y, 1.1f, g);
	for (float k : { -1.f, 1.f }) l.trazar ({ { 72, 575.5f + 5 * k }, { 75.5f, 575.5f + 4.6f * k }, { 80, 575.5f + .6f * k }, { 82.5f, 575.5f }, { 91, 575.5f } }, 1.1f, g);
	for (float k : { -1.f, 1.f }) l.trazar ({ { 72, 630.5f + 5 * k }, { 75.5f, 630.5f + 4.6f * k }, { 81.5f, 630.5f }, { 87.5f, 630.5f - 4.6f * k }, { 91, 630.5f - 5 * k } }, 1.1f, g);
	static const double E[3] = { 100, 50, 0 };
	for (int k = 0; k < 3; k++) zonas.push_back ({ Zona::Opcion, ENTRADA, 69, 510 + 55.f * k, 26, 22, E[k] });
	// nota
	const bool pn = val (P_NOTA) > .5;
	const float x = 179, y = 484;
	l.redondo (x - 18.5f, y - 13.5f, 37, 28.5f, 3, Color (0, 0, 0, .09f));
	l.redondo (x - 18, y - 14, 36, 27.5f, 3, pn ? Pintura (VIVO) : Pintura::lineal (0, y - 14, 0, y + 13, { { 0, Color::hex (0xf8f8f8) }, { 1, Color::hex (0xe6e6e6) } }));
	const Color c = pn ? Color::hex (0xffffff) : Color::hex (0x777777);
	Trazado t;
	for (int k = 0; k <= 20; k++) { const float a = 2 * PI_F * k / 20, u = 4.4f * std::cos (a), v = 3.1f * std::sin (a); k ? t.linea (x - 2.6f + u * .94f + v * .34f, y + 5 - u * .34f + v * .94f) : t.mover (x - 2.6f + u * .94f, y + 5 - u * .34f); }
	l.rellenar (t, c);
	l.rect (x + .4f, y - 9.5f, 1.3f, 14, c);
	l.trazar ({ { x + 1, y - 9 }, { x + 2.2f, y - 6.4f }, { x + 4.6f, y - 4 }, { x + 5.6f, y - 1.6f }, { x + 5.2f, y + .6f } }, 1.3f, c);
	zonas.push_back ({ Zona::Boton, P_NOTA, x - 18, y - 14, 36, 28 });
	auto num = [&] (int p) { return params ()[p].texto (val (p), false); };
	if (pn) perilla (l, P_FIG, "Predelay", 245.5f, 33.5f, num (P_FIG), ""); else perilla (l, PREVIO, "Predelay", 245.5f, 33.5f, num (PREVIO), "ms");
	const double T = e.largo ();
	char b[24];
	snprintf (b, sizeof b, T < 1 ? "%.0f" : "%.2f", T < 1 ? T * 1000 : T);
	perilla (l, e.sint ? LARGO : PARTE, "Length", 343, 35.5f, b, T < 1 ? "ms" : "s");
	perilla (l, TAMANO, "Size", 441.5f, 33.5f, num (TAMANO), "%");
	corredera (l, CRUCE, "X-Over", 571.5f, 570);
	cifra (l, num (CRUCE), "Hz", 572, VIVO);
	perilla (l, LO, "Lo Spread", 673.5f, 33.5f, num (LO), "%");
	perilla (l, HI, "Hi Spread", 770.5f, 33.5f, num (HI), "%");
	struct R { const char* t; float x, y; };
	for (const R& r : { R { "10", 422, 607 }, { "1000", 462, 607 }, { "0", 652, 607 }, { "100", 696.5f, 607 }, { "0", 750, 607 }, { "100", 794, 607 }, { "16k", 586, 527.5f }, { "200", 587, 642 } }) l.texto (r.t, r.x, r.y, 11.5f, TINTA, Centro);
	corredera (l, SECO, "Dry", 893, 892);
	corredera (l, MOJADO, "Wet", 977, 976.5f);
	for (int p : { SECO, MOJADO }) cifra (l, val (p) <= -99.9 ? "Mute" : num (p), val (p) <= -99.9 ? "" : "dB", p == SECO ? 892.f : 976.5f, VIVO);
	for (float q : { 137.f, 515.5f, 845.5f }) separa (l, q);
}

void SpaceDesigner::pintar (Lienzo& l)
{
	fondo (l);
	const Espacio e = espacio ();
	if (!e.sint && _vista == V_DEN) _vista = V_VOL;
	for (int k = 0; k < 2; k++) {
		const bool si = e.sint == (k == 1);
		l.rect (k ? 514 : 0, 0, 514, 38, Color::hex (si ? 0xdedede : 0xafafaf));
		l.texto (k ? "SYNTHESIZED IR" : "SAMPLED IR", k ? 770.5f : 257.5f, 26, 19.6f, si ? VIVO : Color::hex (0xe0e0e0), Centro);
		zonas.push_back ({ Zona::Opcion, MODO, k ? 514.f : 0.f, 0, 514, 38, (double) k });
	}
	static const char* const N[4] = { "Volume Env", "Filter Env", "Density Env", "Output EQ" };
	static const float B[4] = { 16, 167, 318, 861 };
	static const int P[4] = { VOL, FIL, DEN, EQ };
	for (int k = 0; k < 4; k++) {
		if (k == V_DEN && !e.sint) continue;
		const bool si = k == _vista, on = val (P[k]) > .5;
		const Color c = Color::hex (TINTE[k]);
		l.redondo (B[k], 51, 150, 27.5f, 2, Color::hex (si ? 0x14171a : 0x24282c));
		if (!si) l.rect (B[k] + 27, 51, 1, 27.5f, Color (0, 0, 0, .12f));
		encendido (l, B[k] + 13, 65, on ? c : GRIS);
		l.texto (N[k], B[k] + 88.5f, 70.3f, 15.2f, si ? c : GRIS, Centro);
		zonas.push_back ({ Zona::Raton, Z_VISTA + k, B[k] + 27, 51, 123, 27 });
		zonas.push_back ({ Zona::Boton, P[k], B[k], 51, 27, 27 });
	}
	if (!e.sint) {
		l.redondo (337, 52, 355, 26, 3, Pintura::lineal (0, 52, 0, 78, { { 0, Color::hex (0x33373b) }, { 1, Color::hex (0x3f4247) } }));
		std::string n = e.m ? e.m->nombre : "Load IR...";
		while (n.size () > 4 && l.ancho (n, 14.5f) > 310) { do n.pop_back (); while (!n.empty () && ((uint8_t) n.back () & 0xc0) == 0x80); }
		l.texto (n, 346, 70.3f, 14.5f, Color::hex (0xe6e6e8));
		flechas (l, 677, 65, GRIS);
		l.texto (!e.m ? "No file loaded" : e.m->mono ? "Mono" : "Stereo", 760, 70.3f, 14.5f, Color::hex (0x777b80), Centro);
		zonas.push_back ({ Zona::Accion, Z_ARCHIVO, 337, 52, 355, 26 });
	}
	if (_vista == V_EQ) _eq.pintar (l, _sr);
	else {
		grafica (l, e);
		lecturas (l, e);
		barra (l, e);
	}
	l.rect (0, 447.8f, 1028, .8f, Color (0, 0, 0, .08f));
	mandos (l, e);
}

void SpaceDesigner::raton (int z, int fase, float x, float y, bool mayus, bool)
{
	if (_eq.raton (z, fase, x, y, mayus)) return;
	if (z >= Z_VISTA && z < Z_VISTA + 4) { if (fase == 0) { _vista = z - Z_VISTA; _eq.sin_elegir (); cambios++; } return; }
	int px = -1, py = -1;
	double kx = 100 / (GX1 - GX0), ky = 100 / (GY1 - GY0);
	if (z >= Z_ASA) {
		const int k = z - Z_ASA, b = (_vista == V_VOL ? V_ASA : F_ASA) + 2 * k, q = _vista == V_VOL ? V_INI : F_INI;
		const double ta = val (q + 1) / 100, tz = std::max (val (_vista == V_VOL ? V_DEC : F_DEC) / 100, ta);
		const double a = val (q), m = _vista == V_VOL ? 100 : val (F_MED), f = val (_vista == V_VOL ? V_FIN : F_FIN);
		const double dx = k < 2 ? ta : tz - ta, dy = (k < 2 ? m - a : m - f) / 100;
		px = b; py = b + 1;
		kx = dx > .001 ? kx / dx : 0; ky = std::fabs (dy) > .01 ? ky / dy : 0;
	} else {
		static const int P[3][3][2] = { { { -1, V_INI }, { V_ATA, -1 }, { V_DEC, V_FIN } }, { { -1, F_INI }, { F_ATA, F_MED }, { F_DEC, F_FIN } }, { { -1, D_INI }, { D_RAMPA, D_FIN }, { -1, -1 } } };
		if (_vista > V_DEN) return;
		px = P[_vista][z - Z_NUDO][0]; py = P[_vista][z - Z_NUDO][1];
	}
	if (fase == 0) { _rx = x; _ry = y; _ra = px < 0 ? 0 : val (px); _rb = py < 0 ? 0 : val (py); }
	if (fase != 1) return;
	const double d = mayus ? .2 : 1;
	if (px >= 0) {
		double v = std::clamp (_ra + (x - _rx) * kx * d, 0., 100.);
		if (px == V_ATA) v = std::min (v, val (V_DEC));
		if (px == F_ATA) v = std::min (v, val (F_DEC));
		if (px == V_DEC) v = std::max (v, val (V_ATA));
		if (px == F_DEC) v = std::max (v, val (F_ATA));
		mandar.push_back ({ px, v });
	}
	if (py >= 0) mandar.push_back ({ py, std::clamp (_rb + (_ry - y) * ky * d, 0., 100.) });
}

} // namespace

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<SpaceDesigner> (); }
