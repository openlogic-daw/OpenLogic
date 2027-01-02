// Convolución por bloques para filtros largos y espectro para dibujar.
#pragma once
#include "dsp.hpp"
#include "efecto.hpp"

namespace ol {

using Complejo = std::complex<double>;

inline void fft (std::vector<Complejo>& a, bool inversa)
{
	const size_t n = a.size ();
	for (size_t i = 1, j = 0; i < n; i++) {
		size_t b = n >> 1;
		for (; j & b; b >>= 1) j ^= b;
		j ^= b;
		if (i < j) std::swap (a[i], a[j]);
	}
	static thread_local std::vector<Complejo> tabla[32]; // giros de cada medida
	int m = 0;
	while ((size_t) 1 << m < n) m++;
	std::vector<Complejo>& w = tabla[m];
	if (w.size () != n / 2) { w.resize (n / 2); for (size_t k = 0; k < n / 2; k++) w[k] = std::polar (1., -2 * PI * k / n); }
	for (size_t l = 2; l <= n; l <<= 1) {
		const size_t p = n / l;
		for (size_t i = 0; i < n; i += l) for (size_t k = 0; k < l / 2; k++) {
			const Complejo t = inversa ? std::conj (w[k * p]) : w[k * p], q = a[i + k + l / 2], u = a[i + k];
			const Complejo v (q.real () * t.real () - q.imag () * t.imag (), q.real () * t.imag () + q.imag () * t.real ());
			a[i + k] = u + v; a[i + k + l / 2] = u - v;
		}
	}
	if (inversa) for (auto& x : a) x /= (double) n;
}

/** Dos canales, cada uno con su FIR. Al cambiar un FIR se pasa del viejo al nuevo en 20 ms. Retardo propio: B muestras. */
class Conv {
public:
	static constexpr int B = 128;
	void preparar (int largo, double sr)
	{
		_partes = (largo + B - 1) / B;
		_paso = (float) (B / (.02 * sr));
		for (int c = 0; c < 2; c++) { for (auto& f : _c[c].fir) f.assign ((size_t) _partes * 2 * B, {}); _c[c].hist.assign ((size_t) _partes * 2 * B, {}); _c[c].listo = false; }
		limpiar ();
	}
	void limpiar ()
	{
		for (auto& c : _c) { std::fill (c.hist.begin (), c.hist.end (), std::complex<float> ()); memset (c.ent, 0, sizeof c.ent); memset (c.sal, 0, sizeof c.sal); c.mezcla = 1; }
		_pos = _turno = 0;
	}
	/** Falso mientras el cambio anterior no ha terminado. */
	bool libre (int c) const { return _c[c].mezcla >= 1; }
	void poner (int c, const std::vector<double>& h)
	{
		Canal& k = _c[c];
		if (k.listo) { k.cual ^= 1; k.mezcla = 0; }
		std::vector<Complejo> p (2 * B);
		for (int q = 0; q < _partes; q++) {
			for (int i = 0; i < 2 * B; i++) p[i] = i < B && (size_t) (q * B + i) < h.size () ? h[q * B + i] : 0;
			fft (p, false);
			for (int i = 0; i < 2 * B; i++) k.fir[k.cual][(size_t) q * 2 * B + i] = std::complex<float> (p[i]);
		}
		k.listo = true;
	}
	/** Una muestra de cada canal; al completar un bloque se calcula el siguiente. */
	void tic (const float in[2], float out[2])
	{
		for (int c = 0; c < 2; c++) { _c[c].ent[B + _pos] = in[c]; out[c] = _c[c].sal[_pos]; }
		if (++_pos == B) { _pos = 0; for (auto& c : _c) bloque (c); _turno = (_turno + 1) % _partes; }
	}

private:
	struct Canal {
		std::vector<std::complex<float>> fir[2], hist;
		float ent[2 * B], sal[B], mezcla = 1;
		int cual = 0;
		bool listo = false;
	} _c[2];
	int _partes = 1, _pos = 0, _turno = 0;
	float _paso = 1;
	std::vector<Complejo> _t;

