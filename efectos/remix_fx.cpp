// Remix FX: dos paneles con seis efectos, y botones para dar la vuelta, rascar, parar la cinta, cortar y rebajar el muestreo.
#include "nucleo/dsp.hpp"
#include "nucleo/efecto.hpp"
#include <chrono>
#include <mutex>
using namespace ol;

namespace {
/** El canal derecho lleva el corte un poco más arriba. */
constexpr double DES[2] = { 0, .01 };

enum { FILTRO, VAIVEN, ORBITA, REPITE, SALA, ECO, EFECTOS }; // los de los paneles; cada uno con X, Y y On
enum { CORTE = 18, CORTE_ON, MUESTREO, MUESTREO_ON, REVES, REVES_ON, RASCA, RASCA_ON, FRENO, FRENO_ON,
	FILTRO_MODO, ORBITA_MODO, SALA_COLOR, MUESTREO_MODO, RUIDO, REPITE_TIEMPO, VAIVEN_TIEMPO, ECO_TIEMPO, CORTE_TIEMPO,
	REVES_IZQ, REVES_DER, RASCA_IZQ, RASCA_DER, FRENO_IZQ, FRENO_DER, PANEL_IZQ, PANEL_DER, CIERRA_IZQ, CIERRA_DER, AJUSTES };
enum { RECTO, LOS_DOS, TRES };
const char* const NOMBRES[EFECTOS] = { "Filter", "Wobble", "Orbit", "Repeater", "Reverb", "Delay" };
/** Divisiones de los botones, en negras. */
const double DIVISION[10] = { 4, 2, 4 / 3., 1, 2 / 3., .5, 1 / 3., .25, 1 / 6., .125 };
constexpr int TROZO = 32;

inline double centesimas (double v) { return std::floor (v * 100 + 1e-6) / 100; }
inline double nudos (double x, std::initializer_list<std::pair<double, double>> p)
{
	auto a = p.begin ();
	for (auto b = a + 1; b != p.end (); a = b++) if (x <= b->first) return a->second + (b->second - a->second) * (x - a->first) / (b->first - a->first);
	return a->second;
}
inline int parte (double x, int n) { return std::clamp ((int) (x * n), 0, n - 1); }

/** Filtro de estado variable que da tres pasos por muestra. */
struct Estado {
	double lo = 0, ba = 0;
	double tic (double in, double f, double q, bool alto)
	{
		double h = 0;
		for (int k = 0; k < 3; k++) { h = in - lo - q * ba; ba += f * h; lo += f * ba; }
		return alto ? h : lo;
	}
	static double corte (double c, double sr) { c = std::min (c, 1.); return 2 * std::sin (PI * std::min (20 * std::pow (1000, c), .45 * sr) / 3 / sr) * 1.00025; }
};

/** Escalera de cuatro polos que satura a la entrada y en cada etapa. */
struct Escalera {
	double s[4] = {};
	struct Tono { double g, k, d1, d2, gana; bool alto; };
	static Tono tono (double c, bool alto, double res, double sr)
	{
		const double t = std::tan (PI * std::min (20 * std::pow (1000, c), .45 * sr) / sr);
		return { t / (1 + t),
			nudos (res, { { 0, .0028 }, { .25, 1.08 }, { .5, 2.22 }, { .69, 3.06 }, { .75, 3.37 }, { 1, alto ? 3.89 : 3.99 } }),
			nudos (res, { { 0, .558 }, { .25, 1.55 }, { .5, 1.89 }, { .69, 2.1 }, { 1, alto ? 2.05 : 2.19 } }) * nudos (c, { { 0, 1 }, { .8, 1 }, { .95, .9 }, { 1, .87 } }),
			nudos (res, { { 0, .328 }, { .25, .93 }, { .5, 1.31 }, { .69, 1.33 }, { .75, 1.5 }, { 1, 2.18 } }) * nudos (c, { { 0, 1 }, { .8, 1 }, { .95, .41 }, { 1, .25 } }),
			alto ? nudos (res, { { 0, .9322 }, { .25, 1.2568 }, { .5, 1.634 }, { 1, 2.42 } }) : nudos (res, { { 0, 1.487 }, { .25, 1.964 }, { .5, 2.5747 }, { .69, 3.146 }, { .75, 3.366 }, { 1, 3.86 } }), alto };
	}
	double tic (double in, const Tono& t)
	{
		const double G = t.g, L = 1 - G, S = L * (G * G * G * s[0] + G * G * s[1] + G * s[2] + s[3]), G4 = G * G * G * G;
		const double y = (G4 * std::tanh (t.d1 * in) / t.d1 + S) / (1 + t.k * G4), u = std::tanh (t.d1 * (in - t.k * y)) / t.d1;
		double v = u, d[4];
		for (int i = 0; i < 4; i++) {
			const double w = std::tanh (t.d2 * (v - s[i])) / t.d2 * G;
			d[i] = v = w + s[i];
			s[i] = v + w;
		}
		return t.gana * (t.alto ? u - 4 * d[0] + 6 * d[1] - 4 * d[2] + d[3] : d[3]);
	}
};

/** Memoria circular de la entrada de una etapa. */
struct Cinta {
	std::vector<float> m[2];
	int64_t mas = 0;
	void largo (size_t n)
	{
		size_t k = 1;
		while (k < n) k <<= 1;
		for (auto& v : m) v.assign (k, 0.f);
		mas = (int64_t) k - 1;
	}
	void borra () { for (auto& v : m) std::fill (v.begin (), v.end (), 0.f); }
	void pon (int64_t w, const double* x) { m[0][w & mas] = (float) x[0], m[1][w & mas] = (float) x[1]; }
	double en (int c, double t) const
	{
		const double e = std::floor (t), f = t - e;
		const int64_t i = (int64_t) e;
		const double a = m[c][i & mas];
		return f < 1e-6 ? a : a + f * (m[c][(i + 1) & mas] - a);
	}
};
/** Un tramo de cinta guardado aparte, para repetirlo sin que se borre. */
struct Copia {
	std::vector<float> m[2];
	int64_t desde = 0, n = 0;
	void largo (size_t k) { for (auto& v : m) v.assign (k, 0.f); }
	void toma (const Cinta& c, int64_t a, int64_t b)
	{
		desde = a;
		n = std::min<int64_t> (b - a, m[0].size ());
		for (int k = 0; k < 2; k++) for (int64_t i = 0; i < n; i++) m[k][i] = c.m[k][(a + i) & c.mas];
	}
	double en (int c, double t) const
	{
		const double x = std::clamp (t - desde, 0., (double) std::max<int64_t> (0, n - 1)), e = std::floor (x), f = x - e;
		const int64_t i = (int64_t) e;
		const double a = m[c][i];
		return f < 1e-6 || i + 1 >= n ? a : a + f * (m[c][i + 1] - a);
	}
};

/** Cómo entra y sale un efecto: al soltar baja en 50 ms, y casi todos se cortan antes de acabar. */
struct Paso {
	double g = 0;
	bool dentro = false;
	bool suena () const { return dentro || g > 0; }
	void tic (bool si, double sube, double baja, double corta)
	{
		dentro = si;
		if (si) g = std::min (1., g + sube);
		else { g -= baja; if (g < corta) g = 0; }
	}
};

/** Retención con los instantes entre muestras: ocho casillas, cada una con su peso, que se van pisando. */
struct Retencion {
	double a[2][8] = {}, b[2][8] = {};
	static double peso (double u)
	{
		if (std::fabs (u) >= 4) return 0;
		return (std::fabs (u) < 1e-9 ? 1 : std::sin (PI * u) / (PI * u)) * (.5 + .5 * std::cos (PI * u / 4));
	}
};

/** Reverberación: reflexiones de entrada por canal y una red de ocho líneas común. */
class Reverb {
public:
	void preparar (double sr)
	{
		_k = sr / 48000;
		_sr = sr;
		size_t n = 1;
		while (n < 6000 * _k) n <<= 1;
		for (auto& v : _pre) v.assign (n, 0.f);
		for (int i = 0; i < 8; i++) _l[i].assign ((size_t) (LINEA[i] * _k) + 1, 0.f), _d[i].assign ((size_t) (DIFUSOR[i] * _k) + 1, 0.f);
		for (int c = 0; c < 2; c++) _e[c].assign ((size_t) ((2300 + 97 * c) * _k), 0.f);
		_mas = n - 1;
		limpiar ();
	}
	void limpiar ()
	{
		for (auto& v : _pre) std::fill (v.begin (), v.end (), 0.f);
		for (auto& v : _e) std::fill (v.begin (), v.end (), 0.f);
		_pe[0] = _pe[1] = 0;
		for (auto& v : _l) std::fill (v.begin (), v.end (), 0.f);
		for (auto& v : _d) std::fill (v.begin (), v.end (), 0.f);
		for (int i = 0; i < 8; i++) _pl[i] = _pd[i] = 0, _hf[i] = _bf[i] = 0;
		for (auto& c : _in) for (double& v : c) v = 0;
		_gr[0] = _gr[1] = 0;
		_p = 0;
	}
	/** color: 0 Med, 1 Dark, 2 Bright; abre: lo que entra; congela: la cola no cae. */
	void ajusta (double tiempo, int color, bool congela)
	{
		static const double POLO[3] = { .3095, .6603, .2168 }, AGUDO[3] = { .125, .21, .125 }, LARGO[3] = { 1.05, 1.3, 1.05 }, GRAVE[3] = { 0, 0, 28 }, REALCE[3] = { 0, 1.7, -.48 }, NIVEL[3] = { 1, .87, 1.12 };
		const double w = std::tan (PI * std::min (.49, 48000 / PI * std::atan ((1 - POLO[color]) / (1 + POLO[color])) / _sr));
		_polo = (1 - w) / (1 + w);
		for (int i = 0; i < 8; i++) _g[i] = congela ? 1 : std::pow (10, -3 * (LINEA[i] + DIFUSOR[i]) * _k / (tiempo * LARGO[color] * (.96 + .08 / tiempo) * _sr));
		_ag = congela ? 0 : std::pow (AGUDO[color], 1 / _k);
		_bg = congela || !GRAVE[color] ? 0 : 1 - std::exp (-2 * PI * GRAVE[color] / _sr);
		_re = REALCE[color];
		_bpo = .15;
		_rg = 1 - std::exp (-2 * PI * 300 / _sr);
		_ni = NIVEL[color];
	}
	void tic (const double* in, double abre, double* out)
	{
		static const double TOMA[2][5] = { { 864, 1137, 1257, 1301, 1788 }, { 1036, 1137, 1157, 1388, 1788 } }, PESO[2][5] = { { 1, .8792, .8329, .8167, .6662 }, { .9212, .8792, .871, .7863, .6662 } };
		const double b = (1 - _polo) / 2;
		double e[2];
		for (int c = 0; c < 2; c++) {
			double v = in[c] * abre;
			for (int k = 0; k < 2; k++) { const double o = b * (v + _in[c][2 * k]) + _polo * _in[c][2 * k + 1]; _in[c][2 * k] = v; _in[c][2 * k + 1] = o; v = o; }
			_pre[c][_p & _mas] = (float) v;
			out[c] = 0;
			for (int k = 0; k < 5; k++) out[c] += PESO[c][k] * _pre[c][(_p - (size_t) ((TOMA[c][k] + 1) * _k)) & _mas];
			e[c] = _pre[c][(_p - (size_t) ((c ? 1036 : 864) * _k)) & _mas];
		}
		_p++;
		for (int c = 0; c < 2; c++) {
			const double z = _e[c][_pe[c]], u = e[c] + .6 * z;
			_e[c][_pe[c]] = (float) u;
			if (++_pe[c] >= (int) _e[c].size ()) _pe[c] = 0;
			e[c] = z - .6 * u;
		}
		double x[8], t[8];
		for (int i = 0; i < 8; i++) {
			double v = _l[i][_pl[i]];
			_hf[i] = v = v * (1 - _ag) + _ag * _hf[i];
			_bf[i] += _bg * (v - _bf[i]);
			v = (v - _bf[i]) * _g[i];
			const double z = _d[i][_pd[i]], u = v + .7 * z;
			_d[i][_pd[i]] = (float) u;
			if (++_pd[i] >= (int) _d[i].size ()) _pd[i] = 0;
			x[i] = z - .7 * u;
		}
		double s[2] = { 0, 0 };
		for (int i = 0; i < 8; i++) t[i] = x[i], s[0] += (i & 1 ? -1 : 1) * x[i], s[1] += (i & 2 ? -1 : 1) * x[i];
		for (int h = 1; h < 8; h <<= 1) for (int i = 0; i < 8; i++) if (!(i & h)) { const double a = t[i], q = t[i | h]; t[i] = a + q; t[i | h] = a - q; }
		for (int i = 0; i < 8; i++) {
			_l[i][_pl[i]] = (float) (t[i] * .35355339 + e[0] * (i & 4 ? -1 : 1) + e[1] * ((i & 1) ^ (i >> 1 & 1) ? -1 : 1) + 1e-20);
			if (++_pl[i] >= (int) _l[i].size ()) _pl[i] = 0;
		}
		for (int c = 0; c < 2; c++) {
			{ const double v = (1 - _bpo) / 2 * (s[c] + _sa[c]) + _bpo * _sb[c]; _sa[c] = s[c]; _sb[c] = v; s[c] = v; }
			_gr[c] += _rg * (s[c] - _gr[c]);
			out[c] = NIVEL_ECO * out[c] + NIVEL_COLA * _ni * (s[c] + _re * _gr[c]);
		}
	}

private:
	static constexpr double LINEA[8] = { 3350, 3715, 4085, 4175, 4533, 4706, 4857, 4946 }, DIFUSOR[8] = { 89, 157, 211, 277, 331, 397, 463, 541 };
	static constexpr double NIVEL_ECO = .1806, NIVEL_COLA = .0506;
	double _bpo = 0, _sa[2] = {}, _sb[2] = {}, _k = 1, _sr = 48000, _polo = 0, _g[8] = {}, _ag = 0, _bg = 0, _re = 0, _rg = 0, _ni = 1;
	int _pe[2] = {};
	std::vector<float> _e[2], _pre[2], _l[8], _d[8];
	int _pl[8] = {}, _pd[8] = {};
	double _hf[8] = {}, _bf[8] = {}, _in[2][4] = {}, _gr[2] = {};
	size_t _p = 0, _mas = 0;
};
constexpr double Reverb::LINEA[8], Reverb::DIFUSOR[8];

class Remix final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Remix FX", "Fx|Modulation", { 0x4f4c5265, 0x6d697846, 0x58202020, 0x20000001 }, 1028, 371, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> si = { "Off", "On" }, tiempo = { "Straight", "Straight + Triplet", "Triplet" }, lado = { "Left", "Right" },
			nota = { "1/1", "1/2", "1/2T", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32" }, cual = { "Filter", "Wobble", "Orbit", "Repeater", "Reverb", "Delay" };
		static const std::vector<Param> p = {
			{ "Filter Cutoff", "%", 0, 100, 50, Escala::Lineal, 1 }, { "Filter Resonance", "%", 0, 100, 0, Escala::Lineal, 1 }, { "Filter On/Off", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Wobble Rate", "%", 0, 100, 50, Escala::Lineal, 1 }, { "Wobble Depth", "%", 0, 100, 0, Escala::Lineal, 1 }, { "Wobble On/Off", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Orbit Rate", "%", 0, 100, 50, Escala::Lineal, 1 }, { "Orbit Depth", "%", 0, 100, 0, Escala::Lineal, 1 }, { "Orbit On/Off", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Repeater Rate", "%", 0, 100, 50, Escala::Lineal, 1 }, { "Repeater Mix", "%", 0, 100, 0, Escala::Lineal, 1 }, { "Repeater On/Off", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Reverb Time", "%", 0, 100, 50, Escala::Lineal, 1 }, { "Reverb Mix", "%", 0, 100, 0, Escala::Lineal, 1 }, { "Reverb On/Off", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Delay Rate", "%", 0, 100, 50, Escala::Lineal, 1 }, { "Delay Feedback", "%", 0, 100, 0, Escala::Lineal, 1 }, { "Delay On/Off", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Gater Rate", "%", 0, 100, 50, Escala::Lineal, 1 }, { "Gater On/Off", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Downsampler Amount", "%", 0, 100, 50, Escala::Lineal, 1 }, { "Downsampler On/Off", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Reverse Side", "", 0, 1, 0, Escala::Pasos, 0, lado }, { "Reverse On/Off", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Scratch Side", "", 0, 1, 0, Escala::Pasos, 0, lado }, { "Scratch On/Off", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Tape Stop Side", "", 0, 1, 0, Escala::Pasos, 0, lado }, { "Tape Stop On/Off", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Filter Mode", "", 0, 1, 1, Escala::Pasos, 0, { "Phat", "Classic" } },
			{ "Orbit Mode", "", 0, 2, 1, Escala::Pasos, 0, { "Phaser", "Mixed", "Flanger" } },
			{ "Reverb Color", "", 0, 2, 1, Escala::Pasos, 0, { "Dark", "Med", "Bright" } },
			{ "Downsampler Mode", "", 0, 1, 1, Escala::Pasos, 0, { "Extreme", "Classic" } },
			{ "Gater Noise", "", 0, 1, 1, Escala::Pasos, 0, si },
			{ "Repeater Time", "", 0, 2, 0, Escala::Pasos, 0, tiempo }, { "Wobble Time", "", 0, 2, 0, Escala::Pasos, 0, tiempo },
			{ "Delay Time", "", 0, 2, 0, Escala::Pasos, 0, tiempo }, { "Gater Time", "", 0, 2, 0, Escala::Pasos, 0, tiempo },
			{ "Reverse Time Left", "", 0, 9, 1, Escala::Pasos, 0, nota }, { "Reverse Time Right", "", 0, 9, 3, Escala::Pasos, 0, nota },
			{ "Scratch Time Left", "", 0, 9, 3, Escala::Pasos, 0, nota }, { "Scratch Time Right", "", 0, 9, 5, Escala::Pasos, 0, nota },
			{ "Tape Stop Time Left", "", 0, 9, 0, Escala::Pasos, 0, nota }, { "Tape Stop Time Right", "", 0, 9, 3, Escala::Pasos, 0, nota },
			{ "Left Pad", "", 0, 5, FILTRO, Escala::Pasos, 0, cual }, { "Right Pad", "", 0, 5, REPITE, Escala::Pasos, 0, cual },
			{ "Left Pad Lock", "", 0, 1, 0, Escala::Pasos, 0, si }, { "Right Pad Lock", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Settings", "", 0, 1, 0, Escala::Pasos, 0, si },
		};
		return p;
	}
	double cola () const override { return 20; }
	bool animado () const override { return true; }

	void preparar (double sr) override
	{
		_sr = sr;
		const size_t n = (size_t) (11 * sr);
		for (auto& c : _cinta) c.largo (2 * n);
		for (Copia* c : { &_reves.copia, &_rasca.copia, &_repite.copia, &_repite.vieja }) c->largo (n);
		size_t k = 1;
		while (k < (size_t) (8.5 * sr)) k <<= 1;
		for (auto& v : _eco) v.assign (k, 0.f);
		k = 1;
		while (k < (size_t) (.012 * sr)) k <<= 1;
		for (auto& v : _peine) v.assign (k, 0.f);
		_sala.preparar (sr);
		_bajo[0].paso_bajo (150, .70710678, sr);
		_bajo[1].paso_bajo (150, .70710678, sr);
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& c : _cinta) c.borra ();
		for (auto& v : _eco) std::fill (v.begin (), v.end (), 0.f);
		for (auto& v : _peine) std::fill (v.begin (), v.end (), 0.f);
		for (auto& p : _paso) p = Paso ();
		_sala.limpiar ();
		_w = 0;
		_libre = 0;
		for (auto& b : _bajo) b.limpiar ();
		borra_filtros ();
	}

	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const double negra = _sr * 60 / std::max (20., tempo.load ());
		double p = suena ? posicion.load () : _libre;
		for (int a = 0; a < n; a += TROZO) {
			const int b = std::min (TROZO, n - a);
			double x[TROZO][2];
			for (int i = 0; i < b; i++) for (int c = 0; c < 2; c++) x[i][c] = in[c][a + i];
			repite (x, b, p, negra);
			reves (x, b, p, negra);
			rasca (x, b, p, negra);
			frena (x, b, p, negra);
			corta (x, b, p, negra);
			ecos (x, b, negra);
			filtra (x, b);
			vaiven (x, b, p, negra);
			muestrea (x, b);
			orbita (x, b, p, negra);
			sala (x, b);
			for (int i = 0; i < b; i++) for (int c = 0; c < 2; c++) out[c][a + i] = (float) x[i][c];
			_w += b;
			p += b / negra;
		}
		_libre = p;
	}

