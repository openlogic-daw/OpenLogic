// Ringshifter: modulador en anillo y desplazador de frecuencia, con retardo, realimentación, envolvente y LFO.
#include "nucleo/modulacion.hpp"
#include <array>
#include "nucleo/vintage_vista.hpp"
using namespace ol;
using namespace ol::vintage;

namespace {

enum { MODO, FREC, CURVA, OSC_ENV, OSC_LFO, TIEMPO, SINCRO_T, NOTA_T, NIVEL, VUELTA, ANCHURA, MEZCLA, MEZ_ENV, MEZ_LFO, ENV, SENS, ATAQUE, CAIDA, LFO, SIMETRIA, SUAVE, RITMO, SINCRO_R, NOTA_R, GRAVES, AGUDOS };
enum { SIMPLE, DOBLE, OSCILADOR, LATERAL };

/** Trabaja al doble de frecuencia. El filtro de subida y bajada es la raíz del total medido, con corte en 18 kHz. */
constexpr int T = 26;
const float FIR[T + 1] = { .416480f, .306109f, .078376f, -.072101f, -.064431f, .014709f, .045455f, .009565f, -.026114f, -.017557f, .010318f, .016367f, -.000104f, -.011113f, -.004565f, .005452f, .005195f, -.001369f, -.003778f, -.000664f, .001956f, .001133f, -.000622f, -.000825f, -.000027f, .000365f, .000184f };

struct Doble {
	float a[64] = {}, b[64] = {};
	int i = 0, j = 0;
	void limpiar () { *this = Doble (); }
	void sube (float x, float* y)
	{
		i = (i - 1) & 63; a[i] = x;
		// Entre muestras van ceros: cada salida usa la mitad de los coeficientes
		float p = 0, q = 0;
		for (int k = 0; k <= T; k++) p += FIR[std::abs (2 * k - T)] * a[(i + k) & 63];
		for (int k = 0; k < T; k++) q += FIR[std::abs (2 * k + 1 - T)] * a[(i + k) & 63];
		y[0] = 2 * p; y[1] = 2 * q;
	}
	float baja (const float* x)
	{
		// La muestra que sale es la que cae en la misma rejilla que la que entró
		j = (j - 1) & 63; b[j] = x[0];
		float y = 0;
		for (int k = 0; k <= 2 * T; k++) y += FIR[std::abs (k - T)] * b[(j + k) & 63];
		j = (j - 1) & 63; b[j] = x[1];
		return y;
	}
};

/** Las dos ramas en cuadratura: seis pasatodos de primer orden cada una. */
struct Cuadratura {
	double z[2][7] = {};
	double c[2][6] = {};
	void preparar (double sr2)
	{
		static const double F[2][6] = { { 55.509, 435.412, 4050.363, 7666.798, 18814.51, 74022.223 }, { 14.15, 153.47, 1306.918, 8248.878, 10141.374, 26397.095 } };
		for (int r = 0; r < 2; r++) for (int k = 0; k < 6; k++) { const double t = F[r][k] * PI / sr2; c[r][k] = (t - 1) / (t + 1); }
	}
	void limpiar () { memset (z, 0, sizeof z); }
	void tic (double x, double* y)
	{
		for (int r = 0; r < 2; r++) {
			double v = x;
			for (int k = 0; k < 6; k++) { const double s = c[r][k] * (v - z[r][k + 1]) + z[r][k]; z[r][k] = v; v = s; }
			z[r][6] = v;
			y[r] = r ? v : -v;
		}
	}
};

class Ringshifter final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Ringshifter", "Fx|Modulation", { 0x4f4c5253, 0x52696e67, 0x73686966, 0x74657201 }, 609, 376, true };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> no_si = { "Off", "On" };
		static const std::vector<Param> p = {
			{ "Mode", "", 0, 3, 0, Escala::Pasos, 0, { "Single", "Dual", "OSC", "Side Chain" } },
			{ "Frequency", "", -1, 1, -.7, Escala::Lineal, 3 },
			{ "Frequency Curve", "", 0, 1, 1, Escala::Pasos, 0, { "Lin", "Exp" } },
			{ "Osc Env Follow", "", -1, 1, 0, Escala::Lineal, 3 },
			{ "Osc LFO", "", -1, 1, 0, Escala::Lineal, 3 },
			{ "Delay Time", "ms", 0, 5000, 0, Escala::Lineal, 2, {}, 4 },
			{ "Delay Sync", "", 0, 1, 0, Escala::Pasos, 0, no_si },
			{ "Synced Delay Time", "", 0, Notas::N - 1, 21, Escala::Pasos, 0, Notas::nombres () },
			{ "Delay Level", "", 0, 1, 0, Escala::Lineal, 2 },
			{ "Feedback", "", 0, 1, 0, Escala::Lineal, 2 },
			{ "Stereo Width", "", 0, 1, .25, Escala::Lineal, 2 },
			{ "Dry/Wet", "", 0, 1, 1, Escala::Lineal, 2 },
			{ "Dry/Wet Env Follow", "", -1, 1, 0, Escala::Lineal, 2 },
			{ "Dry/Wet LFO", "", -1, 1, 0, Escala::Lineal, 2 },
			{ "Env Follower", "", 0, 1, 0, Escala::Pasos, 0, no_si },
			{ "Env Sens", "dB", -10, 20, 0, Escala::Lineal, 1 },
			{ "Env Attack", "ms", .1, 100, .1, Escala::Log, 2 },
			{ "Env Decay", "ms", .1, 1000, .1, Escala::Log, 2 },
			{ "LFO", "", 0, 1, 0, Escala::Pasos, 0, no_si },
			{ "LFO Symmetry", "", -1, 1, 0, Escala::Lineal, 2 },
			{ "LFO Smooth", "", 0, 1, 0, Escala::Lineal, 2 },
			{ "LFO Rate", "Hz", .01, 20, .01, Escala::Log, 2 },
			{ "LFO Sync", "", 0, 1, 0, Escala::Pasos, 0, no_si },
			{ "Synced LFO Rate", "", 0, Notas::N - 1, 21, Escala::Pasos, 0, Notas::nombres () },
			{ "Low Cut", "Hz", 20, 10000, 20, Escala::Log, 0 },
			{ "High Cut", "Hz", 20, 10000, 10000, Escala::Log, 0 },
		};
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr; _s2 = 2 * sr; _tarde = std::min ((int) std::lround (.00075 * _s2), 255); _q = std::min ((int) std::lround (69 * sr / 48000), 1000);
		size_t n = 1; while (n < 5 * _s2 + 8) n <<= 1;
		_m = n - 1;
		for (auto& c : _c) { c.linea.assign (n, 0.f); c.h.preparar (_s2); }
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& c : _c) { std::fill (c.linea.begin (), c.linea.end (), 0.f); c.h.limpiar (); c.d.limpiar (); c.antes = c.antes_l = Antes (); c.lado.limpiar (); c.vuelta = c.pasa = 0; c.z1 = c.z2 = 0; }
		_w = 0; _pico = 0; _cola.fill (0); _lfo = 0; _fase = 0; _env = 0; _onda = 1; _ret = _niv = -1; _gan = _anc = _mez = -1;
	}
	int latencia () const override { return T + _q; }
	double cola () const override { return val (VUELTA) > 0 || val (NIVEL) > 0 ? 8 : .1; }
	bool animado () const override { return val (ENV) > .5; }

	void procesar (const float* const* in, float* const* out, const float* const* lateral, int n) override
	{
		const int modo = (int) val (MODO);
		const bool exp = val (CURVA) > .5, env = val (ENV) > .5, lfo = val (LFO) > .5;
		const double f0 = hz (val (FREC), exp), fe = env ? hz (val (OSC_ENV), exp) : 0, fl = lfo ? hz (val (OSC_LFO), exp) : 0;
		const double me = env ? val (MEZ_ENV) : 0, ml = lfo ? val (MEZ_LFO) : 0, sens = db (val (SENS));
		const double ret = std::min (val (SINCRO_T) > .5 ? Notas::negras ((int) val (NOTA_T)) * 60 / tempo : val (TIEMPO) / 1000, 5.) * _s2;
		const double periodo = val (SINCRO_R) > .5 ? Notas::negras ((int) val (NOTA_R)) * 60 / tempo : 1 / val (RITMO), alto = (1 + val (SIMETRIA)) / 2;
		const double at = 1 - std::exp (-1000 * std::log (10.) / (val (ATAQUE) * _s2)), ca = 1 - std::exp (-1000 * std::log (10.) / (val (CAIDA) * _s2));
		const double baja = std::exp (-std::log (10.) / (.02 * _s2));
		// Suavizado del LFO: parte del periodo según el mando, medida
		static const double SU[5] = { 0, .0946, .1709, .2511, .3324 };
		const double s = val (SUAVE) * 4; const int is = std::min ((int) s, 3); const double su = SU[is] + (SU[is + 1] - SU[is]) * (s - is), sl = su > 0 ? 1 - std::exp (-1 / (su * su * periodo * _s2)) : 1;
		// Paso banda del lazo
		const double lo = std::min (val (GRAVES), val (AGUDOS)), al = std::max (val (GRAVES), val (AGUDOS)), fc = std::min (std::sqrt (lo * al), .45 * _s2), r = al / fc;
		const double Q = 1 / std::max ((r - 1 / r) * (1.0038 + 1.4425e-5 * al), .01), w = 2 * PI * fc / _s2, a = std::sin (w) / (2 * Q), b0 = a / (1 + a), a1 = -2 * std::cos (w) / (1 + a), a2 = (1 - a) / (1 + a);
		const double g = val (VUELTA), nv = val (NIVEL), an = val (ANCHURA), mz = val (MEZCLA);
		if (_ret < 0) { _ret = ret; _niv = nv; _gan = g; _anc = an; _mez = mz; }
		const double k = 1 - std::exp (-1 / (.01 * _s2)), kr = 1 - std::exp (-1 / (.04 * _s2));
		for (int i = 0; i < n; i++) {
			float x[2][2], y[2][2], l[2][2] = {};
			for (int c = 0; c < 2; c++) { _c[c].d.sube (_c[c].antes.tic (in[c][i], _q), x[c]); if (modo == LATERAL) _c[c].lado.sube (_c[c].antes_l.tic (lateral ? lateral[c][i] : in[c][i], _q), l[c]); }
			const double suma = std::fabs ((double) in[0][i] + in[1][i]);
			for (int j = 0; j < 2; j++) {
				_niv += k * (nv - _niv); _gan += k * (g - _gan); _anc += k * (an - _anc); _mez += k * (mz - _mez); _ret += kr * (ret - _ret);
				double e = 0, o = 0;
				if (env) {
					// Detector de picos que baja a la décima parte en 20 ms, y detrás ataque y caída
					_pico = std::max (std::min (sens * suma, 1.), _pico * baja);
					const double m = _pico;
					_env += (m > _env ? at : ca) * (m - _env);
					_cola[_w & 255] = (float) _env;
					e = _cola[(_w - _tarde) & 255];
				}
				if (lfo) { _onda += sl * ((_lfo < alto ? 1 : -1) - _onda); o = _onda; _lfo += 1 / (periodo * _s2); _lfo -= std::floor (_lfo); }
				const double f = std::clamp (f0 + fe * e + fl * o, -.45 * _sr, .45 * _sr), mez = std::clamp (_mez + me * e + ml * o, 0., 1.);
				// Retardo entero más un pasatodo para la fracción
				const double rr = std::max (_ret - 1, 0.);
				const int ir = (int) rr; const double en = (1 - rr + ir) / (1 + rr - ir);
				_fase += f / _s2; _fase -= std::floor (_fase);
				for (int c = 0; c < 2; c++) {
					Canal& C = _c[c];
					const double ph = 2 * PI * (_fase + (c ? _anc * (modo == OSCILADOR ? 1 : .5) + (modo == DOBLE ? .5 : 0) : 0));
					const double dl = C.pasa = en * (C.linea[(_w - ir) & _m] - C.pasa) + C.linea[(_w - ir - 1) & _m];
					double y0;
					if (modo == SIMPLE || modo == DOBLE) {
						double q[2];
						C.h.tic (x[c][j] + C.vuelta, q);
						y0 = q[0] * std::cos (ph) + (modo == DOBLE && c ? -1 : 1) * q[1] * std::sin (ph);
					} else {
						// Aquí la realimentación no lleva la muestra de retardo: se resuelve en el sitio
						const double m = modo == OSCILADOR ? std::sin (ph) : std::clamp ((double) l[c][j], -1., 1.);
						y0 = m * x[c][j];
						if (_gan > 1e-5) for (int z = 0; z < 4; z++) y0 = m * (x[c][j] + b0 * std::tanh (_gan * (y0 + _niv * (dl - y0))) + C.z1);
					}
					// Retardo mezclado con la señal; el lazo sale de aquí
					C.linea[_w & _m] = (float) y0;
					const double ef = y0 + _niv * (dl - y0);
					// El lazo satura con una tanh y luego pasa por el paso banda
					const double eg = std::tanh (_gan * ef);
					C.vuelta = b0 * eg + C.z1; C.z1 = C.z2 - a1 * C.vuelta; C.z2 = -b0 * eg - a2 * C.vuelta;
					y[c][j] = (float) (x[c][j] + mez * (ef - x[c][j]));
				}
				_w++;
			}
			for (int c = 0; c < 2; c++) out[c][i] = _c[c].d.baja (y[c]);
		}
		_ver.store ((float) _env, std::memory_order_relaxed);
	}

