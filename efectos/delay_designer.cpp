// Delay Designer: hasta 26 golpes, cada uno con su tiempo, filtro, tono, posición y nivel.
#include "nucleo/retardo.hpp"
#include "nucleo/piezas.hpp"
#include <chrono>
using namespace ol;

namespace {

enum { SINCRO, REJILLA, SWING, VUELTA, VUELTA_DE, VUELTA_DB, SECO, ECO, VISTA, ELEGIDO, AUTOZOOM, ZOOM, INICIO, GOLPES };
enum { HAY, MS, PASO, NIVEL, MUDO, LADO, ANCHO, CRUZA, FILTRO, BAJO, ALTO, DOCE, RESO, TONO, SEMI, POR_GOLPE };
constexpr int N = 26;
constexpr int de (int g, int k) { return GOLPES + g * POR_GOLPE + k; }

const char* const REJILLAS[] = { "1/2", "1/2T", "1/4", "1/4T", "1/8", "1/8T", "1/16", "1/16T", "1/32", "1/32T", "1/64", "1/64T", "1/128", "1/128T" };
double redondas (int i) { return .5 / (1 << i / 2) * (i & 1 ? 2 / 3. : 1); }

/** Corte resonante de 6 o 12 dB por octava. Medido: el de 6 es un polo simple seguido de un realce en el corte. */
struct Corte {
	void pon (bool alto, bool doce, double f, double reso, double sr)
	{
		double k = std::tan (PI * std::min (f, sr * .49) / sr);
		_doce = doce;
		if (doce) {
			k *= alto ? 1 / 1.001188 : 1.001188;
			coefs (k, 1.4142 - .0131 * reso, alto ? 1 : 0, 0, alto ? 0 : 1);
			return;
		}
		static const double REALCE[] = { 0, .1553, .3123, .4733, .6307, .7632, .8882, 1.0111, 1.0863, 1.1443, 1.0947 };
		const double q = 1.4164 - .01312 * reso, p = std::clamp (reso / 10, 0., 9.9999), t = p - (int) p;
		const double ultimo = reso > 95 ? 1.1383 + (1.0947 - 1.1383) * (reso - 95) / 5 : 1.1443 + (1.1383 - 1.1443) * (reso - 90) / 5;
		coefs (k, q, 1, q + (reso > 90 ? ultimo : REALCE[(int) p] * (1 - t) + REALCE[(int) p + 1] * t), 1);
		_p = (1 - k) / (1 + k);
		_g = (alto ? 1 : k) / (1 + k);
		_n = alto ? -1 : 1;
	}
	double tic (int c, double x)
	{
		double* z = _z[c];
		if (!_doce) { const double y = _g * x + z[2]; z[2] = _n * _g * x + _p * y; x = y; }
		const double y = _b0 * x + z[0];
		z[0] = _b1 * x - _a1 * y + z[1];
		z[1] = _b2 * x - _a2 * y;
		return y;
	}
	void limpiar () { for (auto& c : _z) c[0] = c[1] = c[2] = 0; }

private:
	bool _doce = true;
	double _b0 = 1, _b1 = 0, _b2 = 0, _a1 = 0, _a2 = 0, _p = 0, _g = 1, _n = 1, _z[2][3] = {};
	/** (n2·s² + n1·s + n0) / (s² + q·s + 1), con s normalizada al corte. */
	void coefs (double k, double q, double n2, double n1, double n0)
	{
		const double d = 1 + q * k + k * k;
		_b0 = (n2 + n1 * k + n0 * k * k) / d;
		_b1 = 2 * (n0 * k * k - n2) / d;
		_b2 = (n2 - n1 * k + n0 * k * k) / d;
		_a1 = 2 * (k * k - 1) / d;
		_a2 = (1 - q * k + k * k) / d;
	}
};

/** Cruces ascendentes de la entrada, ya sin agudos: por ahí empalma el cambio de tono para que no se note. */
class Cruces {
public:
	void preparar (double sr)
	{
		const double w = 2 * PI * 1000 / sr, al = std::sin (w) * .70710678, k = 1 + al;
		_b = (1 - std::cos (w)) / 2 / k; _a1 = -2 * std::cos (w) / k; _a2 = (1 - al) / k;
		limpiar ();
	}
	void limpiar () { std::fill (_t.begin (), _t.end (), -1); _n = 0; for (auto& s : _z) s[0] = s[1] = 0; _y = 0; }
	void mete (double x, int64_t t)
	{
		for (auto& s : _z) { const double y = _b * x + s[0]; s[0] = 2 * _b * x - _a1 * y + s[1]; s[1] = _b * x - _a2 * y; x = y; }
		if (_y <= 0 && x > 0) _t[_n++ & (M - 1)] = t;
		_y = x;
	}
	/** El salto más largo, hasta max, entre el último cruce anterior a t y otro previo. */
	int salto (int64_t t, int max) const
	{
		size_t a = 0, b = std::min (_n, M);
		while (a < b) { const size_t m = (a + b) / 2; if (_t[(_n - 1 - m) & (M - 1)] <= t) b = m; else a = m + 1; }
		if (a >= std::min (_n, M)) return max;
		const int64_t c = _t[(_n - 1 - a) & (M - 1)];
		int64_t r = 0;
		for (size_t i = a + 1; i < std::min (_n, M); i++) { const int64_t d = c - _t[(_n - 1 - i) & (M - 1)]; if (d > max) break; r = d; }
		return r > max / 3 ? (int) r : max;
	}
private:
	static constexpr size_t M = 1 << 17;
	std::vector<int64_t> _t = std::vector<int64_t> (M, -1);
	size_t _n = 0;
	double _b = 0, _a1 = 0, _a2 = 0, _z[2][2] = {}, _y = 0;
};

/** Lectura a otra velocidad, con empalmes por fundido. */
struct Lector {
	double d = 0, va = 0, fundido = 1;
	int salto = 480;
	void limpiar (double r, double k) { d = r > 1 ? std::round (512 * k) : 9.5 * k; fundido = 1; salto = (int) (480 * k); }
};

struct Golpe {
	size_t ms = 0, antes = 0;
	double x = 1, g[2][2] = {}, r = 1;
	Corte c[2];
	Lector l;
	bool nuevo = true;
};

class Disenador final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Delay Designer", "Fx|Delay", { 0x4f4c444c, 0x44656c61, 0x79446573, 0x69670001 }, 737, 383, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static std::vector<std::string> n;
		static const std::vector<Param> p = [] {
			const std::vector<const char*> si = { "Off", "On" };
			std::vector<const char*> letras, con = { "None" };
			n.reserve (N * (POR_GOLPE + 2));
			for (int g = 0; g < N; g++) { n.push_back (std::string (1, (char) ('A' + g))); letras.push_back (n.back ().c_str ()); }
			for (int g = 0; g < N; g++) { n.push_back ("Tap " + n[g]); con.push_back (n.back ().c_str ()); }
			std::vector<Param> v = {
				{ "Sync", "", 0, 1, 1, Escala::Pasos, 0, si },
				{ "Grid", "", 0, 13, 6, Escala::Pasos, 0, std::vector<const char*> (REJILLAS, REJILLAS + 14) },
				{ "Swing", "%", 1, 99, 50, Escala::Lineal, 0 },
				{ "Feedback", "", 0, 1, 0, Escala::Pasos, 0, si },
				{ "Feedback Tap", "", 0, N, 0, Escala::Pasos, 0, con },
				{ "Feedback Level", "dB", -100, 0, -6, Escala::Lineal, 1, {}, 1, { -100, -48, -30, -21, -15, -10, -7, -5, -3, -1.5, 0 } },
				{ "Dry", "dB", -100, 0, 0, Escala::Lineal, 1, {}, 1, { -100, -48, -34, -26, -20, -15, -9.5, -6.3, -4, -2, 0 } },
				{ "Wet", "dB", -100, 0, 0, Escala::Lineal, 1, {}, 1, { -100, -48, -34, -26, -20, -15, -9.5, -6.3, -4, -2, 0 } },
				{ "View", "", 0, 4, 4, Escala::Pasos, 0, { "Cutoff", "Reso", "Transp", "Pan", "Level" } },
				{ "Tap", "", 0, N - 1, 0, Escala::Pasos, 0, letras },
				{ "Autozoom", "", 0, 1, 1, Escala::Pasos, 0, si },
				{ "Zoom", "ms", 100, 10000, 10000, Escala::Log, 0 },
				{ "Scroll", "ms", 0, 10000, 0, Escala::Lineal, 0 },
			};
			auto m = [&] (int g, const char* s, Param q) { n.push_back (n[g] + " " + s); q.nombre = n.back ().c_str (); v.push_back (q); };
			for (int g = 0; g < N; g++) {
				m (g, "Active", { "", "", 0, 1, 0, Escala::Pasos, 0, si });
				m (g, "Delay Time", { "", "ms", 0, 10000, 125. * (g + 1), Escala::Lineal, 1 });
				m (g, "Grid Position", { "", "", 0, 640, g + 1., Escala::Pasos, 0 });
				m (g, "Level", { "", "dB", -56, 6, 0, Escala::Lineal, 1, {}, 1, { -56, -36, -23.5, -17, -11.9, -7.2, -4, -1.4, 1.1, 3.6, 6 } });
				m (g, "Mute", { "", "", 0, 1, 0, Escala::Pasos, 0, si });
				m (g, "Pan", { "", "%", -100, 100, 0, Escala::Lineal, 0 });
				m (g, "Spread", { "", "%", -100, 100, 100, Escala::Lineal, 0 });
				m (g, "Flip", { "", "", 0, 1, 0, Escala::Pasos, 0, si });
				m (g, "Filter", { "", "", 0, 1, 1, Escala::Pasos, 0, si });
				m (g, "HP Cutoff", { "", "Hz", 20, 20000, 20, Escala::Log, 0 });
				m (g, "LP Cutoff", { "", "Hz", 20, 20000, 20000, Escala::Log, 0 });
				m (g, "Slope", { "", "", 0, 1, 1, Escala::Pasos, 0, { "6 dB", "12 dB" } });
				m (g, "Reso", { "", "%", 0, 100, 0, Escala::Lineal, 0 });
				m (g, "Pitch", { "", "", 0, 1, 0, Escala::Pasos, 0, si });
				m (g, "Transpose", { "", "st", -12.5, 12.5, 0, Escala::Lineal, 2 });
			}
			return v;
		}();
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr;
		for (auto& l : _l) l.preparar ((size_t) (sr * 10.2));
		_cr.preparar (sr);
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& l : _l) l.limpiar ();
		_cr.limpiar ();
		for (auto& g : _g) { g.c[0].limpiar (); g.c[1].limpiar (); g.nuevo = true; }
		_t = 0;
	}
	double cola () const override { return val (VUELTA) > .5 ? 60 : 11; }
	bool animado () const override { return false; }

	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const double k48 = _sr / 48000, seco = val (SECO) <= -99.9 ? 0 : db (val (SECO)), eco = val (ECO) <= -99.9 ? 0 : db (val (ECO));
		const int vuelve = val (VUELTA) > .5 ? (int) val (VUELTA_DE) - 1 : -1;
		const double vuelta = vuelve >= 0 && val (VUELTA_DB) > -99.9 ? db (val (VUELTA_DB)) : 0;
		int vivos[N], nv = 0;
		double meta[N][2][2];
		bool tono[N];
		for (int g = 0; g < N; g++) {
			auto v = [&] (int k) { return val (de (g, k)); };
			if (v (HAY) < .5) { _g[g].nuevo = true; continue; }
			Golpe& q = _g[g];
			vivos[nv++] = g;
			const size_t d = std::clamp<size_t> ((size_t) std::lround (tiempo (g) * _sr / 1000), 1, (size_t) _l[0].maximo () - 2000);
			const double r = std::pow (2, v (SEMI) / 12);
			tono[g] = v (TONO) > .5 && std::fabs (r - 1) > 1e-6;
			if (q.nuevo) { q.ms = q.antes = d; q.x = 1; q.c[0].limpiar (); q.c[1].limpiar (); q.l.limpiar (r, k48); }
			else if (d != q.ms && q.x >= 1) { q.antes = q.ms; q.ms = d; q.x = 0; }
			if ((r > 1) != (q.r > 1)) q.l.limpiar (r, k48);
			q.r = r;
			q.c[0].pon (true, v (DOCE) > .5, v (BAJO), v (RESO), _sr);
			q.c[1].pon (false, v (DOCE) > .5, v (ALTO), v (RESO), _sr);
			const double niv = v (MUDO) > .5 ? 0 : v (NIVEL) <= -55.9 ? 0 : db (v (NIVEL));
			for (int c = 0; c < 2; c++) {
				const double x = std::clamp ((v (LADO) + (c ? 1 : -1) * v (ANCHO)) / 100, -1., 1.);
				const int o = v (CRUZA) > .5 ? 1 : 0; // cruzado: izquierda y derecha cambian de sitio a la salida
				meta[g][c][o] = niv * (1 - .25 * (1 + x) * (1 + x));
				meta[g][c][1 - o] = niv * (1 - .25 * (1 - x) * (1 - x));
			}
			if (q.nuevo) memcpy (q.g, meta[g], sizeof q.g);
			q.nuevo = false;
		}
		const double k = 1 - std::exp (-1 / (.008 * _sr)), dx = 1 / (.02 * _sr);
		if (_t == 0) { _seco = seco; _eco = eco; _vuelta = vuelta; }
		for (int i = 0; i < n; i++) {
			_seco += (seco - _seco) * k; _eco += (eco - _eco) * k; _vuelta += (vuelta - _vuelta) * k;
			const double e[2] = { in[0][i], in[1][i] };
			for (int c = 0; c < 2; c++) _l[c].mete ((float) e[c]);
			double s[2] = {}, f[2] = {};
			for (int j = 0; j < nv; j++) {
				const int g = vivos[j];
				Golpe& q = _g[g];
				double y[2];
				if (tono[g]) leer_tono (q, y, k48);
				else for (int c = 0; c < 2; c++) y[c] = _l[c].lee (q.ms);
				if (q.x < 1) { for (int c = 0; c < 2; c++) y[c] = y[c] * q.x + _l[c].lee (q.antes) * (1 - q.x); q.x += dx; }
				if (val (de (g, FILTRO)) > .5) for (int c = 0; c < 2; c++) {
					if (val (de (g, BAJO)) > 20.01) y[c] = q.c[0].tic (c, y[c]);
					if (val (de (g, ALTO)) < 19999) y[c] = q.c[1].tic (c, y[c]);
				}
				double o[2] = {};
				for (int a = 0; a < 2; a++) for (int b = 0; b < 2; b++) { q.g[a][b] += (meta[g][a][b] - q.g[a][b]) * k; o[b] += y[a] * q.g[a][b]; }
				s[0] += o[0]; s[1] += o[1];
				if (g == vuelve) { f[0] = o[0]; f[1] = o[1]; }
			}
			for (int c = 0; c < 2; c++) if (f[c] != 0) _l[c].suma ((float) (f[c] * _vuelta));
			_cr.mete (_l[0].lee (0) + _l[1].lee (0), _t);
			for (int c = 0; c < 2; c++) out[c][i] = (float) (e[c] * _seco + s[c] * _eco);
			_t++;
		}
	}

	std::vector<std::pair<int, double>> seguir (int i) override
	{
		std::vector<std::pair<int, double>> r;
		if (i >= GOLPES) {
			const int g = (i - GOLPES) / POR_GOLPE, k = (i - GOLPES) % POR_GOLPE;
			r.push_back ({ ELEGIDO, g });
			if (k == BAJO && val (i) > val (de (g, ALTO))) r.push_back ({ de (g, ALTO), val (i) });
			if (k == ALTO && val (i) < val (de (g, BAJO))) r.push_back ({ de (g, BAJO), val (i) });
		}
		if (i == SINCRO) for (int g = 0; g < N; g++) if (val (de (g, HAY)) > .5) {
			if (val (SINCRO) > .5) r.push_back ({ de (g, PASO), std::max (1., std::round (val (de (g, MS)) / casilla ())) });
			else r.push_back ({ de (g, MS), en_rejilla ((int) val (de (g, PASO))) });
		}
		if (i == VUELTA_DE) r.push_back ({ VUELTA, val (i) > 0 });
		if (i == ZOOM || i == INICIO) r.push_back ({ AUTOZOOM, 0 });
		return r;
	}
	void raton (int id, int fase, float x, float y, bool, bool alt) override
	{
		if (id >= 100) { // la letra de un golpe: se arrastra en el tiempo; tirando de ella hacia abajo, se quita
			const int g = id - 100;
			if (fase == 0) { mandar.push_back ({ ELEGIDO, g }); _x0 = x; _t0 = tiempo (g); if (alt) mandar.push_back ({ de (g, HAY), 0 }); }
			if (fase == 1) poner_tiempo (g, _t0 + (x - _x0) / (X1 - X0) * (_fin - _ini));
			if (fase == 2 && y > YB + 34) mandar.push_back ({ de (g, HAY), 0 });
			return;
		}
		if (fase) return;
		if (id == 0) anadir (_ini + (x - X0) / (X1 - X0) * (_fin - _ini));
		if (id == 1 || id == 2) { // grabar golpes a mano
			const auto ya = std::chrono::steady_clock::now ();
			if (!_graba && id == 1) {
				for (int g = 0; g < N; g++) if (val (de (g, HAY)) > .5) mandar.push_back ({ de (g, HAY), 0 });
				_graba = true; _cuantos = 0; _cero = ya;
			} else if (_graba) {
				const double t = std::chrono::duration<double, std::milli> (ya - _cero).count ();
				if (t <= 10000 && _cuantos < N) { const int g = _cuantos++; mandar.push_back ({ de (g, HAY), 1 }); mandar.push_back ({ ELEGIDO, g }); poner_tiempo (g, t); }
				if (id == 2 || t > 10000 || _cuantos == N) _graba = false;
			}
		}
		if (id == 3 || id == 4) { // golpe anterior o siguiente, en orden de tiempo
			auto o = orden ();
			if (o.empty ()) return;
			size_t p = 0;
			while (p + 1 < o.size () && o[p] != (int) val (ELEGIDO)) p++;
			p = id == 3 ? (p + 1) % o.size () : (p + o.size () - 1) % o.size ();
			mandar.push_back ({ ELEGIDO, o[p] });
		}
	}
	void pintar (Lienzo& l) override;

