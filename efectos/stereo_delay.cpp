// Stereo Delay: un eco por canal, con cruces, fases y filtros propios.
#include "nucleo/ecos_vista.hpp"
using namespace ol;

namespace {

enum { MEZCLA_I, MEZCLA_D, MS_I, MS_D, REAL_I, REAL_D, CRUCE_I, CRUCE_D, SINCRO, UNIR, RUTA, NOTA_I, DESV_I, NOTA_D, DESV_D, ENT_I, ENT_D, FASE_RI, FASE_RD, FASE_CI, FASE_CD, ALTO_I, BAJO_I, ALTO_D, BAJO_D };

/** Los dos cortes, de un polo cada uno; van dentro de la vuelta. */
struct Cortes {
	double a = 0, b = 0;
	double tic (double x, double ga, double gb)
	{
		a += ga * (x - a);
		const double y = a - b;
		b += gb * y;
		return y;
	}
};

class Doble final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Stereo Delay", "Fx|Delay", { 0x4f4c444c, 0x53746572, 0x656f4465, 0x6c790001 }, 772, 502, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> notas (nombres_nota ().begin (), nombres_nota ().begin () + 14);
		static const std::vector<double> ms = { 5, 62, 120, 175, 238, 330, 440, 620, 900, 1330, 2000 };
		static const std::vector<const char*> si = { "Off", "On" }, ent = { "Off", "Left", "Right", "L + R", "L - R" };
		static const std::vector<Param> p = {
			{ "Left Mix", "%", 0, 100, 30, Escala::Lineal, 0 },
			{ "Right Mix", "%", 0, 100, 30, Escala::Lineal, 0 },
			{ "Left Delay Time", "ms", 5, 2000, 500, Escala::Lineal, 0, {}, 1, ms },
			{ "Right Delay Time", "ms", 5, 2000, 500, Escala::Lineal, 0, {}, 1, ms },
			{ "Left Feedback", "%", 0, 100, 40, Escala::Lineal, 0 },
			{ "Right Feedback", "%", 0, 100, 40, Escala::Lineal, 0 },
			{ "Crossfeed Left to Right", "%", 0, 100, 10, Escala::Lineal, 0 },
			{ "Crossfeed Right to Left", "%", 0, 100, 10, Escala::Lineal, 0 },
			{ "Tempo Sync", "", 0, 1, 1, Escala::Pasos, 0, si },
			{ "Stereo Link", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Routing", "", 0, 10, 0, Escala::Pasos, 0, { "Customized", "Straight", "Crossfeed", "90/10", "10/90", "Ping Pong L", "Ping Pong R", "Pan L to R", "Pan R to L", "Rotate L", "Rotate R" } },
			{ "Left Note", "", 0, 13, 8, Escala::Pasos, 0, notas },
			{ "Left Deviation", "%", -34, 50, 0, Escala::Lineal, 2 },
			{ "Right Note", "", 0, 13, 8, Escala::Pasos, 0, notas },
			{ "Right Deviation", "%", -34, 50, 0, Escala::Lineal, 2 },
			{ "Left Input", "", 0, 4, 1, Escala::Pasos, 0, ent },
			{ "Right Input", "", 0, 4, 2, Escala::Pasos, 0, ent },
			{ "Left Feedback Phase", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Right Feedback Phase", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Left to Right Phase", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Right to Left Phase", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Left High Cut", "Hz", 20, 20000, 5000, Escala::Log, 0 },
			{ "Left Low Cut", "Hz", 20, 20000, 490, Escala::Log, 0 },
			{ "Right High Cut", "Hz", 20, 20000, 5000, Escala::Log, 0 },
			{ "Right Low Cut", "Hz", 20, 20000, 490, Escala::Log, 0 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; for (auto& l : _l) l.preparar ((size_t) (sr * 12)); limpiar (); }
	void limpiar () override { for (int c = 0; c < 2; c++) { _l[c].limpiar (); _f[c] = {}; _d[c] = _va[c] = 0; _x[c] = 1; } _nuevo = true; }
	double cola () const override { return 20; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		double re[2], cr[2], mz[2], ga[2], gb[2];
		int en[2];
		auto g = [&] (double f) { const double t = std::tan (PI * std::min (f, _sr * .49) / _sr); return t / (1 + t); };
		for (int c = 0; c < 2; c++) {
			const size_t d = std::clamp<size_t> ((size_t) (ms (c) * _sr / 1000 + .5), 1, (size_t) _l[c].maximo ());
			if (!_d[c]) _d[c] = _va[c] = d;
			if (d != _d[c] && _x[c] >= 1) { _va[c] = _d[c]; _d[c] = d; _x[c] = 0; } // de un tiempo a otro, con fundido
			re[c] = std::min (val (REAL_I + c) / 99, 1.) * (val (FASE_RI + c) > .5 ? -1 : 1);
			cr[c] = val (CRUCE_I + c) / 100 * (val (FASE_CI + c) > .5 ? -1 : 1);
			mz[c] = val (MEZCLA_I + c) / 100;
			ga[c] = g (val (ALTO_I + 2 * c));
			gb[c] = g (val (BAJO_I + 2 * c));
			en[c] = (int) val (ENT_I + c);
		}
		const double k = 1 - std::exp (-1 / (.008 * _sr)), dx = 1 / (.02 * _sr);
		if (_nuevo) { for (int c = 0; c < 2; c++) { _re[c] = re[c]; _cr[c] = cr[c]; _mz[c] = mz[c]; } _nuevo = false; }
		for (int i = 0; i < n; i++) {
			double y[2];
			for (int c = 0; c < 2; c++) {
				_re[c] += (re[c] - _re[c]) * k; _cr[c] += (cr[c] - _cr[c]) * k; _mz[c] += (mz[c] - _mz[c]) * k;
				double v = _l[c].lee (_d[c] - 1);
				if (_x[c] < 1) { v = v * _x[c] + _l[c].lee (_va[c] - 1) * (1 - _x[c]); _x[c] += dx; }
				y[c] = _f[c].tic (v, ga[c], gb[c]);
			}
			const double a = in[0][i], b = in[1][i], e[5] = { 0, a, b, a + b, a - b };
			_l[0].mete ((float) (e[en[0]] + _re[0] * y[0] + _cr[1] * y[1]));
			_l[1].mete ((float) (e[en[1]] + _re[1] * y[1] + _cr[0] * y[0]));
			out[0][i] = (float) (a + (y[0] - a) * _mz[0]);
			out[1][i] = (float) (b + (y[1] - b) * _mz[1]);
		}
	}
	std::vector<std::pair<int, double>> seguir (int i) override
	{
		if (i == RUTA) return ruta ((int) val (RUTA));
		std::vector<std::pair<int, double>> r;
		// tocar a mano lo que coloca Routing lo deja en Customized
		if ((i >= REAL_I && i <= CRUCE_D) || i == ENT_I || i == ENT_D || (i >= FASE_RI && i <= FASE_CD)) r.push_back ({ RUTA, 0 });
		static const int PAR[][2] = { { MEZCLA_I, MEZCLA_D }, { MS_I, MS_D }, { REAL_I, REAL_D }, { CRUCE_I, CRUCE_D }, { NOTA_I, NOTA_D }, { DESV_I, DESV_D }, { FASE_RI, FASE_RD }, { FASE_CI, FASE_CD }, { ALTO_I, ALTO_D }, { BAJO_I, BAJO_D } };
		if (val (UNIR) > .5) for (auto& p : PAR) for (int k = 0; k < 2; k++) if (p[k] == i) r.push_back ({ p[1 - k], val (i) });
		return r;
	}
	void pintar (Lienzo& l) override
	{
		const bool sinc = val (SINCRO) > .5;
		fondo_azul (l, 0, 0, 772, 502);
		raya (l, 288, 9, 1, 486);
		raya (l, 574, 9, 1, 486);
		raya (l, 575, 242, 190, 1);
		for (int c = 0; c < 2; c++) {
			const float x = 287 * c;
			titular (l, c ? "RIGHT DELAY" : "LEFT DELAY", x + 146 - c, 27);
			l.texto ("Input", x + 48, 69, 11.4f, GRIS, Centro);
			menu (*this, l, ENT_I + c, x + 48.5f, 86);
			l.texto ("Delay Time", x + 144.5f, 69, 11.4f, GRIS, Centro);
			char t[16];
			snprintf (t, sizeof t, "%.0f", ms (c));
			cifra (l, t, "ms", x + 144.5f, 85, 14.5f, sinc ? Color::hex (0x5b6b7f) : VERDE);
			const int nota = NOTA_I + 2 * c, desv = DESV_I + 2 * c;
			if (sinc) corona (l, x + 144, 143, 33, { { 2, 0 }, { 5, 1 }, { 8, 2 }, { 11, 3 } });
			perilla_tiempo (*this, l, x + 144, 143, 33, sinc ? nota : MS_I + c, PI_F * 2 / 3, sinc ? angulo_nota ((int) val (nota), val (desv), 137, 20) : PI_F * (2 / 3.f + 5 / 3.f * (float) params ()[MS_I + c].a_normal (val (MS_I + c))));
			boton_a (*this, l, ": 2", x + 121.5f, 194, 27, 20, sinc ? nota : MS_I + c, sinc ? salto ((int) val (nota), -3) : val (MS_I + c) / 2);
			boton_a (*this, l, "x 2", x + 169, 194, 27, 20, sinc ? nota : MS_I + c, sinc ? salto ((int) val (nota), 3) : val (MS_I + c) * 2);
			l.texto ("Note", x + 237, 69, 11.4f, GRIS.alfa (sinc ? 1 : .55f), Centro);
			menu (*this, l, nota, x + 237, 86, 14.5f, Centro, sinc ? 1 : .35f);
			valor (*this, l, desv, "Deviation", x + 238, 136, sinc ? 1 : .4f);
			cortes (*this, l, BAJO_I + 2 * c, ALTO_I + 2 * c, x + 67, 262, 155, x + 65, x + 225);
			perilla (*this, l, REAL_I + c, { x + 88, 379, 25.5f, "Feedback" });
			perilla (*this, l, CRUCE_I + c, { x + 204, 379, 25.5f, c ? "Right to Left" : "Left to Right" });
			l.texto ("Crossfeed", x + 204, 313, 11.6f, GRIS, Centro);
			l.texto ("Phase", x + 88, 439, 11.4f, GRIS, Centro);
			boton_fase (*this, l, FASE_RI + c, x + 88, 455);
			l.texto ("Phase", x + 204, 439, 11.4f, GRIS, Centro);
			boton_fase (*this, l, FASE_CI + c, x + 204, 455);
		}
		titular (l, "GLOBAL", 672.5f, 27);
		l.texto ("Routing", 673, 69, 11.4f, GRIS, Centro);
		menu (*this, l, RUTA, 673, 86);
		l.texto ("Tempo Sync", 673, 119, 11.4f, GRIS, Centro);
		boton_nota (*this, l, SINCRO, 672.5f, 136);
		l.texto ("Stereo Link", 673, 169, 11.4f, GRIS, Centro);
		enlace (*this, l, UNIR, 672.5f, 185);
		titular (l, "OUTPUT MIX", 672, 269);
		barra (*this, l, MEZCLA_I, "Left", 636, 339, 468);
		barra (*this, l, MEZCLA_D, "Right", 711, 339, 468);
	}

private:
	double _sr = 48000, _x[2] = { 1, 1 }, _re[2] = {}, _cr[2] = {}, _mz[2] = {};
	size_t _d[2] = {}, _va[2] = {};
	bool _nuevo = true;
	Linea _l[2];
	Cortes _f[2];

	static int salto (int nota, int d) { return nota + d < 0 || nota + d > 13 ? nota : nota + d; }
	double ms (int c) const
	{
		if (val (SINCRO) < .5) return val (MS_I + c);
		return std::min (negras ((int) val (NOTA_I + 2 * c)) * 60000 / tempo * (1 + val (DESV_I + 2 * c) / 100), 10000.);
	}
	/** Reparte la realimentación que ya había según el camino elegido. */
	std::vector<std::pair<int, double>> ruta (int r) const
	{
		if (!r) return {};
		const double t = std::round ((val (REAL_I) + val (REAL_D) + val (CRUCE_I) + val (CRUCE_D)) / 2);
		struct R { int ei, ed; double ri, rd, ci, cd; int fri, frd, fci, fcd; };
		static const R T[] = {
			{ 1, 2, 1, 1, 0, 0, 0, 0, 0, 0 }, { 2, 1, 0, 0, 1, 1, 0, 0, 0, 0 }, { 1, 2, .9, .9, .1, .1, 0, 0, 0, 0 }, { 1, 2, .1, .1, .9, .9, 0, 0, 0, 0 },
			{ 3, 0, 0, 0, 1, 1, 0, 0, 0, 0 }, { 0, 3, 0, 0, 1, 1, 0, 0, 0, 0 }, { 3, 0, .75, .75, .5, 0, 0, 0, 0, 0 }, { 0, 3, .75, .75, 0, .5, 0, 0, 0, 0 },
			{ 0, 3, 0, 2 / 3., 2 / 3., 2 / 3., 0, 1, 1, 0 }, { 3, 0, 2 / 3., 0, 2 / 3., 2 / 3., 1, 0, 0, 1 },
		};
		const R& q = T[r - 1];
		auto p = [&] (double k) { return std::min (100., std::round (k * t)); };
		return { { ENT_I, q.ei }, { ENT_D, q.ed }, { REAL_I, p (q.ri) }, { REAL_D, p (q.rd) }, { CRUCE_I, p (q.ci) }, { CRUCE_D, p (q.cd) }, { FASE_RI, q.fri }, { FASE_RD, q.frd }, { FASE_CI, q.fci }, { FASE_CD, q.fcd } };
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Doble> (); }
