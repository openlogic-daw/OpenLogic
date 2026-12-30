// Scanner Vibrato: la línea de retardo por etapas del órgano y el escáner que la recorre de ida y vuelta.
#include "nucleo/retardo.hpp"
#include "nucleo/vintage_vista.hpp"
using namespace ol;
using namespace ol::vintage;

namespace {

enum { TIPO, HONDO, FASE, RITMO_I, RITMO_D };

/** Paso bajo de cuarto orden de Bessel: lo que pierde la señal al final de la línea. */
struct Bessel {
	double b[2], a1[2], a2[2], z[2][2] = {};
	void preparar (double hz, double sr)
	{
		const double T = std::tan (PI * hz / sr), F[2] = { 1.4302, 1.6034 }, Q[2] = { .52193, .80554 };
		for (int k = 0; k < 2; k++) {
			const double t = T * F[k], d = 1 + t / Q[k] + t * t;
			b[k] = t * t / d; a1[k] = 2 * (t * t - 1) / d; a2[k] = (1 - t / Q[k] + t * t) / d;
		}
	}
	double tic (double x)
	{
		for (int k = 0; k < 2; k++) {
			const double y = b[k] * x + z[k][0];
			z[k][0] = 2 * b[k] * x - a1[k] * y + z[k][1];
			z[k][1] = b[k] * x - a2[k] * y;
			x = y;
		}
		return x;
	}
};

class ScannerVibrato final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Scanner Vibrato", "Fx|Modulation", { 0x4f4c5356, 0x5363616e, 0x56696272, 0x61746f01 }, 748, 260, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Vibrato Type", "", 0, 6, 6, Escala::Pasos, 0, { "C0", "V1", "C1", "V2", "C2", "V3", "C3" } },
			{ "Chorus Depth", "", -1, 1, 0, Escala::Lineal, 2 },
			{ "Stereo Phase", "°", -10, 360, -10, Escala::Lineal, 0 },
			{ "Rate Left", "Hz", 1, 8, 6.85, Escala::Lineal, 2 },
			{ "Rate Right", "Hz", 1, 8, 6.85, Escala::Lineal, 2 },
		};
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr;
		for (auto& l : _l) l.preparar ((size_t) (.0011 * sr) + 8);
		// Realce de agudos de 6 dB sobre 4,2 kHz, con 3,23 dB de base
		const double t = std::tan (PI * 4200 / sr), d = 1 + t;
		_b0 = (2.8932 + 1.45 * t) / d; _b1 = (1.45 * t - 2.8932) / d; _a1 = (t - 1) / d;
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& l : _l) l.limpiar ();
		for (auto& f : _f) { f = Bessel (); f.preparar (2800, _sr); }
		for (int c = 0; c < 2; c++) { _x[c] = _y[c] = 0; _t[c] = 0; _s[c] = 1; }
		_listo = false;
	}
	double cola () const override { return .05; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const int tipo = (int) val (TIPO), v = tipo ? (tipo - 1) / 2 : 0;
		const bool coro = tipo && tipo % 2 == 0, libre = val (FASE) < 0;
		// Largo de la línea, pérdida al final y lo redondeado que da la vuelta, por cada juego de tomas
		static const double D[3] = { 23.717, 39.6, 47.981 }, M[3] = { .2925, .5, .5 };
		static const int P[3] = { 9, 5, 0 };
		const double k = 1 + val (HONDO), base = v ? .35 : .55, moja = !tipo ? 0 : coro ? base * k : 1;
		const double meta[4] = { D[v] * _sr / 48000, M[v], moja, 1 - moja };
		if (!_listo) { for (int i = 0; i < 4; i++) _m[i] = meta[i]; _listo = true; }
		const double paso = 1 - std::exp (-1 / (.01 * _sr)), giro = val (FASE) / 360;
		const float dx[2] = { (float) (4 * val (RITMO_I) / _sr), (float) (4 * val (RITMO_D) / _sr) };
		for (int i = 0; i < n; i++) {
			for (int j = 0; j < 4; j++) _m[j] += paso * (meta[j] - _m[j]);
			for (int c = 0; c < 2; c++) {
				_t[c] += _s[c] * dx[c];
				if (_t[c] >= 1) { _t[c] = 2 - _t[c]; _s[c] = -1; } else if (_t[c] <= -1) { _t[c] = -2 - _t[c]; _s[c] = 1; }
			}
			for (int c = 0; c < 2; c++) {
				double x = in[c][i];
				if (std::fabs (x) < 1e-20) x = 0;
				const double s = _b0 * x + _b1 * _x[c] - _a1 * _y[c];
				_x[c] = x; _y[c] = std::fabs (s) < 1e-20 ? 0 : s;
				_l[c].mete ((float) s);
				double t = _t[c];
				if (c && !libre) { // el derecho sigue al izquierdo con su desfase
					double g = (_s[0] > 0 ? .25 * (_t[0] + 1) : .5 + .25 * (1 - _t[0])) + giro;
					g -= std::floor (g);
					t = g < .5 ? 4 * g - 1 : 3 - 4 * g;
				}
				const double r = P[v] ? (t - std::pow (std::fabs (t), P[v]) * (t < 0 ? -1 : 1) / P[v] + 1 - 1. / P[v]) / 2 : (t + 1) / 2;
				const double d = _m[0] * r, m = _m[1] * r;
				const size_t e = (size_t) d;
				const double f = d - e, q = (1 - f) * _l[c].lee (e) + f * _l[c].lee (e + 1);
				out[c][i] = (float) (_m[3] * s + _m[2] * (q + m * (_f[c].tic (q) - q)));
			}
		}
	}
	void pintar (Lienzo& l) override
	{
		fondo (l);
		const Color oro = Color::hex (0x8c7748), gris = Color::hex (0x6e6e6e);
		auto cartel = [&] (const char* t, float x, float x0, float x1, float a) {
			l.texto (t, x, 70.9f, 14.4f, oro, Centro, .5f, .25f);
			l.rect (x0, 65.8f, x - a - x0, 1.2f, oro.alfa (.75f)); l.rect (x + a, 65.8f, x1 - x - a, 1.2f, oro.alfa (.75f));
		};
		cartel ("VIBRATO/CHORUS", 247, 59, 425, 72);
		cartel ("RATE", 576, 463, 689, 23);
		const int tipo = (int) val (TIPO);
		const bool coro = tipo && tipo % 2 == 0, libre = val (FASE) < 0;
		auto mando = [&] (int i, float x, const char* t, float k, float tope = 150) {
			const Param& p = params ()[i];
			const float n = (float) ((val (i) - p.min) / (p.max - p.min));
			if (p.pasos.empty ()) for (int j = -5; j <= 5; j++) { const Giro g (x, 146, (j * 30 - 90) * RAD); l.rellenar (g.barra (43, 50, .75f, .75f), Color::hex (0x787878, .75f * k)); }
			boton (l, x, 146, (-tope + 2 * tope * n - 90) * RAD, k);
			l.texto (t, x, i == TIPO ? 213 : 214.8f, 10.8f, oro.alfa (k), Centro, .3f);
			if (k == 1) zonas.push_back ({ Zona::Perilla, i, x - 40, 106, 80, 80 });
		};
		mando (TIPO, 115.5f, "TYPE", 1, 143);
		static const float LX[7] = { 78.5f, 65.5f, 75.5f, 115, 155, 165, 150 }, LY[7] = { 189.3f, 154.4f, 118.3f, 102, 118.3f, 154.4f, 189.3f };
		for (int i = 0; i < 7; i++) {
			l.texto (params ()[TIPO].pasos[i], LX[i], LY[i], 10.8f, gris, Centro, .2f);
			zonas.push_back ({ Zona::Opcion, TIPO, LX[i] - 10, LY[i] - 11, 20, 14, (double) i });
		}
		mando (HONDO, 248, "DEPTH", coro ? 1 : .45f);
		mando (FASE, 375, "STEREO PHASE", 1);
		l.texto ("FREE", 335, 198.5f, 9.8f, gris, Centro, .1f); l.texto ("0", 326, 177.3f, 9.8f, gris, Centro, .1f); l.texto ("360", 414.5f, 198.5f, 9.8f, gris, Centro, .1f);
		mando (RITMO_I, 512, "LEFT", 1);
		mando (RITMO_D, 639, "RIGHT", libre ? 1 : .45f);
	}

