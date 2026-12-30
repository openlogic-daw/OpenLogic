// Motor de los tres Vintage EQ.
// La curva del ecualizador y el reparto en tres bandas van juntos en tres FIR. Cada banda suma una
// parte limpia y otra que satura; esta pasa por un sobremuestreo x2 con un filtro muy corto, que le
// quita algo de agudos (medido en Logic: 11 coeficientes). Con Phase en Natural los FIR siguen la
// respuesta analógica; en Linear, solo su módulo.
#pragma once
#include "efecto.hpp"
#include "dsp.hpp"
#include "tablas_vintage.hpp"

namespace ol::vintage {

using C = std::complex<double>;

inline C raiz (const Raiz& r, C s) { return r.q ? s * s + s * (r.f / r.q) + r.f * r.f : s + r.f; }
inline C respuesta (const Curva& c, C s)
{
	C z = c.k;
	for (auto& r : c.ceros) z *= raiz (r, s);
	for (auto& r : c.polos) z /= raiz (r, s);
	return z;
}
/** Curva para una posición intermedia. m son las medidas de recorte en las posiciones u[0..n-1] (0 es plano).
 *  Se interpola (1 - H) / (1 + H), que en estos circuitos crece casi en línea recta con el mando;
 *  el realce es la inversa exacta del recorte. */
inline C desvio (const Curva* m, const double* u, int n, double x, C s)
{
	const double a = std::fabs (x);
	C t = 0;
	for (int i = 0; i < n; i++) {
		double p = a / u[i];
		for (int j = 0; j < n; j++) if (j != i) p *= (a - u[j]) / (u[i] - u[j]);
		if (p) { const C h = respuesta (m[i], s); t += p * (1. - h) / (1. + h); }
	}
	return x > 0 ? -t : t;
}
inline C ganancia (C desvio) { return (1. - desvio) / (1. + desvio); }
inline C intermedia (const Curva* m, const double* u, int n, double x, C s) { return ganancia (desvio (m, u, n, x, s)); }
/** Interpola una tabla de pares (x, y) por tramos rectos. */
inline double tabla (const std::vector<std::pair<double, double>>& t, double x)
{
	if (x <= t.front ().first) return t.front ().second;
	for (size_t i = 1; i < t.size (); i++) if (x <= t[i].first) return t[i - 1].second + (t[i].second - t[i - 1].second) * (x - t[i - 1].first) / (t[i].first - t[i - 1].first);
	return t.back ().second;
}

inline void fft (std::vector<C>& a, bool inversa)
{
	const size_t n = a.size ();
	for (size_t i = 1, j = 0; i < n; i++) {
		size_t b = n >> 1;
		for (; j & b; b >>= 1) j ^= b;
		j ^= b;
		if (i < j) std::swap (a[i], a[j]);
	}
	for (size_t l = 2; l <= n; l <<= 1) {
		std::vector<C> w (l / 2);
		for (size_t k = 0; k < l / 2; k++) w[k] = std::polar (1., (inversa ? 2 : -2) * PI * k / l);
		for (size_t i = 0; i < n; i += l) for (size_t k = 0; k < l / 2; k++) { C u = a[i + k], v = a[i + k + l / 2] * w[k]; a[i + k] = u + v; a[i + k + l / 2] = u - v; }
	}
	if (inversa) for (auto& x : a) x /= (double) n;
}

/** Saturación de una banda: una parte limpia y otra que satura; Drive cambia el reparto y, desde 5, el empuje. */
struct Banda { double limpio, sucio, empuje; };
struct Forma { int tipo; double p, q; };
struct Modelo {
	double f1, f2, media[2]; // cortes y ganancia de la banda media en Natural y en Linear
	Forma forma[3];
	std::vector<double> drives;
	std::vector<Banda> banda[3];

