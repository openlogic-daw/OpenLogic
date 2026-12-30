// Enveloper: realza o recorta el ataque y la cola comparando una envolvente rápida con otra lenta.
#include "nucleo/gris.hpp"
using namespace ol;

namespace {

enum { UMBRAL, G_ATAQUE, T_ATAQUE, G_COLA, T_COLA, ANTES, SALIDA };

class Enveloper final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Enveloper", "Fx|Dynamics", { 0x4f4c4551, 0x456e7665, 0x6c6f7065, 0x72000001 }, 425, 224, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Threshold", "dB", -100, 0, -100, Escala::Lineal, 0 },
			{ "Attack Gain", "%", -100, 100, 0, Escala::Lineal, 0 },
			{ "Attack Time", "ms", 0, 200, 20, Escala::Lineal, 1, {}, 2.42 },
			{ "Release Gain", "%", -100, 100, 0, Escala::Lineal, 0 },
			{ "Release Time", "ms", 2, 2000, 200, Escala::Log, 1 },
			{ "Lookahead", "ms", 0, 100, 1, Escala::Lineal, 0 },
			{ "Out Level", "dB", -20, 20, 0, Escala::Lineal, 0 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; _n = (int) (sr * .1) + 2; _cola.assign (2 * _n, 0); limpiar (); }
	void limpiar () override { std::fill (_cola.begin (), _cola.end (), 0.f); _r = _a = _l = 0; _w = 0; _f = _h = 0; }
	int latencia () const override { return (int) std::lround (val (ANTES) * .001 * _sr); }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const double kr = std::exp (-1 / (.04 * _sr)), ka = std::exp (-std::log (10.) / (std::max (.1, val (T_ATAQUE)) * .001 * _sr)), kc = std::exp (-std::log (10.) / (val (T_COLA) * .001 * _sr));
		const double pa = val (G_ATAQUE) * .00999, pc = val (G_COLA) * .00999, u = db (val (UMBRAL)), S = db (val (SALIDA));
		const int L = std::min (_n - 1, latencia ());
		const double llega = L ? std::exp (-1 / (.25 * L)) : 0, va = L ? std::exp (-1 / (.35 * L)) : 0;
		// q = lenta / rápida; con p < 0 sale justo el inverso
		auto cambio = [] (double q, double p) { const double m = 1 - std::fabs (p) + std::fabs (p) * q; return p >= 0 ? m : 1 / m; };
		for (int i = 0; i < n; i++) {
			const double x = std::max (std::fabs (in[0][i]), std::fabs (in[1][i]));
			_r = std::max (x, x + (_r - x) * kr);
			double g = 1;
			if (_r > u) {
				_a = std::min (_r, _r + (_a - _r) * ka); // sube despacio y baja de golpe
				_l = std::max (_r, _r + (_l - _r) * kc); // al revés
				g = cambio (_a / _r, -pa) * cambio (_l / _r, pc);
			} else _a = _l = _r;
			if (L > 0) { // la ganancia, en dB, se suaviza con dos polos en la anticipación
				const double d = std::log (g);
				_h = d + (_h - d) * (d > _h ? llega : va);
				_f = _h + (_f - _h) * (_h > _f ? llega : va);
				g = std::exp (_f);
			}
			for (int c = 0; c < 2; c++) {
				_cola[2 * (_w % _n) + c] = in[c][i];
				out[c][i] = (float) (_cola[2 * ((_w + _n - L) % _n) + c] * g * S);
			}
			_w++;
		}
	}
	void pintar (Lienzo& l) override
	{
		l.rect (0, 0, 425, 224, Color::hex (0x1b1c1f));
		chapa (l, 7, 5, 411, 213);
		raya_v (l, 69, 6, 168); raya_v (l, 134, 6, 217); raya_v (l, 213, 6, 21); raya_v (l, 213, 105, 217); raya_v (l, 292, 6, 217); raya_v (l, 355, 6, 168);
		raya_h (l, 168, 8, 134); raya_h (l, 168, 292, 417);
		rotulo (l, "Threshold", 38, 23); rotulo (l, "Gain", 99.5f, 23); rotulo (l, "Gain", 322.5f, 23); rotulo (l, "Out Level", 386, 23);
		rotulo (l, "Attack", 140, 17, Izq); rotulo (l, "Release", 284.5f, 17, Der);
		fader (*this, l, UMBRAL, 38, 38, 137); fader (*this, l, G_ATAQUE, 100, 38, 137);
		fader (*this, l, G_COLA, 323, 38, 137); fader (*this, l, SALIDA, 387, 38, 137, true);
		caja (*this, l, UMBRAL, 13, 149.5f, 50, 12.5f); caja (*this, l, G_ATAQUE, 75, 149.5f, 50, 12.5f);
		caja (*this, l, G_COLA, 298, 149.5f, 50, 12.5f); caja (*this, l, SALIDA, 362, 149.5f, 50, 12.5f);
		rotulo (l, "Lookahead", 14, 185, Izq);
		caja (*this, l, ANTES, 73, 175.5f, 54, 12.5f);
		fader_h (*this, l, ANTES, 22, 119, 201);
		rotulo (l, "Time", 175, 122); rotulo (l, "Time", 251, 122);
		perilla_aro (*this, l, T_ATAQUE, 175, 157, 25); perilla_aro (*this, l, T_COLA, 251.5f, 157, 25);
		caja (*this, l, T_ATAQUE, 148, 191.5f, 54, 12.5f); caja (*this, l, T_COLA, 224, 191.5f, 54, 12.5f);
		pantalla (l);
	}

private:
	double _sr = 48000, _r = 0, _a = 0, _l = 0;
	int _n = 1;
	unsigned _w = 0;
	double _f = 0, _h = 0;
	std::vector<float> _cola;

	void pantalla (Lienzo& l)
	{
		l.redondo (139, 21, 147, 84.5f, 3, Color::hex (0x1f2430));
		l.redondo (141, 22.5f, 143, 81.5f, 2, Color::hex (0x282d38));
		// envolvente: subida, meseta y cola, con lo que añaden las dos ganancias
		const float base = 77, alto = 53, pa = (float) val (G_ATAQUE) * .01f, pc = (float) val (G_COLA) * .01f;
		const float ta = 8 + 50 * (float) params ()[T_ATAQUE].a_normal (val (T_ATAQUE)), tc = 28;
		std::vector<Punto> c = { { 142, base }, { 153, base } };
		for (int i = 0; i <= 20; i++) c.push_back ({ 153 + ta * i / 20, std::max (27.f, alto - pa * 24 * (float) std::exp (-i * .2)) });
		c.push_back ({ 233, alto });
		for (int i = 1; i <= 20; i++) { const float t = i / 20.f; c.push_back ({ 233 + tc * t, std::clamp (alto + (base - alto) * t - pc * 24 * std::sin (PI_F * t), 27.f, base) }); }
		c.push_back ({ 283, base });
		std::vector<Punto> f = c;
		f.push_back ({ 283, 104 }); f.push_back ({ 142, 104 });
		{ Trazado t; t.mover (f[0].x, f[0].y); for (auto& q : f) t.linea (q.x, q.y); l.rellenar (t, Color::hex (0x4d6172)); }
		l.trazar (c, 1.4f, Color::hex (0x94cbef));
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Enveloper> (); }
