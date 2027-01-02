// La sala de ChromaVerb: un bloque de reflexiones y, detrás, una red de dieciséis líneas. Cada parte tiene
// su color, su nivel y su reparto entre los canales; las dos se estiran con el tamaño.
#pragma once
#include "dsp.hpp"
#include "efecto.hpp"
#include <vector>

namespace ol {

/** Color de una parte: pasa-altos, pasa-bajos, un polo y un realce, con su nivel en dB. */
struct Tinte { double ha, qa, ba, qb, b1, fp, gp, qp, nivel; };

/** Lo que distingue a un tipo de sala de otro. */
struct Croma {
	Tinte pronto, tarde;
	double junto, cruce;           // de lo temprano: parecido entre canales y lo que pasa al otro lado
	double caida;                  // segundos reales por segundo de Decay
	double t0, u, p, salto, w, nivel; // lo tardío: entra en t0 con dos subidas, de u y w ms, la segunda «salto» ms después; dB por ms
	struct Golpe { double ms, e; };
	std::vector<Golpe> golpes;     // lo temprano: cuándo y qué parte de su energía
};

inline const std::vector<Croma>& cromas ();

/** Ratio de la caída según lo que suman los nodos: 6 por octava hacia arriba y 26,8 por entero hacia abajo. */
inline double razon_de (double v) { return std::max (.02, 1 + v / (v > 0 ? 6 : 26.8)); }
inline double nodo_de (double r) { return (r - 1) * (r > 1 ? 6 : 26.8); }

class SalaCroma {
public:
	static constexpr int N = 16, TROZO = 64;
	struct Mandos {
		int tipo = 0;
		double previo = 0, caida = 1;                     // ms, s
		double ataque = 0, tamano = .5, densidad = .6, distancia = .5, reparto = .5;
		double hondo = 0, ritmo = .7, suave = 0;
		int fuente = 1;                                   // 0 seno, 1 escalones, 2 ruido
		bool hiela = false;
		double f[4] = { 300, 500, 2000, 4000 }, r[4] = { 1, 1, 1, 1 }, q[4] = { 1, .71, .71, 1 };
	};

	void preparar (double sr)
	{
		_sr = sr;
		size_t n = 1;
		while (n < 4.2 * sr) n <<= 1;
		for (auto& p : _pre) p.assign (n, 0.f);
		_mp = n - 1;
		n = 1;
		while (n < .16 * sr) n <<= 1;
		for (auto& l : _l) l.assign (n, 0.f);
		_ml = n - 1;
		n = 1;
		while (n < .02 * sr) n <<= 1;
		for (auto& d : _d) d.assign (n, 0.f);
		for (auto& c : _e) for (auto& d : c) d.assign (n, 0.f);
		_md = n - 1;
		_ya = false;
		limpiar ();
	}
	void limpiar ()
	{
		for (auto& p : _pre) std::fill (p.begin (), p.end (), 0.f);
		vacia ();
		_p = 0;
		_mezcla = 1;
	}

