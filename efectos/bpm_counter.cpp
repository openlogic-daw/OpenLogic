// BPM Counter: busca el tempo en la repetición de los golpes.
#include "nucleo/ecos_vista.hpp"
#include "nucleo/medida.hpp"
using namespace ol;

namespace {

enum { MITAD, DOBLE };

class Bpm final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "BPM Counter", "Fx|Analyzer", { 0x4f4c4270, 0x6d436f75, 0x656e4c6f, 0x67690001 }, 376, 197, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ ": 2", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "x 2", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
		};
		return p;
	}
	std::vector<std::pair<int, double>> seguir (int i) override { return val (i) > .5 ? std::vector<std::pair<int, double>> { { 1 - i, 0. } } : std::vector<std::pair<int, double>> {}; }
	void preparar (double sr) override
	{
		_sr = sr;
		_salto = std::max (1, (int) std::lround (sr / 400));
		_k = 1 - std::exp (-2 * PI * 200 / sr);
		limpiar ();
	}
	void limpiar () override
	{
		std::fill (_r, _r + N, 0.f);
		std::fill (_h, _h + N, 0.f);
		_b = _ea = _eb = _la = _lb = _m = 0;
		_n = _p = 0;
		_cuenta = _callado = 0;
		_tempo = 0;
	}
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		for (int i = 0; i < n; i++) {
			const double x = .5 * (in[0][i] + in[1][i]);
			_b += _k * (x - _b);
			_ea += _b * _b;
			_eb += (x - _b) * (x - _b);
			if (++_n == _salto) golpe ();
			for (int k = 0; k < 2; k++) out[k][i] = in[k][i];
		}
	}
	void pintar (Lienzo& l) override
	{
		hondo (l, 0, 0, 376, 197);
		float t = _tempo;
		if (val (MITAD) > .5) t /= 2;
		if (val (DOBLE) > .5) t *= 2;
		const bool hay = t > 0;
		const Color c = hay ? Color::hex (0xc3f9c3) : Color::hex (0x26343a);
		char b[16];
		snprintf (b, sizeof b, "%05.1f", hay ? t : 0);
		const float X[4] = { 61.5f, 147, 220.5f, 315.5f };
		const int d[4] = { b[0] - '0', b[1] - '0', b[2] - '0', b[4] - '0' };
		for (int k = 0; k < 4; k++) if (!hay || k || d[0]) numero (l, d[k], X[k] + (d[k] == 1 ? 31 : 0), 88.5f, c);
		l.rellenar (poligono ({ { 261, 120 }, { 271, 120 }, { 263.5f, 148 }, { 257, 148 } }), c);
		boton (l, MITAD, 22, ": 2");
		boton (l, DOBLE, 62, "x 2");
	}

