// Dibujo de los tres ecualizadores Vintage: chapas con grano, lámparas, píldoras, selectores y perillas de época.
#pragma once
#include "dsp.hpp"
#include "efecto.hpp"

namespace ol::vintage {

const Color LETRA = Color::hex (0xb9bcc0), CLARA = Color::hex (0xe4eaec), APAGADA = Color::hex (0x8d9094);
constexpr float RAD = PI_F / 180;

/** Ruido fijo entre -.5 y .5: el grano de las chapas. */
inline float grano (float x, float y)
{
	uint32_t h = (uint32_t) (int) std::floor (x * 2) * 374761393u + (uint32_t) (int) std::floor (y * 2) * 668265263u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return ((h ^ (h >> 16)) & 1023) / 1023.f - .5f;
}
/** Chapa: degradado vertical, bordes laterales algo más oscuros y grano. Es siempre la misma, así que se dibuja una vez. */
inline void chapa_vieja (Lienzo& l, float w, float h, std::vector<std::pair<float, Color>> v, float borde, float ruido)
{
	static thread_local std::vector<uint32_t> hecha;
	static thread_local float escala = 0;
	if (escala == l.s && hecha.size () == l.px.size ()) { l.px = hecha; return; }
	const Pintura g = Pintura::lineal (0, 0, 0, h, std::move (v));
	l.rect (0, 0, w, h, Pintura::funcion ([=] (float x, float y) {
		const Color c = g.en (x, y);
		const float t = (x - w / 2) / (w / 2), k = 1 - borde * t * t, n = ruido * grano (x, y);
		return Color (c.r * k + n, c.g * k + n, c.b * k + n);
	}));
	hecha = l.px;
	escala = l.s;
}
inline Trazado poligono (const std::vector<Punto>& p) { Trazado t; t.partes.push_back (p); return t; }
/** Puntos en el sistema del mando (u hacia la marca, v de través) llevados a la ventana. */
struct Giro {
	float x, y, c, s;
	Giro (float x_, float y_, float a) : x (x_), y (y_), c (std::cos (a)), s (std::sin (a)) {}
	Punto operator() (float u, float v) const { return { x + u * c - v * s, y + u * s + v * c }; }
	Trazado barra (float u0, float u1, float a0, float a1) const { return poligono ({ (*this) (u0, -a0), (*this) (u1, -a1), (*this) (u1, a1), (*this) (u0, a0) }); }
};

/** Píldora oscura con su valor: menú si tiene nombres, cifra que se arrastra si no. */
inline void pildora (Efecto& e, Lienzo& l, int i, float x, float y, float w = 106, float h = 21, Color c = Color::hex (0x17191b), Color luz = Color (1, 1, 1, .06f))
{
	const Param& p = e.params ()[i];
	l.redondo (x - w / 2, y - h / 2 + .8f, w, h, h / 2, luz);
	l.redondo (x - w / 2, y - h / 2, w, h, h / 2, c);
	l.texto (p.unidad[0] == 'd' ? p.texto (e.val (i)) : p.texto (e.val (i), false), x, y + 4.5f, 12.6f, Color::hex (0xf0f0f0), Centro, .25f);
	e.zonas.push_back ({ p.pasos.empty () ? Zona::Vertical : Zona::Menu, i, x - w / 2, y - h / 2, w, h, 0, 200 });
}
/** Lámpara roja de las dos chapas oscuras. */
inline void lampara (Lienzo& l, float x, float y, bool on)
{
	if (on) l.circulo (x, y, 21, Pintura::radial (x, y, 21, { { 0, Color::hex (0xff3020, .75f) }, { .45f, Color::hex (0xe02818, .42f) }, { .7f, Color::hex (0xc02015, .12f) }, { 1, Color::hex (0xc02015, 0) } }));
	l.circulo (x, y, 10.3f, on ? Color::hex (0x8e1510) : Color::hex (0x1b0c0b));
	l.circulo (x, y, 9.1f, Pintura::lineal (0, y - 9, 0, y + 9, on ? std::vector<std::pair<float, Color>> { { 0, Color::hex (0xe96a5f) }, { .4f, Color::hex (0xd63a32) }, { .55f, Color::hex (0xcf2f27) }, { 1, Color::hex (0xf04a3c) } }
		: std::vector<std::pair<float, Color>> { { 0, Color::hex (0x5a2a27) }, { .5f, Color::hex (0x41110e) }, { 1, Color::hex (0x4d1714) } }));
}
/** Tecla color hueso; hundida cuando está puesta. */
inline void tecla (Efecto& e, Lienzo& l, int i, float x, float y, float w, float h, bool letras)
{
	const bool on = e.val (i) > .5;
	l.redondo (x - 1.4f, y - 1.4f, w + 2.8f, h + 2.8f, 1.5f, Color::hex (0x101113));
	l.rect (x - 1, y + h + 1.2f, w + 2, .8f, Color (1, 1, 1, .1f));
	l.redondo (x, y, w, h, 1, Pintura::funcion ([=] (float X, float Y) {
		const float t = (Y - y) / h, d = std::min (std::min (X - x, x + w - X), std::min (Y - y, y + h - Y)), n = .03f * grano (X, Y);
		Color c = letras ? mezcla (Color::hex (0x74746c), Color::hex (0x625f58), t) : mezcla (Color::hex (0x9c9b95), Color::hex (0x82817c), t);
		if (!on) c = mezcla (c, Color::hex (letras ? 0x9a9a92 : 0xb4b3ad), .55f * (letras ? t : 1 - t));
		const float k = d < 1.1f ? .86f : 1;
		return Color (c.r * k + n, c.g * k + n, c.b * k + n);
	}));
	if (letras) {
		l.texto ("I", x + w / 2, y + h * .46f, 11.5f, Color::hex (0x33322e), Centro, .5f);
		l.texto ("N", x + w / 2, y + h * .69f, 11.5f, Color::hex (0x33322e), Centro, .5f);
	}
	e.zonas.push_back ({ Zona::Boton, i, x - 3, y - 3, w + 6, h + 6 });
}
inline void titulo (Lienzo& l, const char* t, float x, float y, float tam = 11.4f, Color c = LETRA) { l.texto (t, x, y + tam * .36f, tam, c, Centro, .42f); }

/** Textos alrededor de un mando; el ángulo 0 mira a la derecha y crece como el reloj. */
inline void corona (Lienzo& l, float x, float y, float r, float a0, float paso, const std::vector<const char*>& t, float tam, Color c)
{
	for (size_t k = 0; k < t.size (); k++) l.texto (t[k], x + r * std::cos ((a0 + paso * k) * RAD), y + r * std::sin ((a0 + paso * k) * RAD) + tam * .36f, tam, c, Centro, .12f);
}
inline void puntos (Lienzo& l, float x, float y, float r, int salta)
{
	for (int k = 0; k <= 20; k++) if (k != salta) l.circulo (x + r * std::cos ((120 + 15 * k) * RAD), y + r * std::sin ((120 + 15 * k) * RAD), 2.45f, Color::hex (0xc6c8cb));
}
inline float angulo (Efecto& e, int i) { return (120 + 300 * (float) e.params ()[i].a_normal (e.val (i))) * RAD; }
inline void agarre (Efecto& e, int i, float x, float y, float r, float recorrido = 200) { e.zonas.push_back ({ Zona::Perilla, i, x - r, y - r, 2 * r, 2 * r, 0, recorrido }); }
/** Cada rótulo de un selector también se puede pulsar. */
inline void opciones (Efecto& e, int i, const std::vector<Punto>& p)
{
	for (size_t k = 0; k < p.size (); k++) e.zonas.push_back ({ Zona::Opcion, i, p[k].x - 12, p[k].y - 8, 24, 16, (double) k });
}

/** Plato redondo oscuro sobre el que va la perilla. */
inline void plato (Lienzo& l, float x, float y, float r, Color arriba, Color abajo)
{
	l.circulo (x, y + 2, r + 2.5f, Pintura::radial (x, y + 2, r + 2.5f, { { 0, Color (0, 0, 0, .5f) }, { .9f, Color (0, 0, 0, .4f) }, { 1, Color (0, 0, 0, 0) } }));
	l.circulo (x, y, r, Pintura::lineal (0, y - r, 0, y + r, { { 0, mezcla (arriba, Color (1, 1, 1), .22f) }, { 1, mezcla (abajo, Color (1, 1, 1), .1f) } }));
	l.circulo (x, y, r - .9f, Pintura::lineal (0, y - r, 0, y + r, { { 0, arriba }, { .35f, mezcla (arriba, abajo, .45f) }, { 1, abajo } }));
}
/** Selector de consola: disco con una barra de lado a lado. */
inline void selector_barra (Lienzo& l, float x, float y, float a, Color c)
{
	const Color luz = mezcla (c, Color (1, 1, 1), .28f), osc = mezcla (c, Color (0, 0, 0), .35f);
	const Giro g (x, y, a);
	l.circulo (x, y + 4, 31, Pintura::radial (x, y + 4, 31, { { 0, Color (0, 0, 0, .5f) }, { .8f, Color (0, 0, 0, .42f) }, { 1, Color (0, 0, 0, 0) } }));
	const float R = 37.6f;
	l.rellenar (g.barra (-R, R, 6.4f, 6.4f), luz);
	l.circulo (x, y, 27, luz);
	l.rellenar (g.barra (-R + .5f, R - .5f, 5.7f, 5.7f), Pintura::lineal (0, y - R, 0, y + R, { { 0, mezcla (c, Color (1, 1, 1), .1f) }, { 1, mezcla (c, Color (0, 0, 0), .12f) } }));
	l.circulo (x, y, 26.3f, Pintura::lineal (0, y - 26, 0, y + 26, { { 0, mezcla (c, Color (1, 1, 1), .1f) }, { 1, mezcla (c, Color (0, 0, 0), .1f) } }));
	l.circulo (x, y, 21.6f, Pintura::lineal (0, y - 21, 0, y + 21, { { 0, mezcla (c, Color (0, 0, 0), .6f) }, { .5f, osc }, { 1, luz } }));
	l.circulo (x, y + .2f, 20.7f, Pintura::lineal (0, y - 20, 0, y + 20, { { 0, mezcla (c, Color (0, 0, 0), .16f) }, { .3f, c }, { 1, mezcla (c, Color (0, 0, 0), .16f) } }));
	Punto p = g (22, 0), q = g (34.5f, 0);
	l.linea (p.x, p.y, q.x, q.y, 1.6f, Color::hex (0xf4f6f8));
	p = g (-23, 0); q = g (-36, 0);
	l.linea (p.x, p.y, q.x, q.y, 1.3f, osc);
}
/** Perilla dentada gris de las ganancias. */
inline void perilla_dentada (Lienzo& l, float x, float y, float a)
{
	l.circulo (x, y + 5, 33, Pintura::radial (x, y + 5, 33, { { 0, Color (0, 0, 0, .6f) }, { .8f, Color (0, 0, 0, .5f) }, { 1, Color (0, 0, 0, 0) } }));
	l.circulo (x, y, 28.4f, Pintura::lineal (0, y - 28, 0, y + 28, { { 0, Color::hex (0x8a8e92) }, { .5f, Color::hex (0x787b7f) }, { 1, Color::hex (0x6c6e72) } }));
	for (int k = 0; k < 18; k++) {
		const Giro g (x, y, a + (10 + 20 * k) * RAD);
		l.rellenar (g.barra (26.6f, 28.8f, 2.4f, 2.7f), Color::hex (0x202225));
	}
	l.circulo (x, y, 20.8f, Pintura::lineal (0, y - 21, 0, y + 21, { { 0, Color::hex (0x2a2c2f) }, { .45f, Color::hex (0x55585c) }, { 1, Color::hex (0xa2a5a8) } }));
	l.circulo (x, y + .3f, 19.7f, Pintura::lineal (0, y - 20, 0, y + 20, { { 0, Color::hex (0x74787b) }, { .25f, Color::hex (0x7e8285) }, { 1, Color::hex (0x707377) } }));
	const Giro g (x, y, a);
	l.rellenar (g.barra (21.2f, 27.6f, 1.4f, 1.4f), Color::hex (0xf8f8f8));
}
/** Perilla de cuatro lóbulos crema con la tapa azul, la de Drive del gráfico. */
inline void perilla_crema (Lienzo& l, float x, float y, float a)
{
	auto forma = [=] (float dr, float dy) {
		std::vector<Punto> p;
		for (int k = 0; k < 180; k++) {
			const float t = 2 * PI_F * k / 180;
			float r = 24.8f;
			for (int j = 0; j < 4; j++) {
				const float d = std::remainder (t - j * PI_F / 2, 2 * PI_F), h = j ? 6.4f : 15.6f, an = j ? .3f : .27f;
				r += h * std::exp (-std::pow (std::fabs (d) / an, 2.6f));
			}
			p.push_back ({ x + (r + dr) * std::cos (a + t), y + dy + (r + dr) * std::sin (a + t) });
		}
		return poligono (p);
	};
	l.rellenar (forma (1.6f, 2.2f), Color (0, 0, 0, .28f));
	l.rellenar (forma (.6f, 1.2f), Color (0, 0, 0, .4f));
	l.rellenar (forma (0, 0), Pintura::lineal (0, y - 40, 0, y + 32, { { 0, Color::hex (0xf0eee4) }, { .3f, Color::hex (0xd9d7cc) }, { .6f, Color::hex (0xc6c4ba) }, { 1, Color::hex (0x9d9b94) } }));
	l.circulo (x, y, 25, Pintura::lineal (0, y - 25, 0, y + 25, { { 0, Color::hex (0xe9e7de, .3f) }, { 1, Color::hex (0xeceadf) } }));
	l.circulo (x, y, 23.8f, Pintura::lineal (0, y - 24, 0, y + 24, { { 0, Color::hex (0x15293c) }, { .7f, Color::hex (0x24537a) }, { 1, Color::hex (0x4fa0c4) } }));
	l.circulo (x, y, 22, Pintura::funcion ([=] (float X, float Y) {
		const float t = (Y - y + 22) / 44, d = std::hypot (X - x, Y - y + 12) / 26, n = grano (X, Y) * .16f * std::max (0.f, 1 - d);
		const Color c = mezcla (Color::hex (0x3f7fae), Color::hex (0x29557f), t);
		return Color (c.r + n * .7f, c.g + n, c.b + n);
	}));
}
/** Perilla negra acanalada de los ecualizadores de válvulas. */
inline void perilla_negra (Efecto& e, Lienzo& l, int i, float x, float y, const std::vector<const char*>& n)
{
	const float a = angulo (e, i), r = 40.5f;
	corona (l, x, y, 49.5f, 120, 300.f / (n.size () - 1), n, 10.6f, CLARA);
	l.circulo (x, y + 3, r + 4, Pintura::radial (x, y + 3, r + 4, { { 0, Color (0, 0, 0, .5f) }, { .88f, Color (0, 0, 0, .4f) }, { 1, Color (0, 0, 0, 0) } }));
	l.circulo (x, y, r, Pintura::funcion ([=] (float X, float Y) { // falda: brillo arriba en abanico, casi negra abajo
		const float dx = X - x, dy = Y - y, d = std::hypot (dx, dy) / r, t = std::fabs (std::atan2 (dx, -dy));
		const float b = std::clamp (1 - t / 1.25f, 0.f, 1.f), s = b * b * (3 - 2 * b) * (.55f + .45f * d);
		return mezcla (mezcla (Color::hex (0x171616), Color::hex (0x040404), std::clamp (.5f + dy / 40, 0.f, 1.f)), Color::hex (0x7b7a79), s * .92f).alfa (1);
	}));
	auto estrella = [=] (float R, float dy) {
		std::vector<Punto> p;
		for (int k = 0; k < 8 * 14; k++) {
			const float u = (k % 14) / 14.f * 2 - 1, q = a + (22.5f + 45 * (k / 14) + 22.5f * (u + 1)) * RAD;
			const float h = R - 4.6f * (1 - std::pow (std::fabs (u), 1.7f));
			p.push_back ({ x + h * std::cos (q), y + dy + h * std::sin (q) });
		}
		return poligono (p);
	};
	l.rellenar (estrella (33.4f, 1.6f), Color (0, 0, 0, .45f));
	l.rellenar (estrella (32.4f, 0), Pintura::lineal (0, y - 32, 0, y + 32, { { 0, Color::hex (0x6a6968) }, { .3f, Color::hex (0x4a4948) }, { 1, Color::hex (0x2c2b2b) } }));
	l.rellenar (estrella (31.6f, .5f), Pintura::lineal (0, y - 32, 0, y + 32, { { 0, Color::hex (0x3f3e3e) }, { .4f, Color::hex (0x292828) }, { 1, Color::hex (0x181717) } }));
	l.circulo (x, y, 24.2f, Pintura::lineal (0, y - 24, 0, y + 24, { { 0, Color::hex (0x060606) }, { .5f, Color::hex (0x2b2b2b) }, { 1, Color::hex (0x777675) } }));
	l.circulo (x, y - .5f, 23.4f, Pintura::lineal (0, y - 24, 0, y + 24, { { 0, Color::hex (0x0a0a0a) }, { .5f, Color::hex (0x151515) }, { 1, Color::hex (0x222121) } }));
	l.circulo (x, y, 18, Pintura::lineal (0, y - 18, 0, y + 18, { { 0, Color::hex (0x6f6e6d) }, { .3f, Color::hex (0x2f2e2e) }, { 1, Color::hex (0x101010) } }));
	l.circulo (x, y + .5f, 17.3f, Pintura::lineal (0, y - 18, 0, y + 18, { { 0, Color::hex (0x2c2b2b) }, { .5f, Color::hex (0x1f1e1e) }, { 1, Color::hex (0x151515) } }));
	const Giro g (x, y, a);
	const Punto p = g (32.5f, 0), q = g (38.6f, 0);
	l.linea (p.x, p.y, q.x, q.y, 1.9f, Color::hex (0xe9e4df));
	agarre (e, i, x, y, 41);
}
/** Selector de pico de pato. a: grados de la primera posición. */
inline void pico (Efecto& e, Lienzo& l, int i, float x, float y, float a0, float paso, const std::vector<const char*>& n, const std::vector<Punto>& sitio, const char* unidad, float yu)
{
	const float a = (a0 + paso * (float) e.val (i)) * RAD;
	std::vector<Punto> z;
	for (size_t k = 0; k < n.size (); k++) {
		const Punto p { x + sitio[k].x, y + sitio[k].y };
		l.texto (n[k], p.x, p.y + 3.8f, 10.6f, CLARA, Centro, .12f);
		z.push_back (p);
	}
	l.texto (unidad, x, yu + 3.8f, 10.6f, CLARA, Centro, .12f);
	const Giro g (x, y, a), s (x + 1, y + 3.5f, a);
	l.rellenar (s.barra (-41, 41, 12, 11), Color (0, 0, 0, .2f));
	l.rellenar (s.barra (-40, 40, 10.5f, 9.5f), Color (0, 0, 0, .3f));
	l.circulo (x, y + 1.5f, 20.6f, Color (0, 0, 0, .35f));
	l.circulo (x, y, 19.3f, Pintura::funcion ([=] (float X, float Y) { // cubo brillante
		const float dx = (X - x) / 19.3f, dy = (Y - y) / 19.3f, d = std::hypot (dx, dy);
		const float q = std::exp (-std::pow ((dx + .5f) / .13f, 2.f) - std::pow ((dy + .4f) / .28f, 2.f)) * .75f + .18f * std::max (0.f, d - .82f) * 5 * std::max (0.f, -dy);
		return mezcla (Color::hex (0x0b0a0a), Color::hex (0xc9cccd), std::clamp (q, 0.f, 1.f));
	}));
	Trazado c = g.barra (-40.5f, 41.5f, 10.8f, 9.4f);
	c.partes[0] = { g (-40.5f, -10.8f), g (17, -9.1f), g (40, -9.9f), g (42.4f, -8), g (43, 0), g (42.4f, 8), g (40, 9.9f), g (17, 9.1f), g (-40.5f, 10.8f) };
	l.rellenar (c, Pintura::funcion ([=] (float X, float Y) {
		const float u = (X - x) * g.c + (Y - y) * g.s, v = -(X - x) * g.s + (Y - y) * g.c;
		if (u > 17) { // la punta baja en rampa y coge la luz al final
			const float t = (u - 17) / 26, b = t > .72f ? .24f : 0;
			return mezcla (Color::hex (0x161515), Color::hex (0x3a3837), t * .55f + b * 1.4f);
		}
		return mezcla (Color::hex (0x2c2b2b), Color::hex (0x171616), std::clamp ((Y - y + 24) / 60, 0.f, 1.f) + (std::fabs (v) > 8.6f ? -.35f : 0));
	}));
	Punto p = g (17, -8.8f), q = g (17, 8.8f);
	l.linea (p.x, p.y, q.x, q.y, 1.1f, Color::hex (0xd5d3d0));
	p = g (17, 0); q = g (40.4f, 0);
	l.linea (p.x, p.y, q.x, q.y, 1.9f, Color::hex (0xf4f2ef));
	agarre (e, i, x, y, 30, 30.f * n.size ());
	opciones (e, i, z);
}
/** Piedra roja engastada. */
inline void joya (Lienzo& l, float x, float y, bool on)
{
	l.circulo (x, y + 1, 13.4f, Color (0, 0, 0, .25f));
	l.circulo (x, y, 12.4f, Pintura::lineal (0, y - 12, 0, y + 12, { { 0, Color::hex (0xf2f0ee) }, { .35f, Color::hex (0xa8a5a2) }, { .7f, Color::hex (0x7f7a77) }, { 1, Color::hex (0x9d9894) } }));
	l.circulo (x, y, 11.1f, Color::hex (0x4a0b0d));
	l.circulo (x, y, 10.6f, Pintura::funcion ([=] (float X, float Y) {
		const float dx = (X - x) / 10.6f, dy = (Y - y) / 10.6f, d = std::hypot (dx, dy);
		const float f = .5f + .5f * std::sin (dx * 5.5f + 1.6f * std::sin (dy * 4)) * std::sin (dy * 5 + 1.2f + std::cos (dx * 5)); // facetas
		Color c = mezcla (Color::hex (0xe0262c), Color::hex (0x8d1015), std::clamp (d * d * .75f + dy * .22f, 0.f, 1.f));
		const float b = f * f * std::max (0.f, 1 - d) * (dy < .25f ? .95f : .5f);
		c = mezcla (c, Color::hex (0xffc4c0), std::clamp (b, 0.f, .85f));
		return on ? c : mezcla (Color (c.r * .34f, c.g * .3f, c.b * .3f), Color::hex (0x2a1112), .35f);
	}));
}
/** Interruptor de palanca con su tuerca. */
inline void palanca (Efecto& e, Lienzo& l, int i, float x, float y)
{
	const bool on = e.val (i) > .5;
	std::vector<Punto> h, k;
	for (int j = 0; j < 6; j++) { const float a = j * 60 * RAD; h.push_back ({ x + 20.4f * std::cos (a), y + 20.4f * std::sin (a) }); k.push_back ({ x + 21.6f * std::cos (a), y + 2 + 21.6f * std::sin (a) }); }
	l.rellenar (poligono (k), Color (0, 0, 0, .3f));
	l.rellenar (poligono (h), Pintura::funcion ([=] (float X, float Y) {
		const float t = (Y - y) / 18, q = std::fabs (X - x) / 20;
		return mezcla (mezcla (Color::hex (0xe9ebec), Color::hex (0x54585b), std::clamp (t + .62f, 0.f, 1.f)), Color::hex (0x2f3436), std::clamp (q * 1.9f - 1.1f, 0.f, .8f));
	}));
	l.circulo (x, y, 16.6f, Color::hex (0x4b4f52));
	l.circulo (x, y, 16, Pintura::lineal (0, y - 16, 0, y + 16, { { 0, Color::hex (0xb9bdc0) }, { .5f, Color::hex (0x8d9194) }, { 1, Color::hex (0xc3c6c8) } }));
	l.circulo (x, y, 12.6f, Pintura::lineal (0, y - 12, 0, y + 12, { { 0, Color::hex (0x4a4d50) }, { 1, Color::hex (0x8a8e91) } }));
	l.circulo (x, y, 10.6f, Pintura::funcion ([=] (float X, float Y) { // rosca: dos brillos a los lados
		const float q = std::fabs (X - x) / 10.6f;
		return mezcla (Color::hex (0x4d5153), Color::hex (0xf0f2f3), std::exp (-std::pow ((q - .72f) / .16f, 2.f)) * std::clamp (.75f - (Y - y) / 22, 0.f, 1.f));
	}));
	const float d = on ? -1 : 1, yp = y + d * 20;
	Trazado t;
	t.partes.emplace_back ();
	if (on) t.arco (x, yp, 7.3f, PI_F, 2 * PI_F); else t.arco (x, yp, 7.3f, 0, PI_F);
	t.linea (x + 4 * -d, y - d * 5); t.linea (x + 1.5f * -d, y - d * 8); t.linea (x + 1.5f * d, y - d * 8); t.linea (x + 4 * d, y - d * 5);
	l.rellenar (t, Pintura::funcion ([=] (float X, float Y) {
		const float q = (X - x) / 7.3f, b = std::exp (-(q * q) / .07f - std::pow ((Y - yp + 2) / 3.4f, 2.f)) * .62f + .16f * std::exp (-std::pow ((q + .1f) / .4f, 2.f));
		return mezcla (Color::hex (0x0c0b0b), Color (1, 1, 1), b);
	}));
	e.zonas.push_back ({ Zona::Boton, i, x - 22, y - 30, 44, 60 });
}

} // namespace ol::vintage
