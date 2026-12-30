// Adaptive Limiter: cada semiciclo que pasa de 0 dB fija la curva que lo devuelve justo al techo.
#include "nucleo/piezas.hpp"
using namespace ol;

namespace {

enum { GANANCIA, TECHO, ANTES, DC, PICOS };

const double FIR[16] = { -.000688, .001933, -.005721, .013573, -.028266, .055117, -.109872, .291681, .897693, -.166246, .076953, -.039627, .019828, -.008997, .003447, -.000977 };

class AdaptiveLimiter final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Adaptive Limiter", "Fx|Dynamics|Limiter", { 0x4f4c4551, 0x41646170, 0x4c696d00, 0x00000001 }, 654, 252, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Gain", "dB", 0, 12, 3, Escala::Lineal, 1 },
			{ "Out Ceiling", "dB", -2, 0, 0, Escala::Lineal, 1 },
			{ "Lookahead", "ms", 20, 200, 50, Escala::Lineal, 0 },
			{ "Remove DC Offset", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } },
			{ "True Peak Detection", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
		};
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr;
		_n = (int) (sr * .2) + 4;
		for (auto& c : _c) c.cola.assign (_n, 0);
		{ const double k = std::tan (PI * 20 / sr) * std::sqrt (std::sqrt (2.) - 1); _hp.pon (1, -2, 1, (1 + k) * (1 + k), 2 * (k * k - 1), (1 - k) * (1 - k)); }
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& c : _c) { std::fill (c.cola.begin (), c.cola.end (), 0.); c.pico = 0; c.D = 1; c.signo = 0; c.mide = 0; memset (c.h, 0, sizeof c.h); }
		_hp.limpiar (); _w = 0; _largo = 0; _peor = 0;
		for (int c = 0; c < 2; c++) { ent[c].limpiar (); sal[c].limpiar (); }
		red.limpiar ();
	}
	int latencia () const override { return (int) std::lround (val (ANTES) * .001 * _sr) + (val (PICOS) > .5 ? 8 : 0); }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const double G = db (val (GANANCIA)), S = db (val (TECHO));
		const bool dc = val (DC) > .5, tp = val (PICOS) > .5;
		const int L = std::min (_n - 2, (int) std::lround (val (ANTES) * .001 * _sr));
		float pe[2] = {}, ps[2] = {}, pr = 0;
		for (int i = 0; i < n; i++) {
			for (int c = 0; c < 2; c++) {
				Canal& k = _c[c];
				double x = in[c][i] * G;
				if (dc) x = _hp.tic (x, c);
				pe[c] = std::max (pe[c], (float) std::fabs (x));
				k.cola[_w] = x;
				const double y = k.cola[(_w + _n - L) % _n];
				const int s = y > 0 ? 1 : y < 0 ? -1 : 0;
				if (s && s != k.signo) {
					// empieza un semiciclo: se busca su pico en lo que cabe en la anticipación
					k.signo = s;
					double p = 0;
					for (int j = 0; j < L; j++) {
						const double z = k.cola[(_w + _n - L + j) % _n];
						if (z * s < 0) break;
						p = std::max (p, std::fabs (z));
					}
					if (p > 1) k.D = p;
				} else if (std::fabs (x) > k.D && x * k.signo > 0 && mismo (k, L)) k.D = std::fabs (x);
				const double a = std::fabs (y), g = 1 / (1 + a * (1 - 1 / k.D));
				pr = std::max (pr, (float) (a > 1e-4 ? 1 - g : 0));
				double z = std::clamp (y * g, -1., 1.);
				if (tp) {
					memmove (k.h + 1, k.h, 15 * sizeof (double));
					k.h[0] = z;
					z = 0; // Logic baja .025 dB aquí
					for (int j = 0; j < 16; j++) z += .997093 * FIR[j] * k.h[j];
				}
				z *= S;
				ps[c] = std::max (ps[c], (float) std::fabs (z));
				out[c][i] = (float) z;
			}
			_w = (_w + 1) % _n;
		}
		for (int c = 0; c < 2; c++) { ent[c].mete (pe[c], n, _sr); sal[c].mete (ps[c], n, _sr); }
		red.mete (pr, n, _sr);
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 298, 0, 356, 252);
		static const std::vector<std::pair<const char*, float>> E = { { "12", 12 }, { "9", 9 }, { "6", 6 }, { "3", 3 }, { "1.5", 1.5f }, { "0", 0 }, { "-1.5", -1.5f }, { "-3", -3 }, { "-6", -6 }, { "-9", -9 }, { "-12", -12 }, { "-20", -20 }, { "-30", -30 }, { "-60", -60 } };
		medidores (l, 298, 252, {
			{ "INPUT", 80, 40, 60, E, 5, { ent[0].db (), ent[1].db () }, true, false },
			{ "REDUCTION", 158, 137, 40, escala_reduccion (), 0, { -20 * std::log10 (std::max (1 - red.v.load (), 1e-3f)), 0 }, false, true },
			{ "OUTPUT", 241, 204, 66, escala_salida (), 0, { sal[0].db (), sal[1].db () }, true, false } });
		perilla (*this, l, GANANCIA, { 362, 105, 25.5f, "Gain", "0", "12" });
		perilla (*this, l, TECHO, { 476, 105, 25.5f, "Out Ceiling", "-2", "0" });
		perilla (*this, l, ANTES, { 588.5f, 105, 25.5f, "Lookahead", "20", "200" });
		l.texto ("Remove", 362, 177, 11.9f, GRIS, Centro);
		l.texto ("DC Offset", 362, 191, 11.9f, GRIS, Centro);
		si_no (*this, l, DC, 362, 208);
		l.texto ("True Peak", 475, 177, 11.9f, GRIS, Centro);
		l.texto ("Detection", 475, 191, 11.9f, GRIS, Centro);
		si_no (*this, l, PICOS, 474, 208);
		// anticipación que de verdad hizo falta: el semiciclo fuerte más largo
		const double falta = std::clamp (std::ceil (_peor.load () * 1000 / _sr), 20., 200.);
		l.texto ("Optimal", 586, 177, 11.9f, GRIS, Centro);
		l.texto ("Lookahead", 586, 191, 11.9f, GRIS, Centro);
		l.texto (std::to_string ((int) falta) + " ms", 581, 213, 14.5f, GRIS, Der);
		l.redondo (587, 197.5f, 43, 21, 3, Color::hex (0x46546b, .75f));
		l.texto ("Apply", 608.5f, 212.2f, 11.5f, Color::hex (0xaeb9c4), Centro);
		zonas.push_back ({ Zona::Opcion, ANTES, 587, 197.5f, 43, 21, falta });
	}

private:
	struct Canal { std::vector<double> cola; double pico = 0, D = 1, h[16] = {}; int signo = 0, mide = 0; };
	double _sr = 48000;
	int _n = 1, _w = 0, _largo = 0;
	std::atomic<int> _peor { 0 };
	Canal _c[2];
	Biquad _hp;
	Medidor ent[2], sal[2], red;

	/** ¿Sigue lo que entra en el mismo semiciclo que lo que sale? Solo pasa si es más largo que la anticipación. */
	bool mismo (const Canal& k, int L)
	{
		for (int j = 0; j <= L; j++) if (k.cola[(_w + _n - j) % _n] * k.signo < 0) return false;
		if (L > _peor.load ()) _peor.store (L + 1);
		return true;
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<AdaptiveLimiter> (); }
