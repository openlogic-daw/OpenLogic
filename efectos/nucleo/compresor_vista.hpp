// Las siete caras del Compressor: fondos, perillas, botones y pantalla. Todo se dibuja con código.
#pragma once
#include "dsp.hpp"
#include "efecto.hpp"

namespace ol {

enum Boton { METAL, ROJO, NEGRO, AMBAR, BLANCO, CREMA };
enum Mando { PLATA, BARRA, FET, AZUL, DISCO, PICO };

struct Cara {
	Boton boton;
	Mando mando;
	uint32_t fondo[4];                    // arriba, centro, abajo y esquina
	float veta;                           // fuerza del cepillado; negativa, grano fino
	uint32_t texto, marca, luz, apagado;  // títulos, números, texto encendido y sin encender
	uint32_t pantalla[2], raya, aguja, marco[2], canal;
	bool minusculas, paneles;
};

inline const Cara& cara (int m)
{
	static const Cara C[7] = {
		{ METAL, PLATA, { 0x2d3c51, 0x354559, 0x232e41, 0x1e2736 }, .05f, 0xb9c0c8, 0xb5bcc4, 0x6cc3ff, 0x55565a, { 0xa3a3a1, 0x6c6c6a }, 0x2a2a2a, 0x000000, { 0x343433, 0x222222 }, 0x1b1b1c, false, false },
		{ ROJO, BARRA, { 0x9a3933, 0x8c3337, 0x56181d, 0x3f1116 }, .1f, 0xdcc9b4, 0xdcc9b4, 0x2a0805, 0x3a0c08, { 0xb9ae70, 0x857a41 }, 0x37341e, 0x000000, { 0x7a2d30, 0x6a2628 }, 0x4a0c08, true, false },
		{ NEGRO, FET, { 0x1f1d1e, 0x181818, 0x101012, 0x0d0d0f }, .035f, 0xb4b4b4, 0xa9a9a9, 0xf4c04a, 0x7a7a7a, { 0xd0a766, 0x8f6535 }, 0x45321b, 0x000000, { 0x1c1c1c, 0x161616 }, 0x050505, false, false },
		{ AMBAR, PLATA, { 0x262523, 0x151515, 0x0c0c0d, 0x0a0a0c }, -.035f, 0xb4b4b4, 0xa9a9a9, 0xffffff, 0x6e6e6e, { 0xcfcec9, 0x8a8983 }, 0x4a72b4, 0x000000, { 0x1c1c1c, 0x161616 }, 0x070707, false, false },
		{ BLANCO, AZUL, { 0xcecdcb, 0xdcdcdc, 0xbdbcc1, 0xa2a1a6 }, -.012f, 0x5a5a5c, 0x5a5a5c, 0x3c3c3c, 0x606060, { 0x2a2a2a, 0x191919 }, 0x8a8a8a, 0xffffff, { 0x353334, 0x2a2a2a }, 0x2d2d2d, false, true },
		{ NEGRO, DISCO, { 0xcbc7c4, 0xd6d6d6, 0xa5a6ad, 0x9f9fa7 }, .06f, 0x3e3e40, 0x3e3e40, 0xf0913a, 0x7a7a7a, { 0xd0a878, 0x96603c }, 0x3e2d1f, 0x000000, { 0x3c3c3c, 0x0c0c0c }, 0x2e2e2e, false, true },
		{ CREMA, PICO, { 0xc3c3c3, 0xdddcdd, 0xbfbfbf, 0xa0a0a0 }, -.02f, 0x3a3a3a, 0x3a3a3a, 0xf6b446, 0x5c5c5c, { 0xeccf96, 0xb99a62 }, 0x4e4128, 0x000000, { 0x8a9296, 0x5c6467 }, 0x2d2d2d, false, false },
	};
	return C[m];
}

inline float azar (int x, int y)
{
	uint32_t h = (uint32_t) x * 374761393u + (uint32_t) y * 668265263u;
	h = (h ^ (h >> 13)) * 1274126177u;
	return ((h ^ (h >> 16)) & 0xffff) / 65535.f;
}
inline Color aclara (Color c, float k) { return Color (std::clamp (c.r + k, 0.f, 1.f), std::clamp (c.g + k, 0.f, 1.f), std::clamp (c.b + k, 0.f, 1.f), c.a); }

/** Pelo del metal cepillado: largo en horizontal y de un píxel de alto. */
inline float veta (float x, float y)
{
	auto o = [] (float x, int y, float l) { x = x / l + azar (7, y) * 9; const int i = (int) std::floor (x); const float t = x - i; return azar (i, y) * (1 - t) + azar (i + 1, y) * t; };
	const int f = (int) std::floor (y * 2);
	return o (x, f, 90) * .5f + o (x, f + 999, 22) * .5f - .5f;
}

struct Vista {
	Efecto& e;
	Lienzo& l;
	const Cara& c;
	bool raton = true;

