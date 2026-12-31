// El aspecto común de los dos EVOC 20: chapa martillada, mandos cromados, bolas y rótulos de cristal.
#pragma once
#include "evoc.hpp"

namespace ol { namespace evoc {

inline Color h (uint32_t c, float a = 1) { return Color::hex (c, a); }
const Color CIAN = Color::hex (0x72e6ee), LIMA = Color::hex (0x4fe03f), ORO = Color::hex (0xd9ea3a), LETRA = Color::hex (0xc6cdd3), NEGRA = Color::hex (0x14191e);

/** Relieve suave y repetible entre −1 y 1. */
inline float grano (float x, float y)
{
	auto r = [] (int i, int j) { uint32_t n = (uint32_t) i * 374761393u + (uint32_t) j * 668265263u; n = (n ^ n >> 13) * 1274126177u; return ((n ^ n >> 16) & 0xffff) / 32767.5f - 1; };
	auto capa = [&] (float u, float v) {
		const int i = (int) std::floor (u), j = (int) std::floor (v);
		float a = u - i, b = v - j;
		a = a * a * (3 - 2 * a); b = b * b * (3 - 2 * b);
		return (r (i, j) * (1 - a) + r (i + 1, j) * a) * (1 - b) + (r (i, j + 1) * (1 - a) + r (i + 1, j + 1) * a) * b;
	};
	auto alto = [&] (float u, float v) { return .6f * capa (u / 5, v / 4.4f) + .4f * capa (u / 2.3f + 40, v / 2.3f); };
	return std::clamp ((alto (x + .8f, y + .8f) - alto (x - .8f, y - .8f)) * 1.1f, -1.f, 1.f);
}
inline Color con_grano (Color c, float x, float y, float k = .03f) { const float g = grano (x, y) * k; return Color (std::clamp (c.r + g, 0.f, 1.f), std::clamp (c.g + g, 0.f, 1.f), std::clamp (c.b + g, 0.f, 1.f), c.a); }

/** Chapa de fondo: más clara a la izquierda. */
inline void chapa (Lienzo& l, float w, float H)
{
	const Color a = h (0x65757f), b = h (0x444f58);
	l.rect (0, 0, w, H, Pintura::funcion ([=] (float x, float y) { return con_grano (mezcla (a, b, std::clamp (x / w * .95f + y / H * .12f, 0.f, 1.f)), x, y); }));
	l.rect (0, 0, w, 1, h (0x10151a, .75f));
	l.rect (0, 1, w, 1, h (0xa9b7c1, .25f));
	l.rect (0, H - 1, w, 1, h (0x10151a, .5f));
}
/** Pieza en relieve con borde claro arriba y oscuro abajo. */
inline void pieza (Lienzo& l, const std::vector<Punto>& v, Color arriba, Color abajo, float y0, float y1)
{
	Trazado t;
	t.partes.push_back (v);
	l.rellenar (t, Pintura::funcion ([=] (float x, float y) { return con_grano (mezcla (arriba, abajo, std::clamp ((y - y0) / (y1 - y0), 0.f, 1.f)), x, y); }));
}
inline void curva (std::vector<Punto>& v, float x, float y, float r, float a, float b, int n = 40)
{
	for (int i = 0; i <= n; i++) { const float k = a + (b - a) * i / n; v.push_back ({ x + r * std::cos (k), y + r * std::sin (k) }); }
}

inline void rotulo (Lienzo& l, const std::string& t, float x, float y, float tam = 9.2f, Alinear al = Centro)
{
	const float aire = -.052f * tam; // letra estrecha
	l.texto (t, x, y + .9f, tam, Color (0, 0, 0, .4f), al, .3f, aire);
	l.texto (t, x, y, tam, LETRA, al, .3f, aire);
}
inline void marca (Lienzo& l, const std::string& t, float x, float y, float tam = 8, Alinear al = Centro) { l.texto (t, x, y, tam, NEGRA, al, .2f); }

/** Bola cromada. */
inline void bola (Lienzo& l, float x, float y, float r = 5.6f)
{
	l.circulo (x + 1.4f, y + 1.6f, r + .8f, Color (0, 0, 0, .28f));
	l.circulo (x, y, r, Pintura::radial (x - r * .35f, y - r * .4f, r * 1.75f, { { 0, h (0xe9e9ec) }, { .28f, h (0xb4b5ba) }, { .6f, h (0x6c6c72) }, { .85f, h (0x2b2c31) }, { 1, h (0x1b1c20) } }));
}

struct Mando { float x, y, r = 20; Color luz = LIMA; float desde = .5f; float n = -1; float recorrido = 160; };

/** Mando cromado con el arco de luz en el surco. */
inline void mando (Efecto& e, Lienzo& l, int i, const Mando& m)
{
	const float n = m.n >= 0 ? m.n : (float) e.params ()[i].a_normal (e.val (i)), k = m.r / 20;
	auto ang = [] (float v) { return -PI_F * 1.25f + PI_F * 1.5f * v; };
	const float x = m.x, y = m.y, a = ang (n), d = ang (m.desde);
	l.circulo (x + 1.2f * k, y + 1.6f * k, 20.6f * k, Color (0, 0, 0, .18f));
	l.circulo (x, y, 20.3f * k, Pintura::lineal (x - 13 * k, y - 15 * k, x + 13 * k, y + 15 * k, { { 0, h (0x3b444c) }, { .45f, h (0x55616b) }, { 1, h (0x9aabb8) } }));
	l.circulo (x, y, 19.2f * k, Pintura::lineal (x - 13 * k, y - 14 * k, x + 13 * k, y + 14 * k, { { 0, h (0xaaadb2) }, { .3f, h (0x8a8c91) }, { .7f, h (0x6c6d72) }, { 1, h (0x8f9197) } }));
	l.arco (x, y, 15.4f * k, 0, 2 * PI_F, 3.6f * k, Pintura::lineal (x - 11 * k, y - 11 * k, x + 11 * k, y + 11 * k, { { 0, h (0x4e4f53) }, { .5f, h (0x5e5f64) }, { 1, h (0x7c7e84) } }));
	if (std::fabs (a - d) > .02f) l.arco (x, y, 15.4f * k, std::min (a, d), std::max (a, d), 2.8f * k, m.luz);
	l.linea (x + 13.4f * k * std::cos (a), y + 13.4f * k * std::sin (a), x + 19 * k * std::cos (a), y + 19 * k * std::sin (a), 2.2f * k, Color (0, 0, 0, .35f));
	l.linea (x + 13.4f * k * std::cos (a), y + 13.4f * k * std::sin (a), x + 19 * k * std::cos (a), y + 19 * k * std::sin (a), 1.1f * k, h (0xd8dade));
	// cuerpo: sombra a la derecha y brillo a la izquierda y arriba
	l.circulo (x + 2.6f * k, y + 3 * k, 13 * k, Pintura::radial (x + 2.6f * k, y + 3 * k, 13 * k, { { 0, Color (0, 0, 0, .75f) }, { .8f, Color (0, 0, 0, .55f) }, { 1, Color (0, 0, 0, 0) } }));
	l.circulo (x, y, 12.2f * k, Pintura::funcion ([=] (float X, float Y) {
		const float u = (X - x) / (12.2f * k), v = (Y - y) / (12.2f * k), q = std::hypot (u, v), s = (-u - v * .9f) * .72f; // 1 hacia arriba a la izquierda
		const float cono = .5f + .5f * std::sin (std::atan2 (v, u) * 2 + 2.6f) * .35f;
		const float c = std::clamp (.38f + s * .52f / std::max (.55f, q) + (cono - .5f) * .3f - (q > .85f ? (q - .85f) * 1.6f : 0), .1f, .92f);
		return Color (c, c, c * 1.012f);
	}));
	l.circulo (x + .4f * k, y + .5f * k, 6.8f * k, Color (0, 0, 0, .25f));
	l.circulo (x, y, 6.2f * k, Pintura::lineal (x - 4 * k, y - 5 * k, x + 4 * k, y + 5 * k, { { 0, h (0x7a7b7e) }, { .5f, h (0x858689) }, { 1, h (0x8d8e91) } }));
	e.zonas.push_back ({ Zona::Perilla, i, x - 20 * k, y - 20 * k, 40 * k, 40 * k, 0, m.recorrido });
}
/** Las rayitas de los extremos de un mando. */
inline void topes (Lienzo& l, float x, float y, float r = 20)
{
	for (int s : { -1, 1 }) {
		const float a = PI_F / 2 + s * PI_F / 4;
		l.linea (x + (r + 1.5f) * std::cos (a), y + (r + 1.5f) * std::sin (a), x + (r + 5) * std::cos (a), y + (r + 5) * std::sin (a), 1.1f, s > 0 ? NEGRA : h (0x8b9ba7));
	}
}

/** Ventanita negra con el valor. */
inline void cristal (Lienzo& l, float x, float y, float w, float H)
{
	l.redondo (x - .8f, y - .6f, w + 1.6f, H + 1.8f, 4.6f, h (0x8d9dab, .4f));
	l.redondo (x, y, w, H, 4, h (0x040605));
}
inline void ventanita (Efecto& e, Lienzo& l, int i, float x, float y, float w, float H, Color c, const std::string& t, Zona::Tipo tipo, float tam = 9.8f)
{
	cristal (l, x, y, w, H);
	l.texto (t, x + w / 2, y + H / 2 + tam * .36f, tam, c, Centro, .12f);
	e.zonas.push_back ({ tipo, i, x, y, w, H, 0, tipo == Zona::Vertical ? 160.f : 200.f });
}
/** Forma de la banda de un extremo: campana o rampa. */
inline void forma (Efecto& e, Lienzo& l, int i, float x, float y, bool baja, Color c = LIMA)
{
	cristal (l, x, y, 20.4f, 11);
	const float a = x + 3.4f, b = x + 17, t = y + 2.8f, s = y + 8.6f;
	if (e.val (i) < .5) l.trazar ({ { a, s }, { a + 1.6f, s - .8f }, { a + 3.8f, t + .4f }, { a + 5.2f, t }, { b - 5.2f, t }, { b - 3.8f, t + .4f }, { b - 1.6f, s - .8f }, { b, s } }, 1.1f, c);
	else if (baja) l.trazar ({ { a, t }, { b - 6, t }, { b - 4.4f, t + .4f }, { b - 1.6f, s - .8f }, { b, s } }, 1.1f, c);
	else l.trazar ({ { a, s }, { a + 1.6f, s - .8f }, { a + 4.4f, t + .4f }, { a + 6, t }, { b, t } }, 1.1f, c);
	e.zonas.push_back ({ Zona::Boton, i, x, y, 20.4f, 11 });
}

/** Ranura horizontal con luz hasta la bola. */
inline void ranura (Efecto& e, Lienzo& l, int i, float x, float y, float w, Color c)
{
	const float X = x + w * (float) e.params ()[i].a_normal (e.val (i));
	l.redondo (x - 5, y - 3.8f, w + 9, 4.6f, 1.6f, h (0x2a333c, .8f));
	l.redondo (x - 5, y + .6f, w + 9, 4, 1.8f, h (0x8fa3b3, .75f));
	l.rect (x - 3, y - 1.3f, w + 5, 2.4f, h (0x050708));
	if (X > x + 1) l.rect (x - 3, y - 1.2f, X - x + 3, 2.2f, c);
	bola (l, X, y - .3f);
	e.zonas.push_back ({ Zona::Horizontal, i, x - 6, y - 7, w + 12, 14, 0, w });
}
/** Ranura vertical; devuelve la altura de la bola. */
inline void ranura_v (Efecto& e, Lienzo& l, int i, float x, float y, float H, Color c)
{
	const float Y = y + H * (1 - (float) e.params ()[i].a_normal (e.val (i)));
	l.redondo (x - 5.8f, y - 6, 6.6f, H + 12, 2, h (0x232b32, .85f));
	l.redondo (x + 1, y - 4, 5.4f, H + 11, 2, h (0x8499aa, .6f));
	l.rect (x - 1.3f, y - 1, 2.6f, H + 4, h (0x050708));
	l.rect (x - 1.2f, Y, 2.4f, y + H + 2 - Y, c);
	bola (l, x - .2f, Y);
	e.zonas.push_back ({ Zona::Vertical, i, x - 8, y - 6, 16, H + 12, 0, H });
}

/** Barra de frecuencias: cada extremo recorre la barra entera con su propia escala. */
struct Franja {
	float x, y, w; // de bola a bola y altura del centro
	int bajo, alto, id;
	int _cual = 0; float _x = 0; double _a = 0, _b = 0;
	void pintar (Efecto& e, Lienzo& l) const
	{
		const float a = x + w * (float) e.params ()[bajo].a_normal (e.val (bajo)), b = x + w * (float) e.params ()[alto].a_normal (e.val (alto));
		l.redondo (x - 8, y - 5.2f, w + 16, 7, 3, h (0x3b464f, .85f));
		l.redondo (x - 8, y + 1, w + 16, 6, 3, h (0x8fa2b0, .7f));
		l.rect (x - 5, y - 1.4f, w + 10, 2.6f, h (0x07090b));
		if (b > a + 4) {
			l.rect (a, y - 7.4f, b - a, 14.6f, Pintura::lineal (0, y - 7.4f, 0, y + 7.2f, { { 0, h (0x0b1a33) }, { .1f, h (0x06234d) }, { .25f, h (0x286496) }, { .42f, h (0x72e1f5) }, { .52f, h (0x6ee2f1) }, { .7f, h (0x2f6aa5) }, { .9f, h (0x07285d) }, { 1, h (0x050a0e) } }));
			bola (l, a - 4, y, 6.6f); bola (l, b + 3, y, 6.6f);
			l.rect (a - .4f, y - 6.6f, 1, 13, CIAN); l.rect (b - .6f, y - 6.6f, 1, 13, CIAN);
		} else {
			bola (l, (a + b) / 2, y, 8);
			l.rect ((a + b) / 2 - .7f, y - 7, 1.4f, 14, CIAN);
		}
		e.zonas.push_back ({ Zona::Raton, id, x - 12, y - 9, w + 24, 18 });
	}
	void raton (Efecto& e, int fase, float X)
	{
		auto& p = e.params ();
		if (!fase) {
			_a = p[bajo].a_normal (e.val (bajo)); _b = p[alto].a_normal (e.val (alto)); _x = X;
			const float a = x + w * (float) _a, b = x + w * (float) _b;
			_cual = b > a + 24 && X > a + 8 && X < b - 8 ? 2 : std::fabs (X - a) < std::fabs (X - b) || (b <= a && X < (a + b) / 2) ? 0 : 1;
			return;
		}
		double d = (X - _x) / w;
		if (_cual == 2) d = std::clamp (d, -std::min (_a, _b), 1 - std::max (_a, _b));
		if (_cual != 1) e.mandar.push_back ({ bajo, p[bajo].a_valor (_a + d) });
		if (_cual) e.mandar.push_back ({ alto, p[alto].a_valor (_b + d) });
	}
};

/** Dibujitos de las siete ondas, centrados. */
inline void onda (Lienzo& l, int i, float x, float y, Color c, float g = 1.1f)
{
	static const std::vector<Punto> O[7] = {
		{ { -5, .8f }, { -2.4f, -2.2f }, { 2.4f, 2.4f }, { 5, -.6f } },
		{ { -3.4f, 3 }, { -3.4f, -3 }, { 3.6f, 3 } },
		{ { -3.6f, 3 }, { 3.4f, -3 }, { 3.4f, 3 } },
		{ { -4.4f, 2.6f }, { -4.4f, -2.6f }, { .2f, -2.6f }, { .2f, 2.6f }, { 4.4f, 2.6f }, { 4.4f, -2.6f } },
		{ { -4.4f, 0 }, { -4.4f, 2.8f }, { 0, 2.8f }, { 0, -2.8f }, { 4.4f, -2.8f }, { 4.4f, 0 } },
		{ { -5, .6f }, { -2.6f, .6f }, { -2.6f, 3 }, { -.2f, 3 }, { -.2f, -1.6f }, { 2, -1.6f }, { 2, -3.2f }, { 4.6f, -3.2f } },
		{ { -5, .4f }, { -3.6f, .2f }, { -2.4f, 2.4f }, { -1.2f, 2 }, { 0, -2.6f }, { 1.4f, -2.8f }, { 2.6f, 2 }, { 3.6f, 1.8f }, { 5, -.6f } } };
	std::vector<Punto> v = O[i];
	for (auto& p : v) { p.x += x; p.y += y; }
	l.trazar (v, g, c);
}

} } // namespace ol::evoc
