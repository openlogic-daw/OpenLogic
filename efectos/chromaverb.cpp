// ChromaVerb: catorce salas con caída distinta por frecuencias, ecualizador de salida y su nube de partículas.
#include "nucleo/cromas.hpp"
#include "nucleo/conv.hpp"
#include <chrono>
using namespace ol;

namespace {

enum { SECO, MOJADO, TIPO, PREVIO, P_NOTA, P_FIG, CAIDA, C_NOTA, C_FIG, ATAQUE, TAMANO, DENSIDAD, DISTANCIA, REPARTO, ANCHO, MONO, MONO_HZ, HIELA,
	CALIDAD, HONDO, RITMO, FUENTE, SUAVE, NODO, EQ = NODO + 12, BANDA, NUBE = BANDA + 24, TOTAL };
enum { Z_NODO = 100, Z_BANDA = 110, Z_ICONO = 120, Z_MAIN = 130, Z_DETAILS, Z_TIPO, Z_FUERA, Z_SALA = 140 };

const Color VIVO = Color::hex (0xf0714e), TINTA = Color::hex (0x2b2c2d), PAPEL = Color::hex (0xdedede), EJE = Color::hex (0x5c6168);

/** Salas con solo los dos estantes de Damping y sin Freeze. */
bool corta (int t) { return t == 3 || t == 7 || t == 8 || t == 10 || t == 11 || t == 12; }

struct Figura { const char* t; double redondas; };
const std::vector<Figura>& figuras ()
{
	static const std::vector<Figura> f = { { "None", 0 }, { "1/128", 1 / 128. }, { "1/64t", 1 / 96. }, { "1/64", 1 / 64. }, { "1/32t", 1 / 48. }, { "1/64d", 3 / 128. }, { "1/32", 1 / 32. }, { "1/16t", 1 / 24. }, { "1/32d", 3 / 64. }, { "1/16", 1 / 16. }, { "1/8t", 1 / 12. }, { "1/16d", 3 / 32. }, { "1/8", 1 / 8. }, { "1/4t", 1 / 6. }, { "1/8d", 3 / 16. }, { "1/4", 1 / 4. }, { "1/2t", 1 / 3. }, { "1/4d", 3 / 8. }, { "1/2", 1 / 2. } };
	return f;
}
const std::vector<Figura>& largas ()
{
	static const std::vector<Figura> f = { { "1/8", 1 / 8. }, { "1/4t", 1 / 6. }, { "1/8d", 3 / 16. }, { "1/4", 1 / 4. }, { "1/2t", 1 / 3. }, { "1/4d", 3 / 8. }, { "1/2", 1 / 2. }, { "1/2d", 3 / 4. }, { "1 Bar", 1 }, { "1.5 Bars", 1.5 }, { "2 Bars", 2 }, { "3 Bars", 3 }, { "4 Bars", 4 }, { "5 Bars", 5 }, { "6 Bars", 6 }, { "8 Bars", 8 }, { "10 Bars", 10 }, { "12 Bars", 12 }, { "16 Bars", 16 }, { "20 Bars", 20 }, { "24 Bars", 24 }, { "28 Bars", 28 }, { "32 Bars", 32 } };
	return f;
}
std::vector<const char*> nombres (const std::vector<Figura>& f) { std::vector<const char*> n; for (auto& q : f) n.push_back (q.t); return n; }

/** Sitio del mando de Decay, medido. */
std::vector<double> caidas_ ()
{
	static const double N[] = { 0, .203, .373, .49, .541, .633, .753, .852, .95, 1 }, V[] = { .3, .66, 1, 1.5, 2, 4.1, 12, 30, 70, 100 };
	std::vector<double> p;
	for (int i = 0, j = 0; i <= 40; i++) {
		const double n = i / 40.;
		while (j < 8 && n > N[j + 1]) j++;
		p.push_back (V[j] * std::pow (V[j + 1] / V[j], (n - N[j]) / (N[j + 1] - N[j])));
	}
	return p;
}
std::vector<double> razones () { std::vector<double> p; for (int i = 0; i <= 60; i++) p.push_back (1 + (i < 48 ? (i - 48) * .5 / 26.8 : (i - 48) * .5 / 6)); return p; }

class ChromaVerb final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "ChromaVerb", "Fx|Reverb", { 0x4f4c4368, 0x726f6d61, 0x56657262, 0x20200001 }, 1028, 706, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = [] {
			std::vector<Param> v = {
				{ "Dry", "%", 0, 100, 100, Escala::Lineal, 0 },
				{ "Wet", "%", 0, 100, 70, Escala::Lineal, 0 },
				{ "Room Type", "", 0, 13, 0, Escala::Pasos, 0, { "Room", "Chamber", "Concert Hall", "Theatre", "Synth Hall", "Digital", "Dark Room", "Dense Room", "Smooth Space", "Vocal Hall", "Reflective Hall", "Strange Room", "Airy", "Bloomy" } },
				{ "Predelay", "ms", 0, 1000, 8, Escala::Lineal, 0 },
				{ "Predelay Sync", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
				{ "Predelay Note", "", 0, (double) figuras ().size () - 1, 0, Escala::Pasos, 0, nombres (figuras ()) },
				{ "Decay", "s", .3, 100, 1, Escala::Lineal, 2, {}, 1, caidas_ () },
				{ "Decay Sync", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
				{ "Decay Note", "", 0, (double) largas ().size () - 1, 6, Escala::Pasos, 0, nombres (largas ()) },
				{ "Attack", "%", 0, 100, 0, Escala::Lineal, 0 },
				{ "Size", "%", 0, 100, 50, Escala::Lineal, 0 },
				{ "Density", "%", 0, 100, 60, Escala::Lineal, 0 },
				{ "Distance", "%", 0, 100, 50, Escala::Lineal, 0 },
				{ "Early/Late", "%", 0, 100, 50, Escala::Lineal, 0 },
				{ "Width", "%", 0, 150, 100, Escala::Lineal, 0 },
				{ "Mono Maker", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
				{ "Mono Maker Frequency", "Hz", 20, 5000, 20, Escala::Log, 0 },
				{ "Freeze", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
				{ "Quality", "", 0, 2, 1, Escala::Pasos, 0, { "Low", "High", "Ultra" } },
				{ "Mod Depth", "%", 0, 100, 25, Escala::Lineal, 0 },
				{ "Mod Speed", "Hz", .1, 10, .7, Escala::Log, 2 },
				{ "Mod Source", "", 0, 2, 1, Escala::Pasos, 0, { "Sine", "Random", "Noise" } },
				{ "Smoothing", "%", 0, 100, 0, Escala::Lineal, 0 },
			};
			static const char* const N[4][3] = { { "Damping Low Shelf Frequency", "Damping Low Shelf Ratio", "Damping Low Shelf Q" }, { "Damping Peak 1 Frequency", "Damping Peak 1 Ratio", "Damping Peak 1 Q" }, { "Damping Peak 2 Frequency", "Damping Peak 2 Ratio", "Damping Peak 2 Q" }, { "Damping High Shelf Frequency", "Damping High Shelf Ratio", "Damping High Shelf Q" } };
			static const double F[4] = { 300, 500, 2000, 4000 };
			for (int i = 0; i < 4; i++) {
				const bool estante = i == 0 || i == 3;
				v.push_back ({ N[i][0], "Hz", 20, 20000, F[i], Escala::Log, 0 });
				v.push_back ({ N[i][1], "x", razones ().front (), 2, 1, Escala::Lineal, 2, {}, 1, razones () });
				v.push_back ({ N[i][2], "", .1, estante ? 2. : 10., estante ? 1 : .71, Escala::Log, 2 });
			}
			v.push_back ({ "Output EQ", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } });
			static const char* const B[6][4] = { { "Low Cut On", "Low Cut Frequency", "Low Cut Slope", "Low Cut Q" }, { "Low Shelf On", "Low Shelf Frequency", "Low Shelf Gain", "Low Shelf Q" }, { "Peak 1 On", "Peak 1 Frequency", "Peak 1 Gain", "Peak 1 Q" }, { "Peak 2 On", "Peak 2 Frequency", "Peak 2 Gain", "Peak 2 Q" }, { "High Shelf On", "High Shelf Frequency", "High Shelf Gain", "High Shelf Q" }, { "High Cut On", "High Cut Frequency", "High Cut Slope", "High Cut Q" } };
			static const double H[6] = { 20, 200, 500, 2000, 5000, 12000 }, Q[6] = { .71, 1, .6, .6, 1, .71 };
			for (int i = 0; i < 6; i++) {
				const bool corte = i == 0 || i == 5, estante = i == 1 || i == 4;
				v.push_back ({ B[i][0], "", 0, 1, corte ? 0. : 1., Escala::Pasos, 0, { "Off", "On" } });
				v.push_back ({ B[i][1], "Hz", 20, 20000, H[i], Escala::Log, 0 });
				if (corte) v.push_back ({ B[i][2], "dB/Oct", 0, 1, 1, Escala::Pasos, 0, { "6", "12" } });
				else v.push_back ({ B[i][2], "dB", -24, 24, 0, Escala::Lineal, 1 });
				v.push_back ({ B[i][3], "", .1, estante ? 2. : 10., Q[i], Escala::Log, 2 });
			}
			v.push_back ({ "Visualizer", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } });
			return v;
		} ();
		return p;
	}
	double cola () const override { return val (HIELA) > .5 ? 3600 : 1 + 1.1 * segundos () * 2; }