private:
	/** Hercios de un mando de frecuencia de -1 a 1. */
	static double hz (double x, bool exp) { return exp ? .1 * std::sinh (5 * std::log (10.) * x) : 5000 * x; }

	/** Retardo fijo: la envolvente va por delante del sonido, como en el original. */
	struct Antes { std::array<float, 1024> v {}; unsigned i = 0; float tic (float x, int q) { v[i & 1023] = x; return v[(i++ - q) & 1023]; } };
	struct Canal { Antes antes, antes_l; Doble d, lado; Cuadratura h; std::vector<float> linea; double vuelta = 0, pasa = 0, z1 = 0, z2 = 0; };
	Canal _c[2];
	double _sr = 48000, _s2 = 96000, _fase = 0, _lfo = 0, _env = 0, _pico = 0, _onda = 1, _ret = -1, _niv = -1, _gan = -1, _anc = -1, _mez = -1;
	int _q = 69, _tarde = 72;
	std::array<float, 256> _cola {};
	size_t _m = 0, _w = 0;
	std::atomic<float> _ver { 0 };

public:
	// ---- Ventana ----
	void pintar (Lienzo& l) override
	{
		zonas.clear ();
		auto g = [] (int v, float a = 1) { return Color (v / 255.f, v / 255.f, v / 255.f, a); };
		// Marco gris
		l.rect (0, 0, 609, 376, Pintura::funcion ([=] (float x, float y) { const float v = .60f - .13f * suave_ (y / 120) - .05f * std::exp (-x / 5) + .02f * grano (x * .3f, y); return Color (v, v, v); }));
		l.rect (0, 0, 1.2f, 376, g (60));
		l.linea (607.5f, 0, 607.5f, 376, 1, g (90));
		// Panel de arriba: banda oscura del pie, chapa y brillo
		l.sombra (12, 12, 585, 246, 7, 5, g (0, .5f));
		l.redondo (12, 9, 585, 250, 7, Pintura::lineal (0, 230, 0, 259, { { 0, g (58) }, { .55f, g (38) }, { 1, g (27) } }));
		l.redondo (12.6f, 10, 583.8f, 233, 6, Pintura::lineal (0, 10, 0, 28, { { 0, Color::hex (0xa39f9b) }, { .38f, Color::hex (0xb4b1ad) }, { .5f, g (250) }, { .72f, g (255) }, { 1, g (190) } }));
		l.marco (12.4f, 9.6f, 584.2f, 249, 7, .9f, g (40));
		l.marco (13.3f, 10.5f, 582.4f, 232, 6, .8f, g (235, .8f));
		// Solapa de los modos
		l.rect (14, 18, 156, 19, Pintura::lineal (0, 18, 0, 37, { { 0, g (244) }, { 1, g (255) } }));
		l.rect (14, 37, 160, 40, Pintura::lineal (0, 37, 0, 67, { { 0, g (78) }, { .5f, g (96) }, { 1, g (120) } }));
		// Chapa cepillada, con el escalón de la solapa
		Trazado ch; ch.mover (16, 76); ch.curva (16, 68, 24, 67.6f); ch.linea (163, 67.6f); ch.curva (169, 67, 169.4f, 61); ch.linea (169.4f, 29); ch.curva (169.6f, 23.4f, 176, 23); ch.linea (586, 23); ch.curva (591, 23, 591, 28); ch.linea (591, 236); ch.curva (591, 242, 584, 242.4f); ch.linea (23, 242.4f); ch.curva (16.4f, 242, 16, 235);
		l.rellenar (ch, Pintura::funcion ([=] (float x, float y) {
			const float d = std::fabs (x - 262) / (x < 262 ? 250 : 330);
			float v = .85f - .25f * suave_ (d * 1.15f) - .04f * std::exp (-(y - 23) / 6);
			v += .035f * (raya ((int) std::floor (y * 1.6f), (int) (x / 90)) - .5f) + .012f * grano (x * .08f, y * 2);
			return Color (v, v, v);
		}));
		{
			std::vector<Punto> b; for (auto& p : ch.partes) for (auto& q : p) b.push_back (q);
			std::vector<Punto> s, a;
			for (auto& q : b) { if (q.y < 80 && q.x < 588) s.push_back (q); if (q.y > 225) a.push_back (q); }
			l.trazar (s, 1.5f, g (60, .62f));
			for (auto& q : s) { q.x += .8f; q.y += 1.6f; }
			l.trazar (s, 2.2f, g (40, .16f));
			l.trazar (a, 1.3f, g (245, .95f));
		}
		l.linea (592.4f, 30, 592.4f, 236, 2, g (70, .5f)); l.linea (594.6f, 24, 594.6f, 240, 2, g (60, .45f));

		// Modos
		letra (l, "Freq Shift", 56.5f, 25, 10); letra (l, "Ring Mod", 125, 25, 10);
		modo (l, SIMPLE, 25.5f, "Single", nullptr); modo (l, DOBLE, 58, "Dual", nullptr); modo (l, OSCILADOR, 94.5f, "OSC", nullptr); modo (l, LATERAL, 127, "Side", "Chain");

		// Cajas
		{
			Trazado t; t.mover (195, 214.6f); t.linea (33, 214.6f); t.curva (27, 214.6f, 27, 208.6f); t.linea (27, 85); t.curva (27, 79, 33, 79); t.linea (165.8f, 79);
			l.rellenar (poligono ({ { 28, 80 }, { 165.2f, 80 }, { 161, 86 }, { 157.6f, 93 }, { 28, 93 } }), Pintura::lineal (28, 0, 178, 0, { { 0, g (118) }, { 1, g (130) } }));
			l.trazar (t.partes[0], 1.8f, g (12));
		}
		letra (l, "OSCILLATOR", 96, 87.4f, 10.6f, Color::hex (0x1c1c1c), .5f);
		cabecera (l, 345.4f, 33, 133.4f, 101.5f);
		letra (l, "DELAY", 412, 40.3f, 10.6f, Color::hex (0x1c1c1c), .5f);
		{
			l.rect (491, 32, 92, 14, g (122));
			Trazado t; t.mover (495.5f, 32.2f); t.linea (577, 32.2f); t.curva (583, 32.2f, 583, 38.2f); t.linea (583, 229.5f); t.curva (583, 235.5f, 577, 235.5f); t.linea (351.5f, 235.5f); t.curva (345.5f, 235.5f, 345.5f, 229.5f); t.linea (345.5f, 150); t.curva (345.5f, 144, 351.5f, 144); t.linea (483.5f, 144); t.curva (489.5f, 144, 489.5f, 138); t.linea (489.5f, 38.2f); t.curva (489.5f, 32.2f, 495.5f, 32.2f);
			l.trazar (t.partes[0], 1.8f, g (12));
		}
		letra (l, "OUTPUT", 536.5f, 40.3f, 10.6f, Color::hex (0x1c1c1c), .5f);

		// Mandos de la mitad derecha
		const bool st = val (SINCRO_T) > .5;
		letra (l, "Time", 381, 54.8f, 9.6f); letra (l, "sync", 412.3f, 55, 9); letra (l, "Level", 443.8f, 54.8f, 9.6f);
		luz_sinc (l, SINCRO_T, 412.4f, 65.5f, Color::hex (0x8a6a58), Color::hex (0xffb070));
		mando (l, st ? NOTA_T : TIEMPO, 381, 89.6f, false); caja (l, st ? NOTA_T : TIEMPO, 381, 120, 41, 12, texto_ms (TIEMPO, st ? NOTA_T : -1));
		mando (l, NIVEL, 443.8f, 89.6f, false); caja (l, NIVEL, 444, 120, 41, 12);
		letra (l, "Feedback", 381, 157, 9.6f); letra (l, "Stereo Width", 443.8f, 157, 9.6f);
		mando (l, VUELTA, 381, 193.4f, false); caja (l, VUELTA, 381, 223.8f, 41, 12);
		mando (l, ANCHURA, 443.8f, 193.4f, false); caja (l, ANCHURA, 444, 223.8f, 41, 12);
		letra (l, "Dry/Wet", 536, 54.8f, 9.6f); mando (l, MEZCLA, 536, 89.6f, false); caja (l, MEZCLA, 536, 120, 41, 12);
		letra (l, "Env Follow", 518.8f, 134.6f, 9.6f); letra (l, "LFO", 556.7f, 134.6f, 9.6f);
		corredera (l, MEZ_ENV, 518, 142, 212, 1); corredera (l, MEZ_LFO, 557, 142, 212, 1);
		caja (l, MEZ_ENV, 518, 223.4f, 36, 12); caja (l, MEZ_LFO, 557, 223.4f, 36, 12);
		letra (l, "Env Follow", 79.5f, 108.6f, 9.6f); letra (l, "LFO", 119.4f, 108.6f, 9.6f);
		corredera (l, OSC_ENV, 79, 118, 189, 1); corredera (l, OSC_LFO, 119, 118, 189, 1);
		caja (l, OSC_ENV, 79, 199, 36, 12); caja (l, OSC_LFO, 119, 199, 36, 12);

		rueda (l);
		abajo (l);
	}

