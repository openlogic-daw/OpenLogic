// Bitcrusher: ganancia, recorte (plegado, tope o vuelta), promedio y retención de muestras, y redondeo a pocos bits.
#include "nucleo/sucio.hpp"
using namespace ol;

namespace {

enum { MODO, DRIVE, BITS, SALTO, MEZCLA, TOPE };

class Bitcrusher final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Bitcrusher", "Fx|Distortion", { 0x4f4c4453, 0x42697463, 0x72757368, 0x65720001 }, 772, 252, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Mode", "", 0, 2, 1, Escala::Pasos, 0, { "Fold", "Clip", "Wrap" } },
			{ "Drive", "dB", 0, 50, 3, Escala::Lineal, 1 },
			{ "Resolution", "bit", 1, 24, 8, Escala::Pasos, 0 },
			{ "Downsampling", "x", 1, 40, 1, Escala::Pasos, 0 },
			{ "Mix", "%", 0, 100, 100, Escala::Lineal, 2 },
			{ "Clip Level", "dB", -40, 0, 0, Escala::Lineal, 1 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; limpiar (); }
	void limpiar () override { _n = 0; _s[0] = _s[1] = _y[0] = _y[1] = 0; _g = -1; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const double g = db (val (DRIVE)), t = db (val (TOPE)), m = val (MEZCLA) / 100, k = 1 - std::exp (-1 / (.008 * _sr)), q = std::ldexp (1., (int) val (BITS) - 1);
		const int modo = (int) val (MODO), salto = (int) val (SALTO);
		if (_g < 0) { _g = g; _t = t; _m = m; }
		for (int i = 0; i < n; i++) {
			_g += (g - _g) * k; _t += (t - _t) * k; _m += (m - _m) * k;
			const bool toca = ++_n >= salto;
			for (int c = 0; c < 2; c++) {
				_s[c] += recorta (_g * in[c][i], _t, modo);
				if (toca) { _y[c] = redondea (_s[c] / _n, q); _s[c] = 0; }
				out[c][i] = (float) (in[c][i] + (_y[c] - in[c][i]) * _m);
			}
			if (toca) _n = 0;
		}
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 0, 0, 419, 252);
		l.texto ("Mode", 109.5f, 49, 11.9f, GRIS, Centro);
		segmentos (*this, l, MODO, 22, 55, 176, 21, 11.9f, { { "Fold", 0 }, { "Clip", 1 }, { "Wrap", 2 } });
		perilla (*this, l, DRIVE, { 60.5f, 178.5f, 25, "Drive", "0", "50" });
		perilla (*this, l, BITS, { 161, 178.5f, 25, "Resolution", "1", "24" });
		perilla (*this, l, SALTO, { 263, 178.5f, 25, "Downsampling", "1", "40" });
		perilla (*this, l, MEZCLA, { 363, 178.5f, 27, "Mix" });

		pantalla (l, 419, 0, 353, 252);
		const float X0 = 437, X1 = 753, Y0 = 10.5f, Y1 = 215.5f, YM = 113, P0 = 464, P1 = 727;
		for (int i = 0; i < 12; i++) { const float x = X0 + 26.35f * (i + 1); if (x < X1) l.linea (x, Y0, x, Y1, .8f, Color (.6f, .75f, 1, .06f)); }
		for (int i = 1; i < 8; i++) l.linea (X0, Y0 + i * 25.6f, X1, Y0 + i * 25.6f, .8f, Color (.6f, .75f, 1, i == 4 ? .1f : .06f));
		// una vuelta de seno tal como sale
		const double g = db (val (DRIVE)), tope = db (val (TOPE)), q = std::ldexp (1., (int) val (BITS) - 1);
		const int salto = (int) val (SALTO), puntos = 526;
		std::vector<Punto> v;
		double s = 0, y = 0;
		int n = 0;
		for (int i = 0; i <= puntos; i++) {
			s += recorta (g * std::sin (2 * PI * i / puntos), tope, (int) val (MODO));
			if (++n >= salto * 4 || salto == 1) { y = redondea (s / n, q); s = 0; n = 0; }
			v.push_back ({ P0 + (P1 - P0) * i / puntos, YM - 102.5f * (float) y });
		}
		Trazado r;
		r.mover (P0, YM);
		for (auto& a : v) r.linea (a.x, a.y);
		r.linea (P1, YM);
		l.rellenar (r, Color::hex (0x7fb0c8, .13f));
		l.trazar (v, 1.3f, AZUL_CURVA);
		const float yt = 102.5f * (float) tope;
		l.linea (X0, YM - yt, X1, YM - yt, 1, VERDE_CURVA.alfa (.55f));
		l.linea (X0, YM + yt, X1, YM + yt, 1, Color::hex (0x8fa39a, .6f));
		l.circulo (X0, YM - yt, 3, VERDE);
		zonas.push_back ({ Zona::Vertical, TOPE, X0 - 8, YM - yt - 7, X1 - X0 + 8, 14, 0, 160 });
		const std::string c = params ()[TOPE].texto (val (TOPE), false) + " dB";
		const float a = l.ancho ("Clip Level: ", 11.2f), b = l.ancho (c, 11.2f), x = 586 - (a + b) / 2;
		l.texto ("Clip Level: ", x, 244, 11.2f, TENUE);
		l.texto (c, x + a, 244, 11.2f, VERDE);
		zonas.push_back ({ Zona::Vertical, TOPE, x + a - 4, 232, b + 8, 18, 0, 160 });
	}

private:
	double _sr = 48000, _g = -1, _t = 1, _m = 1, _s[2] = {}, _y[2] = {};
	int _n = 0;

	static double redondea (double x, double q) { return x < 0 ? -std::floor (-x * q + .5) / q : std::floor (x * q + .5) / q; }
	static double recorta (double x, double t, int modo)
	{
		const double a = std::fabs (x);
		if (a <= t) return x;
		double y = t;
		if (modo == 0) { y = std::fmod (a, 2 * t); if (y > t) y = 2 * t - y; }
		if (modo == 2) y = std::fmod (a, t);
		return x < 0 ? -y : y;
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Bitcrusher> (); }
