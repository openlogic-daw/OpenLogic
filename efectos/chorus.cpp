// Chorus: una copia que se retrasa más y menos, al revés en cada canal.
#include "nucleo/modulacion.hpp"
#include "nucleo/piezas.hpp"
using namespace ol;

namespace {

enum { MEZCLA, INTENSIDAD, RITMO, DMODE };

class Chorus final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Chorus", "Fx|Modulation", { 0x4f4c4368, 0x43686f72, 0x75732020, 0x20200001 }, 388, 149, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Mix", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Intensity", "%", 0, 100, 10, Escala::Lineal, 1, {}, 1, { 0, 20, 60, 100 } },
			{ "Rate", "Hz", 0, 20, .5, Escala::Lineal, 3, {}, 1, { 0, 2, 20 } },
			{ "D-Mode", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; _c.preparar (sr); }
	void limpiar () override { _c.limpiar (); }
	double cola () const override { return .03; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		_c.v.libre (val (RITMO), _sr);
		Coro::Mandos m { 110, val (INTENSIDAD) / 100 };
		m.mezcla = val (MEZCLA) / 100;
		m.cruce = val (DMODE) > .5;
		_c.procesar (in, out, n, m);
	}
	void pintar (Lienzo& l) override
	{
		const bool d = val (DMODE) > .5;
		fondo_azul (l, 0, 0, 388, 149);
		perilla (*this, l, RITMO, { 68, 91.5f, 25, "Rate", "0", "20", 14.5f, 1, 0, nullptr, nullptr, .74f, 4.6f });
		perilla (*this, l, INTENSIDAD, { 169, 91.5f, 25, "Intensity", "", "", 14.5f, 1, 0, nullptr, nullptr, .74f, 4.6f });
		l.texto ("D-Mode", 245, 37.5f, 10.8f, GRIS, Centro);
		si_no (*this, l, DMODE, 244.5f, 54.5f);
		perilla (*this, l, MEZCLA, { 322, 91.5f, 25, "Mix", "", "", 14.5f, d ? .45f : 1.f, 0, nullptr, d ? "50" : nullptr, .74f, 4.6f });
	}

private:
	double _sr = 48000;
	Coro _c;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Chorus> (); }
