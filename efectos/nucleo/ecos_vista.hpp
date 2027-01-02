// Dibujo común de los ecos azules: perilla de tiempo con su corona de notas, barras y deslizador de dos cortes.
#pragma once
#include "piezas.hpp"
#include "retardo.hpp"

namespace ol {

const Color CELESTE = Color::hex (0x8fcbf2), CLARO = Color::hex (0xb9bcc9);

inline void titular (Lienzo& l, const char* t, float x, float y) { l.texto (t, x, y, 20.4f, CELESTE, Centro); }
inline void raya (Lienzo& l, float x, float y, float w, float h)
{
	// se apaga hacia las puntas
	const bool v = h > w;
	l.rect (x, y, v ? .9f : w, v ? h : .9f, Pintura::lineal (x, y, v ? x : x + w, v ? y + h : y, { { 0, Color (1, 1, 1, .03f) }, { .15f, Color (1, 1, 1, .13f) }, { .85f, Color (1, 1, 1, .13f) }, { 1, Color (1, 1, 1, .02f) } }));
}

/** Nota: 0 semicorchea, 1 corchea, 2 negra, 3 blanca, 4 redonda. (x, y) es el centro de la cabeza. */
inline void figura (Lienzo& l, int cual, float x, float y, Color c)
{
	Trazado t;
	const float a = cual == 4 ? 3.6f : 3.5f, b = 2.5f, g = cual == 4 ? 0 : -.35f;
	auto elipse = [&] (float a, float b, float g) { for (int i = 0; i < 28; i++) { const float q = 2 * PI_F * i / 28, u = a * std::cos (q), v = b * std::sin (q), X = x + u * std::cos (g) - v * std::sin (g), Y = y + u * std::sin (g) + v * std::cos (g); i ? t.linea (X, Y) : t.mover (X, Y); } };
	if (cual >= 3) {
		std::vector<Punto> p;
		for (int i = 0; i < 28; i++) { const float q = 2 * PI_F * i / 28, u = (a - .4f) * std::cos (q), v = (b - .4f) * std::sin (q); p.push_back ({ x + u * std::cos (g) - v * std::sin (g), y + u * std::sin (g) + v * std::cos (g) }); }
		l.trazar (p, .95f, c, true);
	} else { elipse (a, b, g); l.rellenar (t, c); }
	if (cual == 4) return;
	l.linea (x + 3.1f, y - .8f, x + 3.1f, y - 9.4f, .9f, c);
	for (int k = 0; k < 2 - cual; k++) l.linea (x + 3.1f, y - 9.2f + k * 2.6f, x + 6.6f, y - 5.6f + k * 2.6f, .95f, c);
}

/** Corona de puntos y notas alrededor de la perilla de tiempo: cada paso, 20 grados desde los 137. */
inline void corona (Lienzo& l, float x, float y, float r, const std::vector<std::pair<int, int>>& notas, int pasos = 14, float giro = 137, float por = 20)
{
	const float R = r * 1.28f;
	for (int k = 0; k < pasos; k++) {
		const float a = (giro + por * k) * PI_F / 180, c = std::cos (a), s = std::sin (a);
		int f = -1;
		for (auto& n : notas) if (n.first == k) f = n.second;
		if (f < 0) l.circulo (x + R * c, y + R * s, .85f, CLARO);
		else figura (l, f, x + r * 1.42f * c - 1.5f, y + r * 1.42f * s + 4.5f + (std::fabs (s) < .3f ? -.5f : 0), CLARO);
	}
}

/** Perilla de tiempo: con el tempo mueve la nota; sin él, los milisegundos. n es la posición de la aguja. */
inline void perilla_tiempo (Efecto& e, Lienzo& l, float x, float y, float r, int param, float a0, float a)
{
	const float g = r * .125f;
	l.circulo (x, y, r, Pintura::lineal (0, y - r, 0, y + r, { { 0, Color::hex (0x46505e) }, { .5f, Color::hex (0x414b59) }, { 1, Color::hex (0x37414f) } }));
	l.arco (x, y, r, a0, PI_F * 7 / 3 + (a0 > PI_F * .7f ? -.35f : 0), g * .42f, Color (0, 0, 0, .95f));
	l.arco (x, y, r, a0, a, g, VERDE);
	l.linea (x, y, x + (r + g * .3f) * std::cos (a), y + (r + g * .3f) * std::sin (a), r * .035f, VERDE);
	e.zonas.push_back ({ Zona::Perilla, param, x - r * 1.1f, y - r * 1.1f, r * 2.2f, r * 2.2f, 0, 200 });
}

/** Nota y desviación en la corona: ángulo de la aguja. */
inline float angulo_nota (int nota, double desvio, float giro, float por) { return std::clamp (giro + por * (float) (nota + 3 * std::log2 (1 + desvio / 100)), 120.f, 420.f) * PI_F / 180; }

/** Valor que se arrastra en vertical, con su título encima. */
inline void valor (Efecto& e, Lienzo& l, int i, const char* titulo, float x, float y, float k = 1)
{
	const Param& p = e.params ()[i];
	std::string t = p.texto (e.val (i), false);
	if (e.val (i) > 0) t = "+" + t;
	l.texto (titulo, x, y - 16, 11.4f, GRIS.alfa (k), Centro);
	cifra (l, t, p.unidad, x, y, 14.5f, VERDE.alfa (k));
	if (k > .6f) e.zonas.push_back ({ Zona::Vertical, i, x - 34, y - 14, 68, 19, 0, 200 });
}

/** Botón que deja el parámetro en un valor. */
inline void boton_a (Efecto& e, Lienzo& l, const char* t, float x, float y, float w, float h, int i, double v)
{
	l.redondo (x - w / 2, y - h / 2, w, h, 2.5f, Pintura::lineal (0, y - h / 2, 0, y + h / 2, { { 0, Color::hex (0x46546b, .55f) }, { 1, Color::hex (0x3b485d, .55f) } }));
	l.texto (t, x, y + 4, 11.2f, Color::hex (0xb3bcc6), Centro);
	e.zonas.push_back ({ Zona::Opcion, i, x - w / 2, y - h / 2, w, h, v });
}

/** Botones de dibujo: eslabones, nota del tempo e inversión de fase. */
inline Color boton_dibujo (Lienzo& l, bool si, float x, float y, float w = 27, float h = 21)
{
	l.redondo (x - w / 2, y - h / 2, w, h, 2.5f, si ? Pintura (Color::hex (0x17212e)) : Pintura::lineal (0, y - h / 2, 0, y + h / 2, { { 0, Color::hex (0x46546b, .62f) }, { 1, Color::hex (0x3b485d, .62f) } }));
	return si ? VERDE : Color::hex (0x9aa5b1);
}
inline Color boton_dibujo (Efecto& e, Lienzo& l, int i, float x, float y, float w = 27, float h = 21)
{
	e.zonas.push_back ({ Zona::Boton, i, x - w / 2, y - h / 2, w, h });
	return boton_dibujo (l, e.val (i) > .5, x, y, w, h);
}
inline void enlace (Efecto& e, Lienzo& l, int i, float x, float y)
{
	const Color c = boton_dibujo (e, l, i, x, y);
	auto eslabon = [&] (float cx, float cy) {
		std::vector<Punto> p;
		const float a = 1.9f, r = 2.4f, g = -.72f;
		for (int k = 0; k < 32; k++) {
			const float q = 2 * PI_F * k / 32, u = r * std::cos (q) + (std::cos (q) >= 0 ? a : -a), v = r * std::sin (q);
			p.push_back ({ cx + u * std::cos (g) - v * std::sin (g), cy + u * std::sin (g) + v * std::cos (g) });
		}
		l.trazar (p, 1.05f, c, true);
	};
	eslabon (x - 2, y + 1.7f);
	eslabon (x + 2.1f, y - 1.7f);
}
inline void boton_nota (Efecto& e, Lienzo& l, int i, float x, float y) { figura (l, 1, x - 2, y + 4.3f, boton_dibujo (e, l, i, x, y)); }
inline void boton_fase (Efecto& e, Lienzo& l, int i, float x, float y)
{
	const Color c = boton_dibujo (e, l, i, x, y);
	std::vector<Punto> p;
	for (int k = 0; k < 32; k++) p.push_back ({ x + 4.6f * std::cos (2 * PI_F * k / 32), y + 4.6f * std::sin (2 * PI_F * k / 32) });
	l.trazar (p, 1, c, true);
	l.linea (x, y - 6.6f, x, y + 6.6f, 1, c);
}

/** Tirador traslúcido de los deslizadores. */
inline void pomo_v (Lienzo& l, float x, float y) { l.redondo (x - 3.6f, y - 11, 7.2f, 22, .8f, Color::hex (0x8fa39f, .42f)); l.rect (x - .5f, y - 8.5f, 1, 17, Color::hex (0xb5cfc2, .9f)); }
inline void pomo_h (Lienzo& l, float x, float y) { l.redondo (x - 11.3f, y - 3.6f, 22.6f, 7.2f, .8f, Color::hex (0x8fa39f, .42f)); l.rect (x - 8.5f, y - .5f, 17, 1, Color::hex (0xb5cfc2, .9f)); }

/** Barra vertical; desde es el normal en que empieza la luz. */
inline void barra (Efecto& e, Lienzo& l, int i, const char* titulo, float x, float y0, float y1, float k = 1, float desde = 0, bool signo = false)
{
	const Param& p = e.params ()[i];
	const float y = y1 - (y1 - y0) * (float) p.a_normal (e.val (i)), d = y1 - (y1 - y0) * desde;
	std::string t = p.texto (e.val (i), false);
	if (signo && e.val (i) > 0) t = "+" + t;
	l.texto (titulo, x - 1, y0 - 27.5f, 11.4f, GRIS.alfa (k), Centro);
	cifra (l, t, p.unidad, x - 1, y0 - 10, 14.8f, VERDE.alfa (k));
	l.rect (x - 1, y0, 2, y1 - y0, Color (0, 0, 0, .85f * (k < 1 ? .5f : 1)));
	pomo_h (l, x, y);
	l.rect (x - 2, std::min (y, d), 4, std::fabs (d - y), VERDE.alfa (k));
	if (k > .4f) e.zonas.push_back ({ Zona::Vertical, i, x - 13, y0 - 6, 26, y1 - y0 + 12, 0, y1 - y0 });
}

/** Perilla de fase: da la vuelta entera, con el cero arriba. */
inline void perilla_fase (Efecto& e, Lienzo& l, int i, float x, float y, float r, const std::string& t, const char* titulo = "Phase", float baja = 0)
{
	const float a = -PI_F / 2 + PI_F * (float) e.val (i) / 180, d = -PI_F / 2, g = r * .15f;
	l.circulo (x, y, r, Pintura::lineal (0, y - r, 0, y + r, { { 0, Color::hex (0x3c4a5e) }, { 1, Color::hex (0x37414f) } }));
	l.arco (x, y, r, 0, 2 * PI_F, g * .42f, Color (0, 0, 0, .95f));
	if (a != d) l.arco (x, y, r, std::min (a, d), std::max (a, d), g, VERDE);
	l.linea (x, y, x + (r + g * .3f) * std::cos (a), y + (r + g * .3f) * std::sin (a), r * .045f, VERDE);
	l.texto (titulo, x, y - r * 1.2f - 23.2f + baja, 11, GRIS, Centro);
	cifra (l, t, "°", x, y - r * 1.2f - 6.6f + baja, 14.5f, VERDE);
	e.zonas.push_back ({ Zona::Perilla, i, x - r * 1.15f, y - r * 1.15f, r * 2.3f, r * 2.3f, 0, 240 });
}

/** Deslizador de reparto: a la izquierda uno, a la derecha otro. */
inline void reparto (Efecto& e, Lienzo& l, int i, const char* titulo, float x0, float x1, float y, float xa, float xt, float xb, float yt)
{
	const float n = (float) e.params ()[i].a_normal (e.val (i)), m = (x0 + x1) / 2, x = x0 + (x1 - x0) * n;
	char a[8], b[8];
	snprintf (a, sizeof a, "%.0f", 100 - 100 * n); snprintf (b, sizeof b, "%.0f", 100 * n);
	cifra (l, a, "%", xa, yt, 14.5f, VERDE); cifra (l, b, "%", xb, yt, 14.5f, VERDE);
	l.texto (titulo, xt, yt + .7f, 11, GRIS, Centro);
	l.rect (x0, y - 1, x1 - x0, 2, Color (0, 0, 0, .85f));
	pomo_v (l, x, y);
	l.rect (std::min (x, m), y - 1.6f, std::fabs (x - m), 3.2f, VERDE);
	e.zonas.push_back ({ Zona::Horizontal, i, x0 - 6, y - 11, x1 - x0 + 12, 22, 0, x1 - x0 });
}

/** Símbolo de encendido. */
inline void encendido (Lienzo& l, float x, float y, float r, const Color& c, float g = 1.1f)
{
	l.arco (x, y, r, -PI_F * .5f + .62f, PI_F * 1.5f - .62f, g, c);
	l.linea (x, y - r * 1.12f, x, y - r * .1f, g, c);
}

/** Low Cut y High Cut en una sola línea. */
inline void cortes (Efecto& e, Lienzo& l, int bajo, int alto, float x, float y, float w, float xb, float xa)
{
	const Param &b = e.params ()[bajo], &a = e.params ()[alto];
	auto X = [&] (int i) { return x + w * (float) (std::log (e.val (i) / 20) / std::log (1000.)); };
	const float X0 = X (bajo), X1 = X (alto);
	l.texto ("Low Cut", xb, y - 32, 11.4f, GRIS, Centro);
	cifra (l, b.texto (e.val (bajo), false), "Hz", xb, y - 15.5f, 14.5f, VERDE);
	l.texto ("High Cut", xa, y - 32, 11.4f, GRIS, Centro);
	cifra (l, a.texto (e.val (alto), false), "Hz", xa, y - 15.5f, 14.5f, VERDE);
	l.rect (x, y - 1, w, 2, Color (0, 0, 0, .85f));
	if (X1 > X0) l.rect (X0, y - 1.8f, X1 - X0, 3.6f, VERDE);
	pomo_v (l, X0, y);
	pomo_v (l, X1, y);
	const float m = (X0 + X1) / 2;
	e.zonas.push_back ({ Zona::Horizontal, bajo, x - 8, y - 12, m - x + 8, 24, 0, w });
	e.zonas.push_back ({ Zona::Horizontal, alto, m, y - 12, x + w + 8 - m, 24, 0, w });
}

} // namespace ol
