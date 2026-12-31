// Phaser: de 4 a 12 pasatodos que barren entre un suelo y un techo, con vuelta filtrada.
#include "nucleo/ecos_vista.hpp"
#include "nucleo/fases.hpp"
using namespace ol;

namespace {

enum { ETAPAS, TECHO, SUELO, BARRIDO, RITMO1, ATADO1, NOTA1, RITMO2, ATADO2, NOTA2, ENTRE, FASE, VUELTA, TIBIO, FILTRO, GRAVES, AGUDOS, MEZCLA };

class Phaser final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Phaser", "Fx|Modulation", { 0x4f4c5068, 0x50686173, 0x65722020, 0x20200001 }, 772, 251, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Stages", "", 4, 12, 6, Escala::Lineal, 0 },
			{ "Ceiling", "Hz", 20, 20000, 10000, Escala::Log, 0 },
			{ "Floor", "Hz", 20, 20000, 40, Escala::Log, 0 },
			{ "Sweep Mode", "", 0, 1, 0, Escala::Pasos, 0, { "Squared", "Exp" } },
			{ "Rate 1", "Hz", 0, 10, 0, Escala::Lineal, 2, {}, 1, { 0, 1, 10 } },
			{ "Sync 1", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Synced Rate 1", "", 0, Notas::N - 1, 13, Escala::Pasos, 0, Notas::nombres () },
			{ "Rate 2", "Hz", 0, 10, 0, Escala::Lineal, 2, {}, 1, { 0, 1, 10 } },
			{ "Sync 2", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Synced Rate 2", "", 0, Notas::N - 1, 13, Escala::Pasos, 0, Notas::nombres () },
			{ "LFO Mix", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Phase", "°", -180, 180, 0, Escala::Lineal, 0 },
			{ "Feedback", "%", 0, 100, 0, Escala::Lineal, 0 },
			{ "Warmth", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Filter", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Low Cut", "Hz", 20, 2000, 20, Escala::Log, 0 },
			{ "High Cut", "Hz", 20, 20000, 20000, Escala::Log, 0 },
			{ "Mix", "%", -100, 100, 50, Escala::Lineal, 0 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; _f.preparar (sr); }
	void limpiar () override { _f.limpiar (); }
	double cola () const override { return val (VUELTA) > 90 ? 2 : .5; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		auto pon_ritmo = [&] (Sierra256& s, int r, int atado, int nota) { if (val (atado) > .5) s.atado (Notas::negras ((int) val (nota)), *this, _sr); else s.libre (val (r), _sr); };
		pon_ritmo (_f.a, RITMO1, ATADO1, NOTA1);
		pon_ritmo (_f.b, RITMO2, ATADO2, NOTA2);
		_f.procesar (in, out, n, { val (SUELO), val (TECHO), val (VUELTA) / 100, val (MEZCLA) / 100, val (ENTRE) / 100, val (FASE), val (AGUDOS), val (GRAVES), (int) std::lround (val (ETAPAS)), val (BARRIDO) > .5, val (TIBIO) > .5, val (FILTRO) > .5 });
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 0, 0, 772, 251);
		titular (l, "SWEEP", 89, 27); titular (l, "LFO", 325, 27); titular (l, "FEEDBACK", 580, 27); titular (l, "OUT", 732, 27);
		for (float x : { 178.5f, 466.5f, 694.5f }) raya (l, x, 10, 1, 230);

		// Barrido
		const float R = 34.6f;
		mando (l, ETAPAS, 51.5f, 121, "Stages", "4", "12");
		for (int k = 0; k < 9; k++) { const float a = PI_F * (2 / 3.f + 5 / 3.f * k / 8); if (k && k < 8) l.circulo (51.5f + R * std::cos (a), 121 + R * std::sin (a), .9f, CLARO); }
		const Param& hz = params ()[TECHO];
		const float x = 140, y0 = 90, y1 = 193, yt = y1 - (y1 - y0) * (float) hz.a_normal (val (TECHO)), ys = y1 - (y1 - y0) * (float) hz.a_normal (val (SUELO));
		l.texto ("Ceiling", x, 60, 11, GRIS, Centro); cifra (l, hz.texto (val (TECHO), false), "Hz", x + 1, 74, 14.5f, VERDE);
		l.texto ("Floor", x - 1, 215, 11, GRIS, Centro); cifra (l, hz.texto (val (SUELO), false), "Hz", x + 1, 231, 14.5f, VERDE);
		l.rect (x - 1, y0, 2, y1 - y0, Color (0, 0, 0, .85f));
		pomo_h (l, x, yt); pomo_h (l, x, ys);
		l.rect (x - 2, std::min (yt, ys), 4, std::fabs (ys - yt), VERDE);
		const float ym = (yt + ys) / 2;
		zonas.push_back ({ Zona::Vertical, TECHO, x - 13, y0 - 6, 26, ym - y0 + 6, 0, y1 - y0 });
		zonas.push_back ({ Zona::Vertical, SUELO, x - 13, ym, 26, y1 + 6 - ym, 0, y1 - y0 });
		l.texto ("Sweep Mode", 51.5f, 215, 11, GRIS, Centro);
		menu (*this, l, BARRIDO, 18, 232, 14.5f, Izq);

		// Osciladores
		auto ritmo = [&] (int libre, int atado, int nota, float x, const char* t) {
			const bool a = val (atado) > .5;
			if (a) mando (l, nota, x, 113, t, "32 bars", "1/64t", 0, (float) Notas::giro ((int) val (nota)));
			else mando (l, libre, x, 113, t, "0", "10");
			boton_nota (*this, l, atado, x - 1, 170);
		};
		ritmo (RITMO1, ATADO1, NOTA1, 236.5f, "Rate 1");
		ritmo (RITMO2, ATADO2, NOTA2, 326.5f, "Rate 2");
		const std::string f = (val (FASE) > .5 ? "+" : "") + params ()[FASE].texto (val (FASE), false);
		perilla_fase (*this, l, FASE, 416.5f, 113, 25.5f, f);
		reparto (*this, l, ENTRE, "Mix", 206, 347, 230, 206, 276, 348, 214);

		// Vuelta
		mando (l, VUELTA, 517, 113, "Level");
		l.texto ("Warmth", 516, 174, 11, GRIS, Centro);
		si_no (*this, l, TIBIO, 516, 191);
		const bool con = val (FILTRO) > .5;
		const float k = con ? 1 : .55f;
		barra (*this, l, GRAVES, "Low Cut", 593, 87.5f, 216, k);
		barra (*this, l, AGUDOS, "High Cut", 661, 87.5f, 216, k);
		const Color c = con ? VERDE : Color::hex (0xaeb9c4), g = Color::hex (0x8a97a6, .45f);
		l.trazar ({ { 591, 226 }, { 591, 232 }, { 613, 232 } }, .8f, g); l.trazar ({ { 638, 232 }, { 661, 232 }, { 661, 226 } }, .8f, g);
		encendido (l, 625.5f, 231.5f, 5.6f, c);
		zonas.push_back ({ Zona::Boton, FILTRO, 614, 220, 23, 23 });

		barra (*this, l, MEZCLA, "Mix", 734, 87.5f, 216, 1, .5f, true);
	}

private:
	void mando (Lienzo& l, int i, float x, float y, const char* t, const char* a = "", const char* b = "", double desde = 0, float giro = -1) { perilla (*this, l, i, { x, y, 25.5f, t, a, b, 14.5f, 1, desde, nullptr, nullptr, .76f, i == ETAPAS ? 12.f : 4.f, giro }); }
	double _sr = 48000;
	Fases _f;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Phaser> (); }
