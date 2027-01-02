// Ecualizador de salida de seis bandas con su gráfica, el de ChromaVerb y Space Designer.
#pragma once
#include "dsp.hpp"
#include "efecto.hpp"

namespace ol {

/** Campana, estante o corte en pequeño: 0 pasa-altos, 1 estante bajo, 2 campana, 3 estante alto, 4 pasa-bajos. */
inline void icono_eq (Lienzo& l, int clase, float x, float y, float s, Color c)
{
	auto T = [&] (std::vector<Punto> v) { for (Punto& p : v) { p.x = x + s * p.x; p.y = y + s * p.y; } l.trazar (v, 1.1f, c); };
	const float d = clase == 3 || clase == 4 ? -1 : 1;
	if (clase == 0 || clase == 4) T ({ { -10.5f * d, 7.5f }, { -1.5f * d, -1.5f }, { 2.5f * d, -5.2f }, { 5.5f * d, -6.6f }, { 10.5f * d, -7 } });
	else if (clase == 2) for (float k : { -1.f, 1.f }) T ({ { -15, 0 }, { -8.5f, 0 }, { -6, 1.3f * k }, { -3, 5.8f * k }, { 0, 7.8f * k }, { 3, 5.8f * k }, { 6, 1.3f * k }, { 8.5f, 0 }, { 15, 0 } });
	else for (float k : { -1.f, 1.f }) T ({ { -12.5f * d, 7 * k }, { -2.5f * d, 7 * k }, { .3f * d, 5.8f * k }, { 5 * d, 0 }, { 12.5f * d, 0 } });
}

class EqSalida {
public:
	static constexpr float X0 = 70, X1 = 959.5f;
	static constexpr uint32_t GRIS_EJE = 0x5c6168;
	struct Sitio { float icono, cero, px, arriba, abajo, ejes, lectura; }; // alturas de cada cosa en la ventana

	/** banda: primer parámetro de las seis bandas; on: el del encendido; z: primera de sus 12 zonas. */
	EqSalida (Efecto& e, int banda, int on, int z, Sitio s) : _e (e), _b (banda), _on (on), _z (z), _s (s) {}

	static void params (std::vector<Param>& v)
	{
		static const char* const B[6][4] = { { "Low Cut On", "Low Cut Frequency", "Low Cut Slope", "Low Cut Q" }, { "Low Shelf On", "Low Shelf Frequency", "Low Shelf Gain", "Low Shelf Q" }, { "Peak 1 On", "Peak 1 Frequency", "Peak 1 Gain", "Peak 1 Q" }, { "Peak 2 On", "Peak 2 Frequency", "Peak 2 Gain", "Peak 2 Q" }, { "High Shelf On", "High Shelf Frequency", "High Shelf Gain", "High Shelf Q" }, { "High Cut On", "High Cut Frequency", "High Cut Slope", "High Cut Q" } };
		static const double H[6] = { 20, 200, 500, 2000, 5000, 12000 }, Q[6] = { .71, 1, .6, .6, 1, .71 };
		for (int i = 0; i < 6; i++) {
			const bool corte = i == 0 || i == 5, estante = i == 1 || i == 4;
			v.push_back ({ B[i][0], "", 0, 1, corte ? 0. : 1., Escala::Pasos, 0, { "Off", "On" } });
			v.push_back ({ B[i][1], "Hz", 20, 20000, H[i], Escala::Log, 0 });
			if (corte) v.push_back ({ B[i][2], "dB/Oct", 0, 1, 1, Escala::Pasos, 0, { "6", "12" } });
			else v.push_back ({ B[i][2], "dB", -24, 24, 0, Escala::Lineal, 1 });
			v.push_back ({ B[i][3], "", .1, estante ? 2. : 10., Q[i], Escala::Log, 2 });
		}
	}
	void limpiar () { for (auto& b : _eq) b.limpiar (); _pa.limpiar (); _pb.limpiar (); }
	/** Una vez por bloque. Falso si está apagado. */
	bool listo (double sr) { if (_e.val (_on) < .5) return false; filtros (_eq, _pa, _pb, sr); return true; }
	double tic (double x, int c) { x = _pa.tic (x, c); for (auto& f : _eq) x = f.tic (x, c); return _pb.tic (x, c); }
	void pintar (Lienzo& l, double sr);
	bool raton (int z, int fase, float x, float y, bool mayus);
	void sin_elegir () { _banda = -1; }
	/** La línea de abajo con los tres valores de un nudo. */
	void lectura (Lienzo& l, int clase, const std::string& segundo, int pf, int pg, int pq, Color c);