	void raton (int z, int fase, float x, float y, bool mayus, bool alt) override;
	void pintar (Lienzo& l) override;

private:
	enum { P_REPITE, P_REVES, P_RASCA, P_FRENO, P_MUESTREO, P_FILTRO, P_VAIVEN, P_ORBITA, P_CORTE, P_ECO, P_SALA, PASOS };
	double _sr = 48000, _libre = 0;
	int64_t _w = 0;
	Paso _paso[PASOS];
	Cinta _cinta[4];

	double equis (int e) const { return val (3 * e) * .01; }
	double ygriega (int e) const { return val (3 * e + 1) * .01; }
	bool puesto (int e) const { return val (3 * e + 2) > .5; }
	/** Primera muestra, desde w, en que la canción llega a un múltiplo de D (más fuera). */
	static double siguiente (double p, double D, double fuera = 0) { return std::ceil ((p - fuera) / D - 1e-7) * D + fuera; }
	void avanza (int q, bool si, bool entera, double sube = 1. / TROZO)
	{
		const double k = 48000 / _sr;
		_paso[q].tic (si, sube * k, k / 2400, entera ? 1e-9 : .375);
	}

	// ---- lo que lee la cinta
	struct { bool si = false; double D = 0; int64_t medio = 0, limite = 0, hecho = -1, desde = 0; Copia copia; } _reves;
	struct { bool si = false; double D = 0, c = .85; int64_t inicio = 0, hecho = -1; Copia copia; } _rasca;
	struct { bool si = false; double D = 0; int64_t t0 = 0; } _freno;
	struct { bool si = false; double D = 0, mezcla = 0; int64_t E = 0, hecho = -1, cambia = -1000000; double Dv = 0; int64_t Ev = 0; bool directo = true; Copia copia, vieja; } _repite;

