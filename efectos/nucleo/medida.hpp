// Lo común de los medidores: sonoridad según ITU-R BS.1770, pico real, niveles con caída y retención, y su dibujo.
#pragma once
#include <array>
#include "dsp.hpp"
#include "efecto.hpp"
#include "piezas.hpp"

namespace ol {


/** Filtro K de la norma, pasado a cualquier frecuencia de muestreo. */
struct FiltroK {
	double b[2][3] = {}, a[2][2] = {}, z[2][2] = {};
	void preparar (double sr)
	{
		{
			const double k = std::tan (PI * 1681.974450955533 / sr), q = .7071752369554196, v = std::pow (10, 3.999843853973347 / 20), m = std::pow (v, .4996667741545416), d = 1 + k / q + k * k;
			b[0][0] = (v + m * k / q + k * k) / d;
			b[0][1] = 2 * (k * k - v) / d;
			b[0][2] = (v - m * k / q + k * k) / d;
			a[0][0] = 2 * (k * k - 1) / d;
			a[0][1] = (1 - k / q + k * k) / d;
		}
		{
			const double k = std::tan (PI * 38.13547087602444 / sr), q = .5003270373238773, d = 1 + k / q + k * k;
			b[1][0] = 1; b[1][1] = -2; b[1][2] = 1;
			a[1][0] = 2 * (k * k - 1) / d;
			a[1][1] = (1 - k / q + k * k) / d;
		}
		limpiar ();
	}
	void limpiar () { for (auto& q : z) q[0] = q[1] = 0; }
	double operator() (double x)
	{
		for (int k = 0; k < 2; k++) {
			const double y = b[k][0] * x + z[k][0] + 1e-25;
			z[k][0] = b[k][1] * x - a[k][0] * y + z[k][1];
			z[k][1] = b[k][2] * x - a[k][1] * y;
			x = y;
		}
		return x;
	}
};

/** Sonoridad momentánea (0,4 s), corta (3 s), integrada con sus dos umbrales, y margen entre el 10 y el 95 %. */
class Sonoridad {
public:
	std::atomic<float> m { -100 }, s { -100 }, i { -100 }, margen { -1 };
	std::atomic<bool> corre { true };
	void preparar (double sr)
	{
		for (auto& k : _k) k.preparar (sr);
		_bloque = std::max (1, (int) (sr / 10));
		limpiar ();
		borrar ();
	}
	void limpiar ()
	{
		for (auto& k : _k) k.limpiar ();
		std::fill (_e, _e + 30, 0.);
		_n = _p = _hay = 0;
		_suma = 0;
		m = s = -100;
	}
	/** Empieza de cero la integrada y el margen. */
	void borrar ()
	{
		std::fill (_hi, _hi + N, 0u);
		std::fill (_hs, _hs + N, 0u);
		i = -100;
		margen = -1;
	}
	void mete (double x, double y)
	{
		const double u = _k[0](x), v = _k[1](y);
		_suma += u * u + v * v;
		if (++_n < _bloque) return;
		_e[_p] = _suma / _n;
		_p = (_p + 1) % 30;
		_hay = std::min (_hay + 1, 30);
		_n = 0;
		_suma = 0;
		const double c = nivel (media (4)), l = nivel (media (30));
		m = (float) c;
		s = (float) l;
		if (!corre) return;
		if (_hay >= 4) apunta (_hi, c);
		if (_hay >= 30) apunta (_hs, l);
		i = integrada ();
		margen = abanico ();
	}

private:
	static constexpr int N = 1000; // de -70 a +30, a décimas
	FiltroK _k[2];
	double _e[30] = {}, _suma = 0;
	int _n = 0, _p = 0, _hay = 0, _bloque = 4800;
	unsigned _hi[N] = {}, _hs[N] = {};