	void preparar (double sr) override
	{
		_sr = sr;
		_sala.preparar (sr);
		const size_t n = (size_t) (.01 * sr) + 1;
		for (auto& t : _tarde) t.assign (n, 0.f);
		limpiar ();
	}
	void limpiar () override
	{
		_sala.limpiar ();
		for (auto& t : _tarde) std::fill (t.begin (), t.end (), 0.f);
		for (auto& b : _eq) b.limpiar ();
		for (auto& b : _bajo) b.limpiar ();
		_pa.limpiar (); _pb.limpiar ();
		_zm[0] = _zm[1] = _zw = 0;
		_ps = 0;
		_seco = val (SECO) / 100; _moja = val (MOJADO) / 100; _ancho = val (ANCHO) / 100;
	}
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		SalaCroma::Mandos m;
		m.tipo = (int) val (TIPO);
		m.previo = std::min (3000., val (P_NOTA) > .5 ? figuras ()[(size_t) val (P_FIG)].redondas * 240000 / std::max (20., tempo.load ()) : val (PREVIO));
		m.caida = segundos ();
		m.ataque = val (ATAQUE) / 100; m.tamano = val (TAMANO) / 100; m.densidad = val (DENSIDAD) / 100; m.distancia = val (DISTANCIA) / 100; m.reparto = val (REPARTO) / 100;
		m.hondo = val (HONDO) / 100; m.ritmo = val (RITMO); m.suave = val (SUAVE) / 100; m.fuente = (int) val (FUENTE);
		m.hiela = val (HIELA) > .5 && !corta (m.tipo);
		for (int i = 0; i < 4; i++) {
			m.f[i] = val (NODO + 3 * i);
			m.r[i] = corta (m.tipo) && (i == 1 || i == 2) ? 1 : val (NODO + 3 * i + 1);
			m.q[i] = val (NODO + 3 * i + 2);
		}
		const bool eq = val (EQ) > .5, baja = val (CALIDAD) < .5, mono = val (MONO) > .5;
		if (eq) filtros (_eq, _pa, _pb);
		if (baja) for (int i = 0; i < 2; i++) _bajo[i].paso_bajo (11700, i ? 1.3066 : .5412, _sr);
		const double k = 1 - std::exp (-1 / (.01 * _sr)), cm = std::tan (PI * std::min (val (MONO_HZ) / _sr, .49)), km = cm / (1 + cm), cw = std::tan (PI * std::min (5300 / _sr, .49)), kw = cw / (1 + cw);
		const double seco = val (SECO) / 100, moja = val (MOJADO) / 100, ancho = val (ANCHO) / 100;
		const size_t L = (size_t) (191 / 48000. * _sr);
		for (int a = 0; a < n; a += SalaCroma::TROZO) {
			const int b = std::min (SalaCroma::TROZO, n - a);
			double y[2][SalaCroma::TROZO];
			float x[2][SalaCroma::TROZO];
			for (int c = 0; c < 2; c++) for (int i = 0; i < b; i++) x[c][i] = std::isfinite (in[c][a + i]) ? in[c][a + i] : 0;
			const float* px[2] = { x[0], x[1] };
			_sala.trozo (m, px, y, b);
			for (int i = 0; i < b; i++) {
				_seco += k * (seco - _seco); _moja += k * (moja - _moja); _ancho += k * (ancho - _ancho);
				double M = .5 * (y[0][i] + y[1][i]), S = .5 * (y[0][i] - y[1][i]);
				// por encima de 100 los lados crecen hasta unos 5 kHz
				const double h = (S - _zw) * kw, l = h + _zw;
				_zw = l + h;
				S = _ancho <= 1 ? S * _ancho : S + (_ancho - 1) * .83 * l;
				for (int q = 0; q < 2; q++) { const double v = (S - _zm[q]) * km, w = v + _zm[q]; _zm[q] = w + v; if (mono) S -= w; }
				double w[2] = { M + S, M - S };
				for (int c = 0; c < 2; c++) {
					double z = w[c];
					if (baja) {
						for (auto& f : _bajo) z = f.tic (z, c);
						_tarde[c][_ps % _tarde[c].size ()] = (float) z;
						z = _tarde[c][(_ps + _tarde[c].size () - L) % _tarde[c].size ()];
					}
					if (eq) {
						z = _pa.tic (z, c);
						for (auto& f : _eq) z = f.tic (z, c);
						z = _pb.tic (z, c);
					}
					w[c] = z * _moja;
					out[c][a + i] = (float) (_seco * x[c][i] + w[c]);
				}
				_ps++;
				mira ((float) (.5 * (w[0] + w[1])));
			}
		}
	}

	bool animado () const override { return true; }
	void pintar (Lienzo& l) override;
	void raton (int z, int fase, float x, float y, bool mayus, bool alt) override;

private:
	static constexpr int FFT = 4096, COL = 128;
	double _sr = 48000, _seco = 1, _moja = .7, _ancho = 1, _zm[2] = {}, _zw = 0;

	SalaCroma _sala;
	std::vector<float> _tarde[2];
	size_t _ps = 0;
	Biquad _eq[4], _bajo[2];
	Corte _pa, _pb;

	// ventana
	bool _detalles = false;
	int _nodo = -1, _banda = -1;
	float _rx = 0, _ry = 0;
	double _rf = 0, _rv = 0;
	std::atomic<float> _v[FFT] = {};
	std::atomic<uint32_t> _n { 0 };
	float _alto[COL] = {};
	struct Mota { float x, y, v, vida, r, baila; };
	std::vector<Mota> _motas;
	std::chrono::steady_clock::time_point _antes {};
	double _ola = 0;
	unsigned _semilla = 5;

