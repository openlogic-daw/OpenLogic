// Correlation Meter: parecido entre los dos canales, de -1 a +1.
#include "nucleo/ecos_vista.hpp"
#include "nucleo/medida.hpp"
using namespace ol;

namespace {

class Correlation final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Correlation Meter", "Fx|Analyzer", { 0x4f4c436f, 0x7272656c, 0x656e4c6f, 0x67690001 }, 516, 129, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = { { "Reaction", "", 0, 2, 1, Escala::Pasos, 0, { "Slow", "Medium", "Fast" } } };
		return p;
	}
	void preparar (double sr) override { _sr = sr; limpiar (); }
	void limpiar () override { _c.limpiar (); }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		static const double T[3] = { 1, .3, .1 };
		_c.mete (in[0], in[1], n, _sr, T[(int) val (0)]);
		for (int k = 0; k < 2; k++) for (int i = 0; i < n; i++) out[k][i] = in[k][i];
	}
	void pintar (Lienzo& l) override
	{
		hondo (l, 0, 0, 516, 97);
		correlacion (l, _c, 29.5f, 487, 48, 10.5f, 17);
		for (float x : { 29.5f, 258.f, 487.f }) l.rect (x - .35f, 50, .7f, 5, LINEA);
		l.texto ("-1", 29, 68, 11, NUMERO, Centro);
		l.texto ("0", 258, 68, 11, NUMERO, Centro);
		l.texto ("+1", 486, 68, 11, NUMERO, Centro);
		// el ajuste que en el original va en el panel desplegable
		l.rect (0, 97, 516, 32, Color::hex (0x212121));
		l.texto ("Reaction:", 192, 117, 12.6f, Color::hex (0xa6a6a6), Der);
		l.redondo (199, 103, 244, 19.5f, 5, Color::hex (0x3a3a3a));
		l.texto (params ()[0].texto (val (0)), 209, 117, 12.6f, Color::hex (0xe6e6e6));
		for (int s : { -1, 1 }) l.trazar ({ { 430, 112.7f + s * 2 }, { 433, 112.7f + s * 5 }, { 436, 112.7f + s * 2 } }, 1.2f, Color::hex (0xb5b5b5));
		zonas.push_back ({ Zona::Menu, 0, 199, 103, 244, 19.5f });
	}

private:
	Correlacion _c;
	double _sr = 48000;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Correlation> (); }