	Banda en (int k, double d) const
	{
		const int n = drives.size (), medio = std::find (drives.begin (), drives.end (), 5.) - drives.begin (), a = d <= 1 ? 0 : d <= 5 ? 1 : medio, b = d <= 1 ? 1 : d <= 5 ? medio : n - 1; // por tramos: en 1 y en 5 cambia el paso
		Banda r = { 0, 0, 0 };
		for (int i = a; i <= b; i++) {
			double p = 1;
			for (int j = a; j <= b; j++) if (j != i) p *= (d - drives[j]) / (drives[i] - drives[j]);
			r.limpio += p * banda[k][i].limpio; r.sucio += p * banda[k][i].sucio; r.empuje += p * banda[k][i].empuje;
		}
		return r;
	}
	/** Solo la parte que satura. */
	double satura (int k, const Banda& b, double x) const
	{
		const Forma& f = forma[k];
		double u = b.empuje * x;
		if (f.tipo == 0) { // Silky: seno, con algo de segundo armónico
			return b.sucio * (std::sin (u) + f.p * (1 - std::cos (u)));
		}
		if (f.tipo == 1) { // Punchy: parábola hasta el tope
			u = std::max (u, -1 / f.p);
			return b.sucio * std::min (2 * u + f.p * u * u, 1.);
		}
		if (f.tipo == 3) return b.sucio * x;
		auto sp = [] (double v) { return v > 30 ? v : v < -30 ? 0. : std::log1p (std::exp (v)); }; // Smooth: recta hasta el tope arriba, codo redondo abajo
		return b.sucio * std::min (1., u + (sp (-f.p * (u + f.q)) - sp (-f.p * f.q)) / f.p);
	}
};
inline const Modelo& modelo (int i)
{
	static const Modelo m[3] = {
		{ 250, 810, { 1.3451, 1.068 }, { { 0, .3388, 0 }, { 0, -.0247, 0 }, { 0, -.0244, 0 } }, { 0, 1, 2.5, 5, 6, 8, 9.5, 11 }, {
			{ { .9223, .0445, 1.6665 }, { .8735, .0777, 1.6664 }, { .7972, .1294, 1.6664 }, { .6615, .2205, 1.6664 }, { .5913, .2538, 1.7857 }, { .3897, .2948, 2.4004 }, { .2087, .3101, 2.9948 }, { 0, .315, 3.7376 } },
			{ { .8459, .1335, 1.1449 }, { .7982, .1814, 1.1452 }, { .7234, .2563, 1.1446 }, { .5913, .3869, 1.1455 }, { .5247, .4279, 1.23 }, { .3566, .4445, 1.6885 }, { .1954, .4511, 2.1162 }, { .0004, .4522, 2.6375 } },
			{ { .9145, .1152, .9916 }, { .8616, .1755, .9916 }, { .781, .2675, .9916 }, { .6323, .4348, .9916 }, { .5567, .4917, 1.0633 }, { .3594, .5342, 1.4512 }, { .2014, .5289, 1.8433 }, { .0005, .5269, 2.3108 } } } },
		{ 370, 3600, { 1.0352, .9999 }, { { 1, 1, 0 }, { 1, 2.1772, 0 }, { 3, 0, 0 } }, { 0, 1, 3, 5, 6, 7, 8, 9, 11 }, {
			{ { .9226, .0046, 1 }, { .8736, .0401, 1 }, { .7706, .1141, 1 }, { .6609, .1925, 1 }, { .6092, .2265, 1.0698 }, { .5306, .247, 1.24 }, { .4234, .2606, 1.4374 }, { .3076, .2686, 1.6661 }, { .0487, .2716, 2.2388 } },
			{ { .9225, .0057, .8036 }, { .8735, .0498, .8036 }, { .7706, .142, .8036 }, { .6608, .2395, .8036 }, { .6086, .2824, .859 }, { .5309, .3071, .997 }, { .4234, .3243, 1.1551 }, { .3076, .3343, 1.3387 }, { .0485, .3381, 1.7986 } },
			{ { .9226, .0092, 1 }, { .8736, .0799, 1 }, { .7706, .2277, 1 }, { .6609, .3838, 1 }, { .6092, .4833, 1 }, { .5306, .6110, 1 }, { .4234, .7471, 1 }, { .3076, .8925, 1 }, { .0487, 1.2125, 1 } } } },
		{ 150, 370, { 1.4281, .8977 }, { { 2, 3.9629, 1.0045 }, { 2, .2045, 0 }, { 2, 1.41, 1.082 } }, { 0, 1, 2.5, 5, 6, 8, 11 }, {
			{ { .9226, 0, 1.5681 }, { .851, .0553, 1.5681 }, { .7393, .1413, 1.5681 }, { .5412, .293, 1.5681 }, { .462, .3368, 1.6775 }, { .2979, .3591, 2.2539 }, { .0002, .353, 3.5104 } },
			{ { 1.0006, 0, 5.1974 }, { .9229, .0355, 5.1974 }, { .8018, .0908, 5.1973 }, { .587, .1884, 5.1972 }, { .5012, .2165, 5.5588 }, { .323, .231, 7.4502 }, { .0002, .227, 11.5355 } },
			{ { .9226, .0205, 2.9219 }, { .9253, .0562, 2.9219 }, { .8206, .1116, 2.9219 }, { .6348, .2096, 2.922 }, { .5612, .2371, 3.1232 }, { .4124, .2473, 4.1345 }, { .1425, .2269, 6.4606 } } } },
	};
	return m[std::clamp (i, 0, 2)];
}

class Motor {
public:
	static constexpr int B = 64, PRE = 64, T = 5; // bloque, margen antes del impulso, retardo del sobremuestreo
	using Curvas = std::function<C (C)>; // recibe jf, en Hz

