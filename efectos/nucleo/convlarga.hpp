// Convolución estéreo de varios segundos: bloques de 128 al principio y de 4096 en la cola, con su trabajo
// repartido para que ningún bloque pese más que otro. Cada respuesta se prepara fuera del hilo de audio.
#pragma once
#include "conv.hpp"
#include <memory>

namespace ol {

class ConvLarga {
public:
	static constexpr int B = 128, B2 = 4096, TURNOS = B2 / B, CAB = 2 * B2; // retardo propio: B muestras
	using Cf = std::complex<float>;

	/** Una respuesta ya en frecuencias. */
	struct Ir {
		int ph = 0, pt = 0;
		std::vector<Cf> h[2], t[2];
		Ir* sig = nullptr;
	};
	static std::unique_ptr<Ir> hacer (const std::vector<float>* v)
	{
		auto r = std::make_unique<Ir> ();
		const int n = (int) v[0].size ();
		r->ph = (std::min (n, CAB) + B - 1) / B;
		r->pt = (std::max (n - CAB, 0) + B2 - 1) / B2;
		std::vector<Complejo> p;
		auto parte = [&] (int desde, int b, Cf* a, Cf* z) { // los dos canales en una sola transformada
			p.assign (2 * b, {});
			for (int i = 0; i < b && desde + i < n; i++) p[i] = Complejo (v[0][desde + i], v[1][desde + i]);
			fft (p, false);
			separa (p, b, a, z);
		};
		for (int c = 0; c < 2; c++) { r->h[c].resize ((size_t) r->ph * (B + 1)); r->t[c].resize ((size_t) r->pt * (B2 + 1)); }
		for (int q = 0; q < r->ph; q++) parte (q * B, B, &r->h[0][(size_t) q * (B + 1)], &r->h[1][(size_t) q * (B + 1)]);
		for (int q = 0; q < r->pt; q++) parte (CAB + q * B2, B2, &r->t[0][(size_t) q * (B2 + 1)], &r->t[1][(size_t) q * (B2 + 1)]);
		return r;
	}

	~ConvLarga () { delete _nuevo.exchange (nullptr); tirar (); delete _v[0]; delete _v[1]; }
	void preparar (size_t largo)
	{
		_pt = (int) (largo / B2) + 2;
		for (int c = 0; c < 2; c++) { _xh[c].assign ((size_t) (CAB / B) * (B + 1), {}); _xt[c].assign ((size_t) _pt * (B2 + 1), {}); }
		_ent.assign (2 * B2, {});
		_previo.assign (2 * B2, {});
		_t.reserve (2 * B2);
		for (auto& v : _ac) for (auto& a : v) a.assign (B2 + 1, Cf ());
		limpiar ();
	}
	void limpiar ()
	{
		for (int c = 0; c < 2; c++) {
			std::fill (_xh[c].begin (), _xh[c].end (), Cf ()); std::fill (_xt[c].begin (), _xt[c].end (), Cf ());
			for (auto& v : _cola) for (auto& b : v) b[c].assign (B2, 0.f);
			std::fill_n (_sal[c], B, 0.f);
		}
		std::fill (_ent.begin (), _ent.end (), Complejo ());
		std::fill (_previo.begin (), _previo.end (), Complejo ());
		std::fill_n (_corto, 2 * B, Complejo ());
		_pos = _turno = _nt = 0;
		_nh = 0;
		if (Ir* n = _nuevo.exchange (nullptr)) { soltar (_v[0]); _v[0] = n; }
		if (_v[1]) { soltar (_v[1]); _v[1] = nullptr; }
		_pasa = false;
	}
	/** Entrega otra respuesta: suena en uno o dos bloques largos, fundida con la anterior. */
	void poner (std::unique_ptr<Ir> r) { delete _nuevo.exchange (r.release ()); tirar (); }

	void tic (const float in[2], float out[2])
	{
		_corto[B + _pos] = Complejo (in[0], in[1]);
		_ent[(size_t) B2 + _turno * B + _pos] = _corto[B + _pos];
		out[0] = _sal[0][_pos]; out[1] = _sal[1][_pos];
		if (++_pos == B) { _pos = 0; bloque (); }
	}

private:
	std::atomic<Ir*> _nuevo { nullptr }, _basura { nullptr };
	Ir* _v[2] = {};                    // la que suena y la que entra
	std::vector<Cf> _xh[2], _xt[2];    // lo que ha entrado, en frecuencias
	std::vector<Complejo> _ent, _t;
	Complejo _corto[2 * B];
	std::vector<float> _cola[2][2][2]; // [voz][suena / se prepara][canal]
	std::vector<Cf> _ac[2][2];
	float _sal[2][B] = {};
	int _pos = 0, _turno = 0, _pt = 1, _nt = 0, _nh = 0, _cual = 0;
	bool _pasa = false;                // fundiendo de _v[0] a _v[1] en este bloque largo

