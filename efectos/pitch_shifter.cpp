// Pitch Shifter: cambia el tono leyendo la línea de retardo más deprisa o más despacio y saltando
// atrás o adelante, con fundido, allí donde la onda se parece a sí misma.
#include "nucleo/ecos_vista.hpp"
using namespace ol;

namespace {

enum { SEMITONOS, CENTS, MEZCLA, COMPENSA, ENLACE, TIEMPOS, RETARDO, FUNDIDO };

class Transpositor final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Pitch Shifter", "Fx|Pitch Shift", { 0x4f4c5069, 0x74636853, 0x68696674, 0x65720001 }, 580, 250, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Semi Tones", "", -12, 12, 0, Escala::Pasos, 0 },
			{ "Cents", "", -50, 50, 0, Escala::Lineal, 0 },
			{ "Mix", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Latency Comp", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Stereo Link", "", 0, 1, 0, Escala::Pasos, 0, { "Normal", "Invert" } },
			{ "Timing", "", 0, 3, 0, Escala::Pasos, 0, { "Drums", "Speech", "Vocals", "Manual" } },
			{ "Delay", "ms", 2, 60, 10, Escala::Log, 1 },
			{ "Crossfade", "%", 0, 100, 1, Escala::Lineal, 0 },
		};
		return p;
	}
	double cola () const override { return .3; }
	bool animado () const override { return false; }
	void preparar (double sr) override
	{
		_sr = sr;
		size_t n = 1;
		while (n < .3 * sr) n <<= 1;
		for (auto& c : _x) c.assign (n, 0.f);
		_g.assign (n, 0.f);
		_m = n - 1;
		_k = std::exp (-2 * PI * 1060 / sr);
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& c : _x) std::fill (c.begin (), c.end (), 0.f);
		std::fill (_g.begin (), _g.end (), 0.f);
		_g1 = _g2 = 0;
		_n = 0;
		for (auto& v : _v) v = {};
		_mez = val (MEZCLA) / 100;
	}
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const int modo = (int) val (TIEMPOS);
		const double ms[] = { 10, 20, 30, val (RETARDO) }, cf[] = { .5, .5, 2 / 3., val (FUNDIDO) / 100 };
		_largo = ms[modo] * .001 * _sr;
		_base = 10 * _sr / 48000;
		const double r0 = std::exp2 ((val (SEMITONOS) + val (CENTS) / 100) / 12), mezcla = val (MEZCLA) / 100, k = 1 - std::exp (-1 / (.01 * _sr));
		const bool comp = val (COMPENSA) > .5;
		for (int c = 0; c < 2; c++) {
			Voz& v = _v[c];
			v.r = c && val (ENLACE) > .5 ? 1 / r0 : r0;
			v.fundido = std::max (2., cf[modo] * _largo / std::max (v.r, 1.));
			v.alto = 2 * _largo + cf[modo] * _largo + _base;
			if (!v.lista) { v.d = v.r > 1 ? v.alto : _base; v.lista = true; }
		}
		for (int i = 0; i < n; i++) {
			_n++;
			const size_t p = _n & _m;
			for (int c = 0; c < 2; c++) _x[c][p] = in[c][i];
			_g1 += (1 - _k) * (.5 * (in[0][i] + in[1][i]) - _g1);
			_g2 += (1 - _k) * (_g1 - _g2);
			_g[p] = (float) _g2;
			_mez += k * (mezcla - _mez);
			for (int c = 0; c < 2; c++) {
				Voz& v = _v[c];
				double y = lee (c, v.d);
				if (v.q < 1) {
					y += v.q * (lee (c, v.nuevo) - y);
					v.q += 1 / v.fundido;
					if (v.q >= 1) v.d = v.nuevo;
					else v.nuevo += 1 - v.r;
				}
				v.d += 1 - v.r;
				if (v.q >= 1) decide (v);
				const double seco = comp ? lee (c, v.r > 1 ? v.alto - _largo / 2 : v.r < 1 ? _base + _largo / 2 : _base) : in[c][i];
				out[c][i] = (float) (seco + _mez * (y - seco));
			}
		}
	}
	void pintar (Lienzo& l) override
	{
		const bool mano = val (TIEMPOS) > 2.5;
		const float k = mano ? 1 : .55f;
		fondo_azul (l, 0, 0, 580, 250);
		raya (l, 338, 15, 1, 222);
		perilla (*this, l, SEMITONOS, { 65.5f, 96, 25, "Semi Tones", "-12", "12", 14.5f, 1, .5 });
		perilla (*this, l, CENTS, { 170.5f, 96, 25, "Cents", "-50", "50", 14.5f, 1, .5 });
		perilla (*this, l, MEZCLA, { 274.5f, 96, 25, "Mix" });
		l.texto ("Latency Comp", 67, 191.5f, 11.4f, GRIS, Centro);
		si_no (*this, l, COMPENSA, 67.5f, 208.5f);
		l.texto ("Stereo Link", 223.5f, 191.5f, 11.4f, GRIS, Centro);
		segmentos (*this, l, ENLACE, 156, 198, 135, 21, 11.4f, { { "Normal", 0 }, { "Invert", 1 } });
		l.texto ("Timing", 458, 44, 11.4f, GRIS, Centro);
		menu (*this, l, TIEMPOS, 458, 61);
		deslizador (*this, l, RETARDO, "Delay", 382.5f, 140, 152, k);
		deslizador (*this, l, FUNDIDO, "Crossfade", 382.5f, 208, 152, k);
	}

