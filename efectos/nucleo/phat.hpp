// Módulos de Phat FX y Step FX: filtros, distorsiones, banda, graves, compresor, modulación y limitador.
// Los mandos van de 0 a 1, como los mueven la envolvente, los LFO y el panel.
#pragma once
#include "compresor.hpp"
#include "tablas_phat.hpp"
#include <algorithm>
#include <cmath>
#include <initializer_list>
#include <utility>
#include <vector>

namespace ol {
namespace phat {

constexpr double PI2 = 6.283185307179586;
using Nudos = std::initializer_list<std::pair<double, double>>;
inline double entre (double x, Nudos p)
{
	auto a = p.begin ();
	for (auto b = a + 1; b != p.end (); a = b++) if (x <= b->first) return a->second + (b->second - a->second) * std::max (0., x - a->first) / (b->first - a->first);
	return a->second;
}
/** Igual, pero a pasos proporcionales. */
inline double entre_log (double x, Nudos p)
{
	auto a = p.begin ();
	for (auto b = a + 1; b != p.end (); a = b++) if (x <= b->first) return a->second * std::pow (b->second / a->second, std::max (0., x - a->first) / (b->first - a->first));
	return a->second;
}
inline double hercios (double c) { return 20 * std::pow (1000., c); }
inline double tope (double x, double a, double b) { return x < a ? a : x > b ? b : x; }
inline double satura (double x, double a) { return std::tanh (a * x) / a; }
inline double curva (const float* t, double v)
{
	const double u = tope ((v + 8) * 10, 0, 139.999);
	const int i = (int) u;
	const double f = u - i, b = t[i], c = t[i + 1];
	if (i < 1 || i > 138) return b + f * (c - b);
	const double a = t[i - 1], d = t[i + 2];
	return b + .5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - d + f * (3 * (b - c) + d - a)));
}

/** Quita la continua que dejan los filtros que saturan. */
struct Sin_continua {
	double z = 0;
	double tic (double x, double c) { const double lo = z + c * (x - z); z = 2 * lo - z; return x - lo; }
};

/** Dos polos lineales. */
struct Par {
	double a = 0, b = 0;
	struct Sale { double lo, ba, hi; };
	Sale tic (double x, double g, double k)
	{
		const double h = (x - (g + k) * a - b) / (1 + g * (g + k)), v = g * h + a, l = g * v + b;
		a = g * h + v; b = g * v + l;
		return { l, v, h };
	}
};

// Tipos de filtro, con los números de Logic
enum Tipo { LP12_SMOOTH = 0, LP12_EDGY, LP12_RICH, LP12_SHARP, LP12_CLEAN, LP12_GRITTY = 6, LP24_EDGY, LP24_RICH,
	BP6_SMOOTH = 10, BP6_EDGY, BP6_RICH, BP6_SHARP, BP6_CLEAN, BP6_GRITTY, BP12_EDGY, BP12_RICH,
	HP12_SMOOTH, HP12_EDGY, HP12_RICH, HP6_SHARP, HP12_CLEAN, HP12_GRITTY = 24, HP24_EDGY, HP24_RICH,
	F_BITS = 28, PEINE_PM, PEINE_NEG, PEINE_POS, F_GRIT = 35, NOTCH, PEAKING, RING, F_DIRT, F_MUESTRAS };
enum Familia { SMOOTH, EDGY, RICH, SHARP, CLEAN, GRITTY, OTRO };
enum Toma { LP12, LP24, BP6, BP12, HP12, HP24 };

/** Las seis familias resonantes. Un objeto por canal; los números se calculan aparte para los dos. */
struct Resonante {
	struct Tono { Familia f = SMOOTH; Toma t = LP12; double g = .1, k = 1, en = 1, sal = 1, r = 0, al = .3, c = .36, kp = 3, ae = 1.4, cc = 0, ch = 0; };
	double a = 0, b = 0, z = 0, s[4] = {}, y = 0, yh = 0;
	Sin_continua dc;
	void limpiar () { *this = Resonante (); }