	void preparar (double sr)
	{
		_sr = sr;
		_n = 4096;
		while (_n < 4096 * sr / 50000) _n *= 2;
		_partes = _n / B;
		for (auto& f : _fir) { f.re.assign ((size_t) 3 * _n * 2, 0); f.im.assign ((size_t) 3 * _n * 2, 0); }
		_xr.assign ((size_t) _n * 2, 0); _xi.assign ((size_t) _n * 2, 0);
		_listo = false;
		limpiar ();
	}
	void limpiar ()
	{
		std::fill (_xr.begin (), _xr.end (), 0.f); std::fill (_xi.begin (), _xi.end (), 0.f);
		_pos = _turno = _fase = 0;
		memset (_ent, 0, sizeof _ent); memset (_sal, 0, sizeof _sal); memset (_x, 0, sizeof _x); memset (_e, 0, sizeof _e); memset (_o, 0, sizeof _o);
		_mezcla = 1;
	}
	int latencia (bool lineal) const { return B + T + (lineal ? _n / 2 : PRE); }

	/** clave resume los mandos que cambian los FIR; solo se recalculan si cambia. */
	void procesar (const float* const* in, float* const* out, int n, const std::vector<double>& clave, const Curvas& eq, int mod, bool lineal, double drive, double volumen)
	{
		_nueva = clave; _nueva.push_back (mod); _nueva.push_back (lineal);
		const Modelo& m = modelo (mod);
		if (!_listo) { _drive = drive; _vol = volumen; }
		for (int i = 0; i < n; i++) {
			if (_pos == 0) {
				const double k = 1 - std::exp (-B / (.01 * _sr));
				_drive += (drive - _drive) * k; _vol += (volumen - _vol) * k;
				if (std::fabs (_drive - drive) < 1e-4) _drive = drive;
				if (std::fabs (_vol - volumen) < 1e-6) _vol = volumen;
				for (int b = 0; b < 3; b++) _b[b] = m.en (b, _drive);
			}
			for (int c = 0; c < 2; c++) {
				_ent[B + _pos][c] = in[c][i];
				// _x: las 11 últimas muestras de cada banda; _e y _o: lo saturado en ellas y a medio camino
				static constexpr double H[3] = { .59003, -.10423, .0142 };
				double *e = _e[c], *o = _o[c], y = 0;
				memmove (e, e + 1, sizeof (double) * 3); memmove (o, o + 1, sizeof (double) * 5);
				e[3] = o[5] = 0;
				for (int b = 0; b < 3; b++) {
					double* x = _x[c][b];
					memmove (x, x + 1, sizeof (double) * T);
					x[T] = _sal[b][_pos][c];
					y += _b[b].limpio * x[0];
					e[3] += m.satura (b, _b[b], x[T - 2]);
					o[5] += m.satura (b, _b[b], H[0] * (x[2] + x[3]) + H[1] * (x[1] + x[4]) + H[2] * (x[0] + x[5]));
				}
				y += .5 * (e[0] + H[0] * (o[2] + o[3]) + H[1] * (o[1] + o[4]) + H[2] * (o[0] + o[5]));
				out[c][i] = (float) (y * _vol);
			}
			if (++_pos == B) { _pos = 0; bloque (eq, m, lineal); }
		}
	}
	/** Respuesta del ecualizador sin saturar, para dibujarla. */
	double sr () const { return _sr; }

private:
	struct Juego { std::vector<float> re, im; };
	double _sr = 48000, _drive = 0, _vol = 1;
	int _n = 4096, _partes = 64, _pos = 0, _turno = 0, _fase = 0;
	float _mezcla = 1;
	bool _listo = false;
	std::vector<double> _clave, _nueva;
	Juego _fir[2];
	std::vector<float> _xr, _xi;
	Banda _b[3];
	float _ent[2 * B][2], _sal[3][B][2];
	double _x[2][3][T + 1], _e[2][4], _o[2][6];