private:
	static constexpr float X0 = 113.5f, X1 = 618.5f, YA = 81, YB = 245;
	double _sr = 48000, _seco = 1, _eco = 1, _vuelta = 0, _ini = 0, _fin = 10000, _t0 = 0;
	float _x0 = 0;
	int64_t _t = 0;
	Linea _l[2];
	Cruces _cr;
	Golpe _g[N];
	bool _graba = false;
	int _cuantos = 0;
	std::chrono::steady_clock::time_point _cero;

	double casilla () const { return redondas ((int) val (REJILLA)) * 240000 / tempo; }
	double en_rejilla (int p) const { return std::min ((p + (p & 1 ? (val (SWING) - 50) / 50 : 0)) * casilla (), 10000.); }
	double tiempo (int g) const { return val (SINCRO) > .5 ? en_rejilla ((int) val (de (g, PASO))) : val (de (g, MS)); }
	void poner_tiempo (int g, double t)
	{
		t = std::clamp (t, 0., 10000.);
		mandar.push_back ({ de (g, MS), t });
		mandar.push_back ({ de (g, PASO), std::max (1., std::round (t / casilla ())) });
	}
	void anadir (double t)
	{
		for (int g = 0; g < N; g++) if (val (de (g, HAY)) < .5) {
			mandar.push_back ({ de (g, HAY), 1 });
			poner_tiempo (g, t);
			mandar.push_back ({ ELEGIDO, g });
			return;
		}
	}
	std::vector<int> orden () const
	{
		std::vector<int> o;
		for (int g = 0; g < N; g++) if (val (de (g, HAY)) > .5) o.push_back (g);
		std::stable_sort (o.begin (), o.end (), [this] (int a, int b) { return tiempo (a) < tiempo (b); });
		return o;
	}
	double lee (int c, const Golpe& q, double d) const
	{
		const double p = std::max (0., q.ms + d), f = std::ceil (p) - p; // la fracción va en 256 pasos, como el original
		const size_t e = (size_t) std::ceil (p);
		const double t = std::floor (f * 256) / 256;
		return _l[c].lee (e) * (1 - t) + (e ? _l[c].lee (e - 1) : 0) * t;
	}
	void leer_tono (Golpe& q, double* y, double k)
	{
		Lector& p = q.l;
		const bool sube = q.r > 1;
		if (p.fundido >= 1 && (sube ? p.d <= std::round (512 * k) - p.salto : p.d >= 9.5 * k + p.salto)) {
			p.va = p.d;
			p.d += sube ? p.salto : -p.salto;
			p.fundido = 0;
			p.salto = _cr.salto (_t - (int64_t) q.ms + (int64_t) (240 * k), (int) (480 * k));
		}
		for (int c = 0; c < 2; c++) {
			y[c] = lee (c, q, p.d);
			if (p.fundido < 1) y[c] = y[c] * p.fundido + lee (c, q, p.va) * (1 - p.fundido);
		}
		if (p.fundido < 1) { p.fundido += std::max (1., q.r) / (240 * k); p.va += 1 - q.r; }
		p.d += 1 - q.r;
	}
};