	float azar () { _semilla = _semilla * 1664525u + 1013904223u; return (_semilla >> 8) / 16777216.f; }
	void mira (float x) { const uint32_t i = _n.load (std::memory_order_relaxed); _v[i % FFT].store (x, std::memory_order_relaxed); _n.store (i + 1, std::memory_order_release); }
	double segundos () const { return val (C_NOTA) > .5 ? std::clamp (largas ()[(size_t) val (C_FIG)].redondas * 240 / std::max (20., tempo.load ()), .3, 100.) : val (CAIDA); }
	static int orden (double s) { return s < .5 ? 1 : 2; }
	void filtros (Biquad* b, Corte& pa, Corte& pb) const
	{
		auto B = [&] (int i, int q) { return val (BANDA + 4 * i + q); };
		if (B (0, 0) > .5) pa.pon (true, B (0, 1), orden (B (0, 2)), B (0, 3), _sr); else pa.n = 0;
		if (B (5, 0) > .5) pb.pon (false, B (5, 1), orden (B (5, 2)), B (5, 3), _sr); else pb.n = 0;
		for (int i = 1; i < 5; i++) {
			const double f = B (i, 1), g = B (i, 2), q = B (i, 3);
			if (B (i, 0) < .5) b[i - 1].nada ();
			else if (i == 1) b[0].estante_bajo (f, q_estante (q, g), g, _sr);
			else if (i == 4) b[3].estante_alto (f, q_estante (q, g), g, _sr);
			else b[i - 1].campana (f, q_campana (q, g, f, _sr), g, _sr);
		}
	}
	bool _salas = false; // el panel donde se elige la sala
	void salas (Lienzo& l);
	void fondo (Lienzo& l);
	void nube (Lienzo& l);
	void caida_ (Lienzo& l);
	void salida_ (Lienzo& l);
	void principal (Lienzo& l);
	void detalle (Lienzo& l);
	void cifra (Lienzo& l, const std::string& t, const char* u, float x, float y, Color c);
	void perilla (Lienzo& l, int i, const char* t, float x, float y, float r);
	void corredera (Lienzo& l, int i, const char* t, float x, bool viva = true);
	void nota (Lienzo& l, int i, float x, float y);
	void lectura (Lienzo& l, int clase, const std::string& b, int pf, int pg, int pq, Color c);
	static void icono (Lienzo& l, int clase, float x, float y, float s, Color c);
};

constexpr float X0 = 70, X1 = 959.5f, Y100 = 132, Y0DB = 238, PXDB = 5.66f;
float x_de (double f) { return X0 + (X1 - X0) * (float) (std::log (f / 20) / std::log (1000.)); }
double f_de (float x) { return 20 * std::pow (1000., std::clamp ((x - X0) / (X1 - X0), 0.f, 1.f)); }

Color tinte (float x)
{
	static const std::pair<float, uint32_t> C[] = { { 75, 0xb73230 }, { 150, 0xc95438 }, { 235, 0xe7aa46 }, { 325, 0xd3e05a }, { 440, 0x97ea68 }, { 560, 0x8fec8e }, { 690, 0x7bcee4 }, { 790, 0x8b8ad8 }, { 885, 0xb04aac }, { 940, 0xc03a95 } };
	if (x <= C[0].first) return Color::hex (C[0].second);
	for (int i = 1; i < 10; i++) if (x < C[i].first) return mezcla (Color::hex (C[i - 1].second), Color::hex (C[i].second), (x - C[i - 1].first) / (C[i].first - C[i - 1].first));
	return Color::hex (C[9].second);
}

void ChromaVerb::fondo (Lienzo& l)
{
	static thread_local std::vector<uint32_t> hecho;
	static thread_local float escala = 0;
	if (escala == l.s && hecho.size () == l.px.size ()) { l.px = hecho; return; }
	l.rect (0, 0, 1028, 706, PAPEL);
	l.rect (0, 0, 1028, 449, Pintura::funcion ([] (float x, float y) {
		auto suave = [] (float t) { t = std::clamp (t, 0.f, 1.f); return t * t * (3 - 2 * t); };
		const float dx = x < 110 ? (110 - x) / 108 : x > 945 ? (x - 945) / 90 : 0, dy = y < 78 ? (78 - y) / 88 : y > 372 ? (y - 372) / 62 : 0;
		return mezcla (mezcla (Color::hex (0x121619), Color::hex (0x16171b), y / 449), Color::hex (0x252a2e), suave (1 - std::hypot (dx, dy)));
	}));
	l.rect (0, 447.6f, 1028, 1.4f, Color::hex (0x101114));
	l.rect (0, 669.5f, 1028, 36.5f, Color::hex (0x262626));
	l.texto ("ChromaVerb", 514, 690.5f, 19.4f, Color::hex (0xf2f2f2), Centro);
	hecho = l.px;
	escala = l.s;
}

/** Niveles por columnas, resplandor y partículas que suben hasta ellos. */
void ChromaVerb::nube (Lienzo& l)
{
	const auto ahora = std::chrono::steady_clock::now ();
	double seg = std::min (.1, std::chrono::duration<double> (ahora - _antes).count ());
	const bool primera = _antes.time_since_epoch ().count () == 0;
	_antes = ahora;
	float meta[COL] = {};
	if (_n.load () >= 64) {
		const uint32_t n = _n.load (std::memory_order_acquire);
		static thread_local uint32_t visto = 0;
		if (n != visto || primera) {
			std::vector<Complejo> a (FFT);
			for (int i = 0; i < FFT; i++) a[i] = _v[(n + i) % FFT].load (std::memory_order_relaxed) * (.5 - .5 * std::cos (2 * PI * i / FFT));
			fft (a, false);
			std::vector<double> ac (FFT / 2 + 1, 0.);
			for (int i = 0; i < FFT / 2; i++) ac[i + 1] = ac[i] + std::norm (a[i]) * 2 / (.375 * FFT * (double) FFT);
			auto suma = [&] (double b) { b = std::clamp (b, 0., FFT / 2 - 1.); const int i = (int) b; return ac[i] + (ac[i + 1] - ac[i]) * (b - i); };
			for (int c = 0; c < COL; c++) {
				const double f = 20 * std::pow (1000., (c + .5) / COL), w = std::max (1.5, f * .23 * FFT / _sr), m = f * FFT / _sr + .5;
				const double L = 10 * std::log10 ((suma (m + w / 2) - suma (m - w / 2)) * (f * .23 * FFT / _sr) / w + 1e-12);
				meta[c] = (float) std::clamp ((L + 84) * 4, 0., 250.);
			}
		}
		visto = n;
	}
	const int pasos = primera ? 60 : 1;
	if (primera) seg = .05;
	for (int q = 0; q < pasos; q++) {
		for (int c = 0; c < COL; c++) _alto[c] += (float) (1 - std::exp (-seg / (meta[c] > _alto[c] ? .12 : .45))) * (meta[c] - _alto[c]);
		_ola += seg;
		if (_ola > .36) { // otra hilera
			_ola = 0;
			for (int i = 0; i < 130; i++) {
				const float x = X0 - 9 + (X1 - X0 + 28) * (i + azar ()) / 130;
				if (_alto[std::clamp ((int) ((x - X0) / (X1 - X0) * COL), 0, COL - 1)] > 6) _motas.push_back ({ x, 387 + 7 * azar (), .75f + .25f * azar () + (azar () < .5f ? .12f * azar () : 0), 0, .6f + 1.3f * azar () * azar (), azar () });
			}
		}
		size_t k = 0;
		for (Mota& m : _motas) {
			const float a = _alto[std::clamp ((int) ((m.x - X0) / (X1 - X0) * COL), 0, COL - 1)] * m.v * 1.06f;
			const float cima = 385 - a;
			m.vida += (float) seg;
			m.y += (float) (1 - std::exp (-seg / .95)) * (cima - m.y) + (float) seg * 6 * std::sin (m.vida * 2 + m.baila * 40);
			m.x += (float) seg * 7 * std::sin (m.vida * 1.3f + m.baila * 90);
			if (m.vida < 2.6f + 2 * m.baila && a > 3) _motas[k++] = m;
		}
		_motas.resize (k);
	}
	float tope = 0;
	for (float a : _alto) tope = std::max (tope, a);
	if (tope < 2) return;
	const float* alto = _alto;
	static const std::vector<Color> tabla = [] { std::vector<Color> t; for (int x = 0; x < 1028; x++) t.push_back (tinte ((float) x)); return t; } ();
	l.rect (40, 385 - tope - 34, 952, tope + 46, Pintura::funcion ([=] (float x, float y) {
		const float u = std::clamp ((x - X0) / (X1 - X0) * COL - .5f, 0.f, COL - 1.001f);
		const int i = (int) u;
		const float h = alto[i] + (alto[i + 1] - alto[i]) * (u - i);
		if (h < 1) return Color (0, 0, 0, 0);
		auto suave = [] (float t) { t = std::clamp (t, 0.f, 1.f); return t * t * (3 - 2 * t); };
		const float d = 385 - y;
		float k = suave ((h - d) / 56 + .42f) * suave ((396 - y) / 42) * suave ((x - 42) / 34) * suave ((992 - x) / 40) * std::min (1.f, h / 30);
		k *= .38f + .14f * std::clamp (d / std::max (h, 1.f), 0.f, 1.f);
		return tabla[(size_t) std::clamp (x, 0.f, 1027.f)].alfa (k);
	}));
	for (const Mota& m : _motas) {
		const float k = std::min (1.f, m.vida * 5) * std::min (1.f, (2.6f + 2 * m.baila - m.vida) * 1.5f);
		l.circulo (m.x, m.y, m.r, mezcla (tinte (m.x), Color (1, 1, 1), .06f).alfa (.9f * k));
	}
}

