// Gain: nivel, inversión de fase por canal, balance, cambio de lado y suma a mono.
#include "nucleo/ecos_vista.hpp"
#include "nucleo/piezas.hpp"
using namespace ol;

namespace {

enum { GANANCIA, FASE_I, FASE_D, BALANCE, CAMBIO, MONO };

class Gain final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Gain", "Fx|Tools", { 0x4f4c4761, 0x696e4f70, 0x656e4c6f, 0x67690001 }, 388, 147, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Gain", "dB", -96, 24, 0, Escala::Lineal, 1 },
			{ "Phase Invert Left", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Phase Invert Right", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Balance", "%", -100, 100, 0, Escala::Lineal, 1 },
			{ "Swap L/R", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Mono", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
		};
		return p;
	}
	void preparar (double sr) override { _paso = 1 - std::exp (-1 / (.01 * sr)); limpiar (); }
	void limpiar () override { _listo = false; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		// Lo que va de cada entrada a cada salida: izquierda y luego derecha
		const double g = val (GANANCIA) <= -96 ? 0 : db (val (GANANCIA)), b = val (BALANCE) / 100;
		const double i = (val (FASE_I) > .5 ? -g : g) * (1 - std::max (b, 0.)), d = (val (FASE_D) > .5 ? -g : g) * (1 + std::min (b, 0.));
		double m[4] = { i, 0, 0, d };
		if (val (CAMBIO) > .5) { std::swap (m[0], m[2]); std::swap (m[1], m[3]); }
		if (val (MONO) > .5) for (int k = 0; k < 2; k++) m[k] = m[k + 2] = (m[k] + m[k + 2]) / 2;
		if (!_listo) { for (int k = 0; k < 4; k++) _m[k] = m[k]; _listo = true; }
		for (int q = 0; q < n; q++) {
			for (int k = 0; k < 4; k++) _m[k] += _paso * (m[k] - _m[k]);
			const double x = in[0][q], y = in[1][q];
			out[0][q] = (float) (_m[0] * x + _m[1] * y);
			out[1][q] = (float) (_m[2] * x + _m[3] * y);
		}
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 0, 0, 388, 147);
		perilla (*this, l, GANANCIA, { 59, 91.5f, 25, "Gain", "-96", "24", 14.5f, 1, .8, nullptr, nullptr, .76f, 4.4f });
		l.texto ("0", 94, 94.5f, 8.6f, GRIS, Centro);
		l.texto ("Phase Invert", 152.5f, 38, 11, GRIS, Centro);
		fase (l, FASE_I, 133.5f, "L");
		fase (l, FASE_D, 173.5f, "R");
		perilla (*this, l, BALANCE, { 249.5f, 91.5f, 25, "Balance", "", "", 14.5f, 1, .5, nullptr, nullptr, .76f, 4.4f });
		l.texto ("Swap L/R", 329.5f, 38, 11, GRIS, Centro);
		si_no (*this, l, CAMBIO, 328.5f, 55);
		l.texto ("Mono", 329, 87, 11, GRIS, Centro);
		si_no (*this, l, MONO, 329.5f, 104);
	}

private:
	double _paso = 1, _m[4] = {};
	bool _listo = false;

	void fase (Lienzo& l, int i, float x, const char* lado)
	{
		const Color c = boton_dibujo (*this, l, i, x, 55.5f, 37, 21);
		l.arco (x - 6.5f, 55.5f, 4.6f, 0, 2 * PI_F, 1, c);
		l.linea (x - 6.5f, 48.5f, x - 6.5f, 62.5f, 1, c);
		l.texto (lado, x + 9, 59.7f, 11.9f, c, Centro);
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Gain> (); }