	static Tono tono (Familia f, Toma t, double cut, double r, double d, double sr)
	{
		Tono o;
		if ((f == SHARP || f == EDGY || f == RICH) && r > .75) r = std::min (1., .75 + (r - .75) / .6); // el tope llega en .9
		o.f = f; o.t = t; o.r = r;
		o.g = std::tan (PI2 / 2 * std::min (hercios (cut) * (f == SHARP ? 1.007 : 1), .46 * sr) / sr);
		auto dc = [&] (double hz) { const double c = PI2 / 2 * hz / sr; return c / (1 + c); };
		switch (f) {
		case SMOOTH:
			o.k = 2 * (1 - r) * (1 - r) + .002; o.en = .8988 * std::pow (8., d);
			o.sal = entre_log (d, { { 0, 1.0122 }, { .25, .7134 }, { .5, .537 }, { 1, .3677 } });
			break;
		case GRITTY:
			o.k = 2 * (1 - r) * (1 - r) + .002; o.en = std::pow (8., d);
			o.sal = entre_log (d, { { 0, 1 }, { .25, .73 }, { .5, .5691 }, { 1, .4167 } });
			break;
		case CLEAN: o.k = 1 / (1 + 6 * r); break;
		case SHARP:
			o.k = entre (r, { { 0, 1.87 }, { .25, 1.375 }, { .5, .8926 }, { .75, .333 }, { 1, .008 } });
			o.en = std::pow (8., d); o.sal = 1.093 * entre_log (d, { { 0, 1 }, { .25, .67 }, { .5, .488 }, { 1, .3586 } }); o.cc = dc (5);
			break;
		case EDGY:
			o.en = std::pow (16., d); o.cc = dc (2.4); o.ch = dc (2.4);
			o.al = entre_log (r, { { 0, 1.0 }, { .25, .4535 }, { .5, .2759 }, { .75, .1806 }, { 1, .15 } });
			o.c = entre (r, { { 0, .57 }, { .25, .2702 }, { .5, .3623 }, { .75, .4137 }, { 1, .45 } });
			o.kp = entre (r, { { 0, 0 }, { .25, 2.025 }, { .5, 3.064 }, { .75, 4.056 }, { 1, 4.59 } });
			o.ae = .379 + 2.075 * r;
			o.sal = entre_log (r, { { 0, .932 }, { .25, 1.267 }, { .5, 1.634 }, { .75, 2.103 }, { 1, 2.4 } }) * entre_log (d, { { 0, 1 }, { .25, .724 }, { .5, .586 }, { 1, .485 } });
			break;
		default:
			o.en = std::pow (16., d); o.cc = dc (t == LP12 || t == LP24 ? .6 : 2.4); o.ch = dc (18.6);
			o.k = entre (r, { { 0, 0 }, { .25, 1.108 }, { .5, 2.23 }, { .75, 3.34 }, { 1, 4.0 } });
			o.sal = entre_log (r, { { 0, 1 }, { .25, 1.278 }, { .5, 1.5525 }, { .75, 1.835 }, { 1, 2.05 } }) * entre_log (d, { { 0, 1 }, { .25, .6745 }, { .5, .505 }, { 1, .376 } });
		}
		return o;
	}

	double tic (double x, const Tono& t)
	{
		switch (t.f) {
		case CLEAN: {
			const double h = (x - (t.g + t.k) * a - b) / (1 + t.g * (t.g + t.k)), v = t.g * h + a, l = t.g * v + b;
			a = t.g * h + v; b = t.g * v + l;
			return t.t == LP12 ? l : t.t == BP6 ? v : h;
		}
		case EDGY: case RICH: return escalera (x * t.en, t);
		default: return lazo (x * t.en, t);
		}
	}

private:
	/** Dos integradores que saturan, resueltos sin retraso en el lazo. */
	double lazo (double in, const Tono& t)
	{
		double l = 0, M = 0, L = 0, h = 0, dv = 0;
		const double g = t.g;
		auto hueco = [&] (double v) {
			if (t.f == SMOOTH) {
				M = satura (v, .186); l = b + g * satura (M, .2007); L = satura (l, .074);
				const double q = 1.666 * M * M * M * M;
				h = in - t.k * M - M * q / (1 + q) - L; dv = g * satura (h, .2007);
			} else if (t.f == GRITTY) {
				M = curva (FANGO_T, v); l = b + g * curva (FANGO_F, v); L = curva (FANGO_T, l);
				h = in - t.k * M - curva (FANGO_R, v) - L; dv = g * satura (h, .762);
			} else {
				M = satura (v, .2442); l = b + g * satura (M, .3123); L = satura (l, .0322);
				const double w = std::fabs (M - .111), q = .06587 * w * w * std::pow (w + 1e-12, .343);
				h = in + .0056 - t.k * M - M * q / (1 + q) - L; dv = g * satura (h, .3123);
			}
			return v - a - dv;
		};
		double v = z;
		for (int i = 0; i < 12; i++) {
			const double F = hueco (v), D = (hueco (v + 1e-4) - F) / 1e-4, p = tope (F / D, -.5, .5);
			v -= p;
			if (std::fabs (p) < 1e-6) break;
		}
		hueco (v);
		a = v + dv; b = 2 * l - b;
		if (t.f == GRITTY) { // los estados no pasan de ahí por abajo
			if (v < -4.53) v = a = -4.53;
			if (l < -8.12) l = b = -8.12;
		}
		z = v;
		if (!std::isfinite (a + b + z)) { limpiar (); return 0; }
		double q = t.t == LP12 ? L : t.t == BP6 ? M : t.f == SHARP ? h + M : h;
		if (t.f == SHARP) q = dc.tic (q, t.cc);
		return t.sal * q;
	}