	void repite (double (*x)[2], int n, double p, double negra)
	{
		static const double R[7] = { 1, 2, 4, 8, 16, 32, 64 }, M[8] = { 2, 3, 4, 6, 8, 12, 16, 24 }, T[5] = { 3, 6, 12, 24, 48 };
		auto& r = _repite;
		const bool si = puesto (REPITE);
		const int modo = (int) val (REPITE_TIEMPO);
		const double X = equis (REPITE), D = 4 / (modo == RECTO ? R[parte (X, 7)] : modo == LOS_DOS ? M[parte (X, 8)] : T[parte (X, 5)]), F = std::min (D, .125) * negra;
		const double mezcla = std::min (1., ygriega (REPITE) / .75), fundido = .05 * _sr;
		if (si && (!r.si || D != r.D)) {
			const bool nuevo = !r.si;
			if (!nuevo) { std::swap (r.copia, r.vieja); r.Dv = r.D; r.Ev = r.hecho >= 0 ? r.E : -1; r.cambia = _w; }
			else r.mezcla = mezcla, r.cambia = -1000000;
			if (!nuevo && D < r.D && r.hecho >= 0) { // más corto: sigue desde el mismo sitio
				r.copia.toma (_cinta[0], std::max<int64_t> (r.E - (int64_t) (D * negra + F) - 2, _w - _cinta[0].mas + 8), r.E + 2);
				if (_w - r.E > _cinta[0].mas / 2) r.copia = r.vieja;
			} else {
				const double G = nuevo ? siguiente (p, .25) : p;
				r.E = _w + (int64_t) std::llround ((siguiente (G, D) - p) * negra);
				r.hecho = -1;
			}
			r.D = D;
		}
		r.si = si;
		const double L = r.D * negra, Lv = r.Dv * negra;
		for (int i = 0; i < n; i++) {
			const int64_t w = _w + i;
			_cinta[0].pon (w, x[i]);
			avanza (P_REPITE, si, true);
			if (!_paso[P_REPITE].suena ()) continue;
			if (r.hecho < 0 && w >= r.E) { r.copia.toma (_cinta[0], std::max<int64_t> (0, r.E - (int64_t) (L + F) - 2), r.E); r.hecho = w; }
			r.mezcla += (mezcla - r.mezcla) * 48 / _sr;
			const double m = r.mezcla, seco = m < .5 ? 1 - .586 * m : 1.414 * (1 - m), moja = m < .5 ? 1.414 * m : .707 + .586 * (m - .5), g = _paso[P_REPITE].g;
			for (int c = 0; c < 2; c++) {
				auto lee = [&] (const Copia& k, int64_t E, double l, bool lista) {
					if (!lista) {
						const double q = E - w; // al llegar al primer límite funde con lo de una vuelta antes
						if (q >= F || q < 0) return x[i][c];
						return x[i][c] * (q / F) + _cinta[0].en (c, std::max (0., w - l)) * (1 - q / F);
					}
					const double u = std::fmod ((double) (w - E), l), q = l - u, v = k.en (c, E - l + u);
					return q >= F ? v : v * (q / F) + k.en (c, E - 2 * l + u) * (1 - q / F);
				};
				double v = lee (r.copia, r.E, L, r.hecho >= 0);
				const double f = (w - r.cambia) / fundido;
				if (f < 1) v = v * f + (r.Ev >= 0 ? lee (r.vieja, r.Ev, Lv, true) : x[i][c]) * (1 - f);
				x[i][c] += g * (x[i][c] * seco + v * moja - x[i][c]);
			}
		}
	}

