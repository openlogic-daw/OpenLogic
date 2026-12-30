// Flanger: como el Chorus, con un retardo muy corto que vuelve a entrar.
#include "nucleo/ecos_vista.hpp"
#include "nucleo/modulacion.hpp"
using namespace ol;

namespace {

enum { MEZCLA, INTENSIDAD, RITMO, VUELTA, ATADO, NOTA };

class Flanger final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Flanger", "Fx|Modulation", { 0x4f4c466c, 0x466c616e, 0x67657220, 0x20200001 }, 388, 149, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Mix", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Intensity", "%", 0, 100, 10, Escala::Lineal, 1, {}, 1, { 0, 20, 60, 100 } },
			{ "Rate", "Hz", 0, 20, 0, Escala::Lineal, 3, {}, 1, { 0, 2, 20 } },
			{ "Feedback", "%", -99, 99, 1, Escala::Lineal, 0 },
			{ "Sync", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Synced Rate", "", 0, Notas::N - 1, 13, Escala::Pasos, 0, Notas::nombres () },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; _c.v.media = true; _c.preparar (sr); }
	void limpiar () override { _c.limpiar (); }
	double cola () const override { return std::fabs (val (VUELTA)) > 95 ? 5 : 1; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		if (val (ATADO) > .5) _c.v.atado (Notas::negras ((int) val (NOTA)), *this, _sr);
		else _c.v.libre (val (RITMO), _sr);
		const double r = val (VUELTA) / 100;
		Coro::Mandos m { 23, val (INTENSIDAD) / 100 };
		m.realimentacion = r;
		m.mezcla = val (MEZCLA) / 100;
		_c.procesar (in, out, n, m);
	}
	void pintar (Lienzo& l) override
	{
		const bool a = val (ATADO) > .5;
		fondo_azul (l, 0, 0, 388, 149);
		boton_nota (*this, l, ATADO, 29.5f, 40.5f);
		if (a) perilla (*this, l, NOTA, { 78.5f, 91.5f, 25, "Rate", "32 bars", "1/64t", 14.5f, 1, 0, nullptr, nullptr, .74f, 4.6f, Notas::giro ((int) val (NOTA)) });
		else perilla (*this, l, RITMO, { 78.5f, 91.5f, 25, "Rate", "0", "20", 14.5f, 1, 0, nullptr, nullptr, .74f, 4.6f });
		perilla (*this, l, INTENSIDAD, { 161, 91.5f, 25, "Intensity", "", "", 14.5f, 1, 0, nullptr, nullptr, .74f, 4.6f });
		perilla (*this, l, VUELTA, { 244, 91.5f, 25, "Feedback", "", "", 14.5f, 1, .5, nullptr, nullptr, .74f, 4.6f });
		perilla (*this, l, MEZCLA, { 326, 91.5f, 25, "Mix", "", "", 14.5f, 1, 0, nullptr, nullptr, .74f, 4.6f });
	}

private:
	double _sr = 48000;
	Coro _c;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Flanger> (); }
