// Distortion II: paso alto, estante de tono, una de cinco saturaciones, el estante inverso y otro paso alto.
#include "nucleo/sucio.hpp"
#include "nucleo/nasty.hpp"
#include "nucleo/vintage_vista.hpp"
using namespace ol;

namespace {

enum { PREVIA, DRIVE, TONO, TIPO, SALIDA, MEZCLA, COMPENSA };
enum { GROWL, BITY, NASTY, SUAVE, DURO };

/** Clases AB: una etapa en contrafase con condensadores de rejilla, ajustada a las respuestas medidas. Drive sólo es ganancia: 8 elevado a su valor. */
const int NP = 24;
const double AB[2][NP] = {
	{ 1.01332, -0.25951, 0.00999, 0.42694, 9.66602, -0.46863, 0.87641, 0.49015, 58248.8, 0.90749, 0.02692, 6.82621, 0.00035, 58473.4, 3.57275, 1.38764, 1.17392, -0.51216, 0.32204, -0.00344, 28752.4, 0, 10.9669, 0 },
	{ 7.67666, 1.54074, 269229, 0.25449, 7.19858, -2.69587, 0.72948, 0.46853, 20037.9, 0.22274, -0.02892, 2.61391, 1.50519, 15388.5, 1.768, 0.77164, 0.39333, -0.60504, 0.1397, -0.0013, 0.03588, 0, 9.07686, 0 } };
/** Nivel de salida según Drive (0, .25, .5, .75 y 1). */
const double NIVEL[2][5] = { { 1.02920, 0.71207, 0.48983, 0.37024, 0.28472 }, { 0.98855, 0.53556, 0.35984, 0.23665, 0.15421 } };

/** Filtro con que las clases AB suben a doble frecuencia y bajan; simétrico, desde el borde hasta el centro. */
const int M = 24;
const double FIR[M + 1] = { -.000004, -.000006, .000041, .000025, -.000123, -.00005, .000261, .000061, -.000451, .000039, .000633, -.000887, -.001681, .002853, .00589, -.0042, -.015766, -.000226, .03177, .019632, -.05072, -.073596, .066102, .306356, .428098 };

/** Curva suave que pasa por los puntos (x, y). */
double curva (const double* x, const double* y, int n, double v)
{
	if (v <= x[0]) return y[0];
	if (v >= x[n - 1]) return y[n - 1];
	int i = 0;
	while (v > x[i + 1]) i++;
	auto m = [&] (int k) {
		auto s = [&] (int j) { return (y[j + 1] - y[j]) / (x[j + 1] - x[j]); };
		if (k == 0) return s (0);
		if (k == n - 1) return s (n - 2);
		const double a = x[k] - x[k - 1], b = x[k + 1] - x[k];
		return (s (k - 1) * b + s (k) * a) / (a + b);
	};
	const double h = x[i + 1] - x[i], t = (v - x[i]) / h, t2 = t * t, t3 = t2 * t;
	return (2 * t3 - 3 * t2 + 1) * y[i] + (t3 - 2 * t2 + t) * h * m (i) + (3 * t2 - 2 * t3) * y[i + 1] + (t3 - t2) * h * m (i + 1);
}

/** Tipo Nasty: dos etapas medidas por puntos, con Drive y otro paso alto en medio. */
struct Etapa {
	const double *x, *y;
	int n;
	std::vector<double> m;
	Etapa (const double* x_, const double* y_, int n_) : x (x_), y (y_), n (n_), m ((size_t) n_)
	{
		for (int i = 1; i + 1 < n; i++) {
			const double a = x[i] - x[i - 1], b = x[i + 1] - x[i];
			m[i] = ((y[i] - y[i - 1]) / a * b + (y[i + 1] - y[i]) / b * a) / (a + b);
		}
	}
	double en (double v) const
	{
		if (v <= x[0]) return y[0];
		if (v >= x[n - 1]) return y[n - 1];
		const int i = (int) (std::upper_bound (x, x + n, v) - x) - 1;
		const double h = x[i + 1] - x[i], t = (v - x[i]) / h, t2 = t * t, t3 = t2 * t;
		return (2 * t3 - 3 * t2 + 1) * y[i] + (t3 - 2 * t2 + t) * h * m[i] + (3 * t2 - 2 * t3) * y[i + 1] + (t3 - t2) * h * m[i + 1];
	}
};

/** Codo positivo de la primera válvula de Growl y de Bity, medido; a la izquierda del primer punto es la parábola. */
const int NC = 27;
const double CODO[2][2][NC] = {
	{ {
	2.8, 2.8094, 2.8432, 2.9055, 2.9986, 3.1245, 3.2846, 3.4802, 3.7125, 3.9824, 4.2908, 4.6386, 5.0265, 5.4552, 5.9254, 6.4376,
	6.9926, 7.5908, 8.2327, 8.9189, 9.6499, 10.426, 11.248, 12.116, 13.03, 13.991, 15 }, {
	4.8206, 4.8429, 4.9261, 5.0797, 5.3143, 5.6394, 6.0377, 6.4552, 6.867, 7.2481, 7.5812, 7.8599, 8.0904, 8.2774, 8.4264, 8.538,
	8.6421, 8.7301, 8.8191, 8.9122, 9.0166, 9.1091, 9.2168, 9.3304, 9.4503, 9.5763, 9.7083 } },
	{ {
	10.4, 10.423, 10.505, 10.656, 10.882, 11.187, 11.576, 12.05, 12.614, 13.269, 14.017, 14.861, 15.802, 16.842, 17.983, 19.226,
	20.572, 22.024, 23.581, 25.246, 27.019, 28.903, 30.897, 33.002, 35.221, 37.553, 40 }, {
	33.602, 33.725, 34.179, 35.034, 36.314, 38.039, 40.187, 42.467, 44.645, 46.885, 48.802, 50.491, 51.924, 53.072, 53.977, 54.705,
	55.317, 55.858, 56.367, 56.875, 57.399, 57.948, 58.527, 59.141, 59.785, 60.463, 61.174 } } };

/** Growl y Bity: dos válvulas cuadráticas, con un paso alto de 20 Hz entre ambas. */
struct Triodos {
	double g = 1, k = 1, a = 0, b = 0;
	const Etapa* codo = nullptr;
	void pon (const Etapa& c, double ganancia, double nivel, double a_, double b_) { codo = &c; g = ganancia; k = nivel / ganancia; a = a_; b = b_; }
	double una (double x) const
	{
		const double u = std::max (x * g, -.5 / a);
		if (u <= codo->x[1]) return u * (1 + u * a);
		const int n = NC - 1;
		return u < codo->x[n] ? codo->en (u) : codo->y[n] + (u - codo->x[n]) * (codo->y[n] - codo->y[n - 1]) / (codo->x[n] - codo->x[n - 1]);
	}
	double dos (double x) const { const double u = std::min (x, -.5 / b); return k * u * (1 + u * b); }
};

struct ClaseAB {
	double c1 = 0, c2 = 0, h = 0;
	static double tubo (double v, double b, double e, double m, double be)
	{
		double t = v + b;
		t = std::pow (.5 * (t + std::sqrt (t * t + e * e)), be);
		return t / (1 + t / m);
	}
	/** Corriente de rejilla: a partir de vg carga el condensador c, y la válvula se va cerrando. */
	static void rejilla (double& v, double& c, double vg, double k, double al, double fuga)
	{
		if (v > vg) { const double z = v - vg, a = k * std::pow (z, al), d = z * a / (z + a); c += d; v -= d; }
		c += fuga * v;
	}
	/** Una muestra a doble frecuencia; r corrige las constantes de tiempo a otras frecuencias de muestreo. */
	double tic (const double* p, double u, double r)
	{
		h += p[12] * 1e-3 * r * (u - h);
		u -= h;
		u = std::clamp (u * (1 + u * (p[10] + u * p[19])), -p[11] - .05, p[11] + .05);
		double v1 = u - c1, v2 = -p[15] * u - c2;
		rejilla (v1, c1, p[1], p[2] * r, std::clamp (p[4], .5, 9.), p[3] * 1e-3 * r);
		rejilla (v2, c2, p[16], p[20] * r, std::clamp (p[22], .5, 9.), p[18] * 1e-3 * r);
		if (!(std::fabs (c1) + std::fabs (c2) + std::fabs (h) < 1e6)) { c1 = c2 = h = 0; return 0; }
		const double e = p[6] + 1e-3, be = std::clamp (p[7], .5, 4.);
		return tubo (v1, p[5], e, p[8] + .01, be) - p[9] * tubo (v2, p[17], e, p[13] + .01, be);
	}
};

class DistorsionII final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Distortion II", "Fx|Distortion", { 0x4f4c4453, 0x44697374, 0x6f324949, 0x00000001 }, 485, 364, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Pre Gain", "dB", -10, 20, 4.5, Escala::Lineal, 1 },
			{ "Drive", "", 0, 1, 1, Escala::Lineal, 2 },
			{ "Tone", "dB", -10, 10, 0, Escala::Lineal, 1 },
			{ "Type", "", 0, 4, 2, Escala::Pasos, 0, { "Growl", "Bity", "Nasty", "Class AB\xe2\x82\x81 soft", "Class AB\xe2\x82\x81 hard" } },
			{ "Distortion Output Level", "dB", -20, 20, 0, Escala::Lineal, 1 },
			{ "Mix", "%", 0, 100, 100, Escala::Lineal, 0 },
			{ "Level Compensation", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; limpiar (); }
	void limpiar () override
	{
		memset (_v, 0, sizeof _v); memset (_u, 0, sizeof _u); memset (_seco, 0, sizeof _seco); memset (_tarde, 0, sizeof _tarde);
		for (auto& a : _ab) a = ClaseAB ();
		_i = 0; _g[0] = -1; _d = -1; _tipo = -1;
	}
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const int tipo = (int) val (TIPO);
		const double drive = val (DRIVE), m = val (MEZCLA) / 100, k = 1 - std::exp (-1 / (.008 * _sr));
		if (tipo != _tipo || drive != _d) curvas (tipo, drive);
		const double meta[4] = { db (val (PREVIA)), db (val (SALIDA)) * m * (val (COMPENSA) > .5 ? 1 : _sin), 1 - m, db (val (TONO)) };
		if (_g[0] < 0) memcpy (_g, meta, sizeof _g);
		const double q = std::tan (PI * 20 / _sr), hg = 1 / (1 + q), hp = (1 - q) / (1 + q), t = std::tan (PI * 1000 / _sr), r = 48000 / _sr;
		const double* ab = AB[tipo == DURO];
		for (int i = 0; i < n; i++, _i++) {
			for (int j = 0; j < 4; j++) _g[j] += (meta[j] - _g[j]) * k;
			// estante sobre 1 kHz: con Tone negativo se usa el recíproco del positivo
			double G = _g[3], b0, b1, a1, c0, c1, d1;
			const bool corta = G < 1;
			if (corta) G = 1 / G;
			b0 = (G + t) / (1 + t); b1 = (t - G) / (1 + t); a1 = (t - 1) / (1 + t); c0 = 1 / b0; c1 = a1 / b0; d1 = b1 / b0;
			if (corta) { std::swap (b0, c0); std::swap (b1, c1); std::swap (a1, d1); }
			for (int c = 0; c < 2; c++) {
				double* v = _v[c];
				auto alto = [&] (double x) { v[1] = hp * v[1] + hg * (x - v[0]); v[0] = x; return v[1]; };
				double x = in[c][i] * _g[0], y;
				y = b0 * x + b1 * v[2] - a1 * v[3]; v[2] = x; v[3] = x = y;
				double seco = in[c][i];
				if (tipo < SUAVE) y = tipo == NASTY ? _ln * _e2.en (_gn * alto (_e1.en (x))) : _triodos.dos (alto (_triodos.una (x)));
				else {
					y = 0;
					_seco[c][_i & 63] = x;
					for (int j = 0; j < 2; j++) {
						double u = 0;
						for (int e = j; e <= 2 * M; e += 2) u += FIR[M - std::abs (e - M)] * _seco[c][(_i - (e - j) / 2) & 63];
						_u[c][(_i * 2 + j) & 127] = _lab * _ab[c].tic (ab, 2 * u * _dab, r);
					}
					for (int e = 0; e <= 2 * M; e++) y += FIR[M - std::abs (e - M)] * _u[c][(_i * 2 - e) & 127];
					// lo que falta hasta las 48 muestras de retardo del original
					_tarde[c][_i & 63] = y; y = _tarde[c][(_i - (48 - M)) & 63];
				}
				const double z = c0 * y + c1 * v[4] - d1 * v[5]; v[4] = y; v[5] = z;
				if (tipo < SUAVE) { v[7] = hp * v[7] + hg * (z - v[6]); v[6] = z; y = v[7]; }
				else { y = z - v[6]; v[6] += _ro * r * y; }
				out[c][i] = (float) (_g[1] * y + _g[2] * seco);
			}
		}
	}
	bool animado () const override { return false; }
	void pintar (Lienzo& l) override
	{
		caja (l);
		mando (l, PREVIA, 111, "PRE GAIN", "\xe2\x88\x92", "+", true);
		mando (l, DRIVE, 243, "DRIVE", "0", "+", false);
		mando (l, TONO, 375, "TONE", "\xe2\x88\x92", "+", true);
		// menú
		l.redondo (181, 200.8f, 124, 22, 11, Color (1, 1, 1, .1f));
		l.redondo (181, 200, 124, 22, 11, Color::hex (0x0b0b0c));
		l.redondo (182, 201, 122, 20, 10, Pintura::lineal (0, 201, 0, 221, { { 0, Color::hex (0x161617) }, { 1, Color::hex (0x242426) } }));
		l.texto (params ()[TIPO].texto (val (TIPO)), 243, 215, 12.4f, Color::hex (0xa3a3a3), Centro, .2f);
		zonas.push_back ({ Zona::Menu, TIPO, 181, 200, 124, 22 });
		// parámetros adicionales
		l.rect (0, 260, 485, 104, Color::hex (0x1f1f1f));
		fila (l, SALIDA, "Distortion Output Level:", 283); fila (l, MEZCLA, "Mix:", 313);
		const Color blanco = Color::hex (0xe6e6e6);
		l.texto ("Level Compensation:", 193, 347.5f, 12.4f, blanco, Der);
		const bool si = val (COMPENSA) > .5;
		l.redondo (201, 336, 14, 14, 3.4f, si ? Color::hex (0x3a7de0) : Color::hex (0x4a4a4a));
		if (si) l.trazar ({ { 204.4f, 343.4f }, { 207, 346.4f }, { 211.6f, 339.4f } }, 1.8f, Color (1, 1, 1));
		zonas.push_back ({ Zona::Boton, COMPENSA, 60, 334, 160, 18 });
	}

