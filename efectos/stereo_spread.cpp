// Stereo Spread: reparte bandas alternas del centro a la izquierda y a la derecha.
#include "nucleo/dsp.hpp"
#include "nucleo/gris.hpp"
using namespace ol;

namespace {

enum { GRAVE, AGUDO, ORDEN, INT_G, INT_A };

class StereoSpread final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Stereo Spread", "Fx|Spatial", { 0x4f4c5353, 0x53746572, 0x65537072, 0x65610001 }, 504, 217, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Lower Freq.", "Hz", 20, 20000, 200, Escala::Log, 0 },
			{ "Upper Freq.", "Hz", 20, 20000, 2000, Escala::Log, 0 },
			{ "Order", "", 2, 12, 8, Escala::Pasos, 0 },
			{ "Lower Int.", "%", -100, 100, 100, Escala::Lineal, 0 },
			{ "Upper Int.", "%", -100, 100, 100, Escala::Lineal, 0 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; limpiar (); }
	void limpiar () override { for (auto& b : _b) b = {}; _x1 = _x2 = 0; _vistos = ~0u; }
	double cola () const override { return 1; }
	bool animado () const override { return false; }
	/** Las dos frecuencias no se cruzan. */
	std::vector<std::pair<int, double>> seguir (int i) override
	{
		if (i == GRAVE && val (AGUDO) < val (GRAVE) * 1.15) return { { AGUDO, std::min (20000., val (GRAVE) * 1.15) } };
		if (i == AGUDO && val (GRAVE) > val (AGUDO) / 1.15) return { { GRAVE, std::max (20., val (AGUDO) / 1.15) } };
		return {};
	}
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		if (_vistos != cambios) { _vistos = cambios; _n = bandas (_b, _sr); }
		const double paso = 1 - std::exp (-1 / (.01 * _sr));
		for (int i = 0; i < n; i++) {
			const double l = in[0][i], r = in[1][i], x = (l + r) / 2;
			double d = 0;
			for (int k = 0; k < MAX; k++) {
				Banda& b = _b[k];
				b.g += paso * ((k < _n ? b.meta : 0) - b.g);
				const double y = b.b0 * (x - _x2) + b.a1 * b.y1 - b.a2 * b.y2;
				b.y2 = b.y1; b.y1 = std::fabs (y) < 1e-25 ? 0 : y;
				d += b.g * y;
			}
			_x2 = _x1; _x1 = x;
			out[0][i] = (float) (l + d);
			out[1][i] = (float) (r - d);
		}
	}
	void pintar (Lienzo& l) override
	{
		l.rect (0, 0, 504, 217, Color::hex (0x1b1c1e));
		chapa (l, 6.5f, 4.5f, 491, 209);
		raya_v (l, 69.5f, 6, 159); raya_v (l, 354.5f, 6, 159); raya_v (l, 418, 6, 212); raya_h (l, 159, 8, 418);
		rotulo (l, "Lower Int.", 37.5f, 18); rotulo (l, "Upper Int.", 383.5f, 18);
		rotulo (l, "Lower Freq.", 40.5f, 179); rotulo (l, "Upper Freq.", 382.5f, 179); rotulo (l, "Order", 457, 75);
		fader (*this, l, INT_G, 38, 33.5f, 131.5f, true);
		fader (*this, l, INT_A, 385, 33.5f, 131.5f, true);
		caja (*this, l, INT_G, 13, 145, 50, 12.5f); caja (*this, l, INT_A, 360, 145, 50, 12.5f);
		caja (*this, l, GRAVE, 13, 188, 55, 13); caja (*this, l, AGUDO, 356, 188, 54, 13); caja (*this, l, ORDEN, 430.5f, 145, 55.5f, 12.5f);
		perilla_aro (*this, l, ORDEN, 458, 110.5f, 26.5f);
		grafica (l);
		// Entre qué frecuencias
		const float a = x_f (val (GRAVE)), b = x_f (val (AGUDO)), y = 194;
		l.redondo (75, y - 4, 273, 8, 1.5f, Color::hex (0x2a303c));
		l.rect (75, y + 4.4f, 273, .8f, Color::hex (0x7a8aa0, .7f));
		for (float m : { 82.5f, 341.f }) l.rect (m, y + 5, .8f, 3.6f, Color::hex (0x8a99ad));
		l.rect (a, y - 3, b - a, 6, Pintura::lineal (0, y - 3, 0, y + 3, { { 0, Color::hex (0xa6dcfb) }, { 1, Color::hex (0x86c2ea) } }));
		tirador (l, a, y, 12, 6, true); tirador (l, b, y, 12, 6, true);
		zonas.push_back ({ Zona::Horizontal, GRAVE, 72, y - 8, (a + b) / 2 - 72, 16, 0, 264 });
		zonas.push_back ({ Zona::Horizontal, AGUDO, (a + b) / 2, y - 8, 351 - (a + b) / 2, 16, 0, 264 });
	}

