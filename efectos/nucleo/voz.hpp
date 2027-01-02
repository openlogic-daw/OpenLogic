// Voz: busca el periodo de lo que suena y lo vuelve a montar con granos de dos periodos, a otro tono y con otros formantes.
#pragma once
#include "dsp.hpp"
#include <algorithm>
#include <cmath>
#include <vector>

namespace ol {

/** Periodo de una señal por parecido consigo misma. Mira cada 128 muestras (a 48 kHz) y recuerda lo que vio. */
class Oido {
public:
	static constexpr int PASADO = 128;
	struct Dato { double t = 0; float parecido = 0; bool voz = false; }; // t: periodo en muestras

	void preparar (double sr, double grave = 50, double agudo = 780)
	{
		_d = std::max (1, (int) std::lround (sr / 12000));
		_paso = std::max (16, (int) std::lround (sr / 375));
		_lmin = sr / agudo;
		_lmax = sr / grave;
		_w = (int) std::lround (sr * 1024 / 48000);
		size_t n = 1;
		while (n < (size_t) (_w + 2 * _lmax + 64)) n <<= 1;
		_x.assign (n, 0.f);
		_y.assign (n, 0.f);
		_m = n - 1;
		limpiar ();
	}
	void limpiar ()
	{
		std::fill (_x.begin (), _x.end (), 0.f);
		std::fill (_y.begin (), _y.end (), 0.f);
		_n = 0;
		_cuenta = 0;
		_voz = false;
		for (auto& h : _h) h = {};
		_i = 0;
	}
	/** Devuelve cierto cuando acaba de mirar. */
	bool entra (float x)
	{
		_x[++_n & _m] = x;
		if (_n % _d == 0) {
			float s = 0;
			for (int i = 0; i < _d; i++) s += _x[(_n - i) & _m];
			_y[(_n / _d) & _m] = s / _d;
		}
		if (++_cuenta < _paso) return false;
		_cuenta = 0;
		_h[++_i % PASADO] = mira ();
		return true;
	}
	const Dato& ahora () const { return _h[_i % PASADO]; }
	/** Lo visto hace n muestras. */
	const Dato& hace (double n) const { return _h[casilla (n)]; }
	/** Casilla de lo visto hace n muestras, y la última: para guardar al lado otras cuentas. */
	size_t casilla (double n) const { return (_i - (size_t) std::clamp ((n - _cuenta) / _paso + .5, 0., std::min<double> (PASADO - 1, (double) _i))) % PASADO; }
	size_t casilla () const { return _i % PASADO; }
	int paso () const { return _paso; }
	/** Cuánto va por detrás de la entrada el centro de lo que mira. */
	double atraso () const { return _w * .875 + _d; }

private:
	std::vector<float> _x, _y;
	size_t _m = 0, _n = 0, _i = 0;
	int _d = 4, _paso = 128, _w = 1024, _cuenta = 0;
	double _lmin = 61, _lmax = 960;
	bool _voz = false;
	Dato _h[PASADO];
	std::vector<float> _r, _a, _b;

