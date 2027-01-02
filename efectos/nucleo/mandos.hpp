// Dibujo de los efectos sin chapa propia: fondo liso, cajas con flechas, menús, deslizadores y botones del sistema.
#pragma once
#include "dsp.hpp"
#include "efecto.hpp"

namespace ol {

const Color LETRA = Color::hex (0xc3c3c3), CLARO = Color::hex (0xf0f0f0), CAJA = Color::hex (0x393939), TIRADOR = Color::hex (0x949494);
const float LETRA_TAM = 12.6f;

/** Nombre del mando, pegado por la derecha a x. */
inline void nombre (Lienzo& l, const char* t, float x, float y, float k = 1) { l.texto (t, x, y + 4.6f, LETRA_TAM, LETRA.alfa (k), Der); }

inline void caja_lisa (Lienzo& l, float x, float y, float w, float h = 20, Color c = CAJA)
{
	l.redondo (x, y - h / 2 + .7f, w, h, 4.5f, Color (0, 0, 0, .28f));
	l.redondo (x, y - h / 2, w, h, 4.5f, c);
	l.rect (x + 4, y - h / 2, w - 8, .6f, Color (1, 1, 1, .05f));
}

/** Zonas Raton de las flechas: MANDO_FLECHA + 2·parámetro, y uno más si sube. */
enum { MANDO_FLECHA = 10000 };
inline bool flecha_raton (Efecto& e, int id, int fase, double paso)
{
	if (id < MANDO_FLECHA) return false;
	const int i = (id - MANDO_FLECHA) / 2;
	if (!fase) e.mandar.push_back ({ i, std::clamp (e.val (i) + ((id - MANDO_FLECHA) % 2 ? paso : -paso), e.params ()[i].min, e.params ()[i].max) });
	return true;
}

/** Valor entre dos flechas; también se arrastra en vertical. */
inline void caja_flechas (Efecto& e, Lienzo& l, int i, const std::string& t, float x, float y, float w, float k = 1, Color c = CAJA)
{
	caja_lisa (l, x, y, w, 20, c);
	const Color f = Color::hex (0xa0a0a0, k);
	l.trazar ({ { x + 5.5f, y - 2 }, { x + 10, y + 2.6f }, { x + 14.5f, y - 2 } }, 1.2f, f);
	l.trazar ({ { x + w - 14.5f, y + 2.2f }, { x + w - 10, y - 2.4f }, { x + w - 5.5f, y + 2.2f } }, 1.2f, f);
	l.texto (t, x + w / 2, y + 4.6f, LETRA_TAM, CLARO.alfa (k), Centro, .25f);
	if (k < .6f) return;
	e.zonas.push_back ({ Zona::Vertical, i, x, y - 10, w, 20, 0, 260 });
	e.zonas.push_back ({ Zona::Raton, MANDO_FLECHA + 2 * i, x, y - 10, 20, 20 });
	e.zonas.push_back ({ Zona::Raton, MANDO_FLECHA + 2 * i + 1, x + w - 20, y - 10, 20, 20 });
}

inline void caja_menu (Efecto& e, Lienzo& l, int i, float x, float y, float w, bool centrado, float k = 1, Color c = CAJA)
{
	caja_lisa (l, x, y, w, 20, c);
	const float f = x + w - 9.5f;
	const Color g = Color::hex (0xb0b0b0, k);
	l.trazar ({ { f - 3.2f, y - 2.4f }, { f, y - 5.6f }, { f + 3.2f, y - 2.4f } }, 1.2f, g);
	l.trazar ({ { f - 3.2f, y + 2.4f }, { f, y + 5.6f }, { f + 3.2f, y + 2.4f } }, 1.2f, g);
	std::string t = e.params ()[i].texto (e.val (i));
	if (l.ancho (t, LETRA_TAM) > w - 28) { while (l.ancho (t + "…", LETRA_TAM) > w - 28) t.pop_back (); t += "…"; }
	l.texto (t, centrado ? x + (w - 17) / 2 : x + 10, y + 4.6f, LETRA_TAM, CLARO.alfa (k), centrado ? Centro : Izq, .25f);
	if (k > .6f) e.zonas.push_back ({ Zona::Menu, i, x, y - 10, w, 20 });
}

/** Deslizador de carril oscuro y tirador redondo. */
inline void corredera (Efecto& e, Lienzo& l, int i, float x, float y, float w, float k = 1)
{
	const float X = x + 10 + (w - 20) * (float) e.params ()[i].a_normal (e.val (i));
	l.redondo (x, y - 1.7f, w, 3.4f, 1.7f, Color::hex (0x171717, k));
	l.circulo (X, y + .8f, 10.4f, Color (0, 0, 0, .3f * k));
	l.circulo (X, y, 10, TIRADOR.alfa (k));
	if (k > .6f) e.zonas.push_back ({ Zona::Horizontal, i, x, y - 11, w, 22, 0, w - 20 });
}

inline void boton_liso (Lienzo& l, const char* t, float x, float y, float w, float k = 1, Color c = CAJA)
{
	caja_lisa (l, x, y, w, 20, c);
	l.texto (t, x + w / 2, y + 4.6f, LETRA_TAM, CLARO.alfa (k), Centro, .25f);
}

inline void casilla (Efecto& e, Lienzo& l, int i, float x, float y, float k = 1)
{
	const bool si = e.val (i) > .5;
	l.redondo (x - 7, y - 7, 14, 14, 3.2f, si ? Color::hex (0x3f6fb8, k) : Color::hex (0x464646, k));
	if (si) l.trazar ({ { x - 3.6f, y + .2f }, { x - 1, y + 3.2f }, { x + 3.8f, y - 3.6f } }, 1.8f, CLARO.alfa (k));
	if (k > .6f) e.zonas.push_back ({ Zona::Boton, i, x - 9, y - 9, 18, 18 });
}

/** Opción redonda con su nombre a la derecha. */
inline void redonda (Efecto& e, Lienzo& l, int i, double v, const char* t, float x, float y)
{
	const bool si = e.val (i) == v;
	l.circulo (x, y, 7.3f, si ? Color::hex (0x3b6cb4) : Color::hex (0x464646));
	if (si) l.circulo (x, y, 2.7f, Color::hex (0xffffff));
	l.texto (t, x + 13, y + 4.6f, LETRA_TAM, CLARO, Izq, .25f);
	e.zonas.push_back ({ Zona::Opcion, i, x - 9, y - 10, 24 + l.ancho (t, LETRA_TAM), 20, v });
}

} // namespace ol