private:
	enum { MAX = 12 };
	struct Banda { double b0 = 0, a1 = 0, a2 = 0, y1 = 0, y2 = 0, g = 0, meta = 0, w = 0, r2 = 0; } _b[MAX];
	double _sr = 48000, _x1 = 0, _x2 = 0;
	uint32_t _vistos = ~0u;
	int _n = 0;

	static float x_f (double f) { return 79 + 264 * (float) (std::log (f / 20) / std::log (1000.)); }
	/** Bandas a partes iguales entre las dos frecuencias; los signos se alternan. */
	int bandas (Banda* v, double sr) const
	{
		const int n = (int) val (ORDEN);
		const double lo = val (GRAVE), q = std::max (val (AGUDO) / lo, 1.02), paso = std::pow (q, 1. / n);
		for (int k = 0; k < n; k++) {
			const double w = std::min (2 * PI * lo * std::pow (paso, k) / sr, 3.1), r = std::max (1 - (paso - 1) * w / 2, .05);
			v[k].b0 = (1 - r * r) / 2;
			v[k].a1 = (1 + r * r) * std::cos (w);
			v[k].a2 = r * r;
			v[k].meta = (val (INT_G) + (val (INT_A) - val (INT_G)) * k / (n - 1)) / 50 * (k % 2 ? -1 : 1);
		}
		return n;
	}
	void grafica (Lienzo& l)
	{
		const float x0 = 76, y0 = 8.5f, w = 273.5f, h = 147, ym = 82.7f;
		l.redondo (x0 - 1, y0 - .5f, w + 2, h + 2, 4, Color::hex (0x64748a));
		l.redondo (x0, y0, w, h, 3.5f, Color::hex (0x272e39));
		l.rect (x0 + 2, y0, w - 4, 2.5f, Color (0, 0, 0, .28f));
		auto X = [&] (double f) { return (float) (91.7 + 80.45 * std::log10 (f / 20)); };
		static const std::pair<double, const char*> F[] = { { 20, "20" }, { 50, "50" }, { 100, "100" }, { 200, "200" }, { 500, "500" }, { 1000, "1k" }, { 2000, "2k" }, { 5000, "5k" }, { 10000, "10k" }, { 20000, "20k" } };
		const Color raya = Color::hex (0x424b58);
		for (auto& f : F) l.rect (X (f.first) - .4f, y0 + 4, .8f, h - 8, raya);
		for (int k = -4; k <= 4; k++) if (k) l.rect (x0 + 3, ym + 14.75f * k - .4f, w - 6, .8f, raya);
		// Un lóbulo por banda, a partes iguales del ancho elegido; se apaga suave por fuera
		const int n = (int) val (ORDEN);
		const double e0 = 170.8 + 92.4 * std::log10 (val (GRAVE) / 200), e1 = std::max (170.8 + 92.4 * std::log10 (val (AGUDO) / 200), e0 + 6);
		std::vector<Punto> t = { { x0 + 4, ym } }, linea;
		for (float x = x0 + 4; x <= x0 + w - 4; x += .5f) {
			const double u = (x - e0) / (e1 - e0) * (n - 1);
			const int k = std::clamp ((int) std::lround (u), 0, n - 1);
			const double g = (val (INT_G) + (val (INT_A) - val (INT_G)) * k / (n - 1)) / 100, d = u - k;
			const double y = std::copysign (std::pow (std::fabs (g), .6), g) * (k % 2 ? -1 : 1) * (u < 0 || u > n - 1 ? std::exp (-d * d / .59) : std::cos (PI * d));
			const Punto p = { x, (float) (ym - 60 * y) };
			t.push_back (p); linea.push_back (p);
		}
		t.push_back ({ x0 + w - 4, ym });
		Trazado area;
		for (auto& p : t) area.linea (p.x, p.y);
		l.rellenar (area, Color::hex (0x7fb4d6, .72f));
		l.trazar (linea, .9f, Color::hex (0x9fcbe3, .9f));
		for (auto& f : F) l.texto (f.second, X (f.first), ym + 9.2f, 8.8f, Color::hex (0x8d96a3, .85f), Centro);
		l.texto ("L", 82, 20, 8.8f, Color::hex (0x8d96a3)); l.texto ("R", 82, 152, 8.8f, Color::hex (0x8d96a3));
		l.rect (x0 + 3, ym - .8f, w - 6, 1.7f, Color::hex (0xc0504f));
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<StereoSpread> (); }