const Color TINTA = Color::hex (0x55585e), LCD = Color::hex (0x4f6076);

/** Azar fijo por punto, para el grano del yeso y el pelo del metal. */
float azar (int x, int y)
{
	uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return ((h ^ (h >> 16)) & 0xffff) / 65535.f;
}
Color claro (Color c, float k) { return Color (std::clamp (c.r + k, 0.f, 1.f), std::clamp (c.g + k, 0.f, 1.f), std::clamp (c.b + k, 0.f, 1.f), c.a); }

Pintura yeso ()
{
	return Pintura::funcion ([] (float x, float y) {
		const float g = azar ((int) (x * 1.3f), (int) (y * 1.3f)) + azar ((int) (x * .5f), (int) (y * .6f)) - 1;
		return claro (Color::hex (0xdcdbd9), .018f * g);
	});
}
Pintura metal (Color c, float fuerza)
{
	return Pintura::funcion ([=] (float x, float y) {
		const int f = (int) std::floor (y * 1.5f);
		auto o = [&] (int s, float largo) { const float p = x / largo + azar (s, f) * 7; const int i = (int) std::floor (p); const float t = p - i; return azar (i, f + s) * (1 - t) + azar (i + 1, f + s) * t; };
		return claro (c, fuerza * (o (3, 70) + o (11, 18) - 1));
	});
}