	/** Suma a y la sala de n muestras, n ≤ TROZO. */
	void trozo (const Mandos& m, const float* const* x, double (*y)[TROZO], int n)
	{
		for (int c = 0; c < 2; c++) for (int i = 0; i < n; i++) _pre[c][(_p + i) & _mp] = x[c][i];
		// Otro tipo: se apaga, se vacía y vuelve
		const bool otro = !_ya || m.tipo != _tipo;
		if (!_ya || (otro && _vela <= 0)) {
			_tipo = m.tipo;
			_k = &cromas ()[_tipo];
			if (_ya) vacia ();
			ponte (_cp, _k->pronto, false);
			ponte (_ct, _k->tarde, true);
			_clave[0] = -1e9;
			_mezcla = 1;
			_kd[0] = -1;
			largos (m);
			for (int i = 0; i < N; i++) _len[i] = _meta[i];
		}
		const double vela = otro && _ya && m.tipo != _tipo ? 0 : 1;
		const double clave[5] = { m.previo, m.ataque, m.tamano, m.densidad, m.caida };
		if (_mezcla >= 1 && !std::equal (clave, clave + 5, _clave)) {
			const bool nueva = _clave[0] < -1e8;
			std::copy (clave, clave + 5, _clave);
			_viejo.swap (_toma);
			largos (m);
			tomas (m);
			_mezcla = nueva ? 1 : 0;
		}
		caidas (m);

		double e[2][TROZO] = {}, r[2][TROZO] = {};
		suma (_toma, e, r, n);
		if (_mezcla < 1) {
			double e0[2][TROZO] = {}, r0[2][TROZO] = {};
			suma (_viejo, e0, r0, n);
			for (int i = 0; i < n; i++) {
				_mezcla = std::min (1., _mezcla + 1 / (.03 * _sr));
				for (int c = 0; c < 2; c++) { e[c][i] = e0[c][i] + _mezcla * (e[c][i] - e0[c][i]); r[c][i] = r0[c][i] + _mezcla * (r[c][i] - r0[c][i]); }
			}
		}

		// Ganancias medidas: cuánto queda de cada parte según la distancia y el reparto
		auto tabla = [] (const double* t, double v) { const double k = std::clamp (v, 0., 1.) * 4; const int i = std::min (3, (int) k); return t[i] + (t[i + 1] - t[i]) * (k - i); };
		static const double CERCA[5] = { 2.26, 1.586, 1, .506, .12 }, LEJOS[3][5] = { { .105, .55, 1, 1.15, 1.4 }, { .28, .62, 1, 1.05, 1.1 }, { .28, .62, 1, 1.25, 1.75 } };
		const bool otra = _tipo == 3 || _tipo == 7 || _tipo == 8 || (_tipo >= 10 && _tipo <= 12); // la otra familia de salas
		const double o2 = std::log2 (std::max (.05, m.caida) / 2); // octavas de Decay desde 2 s
		const double gp = tabla (CERCA, m.distancia) * std::min (1., 2 * (1 - m.reparto)) * (_tipo ? db (-6.3 * std::pow (m.ataque, 2.2)) : 1);
		const double gt = tabla (LEJOS[otra ? 2 : _tipo > 0], m.distancia) * std::min (1., 2 * m.reparto) * db ((otra ? 0 : (m.tamano - .5) * (m.tamano > .5 ? 4 : 2)) + m.ataque - (m.caida < 2 ? 2.2 * o2 : _tipo != 2 ? .5 * o2 : std::min (1.2 * o2, 1.2 + .6 * o2)));
		const double brillo = db ((m.distancia - .5) * 6) - 1, k1 = 1 - std::exp (-1 / (.01 * _sr)), kl = 1 - std::exp (-1 / (.05 * _sr)), ks = std::tan (PI * std::min (6000 / _sr, .49)), cs = ks / (1 + ks);
		if (!_ya) { _gp = gp; _gt = gt; _vela = 1; }
		_ya = true;

		// Vaivén de las líneas
		// medido: la profundidad crece deprisa al principio, y el seno lento mueve más que el rápido
		const double fuerza = m.fuente == 0 ? std::clamp (1.1 * std::pow (2 / std::max (m.ritmo, .05), .6), 1.1, 3.2) : m.fuente == 1 ? 1.55 : 3.2;
		const double hondo = (1 - std::exp (-3.5 * m.hondo)) / .97 * fuerza * HONDO * _sr, paso = m.ritmo / _sr;
		const double kv = 1 - std::exp (-1 / (_sr * (.0015 + m.suave * m.suave * .5 / std::max (m.ritmo, .1))));
		const bool mueve = hondo > 1e-6 || _vivo > 1e-3;
		_vivo = hondo > 1e-6 ? 1 : _vivo * .97;
		const double dif = _dif, entra = m.hiela ? 0 : 1;

		for (int i = 0; i < n; i++) {
			double f[2], s[2] = { 0, 0 }, v[N];
			_abre += k1 * (entra - _abre);
			for (int c = 0; c < 2; c++) {
				f[c] = _abre * r[c][i];
				for (int j = 0; j < 4; j++) f[c] = pasa (_e[c][j], _ne[c][j], f[c], dif);
			}
			if (mueve) vaiven (m, hondo, paso, kv);
			for (int j = 0; j < N; j++) {
				double d = _len[j] += kl * (_meta[j] - _len[j]);
				if (std::fabs (_meta[j] - d) < .002) d = _len[j] = _meta[j];
				if (mueve) d += _vv[j];
				double q;
				const int k = (int) d;
				const double t = d - k;
				if (t < 1e-9) q = _l[j][(_p - k) & _ml];
				else { // cúbica de cuatro puntos
					const double a = _l[j][(_p - k + 1) & _ml], b = _l[j][(_p - k) & _ml], c = _l[j][(_p - k - 1) & _ml], g = _l[j][(_p - k - 2) & _ml];
					q = b + .5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - g + t * (3 * (b - c) + g - a)));
				}
				if (!m.hiela) {
					q *= _g[j];
					for (int z = 0; z < 4; z++) if (_hay[z]) q = _amor[j][z].tic (q, 0);
				}
				v[j] = pasa (_d[j], _nd[j], q, .6);
				// se oye desde un punto de la línea antes del final: así la cola no tarda en llegar
				const double o = _oye[j] + (_len[j] - _meta[j]) * SITIO[j];
				const int ko = (int) o;
				double w = _l[j][(_p - ko) & _ml];
				if (o - ko > 1e-9) w += (o - ko) * (_l[j][(_p - ko - 1) & _ml] - w);
				if (!m.hiela) w *= _go[j];
				s[0] += (MI >> j & 1 ? -.25 : .25) * w;
				s[1] += (MD >> j & 1 ? -.25 : .25) * w;
			}
			for (int h = 1; h < N; h <<= 1) for (int j = 0; j < N; j++) if (!(j & h)) { const double a = v[j], b = v[j | h]; v[j] = a + b; v[j | h] = a - b; }
			for (int j = 0; j < N; j++) _l[j][_p & _ml] = (float) (.25 * v[j] + (EI >> j & 1 ? -.25 : .25) * f[0] + (ED >> j & 1 ? -.25 : .25) * f[1] + 1e-20);
			_p++;
			_gp += k1 * (gp - _gp);
			_gt += k1 * (gt - _gt);
			_vela = std::clamp (_vela + (vela > 0 ? 1 : -1) / (.012 * _sr), 0., 1.);
			for (int c = 0; c < 2; c++) {
				double t = _ct.tic (c, _red * s[c]);
				const double h = (t - _zs[c]) * cs, l = h + _zs[c];
				_zs[c] = l + h;
				t += brillo * (t - l);
				y[c][i] = _vela * (_gp * _cp.tic (c, e[c][i]) + _gt * t);
			}
		}
	}