	Color txt (float k = 1) const { return Color::hex (c.texto, k); }
	Color num (float k = 1) const { return Color::hex (c.marca, k); }
	std::string may (const char* s) const
	{
		std::string t = s;
		if (c.minusculas) for (size_t i = 1; i < t.size (); i++) if (t[i - 1] != ' ' && t[i - 1] != '-') t[i] = (char) (t.compare (i - 1, 2, "dB") ? std::tolower (t[i]) : t[i]);
		return t;
	}

	void fondo (float W, float H)
	{
		const Color a = Color::hex (c.fondo[0]), b = Color::hex (c.fondo[1]), d = Color::hex (c.fondo[2]), o = Color::hex (c.fondo[3]);
		const float v = c.veta;
		l.rect (0, 0, W, H, Pintura::funcion ([=] (float x, float y) {
			const float t = y / H;
			Color k = t < .45f ? mezcla (a, b, t / .45f) : mezcla (b, d, (t - .45f) / .55f);
			const float q = std::fabs (x / W - .5f) * 2;
			k = mezcla (k, o, .55f * q * q * q * std::min (1.f, t + .2f));
			return aclara (k, v > 0 ? v * veta (x, y) : -v * (azar ((int) (x * 1.4f), (int) (y * 1.4f)) + azar ((int) (x * .7f), (int) (y * .7f)) - 1));
		}));
		if (c.boton == AMBAR) for (float y : { 0.f, H - 10 }) l.rect (0, y, W, 10, Pintura::lineal (0, y, 0, y + 10, { { 0, Color::hex (0x8a8a8a) }, { .4f, Color::hex (0x6b6b6b) }, { 1, Color::hex (0x4b4b4b) } }));
	}
	void separar ()
	{
		if (c.paneles) {
			for (auto p : { std::pair<float, float> { 11, 113 }, { 138, 614 }, { 766, 251 } }) {
				l.redondo (p.first, 85, p.second, 569, 10, Color (1, 1, 1, .07f));
				l.marco (p.first, 85, p.second, 569, 10, 1.3f, Color::hex (0x77777a));
			}
		} else if (c.boton == ROJO) {
			for (float x : { 126.f, 765.f }) {
				l.redondo (x - 4.5f, 98, 9, 554, 4, Pintura::lineal (x - 4.5f, 0, x + 4.5f, 0, { { 0, Color::hex (0x3a0d0f) }, { .5f, Color::hex (0x7a2a2c) }, { 1, Color::hex (0x3a0d0f) } }));
				l.rect (x - .6f, 102, 1.2f, 546, Color::hex (0x2a0708));
			}
		} else {
			for (float x : { 130.5f, 758.5f }) { l.rect (x - .5f, 98, 1, 546, Color (0, 0, 0, .28f)); l.rect (x + .5f, 98, 1, 546, Color (1, 1, 1, .06f)); }
		}
	}

	/** Botón cuadrado con el estilo de la cara. */
	void cuadro (float x, float y, float w, float h, bool si, float r = 3, bool amarillo = false)
	{
		auto lin = [&] (uint32_t a, uint32_t b) { return Pintura::lineal (0, y, 0, y + h, { { 0, Color::hex (a) }, { 1, Color::hex (b) } }); };
		switch (c.boton) {
		case METAL: l.redondo (x, y, w, h, r, si ? lin (0x2c3947, 0x46566a) : lin (0xb6b6b6, 0x969696)); break;
		case ROJO:
			if (amarillo) l.redondo (x, y, w, h, r, si ? lin (0xd9a63a, 0xe0ab3c) : lin (0x6a4f16, 0x7d5d1a));
			else l.redondo (x, y, w, h, r, si ? Pintura::radial (x + w / 2, y + h / 2, w * .7f, { { 0, Color::hex (0xff5a50) }, { 1, Color::hex (0xd83028) } }) : lin (0x9c1a18, 0x86120f));
			break;
		case NEGRO: case AMBAR: l.redondo (x, y, w, h, r, si ? lin (0x0c0c0c, 0x121212) : lin (0x3a3a3a, 0x282828)); break;
		case BLANCO: l.redondo (x, y, w, h, r, si ? lin (0x7c7c7c, 0x989898) : lin (0xf6f6f6, 0xd6d6d6)); break;
		default: l.redondo (x, y, w, h, r, si ? lin (0x787878, 0x959595) : lin (0xf4f4f4, 0xcfcfcf));
		}
		if (si) { l.rect (x + 1, y + 1, w - 2, 3, Pintura::lineal (0, y + 1, 0, y + 4, { { 0, Color (0, 0, 0, .35f) }, { 1, Color (0, 0, 0, 0) } })); }
		else l.rect (x + 2, y + .8f, w - 4, .9f, Color (1, 1, 1, c.boton == NEGRO || c.boton == AMBAR ? .14f : .4f));
	}
	Color letra (bool si, bool amarillo = false) const { return Color::hex (amarillo ? si ? 0x1c1405 : 0x2a1e06 : si ? c.luz : c.apagado); }

