// MultiMeter: analizador por bandas, goniómetro, sonoridad, niveles y correlación.
#include "nucleo/ecos_vista.hpp"
#include "nucleo/medida.hpp"
#include <complex>
using namespace ol;

namespace {

enum { VISTA, DETECTA, MODO, BANDAS, CAIDA_A, RETEN_A, HOLD_A, BORRA_A, ALTO, MARGEN, GANANCIA, CAIDA_G, NIVEL, CAIDA_N, RETEN_N, HOLD_N, BORRA_N, UMBRAL_P, OBJETIVO };

const double CAIDAS[7] = { 4, 6.3, 8.6, 11.8, 20, 30, 50 }, RETIENE[4] = { 2, 4, 6, -1 };

/** Filtros de paso banda de Butterworth, tres pares de polos, contiguos desde 15,6 Hz. */
class Banco {
public:
	static constexpr int N = 63;
	int n = 0;
	void preparar (double sr, int bandas)
	{
		n = bandas;
		const double oct = bandas == 63 ? 1 / 6. : 1 / 3., f0 = bandas == 63 ? 15.625 : 19.6875;
		for (int b = 0; b < n; b++) {
			const double f = f0 * std::pow (2, b * oct), w1 = std::tan (PI * std::min (f * std::pow (2, -oct / 2), sr * .47) / sr), w2 = std::tan (PI * std::min (f * std::pow (2, oct / 2), sr * .485) / sr), B = w2 - w1, W = w1 * w2;
			std::complex<double> p[3];
			const std::complex<double> u (-.5, std::sqrt (.75)), d = std::sqrt (u * u * B * B - 4 * W), r = std::sqrt (std::complex<double> (B * B - 4 * W));
			p[0] = (u * B + d) * .5;
			p[1] = std::conj ((u * B - d) * .5);
			p[2] = (-B + r) * .5;
			const double wc = 2 * std::atan (std::sqrt (W));
			double g = 1;
			for (int k = 0; k < 3; k++) {
				const double m = std::norm (p[k]), s = -2 * p[k].real (), D = 1 + s + m;
				a1[k][b] = 2 * (m - 1) / D;
				a2[k][b] = (1 - s + m) / D;
				const std::complex<double> z = std::polar (1., -wc), h = (1. - z * z) / (1. + a1[k][b] * z + a2[k][b] * z * z);
				g *= std::abs (h);
			}
			b0[b] = std::cbrt (1 / g);
		}
	}
	struct Estado { double z1[3][N] = {}, z2[3][N] = {}, y[N] = {}; };
	void operator() (Estado& e, double x) const
	{
		double u[N];
		for (int b = 0; b < n; b++) u[b] = x + 1e-20;
		for (int k = 0; k < 3; k++) {
			double *z1 = e.z1[k], *z2 = e.z2[k];
			const double *A1 = a1[k], *A2 = a2[k];
			for (int b = 0; b < n; b++) {
				const double v = b0[b] * u[b], y = v + z1[b];
				z1[b] = z2[b] - A1[b] * y;
				z2[b] = -v - A2[b] * y;
				u[b] = y;
			}
		}
		for (int b = 0; b < n; b++) e.y[b] = u[b];
	}

private:
	double a1[3][N], a2[3][N], b0[N];
};

class Multi final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "MultiMeter", "Fx|Analyzer", { 0x4f4c4d75, 0x6c74694d, 0x656e4c6f, 0x67690001 }, 772, 500, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> caidas = { "4 dB/s", "6.3 dB/s", "8.6 dB/s", "11.8 dB/s", "20 dB/s", "30 dB/s", "50 dB/s" }, tiempos = { "2 s", "4 s", "6 s", "infinite" }, no = { "Off", "On" };
		static const std::vector<Param> p = {
			{ "View", "", 0, 1, 0, Escala::Pasos, 0, { "Analyzer", "Goniometer" } },
			{ "Analyzer Detection", "", 0, 3, 3, Escala::Pasos, 0, { "Left", "Right", "LRmax", "Mono" } },
			{ "Analyzer Mode", "", 0, 2, 2, Escala::Pasos, 0, { "RMS Slow", "RMS Fast", "Peak" } },
			{ "Analyzer Bands", "", 0, 1, 1, Escala::Pasos, 0, { "31 Bands (Third-Octave)", "63 Bands (Major Second)" } },
			{ "Analyzer Return Rate", "", 0, 6, 3, Escala::Pasos, 0, caidas },
			{ "Analyzer Peak Time", "", 0, 3, 0, Escala::Pasos, 0, tiempos },
			{ "Analyzer Peak Hold", "", 0, 1, 0, Escala::Pasos, 0, no },
			{ "Analyzer Reset", "", 0, 1, 0, Escala::Pasos, 0, no },
			{ "Analyzer Top", "dB", -40, 20, 5, Escala::Lineal, 0 },
			{ "Analyzer Range", "dB", 20, 80, 60, Escala::Lineal, 0 },
			{ "Goniometer Auto Gain", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Goniometer Decay", "ms", 10, 1000, 500, Escala::Lineal, 0, {}, 2 },
			{ "Level", "", 0, 4, 2, Escala::Pasos, 0, { "Peak", "RMS", "Peak & RMS", "True Peak", "True Peak & RMS" } },
			{ "Level Return Rate", "", 0, 6, 3, Escala::Pasos, 0, caidas },
			{ "Level Peak Time", "", 0, 3, 0, Escala::Pasos, 0, tiempos },
			{ "Level Peak Hold", "", 0, 1, 1, Escala::Pasos, 0, no },
			{ "Level Reset", "", 0, 1, 0, Escala::Pasos, 0, no },
			{ "Peak Threshold", "dB", -30, 0, -12, Escala::Lineal, 0 },
			{ "Target Loudness", "LUFS", -30, 0, -14, Escala::Lineal, 0 },
		};
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr;
		_s.preparar (sr);
		_bandas = -1;
		limpiar ();
	}
	void limpiar () override
	{
		_s.limpiar ();
		_s.borrar ();
		_c.limpiar ();
		for (int k = 0; k < 2; k++) { _e[k] = {}; _a[k].limpiar (); _b[k].limpiar (); _r[k] = {}; _q[k] = 0; }
		for (auto& v : _v) v.limpiar ();
		std::fill (_ms, _ms + Banco::N, 0.);
		for (auto& g : _gon) g.store (0, std::memory_order_relaxed);
	}
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		// niveles
		const double rn = val (BORRA_N), ra = val (BORRA_A);
		const int m = (int) val (NIVEL);
		if (rn != _rn || m != _m) { for (int k = 0; k < 2; k++) { _a[k].limpiar (); _b[k].limpiar (); } if (rn != _rn) _s.borrar (); _rn = rn; _m = m; }
		const double g = 1 - std::exp (-1 / (.3 * _sr)), caida = CAIDAS[(int) val (CAIDA_N)], ret = val (HOLD_N) > .5 ? RETIENE[(int) val (RETEN_N)] : 0;
		for (int k = 0; k < 2; k++) {
			double p = 0;
			for (int i = 0; i < n; i++) {
				const double x = in[k][i];
				_q[k] += g * (x * x - _q[k]);
				p = std::max (p, m >= 3 ? _r[k] (x) : std::fabs (x));
			}
			_a[k].mete (p, n, _sr, caida, ret);
			_b[k].mete (std::sqrt (_q[k]), n, _sr, 400, 0);
		}
		_c.mete (in[0], in[1], n, _sr, .1);
		for (int i = 0; i < n; i++) _s.mete (in[0][i], in[1][i]);
		// goniómetro
		uint32_t w = _pg.load (std::memory_order_relaxed);
		const int salto = std::max (1, (int) std::lround (_sr / 16000));
		for (int i = 0; i < n; i++) if (++_ng >= salto) {
			_ng = 0;
			_gon[2 * (w & (G - 1))].store (in[0][i], std::memory_order_relaxed);
			_gon[2 * (w & (G - 1)) + 1].store (in[1][i], std::memory_order_relaxed);
			w++;
		}
		_pg.store (w, std::memory_order_release);
		// analizador: solo mientras la ventana lo enseña
		const int bandas = val (BANDAS) > .5 ? 63 : 31;
		if (bandas != _bandas) { _f.preparar (_sr, bandas); _bandas = bandas; for (auto& e : _e) e = {}; for (auto& v : _v) v.limpiar (); std::fill (_ms, _ms + Banco::N, 0.); }
		if (ra != _ra) { for (auto& v : _v) v.limpiar (); _ra = ra; }
		if ((_atento -= n) > 0) analiza (in, n);
		for (int k = 0; k < 2; k++) for (int i = 0; i < n; i++) out[k][i] = in[k][i];
	}
	void pintar (Lienzo& l) override
	{
		_atento = (int) _sr;
		const bool gon = val (VISTA) > .5;
		hondo (l, 0, 37, 772, 335, 18);
		for (int k = 0; k < 2; k++) {
			const bool si = k == gon;
			l.rect (k * 386, 0, 386, 37, si ? Pintura::lineal (0, 0, 0, 37, { { 0, Color::hex (0x22303f) }, { 1, Color::hex (0x1e2937) } }) : Pintura::lineal (0, 0, 0, 37, { { 0, Color::hex (0x3a4a61) }, { 1, Color::hex (0x3d4f69) } }));
			l.texto (k ? "GONIOMETER" : "ANALYZER", k ? 578 : 193.5f, 25.5f, 20.6f, si ? VERDE.alfa (.92f) : Color::hex (0xa4b0be), Centro);
			zonas.push_back ({ Zona::Opcion, VISTA, k * 386.f, 0, 386, 37, (double) k });
		}
		l.rect (0, 372, 772, 128, Pintura::lineal (0, 372, 0, 500, { { 0, Color::hex (0x27374c) }, { .5f, Color::hex (0x243248) }, { 1, Color::hex (0x202a3e) } }));
		raya (l, 554, 383, 1, 108);
		if (gon) goniometro (l); else analizador (l);
		niveles (l);
		const float D = gon ? -2 : 0;
		if (!gon) {
			l.texto ("Detection", 153, 399, 11.6f, GRIS, Centro);
			grupo (l, DETECTA, 31, 405, 241, 21, { "Left", "Right", "LRmax", "Mono" });
			l.texto ("Mode", 151, 451, 11.6f, GRIS, Centro);
			grupo (l, MODO, 61, 457, 180, 21, { "RMS Slow", "RMS Fast", "Peak" });
			l.texto ("Analyzer Bands", 370.5f, 399, 11.6f, GRIS, Centro);
			corto (l, BANDAS, val (BANDAS) > .5 ? "63" : "31", "", 370, 416.5f);
			l.texto ("Return Rate", 369.5f, 451, 11.6f, GRIS, Centro);
			ritmo (l, CAIDA_A, 370, 468);
		} else {
			perilla (*this, l, GANANCIA, { 89.5f, 450, 25, "Auto Gain", "", "", 14.2f, 1, 0, nullptr, nullptr, .8f, 2 });
			perilla (*this, l, CAIDA_G, { 309.5f, 450, 25, "Decay", "10", "1000", 14.2f, 1, 0, nullptr, nullptr, .8f, 2 });
		}
		l.texto ("Peak", 488.5f, 399 + D / 2, 11.6f, GRIS, Centro);
		menu (*this, l, RETEN_A, 488.5f, 416.5f);
		boton (l, HOLD_A, "Hold", 459, 426);
		boton (l, BORRA_A, "Reset", 459, 458);
		l.texto ("Level", 611, 399, 11.6f, GRIS, Centro);
		menu (*this, l, NIVEL, 612, 416.5f, val (NIVEL) > 3.5 ? 12.6f : 14.5f);
		l.texto ("Return Rate", 613.5f, 455, 11.6f, GRIS, Centro);
		ritmo (l, CAIDA_N, 614, 472);
		l.texto ("Peak", 710, 399, 11.6f, GRIS, Centro);
		menu (*this, l, RETEN_N, 710.5f, 416.5f);
		boton (l, HOLD_N, "Hold", 681, 426);
		boton (l, BORRA_N, "Reset", 681, 458);
	}