private:
	static constexpr unsigned MI = 0x5a3c, MD = 0x936a, EI = 0x3655, ED = 0xc2e9;
	static constexpr double HONDO = .00035; // segundos de vaivén con la profundidad al máximo
	struct Toma { size_t n[2]; double g[2][2]; bool red; };
	struct Color_ {
		double ah = 0, kh = 1, al = 0, kl = 1, c1 = 0, ap = 0, kp = 1, gp = 0, nivel = 1, z[2][7] = {};
		static void dos (double* s, double v, double g, double k, double& lo, double& ba, double& hi) { hi = (v - (g + k) * s[0] - s[1]) / (1 + g * (g + k)); ba = g * hi + s[0]; lo = g * ba + s[1]; s[0] = g * hi + ba; s[1] = g * ba + lo; }
		double tic (int c, double x)
		{
			double lo, ba, hi, *q = z[c];
			x *= nivel;
			dos (q, x, ah, kh, lo, ba, hi); x = hi;
			dos (q + 2, x, al, kl, lo, ba, hi); x = lo;
			dos (q + 4, x, ap, kp, lo, ba, hi); x += gp * kp * ba;
			const double v = (x - q[6]) * c1 / (1 + c1), l = v + q[6];
			q[6] = l + v;
			return l;
		}
	};

	double _sr = 48000;
	bool _ya = false, _hay[4] = {};
	int _tipo = 0;
	const Croma* _k = nullptr;
	std::vector<float> _pre[2], _l[N], _d[N], _e[2][4];
	size_t _p = 0, _mp = 0, _ml = 0, _md = 0, _nd[N] = {}, _ne[2][4] = {};
	static constexpr double SITIO[N] = { .31, .12, .47, .22, .08, .39, .17, .52, .26, .06, .43, .14, .35, .2, .1, .28 };
	double _len[N] = {}, _meta[N] = {}, _g[N] = {}, _oye[N] = {}, _go[N] = {}, _vv[N] = {}, _va[N] = {}, _vb[N] = {}, _fase = 0, _vivo = 0;
	std::vector<Toma> _toma, _viejo;
	double _clave[5] = {}, _kd[14] = {}, _mezcla = 1, _vela = 1, _gp = 1, _gt = 1, _abre = 1, _dif = .6, _red = 1, _zs[2] = {};
	Biquad _amor[N][4];
	Color_ _cp, _ct;
	unsigned _azar = 77;

	void vacia ()
	{
		for (auto& l : _l) std::fill (l.begin (), l.end (), 0.f);
		for (auto& d : _d) std::fill (d.begin (), d.end (), 0.f);
		for (auto& c : _e) for (auto& d : c) std::fill (d.begin (), d.end (), 0.f);
		for (auto& l : _amor) for (auto& b : l) b.limpiar ();
		for (Color_* k : { &_cp, &_ct }) for (auto& c : k->z) for (double& v : c) v = 0;
		_zs[0] = _zs[1] = 0;
	}
	double pasa (std::vector<float>& d, size_t n, double x, double g)
	{
		const double z = d[(_p - n) & _md], u = x + g * z;
		d[_p & _md] = (float) (u + 1e-20);
		return z - g * u;
	}
	static double azar (unsigned& s) { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.; }

	void ponte (Color_& c, const Tinte& k, bool al_medio)
	{
		auto tg = [&] (double f) { return std::tan (PI * std::min (f, .49 * _sr) / _sr); };
		c.ah = tg (k.ha); c.kh = 1 / k.qa; c.al = tg (k.ba); c.kl = 1 / k.qb; c.c1 = tg (k.b1); c.ap = tg (k.fp); c.kp = 1 / k.qp; c.gp = db (k.gp) - 1;
		c.nivel = db (k.nivel);
		if (!al_medio) return;
		// el nivel de lo tardío se da entre 500 y 2200 Hz: el color, ahí, no lo cambia
		double s = 0;
		int n = 0;
		for (double f = 500; f < 2250; f *= 1.1, n++) {
			const double w = tg (f);
			auto H = [&] (double w0, double kk, int t) { const double a = w / w0, re = 1 - a * a, im = kk * a, m = 1 / (re * re + im * im); return t == 0 ? a * a * a * a * m : t == 1 ? m : 0; };
			const double a = w / c.ap, re = 1 - a * a, im = c.kp * a, im2 = (1 + c.gp) * im;
			s += H (c.ah, c.kh, 0) * H (c.al, c.kl, 1) * (re * re + im2 * im2) / (re * re + im * im) / (1 + w * w / c.c1 / c.c1);
		}
		c.nivel = std::sqrt (n / s);
	}
	void largos (const Mandos& m)
	{
		static const int LARGO[N] = { 541, 653, 769, 887, 1009, 1117, 1213, 1327, 1433, 1543, 1657, 1787, 1913, 2029, 2141, 2251 }, DIFUSOR[N] = { 89, 131, 163, 197, 113, 223, 149, 251, 173, 101, 211, 139, 239, 181, 269, 157 }, ENTRADA[2][4] = { { 23, 61, 109, 167 }, { 29, 53, 113, 157 } };
		const double k = (.5 + m.tamano) * _sr / 48000;
		double d = 0;
		for (int i = 0; i < N; i++) {
			_meta[i] = std::round (LARGO[i] * k);
			_oye[i] = std::round (_meta[i] * SITIO[i]);
			_nd[i] = (size_t) std::lround (DIFUSOR[i] * _sr / 48000);
			d += _meta[i] + _nd[i];
		}
		for (int c = 0; c < 2; c++) for (int j = 0; j < 4; j++) _ne[c][j] = (size_t) std::lround (ENTRADA[c][j] * _sr / 48000);
		_dif = .78 * std::pow (std::clamp (m.densidad, 0., 1.), .6);
		_red = std::sqrt (std::pow (10., _k->nivel / 10) * d / N * 48000 / _sr / 6);
	}
	/** Reflexiones y entradas a la red. */
	void tomas (const Mandos& m)
	{
		_toma.clear ();
		const double ms = .001 * _sr, k = .5 + m.tamano;
		const auto& G = _k->golpes;
		std::vector<double> e (G.size ());
		double s = 0;
		for (size_t i = 0; i < G.size (); i++) {
			e[i] = G[i].e * (_tipo == 0 || m.ataque <= 0 ? 1 : 1 - std::exp (-(G[i].ms + 2) / (40 * m.ataque)));
			s += e[i];
		}
		unsigned a = 7 + 31 * _tipo;
		const double q = std::atan (_k->cruce), co = std::cos (q), si = std::sin (q);
		double unidos = 0, hecho = 0;
		for (size_t i = 0; i < G.size (); i++) {
			const double sig = i + 1 < G.size () ? std::min (G[i + 1].ms - G[i].ms, 20.) : 10;
			const int n = e[i] / s > .02 && (i || _k->junto < .3) ? 2 : 1;
			for (int j = 0; j < n; j++) {
				const double g = std::sqrt (e[i] / s / n), t = i == 0 && j == 0 ? .05 : G[i].ms + sig * (j + azar (a)) / n;
				Toma o;
				const bool par = unidos <= hecho * _k->junto;
				if (par) unidos += g * g;
				hecho += g * g;
				const double t2 = par ? t : i == 0 && j == 0 ? .2 : G[i].ms + sig * (j + azar (a)) / n, s1 = azar (a) < .5 ? -1 : 1, s2 = par ? s1 : azar (a) < .5 ? -1 : 1, s3 = par || azar (a) < .5 ? 1 : -1;
				o.n[0] = (size_t) std::lround ((m.previo + t * k) * ms);
				o.n[1] = (size_t) std::lround ((m.previo + t2 * k) * ms);
				o.g[0][0] = s1 * g * co; o.g[1][1] = s2 * g * co;
				o.g[0][1] = o.g[1][0] = 0;
				o.red = false;
				_toma.push_back (o);
				// y lo que pasa al otro lado llega un poco aparte
				const double d = (.3 + .4 * azar (a)) * sig, d2 = par ? d : (.3 + .4 * azar (a)) * sig;
				o.n[0] = (size_t) std::lround ((m.previo + (t + d) * k) * ms);
				o.n[1] = (size_t) std::lround ((m.previo + (t2 + d2) * k) * ms);
				o.g[0][0] = o.g[1][1] = 0;
				o.g[0][1] = s3 * g * si; o.g[1][0] = (par ? s3 : s2) * g * si;
				_toma.push_back (o);
			}
		}
		// La subida de lo tardío, en golpes de igual peso
		const double A = m.ataque, t0 = _k->t0 * (1 + .3 * A) + 4 * A, u = _k->u * (1 + 3 * A), w = _k->w * (1 + A), sa = _k->salto * (1 + .25 * A), p = _k->p, T = _k->caida * 2000; // lo que entra tarde no pierde más con caídas cortas
		const int K = 5 + (int) (40 * m.densidad);
		for (int i = 0; i < K; i++) {
			double t[2];
			for (int c = 0; c < 2; c++) {
				const double f = (i + (i ? azar (a) : .02 + .02 * c)) / K;
				double lo = 0, hi = 2000;
				for (int j = 0; j < 30; j++) {
					const double x = (lo + hi) / 2, F = p * (1 - std::exp (-x / u)) + (x > sa ? (1 - p) * (1 - std::exp (-(x - sa) / w)) : 0);
					(F < f ? lo : hi) = x;
				}
				t[c] = std::max (.05 + .13 * i, t0 + lo - 12 * _dif);
			}
			Toma o;
			o.red = true;
			for (int c = 0; c < 2; c++) {
				o.n[c] = (size_t) std::lround ((m.previo + t[c] * k) * ms);
				o.g[c][c] = (azar (a) < .5 ? -1 : 1) * std::sqrt (1. / K * std::pow (10, -6 * t[c] * k / T));
				o.g[c][1 - c] = 0;
			}
			_toma.push_back (o);
		}
		for (Toma& o : _toma) for (size_t& n : o.n) n = std::min (n, _mp - TROZO);
	}
	void suma (const std::vector<Toma>& t, double (*e)[TROZO], double (*r)[TROZO], int n) const
	{
		for (const Toma& o : t) for (int c = 0; c < 2; c++) {
			double* y = o.red ? r[c] : e[c];
			const size_t a = _p - o.n[c];
			for (int d = 0; d < 2; d++) if (o.g[c][d] != 0) {
				const float g = (float) o.g[c][d], *b = _pre[d].data ();
				for (int i = 0; i < n; i++) y[i] += g * b[(a + i) & _mp];
			}
		}
	}
	/** Lo que pierde cada línea por vuelta, y a qué frecuencias. */
	void caidas (const Mandos& m)
	{
		double c[14] = { m.caida, m.tamano };
		for (int i = 0; i < 4; i++) { c[2 + i] = m.f[i]; c[6 + i] = m.r[i]; c[10 + i] = m.q[i]; }
		if (std::equal (c, c + 14, _kd)) return;
		std::copy (c, c + 14, _kd);
		const double T = std::max (.05, _k->caida * m.caida);
		double en[4] = { 20, m.f[1], m.f[2], std::min (19000., .45 * _sr) }, B[4][4], falta[4];
		Biquad b;
		auto forma = [&] (Biquad& h, int i, double g) {
			if (i == 0) h.estante_bajo (m.f[0], q_estante (m.q[0], g), g, _sr);
			else if (i == 3) h.estante_alto (m.f[3], q_estante (m.q[3], g), g, _sr);
			else h.campana (m.f[i], q_campana (m.q[i], g, m.f[i], _sr), g, _sr);
		};
		double v[4] = {};
		for (int i = 0; i < 4; i++) {
			_hay[i] = std::fabs (m.r[i] - 1) > .002;
			const double g = nodo_de (m.r[i]);
			if (_hay[i]) forma (b, i, g);
			for (int j = 0; j < 4; j++) if (_hay[i]) v[j] += a_db (b.ganancia (en[j], _sr));
			forma (b, i, 1);
			for (int j = 0; j < 4; j++) B[j][i] = a_db (b.ganancia (en[j], _sr));
		}
		for (int j = 0; j < 4; j++) falta[j] = 1 / razon_de (v[j]) - 1;
		double x[4] = {};
		for (int vuelta = 0; vuelta < 30; vuelta++) for (int j = 0; j < 4; j++) if (_hay[j]) {
			double y = 0;
			for (int i = 0; i < 4; i++) y += B[j][i] * x[i];
			x[j] += .8 * (falta[j] - y) / B[j][j];
		}
		// Nodos muy juntos pueden sumar de más entre medias: ninguna frecuencia ha de durar más de lo que permite el mando
		const double tope = -1 / razon_de (30);
		for (int vuelta = 0; vuelta < 24; vuelta++) {
			double peor = -1e9;
			for (int l : { 0, N / 2, N - 1 }) {
				const double d = 60 * (_meta[l] + _nd[l]) / _sr / T;
				Biquad h[4];
				for (int j = 0; j < 4; j++) if (_hay[j]) forma (h[j], j, std::clamp (-d * x[j], -40., 20.));
				for (int k = 0; k < 64; k++) {
					double y = -d;
					for (int j = 0; j < 4; j++) if (_hay[j]) y += a_db (h[j].ganancia (16 * std::pow (1400., k / 63.), _sr));
					peor = std::max (peor, y / d);
				}
			}
			if (peor <= tope) break;
			for (double& v : x) v *= .85;
		}
		for (int i = 0; i < N; i++) {
			const double d = -60 * (_meta[i] + _nd[i]) / _sr / T;
			_g[i] = db (d);
			_go[i] = db (d * SITIO[i]);
			for (int j = 0; j < 4; j++) if (_hay[j]) forma (_amor[i][j], j, std::clamp (d * x[j], -40., 20.));
		}
	}
	void vaiven (const Mandos& m, double hondo, double paso, double kv)
	{
		const double antes = _fase;
		_fase += m.fuente == 2 ? paso * 4 : paso;
		if (_fase >= 1) _fase -= std::floor (_fase);
		for (int j = 0; j < N; j++) {
			if (m.fuente == 0) {
				if (((_p + j) & 15) == 0) _va[j] = std::sin (2 * PI * (_fase + j * .381966));
			} else {
				const double d = j / 16.;
				if ((antes < d && _fase >= d) || (_fase < antes && (_fase >= d || antes < d))) _va[j] = 2 * azar (_azar) - 1;
			}
			_vb[j] += (m.fuente == 0 ? .02 * 48000 / _sr : m.fuente == 2 ? std::min (kv, paso * 12) : kv) * (_va[j] - _vb[j]);
			_vv[j] += .01 * 48000 / _sr * (hondo * (1 + _vb[j]) - _vv[j]);
		}
	}
};

} // namespace ol
