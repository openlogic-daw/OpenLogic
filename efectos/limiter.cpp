// Limiter: techo con anticipación. Precision mira los picos entre muestras; Legacy tiene rodilla suave.
#include "nucleo/piezas.hpp"
#include <deque>
using namespace ol;

namespace {

enum { GANANCIA, SOLTAR, SALIDA, ANTES, MODO, PICOS, SUAVE };

/** Respuesta medida del filtro que Logic deja en el camino al buscar picos reales. */
const double FIR[16] = { -.000688, .001933, -.005721, .013573, -.028266, .055117, -.109872, .291681, .897693, -.166246, .076953, -.039627, .019828, -.008997, .003447, -.000977 };

class Limiter final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Limiter", "Fx|Dynamics|Limiter", { 0x4f4c4551, 0x4c696d69, 0x74657200, 0x00000001 }, 729, 252, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Gain", "dB", -20, 20, 0, Escala::Lineal, 1 },
			{ "Release", "ms", 2, 2000, 250, Escala::Log, 1 },
			{ "Output Level", "dB", -10, 1, 0, Escala::Lineal, 1 },
			{ "Lookahead", "ms", 0, 10, 5, Escala::Lineal, 1 },
			{ "Mode", "", 0, 1, 1, Escala::Pasos, 0, { "Legacy", "Precision" } },
			{ "True Peak Detection", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } },
			{ "Softknee", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } },
		};
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr;
		_n = (int) (sr * .01) + 32;
		_cola.assign (2 * _n, 0);
		_db.assign (_n, 0);
		limpiar ();
	}
	void limpiar () override
	{
		std::fill (_cola.begin (), _cola.end (), 0.);
		std::fill (_db.begin (), _db.end (), 0.);
		_min.clear ();
		memset (_h, 0, sizeof _h);
		_suma = 0; _g = 1; _w = 0; _t = 0; _la = -1;
		ent[0].limpiar (); ent[1].limpiar (); sal[0].limpiar (); sal[1].limpiar (); red.limpiar ();
	}
	int latencia () const override { return ventana () + (picos () ? 8 : 0); }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const bool tp = picos (), legado = val (MODO) < .5;
		const double G = db (val (GANANCIA)), techo = legado ? 1 : .99500, S = db (val (SALIDA));
		const double vuelve = 1 - std::exp (-std::log (10.) / (val (SOLTAR) * .001 * _sr));
		const int L = ventana ();
		if (L != _la) { _la = L; _min.clear (); std::fill (_db.begin (), _db.end (), 0.); _suma = 0; }
		float pe[2] = {}, ps[2] = {}, pr = 0;
		for (int i = 0; i < n; i++, _t++) {
			double p = 0, x[2];
			for (int c = 0; c < 2; c++) {
				x[c] = in[c][i] * G;
				pe[c] = std::max (pe[c], (float) std::fabs (x[c]));
				if (tp) {
					double* h = _h[c];
					memmove (h + 1, h, 15 * sizeof (double));
					h[0] = x[c];
					double a = 0, b = 0;
					for (int k = 0; k < 16; k++) { a += FIR[k] * h[k]; b += FIR[k] * h[15 - k]; }
					p = std::max (p, std::max (std::fabs (h[8]), std::max (std::fabs (a), std::fabs (b))));
					x[c] = a;
				} else p = std::max (p, std::fabs (x[c]));
			}
			const double r = legado && val (SUAVE) > .5 ? suave (p) : p > techo ? techo / p : 1;
			_g = std::min (r, _g + (1 - _g) * vuelve);
			// mínimo en la ventana y media en dB: la ganancia baja en línea recta y llega justo a tiempo
			while (!_min.empty () && _min.back ().second >= _g) _min.pop_back ();
			_min.push_back ({ _t, _g });
			while (_min.front ().first <= _t - std::max (1, L)) _min.pop_front ();
			double g = _min.front ().second;
			if (L > 0) {
				const double d = 20 * std::log10 (g);
				double& v = _db[_t % L];
				_suma += d - v;
				v = d;
				g = std::pow (10., _suma / L / 20);
			}
			pr = std::max (pr, (float) (1 - g));
			for (int c = 0; c < 2; c++) {
				_cola[2 * _w + c] = x[c];
				double y = _cola[2 * ((_w + _n - L) % _n) + c] * g;
				y = std::clamp (y, -1., 1.) * S;
				ps[c] = std::max (ps[c], (float) std::fabs (y));
				out[c][i] = (float) y;
			}
			_w = (_w + 1) % _n;
		}
		for (int c = 0; c < 2; c++) { ent[c].mete (pe[c], n, _sr); sal[c].mete (ps[c], n, _sr); }
		red.mete (pr, n, _sr);
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 298, 0, 431, 252);
		static const std::vector<std::pair<const char*, float>> E = { { "20", 20 }, { "12", 12 }, { "9", 9 }, { "6", 6 }, { "3", 3 }, { "0", 0 }, { "-3", -3 }, { "-6", -6 }, { "-9", -9 }, { "-12", -12 }, { "-15", -15 }, { "-20", -20 }, { "-30", -30 }, { "-60", -60 } };
		medidores (l, 298, 252, {
			{ "INPUT", 80, 40, 60, E, 5, { ent[0].db (), ent[1].db () }, true, false },
			{ "REDUCTION", 158, 137, 40, escala_reduccion (), 0, { -20 * std::log10 (std::max (1 - red.v.load (), 1e-3f)), 0 }, false, true },
			{ "OUTPUT", 241, 204, 66, escala_salida (), 0, { sal[0].db (), sal[1].db () }, true, false } });
		perilla (*this, l, GANANCIA, { 361.5f, 110, 31, "Gain", "-20", "20", 14.5f, 1, .5 });
		perilla (*this, l, SOLTAR, { 467, 105, 25.5f, "Release", "2", "2000" });
		perilla (*this, l, SALIDA, { 570, 105, 25.5f, "Output Level", "-10", "1", 14.5f, 1, 10 / 11. });
		l.texto ("0", 599, 126, 8.7f, GRIS, Centro);
		perilla (*this, l, ANTES, { 671, 105, 25.5f, "Lookahead", "0", "10" });
		l.texto ("Mode", 361, 185, 11.9f, GRIS, Centro);
		menu (*this, l, MODO, 361, 203);
		if (val (MODO) > .5) { l.texto ("True Peak Detection", 469, 185, 11.9f, GRIS, Centro); si_no (*this, l, PICOS, 467, 201); }
		else { l.texto ("Softknee", 469, 185, 11.9f, GRIS, Centro); si_no (*this, l, SUAVE, 467, 201); }
	}

private:
	double _sr = 48000, _g = 1, _suma = 0, _h[2][16] = {};
	std::vector<double> _cola, _db;
	std::deque<std::pair<long long, double>> _min;
	int _n = 1, _w = 0, _la = -1;
	long long _t = 0;
	Medidor ent[2], sal[2], red;

	bool picos () const { return val (MODO) > .5 && val (PICOS) > .5; }
	int ventana () const { return std::max (1, (int) std::lround (val (ANTES) * .001 * _sr)); }
	/** Rodilla de Legacy: medida con un tono, de −4 dB en adelante. */
	static double suave (double p)
	{
		static const double T[][2] = { { -4.2, 0 }, { -4, -.01 }, { -2, -.38 }, { 0, -1.28 }, { 2, -2.49 }, { 4, -4.03 }, { 6, -6 }, { 8, -8 } };
		const double d = 20 * std::log10 (std::max (p, 1e-9));
		if (d <= T[0][0]) return 1;
		if (d >= 6) return 1 / p;
		int i = 0;
		while (d > T[i + 1][0]) i++;
		const double t = (d - T[i][0]) / (T[i + 1][0] - T[i][0]);
		return db (T[i][1] + (T[i + 1][1] - T[i][1]) * t);
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Limiter> (); }