	void reves (double (*x)[2], int n, double p, double negra)
	{
		auto& r = _reves;
		const bool si = val (REVES_ON) > .5;
		const double D = DIVISION[(int) val (val (REVES) < .5 ? REVES_IZQ : REVES_DER)];
		if (si && (!r.si || D != r.D)) {
			const double P = std::floor (p / D + 1e-7) * D;
			r.D = D;
			r.medio = _w + std::llround ((P + D / 2 - p) * negra);
			r.limite = _w + std::llround ((P + D - p) * negra);
			r.desde = std::max (_w, r.medio);
			r.hecho = -1;
		}
		r.si = si;
		const double L = r.D * negra, k = 1 / (.05 * _sr);
		for (int i = 0; i < n; i++) {
			const int64_t w = _w + i;
			_cinta[1].pon (w, x[i]);
			avanza (P_REVES, si, true, 1);
			if (!_paso[P_REVES].suena () || w < r.medio) continue;
			if (w >= r.limite && r.hecho < 0) { r.copia.toma (_cinta[1], r.limite - (int64_t) L - 1, r.limite + 1); r.hecho = w; }
			const double entra = r.desde > r.medio ? std::min (1., (w - r.desde) * k) : 1, g = _paso[P_REVES].g * entra;
			for (int c = 0; c < 2; c++) {
				const double v = r.hecho < 0 ? _cinta[1].en (c, std::max (0., 2. * r.medio - w)) : r.copia.en (c, r.limite - std::fmod ((double) (w - r.limite), L));
				x[i][c] += g * (v - x[i][c]);
			}
		}
	}

	void rasca (double (*x)[2], int n, double p, double negra)
	{
		auto& r = _rasca;
		const bool si = val (RASCA_ON) > .5, der = val (RASCA) >= .5;
		const double D = DIVISION[(int) val (der ? RASCA_DER : RASCA_IZQ)];
		if (si && (!r.si || D != r.D)) {
			r.D = D;
			r.c = der ? .65 : .85;
			r.inicio = _w + std::llround ((siguiente (p, D / 2, D / 4) - p) * negra);
			r.hecho = -1;
		}
		r.si = si;
		const double L = r.D * negra;
		for (int i = 0; i < n; i++) {
			const int64_t w = _w + i;
			_cinta[2].pon (w, x[i]);
			avanza (P_RASCA, si, true, 1);
			if (!_paso[P_RASCA].suena () || w < r.inicio) continue;
			if (r.hecho < 0) { r.copia.toma (_cinta[2], r.inicio - (int64_t) (L / 2) - 1, r.inicio + 1); r.hecho = w; }
			double u = std::fmod ((double) (w - r.inicio), L) / L * 4; // 0 a 4: de un extremo al otro y vuelta
			u = u < 2 ? 1 - u : u - 3;
			const double h = std::fabs (u), q = 1 - r.c + r.c * h, s = (u < 0 ? -1 : 1) * h / q, g = std::min (1., (1 - r.c) / (q * q)), f = _paso[P_RASCA].g;
			for (int c = 0; c < 2; c++) x[i][c] += f * (g * r.copia.en (c, r.inicio - L / 4 + L / 4 * s) - x[i][c]);
		}
	}

	void frena (double (*x)[2], int n, double, double negra)
	{
		auto& r = _freno;
		const bool si = val (FRENO_ON) > .5;
		const double D = DIVISION[(int) val (val (FRENO) < .5 ? FRENO_IZQ : FRENO_DER)];
		if (si && !r.si) r.t0 = _w, r.D = D;
		r.si = si;
		const double L = std::min (r.D * negra, (double) _cinta[3].mas);
		for (int i = 0; i < n; i++) {
			const int64_t w = _w + i;
			_cinta[3].pon (w, x[i]);
			_paso[P_FRENO].tic (si, 1, 1 / (.01 * _sr), 1e-9);
			if (!_paso[P_FRENO].suena ()) continue;
			const double u = std::min (1., (w - r.t0) / L), g = _paso[P_FRENO].g, v = std::sqrt (1 - u);
			for (int c = 0; c < 2; c++) x[i][c] += g * ((v > 0 ? v * _cinta[3].en (c, r.t0 + L * (u - u * u / 2)) : 0) - x[i][c]);
		}
	}

	// ---- rebaja de muestreo
	Retencion _ret[2];
	double _reloj = 0;
	int _flanco = 0;
	Biquad _bajo[2];

	void muestrea (double (*x)[2], int n)
	{
		const bool si = val (MUESTREO_ON) > .5, extremo = val (MUESTREO_MODO) < .5;
		const double nota = std::ceil (136 - .56 * val (MUESTREO) - 1e-6), paso = std::min (.44, 440 * std::pow (2, (nota - 69) / 12) / 48000); // vueltas por muestra a 48 kHz
		const double f = paso * 48000 / _sr;
		for (int i = 0; i < n; i++) {
			avanza (P_MUESTREO, si, false);
			double bajo[2];
			for (int c = 0; c < 2; c++) bajo[c] = _bajo[1].tic (_bajo[0].tic (x[i][c], c), c);
			_reloj += f;
			while (_reloj >= 1) _reloj -= 1, _flanco ^= 1;
			if (!_paso[P_MUESTREO].suena ()) continue;
			// el flanco más reciente cayó hace _reloj / f muestras; se pisan las casillas de todos los que quedan a menos de cuatro
			const double hace = _reloj / f, P = 1 / f;
			for (int k = (int) std::floor ((hace + 4) / P) + 1; k >= -(int) ((6 - hace) / P) - 2; k--) {
				const double u = hace - (-k) * P; // muestra menos flanco: positivo si ya pasó
				pisa (x[i], u, extremo, (_flanco + k) & 1);
			}
			const double g = _paso[P_MUESTREO].g;
			for (int c = 0; c < 2; c++) {
				double y = extremo ? bajo[c] : 0;
				for (int j = 0; j < 8; j++) y += _ret[0].a[c][j] - (extremo ? _ret[0].b[c][j] : 0);
				x[i][c] += g * (y - x[i][c]);
			}
		}
	}
	void pisa (const double* x, double u, bool extremo, bool calla)
	{
		for (int q = 0; q < (extremo ? 2 : 1); q++) {
			const double v = u - q;
			if (v <= -4 || v >= 4) continue;
			const int j = std::clamp ((int) std::floor (v) + 4, 0, 7);
			const double w = extremo && calla ? 0 : Retencion::peso (v);
			for (int c = 0; c < 2; c++) (q ? _ret[0].b : _ret[0].a)[c][j] = w * x[c];
		}
	}

	// ---- filtros
	Estado _clasico[2], _onda[2], _siseo[2];
	Escalera _gordo[2];
	double _fc = -1, _q = 0, _dc[2] = {};
	double sin_continua (int c, double v) { _dc[c] += (v - _dc[c]) * 15.08 / _sr; return v - _dc[c]; }
	void borra_filtros ()
	{
		for (int c = 0; c < 2; c++) _clasico[c] = _onda[c] = _siseo[c] = Estado (), _gordo[c] = Escalera (), _ret[c] = Retencion ();
		for (auto& c : _pasa) for (double& v : c) v = 0;
		_vuelta[0] = _vuelta[1] = 0;
		_ecoA[0] = _ecoA[1] = _ecoB[0] = _ecoB[1] = 0;
		_fc = -1;
		_ant = -1;
		_ecoD = -1;
		_seco = -1;
		_reves.si = _rasca.si = _freno.si = _repite.si = false;
	}
	void filtra (double (*x)[2], int n)
	{
		const bool si = puesto (FILTRO);
		if (!si && _paso[P_FILTRO].g <= 0) { _fc = -1; return; }
		const double X = equis (FILTRO), res = centesimas (ygriega (FILTRO));
		const bool alto = X > .5, gordo = val (FILTRO_MODO) < .5;
		const double c0 = centesimas (alto ? .25 + 1.5 * (X - .5) : 2 * X);
		if (_fc < 0) { _fc = c0; _q = res; for (int c = 0; c < 2; c++) _clasico[c] = Estado (), _gordo[c] = Escalera (); }
		const double de = _fc, q0 = _q;
		_fc = c0, _q = res;
		const Escalera::Tono t[2] = { Escalera::tono (c0 + DES[0], alto, res, _sr), Escalera::tono (c0 + DES[1], alto, res, _sr) };
		const double f0[2] = { Estado::corte (de + DES[0], _sr), Estado::corte (de + DES[1], _sr) }, f1[2] = { Estado::corte (c0 + DES[0], _sr), Estado::corte (c0 + DES[1], _sr) };
		for (int i = 0; i < n; i++) {
			avanza (P_FILTRO, si, false);
			const double k = (i + 1.) / n, g = _paso[P_FILTRO].g;
			for (int c = 0; c < 2; c++) {
				const double y = gordo ? sin_continua (c, _gordo[c].tic (x[i][c], t[c])) : _clasico[c].tic (x[i][c], f0[c] + (f1[c] - f0[c]) * k, std::max (.01, 1 - q0 - (res - q0) * k), alto);
				x[i][c] += g * (y - x[i][c]);
			}
		}
	}
	void vaiven (double (*x)[2], int n, double p, double negra)
	{
		static const int R[8] = { 2, 3, 4, 5, 7, 9, 11, 13 };
		const bool si = puesto (VAIVEN);
		if (!si && _paso[P_VAIVEN].g <= 0) { for (auto& e : _onda) e = Estado (); return; }
		const int modo = (int) val (VAIVEN_TIEMPO);
		const double X = equis (VAIVEN), y = ygriega (VAIVEN);
		const int i0 = modo == RECTO ? R[parte (X, 8)] : modo == LOS_DOS ? 4 + parte (X, 10) : 6 + 2 * parte (X, 5);
		const double per = i0 <= 4 ? 64. / (1 << i0) : i0 & 1 ? 2 * std::pow (.5, (i0 - 5) / 2) : 4 / 3. * std::pow (.5, (i0 - 6) / 2);
		for (int i = 0; i < n; i++) {
			avanza (P_VAIVEN, si, false);
			double f = (p + (i / TROZO * TROZO + 1) / negra) / per; // el corte cambia cada 32 muestras
			f -= std::floor (f);
			const double tri = f < .5 ? 2 * f : 2 - 2 * f, corte = 1 - y + (2 * y - 1) * tri, fc[2] = { Estado::corte (corte + DES[0], _sr), Estado::corte (corte + DES[1], _sr) }, g = _paso[P_VAIVEN].g;
			for (int c = 0; c < 2; c++) x[i][c] += g * (_onda[c].tic (x[i][c], fc[c], .3, false) - x[i][c]);
		}
	}