	/** Cuatro polos con todas las tomas. */
	double escalera (double in, const Tono& t)
	{
		const double g = t.g, c = t.ch, G = g / (1 + g);
		double d[4], u = 0;
		if (t.f == EDGY) in = satura (in, .558);
		const double cola = t.al * in, fc = (1 - t.al) / t.c;
		auto vuelta = [&] (double w) {
			const double q = w - (yh + c * (w - yh));
			if (t.f == RICH) {
				double v = u = std::tanh (in + .015 - t.k * q);
				for (int i = 0; i < 4; i++) {
					double D = s[i];
					for (int j = 0; j < 2; j++) { const double e = std::tanh (D); D -= (D - s[i] - g * (v - e)) / (1 + g * (1 - e * e)); }
					d[i] = D; v = std::tanh (D);
				}
			} else {
				double v = u = cola + t.c * std::tanh (fc * (in - t.kp * q));
				for (int i = 0; i < 4; i++) {
					double D = s[i] + G * (v - s[i]);
					for (int j = 0; j < 2; j++) { const double e = std::tanh (t.ae * (v - D)); D -= (D - s[i] - g * e / t.ae) / (1 + g * (1 - e * e)); }
					d[i] = v = D;
				}
			}
			return d[3];
		};
		double w = y, w1 = vuelta (w);
		for (int j = 0; j < 4 && std::fabs (w1 - w) > 1e-6; j++) { w = .5 * (w + w1); w1 = vuelta (w); }
		y = w1;
		yh += 2 * c * (y - yh);
		for (int i = 0; i < 4; i++) s[i] = 2 * d[i] - s[i];
		if (!std::isfinite (s[0] + s[3] + y)) { limpiar (); return 0; }
		double q = 0;
		switch (t.t) {
		case LP12: q = d[1]; break;
		case LP24: q = d[3]; break;
		case BP6: q = 1.5 * (d[0] - d[1]); break;
		case BP12: q = 3 * (d[1] - 2 * d[2] + d[3]); break;
		case HP12: q = u - 2 * d[0] + d[1]; break;
		case HP24: q = u - 4 * d[0] + 6 * d[1] - 4 * d[2] + d[3]; break;
		}
		if (t.f == RICH && (t.t == LP12 || t.t == LP24)) q -= .0149989; // el sesgo, en reposo
		return t.sal * dc.tic (q, t.cc);
	}
};

// Distorsiones, con los números de Logic
enum Dist { D_BITS, D_DIODO, D_DRIVE, D_GRIT, D_SCREAM, D_SQUARED, D_DIRT, D_TUBO, D_SUAVE, D_MUESTRAS, D_EXCITER };

inline double cubica (double u) { const double v = tope (u / 1.5, -1, 1); return 1.5 * (v - v * v * v / 3); }
/** Válvula: por arriba se cierra pronto; por abajo hace un codo y sigue subiendo. */
inline double tubo (double u)
{
	if (u >= 0) return u > 1 ? 1 : 2 * u - u * u;
	static const float X[17] = { 0, .05f, .1f, .2f, .3f, .4f, .5f, .6f, .7f, .8f, 1, 1.2f, 1.5f, 2, 3, 4, 5.3f };
	static const float Y[17] = { 0, .1025f, .21f, .44f, .686f, .88f, 1.0153f, 1.11f, 1.1765f, 1.2241f, 1.2853f, 1.3242f, 1.3677f, 1.432f, 1.559f, 1.686f, 1.85f };
	u = -u;
	int i = 0;
	while (i < 15 && u > X[i + 1]) i++;
	return -std::min (1.85, Y[i] + (Y[i + 1] - Y[i]) * (u - X[i]) / (X[i + 1] - X[i]));
}

/** Retención a otra frecuencia, contada a medias muestras. */
struct Retencion {
	double fase = 1, v = 0, x1 = 0;
	double tic (double x, double f, double sr)
	{
		double y = 0;
		for (int k = 0; k < 2; k++) {
			fase += f / (2 * sr);
			if (fase >= 1) { fase -= std::floor (fase); v = k ? x : .5 * (x + x1); }
			y += .5 * v;
		}
		x1 = x;
		return y;
	}
};

struct Distorsion {
	struct Tono { int t = 0; double g = 1, s = 1, w = 1, f = 0, k = 1, a = 0; };
	Retencion r;
	Par p;
	void limpiar () { r = Retencion (); p = Par (); }

