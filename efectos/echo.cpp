// Echo: eco de cinta con nota, repeticiones y color.
#include "nucleo/ecos_vista.hpp"
using namespace ol;

namespace {

enum { NOTA, REPITE, COLOR, SECO, ECO };
/** Las notas de Echo, dentro de la lista común. */
const int CUAL[] = { 0, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 13 };

class Echo final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Echo", "Fx|Delay", { 0x4f4c444c, 0x4563686f, 0x20202020, 0x20200001 }, 388, 249, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Note", "", 0, 11, 7, Escala::Pasos, 0, { "1/16 triplet", "1/16", "1/8 triplet", "1/16 dotted", "1/8", "1/4 triplet", "1/8 dotted", "1/4", "1/2 triplet", "1/4 dotted", "1/2", "1/2 dotted" } },
			{ "Feedback", "%", 0, 100, 20, Escala::Lineal, 0 },
			{ "Color", "", -100, 100, 0, Escala::Lineal, 0 },
			{ "Dry", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Wet", "%", 0, 100, 50, Escala::Lineal, 0 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; _c.preparar (sr); }
	void limpiar () override { _c.limpiar (); }
	double cola () const override { return 20; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const double c = val (COLOR) / 100;
		Cinta::Mandos m {};
		m.muestras = negras (CUAL[(int) val (NOTA)]) * 60 / tempo * _sr;
		m.realimentacion = std::pow (val (REPITE) / 100, 1.5) / 1.5;
		m.hc = 20000 * std::pow (.001, std::max (-c, 0.));
		m.lc = 20 * std::pow (750, std::max (c, 0.));
		m.umbral_db = 1;
		m.seco = val (SECO) / 100;
		m.eco = val (ECO) / 100;
		_c.procesar (in, out, n, m);
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 0, 0, 388, 249);
		raya (l, 242, 11, 1, 226);
		l.texto ("Note", 79, 30.5f, 11.4f, GRIS, Centro);
		menu (*this, l, NOTA, 80, 47.5f);
		const int nota = (int) val (NOTA);
		const float a = (137 + 20 * CUAL[nota]) * PI_F / 180;
		corona (l, 79, 107, 33, { { 2, 0 }, { 5, 1 }, { 8, 2 }, { 11, 3 } });
		perilla_tiempo (*this, l, 79, 107, 33, NOTA, 2.46f, a);
		boton_a (*this, l, ": 2", 57, 160, 27, 20, NOTA, salto (nota, -3));
		boton_a (*this, l, "x 2", 102, 160, 27, 20, NOTA, salto (nota, 3));
		perilla (*this, l, REPITE, { 185.5f, 101, 25.5f, "Feedback" });
		deslizador_color (l);
		barra (*this, l, SECO, "Dry", 284.5f, 75, 205);
		barra (*this, l, ECO, "Wet", 344.5f, 75, 205);
	}

private:
	double _sr = 48000;
	Cinta _c;

	/** La nota que dura la mitad o el doble, si está en la lista. */
	static int salto (int nota, int d)
	{
		for (int i = 0; i < 12; i++) if (CUAL[i] == CUAL[nota] + d) return i;
		return nota;
	}
	void deslizador_color (Lienzo& l)
	{
		const float n = (float) params ()[COLOR].a_normal (val (COLOR)), x = 41, w = 153, y = 224, X = x + w * n, m = x + w / 2;
		l.texto ("Color", x, y - 15.5f, 11.4f, GRIS);
		cifra (l, params ()[COLOR].texto (val (COLOR), false), "", x + w, y - 17.5f, 14.5f, VERDE, Der);
		l.rect (x, y - 1, w, 2, Color (0, 0, 0, .8f));
		l.rect (std::min (X, m), y - 1.6f, std::fabs (X - m), 3.2f, VERDE);
		pomo_v (l, X, y);
		zonas.push_back ({ Zona::Horizontal, COLOR, x - 6, y - 12, w + 12, 24, 0, w });
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Echo> (); }