	// ---- órbita
	std::vector<float> _peine[2];
	double _pasa[2][4] = {}, _vuelta[2] = {}, _ant = -1;

	void orbita (double (*x)[2], int n, double p, double negra)
	{
		static const double PER[8] = { 16, 8, 4, 2, 4 / 3., 1, 2 / 3., .5 };
		const bool si = puesto (ORBITA);
		if (!si && _paso[P_ORBITA].g <= 0) {
			if (_ant >= 0) { for (auto& v : _peine) std::fill (v.begin (), v.end (), 0.f); for (auto& c : _pasa) for (double& v : c) v = 0; _vuelta[0] = _vuelta[1] = 0; _ant = -1; }
			return;
		}
		// en Mixed la mitad izquierda es desfase y la derecha flanger, más rápidos cuanto más lejos del centro
		const int modo = (int) val (ORBITA_MODO);
		const double X = equis (ORBITA);
		const bool desfase = modo == 0 || (modo == 1 && X < .5);
		const double lejos = modo == 1 ? std::fabs (2 * X - 1) : X, per = desfase ? PER[(int) std::ceil (7 * lejos - .5001)] : PER[1 + (int) std::ceil (6 * lejos - .5001)], y = centesimas (ygriega (ORBITA)), hondo = 1 - centesimas (.9 * y), fb = .792 * y;
		const int mas = (int) _peine[0].size () - 1;
		auto onda = [&] (double q) { q = q / per - .00015; q -= std::floor (q); return std::fabs (1 - 2 * q); };
		const double atras = 7; auto retardo = [&] (double q) { return std::max (2., _sr / std::min (449.15 * std::pow (2, 9.97 * hondo * onda (q)), 20000.) + 1); };
		const double d1 = retardo (p + atras / negra), d0 = _ant < 0 ? d1 : _ant;
		_ant = d1;
		for (int i = 0; i < n; i++) {
			avanza (P_ORBITA, si, false);
			const double g = _paso[P_ORBITA].g, D = d0 + (d1 - d0) * i / n, t = onda ((p + (i - TROZO) / negra));
			const int e = (int) D, w = (int) ((_w + i) & mas);
			const double q = D - e;
			double G = 0;
			if (desfase) { const double k = std::tan (PI * std::min (20 * std::pow (2, subida (t)), .48 * _sr) / _sr); G = k / (1 + k); }
			for (int c = 0; c < 2; c++) {
				double v;
				if (desfase) {
					double u = x[i][c] + fb * _vuelta[c];
					for (double& s : _pasa[c]) { const double k = (u - s) * G, lo = k + s; s = lo + k; u = 2 * lo - u; }
					_vuelta[c] = u;
					v = .5 * (x[i][c] + u);
				} else {
					auto R = [&] (int k) { return (double) _peine[c][(w - e - k) & mas]; };
					v = -q * (q - 1) * (q - 2) / 6 * R (-1) + (q + 1) * (q - 1) * (q - 2) / 2 * R (0) - (q + 1) * q * (q - 2) / 2 * R (1) + (q + 1) * q * (q - 1) / 6 * R (2);
					_peine[c][w] = (float) (x[i][c] + .7 * v);
					if (modo == 1) v = .5 * (x[i][c] + v);
				}
				x[i][c] += g * (v - x[i][c]);
			}
		}
	}
	/** Octavas sobre 20 Hz del desfase. */
	static double subida (double t)
	{
		static const double T[17] = { 3.879, 3.928, 4.065, 4.267, 4.508, 4.766, 5.026, 5.280, 5.523, 5.753, 5.969, 6.172, 6.363, 6.542, 6.710, 6.869, 7.020 };
		const double k = t * 16;
		const int i = std::min (15, (int) k);
		return T[i] + (T[i + 1] - T[i]) * (k - i);
	}

	// ---- puerta
	uint32_t _dado = 22222;
	double azar () { _dado = _dado * 1664525u + 1013904223u; return ((double) _dado / 2147483648. - 1) * .0077; }
	void corta (double (*x)[2], int n, double p, double negra)
	{
		const bool si = val (CORTE_ON) > .5;
		if (!si && _paso[P_CORTE].g <= 0) return;
		const double v = val (CORTE) * .01;
		const int modo = (int) val (CORTE_TIEMPO), i0 = modo == RECTO ? 7 + 2 * parte (v, 4) : modo == LOS_DOS ? 7 + parte (v, 7) : 8 + 2 * parte (v, 4);
		const double f = i0 & 1 ? std::pow (2, (i0 - 7) / 2) : 1.5 * std::pow (2, (i0 - 8) / 2);
		const bool ruido = val (RUIDO) > .5;
		const double fc = Estado::corte (centesimas (.4 + .35 * v), _sr);
		for (int i = 0; i < n; i++) {
			avanza (P_CORTE, si, false);
			double q = (p + i / negra) * f;
			q -= std::floor (q);
			const double a = q > .9 ? std::clamp ((q - .9505) / .05067, 0., 1.) : q < .0012 ? std::min (1., (q + .0495) / .05067) : 1 - std::clamp ((q - .4506) / .1013, 0., 1.), g = _paso[P_CORTE].g;
			for (int c = 0; c < 2; c++) x[i][c] += g * ((x[i][c] + (ruido ? _siseo[c].tic (azar (), fc, .1, false) : 0)) * a - x[i][c]);
		}
	}

	// ---- eco
	std::vector<float> _eco[2];
	double _ecoA[2] = {}, _ecoB[2] = {}, _ecoD = -1, _ecoDv = 0, _ecoY = 0;
	int _ecoF = 0;
	int64_t _ecoN = 0; // muestras desde que se puso: con la realimentación arriba, a las quince vueltas el bucle se congela
	void ecos (double (*x)[2], int n, double negra)
	{
		const bool si = puesto (ECO);
		if (!si && _paso[P_ECO].g <= 0) {
			if (_ecoD > 0) { for (auto& v : _eco) std::fill (v.begin (), v.end (), 0.f); _ecoD = -1; for (int c = 0; c < 2; c++) _ecoA[c] = _ecoB[c] = 0; }
			return;
		}
		static const double R[3][5] = { { 2.6666667, 4, 5.3333333, 8, 16 }, { 4, 6, 8, 12, 16 }, { 1.5, 3, 6, 12, 24 } };
		static const double FIN[9][2] = { { .714, 21.333333 }, { .74, 32 }, { .771, 48 }, { .8135, 42.666667 }, { .8455, 64 }, { .876, 96 }, { .9135, 85.333333 }, { .952, 128 }, { .9865, 192 } };
		const double X = equis (ECO), y = centesimas (ygriega (ECO));
		double r = R[(int) val (ECO_TIEMPO)][parte (X / .714, 5)];
		for (auto& q : FIN) if (X >= q[0]) r = q[1];
		const int mas = (int) _eco[0].size () - 1;
		const double D = std::clamp (std::round (4 / r * negra) - 1, 2., (double) mas - 2), fundido = .02 * _sr;
		if (_ecoD < 0) _ecoD = _ecoDv = D, _ecoF = (int) fundido, _ecoY = y, _ecoN = 0;
		if (D != _ecoD && _ecoF >= fundido) _ecoDv = _ecoD, _ecoD = D, _ecoF = 0;
		const double a = std::tan (PI * 84.872 / _sr), A = a / (1 + a), b = std::tan (PI * std::min (8460.9, .45 * _sr) / _sr), B = b / (1 + b);
		_ecoN += n;
		const bool para = y > .915 && _ecoN > 15 * _ecoD;
		for (int i = 0; i < n; i++) {
			avanza (P_ECO, si, false);
			_ecoY += (y - _ecoY) * 48 / _sr;
			if (std::fabs (y - _ecoY) < 1e-5) _ecoY = y;
			const double C = 5.80034 * _ecoY * _ecoY * _ecoY, moja = .60 - std::floor (28 * y - (y < 1 ? 1e-5 : 0)) * .01, g = _paso[P_ECO].g;
			const int64_t w = _w + i;
			const double k = std::min (1., _ecoF / fundido);
			if (_ecoF < fundido) _ecoF++;
			for (int c = 0; c < 2; c++) {
				double v = _eco[c][(w - (int64_t) _ecoD) & mas];
				if (k < 1) v = v * k + _eco[c][(w - (int64_t) _ecoDv) & mas] * (1 - k);
				double h = (v - _ecoA[c]) * A;
				const double lo = h + _ecoA[c];
				_ecoA[c] = lo + h;
				v -= lo;
				h = (v - _ecoB[c]) * B;
				v = h + _ecoB[c];
				_ecoB[c] = v + h;
				const double u = 4.227579 * x[i][c] + C * v;
				_eco[c][w & mas] = para ? _eco[c][(w - (int64_t) _ecoD) & mas] : (float) (.357996 * (std::fabs (u) < 1.5 ? u - 4 / 27. * u * u * u : u < 0 ? -1 : 1));
				x[i][c] += g * moja * v;
			}
		}
	}