private:
	/** Ruido suave de una dimensión o dos, para la veta. */
	static float azar (int x, int y) { uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 1023) / 1023.f - .5f; }
	static float suave (float x, float y)
	{
		const int i = (int) std::floor (x), j = (int) std::floor (y);
		float a = x - i, b = y - j;
		a = a * a * (3 - 2 * a); b = b * b * (3 - 2 * b);
		return (azar (i, j) * (1 - a) + azar (i + 1, j) * a) * (1 - b) + (azar (i, j + 1) * (1 - a) + azar (i + 1, j + 1) * a) * b;
	}
	/** Madera barnizada: u corre a lo largo de la veta. */
	static Color madera (float u, float v, Color c)
	{
		const float n = .09f * suave (u * .012f, v * .11f) + .05f * suave (u * .035f + 7, v * .55f) + .07f * suave (u * .08f, v * 1.7f + 31) + .09f * suave (u * .35f, v * 2.6f) + .05f * grano (u, v);
		return Color (c.r * (1 + n * 1.5f), c.g * (1 + n * 1.7f), c.b * (1 + n * 1.6f));
	}
	static void fondo (Lienzo& l)
	{
		static thread_local std::vector<uint32_t> hecho;
		static thread_local float escala = 0;
		if (escala == l.s && hecho.size () == l.px.size ()) { l.px = hecho; return; }
		l.rect (0, 0, 748, 260, Color::hex (0x0c0806));
		auto liston = [&] (float x, float y, float w, float h, Color a, Color b, bool pie) {
			l.rect (x, y, w, h, Pintura::funcion ([=] (float X, float Y) { const float t = pie ? (X - x) / w : (Y - y) / h; return pie ? madera (Y, X * 1.3f + x, mezcla (a, b, t)) : madera (X, Y + y * 3, mezcla (a, b, t)); }));
		};
		liston (15.5f, 1, 717, 38, Color::hex (0x70361d), Color::hex (0x763a20), false);
		l.rect (15.5f, 1, 717, 1, Color::hex (0xc08050, .45f));
		l.rect (15.5f, 37.2f, 717, 1.6f, Color::hex (0xa85a2c, .55f));
		liston (15.5f, 238.2f, 717, 21, Color::hex (0x5b2b17), Color::hex (0x461f10), false);
		l.rect (15.5f, 238.2f, 717, 1, Color::hex (0xa06038, .45f));
		// arañazos del barniz
		for (int i = 0; i < 60; i++) {
			const float x = 24 + 700 * (azar (i, 3) + .5f), y = 4 + 29 * (azar (i, 9) + .5f), w = 5 + 13 * (azar (i, 5) + .5f), h = 9 * azar (i, 7);
			l.linea (x, y, x + w, std::clamp (y + h, 3.f, 36.f), .5f, Color::hex (0xd89060, .10f + .12f * (azar (i, 11) + .5f)));
		}
		for (float x : { 1.f, 734.f }) {
			liston (x, 0, 13.5f, 259, Color::hex (0x713c23), Color::hex (0x683821), true);
			l.rect (x, 0, 13.5f, 259, Pintura::lineal (0, 0, 0, 259, { { 0, Color::hex (0xffb080, .16f) }, { .3f, Color::hex (0xffb080, 0) }, { .35f, Color (0, 0, 0, 0) }, { 1, Color (0, 0, 0, .5f) } }));
			l.rect (x, 0, 1, 259, Color::hex (0xffb080, .2f));
		}
		// cuero
		l.rect (15.5f, 39.5f, 717, 198, Pintura::funcion ([] (float x, float y) {
			const float t = (y - 39.5f) / 198, k = .095f + .05f * std::min (1.f, t * 4) - .015f * t, n = .014f * suave (x * .55f, y * .55f) + .012f * suave (x * 1.3f, y * 1.3f) + .008f * grano (x, y);
			return Color (k + n, k + n, k + n);
		}));
		l.rect (15.5f, 39.5f, 717, 14, Pintura::lineal (0, 39.5f, 0, 53.5f, { { 0, Color (0, 0, 0, .6f) }, { 1, Color (0, 0, 0, 0) } }));
		l.rect (15.5f, 39.5f, 7, 198, Pintura::lineal (15.5f, 0, 22.5f, 0, { { 0, Color (0, 0, 0, .5f) }, { 1, Color (0, 0, 0, 0) } }));
		l.rect (725.5f, 39.5f, 7, 198, Pintura::lineal (725.5f, 0, 732.5f, 0, { { 0, Color (0, 0, 0, 0) }, { 1, Color (0, 0, 0, .5f) } }));
		l.rect (15.5f, 232, 717, 5.5f, Pintura::lineal (0, 232, 0, 237.5f, { { 0, Color (0, 0, 0, 0) }, { 1, Color (0, 0, 0, .55f) } }));
		hecho = l.px;
		escala = l.s;
	}
	/** Perilla de plástico negro con el canto ondulado y una cuña blanca. */
	static void boton (Lienzo& l, float x, float y, float a, float k)
	{
		l.circulo (x, y + 7, 45, Pintura::radial (x, y + 7, 45, { { 0, Color (0, 0, 0, .75f * k) }, { .8f, Color (0, 0, 0, .55f * k) }, { 1, Color (0, 0, 0, 0) } }));
		l.circulo (x, y, 38.6f, Pintura::lineal (0, y - 39, 0, y + 39, { { 0, Color::hex (0x4c4c4c, k) }, { .3f, Color::hex (0x2c2c2c, k) }, { 1, Color::hex (0x303030, k) } }));
		l.circulo (x, y, 37.7f, Color::hex (0x191919, k));
		auto onda = [&] (float r, float dy, float h) {
			std::vector<Punto> p;
			for (int i = 0; i < 180; i++) { const float g = i * PI_F / 90, R = r + h * std::cos (30 * g + a * 30); p.push_back ({ x + R * std::cos (g), y + dy + R * std::sin (g) }); }
			return poligono (p);
		};
		// dientes: claros arriba, donde les da la luz
		for (int i = 0; i < 30; i++) {
			const float g = a + i * PI_F / 15, luz = std::max (0.f, -std::sin (g));
			const Giro q (x, y, g);
			l.rellenar (poligono ({ q (34, -2.7f), q (37.2f, -2.5f), q (37.2f, 2.5f), q (34, 2.7f) }), Color::hex (0x6a6a6a, k * (.08f + .92f * luz)));
		}
		l.rellenar (onda (35.1f, .4f, .7f), Color::hex (0x090909, k));
		l.rellenar (onda (34.2f, 0, .7f), Pintura::lineal (0, y - 35, 0, y + 35, { { 0, Color::hex (0x2b2b2b, k) }, { .5f, Color::hex (0x303030, k) }, { 1, Color::hex (0x292929, k) } }));
		const Giro g (x, y, a);
		l.rellenar (g.barra (15.2f, 33.8f, 2.3f, .7f), Color::hex (0xf2f2f2, k));
	}

	double _sr = 48000, _b0 = 1, _b1 = 0, _a1 = 0, _x[2] = {}, _y[2] = {}, _m[4] = {};
	float _t[2] = {}, _s[2] = { 1, 1 };
	Linea _l[2];
	Bessel _f[2];
	bool _listo = false;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<ScannerVibrato> (); }