/** Franja entre dos curvas suaves que van de lado a lado: y en los extremos y en el centro. */
Trazado franja (float x0, float x1, float a, float am, float b, float bm)
{
	Trazado t;
	const float m = (x0 + x1) / 2;
	t.mover (x0, a); t.curva (m, 2 * am - a, x1, a); t.linea (x1, b); t.curva (m, 2 * bm - b, x0, b);
	return t;
}
void placa (Lienzo& l, float x, float y, float w, float h, float r = 3)
{
	l.marco (x, y, w, h, r, 1, Color::hex (0x7e8087, .8f));
	l.marco (x + 1, y + 1, w, h, r, .8f, Color (1, 1, 1, .5f));
}
void pastilla (Lienzo& l, float x, float y, float w, float h, const std::string& t, float k = 1)
{
	l.redondo (x, y, w, h, h / 2, Pintura::lineal (0, y, 0, y + h, { { 0, Color::hex (0xb7c4d8) }, { .25f, Color::hex (0xdbe8fb) }, { 1, Color::hex (0xe6f1ff) } }));
	l.marco (x, y, w, h, h / 2, .6f, Color (0, 0, 0, .18f));
	l.texto (t, x + w / 2, y + h / 2 + 3.7f, 10.5f, Color::hex (0x51647c, k), Centro);
}
void flechas (Lienzo& l, float x, float y)
{
	Trazado t;
	t.mover (x - 3, y - 1.2f); t.linea (x, y - 4.6f); t.linea (x + 3, y - 1.2f);
	t.mover (x - 3, y + 1.2f); t.linea (x + 3, y + 1.2f); t.linea (x, y + 4.6f);
	l.rellenar (t, LCD);
}