private:
	static constexpr int N = 2048; // lo que se recuerda: unos cinco segundos
	float _r[N] = {}, _h[N] = {};
	double _sr = 48000, _k = 0, _b = 0, _ea = 0, _eb = 0, _la = 0, _lb = 0, _m = 0;
	int _salto = 120, _n = 0, _p = 0, _cuenta = 0, _callado = 0;
	std::atomic<float> _tempo { 0 };

	/** Cada 2,5 ms: cuánto han subido graves y agudos, y la autocorrelación de eso puesta al día. */
	void golpe ()
	{
		const double a = std::log10 (1e-7 + _ea / _n), b = std::log10 (1e-7 + _eb / _n);
		double f = std::max (0., a - _la) + .5 * std::max (0., b - _lb);
		_la += .12 * (a - _la);
		_lb += .12 * (b - _lb);
		_m += .003 * (f - _m);
		f -= _m;
		_callado = a < -6 && b < -6 ? _callado + 1 : 0;
		_ea = _eb = 0;
		_n = 0;
		_h[_p] = (float) f;
		const float g = .9994f, q = (float) f;
		for (int k = 0, j = _p; k < N; k++, j = (j - 1) & (N - 1)) _r[k] = _r[k] * g + q * _h[j];
		_p = (_p + 1) & (N - 1);
		if (++_cuenta % 100 == 0) busca ();
	}
	double en (double k) const { const int i = (int) k; return i + 1 < N ? _r[i] + (_r[i + 1] - _r[i]) * (k - i) : 0; }
	void busca ()
	{
		if (_callado > 1200 || _cuenta < 800) { _tempo = 0; return; }
		const double hz = _sr / _salto;
		double mejor = 0, v = 0;
		for (double t = 80; t <= 160; t += .1) {
			const double p = 60 * hz / t;
			double s = 0, c = 0;
			for (int k = 1; k * p < N - 2; k++) { s += std::max ({ en (k * p), en (k * p - .7), en (k * p + .7) }); c++; }
			s /= c;
			if (s > mejor) { mejor = s; v = t; }
		}
		if (mejor < .28 * _r[0]) { _tempo = 0; return; }
		// afina con las repeticiones más lejanas
		double x = 0, w = 0;
		const double p = 60 * hz / v;
		for (int k = 1; k * p < N - 4; k++) {
			int j = (int) std::lround (k * p);
			while (j > 1 && _r[j - 1] > _r[j]) j--;
			while (j < N - 2 && _r[j + 1] > _r[j]) j++;
			if (std::fabs (j - k * p) > 6) continue;
			const double a = _r[j - 1], b = _r[j], c = _r[j + 1], d = a - 2 * b + c, y = j + (d < 0 ? .5 * (a - c) / d : 0);
			x += y * k;
			w += (double) k * k;
		}
		_tempo = (float) (w ? 60 * hz * w / x : v);
	}

	void boton (Lienzo& l, int i, float x, const char* t)
	{
		const bool si = val (i) > .5;
		l.redondo (x, 160, 36, 27, 3.5f, si ? Color::hex (0x2b4358) : Color::hex (0x2b3442));
		l.texto (t, x + 18, 178.3f, 13.6f, si ? CIFRA_MED : Color::hex (0xaeb9c4), Centro);
		zonas.push_back ({ Zona::Boton, i, x, 160, 36, 27 });
	}
	static Trazado poligono (const std::vector<Punto>& p)
	{
		Trazado t;
		for (size_t i = 0; i < p.size (); i++) i ? t.linea (p[i].x, p[i].y) : t.mover (p[i].x, p[i].y);
		t.linea (p[0].x, p[0].y);
		return t;
	}
	/** Trazo de grosor fijo, con puntas rectas y esquinas vivas. */
	static void cinta (Lienzo& l, const std::vector<Punto>& p, float g, Color c)
	{
		std::vector<Punto> a, b;
		auto normal = [&] (size_t i) { const float x = p[i + 1].x - p[i].x, y = p[i + 1].y - p[i].y, d = std::hypot (x, y); return Punto { -y / d, x / d }; };
		for (size_t i = 0; i < p.size (); i++) {
			const Punto u = normal (i ? i - 1 : 0), v = normal (i + 1 < p.size () ? i : i - 1);
			const float q = g / 2 / std::max (.25f, (1 + u.x * v.x + u.y * v.y));
			a.push_back ({ p[i].x + q * (u.x + v.x), p[i].y + q * (u.y + v.y) });
			b.push_back ({ p[i].x - q * (u.x + v.x), p[i].y - q * (u.y + v.y) });
		}
		a.insert (a.end (), b.rbegin (), b.rend ());
		l.rellenar (poligono (a), c);
	}
	/** Cifra fina de 64 x 90, centrada en (x, y). */
	static void numero (Lienzo& l, int d, float x, float y, Color c)
	{
		const float G = 8.2f;
		auto arco = [&] (std::vector<Punto>& p, float cx, float cy, float rx, float ry, float a, float b) {
			for (int i = 0; i <= 40; i++) { const float q = (a + (b - a) * i / 40) * PI_F / 180; p.push_back ({ x + cx + rx * std::cos (q), y + cy + ry * std::sin (q) }); }
		};
		auto P = [&] (float a, float b) { return Punto { x + a, y + b }; };
		std::vector<Punto> p;
		switch (d) {
		case 0: arco (p, 0, 0, 28, 41, 0, 360.5f); break;
		case 1: p = { P (-31, -22), P (-4, -41), P (-4, 45) }; break;
		case 2: arco (p, 0, -17, 25.5f, 24, -178, 36); p.push_back (P (-23, 39)); cinta (l, p, G, c); p = { P (-28.5f, 41), P (30, 41) }; break;
		case 3: arco (p, -1, -20, 24, 22, -165, 90); cinta (l, p, G, c); p.clear (); arco (p, -2, 20, 28, 22.5f, -90, 165); break;
		case 4: p = { P (31, 21), P (-30, 21), P (13, -41), P (13, 45) }; break;
		case 5: p = { P (25, -41), P (-20, -41), P (-24.5f, 5.5f) }; cinta (l, p, G, c); p.clear (); arco (p, 0, 14, 26.5f, 27.5f, -150, 172); break;
		case 6: arco (p, 0, 15, 28, 27.5f, -180, 180.5f); cinta (l, p, G, c); p = { P (-28, 15) }; arco (p, 6, 8, 34, 50, 180, 290); break;
		case 7: p = { P (-28, -41), P (28, -41), P (-9, 45) }; break;
		case 8: arco (p, 0, -21, 24, 21, 0, 360.5f); cinta (l, p, G, c); p.clear (); arco (p, 0, 21, 28.5f, 21.5f, 0, 360.5f); break;
		default: arco (p, 0, -15, 28, 27.5f, 0, 360.5f); cinta (l, p, G, c); p = { P (28, -15) }; arco (p, -6, -8, 34, 50, 0, 110); break;
		}
		cinta (l, p, G, c);
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Bpm> (); }
