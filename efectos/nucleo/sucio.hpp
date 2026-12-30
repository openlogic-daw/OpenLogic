// Lo común de los efectos de distorsión: pantalla con rejilla y la pareja Distortion / Overdrive.
#pragma once
#include "piezas.hpp"

namespace ol {

const Color AZUL_CURVA = Color::hex (0x85b7e0), VERDE_CURVA = Color::hex (0x8fd097);

/** Pantalla oscura con sombra interior en los bordes. */
inline void pantalla (Lienzo& l, float x, float y, float w, float h)
{
	l.rect (x, y, w, h, Color::hex (0x151b25));
	const Color s = Color::hex (0x05080d, .6f), n = s.alfa (0);
	l.rect (x, y, 9, h, Pintura::lineal (x, 0, x + 9, 0, { { 0, s }, { 1, n } }));
	l.rect (x + w - 9, y, 9, h, Pintura::lineal (x + w - 9, 0, x + w, 0, { { 0, n }, { 1, s } }));
	l.rect (x, y, w, 9, Pintura::lineal (0, y, 0, y + 9, { { 0, s }, { 1, n } }));
	l.rect (x, y + h - 9, w, 9, Pintura::lineal (0, y + h - 9, 0, y + h, { { 0, n }, { 1, s } }));
}

/** Un polo bilineal. */
struct UnPolo {
	double p = 0, g = 1, x1[2] = {}, y1[2] = {};
	void bajo (double f, double sr) { const double k = std::tan (PI * std::min (f, sr * .49) / sr); g = k / (1 + k); p = (1 - k) / (1 + k); }
	double tic (double x, int c) { const double y = g * (x + x1[c]) + p * y1[c]; x1[c] = x; return y1[c] = y; }
	void limpiar () { x1[0] = x1[1] = y1[0] = y1[1] = 0; }
};

/** Datos en que se diferencian Distortion y Overdrive. */
struct Sucio {
	Ficha ficha;
	double max;               // tope de Drive en dB
	int decimales;
	double drive, tono, nivel;// valores de partida
	double (*curva) (double);
	double (*compensa) (double db);
};

class Suciedad final : public Efecto {
public:
	enum { DRIVE, TONO, SALIDA, COMPENSA };
	explicit Suciedad (const Sucio& s) : _s (s)
	{
		_p = {
			{ "Drive", "dB", 0, s.max, s.drive, Escala::Lineal, s.decimales },
			{ "Tone", "Hz", 20, 20000, s.tono, Escala::Log, 0 },
			{ "Output", "dB", -40, 20, s.nivel, Escala::Lineal, 1 },
			{ "Level Compensation", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } },
		};
	}
	const Ficha& ficha () const override { return _s.ficha; }
	const std::vector<Param>& params () const override { return _p; }
	void preparar (double sr) override { _sr = sr; limpiar (); }
	void limpiar () override { _f.limpiar (); _g = -1; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const double d = val (DRIVE), g = db (d), s = db (val (SALIDA)) * (val (COMPENSA) > .5 ? db (_s.compensa (d)) : 1), k = 1 - std::exp (-1 / (.008 * _sr));
		if (_g < 0) { _g = g; _n = s; }
		_f.bajo (val (TONO), _sr);
		for (int i = 0; i < n; i++) {
			_g += (g - _g) * k; _n += (s - _n) * k;
			for (int c = 0; c < 2; c++) out[c][i] = (float) (_n * _f.tic (_s.curva (_g * in[c][i]), c));
		}
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 0, 0, 261, 252);
		char t[8];
		snprintf (t, sizeof t, "%.0f", _s.max);
		perilla (*this, l, DRIVE, { 72, 84, 25, "Drive", "0", t });
		const double sal = val (SALIDA);
		snprintf (_t, sizeof _t, "%.1f", sal);
		perilla (*this, l, SALIDA, { 192, 84, 25, "Output", "-40", "20", 14.5f, 1, 0, nullptr, _t });
		l.texto ("0", 218.5f, 67, 8.5f, GRIS, Centro);
		perilla (*this, l, TONO, { 72, 200.5f, 25, "Tone", "20", "20 k" });
		l.texto ("Level Compensation", 191.5f, 192, 11.9f, GRIS, Centro);
		si_no (*this, l, COMPENSA, 192.5f, 209);

		pantalla (l, 261, 0, 290, 252);
		const float X0 = 276, X1 = 534, XM = 405, YM = 125, U = 73;
		for (float x : { 318.5f, 361.f, 447.5f, 491.f }) l.linea (x, 16, x, 236, .8f, Color (.6f, .75f, 1, .06f));
		for (float y : { YM - U, YM - U / 2, YM + U / 2, YM + U }) l.linea (X0, y, X1, y, .8f, Color (.6f, .75f, 1, .07f));
		l.linea (XM, 16, XM, 236, 1, Color (.6f, .75f, 1, .15f));
		l.linea (X0, YM, X1, YM, 1, Color (.6f, .75f, 1, .17f));
		l.texto ("TONE", 276, 121, 8.6f, TENUE.alfa (.85f));
		l.texto ("DRIVE", 534, 47.5f, 8.6f, TENUE.alfa (.85f), Der);
		std::vector<Punto> v;
		for (float x = X0; x <= X1; x += 1) {
			const double f = 20 * std::pow (1000., (x - X0) / (X1 - X0)) / val (TONO), y = YM + 5 * 10 * std::log10 (1 + f * f);
			if (y > 241) break;
			v.push_back ({ x, (float) y });
		}
		l.trazar (v, 1.2f, AZUL_CURVA);
		v.clear ();
		for (float x = X0; x <= X1 + .1f; x += .5f) v.push_back ({ x, YM - .5f - U * (float) _s.curva (db (val (DRIVE)) * (x - XM) / (X1 - XM)) });
		l.trazar (v, 1.2f, VERDE_CURVA);
	}

private:
	const Sucio& _s;
	std::vector<Param> _p;
	char _t[16] = "";
	double _sr = 48000, _g = -1, _n = 1;
	UnPolo _f;
};

}
