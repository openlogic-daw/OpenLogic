// AutoFilter: filtro con envolvente, LFO y dos distorsiones. Escalera de cuatro polos o variable de estado.
#include "nucleo/ecos_vista.hpp"
using namespace ol;

namespace {

enum { CORTE, RESO, GORDO, SEPARA, ENV, OSC, TIPO, F_SI, D_SI, E_SI, L_SI, ANTES, DESPUES, MODO_A, MODO_D, SECO, SALIDA, UMBRAL, DINAMICA, ATAQUE, CAIDA, SOSTEN, SUELTA, SINCRO, HZ, NOTA, FASE_S, FASE_E, ANCHO, REDISPARO, ONDA };

const char* const NOTAS[36] = { "32 Bars", "28 Bars", "24 Bars", "20 Bars", "16 Bars", "12 Bars", "10 Bars", "8 Bars", "6 Bars", "5 Bars", "4 Bars", "3 Bars", "2 Bars", "1 Bar", "1/1d", "1/1", "1/1t", "1/2d", "1/2", "1/2t", "1/4d", "1/4", "1/4t", "1/8d", "1/8", "1/8t", "1/16d", "1/16", "1/16t", "1/32d", "1/32", "1/32t", "1/64d", "1/64", "1/64t", "DC" };

/** Negras que dura la vuelta. La última posición, «DC», da la misma que la primera. */
double negras (int n)
{
	static const double compases[] = { 32, 28, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1 };
	if (n > 34) return 128;
	if (n < 14) return 4 * compases[n];
	const int k = n - 14;
	const double f[] = { 1.5, 1, 2 / 3. };
	return 4 * f[k % 3] / (1 << k / 3);
}

/** Tube: curva sin memoria, distinta por arriba y por abajo. */
double tubo (double u)
{
	static const double A[] = { // de -2 a 1, cada .05
	-0.91928, -0.91486, -0.91043, -0.90600, -0.90157, -0.89714, -0.89270, -0.88826, -0.88381, -0.87934, -0.87485, -0.87033,
	-0.86577, -0.86115, -0.85644, -0.85162, -0.84664, -0.84146, -0.83600, -0.83017, -0.82385, -0.81691, -0.80915, -0.80035,
	-0.79021, -0.77836, -0.76437, -0.74769, -0.72762, -0.70337, -0.67391, -0.63804, -0.59431, -0.54096, -0.47590, -0.39662,
	-0.30959, -0.22641, -0.14709, -0.07162, 0.00000, 0.06776, 0.13167, 0.19172, 0.24792, 0.30027, 0.34876, 0.39340,
	0.43418, 0.47111, 0.50418, 0.53340, 0.55877, 0.58028, 0.59794, 0.61174, 0.62169, 0.62778, 0.63003, 0.63004,
	0.63004
	};
	static const double B[] = { // de -5 a -2, cada .125
		-1.16546, -1.16421, -1.15833, -1.14973, -1.13977, -1.12918, -1.11830, -1.10730, -1.09626, -1.08521, -1.07415, -1.06308, -1.05202, -1.04096, -1.02990, -1.01884, -1.00778, -0.99671, -0.98565, -0.97459, -0.96353, -0.95247, -0.94140, -0.93034, -0.91928
	};
	if (u >= .93) return .63004;
	if (u <= -5) return -1.16546;
	const bool lejos = u < -2;
	const double *t = lejos ? B : A, p = lejos ? (u + 5) * 8 : (u + 2) * 20;
	const int m = lejos ? 24 : 60, i = std::min ((int) p, m - 1);
	const double x = p - i, a = t[std::max (i - 1, 0)], b = t[i], c = t[i + 1], d = t[std::min (i + 2, m)];
	return b + .5 * x * (c - a + x * (2 * a - 5 * b + 4 * c - d + x * (3 * (b - c) + d - a)));
}

double distorsion (double x, double cuanto, int modo)
{
	const double u = (1 + cuanto / 100) * x;
	if (modo == 1) return tubo (u);
	if (modo == 2) return std::sin (1.4004 * u);
	return std::fabs (u) >= 1 ? (u > 0 ? 1 : -1) : u * (1.5 - .5 * u * u);
}

/** Lo que vale el filtro con un Cutoff dado. */
struct Coef {
	double c = -1, a = 0, b = 0, f = 0;
	void pon (double corte, double sr)
	{
		if (corte == c) return;
		c = corte;
		const double hz = 20 * std::exp (c * .069077552789821), x = 2 * hz / sr;
		double v = 1.2;
		if (x < .95) { const double g = std::tan (PI * x / 2); v = 2 * g / (1 + g); }
		else v = 1.62;
		if (v > 1) v = 1 + (v - 1) / (3.2165 + 2.665 * (v - 1)); // el polo casi no pasa de cero
		a = 1 - v;
		b = v / (.999 + .07343 * x) / 1.3;
		f = std::min (2 * std::sin (std::min (PI * hz / (3 * sr), 1.2)), .79);
	}
};

class Auto final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "AutoFilter", "Fx|Filter", { 0x4f4c464c, 0x4175746f, 0x46696c74, 0x00000001 }, 772, 502, true };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> si = { "Off", "On" }, modos = { "Classic", "Tube", "Scream" };
		static const std::vector<double> hz = [] {
			std::vector<double> v; // hasta 1 Hz va suave desde cero; luego, casi parejo por décadas
			const double n[] = { .263, .465, .64, .82, 1 };
			for (int i = 0; i <= 100; i++) {
				const double x = i / 100.;
				if (x <= n[0]) { v.push_back (std::pow (x / n[0], 2.2)); continue; }
				int k = 0;
				while (k < 3 && x > n[k + 1]) k++;
				v.push_back (std::pow (10., k + (x - n[k]) / (n[k + 1] - n[k])));
			}
			return v;
		}();
		static const std::vector<Param> p = {
			{ "Cutoff", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Resonance", "%", 0, 100, 0, Escala::Lineal, 0 },
			{ "Fatness", "%", 0, 100, 0, Escala::Lineal, 0 },
			{ "Spread", "", -1, 1, 0, Escala::Lineal, 2 },
			{ "Envelope to Cutoff", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "LFO to Cutoff", "%", 0, 100, 0, Escala::Lineal, 0 },
			{ "Filter Mode", "", 0, 7, 3, Escala::Pasos, 0, { "LP 6 dB", "LP 12 dB", "LP 18 dB", "LP 24 dB", "SV Highpass", "SV Bandpass", "SV Lowpass", "SV Peak" } },
			{ "Filter On", "", 0, 1, 1, Escala::Pasos, 0, si },
			{ "Distortion On", "", 0, 1, 1, Escala::Pasos, 0, si },
			{ "Envelope On", "", 0, 1, 1, Escala::Pasos, 0, si },
			{ "LFO On", "", 0, 1, 1, Escala::Pasos, 0, si },
			{ "Pre Filter Distortion", "%", 0, 400, 0, Escala::Lineal, 0 },
			{ "Post Filter Distortion", "%", 0, 400, 0, Escala::Lineal, 0 },
			{ "Pre Filter Mode", "", 0, 2, 0, Escala::Pasos, 0, modos },
			{ "Post Filter Mode", "", 0, 2, 0, Escala::Pasos, 0, modos },
			{ "Dry Signal", "%", 0, 100, 0, Escala::Lineal, 3, {}, 1, { 0, 5, 14, 27.5, 50, 72.5, 86, 95, 100 } },
			{ "Main Out", "dB", -50, 6, 0, Escala::Lineal, 1 },
			{ "Threshold", "dB", -100, 0, -20, Escala::Lineal, 0 },
			{ "Dynamic", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Attack", "ms", 0, 1000, 0, Escala::Lineal, 0, {}, 2 },
			{ "Decay", "ms", 0, 1000, 52, Escala::Lineal, 0, {}, 2 },
			{ "Sustain", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Release", "ms", 0, 1000, 52, Escala::Lineal, 0, {}, 2 },
			{ "Beat Sync", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Rate", "Hz", 0, 10000, 0, Escala::Lineal, 3, {}, 1, hz },
			{ "Rate Sync", "", 0, 35, 35, Escala::Pasos, 0, std::vector<const char*> (NOTAS, NOTAS + 36) },
			{ "Sync Phase", "\u00b0", 0, 360, 180, Escala::Lineal, 2 },
			{ "Stereo Phase", "\u00b0", -180, 180, 0, Escala::Lineal, 0 },
			{ "Pulse Width", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Retrigger", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Waveform", "", 0, 4, 3, Escala::Pasos, 0, { "Falling Saw", "Rising Saw", "Triangle", "Square", "Random" } },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; limpiar (); }
	void limpiar () override
	{
		for (auto& q : _c) q = Canal {};
		_pico = _nivel = _env = _fase = 0;
		_estado = SILENCIO; _puerta = false; _espera = 0; _g[0] = -1;
		for (auto& q : _azar) q = 0;
		_semilla = 0x2545f491;
		_luz_env = 0; _luz_osc = 0;
	}
	double cola () const override { return .5; }

	void procesar (const float* const* in, float* const* out, const float* const* lado, int n) override
	{
		const bool fi = val (F_SI) > .5, di = val (D_SI) > .5, es = val (E_SI) > .5, os = val (L_SI) > .5, red = val (REDISPARO) > .5;
		const int tipo = (int) val (TIPO), ma = (int) val (MODO_A), md = (int) val (MODO_D), onda = (int) val (ONDA);
		const double pre = val (ANTES), post = val (DESPUES), sueltan = 1 - std::exp (-2.302585093 / (.1 * _sr)), kn = 1 - std::exp (-48000 / (1002 * _sr));
		const float um = (float) db (val (UMBRAL)); // justo en el umbral no salta
		const double din = val (DINAMICA) / 100, sost = TOPE * val (SOSTEN) / 100;
		const double ka = paso (ATAQUE), kd = paso (CAIDA), ks = paso (SUELTA), ancho = val (ANCHO) / 100, desfase = val (FASE_E) / 360;
		const double metas[] = { val (CORTE), val (RESO), val (GORDO), val (SEPARA), es ? val (ENV) * AMPLITUD : 0, os ? val (OSC) * AMPLITUD : 0, val (SECO) / 100, db (val (SALIDA)) };
		constexpr int M = sizeof metas / sizeof *metas;
		const int espera = (int) std::lround (.03 * _sr);
		if (_g[0] < 0) std::copy (metas, metas + M, _g);
		const double k = 1 - std::exp (-1 / (.008 * _sr));

		const bool sinc = val (SINCRO) > .5;
		double dv, arranque = 0;
		if (sinc) {
			const double t = negras ((int) val (NOTA));
			dv = tempo.load () / 60 / t / _sr;
			arranque = (val (FASE_S) - 179.8) / 360;
			if (suena.load () && !red) _fase = posicion.load () / t;
		} else dv = val (HZ) / _sr;
		const double lima = 2.3 / (.01 * _sr) * (sinc ? 1 : std::max (1., val (HZ) / 20)), ko = std::min (1., lima); // redondea los saltos en 10 ms

		for (int i = 0; i < n; i++) {
			for (int j = 0; j < M; j++) _g[j] += (metas[j] - _g[j]) * k;
			const float* const* s = lado ? lado : in;
			const double x0 = std::max (std::fabs (s[0][i]), std::fabs (s[1][i]));
			_pico = x0 > _pico ? x0 : _pico + (x0 - _pico) * sueltan;
			_nivel += (_pico - _nivel) * kn;
			if (!_puerta && x0 > um) { _puerta = true; _estado = SUBE; if (red) _fase = 0; }
			else if (_puerta) { // suelta 30 ms después de que el pico baje del umbral
				if (_pico >= um) _espera = 0;
				else if (++_espera >= espera) { _puerta = false; _estado = BAJA; _espera = 0; }
			}
			switch (_estado) {
			case SUBE: _env += (1 - _env) * ka; if (_env >= TOPE) { _env = TOPE; _estado = CAE; } break;
			case CAE: _env += (sost - _env) * kd; break;
			case BAJA: _env -= _env * ks; break;
			default: break;
			}
			const double empuje = _g[4] * _env * (1 - din + din * _nivel);

			_fase += dv;
			for (int c = 0; c < 2; c++) {
				double p = _fase - dv + arranque + (c ? desfase : 0), w = 0;
				const double vuelta = std::floor (p);
				p -= vuelta;
				switch (onda) {
				case 0: w = 2 * p - 1; break;
				case 1: w = 1 - 2 * p; break;
				case 2: w = p < .5 ? 1 - 4 * p : 4 * p - 3; break;
				case 3: w = p < ancho ? 1 : -1; break;
				default: w = azar ((int64_t) vuelta); break;
				}
				Canal& q = _c[c];
				q.lfo += (w - q.lfo) * ko;
				double y = in[c][i];
				if (di && pre > 0) y = distorsion (y, pre, ma);
				if (fi) {
					q.k.pon (std::clamp (_g[0] + empuje + _g[5] * q.lfo + (c ? -_g[3] : _g[3]), 0., 100.), _sr);
					y = tipo < 4 ? escalera (q, y, tipo) : estado (q, y, tipo);
				}
				if (di && post > 0) y = distorsion (y, post, md);
				out[c][i] = (float) (y * _g[7] + in[c][i] * _g[6]);
			}
		}
		if (_fase > 1e6) _fase -= std::floor (_fase / 1e6) * 1e6;
		_luz_env = (float) (_puerta ? 1 : _env);
		_luz_osc = (float) (dv > 0 && os ? .5 + .5 * _c[0].lfo : 0);
	}

	void pintar (Lienzo& l) override
	{
		const bool fi = val (F_SI) > .5, di = val (D_SI) > .5, es = val (E_SI) > .5, os = val (L_SI) > .5, sinc = val (SINCRO) > .5;
		const float kf = fi ? 1 : .55f, kd = di ? 1 : .55f, ke = es ? 1 : .55f, ko = os ? 1 : .55f;
		fondo_azul (l, 0, 0, 772, 502);
		raya (l, 495, 9, 1, 226); raya (l, 676, 9, 1, 486); raya (l, 8, 236, 667, 1); raya (l, 355, 237, 1, 258);

		seccion (l, "FILTER", 230.5f, 27.5f, 215, F_SI, fi);
		mando (l, CORTE, "Cutoff", 63, 117, 31.8f, 57, kf);
		mando (l, RESO, "Resonance", 180.5f, 117, 31.8f, 57, kf);
		corredera (l, GORDO, "Fatness", 279, 84, 215, kf);
		corredera (l, SEPARA, "Spread", 339, 84, 215, kf, .5f);
		corredera (l, ENV, "Envelope", 399, 84, 215, kf);
		corredera (l, OSC, "LFO", 459, 84, 215, kf);
		l.texto ("State Variable", 72, 187.5f, 11.4f, GRIS.alfa (kf), Centro);
		l.texto ("4-Pole Lowpass", 184.5f, 187.5f, 11.4f, GRIS.alfa (kf), Centro);
		const int orden[8] = { 4, 5, 6, 7, 0, 1, 2, 3 };
		static const char* const nombre[4] = { "6", "12", "18", "24" };
		for (int i = 0; i < 8; i++) {
			const float x = 17.5f + 27.65f * i;
			const Color c = tecla (l, TIPO, orden[i], x, 194, 27.65f, 20, i, 8, kf);
			if (i > 3) { l.texto (nombre[i - 4], x + 13.8f, 208.2f, 11.4f, c, Centro, .15f); continue; }
			std::vector<Punto> d;
			switch (i) {
			case 0: d = { { 5, 14.5f }, { 6.5f, 13.5f }, { 11.5f, 7 }, { 14, 5.4f }, { 20.5f, 5.4f } }; break;
			case 1: d = { { 5.8f, 15 }, { 7, 12 }, { 8.2f, 7 }, { 10, 5.4f }, { 17, 5.4f }, { 18.8f, 7 }, { 20, 12 }, { 21.2f, 15 } }; break;
			case 2: d = { { 5, 5.4f }, { 11.5f, 5.4f }, { 14, 7 }, { 19, 13.5f }, { 20.5f, 14.5f } }; break;
			default: d = { { 4.6f, 14.5f }, { 9, 14.5f }, { 11, 12 }, { 13.6f, 5.5f }, { 16.2f, 12 }, { 18.2f, 14.5f }, { 22.6f, 14.5f } }; break;
			}
			for (auto& q : d) { q.x += x; q.y += 194; }
			l.trazar (d, 1.05f, c);
		}

		seccion (l, "DISTORTION", 537.5f, 27.5f, 522, D_SI, di);
		mando (l, ANTES, "Pre Filter", 540, 111, 25.6f, 57, kd, "0", "400");
		mando (l, DESPUES, "Post Filter", 630, 111, 25.6f, 57, kd, "0", "400");
		l.texto ("Mode", 539, 187.5f, 11.4f, GRIS.alfa (kd), Centro); menu (*this, l, MODO_A, 540, 205.5f, 14.8f, Centro, kd);
		l.texto ("Mode", 630, 187.5f, 11.4f, GRIS.alfa (kd), Centro); menu (*this, l, MODO_D, 631, 205.5f, 14.8f, Centro, kd);

		titular (l, "OUT", 722, 27.5f);
		corredera (l, SECO, "Dry Signal", 723.5f, 84, 215, 1);
		corredera (l, SALIDA, "Main Out", 723, 321.5f, 452, 1);

		seccion (l, "ENVELOPE", 139.5f, 264.5f, 124, E_SI, es);
		luz (l, 334.5f, 255.5f, _luz_env);
		mando (l, UMBRAL, "Threshold", 59, 347.5f, 26, 293.5f, ke);
		mando (l, DINAMICA, "Dynamic", 59, 460.5f, 26, 406.5f, ke);
		dibujo_env (l, ke);

		seccion (l, "LFO", 509, 264.5f, 492.5f, L_SI, os);
		luz (l, 656.5f, 255.5f, _luz_osc);
		boton_nota (*this, l, SINCRO, 389, 296);
		if (sinc) mando (l, NOTA, "Rate", 438, 347.5f, 26, 293.5f, ko, "32 bars", "DC", 1);
		else mando (l, HZ, "Rate", 438, 347.5f, 26, 293.5f, ko, "0", "10k");
		redondo (l, FASE_S, "Sync Phase", 533, 347.5f, 26, 293.5f, sinc ? ko : .4f, 180);
		redondo (l, FASE_E, "Stereo Phase", 630, 347.5f, 26, 293.5f, ko, 0);
		mando (l, ANCHO, "Pulse Width", 628.5f, 460.5f, 26, 406.5f, val (ONDA) == 3 ? ko : .45f);
		l.texto ("Retrigger", 389, 435.5f, 11.4f, GRIS.alfa (ko), Centro); si_no (*this, l, REDISPARO, 389, 453);
		l.texto ("Waveform", 506, 435.5f, 11.4f, GRIS.alfa (ko), Centro);
		for (int i = 0; i < 5; i++) {
			const float x = 432.8f + 27.8f * i, y = 443;
			const Color c = tecla (l, ONDA, i, x, y, 27.8f, 20.5f, i, 5, ko);
			std::vector<Punto> d;
			switch (i) {
			case 0: d = { { 6, 14 }, { 6, 6.5f }, { 20.5f, 13.5f } }; break;
			case 1: d = { { 6.5f, 13.5f }, { 21, 6.5f }, { 21, 14 } }; break;
			case 2: d = { { 4.6f, 13.5f }, { 11, 7 }, { 16.6f, 13 }, { 23, 6.5f } }; break;
			case 3: d = { { 4.8f, 13.8f }, { 4.8f, 7 }, { 13.8f, 7 }, { 13.8f, 13.8f }, { 22.6f, 13.8f }, { 22.6f, 7 } }; break;
			default: d = { { 4.6f, 13 }, { 4.6f, 9.5f }, { 8.4f, 9.5f }, { 8.4f, 15 }, { 12, 15 }, { 12, 5 }, { 16, 5 }, { 16, 13 }, { 19.5f, 13 }, { 19.5f, 9 }, { 22.8f, 9 }, { 22.8f, 13 } }; break;
			}
			for (auto& q : d) { q.x += x; q.y += y; }
			l.trazar (d, 1.05f, c);
		}
	}

private:
	static constexpr double TOPE = .9, AMPLITUD = .9992;
	enum Estado { SILENCIO, SUBE, CAE, BAJA };
	struct Canal { double s[5] = {}, p[5] = {}, lp = 0, bp = 0, lfo = 0; Coef k; };

	/** Exponencial que hace nueve décimas del camino en el tiempo del mando. */
	double paso (int i) const { const double m = val (i) * .001 * _sr; return m < 1 ? 1 : 1 - std::exp (-2.3 / m); }
	double azar (int64_t vuelta)
	{
		const int i = (int) (vuelta & 3);
		if (_vez[i] != vuelta) { _vez[i] = vuelta; _semilla ^= _semilla << 13; _semilla ^= _semilla >> 17; _semilla ^= _semilla << 5; _azar[i] = _semilla / 2147483648. - 1; }
		return _azar[i];
	}
	double escalera (Canal& q, double x, int tipo)
	{
		const double r = _g[1] / 100, v = q.s[4], u = std::fabs (v) >= 1 ? (v > 0 ? 2 / 3. : -2 / 3.) : v - v * v * v / 3;
		q.p[0] = q.s[0];
		q.s[0] = x * (1 + 4 * r * _g[2] / 100) - 6 * r * u + 1e-9; // la pizca de fuera deja que empiece a silbar sola
		for (int j = 1; j < 5; j++) { q.p[j] = q.s[j]; q.s[j] = q.k.b * (q.s[j - 1] + .3 * q.p[j - 1]) + q.k.a * q.s[j]; }
		return q.s[tipo + 1];
	}
	double estado (Canal& q, double x, int tipo)
	{
		const double r = 1.21 - .012 * _g[1], f = q.k.f;
		double hp = 0;
		for (int j = 0; j < 3; j++) { q.lp += f * q.bp; hp = x - q.lp - r * q.bp; q.bp += f * hp; }
		return tipo == 4 ? hp : tipo == 5 ? q.bp : tipo == 6 ? q.lp : q.lp - hp;
	}

	void encendido (Lienzo& l, float x, float y, int i, bool si)
	{
		const Color c = si ? Color::hex (0xa9dcb4) : Color::hex (0x7d8a99);
		l.arco (x, y, 6, -PI_F * .5f + .62f, PI_F * 1.5f - .62f, 1.15f, c);
		l.linea (x, y - 7.6f, x, y - 1.2f, 1.15f, c);
		zonas.push_back ({ Zona::Boton, i, x - 10, y - 11, 20, 21 });
	}
	void seccion (Lienzo& l, const char* t, float x, float y, float xb, int i, bool si)
	{
		l.texto (t, x, y, 20.4f, si ? CELESTE : Color::hex (0x77889a));
		encendido (l, xb, y - 7.6f, i, si);
	}
	void luz (Lienzo& l, float x, float y, float k)
	{
		l.circulo (x, y, 3.4f, Color (.05f, .08f, .13f));
		if (k > .02f) l.circulo (x, y, 3.2f, Color::hex (0x9fe8ff, std::min (k, 1.f)));
	}
	void letrero (Lienzo& l, int i, const char* t, float x, float y, float k)
	{
		const Param& p = params ()[i];
		std::string s = p.texto (val (i), false);
		if (i == HZ) { char b[24]; const double v = val (i); snprintf (b, sizeof b, v < 100 ? "%.3f" : v < 1000 ? "%.2f" : "%.1f", v); if (v >= 10 && v < 100) snprintf (b, sizeof b, "%.3f", v); s = b; }
		if (i == FASE_E && val (i) >= .5) s = "+" + s;
		l.texto (t, x, y, 11.4f, GRIS.alfa (k), Centro);
		cifra (l, s, p.unidad, x, y + 17, 14.8f, VERDE.alfa (k));
	}
	void mando (Lienzo& l, int i, const char* t, float x, float y, float r, float yt, float k, const char* a = "", const char* b = "", double desde = 0)
	{
		Perilla p { x, y, r, nullptr, a, b, 14.5f, k, desde };
		perilla (*this, l, i, p);
		if (k <= .6f) zonas.push_back ({ Zona::Perilla, i, x - r * 1.15f, y - r * 1.15f, r * 2.3f, r * 2.3f, 0, 200 });
		letrero (l, i, t, x, yt, k);
	}
	/** Perilla de vuelta entera, con el cero arriba. */
	void redondo (Lienzo& l, int i, const char* t, float x, float y, float r, float yt, float k, float cero)
	{
		const float a = (float) val (i) * PI_F / 180 - PI_F / 2, d = cero * PI_F / 180 - PI_F / 2, g = r * .15f;
		l.circulo (x, y, r, Pintura::lineal (0, y - r, 0, y + r, { { 0, Color::hex (0x3c4a5e, k) }, { 1, Color::hex (0x37414f, k) } }));
		l.arco (x, y, r, 0, 2 * PI_F, g * .42f, Color (0, 0, 0, .95f * k));
		if (std::fabs (a - d) > .01f) l.arco (x, y, r, std::min (a, d), std::max (a, d), g, VERDE.alfa (k));
		l.linea (x, y, x + (r + 2) * std::cos (a), y + (r + 2) * std::sin (a), r * .045f, VERDE.alfa (k));
		zonas.push_back ({ Zona::Perilla, i, x - r * 1.15f, y - r * 1.15f, r * 2.3f, r * 2.3f, 0, 200 });
		letrero (l, i, t, x, yt, k);
	}
	void corredera (Lienzo& l, int i, const char* t, float x, float y0, float y1, float k, float desde = 0)
	{
		const float n = (float) params ()[i].a_normal (val (i)), y = y1 - (y1 - y0) * n, z = y1 - (y1 - y0) * desde;
		letrero (l, i, t, x - 1, y0 - 27, k);
		l.rect (x - 1, y0, 2, y1 - y0, Color (0, 0, 0, .85f * k));
		pomo_h (l, x, y);
		if (std::fabs (y - z) > .3f) l.rect (x - 1.9f, std::min (y, z), 3.8f, std::fabs (y - z), VERDE.alfa (k));
		zonas.push_back ({ Zona::Vertical, i, x - 13, y0 - 6, 26, y1 - y0 + 12, 0, y1 - y0 });
	}
	Color tecla (Lienzo& l, int p, double v, float x, float y, float w, float h, int i, int n, float k)
	{
		const bool si = val (p) == v;
		if (i == 0) l.redondo (x, y, w * n, h, 2.5f, Pintura::lineal (0, y, 0, y + h, { { 0, Color::hex (0x46546b, .62f) }, { 1, Color::hex (0x3b485d, .62f) } }));
		else l.rect (x - .4f, y, .8f, h, Color (0, 0, 0, .2f));
		if (si) l.redondo (x, y, w, h, 2, Color::hex (0x15202d));
		zonas.push_back ({ Zona::Opcion, p, x, y, w, h, v });
		return si ? VERDE.alfa (k) : Color::hex (0xaeb9c4, .9f * k);
	}
	/** Lo que ocupa un tiempo en el dibujo: hasta 200 ms muy abierto y luego apretado. */
	static float largo (double ms) { return (float) (ms < 200 ? ms * .1375 : 27.5 + (ms - 200) * .0356); }
	void dibujo_env (Lienzo& l, float k)
	{
		const float X = 110, Y = 297, W = 227, H = 166, base = 425, alto = 90;
		l.rect (X, Y, W, H, Color::hex (0x161e29));
		l.rect (X, Y, W, H, Pintura::funcion ([=] (float x, float y) {
			const float d = std::min (std::min (x - X, X + W - x), std::min (y - Y, Y + H - y));
			return Color (.03f, .05f, .08f, .5f * std::max (0.f, 1 - d / 9));
		}));
		const float a = 126 + largo (val (ATAQUE)), c = a + largo (val (CAIDA)), s = base - alto * (float) val (SOSTEN) / 100, m = c + 28, r = m + largo (val (SUELTA));
		const Color v = VERDE.alfa (k);
		l.trazar ({ { 126, base }, { a, base - alto }, { c, s }, { m, s }, { r, base } }, .9f, v);
		l.circulo (a, base - alto, 2.9f, v); l.circulo (c, s, 2.9f, v); l.circulo (r, base, 2.9f, v);
		auto dato = [&] (int i, const char* t, float x, float y) {
			const Param& p = params ()[i];
			l.texto (t, x, y, 11.4f, GRIS.alfa (.8f * k));
			const float w = l.ancho (t, 11.4f);
			l.texto (p.texto (val (i)), x + w + 4, y, 11.4f, VERDE.alfa (k), Izq, .3f);
			zonas.push_back ({ Zona::Vertical, i, x, y - 12, w + 50, 16, 0, 200 });
		};
		dato (CAIDA, "Decay:", 117, 311.5f); dato (SOSTEN, "Sustain:", 242.5f, 311.5f);
		dato (ATAQUE, "Attack:", 118, 457); dato (SUELTA, "Release:", 242, 457);
		zonas.push_back ({ Zona::Horizontal, ATAQUE, a - 7, base - alto - 7, 14, 14, 0, 160 });
		zonas.push_back ({ Zona::Horizontal, SUELTA, r - 7, base - 7, 14, 14, 0, 160 });
		zonas.push_back ({ Zona::Plano, CAIDA, c - 7, s - 7, 14, 14, 0, 160, SOSTEN, alto });
	}

	double _sr = 48000, _g[8] = { -1 }, _pico = 0, _nivel = 0, _env = 0, _fase = 0;
	Canal _c[2] = {};
	Estado _estado = SILENCIO;
	bool _puerta = false;
	int _espera = 0;
	double _azar[4] = {};
	int64_t _vez[4] = { -1, -1, -1, -1 };
	uint32_t _semilla = 1;
	std::atomic<float> _luz_env { 0 }, _luz_osc { 0 };
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Auto> (); }