	static double fuerza (int t, double a)
	{
		switch (t) {
		case D_DIODO: return entre_log (a, { { 0, 2.7 }, { .1, 4.473 }, { .2, 7.542 }, { .35, 15.29 }, { .5, 28.757 }, { .75, 72.51 }, { 1, 161.62 } });
		case D_DRIVE: return entre_log (a, { { 0, 3 }, { .1, 3.992 }, { .2, 5.186 }, { .35, 7.383 }, { .5, 10.122 }, { .75, 16.073 }, { 1, 24.01 } });
		case D_SCREAM: return entre_log (a, { { 0, 3.14 }, { .1, 4.18 }, { .2, 5.426 }, { .35, 7.733 }, { .5, 10.6 }, { .75, 16.832 }, { 1, 25.133 } });
		case D_TUBO: return entre_log (a, { { 0, 3.125 }, { .1, 4.157 }, { .2, 5.401 }, { .35, 7.69 }, { .5, 10.551 }, { .75, 16.739 }, { 1, 25.008 } });
		default: return entre_log (a, { { 0, 1 }, { .1, 1.332 }, { .2, 1.728 }, { .35, 2.461 }, { .5, 3.376 }, { .75, 5.362 }, { 1, 8 } });
		}
	}
	static Tono tono (int t, double a, double sr)
	{
		Tono o;
		o.t = t; o.a = a; o.w = std::min (1., 2 * a); o.f = sr;
		switch (t) {
		case D_BITS: o.s = std::pow (2., -16 * (1 - a)); break;
		case D_MUESTRAS: o.k = 40 * std::pow (1024., 1 - a); break;
		case D_EXCITER: o.g = std::tan (PI2 / 2 * 7000 / sr); break;
		case D_GRIT: o.g = 1 + 10 * a; break;
		case D_DIRT: o.g = 1 + 4 * a; break;
		case D_DIODO: o.s = entre (a, { { 0, .6 }, { .1, .5392 }, { .2, .4909 }, { .35, .4546 }, { .5, .4378 }, { .75, .4261 }, { 1, .4219 } }); break;
		case D_DRIVE: o.s = entre (a, { { 0, .76 }, { .1, .7085 }, { .2, .6643 }, { .35, .6098 }, { .5, .5661 }, { .75, .5121 }, { 1, .4797 } }); break;
		case D_SCREAM: o.s = entre (a, { { 0, .75 }, { .1, .7008 }, { .2, .6574 }, { .35, .6036 }, { .5, .5609 }, { .75, .5089 }, { 1, .4789 } }); break;
		case D_SQUARED: o.s = entre (a, { { 0, .84 }, { .1, .7828 }, { .2, .7334 }, { .35, .6714 }, { .5, .6204 }, { .75, .5526 }, { 1, .5 } }); break;
		case D_TUBO: o.s = entre (a, { { 0, .45 }, { .1, .4164 }, { .2, .3901 }, { .35, .3608 }, { .5, .3423 }, { .75, .3261 }, { 1, .3218 } }); break;
		default: o.s = entre (a, { { 0, 1 }, { .1, .9203 }, { .2, .8613 }, { .35, .7895 }, { .5, .7321 }, { .75, .6568 }, { 1, .5996 } });
		}
		if (t == D_DIODO || t == D_DRIVE || t == D_SCREAM || t == D_SQUARED || t == D_TUBO || t == D_SUAVE) o.g = fuerza (t, a);
		return o;
	}
	double tic (double x, const Tono& t)
	{
		if (t.a <= 0) return x;
		const double u = t.g * x, m = std::fabs (x);
		double y = 0;
		switch (t.t) {
		case D_BITS: return std::round (x / t.s) * t.s;
		case D_MUESTRAS: return r.tic (x, t.k, t.f);
		case D_EXCITER: return (1 - t.a) * x + t.a * tope (x + 3 * p.tic (x, t.g, 1 / 1.2176).hi, -1, 1);
		case D_GRIT: {
			const double k = .75 / t.g;
			return std::copysign (m < k ? m * t.g : std::min (1., .75 + .25 * (m - k) / (1 - k)), x);
		}
		case D_DIRT: {
			const double k = .6 / t.g, e = std::max (0., (1 - m) / (1 - k));
			return std::copysign (m < k ? m * t.g : 1 - .4 * e * e, x);
		}
		case D_DIODO: y = u / (1 + std::fabs (u)); break;
		case D_DRIVE: y = cubica (u); break;
		case D_SCREAM: y = std::sin (u); break;
		case D_SQUARED: y = u < -1 ? -1 : std::min (1., 2 * u + u * u); break;
		case D_TUBO: y = tubo (u); break;
		default: y = std::tanh (u);
		}
		return (1 - t.w) * x + t.w * t.s * y;
	}
};

/** Línea de retardo de un canal. */
struct Linea {
	std::vector<float> m;
	int w = 0, mas = 0;
	void largo (int n) { int k = 1; while (k < n) k <<= 1; m.assign (k, 0.f); mas = k - 1; w = 0; }
	void limpiar () { std::fill (m.begin (), m.end (), 0.f); }
	void mete (double x) { m[w & mas] = (float) x; w = (w + 1) & mas; }
	/** d muestras atrás de la que entra ahora; mezcla de cúbica y recta. */
	double hace (double d, double cub = 0) const
	{
		const int k = (int) d;
		const double f = d - k, b = m[(w - k) & mas], c = m[(w - k - 1) & mas];
		const double r = b + f * (c - b);
		if (cub <= 0) return r;
		const double a = m[(w - k + 1) & mas], e = m[(w - k - 2) & mas];
		return r + cub * (b + .5 * f * (c - a + f * (2 * a - 5 * b + 4 * c - e + f * (3 * (b - c) + e - a))) - r);
	}
};