	// ---- sala
	Reverb _sala;
	double _seco = -1, _moja = 0, _abre = 0;
	bool _sucia = false;
	void sala (double (*x)[2], int n)
	{
		const bool si = puesto (SALA);
		if (!si && _paso[P_SALA].g <= 0) {
			if (_sucia) _sala.limpiar (), _sucia = false;
			_seco = -1;
			return;
		}
		_sucia = true;
		const double y = ygriega (SALA), t = nudos (equis (SALA), { { 0, 1 }, { .434, 5 }, { .659, 20 }, { .8485, 200 }, { 1, 200 } });
		static const int COLOR[3] = { 1, 0, 2 };
		_sala.ajusta (t, COLOR[(int) val (SALA_COLOR)], y > .755);
		const double u = std::clamp ((y - .375) / .125, 0., 1.), seco = 1 - std::pow (u, 2.35);
		const double moja = nudos (y, { { 0, 0 }, { .1, .0104 }, { .2, .0207 }, { .3, .0319 }, { .375, .0399 }, { .42, .0439 }, { .5, .0507 }, { .6, .0529 }, { .67, .0545 }, { .76, .0565 }, { 1, .0565 } }) / .0507;
		const double abre = nudos (y, { { 0, 1 }, { .67, 1 }, { .71, .5 }, { .74, .2 }, { .76, 0 }, { 1, 0 } });
		if (_seco < 0) _seco = seco, _moja = moja, _abre = abre;
		const double k = 48 / _sr;
		for (int i = 0; i < n; i++) {
			avanza (P_SALA, si, true);
			_seco += k * (seco - _seco), _moja += k * (moja - _moja), _abre += k * (abre - _abre);
			double o[2];
			_sala.tic (x[i], _abre, o);
			for (int c = 0; c < 2; c++) x[i][c] += _paso[P_SALA].g * (x[i][c] * (_seco - 1) + o[c] * _moja);
		}
	}

	// ---- ventana
	struct Chispa { float x, y, vx, vy, r, vida; };
	std::vector<Chispa> _chispas[2];
	std::vector<Punto> _rastro[2];
	std::chrono::steady_clock::time_point _antes {};
	int _lista = -1, _ultimo = REVES;
	uint32_t _suerte = 7;
	float suerte () { _suerte = _suerte * 1103515245u + 12345u; return (_suerte >> 8 & 0xffff) / 65535.f; }
	float arriba () const { return val (AJUSTES) > .5 ? 72 : 6; }
	void panel (Lienzo& l, int lado);
	void opciones (Lienzo& l);
};

constexpr float PX[2] = { 8, 665 }, PAN = 355, FIN = 329, RX[2] = { 373, 591 };
constexpr float CABEZA = 38;
const Color FONDO = Color::hex (0x272928), NEGRO = Color::hex (0x151618), LETRA = Color::hex (0x9b9b9b), TENUE = Color::hex (0x555758), ROSA = Color::hex (0xcb4fbd), MORADO = Color::hex (0x4a223e);

void Remix::raton (int z, int fase, float x, float y, bool, bool)
{
	const float y0 = arriba ();
	auto pon = [&] (int i, double v) { mandar.push_back ({ i, v }); };
	if (z < 2) { // panel
		const int e = (int) val (PANEL_IZQ + z);
		const float a = y0 + CABEZA, b = FIN;
		if (fase < 2) {
			pon (3 * e, std::clamp ((x - PX[z]) / PAN, 0.f, 1.f) * 100);
			pon (3 * e + 1, std::clamp ((b - y) / (b - a), 0.f, 1.f) * 100);
			if (!fase) pon (3 * e + 2, 1);
		} else if (val (CIERRA_IZQ + z) < .5) pon (3 * e + 2, 0);
	} else if (z < 4) { // título: abre la lista
		if (!fase) _lista = _lista == z - 2 ? -1 : z - 2;
	} else if (z < 6) { // candado
		if (fase) return;
		const int k = z - 4;
		const bool si = val (CIERRA_IZQ + k) < .5;
		pon (CIERRA_IZQ + k, si);
		if (!si) pon (3 * (int) val (PANEL_IZQ + k) + 2, 0);
	} else if (z < 8) { // cápsulas
		const int q = z == 6 ? CORTE : MUESTREO;
		_ultimo = q;
		if (fase < 2) pon (q, std::clamp ((FIN - 8 - y) / (FIN - y0 - 16), 0.f, 1.f) * 100);
		if (fase != 1) pon (q + 1, !fase);
	} else if (z == 8) { // limpia
		if (fase) return;
		for (int e = 0; e < EFECTOS; e++) pon (3 * e + 2, 0);
		for (int i : { CORTE_ON, MUESTREO_ON, REVES_ON, RASCA_ON, FRENO_ON, CIERRA_IZQ, CIERRA_DER }) pon (i, 0);
	} else if (z >= 10 && z < 13) { // botones, con dos mitades
		const int q = REVES + 2 * (z - 10);
		_ultimo = q;
		if (!fase) pon (q, x >= 514);
		if (fase != 1) pon (q + 1, !fase);
	} else if (z >= 20) { // lista de efectos
		if (fase) return;
		const int k = (z - 20) / 6, e = (z - 20) % 6, otro = (int) val (PANEL_IZQ + 1 - k), era = (int) val (PANEL_IZQ + k);
		_lista = -1;
		if (e == era) return;
		pon (3 * era + 2, 0);
		if (e == otro) pon (3 * e + 2, 0), pon (PANEL_IZQ + 1 - k, era);
		pon (PANEL_IZQ + k, e);
		pon (CIERRA_IZQ + k, 0);
	}
}

/** Una figura de negra. */
void negra (Lienzo& l, float x, float y, float k, Color c)
{
	Trazado t;
	t.partes.emplace_back ();
	for (int i = 0; i < 20; i++) {
		const float a = 2 * PI_F * i / 20, u = 3.1f * k * std::cos (a), v = 2.2f * k * std::sin (a);
		t.linea (x + u * .9f + v * .43f, y + v * .9f - u * .43f);
	}
	l.rellenar (t, c);
	l.linea (x + 2.6f * k, y - .6f * k, x + 2.6f * k, y - 11 * k, .9f * k, c);
}
void candado (Lienzo& l, float x, float y, bool cerrado)
{
	const Color c = cerrado ? ROSA : LETRA;
	l.redondo (x - 7, y, 14, 10.5f, 1.6f, c);
	const float d = cerrado ? 0 : .5f;
	l.arco (x + d, y - 4.5f, 4.2f, PI_F, 2 * PI_F, 1.5f, c);
	l.rect (x + d - 4.95f, y - 4.6f, 1.5f, cerrado ? 5 : 3, c);
	l.rect (x + d + 3.45f, y - 4.6f, 1.5f, 5, c);
}

