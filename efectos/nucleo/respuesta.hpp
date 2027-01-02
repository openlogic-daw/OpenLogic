// Las respuestas de Space Designer: una sintetizada con ruido y densidad, o la de un archivo, con sus envolventes.
#pragma once
#include "conv.hpp"
#include "efecto.hpp"
#include <memory>
#include <random>
#include <vector>

namespace ol {

/** Un audio cargado por el usuario. */
struct Muestra {
	std::string nombre;
	std::vector<float> v[2];
	double sr = 48000;
	bool mono = false;
};

/** Tramo Bézier de (0,0) a (1,1) con dos asas: y para cada x. */
class Tramo {
public:
	void pon (double x1, double y1, double x2, double y2)
	{
		double ux = 0, uy = 0;
		int i = 0;
		for (int k = 1; k <= 512; k++) {
			const double u = k / 512., w = 1 - u, x = 3 * w * w * u * x1 + 3 * w * u * u * x2 + u * u * u, y = 3 * w * w * u * y1 + 3 * w * u * u * y2 + u * u * u;
			for (; i <= N && (double) i / N <= x + 1e-12; i++) _y[i] = x > ux ? uy + (y - uy) * ((double) i / N - ux) / (x - ux) : y;
			ux = std::max (ux, x); uy = y;
		}
		for (; i <= N; i++) _y[i] = 1;
	}
	double en (double x) const { x = std::clamp (x, 0., 1.) * N; const int i = std::min ((int) x, N - 1); return _y[i] + (_y[i + 1] - _y[i]) * (x - i); }
private:
	static constexpr int N = 400;
	double _y[N + 1] = {};
};

/** Envolvente de dos tramos. Los tiempos van en fracciones del total. */
struct Envolvente {
	double a = 1, pico = 1, z = 0, ta = 0, tz = 1, asas[8] = { 1, 0, 1, 0, 0, 1, 0, 1 };
	Tramo sube, baja;
	void lista ()
	{
		sube.pon (asas[0], asas[1], asas[2], asas[3]);
		baja.pon (asas[4], 1 - asas[5], asas[6], 1 - asas[7]);
	}
	/** Cuánto del segundo tramo queda: de 1 a 0. */
	double resto (double t) const { return tz <= ta ? 0 : 1 - baja.en ((t - ta) / (tz - ta)); }
	double en (double t) const { return t < ta ? a + (pico - a) * sube.en (t / ta) : z + (pico - z) * resto (t); }
};

struct Espacio {
	bool sint = true, reves = false, compensa = false, vol = true, expo = true, fil = false, den = false;
	int calidad = 0;            // 0 entera, 1 mitad, 2 cuarto, 3 octavo
	double segundos = 2;        // del total, ya con Size
	double tamano = 1, desde = 0, parte = 1; // del archivo
	double cruce = 710, lo = 1, hi = 1; // anchura de los lados por debajo y por encima del cruce
	Envolvente ev, ef;          // ef: niveles de 0 a 1
	int tipo = 0;               // LP 6, LP 12, BP, HP
	double q = .6;
	double d0 = 1, d1 = 1, rampa = 1, forma = 0;
	std::shared_ptr<const Muestra> m;

	static constexpr double MAX = 30;
	static double hz (double n) { return 20 * std::pow (1000., n); }
	/** Con el tamaño la respuesta se encoge entera: sus frecuencias van al revés. */
	double corte (double n) const { return hz (n) / tamano; }

	double largo () const { return std::min (sint ? segundos : m ? m->v[0].size () / m->sr * tamano * std::min (parte, 1 - desde) : 0, MAX); }

