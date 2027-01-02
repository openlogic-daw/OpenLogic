// Dibujo del estilo azul de los efectos: fondo, perillas, botones, deslizadores y medidores.
#pragma once
#include "dsp.hpp"
#include "efecto.hpp"

namespace ol {

const Color VERDE = Color::hex (0xa9fdb0), GRIS = Color::hex (0x94a1ae), TENUE = Color::hex (0x7f8c99);

inline void fondo_azul (Lienzo& l, float x, float y, float w, float h)
{
	l.rect (x, y, w, h, Pintura::lineal (0, y, 0, y + h, { { 0, Color::hex (0x2f4260) }, { .5f, Color::hex (0x29384f) }, { 1, Color::hex (0x202b3f) } }));
}

/** Valor grande y unidad pequeña, centrados en x. */
inline void cifra (Lienzo& l, const std::string& t, const std::string& u, float x, float y, float tam, Color c, Alinear al = Centro)
{
	float a = l.ancho (t, tam), b = u.empty () ? 0 : l.ancho (" " + u, tam * .8f);
	float x0 = al == Centro ? x - (a + b) / 2 : al == Der ? x - a - b : x;
	l.texto (t, x0, y, tam, c);
	if (b) l.texto (" " + u, x0 + a, y, tam * .8f, c);
}

struct Perilla {
	float x, y, r = 25;              // centro y radio
	const char* titulo = nullptr;    // encima
	const char* izq = "", *der = ""; // extremos
	float tam = 14.5f, alfa = 1;
	double desde = 0;                // normal en que empieza el arco
	const char* unidad = nullptr;
	const char* valor = nullptr;
	float rotulo = .82f, sube = 0;   // tamaño del título frente a la cifra, y cuánto suben los dos
	double normal = -1;              // giro, si no es el del parámetro
};

inline void perilla (Efecto& e, Lienzo& l, int i, const Perilla& p)
{
	const Param& q = e.params ()[i];
	const float A0 = PI_F * 2 / 3, AR = PI_F * 5 / 3, n = (float) (p.normal < 0 ? q.a_normal (e.val (i)) : p.normal), g = p.r * .15f, k = p.alfa;
	const float a = A0 + AR * n, d = A0 + AR * (float) p.desde;
	l.circulo (p.x, p.y, p.r, Pintura::lineal (0, p.y - p.r, 0, p.y + p.r, { { 0, Color::hex (0x3c4a5e, k) }, { 1, Color::hex (0x37414f, k) } }));
	l.arco (p.x, p.y, p.r, A0, A0 + AR, g * .42f, Color (0, 0, 0, .95f * k));
	l.arco (p.x, p.y, p.r, std::min (a, d), std::max (a, d), g, VERDE.alfa (k));
	l.linea (p.x, p.y, p.x + (p.r + g * .3f) * std::cos (a), p.y + (p.r + g * .3f) * std::sin (a), p.r * .045f, VERDE.alfa (k));
	if (p.titulo) {
		l.texto (p.titulo, p.x, p.y - p.r - p.r * .2f - p.tam * 1.32f - p.sube, p.tam * p.rotulo, GRIS.alfa (k), Centro);
		std::string u = p.unidad ? p.unidad : q.unidad;
		cifra (l, p.valor ? p.valor : q.texto (e.val (i), false), u, p.x, p.y - p.r - p.r * .2f - p.tam * .18f - p.sube, p.tam, VERDE.alfa (k));
	}
	l.texto (p.izq, p.x - p.r * .72f, p.y + p.r * .35f + p.tam * 2.14f, p.tam * .6f, GRIS.alfa (k), Centro);
	l.texto (p.der, p.x + p.r * .72f, p.y + p.r * .35f + p.tam * 2.14f, p.tam * .6f, GRIS.alfa (k), Centro);
	if (k > .6f) e.zonas.push_back ({ Zona::Perilla, i, p.x - p.r * 1.15f, p.y - p.r * 1.15f, p.r * 2.3f, p.r * 2.3f, 0, 200 });
}

/** Botones pegados; el elegido se hunde y se pone verde. */
inline void segmentos (Efecto& e, Lienzo& l, int i, float x, float y, float w, float h, float tam, std::vector<std::pair<const char*, double>> op)
{
	float a = w / op.size ();
	l.redondo (x, y, w, h, 3, Pintura::lineal (0, y, 0, y + h, { { 0, Color::hex (0x46546b) }, { 1, Color::hex (0x3b485d) } }));
	for (size_t k = 0; k < op.size (); k++) {
		bool si = e.val (i) == op[k].second;
		if (si) l.redondo (x + a * k, y, a, h, 3, Pintura::lineal (0, y, 0, y + h, { { 0, Color::hex (0x151e2b) }, { 1, Color::hex (0x1c2737) } }));
		else if (k && e.val (i) != op[k - 1].second) l.rect (x + a * k, y, .7f, h, Color (0, 0, 0, .25f));
		l.texto (op[k].first, x + a * (k + .5f), y + h / 2 + tam * .35f, tam, si ? VERDE : Color::hex (0xaeb9c4), Centro);
		e.zonas.push_back ({ Zona::Opcion, i, x + a * k, y, a, h, op[k].second });
	}
}

inline void si_no (Efecto& e, Lienzo& l, int i, float x, float y, float w = 27, float h = 21)
{
	bool si = e.val (i) > .5;
	l.redondo (x - w / 2, y - h / 2, w, h, 3, si ? Color::hex (0x17202d) : Color::hex (0x46546b, .75f));
	l.texto (si ? "ON" : "OFF", x, y + 4.2f, 11.5f, si ? VERDE : Color::hex (0xaeb9c4), Centro);
	e.zonas.push_back ({ Zona::Boton, i, x - w / 2, y - h / 2, w, h });
}

/** Nombre del valor con las flechas de menú. */
inline void menu (Efecto& e, Lienzo& l, int i, float x, float y, float tam = 14.5f, Alinear al = Centro, float k = 1, Color c = VERDE)
{
	std::string t = e.params ()[i].texto (e.val (i));
	float a = l.ancho (t, tam), x0 = al == Centro ? x - a / 2 - 5 : x, f = x0 + a + 8;
	l.texto (t, x0, y, tam, c.alfa (k));
	l.trazar ({ { f - 2.6f, y - tam * .43f }, { f, y - tam * .62f }, { f + 2.6f, y - tam * .43f } }, 1, c.alfa (k));
	l.trazar ({ { f - 2.6f, y - tam * .2f }, { f, y - tam * .01f }, { f + 2.6f, y - tam * .2f } }, 1, c.alfa (k));
	if (k > .6f) e.zonas.push_back ({ Zona::Menu, i, x0 - 4, y - tam, a + 20, tam * 1.4f });
}

/** Deslizador horizontal verde con título a la izquierda y valor a la derecha. */
inline void deslizador (Efecto& e, Lienzo& l, int i, const char* titulo, float x, float y, float w, float k = 1, bool relleno = true)
{
	const Param& p = e.params ()[i];
	float n = (float) p.a_normal (e.val (i)), X = x + w * n;
	l.texto (titulo, x, y - 16, 11.9f, GRIS.alfa (k));
	cifra (l, p.texto (e.val (i), false), p.unidad, x + w, y - 16, 14.5f, VERDE.alfa (k), Der);
	l.rect (x, y - 1, w, 2, Color (0, 0, 0, .8f * k));
	if (relleno) l.rect (x, y - 1.6f, w * n, 3.2f, VERDE.alfa (k));
	l.redondo (X - 2, y - 8, 4, 16, 1.2f, Color::hex (0x4d5b70, k));
	l.marco (X - 2, y - 8, 4, 16, 1.2f, .7f, Color::hex (0x8b98a8, k));
	if (k > .6f) e.zonas.push_back ({ Zona::Horizontal, i, x - 6, y - 10, w + 12, 20, 0, w });
}

/** Panel oscuro de medidores: columnas con escala propia. */
struct Columna {
	const char* titulo;
	float x, xe, ancho;     // centro del título, borde derecho de los números, ancho de las rayas
	std::vector<std::pair<const char*, float>> marcas;
	size_t fuerte;          // marca resaltada
	float valor[2];         // hasta dónde llega la luz
	bool dos, arriba;       // dos canales; la luz baja desde arriba
	bool relleno = true;
};

inline float en_escala (const Columna& c, float v, float y0, float y1)
{
	const auto& m = c.marcas;
	const bool baja = m.front ().second > m.back ().second;
	const float paso = (y1 - y0) / (m.size () - 1);
	for (size_t i = 0; i < m.size (); i++) {
		if (baja ? v >= m[i].second : v <= m[i].second) {
			if (!i) return y0;
			float t = (v - m[i].second) / (m[i - 1].second - m[i].second);
			return y0 + paso * (i - t);
		}
	}
	return y1;
}

inline void medidores (Lienzo& l, float w, float h, const std::vector<Columna>& cs, float y0 = 58, float y1 = 233)
{
	l.rect (0, 0, w, h, Color::hex (0x161e29));
	l.rect (0, 0, w, h, Pintura::funcion ([=] (float x, float y) {
		float d = std::min (std::min (x, w - x), std::min (y, h - y));
		return Color (.03f, .05f, .08f, .55f * std::max (0.f, 1 - d / 16));
	}));
	for (auto& c : cs) {
		l.texto (c.titulo, c.x, 16.5f, 11.4f, GRIS, Centro);
		l.texto ("dB", c.xe, 41.5f, 8.6f, Color::hex (0x66717d), Der);
		const float x0 = c.xe + 11, paso = (y1 - y0) / (c.marcas.size () - 1);
		for (size_t i = 0; i < c.marcas.size (); i++) {
			float y = y0 + paso * i;
			l.texto (c.marcas[i].first, c.xe, y + 3, 8.6f, i == c.fuerte ? Color::hex (0xa9b4bf) : Color::hex (0x66717d), Der);
			l.rect (x0 - 4, y - .3f, c.ancho, .7f, i == c.fuerte ? Color::hex (0x4d5966) : Color::hex (0x252e39));
		}
		for (int k = 0; k <= c.dos; k++) {
			const float X = x0 - 1 + k * 31, a = c.dos ? 26 : 28;
			l.rect (X, 37, .7f, y1 - 37 + 1, Color::hex (0x252e39));
			float y = en_escala (c, c.valor[k], y0, y1);
			if (!c.relleno) continue;
			const Color az = Color::hex (0x5fb9ea);
			if (c.arriba) { if (y > y0 + .2f) l.rect (X + 2, y0, a, y - y0, Pintura::lineal (0, y0, 0, y1, { { 0, az }, { 1, Color::hex (0x2f78b4) } })); }
			else if (y < y1 - .2f) l.rect (X + 2, y, a, y1 - y, Pintura::lineal (0, y0, 0, y1, { { 0, Color::hex (0x7fd0f7) }, { 1, Color::hex (0x2f78b4) } }));
		}
	}
}

inline std::vector<std::pair<const char*, float>> escala_salida ()
{
	return { { "0", 0 }, { "-1.5", -1.5f }, { "-3", -3 }, { "-6", -6 }, { "-9", -9 }, { "-12", -12 }, { "-15", -15 }, { "-20", -20 }, { "-25", -25 }, { "-30", -30 }, { "-35", -35 }, { "-40", -40 }, { "-50", -50 }, { "-60", -60 } };
}
inline std::vector<std::pair<const char*, float>> escala_reduccion ()
{
	return { { "0", 0 }, { "1.5", 1.5f }, { "3", 3 }, { "6", 6 }, { "9", 9 }, { "12", 12 }, { "15", 15 }, { "20", 20 }, { "25", 25 }, { "30", 30 }, { "35", 35 }, { "40", 40 }, { "50", 50 }, { "60", 60 } };
}

} // namespace ol
