// Match EQ: aprende el espectro de dos sonidos y calcula el filtro que lleva uno al otro.
// Curvas de 100 puntos por década. El módulo se lleva a 4096 bins y de ahí sale un núcleo de 2048
// muestras: simétrico con ventana de Hann, o de fase mínima (medido en Logic).
#include "nucleo/conv.hpp"
#include <chrono>
using namespace ol;

namespace {

enum { ANALIZA, POSICION, APR_ACT, APR_REF, FASE, IGUALA, APLICA, ENLACE, SUAVE, CANAL, OCULTA, VISTA, EXTREMOS, LF0, LF1, HF0, HF1 };
enum { V_ACT, V_REF, V_EQ };
constexpr int NP = 400; // el punto 0 es 0 Hz; los demás, 20·10^((i-1)/100)
const double SUAVES[] = { 0, .5, 1, 2, 3, 4, 6, 9, 12, 18, 24 };

double hz_de (int i) { static const std::vector<double> t = [] { std::vector<double> v (NP); for (int k = 1; k < NP; k++) v[k] = 20 * std::pow (10., (k - 1) / 100.); return v; } (); return t[i]; }

using Curva = std::vector<double>;
struct Guardada { // la escribe un hilo y la leen los demás
	std::atomic<float> v[2][NP] = {};
	void pon (int c, const Curva& x) { for (int i = 0; i < NP; i++) v[c][i].store ((float) x[i], std::memory_order_relaxed); }
	Curva lee (int c) const { Curva x (NP); for (int i = 0; i < NP; i++) x[i] = v[c][i].load (std::memory_order_relaxed); return x; }
	bool vacia () const { for (auto& c : v) for (auto& x : c) if (x.load (std::memory_order_relaxed) != 0) return false; return true; }
	void borra () { for (auto& c : v) for (auto& x : c) x.store (0, std::memory_order_relaxed); }
};

/** De potencias por bin a los puntos: el mayor de la banda, o entre bins cuando no cae ninguno. */
Curva a_puntos (const std::vector<double>& p, double hz_bin)
{
	const int n = (int) p.size ();
	Curva v (NP);
	auto db_de = [&] (int b) { return 10 * std::log10 (std::max (p[std::clamp (b, 0, n - 1)], 1e-20)); };
	for (int i = 0; i < NP; i++) {
		const double x = hz_de (i) / hz_bin;
		const int a = i ? (int) std::ceil (x * .98855) : 0, z = i ? std::min ((int) (x * 1.01158), n - 1) : 0;
		if (a <= z) { double m = 0; for (int b = a; b <= z; b++) m = std::max (m, p[b]); v[i] = 10 * std::log10 (std::max (m, 1e-20)); }
		else { const int b = (int) x; v[i] = db_de (b) + (db_de (b + 1) - db_de (b)) * (x - b); }
	}
	return v;
}

/** Media de la potencia de los dos canales, con ventana de Hann y a medio paso. */
class Aprende {
public:
	void preparar (int n) { _n = n; _hop.assign ((size_t) 2 * n, 0.f); _z.resize (n); borrar (); }
	void borrar ()
	{
		std::fill (_hop.begin (), _hop.end (), 0.f);
		for (auto& s : suma) s.assign (_n / 2 + 1, 0.);
		_i = _van = 0; veces = 0;
	}
	/** Cierto cuando ha entrado un cuadro nuevo en la media. */
	bool meter (float l, float r)
	{
		_hop[2 * _i] = l; _hop[2 * _i + 1] = r;
		_i = (_i + 1) % _n;
		if (++_van < _n / 2) return false;
		_van = 0;
		for (int k = 0; k < _n; k++) {
			const int q = (_i + k) % _n;
			_z[k] = Complejo (_hop[2 * q], _hop[2 * q + 1]) * ((.5 - .5 * std::cos (2 * PI * k / _n)) * 2 / _n);
		}
		fft (_z, false);
		for (int b = 0; b <= _n / 2; b++) {
			const Complejo x = _z[b], y = std::conj (_z[(_n - b) % _n]);
			suma[0][b] += std::norm (x + y) / 4;
			suma[1][b] += std::norm (x - y) / 4;
		}
		veces++;
		return true;
	}
	Curva puntos (int c, double sr) const { std::vector<double> p (suma[c]); for (double& x : p) x /= std::max (veces, 1); return a_puntos (p, sr / _n); }
	std::vector<double> suma[2];
	int veces = 0;
private:
	int _n = 4096, _i = 0, _van = 0;
	std::vector<float> _hop;
	std::vector<Complejo> _z;
};

class Igualador final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Match EQ", "Fx|EQ", { 0x4f4c4551, 0x4d617463, 0x68457100, 0x00000001 }, 1028, 407, true };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> no_si = { "Off", "On" };
		static const std::vector<Param> p = {
			{ "Analyzer On/Off", "", 0, 1, 1, Escala::Pasos, 0, no_si },
			{ "Analyzer Position", "", 0, 1, 0, Escala::Pasos, 0, { "Pre", "Post" } },
			{ "Learn Current", "", 0, 1, 0, Escala::Pasos, 0, no_si },
			{ "Learn Reference", "", 0, 1, 0, Escala::Pasos, 0, no_si },
			{ "Phase", "", 0, 2, 0, Escala::Pasos, 0, { "Linear", "Minimal", "Minimal Zero Latency" } },
			{ "Match", "", 0, 1, 0, Escala::Pasos, 0, no_si },
			{ "Apply", "%", -100, 200, 100, Escala::Lineal, 0 },
			{ "Channel Link", "%", 0, 100, 100, Escala::Lineal, 0 },
			{ "Smoothing", "", 0, 10, 5, Escala::Pasos, 0, { "0.0", "0.5", "1.0", "2.0", "3.0", "4.0", "6.0", "9.0", "12.0", "18.0", "24.0" } },
			{ "Channel", "", 0, 2, 0, Escala::Pasos, 0, { "L&R", "L", "R" } },
			{ "Hide Others", "", 0, 1, 1, Escala::Pasos, 0, no_si },
			{ "View", "", 0, 2, 0, Escala::Pasos, 0, { "Current", "Reference", "EQ Curve" } },
			{ "Fade Extremes", "", 0, 1, 0, Escala::Pasos, 0, no_si },
			{ "LF Bottom", "Hz", 20, 10000, 20, Escala::Log, 0 },
			{ "LF Top", "Hz", 20, 10000, 100.2, Escala::Log, 0 },
			{ "HF Bottom", "Hz", 20, 20000, 10020, Escala::Log, 0 },
			{ "HF Top", "Hz", 20, 20000, 20000, Escala::Log, 0 },
		};
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr;
		_n = 4096;
		while (_n < 4096 * sr / 50000) _n *= 2;
		_np = 1;
		while (_np < NP && hz_de (_np) < sr / 2) _np++;
		_c.preparar (_n / 2, sr);
		for (auto& a : _aprende) a.preparar (_n);
		_paso = 1 / (.02 * sr);
		_esp.techo = std::min (sr / 2, 24000.);
		_sucio = true;
		limpiar ();
	}
	void limpiar () override { _c.limpiar (); memset (_linea, 0, sizeof _linea); _i = 0; _mezcla = 1; }
	int latencia () const override { const int f = (int) val (FASE); return f == 0 ? _n / 4 + Conv::B : f == 1 ? Conv::B : 0; }
	bool animado () const override { return val (ANALIZA) > .5 || val (APR_ACT) > .5 || val (APR_REF) > .5; }

	void procesar (const float* const* in, float* const* out, const float* const* lat, int n) override
	{
		const bool ana = val (ANALIZA) > .5, post = val (POSICION) > .5;
		const bool ap[2] = { val (APR_ACT) > .5, val (APR_REF) > .5 };
		if (lat) { float m = 0; for (int i = 0; i < n; i++) m = std::max ({ m, std::fabs (lat[0][i]), std::fabs (lat[1][i]) }); if (m > 1e-6f) _hay_lat = (int) _sr; else _hay_lat = std::max (0, _hay_lat - n); }
		else _hay_lat = 0;
		for (int k = 0; k < 2; k++) { if (ap[k] && !_ap[k]) _aprende[k].borrar (); _ap[k] = ap[k]; }
		for (int i = 0; i < n; i++) {
			if (!(_cuenta++ & 63)) revisar ();
			const float x[2] = { in[0][i], in[1][i] };
			float y[2];
			if (ana && !post) _esp.meter (x[0], x[1]);
			for (int k = 0; k < 2; k++) if (ap[k]) {
				const bool sc = k == 1 && _hay_lat > 0; // la referencia puede venir de la cadena lateral
				if (_aprende[k].meter (sc ? lat[0][i] : x[0], sc ? lat[1][i] : x[1]) && !(_aprende[k].veces & 1)) {
					for (int c = 0; c < 2; c++) (k ? _ref : _act).pon (c, _aprende[k].puntos (c, _sr));
					_sucio = true;
				}
			}
			_c.tic (x, y);
			if (_directa) {
				_i = (_i + Conv::B - 1) % Conv::B;
				for (int c = 0; c < 2; c++) {
					_linea[c][_i] = _linea[c][_i + Conv::B] = x[c];
					double s = 0, v = 0;
					for (int q = 0; q < Conv::B; q++) s += _cabeza[c][q] * _linea[c][_i + q];
					if (_mezcla < 1) { for (int q = 0; q < Conv::B; q++) v += _vieja[c][q] * _linea[c][_i + q]; s = v + (s - v) * _mezcla; }
					y[c] += (float) s;
				}
				_mezcla = std::min (1., _mezcla + _paso);
			}
			out[0][i] = y[0]; out[1][i] = y[1];
			if (ana && post) _esp.meter (y[0], y[1]);
		}
	}

	void guardar (std::vector<uint8_t>& d) const override
	{
		for (const Guardada* g : { &_act, &_ref, &_mod }) for (int c = 0; c < 2; c++) for (int i = 0; i < NP; i++) {
			const float x = g->v[c][i].load (std::memory_order_relaxed);
			d.insert (d.end (), (const uint8_t*) &x, (const uint8_t*) &x + 4);
		}
	}
	void cargar (const uint8_t* d, size_t n) override
	{
		if (n != 6 * NP * 4) return;
		for (Guardada* g : { &_act, &_ref, &_mod }) for (int c = 0; c < 2; c++) for (int i = 0; i < NP; i++, d += 4) {
			float x;
			memcpy (&x, d, 4);
			g->v[c][i].store (std::isfinite (x) ? std::clamp (x, -300.f, 300.f) : 0.f, std::memory_order_relaxed);
		}
		cambiado ();
	}
	std::vector<std::pair<int, double>> seguir (int i) override
	{
		std::vector<std::pair<int, double>> v;
		auto cambia = [&] (int p, double x) { if (val (p) != x) v.push_back ({ p, x }); };
		if ((i == APR_ACT || i == APR_REF || i == IGUALA) && val (i) > .5) {
			for (int o : { APR_ACT, APR_REF, IGUALA }) if (o != i) cambia (o, 0);
			cambia (VISTA, i == APR_ACT ? V_ACT : i == APR_REF ? V_REF : V_EQ);
		}
		return v;
	}
	/** En EQ Curve se dibuja con el ratón una campana: arriba y abajo su altura; con Mayúsculas, su anchura. */
	void raton (int, int fase, float x, float y, bool mayus, bool alt) override
	{
		if (fase == 0) {
			_tira = false;
			if (alt) { for (int c = 0; c < 2; c++) if (toca (c)) _mod.pon (c, Curva (NP)); cambiado (); return; }
			for (int c = 0; c < 2; c++) _antes_mod[c] = _mod.lee (c);
			_fx = 20 * std::pow (10., (x - X20) / DECADA);
			_g = 0; _q = 4.29; _y = y; _tira = true;
			return;
		}
		if (fase == 2 || !_tira) { _tira = false; return; }
		const float d = _y - y;
		_y = y;
		if (mayus) _q = std::clamp (_q * std::pow (2., d / 40), .3, 30.); else _g = std::clamp (_g + d * 60 / (Y1 - Y0), -30., 30.);
		for (int c = 0; c < 2; c++) if (toca (c)) {
			Curva v = _antes_mod[c];
			const double A = std::pow (10., _g / 40);
			for (int i = 1; i < NP; i++) {
				const double w = hz_de (i) / _fx, u = (1 - w * w) * (1 - w * w), a = w * A / _q, b = w / (A * _q);
				v[i] = std::clamp (v[i] + 10 * std::log10 ((u + a * a) / (u + b * b)), -60., 60.);
			}
			_mod.pon (c, v);
		}
		cambiado ();
	}
	std::vector<const char*> acciones (int id) override
	{
		if (id == 2) return { "Reset Manual Modifications" };
		return { id ? "Generate Reference Spectrum from Audio File…" : "Generate Current Spectrum from Audio File…", id ? "Clear Reference Spectrum" : "Clear Current Spectrum" };
	}
	bool accion (int id, int k) override
	{
		if (id < 2 && k == 0) return true;
		(id == 0 ? _act : id == 1 ? _ref : _mod).borra ();
		cambiado ();
		return false;
	}
	void audio (int id, const std::vector<float>* v, double sr) override
	{
		auto a = std::make_unique<Aprende> ();
		a->preparar (4096);
		for (size_t i = 0; i < v[0].size (); i++) a->meter (v[0][i], v[1][i]);
		if (!a->veces) return;
		for (int c = 0; c < 2; c++) (id ? _ref : _act).pon (c, a->puntos (c, sr));
		cambiado ();
	}
	void pintar (Lienzo& l) override;

