// Linear Phase EQ: ocho bandas que cambian el nivel sin mover la fase.
// Se calcula el módulo de los filtros al doble de la frecuencia de muestreo, en 8192 puntos, y se
// convierte en un núcleo simétrico de 4096 muestras con ventana de Hann (medido en Logic).
#include "nucleo/conv.hpp"
#include <chrono>
using namespace ol;

namespace {

enum { ON, FREC, GAN, Q, MAESTRA = 32, ANALIZA, POSICION, ACOPLA, FUERZA, PROCESO, CAIDA };

class Lineal final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Linear Phase EQ", "Fx|EQ", { 0x4f4c4551, 0x4c696e65, 0x61725068, 0x61730001 }, 1028, 407, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> no_si = { "Off", "On" }, pend = { "6", "12", "18", "24", "36", "48" };
		static const std::vector<Param> p = [] {
			static const char* N[8][4] = {
				{ "Low Cut On/Off", "Low Cut Frequency", "Low Cut Slope", "Low Cut Q" }, { "Low Shelf On/Off", "Low Shelf Frequency", "Low Shelf Gain", "Low Shelf Q" },
				{ "Peak 1 On/Off", "Peak 1 Frequency", "Peak 1 Gain", "Peak 1 Q" }, { "Peak 2 On/Off", "Peak 2 Frequency", "Peak 2 Gain", "Peak 2 Q" },
				{ "Peak 3 On/Off", "Peak 3 Frequency", "Peak 3 Gain", "Peak 3 Q" }, { "Peak 4 On/Off", "Peak 4 Frequency", "Peak 4 Gain", "Peak 4 Q" },
				{ "High Shelf On/Off", "High Shelf Frequency", "High Shelf Gain", "High Shelf Q" }, { "High Cut On/Off", "High Cut Frequency", "High Cut Slope", "High Cut Q" } };
			static const double F[8] = { 20, 75, 100, 250, 750, 2500, 7500, 20000 }, QD[8] = { .71, 1, .6, .6, .6, .6, .71, .71 };
			std::vector<Param> v;
			for (int b = 0; b < 8; b++) {
				const bool corte = b == 0 || b == 7, est = b == 1 || b == 6;
				v.push_back ({ N[b][0], "", 0, 1, corte ? 0. : 1., Escala::Pasos, 0, no_si });
				v.push_back ({ N[b][1], "Hz", 20, 20000, F[b], Escala::Log, 0 });
				if (corte) v.push_back ({ N[b][2], "dB/Oct", 0, 5, b ? 3. : 1., Escala::Pasos, 0, pend });
				else v.push_back ({ N[b][2], "dB", -24, 24, 0 });
				v.push_back ({ N[b][3], "", .1, est ? 2. : 100., QD[b], Escala::Log, 2 });
			}
			v.push_back ({ "Master Gain", "dB", -15, 15, 0 });
			v.push_back ({ "Analyzer On/Off", "", 0, 1, 1, Escala::Pasos, 0, no_si });
			v.push_back ({ "Analyzer Position", "", 0, 1, 1, Escala::Pasos, 0, { "Pre", "Post" } });
			v.push_back ({ "Gain-Q Couple", "", 0, 1, 1, Escala::Pasos, 0, no_si });
			v.push_back ({ "Gain-Q Couple Strength", "", 0, 4, 1, Escala::Pasos, 0, { "Asymmetric Strong", "Asymmetric Medium", "Light", "Medium", "Strong" } });
			v.push_back ({ "Processing", "", 0, 4, 0, Escala::Pasos, 0, { "Stereo", "Left Only", "Right Only", "Mid Only", "Side Only" } });
			v.push_back ({ "Analyzer Decay", "dB/s", 0, 60, 10, Escala::Lineal, 0 });
			return v;
		} ();
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr;
		_n = 8192;
		while (_n < 8192 * sr / 50000) _n *= 2;
		_c.preparar (_n / 2, sr);
		_seco.preparar (_n / 4 + Conv::B);
		_clave.clear ();
		limpiar ();
	}
	void limpiar () override { _c.limpiar (); _seco.limpiar (); }
	int latencia () const override { return _n / 4 + Conv::B; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const int modo = (int) val (PROCESO);
		const bool ana = val (ANALIZA) > .5, post = val (POSICION) > .5;
		for (int i = 0; i < n; i++) {
			if (!(_cuenta++ & 63)) revisar ();
			float x[2] = { in[0][i], in[1][i] }, y[2], d[2];
			if (ana && !post) _esp.meter (x[0], x[1]);
			if (modo > 2) { const float m = (x[0] + x[1]) / 2, s = (x[0] - x[1]) / 2; x[0] = m; x[1] = s; }
			_c.tic (x, y);
			_seco.tic (x, d);
			if (modo == 1 || modo == 3) y[1] = d[1];
			if (modo == 2 || modo == 4) y[0] = d[0];
			if (modo > 2) { const float m = y[0], s = y[1]; y[0] = m + s; y[1] = m - s; }
			out[0][i] = y[0]; out[1][i] = y[1];
			if (ana && post) _esp.meter (y[0], y[1]);
		}
	}
	bool animado () const override { return val (ANALIZA) > .5; }
	void pintar (Lienzo& l) override;