	Dato mira ()
	{
		const int w = _w / _d, l0 = std::max (2, (int) (_lmin / _d) - 1), l1 = (int) (_lmax / _d) + 2, n = w + l1 + 1;
		_a.resize (n);
		_r.assign (l1 + 1, 0.f);
		const size_t p = _n / _d;
		for (int i = 0; i < n; i++) _a[i] = _y[(p - i) & _m];
		// la ventana se reparte a los dos lados del centro, así el retraso no depende del periodo
		double e0 = 0;
		for (int i = 0; i < w; i++) e0 += _a[i] * _a[i];
		Dato q;
		if (e0 / w < 1e-11) { _voz = false; return q; }
		double e1 = 0;
		for (int i = 0; i < w; i++) e1 += _a[i + 1] * _a[i + 1];
		float alto = 0;
		for (int l = 1; l <= l1; l++) {
			double s = 0;
			const float *a = _a.data (), *b = a + l;
			float s0 = 0, s1 = 0, s2 = 0, s3 = 0;
			int i = 0;
			for (; i + 4 <= w; i += 4) { s0 += a[i] * b[i]; s1 += a[i + 1] * b[i + 1]; s2 += a[i + 2] * b[i + 2]; s3 += a[i + 3] * b[i + 3]; }
			for (; i < w; i++) s0 += a[i] * b[i];
			s = s0 + s1 + s2 + s3;
			_r[l] = (float) (s / std::sqrt (e0 * std::max (e1, 1e-12)));
			e1 += _a[w + l] * _a[w + l] - _a[l] * _a[l];
		}
		int l = l0;
		for (int i = l0; i < l1; i++)
			if (_r[i] > _r[i - 1] && _r[i] >= _r[i + 1]) alto = std::max (alto, _r[i]);
		if (alto <= 0) { _voz = false; return q; }
		for (; l < l1; l++)
			if (_r[l] > _r[l - 1] && _r[l] >= _r[l + 1] && _r[l] > .9f * alto) break;
		if (l >= l1) { _voz = false; return q; }
		// afinar a toda velocidad
		const int c = l * _d, k = 2 * _d;
		double mejor = -1, v[3] = { 0, 0, 0 };
		int cual = c;
		std::vector<float>& r = _b;
		r.assign (2 * k + 1, 0.f);
		for (int j = -k; j <= k; j++) {
			const int L = c + j;
			if (L < 2) continue;
			double s = 0, a = 1e-12, b = 1e-12;
			for (int i = 0; i < _w; i++) {
				const double x = _x[(_n - i) & _m], y = _x[(_n - i - L) & _m];
				s += x * y; a += x * x; b += y * y;
			}
			r[j + k] = (float) (s / std::sqrt (a * b));
			if (r[j + k] > mejor) { mejor = r[j + k]; cual = j + k; }
		}
		double f = 0;
		if (cual > 0 && cual < 2 * k) {
			v[0] = r[cual - 1]; v[1] = r[cual]; v[2] = r[cual + 1];
			const double den = v[0] - 2 * v[1] + v[2];
			if (den < -1e-12) f = std::clamp (.5 * (v[0] - v[2]) / den, -.5, .5);
		}
		q.t = c + cual - k + f;
		q.parecido = (float) mejor;
		_voz = mejor > (_voz ? .4 : .55) && q.t >= _lmin * .97 && q.t <= _lmax * 1.03;
		q.voz = _voz;
		return q;
	}
};

/** Montaje de granos de dos canales con las mismas marcas. Los centros van cada periodo nuevo y cada uno toma la marca de entrada más cercana. */
class Montaje {
public:
	void preparar (double sr, int retraso)
	{
		_d = retraso;
		size_t n = 1;
		while (n < (size_t) (sr * .35)) n <<= 1;
		for (auto& v : _x) v.assign (n, 0.f);
		for (auto& v : _y) v.assign (n, 0.f);
		_m = n - 1;
		limpiar ();
	}
	void limpiar ()
	{
		for (auto& v : _x) std::fill (v.begin (), v.end (), 0.f);
		for (auto& v : _y) std::fill (v.begin (), v.end (), 0.f);
		_n = 4 * (int64_t) _d;
		_c = _n - _d;
		_s = _c;
		_lejos = 0;
	}
	void entra (double l, double r)
	{
		_n++;
		_x[0][_n & _m] = (float) l;
		_x[1][_n & _m] = (float) r;
	}
	/** Cuánto falta para la salida desde el próximo centro. */
	double centro () const { return _c; }
	double ahora () const { return (double) _n; }
	bool toca (double largo) const { return _c <= (double) (_n - _d) + largo + 1; }
	/** Un grano: periodo de entrada t, periodo de salida nuevo, formantes f. quieto: la marca es el propio centro. igual: sigue a la distancia que llevaba. */
	void grano (double t, double nuevo, double f, bool quieto, bool igual = false)
	{
		if (quieto) { _s = _c; _suelta = true; }
		else if (igual) {
			_s = _c + _lejos;
			_suelta = true;
		} else {
			cuadra (t);
			while (_s + t <= _c + .25 * t) _s += t;
			while (_s > _c + .25 * t) _s -= t;
		}
		_lejos = std::round (_s - _c);
		double s = _s;
		while (s + t > (double) _n - 2) s -= t;
		const double h = t / f;
		const int64_t a = (int64_t) std::ceil (std::max (_c - h, (double) (_n - _d))), b = (int64_t) std::floor (_c + h);
		// coseno del hann por giro
		const double w = PI / h;
		double co = std::cos (w * ((double) a - _c)), si = std::sin (w * ((double) a - _c));
		const double cw = std::cos (w), sw = std::sin (w);
		for (int64_t n = a; n <= b; n++) {
			const double g = .5 + .5 * co, p = s + f * ((double) n - _c);
			const int64_t i = (int64_t) std::floor (p);
			const float q = (float) (p - (double) i);
			for (int c = 0; c < 2; c++) {
				const float* x = _x[c].data ();
				const float x1 = x[i & _m], x2 = x[(i + 1) & _m];
				float y;
				if (f == 1) y = x1 + q * (x2 - x1);
				else {
					const float x0 = x[(i - 1) & _m], x3 = x[(i + 2) & _m];
					y = x1 + .5f * q * (x2 - x0 + q * (2 * x0 - 5 * x1 + 4 * x2 - x3 + q * (3 * (x1 - x2) + x3 - x0)));
				}
				_y[c][n & _m] += (float) (g * y);
			}
			const double k = co * cw - si * sw;
			si = si * cw + co * sw;
			co = k;
		}
		_c += nuevo;
	}
	void sale (double* y)
	{
		const size_t p = (size_t) (_n - _d) & _m;
		for (int c = 0; c < 2; c++) { y[c] = _y[c][p]; _y[c][p] = 0; }
	}
	/** La entrada sin tocar, con el mismo retraso. */
	double seco (int c, int antes = 0) const { return _x[c][(_n - _d + antes) & _m]; }

private:
	std::vector<float> _x[2], _y[2];
	size_t _m = 0;
	int64_t _n = 0;
	int _d = 1536;
	double _c = 0, _s = 0, _lejos = 0;
	bool _suelta = true;

	/** Lleva la marca al golpe de energía del periodo: de una vez al empezar la voz, poco a poco después. */
	void cuadra (double t)
	{
		while (_s + t <= _c + .25 * t) _s += t;
		while (_s > _c + .25 * t || _s + .5 * t > (double) _n - 2) _s -= t;
		const int h = (int) (t / 2);
		const int64_t m = std::llround (_s);
		const double w = 2 * PI / t, cw = std::cos (w), sw = std::sin (w);
		double co = std::cos (-w * h), si = std::sin (-w * h), e = 1e-20, a = 0, b = 0;
		for (int j = -h; j < h; j++) {
			const double l = _x[0][(m + j) & _m], r = _x[1][(m + j) & _m], z = l * l + r * r;
			e += z; a += z * co; b += z * si;
			const double k = co * cw - si * sw;
			si = si * cw + co * sw;
			co = k;
		}
		if (std::hypot (a, b) < .15 * e) { _suelta = false; return; }
		double d = std::atan2 (b, a) / (2 * PI) - .04;
		d -= std::round (d);
		_s += d * t * (_suelta ? 1 : .15);
		_suelta = false;
	}
};

} // namespace ol
