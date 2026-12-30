// Spreader: abre la imagen con dos retardos que suben y bajan suavemente, uno al revés del otro.
#include "nucleo/modulacion.hpp"
#include "nucleo/piezas.hpp"
using namespace ol;

namespace {

enum { INTENSIDAD, RITMO, RETARDO, MEZCLA };

/** El recorrido del mando sigue la raíz del periodo. */
const std::vector<double>& ritmos ()
{
	static const std::vector<double> v = [] { std::vector<double> r; for (int i = 0; i <= 180; i++) r.push_back (std::pow (2 - .01 * i, -2)); return r; } ();
	return v;
}

class Spreader final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Spreader", "Fx|Modulation", { 0x4f4c5370, 0x53707265, 0x61646572, 0x20200001 }, 388, 149, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Intensity", "%", 0, 100, 20, Escala::Lineal, 0 },
			{ "Rate", "Hz", .25, 25, 1, Escala::Lineal, 3, {}, 1, ritmos () },
			{ "Channel Delay", "Samples", 0, 250, 0, Escala::Lineal, 0 },
			{ "Mix", "%", 0, 100, 100, Escala::Lineal, 0 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; for (auto& l : _l) l.preparar (2600 * sr / 48000); limpiar (); }
	void limpiar () override { for (auto& l : _l) l.limpiar (); _v.limpiar (); _listo = false; }
	double cola () const override { return .06; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		// La amplitud baja al subir el ritmo: así desafina siempre lo mismo
		const double u = _sr / 48000, meta[3] = { 2.765 * val (INTENSIDAD) / val (RITMO), val (RETARDO), val (MEZCLA) / 100 };
		if (!_listo) { for (int k = 0; k < 3; k++) _m[k] = meta[k]; _listo = true; }
		const double paso = 1 - std::exp (-1 / (.03 * _sr));
		_v.libre (val (RITMO) / 2, _sr);
		for (int i = 0; i < n; i++) {
			for (int k = 0; k < 3; k++) _m[k] += paso * (meta[k] - _m[k]);
			const double x = 1 - 2 * triangulo_01 (_v.tic ()), c = x * (1.5 - .5 * x * x); // casi un seno
			for (int k = 0; k < 2; k++) {
				_l[k].mete (in[k][i]);
				const double w = _l[k].pareja ((1 + _m[1] + _m[0] * (k ? 1 + c : 1 - c)) * u);
				out[k][i] = (float) ((1 - _m[2]) * in[k][i] + _m[2] * w);
			}
		}
	}
	void pintar (Lienzo& l) override
	{
		auto mando = [&] (int i, float x, const char* t, const char* a = "", const char* b = "") { perilla (*this, l, i, { x, 91.5f, 25, t, a, b, 14.5f, 1, 0, nullptr, nullptr, .74f, 4.6f }); };
		fondo_azul (l, 0, 0, 388, 149);
		mando (RITMO, 59.5f, "Rate", "0.25", "25");
		mando (INTENSIDAD, 150.5f, "Intensity");
		mando (RETARDO, 240.5f, "Channel Delay", "0", "250");
		mando (MEZCLA, 330.5f, "Mix");
	}

private:
	double _sr = 48000, _m[3] = { 0, 0, 0 };
	LineaSuave _l[2];
	Vaiven _v;
	bool _listo = false;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Spreader> (); }
