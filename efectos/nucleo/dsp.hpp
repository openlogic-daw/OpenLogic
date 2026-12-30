// Piezas de sonido comunes a los efectos.
#pragma once
#include <algorithm>
#include <atomic>
#include <cmath>
#include <complex>
#include <vector>

namespace ol {

constexpr double PI = 3.14159265358979323846;

/** Filtro de segundo orden, forma directa II traspuesta, dos canales. */
struct Biquad {
	double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
	double z[2][2] = {};

	double tic (double x, int c)
	{
		double y = b0 * x + z[c][0];
		z[c][0] = b1 * x - a1 * y + z[c][1];
		z[c][1] = b2 * x - a2 * y;
		return y;
	}
	void limpiar () { z[0][0] = z[0][1] = z[1][0] = z[1][1] = 0; }
	void pon (double B0, double B1, double B2, double A0, double A1, double A2)
	{
		b0 = B0 / A0; b1 = B1 / A0; b2 = B2 / A0; a1 = A1 / A0; a2 = A2 / A0;
	}
	std::complex<double> en (double w) const
	{
		std::complex<double> q = std::polar (1., -w), q2 = q * q;
		return (b0 + b1 * q + b2 * q2) / (1. + a1 * q + a2 * q2);
	}
	double ganancia (double f, double sr) const { return std::abs (en (2 * PI * f / sr)); }

	static double lim (double f, double sr) { return std::clamp (f, 1., sr * .4999); }
	void nada () { b0 = 1; b1 = b2 = a1 = a2 = 0; }
	void paso_alto (double f, double q, double sr)
	{
		double w = 2 * PI * lim (f, sr) / sr, c = std::cos (w), a = std::sin (w) / (2 * q);
		pon ((1 + c) / 2, -1 - c, (1 + c) / 2, 1 + a, -2 * c, 1 - a);
	}
	void paso_bajo (double f, double q, double sr)
	{
		double w = 2 * PI * lim (f, sr) / sr, c = std::cos (w), a = std::sin (w) / (2 * q);
		pon ((1 - c) / 2, 1 - c, (1 - c) / 2, 1 + a, -2 * c, 1 - a);
	}
	void paso_banda (double f, double q, double sr)
	{
		double w = 2 * PI * lim (f, sr) / sr, c = std::cos (w), a = std::sin (w) / (2 * q);
		pon (a, 0, -a, 1 + a, -2 * c, 1 - a);
	}
	void paso_alto1 (double f, double sr)
	{
		double k = std::tan (PI * lim (f, sr) / sr);
		pon (1, -1, 0, 1 + k, k - 1, 0);
	}
	void paso_bajo1 (double f, double sr)
	{
		double k = std::tan (PI * lim (f, sr) / sr);
		pon (k, k, 0, 1 + k, k - 1, 0);
	}
	void campana (double f, double q, double g, double sr)
	{
		double w = 2 * PI * lim (f, sr) / sr, c = std::cos (w), a = std::sin (w) / (2 * q), A = std::pow (10., g / 40);
		pon (1 + a * A, -2 * c, 1 - a * A, 1 + a / A, -2 * c, 1 - a / A);
	}
	void estante_bajo (double f, double q, double g, double sr)
	{
		double w = 2 * PI * lim (f, sr) / sr, c = std::cos (w), a = std::sin (w) / (2 * q), A = std::pow (10., g / 40), r = 2 * std::sqrt (A) * a;
		pon (A * (A + 1 - (A - 1) * c + r), 2 * A * (A - 1 - (A + 1) * c), A * (A + 1 - (A - 1) * c - r), A + 1 + (A - 1) * c + r, -2 * (A - 1 + (A + 1) * c), A + 1 + (A - 1) * c - r);
	}
	void estante_alto (double f, double q, double g, double sr)
	{
		double w = 2 * PI * lim (f, sr) / sr, c = std::cos (w), a = std::sin (w) / (2 * q), A = std::pow (10., g / 40), r = 2 * std::sqrt (A) * a;
		pon (A * (A + 1 + (A - 1) * c + r), -2 * A * (A - 1 + (A + 1) * c), A * (A + 1 + (A - 1) * c - r), A + 1 - (A - 1) * c + r, 2 * (A - 1 - (A + 1) * c), A + 1 - (A - 1) * c - r);
	}
};

// Qué entiende Logic por Q, medido: en la campana el ancho no cambia al recortar o realzar;
// en los estantes es la pendiente S de las fórmulas de Bristow-Johnson.
inline double q_campana (double q, double g, double f, double sr)
{
	double w = PI * std::min (f, sr * .499) / sr;
	return q * std::pow (10., -std::fabs (g) / 40) * w / std::tan (w);
}
inline double q_estante (double s, double g)
{
	double A = std::pow (10., g / 40);
	return 1 / std::sqrt (std::max ((A + 1 / A) * (1 / s - 1) + 2, 1e-4));
}

/** Corte de 6 a 48 dB por octava, medido en Logic. Cada nodo dice, para un Q, el Q y la frecuencia
 *  relativa de cada sección (corte de graves; en el de agudos la frecuencia es la inversa).
 *  Bajo 0,5 las secciones son iguales, en 0,707 es Butterworth y desde 1 solo crece la última. */
struct Corte {
	Biquad s[4];
	int n = 0;

