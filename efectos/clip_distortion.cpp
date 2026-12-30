// Clip Distortion: paso alto, saturación u / (1 + k·|u|) a doble frecuencia, paso bajo, mezcla, paso bajo y estante de agudos.
#include "nucleo/sucio.hpp"
using namespace ol;

namespace {

enum { ENTRADA, DRIVE, TONO, SIMETRIA, CORTE, MEZCLA, BAJO, AGUDOS, GANANCIA, SALIDA };

/** Curva de la simetría: a = √(1 − σ), con k = 10·(1 ± σ) a cada lado. */
double sesgo (double s)
{
	static const double S[] = { 0, 5, 10, 15, 25, 35, 50, 60, 75, 90, 100 };
	static const double A[] = { 0, -.1342, -.2572, -.4372, -.7028, -.9291, -1.2075, -1.3944, -1.6995, -2.0103, -2.3076 };
	const double p = std::min (std::fabs (s), 100.);
	int i = 1;
	while (p > S[i]) i++;
	const double t = (p - S[i - 1]) / (S[i] - S[i - 1]);
	return std::exp (A[i - 1] * (1 - t) + A[i] * t);
}
double satura (double u, double a, double lado)
{
	const double q = a * a, k = 10 * ((u > 0) == (lado >= 0) ? 2 - q : q);
	return a * u / (1 + k * std::fabs (u));
}

/** Un polo por exponencial: y += g·(x − y). */
struct Polo {
	double g = 1, y[2] = {};
	void pon (double f, double sr) { g = 1 - std::exp (-2 * PI * f / sr); }
	double tic (double x, int c) { return y[c] += g * (x - y[c]); }
	void limpiar () { y[0] = y[1] = 0; }
};

/** Estante de agudos de un polo, ganancia v (lineal) por encima de f. */
struct Estante {
	double b = 0, p = 0, v = 1, x1[2] = {}, l[2] = {};
	void pon (double f, double db_, double sr)
	{
		v = db (db_);
		const double k = std::tan (PI * std::min (f, sr * .49) * std::min (v, 1.) / sr);
		b = k / (1 + k); p = (1 - k) / (1 + k);
	}
	double tic (double x, int c) { l[c] = p * l[c] + b * (x + x1[c]); x1[c] = x; return v * x - (v - 1) * l[c]; }
	void limpiar () { x1[0] = x1[1] = l[0] = l[1] = 0; }
};

/** Filtros con que se sube y se baja de frecuencia, ajustados a la respuesta del original. */
const double SUBE[8] = { .04687, .25861, .48694, .16840, .03995, .00436, -.00045, -.00262 }, BAJA[5] = { .43597, .47748, .07447, .01624, -.00447 };

class Clip final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Clip Distortion", "Fx|Distortion", { 0x4f4c4453, 0x436c6970, 0x44697374, 0x00000001 }, 772, 252, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Input Gain", "dB", -30, 30, 0, Escala::Lineal, 1 },
			{ "Drive", "dB", 0, 50, 6, Escala::Lineal, 1 },
			{ "Tone", "Hz", 20, 20000, 730, Escala::Log, 0 },
			{ "Symmetry", "%", -100, 100, 0, Escala::Lineal, 0 },
			{ "Clip Filter", "Hz", 20, 20000, 2000, Escala::Log, 0 },
			{ "Mix", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "LP Filter", "Hz", 20, 20000, 730, Escala::Log, 0 },
			{ "High Shelving", "Hz", 20, 20000, 3100, Escala::Log, 0 },
			{ "Gain", "dB", -30, 30, 0, Escala::Lineal, 1 },
			{ "Output Gain", "dB", -30, 30, 0, Escala::Lineal, 1 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; limpiar (); }
	void limpiar () override
	{
		_corte.limpiar (); _bajo.limpiar (); _est.limpiar ();
		memset (_h, 0, sizeof _h); memset (_u, 0, sizeof _u); memset (_hx, 0, sizeof _hx); memset (_hy, 0, sizeof _hy);
		_i = 0; _g[0] = -1;
	}
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const double m = val (MEZCLA) / 100, ent = db (val (ENTRADA)), sal = db (val (SALIDA)), meta[4] = { ent * db (val (DRIVE)), ent * (1 - m) * sal, m * sal, sesgo (val (SIMETRIA)) };
		const double k = 1 - std::exp (-1 / (.008 * _sr)), lado = val (SIMETRIA);
		if (_g[0] < 0) memcpy (_g, meta, sizeof _g);
		const double t = std::tan (PI * std::min (val (TONO), _sr * .49) / _sr), hg = 1 / (1 + t), hp = (1 - t) / (1 + t);
		_corte.pon (val (CORTE), 2 * _sr); _bajo.pon (val (BAJO), _sr); _est.pon (val (AGUDOS), val (GANANCIA), _sr);
		for (int i = 0; i < n; i++) {
			for (int q = 0; q < 4; q++) _g[q] += (meta[q] - _g[q]) * k;
			for (int c = 0; c < 2; c++) {
				const double x = in[c][i];
				_hy[c] = hp * _hy[c] + hg * (x - _hx[c]); _hx[c] = x;
				double y = 0;
				for (int j = 0; j < 2; j++) {
					const int o = (_i * 2 + j) & 15;
					_h[c][o] = j ? 0 : 2 * _hy[c];
					double u = 0;
					for (int q = 0; q < 8; q++) u += SUBE[q] * _h[c][(o - q) & 15];
					_u[c][o] = _corte.tic (satura (_g[0] * u, _g[3], lado), c);
					if (j == 0) for (int q = 0; q < 5; q++) y += BAJA[q] * _u[c][(o - q) & 15];
				}
				out[c][i] = (float) _est.tic (_bajo.tic (_g[1] * x + _g[2] * y, c), c);
			}
			_i++;
		}
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 0, 0, 115, 252); fondo_azul (l, 431, 0, 341, 252);
		l.linea (544, 12, 544, 240, 1, Color (0, 0, 0, .18f)); l.linea (657, 12, 657, 240, 1, Color (0, 0, 0, .18f));
		perilla (*this, l, ENTRADA, { 59.5f, 84, 25, "Input Gain", "-30", "30", 14.5f, 1, .5 });
		perilla (*this, l, DRIVE, { 59.5f, 200.5f, 25, "Drive", "0", "50" });
		perilla (*this, l, MEZCLA, { 487, 84, 25, "Mix" });
		perilla (*this, l, BAJO, { 487, 200.5f, 25, "LP Filter", "20", "20 k" });
		perilla (*this, l, AGUDOS, { 600.5f, 84, 25, "High Shelving", "20", "20 k" });
		perilla (*this, l, GANANCIA, { 600.5f, 200.5f, 25, "Gain", "-30", "30", 14.5f, 1, .5 });
		perilla (*this, l, SALIDA, { 714, 135.5f, 25, "Output Gain", "-30", "30", 14.5f, 1, .5 });

		pantalla (l, 115, 0, 316, 252);
		const float X0 = 130, X1 = 415, YM = 125, XM = 272.5f;
		for (int i = 0; i < 6; i++) { const float x = 182.5f + 45 * i; if (std::fabs (x - XM) > 5) l.linea (x, 27, x, 221, .8f, Color (.6f, .75f, 1, .06f)); }
		for (float y : { 35.f, 65.f, 95.f, 155.f, 185.f, 215.f }) l.linea (X0, y, X1, y, .8f, Color (.6f, .75f, 1, .07f));
		l.linea (X0, YM, X1, YM, 1, Color::hex (0x9aa4a8, .5f));
		const std::string a = params ()[TONO].texto (val (TONO), false) + " Hz", b = params ()[CORTE].texto (val (CORTE), false) + " Hz", s = params ()[SIMETRIA].texto (val (SIMETRIA), false) + " %";
		auto rotulo = [&] (const char* t, const std::string& v, float x, float y, bool der, Color c, int i) {
			const float p = l.ancho (t, 11.2f), q = l.ancho (v, 11.2f), x0 = der ? x - p - q : x;
			l.texto (t, x0, y, 11.2f, TENUE); l.texto (v, x0 + p, y, 11.2f, c);
			zonas.push_back ({ Zona::Vertical, i, x0, y - 13, p + q, 18, 0, 200 });
		};
		const Color cel = Color::hex (0xa8d0f0);
		rotulo ("Tone: ", a, 130, 16, false, cel, TONO);
		rotulo ("Clip Filter: ", b, 416, 16, true, cel, CORTE);
		rotulo ("Symmetry: ", s, 404, 243.5f, true, VERDE, SIMETRIA);
		auto en_x = [&] (double f) { return X0 + (float) (std::log10 (f / 20) / 3) * (X1 - X0); };
		const float xt = en_x (val (TONO)), xc = en_x (val (CORTE));
		for (float x : { xt, xc }) l.linea (x, 38, x, 221, 1, Color::hex (0x7f95ad, .45f));
		std::vector<Punto> v;
		for (float x = X0; x <= X1; x += 1) {
			const double f = 20 * std::pow (1000., (x - X0) / (X1 - X0)), h = f / val (TONO), c = f / val (CORTE);
			const float y = 47 - 4.15f * (float) (10 * std::log10 (h * h / (1 + h * h) / (1 + c * c)));
			if (y < 222) v.push_back ({ x, y });
		}
		if (v.size () > 1) l.trazar (v, 1.2f, AZUL_CURVA);
		v.clear ();
		const double A = sesgo (val (SIMETRIA)), g = db (val (DRIVE));
		for (float x = X0; x <= X1; x += .5f) v.push_back ({ x, std::clamp (YM - 600 * (float) satura (g * (x - XM) / (X1 - XM), A, val (SIMETRIA)), 27.f, 222.f) });
		l.trazar (v, 1.2f, VERDE_CURVA);
		l.circulo (XM, YM, 3, VERDE);
		l.circulo (xt, 36, 3, Color::hex (0x7cc4f5)); l.circulo (xc, 36, 3, Color::hex (0x7cc4f5));
		zonas.push_back ({ Zona::Plano, SIMETRIA, XM - 9, YM - 9, 18, 18, 0, 280, DRIVE, 200 });
		zonas.push_back ({ Zona::Horizontal, CORTE, xc - 8, 27, 16, 194, 0, X1 - X0 });
		zonas.push_back ({ Zona::Horizontal, TONO, xt - 8, 27, 16, 194, 0, X1 - X0 });
	}

private:
	double _sr = 48000, _g[4] = { -1 }, _hx[2] = {}, _hy[2] = {}, _h[2][16] = {}, _u[2][16] = {};
	unsigned _i = 0;
	Polo _corte, _bajo;
	Estante _est;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Clip> (); }