private:
	void curvas (int tipo, double drive)
	{
		static const double D0[5] = { 0, .25, .5, .75, 1 }, L0[5] = { .55446, .55752, .56069, .56694, .57397 };
		static const double D1[8] = { 0, .1, .25, .4, .5, .75, .9, 1 }, L1[8] = { .68172, .70162, .73177, .76267, .78353, .81309, .78341, .72574 };
		if (tipo != _tipo) { memset (_v, 0, sizeof _v); memset (_u, 0, sizeof _u); for (auto& a : _ab) a = ClaseAB (); }
		const double h2 = .99738;
		if (tipo == GROWL) { const double L = curva (D0, L0, 5, drive) / h2; _triodos.pon (_codo[0], 1 + 2.75 * drive, L, .25807, -.0693); _sin = 1 / L; }
		else if (tipo == BITY) { const double L = curva (D1, L1, 8, drive) / h2; _triodos.pon (_codo[1], 1 + 9 * drive, L, .2143, -.5527 + .3777 * drive); _sin = 1 / L; }
		else if (tipo == NASTY) { _gn = curva (nasty::DRIVE, nasty::GANANCIA, nasty::ND, drive); const double L = curva (nasty::DRIVE, nasty::PENDIENTE, nasty::ND, drive); _ln = L / _gn; _sin = 1 / L; }
		else {
			static const double X[5] = { 0, .25, .5, .75, 1 };
			const double* p = AB[tipo == DURO];
			_dab = std::pow (8, drive); _lab = p[0] * curva (X, NIVEL[tipo == DURO], 5, drive); _ro = p[14] * 1e-3;
			_sin = db (tipo == DURO ? 12.1 : 11.2);
		}
		_tipo = tipo; _d = drive;
	}
	static float azar (int x, int y) { uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 1023) / 1023.f - .5f; }
	/** Ruido suave con manchas de la × lb. */
	static float ruido (float a, float b, float la, float lb)
	{
		a /= la; b /= lb;
		const int i = (int) std::floor (a), j = (int) std::floor (b);
		const float s = a - i, t = b - j, u = s * s * (3 - 2 * s), v = t * t * (3 - 2 * t);
		return (azar (i, j) * (1 - u) + azar (i + 1, j) * u) * (1 - v) + (azar (i, j + 1) * (1 - u) + azar (i + 1, j + 1) * u) * v;
	}
	void caja (Lienzo& l)
	{
		static thread_local std::vector<uint32_t> hecha;
		static thread_local float escala = 0;
		if (escala == l.s && hecha.size () == l.px.size ()) { l.px = hecha; return; }
		l.rect (0, 0, 485, 260, Pintura::funcion ([] (float x, float y) {
			const bool lado = x < 14.5f || x >= 470.5f, alto = y < 39, bajo = y >= 237;
			Color c; float n;
			if (lado || alto || bajo) {
				// veta corta y horizontal sobre manchas anchas
				const float Y = bajo ? y + 90 : y, X = lado ? x * 3 + 700 : x;
				const float mancha = 2.2f * ruido (X, Y, 85, 26) + 1.1f * ruido (X + 40, Y, 30, 9), hilo = .8f * ruido (X, Y, 16, .8f) + .6f * ruido (X + 9, Y + 50, 5, .6f);
				c = mezcla (Color::hex (0x702f18), Color::hex (0x834a2a), std::clamp (.5f + mancha * .55f, 0.f, 1.f));
				if (lado) c = mezcla (Color::hex (0x7f4a30), Color::hex (0x5f3420), std::clamp ((x < 20 ? 14.5f - x : 484 - x) / 14 * .7f + y / 700, 0.f, 1.f));
				if (bajo && !lado) c = mezcla (c, Color::hex (0x4f2616), .62f);
				n = hilo * .22f;
			}
			else {
				const float s = std::min ((y - 39) / 26, 1.f), t = std::min ({ (x - 14.5f) / 9, (470.5f - x) / 9, 1.f });
				c = mezcla (Color::hex (0x111112), Color::hex (0x292929), s * (.55f + .45f * t));
				n = .09f * vintage::grano (x, y) * s;
			}
			return Color (c.r * (1 + n), c.g * (1 + n), c.b * (1 + n));
		}));
		// arañazos del barniz
		for (int k = 0; k < 34; k++) {
			auto z = [&] (int j) { return .5f + azar (k, j); };
			const bool bajo = k % 5 == 0;
			const float x = 18 + 440 * z (1), y = bajo ? 239 + 14 * z (2) : 3 + 28 * z (2), d = 6 + 16 * z (3), h = (z (4) < .75f ? -1 : 1) * d * (.5f + .7f * z (5));
			l.linea (x, y, std::min (x + d, 468.f), std::clamp (y + h, bajo ? 238.f : 1.f, bajo ? 259.f : 37.f), .55f, Color::hex (0xc08a63, .1f + .2f * z (6)));
		}
		const Color filo = Color::hex (0xb27a58, .5f), negro = Color (0, 0, 0, .55f);
		l.rect (0, 0, 485, 1, filo); l.rect (14.5f, 37.2f, 456, 1, filo); l.rect (14.5f, 38.2f, 456, 1.6f, Color::hex (0x260d06, .85f));
		l.rect (14.5f, 236, 456, 1.2f, negro); l.rect (14.5f, 237.2f, 456, .9f, filo);
		for (float x : { 0.f, 471.f }) { l.rect (x, 0, .9f, 260, filo); l.rect (x + 13, 0, .9f, 260, filo); l.rect (x > 1 ? x - 1 : 14, 0, 1.1f, 260, Color (0, 0, 0, .6f)); }
		hecha = l.px; escala = l.s;
	}
	void mando (Lienzo& l, int i, float x, const char* nombre, const char* izq, const char* der, bool centro)
	{
		const float y = 119, G = PI_F / 180;
		const Color raya = Color::hex (0x707072);
		auto en = [&] (float grados, float r) { const float a = (grados - 90) * G; return Punto { x + r * std::cos (a), y + r * std::sin (a) }; };
		const float cero = centro ? -150 + 300 * (float) params ()[i].a_normal (0) : 999;
		for (int k = -5; k <= 5; k++) {
			const float a = k * 30;
			if (std::fabs (a - cero) < 12) continue;
			const Punto p = en (a, 42.6f), q = en (a, 49.4f);
			l.linea (p.x, p.y, q.x, q.y, 1.7f, raya);
		}
		if (centro) { const Punto m = en (cero, 47); const float f = cero > -1 ? -1 : 1; l.rellenar (vintage::poligono ({ { m.x - 4.2f, m.y + 3 * f }, { m.x, m.y - 4 * f }, { m.x + 4.2f, m.y + 3 * f } }), raya); }
		auto signo = [&] (const char* t, float X) {
			if (*t == '0') { l.texto (t, X, y + 53.6f, 9.4f, raya, Centro, .4f); return; }
			l.rect (X - 4, y + 48.9f, 8, 1.8f, raya);
			if (*t == '+') l.rect (X - .9f, y + 45.8f, 1.8f, 8, raya);
		};
		signo (izq, x - 34.5f); signo (der, x + 34.5f);
		l.texto (nombre, x, y + 68, 10.4f, Color::hex (0x826d49), Centro, .4f);
		l.circulo (x, y + 7, 43, Pintura::radial (x, y + 7, 43, { { 0, Color (0, 0, 0, .8f) }, { .84f, Color (0, 0, 0, .5f) }, { 1, Color (0, 0, 0, 0) } }));
		const float giro = -150 + 300 * (float) params ()[i].a_normal (val (i));
		l.circulo (x, y, 39.6f, Pintura::lineal (0, y - 40, 0, y + 40, { { 0, Color::hex (0x626264) }, { .22f, Color::hex (0x3a3a3b) }, { .6f, Color::hex (0x1d1d1e) }, { 1, Color::hex (0x2a2a2b) } }));
		l.circulo (x, y, 38.7f, Pintura::lineal (0, y - 39, 0, y + 39, { { 0, Color::hex (0x262627) }, { .4f, Color::hex (0x161617) }, { 1, Color::hex (0x0e0e0f) } }));
		auto onda = [&] (float r, float h) {
			Trazado t;
			std::vector<Punto> v;
			for (int k = 0; k < 224; k++) { const float a = k * 360 / 224.f; v.push_back (en (a + giro, r + h * std::cos (28 * a * G))); }
			t.partes.push_back (v);
			return t;
		};
		for (int k = 0; k < 28; k++) {
			const float a = giro + k * 360 / 28.f, luz = std::max (0.f, std::cos (a * G) * 1.1f - .1f);
			const Punto p = en (a - 4.2f, 37.2f), q = en (a, 37.7f), r = en (a + 4.2f, 37.2f);
			l.trazar ({ p, q, r }, 2.4f, Color::hex (0x6c6c6e, .12f + .8f * luz));
		}
		l.rellenar (onda (36.7f, .8f), Color::hex (0x0b0b0c));
		l.rellenar (onda (35.7f, .8f), Pintura::lineal (0, y - 36, 0, y + 36, { { 0, Color::hex (0x4c4c4e) }, { .3f, Color::hex (0x2f2f30) }, { 1, Color::hex (0x232324) } }));
		l.rellenar (onda (35, .8f), Pintura::lineal (0, y - 36, 0, y + 36, { { 0, Color::hex (0x2b2b2c) }, { .5f, Color::hex (0x2e2e2f) }, { 1, Color::hex (0x29292a) } }));
		const Punto a = en (giro - 9, 14), b = en (giro + 9, 14), c = en (giro + 1.4f, 32.4f), d = en (giro - 1.4f, 32.4f);
		l.rellenar (vintage::poligono ({ a, b, c, d }), Color::hex (0xf0f0ee));
		zonas.push_back ({ Zona::Perilla, i, x - 42, y - 42, 84, 84, 0, 200 });
	}
	void fila (Lienzo& l, int i, const char* nombre, float y)
	{
		const Param& p = params ()[i];
		l.texto (nombre, 193, y + 4.5f, 12.4f, Color::hex (0xe6e6e6), Der);
		l.redondo (199, y - 10.5f, 105, 21, 4, Color::hex (0x3d3d3d));
		l.texto (p.texto (val (i)), 251.5f, y + 4.5f, 12.4f, Color::hex (0xf2f2f2), Centro);
		for (int s : { -1, 1 }) l.trazar ({ { 251.5f + s * 44 - 3.4f, y - s * -1.6f }, { 251.5f + s * 44, y + s * -1.8f }, { 251.5f + s * 44 + 3.4f, y - s * -1.6f } }, 1.2f, Color::hex (0xa0a0a0));
		zonas.push_back ({ Zona::Vertical, i, 199, y - 10.5f, 105, 21, 0, 200 });
		l.redondo (329, y - 1, 114, 3, 1.5f, Color::hex (0x111111));
		const float x = 338 + 95 * (float) p.a_normal (val (i));
		l.circulo (x, y + 1.2f, 10, Color (0, 0, 0, .35f)); l.circulo (x, y + .5f, 9.6f, Color::hex (0x9b9b9b));
		zonas.push_back ({ Zona::Horizontal, i, 326, y - 11, 120, 22, 0, 95 });
	}

	double _sr = 48000, _g[4] = { -1 }, _v[2][8] = {}, _seco[2][64] = {}, _u[2][128] = {}, _tarde[2][64] = {}, _d = -1, _sin = 1, _ro = .003, _dab = 1, _lab = 1;
	int _tipo = -1;
	unsigned _i = 0;
	Triodos _triodos;
	const Etapa _codo[2] = { { CODO[0][0], CODO[0][1], NC }, { CODO[1][0], CODO[1][1], NC } };
	const Etapa _e1 { nasty::X1, nasty::Y1, nasty::N1 }, _e2 { nasty::X2, nasty::Y2, nasty::N2 };
	double _gn = 1, _ln = 1;
	ClaseAB _ab[2];
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<DistorsionII> (); }