	/** Fila de botones pegados sobre una base negra. */
	void fila (int i, float x, float y, float a, float h, std::vector<const char*> t, float tam, bool amarillo = false)
	{
		l.redondo (x - 2, y - 2, a * t.size () + 4, h + 4, 5, Color::hex (c.boton == ROJO ? 0x250504 : 0x0b0c0e));
		for (size_t k = 0; k < t.size (); k++) {
			const bool si = (size_t) std::lround (e.val (i)) == k;
			cuadro (x + a * k + .8f, y, a - 1.6f, h, si, 3, amarillo);
			std::string s = t[k];
			const size_t n = s.find ('\n');
			const Color q = si && t.size () == 2 && c.boton == NEGRO ? Color (1, 1, 1) : letra (si, amarillo);
			if (n == std::string::npos) l.texto (s, x + a * (k + .5f), y + h / 2 + tam * .35f, tam, q, Centro, .25f);
			else { l.texto (s.substr (0, n), x + a * (k + .5f), y + h / 2 - 4, tam, q, Centro, .25f); l.texto (s.substr (n + 1), x + a * (k + .5f), y + h / 2 + 13, tam, q, Centro, .25f); }
			e.zonas.push_back ({ Zona::Opcion, i, x + a * k, y, a, h, (double) k });
		}
	}

	void led (float x, float y, bool si, float r = 6)
	{
		l.circulo (x, y, r + 1.8f, Color::hex (0x141010));
		l.circulo (x, y, r, Pintura::radial (x - r * .2f, y - r * .3f, r * 1.2f, si ? std::vector<std::pair<float, Color>> { { 0, Color::hex (0xff8a80) }, { .6f, Color::hex (0xf03a30) }, { 1, Color::hex (0xc01c14) } } : std::vector<std::pair<float, Color>> { { 0, Color::hex (0x6a2220) }, { 1, Color::hex (0x34100f) } }));
		if (si) l.circulo (x, y, r * 2.2f, Pintura::radial (x, y, r * 2.2f, { { 0, Color (1, .25f, .2f, .35f) }, { 1, Color (1, .2f, .1f, 0) } }));
	}
	void redondo_luz (float x, float y, bool si)
	{
		const bool roja = c.boton == ROJO;
		l.circulo (x, y, 21, Color::hex (roja ? 0x2a0908 : 0x0a0a0a));
		l.circulo (x, y, 19.5f, Pintura::lineal (0, y - 20, 0, y + 20, { { 0, Color::hex (roja ? 0x7a2a28 : 0x3c3c3c) }, { 1, Color::hex (roja ? 0x4a1312 : 0x232323) } }));
		l.circulo (x, y, 17, Color::hex (0x150606));
		const uint32_t a = roja ? si ? 0xff6a5e : 0x74140f : si ? 0xffc27a : 0x4a321a, b = roja ? si ? 0xe02a20 : 0x4a0a07 : si ? 0xd98232 : 0x2a1c10;
		l.circulo (x, y, roja ? 16 : 12, Pintura::funcion ([=] (float X, float Y) {
			const float d = std::hypot (X - x, Y - y) / 16, p = ((int) std::floor (X / 2) + (int) std::floor (Y / 2)) & 1 ? .035f : -.035f;
			return aclara (mezcla (Color::hex (a), Color::hex (b), std::min (1.f, d)), p);
		}));
	}