/** Campana, estante o corte en pequeño: 0 pasa-altos, 1 estante bajo, 2 campana, 3 estante alto, 4 pasa-bajos. */
void ChromaVerb::icono (Lienzo& l, int clase, float x, float y, float s, Color c)
{
	auto T = [&] (std::vector<Punto> v) { for (Punto& p : v) { p.x = x + s * p.x; p.y = y + s * p.y; } l.trazar (v, 1.1f, c); };
	const float d = clase == 3 || clase == 4 ? -1 : 1;
	if (clase == 0 || clase == 4) T ({ { -10.5f * d, 7.5f }, { -1.5f * d, -1.5f }, { 2.5f * d, -5.2f }, { 5.5f * d, -6.6f }, { 10.5f * d, -7 } });
	else if (clase == 2) for (float k : { -1.f, 1.f }) T ({ { -15, 0 }, { -8.5f, 0 }, { -6, 1.3f * k }, { -3, 5.8f * k }, { 0, 7.8f * k }, { 3, 5.8f * k }, { 6, 1.3f * k }, { 8.5f, 0 }, { 15, 0 } });
	else for (float k : { -1.f, 1.f }) T ({ { -12.5f * d, 7 * k }, { -2.5f * d, 7 * k }, { .3f * d, 5.8f * k }, { 5 * d, 0 }, { 12.5f * d, 0 } });
}

void ChromaVerb::lectura (Lienzo& l, int clase, const std::string& segundo, int pf, int pg, int pq, Color c)
{
	const Color gris = Color::hex (0x777b80);
	icono (l, clase, 307, 426.5f, .78f, gris);
	char t[32];
	auto dato = [&] (const char* n, const std::string& v, float x, float xv, int p) {
		l.texto (n, x, 430.8f, 15, gris);
		l.texto (v, xv, 430.8f, 15, c);
		zonas.push_back ({ Zona::Vertical, p, x, 414, xv - x + 62, 24, 0, 260 });
	};
	snprintf (t, sizeof t, "%.0f Hz", val (pf));
	dato ("Frequency:", t, 334, 415, pf);
	const float a = l.ancho (segundo, 15);
	dato ((segundo + ":").c_str (), params ()[pg].texto (val (pg)), 503.5f, 503.5f + a + 9, pg);
	dato ("Q:", params ()[pq].texto (val (pq)), 639.5f, 661, pq);
}

void ejes_x (Lienzo& l, float y0, float y1)
{
	for (int d = 10; d <= 10000; d *= 10) for (int m = 1; m < 10; m++) {
		const double f = d * m;
		if (f < 20 || f > 20000) continue;
		l.rect (x_de (f) - .5f, y0, 1, y1 - y0, Pintura::lineal (0, y0, 0, y1, { { 0, Color (1, 1, 1, .01f) }, { .12f, Color (1, 1, 1, .05f) }, { .9f, Color (1, 1, 1, .05f) }, { 1, Color (1, 1, 1, .01f) } }));
	}
	l.rect (x_de (20000) - .5f, y0, 1, y1 - y0, Color (1, 1, 1, .03f));
	struct M { const char* t; double f; };
	for (const M& m : { M { "20", 20 }, { "30", 30 }, { "40", 40 }, { "50", 50 }, { "60", 60 }, { "80", 80 }, { "100", 100 }, { "200", 200 }, { "300", 300 }, { "400", 400 }, { "600", 600 }, { "800", 800 }, { "1k", 1000 }, { "2k", 2000 }, { "3k", 3000 }, { "4k", 4000 }, { "6k", 6000 }, { "8k", 8000 }, { "10k", 10000 }, { "20k", 20000 } })
		l.texto (m.t, x_de (m.f), 396.6f, 11, EJE, Centro);
}

void ChromaVerb::caida_ (Lienzo& l)
{
	ejes_x (l, 62, 380);
	const double T = segundos ();
	static const double R[6] = { 2, 1, .8, .6, .4, .2 };
	for (double r : R) {
		const float y = Y100 - 10 * (float) nodo_de (r);
		l.rect (X0 - 15, y - .5f, X1 - X0 + 31, 1, Color (1, 1, 1, .045f));
		const Color c = r == 1 ? Color::hex (0xa4a7ab) : EJE;
		char t[24];
		snprintf (t, sizeof t, "%.0f%%", 100 * r);
		l.texto (t, 46.5f, y + 4, 11, c, Der);
		snprintf (t, sizeof t, "%.1f s", T * r);
		l.texto (t, 1003, y + 4, 11, c, Der);
	}
	if (val (NUBE) > .5) nube (l);
	// curvas
	const bool dos = corta ((int) val (TIPO));
	Biquad b[4];
	double g[4];
	bool hay = false;
	for (int i = 0; i < 4; i++) {
		const double f = val (NODO + 3 * i), q = val (NODO + 3 * i + 2);
		g[i] = nodo_de (val (NODO + 3 * i + 1));
		if (std::fabs (g[i]) < .05 || (dos && (i == 1 || i == 2))) { b[i].nada (); g[i] = dos && (i == 1 || i == 2) ? 0 : g[i]; continue; }
		hay = true;
		if (i == 0) b[i].estante_bajo (f, q_estante (q, g[i]), g[i], _sr);
		else if (i == 3) b[i].estante_alto (f, q_estante (q, g[i]), g[i], _sr);
		else b[i].campana (f, q_campana (q, g[i], f, _sr), g[i], _sr);
	}
	const int P = 220;
	std::vector<Punto> s[5];
	for (int p = 0; p <= P; p++) {
		const float x = X0 + (X1 - X0) * p / P;
		const double f = std::min (20 * std::pow (1000., p / (double) P), .49 * _sr);
		double t = 0;
		for (int i = 0; i < 4; i++) { const double v = a_db (b[i].ganancia (f, _sr)); t += v; s[i].push_back ({ x, Y100 - 10 * (float) v }); }
		s[4].push_back ({ x, std::clamp (Y100 - 10 * (float) t, 62.f, 384.f) });
	}
	if (hay) for (int i = 0; i < 4; i++) if (std::fabs (g[i]) >= .05) l.trazar (s[i], 1, i == _nodo ? Color (.92f, .93f, .94f, .85f) : Color (.75f, .77f, .8f, .38f));
	l.trazar (s[4], 2, VIVO);
	for (int i = 0; i < 4; i++) {
		if (dos && (i == 1 || i == 2)) continue;
		const float x = x_de (val (NODO + 3 * i)), y = Y100 - 10 * (float) (i == 0 || i == 3 ? g[i] / 2 : g[i]);
		if (i == _nodo) { l.circulo (x, y, 18.5f, Color (1, 1, 1, .2f)); l.circulo (x, y, 5.6f, Color (1, 1, 1)); }
		else l.circulo (x, y, 5.4f, Color::hex (0x9fa1a4, .88f));
		zonas.push_back ({ Zona::Raton, Z_NODO + i, x - 15, y - 15, 30, 30 });
	}
	if (_nodo >= 0) {
		static const int C[4] = { 1, 2, 2, 3 };
		lectura (l, C[_nodo], "Ratio", NODO + 3 * _nodo, NODO + 3 * _nodo + 1, NODO + 3 * _nodo + 2, VIVO);
	}
	l.texto ("DAMPING EQ", 53, 31.8f, 15.2f, Color::hex (0xa3a6a9));
	// tipo
	l.redondo (414, 7, 200, 38, 3, Color::hex (0x2b2121));
	l.texto (params ()[TIPO].texto (val (TIPO)), 514, 33.2f, 20, VIVO, Centro);
	zonas.push_back ({ Zona::Raton, Z_TIPO, 414, 7, 200, 38 });
	// partículas sí o no
	const bool on = val (NUBE) > .5;
	l.redondo (939, 412.5f, 36, 28, 3, Color::hex (0x0f0e12));
	unsigned a = 3;
	for (int i = 0; i < 46; i++) {
		const float r = 8.6f * std::sqrt ((i + .5f) / 46), t = 2.39996f * i;
		a = a * 1664525u + 1013904223u;
		l.circulo (957.3f + r * std::cos (t), 426.5f + r * std::sin (t), .55f + .4f * ((a >> 8) % 100) / 100, on ? VIVO.alfa (.95f) : Color::hex (0x777b80));
	}
	zonas.push_back ({ Zona::Boton, NUBE, 939, 412, 36, 29 });
}

