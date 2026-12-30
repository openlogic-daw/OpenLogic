// Microphaser: un Phaser de ocho etapas con tres mandos; la intensidad fija el suelo del barrido.
#include "nucleo/ecos_vista.hpp"
#include "nucleo/fases.hpp"
using namespace ol;

namespace {

enum { RITMO, ATADO, NOTA, HONDURA, VUELTA };

class Microphaser final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Microphaser", "Fx|Modulation", { 0x4f4c4d70, 0x4d696372, 0x6f706861, 0x73657201 }, 388, 149, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Rate", "Hz", 0, 10, .22, Escala::Lineal, 2, {}, 1, { 0, 1, 10 } },
			{ "Sync", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Synced Rate", "", 0, Notas::N - 1, 13, Escala::Pasos, 0, Notas::nombres () },
			{ "Intensity", "%", 0, 100, 41, Escala::Lineal, 0 },
			{ "Feedback", "%", 0, 100, 37, Escala::Lineal, 0 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; _f.preparar (sr); }
	void limpiar () override { _f.limpiar (); }
	double cola () const override { return val (VUELTA) > 90 ? 2 : .5; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		if (val (ATADO) > .5) _f.a.atado (Notas::negras ((int) val (NOTA)), *this, _sr); else _f.a.libre (val (RITMO), _sr);
		_f.procesar (in, out, n, { suelo (val (HONDURA)), 5400, val (VUELTA) / 100, .5, 0, -180, 20000, 20, 8, false, false, false });
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 0, 0, 388, 149);
		auto mando = [&] (int i, float x, const char* t, const char* a = "", const char* b = "", float giro = -1) { perilla (*this, l, i, { x, 91, 25.5f, t, a, b, 14.5f, 1, 0, nullptr, nullptr, .74f, 4.6f, giro }); };
		if (val (ATADO) > .5) mando (NOTA, 89, "Rate", "32 bars", "1/64t", (float) Notas::giro ((int) val (NOTA)));
		else mando (RITMO, 89, "Rate", "0", "10");
		mando (HONDURA, 202, "Intensity");
		mando (VUELTA, 315, "Feedback");
		boton_nota (*this, l, ATADO, 40.5f, 40.5f);
	}

private:
	/** El suelo cae en la rejilla de cien pasos entre 20 Hz y 20 kHz, redondeado a dos cifras. */
	static double suelo (double p)
	{
		const double f = 20 * std::pow (1000., std::floor (.81 * (100 - p) + .5) / 100), u = f < 100 ? 1 : f < 1000 ? 10 : 100;
		return u * std::floor (f / u + .5);
	}
	double _sr = 48000;
	Fases _f;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Microphaser> (); }
