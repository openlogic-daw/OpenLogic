// Piezas de las ventanas de Phat FX y Step FX: paneles rojizos, perillas naranjas y menús.
#pragma once
#include "efecto.hpp"
#include <chrono>
#include <vector>

namespace ol {
namespace phat {

const Color NARANJA = Color::hex (0xf7b25a), ROTULO = Color::hex (0xb39d98), TITULO = Color::hex (0xaf9994), MARCA = Color::hex (0x6b9fe8);
inline Color apaga (Color c, bool vivo) { return vivo ? c : c.alfa (.55f); }

/** Fondo de un panel: un degradado de arriba abajo y una raya oscura a la derecha y abajo. */
inline void panel (Lienzo& l, float x, float y, float w, float h, uint32_t a, uint32_t b)
{
	l.rect (x, y, w, h, Pintura::lineal (0, y, 0, y + h, { { 0, Color::hex (a) }, { 1, Color::hex (b) } }));
}
inline void boton_encender (Efecto& e, Lienzo& l, int i, float x, float y)
{
	const Color c = e.val (i) > .5 ? Color::hex (0xe0a04e) : Color::hex (0xc9bdba);
	l.arco (x, y + .6f, 6, -PI_F / 2 + .62f, 1.5f * PI_F - .62f, 1.25f, c);
	l.linea (x, y - 7.2f, x, y - .6f, 1.25f, c);
	e.zonas.push_back ({ Zona::Boton, i, x - 11, y - 11, 22, 22 });
}
inline void flechas (Lienzo& l, float x, float y, Color c)
{
	l.trazar ({ { x - 3.4f, y - 2.4f }, { x, y - 5.6f }, { x + 3.4f, y - 2.4f } }, 1.15f, c);
	l.trazar ({ { x - 3.4f, y + 2.4f }, { x, y + 5.6f }, { x + 3.4f, y + 2.4f } }, 1.15f, c);
}
/** Menú con su nombre. al: Izq, x es donde empieza; Der, donde acaban las flechas; Centro, el medio de todo. */
inline void menu (Efecto& e, Lienzo& l, int i, float x, float y, Alinear al = Izq, bool vivo = true, const std::string& otro = "", float tam = 15)
{
	const std::string t = otro.empty () ? e.params ()[i].texto (e.val (i)) : otro;
	const float a = l.ancho (t, tam), w = a + 14.5f, x0 = al == Izq ? x : al == Der ? x - w : x - w / 2;
	const Color c = apaga (NARANJA.alfa (.9f), vivo);
	l.texto (t, x0, y + tam * .34f, tam, c);
	flechas (l, x0 + a + 10, y, c);
	e.zonas.push_back ({ Zona::Menu, i, x0 - 4, y - 11, w + 8, 22 });
}
inline void valor (Lienzo& l, const std::string& n, const std::string& u, float x, float y, Color c, Alinear al = Centro, float tam = 15)
{
	const float a = l.ancho (n, tam), b = u.empty () ? 0 : l.ancho (u, u == "%" ? tam * .72f : tam) + (u == "%" ? 2.5f : 4), x0 = al == Izq ? x : al == Der ? x - a - b : x - (a + b) / 2;
	l.texto (n, x0, y + tam * .34f, tam, c);
	if (b) l.texto (u, x0 + a + (u == "%" ? 2.5f : 4), y + tam * .34f, u == "%" ? tam * .72f : tam, c);
}

/** Recuerda qué mandos se acaban de mover, para enseñar su cifra en lugar del rótulo. */
struct Mirada {
	using Reloj = std::chrono::steady_clock;
	std::vector<double> antes;
	std::vector<Reloj::time_point> cuando;
	void mira (const Efecto& e)
	{
		const auto ya = Reloj::now ();
		if (antes.empty ()) { for (size_t i = 0; i < e.params ().size (); i++) antes.push_back (e.val (i)); cuando.assign (antes.size (), ya - std::chrono::seconds (9)); }
		for (size_t i = 0; i < antes.size (); i++) if (e.val (i) != antes[i]) antes[i] = e.val (i), cuando[i] = ya;
	}
	bool reciente (int i) const { return !cuando.empty () && Reloj::now () - cuando[i] < std::chrono::milliseconds (1100); }
};

struct Mueve { bool si = false; double a = 0, b = 0, ahora = 0; }; // aro azul: de dónde a dónde lo llevan, y dónde está

/** Perilla naranja. y es el centro; el rótulo va 47 por encima. */
inline void perilla (Efecto& e, Lienzo& l, int i, const char* titulo, float x, float y, bool vivo, const Mirada& m, bool doble = false, Mueve q = {}, Zona::Tipo tipo = Zona::Perilla)
{
	const Param& p = e.params ()[i];
	const float A0 = PI_F * 2 / 3, AR = PI_F * 5 / 3, n = (float) p.a_normal (e.val (i)), a = A0 + AR * n, d = A0 + (doble ? AR / 2 : 0), k = vivo ? 1 : .55f;
	l.circulo (x, y, 26, Pintura::lineal (0, y - 26, 0, y + 26, { { 0, Color::hex (0x8f8a8c, .3f) }, { 1, Color::hex (0x80797c, .16f) } }));
	l.arco (x, y, 26, A0, A0 + AR, 1.3f, Color::hex (0x1b0b0b, vivo ? .95f : .8f));
	if (std::fabs (a - d) > .004f) l.arco (x, y, 27, std::min (a, d), std::max (a, d), 4.4f, NARANJA.alfa (k));
	l.linea (x, y, x + 28.5f * std::cos (a), y + 28.5f * std::sin (a), 1.25f, Color::hex (0xd59a50, k));
	if (q.si) {
		const float r0 = A0 + AR * (float) std::clamp (std::min (q.a, q.b), 0., 1.), r1 = A0 + AR * (float) std::clamp (std::max (q.a, q.b), 0., 1.), v = A0 + AR * (float) q.ahora;
		if (r1 - r0 > .01f) l.arco (x, y, 31.3f, r0, r1, 1.9f, MARCA);
		l.circulo (x + 31.3f * std::cos (v), y + 31.3f * std::sin (v), 2.3f, Color::hex (0xf4f6fb));
	}
	if (titulo) {
		const Color c = apaga (ROTULO, vivo);
		if (m.reciente (i)) valor (l, p.texto (e.val (i), false), p.unidad, x, y - 47, apaga (NARANJA, vivo));
		else l.texto (titulo, x, y - 42, 14.8f, c, Centro);
	}
	e.zonas.push_back ({ tipo, i, x - 30, y - 30, 60, 60, 0, 200 });
}
inline void boton_nota (Efecto& e, Lienzo& l, int i, float x, float y, bool vivo)
{
	const bool si = e.val (i) > .5;
	l.redondo (x - 18, y - 13.5f, 36, 27, 2, si ? Color::hex (0x291917, vivo ? 1 : .5f) : Color::hex (0xb9a9a6, vivo ? .28f : .14f));
	const Color c = si ? apaga (NARANJA, vivo) : Color (1, 1, 1, vivo ? .85f : .45f);
	Trazado t;
	for (int k = 0; k < 24; k++) { const float a = k * PI_F / 12, u = 4.9f * std::cos (a), v = 3.5f * std::sin (a), X = x - 2 + u * .95f + v * .25f, Y = y + 5.2f + v * .95f - u * .25f; k ? t.linea (X, Y) : t.mover (X, Y); }
	l.rellenar (t, c);
	l.trazar ({ { x + 2.2f, y + 4.5f }, { x + 2.2f, y - 8.2f }, { x + 7.2f, y - 2.6f } }, 1.2f, c);
	e.zonas.push_back ({ Zona::Boton, i, x - 18, y - 13.5f, 36, 27 });
}
/** Panel de coordenadas: cuadrícula de 4 × 4 y el punto. id es su zona Raton. */
inline void cuadro_xy (Efecto& e, Lienzo& l, int id, double px, double py)
{
	l.rect (275, 0, 242, 244, Color::hex (0x1e1d23));
	const Color c = Color::hex (0x353953);
	for (int k = 0; k < 5; k++) { l.rect (293.5f + 51 * k, 20, 1, 205, c); l.rect (293.5f, 20 + 51 * k, 205, 1, c); }
	const float x = 294 + 204 * (float) px, y = 224.5f - 204 * (float) py;
	l.circulo (x, y, 9.8f, Color::hex (0x3a5688));
	l.circulo (x, y, 4.3f, Color::hex (0x5ea3fb));
	e.zonas.push_back ({ Zona::Raton, id, 276, 1, 240, 242 });
}

} // namespace phat
} // namespace ol