private:
	double _sr = 48000;
	int _n = 8192;
	uint32_t _cuenta = 0;
	Conv _c;
	Retardo _seco;
	Espectro _esp;
	std::vector<double> _clave, _nueva;
	std::chrono::steady_clock::time_point _antes {};

	/** Los ocho filtros con los mandos de ahora; se leen con modulo (). */
	struct Filtros { Corte corte[2]; Biquad b[6]; bool on[8]; double g; };
	Filtros filtros (double sr) const
	{
		static const int ORDEN[] = { 1, 2, 3, 4, 6, 8 };
		Filtros f;
		const double S = 2 * sr;
		f.g = db (val (MAESTRA));
		for (int b = 0; b < 8; b++) {
			const double fr = val (4 * b + FREC), g = val (4 * b + GAN), q = val (4 * b + Q);
			f.on[b] = val (4 * b) > .5 && (b == 0 || b == 7 || g != 0);
			if (!f.on[b]) continue;
			if (b == 0 || b == 7) f.corte[b > 0].pon (b == 0, fr, ORDEN[(int) g], q, S);
			else if (b == 1) f.b[0].estante_bajo (fr, q_estante (q, g), g, S);
			else if (b == 6) f.b[5].estante_alto (fr, q_estante (q, g), g, S);
			else f.b[b - 1].campana (fr, q_campana (q * acople (g), g, fr, S), g, S);
		}
		return f;
	}
	/** Q-Couple: cuánto se estrecha la campana al subir su ganancia. Las asimétricas estrechan el triple al recortar. */
	double acople (double g) const
	{
		if (val (ACOPLA) < .5) return 1;
		const int m = (int) val (FUERZA);
		const double s = m == 2 ? 1 : m == 1 || m == 3 ? 2 : 4, a = std::fabs (g);
		return 1 + s * (m < 2 && g < 0 ? 3 : 1) * (.0295 * a + .00283 * a * a);
	}
	static double modulo (const Filtros& f, double hz, double sr)
	{
		double m = f.g;
		for (int b = 0; b < 8; b++) if (f.on[b]) m *= b == 0 || b == 7 ? f.corte[b > 0].ganancia (hz, 2 * sr) : f.b[b - 1].ganancia (hz, 2 * sr);
		return m;
	}
	void revisar ()
	{
		_nueva.clear ();
		for (int i = 0; i <= MAESTRA; i++) _nueva.push_back (val (i));
		_nueva.push_back (val (ACOPLA)); _nueva.push_back (val (FUERZA));
		if (_nueva == _clave || !_c.libre (0) || !_c.libre (1)) return;
		_clave = _nueva;
		const Filtros f = filtros (_sr);
		std::vector<Complejo> a (_n);
		for (int i = 0; i < _n / 2; i++) { a[i] = modulo (f, i * _sr / _n, _sr); if (i) a[_n - i] = a[i]; }
		a[_n / 2] = 0;
		fft (a, true);
		std::vector<double> h (_n / 2);
		for (int i = 0; i < _n / 2; i++) { const double c = std::sin (PI * i / (_n / 2)); h[i] = a[(i - _n / 4 + _n) % _n].real () * c * c; }
		_c.poner (0, h); _c.poner (1, h);
	}
};

const Color LETRA = Color::hex (0x8b97a5), VIVA = Color::hex (0xb9c4d1), CURVA = Color::hex (0x7793b8);
const float X0 = 39, X1 = 940, Y0 = 44.5f, Y1 = 290, YC = 167;

float x_de (double hz) { return X0 + (X1 - X0) * (float) (std::log10 (hz / 20) / 3); }

