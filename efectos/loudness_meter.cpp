// Loudness Meter: sonoridad momentánea, corta e integrada, y su margen, según la norma ITU-R BS.1770 y EBU 3342.
#include "nucleo/ecos_vista.hpp"
#include "nucleo/medida.hpp"
using namespace ol;

namespace {

enum { MARCHA, BORRAR, OBJETIVO };

class Loudness final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Loudness Meter", "Fx|Analyzer", { 0x4f4c4c6f, 0x75646e65, 0x656e4c6f, 0x67690001 }, 220, 429, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Start", "", 0, 1, 0, Escala::Pasos, 0, { "Pause", "Start" } },
			{ "Reset", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Target Loudness", "LUFS", -30, 0, -14, Escala::Lineal, 0 },
		};
		return p;
	}
	void preparar (double sr) override { _s.preparar (sr); }
	void limpiar () override { _s.limpiar (); }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const double b = val (BORRAR);
		if (b != _b) { _s.borrar (); _b = b; }
		_s.corre = val (MARCHA) > .5;
		for (int i = 0; i < n; i++) {
			_s.mete (in[0][i], in[1][i]);
			for (int k = 0; k < 2; k++) out[k][i] = in[k][i];
		}
	}
	void pintar (Lienzo& l) override
	{
		hondo (l, 0, 0, 220, 429);
		l.texto ("LUFS", 118.5f, 25.6f, 14.9f, GRIS, Centro);
		const float Y0 = 69.7f, Y1 = 303.7f, v[3] = { _s.m, _s.s, _s.i };
		const auto& e = escala_medidor ();
		for (size_t k = 0; k < e.size (); k++) {
			const float y = Y0 + 18 * k;
			l.texto (e[k].first, 40.5f, y + 4.6f, 11.6f, k == 2 ? Color::hex (0xa3afb9) : NUMERO, Der);
			l.rect (49, y - .3f, 131, .7f, k == 2 ? Color::hex (0x3e4955) : LINEA);
		}
		for (int k = 0; k < 4; k++) l.rect (59.5f + 40 * k, 33, .7f, 272, LINEA);
		for (int k = 0; k < 3; k++) {
			const float x = 79.5f + 40 * k;
			l.texto (k ? k == 1 ? "S" : "I" : "M", x, 42.8f, 11, NUMERO, Centro);
			if (v[k] > -99) l.texto (decimas (v[k]), x - 1, 61, 11.2f, CIFRA_MED, Centro);
			columna (l, x - 7.5f, 15, Y0, Y1 + 1.5f, v[k], 0);
		}
		const float y = Y0 + (Y1 - Y0) * sitio ((float) val (OBJETIVO)) + 1.2f;
		l.rect (59, y - .4f, 121, .9f, UMBRAL);
		l.trazar ({ { 53, y - 4 }, { 58, y }, { 53, y + 4 } }, 1.1f, UMBRAL);
		zonas.push_back ({ Zona::Vertical, OBJETIVO, 46, y - 7, 134, 14, 0, 170 });
		l.texto ("LU Range", 63, 341.5f, 14.4f, GRIS, Centro);
		l.texto ("Integrated", 157, 341.5f, 14.4f, GRIS, Centro);
		l.texto (_s.margen < 0 ? "--" : decimas (_s.margen), 63, 365, 19, CIFRA_MED, Centro);
		l.texto (decimas (v[2]), 157, 365, 19, CIFRA_MED, Centro);
		boton (l, MARCHA, 57, val (MARCHA) > .5 ? "Pause" : "Start");
		boton (l, BORRAR, 111, "Reset");
	}

private:
	Sonoridad _s;
	double _b = 0;

	void boton (Lienzo& l, int i, float x, const char* t)
	{
		const bool si = i == MARCHA && val (i) > .5;
		l.redondo (x, 380, 52, 27, 3.5f, si ? Color::hex (0x2b4358) : Color::hex (0x2b3442));
		l.texto (t, x + 26, 398.6f, 14, si ? CIFRA_MED : Color::hex (0xaeb9c4), Centro);
		zonas.push_back ({ Zona::Boton, i, x, 380, 52, 27 });
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Loudness> (); }