	static void separa (const std::vector<Complejo>& p, int b, Cf* a, Cf* z)
	{
		for (int i = 0; i <= b; i++) {
			const Complejo u = p[i & (2 * b - 1)], w = std::conj (p[(2 * b - i) & (2 * b - 1)]), s = .5 * (u + w), d = .5 * (u - w);
			a[i] = Cf (s); z[i] = Cf ((float) d.imag (), (float) -d.real ());
		}
	}
	static void junta (std::vector<Complejo>& p, int b, const Cf* a, const Cf* z)
	{
		p.resize (2 * b);
		for (int i = 0; i <= b; i++) {
			const Complejo x (a[i]), y (z[i]);
			p[i & (2 * b - 1)] = Complejo (x.real () - y.imag (), x.imag () + y.real ());
			if (i && i < b) p[2 * b - i] = Complejo (x.real () + y.imag (), y.real () - x.imag ());
		}
	}
	static void suma (Cf* y, const Cf* x, const Cf* h, int n)
	{
		float* o = (float*) y; const float *a = (const float*) x, *b = (const float*) h;
		for (int i = 0; i < n; i++) { o[2 * i] += a[2 * i] * b[2 * i] - a[2 * i + 1] * b[2 * i + 1]; o[2 * i + 1] += a[2 * i] * b[2 * i + 1] + a[2 * i + 1] * b[2 * i]; }
	}
	void soltar (Ir* r)
	{
		if (!r) return;
		r->sig = _basura.load ();
		while (!_basura.compare_exchange_weak (r->sig, r)) {}
	}
	void tirar () { for (Ir* r = _basura.exchange (nullptr); r;) { Ir* s = r->sig; delete r; r = s; } }

	void bloque ()
	{
		constexpr int PH = CAB / B, M = B + 1, M2 = B2 + 1;
		// parte corta
		_t.assign (_corto, _corto + 2 * B);
		memmove (_corto, _corto + B, sizeof (Complejo) * B);
		fft (_t, false);
		separa (_t, B, &_xh[0][(size_t) _nh * M], &_xh[1][(size_t) _nh * M]);
		std::fill_n (_sal[0], B, 0.f); std::fill_n (_sal[1], B, 0.f);
		for (int v = 0; v < (_pasa ? 2 : 1); v++) {
			const Ir* r = _v[v];
			if (!r) continue;
			Cf y[2][M] = {};
			for (int c = 0; c < 2; c++) for (int q = 0; q < r->ph; q++) suma (y[c], &_xh[c][(size_t) ((_nh - q + PH) % PH) * M], &r->h[c][(size_t) q * M], M);
			junta (_t, B, y[0], y[1]);
			fft (_t, true);
			for (int i = 0; i < B; i++) {
				const float k = (float) (_turno * B + i) / B2, g = _pasa ? (v ? k : 1 - k) : 1;
				_sal[0][i] += g * ((float) _t[B + i].real () + _cola[v][_cual][0][_turno * B + i]);
				_sal[1][i] += g * ((float) _t[B + i].imag () + _cola[v][_cual][1][_turno * B + i]);
			}
		}
		_nh = (_nh + 1) % PH;
		// parte larga: lo que sonará en el bloque siguiente, con lo que había entrado hasta el principio de este
		const int voces = _v[1] ? 2 : 1;
		if (_turno == 0) {
			_t.assign (_previo.begin (), _previo.end ());
			fft (_t, false);
			separa (_t, B2, &_xt[0][(size_t) _nt * M2], &_xt[1][(size_t) _nt * M2]);
			for (auto& v : _ac) for (auto& a : v) a.assign (M2, Cf ());
		} else if (_turno < TURNOS - 2) {
			for (int v = 0; v < voces; v++) if (const Ir* r = _v[v]) {
				const int p = std::min (r->pt, _pt);
				for (int q = p * (_turno - 1) / (TURNOS - 3); q < p * _turno / (TURNOS - 3); q++)
					for (int c = 0; c < 2; c++) suma (_ac[v][c].data (), &_xt[c][(size_t) ((_nt - q + _pt) % _pt) * M2], &r->t[c][(size_t) q * M2], M2);
			}
		} else if (const int v = _turno - (TURNOS - 2); v < voces) {
			junta (_t, B2, _ac[v][0].data (), _ac[v][1].data ());
			fft (_t, true);
			for (int i = 0; i < B2; i++) { _cola[v][_cual ^ 1][0][i] = (float) _t[B2 + i].real (); _cola[v][_cual ^ 1][1][i] = (float) _t[B2 + i].imag (); }
		}
		if (++_turno < TURNOS) return;
		_turno = 0;
		_cual ^= 1;
		_nt = (_nt + 1) % _pt;
		_previo = _ent;
		std::copy (_ent.begin () + B2, _ent.end (), _ent.begin ());
		if (_pasa) { // terminó el cambio: la nueva es la única
			soltar (_v[0]);
			_v[0] = _v[1]; _v[1] = nullptr;
			for (int c = 0; c < 2; c++) std::swap (_cola[0][_cual][c], _cola[1][_cual][c]);
			_pasa = false;
		} else if (_v[1]) _pasa = true;
		if (!_v[1] && _nuevo.load () && !_pasa) _v[1] = _nuevo.exchange (nullptr);
	}
	std::vector<Complejo> _previo;
};

} // namespace ol