	/** Botón suelto que pone un valor, o cambia entre 0 y 1 si valor < 0. */
	void boton (int i, double valor, const char* t, float x, float y, bool en_columna = false)
	{
		const bool si = valor < 0 ? e.val (i) > .5 : std::lround (e.val (i)) == std::lround (valor);
		float w = 48, h = 32;
		if ((c.boton == ROJO || c.boton == AMBAR) && en_columna) {
			redondo_luz (x, y - 5, si);
			if (*t) l.texto (may (t), x + 28, y - .5f, 13.5f, c.boton == ROJO ? txt () : Color::hex (0x6e6e6e), Izq);
			w = h = 42; y -= 5;
		} else if (c.boton == BLANCO && en_columna) {
			l.redondo (x - 27, y - 15, 32, 29, 4, Color::hex (0x4a4a4c));
			l.redondo (x - 25.5f, y - 13.5f, 29, 26, 3, Pintura::lineal (0, y - 14, 0, y + 13, { { 0, Color::hex (0xffffff) }, { 1, Color::hex (0xcfcfd2) } }));
			l.rect (x + 5, y - .8f, 9, 1.6f, Color::hex (0x4a4a4c));
			led (x + 20, y, si, 6.5f);
			l.texto (t, x - 9, y + 29, 12.5f, txt (), Centro, .5f);
			x -= 9; w = 36;
		} else {
			l.redondo (x - 26, y - 18.5f, 52, 37, 5, Color::hex (c.boton == ROJO ? 0x250504 : 0x0c0d10));
			cuadro (x - 24, y - 16.5f, 48, 33, si, 4);
			l.texto (t, x, y + 4.7f, l.ancho (t, 13) > 43 ? 12 : 13, letra (si), Centro, .25f);
		}
		e.zonas.push_back ({ valor < 0 ? Zona::Boton : Zona::Opcion, i, x - w / 2, y - h / 2, w, h, valor });
	}

	// —— Perillas ——

