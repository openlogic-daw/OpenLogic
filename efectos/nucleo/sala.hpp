// Una sala: reflexiones que arrancan con la forma que se pida y una red de dieciséis líneas detrás.
// La caída, su color y el color del sonido se dan por separado, así que sirve para muchas reverberaciones.
#pragma once
#include "dsp.hpp"
#include "efecto.hpp"
#include <vector>

namespace ol {

/** Lo que distingue a una sala de otra. */
struct Carta {
	double previo;                  // ms hasta la primera reflexión
	double largo, difusion;         // tamaño de las líneas (1 = de 11 a 47 ms) y mezcla de los difusores, 0…0,75
	double graves, fg, agudos, fa;  // caída por debajo de fg y por encima de fa respecto a la del medio
	double ha, qa, ba, qb, b1;      // pasa-altos y pasa-bajos del sonido, y un pasa-bajos de un polo
	double fp, gp, qp, nivel;       // un realce y el nivel, en dB
	double junto;                   // parecido entre los dos canales, 0…1
	double propio;                  // cuánto se queda cada canal en su lado al principio, 0…1
	struct Golpe { double ms, oye, red; }; // cuándo, energía que se oye tal cual y energía que entra en la red
	std::vector<Golpe> golpes;
};

class Sala {
public:
	static constexpr int N = 16;
	void preparar (double sr)
	{
		_sr = sr;
		size_t n = 1;
		while (n < 1.3 * sr + 64) n <<= 1;
		for (auto& p : _pre) p.assign (n, 0.f);
		_mp = n - 1;
		n = 1;
		while (n < .25 * sr) n <<= 1;
		for (auto& l : _l) l.assign (n, 0.f);
		_ml = n - 1;
		n = 1;
		while (n < .05 * sr) n <<= 1;
		for (auto& d : _d) d.assign (n, 0.f);
		for (auto& c : _e) for (auto& d : c) d.assign (n, 0.f);
		_md = n - 1;
		limpiar ();
	}
	void limpiar ()
	{
		for (auto& p : _pre) std::fill (p.begin (), p.end (), 0.f);
		for (auto& l : _l) std::fill (l.begin (), l.end (), 0.f);
		for (auto& d : _d) std::fill (d.begin (), d.end (), 0.f);
		for (auto& c : _e) for (auto& d : c) std::fill (d.begin (), d.end (), 0.f);
		for (int i = 0; i < N; i++) _zg[i] = _za[i] = 0;
		for (auto& c : _z) for (double& v : c) v = 0;
		_p = 0;
	}
	/** t: segundos en caer 60 dB a media frecuencia. */
	void pon (const Carta& k, double t)
	{
		if (&k != _k) { _k = &k; tonos (); }
		if (t == _t) return;
		_t = t;
		auto polo = [&] (double f) { const double w = std::tan (PI * std::min (f, .49 * _sr) / _sr); return w / (1 + w); };
		const double G = polo (k.fg), A = polo (k.fa);
		_cg = G; _ca = A;
		for (int i = 0; i < N; i++) {
			const double d = (_n[i] + _nd[i]) / (_sr * std::max (.05, t)), m = std::pow (10, -3 * d);
			_g[i] = m;
			_gg[i] = std::pow (10, -3 * d * (1 / k.graves - 1)) - 1;
			_ga[i] = std::pow (10, -3 * d * (1 / k.agudos - 1));
		}
	}
	/** x entra y sale: solo lo que suena de la sala. */
	void tic (const double* x, double* y)
	{
		double e[2], s[2] = { 0, 0 }, r[2] = { 0, 0 }, v[N], f[2] = { 0, 0 };
		for (int c = 0; c < 2; c++) _pre[c][_p & _mp] = (float) x[c];
		for (const Golpe& g : _golpes) {
			const double a = _pre[0][(_p - g.n[0]) & _mp], b = _pre[1][(_p - g.n[1]) & _mp];
			e[0] = g.g[0] * (g.p * a + g.q * b); e[1] = g.g[1] * (g.p * b + g.q * a);
			f[0] += g.r * e[0]; f[1] += g.r * e[1];
			r[0] += g.d * e[0]; r[1] += g.d * e[1];
		}
		for (int c = 0; c < 2; c++) {
			for (int j = 0; j < 3; j++) f[c] = pasa (_e[c][j], _ne[c][j], f[c], _k->difusion * .9);
		}
		for (int i = 0; i < N; i++) {
			double q = _l[i][(_p - _n[i]) & _ml];
			double lo = _za[i] + _ca * (q - _za[i]);
			_za[i] = 2 * lo - _za[i];
			q = lo + _ga[i] * (q - lo);
			lo = _zg[i] + _cg * (q - _zg[i]);
			_zg[i] = 2 * lo - _zg[i];
			q = (q + _gg[i] * lo) * _g[i];
			v[i] = pasa (_d[i], _nd[i], q, _k->difusion);
			s[0] += (MI >> i & 1 ? -.25 : .25) * v[i];
			s[1] += (MD >> i & 1 ? -.25 : .25) * v[i];
		}
		for (int h = 1; h < N; h <<= 1) for (int i = 0; i < N; i++) if (!(i & h)) { const double a = v[i], b = v[i | h]; v[i] = a + b; v[i | h] = a - b; }
		for (int i = 0; i < N; i++) _l[i][_p & _ml] = (float) (.25 * v[i] + (EI >> i & 1 ? -.25 : .25) * f[0] + (ED >> i & 1 ? -.25 : .25) * f[1] + 1e-20);
		_p++;
		const double a = r[0] + s[0], b = r[1] + s[1];
		y[0] = color (_z[0], _ma * a + _mb * b);
		y[1] = color (_z[1], _ma * b + _mb * a);
	}

private:
	static constexpr unsigned MI = 0x5a3c, MD = 0x936a, EI = 0x3655, ED = 0xc2e9;
	struct Golpe { size_t n[2]; double g[2], p, q, d, r; };
	const Carta* _k = nullptr;
	double _sr = 48000, _t = -1, _g[N] = {}, _gg[N] = {}, _ga[N] = {}, _cg = 0, _ca = 1, _zg[N] = {}, _za[N] = {}, _ma = 1, _mb = 0;
	std::vector<float> _pre[2], _l[N], _d[N], _e[2][3];
	size_t _p = 0, _mp = 0, _ml = 0, _md = 0, _n[N] = {}, _nd[N] = {}, _ne[2][3] = {};
	std::vector<Golpe> _golpes;
	double _z[2][8] = {}, _ah = 0, _kh = 1, _al = 0, _kl = 1, _c1 = 0, _ap = 0, _kp = 1, _gp = 0, _nivel = 1;

