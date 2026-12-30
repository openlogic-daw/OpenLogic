// Tape Delay: eco de cinta con saturación, separación, difusión, vaivén y temblor.
#include "nucleo/ecos_vista.hpp"
using namespace ol;

namespace {

enum { REPITE, ALTO, BAJO, SINCRO, NOTA, DESVIO, MS, SUAVIZA, TEMBLOR_HZ, TEMBLOR, LFO_HZ, LFO, CONGELA, UMBRAL, SEPARA, DIFUSO, SECO, ECO };

class Tape final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Tape Delay", "Fx|Delay", { 0x4f4c444c, 0x54617065, 0x44656c61, 0x79200001 }, 772, 502, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> si = { "Off", "On" };
		static const std::vector<Param> p = {
			{ "Feedback", "%", 0, 200, 60, Escala::Lineal, 0 },
			{ "High Cut", "Hz", 20, 20000, 3900, Escala::Log, 0 },
			{ "Low Cut", "Hz", 20, 20000, 390, Escala::Log, 0 },
			{ "Tempo Sync", "", 0, 1, 1, Escala::Pasos, 0, si },
			{ "Note", "", 0, 16, 8, Escala::Pasos, 0, nombres_nota () },
			{ "Deviation", "%", -34, 50, 0, Escala::Lineal, 2 },
			{ "Delay Time", "ms", 0, 5000, 500, Escala::Lineal, 1 },
			{ "Smoothing", "ms", 0, 1000, 40, Escala::Lineal, 0 },
			{ "Flutter Rate", "Hz", 0, 10, 0, Escala::Lineal, 1, {}, 1.72 },
			{ "Flutter Intensity", "%", 0, 100, 0, Escala::Lineal, 0 },
			{ "LFO Rate", "Hz", 0, 10, .2, Escala::Lineal, 2, {}, 1.72 },
			{ "LFO Intensity", "%", 0, 100, 0, Escala::Lineal, 0 },
			{ "Freeze", "", 0, 1, 0, Escala::Pasos, 0, si },
			{ "Clip Threshold", "dB", -20, 20, 0, Escala::Lineal, 1 },
			{ "Spread", "", -100, 100, 0, Escala::Lineal, 0 },
			{ "Tape Head Mode", "", 0, 1, 0, Escala::Pasos, 0, { "Clean", "Diffuse" } },
			{ "Dry", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Wet", "%", 0, 100, 50, Escala::Lineal, 0 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; _c.preparar (sr); }
	void limpiar () override { _c.limpiar (); }
	double cola () const override { return val (CONGELA) > .5 ? 3600 : 30; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		Cinta::Mandos m {};
		m.muestras = std::ceil (ms () * _sr / 1000 - 1e-6); // muestras enteras
		m.realimentacion = val (REPITE) / 150; // el recorte sube 1,5 y aquí se descuenta
		m.hc = val (ALTO);
		m.lc = val (BAJO);
		m.umbral_db = val (UMBRAL);
		m.separacion = val (SEPARA);
		m.suavizado = val (SUAVIZA);
		m.seco = val (SECO) / 100;
		m.eco = val (ECO) / 100;
		m.lfo_hz = val (LFO_HZ);
		m.lfo = val (LFO) / 100;
		m.temblor_hz = val (TEMBLOR_HZ);
		m.temblor = val (TEMBLOR) / 100;
		m.difuso = val (DIFUSO) > .5;
		m.congela = val (CONGELA) > .5;
		_c.procesar (in, out, n, m);
	}
	void pintar (Lienzo& l) override
	{
		const bool sinc = val (SINCRO) > .5;
		fondo_azul (l, 0, 0, 772, 502);
		raya (l, 312, 9, 1, 302);
		raya (l, 575, 9, 1, 486);
		raya (l, 8, 312, 566, 1);
		raya (l, 576, 241, 190, 1);

		titular (l, "DELAY", 157, 27);
		l.texto ("Tempo Sync", 60.5f, 69, 11.4f, GRIS, Centro);
		boton_nota (*this, l, SINCRO, 60.5f, 85);
		l.texto ("Delay Time", 157, 69, 11.4f, GRIS, Centro);
		char t[16];
		snprintf (t, sizeof t, "%.1f", ms ());
		cifra (l, t, "ms", 157, 85, 14.5f, sinc ? Color::hex (0x5b6b7f) : VERDE);
		if (sinc) corona (l, 157.5f, 147, 33, { { 2, 0 }, { 5, 1 }, { 8, 2 }, { 11, 3 }, { 14, 4 } }, 17, 120, 18.75f);
		perilla_tiempo (*this, l, 157.5f, 147, 33, sinc ? NOTA : MS, PI_F * 2 / 3, sinc ? angulo_nota ((int) val (NOTA), val (DESVIO), 120, 18.75f) : PI_F * (2 / 3.f + 5 / 3.f * (float) (val (MS) / 5000)));
		boton_a (*this, l, ": 2", 134, 203, 27, 20, sinc ? NOTA : MS, sinc ? salto (-3) : val (MS) / 2);
		boton_a (*this, l, "x 2", 182.5f, 203, 27, 20, sinc ? NOTA : MS, sinc ? salto (3) : val (MS) * 2);
		l.texto ("Note", 249.5f, 69, 11.4f, GRIS.alfa (sinc ? 1 : .55f), Centro);
		menu (*this, l, NOTA, 249.5f, 86, 14.5f, Centro, sinc ? 1 : .35f);
		valor (*this, l, DESVIO, "Deviation", 250, 136, sinc ? 1 : .4f);
		largo (l);

		titular (l, "CHARACTER", 442.5f, 27);
		perilla (*this, l, UMBRAL, { 389.5f, 121, 25.5f, "Clip Threshold", "-20", "20", 14.5f, 1, .5 });
		perilla (*this, l, SEPARA, { 497, 121, 25.5f, "Spread", "", "", 14.5f, 1, .5 });
		l.texto ("Tape Head Mode", 443.5f, 187, 11.4f, GRIS, Centro);
		segmentos (*this, l, DIFUSO, 383.5f, 193, 118.5f, 21, 11.4f, { { "Clean", 0 }, { "Diffuse", 1 } });
		cortes (*this, l, BAJO, ALTO, 366, 272, 155, 364, 524.5f);

		titular (l, "FEEDBACK", 672.5f, 27);
		perilla (*this, l, REPITE, { 672, 121, 25.5f, "Feedback" });
		l.texto ("Freeze", 672.5f, 187, 11.4f, GRIS, Centro);
		si_no (*this, l, CONGELA, 673, 203.5f);

		titular (l, "MODULATION", 288, 340);
		perilla (*this, l, LFO_HZ, { 107, 428, 25.5f, "LFO Rate", "0", "10" });
		perilla (*this, l, LFO, { 209, 428, 25.5f, "LFO Intensity" });
		perilla (*this, l, TEMBLOR_HZ, { 369.5f, 428, 25.5f, "Flutter Rate", "0", "10" });
		perilla (*this, l, TEMBLOR, { 470, 428, 25.5f, "Flutter Intensity" });

		titular (l, "OUTPUT", 672.5f, 269);
		barra (*this, l, SECO, "Dry", 636, 339, 470);
		barra (*this, l, ECO, "Wet", 711, 339, 470);
	}

private:
	double _sr = 48000;
	Cinta _c;

	int salto (int d) const { const int n = (int) val (NOTA); return n + d < 0 || n + d > 16 ? n : n + d; }
	double ms () const { return val (SINCRO) > .5 ? std::min (negras ((int) val (NOTA)) * 60000 / tempo * (1 + val (DESVIO) / 100), 18000.) : val (MS); }
	/** Smoothing: título a la izquierda y valor a la derecha. */
	void largo (Lienzo& l)
	{
		const Param& p = params ()[SUAVIZA];
		const float x = 84.5f, w = 152, y = 272, X = x + 3 + (w - 3) * (float) p.a_normal (val (SUAVIZA));
		l.texto ("Smoothing", x - .5f, y - 14.5f, 11.4f, GRIS);
		cifra (l, p.texto (val (SUAVIZA), false), "ms", x + w + 1, y - 15, 14.5f, VERDE, Der);
		l.rect (x, y - 1, w, 2, Color (0, 0, 0, .85f));
		l.rect (x, y - 1.8f, X - x, 3.6f, VERDE);
		pomo_v (l, X, y);
		zonas.push_back ({ Zona::Horizontal, SUAVIZA, x - 8, y - 12, w + 16, 24, 0, w - 3 });
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Tape> (); }