	void metal (float x, float y, float r)
	{
		l.circulo (x, y, r, Pintura::funcion ([=] (float X, float Y) {
			const float dx = X - x, dy = Y - y, d = std::hypot (dx, dy), a = std::atan2 (dy, dx);
			float k = .60f + .22f * std::pow (std::fabs (std::sin (a + .35f)), 6.f) + .13f * std::pow (std::fabs (std::cos (a * 1 - .5f)), 10.f) - .06f * dy / r;
			k += (azar ((int) (d * 3), 5) - .5f) * .07f;
			if (d > r - 2) k += dy < 0 ? .16f : -.2f;
			return Color (k, k * .99f, k * .975f);
		}));
	}
	void cabeza (float x, float y, float r, float a, float alfa)
	{
		const float c0 = std::cos (a), s0 = std::sin (a);
		const bool grande = r > 40;
		l.circulo (x, y + 4, r + 6, Pintura::radial (x, y + 5, r + 7, { { 0, Color (0, 0, 0, .6f) }, { .85f, Color (0, 0, 0, .45f) }, { 1, Color (0, 0, 0, 0) } }));
		auto raya = [&] (float d0, float d1, float g, Color q) { l.linea (x + c0 * r * d0, y + s0 * r * d0, x + c0 * r * d1, y + s0 * r * d1, g, q); };
		auto dientes = [&] (float R, uint32_t q) { for (int i = 0; i < 40; i++) { const float t = i * PI_F / 20; l.circulo (x + R * std::cos (t), y + R * std::sin (t), 2.1f, Color::hex (q)); } };
		switch (c.mando) {
		case PLATA:
			if (alfa < .3f) { // apagada en Classic VCA
				l.circulo (x, y, r * .85f, Color::hex (0x050505)); l.circulo (x, y, r * .72f, Color::hex (0x2c2c2c)); l.circulo (x + c0 * r * .5f, y + s0 * r * .5f, 4, Color::hex (0x0c0c0c));
				break;
			}
			l.circulo (x, y, r + 1.5f, Color::hex (0x15171b));
			metal (x, y, r);
			raya (.6f, .92f, 2.2f, Color::hex (0x101010));
			break;
		case BARRA:
			l.circulo (x, y, r + 3, Color::hex (0x2c0d0e));
			l.circulo (x, y, r + 1.5f, Pintura::lineal (0, y - r, 0, y + r, { { 0, Color::hex (0xe9e4da) }, { 1, Color::hex (0x6a6354) } }));
			l.circulo (x, y, r, Pintura::funcion ([=] (float X, float Y) {
				const float dx = X - x, dy = Y - y, u = -dx * s0 + dy * c0, v = dx * c0 + dy * s0, q = std::fabs (u) / r, g = .36f - .05f * v / r;
				Color k;
				if (q < g) {
					k = mezcla (Color::hex (0x767060), Color::hex (0x5b5649), .5f - .5f * v / r);
					if (q > g - .035f) k = Color::hex (u * c0 < 0 ? 0xc9c3b2 : 0x3a362d);
				} else { // cara lateral: la de arriba refleja
					const float luz = (u > 0 ? 1 : -1) * -c0 * .5f + .5f + (u > 0 ? 1 : -1) * s0 * .35f, t = (q - g) / (1 - g);
					const float b = std::exp (-(t - .45f) * (t - .45f) / .035f) * std::clamp (luz, 0.f, 1.f);
					k = mezcla (mezcla (Color::hex (0x4d483c), Color::hex (0xa39b88), std::clamp (luz, 0.f, 1.f)), Color (1, 1, 1), b);
				}
				return k;
			}));
			l.circulo (x + c0 * r * .74f, y + s0 * r * .74f, 3.6f, Color::hex (0x35322a));
			l.circulo (x + c0 * r * .74f + .4f, y + s0 * r * .74f + .8f, 2.9f, Color::hex (0x8a8474));
			break;
		case FET: case DISCO:
			if (grande) {
				if (c.mando == FET) {
					l.circulo (x, y, r + 4, Pintura::funcion ([=] (float X, float Y) {
						const float d = std::hypot (X - x, Y - y) / r, t = (Y - y) / r;
						const float k = .045f + .13f * std::max (0.f, -t) + (t < -.25f ? .42f * (-t - .25f) * std::max (0.f, 1 - std::fabs (d - .9f) * 7) : 0) + (d > 1.03f ? .05f : 0);
						return Color (k, k, k);
					}));
				} else {
					l.circulo (x, y, r + 4, Color::hex (0x5f6062));
					l.circulo (x, y, r + 3, Pintura::funcion ([=] (float X, float Y) {
						const float a2 = std::atan2 (Y - y, X - x), k = .56f + .2f * std::pow (std::fabs (std::sin (a2 + .6f)), 3.f) - .1f * (Y - y) / r;
						return Color (k, k, k * 1.01f);
					}));
				}
				raya (.68f, .98f, 2.4f, Color::hex (c.mando == FET ? 0xffffff : 0x1a1a1a));
				l.circulo (x, y, r * .7f, Color::hex (0x0c0c0c));
				if (c.mando == DISCO) dientes (r * .66f, 0x050505);
				metal (x, y, r * .55f);
			} else {
				l.circulo (x, y, r + 1, Color::hex (0x0a0a0a));
				dientes (r + .6f, 0x0a0a0a); dientes (r - 1.5f, 0x262626);
				metal (x, y, r * .85f);
				l.arco (x + c0 * r * .53f, y + s0 * r * .53f, 3.8f, 0, 2 * PI_F, 1.7f, Color::hex (0x161616));
			}
			break;
		case AZUL: {
			const float R = r * .86f;
			l.circulo (x, y, r + 1.5f, Color::hex (0x2b2b2d));
			l.circulo (x, y, r, Pintura::lineal (0, y - r, 0, y + r, { { 0, Color::hex (0xffffff) }, { .5f, Color::hex (0xd5d3cd) }, { 1, Color::hex (0xa19f9a) } }));
			for (int i = 0; i < 6; i++) { const float t = a + i * PI_F / 3; l.linea (x + (r - 3) * std::cos (t), y + (r - 3) * std::sin (t), x + (r + 1) * std::cos (t), y + (r + 1) * std::sin (t), 4, Color::hex (0x55555a)); }
			l.circulo (x, y, R + 1.6f, Color::hex (0x1a1c22));
			l.circulo (x, y, R, Pintura::funcion ([=] (float X, float Y) { return aclara (mezcla (Color::hex (0x3b7cc4), Color::hex (0x235a9c), (Y - y) / (2 * R) + .5f), .05f * (azar ((int) (X * 2), (int) (Y * 2)) - .5f)); }));
			raya (0, .92f, 3.4f, Color::hex (0xffffff));
			break;
		}
		default: { // cabeza de pollo
			l.circulo (x, y, r, Pintura::lineal (0, y - r, 0, y + r, { { 0, Color::hex (0x5a5a5a) }, { .25f, Color::hex (0x2a2a2a) }, { 1, Color::hex (0x050505) } }));
			l.circulo (x, y, r * .76f, Color::hex (0x070707));
			for (int i = 0; i < 9; i++) { const float t = a + i * PI_F / 4.5f; l.circulo (x + r * .5f * std::cos (t), y + r * .5f * std::sin (t), r * .19f, Color::hex (0x181818)); }
			l.circulo (x, y, r * .5f, Pintura::lineal (0, y - r * .5f, 0, y + r * .5f, { { 0, Color::hex (0x3a3a3a) }, { 1, Color::hex (0x0d0d0d) } }));
			auto P = [&] (float d, float t) { return Punto { x + r * d * std::cos (a + PI_F + t), y + r * d * std::sin (a + PI_F + t) }; };
			Trazado t;
			const Punto p[6] = { P (.12f, -1.4f), P (.55f, -.62f), P (1.2f, -.44f), P (1.2f, .44f), P (.55f, .62f), P (.12f, 1.4f) };
			t.mover (p[0].x, p[0].y); t.linea (p[1].x, p[1].y); t.linea (p[2].x, p[2].y); t.linea (P (1.25f, 0).x, P (1.25f, 0).y);
			for (int i = 3; i < 6; i++) t.linea (p[i].x, p[i].y);
			l.rellenar (t, Pintura::lineal (p[0].x, p[0].y, P (1.2f, 0).x, P (1.2f, 0).y, { { 0, Color::hex (0x3c3c3c) }, { .6f, Color::hex (0x222222) }, { 1, Color::hex (0x161616) } }));
			raya (0, 1.12f, 4.2f, Color::hex (0xffffff));
		}
		}
	}