	/** Segundos que retrasa el cruce de los lados. */
	double demora () const { return (!sint && lo != 1) || hi != 1 ? .012 : 0; }
	/** La respuesta a la frecuencia sr, con antes muestras por delante. */
	void hacer (double sr, int antes, std::vector<float> h[2]) const
	{
		const int D = 1 << calidad;
		const double s = sr / D, T = largo ();
		const size_t pre = D > 1 && !sint ? 40 : 0, n = (size_t) (T * s + .5) + pre; // sitio para lo que el filtro adelanta
		h[0].clear (); h[1].clear ();
		if (n < 2) return;
		std::vector<float> y[2];
		if (sint) ruido (s, sr, n, y); else for (int c = 0; c < 2; c++) {
			// Size estira el archivo sin tocar su altura
			const double paso = m->sr / (s * tamano), g = m->sr / sr;
			remuestrea (m->v[c], desde * m->v[c].size () - pre * paso, paso, .5 * std::min (1., .96 / paso), n, y[c]);
			if (g != 1) for (float& x : y[c]) x *= (float) g;
		}
		if (fil) filtra (y, n, s);
		double E = 0;
		const double k = sint ? ganancia (T) : 1, H = 50 - 50 * ev.z;
		for (size_t i = 0; i < n; i++) {
			double g = k;
			if (vol) { const double t = i < pre ? 0 : (double) (i - pre) / (n - pre); g *= t < ev.ta || !expo ? ev.en (t) : db (-H * (1 - ev.resto (t))); }
			for (int c = 0; c < 2; c++) { y[c][i] *= (float) g; E += (double) y[c][i] * y[c][i]; }
		}
		if (compensa && E > 0) {
			E *= .5;
			const double g = std::min (sint ? .617 * std::pow (E, -.57) : 1.53 * std::pow (E, -.5), 100.);
			for (auto& v : y) for (float& x : v) x *= (float) g;
		}
		if (demora () > 0) abre (y, s);
		if (reves) for (auto& v : y) std::reverse (v.begin (), v.end ());
		for (int c = 0; c < 2; c++) {
			if (D == 1) { h[c].swap (y[c]); h[c].insert (h[c].begin (), antes, 0.f); continue; }
			static const double F[4] = { .5, .4, .3475, .483 }, V[4] = { 20, 22, 11.4, 5 }; // los filtros de cada calidad
			remuestrea (y[c], (double) pre - (double) antes / D, 1. / D, F[calidad], y[c].size () * D + antes, h[c], V[calidad]);
			for (float& x : h[c]) x /= (float) D;
		}
	}

private:
	/** Sinc con ventana: y[i] = x en a + i·paso; corte en ciclos por muestra de x. */
	static void remuestrea (const std::vector<float>& x, double a, double paso, double corte, size_t n, std::vector<float>& y, double R = 0)
	{
		y.assign (n, 0.f);
		const long N = (long) x.size ();
		if (std::fabs (paso - 1) < 1e-9 && corte > .47 && a == std::floor (a)) { for (size_t i = 0; i < n && a + i < N; i++) y[i] = x[(size_t) a + i]; return; }
		if (R <= 0) R = 10 / corte; // mitad de la ventana
		constexpr int P = 512;
		std::vector<float> w ((size_t) (R * P) + 2);
		for (size_t i = 0; i < w.size (); i++) {
			const double t = (double) i / P, u = std::min (t / R, 1.), v = 2 * corte * t;
			w[i] = (float) (2 * corte * (i ? std::sin (PI * v) / (PI * v) : 1) * (.42 + .5 * std::cos (PI * u) + .08 * std::cos (2 * PI * u)));
		}
		for (size_t i = 0; i < n; i++) {
			const double p = a + i * paso;
			double s = 0;
			for (long k = std::max (0L, (long) std::ceil (p - R)); k <= p + R && k < N; k++) {
				const double t = std::fabs (p - k) * P;
				const size_t q = (size_t) t;
				s += x[k] * (w[q] + (w[q + 1] - w[q]) * (t - q));
			}
			y[i] = (float) s;
		}
	}
	/** Pulsos de altura al azar: uno por muestra con densidad 1, unos veinte por segundo con 0. Con forma, cada uno deja una estela de ruido. */
	void tren (int semilla, double s, size_t n, double alto, std::vector<double>& y) const
	{
		std::minstd_rand r (semilla);
		auto u = [&] { return (r () - 1) / 2147483646.; };
		y.assign (n, 0.);
		const double G = 2285 / 48000. * s, g0 = G * (1 - (den ? d0 : 1)), g1 = G * (1 - (den ? d1 : 1)), cae = forma > 0 ? db (-40 / forma * 1000 / s) : 0;
		double e = 0;
		size_t toca = 0;
		for (size_t i = 0; i < n; i++) {
			const double x = 2 * u () - 1;
			if (i >= toca) {
				y[i] = x * alto;
				const double t = (double) i / n, g = rampa > 0 ? g1 + (g0 - g1) * std::exp (-4.605 * t / rampa) : g1;
				toca = i + 1 + (size_t) (2 * std::max (g, 0.) * u () + (g > .01 ? u () : 0));
				e = .58 * alto * (1 + 1.06 * std::pow (std::max (g, 0.) / G, 1.8)); // las sueltas empiezan más fuertes
			} else y[i] = e * x;
			e *= cae;
		}
	}
	void ruido (double s, double sr, size_t n, std::vector<float>* h) const
	{
		const double alto = .0079 * std::sqrt (48000 / sr), t = std::tan (PI * std::min (cruce / s, .49)), k = t / (1 + t);
		std::vector<double> comun, suyo;
		tren (11, s, n, alto, comun);
		double zp = 0;
		for (double& x : comun) { const double v = (x - zp) * k, l = v + zp; zp = l + v; x -= l; }
		for (int c = 0; c < 2; c++) {
			tren (23 + 12 * c, s, n, alto, suyo);
			h[c].resize (n);
			double z = 0;
			for (size_t i = 0; i < n; i++) {
				const double v = (suyo[i] - z) * k, l = v + z, entra = std::sqrt (std::min (1., (i + .5) / (.021 * s)));
				z = l + v;
				h[c][i] = (float) ((comun[i] + l) * entra);
			}
		}
	}
	/** Los lados, con un cruce de fase lineal. */
	void abre (std::vector<float>* y, double s) const
	{
		const int R = (int) std::lround (demora () * s);
		const size_t n = y[0].size ();
		size_t N = 1;
		while (N < n + 2 * R + 1) N *= 2;
		std::vector<Complejo> a (N), b (N); // lados y filtro
		for (size_t i = 0; i < n; i++) a[i] = .5 * (y[0][i] - y[1][i]);
		const double f = std::min (cruce / s, .49);
		double t = 0;
		for (int i = -R; i <= R; i++) { const double w = std::exp (-2 * PI * f * std::abs (i)); b[(size_t) (i + R)] = w; t += w; }
		for (auto& x : b) x *= ((sint ? 1 : lo) - hi) / t;
		b[(size_t) R] += hi;
		fft (a, false); fft (b, false);
		for (size_t i = 0; i < N; i++) a[i] *= b[i];
		fft (a, true);
		for (int c = 0; c < 2; c++) y[c].resize (n + 2 * R);
		for (size_t i = n + 2 * R; i-- > 0;) {
			const double m = i >= (size_t) R && i - R < n ? .5 * (y[0][i - R] + y[1][i - R]) : 0, l = a[i].real ();
			y[0][i] = (float) (m + l); y[1][i] = (float) (m - l);
		}
	}
	double ganancia (double T) const
	{
		double g = (lo < .005 ? .633 : lo > .995 ? 1 : .883 + .1126 * lo) * (1 + .082 * std::min (1., cruce / 16000));
		if (T <= .11) return g * 1.26;
		if (vol && lo > .005) {
			double p = 0;
			for (int i = 0; i <= 200; i++) { const double x = .013 / T + (1 - .013 / T) * i / 200; p = std::max (p, x < ev.ta || !expo ? ev.en (x) : db (-(50 - 50 * ev.z) * (1 - ev.resto (x)))); }
			if (p > 0) g *= std::min (1.26, 1 / p);
		}
		return g;
	}
	void filtra (std::vector<float>* y, size_t n, double s) const
	{
		// polos del filtro de variables de estado, pero sin sus ceros en la frecuencia más alta
		double z[2][2] = {}, b0 = 0, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
		const double r = .95 / std::max (q, .05);
		for (size_t i = 0; i < n; i++) {
			if (i % 32 == 0) {
				const double g = std::tan (PI * std::min (1.06 * corte (std::clamp (ef.en ((double) i / n), 0., 1.)) / s, .49)), d = 1 / (1 + g * (g + r));
				const double w = std::min (1., 1 / (g * g)), u = std::min (1., 1 / g), G = g * g * d, B = g * d;
				a1 = 2 * (g * g - 1) * d; a2 = (1 - r * g + g * g) * d;
				b0 = b1 = b2 = 0;
				if (tipo < 2) { b0 = G * (1 + 3 * w); b1 = 2 * G * (1 - w); b2 = G * (1 - w); }
				if (tipo == 0 || tipo == 2) { b0 += B * (1 + u); b1 -= 2 * B * u; b2 -= B * (1 - u); }
				if (tipo == 3) { b0 = b2 = d; b1 = -2 * d; }
			}
			for (int c = 0; c < 2; c++) {
				const double x = y[c][i], v = b0 * x + z[c][0];
				z[c][0] = b1 * x - a1 * v + z[c][1];
				z[c][1] = b2 * x - a2 * v;
				y[c][i] = (float) v;
			}
		}
	}
};

} // namespace ol