const uint32_t COLOR_BANDA[6] = { 0xd23b2c, 0xd98a30, 0x52c43c, 0x56b4ea, 0x9478cf, 0xd42c8c };

void ChromaVerb::salida_ (Lienzo& l)
{
	const bool on = val (EQ) > .5;
	ejes_x (l, 92, 385);
	for (int d = 24; d >= -24; d -= d > 12 || d <= -12 ? 4 : 4) {
		const float y = Y0DB - PXDB * d;
		if (d) l.rect (X0 - 15, y - .5f, X1 - X0 + 31, 1, Color (1, 1, 1, .045f));
		char t[8];
		snprintf (t, sizeof t, d > 0 ? (d < 10 ? "+ %d" : "+%d") : d < 0 && d > -10 ? "- %d" : "%d", d < 0 && d > -10 ? -d : d);
		l.texto (t, 36.5f, y + 4, 11, EJE, Centro);
		l.texto (t, 990.5f, y + 4, 11, EJE, Centro);
	}
	for (float x : { 37.f, 991.f }) { l.texto ("+", x, 91.5f, 11, EJE, Centro); l.texto ("–", x, 394.5f, 11, EJE, Centro); }
	auto B = [&] (int i, int q) { return val (BANDA + 4 * i + q); };
	// curvas
	if (on) {
		Biquad b[4];
		Corte pa, pb;
		filtros (b, pa, pb);
		const int P = 222;
		std::vector<Punto> s[7];
		for (int p = 0; p <= P; p++) {
			const float x = X0 + (X1 - X0) * p / P;
			const double f = std::min (20 * std::pow (1000., p / (double) P), .49 * _sr);
			double t = 0;
			for (int i = 0; i < 6; i++) {
				const double v = a_db (i == 0 ? pa.ganancia (f, _sr) : i == 5 ? pb.ganancia (f, _sr) : b[i - 1].ganancia (f, _sr));
				t += v;
				s[i].push_back ({ x, std::clamp (Y0DB - PXDB * (float) v, 92.f, 384.5f) });
			}
			s[6].push_back ({ x, std::clamp (Y0DB - PXDB * (float) t, 92.f, 384.5f) });
		}
		auto relleno = [&] (const std::vector<Punto>& v, Color c) {
			Trazado t;
			t.mover (X0, Y0DB);
			for (const Punto& p : v) t.linea (p.x, p.y);
			t.linea (X1, Y0DB);
			l.rellenar (t, c);
		};
		for (int i = 0; i < 6; i++) if (B (i, 0) > .5) relleno (s[i], Color::hex (COLOR_BANDA[i], .17f));
		bool alguna = false;
		for (const Punto& p : s[6]) alguna |= std::fabs (p.y - Y0DB) > .3f;
		if (alguna) {
			Trazado t;
			t.mover (X0, Y0DB);
			for (const Punto& p : s[6]) t.linea (p.x, p.y);
			t.linea (X1, Y0DB);
			l.rellenar (t, Pintura::lineal (X0, 0, X1, 0, { { 0, Color::hex (0x85869e, .9f) }, { .35f, Color::hex (0x7b93a8, .9f) }, { .5f, Color::hex (0x74a29b, .9f) }, { .7f, Color::hex (0x6b92c0, .9f) }, { 1, Color::hex (0x7584b4, .9f) } }));
			l.trazar (s[6], 1, Color::hex (0xaab8cd, .8f));
			for (int i = 3; i < 6; i++) if (B (i, 0) > .5 && i != 3) relleno (s[i], Color::hex (COLOR_BANDA[i], .1f));
		}
		if (_banda >= 0 && B (_banda, 0) > .5) {
			const float x = x_de (B (_banda, 1));
			const Color c = Color::hex (COLOR_BANDA[_banda]);
			l.rect (std::max (x - 80, X0), 92, std::min (x + 80, X1) - std::max (x - 80, X0), 292, c.alfa (.1f));
			relleno (s[_banda], c.alfa (.4f));
			l.trazar (s[_banda], 2, c);
		}
	}
	l.rect (X0, Y0DB - .6f, X1 - X0, 1.2f, Color::hex (on ? 0x8a93a2 : 0x50545a, on ? .5f : 1.f));
	for (int i = 0; i < 6; i++) if (B (i, 0) > .5) {
		const float x = x_de (B (i, 1));
		const bool este = on && i == _banda;
		l.circulo (x, Y0DB, 5.4f, on ? Color::hex (COLOR_BANDA[i], este ? 1 : .5f) : Color::hex (0x50545a));
		if (!on) continue;
		float a = X0, z = X1;
		for (int o = 0; o < 6; o++) if (o != i && B (o, 0) > .5) { const float x2 = x_de (B (o, 1)); if (x2 < x || (x2 == x && o < i)) a = std::max (a, (x + x2) / 2); else z = std::min (z, (x + x2) / 2); }
		zonas.push_back ({ Zona::Raton, Z_BANDA + i, a, 92, std::max (z - a, 8.f), 292 });
	}
	static const float X[6] = { 94, 250.5f, 427, 594.5f, 760, 918 };
	static const int C[6] = { 0, 1, 2, 2, 3, 4 };
	for (int i = 0; i < 6; i++) {
		const bool si = B (i, 0) > .5;
		if (on && i == _banda && si) l.redondo (X[i] - 23, 51, 46, 29, 1.5f, Color::hex (COLOR_BANDA[i], .28f));
		icono (l, C[i], X[i], 65.5f, 1, si ? Color::hex (COLOR_BANDA[i]) : Color::hex (0x75787c));
		zonas.push_back ({ Zona::Raton, Z_ICONO + i, X[i] - 23, 51, 46, 29 });
	}
	if (on && _banda >= 0 && B (_banda, 0) > .5) lectura (l, C[_banda], C[_banda] == 0 || C[_banda] == 4 ? "Slope" : "Gain", BANDA + 4 * _banda + 1, BANDA + 4 * _banda + 2, BANDA + 4 * _banda + 3, Color::hex (COLOR_BANDA[_banda]));
	// encendido
	const Color c = on ? VIVO : Color::hex (0xa3a6a9);
	l.arco (466, 26, 7.7f, -PI_F / 2 + .55f, PI_F * 1.5f - .55f, 1.5f, c);
	l.rect (465.25f, 16, 1.5f, 9.5f, c);
	l.texto ("OUTPUT EQ", 481, 31.8f, 15.2f, Color::hex (0xa3a6a9));
	zonas.push_back ({ Zona::Boton, EQ, 454, 12, 116, 28 });
}

void ChromaVerb::cifra (Lienzo& l, const std::string& t, const char* u, float x, float y, Color c)
{
	const float a = l.ancho (t, 19.4f), b = *u ? l.ancho (u, 15) + 4.5f : 0, x0 = x - (a + b) / 2;
	l.texto (t, x0, y, 19.4f, c);
	if (*u) l.texto (u, x0 + a + 4.5f, y, 15, c);
}