void Lineal::pintar (Lienzo& l)
{
	// Cristal oscuro: claro en el centro, bordes negros y trama muy fina
	static thread_local std::vector<uint32_t> hecho;
	static thread_local float escala = 0;
	if (escala == l.s && hecho.size () == l.px.size ()) l.px = hecho;
	else {
		l.rect (0, 0, 1028, 407, Pintura::funcion ([] (float x, float y) {
			auto suave = [] (float t) { t = std::clamp (t, 0.f, 1.f); return t * t * (3 - 2 * t); };
			const float dx = std::max (std::fabs (x - 500) - 360, 0.f) / 175, dy = y < 90 ? (90 - y) / 100 : y > 215 ? (y - 215) / 105 : 0;
			const float k = suave (1 - std::hypot (dx, dy));
			Color c = mezcla (mezcla (Color::hex (0x0e0f11), Color::hex (0x0a0d12), std::clamp ((y - 250) / 80, 0.f, 1.f)), Color::hex (0x262b2e), k);
			const float t = ((int) (x * 2) % 5 == 0 ? .012f : 0) + ((int) (y * 2) % 5 == 0 ? .012f : 0);
			const float n = t * k - .006f * k;
			return Color (c.r + n, c.g + n, c.b + n);
		}));
		for (int d = 10; d <= 10000; d *= 10) for (int m = 1; m < 10; m++) {
			const double f = d * m;
			if (f <= 20 || f >= 20000) continue;
			l.rect (x_de (f) - .4f, Y0 - 6, .9f, Y1 - Y0 + 8, Pintura::lineal (0, Y0 - 6, 0, Y1 + 2, { { 0, Color (1, 1, 1, .01f) }, { .15f, Color (1, 1, 1, .055f) }, { .8f, Color (1, 1, 1, .055f) }, { 1, Color (1, 1, 1, .02f) } }));
		}
		for (int k = 0; k < 7; k++) if (k != 3) l.rect (X0 - 4, Y0 + (Y1 - Y0) * k / 6 - .4f, X1 - X0 + 6, .9f, Color (1, 1, 1, .055f));
		hecho = l.px;
		escala = l.s;
	}
	const Filtros f = filtros (_sr);

	// Espectro
	const auto ahora = std::chrono::steady_clock::now ();
	const double seg = std::min (.5, std::chrono::duration<double> (ahora - _antes).count ());
	_antes = ahora;
	if (val (ANALIZA) > .5) {
		_esp.calcular (_sr, val (CAIDA), seg);
		Trazado t;
		std::vector<Punto> borde;
		t.mover (X0, Y1 + 8);
		bool hay = false;
		for (int p = 0; p < Espectro::P; p++) {
			const float x = X0 + (X1 - X0) * p / (Espectro::P - 1), y = std::clamp (Y0 - _esp.db[p] * (Y1 - Y0) / 60, Y0 - 8, Y1 + 8);
			t.linea (x, y);
			borde.push_back ({ x, y });
			hay |= y < Y1 + 7;
		}
		t.linea (X1, Y1 + 8);
		if (hay) {
			l.rellenar (t, Pintura::lineal (0, Y0, 0, Y1 + 8, { { 0, Color::hex (0x9fb4c8, .34f) }, { 1, Color::hex (0x6d8296, .12f) } }));
			l.trazar (borde, 1, Color::hex (0xa9bccd, .55f));
		}
	}
	// Curva
	Trazado c;
	std::vector<Punto> filo;
	c.mover (X0, YC);
	for (int i = 0; i <= 450; i++) {
		const float x = X0 + (X1 - X0) * i / 450, y = std::clamp (YC - (float) a_db (modulo (f, 20 * std::pow (1000., i / 450.), _sr)) * (Y1 - Y0) / 30, Y0 - 8.5f, Y1 + 8.5f);
		c.linea (x, y);
	}
	c.linea (X1, YC);
	l.rellenar (c, CURVA.alfa (.82f));
	l.rect (X0, YC - .6f, X1 - X0, 1.2f, Color::hex (0xaeb9c6, .75f));

	// Rótulos de los ejes
	struct M { const char* t; double f; float d; };
	for (const M& m : { M { "20", 20, 5.5f }, { "30", 30, 0 }, { "40", 40, 0 }, { "50", 50, 0 }, { "60", 60, -.5f }, { "80", 80, 0 }, { "100", 100, 0 }, { "200", 200, 0 }, { "300", 300, 0 }, { "400", 400, 0 }, { "500", 500, 0 }, { "800", 800, 0 }, { "1k", 1000, 0 }, { "2k", 2000, 0 }, { "3k", 3000, 0 }, { "4k", 4000, 0 }, { "6k", 6000, 0 }, { "8k", 8000, 0 }, { "10k", 10000, 0 }, { "20k", 20000, -8 } })
		l.texto (m.t, x_de (m.f) + m.d, YC + 14.8f, 11.2f, Color::hex (0xdfe5ec), Centro, .1f);
	const Color eje = Color::hex (0x7e8894), eje2 = Color::hex (0x59626d);
	for (int k = 0; k <= 12; k++) l.texto (std::to_string (5 * k), k < 2 ? 21 : 20, Y0 + (Y1 - Y0) * k / 12 + 4, 11, eje, Centro);
	for (int k = 0; k <= 6; k++) l.texto (std::to_string (std::abs (15 - 5 * k)), 962, Y0 + (Y1 - Y0) * k / 6 + 4, 11, eje2, Centro);
	for (float x : { 21.5f, 962.f }) { const Color q = x < 100 ? eje : eje2; l.rect (x - 4, 29.4f, 8, 1.1f, q); l.rect (x - .55f, 26, 1.1f, 8, q); l.rect (x - 2, 303, 4, 1.1f, q); }

	// Iconos y valores de cada banda
	for (int b = 0; b < 8; b++) {
		const float x = 76 + 118 * b, y = 18.5f;
		const bool on = val (4 * b) > .5;
		const Color k = on ? Color::hex (0x97abc4) : Color::hex (0x4f565e);
		if (b == 0 || b == 7) {
			const float d = b ? -1 : 1;
			l.trazar ({ { x - 12 * d, y + 7 }, { x - 2.5f * d, y - 3.4f }, { x + .5f * d, y - 5.8f }, { x + 3 * d, y - 6.8f }, { x + 9 * d, y - 6.8f } }, 1.25f, k);
		} else if (b == 1 || b == 6) {
			const float d = b == 1 ? 1 : -1, m = x + (b == 1 ? 0 : 0);
			for (float s : { -1.f, 1.f }) l.trazar ({ { m - 12.5f * d, y + 7 * s }, { m - 2.5f * d, y + 7 * s }, { m - .5f * d, y + 6 * s }, { m + 4.2f * d, y }, { m + 12.5f * d, y } }, 1.25f, k);
		} else {
			for (float s : { -1.f, 1.f }) l.trazar ({ { x - 14.5f, y }, { x - 7.5f, y }, { x - 5, y + 2 * s }, { x - 2.4f, y + 6.4f * s }, { x, y + 7.8f * s }, { x + 2.4f, y + 6.4f * s }, { x + 5, y + 2 * s }, { x + 7.5f, y }, { x + 14.5f, y } }, 1.25f, k);
		}
		zonas.push_back ({ Zona::Boton, 4 * b, x - 22, y - 13, 44, 27 });
		const float a = on ? 1 : .5f;
		auto par = [&] (std::string t, const char* u, float yy) {
			const float w = l.ancho (t, 13.4f), w2 = *u ? l.ancho (u, 10.6f) + 3 : 0, x0 = x - (w + w2) / 2;
			l.texto (t, x0, yy, 13.4f, LETRA.alfa (a));
			if (*u) l.texto (u, x0 + w + 3, yy, 10.6f, LETRA.alfa (.85f * a));
		};
		const auto& P = params ();
		const double hz = val (4 * b + FREC), g = val (4 * b + GAN);
		char t[32];
		snprintf (t, sizeof t, hz < 99.95 ? "%.1f" : "%.0f", hz);
		par (t, "Hz", 318.7f);
		if (b == 0 || b == 7) par (P[4 * b + GAN].texto (g, false), "dB/Oct", 339.7f);
		else { snprintf (t, sizeof t, std::fabs (g) < .05 ? "0.0" : "%+.1f", g); par (t, "dB", 339.7f); }
		par (P[4 * b + Q].texto (val (4 * b + Q), false), "", 360.7f);
		for (int j = 0; j < 3; j++) zonas.push_back ({ Zona::Vertical, 4 * b + FREC + j, x - 50, 304.f + 21 * j, 100, 20, 0, 260 });
	}
	// Cada banda encendida se arrastra en el dibujo: de lado la frecuencia, arriba y abajo la ganancia o la pendiente
	for (int b = 0; b < 8; b++) if (val (4 * b) > .5) {
		float x = x_de (val (4 * b + FREC)), a = X0, z = X1;
		for (int o = 0; o < 8; o++) if (o != b && val (4 * o) > .5) { // hasta medio camino de las vecinas
			const float x2 = x_de (val (4 * o + FREC));
			if (x2 < x || (x2 == x && o < b)) a = std::max (a, (x + x2) / 2); else z = std::min (z, (x + x2) / 2);
		}
		const bool corte = b == 0 || b == 7;
		zonas.push_back ({ Zona::Plano, 4 * b + FREC, a, Y0 - 6, std::max (z - a, 6.f), Y1 - Y0 + 12, 0, X1 - X0, 4 * b + (corte ? Q : GAN), corte ? 400 : (Y1 - Y0) * 48 / 30 });
	}
	// Ganancia general
	const float yg = YC - (float) val (MAESTRA) * (Y1 - Y0) / 30, xg = 994;
	l.rect (xg - .8f, Y0 - 2, 1.6f, Y1 - Y0 + 2, Color::hex (0x2e3236));
	for (float y : { Y0 - .5f, YC, Y1 - .5f }) for (float x : { xg - 16, xg + 10 }) l.rect (x, y - .5f, 6, 1.1f, Color::hex (0x5a5f64));
	l.circulo (xg, yg, 10, Color::hex (0x0f1113));
	l.circulo (xg, yg, 8.8f, Color::hex (0xa3a8ad));
	l.circulo (xg, yg, 6.7f, Color::hex (0x24282a));
	l.rect (xg - 9.5f, yg - .6f, 3.4f, 1.2f, Color::hex (0x0f1113)); l.rect (xg + 6.1f, yg - .6f, 3.4f, 1.2f, Color::hex (0x0f1113));
	l.circulo (xg, yg, .8f, Color::hex (0x6b7074));
	zonas.push_back ({ Zona::Vertical, MAESTRA, xg - 16, Y0 - 8, 32, Y1 - Y0 + 16, 0, Y1 - Y0 });
	l.texto ("Gain", 994, 315.6f, 13.2f, LETRA, Centro);
	{
		char t[32];
		const double g = val (MAESTRA);
		snprintf (t, sizeof t, std::fabs (g) < .05 ? "0.0" : "%+.1f", g);
		const float w = l.ancho (t, 13.4f), w2 = l.ancho ("dB", 10.6f), x0 = 990.5f - (w + w2 + 3) / 2;
		l.texto (t, x0, 339.7f, 13.4f, LETRA); l.texto ("dB", x0 + w + 3, 339.7f, 10.6f, LETRA.alfa (.85f));
		zonas.push_back ({ Zona::Vertical, MAESTRA, 965, 325, 55, 20, 0, 260 });
	}
	// Botones
	auto boton = [&] (float x, float w, bool on) { l.redondo (x, 372, w, 27, 1.5f, on ? Pintura::lineal (0, 372, 0, 399, { { 0, Color::hex (0x2a3340) }, { 1, Color::hex (0x222a35) } }) : Pintura (Color::hex (0x171b21))); };
	const bool an = val (ANALIZA) > .5, qc = val (ACOPLA) > .5;
	boton (37, 100, an);
	l.texto ("Analyzer", 47.5f, 390.6f, 13.4f, an ? VIVA : LETRA.alfa (.7f), Izq, .1f);
	l.redondo (105, 377.5f, 27, 13, 1.5f, Color::hex (0x161b22));
	l.texto (val (POSICION) > .5 ? "POST" : "PRE", 118.5f, 387.4f, 8.6f, an ? VIVA : LETRA.alfa (.7f), Centro, .1f);
	zonas.push_back ({ Zona::Boton, ANALIZA, 37, 372, 66, 27 });
	zonas.push_back ({ Zona::Boton, POSICION, 103, 372, 34, 27 });
	boton (143, 77, qc);
	l.texto ("Q-Couple", 181.5f, 390.6f, 13.4f, qc ? VIVA : LETRA.alfa (.7f), Centro, .1f);
	zonas.push_back ({ Zona::Boton, ACOPLA, 143, 372, 77, 27 });
	l.texto ("Processing:", 234, 390.6f, 13.4f, Color::hex (0x6f7985));
	l.redondo (313, 372, 108, 27, 1.5f, Color::hex (0x1f262f));
	l.texto (params ()[PROCESO].texto (val (PROCESO)), 320.5f, 390.6f, 13.4f, Color::hex (0x7f8b99));
	l.trazar ({ { 407, 383.4f }, { 409.6f, 380.8f }, { 412.2f, 383.4f } }, 1, Color::hex (0x7f8b99));
	l.trazar ({ { 407, 388 }, { 409.6f, 390.6f }, { 412.2f, 388 } }, 1, Color::hex (0x7f8b99));
	zonas.push_back ({ Zona::Menu, PROCESO, 313, 372, 108, 27 });
}

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Lineal> (); }