private:
	static float suave_ (float x) { x = std::clamp (x, 0.f, 1.f); return x * x * (3 - 2 * x); }
	static float raya (int a, int b) { uint32_t h = (uint32_t) a * 374761393u + (uint32_t) b * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 1023) / 1023.f; }
	static void letra (Lienzo& l, const char* t, float x, float y, float tam, Color c = Color::hex (0x222222), float aire = .15f) { l.texto (t, x, y + tam * .36f, tam, c, Centro, .26f, aire); }

	void modo (Lienzo& l, int m, float x, const char* a, const char* b)
	{
		const bool on = (int) val (MODO) == m;
		if (m == SIMPLE || m == OSCILADOR) { l.redondo (x - 1.7f, 32.6f, 67.4f, 27.6f, 2, Color (1, 1, 1, .45f)); l.redondo (x - 1.2f, 32.8f, 66.6f, 26.6f, 1.8f, Color::hex (0x17140c)); }
		const Color c = on ? Color::hex (0xcf9a1c) : Color::hex (0x978a62);
		l.redondo (x + .4f, 34.5f, 31, 23.4f, 1.2f, Pintura::radial (x + 16, 45, 22, { { 0, on ? Color::hex (0xe0b02e) : Color::hex (0xa1946b) }, { .6f, c }, { 1, mezcla (c, Color (0, 0, 0), .42f) } }));
		l.marco (x + .9f, 35, 30, 22.4f, 1.2f, .8f, Color (1, 1, .8f, .2f));
		const Color t = on ? Color::hex (0x6a4a06) : Color::hex (0x5f563a);
		if (b) { letra (l, a, x + 16, 43.2f, 8.6f, t); letra (l, b, x + 16, 50.4f, 8.6f, t); } else letra (l, a, x + 16, 47, 8.8f, t);
		zonas.push_back ({ Zona::Opcion, MODO, x, 33, 32, 26, (double) m });
	}
	void cabecera (Lienzo& l, float x, float y, float w, float h) { l.rect (x + 1, y, w - 2, 13, Color::hex (0x808080)); l.marco (x, y - .5f, w, h, 6, 1.8f, Color::hex (0x0c0c0c)); }
	void luz_sinc (Lienzo& l, int i, float x, float y, Color no, Color si)
	{
		const bool on = val (i) > .5;
		if (on) l.circulo (x, y, 12, Pintura::radial (x, y, 12, { { 0, Color (si.r, si.g, si.b, .5f) }, { 1, Color (si.r, si.g, si.b, 0) } }));
		l.redondo (x - 4.6f, y - 4.6f, 9.2f, 9.2f, 1.2f, Color::hex (0x2b2320));
		l.rect (x - 3.2f, y - 3.2f, 6.4f, 6.4f, Pintura::lineal (0, y - 3, 0, y + 3, { { 0, mezcla (on ? si : no, Color (1, 1, 1), .18f) }, { 1, on ? si : no } }));
		zonas.push_back ({ Zona::Boton, i, x - 9, y - 9, 18, 18 });
	}
	std::string cifra (int i, int dec, const char* u) const { char b[32]; snprintf (b, sizeof b, "%.*f%s", dec, val (i), u); return b; }
	std::string texto_ms (int i, int nota) const
	{
		if (nota >= 0) return params ()[nota].texto (val (nota), false);
		const double v = val (i); return cifra (i, v < 10 ? 2 : v < 100 ? 1 : 0, "ms");
	}
	void caja (Lienzo& l, int i, float x, float y, float w, float h, std::string t = "")
	{
		l.rect (x - w / 2, y - h / 2, w, h, Color::hex (0x060606));
		if (t.empty ()) t = params ()[i].texto (val (i), false);
		l.texto (t, x, y + 3.2f, 9, Color::hex (0xb0b0b0), Centro, .05f);
		zonas.push_back ({ Zona::Vertical, i, x - w / 2, y - h / 2, w, h, 0, 160 });
	}
	/** Mando pequeño con casquillo de metal. */
	void mando (Lienzo& l, int i, float x, float y, bool claro)
	{
		const Color raya_ = claro ? Color::hex (0xa59a94) : Color::hex (0x1a1a1a);
		for (int k = 0; k <= 60; k++) {
			const float a = (150 + 240 * k / 60.f) * (float) PI / 180, c = std::cos (a), s = std::sin (a), r1 = k % 30 ? 26.4f : k == 30 ? 28.4f : 27.6f;
			l.linea (x + 22.6f * c, y + 22.6f * s, x + r1 * c, y + r1 * s, k % 30 ? 1.05f : 1.3f, raya_);
		}
		l.sombra (x - 19, y - 14, 38, 38, 19, 5, Color (0, 0, 0, .55f));
		l.circulo (x, y + 2, 20.6f, Pintura::lineal (0, y + 8, 0, y + 23, { { 0, Color::hex (0x222222) }, { 1, Color::hex (0x707070) } }));
		l.circulo (x, y, 20.3f, Pintura::lineal (0, y - 20, 0, y + 20, { { 0, Color::hex (0x9b9594) }, { .16f, Color::hex (0x807a79) }, { .3f, Color::hex (0x494747) }, { .5f, Color::hex (0x0e0e0e) }, { 1, Color::hex (0x050505) } }));
		l.arco (x, y, 14.6f, (float) PI * 1.12f, (float) PI * 1.88f, .8f, Color (1, .97f, .95f, .22f));
		const float a = (float) ((146 + 237.5 * params ()[i].a_normal (val (i))) * PI / 180), c = std::cos (a), s = std::sin (a);
		l.rellenar (poligono ({ { x + 19 * c, y + 19 * s }, { x + 13 * c - 3.4f * s, y + 13 * s + 3.4f * c }, { x + 13 * c + 3.4f * s, y + 13 * s - 3.4f * c } }), Color::hex (0xfafafa));
		l.circulo (x, y, 12.4f, Color::hex (0x111111));
		l.circulo (x, y, 11.6f, Pintura::funcion ([=] (float px, float py) {
			const float t = std::atan2 (py - y, px - x), k = std::fabs (std::cos (t)), v = .5f + .3f * suave_ ((1 - k) / .22f) + .12f * suave_ ((k - .97f) / .03f), m = suave_ ((k - .66f) / .14f);
			const float f = .97f * (1 - m) + v * m; return Color (f, f, f);
		}));
		zonas.push_back ({ Zona::Perilla, i, x - 21, y - 21, 42, 42 });
	}
	/** signo: 1 con + y −, 0 con punto lleno y hueco. */
	void corredera (Lienzo& l, int i, float x, float y0, float y1, int signo, bool claro = false)
	{
		const Color t = claro ? Color::hex (0x9c908a) : Color::hex (0x333333);
		for (int k = 0; k <= 16; k++) { const float y = y0 + 2.5f + (y1 - y0 - 5) * k / 16; l.linea (x - 13, y, x - 7, y, .8f, t); }
		l.redondo (x - 3.2f, y0 - 1, 6.4f, y1 - y0 + 2, 3, claro ? Color (0, 0, 0, .35f) : Color (1, 1, 1, .4f));
		l.redondo (x - 2.2f, y0, 4.4f, y1 - y0, 2, Color::hex (0x070707));
		if (signo) { l.linea (x + 6.6f, y0 + 3, x + 11, y0 + 3, .9f, t); l.linea (x + 8.8f, y0 + .8f, x + 8.8f, y0 + 5.2f, .9f, t); l.linea (x + 6.4f, y1 - 1.6f, x + 11, y1 - 1.6f, .9f, t); }
		else { l.circulo (x + 7.6f, y0 + 3.4f, 3, t); l.marco (x + 5.4f, y1 - 4.8f, 4.4f, 4.4f, 2.2f, .8f, t); }
		const float n = (float) params ()[i].a_normal (val (i)), y = y1 - 4 - n * (y1 - y0 - 8);
		l.sombra (x - 6, y - 2, 13, 7, 3, 4, Color (0, 0, 0, .55f));
		l.marco (x + 5, y - 2.4f, 5, 4.8f, 2.2f, .9f, claro ? Color::hex (0xa8a8a8) : Color::hex (0x4a4a4a));
		{ Trazado t; t.mover (x - 7.4f, y - .6f); t.curva (x - 6.4f, y - 5.8f, x, y - 5.8f); t.curva (x + 6.4f, y - 5.8f, x + 7.4f, y - .6f); t.linea (x + 7.4f, y + 1); t.curva (x + 6, y + 6, x, y + 6); t.curva (x - 6, y + 6, x - 7.4f, y + 1);
		l.rellenar (t, Pintura::lineal (0, y - 6, 0, y + 6, { { 0, Color::hex (0x505050) }, { .28f, Color::hex (0x707070) }, { .42f, Color::hex (0x9c9c9c) }, { .5f, Color::hex (0xaeaeae) }, { .54f, Color::hex (0x2c2c2c) }, { .62f, Color::hex (0x6c6c6c) }, { .75f, Color::hex (0x8a8a8a) }, { 1, Color::hex (0x4c4c4c) } })); }
		zonas.push_back ({ Zona::Vertical, i, x - 9, y0 - 3, 19, y1 - y0 + 6, 0, y1 - y0 - 8 });
	}
	/** Letra girada para la corona y los botones curvos. */
	static void curva (Lienzo& l, const Fuente& f, const char* t, float cx, float cy, float r, float medio, float tam, Color c, bool abajo = false)
	{
		float w = 0; for (const char* p = t; *p; p++) w += f.avance (f.glifo ((unsigned char) *p)) * tam;
		const float sg = abajo ? -1.f : 1.f; float a = medio - sg * w / 2 / r;
		Trazado tr;
		for (const char* p = t; *p; p++) {
			const int gl = f.glifo ((unsigned char) *p); const float av = f.avance (gl) * tam, m = a + sg * av / 2 / r, co = std::cos (m), si = std::sin (m);
			Trazado u; f.contorno (gl, 0, 0, tam, u);
			// Base tangente al círculo; de pie hacia fuera, o hacia dentro si va abajo
			const float tx = -si * sg, ty = co * sg, nx = -co * sg, ny = -si * sg;
			for (auto& q : u.partes) for (auto& k : q) { const float px = k.x - av / 2, py = k.y; k.x = cx + r * co + tx * px + nx * py; k.y = cy + r * si + ty * px + ny * py; }
			for (auto& q : u.partes) tr.partes.push_back (q);
			a += sg * av / r;
		}
		l.rellenar (tr, c);
	}
	void rueda (Lienzo& l)
	{
		const float x = 243.4f, y = 133.4f, G = (float) PI / 180;
		auto g = [] (int v, float a = 1) { return Color (v / 255.f, v / 255.f, v / 255.f, a); };
		const Pintura chapa = Pintura::lineal (x, y - 95, x, y + 95, { { 0, g (222, .5f) }, { .4f, g (190, .25f) }, { .7f, g (225, .35f) }, { 1, g (236, .75f) } });
		l.circulo (x, y, 94.6f, chapa); l.marco (x - 94.6f, y - 94.6f, 189.2f, 189.2f, 94.6f, .9f, g (135));
		l.arco (x, y, 95.6f, 20 * G, 160 * G, .9f, g (250, .8f));
		// Corona gris de la escala
		l.circulo (x, y, 82.5f, Pintura::lineal (0, y - 82, 0, y + 60, { { 0, g (112) }, { .35f, g (140) }, { .75f, g (205) }, { 1, g (222) } }));
		l.arco (x, y, 84.2f, 132 * G, 408 * G, 1.2f, g (245, .9f)); l.arco (x, y, 82.7f, 132 * G, 408 * G, 1.7f, g (14));
		curva (l, fuente_comun (), "Frequency", x, y, 85.6f, -90 * G, 10.2f, g (24));
		static const struct { float a; const char* t; } N[] = { { 139.5f, "5k" }, { 154, "1k" }, { 166.5f, ".3k" }, { 180, ".1k" }, { 191, "30" }, { 206, "10" }, { 219, "3" }, { 233, "1" }, { 247, ".3" }, { 259, ".1" }, { 270, "0" } };
		for (int k = 0; k < 11; k++) for (int s = 0; s < (k == 10 ? 1 : 2); s++) { const float a = N[k].a * G; letra (l, N[k].t, x + (s ? -1 : 1) * 71.4f * std::cos (a), y + 71 * std::sin (a), 8.8f, g (32), 0); }
		l.linea (x - 40.6f, y + 53, x - 36, y + 53, 1, g (50)); l.linea (x + 37, y + 53, x + 41.6f, y + 53, 1, g (50)); l.linea (x + 39.3f, y + 50.7f, x + 39.3f, y + 55.3f, 1, g (50));
		// Surco con la luz: ±136 grados
		const float n = (float) val (FREC), fin = 270 + 133.4f * n;
		l.arco (x, y, 62.4f, 136 * G, 404 * G, 5.2f, g (12)); l.arco (x, y, 62.4f, 136.6f * G, 403.4f * G, 3.8f, Color::hex (0x220303));
		if (std::fabs (n) > .002f) { const float a0 = std::min (270.f, fin) * G, a1 = std::max (270.f, fin) * G; l.arco (x, y, 62.4f, a0, a1, 6.4f, Color::hex (0xe05a20, .15f)); l.arco (x, y, 62.4f, a0, a1, 3.8f, Color::hex (0xc9511f)); l.arco (x, y, 61.8f, a0, a1, 1.2f, Color::hex (0xdd6a35)); }
		// Marca blanca junto al borde
		{ const float a = fin * G, c = std::cos (a), s = std::sin (a); l.rellenar (poligono ({ { x + 77.6f * c, y + 77.6f * s }, { x + 83.4f * c - 4.4f * s, y + 83.4f * s + 4.4f * c }, { x + 83.4f * c + 4.4f * s, y + 83.4f * s - 4.4f * c } }), g (212)); }
		// Rueda negra con ocho muescas
		l.circulo (x, y + 1, 55.4f, Pintura::lineal (0, y - 55, 0, y + 56, { { 0, g (150) }, { .5f, g (150) }, { 1, g (240) } }));
		l.sombra (x - 52, y - 48, 104, 104, 52, 6, g (0, .5f));
		l.circulo (x, y, 53, Pintura::radial (x, y, 53, { { 0, g (22) }, { .85f, g (26) }, { 1, g (12) } }));
		for (int k = 0; k < 8; k++) {
			const float a = (270 + 133.4f * n + 91.9f + k * 45) * G, mx = x + 56 * std::cos (a), my = y + 56 * std::sin (a), arriba = suave_ ((y + 12 - my) / 24);
			l.rellenar (Trazado::circulo (mx, my, 13.4f), Pintura::funcion ([=] (float px, float py) {
				const float R = std::hypot (px - x, py - y), d = std::hypot (px - mx, py - my) / 13.4f; if (R > 53.6f) return Color (0, 0, 0, 0);
				// Arriba brilla el canto de abajo; abajo, un velo que se aclara hacia fuera
				const float lado = (py - my) / (13.4f * std::max (d, .1f)), canto = suave_ ((d - .7f) / .12f) * suave_ ((1 - d) / .06f);
				const float va = .2f + .35f * (1 - d) + .95f * canto * suave_ ((lado + .1f) / .8f), vb = .22f + .5f * suave_ ((R - 42) / 13);
				const float v = std::min (1.f, va * arriba + vb * (1 - arriba)); return Color (v, v, v, suave_ ((1 - d) / .1f) * (arriba + (1 - arriba) * .75f));
			}));
		}
		l.circulo (x, y, 37.6f, Pintura::lineal (0, y - 37, 0, y + 37, { { 0, g (62) }, { .3f, g (108) }, { .6f, g (176) }, { .85f, g (246) }, { 1, g (214) } }));
		l.circulo (x, y, 25.6f, Pintura::lineal (0, y - 26, 0, y + 26, { { 0, g (252) }, { .35f, g (205) }, { .7f, g (112) }, { 1, g (84) } }));
		l.circulo (x, y, 20.8f, g (8)); l.circulo (x, y, 18.4f, Pintura::lineal (0, y - 18, 0, y + 18, { { 0, g (34) }, { 1, g (20) } })); l.marco (x - 18.4f, y - 18.4f, 36.8f, 36.8f, 18.4f, .8f, g (62));
		zonas.push_back ({ Zona::Perilla, FREC, x - 54, y - 54, 108, 108, 0, 260 });
		// Visor
		{
			std::vector<Punto> v { { x - 33.6f, y + 69.6f }, { x - 20, y + 57 } };
			for (int k = 1; k < 8; k++) { const float a = (110.5f - 41 * k / 8.f) * G; v.push_back ({ x + 58 * std::cos (a), y + 55.6f * std::sin (a) + 3 }); }
			v.push_back ({ x + 20, y + 57 }); v.push_back ({ x + 33.6f, y + 69.6f });
			for (int k = 0; k <= 12; k++) { const float a = (64.3f + 51.4f * k / 12) * G; v.push_back ({ x + 77.4f * std::cos (a), y + 77.4f * std::sin (a) }); }
			l.rellenar (poligono (v), g (4));
		}
		{
			const double h = hz (n, val (CURVA) > .5), a = std::fabs (h); char b[32]; snprintf (b, sizeof b, "%.*f Hz", a < 1 ? 3 : a < 10 ? 2 : a < 1000 ? 1 : 0, h);
			l.texto (b, x + .6f, y + 70, 10, g (190), Centro, .05f);
		}
		// lin | exp
		for (int k = 0; k < 2; k++) {
			const bool on = (val (CURVA) > .5) == (k == 1); const float a0 = (k ? 61 : 90) * G, a1 = (k ? 90 : 119) * G;
			std::vector<Punto> v; for (int j = 0; j <= 10; j++) { const float a = a0 + (a1 - a0) * j / 10; v.push_back ({ x + 81.5f * std::cos (a), y + 81.5f * std::sin (a) }); } for (int j = 10; j >= 0; j--) { const float a = a0 + (a1 - a0) * j / 10; v.push_back ({ x + 91.5f * std::cos (a), y + 91.5f * std::sin (a) }); }
			l.rellenar (poligono (v), g (on ? 188 : 218)); l.trazar (v, .8f, g (110), true);
			if (on) { std::vector<Punto> s (v.begin (), v.begin () + 11); l.trazar (s, 2, g (40, .85f)); if (k) l.trazar ({ v[0], v[21] }, 1.6f, g (40, .7f)); }
			curva (l, fuente_comun (), k ? "exp" : "lin", x, y, 89.6f, (k ? 76.5f : 103.5f) * G, 9.2f, g (28), true);
			zonas.push_back ({ Zona::Opcion, CURVA, x + (k ? 0.f : -44.f), y + 77, 44, 17, (double) k });
		}
	}
	void abajo (Lienzo& l)
	{
		const Color pardo = Color::hex (0x432f30), claro = Color::hex (0xa39892);
		l.rect (12, 262, 585, 111.4f, Color::hex (0x707070)); l.rect (12.8f, 263, 583.4f, 109, pardo);
		l.rect (12.8f, 263, 583.4f, 14.4f, Pintura::lineal (0, 263, 0, 277, { { 0, Color::hex (0x241b1d) }, { 1, Color::hex (0x2c2123) } }));
		l.linea (12, 372.6f, 597, 372.6f, 1.2f, Color::hex (0x8a8a8a)); l.linea (596.6f, 262, 596.6f, 373, 1, Color::hex (0x8a8a8a));
		l.linea (209.2f, 262, 209.2f, 372, 2, Color::hex (0x757070)); l.linea (500, 277.4f, 500, 372, 1, Color::hex (0x1d1416)); l.linea (501, 277.4f, 501, 372, .7f, Color::hex (0x5a4646));
		letra (l, "ENV FOLLOWER", 116.4f, 270.4f, 9.6f, claro, .5f); letra (l, "LFO", 391.4f, 270.4f, 9.6f, claro, .5f);
		const float e = val (ENV) > .5 ? std::clamp (_ver.load (std::memory_order_relaxed), 0.f, 1.f) : 0;
		l.circulo (170, 270, 4.6f, Color::hex (0x0c0a08)); l.circulo (170, 270, 3.4f, Pintura::radial (169.4f, 269.2f, 3.6f, { { 0, mezcla (Color::hex (0xa59c78), Color::hex (0xfff6b0), e) }, { 1, mezcla (Color::hex (0x4c4735), Color::hex (0xffd23a), e) } }));
		if (e > .02f) l.circulo (170, 270, 11, Pintura::radial (170, 270, 11, { { 0, Color::hex (0xffd860, .6f * e) }, { 1, Color::hex (0xffd860, 0) } }));
		encendido (l, ENV, 34); encendido (l, LFO, 231.8f);
		letra (l, "Sens", 80.4f, 284.6f, 9.2f, claro); letra (l, "Attack", 130, 284.6f, 9.2f, claro); letra (l, "Decay", 174.8f, 284.6f, 9.2f, claro);
		corredera (l, SENS, 82, 292, 352.6f, 0, true); corredera (l, ATAQUE, 129, 292, 352.6f, 0, true); corredera (l, CAIDA, 177, 292, 352.6f, 0, true);
		char s[24]; const double d = val (SENS); snprintf (s, sizeof s, "%.1fdB", d);
		caja (l, SENS, 81.4f, 363.4f, 40, 11, s); caja (l, ATAQUE, 128.6f, 363.4f, 40, 11, texto_ms (ATAQUE, -1)); caja (l, CAIDA, 176.4f, 363.4f, 40, 11, texto_ms (CAIDA, -1));
		letra (l, "Symmetry", 282, 284.6f, 9.2f, claro); letra (l, "Smooth", 463.4f, 284.6f, 9.2f, claro); letra (l, "Rate", 545, 284.6f, 9.2f, claro); letra (l, "sync", 576.4f, 285, 8.8f, claro);
		corredera (l, SIMETRIA, 282, 292, 352.6f, 1, true); corredera (l, SUAVE, 463.4f, 292, 352.6f, 0, true);
		caja (l, SIMETRIA, 281.6f, 363.4f, 35, 11); caja (l, SUAVE, 462.4f, 363.4f, 35, 11);
		const bool sr = val (SINCRO_R) > .5;
		luz_sinc (l, SINCRO_R, 576, 298.6f, Color::hex (0x85807e), Color::hex (0xffb070));
		mando (l, sr ? NOTA_R : RITMO, 546, 330, true); caja (l, sr ? NOTA_R : RITMO, 545.6f, 363.4f, 40, 11, sr ? texto_ms (NOTA_R, NOTA_R) : cifra (RITMO, val (RITMO) < 10 ? 2 : 1, "Hz"));
		onda (l, 314.6f, 284.6f, 117, 79.6f);
	}
	void encendido (Lienzo& l, int i, float x)
	{
		const bool on = val (i) > .5; const float y = 295.8f;
		if (on) l.sombra (x - 8, y - 7, 16, 14, 2, 7, Color::hex (0xffa040, .55f));
		l.redondo (x - 8.4f, y - 7.2f, 16.8f, 14.4f, 1.4f, Color::hex (0x1b1210));
		l.redondo (x - 7.2f, y - 6, 14.4f, 12, 1, Pintura::radial (x, y, 10, { { 0, on ? Color::hex (0xffc870) : Color::hex (0xb39a80) }, { 1, on ? Color::hex (0xe08a20) : Color::hex (0x8a7058) } }));
		l.arco (x, y + .6f, 3.6f, -55 * (float) PI / 180, 235 * (float) PI / 180, 1.1f, Color::hex (0x2a1c12)); l.linea (x, y - 4.4f, x, y, 1.1f, Color::hex (0x2a1c12));
		letra (l, "Power", x, 314.6f, 9.2f, Color::hex (0xa39892));
		zonas.push_back ({ Zona::Boton, i, x - 10, y - 9, 20, 18 });
	}
	/** Dos vueltas de la onda del LFO, con su simetría y su suavizado. */
	void onda (Lienzo& l, float x, float y, float w, float h)
	{
		l.redondo (x - 1.4f, y - 1.4f, w + 2.8f, h + 2.8f, 1, Color::hex (0x0b0808)); l.rect (x, y, w, h, Color::hex (0x181818));
		static const double SU[5] = { 0, .0946, .1709, .2511, .3324 };
		const double s = val (SUAVE) * 4; const int is = std::min ((int) s, 3); const double su = SU[is] + (SU[is + 1] - SU[is]) * (s - is), k = su > 0 ? 1 - std::exp (-1 / (su * su * 512)) : 1, alto = (1 + val (SIMETRIA)) / 2;
		std::vector<float> v (1024); double o = 1;
		for (int i = 0; i < 1024 * 3; i++) { o += k * (((i % 512) / 512. < alto ? 1 : -1) - o); v[i % 1024] = (float) o; }
		std::vector<Punto> p { { x, y + h / 2 } }; const float m = h / 2 - 1.6f;
		for (int i = 0; i < 1024; i++) p.push_back ({ x + w * i / 1023, y + h / 2 - m * v[i] });
		p.push_back ({ x + w, y + h / 2 });
		l.rellenar (poligono (p), Color::hex (0x3a3a3a));
		std::vector<Punto> q (p.begin () + 1, p.end () - 1); l.trazar (q, .8f, Color::hex (0x505050));
		for (int i = 1; i < 4; i++) { l.linea (x + w * i / 4, y, x + w * i / 4, y + h, .7f, Color::hex (0x484848, .8f)); l.linea (x, y + h * i / 4, x + w, y + h * i / 4, .7f, Color::hex (0x484848, .8f)); }
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Ringshifter> (); }