	void bloque (Canal& c)
	{
		_t.resize (2 * B);
		for (int i = 0; i < 2 * B; i++) _t[i] = c.ent[i];
		memmove (c.ent, c.ent + B, sizeof (float) * B);
		fft (_t, false);
		for (int i = 0; i < 2 * B; i++) c.hist[(size_t) _turno * 2 * B + i] = std::complex<float> (_t[i]);
		const float a = c.mezcla, d = std::min (1.f, a + _paso);
		std::fill_n (c.sal, B, 0.f);
		for (int v = 0; v < (a < 1 ? 2 : 1); v++) {
			const auto& f = c.fir[c.cual ^ v];
			float re[2 * B] = {}, im[2 * B] = {};
			for (int q = 0; q < _partes; q++) {
				const float *x = (const float*) &c.hist[(size_t) ((_turno - q + _partes) % _partes) * 2 * B], *h = (const float*) &f[(size_t) q * 2 * B];
				for (int i = 0; i <= B; i++) { re[i] += x[2 * i] * h[2 * i] - x[2 * i + 1] * h[2 * i + 1]; im[i] += x[2 * i] * h[2 * i + 1] + x[2 * i + 1] * h[2 * i]; }
			}
			for (int i = 0; i <= B; i++) { _t[i] = Complejo (re[i], im[i]); if (i && i < B) _t[2 * B - i] = Complejo (re[i], -im[i]); }
			fft (_t, true);
			for (int i = 0; i < B; i++) c.sal[i] += (float) _t[B + i].real () * (a < 1 ? (v ? 1 - (a + (d - a) * i / B) : a + (d - a) * i / B) : 1);
		}
		c.mezcla = d;
	}
};

/** Retardo fijo de dos canales. */
class Retardo {
public:
	void preparar (int n) { _v.assign ((size_t) 2 * std::max (n, 1), 0.f); _i = 0; }
	void limpiar () { std::fill (_v.begin (), _v.end (), 0.f); }
	void tic (const float in[2], float out[2])
	{
		for (int c = 0; c < 2; c++) { float& x = _v[2 * _i + c]; out[c] = x; x = in[c]; }
		if (2 * ++_i >= _v.size ()) _i = 0;
	}
private:
	std::vector<float> _v;
	size_t _i = 0;
};

/** El sonido deja aquí sus muestras; la ventana saca de ellas el espectro en dB, con caída constante. */
class Espectro {
public:
	static constexpr int N = 4096, P = 240; // puntos entre 20 Hz y 20 kHz
	Espectro () { std::fill_n (db, P, -200.f); }
	void meter (float l, float r) { const uint32_t i = _n.load (std::memory_order_relaxed); _v[i % N].store ((l + r) / 2, std::memory_order_relaxed); _n.store (i + 1, std::memory_order_release); }
	float db[P];
	double techo = 20000; // frecuencia del último punto
	double hz (double i) const { return 20 * std::pow (techo / 20, i / (P - 1)); }

	/** Llamar una vez por dibujo. seg: lo que ha pasado desde el anterior. */
	void calcular (double sr, double caida, double seg)
	{
		const uint32_t n = _n.load (std::memory_order_acquire);
		const float baja = (float) (caida * seg);
		if (n == _visto) { for (float& x : db) x = std::max (x - baja, -200.f); return; }
		_visto = n;
		std::vector<Complejo> a (N);
		for (int i = 0; i < N; i++) a[i] = _v[(n + i) % N].load (std::memory_order_relaxed) * (.5 - .5 * std::cos (2 * PI * i / N));
		fft (a, false);
		std::vector<float> m (N / 2);
		for (int i = 0; i < N / 2; i++) m[i] = (float) (std::abs (a[i]) * 4 / N);
		for (int p = 0; p < P; p++) {
			const double x0 = hz (p - .5) * N / sr, x1 = hz (p + .5) * N / sr;
			float g = 0;
			if (x1 - x0 > 1) for (int i = (int) std::ceil (x0); i <= x1 && i < N / 2; i++) g = std::max (g, m[i]);
			else { const double x = std::min (hz (p) * N / sr, N / 2 - 2.); const int i = (int) x; g = (float) (m[i] + (m[i + 1] - m[i]) * (x - i)); }
			db[p] = std::max ((float) a_db (g), db[p] - baja);
		}
	}
private:
	std::atomic<float> _v[N] = {};
	std::atomic<uint32_t> _n { 0 };
	uint32_t _visto = 0;
};

} // namespace ol
