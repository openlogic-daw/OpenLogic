// Sample Delay: retrasa cada canal un número exacto de muestras.
#include "nucleo/ecos_vista.hpp"
using namespace ol;

namespace {

enum { IZQ, DER, UNIR, UNIDAD, IZQ_MS, DER_MS };

class Muestras final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Sample Delay", "Fx|Delay", { 0x4f4c444c, 0x53616d70, 0x6c654465, 0x6c790001 }, 388, 149, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Delay Left", "", 0, 10000, 0, Escala::Lineal, 0 },
			{ "Delay Right", "", 0, 10000, 0, Escala::Lineal, 0 },
			{ "Link L & R", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Unit", "", 0, 1, 0, Escala::Pasos, 0, { "Samples", "ms" } },
			{ "Delay Left (ms)", "ms", 0, MS, 0, Escala::Lineal, 1 },
			{ "Delay Right (ms)", "ms", 0, MS, 0, Escala::Lineal, 1 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; for (auto& l : _l) l.preparar ((size_t) std::max (10000., sr * MS / 1000)); }
	void limpiar () override { for (auto& l : _l) l.limpiar (); }
	double cola () const override { return 10000 / _sr + MS / 1000; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		for (int c = 0; c < 2; c++) {
			const size_t d = (size_t) (val (UNIDAD) > .5 ? val (IZQ_MS + c) * _sr / 1000 + .5 : std::round (val (IZQ + c)));
			for (int i = 0; i < n; i++) { _l[c].mete (in[c][i]); out[c][i] = _l[c].lee (d); }
		}
	}
	/** Unidos, el que se mueve arrastra al otro. */
	std::vector<std::pair<int, double>> seguir (int i) override
	{
		static const int OTRO[] = { DER, IZQ, -1, -1, DER_MS, IZQ_MS };
		if (i == UNIR && val (UNIR) > .5) return { { DER, val (IZQ) }, { DER_MS, val (IZQ_MS) } };
		if (val (UNIR) > .5 && OTRO[i] >= 0) return { { OTRO[i], val (i) } };
		return {};
	}
	void pintar (Lienzo& l) override
	{
		const bool ms = val (UNIDAD) > .5;
		fondo_azul (l, 0, 0, 388, 149);
		perilla (*this, l, ms ? IZQ_MS : IZQ, { 59, 90.5f, 25.5f, "Delay Left", "0", ms ? MS_T : "10k" });
		perilla (*this, l, ms ? DER_MS : DER, { 203.5f, 90.5f, 25.5f, "Delay Right", "0", ms ? MS_T : "10k" });
		l.texto ("Link L & R", 131.5f, 37.5f, 11.6f, GRIS, Centro);
		enlace (*this, l, UNIR, 131, 54.5f);
		l.texto ("Unit", 313.5f, 37.5f, 11.6f, GRIS, Centro);
		segmentos (*this, l, UNIDAD, 255, 44, 116, 21, 11.6f, { { "Samples", 0 }, { "ms", 1 } });
	}

private:
	static constexpr double MS = 250;
	static constexpr const char* MS_T = "250";
	double _sr = 48000;
	Linea _l[2];
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Muestras> (); }
