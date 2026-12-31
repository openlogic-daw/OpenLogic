// Seguimiento de la altura: busca el retardo en que la señal más se parece a sí misma.
#pragma once
#include "dsp.hpp"

namespace ol {

/** Diferencia media acumulada (YIN) sobre la señal diezmada, y ajuste fino a la frecuencia entera. */
class Tono {
public:
	double hz = 0;      // la última altura segura; 0 si aún no ha habido ninguna
	bool seguro = false; // si ahora mismo hay altura
	/** ventana: milisegundos que compara; más larga, más firme y más lenta. */
	void preparar (double sr, double ventana = 12.5)
	{
		_sr = sr; _ms = ventana;
		_d = std::max (1, (int) std::lround (sr / 12000));
		_w = (int) (ventana * .001 * sr / _d);
		_t = (int) (sr / 38 / _d) + 2;
		_paso = std::max (16, (int) (sr / 750));
		_x.assign ((size_t) (_w + _t + 4) * _d + 64, 0);
		_y.assign (_w + _t + 4, 0);
		_e.assign (_t + 2, 0);
		_k = 1 - std::exp (-2 * PI * 3000 / sr);
		limpiar ();
	}
	void ventana (double ms) { if (ms != _ms) { _ms = ms; preparar (_sr, ms); } }
	void limpiar () { std::fill (_x.begin (), _x.end (), 0.f); _p = 0; _c = 0; _a = _b = 0; hz = 0; seguro = false; }
	void tic (double x)
	{
		_a += (x - _a) * _k; _b += (_a - _b) * _k;
		_x[_p] = (float) _b;
		if (++_p >= (int) _x.size ()) _p = 0;
		if (++_c >= _paso) { _c = 0; busca (); }
	}

private:
	double _sr = 48000, _k = 1, _a = 0, _b = 0, _ms = 0;
	int _d = 4, _w = 0, _t = 0, _paso = 64, _p = 0, _c = 0;
	std::vector<float> _x, _y, _e;

	/** Hace i muestras. */
	float hace (int i) const { int k = _p - 1 - i; if (k < 0) k += (int) _x.size (); return _x[k]; }
	void busca ()
	{
		const int n = _w + _t + 2;
		double en = 0;
		for (int i = 0; i < n; i++) _y[i] = hace (i * _d);
		double fin = 0;
		for (int i = 0; i < _w; i++) { en += _y[i] * _y[i]; if (i == _w / 4) fin = en; }
		seguro = false;
		if (en / _w < 1e-10 || fin < .05 * en) return; // silencio, o se acaba de cortar: vale la última
		double s = 0;
		const float* y = _y.data ();
		for (int t = 1; t <= _t; t++) {
			float d = 0;
			const float* z = y + t;
			for (int i = 0; i < _w; i++) { const float q = y[i] - z[i]; d += q * q; }
			s += d;
			_e[t] = (float) (s > 0 ? d * t / s : 1);
		}
		int m = 0;
		for (int t = 2; t < _t && !m; t++) if (_e[t] < .12f && _e[t] <= _e[t + 1]) m = t;
		if (!m) { // sin parecido claro, el mejor si vale
			int q = 2;
			for (int t = 2; t < _t; t++) if (_e[t] < _e[q]) q = t;
			if (_e[q] < .3f && q > 2 && q < _t - 1) m = q;
		}
		if (!m) return;
		// ajuste fino
		const int c = m * _d, W = _w * _d, a = std::max (2, c - _d - 1), b = std::min (c + _d + 1, (_t + 1) * _d);
		double dif[80];
		int q = a;
		const int N = std::min (79, b - a);
		for (int k = 0; k <= N; k++) {
			double d = 0;
			for (int i = 0; i < W; i++) { const double u = hace (i) - hace (i + a + k); d += u * u; }
			dif[k] = d;
			if (d < dif[q - a]) q = a + k;
		}
		double f = q;
		if (q > a && q < a + N) {
			const double l = dif[q - a - 1], o = dif[q - a], r = dif[q - a + 1], z = l - 2 * o + r;
			if (z > 0) f += std::clamp (.5 * (l - r) / z, -.5, .5);
		}
		hz = _sr / f;
		seguro = true;
	}
};

} // namespace ol