	static double nivel (double e) { return e > 1e-12 ? -.691 + 10 * std::log10 (e) : -100; }
	static double energia (int k) { return std::pow (10, (-70 + (k + .5) * .1 + .691) / 10); }
	double media (int n) const
	{
		double t = 0;
		for (int k = 1; k <= n; k++) t += _e[(_p + 30 - k) % 30];
		return t / n;
	}
	static void apunta (unsigned* h, double l) { const int k = (int) std::floor ((l + 70) * 10); if (k >= 0) h[std::min (k, N - 1)]++; }
	static double corte (const unsigned* h, double menos, int desde, double* n)
	{
		double t = 0, c = 0;
		for (int k = desde; k < N; k++) if (h[k]) { t += h[k] * energia (k); c += h[k]; }
		*n = c;
		return c ? nivel (t / c) - menos : -100;
	}
	float integrada () const
	{
		double n;
		const double u = corte (_hi, 10, 0, &n);
		if (!n) return -100;
		const double r = corte (_hi, 0, std::clamp ((int) std::ceil ((u + 70) * 10), 0, N - 1), &n);
		return n ? (float) r : -100;
	}
	float abanico () const
	{
		double n;
		const double u = corte (_hs, 20, 0, &n);
		if (!n) return -1;
		const int d = std::clamp ((int) std::ceil ((u + 70) * 10), 0, N - 1);
		double c = 0, a = 0;
		for (int k = d; k < N; k++) c += _hs[k];
		int p = d, q = d;
		for (int k = d; k < N; k++) {
			a += _hs[k];
			if (a <= c * .1) p = k;
			if (a <= c * .95) q = k;
		}
		return (float) ((q - p) * .1);
	}
};

/** Pico entre muestras: la señal a velocidad cuádruple. */
struct PicoReal {
	double z[12] = {};
	double operator() (double x)
	{
		static const auto H = [] {
			std::array<std::array<double, 12>, 4> h {};
			for (int f = 0; f < 4; f++) {
				double s = 0;
				for (int k = 0; k < 12; k++) {
					const double t = k - 5.5 + (f - 1.5) / 4, v = .5 + .5 * std::cos (PI * t / 6.5);
					h[f][k] = (std::fabs (t) < 1e-9 ? 1 : std::sin (PI * t) / (PI * t)) * v;
					s += h[f][k];
				}
				for (auto& q : h[f]) q /= s;
			}
			return h;
		} ();
		for (int k = 11; k > 0; k--) z[k] = z[k - 1];
		z[0] = x;
		double m = std::fabs (x);
		for (auto& h : H) {
			double y = 0;
			for (int k = 0; k < 12; k++) y += h[k] * z[k];
			m = std::max (m, std::fabs (y));
		}
		return m;
	}
};

/** Un nivel que sube al instante y cae a ritmo fijo, con su marca de máximo retenido y el máximo de siempre. */
struct Aguja {
	std::atomic<float> v { -120 }, marca { -120 }, tope { -120 };
	double _v = 0, _m = 0, _t = 0, _espera = 0;
	void limpiar () { v = marca = tope = -120; _v = _m = _t = _espera = 0; }
	/** x: el mayor de las n muestras. retiene en segundos; negativo, para siempre. */
	void mete (double x, int n, double sr, double caida, double retiene)
	{
		const double g = std::pow (10, -caida / 20 * n / sr);
		_v = std::max (x, _v * g);
		if (x >= _m) { _m = x; _espera = 0; }
		else if (retiene >= 0 && (_espera += n / sr) > retiene) _m = std::max (_v, _m * g);
		_t = std::max (_t, x);
		v = a_db (_v);
		marca = a_db (_m);
		tope = a_db (_t);
	}
};

/** Correlación de los dos canales y la franja por la que se ha movido hace poco. */
struct Correlacion {
	std::atomic<float> v { 0 }, bajo { 0 }, alto { 0 };
	std::atomic<bool> hay { false };
	double ll = 0, rr = 0, lr = 0, mn = 0, mx = 0, tn = 0, tx = 0;
	void limpiar () { ll = rr = lr = mn = mx = tn = tx = 0; v = bajo = alto = 0; hay = false; }
	void mete (const float* x, const float* y, int n, double sr, double t)
	{
		const double k = 1 - std::exp (-1 / (t * sr));
		for (int i = 0; i < n; i++) {
			ll += k * ((double) x[i] * x[i] - ll);
			rr += k * ((double) y[i] * y[i] - rr);
			lr += k * ((double) x[i] * y[i] - lr);
		}
		const double e = std::sqrt (ll * rr), c = ll + rr > 1e-9 ? (e > 1e-12 ? std::clamp (lr / e, -1., 1.) : 0) : 0, q = 1 - std::exp (-n / (1.2 * sr));
		// cada punta aguanta un segundo antes de recogerse
		if (c <= mn) { mn = c; tn = 0; } else if ((tn += n / sr) > 1) mn += q * (c - mn);
		if (c >= mx) { mx = c; tx = 0; } else if ((tx += n / sr) > 1) mx += q * (c - mx);
		v = (float) c;
		bajo = (float) mn;
		alto = (float) mx;
		hay = ll + rr > 1e-9;
	}
};

const Color BARRA = Color::hex (0x4f86aa), LINEA = Color::hex (0x222a35), CIFRA_MED = Color::hex (0x92cbee), NUMERO = Color::hex (0x66717d), AVISO = Color::hex (0xf4c945), TOPE = Color::hex (0xe2503c), UMBRAL = Color::hex (0x6f5b41);

inline const std::vector<std::pair<const char*, float>>& escala_medidor ()
{
	static const std::vector<std::pair<const char*, float>> e = { { "6", 6 }, { "3", 3 }, { "0", 0 }, { "-3", -3 }, { "-6", -6 }, { "-9", -9 }, { "-12", -12 }, { "-16", -16 }, { "-20", -20 }, { "-24", -24 }, { "-30", -30 }, { "-40", -40 }, { "-50", -50 }, { "-60", -60 } };
	return e;
}
/** Sitio de un nivel en la escala: 0 en +6 y 1 en -60. */
inline float sitio (float v)
{
	const auto& e = escala_medidor ();
	if (v >= e[0].second) return 0;
	for (size_t i = 1; i < e.size (); i++) if (v >= e[i].second) return (i - (v - e[i].second) / (e[i - 1].second - e[i].second)) / (e.size () - 1);
	return 1;
}
inline std::string decimas (float v)
{
	if (v <= -99) return "--";
	char b[24];
	snprintf (b, sizeof b, "%.1f", v);
	return b;
}
inline void hondo (Lienzo& l, float x, float y, float w, float h, float borde = 16)
{
	l.rect (x, y, w, h, Color::hex (0x161e29));
	l.rect (x, y, w, h, Pintura::funcion ([=] (float X, float Y) {
		const float d = std::min (std::min (X - x, x + w - X), std::min (Y - y, y + h - Y));
		return Color (.03f, .05f, .08f, .55f * std::max (0.f, 1 - d / borde));
	}));
}
/** Barra de pie, azul hasta el umbral, amarilla hasta 0 dB y roja encima, con la marca del máximo. */
inline void columna (Lienzo& l, float x, float w, float y0, float y1, float v, float umbral, float marca = -200)
{
	auto Y = [&] (float q) { return y0 + (y1 - y0) * sitio (q); };
	const float lim[4] = { -60, umbral, 0, 200 };
	const Color c[3] = { BARRA, AVISO, TOPE };
	for (int k = 0; k < 3; k++) {
		const float a = std::max (lim[k], -60.f), b = std::min (v, lim[k + 1]);
		if (b > a) l.rect (x, Y (b), w, Y (a) - Y (b), c[k]);
	}
	if (marca > -60) l.rect (x, Y (marca) - .7f, w, 1.4f, c[marca > 0 ? 2 : marca > umbral ? 1 : 0]);
}

/** Franja de correlación: línea de rojo a verde, caja del recorrido reciente y marca de ahora. */
inline void correlacion (Lienzo& l, const Correlacion& c, float x0, float x1, float y, float alto, float marca)
{
	const Color r = Color::hex (0xb2412f), a = Color::hex (0xc9a63a), v = Color::hex (0x4c9a4a);
	const float m = (x0 + x1) / 2, w = (x1 - x0) / 2;
	const Pintura p = Pintura::lineal (x0, 0, x1, 0, { { 0, r }, { .5f, Color::hex (0xd07a33) }, { .52f, a }, { 1, v } });
	l.rect (x0, y - .5f, x1 - x0, 1, p);
	l.rect (m - .4f, y - marca, .9f, marca, Color::hex (0xa8503a));
	if (!c.hay) return;
	const float a0 = m + w * c.bajo, a1 = m + w * c.alto;
	if (a1 - a0 > .5f) l.rect (a0, y - 1 - alto, a1 - a0, alto, p);
	l.rect (m + w * c.v - .7f, y - marca, 1.5f, marca - 1, Color::hex (0xf2f2f0));
}

} // namespace ol
