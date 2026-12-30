// DeEsser 2: baja una banda, o todo, cuando los agudos elegidos pasan del umbral.
#include "nucleo/piezas.hpp"
using namespace ol;

namespace {

enum { UMBRAL, MAXIMO, FREC, MODO, ANCHO, FILTRO, SOLO };

class DeEsser final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "DeEsser 2", "Fx|Dynamics", { 0x4f4c4551, 0x44654573, 0x73657232, 0x00000001 }, 551, 252, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Threshold", "dB", -60, 0, -9.5, Escala::Lineal, 1 },
			{ "Max Reduction", "dB", 0, 25, 20, Escala::Lineal, 1 },
			{ "Frequency", "Hz", 1200, 12000, 7001, Escala::Log, 0 },
			{ "Mode", "", 0, 1, 0, Escala::Pasos, 0, { "Relative", "Absolute" } },
			{ "Range", "", 0, 1, 0, Escala::Pasos, 0, { "Split", "Wide" } },
			{ "Filter", "", 0, 1, 1, Escala::Pasos, 0, { "Low Pass", "Peak" } },
			{ "Filter Solo", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; limpiar (); }
	void limpiar () override { _f.limpiar (); _b.limpiar (); _h = _e = 0; det.limpiar (); red.limpiar (); }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		if (val (FILTRO) > .5) _f.paso_banda (val (FREC), 1, _sr);
		else { _f.paso_alto (val (FREC), .71, _sr); _b.paso_bajo (val (FREC), .71, _sr); }
		if (val (FILTRO) > .5) _b.paso_banda (val (FREC), 1, _sr);
		const double k = std::exp (-std::log (10.) / (.08 * _sr)), u = val (UMBRAL), M = val (MAXIMO);
		const bool abs = val (MODO) > .5, todo = val (ANCHO) > .5, solo = val (SOLO) > .5, pico = val (FILTRO) > .5;
		float pd = -200, pr = 0;
		for (int i = 0; i < n; i++) {
			// se mide y se escucha la suma de los dos canales
			const double s = (double) in[0][i] + in[1][i], h = _f.tic (s, 0);
			_h = h * h + (_h - h * h) * k;
			_e = s * s + (_e - s * s) * k;
			const double d = abs ? 10 * std::log10 (_h + 1e-20) : _e > 1e-14 ? 10 * std::log10 (_h / _e + 1e-20) : -200;
			const double r = std::clamp (d - u, 0., M), g = db (-r);
			pd = std::max (pd, (float) d); pr = std::max (pr, (float) r);
			for (int c = 0; c < 2; c++) {
				const double x = in[c][i], b = _b.tic (x, c);
				out[c][i] = (float) (solo ? h : todo ? x * g : pico ? x + (g - 1) * b : g * x + (1 - g) * b);
			}
		}
		det.mete ((float) db (pd), n, _sr);
		red.mete ((float) (1 - db (-pr)), n, _sr);
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 182, 0, 369, 252);
		static const std::vector<std::pair<const char*, float>> D = { { "+6", 6 }, { "+3", 3 }, { "0", 0 }, { "-3", -3 }, { "-6", -6 }, { "-9", -9 }, { "-12", -12 }, { "-16", -16 }, { "-20", -20 }, { "-24", -24 }, { "-30", -30 }, { "-40", -40 }, { "-50", -50 }, { "-60", -60 } };
		static const std::vector<std::pair<const char*, float>> R = { { "0", 0 }, { "1", 1 }, { "2", 2 }, { "3", 3 }, { "4", 4 }, { "5", 5 }, { "6", 6 }, { "7", 7 }, { "8", 8 }, { "9", 9 }, { "12", 12 }, { "15", 15 }, { "20", 20 }, { "25", 25 } };
		const float d = det.db (), r = -20 * std::log10 (std::max (1 - red.v.load (), 1e-3f));
		const Columna a = { "DETECTION", 45, 31, 38, D, 2, { d, 0 }, false, false }, b = { "REDUCTION", 129, 116, 38, R, 0, { r, 0 }, false, true };
		medidores (l, 182, 252, { a, b });
		const Color az = Color::hex (0x7cc6f3);
		char t[16];
		if (d > -60) snprintf (t, sizeof t, "%.1f", d); else snprintf (t, sizeof t, "-\u221e");
		l.texto (t, 55, 41.5f, 8.6f, az, Centro);
		snprintf (t, sizeof t, "%.1f", r); l.texto (t, 140, 41.5f, 8.6f, az, Centro);
		marca (l, a, (float) val (UMBRAL), UMBRAL, false);
		marca (l, b, (float) val (MAXIMO), MAXIMO, true);
		perilla (*this, l, UMBRAL, { 254, 83, 27, "Threshold", "-60", "0" });
		perilla (*this, l, MAXIMO, { 365, 83, 27, "Max Reduction", "0", "25" });
		perilla (*this, l, FREC, { 479, 83, 27, "Frequency", "1200", "12k" });
		l.texto ("Mode", 253, 152, 11.9f, GRIS, Centro);
		menu (*this, l, MODO, 253, 170);
		l.texto ("Range", 254, 206, 11.9f, GRIS, Centro);
		segmentos (*this, l, ANCHO, 202, 212, 104, 21, 11.9f, { { "Split", 0 }, { "Wide", 1 } });
		l.texto ("Filter", 365, 206, 11.9f, GRIS, Centro);
		segmentos (*this, l, FILTRO, 337, 212, 55, 21, 11.9f, { { "", 0 }, { "", 1 } });
		const bool pico = val (FILTRO) > .5;
		const Color on = VERDE, off = Color::hex (0xaeb9c4);
		l.trazar ({ { 343, 219 }, { 350, 219 }, { 355, 226 }, { 360, 226 } }, 1.2f, pico ? off : on);
		l.linea (351, 219, 360, 219, 1, pico ? off : on);
		l.trazar ({ { 370, 219 }, { 374, 219 }, { 378.5f, 226 }, { 383, 219 }, { 387, 219 } }, 1.2f, pico ? on : off);
		l.linea (375, 219, 382, 219, 1, pico ? on : off);
		l.texto ("Filter Solo", 479, 206, 11.9f, GRIS, Centro);
		si_no (*this, l, SOLO, 478, 222.5f);
	}

private:
	double _sr = 48000, _h = 0, _e = 0;
	Biquad _f, _b; // el que mide y el que corta
	Medidor det, red;

	/** Raya azul arrastrable sobre el medidor, con su cifra. */
	void marca (Lienzo& l, const Columna& c, float v, int i, bool invertida)
	{
		const float y = en_escala (c, v, 58, 233), x = c.xe + 7;
		const Color az = Color::hex (0x7cc6f3);
		l.trazar ({ { x, y - 3 }, { x + 4, y }, { x, y + 3 } }, 1, az);
		l.rect (x + 4, y - .5f, 32, 1, az);
		l.texto (params ()[i].texto (v, false), x + 38, y + 3, 8.8f, az);
		zonas.push_back ({ Zona::Vertical, i, x - 4, y - 6, 60, 12, 0, invertida ? -175.f : 175.f });
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<DeEsser> (); }