private:
	/** Una lectura de la línea: retardo actual, retardo al que pasa y cuánto lleva del fundido. */
	struct Voz { double r = 1, d = 10, nuevo = 10, q = 1, fundido = 1, alto = 0, salto = 0; bool lista = false; } _v[2];
	std::vector<float> _x[2], _g; // entrada y su parte grave, donde se busca el parecido
	size_t _m = 0, _n = 0;
	double _sr = 48000, _k = 0, _g1 = 0, _g2 = 0, _largo = 480, _base = 10, _mez = .5;

	double lee (int c, double d) const
	{
		const double s = std::max (d, 0.);
		const size_t i = (size_t) s;
		const double f = s - (double) i, a = _x[c][(_n - i) & _m], b = _x[c][(_n - i - 1) & _m];
		return a + f * (b - a);
	}
	void salta (Voz& v, double a) { v.nuevo = a; v.q = 0; v.salto = 0; }
	void decide (Voz& v)
	{
		if (v.r == 1) { if (std::fabs (v.d - _base) > .01) salta (v, _base); return; }
		const double meta = v.r > 1 ? v.alto : _base, lleva = v.r > 1 ? meta - v.d : v.d - meta;
		if (lleva < -1 || lleva > 1.2 * _largo) { salta (v, meta); return; }
		if (lleva < .5 * _largo) return;
		if (v.salto <= 0) v.salto = busca (v, lleva, _largo);
		if (lleva < v.salto) return;
		const double j = busca (v, std::max (v.salto - .06 * _largo, .4 * _largo), lleva);
		salta (v, v.r > 1 ? v.d + j : v.d - j);
	}
	/** La distancia entre a y b a la que la onda más se repite; a igualdad, la mayor. */
	double busca (const Voz& v, double a, double b) const
	{
		const int paso = std::max (1, (int) (_sr / 40000)), w = (int) (.004 * _sr);
		const size_t p = _n - (size_t) (v.r > 1 ? v.d : _base);
		double mejor = 1e30;
		int cual = (int) b;
		for (int j = (int) b; j >= (int) a && j > 0; j--) {
			double e = 0, s = 1e-9;
			for (int i = 0; i < w; i += paso) {
				const double x = _g[(p - i) & _m], y = _g[(p - i - j) & _m];
				e += (x - y) * (x - y);
				s += x * x + y * y;
			}
			e = e / s + 1 * (1 - j / _largo);
			if (e < mejor - 1e-6) { mejor = e; cual = j; }
		}
		return cual;
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Transpositor> (); }