void ChromaVerb::perilla (Lienzo& l, int i, const char* t, float x, float y, float r)
{
	const Param& p = params ()[i];
	const float A0 = PI_F * 2 / 3, AR = PI_F * 5 / 3, a = A0 + AR * (float) p.a_normal (val (i));
	l.texto (t, x - 1, 483.4f, 15.3f, TINTA, Centro);
	cifra (l, p.texto (val (i), false), p.escala == Escala::Pasos ? "" : p.unidad, x - 1, 507.6f, VIVO);
	l.circulo (x, y + 1.2f, r, Color (1, 1, 1, .55f));
	l.circulo (x, y, r, Color::hex (0xc9c9cb));
	l.circulo (x, y, r - 1, Pintura::lineal (0, y - r, 0, y + r, { { 0, Color::hex (0xf7f7f7) }, { 1, Color::hex (0xe7e7e9) } }));
	l.arco (x, y, r - .4f, A0, A0 + AR, 2, Color::hex (0x858585));
	if (a > A0 + .01f) l.arco (x, y, r + .4f, A0, a, 4.6f, VIVO);
	l.linea (x, y, x + (r + .5f) * std::cos (a), y + (r + .5f) * std::sin (a), 1.3f, VIVO);
	zonas.push_back ({ Zona::Perilla, i, x - r, y - r, 2 * r, 2 * r, 0, 260 });
	zonas.push_back ({ Zona::Vertical, i, x - 34, 489, 68, 24, 0, 260 });
}

void ChromaVerb::corredera (Lienzo& l, int i, const char* t, float x, bool viva)
{
	const float y0 = 522, y1 = 646, n = (float) params ()[i].a_normal (val (i)), y = y1 - (y1 - y0) * n, k = viva ? 1 : .38f;
	if (*t) l.texto (t, x - 2, 483.4f, 15.3f, TINTA, Centro);
	l.rect (x - 1.1f, y0, 2.2f, y1 - y0, mezcla (PAPEL, Color::hex (0x868686), viva ? 1 : .45f));
	l.rect (x - 2, y, 4, y1 - y, mezcla (PAPEL, VIVO, k));
	l.redondo (x - 16, y - 4, 32, 10, 1, Color (0, 0, 0, .1f));
	l.redondo (x - 15.5f, y - 5, 31, 10, 1, Pintura::lineal (0, y - 5, 0, y + 5, { { 0, Color::hex (0xfbfbfb) }, { 1, Color::hex (0xededed) } }));
	l.rect (x - 11.5f, y - .7f, 23, 1.4f, mezcla (Color::hex (0xf4f4f4), VIVO, k));
	zonas.push_back ({ Zona::Vertical, i, x - 20, y0 - 8, 40, y1 - y0 + 16, 0, y1 - y0 });
	zonas.push_back ({ Zona::Vertical, i, x - 36, 489, 72, 24, 0, 260 });
}

void ChromaVerb::nota (Lienzo& l, int i, float x, float y)
{
	const bool on = val (i) > .5;
	l.redondo (x - 18.5f, y - 13.5f, 37, 28.5f, 3, Color (0, 0, 0, .09f));
	l.redondo (x - 18, y - 14, 36, 27.5f, 3, on ? Pintura (VIVO) : Pintura::lineal (0, y - 14, 0, y + 13, { { 0, Color::hex (0xf8f8f8) }, { 1, Color::hex (0xe6e6e6) } }));
	const Color c = on ? Color::hex (0xffffff) : Color::hex (0x777777);
	Trazado t;
	for (int k = 0; k <= 20; k++) { const float a = 2 * PI_F * k / 20, u = 4.4f * std::cos (a), v = 3.1f * std::sin (a); k ? t.linea (x - 2.6f + u * .94f + v * .34f, y + 5 - u * .34f + v * .94f) : t.mover (x - 2.6f + u * .94f, y + 5 - u * .34f); }
	l.rellenar (t, c);
	l.rect (x + .4f, y - 9.5f, 1.3f, 14, c);
	l.trazar ({ { x + 1, y - 9 }, { x + 2.2f, y - 6.4f }, { x + 4.6f, y - 4 }, { x + 5.6f, y - 1.6f }, { x + 5.2f, y + .6f } }, 1.3f, c);
	zonas.push_back ({ Zona::Boton, i, x - 18, y - 14, 36, 28 });
}

void separa (Lienzo& l, float x, float y0) { l.rect (x - .5f, y0, 1, 660 - y0, Color::hex (0xc1c1c1)); l.rect (x + .5f, y0, 1, 660 - y0, Color::hex (0xe7e7e7)); }
void flechas (Lienzo& l, float x, float y, Color c)
{
	l.trazar ({ { x - 3.4f, y - 2.4f }, { x, y - 5.6f }, { x + 3.4f, y - 2.4f } }, 1, c);
	l.trazar ({ { x - 3.4f, y + 2.4f }, { x, y + 5.6f }, { x + 3.4f, y + 2.4f } }, 1, c);
}

void ChromaVerb::principal (Lienzo& l)
{
	perilla (l, ATAQUE, "Attack", 95, 557, 33.5f);
	perilla (l, TAMANO, "Size", 214.5f, 557, 33.5f);
	perilla (l, DENSIDAD, "Density", 334.5f, 557, 33.5f);
	perilla (l, DISTANCIA, "Distance", 703.5f, 557, 33.5f);
	const bool pn = val (P_NOTA) > .5, cn = val (C_NOTA) > .5;
	perilla (l, cn ? C_FIG : CAIDA, "Decay", 511.5f, 564.5f, 42.5f);
	l.texto ("0.3", 490, 621, 11.5f, TINTA, Centro);
	l.texto ("100", 535, 621, 11.5f, TINTA, Centro);
	nota (l, C_NOTA, 454, 486);
	nota (l, P_NOTA, 62, 625);
	l.texto ("Predelay", 93, 622.6f, 15.3f, TINTA);
	if (pn) {
		const std::string t = params ()[P_FIG].texto (val (P_FIG));
		const float a = l.ancho (t, 19.4f);
		l.texto (t, 92, 647, 19.4f, VIVO);
		flechas (l, 92 + a + 9, 642.5f, VIVO);
		zonas.push_back ({ Zona::Menu, P_FIG, 88, 628, 76, 24 });
	} else {
		cifra (l, params ()[PREVIO].texto (val (PREVIO), false), "ms", 122.5f, 647, VIVO);
		zonas.push_back ({ Zona::Vertical, PREVIO, 88, 628, 70, 24, 0, 3470 });
	}
	const bool cabe = !corta ((int) val (TIPO)), hiela = cabe && val (HIELA) > .5;
	l.redondo (481.5f, 630.5f, 60, 28, 3, Color (0, 0, 0, .09f));
	l.redondo (482, 630, 59, 27, 3, hiela ? Pintura (VIVO) : Pintura::lineal (0, 630, 0, 657, { { 0, Color::hex (0xf3f3f3, cabe ? 1.f : .5f) }, { 1, Color::hex (0xe6e6e6, cabe ? 1.f : .5f) } }));
	l.texto ("Freeze", 511.5f, 649, 15.3f, hiela ? Color::hex (0xffffff) : Color::hex (cabe ? 0x7f7f7f : 0xb9b9b9), Centro);
	if (cabe) zonas.push_back ({ Zona::Boton, HIELA, 482, 630, 59, 27 });
	corredera (l, SECO, "Dry", 860);
	corredera (l, MOJADO, "Wet", 960);
	cifra (l, params ()[SECO].texto (val (SECO), false), "%", 857.5f, 507.6f, VIVO);
	cifra (l, params ()[MOJADO].texto (val (MOJADO), false), "%", 958.5f, 507.6f, VIVO);
	for (float x : { 408.5f, 615.5f, 791.5f }) separa (l, x, 461);
}

