// Cadena de pasatodos con dos osciladores: Phaser y Microphaser.
#pragma once
#include "modulacion.hpp"

namespace ol {

/** Triángulo que recorre una tabla de 256 pasos en simple precisión, con el redondeo del original. */
struct Sierra256 {
	float x = 127.5f, dx = 0;
	bool sube = true;
	void limpiar () { x = 127.5f; sube = true; _ciclo = NAN; }
	void libre (double hz, double sr) { dx = (float) (2 * 255 * hz / sr); }
	void atado (double negras, const Efecto& e, double sr)
	{
		dx = (float) (2 * 255 * e.tempo.load () / 60 / sr / negras);
		if (!e.suena.load ()) { _ciclo = NAN; return; }
		const double p = e.posicion.load () / negras, c = std::floor (p), u = std::fmod (127.5 + 510 * (p - c), 510.), d = std::fabs (u - vuelta ());
		if (c != _ciclo || std::min (d, 510 - d) > 5) { sube = u < 255; x = (float) (sube ? u : 510 - u); }
		_ciclo = c;
	}
	/** De 0 a 510: sube hasta 255 y vuelve. */
	double vuelta () const { return sube ? x : 510 - (double) x; }
	void avanza ()
	{
		x += sube ? dx : -dx;
		if (x > 255) { x = 510 - x; sube = false; }
		else if (x < 0) { x = -x; sube = true; }
	}
	/** Altura con adelanto en grados. */
	double lee (double grados) const
	{
		if (grados == 0) return x;
		double u = vuelta () + grados * (510 / 360.);
		u -= 510 * std::floor (u / 510);
		return u <= 255 ? u : 510 - u;
	}
private:
	double _ciclo = NAN;
};

class Fases {
public:
	enum { MAX = 12 };
	struct Mandos { double suelo, techo, vuelta, mezcla, entre, grados, agudos, graves; int etapas; bool exponencial, tibio, filtro; };
	Sierra256 a, b;
	void preparar (double sr) { _sr = sr; limpiar (); }
	void limpiar () { memset (_s, 0, sizeof _s); memset (_f, 0, sizeof _f); _y[0] = _y[1] = 0; a.limpiar (); b.limpiar (); _listo = false; }
	void procesar (const float* const* in, float* const* out, int n, const Mandos& m)
	{
		const double meta[5] = { m.suelo, m.techo, m.vuelta * .99, m.mezcla, m.entre };
		if (!_listo) { for (int k = 0; k < 5; k++) _m[k] = meta[k]; _listo = true; }
		const double paso = 1 - std::exp (-1 / (.01 * _sr));
		auto g = [&] (double f) { const double t = std::tan (PI * std::min (f, .49 * _sr) / _sr); return t / (1 + t); };
		const double ga = g (m.agudos), gg = g (m.graves), w = PI / _sr;
		for (int i = 0; i < n; i++) {
			for (int k = 0; k < 5; k++) _m[k] += paso * (meta[k] - _m[k]);
			for (int c = 0; c < 2; c++) {
				const double p = std::min ((1 - _m[4]) * a.lee (c ? m.grados : 0) + _m[4] * b.lee (c ? m.grados : 0), 254.) / 255; // la última casilla de la tabla no se alcanza
				const double f = m.exponencial ? _m[0] * std::pow (_m[1] / _m[0], p) : _m[0] + (_m[1] - _m[0]) * p * p;
				const double q = 1 / (1 + std::tan (std::min (f, .49 * _sr) * w));
				double v = _y[c];
				if (m.filtro) { // en la vuelta: paso bajo y paso alto de un polo
					_f[c][0] += ga * (v - _f[c][0]);
					const double h = _f[c][0] - _f[c][1];
					_f[c][1] += gg * h;
					v = h;
				}
				double x = in[c][i] + v * _m[2] * (m.tibio ? .75 : 1);
				double* s = _s[c];
				for (int k = 0; k < m.etapas; k++) { const double y = s[k] - q * x; s[k] = x + q * y; x = y; }
				if (std::fabs (x) < 1e-20) x = 0;
				if (m.tibio) { const double z = std::clamp (x, -1., 1.); x = z * (1.5 - .5 * z * z); }
				_y[c] = x;
				out[c][i] = (float) ((1 - std::fabs (_m[3])) * in[c][i] + _m[3] * x);
			}
			a.avanza (); b.avanza ();
		}
	}
private:
	double _sr = 48000, _s[2][MAX] = {}, _f[2][2] = {}, _y[2] = { 0, 0 }, _m[5] = {};
	bool _listo = false;
};

} // namespace ol