void Disenador::pintar (Lienzo& l)
{
	const bool sinc = val (SINCRO) > .5, autoz = val (AUTOZOOM) > .5;
	const int vista = (int) val (VISTA), sel = (int) val (ELEGIDO);
	const auto golpes = orden ();
	auto v = [&] (int g, int k) { return val (de (g, k)); };
	auto rot = [&] (const char* t, float x, float y, float tam = 11, Color c = TINTA) { l.texto (t, x + .6f, y + .8f, tam, Color (1, 1, 1, .45f), Centro, .25f); l.texto (t, x, y, tam, c, Centro, .25f); };
	char t[32];

	_ini = 0; _fin = 10000;
	if (autoz) { if (!golpes.empty ()) _fin = std::max (20., tiempo (golpes.back ()) * 1.0217); }
	else { _fin = val (ZOOM); _ini = std::min (val (INICIO), 10000 - _fin); _fin += _ini; }

	// el mueble: yeso, bisel blanco, metal cepillado y yeso otra vez
	l.rect (0, 0, 737, 383, yeso ());
	l.rellenar (franja (0, 737, 20, 13, 60, 60), Pintura::lineal (0, 13, 0, 47, { { 0, Color::hex (0xf4f4f6) }, { .5f, Color::hex (0xe6e6e8) }, { 1, Color::hex (0xcfcfd2) } }));
	l.rellenar (franja (0, 737, 47, 47, 271, 300), metal (Color::hex (0xb4b5b9), .05f));
	l.rect (0, 47, 20, 226, Pintura::lineal (0, 47, 0, 273, { { 0, Color (1, 1, 1, .5f) }, { 1, Color (1, 1, 1, 0) } }));
	l.rect (717, 47, 20, 226, Pintura::lineal (0, 47, 0, 273, { { 0, Color (1, 1, 1, .5f) }, { 1, Color (1, 1, 1, 0) } }));
	l.rellenar (franja (0, 737, 47, 47, 271, 300), Pintura::lineal (0, 180, 0, 300, { { 0, Color (0, 0, 0, 0) }, { 1, Color (0, 0, 0, .2f) } }));
	l.rellenar (franja (17, 720, 47, 32, 47, 47), Pintura::lineal (0, 32, 0, 47, { { 0, Color::hex (0x4a4a4c) }, { .5f, Color::hex (0x2b2b2d) }, { 1, Color::hex (0x3a3a3d) } }));
	l.rellenar (franja (14, 723, 260, 274, 266, 289), Pintura::lineal (0, 260, 0, 285, { { 0, Color::hex (0xc9c9cd) }, { .6f, Color::hex (0xf4f4f7) }, { 1, Color::hex (0xffffff) } }));
	l.rellenar (franja (0, 737, 271, 300, 274, 303), Color (0, 0, 0, .12f));

	// la pantalla
	Trazado p;
	p.mover (97, 58); p.curva (97, 47, 108, 46.5f); p.curva (368, 37, 628, 46.5f); p.curva (639, 47, 639, 58); p.linea (639, 250); p.curva (639, 259, 630, 260); p.curva (368, 294, 107, 260); p.curva (97, 259, 97, 250);
	l.rellenar (p, Pintura::lineal (0, 41, 0, 278, { { 0, Color::hex (0x0a1424) }, { .25f, Color::hex (0x0d1a2e) }, { .5f, Color::hex (0x18294a) }, { .8f, Color::hex (0x34496c) }, { 1, Color::hex (0x4d6894) } }));

	static const Color TINTE[] = { Color::hex (0xe07f86), Color::hex (0xdfde80), Color::hex (0x82d98a), Color::hex (0xcb82dc), Color::hex (0x8bd9df) };
	static const char* const VISTAS[] = { "Cutoff", "Reso", "Transp", "Pan", "Level" };
	static const char* const LLAVE[] = { "filter", "slope", "pitch", "flip", "mute" };
	static const int LLAVES[] = { FILTRO, DOCE, TONO, CRUZA, MUDO };
	const Color tinte = TINTE[vista], raya = Color::hex (0x7d8898), palo = Color::hex (0x55617a, .75f);
	for (int i = 0; i < 5; i++) {
		const float x = 216 + 62 * i;
		const bool si = i == vista;
		l.rect (x, 47.5f, 56.5f, 17.5f, si ? Color::hex (0x5d6a80) : Color::hex (0x15223a));
		l.marco (x, 47.5f, 56.5f, 17.5f, 0, 1.2f, si ? Color::hex (0xa6b0bf) : Color::hex (0x606c80));
		l.texto (VISTAS[i], x + 28, 60, 10.5f, TINTE[i], Centro, 0, .4f);
		zonas.push_back ({ Zona::Opcion, VISTA, x, 47, 57, 18, (double) i });
	}
	l.rect (570, 52, 52, 14, autoz ? Color::hex (0x4d5a70) : Color::hex (0x15223a));
	l.marco (570, 52, 52, 14, 0, 1, raya);
	l.texto ("Autozoom", 596, 62.6f, 9.6f, Color::hex (0xc3cad6), Centro);
	zonas.push_back ({ Zona::Boton, AUTOZOOM, 570, 52, 52, 14 });
	l.trazar ({ { 115.5f, 67.5f }, { 115.5f, 52.5f }, { 166.5f, 52.5f }, { 166.5f, 67.5f } }, 1, raya);
	const bool botonazo = vista == 0 || vista == 2;
	l.texto (LLAVE[vista], botonazo ? 137 : 141, 65, 10.5f, Color::hex (0xc3cad6), Centro, 0, .4f);
	if (botonazo) { l.arco (156, 61.6f, 2.5f, -PI_F / 2 + .7f, PI_F * 1.5f - .7f, .9f, Color::hex (0xc3cad6)); l.linea (156, 58, 156, 61, .9f, Color::hex (0xc3cad6)); }
	l.texto ("4", 105.5f, 243.5f, 9, Color::hex (0x8f9db4), Centro); l.linea (102, 245.5f, 109, 245.5f, .8f, Color::hex (0x8f9db4)); l.texto ("4", 105.5f, 254.5f, 9, Color::hex (0x8f9db4), Centro);
	l.linea (115, 67.5f, 622, 67.5f, 1, raya);
	l.linea (115, 78.5f, 622, 78.5f, 1, raya);
	l.linea (115.5f, 67, 115.5f, 257, 1, raya);
	l.linea (621.5f, 67, 621.5f, 257, 1, raya);
	const float medio = 163;
	l.linea (116, vista == 4 ? 122.f : medio, 621, vista == 4 ? 122.f : medio, .8f, Color (1, 1, 1, vista == 0 || vista == 1 ? 0.f : .13f));
	if (vista == 3) { l.texto ("L", 109, 154, 9.5f, raya, Centro); l.texto ("R", 109, 176, 9.5f, raya, Centro); }

	auto en_x = [&] (double ms) { return X0 + (float) ((ms - _ini) / (_fin - _ini)) * (X1 - X0); };
	// vista general, con el trozo que se ve
	l.rect (418, 81, 200, 19, Color (1, 1, 1, .055f));
	l.rect (418 + (float) (_ini / 50), 81, std::max (3.f, (float) ((_fin - _ini) / 50)), 19, Color (.6f, .75f, 1, .13f));
	if (vista == 3) for (int g : golpes) { const float h = 15 * (float) params ()[de (g, NIVEL)].a_normal (v (g, NIVEL)); l.rect (418 + (float) tiempo (g) / 50 - .4f, 98 - h, .8f, h, tinte.alfa (.45f)); }
	zonas.push_back ({ Zona::Plano, INICIO, 418, 81, 200, 19, 0, 200, ZOOM, -120 });

	// franja de los golpes, con las casillas de la rejilla
	l.rect (116, 246, 505, 11, Color::hex (0x4a5f86));
	const double paso = sinc ? casilla () : (_fin - _ini) / 40, cada = paso * std::max (1., std::ceil ((_fin - _ini) / paso / 42));
	for (double m = std::ceil (_ini / cada) * cada; m < _fin; m += cada) { const float x = en_x (m); if (x > 117) l.linea (x, 246.5f, x, 256.5f, std::fmod (m / cada + .01, 4) < .1 ? 1.6f : .7f, Color (1, 1, 1, std::fmod (m / cada + .01, 4) < .1 ? .75f : .35f)); }
	l.marco (115.5f, 246, 506, 11, 0, 1, raya);
	zonas.push_back ({ Zona::Raton, 0, 116, 245, 505, 14 });
	snprintf (t, sizeof t, "%.0fms", _ini);
	l.texto (t, 121, 240, 12, Color::hex (0x8f9db4), Izq, 0, .3f);
	snprintf (t, sizeof t, "%.0fms", _fin);
	l.texto (t, 616, 240, 12, Color::hex (0x8f9db4), Der, 0, .3f);

	if (val (VUELTA) > .5 && val (VUELTA_DE) > .5 && v ((int) val (VUELTA_DE) - 1, HAY) > .5)
		l.marco (115.5f, 67.5f, std::clamp (en_x (tiempo ((int) val (VUELTA_DE) - 1)) - 115.5f, 2.f, 505.f), 11, 0, 1.4f, Color::hex (0xb03038));

	for (int g : golpes) {
		const float x = en_x (tiempo (g));
		if (x < 114 || x > 622) continue;
		const bool mudo = v (g, MUDO) > .5, on = v (g, LLAVES[vista]) > .5;
		const float k = mudo ? .4f : 1;
		auto barra = [&] (float a, float b, Color c) { l.rect (x - 1.7f, std::min (a, b), 3.4f, std::fabs (a - b), c.alfa (k)); };
		auto arriba = [&] (int q) { return YB - (YB - YA) * (float) params ()[de (g, q)].a_normal (v (g, q)); };
		l.rect (x - 1.4f, 79, 2.8f, 166, palo);
		if (on) l.redondo (x - 2.8f, 69, 5.6f, 8, 1.2f, tinte.alfa (k)); else l.marco (x - 2.6f, 69.3f, 5.2f, 7.4f, 1.2f, 1.1f, tinte.alfa (k));
		const float zx = x - 7;
		if (vista == 0) {
			const float a = arriba (ALTO), b = arriba (BAJO), m = (a + b) / 2;
			if (v (g, FILTRO) > .5) barra (a, b, tinte);
			zonas.push_back ({ Zona::Vertical, de (g, ALTO), zx, 80, 14, m - 80, 0, YB - YA });
			zonas.push_back ({ Zona::Vertical, de (g, BAJO), zx, m, 14, YB - m, 0, YB - YA });
		} else if (vista == 1) {
			barra (arriba (RESO), YB, tinte);
			zonas.push_back ({ Zona::Vertical, de (g, RESO), zx, 80, 14, 165, 0, YB - YA });
		} else if (vista == 2) {
			const float a = medio - 79 * (float) std::clamp (v (g, SEMI) / 12, -1.04, 1.04);
			if (v (g, TONO) > .5) barra (std::fabs (a - medio) < 1 ? medio - 1 : a, medio, tinte);
			zonas.push_back ({ Zona::Vertical, de (g, SEMI), zx, 80, 14, 165, 0, YB - YA });
		} else if (vista == 3) {
			const float c = (float) v (g, LADO), s = (float) v (g, ANCHO);
			auto y = [&] (float q) { return medio + 83 * std::clamp (q, -100.f, 100.f) / 100; };
			barra (y (c - s), y (c), v (g, CRUZA) > .5 ? Color::hex (0x3cab74) : Color::hex (0x3a9fd6));
			barra (y (c), y (c + s), v (g, CRUZA) > .5 ? Color::hex (0x3a9fd6) : Color::hex (0x3cab74));
			barra (y (c) - 1.3f, y (c) + 1.3f, tinte);
			zonas.push_back ({ Zona::Vertical, de (g, LADO), zx, 80, 14, 165, 0, -166 });
		} else {
			barra (arriba (NIVEL), YB, tinte);
			zonas.push_back ({ Zona::Vertical, de (g, NIVEL), zx, 80, 14, 165, 0, YB - YA });
		}
		zonas.push_back ({ Zona::Boton, de (g, LLAVES[vista]), x - 7, 67, 14, 12 });
		const char letra[2] = { (char) ('A' + g), 0 };
		if (g == sel) { l.redondo (x - 8, 246, 16, 11, 5.5f, Color::hex (0xf4f8fb)); l.redondo (x - 5.5f, 247, 11, 9, 3.5f, mudo ? Color::hex (0x1a2740) : tinte); }
		else l.rect (x - 5.5f, 246.5f, 11, 10, mudo ? Color::hex (0x17233a) : tinte);
		l.texto (letra, x, 255, 9.6f, mudo ? Color::hex (0x7d8898) : Color::hex (0x17233a), Centro, .3f);
		zonas.push_back ({ Zona::Raton, 100 + g, x - 7, 245, 14, 14 });
	}

	// panel izquierdo
	placa (l, 20.5f, 54.5f, 67, 103);
	rot ("Sync", 55, 69, 11);
	l.circulo (55, 85.6f, 10, Color (1, 1, 1, .45f));
	l.circulo (55, 85, 9, sinc ? Color::hex (0xc05a52) : Color::hex (0x63666b));
	l.circulo (55, 85, 5.2f, Pintura::radial (54, 83, 6, { { 0, Color::hex (0xffffff) }, { 1, Color::hex (0xb5b5b9) } }));
	zonas.push_back ({ Zona::Boton, SINCRO, 45, 75, 20, 20 });
	rot ("Grid", 55, 106, 9);
	pastilla (l, 27, 110, 55, 14, params ()[REJILLA].texto (val (REJILLA)), sinc ? 1 : .45f);
	zonas.push_back ({ Zona::Menu, REJILLA, 27, 110, 55, 14 });
	rot ("Swing", 55, 135, 9);
	pastilla (l, 27, 139, 55, 14, params ()[SWING].texto (val (SWING), false) + "%", sinc ? 1 : .45f);
	zonas.push_back ({ Zona::Vertical, SWING, 27, 139, 55, 14, 0, 200 });
	placa (l, 20.5f, 162.5f, 67, 90);
	placa (l, 24.5f, 166, 59, 82, 2);
	l.linea (25, 207, 83, 207, 1, Color::hex (0x7e8087, .7f)); l.linea (25, 208, 83, 208, 1, Color (1, 1, 1, .5f));
	rot (_graba ? "Tap" : "Start", 54.5f, 189.5f, 11.2f, _graba ? Color::hex (0xa8423c) : TINTA);
	rot ("Last Tap", 54.5f, 229.5f, 11.2f);
	zonas.push_back ({ Zona::Raton, 1, 24, 166, 60, 41 });
	zonas.push_back ({ Zona::Raton, 2, 24, 208, 60, 40 });

	// panel derecho
	const bool vu = val (VUELTA) > .5;
	placa (l, 648.5f, 54.5f, 67, 103);
	l.redondo (652, 59, 60, 18, 2, vu ? Pintura::lineal (0, 59, 0, 77, { { 0, Color::hex (0x8f8f94) }, { .3f, Color::hex (0xaeaeb2) }, { 1, Color::hex (0xb9b9bd) } }) : Pintura::lineal (0, 59, 0, 77, { { 0, Color::hex (0xc9c9cc) }, { 1, Color::hex (0xadadb1) } }));
	l.marco (652, 59, 60, 18, 2, 1.2f, Color::hex (0x5e6066, vu ? 1.f : .5f));
	if (vu) l.rect (654, 60, 56, 1.4f, Color::hex (0xc05a52, .8f));
	rot ("Feedback", 682, 71.8f, 10.4f);
	zonas.push_back ({ Zona::Boton, VUELTA, 652, 59, 60, 18 });
	pastilla (l, 655, 82.5f, 55, 14, params ()[VUELTA_DE].texto (val (VUELTA_DE)));
	zonas.push_back ({ Zona::Menu, VUELTA_DE, 655, 82, 55, 15 });
	{
		const float A0 = PI_F * 2 / 3, a = A0 + PI_F * 5 / 3 * (float) params ()[VUELTA_DB].a_normal (val (VUELTA_DB)), x = 682, y = 117.5f;
		for (int i = 0; i <= 10; i++) { const float b = A0 + PI_F * 5 / 3 * i / 10; l.linea (x + 17 * std::cos (b), y + 17 * std::sin (b), x + 19 * std::cos (b), y + 19 * std::sin (b), .8f, Color (0, 0, 0, .3f)); }
		l.circulo (x, y, 16.6f, Color (1, 1, 1, .4f));
		l.arco (x, y, 15.2f, A0, a, 2.4f, Color::hex (0xc85a52));
		l.circulo (x + .5f, y + 2, 14, Color (0, 0, 0, .25f));
		l.circulo (x, y, 14, Pintura::lineal (x - 8, y - 12, x + 8, y + 12, { { 0, Color::hex (0xffffff) }, { .5f, Color::hex (0xdadadd) }, { 1, Color::hex (0x9b9ba0) } }));
		l.circulo (x + 9 * std::cos (a), y + 9 * std::sin (a), 1.9f, Color::hex (0x707278));
		zonas.push_back ({ Zona::Perilla, VUELTA_DB, 664, 100, 36, 36, 0, 200 });
	}
	pastilla (l, 655, 139, 55, 14, val (VUELTA_DB) <= -99.9 ? "-∞dB" : params ()[VUELTA_DB].texto (val (VUELTA_DB), false) + "dB");
	zonas.push_back ({ Zona::Vertical, VUELTA_DB, 655, 139, 55, 14, 0, 200 });
	placa (l, 648.5f, 162.5f, 67, 90);
	rot ("Mix", 681.5f, 175, 10.4f);
	rot ("dry", 662, 178.5f, 8); rot ("wet", 700.5f, 178.5f, 8);
	for (int i = 0; i < 2; i++) {
		const float x = 673 + 18 * i, y = 247 - 66 * (float) params ()[SECO + i].a_normal (val (SECO + i));
		for (int q = 0; q <= 13; q++) { const float Y = 181 + q * 5.08f, w = q % 13 ? 4.f : 6.f; l.linea (i ? x + 5 : x - 5 - w, Y, i ? x + 5 + w : x - 5, Y, .8f, Color (0, 0, 0, .4f)); }
		l.linea (x, 181, x, 248, 1.6f, Color::hex (0x4a4c52));
		l.linea (x, y, x, 248, 1.6f, Color::hex (0xc85a52));
		l.redondo (x - 5, y - 2, 10, 6, 1, Color (0, 0, 0, .3f));
		l.redondo (x - 5, y - 3, 10, 6, 1, Pintura::lineal (0, y - 3, 0, y + 3, { { 0, Color::hex (0xffffff) }, { 1, Color::hex (0xaaaaae) } }));
		l.linea (x - 4.5f, y, x + 4.5f, y, .8f, Color (0, 0, 0, .55f));
		zonas.push_back ({ Zona::Vertical, SECO + i, x - 8, 178, 16, 74, 0, 66 });
	}

	// la ficha del golpe elegido
	l.redondo (20, 299, 697, 40.5f, 2.5f, Pintura::lineal (0, 299, 0, 340, { { 0, Color::hex (0xc6d5ea) }, { .15f, Color::hex (0xdceafc) }, { 1, Color::hex (0xe0eeff) } }));
	l.marco (20, 299, 697, 40.5f, 2.5f, 1.2f, Color::hex (0x73767c));
	l.linea (24, 319.7f, 713, 319.7f, 1, LCD.alfa (.8f));
	for (float x : { 192.f, 517.f, 640.f }) l.linea (x, 304, x, 335, 1, LCD.alfa (.8f));
	struct R { const char* t; float x; };
	for (auto r : { R { "filter", 47 }, R { "HP – cutoff – LP", 121 }, R { "slope", 230 }, R { "reso", 287 }, R { "pitch", 440 }, R { "transp", 484 }, R { "flip", 541 }, R { "pan", 577 }, R { "spread", 616 }, R { "mute", 658 }, R { "level", 693 } }) l.texto (r.t, r.x, 314.5f, 10.4f, LCD.alfa (.85f), Centro, 0, .5f);
	l.texto ("dB", 230, 333, 10, LCD, Centro);
	const bool hay = v (sel, HAY) > .5;
	if (hay) {
		auto dato = [&] (std::string s, float x, float f, int q, float rec = 200) {
			l.texto (s, x, 332.6f, 10.6f, LCD, Centro);
			flechas (l, f, 329);
			zonas.push_back ({ Zona::Vertical, de (sel, q), x - 17, 321, f - x + 22, 17, 0, rec });
		};
		auto llave = [&] (float x, float w, bool si, int q, double pone) {
			if (si) l.rect (x, 324, w, 10, LCD); else l.marco (x, 324, w, 10, 0, 1, LCD);
			if (pone < 0) zonas.push_back ({ Zona::Boton, de (sel, q), x - 2, 321, w + 4, 16 }); else zonas.push_back ({ Zona::Opcion, de (sel, q), x - 2, 321, w + 4, 16, pone });
			return si ? Color::hex (0xdceafc) : LCD;
		};
		auto encendido = [&] (float x, Color c) { l.arco (x, 329.4f, 2.5f, -PI_F / 2 + .7f, PI_F * 1.5f - .7f, .9f, c); l.linea (x, 326, x, 329, .9f, c); };
		auto n = [&] (int q, const char* f) { snprintf (t, sizeof t, f, v (sel, q)); return std::string (t); };
		encendido (46.5f, llave (38, 17, v (sel, FILTRO) > .5, FILTRO, -1));
		dato (n (BAJO, "%.0fHz"), 88, 114, BAJO);
		dato (n (ALTO, "%.0fHz"), 153, 179, ALTO);
		l.texto ("6", 211.5f, 332.6f, 10, llave (204, 15, v (sel, DOCE) < .5, DOCE, 0), Centro);
		l.texto ("12", 248.5f, 332.6f, 10, llave (240, 17, v (sel, DOCE) > .5, DOCE, 1), Centro);
		dato (n (RESO, "%.0f%%"), 284, 302, RESO);
		encendido (440.5f, llave (432, 17, v (sel, TONO) > .5, TONO, -1));
		const double st = v (sel, SEMI), ent = std::round (st);
		snprintf (t, sizeof t, "%+.0fs", ent + 0.);
		dato (ent == 0 ? "0s" : t, 463, 478, SEMI, 250);
		snprintf (t, sizeof t, "%.0fc", (st - ent) * 100 + 0.);
		dato (t, 494, 510, SEMI, 5000);
		Color c = llave (523, 16, v (sel, CRUZA) < .5, CRUZA, 0);
		l.trazar ({ { 529.6f, 326.6f }, { 526.4f, 329 }, { 529.6f, 331.4f } }, 1, c); l.trazar ({ { 532.4f, 326.6f }, { 535.6f, 329 }, { 532.4f, 331.4f } }, 1, c);
		c = llave (543, 16, v (sel, CRUZA) > .5, CRUZA, 1);
		l.trazar ({ { 546.4f, 326.6f }, { 549.6f, 329 }, { 546.4f, 331.4f } }, 1, c); l.trazar ({ { 555.6f, 326.6f }, { 552.4f, 329 }, { 555.6f, 331.4f } }, 1, c);
		dato (n (LADO, v (sel, LADO) ? "%+.0f%%" : "%.0f%%"), 575, 594, LADO);
		dato (n (ANCHO, v (sel, ANCHO) ? "%+.0f%%" : "%.0f%%"), 614, 634, ANCHO);
		l.texto ("M", 658.5f, 332.6f, 10, llave (650, 17, v (sel, MUDO) > .5, MUDO, -1), Centro, .3f);
		dato (v (sel, NIVEL) <= -55.9 ? "-∞dB" : n (NIVEL, "%.1fdB"), 687, 708, NIVEL);
	}

	// el botón redondo del centro
	l.sombra (321, 272, 95, 97, 47, 9, Color (0, 0, 0, .5f));
	l.circulo (368.5f, 318, 50, Pintura::lineal (0, 268, 0, 368, { { 0, Color::hex (0xffffff) }, { .5f, Color::hex (0xc9c9cc) }, { 1, Color::hex (0x808287) } }));
	l.circulo (368.5f, 318, 45.5f, Pintura::lineal (0, 272, 0, 364, { { 0, Color::hex (0xfdfdfd) }, { .35f, Color::hex (0xececee) }, { 1, Color::hex (0xc8c8cb) } }));
	l.arco (368.5f, 318, 45.5f, 0, PI_F * 2, .8f, Color (0, 0, 0, .22f));
	rot ("Tap", 368, 292, 11.6f); rot ("Delay", 368, 355, 11.6f);
	l.redondo (330, 299, 77, 40, 3, Pintura::lineal (0, 299, 0, 339, { { 0, Color::hex (0xc3d3ea) }, { .12f, Color::hex (0xdeebfd) }, { .48f, Color::hex (0xdeebfd) }, { .55f, Color::hex (0xbcd5f6) }, { 1, Color::hex (0xcfe3ff) } }));
	l.marco (330, 299, 77, 40, 3, 1.4f, Color::hex (0x5b5e64));
	l.linea (331, 319, 406, 319, 1, LCD.alfa (.7f));
	flechas (l, 341, 309.5f);
	zonas.push_back ({ Zona::Raton, 3, 334, 300, 14, 9 });
	zonas.push_back ({ Zona::Raton, 4, 334, 309, 14, 10 });
	if (hay) {
		int puesto = 1;
		for (int g : golpes) { if (g == sel) break; puesto++; }
		snprintf (t, sizeof t, "%d. %c", puesto, 'A' + sel);
		l.texto (t, 368, 314, 13, Color::hex (0x46556a), Centro, .3f);
		Trazado f; f.mover (394, 308.5f); f.linea (401, 308.5f); f.linea (397.5f, 312); l.rellenar (f, LCD);
		zonas.push_back ({ Zona::Menu, ELEGIDO, 352, 300, 52, 18 });
		snprintf (t, sizeof t, "%.1fms", tiempo (sel));
		l.texto (t, 368, 333, 11, LCD, Centro);
		zonas.push_back ({ Zona::Vertical, de (sel, sinc ? PASO : MS), 334, 321, 70, 17, 0, sinc ? 2000.f : 1000.f });
	}
	l.rect (0, 376, 737, 1, Color (0, 0, 0, .25f));
	l.rect (0, 377, 737, 6, Color::hex (0xc6c6ca));
}

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Disenador> (); }