	double pasa (std::vector<float>& d, size_t n, double x, double g)
	{
		const double z = d[(_p - n) & _md], u = x + g * z;
		d[_p & _md] = (float) (u + 1e-20);
		return z - g * u;
	}
	static double azar (unsigned& s) { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.; }
	void tonos ()
	{
		static const int LARGO[N] = { 541, 653, 769, 887, 1009, 1117, 1213, 1327, 1433, 1543, 1657, 1787, 1913, 2029, 2141, 2251 }, DIFUSOR[N] = { 89, 131, 163, 197, 113, 223, 149, 251, 173, 101, 211, 139, 239, 181, 269, 157 }, ENTRADA[2][3] = { { 61, 137, 307 }, { 71, 127, 331 } };
		const Carta& k = *_k;
		for (int i = 0; i < N; i++) _n[i] = std::min (_ml - 1, (size_t) std::lround (LARGO[i] * k.largo * _sr / 48000)), _nd[i] = std::min (_md - 1, (size_t) std::lround (DIFUSOR[i] * std::min (k.largo, 2.5) * _sr / 48000));
		for (int c = 0; c < 2; c++) for (int j = 0; j < 3; j++) _ne[c][j] = (size_t) std::lround (ENTRADA[c][j] * _sr / 48000);
		_golpes.clear ();
		unsigned s = 7;
		for (size_t i = 0; i < k.golpes.size (); i++) {
			Golpe g;
			const double paso = i + 1 < k.golpes.size () ? k.golpes[i + 1].ms - k.golpes[i].ms : 10;
			for (int c = 0; c < 2; c++) {
				g.n[c] = (size_t) ((k.previo + k.golpes[i].ms + (i ? .8 * paso * azar (s) : c * .1)) * .001 * _sr);
				g.g[c] = azar (s) < .5 ? -1 : 1;
			}
			g.d = std::sqrt (k.golpes[i].oye); g.r = std::sqrt (k.golpes[i].red);
			const double q = .5 * (1 - k.propio) * std::min (1., i * .5 + .5), n = std::hypot (1 - q, q);
			g.p = (1 - q) / n; g.q = (azar (s) < .5 ? -1 : 1) * q / n;
			if (i == 0) g.q = q / n;
			_golpes.push_back (g);
		}
		const double a = .5 * std::asin (std::clamp (k.junto, 0., .999));
		_ma = std::cos (a); _mb = std::sin (a);
		auto tg = [&] (double f) { return std::tan (PI * std::min (f, .49 * _sr) / _sr); };
		_ah = k.ha > 0 ? tg (k.ha) : 0; _kh = 1 / k.qa; _al = tg (k.ba); _kl = 1 / k.qb; _c1 = tg (k.b1); _ap = tg (k.fp); _kp = 1 / k.qp; _gp = db (k.gp) - 1; _nivel = db (k.nivel);
		_t = -1;
	}
	double color (double* z, double x) const
	{
		auto dos = [] (double* s, double v, double g, double k, double& lo, double& ba, double& hi) { hi = (v - (g + k) * s[0] - s[1]) / (1 + g * (g + k)); ba = g * hi + s[0]; lo = g * ba + s[1]; s[0] = g * hi + ba; s[1] = g * ba + lo; };
		double lo, ba, hi;
		x *= _nivel;
		if (_ah > 0) { dos (z, x, _ah, _kh, lo, ba, hi); x = hi; }
		dos (z + 2, x, _al, _kl, lo, ba, hi); x = lo;
		dos (z + 4, x, _ap, _kp, lo, ba, hi); x += _gp * _kp * ba;
		const double v = (x - z[6]) * _c1 / (1 + _c1), l = v + z[6];
		z[6] = l + v;
		return l;
	}
};

} // namespace ol