void ChromaVerb::detalle (Lienzo& l)
{
	l.texto ("Quality", 76, 483.4f, 15.3f, TINTA, Centro);
	const std::string q = params ()[CALIDAD].texto (val (CALIDAD));
	const float a = l.ancho (q, 19.4f);
	l.texto (q, 69 - a / 2, 507.6f, 19.4f, VIVO);
	flechas (l, 69 + a / 2 + 11.5f, 502.8f, VIVO);
	zonas.push_back ({ Zona::Menu, CALIDAD, 40, 489, 72, 24 });
	corredera (l, RITMO, "Mod Speed", 204);
	cifra (l, params ()[RITMO].texto (val (RITMO), false), "Hz", 202.5f, 507.6f, VIVO);
	corredera (l, HONDO, "Mod Depth", 309);
	if (val (HONDO) < .5) cifra (l, "off", "", 307.5f, 507.6f, VIVO); else cifra (l, params ()[HONDO].texto (val (HONDO), false), "%", 307.5f, 507.6f, VIVO);
	const bool mueve = true;
	l.texto ("Mod Source", 424, 483.4f, 15.3f, TINTA, Centro);
	l.redondo (364.5f, 493.5f, 120, 28.5f, 3.5f, Color (0, 0, 0, .09f));
	l.redondo (365, 493, 119, 27.5f, 3.5f, Pintura::lineal (0, 493, 0, 521, { { 0, Color::hex (0xf8f8f8) }, { 1, Color::hex (0xe6e6e6) } }));
	const int s = (int) val (FUENTE);
	if (s == 0) { l.redondo (365, 493, 30, 27.5f, 3.5f, VIVO); l.rect (375, 493, 29.5f, 27.5f, VIVO); }
	if (s == 1) l.rect (405, 493, 39, 27.5f, VIVO);
	if (s == 2) { l.redondo (454, 493, 30, 27.5f, 3.5f, VIVO); l.rect (444.5f, 493, 29.5f, 27.5f, VIVO); }
	for (float x : { 404.5f, 444.5f }) l.rect (x - .3f, 493, .7f, 27.5f, Color (0, 0, 0, .08f));
	auto tono = [&] (int k) { return k == s ? Color::hex (0xffffff) : Color::hex (0x8a8a8a); };
	std::vector<Punto> v;
	for (int i = 0; i <= 40; i++) v.push_back ({ 372.5f + 23.f * i / 40, 507 - 6.8f * std::sin (2 * PI_F * i / 40) });
	l.trazar (v, 1.1f, tono (0));
	l.trazar ({ { 413, 513.5f }, { 413, 507 }, { 418.5f, 507 }, { 418.5f, 513.5f }, { 424, 513.5f }, { 424, 500 }, { 430, 500 }, { 430, 513.5f }, { 436, 513.5f }, { 436, 507 } }, 1.2f, tono (1));
	v.clear ();
	static const float R[] = { 1, 0, 2, -1, 3, -2, 2, -4, 1, -1, 3, -3, 2, -5, 0, -2, 3, -4, 1, -4, 4, -3, 0, -1 };
	for (int i = 0; i < 24; i++) v.push_back ({ 451.5f + 1.1f * i, 507.5f + R[i] });
	l.trazar (v, 1, tono (2));
	for (int k = 0; k < 3; k++) zonas.push_back ({ Zona::Opcion, FUENTE, 365 + 39.7f * k, 493, 39.7f, 28, (double) k });
	corredera (l, SUAVE, "Smoothing", 543, mueve);
	cifra (l, params ()[SUAVE].texto (val (SUAVE), false), "%", 541.5f, 507.6f, VIVO);
	corredera (l, REPARTO, "Early/Late", 686);
	char t[32];
	snprintf (t, sizeof t, "%.0f | %.0f", 100 - val (REPARTO), val (REPARTO));
	l.texto (t, 684, 507.6f, 19.4f, VIVO, Centro);
	l.texto ("0", 659, 523, 11.5f, TINTA, Centro); l.texto ("100", 709.5f, 523, 11.5f, TINTA, Centro);
	l.texto ("100", 659.5f, 653, 11.5f, TINTA, Centro); l.texto ("0", 709.5f, 653, 11.5f, TINTA, Centro);
	corredera (l, ANCHO, "Width", 827);
	cifra (l, params ()[ANCHO].texto (val (ANCHO), false), "%", 825.5f, 507.6f, VIVO);
	const bool m = val (MONO) > .5;
	const Color c = m ? VIVO : Color::hex (0x8a8a8a);
	corredera (l, MONO_HZ, "", 959, m);
	l.arco (900.5f, 478.5f, 6.2f, -PI_F / 2 + .55f, PI_F * 1.5f - .55f, 1.4f, c);
	l.rect (899.8f, 471, 1.4f, 7.5f, c);
	l.texto ("Mono Maker", 914, 483.4f, 15.3f, m ? TINTA : Color::hex (0x8a8a8a));
	cifra (l, params ()[MONO_HZ].texto (val (MONO_HZ), false), "Hz", 957.5f, 507.6f, m ? VIVO : mezcla (PAPEL, VIVO, .45f));
	zonas.push_back ({ Zona::Boton, MONO, 890, 468, 112, 20 });
	for (float x : { 135.5f, 609.5f, 760.5f }) separa (l, x, 461);
}

void ChromaVerb::pintar (Lienzo& l)
{
	fondo (l);
	if (_detalles) salida_ (l); else caida_ (l);
	// pestañas
	for (int k = 0; k < 2; k++) {
		const float x = k ? 874 : 773;
		const bool si = _detalles == (k == 1);
		l.redondo (x, 13, 100, 28, 2, Color::hex (si ? 0x14171a : 0x24282c));
		l.texto (k ? "DETAILS" : "MAIN", x + 49.5f, 31.8f, 15.2f, si ? VIVO : Color::hex (0xa3a6a9), Centro);
		zonas.push_back ({ Zona::Raton, k ? Z_DETAILS : Z_MAIN, x, 13, 100, 28 });
	}
	if (_detalles) detalle (l); else principal (l);
	if (_salas) salas (l);
}