	struct Marca { const char* t; float g; }; // texto y grados desde arriba

	void perilla (int i, const char* titulo, float x, float y, float r, const std::vector<Marca>& ms, const std::vector<float>& rayas, const char* unidad = "", float alfa = 1, float ty = 0, float grados = 1000)
	{
		const float a = grados < 900 ? grados : ((float) e.params ()[i].a_normal (e.val (i)) - .5f) * 290;
		auto R = [] (float g) { return (g - 90) * PI_F / 180; };
		l.texto (may (titulo), x, y - (ty ? ty : r > 40 ? 79.f : 70.f), 14.6f, txt (alfa), Centro, c.boton == BLANCO ? .6f : .15f);
		const float R0 = r + (c.mando == BARRA || c.mando == FET || c.mando == DISCO || c.mando == AZUL ? r > 40 ? 11.5f : 8 : 5);
		for (float g : rayas) {
			const float q = R (g), co = std::cos (q), si = std::sin (q);
			if (c.mando == PLATA || c.mando == PICO) l.linea (x + co * R0, y + si * R0, x + co * (R0 + 5.5f), y + si * (R0 + 5.5f), 1.3f, num (alfa));
			else l.circulo (x + co * R0, y + si * R0, c.mando == AZUL ? 2.2f : 1.5f, num (alfa));
		}
		if (c.mando == PICO && grados > 900 && rayas.size () > 5) for (float g = -145; g <= 145.1f; g += 4.833f) {
			const float q = R (g), co = std::cos (q), si = std::sin (q);
			l.linea (x + co * R0, y + si * R0, x + co * (R0 + 3.6f), y + si * (R0 + 3.6f), .8f, num (alfa * .8f));
		}
		const float D = r + (r > 40 ? 25.f : 26.f);
		for (auto& m : ms) {
			const float q = R (m.g), w = l.ancho (m.t, 12.2f);
			l.texto (m.t, x + std::cos (q) * (D + std::max (0.f, w - 16) * .35f), y + std::sin (q) * D + 4.4f, 12.2f, num (alfa), Centro, c.boton == BLANCO ? .45f : 0);
		}
		if (*unidad) l.texto (unidad, x, y + r + (r > 40 ? 23.f : 24.f), 12, num (alfa), Centro, c.boton == BLANCO ? .45f : 0);
		cabeza (x, y, r, R (a), alfa);
		if (alfa < 1 && alfa > .3f) l.circulo (x, y, r + 2, Color::hex (c.fondo[1], .42f));
		if (raton && alfa == 1) e.zonas.push_back ({ Zona::Perilla, i, x - r, y - r, 2 * r, 2 * r, 0, 200 });
	}
	static std::vector<float> reparto (int n, float g = 145) { std::vector<float> v; for (int i = 0; i < n; i++) v.push_back (-g + 2 * g * i / (n - 1)); return v; }

