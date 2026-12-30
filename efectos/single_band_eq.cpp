// Single Band EQ: una sola banda con cinco formas.
#include "nucleo/piezas.hpp"
using namespace ol;

namespace {

enum { MODO, FREC, PEND, GAN, Q, QE };

class SingleBand final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Single Band EQ", "Fx|EQ", { 0x4f4c4551, 0x53696e67, 0x6c654261, 0x6e640001 }, 388, 252, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "EQ Mode", "", 0, 4, 0, Escala::Pasos, 0, { "Low Cut", "Low Shelf", "Parametric", "High Shelf", "High Cut" } },
			{ "Frequency", "Hz", 20, 20000, 1000, Escala::Log, 0 },
			{ "Slope", "dB/Oct", 0, 5, 3, Escala::Pasos, 0, { "6", "12", "18", "24", "36", "48" } },
			{ "Gain", "dB", -24, 24, 0, Escala::Lineal, 1 },
			{ "Q Factor", "", .1, 100, .71, Escala::Log, 2 },
			{ "Q Factor (Shelf)", "", .1, 2, .71, Escala::Log, 2 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; _f = 0; limpiar (); }
	void limpiar () override { _c.limpiar (); _b.limpiar (); }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		for (int p = 0; p < n; p += 32) {
			int m = std::min (32, n - p);
			ajustar (m);
			for (int c = 0; c < 2; c++) for (int i = p; i < p + m; i++) out[c][i] = (float) (corte () ? _c.tic (in[c][i], c) : _b.tic (in[c][i], c));
		}
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 0, 0, 388, 252);
		l.texto ("EQ Mode", 194, 45, 11.9f, GRIS, Centro);
		segmentos (*this, l, MODO, 29, 56, 339, 21, 11.9f, { { "Low Cut", 0 }, { "Low Shelf", 1 }, { "Parametric", 2 }, { "High Shelf", 3 }, { "High Cut", 4 } });
		const float y = 177;
		perilla (*this, l, FREC, { 81, y, 26.5f, "Frequency", "20", "20k" });
		if (val (MODO) == 0 || val (MODO) == 4) perilla (*this, l, PEND, { 193, y, 26.5f, "Slope", "6", "48" });
		else perilla (*this, l, GAN, { 193, y, 26.5f, "Gain", "-24", "24", 14.5f, 1, .5 });
		perilla (*this, l, cual_q (), { 305.5f, y, 26.5f, "Q Factor", "0.10", cual_q () == QE ? "2.00" : "100" });
	}

private:
	double _sr = 48000, _f = 0, _g = 0, _q = 1;
	int _modo = -1, _orden = 0;
	Corte _c;
	Biquad _b;

	int cual_q () const { int m = (int) val (MODO); return m == 1 || m == 3 ? QE : Q; }
	bool corte () const { return _modo == 0 || _modo == 4; }
	/** Sigue a los controles en unos milisegundos, sin saltos. */
	void ajustar (int m)
	{
		static const int ORDEN[] = { 1, 2, 3, 4, 6, 8 };
		int modo = (int) val (MODO), orden = ORDEN[(int) val (PEND)];
		double k = 1 - std::exp (-m / (.01 * _sr));
		if (!_f) { _f = val (FREC); _g = val (GAN); _q = val (cual_q ()); }
		_f *= std::pow (val (FREC) / _f, k);
		_q *= std::pow (val (cual_q ()) / _q, k);
		_g += (val (GAN) - _g) * k;
		if (modo != _modo || orden != _orden) limpiar ();
		_modo = modo; _orden = orden;
		if (corte ()) return _c.pon (modo == 0, _f, orden, _q, _sr);
		if (modo == 1) _b.estante_bajo (_f, q_estante (_q, _g), _g, _sr);
		if (modo == 2) _b.campana (_f, q_campana (_q, _g, _f, _sr), _g, _sr);
		if (modo == 3) _b.estante_alto (_f, q_estante (_q, _g), _g, _sr);
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<SingleBand> (); }