void Remix::panel (Lienzo& l, int z)
{
	const float x = PX[z], y = arriba (), a = y + CABEZA, h = FIN - a;
	const int e = (int) val (PANEL_IZQ + z);
	const bool vivo = puesto (e), cierra = val (CIERRA_IZQ + z) > .5;
	l.redondo (x, y, PAN, FIN - y, 5, NEGRO);
	const float cx = z ? x : x + PAN - 55, tx = z ? x + 56 : x, tan = PAN - 56;
	l.rect (x, a - 1, PAN, 1, FONDO);
	l.rect (z ? x + 55 : x + PAN - 56, y, 1, CABEZA - 1, FONDO);
	l.texto (NOMBRES[e], tx + tan / 2, y + 23.2f, 11.8f, LETRA, Centro);
	candado (l, cx + 28.5f, y + 18, cierra);
	zonas.push_back ({ Zona::Raton, 2 + z, tx, y, tan, CABEZA - 1 });
	zonas.push_back ({ Zona::Raton, 4 + z, cx, y, 55, CABEZA - 1 });

	if (_lista == z) {
		static const int ORDEN[6] = { FILTRO, REPITE, VAIVEN, SALA, ORBITA, ECO };
		for (int i = 0; i < 6; i++) {
			const float w = PAN / 2, k = h / 3, X = x + w * (i & 1), Y = a + k * (i / 2);
			l.rect (X, Y, w - (i & 1 ? 0 : 1), k - 1, ORDEN[i] == e ? Color::hex (0x3c3b41) : Color::hex (0x2a2c2b));
			l.texto (NOMBRES[ORDEN[i]], X + w / 2, Y + k / 2 + 4, 11.8f, LETRA, Centro);
			zonas.push_back ({ Zona::Raton, 20 + 6 * z + ORDEN[i], X, Y, w, k });
		}
		return;
	}
	if (vivo) {
		l.redondo (x, a, PAN, h, 5, MORADO);
		l.rect (x, a, PAN, 8, MORADO);
	}
	if (e == SALA || e == ECO) {
		const float m = h * .255f;
		l.rect (x, a, PAN, m, vivo ? Color::hex (0x51354b) : Color (1, 1, 1, .012f));
		l.rect (x + 12, a + m - .5f, PAN - 24, 1, Pintura::lineal (x + 12, 0, x + PAN - 12, 0, { { 0, Color::hex (0x6a3d5e, 0) }, { .3f, Color::hex (vivo ? 0x8a4f80 : 0x54344c) }, { .7f, Color::hex (vivo ? 0x8a4f80 : 0x54344c) }, { 1, Color::hex (0x6a3d5e, 0) } }));
	}
	// rejilla, que se apaga hacia los bordes
	const Color raya = vivo ? Color (1, 1, 1, .1f) : Color::hex (0x303335);
	auto vertical = [&] (float q, float fuerza = 1) { const float X = x + PAN * q; l.rect (X - .5f, a + 14, 1, h - 38, Pintura::lineal (0, a + 14, 0, FIN - 24, { { 0, raya.alfa (0) }, { .3f, raya.alfa (fuerza) }, { .72f, raya.alfa (fuerza) }, { 1, raya.alfa (0) } })); };
	auto horizontal = [&] (float q) { const float Y = a + h * q; l.rect (x + 14, Y - .5f, PAN - 30, 1, Pintura::lineal (x + 14, 0, x + PAN - 16, 0, { { 0, raya.alfa (0) }, { .3f, raya }, { .7f, raya }, { 1, raya.alfa (0) } })); };
	if (e == REPITE) for (int i = 1; i < 7; i++) vertical (.03f + .135f * i);
	else {
		if (e == VAIVEN) for (int i = 1; i < 8; i++) vertical (i / 8.f);
		else if (e == ECO) for (int i = 1; i < 6; i++) vertical (i / 7.f);
		else if (e == SALA) for (float q : { .25f, .5f, .75f }) vertical (q);
		else for (float q : { .2637f, .5f, .7362f }) vertical (q, q == .5f && !vivo ? 1.9f : 1);
		for (float q : { .27f, .5f, .735f }) if (q > .3f || (e != SALA && e != ECO)) horizontal (q);
	}
	static const char* const EJES[EFECTOS][2] = { { "CUTOFF", "RESONANCE" }, { "RATE", "DEPTH" }, { "RATE", "DEPTH" }, { "RATE", "MIX" }, { "TIME", "MIX" }, { "RATE", "FEEDBACK" } };
	const Color eje = vivo ? Color (1, 1, 1, .3f) : TENUE;
	l.texto (EJES[e][0], x + PAN / 2, FIN - 9, 12.4f, eje, Centro);
	l.texto_v (EJES[e][1], x + 13.5f, a + h / 2, 12.4f, eje);

	// la bola y su rastro
	l.recortar (x, a, PAN, h);
	const float bx = x + PAN * (float) equis (e), by = FIN - h * (float) ygriega (e);
	auto& rastro = _rastro[z];
	auto& chispas = _chispas[z];
	if (vivo) {
		rastro.push_back ({ bx, by });
		if (rastro.size () > 10) rastro.erase (rastro.begin ());
		if (chispas.size () < 26) chispas.push_back ({ bx + 20 * (suerte () - .5f), by + 20 * (suerte () - .5f), 60 * (suerte () - .5f), 60 * (suerte () - .3f), 2 + 6 * suerte (), 1 });
	} else rastro.clear ();
	for (auto& c : chispas) l.circulo (c.x, c.y, c.r * 1.4f, Pintura::radial (c.x, c.y, c.r * 1.4f, { { 0, Color::hex (0xf0a0ee, .85f * c.vida) }, { .5f, Color::hex (0xd060cc, .5f * c.vida) }, { 1, Color::hex (0xb040b0, 0) } }));
	for (size_t i = 0; i < rastro.size (); i++) {
		const float k = (i + 1.f) / rastro.size (), r = i + 1 == rastro.size () ? 34 : 14 + 12 * k;
		if (i + 1 < rastro.size () && std::hypot (rastro[i].x - bx, rastro[i].y - by) < 2) continue;
		l.circulo (rastro[i].x, rastro[i].y, r, Pintura::radial (rastro[i].x, rastro[i].y, r, { { 0, Color (1, 1, 1, k) }, { .55f, Color (1, 1, 1, k) }, { .75f, Color::hex (0xe9b6e6, .55f * k) }, { 1, Color::hex (0xc060c0, 0) } }));
	}
	l.sin_recorte ();
	zonas.push_back ({ Zona::Raton, z, x, a, PAN, h });
}

void Remix::opciones (Lienzo& l)
{
	const Color marco = Color::hex (0x1a1b1b), puesto_c = Color::hex (0x3b3b41), claro = Color::hex (0xc4c4c6);
	auto caja = [&] (int i, float x, float w, std::vector<std::pair<std::string, int>> op, bool notas, const char* titulo, float tx, bool fino = false) {
		const float a = w / op.size ();
		l.redondo (x, 6, w, 37, 5, marco);
		l.redondo (x + 1, 7, w - 2, 35, 4, Color::hex (0x2a2c2b));
		for (size_t k = 0; k < op.size (); k++) {
			const float X = x + a * k, c = X + a / 2;
			const bool si = (int) val (i) == op[k].second;
			if (k) l.rect (X - .5f, 7, 1, 35, marco);
			if (si && fino) { l.rect (X, 7, a, 35, Color::hex (0x5b2456)); l.rect (X + 1, 8, a - 2, 33, NEGRO); }
			else if (si) { l.redondo (X + (k ? .5f : 1), 7, a - (k ? 0 : .5f) - (k + 1 == op.size () ? 1.5f : 0), 35, k && k + 1 < op.size () ? 0 : 4, puesto_c); if (!k) l.rect (X + a / 2, 7, a / 2, 35, puesto_c); else if (k + 1 == op.size ()) l.rect (X + .5f, 7, a / 2, 35, puesto_c); }
			const Color t = si ? claro : LETRA;
			if (notas && k == 0) negra (l, c - 2, 29.5f, .95f, t);
			else if (notas && k == 1) { negra (l, c - 7, 29.5f, .95f, t); l.texto ("+T", c - 1, 26, 8.6f, t); }
			else l.texto (op[k].first, c, 29.5f, 11.6f, t, Centro);
			zonas.push_back ({ Zona::Opcion, i, X, 6, a, 37, (double) op[k].second });
		}
		l.texto (titulo, tx, 56.5f, 12, TENUE, Centro);
	};
	const std::vector<std::pair<std::string, int>> tiempos = { { "", 0 }, { "", 1 }, { "T", 2 } };
	for (int z = 0; z < 2; z++) {
		const int e = (int) val (PANEL_IZQ + z);
		auto en = [&] (float w) { return z ? 1019 - w : 8.f; };
		if (e == FILTRO) caja (FILTRO_MODO, en (167), 167, { { "Phat", 0 }, { "Classic", 1 } }, false, "FILTER: MODE", en (167) + 83);
		if (e == ORBITA) caja (ORBITA_MODO, en (167), 167, { { "Phaser", 0 }, { "Mixed", 1 }, { "Flanger", 2 } }, false, "ORBIT: MODE", en (167) + 83);
		if (e == SALA) caja (SALA_COLOR, en (167), 167, { { "Dark", 0 }, { "Med", 1 }, { "Bright", 2 } }, false, "REVERB: COLOR", en (167) + 83);
		if (e == VAIVEN) caja (VAIVEN_TIEMPO, en (167), 167, tiempos, true, "WOBBLE: TIME", en (167) + 83);
		if (e == REPITE) caja (REPITE_TIEMPO, en (167), 167, tiempos, true, "REPEATER: TIME", en (167) + 83);
		if (e == ECO) caja (ECO_TIEMPO, en (167), 167, tiempos, true, "DELAY: TIME", en (167) + 83);
	}
	if (_ultimo == CORTE) {
		caja (CORTE_TIEMPO, 374, 166, tiempos, true, "GATER", 514);
		l.texto ("Noise", 595, 29, 11.6f, LETRA, Der);
		const bool si = val (RUIDO) > .5;
		l.redondo (604, 11, 50, 29, 14.5f, si ? Color::hex (0x48484c) : Color::hex (0x1b1c1c));
		l.circulo (si ? 639.5f : 618.5f, 25.5f, 13, Color::hex (si ? 0x9b9b9b : 0x6a6b6b));
		zonas.push_back ({ Zona::Boton, RUIDO, 604, 11, 50, 29 });
	} else if (_ultimo == MUESTREO) caja (MUESTREO_MODO, 430, 167, { { "Extreme", 0 }, { "Classic", 1 } }, false, "DOWNSAMPLER: MODE", 514);
	else {
		static const char* const T[3] = { "REVERSE: TIME", "SCRATCH: TIME", "TAPE STOP: TIME" };
		const int k = (_ultimo - REVES) / 2;
		std::vector<std::pair<std::string, int>> op;
		for (int i = 0; i < 10; i++) op.push_back ({ params ()[REVES_IZQ].pasos[i], i });
		caja (REVES_IZQ + 2 * k + (val (_ultimo) >= .5), 314, 399, op, false, T[k], 513, true);
	}
}