/** El módulo Filter con todos sus tipos. */
struct Filtro {
	static Familia familia (int t)
	{
		static const Familia F[27] = { SMOOTH, EDGY, RICH, SHARP, CLEAN, OTRO, GRITTY, EDGY, RICH, OTRO, SMOOTH, EDGY, RICH, SHARP, CLEAN, GRITTY, EDGY, RICH, SMOOTH, EDGY, RICH, SHARP, CLEAN, OTRO, GRITTY, EDGY, RICH };
		return t < 27 ? F[t] : OTRO;
	}
	static Toma toma (int t) { return t < 7 ? LP12 : t < 10 ? LP24 : t < 16 ? BP6 : t < 18 ? BP12 : t < 25 ? HP12 : HP24; }
	struct Tono { int t = 0; Resonante::Tono r; double g = .1, k = 1, n = 1, fb = 0, d = 100, a = 1, m = 0, f = 100, s = 1, G = 1, sr = 48000; };

	void preparar (double sr) { for (auto& l : _l) l.largo ((int) (sr / 9) + 8); limpiar (); }
	void limpiar ()
	{
		for (int c = 0; c < 2; c++) { _r[c].limpiar (); _p[c] = _q[c] = Par (); _l[c].limpiar (); _h[c] = Retencion (); _a[c] = 0; _dc[c] = Sin_continua (); }
		_fase = 0; _baja = 1; _nivel = _vuelve = 0; _ant[0] = _ant[1] = 0;
	}
	static Tono tono (int t, double cut, double res, double d, double sr)
	{
		Tono o;
		o.t = t; o.sr = sr; o.f = hercios (cut);
		const Familia f = familia (t);
		if (t == BP6_CLEAN) { // banda que se ensancha con la resonancia y una campana encima
			const double A = std::pow (10., (3.2 + 17.8 * res) / 20);
			o.g = std::tan (PI2 / 2 * std::min (o.f, .46 * sr) / sr); o.k = 2 * std::sinh (.34657 * (1.03 + 5.92 * res)); o.a = .70711 / std::sqrt (A); o.n = A;
			return o;
		}
		if (f != OTRO) { o.r = Resonante::tono (f, toma (t), cut, res, d, sr); return o; }
		const double w = std::tan (PI2 / 2 * std::min (o.f, .46 * sr) / sr);
		switch (t) {
		case F_BITS: o.s = std::pow (2., -16 * (1 - cut)); break;
		case PEINE_PM: case PEINE_NEG: case PEINE_POS:
			o.fb = t == PEINE_POS ? .99 * res : t == PEINE_NEG ? -.99 * res : std::copysign ((1 - 1e-4) * (1 - std::pow (.4, 10 * std::fabs (2 * res - 1))), res - .5);
			o.d = .99996 * sr / o.f;
			o.m = d <= 0 ? 0 : std::pow (d, .55);
			o.a = 1 - std::exp (-PI2 * std::min (.45 * sr, o.f * (3.2 - 1.9 * d)) / (2 * sr));
			o.g = PI2 / 2 * 10.86 / sr; o.g /= 1 + o.g;
			break;
		case NOTCH: o.g = w; o.k = 2 * std::sinh (.34657 * (.018 + 6.007 * res)); o.n = 0; break;
		case PEAKING: {
			const double A = std::pow (10., 24.17 * (2 * res - 1) / 20), q = 2 * std::sinh (.34657 * (.2517 * std::pow (16., d)));
			o.g = w; o.k = q / std::sqrt (A); o.n = A;
			break;
		}
		case F_MUESTRAS: o.f = 40 * std::pow (1024., cut); break;
		case F_GRIT: o.G = Distorsion::fuerza (D_DRIVE, cut); o.s = entre (cut, { { 0, 1 }, { .2, 1.01 }, { .5, 1.04 }, { .9, 1.177 }, { 1, 1.23 } }) / o.G; break;
		case F_DIRT: o.G = Distorsion::fuerza (D_TUBO, cut); o.s = entre (cut, { { 0, 1 }, { .2, 1 }, { .5, 1.158 }, { .9, 1.86 }, { 1, 2.1 } }) / (2 * o.G); break;
		}
		return o;
	}
	void tic (double* x, const Tono& t)
	{
		if (t.t == RING) {
			_fase += t.f / t.sr; _fase -= std::floor (_fase);
			const double s = std::sin (PI2 * _fase);
			x[0] *= s; x[1] *= s;
			return;
		}
		for (int c = 0; c < 2; c++) {
			double& v = x[c];
			if (t.t == BP6_CLEAN) { v = t.k * _p[c].tic (v, t.g, t.k).ba; v += (t.n - 1) * t.a * _q[c].tic (v, t.g, t.a).ba; continue; }
			if (t.t < 27) { v = _r[c].tic (v, t.r); continue; }
			switch (t.t) {
			case F_BITS: v = std::round (v / t.s) * t.s / (t.s < 1 ? 1 + 4 * t.s : 1); break;
			case PEINE_PM: case PEINE_NEG: case PEINE_POS: {
				double o[2], e = .5 * (v + _ant[c]); // el bucle corre al doble, con la entrada unida por rectas
				for (int k = 0; k < 2; k++, e = v) {
					const double D = t.fb * _l[c].hace (std::max (2., 2 * t.d), 1);
					_a[c] += t.a * (D - _a[c]);
					o[k] = e + D;
					_l[c].mete (o[k] + t.m * (_a[c] - D));
				}
				_ant[c] = v; v = o[1];
				_pico[0] = std::max (c ? _pico[0] : 0, std::fabs (o[0])); _pico[1] = std::max (c ? _pico[1] : 0, std::fabs (o[1]));
				if (c) {
					baja (t.sr);
					x[0] = _dc[0].tic (x[0] * _baja, t.g); v = _dc[1].tic (v * _baja, t.g);
				}
				break;
			}
			case NOTCH: v -= t.k * _p[c].tic (v, t.g, t.k).ba; break;
			case PEAKING: v += (t.n - 1) * t.k * _p[c].tic (v, t.g, t.k).ba; break;
			case F_MUESTRAS: v = _h[c].tic (v, t.f, t.sr); break;
			case F_GRIT: v = t.s * cubica (t.G * v); break;
			case F_DIRT: v = t.s * tubo (t.G * v); break;
			}
		}
	}

private:
	Resonante _r[2];
	Par _p[2], _q[2];
	Linea _l[2];
	Retencion _h[2];
	Sin_continua _dc[2];
	double _a[2] = {}, _ant[2] = {}, _fase = 0, _baja = 1, _pico[2] = {}, _nivel = 0, _vuelve = 0;
	/** Reductor de los peines: si el nivel pasa de 1 baja en rampa, y tarda 7,5 s en volver. */
	void baja (double sr)
	{
		const double k = 48000 / sr, at = 1 - std::exp (-k / 23.4), re = 1 - std::exp (-k / 849);
		for (const double p : _pico) {
			const double u = p * _baja;
			_nivel += (u > _nivel ? at : re) * (u - _nivel);
			if (_nivel > .9836) {
				_baja = std::max (.01, _baja - 9.4e-5 * k * std::pow (_baja, 3.81));
				_vuelve = (1 - _baja) / (7.47 * 2 * sr);
			} else _baja = std::min (1., _baja + _vuelve);
		}
	}
};