	void calcular (Juego& j, const Curvas& eq, const Modelo& m, bool lineal)
	{
		std::vector<C> H[3];
		for (auto& h : H) h.resize (_n);
		const int ret = lineal ? _n / 2 : PRE;
		for (int i = 0; i <= _n / 2; i++) {
			const double f = i * _sr / _n;
			const C s (0, f), e = eq (s);
			C h[3];
			auto den = [&] (double fc) { C x = s / fc, y = 1. + std::sqrt (2.) * x + x * x; return y * y; };
			auto p4 = [&] (double fc) { double r = f / fc; return r * r * r * r; };
			h[0] = 1. / den (m.f1); h[1] = p4 (m.f1) * m.media[lineal] / (den (m.f1) * den (m.f2)); h[2] = p4 (m.f2) / den (m.f2);
			for (int b = 0; b < 3; b++) {
				C z = h[b] * e;
				if (lineal) z = std::abs (z);
				z *= std::polar (1., -2 * PI * i * ret / _n);
				if (i == _n / 2) z = z.real ();
				H[b][i] = z;
				if (i && i < _n / 2) H[b][_n - i] = std::conj (z);
			}
		}
		std::vector<C> p (2 * B);
		for (int b = 0; b < 3; b++) {
			fft (H[b], true);
			for (int q = 0; q < _partes; q++) {
				for (int i = 0; i < 2 * B; i++) p[i] = i < B ? H[b][q * B + i].real () : 0;
				fft (p, false);
				float *r = &j.re[((size_t) b * _partes + q) * 2 * B], *im = &j.im[((size_t) b * _partes + q) * 2 * B];
				for (int i = 0; i < 2 * B; i++) { r[i] = (float) p[i].real (); im[i] = (float) p[i].imag (); }
			}
		}
	}
	void convolucion (const Juego& j, int b, float* yr, float* yi) const
	{
		std::fill_n (yr, 2 * B, 0.f); std::fill_n (yi, 2 * B, 0.f);
		for (int q = 0; q < _partes; q++) {
			const size_t x = (size_t) ((_turno - q + _partes) % _partes) * 2 * B, h = ((size_t) b * _partes + q) * 2 * B;
			const float *xr = &_xr[x], *xi = &_xi[x], *hr = &j.re[h], *hi = &j.im[h];
			for (int i = 0; i < 2 * B; i++) { yr[i] += xr[i] * hr[i] - xi[i] * hi[i]; yi[i] += xr[i] * hi[i] + xi[i] * hr[i]; }
		}
	}
	void bloque (const Curvas& eq, const Modelo& m, bool lineal)
	{
		if (!_listo || (_mezcla >= 1 && _nueva != _clave)) {
			_fase ^= 1;
			calcular (_fir[_fase], eq, m, lineal);
			_mezcla = _listo ? 0 : 1;
			_listo = true;
			_clave = _nueva;
		}
		std::vector<C>& z = _tmp;
		z.resize (2 * B);
		for (int i = 0; i < 2 * B; i++) z[i] = C (_ent[i][0], _ent[i][1]);
		memmove (_ent[0], _ent[B], sizeof (float) * 2 * B);
		fft (z, false);
		for (int i = 0; i < 2 * B; i++) { _xr[(size_t) _turno * 2 * B + i] = (float) z[i].real (); _xi[(size_t) _turno * 2 * B + i] = (float) z[i].imag (); }
		const float paso = (float) (B / (.02 * _sr)), a = _mezcla, d = std::min (1.f, a + paso);
		float yr[2 * B], yi[2 * B];
		for (int b = 0; b < 3; b++) {
			for (int v = 0; v < (a < 1 ? 2 : 1); v++) {
				convolucion (_fir[_fase ^ v], b, yr, yi);
				for (int i = 0; i < 2 * B; i++) z[i] = C (yr[i], yi[i]);
				fft (z, true);
				for (int i = 0; i < B; i++) {
					const float k = a < 1 ? (v ? 1 - (a + (d - a) * i / B) : a + (d - a) * i / B) : 1;
					const float l = (float) z[B + i].real () * k, r = (float) z[B + i].imag () * k;
					if (v) { _sal[b][i][0] += l; _sal[b][i][1] += r; } else { _sal[b][i][0] = l; _sal[b][i][1] = r; }
				}
			}
		}
		_mezcla = d;
		_turno = (_turno + 1) % _partes;
	}
	std::vector<C> _tmp;
};

} // namespace ol::vintage