private:
	static constexpr float X20 = 35.3f, DECADA = 293.1f, X0 = 37, X1 = 938, Y0 = 40, Y1 = 281;
	double _sr = 48000, _paso = .001, _mezcla = 1;
	int _n = 4096, _np = 309, _i = 0, _hay_lat = 0;
	uint32_t _cuenta = 0;
	Conv _c;
	Aprende _aprende[2];
	bool _ap[2] = {}, _directa = false;
	Guardada _act, _ref, _mod;
	std::atomic<bool> _sucio { true };
	double _clave[10] = {};
	double _cabeza[2][Conv::B] = {}, _vieja[2][Conv::B] = {};
	float _linea[2][2 * Conv::B] = {};
	Espectro _esp;
	std::chrono::steady_clock::time_point _antes {};
	Curva _antes_mod[2];
	double _fx = 1000, _g = 0, _q = 4.29;
	float _y = 0;
	bool _tira = false;

	void cambiado () { _sucio = true; cambios.fetch_add (1, std::memory_order_relaxed); }
	bool toca (int c) const { return val (CANAL) < .5 || (int) val (CANAL) == c + 1; }

	/** Doble promedio de anchura constante en octavas; en los extremos la curva se refleja. */
	Curva suavizar (Curva x) const
	{
		const double s = SUAVES[(int) val (SUAVE)], a = s / 4 * 100 / (12 * std::log2 (10.));
		if (s <= 0) return x;
		const int r = (int) std::ceil (a + 1);
		std::vector<double> w (r + 1);
		double t = 0;
		for (int k = 0; k <= r; k++) { w[k] = std::clamp (a - k + 1, 0., 1.); t += k ? 2 * w[k] : w[k]; }
		for (int v = 0; v < 2; v++) {
			Curva y (x);
			for (int i = 0; i < _np; i++) {
				double q = 0;
				for (int k = -r; k <= r; k++) { int j = i + k; if (j < 0) j = -j - 1; if (j >= _np) j = 2 * _np - 1 - j; q += w[std::abs (k)] * x[j]; }
				y[i] = q / t;
			}
			x = y;
		}
		return x;
	}
	double extremos (int i) const
	{
		if (val (EXTREMOS) < .5) return 1;
		auto pto = [&] (int p) { return (int) std::lround (1 + 100 * std::log10 (val (p) / 20)); };
		const bool min = val (LF0) < 20.5;
		const int a = min ? 0 : pto (LF0), b = pto (LF1), c = pto (HF0), d = pto (HF1);
		double g = 1;
		if (i <= b) { const double s = std::cos (PI / 2 * (b > a ? std::clamp ((b - i) / (double) (b - a), 0., 1.) : i < b)); g *= min ? s : s * s; }
		if (i >= c) { const double s = std::cos (PI / 2 * (d > c ? std::clamp ((i - c) / (double) (d - c), 0., 1.) : i > c)); g *= s * s; }
		return g;
	}
	/** La curva del filtro en dB, por canal. */
	void curva (Curva e[2]) const
	{
		const double L = val (ENLACE) / 100, ap = val (APLICA) / 100;
		for (int c = 0; c < 2; c++) e[c].assign (NP, 0);
		if (val (IGUALA) > .5) {
			for (int c = 0; c < 2; c++) { const Curva r = _ref.lee (c), a = _act.lee (c); for (int i = 0; i < _np; i++) e[c][i] = r[i] - a[i]; }
			double media = 0;
			int n = 0;
			for (int i = 0; i < _np && hz_de (i) < 20000.1; i++, n++) media += (e[0][i] + e[1][i]) / 2;
			media /= n;
			for (int i = 0; i < _np; i++) { const double m = (e[0][i] + e[1][i]) / 2; for (int c = 0; c < 2; c++) e[c][i] += (m - e[c][i]) * L - media; }
			for (int c = 0; c < 2; c++) { e[c] = suavizar (e[c]); for (int i = 0; i < _np; i++) e[c][i] *= extremos (i); }
		}
		const Curva m[2] = { _mod.lee (0), _mod.lee (1) }; // los retoques a mano no se suavizan
		for (int i = 0; i < _np; i++) for (int c = 0; c < 2; c++) e[c][i] = std::clamp ((e[c][i] + m[c][i] + ((m[0][i] + m[1][i]) / 2 - m[c][i]) * L) * ap, -120., 60.);
	}
	std::vector<double> nucleo (const Curva& e, int fase) const
	{
		const int N = _n;
		std::vector<double> A (_np), h (N / 2);
		for (int i = 0; i < _np; i++) A[i] = db (e[i]);
		std::vector<Complejo> z (N);
		for (int b = 0, j = 0; b < N / 2; b++) { // el primer bin tras cada punto toma su valor; los demás, entre puntos
			const double f = b * _sr / N;
			bool pasa = false;
			while (j < _np - 1 && hz_de (j + 1) <= f) { j++; pasa = true; }
			z[b] = pasa || j == _np - 1 ? A[j] : A[j] + (A[j + 1] - A[j]) * (f - hz_de (j)) / (hz_de (j + 1) - hz_de (j));
			if (b) z[N - b] = z[b];
		}
		fft (z, true);
		for (int k = 0; k < N; k++) { const int q = k < N / 2 ? k : k - N; const double c = std::abs (q) < N / 4 ? std::cos (PI * q / (N / 2)) : 0; z[k] = z[k].real () * c * c; }
		if (fase == 0) { for (int k = 0; k < N / 2; k++) h[k] = z[(k - N / 4 + N) % N].real (); return h; }
		fft (z, false); // fase mínima por el cepstrum
		for (auto& x : z) x = std::log (std::max (std::abs (x), 1e-7));
		z[N / 2] = 0;
		fft (z, true);
		for (int k = 0; k < N; k++) z[k] = z[k].real () * (k == 0 || k == N / 2 ? 1 : k < N / 2 ? 2 : 0);
		fft (z, false);
		for (auto& x : z) x = std::exp (x);
		z[N / 2] = 0;
		fft (z, true);
		const double fin = 889 * N / 4096., baja = 222 * N / 4096.;
		for (int k = 0; k < N / 2; k++) h[k] = z[k].real () * (fase == 2 ? std::clamp ((fin - k) / baja, 0., 1.) : 1);
		return h;
	}
	void revisar ()
	{
		static const int P[] = { FASE, IGUALA, APLICA, ENLACE, SUAVE, EXTREMOS, LF0, LF1, HF0, HF1 };
		for (int k = 0; k < 10; k++) if (_clave[k] != val (P[k])) _sucio = true;
		if (!_sucio || !_c.libre (0) || !_c.libre (1) || _mezcla < 1) return;
		_sucio = false;
		for (int k = 0; k < 10; k++) _clave[k] = val (P[k]);
		const int fase = (int) val (FASE);
		Curva e[2];
		curva (e);
		std::vector<double> h[2] = { nucleo (e[0], fase), {} };
		h[1] = e[1] == e[0] ? h[0] : nucleo (e[1], fase);
		for (int c = 0; c < 2; c++) {
			if (fase == 2) { // el principio se calcula muestra a muestra y así no hay retardo
				for (int q = 0; q < Conv::B; q++) { _vieja[c][q] = _directa ? _cabeza[c][q] : 0; _cabeza[c][q] = h[c][q]; }
				h[c].erase (h[c].begin (), h[c].begin () + Conv::B);
			}
			_c.poner (c, h[c]);
		}
		_directa = fase == 2;
		_mezcla = _directa ? 0 : 1;
	}
};

