// Los siete modelos del Compressor. Dan los dB que hay que bajar según el nivel de la señal que manda.
#pragma once
#include "dinamica.hpp"
#include "tablas_compresor.hpp"

namespace ol {

enum Modelo { PLATINUM, STUDIO_VCA, STUDIO_FET, CLASSIC_VCA, VINTAGE_VCA, VINTAGE_FET, OPTO };

struct Compresor {
	// Lo que ponen los mandos
	int modelo = PLATINUM;
	double umbral = -20, ratio = 2, rodilla = .7, ataque = 15, soltar = 50;
	bool automatico = true, rms = true;

	void preparar (double sr) { _sr = sr; _n.preparar (sr); limpiar (); }
	void limpiar () { _n.limpiar (); _g = 1; _s = _ms = _pico = _r = 0; _l = -200; }

	/** Con los mandos ya puestos, antes de cada bloque. */
	void ajustar ()
	{
		const double t = automatico && modelo != VINTAGE_VCA && modelo != VINTAGE_FET ? soltar / 2 : soltar;
		_a = paso (ataque * (modelo == VINTAGE_VCA || modelo == VINTAGE_FET ? 5.3 : 1) + (modelo == VINTAGE_FET ? .193 : 0), _sr); // el FET nunca baja de 84 µs
		_b = paso (t, _sr);
		_u = db (umbral);
		_K = lazo (ratio) * (modelo == VINTAGE_FET ? 1.53 : 1);
		_baja = 20 / (std::max (1., t) * .001 * _sr);
		_kms = std::exp (-1 / (.035 * _sr));
		_kp = std::exp (-1 / (.005 * _sr));
		_k1 = std::exp (-1 / (.0002 * _sr));
		_k2 = std::exp (-1 / (.0029 * _sr));
		const double q = ataque / std::max (1., t); // cuanto más lento el ataque frente a la caída, más abajo se queda
		_hueco = q < .05 ? .35 + q * 57 : q < .2 ? 3.2 + (q - .05) * 8.7 : q < 1 ? 4.5 + (q - .2) * 6.9 : std::min (14., 10 + (q - 1) * 1.33);
	}

	/** Ganancia lineal para el nivel x (lineal, positivo). */
	double tic (double x)
	{
		switch (modelo) {
		case PLATINUM: return suave (db (-rodilla_comp (a_db (_n.tic (x, rms)) - umbral, ratio, rodilla)));
		case STUDIO_VCA: case STUDIO_FET: return suave (db (-tabla (modelo - 1, a_db (x) - umbral)));
		case CLASSIC_VCA:
			_ms = _ms < 1e-12 ? x * x : x * x + (_ms - x * x) * _kms; // tras un silencio arranca en el primer nivel que llega
			return db (-tabla (2, 10 * std::log10 (2 * _ms + 1e-18) - umbral));
		case VINTAGE_VCA: case VINTAGE_FET: { // se mide la salida
			const double c = _K * std::max (0., x * _g / _u - 1);
			_s = c + (_s - c) * (c > _s ? _a : _b);
			return _g = db (-saturar (_s));
		}
		default: {
			_pico = std::max (x * _g, _pico * _kp);
			const double p = a_db (_pico) - umbral - _hueco;
			if (p > _l) _l = p + (_l - p) * _a;
			else _l = std::max (p, _l - _baja);
			const double c = opto (_l);
			_r = c + (_r - c) * (c > _r ? _k1 : _k2);
			return _g = db (-_r);
		}
		}
	}

	/** dB que baja un tono fijo de o dB sobre el umbral: para la gráfica y la ganancia automática. */
	double fijo (double o) const
	{
		if (modelo == PLATINUM) return rodilla_comp (o, ratio, rodilla);
		if (modelo <= CLASSIC_VCA) return tabla (modelo - 1, o);
		const double K = lazo (ratio) * (modelo == VINTAGE_FET ? 1.53 : 1);
		double a = 0, b = 80; // punto en que el lazo se queda quieto
		for (int i = 0; i < 40; i++) {
			const double m = (a + b) / 2, v = modelo == OPTO ? opto (o - m - .35) : saturar (K * std::max (0., db (o - m) - 1));
			(v > m ? a : b) = m;
		}
		return a;
	}
	/** Lo que sube la ganancia automática para un pico de d dBFS. */
	double automatica (double d) const
	{
		static const double M[7] = { 0, 0, 0, 3, 0, 0, -1.8 };
		if (modelo == PLATINUM && rms) { // en RMS cuenta con que la señal tiene menos nivel medio que pico
			const double s = 1 - 1 / std::max (1., ratio);
			return std::max (0., fijo (d - umbral) - s * (4.42 + .95 * s + .66 * s * s));
		}
		return fijo ((d - umbral) * (modelo == VINTAGE_FET ? .95 : 1) + M[modelo]);
	}

private:
	double _sr = 48000, _a = 0, _b = 0, _u = 1, _K = 0, _baja = 0, _kms = 0, _kp = 0, _k1 = 0, _k2 = 0, _hueco = 0;
	double _g = 1, _s = 0, _ms = 0, _pico = 0, _l = -200, _r = 0;
	Nivel _n;

	double suave (double r) { return _g = r + (_g - r) * (r < _g ? _a : _b); }
	double saturar (double s) const { return modelo == VINTAGE_FET ? 19.4 * (1 - std::exp (-s / 19.4)) : s; }
	double opto (double x) const
	{
		if (x <= 0) return 0;
		static const double R[4] = { 1, 1.5, 2, 3.9 }, A[4] = { 0, .13, .38, 1 }, B[4] = { .03, .0395, .048, 0 };
		int i = 0;
		while (i < 2 && ratio > R[i + 1]) i++;
		const double q = std::clamp ((ratio - R[i]) / (R[i + 1] - R[i]), 0., 1.);
		return .49 * (ratio - 1) * x * (A[i] + (A[i + 1] - A[i]) * q + (B[i] + (B[i + 1] - B[i]) * q) * x);
	}
	/** Fuerza del lazo de los Vintage. */
	static double lazo (double r)
	{
		static const double R[8] = { 1, 1.5, 2, 3.9, 8, 10, 20, 30 }, K[8] = { .001, .768, 2.59, 14.2, 50, 66, 163, 288 };
		if (r <= 1.5) return .768 * std::pow (std::max (0., r - 1) / .5, 1.75);
		int i = 1;
		while (i < 6 && r > R[i + 1]) i++;
		return K[i] * std::pow (K[i + 1] / K[i], std::log ((r - 1) / (R[i] - 1)) / std::log ((R[i + 1] - 1) / (R[i] - 1)));
	}
	double tabla (int m, double o) const
	{
		static const double S[7] = { 0, 1 - 1 / 1.5, .5, 1 - 1 / 3.9, .875, .95, 1 - 1 / 30. };
		if (o <= -20) return 0;
		const double s = 1 - 1 / std::max (1., ratio), f = (o + 20) / 2;
		const int i = std::min ((int) f, 29);
		int j = 0;
		while (j < 5 && s > S[j + 1]) j++;
		const double q = std::clamp ((s - S[j]) / (S[j + 1] - S[j]), 0., 1.);
		auto v = [&] (int n) { return n ? MODELOS[m][n - 1][i] + (MODELOS[m][n - 1][i + 1] - MODELOS[m][n - 1][i]) * (f - i) : 0; };
		const double y = std::max (0., v (j) + (v (j + 1) - v (j)) * q);
		return m == 1 ? std::min (y, 25.1) : y;
	}
};

} // namespace ol