/** Bandpass: un paso alto y uno bajo, los dos con su resonancia. */
struct Banda {
	struct Tono { int t = 0; Resonante::Tono a, b; double ga = 0, gb = 0, ka = 1, kb = 1; };
	void limpiar () { for (auto& c : _r) for (auto& r : c) r.limpiar (); for (auto& c : _p) for (auto& p : c) p = Par (); }
	static Tono tono (int t, double bajo, double alto, double rb, double ra, double sr)
	{
		Tono o;
		o.t = t;
		if (!t) {
			o.ga = std::tan (PI2 / 2 * std::min (hercios (bajo), .46 * sr) / sr); o.gb = std::tan (PI2 / 2 * std::min (hercios (alto), .46 * sr) / sr);
			o.ka = 1.184 - .8346 * rb + .0733 * rb * rb; o.kb = 1 / (.247 + 1.503 * ra);
			return o;
		}
		static const Familia F[6] = { CLEAN, SMOOTH, EDGY, RICH, SHARP, GRITTY };
		o.a = Resonante::tono (F[t], HP12, bajo, rb, 0, sr); o.b = Resonante::tono (F[t], LP12, alto, ra, 0, sr);
		return o;
	}
	void tic (double* x, const Tono& t)
	{
		for (int c = 0; c < 2; c++) {
			if (t.t) x[c] = _r[1][c].tic (_r[0][c].tic (x[c], t.a), t.b);
			else {
				double v = _p[1][c].tic (_p[0][c].tic (x[c], t.ga, t.ka).hi, t.ga, t.ka).hi;
				x[c] = _p[3][c].tic (_p[2][c].tic (v, t.gb, t.kb).lo, t.gb, t.kb).lo;
			}
		}
	}

private:
	Resonante _r[2][2];
	Par _p[4][2];
};

/** Bass Enhancer: corta lo de más abajo, levanta una campana y limita. */
struct Graves {
	void preparar (double sr) { _sr = sr; limpiar (); }
	void limpiar () { for (int c = 0; c < 2; c++) _h[c] = _b[c] = Par (), _lp[c] = 0; _g = 1; }
	void pon (int t, double a, double tono)
	{
		_t = t; _a = a;
		const double f = t == 2 ? entre_log (tono, { { 0, 31 }, { .5, 76 }, { 1, 155 } }) : 30 + 120 * tono;
		_gh = std::tan (PI2 / 2 * (t == 2 ? 44 : 39.8) / _sr); _gb = std::tan (PI2 / 2 * f / _sr);
		const double c = PI2 / 2 * 1.7 * f / _sr; _cl = c / (1 + c);
	}
	void tic (double* x)
	{
		double w[2], m = 1e-9;
		for (int c = 0; c < 2; c++) {
			const double h = _h[c].tic (x[c], _gh, _t == 2 ? .377 : .367).hi;
			if (_t == 2) {
				const double b = 2.3 * .53 * _b[c].tic (h, _gb, .53).ba, lo = _lp[c] + _cl * (b - _lp[c]);
				_lp[c] = 2 * lo - _lp[c];
				w[c] = h + .55 * std::tanh (lo / .55);
			} else w[c] = h + 2.135 * .413 * _b[c].tic (h, _gb, .413).ba;
			m = std::max (m, std::fabs (w[c]));
		}
		if (_t == 0) _g = std::min (std::min (1., _g + .185 / _sr), 1 / m);
		for (int c = 0; c < 2; c++) {
			const double y = _t == 0 ? w[c] * _g : _t == 1 ? tope (w[c], -1, 1) : w[c];
			x[c] = (1 - _a) * x[c] + _a * y;
		}
	}

private:
	double _sr = 48000, _a = 0, _gh = 0, _gb = 0, _cl = 0, _g = 1, _lp[2] = {};
	int _t = 0;
	Par _h[2], _b[2];
};

