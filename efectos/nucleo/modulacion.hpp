// Líneas de retardo que se mueven: Chorus, Flanger, Spreader y familia.
#pragma once
#include "dsp.hpp"
#include "efecto.hpp"
#include "retardo.hpp"

namespace ol {

/** Línea corta que se lee entre muestras, a la manera de estos efectos. */
class LineaSuave {
public:
	void preparar (double max) { _l.preparar ((size_t) max + 8); limpiar (); }
	void limpiar () { _l.limpiar (); _a = _b = 0; }
	void mete (double x) { _l.mete ((float) x); }
	/** Mete la muestra ya suavizada con sus vecinas; sale una más tarde. */
	void mete_suave (double x) { _l.mete ((float) (.125 * (x + _b) + .75 * _a)); _b = _a; _a = x; }
	/** Curva cúbica por cuatro puntos. La muestra de hace d; d cuenta desde la última metida. */
	double cubica (double d) const
	{
		d = std::clamp (d, 1., _l.maximo () - 3);
		const size_t k = (size_t) d;
		const double f = d - k, p = f + 1, m = f - 1, n = f - 2;
		return -f * m * n / 6 * _l.lee (k - 1) + p * m * n / 2 * _l.lee (k) - p * f * n / 2 * _l.lee (k + 1) + p * f * m / 6 * _l.lee (k + 2);
	}
	/** Recta entre dos puntos, más suavizada cuanto más cerca de uno de ellos: así no cambia el brillo. */
	double pareja (double d) const
	{
		d = std::clamp (d, 1., _l.maximo () - 3);
		const size_t k = (size_t) d;
		const double f = d - k, t = .5 - std::min (f, 1 - f), b = .5 * t * t, c = 1 - 2 * b, g = 1 - f;
		return b * g * _l.lee (k - 1) + (c * g + b * f) * _l.lee (k) + (c * f + b * g) * _l.lee (k + 1) + b * f * _l.lee (k + 2);
	}
private:
	Linea _l;
	double _a = 0, _b = 0;
};

/** Notas que admite el mando de velocidad sincronizado, en compases. */
struct Notas {
	enum { N = 35 };
	static const std::vector<const char*>& nombres ()
	{
		static const std::vector<const char*> v = { "32 Bars", "28 Bars", "24 Bars", "20 Bars", "16 Bars", "12 Bars", "10 Bars", "8 Bars", "6 Bars", "5 Bars", "4 Bars", "3 Bars", "2 Bars", "1 Bar", "1/1d", "1/1", "1/1t", "1/2d", "1/2", "1/2t", "1/4d", "1/4", "1/4t", "1/8d", "1/8", "1/8t", "1/16d", "1/16", "1/16t", "1/32d", "1/32", "1/32t", "1/64d", "1/64", "1/64t" };
		return v;
	}
	/** Giro del mando, por octavas. */
	static double giro (int i) { return std::log2 (negras (0) / negras (i)) / std::log2 (negras (0) / negras (N - 1)); }
	/** Negras que dura una vuelta. */
	static double negras (int i)
	{
		static const double compases[] = { 32, 28, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1 }, tipo[] = { 1.5, 1, 2 / 3. };
		return i < 14 ? 4 * compases[i] : 4 * std::pow (.5, (i - 14) / 3) * tipo[(i - 14) % 3];
	}
};

/** Fase de un oscilador lento: libre en Hz, o atada a la canción en negras.
    Va de -1 a 1 en simple precisión, como en el original: su redondeo se nota en el periodo. */
struct Vaiven {
	float x = 0, dx = 0;
	bool media = false; // empieza por el otro extremo
	bool corto = false; // va de 0 a 1: el del Tremolo
	void limpiar () { x = media ? -1 : 0; _ciclo = NAN; }
	void libre (double hz, double sr) { dx = (float) ((corto ? 1 : 2) * hz / sr); }
	void atado (double negras, const Efecto& e, double sr)
	{
		dx = (float) ((corto ? 1 : 2) * e.tempo.load () / 60 / sr / negras);
		if (!e.suena.load ()) { _ciclo = NAN; return; }
		// Se ajusta a la canción al empezar cada vuelta, o si la canción salta
		const double p = e.posicion.load () / negras, c = std::floor (p), q = p + (media ? .5 : 0), f = q - std::floor (q);
		const double y = corto ? f : f < .5 ? 2 * f : 2 * f - 2, d = std::fabs (y - x), r = corto ? 1 : 2;
		if (c != _ciclo || std::min (d, r - d) > .02) x = (float) y;
		_ciclo = c;
	}
	/** Vuelta de 0 a 1, y avanza. */
	double tic ()
	{
		const double p = vuelta ();
		x += dx;
		while (x >= 1) x -= corto ? 1 : 2;
		return p;
	}
	double vuelta () const { return corto ? x : x < 0 ? .5 * x + 1 : .5 * x; }
	bool quieto () const { return dx <= 0; }
private:
	double _ciclo = NAN;
};

/** 0 en los extremos de la vuelta y 1 en medio. */
inline double triangulo_01 (double p) { p -= std::floor (p); return p < .5 ? 2 * p : 2 - 2 * p; }

/** Retardo que sube y baja en triángulo de puntas redondeadas, contrario en cada canal: Chorus y Flanger. */
class Coro {
public:
	struct Mandos { double base, intensidad, realimentacion = 0, mezcla = .5; bool cruce = false; };
	Vaiven v;
	void preparar (double sr) { _sr = sr; for (auto& l : _l) l.preparar (.04 * sr); limpiar (); }
	void limpiar () { for (auto& l : _l) l.limpiar (); v.limpiar (); _listo = false; }
	void procesar (const float* const* in, float* const* out, int n, const Mandos& m)
	{
		const double u = _sr / 48000, meta[4] = { m.intensidad, m.realimentacion, m.cruce ? .5 : m.mezcla, m.cruce ? .5 : 0. };
		if (!_listo) { for (int i = 0; i < 4; i++) _m[i] = meta[i]; const double t = !v.quieto () ? triangulo_01 (v.vuelta ()) : 0; _y[0] = t; _y[1] = 1 - _y[0]; if (v.quieto ()) _y[1] = _y[0] = 0; _listo = true; }
		const double paso = 1 - std::exp (-1 / (.01 * _sr)), kt = .001 / u;
		for (int i = 0; i < n; i++) {
			for (int k = 0; k < 4; k++) _m[k] += paso * (meta[k] - _m[k]);
			const double t = triangulo_01 (v.tic ());
			double w[2];
			for (int c = 0; c < 2; c++) {
				w[c] = _l[c].cubica ((m.base + 1088.435 * _m[0] * _y[c]) * u - 2);
				const double z = in[c][i] + _m[1] * w[c];
				_l[c].mete_suave (std::fabs (z) < 1e-20 ? 0 : z);
			}
			_y[0] += kt * ((!v.quieto () ? t : 0) - _y[0]);
			_y[1] += kt * ((!v.quieto () ? 1 - t : 0) - _y[1]);
			for (int c = 0; c < 2; c++) out[c][i] = (float) ((1 - _m[2]) * in[c][i] + _m[2] * (w[c] - _m[3] * w[1 - c]));
		}
	}
private:
	LineaSuave _l[2];
	double _sr = 48000, _y[2] = { 0, 0 }, _m[4] = { 0, 0, 0, 0 };
	bool _listo = false;
};

} // namespace ol