/** Dibujo de puntos de cada sala: cada una con su figura. */
void dibujo (Lienzo& l, int k, float x, float y)
{
	static const uint32_t C[14] = { 0xe07a2a, 0xb95fe6, 0x6f8ff2, 0xe0405a, 0x5aa9e6, 0x6fd6c0, 0xcc3020, 0xd4481c, 0xd23bd0, 0x8a78f2, 0x62d46a, 0xe0a030, 0xe0488c, 0xc8c83a };
	const Color c = Color::hex (C[k]), flojo = Color::hex (C[k], .42f);
	l.circulo (x, y, 29, Pintura::radial (x, y, 29, { { 0, Color::hex (C[k], .26f) }, { .45f, Color::hex (C[k], .15f) }, { .75f, Color::hex (C[k], .05f) }, { 1, Color::hex (C[k], 0) } }));
	unsigned s = 11 + 17 * k;
	auto z = [&] { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.f; };
	auto p = [&] (float u, float v, float r, bool fuerte) { l.circulo (x + u, y + v, r, fuerte ? c : flojo); };
	auto corona = [&] (int n, float r, float t, bool fuerte, float a0 = 0) { for (int i = 0; i < n; i++) { const float a = a0 + 2 * PI_F * i / n; p (r * std::cos (a), r * std::sin (a), t, fuerte); } };
	auto cuadro = [&] (int n, float r0, float r1, float f) { for (int i = 0; i < n; i++) for (int j = 0; j < n; j++) { const float d = 33.f / (n - 1), b = i == 0 || j == 0 || i == n - 1 || j == n - 1 ? .2f : .6f; p (-16.5f + d * (i + b * (z () - .5f)), -16.5f + d * (j + b * (z () - .5f)), r0 + (r1 - r0) * z () * z (), z () < f); } };
	auto espiral = [&] (int n, float R, float r0, float r1, float f) { for (int i = 0; i < n; i++) { const float r = R * std::sqrt ((i + .4f) / n), a = 2.39996f * i; p (r * std::cos (a), r * std::sin (a), r0 + (r1 - r0) * z (), z () < f); } };
	switch (k) {
	case 0: cuadro (7, 1, 2.1f, .62f); break;
	case 1: p (0, 0, 3.9f, true); corona (4, 9.6f, 2.2f, true); corona (4, 9.2f, 1.3f, false, PI_F / 4); corona (4, 15.5f, 1.8f, true, PI_F / 4); corona (4, 15.6f, 1.3f, false); corona (8, 13.2f, 1.1f, true, PI_F / 8); break;
	case 2: espiral (62, 18, .7f, 1.4f, .7f); break;
	case 3: for (int i = 0; i < 9; i++) { const float v = -15 + 3.9f * i * (1 - .018f * i), q = 1 - i / 13.f; p (0, v, 2.5f * q, false); for (int m : { -1, 1 }) { p (m * (3.2f + 3.8f * q), v + 2, 1.9f * q + .3f, true); if (i) p (m * (6 + 7.5f * q), v + 1.4f, 1.7f * q + .2f, false); } } break;
	case 4: for (int i = 0; i < 7; i++) for (int j = 0; j < 7 - i; j++) { const float u = -14 + 4.9f * j + 1.9f * i * .8f + 1.5f * (z () - .5f), v = -14 + 4.6f * i + 1.6f * j * .9f + 1.5f * (z () - .5f); p (u, v, .8f + .7f * z (), z () < .7f); } break;
	case 5: for (int i = 0; i < 5; i++) for (int j = 0; j < 5; j++) p (-15 + 7.5f * i, -14 + 7 * j, 1.5f, i % 2 == 0 || (i == 3 && (j == 1 || j == 2))); break;
	case 6: cuadro (6, 1.2f, 2.1f, .3f); break;
	case 7: cuadro (9, .7f, 1.7f, .6f); break;
	case 8: p (0, 0, 3.3f, false); for (int i = 0; i < 6; i++) { const float a = PI_F / 2 + PI_F * i / 3, b = a + PI_F / 6; for (int j = 0; j < 4; j++) p ((6.3f + 3.9f * j) * std::cos (a), (6.3f + 3.9f * j) * std::sin (a), 2.1f - .4f * j, true); for (int j = 0; j < 3; j++) p ((8 + 3.6f * j) * std::cos (b), (8 + 3.6f * j) * std::sin (b), 1.6f - .3f * j, false); } break;
	case 9: espiral (44, 17, .7f, 1.5f, .75f); break;
	case 10: p (-4, 0, 2.8f, true); p (4, 0, 2.8f, true); for (int m : { -1, 1 }) { p (m * 10.f, 0, 1.9f, true); p (m * 14.f, 0, 1.5f, true); p (m * 18.f, 0, 1.2f, false); p (0, m * 9.f, 1.9f, true); p (0, m * 13.f, 1.6f, true); p (0, m * 17.f, 1.2f, false); } corona (4, 11, 1.8f, false, PI_F / 4); corona (8, 7.5f, 1.3f, false, PI_F / 8); corona (4, 17.5f, 1, true, .42f); corona (4, 17.5f, 1, true, PI_F / 2 - .42f); break;
	case 11: for (int i = 0; i < 46; i++) { const float a = -2.7f - .37f * i, r = 17 - .31f * i; p (r * std::cos (a), r * std::sin (a), i < 17 ? 2 - .05f * i : 1.1f, i < 17 || i % 3 == 0); } break;
	case 12: p (-1, -1, 2.8f, true); p (-1, -8, 2.4f, true); corona (7, 9, 1.6f, false, .3f); for (int i = 0; i < 9; i++) { const float a = .7f * i - .5f, r = 13 + 3 * std::sin (a * 2 + 1); p (.8f * r * std::cos (a), 1.1f * r * std::sin (a), 1 + 1.1f * z (), i % 4 != 1); } break;
	default: p (0, 0, 3.7f, true); corona (6, 15.6f, 2.7f, false, PI_F / 2); corona (6, 8.6f, 2, false, PI_F / 2); corona (6, 14.2f, 1.7f, true); corona (6, 14.2f, 1.7f, true, PI_F / 3 * .5f + .28f); corona (6, 7.8f, 1.3f, true); break;
	}
}

void ChromaVerb::salas (Lienzo& l)
{
	zonas.clear ();
	zonas.push_back ({ Zona::Raton, Z_FUERA, 0, 0, 1028, 706 });
	Trazado t;
	const float x0 = 258.5f, x1 = 765.5f, y0 = 70.5f, y1 = 351.5f, r = 5;
	t.mover (x0 + r, y0);
	t.linea (497, y0);
	for (int i = 0; i <= 16; i++) { const float u = i / 16.f, v = .5f - .5f * std::cos (PI_F * 2 * u); t.linea (497 + 31 * u, y0 - 15.5f * v); }
	t.linea (x1 - r, y0);
	const float E[4][3] = { { x1 - r, y0 + r, -PI_F / 2 }, { x1 - r, y1 - r, 0 }, { x0 + r, y1 - r, PI_F / 2 }, { x0 + r, y0 + r, PI_F } };
	for (auto& e : E) for (int i = 0; i <= 6; i++) { const float a = e[2] + PI_F / 2 * i / 6; t.linea (e[0] + r * std::cos (a), e[1] + r * std::sin (a)); }
	l.rellenar (t, Color::hex (0x1b1b1b));
	static const char* const N[14] = { "Room", "Chamber", "Concert Hall", "Theatre", "Synth Hall", "Digital", "Dark Room", "Dense", "Smooth Space", "Vocal Hall", "Reflective Hall", "Strange Room", "Airy", "Bloomy" };
	const int s = (int) val (TIPO);
	for (int k = 0; k < 14; k++) {
		const float x = 315.5f + 97.9f * (k % 5), y = 114 + 88 * (k / 5);
		if (k == s) l.redondo (x - 45, y - 31, 90, 80, 5, Color::hex (0x1f2531));
		dibujo (l, k, x, y);
		l.texto (N[k], x, y + 39, 12.6f, Color::hex (k == s ? 0xffffff : 0xd6d6d6), Centro, .35f);
		zonas.push_back ({ Zona::Raton, Z_SALA + k, x - 48, y - 42, 96, 88 });
	}
	std::vector<Punto> v;
	v.push_back ({ x0 + r, y0 });
	for (int i = 0; i <= 16; i++) { const float u = i / 16.f; v.push_back ({ 497 + 31 * u, y0 - 15.5f * (.5f - .5f * std::cos (PI_F * 2 * u)) }); }
	for (auto& e : E) for (int i = 0; i <= 6; i++) { const float a = e[2] + PI_F / 2 * i / 6; v.push_back ({ e[0] + r * std::cos (a), e[1] + r * std::sin (a) }); }
	v.push_back ({ x0 + r, y0 });
	l.trazar (v, 1, Color::hex (0xb8babb));
}

void ChromaVerb::raton (int z, int fase, float x, float y, bool mayus, bool)
{
	if (z == Z_MAIN || z == Z_DETAILS) { if (fase == 0) { _detalles = z == Z_DETAILS; _nodo = _banda = -1; cambios++; } return; }
	if (z == Z_TIPO || z == Z_FUERA || z >= Z_SALA) {
		if (fase) return;
		if (z >= Z_SALA) mandar.push_back ({ TIPO, (double) (z - Z_SALA) });
		_salas = z == Z_TIPO;
		cambios++;
		return;
	}
	if (z >= Z_ICONO && z < Z_ICONO + 6) {
		if (fase) return;
		const int i = z - Z_ICONO, p = BANDA + 4 * i;
		mandar.push_back ({ p, val (p) > .5 ? 0. : 1. });
		_banda = val (p) > .5 ? -1 : i;
		return;
	}
	const bool nodo = z < Z_BANDA;
	const int i = z - (nodo ? Z_NODO : Z_BANDA), pf = nodo ? NODO + 3 * i : BANDA + 4 * i + 1, pg = pf + 1;
	const Param& P = params ()[pg];
	if (fase == 0) {
		(nodo ? _nodo : _banda) = i;
		_rx = x; _ry = y;
		_rf = x_de (val (pf)); _rv = nodo ? nodo_de (val (pg)) : P.escala == Escala::Pasos ? P.a_normal (val (pg)) : val (pg);
		cambios++;
	}
	if (fase != 1) return;
	const float d = mayus ? .2f : 1;
	mandar.push_back ({ pf, std::round (f_de ((float) _rf + (x - _rx) * d)) });
	const double s = (_ry - y) * d;
	if (nodo) mandar.push_back ({ pg, std::clamp (razon_de (_rv + s / (i == 0 || i == 3 ? 5 : 10)), P.min, P.max) });
	else mandar.push_back ({ pg, P.escala == Escala::Pasos ? P.a_valor (_rv + s / 250) : std::clamp (_rv + s / PXDB, P.min, P.max) });
}

} // namespace

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<ChromaVerb> (); }