const Color GRIS = Color::hex (0x5f6d80), TXT = Color::hex (0xa9b6c9), AZUL = Color::hex (0x7f9fd0);

/** Aro abierto de los mandos deslizantes. */
void aro (Lienzo& l, float x, float y, bool tumbado)
{
	l.circulo (x, y, 9.8f, Color::hex (0x08101a));
	l.circulo (x, y, 8.6f, Color::hex (0xb4c6e2));
	l.circulo (x, y, 6.5f, Color::hex (0x26344a));
	for (float s : { -1.f, 1.f }) if (tumbado) l.rect (x + s * 7.6f - 1.4f, y - .6f, 2.8f, 1.2f, Color::hex (0x08101a)); else l.rect (x - .6f, y + s * 7.6f - 1.4f, 1.2f, 2.8f, Color::hex (0x08101a));
	l.rect (x - 1.8f, y - .4f, 3.6f, .8f, Color::hex (0x4d6285));
}

void Igualador::pintar (Lienzo& l)
{
	const int vista = (int) val (VISTA), canal = (int) val (CANAL);
	static thread_local std::vector<uint32_t> hecho;
	static thread_local float escala = 0;
	if (escala == l.s && hecho.size () == l.px.size ()) l.px = hecho;
	else {
		l.rect (0, 0, 1028, 407, Pintura::funcion ([] (float x, float y) {
			auto suave = [] (float t) { t = std::clamp (t, 0.f, 1.f); return t * t * (3 - 2 * t); };
			const float dx = std::max (std::fabs (x - 490) - 330, 0.f) / 190, dy = y < 110 ? (110 - y) / 140 : y > 235 ? (y - 235) / 110 : 0;
			const float k = suave (1 - std::hypot (dx, dy));
			const Color c = mezcla (mezcla (Color::hex (0x08101c), Color::hex (0x050f19), std::clamp ((y - 250) / 80, 0.f, 1.f)), Color::hex (0x1f2d40), k);
			const float n = ((int) (x * 2) % 5 == 0 ? .008f : 0) + ((int) (y * 2) % 5 == 0 ? .008f : 0);
			return Color (c.r + n * k, c.g + n * k, c.b + n * k);
		}));
		for (double f : { 50., 100., 200., 500., 1000., 2000., 5000., 10000., 20000. }) l.rect (X20 + DECADA * (float) std::log10 (f / 20) - .4f, Y0 - 7, .9f, Y1 - Y0 + 7, Pintura::lineal (0, Y0 - 7, 0, Y1, { { 0, Color (1, 1, 1, .02f) }, { .1f, Color (1, 1, 1, .075f) }, { .9f, Color (1, 1, 1, .06f) }, { 1, Color (1, 1, 1, .03f) } }));
		for (int k = 0; k < 12; k++) if (k != 6) l.rect (X0, Y0 + (Y1 - Y0) * k / 12 - .4f, X1 - X0, .9f, Color (1, 1, 1, k ? .055f : .1f));
		hecho = l.px;
		escala = l.s;
	}
	const float yc = (Y0 + Y1) / 2;
	auto xde = [] (double f) { return X20 + DECADA * (float) std::log10 (f / 20); };
	auto dibuja = [&] (auto alto, float base, Color relleno, Color filo, bool lleno) {
		Trazado t;
		std::vector<Punto> b;
		t.mover (X0, base);
		for (int i = 2; i < _np; i++) { const float x = std::max (X0, xde (hz_de (i))), y = std::clamp ((float) alto (i), Y0 - .5f, Y1 + .5f); if (x > X1) break; t.linea (x, y); b.push_back ({ x, y }); }
		if (b.empty ()) return;
		if (b.back ().x < X1) { b.push_back ({ X1, b.back ().y }); t.linea (X1, b.back ().y); }
		t.linea (X1, base);
		if (lleno) l.rellenar (t, relleno);
		l.trazar (b, 1.1f, filo);
	};
	// Primero los canales que no se eligen, más apagados
	const bool sin_act = _act.vacia (), sin_ref = _ref.vacia ();
	const Color rel[3] = { Color::hex (0x5fa9a8, .36f), Color::hex (0xb27fc4, .36f), Color::hex (0xd9cb62, .68f) }, filo[3] = { Color::hex (0x86bfbc), Color::hex (0xc49ad0), Color::hex (0xe0d680) };
	auto capa = [&] (int c0, int c1, float a) {
		const Color r = rel[vista].alfa (a), o = filo[vista].alfa (a);
		if (vista == V_EQ) {
			Curva e[2];
			curva (e);
			dibuja ([&] (int i) { return yc - (c0 == c1 || std::fabs (e[c0][i]) > std::fabs (e[c1][i]) ? e[c0][i] : e[c1][i]) * (Y1 - Y0) / 60; }, yc, r, o, true);
		} else {
			const Curva x = (vista ? _ref : _act).lee (c0), y = (vista ? _ref : _act).lee (c1);
			dibuja ([&] (int i) { return Y0 - std::max (x[i], y[i]) * (Y1 - Y0) / 60; }, Y1, r, o, vista ? !sin_ref : !sin_act);
		}
	};
	if (canal && val (OCULTA) < .5) capa (2 - canal, 2 - canal, .4f);
	capa (canal ? canal - 1 : 0, canal ? canal - 1 : 1, 1);
	// Espectro de lo que suena
	const auto ahora = std::chrono::steady_clock::now ();
	const double seg = std::min (.5, std::chrono::duration<double> (ahora - _antes).count ());
	_antes = ahora;
	if (val (ANALIZA) > .5) {
		_esp.calcular (_sr, 20, seg);
		std::vector<Punto> b;
		auto suelta = [&] { if (b.size () > 1) l.trazar (b, 1, Color::hex (0x8390a2)); b.clear (); };
		for (int p = 0; p < Espectro::P; p++) {
			if (_esp.db[p] < -90) { suelta (); continue; }
			b.push_back ({ std::max (X0, xde (_esp.hz (p))), std::clamp (Y0 - _esp.db[p] * (Y1 - Y0) / 60, Y0, Y1) });
		}
		suelta ();
	}
	l.rect (X0, yc - .5f, X1 - X0, 1, Color::hex (0xa9b8a8, vista == V_EQ ? .55f : .3f));

	// Escalas
	for (auto& m : { std::pair<const char*, double> { "50", 50 }, { "100", 100 }, { "200", 200 }, { "500", 500 }, { "1k", 1000 }, { "2k", 2000 }, { "5k", 5000 }, { "10k", 10000 }, { "20k", 20000 } }) l.texto (m.first, xde (m.second), yc + 13, 11, Color::hex (0xc4cfdd), Centro, .1f);
	l.texto ("20", X0, yc + 13, 11, Color::hex (0xc4cfdd), Izq, .1f);
	for (int k = 0; k <= 12; k++) {
		const float y = Y0 + (Y1 - Y0) * k / 12 + 4;
		l.texto (std::to_string (-5 * k), 17, y, 10.8f, Color::hex (0x8794a6), Centro);
		l.texto (std::to_string (vista == V_EQ ? 30 - 5 * k : -5 * k), 955.5f, y, 10.8f, Color::hex (vista == V_EQ ? 0x6b788b : 0x465366), Centro);
	}
	for (float x : { 17.f, 955.5f }) { const Color q = Color::hex (x < 100 ? 0x8794a6 : 0x465366); l.rect (x - 3.7f, 16.5f, 7.4f, 1.1f, q); l.rect (x - .55f, 13.3f, 1.1f, 7.4f, q); l.rect (x - 2, 294, 4, 1.1f, q); }
	if (vista == V_EQ) zonas.push_back ({ Zona::Raton, 0, X0, Y0, X1 - X0, Y1 - Y0 });

	// Fade Extremes
	l.redondo (36, 6, 17, 16.5f, 2, Color::hex (0x213149));
	if (val (EXTREMOS) > .5) l.trazar ({ { 40, 14.3f }, { 43.5f, 18 }, { 49, 9.8f } }, 1.8f, TXT);
	l.texto ("Fade Extremes", 60, 19.6f, 13.2f, Color::hex (val (EXTREMOS) > .5 ? 0xa9b6c9 : 0x4e5b6d));
	zonas.push_back ({ Zona::Boton, EXTREMOS, 34, 4, 124, 21 });

	// Ayuda
	const Color ay = Color::hex (0x98a5b7);
	if (sin_act && sin_ref && vista != V_EQ && val (APR_ACT) + val (APR_REF) < .5) {
		l.texto ("Click the Learn button to start analyzing audio input, or drag an audio file to either the Current or Reference area.", 487, 249, 13.2f, ay, Centro);
		l.texto ("You can also select an audio file using the Action menus.", 487, 270, 13.2f, ay, Centro);
	} else if (vista == V_EQ && !_mod.vacia ()) l.texto ("ALT click into display to reset manual modifications", 489, 270, 13.2f, ay, Centro);

	// Las tres fases del trabajo
	const float cx[4] = { 36, 330.5f, 633.5f, 938 };
	const char* nombre[3] = { "Current", "Reference", "EQ Curve" };
	const Color viva[3] = { Color::hex (0x2a636e), Color::hex (0x5a205f), Color::hex (0x5e5326) };
	for (int k = 2; k >= 0; k--) {
		Trazado t;
		const float a = cx[k], z = cx[k + 1], y0 = 284, y1 = 320, m = (y0 + y1) / 2;
		t.mover (a, y0); t.linea (z, y0);
		if (k < 2) t.linea (z + 12.5f, m);
		t.linea (z, y1); t.linea (a, y1);
		if (k) t.linea (a + 12.5f, m);
		l.rellenar (t, k == vista ? viva[k] : Color::hex (0x1b2839));
		if (k < 2) l.trazar ({ { z, y0 }, { z + 12.5f, m }, { z, y1 } }, 1.6f, Color::hex (0x070e18));
		const float tx[3] = { 183.5f, 488.5f, 784.5f };
		l.texto (nombre[k], tx[k], 308.6f, 19.6f, k == vista ? (k == 2 ? Color::hex (0xf3ecc4) : k ? Color::hex (0xe6b9ee) : Color::hex (0xb6ece6)) : Color::hex (0x66758a), Centro);
		if (k < 2) zonas.push_back ({ Zona::Accion, k, a, y0, z - a, 36 }); // aquí se pueden soltar archivos
		zonas.push_back ({ Zona::Opcion, VISTA, a, y0, z - a, 36, (double) k });
		if (k < 2) { // engranaje
			const float gx = k ? 353 : 47, gy = 295.6f;
			const Color g = k == vista ? (k ? Color::hex (0x92689a) : Color::hex (0x6b9aa3)) : Color::hex (0x5d6b80);
			for (int d = 0; d < 8; d++) { const float w = d * 3.14159265f / 4; l.linea (gx + 3.6f * std::cos (w), gy + 3.6f * std::sin (w), gx + 7.2f * std::cos (w), gy + 7.2f * std::sin (w), 2, g); }
			l.arco (gx, gy, 4, 0, 6.2831853f, 2, g);
			zonas.push_back ({ Zona::Accion, k, gx - 13, gy - 11, 27, 25 });
		}
		const int par = k == 0 ? APR_ACT : k == 1 ? APR_REF : IGUALA;
		const float bx[3] = { 260, 562, 870 };
		const bool on = val (par) > .5;
		l.redondo (bx[k] - .8f, 289.7f, 63.6f, 25.6f, 3.5f, Color::hex (0x07090f));
		l.redondo (bx[k] + .4f, 290.9f, 61.2f, 23.2f, 2.6f, on ? Pintura::lineal (0, 290, 0, 314, { { 0, Color::hex (0x94322a) }, { 1, Color::hex (0x852b24) } }) : Pintura (Color::hex (0x300f10)));
		l.texto (k == 2 ? "Match" : "Learn", bx[k] + 31, 306.8f, 13.2f, Color::hex (on ? 0xe7a79d : 0x8e3028), Centro);
		zonas.push_back ({ Zona::Boton, par, bx[k], 290, 62, 25 });
	}
	// Apply
	const float xa = 992, ya = Y1 - (float) (val (APLICA) + 100) * (Y1 - Y0) / 300, y00 = Y1 - (Y1 - Y0) / 3;
	l.rect (xa - .7f, Y0, 1.4f, Y1 - Y0, Color::hex (0x1b2738));
	l.rect (xa - 1, std::min (ya, y00), 2, std::fabs (ya - y00), AZUL);
	aro (l, xa, ya, true);
	zonas.push_back ({ Zona::Vertical, APLICA, xa - 16, Y0 - 9, 32, Y1 - Y0 + 18, 0, Y1 - Y0 });
	l.texto ("Apply", 991.5f, 305.6f, 13.2f, Color::hex (0x66748a), Centro);
	char t[32];
	auto cifra = [&] (float xd, float y) { const float w = l.ancho ("%", 10.4f); l.texto ("%", xd - w, y, 10.4f, Color::hex (0x8f9cb0)); l.texto (t, xd - w - 3.4f, y, 13.4f, TXT, Der); };
	snprintf (t, sizeof t, std::fabs (val (APLICA)) < .5 ? "0" : "%+.0f", val (APLICA));
	cifra (1013.5f, 325.8f);

	// Fila de abajo
	const Color bt = Color::hex (0x1e2c40);
	const bool an = val (ANALIZA) > .5;
	l.redondo (36, 359, 108, 27, 1.5f, an ? Pintura::lineal (0, 359, 0, 386, { { 0, Color::hex (0x33415a) }, { 1, Color::hex (0x2b384f) } }) : Pintura (Color::hex (0x142031)));
	l.texto ("Analyzer", 46, 377.8f, 13.4f, an ? Color::hex (0xc3d2ee) : GRIS, Izq, .1f);
	l.redondo (113, 363.5f, 26.5f, 13, 1.5f, Color::hex (0x141d2b));
	l.texto (val (POSICION) > .5 ? "POST" : "PRE", 126.3f, 373.3f, 8.6f, an ? Color::hex (0x9fb0cb) : GRIS, Centro, .1f);
	zonas.push_back ({ Zona::Boton, ANALIZA, 36, 359, 75, 27 });
	zonas.push_back ({ Zona::Boton, POSICION, 111, 359, 33, 27 });
	auto barra = [&] (int p, float x0, float x1, const char* n) {
		const float x = x0 + (x1 - x0) * (float) params ()[p].a_normal (val (p)), y = 372.5f;
		l.texto (n, x0, 353.8f, 13.2f, GRIS);
		l.rect (x0, y - .7f, x1 - x0, 1.4f, Color::hex (0x1b2738));
		l.rect (x0, y - 1, x - x0, 2, AZUL);
		aro (l, x, y, false);
		zonas.push_back ({ Zona::Horizontal, p, x0 - 9, y - 12, x1 - x0 + 18, 24, 0, x1 - x0 });
	};
	barra (SUAVE, 174, 367.5f, "Smoothing");
	l.texto (params ()[SUAVE].texto (val (SUAVE)), 367.5f, 353.8f, 13.4f, TXT, Der);
	barra (ENLACE, 601, 794, "Channel Link");
	snprintf (t, sizeof t, "%.0f", val (ENLACE));
	cifra (795, 353.8f);
	auto flechas = [&] (float x, Color c) { l.trazar ({ { x - 2.6f, 371 }, { x, 368.4f }, { x + 2.6f, 371 } }, 1, c); l.trazar ({ { x - 2.6f, 375 }, { x, 377.6f }, { x + 2.6f, 375 } }, 1, c); };
	l.texto ("Channel:", 395, 353.8f, 13.2f, GRIS);
	l.redondo (397, 359, 58, 27, 1.5f, bt);
	l.texto (params ()[CANAL].texto (val (CANAL)), 405.5f, 377.8f, 13.4f, Color::hex (0x8d9ab0));
	flechas (443.5f, Color::hex (0x8d9ab0));
	zonas.push_back ({ Zona::Menu, CANAL, 397, 359, 58, 27 });
	l.rect (455, 359, 130, 27, Color::hex (0x0f1b2a));
	const Color oc = Color::hex (canal ? 0x8d9ab0 : 0x33425a);
	l.redondo (467, 364, 17, 17, 2, Color::hex (canal ? 0x24354f : 0x1a2940));
	if (val (OCULTA) > .5) l.trazar ({ { 471.3f, 372.6f }, { 474.6f, 376.2f }, { 480, 367.8f } }, 1.8f, oc);
	l.texto ("Hide Others", 498, 377.8f, 13.4f, oc);
	if (canal) zonas.push_back ({ Zona::Boton, OCULTA, 465, 361, 118, 23 });
	l.texto ("Phase:", 828, 353.8f, 13.2f, GRIS);
	l.redondo (828, 359, 177, 27, 1.5f, bt);
	l.texto (params ()[FASE].texto (val (FASE)), 837, 377.8f, 13.4f, Color::hex (0x8d9ab0));
	flechas (993.5f, Color::hex (0x8d9ab0));
	zonas.push_back ({ Zona::Menu, FASE, 828, 359, 177, 27 });
}

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Igualador> (); }