	struct Nodo { double q, uno, v[8]; };
	static const std::vector<Nodo>& nodos (int orden)
	{
		static const std::vector<Nodo> o3 = {
			{ .1, .76742, { .12221, .06317 } }, { .15, .76728, { .18211, .096 } }, { .2, .76649, { .24045, .13043 } }, { .3, .76027, { .34949, .20744 } },
			{ .4, .72766, { .44905, .31746 } }, { .5, .53608, { .52414, .53643 } }, { .59, .75769, { .74141, .78673 } }, { .70711, 1, { 1, 1 } },
			{ .71, .9965, { 1.00187, 1 } }, { .75, .94899, { 1.02771, 1 } }, { .79, .90136, { 1.05354, 1 } }, { .88, .79295, { 1.11168, 1 } }, { 1, .642291, { 1.189207, 1 } } };
		static const std::vector<Nodo> o4 = {
			{ .1, 0, { .1, .0651, .1, .0651 } }, { .15, 0, { .1504, .09915, .1504, .09915 } }, { .2, 0, { .2003, .13447, .2003, .13447 } },
			{ .3, 0, { .30006, .2129, .30006, .2129 } }, { .4, 0, { .41003, .3201, .41003, .3201 } }, { .5, 0, { .50193, .46688, .53911, .46378 } },
			{ .59, 0, { .51931, .7229, .89111, .78641 } }, { .7071, 0, { .54, .9977, 1.31, 1 } }, { .71, 0, { .54165, .99956, 1.31367, 1 } },
			{ .75, 0, { .56447, 1.02761, 1.36447, 1 } }, { .79, 0, { .58731, 1.05374, 1.41523, 1 } }, { .88, 0, { .63866, 1.10553, 1.52946, 1 } }, { 1, 0, { .7071068, 1.16066, 1.681793, 1 } } };
		static const std::vector<Nodo> o6 = {
			{ .1, 0, { .2, .1064, .2, .1064, .2, .1064 } }, { .3, 0, { .35, .2049, .35, .2049, .35, .2049 } }, { .5, 0, { .4935, .38449, .56704, .36931, .51976, .39122 } },
			{ .59, 0, { .51317, .65836, .59172, .71782, 1.1912, .87693 } }, { .7071, 0, { .517638, 1, .7071068, 1, 1.931852, 1 } }, { 1, 0, { .7071068, 1, .7071068, 1, 2, 1 } } };
		static const std::vector<Nodo> o8 = {
			{ .1, 0, { .25, .11635, .25, .11635, .25, .11635, .25, .11635 } }, { .3, 0, { .3754, .1925, .3754, .1925, .3754, .1925, .3754, .1925 } },
			{ .5, 0, { .45693, .32587, .5362, .43442, .56582, .25818, .60962, .31747 } }, { .59, 0, { .40831, .59742, .67208, .88988, .76736, .54663, 1.49547, .98734 } },
			{ .7071, 0, { .509796, 1, .601345, 1, .899976, 1, 2.562915, 1 } }, { .79, 0, { .56563, .9734, .63128, .9734, .84537, .9734, 2.40366, 1 } },
			{ .88, 0, { .62627, .9374, .66376, .9374, .78612, .9374, 2.23059, 1 } }, { 1, 0, { .7071068, .8756, .7071068, .8756, .7071068, .8756, 2, 1 } } };
		return orden == 3 ? o3 : orden == 4 ? o4 : orden == 6 ? o6 : o8;
	}
	/** f es la relación medida a 1 kHz y 48 kHz; la que no cambia es la de las tangentes. */
	static double rel (double f) { return f == 1 ? 1 : std::tan (PI * f / 48) / std::tan (PI / 48); }