void Remix::pintar (Lienzo& l)
{
	const auto ya = std::chrono::steady_clock::now ();
	const float dt = std::clamp (std::chrono::duration<float> (ya - _antes).count (), 0.f, .1f);
	_antes = ya;
	for (auto& v : _chispas) {
		for (auto& c : v) c.x += c.vx * dt, c.y += c.vy * dt, c.vida -= dt * 1.4f;
		v.erase (std::remove_if (v.begin (), v.end (), [] (const Chispa& c) { return c.vida <= 0; }), v.end ());
	}
	const bool ajustes = val (AJUSTES) > .5;
	const float y0 = arriba ();
	l.rect (0, 0, 1028, 335, FONDO);
	l.rect (0, 335, 1028, 36, Color::hex (0x1b1b1b));
	l.texto ("Remix FX", 513.5f, 356.5f, 19.5f, Color::hex (0xa8a8a8), Centro);
	if (ajustes) opciones (l);
	panel (l, 0);
	panel (l, 1);

	// cápsulas
	const Color raya = Color::hex (0x34373a);
	for (int k = 0; k < 2; k++) {
		const float x = RX[k], m = y0 + (FIN - y0) / 2;
		const int q = k ? MUESTREO : CORTE;
		const bool vivo = val (q + 1) > .5;
		if (ajustes && _ultimo == q) l.redondo (x - 1, y0 - 1, 66, FIN - y0 + 2, 33, Color::hex (0x5b2456));
		l.redondo (x, y0, 64, FIN - y0, 32, vivo ? MORADO : NEGRO);
		auto tenue = [&] (float Y) { l.rect (x + 5, Y - .5f, 54, 1, Pintura::lineal (x + 5, 0, x + 59, 0, { { 0, raya.alfa (0) }, { .3f, raya }, { .7f, raya }, { 1, raya.alfa (0) } })); };
		const float s = (FIN - y0) * .2435f;
		tenue (m - s), tenue (m), tenue (m + s);
		if (vivo) {
			const float Y = FIN - 8 - (FIN - y0 - 16) * (float) val (q) * .01f;
			l.recortar (x, y0, 64, FIN - y0);
			l.circulo (x + 32, Y, 30, Pintura::radial (x + 32, Y, 30, { { 0, Color (1, 1, 1, 1) }, { .5f, Color (1, 1, 1, .95f) }, { .75f, Color::hex (0xe9b6e6, .5f) }, { 1, Color::hex (0xc060c0, 0) } }));
			l.sin_recorte ();
		}
		std::vector<Punto> p;
		if (!k) {
			const float a = m + 10, b = m - 10, i = x + 16.5f;
			p = { { i, a }, { i + 2.8f, a }, { i + 2.8f, b }, { i + 7.4f, b }, { i + 7.4f, a }, { i + 12.6f, a }, { i + 12.6f, b }, { i + 17.4f, b }, { i + 17.4f, a }, { i + 21.8f, a }, { i + 21.8f, b }, { i + 26.6f, b }, { i + 26.6f, a }, { i + 29.6f, a } };
		} else {
			static const float E[] = { 0, .36f, .66f, .87f, 1, .87f, .5f, -.5f, -.8f, -1, -.72f, -.45f, 0 };
			static const float X[] = { 16.5f, 18.7f, 20.3f, 22.3f, 23.8f, 27.3f, 29.4f, 32.2f, 34.8f, 37.2f, 40.8f, 42.6f, 45, 48 };
			for (int i = 0; i < 13; i++) p.push_back ({ x + X[i], m - 11.5f * E[i] }), p.push_back ({ x + X[i + 1], m - 11.5f * E[i] });
		}
		l.trazar (p, 1.15f, Color::hex (0x9b9b9b));
		zonas.push_back ({ Zona::Raton, 6 + k, x, y0, 64, FIN - y0 });
	}

	// centro
	l.redondo (447, 113, 65, 38, 5, Color::hex (0x1b1c1c));
	l.redondo (448, 114, 63, 36, 4.5f, ajustes ? Color::hex (0x223c63) : Color::hex (0x282a29));
	const Color c = ajustes ? Color::hex (0x6fa5e6) : Color::hex (0xa2a2a2);
	const float pos[3] = { 486, 475.5f, 486 };
	for (int i = 0; i < 3; i++) {
		const float y = 125.2f + 7.1f * i;
		l.linea (469.5f, y, pos[i] - 2.9f, y, 1, c);
		l.linea (pos[i] + 2.9f, y, 492.5f, y, 1, c);
		l.arco (pos[i], y, 2.6f, 0, 2 * PI_F, 1.1f, c);
	}
	zonas.push_back ({ Zona::Boton, AJUSTES, 447, 113, 65, 38 });
	bool algo = false;
	for (int e = 0; e < EFECTOS; e++) algo |= puesto (e);
	for (int i : { CIERRA_IZQ, CIERRA_DER }) algo |= val (i) > .5;
	l.redondo (516, 113, 65, 38, 5, Color::hex (0x202221));
	l.redondo (517, 114, 63, 36, 4.5f, Color::hex (0x282a29));
	l.texto ("RESET", 549, 136, 11, algo ? ROSA : Color::hex (0x606261), Centro);
	zonas.push_back ({ Zona::Raton, 8, 516, 113, 65, 38 });

	l.redondo (447, 159, 134, 170, 5, NEGRO);
	for (int i = 0; i < 3; i++) {
		const int q = REVES + 2 * i;
		const float y = 159 + 57 * i, h = 56;
		const bool vivo = val (q + 1) > .5;
		const float x = val (q) >= .5 ? 514 : 447;
		if (vivo) l.redondo (x, y, 67, h, 4, MORADO);
		if (ajustes && _ultimo == q) l.marco (x + (x > 500 ? 0 : 1), y + 1, 65.5f, h - 2, 3, 1, Color::hex (0x5b2456));
		if (i) l.rect (447, y - 1, 134, 1, Color::hex (0x2b2d2c));
		zonas.push_back ({ Zona::Raton, 10 + i, 447, y, 134, 56 });
	}
	const Color g = Color::hex (0x9d9d9d);
	l.rellenar ([] { Trazado t; t.partes.push_back ({ { 503.5f, 187 }, { 523.5f, 176 }, { 523.5f, 198 } }); return t; } (), g);
	l.trazar ({ { 503.8f, 187 }, { 523, 176.4f }, { 523, 197.6f } }, 1.6f, g, true);
	l.circulo (513.8f, 244, 12, g);
	l.circulo (513.8f, 244, 4, NEGRO);
	l.circulo (513.8f, 244, 2, g);
	l.circulo (513.8f, 244, .8f, NEGRO);
	l.trazar ({ { 528, 231.5f }, { 525, 241.5f }, { 520.8f, 244 } }, 4.6f, NEGRO);
	l.trazar ({ { 527.8f, 231.5f }, { 525, 241.3f }, { 520.8f, 244 } }, 1.5f, g);
	l.redondo (503, 290.5f, 22, 22, 1.8f, g);
}

} // namespace

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Remix> (); }