	void caja (float x, float y, float w, const std::string& t)
	{
		l.rect (x - w / 2, y - 11, w, 22, c.paneles || c.boton == CREMA ? Color (0, 0, 0, .06f) : Color (0, 0, 0, .3f));
		if (c.paneles || c.boton == CREMA) l.marco (x - w / 2, y - 11, w, 22, 0, 1, Color (0, 0, 0, .35f));
		l.texto (t, x, y + 5, 14, c.paneles || c.boton == CREMA ? Color::hex (0x222222) : Color::hex (0xe6e6e6), Centro, .2f);
	}

	// —— Medidores de los lados ——
	static float altura (float d)
	{
		static const float M[11] = { 3, 0, -3, -6, -9, -12, -18, -24, -30, -40, -60 };
		if (d >= 3) return 136;
		for (int i = 0; i < 10; i++) if (d >= M[i + 1]) return 136 + 36.05f * (i + (M[i] - d) / (M[i] - M[i + 1]));
		return 496.5f;
	}
	void escala_lado (float x)
	{
		static const char* T[11] = { "+3", "0", "-3", "-6", "-9", "-12", "-18", "-24", "-30", "-40", "-60" };
		for (int i = 0; i < 11; i++) {
			const float y = 136 + 36.05f * i;
			l.texto (T[i], x - 17, y + 4.5f, 12.2f, num (), Der);
			l.rect (x + 12, y - .5f, 6, 1.1f, num (.8f));
		}
		for (float d : { -11.f, 3.f }) l.rect (x + d - 1, 134, 9.5f, 364, Pintura::lineal (x + d - 1, 0, x + d + 8, 0, { { 0, Color::hex (0x000000, .55f) }, { .35f, Color::hex (c.canal) }, { 1, Color::hex (c.canal) } }));
	}
	void nivel (float x, float izq, float der)
	{
		for (int k = 0; k < 2; k++) {
			const float y = altura (k ? der : izq), X = x + (k ? 3 : -11);
			if (y > 496) continue;
			l.rect (X, y, 7.5f, 496.5f - y, Pintura::lineal (0, 136, 0, 496, { { 0, Color::hex (0xf04838) }, { .1f, Color::hex (0xf08a30) }, { .16f, Color::hex (0xe8d040) }, { .34f, Color::hex (0xb4dc3c) }, { .5f, Color::hex (0x58c83c) }, { 1, Color::hex (0x3a9c34) } }));
		}
	}