	void pon (bool alto, double f, int orden, double q, double sr)
	{
		n = 0;
		if (orden == 1) { alto ? s[n++].paso_alto1 (f, sr) : s[n++].paso_bajo1 (f, sr); return; }
		if (orden == 2) { alto ? s[n++].paso_alto (f, q, sr) : s[n++].paso_bajo (f, q, sr); return; }
		const auto& t = nodos (orden);
		size_t i = 0;
		while (i + 2 < t.size () && q > t[i + 1].q) i++;
		const double d = std::clamp ((q - t[i].q) / (t[i + 1].q - t[i].q), 0., 1.);
		auto en = [&] (double a, double b) { return a + (b - a) * d; };
		const double k = std::tan (PI * Biquad::lim (f, sr) / sr);
		auto mueve = [&] (double r) { return sr / PI * std::atan (alto ? k * r : k / r); };
		if (orden & 1) { double r = en (t[i].uno, t[i + 1].uno); alto ? s[n++].paso_alto1 (f * r, sr) : s[n++].paso_bajo1 (f / r, sr); }
		for (int j = 0; j < orden / 2; j++) {
			double Q = en (t[i].v[2 * j], t[i + 1].v[2 * j]), r = en (rel (t[i].v[2 * j + 1]), rel (t[i + 1].v[2 * j + 1]));
			if (j == orden / 2 - 1 && q > 1) Q *= q;
			alto ? s[n].paso_alto (mueve (r), Q, sr) : s[n].paso_bajo (mueve (r), Q, sr);
			n++;
		}
	}
	double tic (double x, int c) { for (int i = 0; i < n; i++) x = s[i].tic (x, c); return x; }
	void limpiar () { for (auto& b : s) b.limpiar (); }
	double ganancia (double f, double sr) const { double g = 1; for (int i = 0; i < n; i++) g *= s[i].ganancia (f, sr); return g; }
};

/** Medidor de pico con caída y retención, para la ventana. */
struct Medidor {
	std::atomic<float> v { 0 }, pico { 0 };
	void mete (float x, int n, double sr)
	{
		float a = v.load (std::memory_order_relaxed) * (float) std::pow (10., -20. / 20 * n / sr); // 20 dB por segundo
		v.store (std::max (x, a), std::memory_order_relaxed);
		if (x > pico.load (std::memory_order_relaxed)) pico.store (x, std::memory_order_relaxed);
	}
	void limpiar () { v = 0; pico = 0; }
	float db () const { return 20 * std::log10 (std::max (v.load (std::memory_order_relaxed), 1e-6f)); }
	float pico_db () const { return 20 * std::log10 (std::max (pico.load (std::memory_order_relaxed), 1e-6f)); }
};

} // namespace ol
