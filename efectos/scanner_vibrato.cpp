// Scanner Vibrato: la línea de retardo por etapas del órgano y el escáner que la recorre de ida y vuelta.
#include "nucleo/retardo.hpp"
#include "nucleo/madera_vista.hpp"
using namespace ol;
using namespace ol::vintage;

namespace {

enum { TIPO, HONDO, FASE, RITMO_I, RITMO_D };

/** Paso bajo de cuarto orden de Bessel: lo que pierde la señal al final de la línea. */
struct Bessel {
	double b[2], a1[2], a2[2], z[2][2] = {};
	void preparar (double hz, double sr)
	{
		const double T = std::tan (PI * hz / sr), F[2] = { 1.4302, 1.6034 }, Q[2] = { .52193, .80554 };
		for (int k = 0; k < 2; k++) {
			const double t = T * F[k], d = 1 + t / Q[k] + t * t;
			b[k] = t * t / d; a1[k] = 2 * (t * t - 1) / d; a2[k] = (1 - t / Q[k] + t * t) / d;
		}
	}
	double tic (double x)
	{
		for (int k = 0; k < 2; k++) {
			const double y = b[k] * x + z[k][0];
			z[k][0] = 2 * b[k] * x - a1[k] * y + z[k][1];
			z[k][1] = b[k] * x - a2[k] * y;
			x = y;
		}
		return x;
	}
};

class ScannerVibrato final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Scanner Vibrato", "Fx|Modulation", { 0x4f4c5356, 0x5363616e, 0x56696272, 0x61746f01 }, 748, 260, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Vibrato Type", "", 0, 6, 6, Escala::Pasos, 0, { "C0", "V1", "C1", "V2", "C2", "V3", "C3" } },
			{ "Chorus Depth", "", -1, 1, 0, Escala::Lineal, 2 },
			{ "Stereo Phase", "°", -10, 360, -10, Escala::Lineal, 0 },
			{ "Rate Left", "Hz", 1, 8, 6.85, Escala::Lineal, 2 },
			{ "Rate Right", "Hz", 1, 8, 6.85, Escala::Lineal, 2 },
		};
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr;
		for (auto& l : _l) l.preparar ((size_t) (.0011 * sr) + 8);
		// Realce de agudos de 6 dB sobre 4,2 kHz, con 3,23 dB de base
		const double t = std::tan (PI * 4200 / sr), d = 1 + t;
		_b0 = (2.8932 + 1.45 * t) / d; _b1 = (1.45 * t - 2.8932) / d; _a1 = (t - 1) / d;
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& l : _l) l.limpiar ();
		for (auto& f : _f) { f = Bessel (); f.preparar (2800, _sr); }
		for (int c = 0; c < 2; c++) { _x[c] = _y[c] = 0; _t[c] = 0; _s[c] = 1; }
		_listo = false;
	}
	double cola () const override { return .05; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const int tipo = (int) val (TIPO), v = tipo ? (tipo - 1) / 2 : 0;
		const bool coro = tipo && tipo % 2 == 0, libre = val (FASE) < 0;
		// Largo de la línea, pérdida al final y lo redondeado que da la vuelta, por cada juego de tomas
		static const double D[3] = { 23.717, 39.6, 47.981 }, M[3] = { .2925, .5, .5 };
		static const int P[3] = { 9, 5, 0 };
		const double k = 1 + val (HONDO), base = v ? .35 : .55, moja = !tipo ? 0 : coro ? base * k : 1;
		const double meta[4] = { D[v] * _sr / 48000, M[v], moja, 1 - moja };
		if (!_listo) { for (int i = 0; i < 4; i++) _m[i] = meta[i]; _listo = true; }
		const double paso = 1 - std::exp (-1 / (.01 * _sr)), giro = val (FASE) / 360;
		const float dx[2] = { (float) (4 * val (RITMO_I) / _sr), (float) (4 * val (RITMO_D) / _sr) };
		for (int i = 0; i < n; i++) {
			for (int j = 0; j < 4; j++) _m[j] += paso * (meta[j] - _m[j]);
			for (int c = 0; c < 2; c++) {
				_t[c] += _s[c] * dx[c];
				if (_t[c] >= 1) { _t[c] = 2 - _t[c]; _s[c] = -1; } else if (_t[c] <= -1) { _t[c] = -2 - _t[c]; _s[c] = 1; }
			}
			for (int c = 0; c < 2; c++) {
				double x = in[c][i];
				if (std::fabs (x) < 1e-20) x = 0;
				const double s = _b0 * x + _b1 * _x[c] - _a1 * _y[c];
				_x[c] = x; _y[c] = std::fabs (s) < 1e-20 ? 0 : s;
				_l[c].mete ((float) s);
				double t = _t[c];
				if (c && !libre) { // el derecho sigue al izquierdo con su desfase
					double g = (_s[0] > 0 ? .25 * (_t[0] + 1) : .5 + .25 * (1 - _t[0])) + giro;
					g -= std::floor (g);
					t = g < .5 ? 4 * g - 1 : 3 - 4 * g;
				}
				const double r = P[v] ? (t - std::pow (std::fabs (t), P[v]) * (t < 0 ? -1 : 1) / P[v] + 1 - 1. / P[v]) / 2 : (t + 1) / 2;
				const double d = _m[0] * r, m = _m[1] * r;
				const size_t e = (size_t) d;
				const double f = d - e, q = (1 - f) * _l[c].lee (e) + f * _l[c].lee (e + 1);
				out[c][i] = (float) (_m[3] * s + _m[2] * (q + m * (_f[c].tic (q) - q)));
			}
		}
	}
	void pintar (Lienzo& l) override
	{
		fondo (l);
		const Color oro = Color::hex (0x8c7748), gris = Color::hex (0x6e6e6e);
		auto cartel = [&] (const char* t, float x, float x0, float x1, float a) {
			l.texto (t, x, 70.9f, 14.4f, oro, Centro, .5f, .25f);
			l.rect (x0, 65.8f, x - a - x0, 1.2f, oro.alfa (.75f)); l.rect (x + a, 65.8f, x1 - x - a, 1.2f, oro.alfa (.75f));
		};
		cartel ("VIBRATO/CHORUS", 247, 59, 425, 72);
		cartel ("RATE", 576, 463, 689, 23);
		const int tipo = (int) val (TIPO);
		const bool coro = tipo && tipo % 2 == 0, libre = val (FASE) < 0;
		auto mando = [&] (int i, float x, const char* t, float k, float tope = 150) {
			const Param& p = params ()[i];
			const float n = (float) ((val (i) - p.min) / (p.max - p.min));
			if (p.pasos.empty ()) for (int j = -5; j <= 5; j++) { const Giro g (x, 146, (j * 30 - 90) * RAD); l.rellenar (g.barra (43, 50, .75f, .75f), Color::hex (0x787878, .75f * k)); }
			boton_negro (l, x, 146, (-tope + 2 * tope * n - 90) * RAD, k);
			l.texto (t, x, i == TIPO ? 213 : 214.8f, 10.8f, oro.alfa (k), Centro, .3f);
			if (k == 1) zonas.push_back ({ Zona::Perilla, i, x - 40, 106, 80, 80 });
		};
		mando (TIPO, 115.5f, "TYPE", 1, 143);
		static const float LX[7] = { 78.5f, 65.5f, 75.5f, 115, 155, 165, 150 }, LY[7] = { 189.3f, 154.4f, 118.3f, 102, 118.3f, 154.4f, 189.3f };
		for (int i = 0; i < 7; i++) {
			l.texto (params ()[TIPO].pasos[i], LX[i], LY[i], 10.8f, gris, Centro, .2f);
			zonas.push_back ({ Zona::Opcion, TIPO, LX[i] - 10, LY[i] - 11, 20, 14, (double) i });
		}
		mando (HONDO, 248, "DEPTH", coro ? 1 : .45f);
		mando (FASE, 375, "STEREO PHASE", 1);
		l.texto ("FREE", 335, 198.5f, 9.8f, gris, Centro, .1f); l.texto ("0", 326, 177.3f, 9.8f, gris, Centro, .1f); l.texto ("360", 414.5f, 198.5f, 9.8f, gris, Centro, .1f);
		mando (RITMO_I, 512, "LEFT", 1);
		mando (RITMO_D, 639, "RIGHT", libre ? 1 : .45f);
	}

private:
	static void fondo (Lienzo& l)
	{
		static thread_local std::vector<uint32_t> hecho;
		static thread_local float escala = 0;
		if (escala == l.s && hecho.size () == l.px.size ()) { l.px = hecho; return; }
		marco_madera (l, 748, 260, 38, 238.2f);
		hecho = l.px;
		escala = l.s;
	}

	double _sr = 48000, _b0 = 1, _b1 = 0, _a1 = 0, _x[2] = {}, _y[2] = {}, _m[4] = {};
	float _t[2] = {}, _s[2] = { 1, 1 };
	Linea _l[2];
	Bessel _f[2];
	bool _listo = false;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<ScannerVibrato> (); }
