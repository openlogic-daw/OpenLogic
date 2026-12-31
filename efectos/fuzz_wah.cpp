// Fuzz-Wah: pedal wah con envolvente, compresor y fuzz, en el orden que se quiera.
#include "nucleo/dsp.hpp"
#include "nucleo/efecto.hpp"
#include "nucleo/vintage_vista.hpp"
using namespace ol;

namespace {

enum { NIVEL, PEDAL, DESDE, HASTA, Q, HONDO, ATAQUE, CAIDA, IGUALA, RAZON, GANANCIA, TONO, ORDEN, MODO, W_SI, C_SI, F_SI };
enum { CLASICO, RETRO, MODERNO, OPTO1, OPTO2, LP, HP, PICO };

/** Recorrido del pedal, de -.5 a 1.5 cada cuarto. Los cortes van en tercios de década sobre 20 Hz y las resonancias de 0 a 1. */
struct Tabla {
	double v[9];
	double en (double x) const
	{
		const double u = std::clamp ((x + .5) * 4, 0., 8.);
		const int i = std::min ((int) u, 7);
		return v[i] + (v[i + 1] - v[i]) * (u - i);
	}
};
const Tabla CORTE[8] = {
	{ { .35, .4, .442, .468, .576, .644, .675, .73, .8 } }, { { .46, .49, .51, .54, .6, .65, .67, .7, .72 } },
	{ { .342, .38, .42, .455, .54, .599, .658, .7, .747 } }, { { .15, .2, .3, .555, .62, .675, .695, .72, .74 } },
	{ { .28, .33, .395, .5, .61, .68, .72, .75, .77 } }, { { .1, .2, .3, .45, .6, .75, .9, .9, .8977 } },
	{ { .1, .2, .3, .4, .5, .6, .7, .8, .9 } }, { { .1, .2, .3, .4, .5, .6, .7, .8, .9 } } };
const Tabla RESO[8] = {
	{ { .98, .97, .954, .939, .865, .825, .815, .8, .78 } }, { { .98, .97, .95, .925, .89, .865, .855, .82, .8 } },
	{ { .759, .79, .851, .84, .886, .846, .826, .851, .876 } }, { { .2, .2, .33, .915, .935, .95, .95, .96, .97 } },
	{ { .3, .4, .6, .94, .94, .94, .94, .94, .94 } }, { { .98, .97, .95, .93, .92, .91, .9, .9, .89 } },
	{ { .94, .94, .94, .94, .95, .96, .97, .98, .99 } }, { { .99, .98, .97, .97, .97, .97, .97, .97, .97 } } };
/** Ganancia de los modos de banda. */
const Tabla FUERZA[3] = { { { .6, 1.2, 1.915, 1.6, 2, 3.17, 4.11, 6, 7 } }, { { .6, .7, .8, 1, 1.4, 1.8, 2, 2.1, 2.2 } }, { { .29, .39, .49, .59, .91, 1.44, 1.96, 2.49, 3.02 } } };
/** Segundo filtro: el paso bajo de los Opto y la campana de Classic y Modern (corte, inversa de la Q y realce en dB). */
const Tabla CORTE2[2] = { { { .56, .58, .6, .64, .65, .69, .7, .71, .72 } }, { { .59, .6, .61, .62, .625, .655, .68, .71, .73 } } };
const Tabla Q2[2] = { { { .9, .9, .9, 1, 1.2, 1.3, 1.4, 1.4, 1.42 } }, { { .93, .95, .95, .95, 1.2, 1.3, 1.35, 1.4, 1.45 } } };
const Tabla CAMPANA[2][3] = {
	{ { { .35, .4, .456, .438, .97, .97, .97, .97, .97 } }, { { .2, .15, .109, .109, .624, .639, .654, .654, .654 } }, { { 0, -2.2, -7.2, -4.715, 2.28, 0, -3.56, 0, 0 } } },
	{ { { .12, .16, .198, .199, .249, .269, .284, .292, .298 } }, { { .376, .15, .326, .396, .498, .329, .402, .41, .418 } }, { { 2, 3, 4, 5.2, 5.2, 4.395, 5.84, 6.32, 6.8 } } } };

/** Lo que Classic deja pasar por debajo de 1 kHz. */
const Tabla GRAVE = { { 0, 0, 0, .015, .12, .18, .255, .27, .27 } };

/** Variable de estado de un paso por muestra. */
struct Estado {
	double lp = 0, bp = 0, hp = 0;
	void tic (double x, double f, double q) { hp = x - lp - q * bp; bp += f * hp; lp += f * bp; }
};
struct Canal { Estado a, b; double grave = 0, alto = 0, x1 = 0, fz = 0; };

class Wah final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Fuzz-Wah", "Fx|Filter", { 0x4f4c464c, 0x46757a7a, 0x57616800, 0x00000001 }, 804, 354, true };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> si = { "Off", "On" };
		static const std::vector<Param> p = {
			{ "Wah Level", "dB", -50, 10, -2, Escala::Lineal, 1 },
			{ "Pedal Position", "", 0, 1, 0, Escala::Lineal, 3 },
			{ "Range Start", "", -.5, 1.5, 0, Escala::Lineal, 2 },
			{ "Range End", "", -.5, 1.5, 1, Escala::Lineal, 2 },
			{ "Relative Q", "", -1, 1, 0, Escala::Lineal, 2 },
			{ "AutoWah Depth", "", 0, 100, 0, Escala::Lineal, 2, {}, 3 },
			{ "AutoWah Attack", "ms", 10, 10000, 49, Escala::Lineal, 0, {}, 2 },
			{ "AutoWah Release", "ms", 10, 10000, 150, Escala::Lineal, 0, {}, 2 },
			{ "Auto Gain", "", 0, 1, 1, Escala::Pasos, 0, si },
			{ "Comp Ratio", ":1", 1, 30, 1, Escala::Lineal, 1, {}, 2 },
			{ "Fuzz Gain", "dB", 0, 20, 0, Escala::Lineal, 1 },
			{ "Fuzz Tone", "Hz", 200, 20000, 6000, Escala::Log, 0 },
			{ "FX Order", "", 0, 1, 0, Escala::Pasos, 0, { "Auto Wah - Comp - Fuzz", "Comp - Fuzz - Auto Wah" } },
			{ "Wah Mode", "", 0, 7, 0, Escala::Pasos, 0, { "Classic Wah", "Retro Wah", "Modern Wah", "Opto Wah 1", "Opto Wah 2", "Resonant LP", "Resonant HP", "Peak" } },
			{ "Auto Wah On", "", 0, 1, 1, Escala::Pasos, 0, si },
			{ "Comp On", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Fuzz On", "", 0, 1, 0, Escala::Pasos, 0, si },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; limpiar (); }
	void limpiar () override
	{
		for (auto& c : _c) c = Canal {};
		_pico = _env = _pe = _ps = _se = _ss = _pc = 0;
		_igual = 1; _comp = -1;
		_modo = -1; _nivel = -1;
	}
	double cola () const override { return .5; }

	void procesar (const float* const* in, float* const* out, const float* const* lado, int n) override
	{
		const bool wah = val (W_SI) > .5, com = val (C_SI) > .5 && val (RAZON) > 1, fuz = val (F_SI) > .5, al_final = val (ORDEN) > .5;
		if ((int) val (MODO) != _modo) {
			_modo = (int) val (MODO);
			for (auto& c : _c) c = Canal {};
		}
		// todo va en tramos de 16 muestras
		for (int i = 0; i < n; i += TRAMO) {
			const int m = std::min (TRAMO, n - i);
			double y[2][TRAMO], guia[TRAMO];
			for (int j = 0; j < 2; j++) for (int k = 0; k < m; k++) y[j][k] = in[j][i + k];
			const float* const* g = lado ? lado : in;
			for (int k = 0; k < m; k++) guia[k] = std::max (std::fabs (g[0][i + k]), std::fabs (g[1][i + k]));
			if (wah && !al_final) pedal (y, guia, m);
			if (com) comprime (y, m);
			if (fuz) quema (y, m);
			if (wah && al_final) pedal (y, guia, m);
			for (int j = 0; j < 2; j++) for (int k = 0; k < m; k++) out[j][i + k] = (float) y[j][k];
		}
	}

private:
	static constexpr int TRAMO = 16;
	/** Exponencial que hace nueve décimas del camino en ms milisegundos. */
	double paso (double ms) const { return 1 - std::exp (-2.3 / (ms * .001 * _sr)); }

	/** Sube de golpe y cae poco a poco hacia la señal. */
	static void pico (double& p, double v, double k) { p = v > p ? v : p + (v - p) * k; }

	void pedal (double y[2][TRAMO], const double* guia, int m)
	{
		const double ka = paso (val (ATAQUE)), kd = paso (val (CAIDA)), k20 = paso (20), k100 = paso (100), k200 = paso (200), kn = 1 - std::exp (-1 / (.008 * _sr));
		const double nivel = db (val (NIVEL)), hondo = val (HONDO), pos = val (DESDE) + (val (HASTA) - val (DESDE)) * val (PEDAL), rq = val (Q);
		if (_nivel < 0) { _nivel = nivel; _pos = pos; _rq = rq; }
		const double ks = 1 - std::pow (1 - kn, m);
		_pos += (pos - _pos) * ks; _rq += (rq - _rq) * ks;
		for (int k = 0; k < m; k++) {
			pico (_pico, guia[k], k20);
			_env += (_pico - _env) * (_pico > _env ? ka : kd);
		}
		afina (std::clamp (_pos + hondo * _env, -.5, 1.5));
		double bajo[2][TRAMO] = {};
		for (int k = 0; k < m; k++) {
			pico (_pe, std::max (std::fabs (y[0][k]), std::fabs (y[1][k])), k20);
			for (int j = 0; j < 2; j++) {
				if (_modo == CLASICO) { // el paso bajo va aparte
					Canal& c = _c[j];
					c.grave = _g1 * (y[j][k] + c.x1) + _alto * c.grave;
					c.x1 = y[j][k];
					bajo[j][k] = c.grave;
				}
				y[j][k] = filtra (_c[j], y[j][k]);
			}
			pico (_ps, std::max (std::fabs (y[0][k]), std::fabs (y[1][k])), k20);
			_se += (_pe - _se) * (_pe > _se ? k100 : k200);
			_ss += (_ps - _ss) * (_ps > _ss ? k100 : k200);
		}
		const double antes = _igual;
		_igual = val (IGUALA) > .5 && _se > 1e-9 && _ss > 1e-9 ? std::pow (_se / _ss, .4) : 1;
		for (int k = 0; k < m; k++) {
			_nivel += (nivel - _nivel) * kn;
			const double g = antes + (_igual - antes) * (k + 1) / m;
			for (int j = 0; j < 2; j++) y[j][k] = _nivel * (g * y[j][k] + bajo[j][k]);
		}
	}

	/** Pone los filtros para la posición x del pedal. */
	void afina (double x)
	{
		const double w = PI / _sr;
		auto corte = [&] (double p) { return 2 * std::sin (std::min (w * 20.005 * std::pow (1000, p), 1.3)); };
		const double r = std::min (RESO[_modo].en (x), .999), R = (1 + r) / (1 - r) * std::pow (4, _rq), s = (R - 1) / (R + 1);
		_f = corte (CORTE[_modo].en (x)); _q = 1.4 - 1.39 * s * s;
		if (_modo <= MODERNO) _g = FUERZA[_modo].en (x);
		if (_modo == OPTO1 || _modo == OPTO2) {
			const int i = _modo - OPTO1;
			const double t = std::tan (w * (i ? 260 : 180));
			_f2 = corte (CORTE2[i].en (x)); _q2 = 1 / Q2[i].en (x); _alto = (1 - t) / (1 + t);
		}
		if (_modo == MODERNO || _modo == CLASICO) {
			const Tabla* t = CAMPANA[_modo == MODERNO];
			_f2 = corte (t[0].en (x)); _q2 = 1 / t[1].en (x); _k2 = _q2 * db (t[2].en (x));
		}
		if (_modo == CLASICO) {
			// la campana se frena antes de volverse inestable
			const double u = 1 / _q2 - .5004;
			_f2 = std::min (_f2, .57979 + .5708 * u + .2106 * u * (u - .1236));
			const double v = std::tan (w * 1000);
			_alto = (1 - v) / (1 + v); _g1 = GRAVE.en (x) * v / (1 + v);
		}
	}
	double filtra (Canal& c, double x)
	{
		x += 1e-18;
		switch (_modo) {
		case RETRO: c.a.tic (x, _f, _q); return _g * c.a.bp;
		case CLASICO: case MODERNO: {
			c.a.tic (x, _f, _q);
			const double u = _g * c.a.bp;
			c.b.tic (u, _f2, _q2);
			return u + _k2 * c.b.bp;
		}
		case OPTO1: case OPTO2: {
			c.alto = (1 + _alto) / 2 * (x - c.x1) + _alto * c.alto;
			c.x1 = x;
			c.a.tic (c.alto, _f, _q);
			c.b.tic (c.a.hp - c.a.lp, _f2, _q2);
			return c.b.lp;
		}
		case LP: c.a.tic (x, _f, _q); return c.a.lp;
		case HP: c.a.tic (x, _f, _q); return c.a.hp;
		default: c.a.tic (x, _f, _q); return c.a.hp - c.a.lp;
		}
	}

	/** Curva suave: por debajo del umbral la ganancia se queda en su tope, y a 0 dB vale uno. */
	void comprime (double y[2][TRAMO], int m)
	{
		const double k160 = paso (160), k10 = paso (10), k330 = paso (330), e = 1 - 1 / val (RAZON), suelo = .1991 * e, tope = std::pow (suelo, -e), c = 1 / (2 * tope - 1);
		if (_comp < 0) _comp = tope * (1 + c - c * tope);
		for (int k = 0; k < m; k++) {
			pico (_pc, std::max (std::fabs (y[0][k]), std::fabs (y[1][k])), k160);
			const double u = std::pow (std::clamp (_pc, suelo, 1.), -e), meta = u * (1 + c - c * u);
			_comp += (meta - _comp) * (meta < _comp ? k10 : k330);
			y[0][k] *= _comp; y[1][k] *= _comp;
		}
	}
	void quema (double y[2][TRAMO], int m)
	{
		const double g = db (val (GANANCIA)), t = std::tan (PI * std::min (val (TONO), .49 * _sr) / _sr), b = 1.002346 * t / (1 + t), a = (t - 1) / (t + 1);
		for (int j = 0; j < 2; j++) for (int k = 0; k < m; k++) {
			const double u = g * y[j][k], v = u < -1 ? -.5 : std::min (u + u * u / 2, .5);
			const double s = b * v + _c[j].fz;
			_c[j].fz = b * v - a * s;
			y[j][k] = s;
		}
	}

public:
	void pintar (Lienzo& l) override
	{
		const bool al_final = val (ORDEN) > .5;
		const float dw = al_final ? 298 : 0, dc = al_final ? -434 : 0;
		caja (l, al_final);

		encendido (l, 72 + dw, 57, W_SI); titulo (l, "AUTO WAH", 98 + dw, 100);
		encendido (l, 506 + dc, 57, C_SI); titulo (l, "COMP", 532 + dc, 58);
		encendido (l, 655 + dc, 57, F_SI); titulo (l, "FUZZ", 680 + dc, 50);
		rotulo (l, params ()[MODO].texto (val (MODO)), 218 + dw, 47);

		perilla (l, Q, "RELATIVE Q", 218 + dw, 152, 0);
		perilla (l, NIVEL, "WAH LEVEL", 326 + dw, 152, 100);
		perilla (l, HONDO, "DEPTH", 110 + dw, 280);
		perilla (l, ATAQUE, "ATTACK", 218 + dw, 280);
		perilla (l, CAIDA, "RELEASE", 326 + dw, 280);
		perilla (l, RAZON, "RATIO", 544 + dc, 152);
		perilla (l, GANANCIA, "GAIN", 693 + dc, 152);
		perilla (l, TONO, "TONE", 693 + dc, 280);

		letra (l, "AUTO GAIN", 110 + dw, 128.5f);
		luz (l, 109.5f + dw, 151.5f);
		letra (l, "RANGE", 415.5f + dw, 101.5f);
		recorrido (l, 417 + dw);
	}

private:
	static float azar (int i, int j)
	{
		uint32_t h = (uint32_t) i * 374761393u + (uint32_t) j * 668265263u;
		h = (h ^ (h >> 13)) * 1274126177u;
		return ((h ^ (h >> 16)) & 1023) / 1023.f - .5f;
	}
	/** Ruido suave con manchas de la × lb. */
	static float ruido (float a, float b, float la, float lb)
	{
		a /= la; b /= lb;
		const int i = (int) std::floor (a), j = (int) std::floor (b);
		const float s = a - i, t = b - j, u = s * s * (3 - 2 * s), v = t * t * (3 - 2 * t);
		return (azar (i, j) * (1 - u) + azar (i + 1, j) * u) * (1 - v) + (azar (i, j + 1) * (1 - u) + azar (i + 1, j + 1) * u) * v;
	}
	/** Tabla clara arriba y rojiza abajo, con la veta de lado a lado. */
	static Color madera (float x, float y)
	{
		static const Pintura g = Pintura::lineal (0, 14, 0, 352, { { 0, Color::hex (0xc3966c) }, { .2f, Color::hex (0xc39463) }, { .55f, Color::hex (0xb67f57) }, { .9f, Color::hex (0xa36344) }, { 1, Color::hex (0xa56544) } });
		Color c = g.en (x, y);
		const float d = std::clamp ((x - 590) / 150, 0.f, 1.f) * std::clamp (1.15f - y / 260, 0.f, 1.f);
		c = mezcla (c, Color::hex (0xa8694a), .75f * d);
		const float Y = y + 1.6f * ruido (x, y, 120, 40);
		const float n = .07f * ruido (x, Y, 210, 5) + .09f * ruido (x + 60, Y, 90, 1.7f) + .095f * ruido (x, Y + 31, 26, .9f) + .08f * ruido (x + 7, y, 5, .7f) + .05f * ruido (x, y, 170, 60);
		return Color (c.r * (1 + n), c.g * (1 + n * 1.15f), c.b * (1 + n * 1.3f));
	}
	void caja (Lienzo& l, bool al_final)
	{
		static thread_local std::vector<uint32_t> hecha[2];
		static thread_local float escala[2] = {};
		auto& h = hecha[al_final];
		if (escala[al_final] == l.s && h.size () == l.px.size ()) { l.px = h; return; }
		// cuero: arrugas con la luz de arriba
		l.rect (0, 0, 804, 354, Pintura::funcion ([] (float x, float y) {
			auto alto = [] (float a, float b) { return ruido (a + .35f * b, b, 5.5f, 3.2f) + .6f * ruido (a - .3f * b, b, 2.6f, 2.2f); };
			const float dx = std::max (std::max (20 - x, x - 783), 0.f), dy = std::max (std::max (14 - y, y - 352), 0.f), d = std::hypot (dx, dy);
			const float v = (.13f + .1f * std::min (d / 13, 1.f)) * (1 + .75f * (alto (x, y + .8f) - alto (x, y - .8f))) * (1 - .18f * y / 354);
			return Color (v, v, v * 1.005f);
		}));
		l.rect (0, 0, 804, 1.4f, Color (0, 0, 0, .5f));
		l.rect (18.8f, 12.6f, 765.4f, 340, Color::hex (0x17110d));
		l.rect (20, 14, 763, 338, Pintura::funcion (madera));
		aranazos (l, al_final);
		l.rect (20, 14, 763, 1.1f, Color::hex (0xffe9d2, .55f)); l.rect (20, 14, 1.1f, 338, Color::hex (0xffe9d2, .4f));
		l.rect (781.9f, 14, 1.1f, 338, Color::hex (0xffe9d2, .22f)); l.rect (20, 350.6f, 763, 1.4f, Color::hex (0xe9bc93, .55f));
		// el surco y los tres tableros dentro
		l.redondo (34.4f, 27.4f, 735.2f, 312.6f, 9, Color::hex (0xffe2c4, .28f));
		l.redondo (34, 26.6f, 736, 312.4f, 9, Pintura::lineal (0, 27, 0, 339, { { 0, Color::hex (0x553719) }, { .06f, Color::hex (0x553a24) }, { 1, Color::hex (0x36230f) } }));
		l.marco (34.4f, 27, 735.2f, 311.6f, 8.6f, .9f, Color::hex (0x24150a, .6f));
		const float bordes[2][4] = { { 37.6f, 468.6f, 617.6f, 766.4f }, { 37.6f, 184.6f, 333.6f, 766.4f } };
		for (int i = 0; i < 3; i++) {
			const float a = bordes[al_final][i] + (i ? 4.2f : 0), b = bordes[al_final][i + 1];
			l.redondo (a, 30.2f, b - a, 305.4f, 6.2f, Pintura::funcion (madera));
			l.recortar (a, 30, b - a, 306);
			aranazos (l, al_final);
			l.sin_recorte ();
			l.marco (a + .4f, 30.6f, b - a - .8f, 304.6f, 6, .9f, Pintura::lineal (0, 30, 0, 336, { { 0, Color::hex (0xffeedd, .6f) }, { .1f, Color::hex (0xffeedd, .3f) }, { .9f, Color::hex (0xffeedd, .25f) }, { 1, Color::hex (0xffeedd, .5f) } }));
		}
		h = l.px;
		escala[al_final] = l.s;
	}
	static void aranazos (Lienzo& l, bool al_final)
	{
		for (int k = 0; k < 150; k++) {
			auto z = [&] (int j) { return .5f + azar (k + 200 * al_final, j); };
			const float x = 24 + 750 * z (1), y = 18 + 325 * z (2), d = 5 + 34 * z (3) * z (4), a = (z (5) < .6f ? 1.5f : .15f) + 1.1f * (z (6) - .5f);
			l.linea (x, y, x + d * std::cos (a), y + d * std::sin (a), .5f + .3f * z (7), Color::hex (0xffeedd, .07f + .24f * z (8) * z (8)));
		}
	}
	void letra (Lienzo& l, const char* t, float x, float y)
	{
		l.texto (t, x, y + .9f, 12.9f, Color::hex (0xffe4c8, .3f), Centro);
		l.texto (t, x, y, 12.9f, Color::hex (0x553317), Centro, .24f);
	}
	/** Pulsar el nombre de una sección cambia el orden de los efectos. */
	void titulo (Lienzo& l, const char* t, float x, float w)
	{
		const float k = 19.6f * w / l.ancho (t, 19.6f);
		l.texto (t, x, 65.1f, std::min (k, 20.5f), Color::hex (0xffe4c8, .3f));
		l.texto (t, x, 64.2f, std::min (k, 20.5f), Color::hex (0x553317), Izq, .15f);
		zonas.push_back ({ Zona::Boton, ORDEN, x, 47, w, 20 });
	}
	void encendido (Lienzo& l, float x, float y, int i)
	{
		const bool si = val (i) > .5;
		l.circulo (x, y + 1.2f, 17.9f, Color::hex (0xffe4c8, .3f));
		l.circulo (x, y, 17.6f, Pintura::lineal (0, y - 17, 0, y + 17, { { 0, Color::hex (0x3b2712) }, { 1, Color::hex (0x23150a) } }));
		l.circulo (x, y, 14.8f, Pintura::lineal (0, y - 15, 0, y + 15, { { 0, Color::hex (0xd0a578) }, { .45f, Color::hex (0xb98956) }, { .5f, Color::hex (si ? 0xa9693a : 0xa97843) }, { 1, Color::hex (si ? 0xa75f38 : 0xb58350) } }));
		l.arco (x, y, 14.2f, PI_F * 1.1f, PI_F * 1.9f, .9f, Color::hex (0xffe9cf, .45f));
		const Color c = si ? Color::hex (0xf9b33c) : Color::hex (0x3a2411);
		if (si) l.circulo (x, y, 13, Pintura::radial (x, y, 13, { { 0, Color::hex (0xffb040, .28f) }, { 1, Color::hex (0xffb040, 0) } }));
		l.arco (x, y + .4f, 7, -PI_F * .5f + .5f, PI_F * 1.5f - .5f, 1.8f, c);
		l.linea (x, y - 7.6f, x, y - 1.2f, 1.8f, c);
		zonas.push_back ({ Zona::Boton, i, x - 17, y - 17, 34, 34 });
	}
	void rotulo (Lienzo& l, const std::string& t, float x, float y)
	{
		l.redondo (x, y + 1.1f, 103, 21, 10.5f, Color::hex (0xffe4c8, .45f));
		l.redondo (x, y, 103, 21, 10.5f, Pintura::lineal (0, y, 0, y + 21, { { 0, Color::hex (0x64401f) }, { .16f, Color::hex (0x8a603c) }, { 1, Color::hex (0xa57650) } }));
		l.marco (x + .4f, y + .4f, 102.2f, 20.2f, 10.1f, .8f, Color::hex (0x4d2f15, .55f));
		l.texto (t, x + 52, y + 13.5f, 12, Color::hex (0xfff6ea), Centro, .35f);
		zonas.push_back ({ Zona::Menu, MODO, x, y, 103, 21 });
	}
	/** Botón blanco de gorra ancha con un punto hundido. fuerte: la marca gorda, en grados desde arriba. */
	void perilla (Lienzo& l, int i, const char* t, float x, float y, int fuerte = 999)
	{
		letra (l, t, x, y - 50.4f);
		auto marca = [&] (float g, bool gorda) {
			const float a = (g - 90) * PI_F / 180, c = std::cos (a), s = std::sin (a), r = gorda ? 39.4f : 39.8f;
			l.linea (x + r * c, y + r * s + .8f, x + (r + 4.6f) * c, y + (r + 4.6f) * s + .8f, gorda ? 2.4f : 1, Color::hex (0xffe4c8, .25f));
			l.linea (x + r * c, y + r * s, x + (r + 4.6f) * c, y + (r + 4.6f) * s, gorda ? 2.4f : .95f, Color::hex (0x4a2b12));
		};
		for (int k = -5; k <= 5; k++) if (30 * k != fuerte) marca (30 * k, k == -5 || k == 5);
		if (fuerte < 999) marca (fuerte, true);
		l.sombra (x - 33, y - 27, 66, 68, 33, 8, Color (.1f, .04f, .02f, .5f));
		l.circulo (x, y, 34.6f, Pintura::lineal (0, y - 34.6f, 0, y + 34.6f, { { 0, Color::hex (0xd8d7d5) }, { .3f, Color::hex (0xb4b4b5) }, { .75f, Color::hex (0x8e9094) }, { 1, Color::hex (0x5a5f67) } }));
		l.arco (x, y, 34.1f, 0, 2 * PI_F, .8f, Pintura::lineal (0, y - 34, 0, y + 34, { { 0, Color (1, 1, 1, .35f) }, { .5f, Color (.2f, .2f, .22f, .25f) }, { 1, Color (.12f, .13f, .16f, .7f) } }));
		l.circulo (x, y - .4f, 30.9f, Color::hex (0xfaf9f7));
		l.circulo (x, y - .4f, 29.9f, Pintura::lineal (0, y - 30, 0, y + 30, { { 0, Color::hex (0xe3e1dc) }, { .45f, Color::hex (0xd9d6cf) }, { 1, Color::hex (0xe1ded7) } }));
		const float a = (-150 + 300 * (float) params ()[i].a_normal (val (i)) - 90) * PI_F / 180, X = x + 20.2f * std::cos (a), Y = y - .4f + 20.2f * std::sin (a);
		l.circulo (X, Y + .7f, 4.7f, Color (1, 1, 1, .7f));
		l.circulo (X, Y, 4.6f, Color::hex (0x5f6062));
		l.circulo (X, Y + .4f, 3.7f, Color::hex (0x97989a));
		zonas.push_back ({ Zona::Perilla, i, x - 35, y - 35, 70, 70, 0, 200 });
	}
	void luz (Lienzo& l, float x, float y)
	{
		const bool si = val (IGUALA) > .5;
		if (si) l.circulo (x, y, 20, Pintura::radial (x, y, 20, { { .5f, Color::hex (0xffd070, .35f) }, { 1, Color::hex (0xffd070, 0) } }));
		l.circulo (x, y + 1, 11.7f, Color::hex (0xffe4c8, .4f));
		l.circulo (x, y, 11.5f, Color::hex (0x6b431c));
		l.circulo (x, y, 9.9f, Pintura::lineal (0, y - 10, 0, y + 10, si ? std::vector<std::pair<float, Color>> { { 0, Color::hex (0xffeaa4) }, { .4f, Color::hex (0xf8cf74) }, { 1, Color::hex (0xeebb58) } }
			: std::vector<std::pair<float, Color>> { { 0, Color::hex (0xf4f1ea) }, { .5f, Color::hex (0xe2dcd1) }, { 1, Color::hex (0xcfc6b8) } }));
		l.arco (x, y, 9.3f, PI_F * 1.05f, PI_F * 1.95f, .8f, Color (1, 1, 1, .5f));
		zonas.push_back ({ Zona::Boton, IGUALA, x - 12, y - 12, 24, 24 });
	}
	/** Ranura del pedal: dos topes blancos y, entre ellos, el pie. */
	void recorrido (Lienzo& l, float x)
	{
		auto en = [] (double v) { return 270 - 104 * (float) v; };
		l.redondo (x - 2.5f, 115, 5.6f, 209, 2.5f, Color::hex (0xffe4c8, .35f));
		l.redondo (x - 2.6f, 114.5f, 5.2f, 208.8f, 2.4f, Color::hex (0x3b2414));
		for (float y : { 161.f, 276.f }) l.rellenar (vintage::poligono ({ { x + 5.4f, y }, { x + 11.8f, y - 3.3f }, { x + 11.8f, y + 3.3f } }), Color::hex (0x5a3617));
		const float a = en (val (DESDE)), b = en (val (HASTA));
		for (int i : { DESDE, HASTA }) {
			const float y = i == DESDE ? a : b - 14;
			l.redondo (x - 2, y, 4, 14, 1.6f, Pintura::lineal (x - 2, 0, x + 2, 0, { { 0, Color::hex (0xf4f3f1) }, { .6f, Color::hex (0xe6e4e0) }, { 1, Color::hex (0xb9b6b0) } }));
			zonas.push_back ({ Zona::Vertical, i, x - 9, y, 18, 14, 0, 208 });
		}
		const float y0 = a - 12, y1 = b + 12, y = y0 + (y1 - y0) * (float) val (PEDAL), r = y0 - y1;
		l.sombra (x - 6, y - 11, 13, 26, 6, 3, Color (.1f, .04f, .02f, .55f));
		l.redondo (x - 5.8f, y - 12, 11.6f, 24, 5.6f, Pintura::lineal (0, y - 12, 0, y + 12, { { 0, Color::hex (0xffffff) }, { .5f, Color::hex (0xe4e4e5) }, { 1, Color::hex (0xb9babd) } }));
		l.marco (x - 5.5f, y - 11.7f, 11, 23.4f, 5.3f, .7f, Color::hex (0x7d7a78, .55f));
		l.rect (x - 3.4f, y - .4f, 6.8f, .9f, Color::hex (0x97979a));
		zonas.push_back ({ Zona::Vertical, PEDAL, x - 9, y - 12, 18, 24, 0, std::fabs (r) < 20 ? (r < 0 ? -20.f : 20.f) : r });
	}

	double _sr = 48000, _pico = 0, _env = 0, _pe = 0, _ps = 0, _se = 0, _ss = 0, _pc = 0, _igual = 1, _comp = 1, _nivel = -1, _pos = 0, _rq = 0;
	double _f = 0, _q = 1, _g = 1, _f2 = 0, _q2 = 1, _k2 = 0, _alto = 0, _g1 = 0;
	int _modo = -1;
	Canal _c[2];
	
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Wah> (); }
