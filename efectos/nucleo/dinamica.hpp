// Detector, curva y suavizado comunes al compresor y al expansor.
#pragma once
#include "dsp.hpp"
#include "efecto.hpp"
#include "tablas_dinamica.hpp"

namespace ol {

/** Nivel: pico o media cuadrática, los dos con la misma caída fija. */
struct Nivel {
	static constexpr double T = .0715; // s
	double pico = 0, medio = 0, k = 0;
	void preparar (double sr) { k = std::exp (-1 / (T * sr)); limpiar (); }
	void limpiar () { pico = medio = 0; }
	double tic (double x, bool rms)
	{
		x = std::fabs (x);
		pico = std::max (x, pico * k);
		medio = x * x + (medio - x * x) * k;
		return rms ? std::sqrt (medio) : pico;
	}
};

/** Coeficiente de un tiempo dado a -20 dB. */
inline double paso (double ms, double sr) { return ms > 0 ? std::exp (-std::log (10.) / (ms * .001 * sr)) : 0; }

/** Ganancia lineal suavizada: baja con uno, sube con el otro. */
struct Suave {
	double g = 1;
	double tic (double r, double cae, double sube)
	{
		g = r + (g - r) * (r < g ? cae : sube);
		return g;
	}
};

/** Curva con rodilla medida. o = nivel - umbral; s = pendiente ideal (0..1). */
inline double rodilla (const float (&T)[5][5][30], const double (&S)[5], double o, double s, double k)
{
	static const double K[5] = { .15, .3, .5, .7, 1 };
	const double dura = std::max (0., o);
	if (k <= 0) return s * dura;
	if (o < -23) return 0;
	const int i = std::clamp ((int) ((o + 23) / 2), 0, 28);
	const double f = (o + 23) / 2 - i; // pasa de 1 al extrapolar por arriba
	const bool sube = S[4] > S[0];
	int r = 0, j = 0;
	while (r < 3 && (sube ? s > S[r + 1] : s < S[r + 1])) r++;
	const double q = std::clamp ((s - S[r]) / (S[r + 1] - S[r]), 0., 1.);
	auto v = [&] (int n) {
		const double a = T[n][r][i] + (T[n][r][i + 1] - T[n][r][i]) * f, b = T[n][r + 1][i] + (T[n][r + 1][i + 1] - T[n][r + 1][i]) * f;
		return std::max (0., a + (b - a) * q);
	};
	if (k <= K[0]) return s * (dura + (v (0) - dura) * k / K[0]);
	while (j < 3 && k > K[j + 1]) j++;
	return s * (v (j) + (v (j + 1) - v (j)) * (k - K[j]) / (K[j + 1] - K[j]));
}

inline double rodilla_comp (double o, double ratio, double k)
{
	static const double S[5] = { 1 - 1 / 1.5, .5, 1 - 1 / 2.9, .9, 1 - 1 / 30. };
	return rodilla (RODILLA_COMP, S, o, 1 - 1 / std::max (1., ratio), k);
}
inline double rodilla_exp (double o, double ratio, double k)
{
	static const double S[5] = { .5, .4, .3, .2, .1 };
	return rodilla (RODILLA_EXP, S, o, std::max (0., 1 - ratio), k);
}

/** Distorsión de salida: 0 nada, 1 suave, 2 dura, 3 recorte. */
inline double recorte (double x, int tipo)
{
	if (!tipo) return x;
	x = std::clamp (x, -1., 1.);
	if (tipo == 1) return 1.5 * x - .5 * x * x * x;
	if (tipo == 2) { const double c = x * x * x; return (7 * x - c * c * x) / 6; }
	return x;
}

} // namespace ol