/** El compresor de un solo mando. Classic y Clip siguen una curva medida; los demás llevan el motor de Compressor. */
struct Apretado {
	Compresor c;
	void preparar (double sr) { _sr = sr; c.preparar (sr); c.automatico = false; }
	void limpiar () { c.limpiar (); _p = _s = 0; _h = -1; }
	void pon (int t, double a, double soltar)
	{
		struct Fila { Modelo m; bool rms; double r, k, at, g[4], tope; };
		static const Fila F[7] = {
			{ PLATINUM, true, 3.1, .41, 9, { -.3, 2.24, 6.3, 27.7 }, 42 }, { STUDIO_VCA, false, 5, .8, 21, { 1.14, 2.77, 5.06, 18.4 }, 38 },
			{ STUDIO_FET, false, 4.4, .1, 17.5, { 4.5, 7.78, 12.67, 25.3 }, 40 }, { CLASSIC_VCA, false, 3.8, .3, 5, { 2.46, 4.62, 8.69, 31.7 }, 44 },
			{ VINTAGE_VCA, false, 3.5, .4, 15, { 1.25, 3.96, 8.19, 31.5 }, 42 }, { VINTAGE_FET, false, 2.9, .4, 6, { 1.28, 4.12, 8.25, 16.5 }, 36 },
			{ OPTO, false, 2.72, 1, 5.5, { 0, .42, 5.76, 23.4 }, 42 } };
		_t = t; _a = a;
		const double u = -20 * std::log10 (std::max (1e-3, 1 - a));
		if (t < 2) {
			for (int i = 0; i < 20; i++) _curva[i] = curva (t, std::min (40., u), i);
			_baja = std::pow (1000., .5 - soltar) * (t ? entre_log (u, { { 0, 1.5 }, { 6.02, 6.2 }, { 12.04, 16 }, { 40, 236 } }) : entre_log (u, { { 0, 1.3 }, { 6.02, 5.2 }, { 12.04, 14.35 }, { 40, 163 } })) / _sr;
			_sigue = 1 - std::exp (-1 / (.017 * _sr)); _cae = std::exp (-1 / (.035 * _sr));
			return;
		}
		const Fila& f = F[t - 2];
		c.modelo = f.m; c.rms = f.rms; c.ratio = f.r; c.rodilla = f.k; c.ataque = f.at;
		c.umbral = -std::min (u, f.tope);
		c.soltar = 5 * std::pow (1000., soltar);
		c.ajustar ();
		_g = db (entre (-c.umbral, { { 0, t == 4 ? 2.8 : t == 2 ? -1.2 : 0 }, { 1.938, f.g[0] }, { 6.02, f.g[1] }, { 12.04, f.g[2] }, { f.tope, f.g[3] } }));
	}
	void tic (double* x)
	{
		if (_a <= 0) return;
		const double v = std::max (std::fabs (x[0]), std::fabs (x[1]));
		if (_t < 2) {
			_p = std::max (v, _p * _cae);
			_s = _t ? v : std::min (_p, _s + _sigue * (1.04 * _p - _s));
			const double m = gana (_s);
			_h = _h < 0 ? m : std::min (m, _h + _baja);
			x[0] *= _h; x[1] *= _h;
			return;
		}
		const double g = c.tic (v) * _g;
		for (int i = 0; i < 2; i++) x[i] = recorte (x[i] * g, 1);
	}

private:
	int _t = 0;
	double _sr = 48000, _a = 0, _g = 1, _p = 0, _s = 0, _h = -1, _baja = 0, _sigue = 0, _cae = 0, _curva[20] = {};

