// Dibujo de los dos efectos de órgano: madera barnizada, cuero y perilla de plástico negro.
#pragma once
#include "vintage_vista.hpp"

namespace ol::vintage {

/** Ruido suave de dos dimensiones, para la veta. */
inline float azar (int x, int y) { uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u; h = (h ^ (h >> 13)) * 1274126177u; return ((h ^ (h >> 16)) & 1023) / 1023.f - .5f; }
inline float suave (float x, float y)
{
	const int i = (int) std::floor (x), j = (int) std::floor (y);
	float a = x - i, b = y - j;
	a = a * a * (3 - 2 * a); b = b * b * (3 - 2 * b);
	return (azar (i, j) * (1 - a) + azar (i + 1, j) * a) * (1 - b) + (azar (i, j + 1) * (1 - a) + azar (i + 1, j + 1) * a) * b;
}
/** Madera barnizada: u corre a lo largo de la veta. */
inline Color madera (float u, float v, Color c)
{
	const float n = .09f * suave (u * .012f, v * .11f) + .05f * suave (u * .035f + 7, v * .55f) + .07f * suave (u * .08f, v * 1.7f + 31) + .09f * suave (u * .35f, v * 2.6f) + .05f * grano (u, v);
	return Color (c.r * (1 + n * 1.5f), c.g * (1 + n * 1.7f), c.b * (1 + n * 1.6f));
}
/** Marco de madera con cuero dentro: alto del listón de arriba y dónde empieza el de abajo. */
inline void marco_madera (Lienzo& l, float w, float h, float arriba, float abajo)
{
	const float x0 = 15.5f, a = w - 31;
	l.rect (0, 0, w, h, Color::hex (0x0c0806));
	auto liston = [&] (float x, float y, float w, float h, Color a, Color b, bool pie) {
		l.rect (x, y, w, h, Pintura::funcion ([=] (float X, float Y) { const float t = pie ? (X - x) / w : (Y - y) / h; return pie ? madera (Y, X * 1.3f + x, mezcla (a, b, t)) : madera (X, Y + y * 3, mezcla (a, b, t)); }));
	};
	liston (x0, 1, a, arriba, Color::hex (0x70361d), Color::hex (0x763a20), false);
	l.rect (x0, 1, a, 1, Color::hex (0xc08050, .45f));
	l.rect (x0, arriba - .8f, a, 1.6f, Color::hex (0xa85a2c, .55f));
	liston (x0, abajo, a, h - 1 - abajo, Color::hex (0x5b2b17), h - abajo > 40 ? Color::hex (0x69351c) : Color::hex (0x461f10), false);
	l.rect (x0, abajo, a, 1, Color::hex (0xa06038, .45f));
	// arañazos del barniz
	for (int i = 0; i < 60; i++) {
		const float x = 24 + (a - 17) * (azar (i, 3) + .5f), y = 4 + (arriba - 9) * (azar (i, 9) + .5f), v = 5 + 13 * (azar (i, 5) + .5f), z = 9 * azar (i, 7);
		l.linea (x, y, x + v, std::clamp (y + z, 3.f, arriba - 2), .5f, Color::hex (0xd89060, .10f + .12f * (azar (i, 11) + .5f)));
	}
	for (float x : { 1.f, w - 14 }) {
		liston (x, 0, 13.5f, h - 1, Color::hex (0x713c23), Color::hex (0x683821), true);
		l.rect (x, 0, 13.5f, h - 1, Pintura::lineal (0, 0, 0, h - 1, { { 0, Color::hex (0xffb080, .16f) }, { .3f, Color::hex (0xffb080, 0) }, { .35f, Color (0, 0, 0, 0) }, { 1, Color (0, 0, 0, .5f) } }));
		l.rect (x, 0, 1, h - 1, Color::hex (0xffb080, .2f));
	}
	// cuero
	const float y0 = arriba + 1.5f, y1 = abajo - .7f, d = y1 - y0;
	l.rect (x0, y0, a, d, Pintura::funcion ([=] (float x, float y) {
		const float t = (y - y0) / d, k = .095f + .05f * std::min (1.f, t * 4) - .015f * t, n = .014f * suave (x * .55f, y * .55f) + .012f * suave (x * 1.3f, y * 1.3f) + .008f * grano (x, y);
		return Color (k + n, k + n, k + n);
	}));
	l.rect (x0, y0, a, 14, Pintura::lineal (0, y0, 0, y0 + 14, { { 0, Color (0, 0, 0, .6f) }, { 1, Color (0, 0, 0, 0) } }));
	l.rect (x0, y0, 7, d, Pintura::lineal (x0, 0, x0 + 7, 0, { { 0, Color (0, 0, 0, .5f) }, { 1, Color (0, 0, 0, 0) } }));
	l.rect (x0 + a - 7, y0, 7, d, Pintura::lineal (x0 + a - 7, 0, x0 + a, 0, { { 0, Color (0, 0, 0, 0) }, { 1, Color (0, 0, 0, .5f) } }));
	l.rect (x0, y1 - 5.5f, a, 5.5f, Pintura::lineal (0, y1 - 5.5f, 0, y1, { { 0, Color (0, 0, 0, 0) }, { 1, Color (0, 0, 0, .55f) } }));
}
/** Perilla de plástico negro con el canto ondulado y una cuña blanca. */
inline void boton_negro (Lienzo& l, float x, float y, float a, float k)
{
	l.circulo (x, y + 7, 45, Pintura::radial (x, y + 7, 45, { { 0, Color (0, 0, 0, .75f * k) }, { .8f, Color (0, 0, 0, .55f * k) }, { 1, Color (0, 0, 0, 0) } }));
	l.circulo (x, y, 38.6f, Pintura::lineal (0, y - 39, 0, y + 39, { { 0, Color::hex (0x4c4c4c, k) }, { .3f, Color::hex (0x2c2c2c, k) }, { 1, Color::hex (0x303030, k) } }));
	l.circulo (x, y, 37.7f, Color::hex (0x191919, k));
	auto onda = [&] (float r, float dy, float h) {
		std::vector<Punto> p;
		for (int i = 0; i < 180; i++) { const float g = i * PI_F / 90, R = r + h * std::cos (30 * g + a * 30); p.push_back ({ x + R * std::cos (g), y + dy + R * std::sin (g) }); }
		return poligono (p);
	};
	// dientes: claros arriba, donde les da la luz
	for (int i = 0; i < 30; i++) {
		const float g = a + i * PI_F / 15, luz = std::max (0.f, -std::sin (g));
		const Giro q (x, y, g);
		l.rellenar (poligono ({ q (34, -2.7f), q (37.2f, -2.5f), q (37.2f, 2.5f), q (34, 2.7f) }), Color::hex (0x6a6a6a, k * (.08f + .92f * luz)));
	}
	l.rellenar (onda (35.1f, .4f, .7f), Color::hex (0x090909, k));
	l.rellenar (onda (34.2f, 0, .7f), Pintura::lineal (0, y - 35, 0, y + 35, { { 0, Color::hex (0x2b2b2b, k) }, { .5f, Color::hex (0x303030, k) }, { 1, Color::hex (0x292929, k) } }));
	const Giro g (x, y, a);
	l.rellenar (g.barra (15.2f, 33.8f, 2.3f, .7f), Color::hex (0xf2f2f2, k));
}

} // namespace ol::vintage
