// Exciter: los agudos pasan por una curva que les añade armónicos y se suman al sonido limpio.
// Dos paso alto de primer orden con la curva en medio, a doble velocidad, y un paso bajo repartido a los dos lados.
// Color 1 añade el segundo armónico (v + v²/2) y Color 2 el tercero ((3v − v³)/4); las dos recortan en ±0,5.
#include "nucleo/ecos_vista.hpp"
#include "nucleo/piezas.hpp"
using namespace ol;

namespace {

enum { FREC, COLOR, ARMONICOS, LIMPIO };

// Respuesta medida de todo el recorrido a 48 kHz, sin los paso alto
const double NUCLEO[14] = { .195571, 2.315763, 3.161267, 1.652691, .560088, .150440, .035014, .007397, .001457, .000272, .000048, .000008, .000001, 0 };

/** Paso bajo de segundo orden de antes y de después de la curva. */
struct Bajo {
	double b = 1, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
	void poner (double f, double q, double sr)
	{
		const double k = std::tan (PI * std::min (f, sr * .45) / sr), d = 1 / (1 + k / q + k * k);
		b = k * k * d;
		a1 = 2 * (k * k - 1) * d;
		a2 = (1 - k / q + k * k) * d;
	}
	double operator() (double x)
	{
		const double y = b * (x + 2 * x1 + x2) - a1 * y1 - a2 * y2;
		x2 = x1; x1 = x; y2 = y1; y1 = y;
		return y;
	}
};

class Exciter final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Exciter", "Fx|Distortion", { 0x4f4c4578, 0x63696f70, 0x656e4c6f, 0x67690001 }, 388, 249, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Frequency", "Hz", 20, 20000, 1000, Escala::Log, 0 },
			{ "Color", "", 0, 1, 0, Escala::Pasos, 0, { "Color 1", "Color 2" } },
			{ "Harmonics", "%", 0, 200, 20.5, Escala::Lineal, 1, {}, 2 },
			{ "Dry Signal", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } },
		};
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr;
		_paso = 1 - std::exp (-1 / (.01 * sr));
		// El núcleo, pasado a la velocidad de trabajo
		const double k = 48000 / sr;
		_n = std::min (MAX, (int) std::ceil (13 / k) + 1);
		for (int i = 0; i < _n; i++) {
			const double t = i * k;
			const int j = (int) t;
			const double u = t - j, a = en (j - 1), b = en (j), c = en (j + 1), d = en (j + 2);
			_h[i] = k * (b + .5 * u * (c - a + u * (2 * a - 5 * b + 4 * c - d + u * (3 * (b - c) + d - a))));
		}
		double s = 0;
		for (int i = 0; i < _n; i++) s += _h[i];
		for (int i = 0; i < _n; i++) _h[i] *= 8.08 / s;
		for (auto& c : _c) { c.sube.poner (14168, .476, 2 * sr); c.baja.poner (14168, .476, 2 * sr); }
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& c : _c) {
			c.sube.x1 = c.sube.x2 = c.sube.y1 = c.sube.y2 = c.baja.x1 = c.baja.x2 = c.baja.y1 = c.baja.y2 = 0;
			c.x = c.v = c.l = c.w = c.d = c.r = 0;
			std::fill (c.z, c.z + MAX, 0.);
		}
		_listo = false;
	}
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const double g = val (ARMONICOS) / 101, s = val (LIMPIO) > .5, f = val (FREC);
		const bool tres = val (COLOR) > .5;
		if (!_listo) { _g = g; _s = s; _f = f; _listo = true; }
		for (int i = 0; i < n; i++) {
			_g += _paso * (g - _g);
			_s += _paso * (s - _s);
			if (!(i & 15)) {
				_f += (1 - std::pow (1 - _paso, 16)) * (f - _f);
				const double t = std::tan (PI * std::min (_f, _sr * .45) / _sr);
				_a = (1 - t) / (1 + t);
				_b = 1 / (1 + t);
			}
			for (int k = 0; k < 2; k++) {
				Canal& c = _c[k];
				const double x = in[k][i], recta = tres ? .75 : 1;
				c.v = _a * c.v + _b * (x - c.x) + 1e-25;
				c.x = x;
				// Lo que la curva añade a la recta
				double d = 0;
				for (int m = 0; m < 2; m++) {
					const double u = c.sube (m ? 0 : 2 * c.v), y = c.baja (curva (u, tres) - recta * u);
					if (!m) d = 8 * y;
				}
				const double l = recta * c.v;
				c.w = _a * c.w + _b * (l - c.l);
				c.l = l;
				c.r = _a * c.r + _b * (d - c.d);
				c.d = d;
				for (int q = _n - 1; q > 0; q--) c.z[q] = c.z[q - 1];
				c.z[0] = c.w;
				double y = c.r;
				for (int q = 0; q < _n; q++) y += _h[q] * c.z[q];
				out[k][i] = (float) (y * _g + x * _s);
			}
		}
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 208, 0, 180, 249);
		l.rect (0, 0, 208, 249, Pintura::lineal (0, 0, 0, 249, { { 0, Color::hex (0x1b2430) }, { 1, Color::hex (0x161d29) } }));
		l.rect (11, 48, 187, 177, Color::hex (0x151d28, .5f));
		for (float d = 0; d < 3.01f; d++) l.rect (21.5f + 55 * d, 48, .8f, 177, Color (1, 1, 1, .035f));
		const float X = 22 + 55 * (float) std::log10 (val (FREC) / 20);
		std::vector<Punto> c;
		Trazado bajo;
		bajo.mover (11, 225);
		for (float x = 11; x <= 198; x += 2) {
			const float y = std::min (225.f, 70.2f + 28.8f * (float) std::log10 (1 + std::pow (10., 1.5 * (.222 + (X - x) / 55))));
			c.push_back ({ x, y });
			bajo.linea (x, y);
		}
		bajo.linea (c.back ().x, 225);
		l.rellenar (bajo, Color::hex (0x5d8f90, .08f));
		l.trazar (c, 1.1f, Color::hex (0x76abcc));
		l.linea (X, 42, X, 225, .8f, VERDE.alfa (.5f));
		l.circulo (X, 41.5f, 3, VERDE);
		zonas.push_back ({ Zona::Horizontal, FREC, 11, 30, 187, 195, 0, 165 });
		l.texto ("Frequency:", 14, 20.5f, 11, GRIS);
		l.texto (params ()[FREC].texto (val (FREC)), 77, 20.5f, 11.6f, VERDE);
		l.texto ("0", 22.5f, 244.5f, 8.2f, TENUE, Centro);
		l.texto ("200", 77, 244.5f, 8.2f, TENUE, Centro);
		l.texto ("2 k", 132, 244.5f, 8.2f, TENUE, Centro);
		l.texto ("20 k", 189, 244.5f, 8.2f, TENUE, Centro);

		l.texto ("Dry Signal", 251.5f, 49.5f, 11.2f, GRIS, Centro);
		si_no (*this, l, LIMPIO, 251.5f, 66);
		const std::string t = params ()[ARMONICOS].texto (val (ARMONICOS), false);
		perilla (*this, l, ARMONICOS, { 330, 103.5f, 25, "Harmonics", "0", "200", 14.5f, 1, 0, nullptr, (val (ARMONICOS) > 0 ? "+" + t : t).c_str (), .76f, 4.4f });
		segmentos (*this, l, COLOR, 240, 184, 117, 20, 11.6f, { { "Color 1", 0 }, { "Color 2", 1 } });
	}

private:
	static constexpr int MAX = 64;
	struct Canal {
		Bajo sube, baja;
		double x = 0, v = 0, l = 0, w = 0, d = 0, r = 0, z[MAX] = {};
	} _c[2];
	double _sr = 48000, _paso = 1, _h[MAX] = {}, _a = 0, _b = 1, _g = 0, _s = 1, _f = 1000;
	int _n = 13;
	bool _listo = false;

	static double en (int i) { return i < 0 || i > 13 ? 0 : NUCLEO[i]; }
	static double curva (double u, bool tres)
	{
		if (tres) return std::fabs (u) >= 1 ? std::copysign (.5, u) : .75 * u - .25 * u * u * u;
		return u < -1 ? -.5 : std::min (.5, u + .5 * u * u);
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Exciter> (); }
