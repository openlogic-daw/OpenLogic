// Línea de retardo, filtros y motor de cinta de los efectos de eco.
#pragma once
#include "dsp.hpp"
#include "efecto.hpp"

namespace ol {

/** Notas del menú, de corta a larga: cada tres pasos, el doble. Los tresillos del original son 0,66 y no dos tercios. */
inline const std::vector<const char*>& nombres_nota ()
{
	static const std::vector<const char*> n = { "1/16 triplet", "1/32 dotted", "1/16", "1/8 triplet", "1/16 dotted", "1/8", "1/4 triplet", "1/8 dotted", "1/4", "1/2 triplet", "1/4 dotted", "1/2", "1/1 triplet", "1/2 dotted", "1/1", "2/1 triplet", "1/1 dotted" };
	return n;
}
inline double negras (int i) { static const double B[] = { .66, .75, 1 }; return .25 * std::pow (2., i / 3) * B[i % 3]; }

/** Línea circular con lectura entera o interpolada en recta. */
class Linea {
public:
	void preparar (size_t max) { size_t n = 1; while (n < max + 4) n <<= 1; _b.assign (n, 0.f); _m = n - 1; _i = 0; }
	void limpiar () { std::fill (_b.begin (), _b.end (), 0.f); }
	double maximo () const { return (double) _m - 3; }
	void mete (float x) { _b[_i] = x; _i = (_i + 1) & _m; }
	/** Suma a la última muestra metida: la realimentación llega sin retraso de más. */
	void suma (float x) { _b[(_i - 1) & _m] += x; }
	/** La muestra que entró hace d; con d = 0, la última. */
	float lee (size_t d) const { return _b[(_i - 1 - d) & _m]; }
	double lee_recta (double d) const
	{
		const size_t k = (size_t) d;
		const double t = d - k;
		return lee (k) * (1 - t) + lee (k + 1) * t;
	}
private:
	std::vector<float> _b;
	size_t _m = 0, _i = 0;
};

/** Pasabanda de la cinta. Su centro y su anchura salen de medidas del original, con interpolación entre ellas. */
struct FiltroCinta {
	double b = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
	void limpiar () { x1 = x2 = y1 = y2 = 0; }
	void pon (double hc, double lc, double sr)
	{
		// corte alto, corte bajo, centro medido e inverso de Q
		static const double T[][4] = {
			{ 400, 20, 88.78, 4.2178 }, { 600, 20, 111.06, 5.4145 }, { 632.456, 20, 114.6783, 5.606462 }, { 1000, 20, 142.19, 7.1125 }, { 1500, 20, 174.08, 8.9114 }, { 2000, 20, 200.94, 10.4861 },
			{ 3000, 20, 241.87, 13.0060 }, { 3556, 20, 273.10, 15.0412 }, { 6500, 20, 364.13, 21.4202 }, { 12000, 20, 487.71, 28.3572 }, { 16000, 20, 552.79, 26.4961 }, { 18000, 20, 596.04, 24.2646 },
			{ 20000, 20, 632.47, 19.9887 }, { 20000, 38.8, 871.7, 14.5398 }, { 20000, 60, 1095.22, 11.6071 }, { 20000, 104.7, 1482.8, 8.6319 }, { 20000, 200, 1999.39, 6.4807 }, { 20000, 500, 3129.40, 4.3034 },
			{ 20000, 547.7, 3315.4, 4.0937 }, { 20000, 1000, 4470.32, 3.2132 }, { 20000, 2500, 7065.67, 2.3984 }, { 20000, 2866, 7608.1, 2.3134 }, { 20000, 5000, 9804.86, 2.0558 }, { 20000, 15000, 17320.6795, 0.982476 },
			{ 20, 20, 20, .5 }, { 112.468, 20, 46.9, 1.9253 }, { 1000, 100, 316.54, 2.9274 }, { 1000, 500, 700.09, .7416 }, { 3000, 300, 917.29, 3.0912 }, { 3900, 390, 1233.29, 3.1742 }, { 5000, 50, 505.56, 11.2670 }, { 5000, 500, 1565.37, 3.3042 },
			{ 5000, 2500, 3535.52, .7920 }, { 6500, 650, 2071.24, 3.4113 }, { 8000, 6000, 6827.11, .3577 }, { 10000, 100, 999.93, 11.9382 }, { 10000, 1000, 3161.84, 3.5349 }, { 12000, 1200, 3777.83, 3.5176 },
			{ 14000, 300, 2015.65, 7.4812 }, { 16000, 1600, 5015.68, 3.2191 }, { 18000, 1800, 5460.01, 2.9971 },
		};
		lc = std::min (lc, hc);
		auto ancho = [] (double a, double b) { return std::log (std::sqrt ((a - b) * (a - b) / (a * b) + .25)); }; // nunca se cierra del todo
		const double lh = std::log (hc), ll = std::log (lc), ideal = ancho (hc, lc);
		double s = 0, f = 0, q = 0;
		for (auto& t : T) {
			const double d = std::pow (lh - std::log (t[0]), 2) * 4 + std::pow (ll - std::log (t[1]), 2) * .6, k = 1 / (d * d + 1e-12);
			s += k;
			f += k * std::log (t[2] / std::sqrt (t[0] * t[1]));
			q += k * (std::log (t[3]) - ancho (t[0], t[1]));
		}
		const double f0 = std::min (std::sqrt (hc * lc) * std::exp (f / s), sr * .49), w = 2 * PI * f0 / sr;
		const double al = std::sin (w) * .5 * std::exp (ideal + q / s);
		b = al / (1 + al); a1 = -2 * std::cos (w) / (1 + al); a2 = (1 - al) / (1 + al);
	}
	double tic (double x)
	{
		const double y = b * (x - x2) - a1 * y1 - a2 * y2;
		x2 = x1; x1 = x; y2 = y1; y1 = y;
		return y;
	}
};

/** Pasatodo de primer orden: (p − z⁻¹) / (1 − p z⁻¹). */
struct Pasatodo {
	double x1 = 0, y1 = 0;
	double tic (double x, double p) { const double y = p * (x + y1) - x1; x1 = x; y1 = y; return y; }
};

/** Pasatodo con retardo, para esparcir el eco. */
struct Difusor {
	Linea l;
	double tic (double x, size_t d, double g) { const double v = l.lee (d - 1), w = x + g * v; l.mete ((float) w); return v - g * w; }
};

/** Eco de cinta: Tape Delay entero, y Echo con otros mandos. */
class Cinta {
public:
	struct Mandos {
		double muestras, realimentacion, hc, lc, umbral_db = 0, separacion = 0, suavizado = 40, seco, eco;
		double lfo_hz = 0, lfo = 0, temblor_hz = 0, temblor = 0;
		bool difuso = false, congela = false;
	};
	void preparar (double sr)
	{
		_sr = sr;
		for (auto& c : _c) { c.l.preparar ((size_t) (sr * 20)); for (int i = 0; i < 4; i++) c.d[i].l.preparar ((size_t) (sr * .012)); }
		limpiar ();
	}
	void limpiar ()
	{
		for (auto& c : _c) { c.l.limpiar (); c.f.limpiar (); for (auto& d : c.d) d.l.limpiar (); c.p[0] = c.p[1] = {}; }
		_d = -1; _hc = _lc = 0; _fase = _azar = _cuenta = 0;
	}
	void procesar (const float* const* in, float* const* out, int n, const Mandos& m)
	{
		if (m.hc != _hc || m.lc != _lc) { _hc = m.hc; _lc = m.lc; for (auto& c : _c) c.f.pon (_hc, _lc, _sr); }
		const double meta = std::clamp (m.muestras, 1., _c[0].l.maximo () - 1200);
		if (_d < 0) { _d = _d2 = meta; _r = m.realimentacion; _w = m.eco; _x = m.seco; _t = db (m.umbral_db); }
		const double ks = 1 - std::pow (.1, 1000 / (std::max (m.suavizado, .02) * _sr)), kr = 1 - std::exp (-1 / (.005 * _sr)), kv = 1 - std::exp (-1 / (.01 * _sr)), T = db (m.umbral_db);
		const double u = _sr / 48000;
		size_t D[4] = { (size_t) (95 * u + .5), (size_t) (288 * u + .5), (size_t) (324 * u + .5), (size_t) (480 * u + .5) };
		const double suma = 1188.72 * u;
		double p[2];
		const double mez = separar (m.separacion, p);
		for (int i = 0; i < n; i++) {
			// triángulo y escalones al azar, por el mismo suavizado que el tiempo
			_fase += m.lfo_hz / _sr;
			_fase -= std::floor (_fase);
			const double tri = _fase < .25 ? 4 * _fase : _fase < .75 ? 2 - 4 * _fase : 4 * _fase - 4;
			if (m.temblor_hz > 0 && (_cuenta += m.temblor_hz / _sr) >= 1) { _cuenta -= 1; _sem = _sem * 1664525u + 1013904223u; _azar = _sem / 2147483648. - 1; }
			_d += (meta + u * (250 * m.lfo * tri + (m.temblor_hz > 0 ? 200 * m.temblor * _azar : 0)) - _d) * ks;
			_d2 += (_d - _d2) * kr;
			_r += (m.realimentacion - _r) * kv; _w += (m.eco - _w) * kv; _x += (m.seco - _x) * kv; _t += (T - _t) * kv;
			_g += ((m.congela ? 1. : 0.) - _g) * kv;
			double d = _d2 - (m.difuso ? suma : 0);
			if (d < 1) d = 1;
			for (int c = 0; c < 2; c++) {
				Canal& q = _c[c];
				double v = q.l.lee_recta (d - 1);
				if (m.difuso) for (int k = 0; k < 4; k++) v = q.d[k].tic (v, D[k], .21);
				const double crudo = v;
				v = q.f.tic (v);
				double e = v;
				if (mez > 0) { e = q.p[1].tic (q.p[0].tic (v, p[c]), p[c]); e = v + (e - v) * mez; }
				// lo que vuelve a la cinta pasa por su recorte; congelada, la cinta gira tal cual
				const double z = std::clamp ((in[c][i] + _r * v) / _t, -1., 1.);
				q.l.mete ((float) ((1 - _g) * _t * (1.5 * z - .5 * z * z * z) + _g * crudo));
				out[c][i] = (float) (_x * in[c][i] + _w * e);
			}
		}
	}
private:
	struct Canal { Linea l; FiltroCinta f; Difusor d[4]; Pasatodo p[2]; } _c[2];
	double _sr = 48000, _d = -1, _d2 = 0, _hc = 0, _lc = 0, _r = 0, _w = 0, _x = 0, _t = 1, _g = 0, _fase = 0, _cuenta = 0, _azar = 0;
	uint32_t _sem = 20260;

	/** Dos pasatodos iguales por canal, cada vez más graves en uno y más agudos en el otro; medidos cada 5–15 %. Entran del todo en el 10 %. */
	double separar (double s, double* p) const
	{
		static const double S[] = { 0, .1, .2, .25, .35, .4, .45, .5, .65, .8, .9, 1 },
			G[] = { 484.5, 474, 443.3, 421.5, 368.5, 338.8, 308, 276.6, 186.6, 113.6, 76.9, 49.7 },
			A[] = { 484.5, 495.7, 529.9, 557.2, 636.5, 691.6, 759.5, 843, 1226, 1946, 2773.8, 4132.7 };
		const double a = std::fabs (s) / 100;
		int i = 0;
		while (i < 10 && a > S[i + 1]) i++;
		const double t = (a - S[i]) / (S[i + 1] - S[i]);
		auto coef = [&] (const double* v) { const double g = std::tan (PI * std::min (v[i] * std::pow (v[i + 1] / v[i], t), _sr * .4) / _sr); return (1 - g) / (1 + g); };
		p[s <= 0] = coef (A);
		p[s > 0] = coef (G);
		return std::min (a * 10, 1.);
	}
};

} // namespace ol