	// —— Pantalla ——
	void marco_pantalla ()
	{
		l.rect (150, 98, 590, 230, Pintura::lineal (0, 98, 0, 328, { { 0, Color::hex (c.marco[0]) }, { 1, Color::hex (c.marco[1]) } }));
		if (c.boton == ROJO) l.rect (150, 98, 590, 230, Pintura::funcion ([] (float x, float y) { return Color (0, 0, 0, .12f + .2f * veta (x, y)); }));
		l.marco (150, 98, 590, 230, 0, 1.2f, Color (0, 0, 0, .5f));
		const Color a = Color::hex (c.pantalla[0]), b = Color::hex (c.pantalla[1]);
		l.rect (168.5f, 116.5f, 553, 193, Color (0, 0, 0, .7f));
		l.rect (170.5f, 118.5f, 549, 189, Pintura::funcion ([=] (float x, float y) {
			const float u = (x - 445) / 300, v = (y - 190) / 170, d = std::min (1.f, u * u + v * v * .75f);
			return aclara (mezcla (a, b, d), .03f * (azar ((int) (x * 1.5f), (int) (y * 1.5f)) - .5f));
		}));
	}
	void conmutador (int i)
	{
		const Color r = Color::hex (c.raya), f = Color::hex (c.pantalla[0]);
		const int v = (int) std::lround (e.val (i));
		const bool negra = c.boton == BLANCO;
		l.redondo (325 + 121 * v, 128.5f, 121, 27, 2, negra ? Color::hex (0x6e6e6e) : r.alfa (c.boton == AMBAR ? 1 : .92f));
		l.marco (325, 128.5f, 242, 27, 2, 2, negra ? Color::hex (0x6e6e6e) : r);
		for (int k = 0; k < 2; k++) {
			l.texto (k ? "Graph" : "Meter", 385.5f + 121 * k, 148, 20, k == v ? negra ? Color::hex (0x1c1c1c) : f : r, Centro);
			e.zonas.push_back ({ Zona::Opcion, i, 325.f + 121 * k, 128, 121, 28, (double) k });
		}
	}
	static float giro (float gr) // grados de la aguja para gr dB de reducción
	{
		if (gr <= 10) return 47.8f - 4.78f * std::max (0.f, gr);
		return gr <= 30 ? -1.59f * (gr - 10) : -31.9f - .795f * (std::min (gr, 50.f) - 30);
	}
	void escala_aguja ()
	{
		const Color r = Color::hex (c.raya);
		auto P = [] (float g, float d) { const float a = (g - 90) * PI_F / 180; return Punto { 443 + d * std::cos (a), 434 + d * std::sin (a) }; };
		auto arco = [] (float g) { // distancia del eje al arco de la escala
			const float a = g * PI_F / 180, cy = -std::cos (a), oy = 163.5f; // centro del arco, por debajo del eje
			const float b = -cy * oy;
			return -b + std::sqrt (b * b - oy * oy + 361.5f * 361.5f);
		};
		const bool negra = c.boton == BLANCO;
		if (!negra) { std::vector<Punto> v; for (float g = -47.8f; g <= 47.81f; g += 1.2f) v.push_back (P (g, arco (g))); v.push_back (P (47.8f, arco (47.8f))); l.trazar (v, 2, r); }
		auto raya = [&] (float gr, float largo) { const float g = giro (gr), d = arco (g); const Punto a = P (g, d), b = P (g, d + largo); l.linea (a.x, a.y, b.x, b.y, negra ? 1.4f : 1.9f, r); };
		for (int i = 0; i <= 10; i++) raya (i, negra ? 27 : i % 5 ? 12 : 35);
		raya (20, negra ? 27 : 12); raya (30, negra ? 27 : 12); raya (50, negra ? 30 : 35);
		static const std::pair<const char*, Punto> T[7] = { { "-50", { 234, 247 } }, { "-30", { 305, 218 } }, { "-20", { 373, 203 } }, { "-10", { 440, 196 } }, { "-5", { 542, 207 } }, { "0", { 649, 250 } } };
		for (int i = 0; i < 6; i++) l.texto (T[i].first, T[i].second.x, T[i].second.y, 20, r, Centro);
	}
	void aguja (float gr)
	{
		const float a = (giro (gr) - 90) * PI_F / 180, co = std::cos (a), si = std::sin (a);
		l.recortar (170.5f, 118.5f, 549, 189);
		auto P = [&] (float d, float n) { return Punto { 443 + d * co - n * si, 434 + d * si + n * co }; };
		for (int k = 0; k < 2; k++) {
			const float o = k ? 0 : 3; // sombra y aguja
			Trazado t;
			const Punto q[4] = { P (60, -4.5f), P (258, -.7f), P (258, .7f), P (60, 4.5f) };
			for (auto& p : q) t.linea (p.x + o, p.y + o);
			l.rellenar (t, k ? Color::hex (c.aguja) : Color (0, 0, 0, .18f));
		}
		l.sin_recorte ();
	}
	void rejilla ()
	{
		const Color r = Color::hex (c.raya);
		for (auto p : { std::pair<float, float> { 210, 129 }, { 351, 311 }, { 667, 14 } }) l.rect (p.first, 165, p.second, 125, Color (0, 0, 0, c.boton == BLANCO ? .35f : .14f));
		static const char* T[5] = { "dB", "-10", "-20", "-30", "-40" };
		for (int i = 0; i < 5; i++) {
			const float y = 165 + 31.2f * i;
			if (i < 4) l.texto (T[i], 205, y + 4.5f, 12, r, Der);
			l.texto (T[i], i ? 712 : 706, y + 4.5f, 12, r, i ? Der : Der);
			if (i) { l.rect (210, y, 129, .8f, r.alfa (.25f)); l.rect (351, y, 311, .8f, r.alfa (.2f)); }
			l.rect (210 + 32.2f * i, 165, .8f, 125, r.alfa (.25f));
		}
		static const char* X[5] = { "-40", "-30", "-20", "-10", "0" };
		for (int i = 0; i < 5; i++) l.texto (X[i], 210 + 32 * i - (i ? 0 : 12), 302, 12, r, Centro);
	}
};

} // namespace ol