	/** Ganancia en dB para un nivel de -45 + 2,5 i, con el umbral a u dB por debajo de 0. */
	static double curva (int t, double u, int i)
	{
		static const float T[2][4][20] = {
			{ { 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.9f, 1.53f, .2f },
			  { 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.64f, 5.17f, 4.63f, 3.94f, 3, 1.64f, .1f },
			  { 11.8f, 11.8f, 11.8f, 11.8f, 11.8f, 11.8f, 11.8f, 11.8f, 11.8f, 11.8f, 11.7f, 10.28f, 8.98f, 7.79f, 6.69f, 5.62f, 4.51f, 3.26f, 1.7f, 0 },
			  { 29, 29, 28.6f, 27.6f, 26, 24.8f, 22.49f, 20.16f, 17.98f, 16.04f, 14.17f, 12.4f, 10.72f, 9.15f, 7.69f, 6.3f, 4.92f, 3.45f, 1.75f, 0 } },
			{ { 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.918f, 1.82f, .03f, -2.4f },
			  { 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.93f, 5.76f, 5.3f, 4.77f, 4.11f, 3.24f, 1.98f, .03f, -2.4f },
			  { 11.8f, 11.8f, 11.8f, 11.8f, 11.8f, 11.8f, 11.8f, 11.8f, 11.8f, 11.8f, 10.76f, 9.37f, 8.12f, 6.97f, 5.88f, 4.78f, 3.57f, 2.09f, .06f, -2.3f },
			  { 35.5f, 33, 30.8f, 28.4f, 26.1f, 23.86f, 21.42f, 19.11f, 16.93f, 14.9f, 13.02f, 11.28f, 9.68f, 8.19f, 6.8f, 5.44f, 4.03f, 2.44f, .42f, -2 } } };
		static const double U[5] = { 0, 1.938, 6.02, 12.04, 40 };
		int k = 0;
		while (k < 3 && u > U[k + 1]) k++;
		const double f = (u - U[k]) / (U[k + 1] - U[k]), b = T[t][k][i], a = k ? T[t][k - 1][i] : 0;
		return a + f * (b - a);
	}
	double gana (double v) const
	{
		if (v < .00562) return db (_curva[0]);
		const double n = (20 * std::log10 (v) + 45) / 2.5;
		const int i = std::min (18, (int) n);
		return db (_curva[i] + (_curva[i + 1] - _curva[i]) * std::min (n - i, 4.));
	}
};

/** Mod FX: un retardo corto que se mece. */
struct Mece {
	void preparar (double sr) { _sr = sr; for (auto& l : _l) l.largo ((int) (.01 * sr) + 8); limpiar (); }
	void limpiar () { for (auto& l : _l) l.limpiar (); _f = 0; }
	static double ritmo (double v) { return v <= .5 ? std::max (.01, 4 * v) : 2 + 36 * (v - .5); }
	void tic (double* x, int t, double mezcla, double hz)
	{
		static const double C[4] = { 2, 3.5, 4.5, 3.5 }, A[4] = { 1, 1.5, .5, 2.5 }, R[4] = { 0, .148, 0, .648 };
		for (int c = 0; c < 2; c++) {
			const double y = _l[c].hace ((C[t] + A[t] * std::sin (PI2 * (_f + (c && t ? .25 : 0)))) * .001 * _sr + 1);
			_l[c].mete (x[c] + R[t] * y);
			x[c] += mezcla * (y - x[c]);
		}
		_f += hz / _sr; _f -= std::floor (_f);
	}

private:
	double _sr = 48000, _f = 0;
	Linea _l[2];
};

/** Soft Limiting: mira 2,9 ms por delante. */
struct Techo {
	void preparar (double sr) { _n = std::max (8, (int) std::lround (139 * sr / 48000)); for (auto& b : _x) b.assign (_n, 0); _p.assign (_n + 1, 1); _q.assign (_n + 1, 1); _baja = 1 - std::exp (-1 / (.03 * sr)); limpiar (); }
	void limpiar () { for (auto& b : _x) std::fill (b.begin (), b.end (), 0); std::fill (_p.begin (), _p.end (), 1); std::fill (_q.begin (), _q.end (), 1); _i = _j = 0; _s = _n + 1; _g = 1; _menor = 1; _hace = 0; }
	void tic (double* x)
	{
		const double r = std::min (1., 1 / std::max (1e-9, std::max (std::fabs (x[0]), std::fabs (x[1]))));
		_p[_j] = r;
		if (r <= _menor) { _menor = r; _hace = 0; }
		else if (++_hace > _n) { // el menor ha salido de la ventana
			_menor = 1;
			for (int k = 0; k <= _n; k++) { const double v = _p[(_j + _n + 1 - k) % (_n + 1)]; if (v < _menor) _menor = v, _hace = k; }
			if (_menor >= 1) _hace = 0;
		}
		_g = _menor < _g ? _menor : _g + _baja * (_menor - _g);
		_s += _g - _q[_j]; _q[_j] = _g;
		_j = (_j + 1) % (_n + 1);
		const double g = std::min (1., _s / (_n + 1));
		for (int c = 0; c < 2; c++) { const double y = _x[c][_i]; _x[c][_i] = x[c]; x[c] = tope (y * g, -1, 1); }
		_i = (_i + 1) % _n;
	}

private:
	std::vector<double> _x[2], _p, _q;
	int _n = 139, _i = 0, _j = 0, _hace = 0;
	double _s = 140, _g = 1, _menor = 1, _baja = 0;
};

} // namespace phat
} // namespace ol
