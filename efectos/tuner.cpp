// Tuner: afinador. Busca el periodo de la nota y dice cuál es y cuánto se aparta.
#include "nucleo/ecos_vista.hpp"
#include "nucleo/medida.hpp"
using namespace ol;

namespace {

enum { MUDO, REFERENCIA };

class Tuner final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Tuner", "Fx|Analyzer", { 0x4f4c5475, 0x6e657200, 0x656e4c6f, 0x67690001 }, 575, 399, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Mute", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Reference Tuning", "Hz", 400, 480, 440, Escala::Lineal, 1 },
		};
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr;
		_salto = std::max (1, (int) std::lround (sr / 24000));
		_hz = sr / _salto;
		_a = 1 - std::exp (-2 * PI * 2200 / sr);
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& x : _mem) x.store (0, std::memory_order_relaxed);
		_x = _y = 0;
		_n = 0;
		_g = val (MUDO) > .5 ? 0 : 1;
	}
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const double paso = 1 / (.01 * _sr), d = val (MUDO) > .5 ? 0 : 1;
		uint32_t p = _p.load (std::memory_order_relaxed);
		for (int i = 0; i < n; i++) {
			_x += _a * (.5 * (in[0][i] + in[1][i]) - _x);
			_y += _a * (_x - _y);
			if (++_n >= _salto) { _mem[p++ & (M - 1)].store ((float) _y, std::memory_order_relaxed); _n = 0; }
			_g += std::clamp (d - _g, -paso, paso);
			for (int k = 0; k < 2; k++) out[k][i] = (float) (in[k][i] * _g);
		}
		_p.store (p, std::memory_order_release);
	}
	void pintar (Lienzo& l) override
	{
		escucha ();
		const float X = 288, Y = 345;
		// chapa negra con su brillo
		l.rect (0, 0, 575, 399, Color::hex (0x1b1b1b));
		l.redondo (4, 3, 567, 396, 7, Pintura::lineal (0, 3, 0, 399, { { 0, Color::hex (0x202020) }, { .35f, Color::hex (0x1d1d1d) }, { 1, Color::hex (0x131313) } }));
		Trazado b;
		b.mover (4, 264);
		b.curva (288, 48, 571, 34);
		b.linea (571, 3);
		b.linea (4, 3);
		b.linea (4, 264);
		l.rellenar (b, Pintura::lineal (0, 3, 0, 264, { { 0, Color (1, 1, 1, .075f) }, { .5f, Color (1, 1, 1, .055f) }, { 1, Color (1, 1, 1, .035f) } }));
		l.rect (4, 3, 567, 396, Pintura::funcion ([] (float x, float y) { const float d = std::min (std::min (x - 4, 571 - x), std::min (y - 3, 399 - y)); return Color (0, 0, 0, .8f * std::pow (std::max (0.f, 1 - d / 15), 1.8f)); }));

		const bool bien = _nota >= 0 && std::fabs (_cents) < 3.5f;
		const Color alto = bien ? Color::hex (0x62c640) : Color::hex (0xe0a04a), bajo = bien ? Color::hex (0x48a52e) : Color::hex (0xdf6f2c), aguja = bien ? Color::hex (0x4fb438) : Color::hex (0xa4683a);
		const float R0 = 270.5f, R1 = 281;
		auto A = [] (float c) { return c * PI_F / 180; };
		auto sector = [&] (float a, float b, float r0, float r1, const Pintura& p) {
			Trazado t;
			for (int i = 0; i <= 24; i++) { const float q = a + (b - a) * i / 24; i ? t.linea (X + r1 * std::sin (q), Y - r1 * std::cos (q)) : t.mover (X + r1 * std::sin (q), Y - r1 * std::cos (q)); }
			for (int i = 24; i >= 0; i--) { const float q = a + (b - a) * i / 24; t.linea (X + r0 * std::sin (q), Y - r0 * std::cos (q)); }
			t.linea (X + r1 * std::sin (a), Y - r1 * std::cos (a));
			l.rellenar (t, p);
		};
		const float giro = A (_aguja), luz = .004f;
		for (int k = -5; k < 5; k++) sector (A (k * 10) + luz, A (k * 10 + 10) - luz, R0, R1, Color (1, 1, 1, .05f));
		if (_nota >= 0 && !bien) {
			sector (std::min (0.f, giro), std::max (0.f, giro), 97, R0, Color::hex (0xe09040, .16f));
			for (int k = -5; k < 5; k++) {
				const float a = std::max (A (k * 10) + luz, std::min (0.f, giro)), b = std::min (A (k * 10 + 10) - luz, std::max (0.f, giro));
				if (b > a) sector (a, b, R0, R1, Pintura::lineal (0, 70, 0, 95, { { 0, Color::hex (0xe0aa58) }, { 1, Color::hex (0xc98f42) } }));
			}
		}
		for (int k = -5; k <= 5; k++) {
			const float a = A (k * 10), r = 296 + std::abs (k);
			char t[8];
			snprintf (t, sizeof t, "%d", k * 10);
			l.texto (t, X + r * std::sin (a) - (k ? 0 : 1), Y - r * std::cos (a) + 4.5f, 14.6f, Color::hex (0x858585), Centro, .2f);
		}
		// aguja, más ancha abajo
		const Color ca = _nota < 0 ? Color::hex (0x6e6e6e) : aguja;
		const float s = std::sin (giro), c = std::cos (giro), g0 = 2.1f, g1 = .7f;
		Trazado t;
		auto en = [&] (float r, float q) { return Punto { X + r * s + q * c, Y - r * c + q * s }; };
		const Punto q[4] = { en (96, -g0), en (bien || _nota < 0 ? 289 : 279, -g1), en (bien || _nota < 0 ? 289 : 279, g1), en (96, g0) };
		t.mover (q[0].x, q[0].y);
		for (int k = 1; k < 5; k++) t.linea (q[k % 4].x, q[k % 4].y);
		l.rellenar (t, ca);
		l.arco (X, 343, 97, 4.71239f - 1.02f, 4.71239f + 1.02f, 1.3f, Pintura::lineal (207, 0, 369, 0, { { 0, Color (1, 1, 1, .05f) }, { .5f, Color (1, 1, 1, .28f) }, { 1, Color (1, 1, 1, .05f) } }));

		char z[24];
		snprintf (z, sizeof z, "%.1f Hz", val (REFERENCIA));
		const Color tenue = Color::hex (0x565656);
		l.texto (z, 174, 325, 19.6f, tenue, Centro, .35f);
		snprintf (z, sizeof z, "%d cents", _nota < 0 ? 0 : (int) std::lround (_cents));
		l.texto (z, 393, 325, 19.6f, tenue, Centro, .35f);
		zonas.push_back ({ Zona::Vertical, REFERENCIA, 127, 300, 102, 42, 0, 320 });
		if (_nota >= 0) {
			static const char* N[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
			const Pintura p = Pintura::lineal (0, 286, 0, 364, { { 0, alto }, { 1, bajo } });
			l.sombra (262, 290, 56, 70, 20, 22, alto.alfa (.10f));
			l.texto (N[_nota], X + 2, 364, 109, p, Centro, 4.5f);
		}
		l.texto ("M", 545, 384, 20, val (MUDO) > .5 ? Color::hex (0xe0a04a) : Color::hex (0x565656), Centro, .7f);
		zonas.push_back ({ Zona::Boton, MUDO, 528, 357, 35, 36 });
	}

private:
	static constexpr int M = 8192, V = 2048, L = 1100;
	std::atomic<float> _mem[M] = {};
	std::atomic<uint32_t> _p { 0 };
	double _sr = 48000, _hz = 24000, _a = 0, _x = 0, _y = 0, _g = 1;
	int _salto = 2, _n = 0;
	// de la ventana
	uint32_t _visto = 0;
	int _nota = -1, _nada = 0;
	float _cents = 0, _aguja = 0;

	/** Periodo por la función de diferencia normalizada, afinado con sus múltiplos. */
	void escucha ()
	{
		const uint32_t p = _p.load (std::memory_order_acquire);
		if (p == _visto) return;
		_visto = p;
		static thread_local std::vector<float> x;
		x.resize (V + L + 1);
		double e = 0;
		for (int i = 0; i < V + L + 1; i++) { x[i] = _mem[(p - (V + L + 1) + i) & (M - 1)].load (std::memory_order_relaxed); e += x[i] * x[i]; }
		double f = 0;
		if (e / (V + L) > 1e-8) f = busca (x.data ());
		if (f > 0) {
			const double n = 69 + 12 * std::log2 (f / val (REFERENCIA)), r = std::round (n);
			_cents = (float) (100 * (n - r));
			_nota = (((int) r % 12) + 12) % 12;
			_nada = 0;
		} else if (++_nada > 25) { _nota = -1; _cents = 0; }
		_aguja += .35f * (_cents - _aguja);
	}
	double busca (const float* x) const
	{
		static thread_local std::vector<double> r;
		r.assign (L + 1, 0.);
		double a = 0, b = 0;
		for (int i = 0; i < V; i++) a += x[i] * x[i];
		b = a;
		for (int k = 0; k <= L; k++) {
			float s = 0;
			for (int i = 0; i < V; i++) s += x[i] * x[i + k];
			r[k] = 2 * s / (a + b + 1e-12);
			b += x[V + k] * x[V + k] - x[k] * x[k];
		}
		// primer pico alto tras bajar de cero
		int k = 1;
		while (k < L && r[k] > 0) k++;
		double alto = 0;
		for (int j = k; j < L; j++) alto = std::max (alto, r[j]);
		if (alto < .8) return 0;
		for (; k < L; k++) if (r[k] > .93 * alto && r[k] >= r[k - 1] && r[k] >= r[k + 1]) break;
		if (k >= L) return 0;
		auto punta = [&] (int j) { const double a = r[j - 1], b = r[j], c = r[j + 1], d = a - 2 * b + c; return j + (d < 0 ? .5 * (a - c) / d : 0); };
		double t = punta (k);
		for (int m = 2; m * t < L - 2; m *= 2) {
			int j = (int) std::lround (m * t);
			for (int q = 0; q < 6 && j > 1 && j < L - 1; q++) { if (r[j + 1] > r[j]) j++; else if (r[j - 1] > r[j]) j--; else break; }
			if (r[j] < .8 * alto || std::fabs (j - m * t) > std::max (2., .25 * t)) break;
			t = punta (j) / m;
		}
		return _hz / t;
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Tuner> (); }