private:
	static constexpr int G = 16384;
	Banco _f;
	Banco::Estado _e[2];
	Aguja _v[Banco::N], _a[2], _b[2];
	Sonoridad _s;
	Correlacion _c;
	PicoReal _r[2];
	double _ms[Banco::N] = {}, _q[2] = {}, _sr = 48000, _rn = 0, _ra = 0;
	int _bandas = -1, _m = -1, _ng = 0;
	std::atomic<int> _atento { 1 << 30 };
	std::atomic<float> _gon[2 * G] = {};
	std::atomic<uint32_t> _pg { 0 };

	void analiza (const float* const* in, int n)
	{
		const int d = (int) val (DETECTA), m = (int) val (MODO), N = _f.n;
		const double k = 1 - std::exp (-1 / ((m ? .125 : 1) * _sr));
		double p[Banco::N] = {};
		for (int i = 0; i < n; i++) {
			_f (_e[0], d == 3 ? .5 * (in[0][i] + in[1][i]) : in[d == 1][i]);
			if (d == 2) _f (_e[1], in[1][i]);
			const double *a = _e[0].y, *c = _e[1].y;
			if (m == 2) {
				if (d == 2) for (int b = 0; b < N; b++) p[b] = std::max (p[b], std::max (std::fabs (a[b]), std::fabs (c[b])));
				else for (int b = 0; b < N; b++) p[b] = std::max (p[b], std::fabs (a[b]));
			} else if (d == 2) for (int b = 0; b < N; b++) _ms[b] += k * (std::max (a[b] * a[b], c[b] * c[b]) - _ms[b]);
			else for (int b = 0; b < N; b++) _ms[b] += k * (a[b] * a[b] - _ms[b]);
		}
		const double caida = m == 2 ? CAIDAS[(int) val (CAIDA_A)] : 400, r = val (HOLD_A) > .5 ? RETIENE[(int) val (RETEN_A)] : 0;
		for (int b = 0; b < N; b++) _v[b].mete (m == 2 ? p[b] : std::sqrt (_ms[b]), n, _sr, caida, r);
	}
	void analizador (Lienzo& l)
	{
		const float Y0 = 80, Y1 = 342;
		const double top = val (ALTO), rango = val (MARGEN);
		auto Y = [&] (double v) { return (float) (Y0 + (Y1 - Y0) * std::clamp ((top - v) / rango, 0., 1.)); };
		const int paso = rango > 62 ? 10 : 5;
		l.texto ("dB", 33, 61.5f, 9.8f, NUMERO.alfa (.7f), Der);
		for (int v = (int) std::floor (top / paso) * paso; v >= top - rango - .01; v -= paso) {
			const float y = Y (v);
			l.rect (40.5f, y - .35f, 537, .8f, v ? LINEA : Color::hex (0x3e4955));
			l.texto (std::to_string (v), 35, y + 3.6f, 10, v ? NUMERO : Color::hex (0xa3afb9), Der);
		}
		l.texto ("Top:", 55, 61.5f, 11.7f, GRIS.alfa (.75f));
		l.texto ((top > 0 ? "+" : "") + params ()[ALTO].texto (top), 80, 61.5f, 11.7f, VERDE.alfa (.9f));
		l.texto ("Range:", 128, 61.5f, 11.7f, GRIS.alfa (.75f));
		l.texto (params ()[MARGEN].texto (rango), 167.5f, 61.5f, 11.7f, VERDE.alfa (.9f));
		zonas.push_back ({ Zona::Vertical, ALTO, 52, 49, 62, 17, 0, 200 });
		zonas.push_back ({ Zona::Vertical, MARGEN, 125, 49, 76, 17, 0, 200 });
		static const char* F[11] = { "16", "31", "62", "125", "250", "500", "1 k", "2 k", "4 k", "8 k", "16 k" };
		for (int k = 0; k < 11; k++) l.texto (F[k], 52.5f + 49.55f * k, 357, 9.8f, NUMERO, Centro);
		l.texto ("Hz", 580.5f, 357, 9.8f, NUMERO, Centro);
		const int N = _f.n;
		const float w = N == 63 ? 8.258f : 16.516f, x0 = N == 63 ? 52.5f : 52.5f + 49.55f / 3;
		for (int b = 0; b < N; b++) {
			const float x = x0 + w * b - w / 2 + .4f, y = Y (_v[b].v);
			if (y < Y1 - .3f) l.rect (x, y, w - .95f, Y1 - y, BARRA);
			if (val (HOLD_A) > .5) { const float q = Y (_v[b].marca); if (q < Y1 - .3f) l.rect (x, q - .6f, w - .95f, 1.2f, Color::hex (0x8cc4e6)); }
		}
	}
	void goniometro (Lienzo& l)
	{
		const float X = 309.5f, Yc = 211.5f, A = 139;
		const Color eje = Color::hex (0x2c3540);
		l.linea (X - A, Yc - A, X + A, Yc + A, .9f, eje);
		l.linea (X + A, Yc - A, X - A, Yc + A, .9f, eje);
		l.linea (X, Yc - A, X, Yc + A, .9f, eje);
		l.texto ("L", 162, 61.5f, 11.8f, GRIS, Centro);
		l.texto ("M", 310, 61.5f, 11.8f, GRIS, Centro);
		l.texto ("R", 458.5f, 61.5f, 11.8f, GRIS, Centro);
		const uint32_t w = _pg.load (std::memory_order_acquire);
		const double hz = _sr / std::max (1., (double) std::lround (_sr / 16000)), t = val (CAIDA_G) * .001;
		const int n = std::min (G - 600, std::max (64, (int) (t * hz)));
		static thread_local std::vector<Punto> q;
		q.resize (n);
		float pico = 1e-5f;
		for (int i = 0; i < n; i++) {
			const uint32_t j = (w - n + i) & (G - 1);
			const float a = _gon[2 * j].load (std::memory_order_relaxed), b = _gon[2 * j + 1].load (std::memory_order_relaxed);
			q[i] = { b - a, a + b };
			pico = std::max ({ pico, std::fabs (a), std::fabs (b) });
		}
		if (pico < 2e-5f) return;
		const float g = A * .37f * std::pow (pico, -(float) val (GANANCIA) / 100);
		l.recortar (20, 72, 580, 282);
		for (auto& p : q) p = { X + g * p.x, Yc - g * p.y };
		// lo viejo más apagado, en doce trozos
		for (int k = 0; k < 12; k++) {
			const int a = n * k / 12, b = std::min (n, n * (k + 1) / 12 + 1);
			std::vector<Punto> tramo;
			const float viejo = std::exp (-2.3f * (11 - k) / 12);
			for (int i = a; i < b; i++) if (tramo.empty () || std::hypot (q[i].x - tramo.back ().x, q[i].y - tramo.back ().y) > .6f) tramo.push_back (q[i]);
			if (tramo.size () > 1) l.trazar (tramo, .55f, Color::hex (0x8fd0f5, .22f + .62f * viejo));
		}
		l.sin_recorte ();
	}
	void niveles (Lienzo& l)
	{
		const float Y0 = 95.5f, Y1 = 298.3f;
		l.rect (606, 50, .8f, 305, LINEA);
		l.rect (606, 315, 160, .8f, LINEA);
		l.texto ("LUFS", 640.5f, 61.5f, 11.8f, GRIS, Centro);
		l.texto ("L", 703, 61.5f, 11.8f, GRIS, Centro);
		l.texto ("R", 741.5f, 61.5f, 11.8f, GRIS, Centro);
		const auto& e = escala_medidor ();
		for (size_t k = 0; k < e.size (); k++) {
			const float y = Y0 + 15.6f * k;
			l.texto (e[k].first, 681, y + 3.6f, 9.8f, k == 2 ? Color::hex (0xa3afb9) : NUMERO, Der);
			const Color c = k == 2 ? Color::hex (0x3e4955) : LINEA;
			l.rect (623.5f, y - .35f, 42, .8f, c);
			l.rect (685, y - .35f, 67, .8f, c);
		}
		for (float x : { 657.5f, 691.5f, 722.5f }) l.rect (x, Y0, .7f, Y1 - Y0, LINEA);
		l.texto ("dB", 675.5f, 81, 9.8f, NUMERO, Centro);
		const Color tenue = NUMERO.alfa (.85f);
		const float u = (float) val (UMBRAL_P), obj = (float) val (OBJETIVO), li = _s.i, ls = _s.s;
		auto num = [&] (float v, float x, float y, float lim) { l.texto (decimas (v), x, y, 9.2f, v > 0 ? TOPE : v > lim + .05f ? AVISO : CIFRA_MED, Der); };
		l.texto ("LU-I", 624, 74.8f, 9, tenue);
		l.texto ("LU-S", 624, 87.8f, 9, tenue);
		num (li, 665, 74.8f, obj);
		num (ls, 665, 87.8f, obj);
		const int m = (int) val (NIVEL);
		const bool dos = m == 2 || m == 4;
		if (m != 1) {
			l.texto (m >= 3 ? "True P" : "Peak", 722.5f, 74.8f, 9, tenue, Centro);
			num (_a[0].tope, 709, 74.8f, u);
			num (_a[1].tope, 755.5f, 74.8f, u);
		}
		if (m == 1 || dos) {
			l.texto ("RMS", 722.5f, 87.8f, 9, tenue, Centro);
			num (_b[0].tope, 709, 87.8f, u);
			num (_b[1].tope, 755.5f, 87.8f, u);
		}
		columna (l, 638, 11, Y0, Y1, _s.m, 0);
		for (int k = 0; k < 2; k++) {
			const float marca = val (HOLD_N) > .5 ? _a[k].marca.load () : -200.f;
			if (dos) {
				columna (l, k ? 738.5f : 700.7f, 5.4f, Y0, Y1, _a[k].v, u, marca);
				columna (l, k ? 730.7f : 706.8f, 7.1f, Y0, Y1, _b[k].v, u);
			} else columna (l, k ? 731.5f : 700.7f, 12.5f, Y0, Y1, m == 1 ? _b[k].v : _a[k].v, u, m == 1 ? -200 : marca);
		}
		const float yu = Y0 + (Y1 - Y0) * sitio (u), yo = Y0 + (Y1 - Y0) * sitio (obj) + .8f;
		l.rect (692, yu - .4f, 60, .8f, UMBRAL);
		l.trazar ({ { 687.5f, yu - 3 }, { 691, yu }, { 687.5f, yu + 3 } }, .9f, UMBRAL);
		l.rect (626.5f, yo - .4f, 35.5f, .8f, UMBRAL);
		l.trazar ({ { 622.5f, yo - 3 }, { 626, yo }, { 622.5f, yo + 3 } }, .9f, UMBRAL);
		zonas.push_back ({ Zona::Vertical, UMBRAL_P, 684, yu - 6, 68, 12, 0, 148 });
		zonas.push_back ({ Zona::Vertical, OBJETIVO, 619, yo - 6, 44, 12, 0, 148 });
		l.texto ("CORRELATION", 688, 335, 9.4f, NUMERO, Centro);
		correlacion (l, _c, 626, 751, 356.5f, 8, 13);
	}
	void boton (Lienzo& l, int i, const char* t, float x, float y)
	{
		const bool si = (i == HOLD_A || i == HOLD_N) && val (i) > .5;
		l.redondo (x, y, 59, 21, 2.5f, si ? Pintura (Color::hex (0x17212e)) : Pintura::lineal (0, y, 0, y + 21, { { 0, Color::hex (0x3d4a5f, .7f) }, { 1, Color::hex (0x37445a, .7f) } }));
		l.texto (t, x + 29.5f, y + 14.6f, 11.8f, si ? VERDE : Color::hex (0xaeb9c4), Centro);
		zonas.push_back ({ Zona::Boton, i, x, y, 59, 21 });
	}
	void grupo (Lienzo& l, int i, float x, float y, float w, float h, std::vector<const char*> op)
	{
		const float a = w / op.size ();
		l.redondo (x, y, w, h, 2.5f, Pintura::lineal (0, y, 0, y + h, { { 0, Color::hex (0x38465b) }, { 1, Color::hex (0x334056) } }));
		for (size_t k = 0; k < op.size (); k++) {
			const bool si = val (i) == k;
			if (si) l.redondo (x + a * k, y, a, h, 2.5f, Color::hex (0x17212e));
			else if (k) l.rect (x + a * k, y, .7f, h, Color (0, 0, 0, .22f));
			l.texto (op[k], x + a * (k + .5f) - .7f, y + 14.6f, 11.6f, si ? VERDE : Color::hex (0xaeb9c4), Centro);
			zonas.push_back ({ Zona::Opcion, i, x + a * k, y, a, h, (double) k });
		}
	}
	void corto (Lienzo& l, int i, const std::string& t, const std::string& u, float x, float y)
	{
		const float a = l.ancho (t, 14.5f) + (u.empty () ? 0 : l.ancho (" " + u, 11.6f)), x0 = x - a / 2 - 5, f = x0 + a + 8;
		cifra (l, t, u, x0, y, 14.5f, VERDE, Izq);
		for (int s : { -1, 1 }) l.trazar ({ { f - 2.6f, y - 4.6f + s * 1.6f }, { f, y - 4.6f + s * 4.4f }, { f + 2.6f, y - 4.6f + s * 1.6f } }, 1, VERDE);
		zonas.push_back ({ Zona::Menu, i, x0 - 4, y - 14.5f, a + 20, 20 });
	}
	void ritmo (Lienzo& l, int i, float x, float y)
	{
		std::string t = params ()[i].texto (val (i));
		corto (l, i, t.substr (0, t.find (' ')), "dB/s", x, y);
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Multi> (); }
