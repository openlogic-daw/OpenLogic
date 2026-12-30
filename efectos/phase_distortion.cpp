// Phase Distortion: retardo que se mueve con la propia señal pasada por un paso bajo resonante.
#include "nucleo/sucio.hpp"
using namespace ol;

namespace {

enum { MEZCLA, INTENSIDAD, RETARDO, CORTE, RESONANCIA, MONITOR, INVERSO };

class Fase final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Phase Distortion", "Fx|Distortion", { 0x4f4c4453, 0x50686173, 0x44697374, 0x00000001 }, 772, 252, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Mix", "%", 0, 100, 40, Escala::Lineal, 0 },
			{ "Intensity", "%", 0, 100, 60, Escala::Lineal, 0 },
			{ "Delay", "%", 0, 100, 30.3, Escala::Lineal, 1, {}, 2 },
			{ "Cutoff", "Hz", 20, 20000, 4200, Escala::Log, 0 },
			{ "Resonance", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Monitor", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Phase Reverse", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
		};
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr;
		size_t n = 1;
		while (n < 16384 * sr / 48000) n *= 2;
		for (auto& v : _x) v.assign (n, 0);
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& v : _x) std::fill (v.begin (), v.end (), 0.f);
		_lp[0] = _lp[1] = _bp[0] = _bp[1] = 0; _i = 0; _g[0] = -1;
	}
	int latencia () const override { return (int) base (); }
	double cola () const override { return 2 * base () / _sr; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const double f = 2 * std::sin (PI * std::min (val (CORTE), _sr * .3) / _sr), q = 1.4 - .0139 * val (RESONANCIA), g = std::sqrt (q);
		const double k = 1 - std::exp (-1 / (.008 * _sr)), meta[3] = { base (), base () * val (INTENSIDAD) / 100, val (MEZCLA) / 100 };
		const bool mon = val (MONITOR) > .5;
		const double der = val (INVERSO) > .5 ? -1 : 1;
		const unsigned M = (unsigned) _x[0].size () - 1;
		if (_g[0] < 0) memcpy (_g, meta, sizeof _g);
		for (int i = 0; i < n; i++, _i++) {
			for (int j = 0; j < 3; j++) _g[j] += (meta[j] - _g[j]) * k;
			for (int c = 0; c < 2; c++) {
				const double x = in[c][i];
				_x[c][_i & M] = (float) x;
				_bp[c] += f * (g * x - _lp[c] - q * _bp[c]);
				_lp[c] += f * _bp[c];
				if (!(std::fabs (_lp[c]) < 1e6)) _lp[c] = _bp[c] = 0;
				const double d = std::clamp (_g[0] + _g[1] * _lp[c] * (c ? der : 1), 0., M - 2.);
				const unsigned e = (unsigned) d;
				const double t = d - e, y = _x[c][(_i - e) & M] * (1 - t) + _x[c][(_i - e - 1) & M] * t;
				out[c][i] = (float) (mon ? _lp[c] : _g[2] * y + (1 - _g[2]) * _x[c][(_i - (unsigned) _g[0]) & M]);
			}
		}
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 0, 0, 216, 252); fondo_azul (l, 464, 0, 308, 252);
		l.linea (672, 10, 672, 242, 1, Color (0, 0, 0, .18f));
		l.texto ("Monitor", 111, 51, 11.9f, GRIS, Centro); si_no (*this, l, MONITOR, 111, 67.5f);
		perilla (*this, l, CORTE, { 59.5f, 179.5f, 25, "Cutoff", "20", "20 k" });
		perilla (*this, l, RESONANCIA, { 161, 179.5f, 25, "Resonance" });
		perilla (*this, l, INTENSIDAD, { 523.5f, 109.5f, 31, "Intensity" });
		l.texto ("Phase Reverse", 524.5f, 185, 11.9f, GRIS, Centro); si_no (*this, l, INVERSO, 524, 201.5f);
		barra (l, RETARDO, "Delay", 624); barra (l, MEZCLA, "Mix", 721.5f);

		pantalla (l, 216, 0, 248, 252);
		const float X0 = 231, X1 = 449, YM = 125;
		for (int i = 0; i < 4; i++) l.linea (270 + 45.5f * i, 15, 270 + 45.5f * i, 236, .8f, Color (.6f, .75f, 1, i ? .06f : .16f));
		for (int i = -3; i <= 3; i++) if (i) l.linea (X0, YM + 30 * i, X1, YM + 30 * i, .8f, Color (.6f, .75f, 1, .07f));
		l.linea (X0, YM, X1, YM, 1, Color::hex (0x9aa4a8, .5f));
		std::vector<Punto> v;
		const double q = 1.4 - .0139 * val (RESONANCIA), fc = val (CORTE), a = val (INTENSIDAD) / 100;
		for (float x = X0; x <= X1; x += 1) {
			const double r = 20 * std::pow (1000., (x - X0) / (X1 - X0)) / fc, p = 1 - r * r;
			const float y = 128.3f - 3.07f * (float) (10 * std::log10 (q / (p * p + q * q * r * r)));
			if (y < 236) v.push_back ({ x, std::max (y, 15.f) });
		}
		if (v.size () > 1) l.trazar (v, 1.2f, AZUL_CURVA);
		v.clear ();
		for (float x = X0; x <= X1; x += .5f) { const double f = 2 * PI * (x - 248.5) / 89.5; v.push_back ({ x, YM - 89.5f * (float) std::sin (f + a * std::sin (f)) }); }
		l.trazar (v, 1.2f, VERDE_CURVA);
		zonas.push_back ({ Zona::Plano, CORTE, X0, 15, X1 - X0, 221, 0, X1 - X0, RESONANCIA, 221 });
	}
	bool animado () const override { return false; }

private:
	double base () const { return 4096 * val (RETARDO) / 100 * _sr / 48000; }
	void barra (Lienzo& l, int i, const char* titulo, float x)
	{
		const Param& p = params ()[i];
		const float A = 78, B = 209, y = B - (B - A) * (float) p.a_normal (val (i));
		l.texto (titulo, x, 51, 11.9f, GRIS, Centro);
		cifra (l, p.texto (val (i), false), p.unidad, x, 68, 14.5f, VERDE);
		l.rect (x - 1.2f, A, 2.4f, B - A, Color (0, 0, 0, .85f));
		l.rect (x - 1.8f, y, 3.6f, B - y, VERDE);
		l.redondo (x - 11, y - 3.5f, 22, 7, 1.5f, Pintura::lineal (0, y - 4, 0, y + 4, { { 0, Color::hex (0x5b687a) }, { 1, Color::hex (0x3c485a) } }));
		l.marco (x - 11, y - 3.5f, 22, 7, 1.5f, .8f, Color::hex (0x8b98a8));
		l.linea (x - 10, y, x + 10, y, .8f, Color::hex (0xb4bfca, .8f));
		zonas.push_back ({ Zona::Vertical, i, x - 14, A - 6, 28, B - A + 12, 0, B - A });
	}
	double _sr = 48000, _lp[2] = {}, _bp[2] = {}, _g[3] = { -1 };
	std::vector<float> _x[2];
	unsigned _i = 0;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Fase> (); }