	static float x_de (double f) { return X0 + (X1 - X0) * (float) (std::log (f / 20) / std::log (1000.)); }
	static double f_de (float x) { return 20 * std::pow (1000., std::clamp ((x - X0) / (X1 - X0), 0.f, 1.f)); }

private:
	Efecto& _e;
	int _b, _on, _z, _banda = -1;
	Sitio _s;
	Biquad _eq[4];
	Corte _pa, _pb;
	float _rx = 0, _ry = 0;
	double _rf = 0, _rv = 0;

	double v (int i, int q) const { return _e.val (_b + 4 * i + q); }
	static int orden (double s) { return s < .5 ? 1 : 2; }
	void filtros (Biquad* b, Corte& pa, Corte& pb, double sr) const
	{
		if (v (0, 0) > .5) pa.pon (true, v (0, 1), orden (v (0, 2)), v (0, 3), sr); else pa.n = 0;
		if (v (5, 0) > .5) pb.pon (false, v (5, 1), orden (v (5, 2)), v (5, 3), sr); else pb.n = 0;
		for (int i = 1; i < 5; i++) {
			const double f = v (i, 1), g = v (i, 2), q = v (i, 3);
			if (v (i, 0) < .5) b[i - 1].nada ();
			else if (i == 1) b[0].estante_bajo (f, q_estante (q, g), g, sr);
			else if (i == 4) b[3].estante_alto (f, q_estante (q, g), g, sr);
			else b[i - 1].campana (f, q_campana (q, g, f, sr), g, sr);
		}
	}
};

inline void EqSalida::lectura (Lienzo& l, int clase, const std::string& segundo, int pf, int pg, int pq, Color c)
{
	const Color gris = Color::hex (0x777b80);
	icono_eq (l, clase, 307, _s.lectura - 4.3f, .78f, gris);
	char t[32];
	auto dato = [&] (const char* n, const std::string& v, float x, float xv, int p) {
		l.texto (n, x, _s.lectura, 15, gris);
		l.texto (v, xv, _s.lectura, 15, c);
		_e.zonas.push_back ({ Zona::Vertical, p, x, _s.lectura - 17, xv - x + 62, 24, 0, 260 });
	};
	snprintf (t, sizeof t, "%.0f Hz", _e.val (pf));
	dato ("Frequency:", t, 334, 415, pf);
	const float a = l.ancho (segundo, 15);
	dato ((segundo + ":").c_str (), _e.params ()[pg].texto (_e.val (pg)), 503.5f, 503.5f + a + 9, pg);
	dato ("Q:", _e.params ()[pq].texto (_e.val (pq)), 639.5f, 661, pq);
}

inline void ejes_x (Lienzo& l, float y0, float y1, float yt)
{
	for (int d = 10; d <= 10000; d *= 10) for (int m = 1; m < 10; m++) {
		const double f = d * m;
		if (f < 20 || f > 20000) continue;
		l.rect (EqSalida::x_de (f) - .5f, y0, 1, y1 - y0, Pintura::lineal (0, y0, 0, y1, { { 0, Color (1, 1, 1, .01f) }, { .12f, Color (1, 1, 1, .05f) }, { .9f, Color (1, 1, 1, .05f) }, { 1, Color (1, 1, 1, .01f) } }));
	}
	l.rect (EqSalida::x_de (20000) - .5f, y0, 1, y1 - y0, Color (1, 1, 1, .03f));
	struct M { const char* t; double f; };
	for (const M& m : { M { "20", 20 }, { "30", 30 }, { "40", 40 }, { "50", 50 }, { "60", 60 }, { "80", 80 }, { "100", 100 }, { "200", 200 }, { "300", 300 }, { "400", 400 }, { "600", 600 }, { "800", 800 }, { "1k", 1000 }, { "2k", 2000 }, { "3k", 3000 }, { "4k", 4000 }, { "6k", 6000 }, { "8k", 8000 }, { "10k", 10000 }, { "20k", 20000 } })
		l.texto (m.t, EqSalida::x_de (m.f), yt, 11, Color::hex (EqSalida::GRIS_EJE), Centro);
}

constexpr uint32_t COLOR_BANDA[6] = { 0xd23b2c, 0xd98a30, 0x52c43c, 0x56b4ea, 0x9478cf, 0xd42c8c };

inline void EqSalida::pintar (Lienzo& l, double sr)
{
	const Color eje = Color::hex (GRIS_EJE);
	const bool on = _e.val (_on) > .5;
	ejes_x (l, _s.arriba, _s.abajo + .5f, _s.ejes);
	for (int d = 24; d >= -24; d -= d > 12 || d <= -12 ? 4 : 4) {
		const float y = _s.cero - _s.px * d;
		if (d) l.rect (X0 - 15, y - .5f, X1 - X0 + 31, 1, Color (1, 1, 1, .045f));
		char t[8];
		snprintf (t, sizeof t, d > 0 ? (d < 10 ? "+ %d" : "+%d") : d < 0 && d > -10 ? "- %d" : "%d", d < 0 && d > -10 ? -d : d);
		l.texto (t, 36.5f, y + 4, 11, eje, Centro);
		l.texto (t, 990.5f, y + 4, 11, eje, Centro);
	}
	for (float x : { 37.f, 991.f }) { l.texto ("+", x, _s.arriba - .5f, 11, eje, Centro); l.texto ("–", x, _s.ejes - 2, 11, eje, Centro); }
	// curvas
	if (on) {
		Biquad b[4];
		Corte pa, pb;
		filtros (b, pa, pb, sr);
		const int P = 222;
		std::vector<Punto> s[7];
		for (int p = 0; p <= P; p++) {
			const float x = X0 + (X1 - X0) * p / P;
			const double f = std::min (20 * std::pow (1000., p / (double) P), .49 * sr);
			double t = 0;
			for (int i = 0; i < 6; i++) {
				const double d = a_db (i == 0 ? pa.ganancia (f, sr) : i == 5 ? pb.ganancia (f, sr) : b[i - 1].ganancia (f, sr));
				t += d;
				s[i].push_back ({ x, std::clamp (_s.cero - _s.px * (float) d, _s.arriba, _s.abajo) });
			}
			s[6].push_back ({ x, std::clamp (_s.cero - _s.px * (float) t, _s.arriba, _s.abajo) });
		}
		auto relleno = [&] (const std::vector<Punto>& w, Color c) {
			Trazado t;
			t.mover (X0, _s.cero);
			for (const Punto& p : w) t.linea (p.x, p.y);
			t.linea (X1, _s.cero);
			l.rellenar (t, c);
		};
		for (int i = 0; i < 6; i++) if (v (i, 0) > .5) relleno (s[i], Color::hex (COLOR_BANDA[i], .17f));
		bool alguna = false;
		for (const Punto& p : s[6]) alguna |= std::fabs (p.y - _s.cero) > .3f;
		if (alguna) {
			Trazado t;
			t.mover (X0, _s.cero);
			for (const Punto& p : s[6]) t.linea (p.x, p.y);
			t.linea (X1, _s.cero);
			l.rellenar (t, Pintura::lineal (X0, 0, X1, 0, { { 0, Color::hex (0x85869e, .9f) }, { .35f, Color::hex (0x7b93a8, .9f) }, { .5f, Color::hex (0x74a29b, .9f) }, { .7f, Color::hex (0x6b92c0, .9f) }, { 1, Color::hex (0x7584b4, .9f) } }));
			l.trazar (s[6], 1, Color::hex (0xaab8cd, .8f));
			for (int i = 3; i < 6; i++) if (v (i, 0) > .5 && i != 3) relleno (s[i], Color::hex (COLOR_BANDA[i], .1f));
		}
		if (_banda >= 0 && v (_banda, 0) > .5) {
			const float x = x_de (v (_banda, 1));
			const Color c = Color::hex (COLOR_BANDA[_banda]);
			l.rect (std::max (x - 80, X0), _s.arriba, std::min (x + 80, X1) - std::max (x - 80, X0), 292, c.alfa (.1f));
			relleno (s[_banda], c.alfa (.4f));
			l.trazar (s[_banda], 2, c);
		}
	}
	l.rect (X0, _s.cero - .6f, X1 - X0, 1.2f, Color::hex (on ? 0x8a93a2 : 0x50545a, on ? .5f : 1.f));
	for (int i = 0; i < 6; i++) if (v (i, 0) > .5) {
		const float x = x_de (v (i, 1));
		const bool este = on && i == _banda;
		l.circulo (x, _s.cero, 5.4f, on ? Color::hex (COLOR_BANDA[i], este ? 1 : .5f) : Color::hex (0x50545a));
		if (!on) continue;
		float a = X0, z = X1;
		for (int o = 0; o < 6; o++) if (o != i && v (o, 0) > .5) { const float x2 = x_de (v (o, 1)); if (x2 < x || (x2 == x && o < i)) a = std::max (a, (x + x2) / 2); else z = std::min (z, (x + x2) / 2); }
		_e.zonas.push_back ({ Zona::Raton, _z + i, a, _s.arriba, std::max (z - a, 8.f), _s.abajo - _s.arriba });
	}
	static const float X[6] = { 94, 250.5f, 427, 594.5f, 760, 918 };
	static const int C[6] = { 0, 1, 2, 2, 3, 4 };
	for (int i = 0; i < 6; i++) {
		const bool si = v (i, 0) > .5;
		if (on && i == _banda && si) l.redondo (X[i] - 23, _s.icono - 14.5f, 46, 29, 1.5f, Color::hex (COLOR_BANDA[i], .28f));
		icono_eq (l, C[i], X[i], _s.icono, 1, si ? Color::hex (COLOR_BANDA[i]) : Color::hex (0x75787c));
		_e.zonas.push_back ({ Zona::Raton, _z + 6 + i, X[i] - 23, _s.icono - 14.5f, 46, 29 });
	}
	if (on && _banda >= 0 && v (_banda, 0) > .5) lectura (l, C[_banda], C[_banda] == 0 || C[_banda] == 4 ? "Slope" : "Gain", _b + 4 * _banda + 1, _b + 4 * _banda + 2, _b + 4 * _banda + 3, Color::hex (COLOR_BANDA[_banda]));
}

inline bool EqSalida::raton (int z, int fase, float x, float y, bool mayus)
{
	if (z < _z || z >= _z + 12) return false;
	if (z >= _z + 6) {
		if (fase) return true;
		const int i = z - _z - 6, p = _b + 4 * i;
		_e.mandar.push_back ({ p, _e.val (p) > .5 ? 0. : 1. });
		_banda = _e.val (p) > .5 ? -1 : i;
		return true;
	}
	const int i = z - _z, pf = _b + 4 * i + 1, pg = pf + 1;
	const Param& P = _e.params ()[pg];
	if (fase == 0) {
		_banda = i;
		_rx = x; _ry = y;
		_rf = x_de (_e.val (pf)); _rv = P.escala == Escala::Pasos ? P.a_normal (_e.val (pg)) : _e.val (pg);
		_e.cambios++;
	}
	if (fase != 1) return true;
	const float d = mayus ? .2f : 1;
	_e.mandar.push_back ({ pf, std::round (f_de ((float) _rf + (x - _rx) * d)) });
	const double s = (_ry - y) * d;
	_e.mandar.push_back ({ pg, P.escala == Escala::Pasos ? P.a_valor (_rv + s / 250) : std::clamp (_rv + s / _s.px, P.min, P.max) });
	return true;
}

} // namespace ol
