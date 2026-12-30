// Dibujo del estilo gris azulado de los efectos veteranos: chapas, faders, cajas y perillas de aro.
#pragma once
#include "dsp.hpp"
#include "efecto.hpp"

namespace ol {

const Color ROTULO = Color::hex (0xa6b2c3), AZUL = Color::hex (0x92cdf8), CIFRA = Color::hex (0xa8d5f7);

inline void chapa (Lienzo& l, float x, float y, float w, float h)
{
	l.redondo (x, y, w, h, 4, Pintura::lineal (0, y, 0, y + 26, { { 0, Color::hex (0x8393a8) }, { .06f, Color::hex (0x6b7b92) }, { 1, Color::hex (0x49586d) } }));
	l.marco (x, y, w, h, 4, .8f, Color::hex (0x74849a, .6f));
}
inline void raya_v (Lienzo& l, float x, float a, float b) { l.rect (x - .6f, a, .8f, b - a, Color::hex (0x333f51)); l.rect (x + .2f, a, .8f, b - a, Color::hex (0x73839a, .7f)); }
inline void raya_h (Lienzo& l, float y, float a, float b) { l.rect (a, y - .6f, b - a, .8f, Color::hex (0x333f51)); l.rect (a, y + .2f, b - a, .8f, Color::hex (0x73839a, .7f)); }

inline void rotulo (Lienzo& l, const std::string& t, float x, float y, Alinear al = Centro, float tam = 9.4f)
{
	l.texto (t, x, y + .7f, tam, Color (0, 0, 0, .35f), al);
	l.texto (t, x, y, tam, ROTULO, al);
}

/** Caja de cifra; se arrastra en vertical. */
inline void caja (Efecto& e, Lienzo& l, int i, float x, float y, float w, float h, float tam = 9.8f, const char* unidad = nullptr)
{
	const Param& p = e.params ()[i];
	l.redondo (x - .8f, y - .8f, w + 1.6f, h + 1.8f, 1.5f, Color::hex (0x6f7f96, .55f));
	l.redondo (x, y, w, h, 1, Pintura::lineal (0, y, 0, y + h, { { 0, Color::hex (0x262f3f) }, { .5f, Color::hex (0x10161f) }, { 1, Color::hex (0x0b1018) } }));
	l.texto (p.texto (e.val (i), false) + (unidad ? unidad : p.unidad), x + w / 2, y + h / 2 + tam * .35f, tam, CIFRA, Centro);
	e.zonas.push_back ({ Zona::Vertical, i, x, y, w, h, 0, 200 });
}

/** Tirador claro con su raya. */
inline void tirador (Lienzo& l, float x, float y, float w, float h, bool tumbado)
{
	l.redondo (x - w / 2 - .5f, y - h / 2 + .4f, w + 1, h + 1, 1.2f, Color (0, 0, 0, .4f));
	l.redondo (x - w / 2, y - h / 2, w, h, 1, Pintura::lineal (0, y - h / 2, 0, y + h / 2, { { 0, Color::hex (0xf1f1ee) }, { 1, Color::hex (0xb4b4b0) } }));
	if (tumbado) l.rect (x - .4f, y - h / 2 + 1, .8f, h - 2, Color::hex (0x777774));
	else l.rect (x - w / 2 + 1, y - .4f, w - 2, .8f, Color::hex (0x777774));
}

inline void fader (Efecto& e, Lienzo& l, int i, float x, float y0, float y1, bool azul = false)
{
	const float n = (float) e.params ()[i].a_normal (e.val (i)), y = y1 - (y1 - y0) * n;
	l.redondo (x - 4, y0 - 7.5f, 8, y1 - y0 + 14, 1.5f, Color::hex (0x2a303c));
	l.rect (x - 4, y1 + 6.5f, 8, .8f, Color::hex (0x7a8aa0, .7f));
	if (azul) l.rect (x - 3, y, 6, y1 - y + 5, Pintura::lineal (x - 3, 0, x + 3, 0, { { 0, Color::hex (0x8ac6ec) }, { 1, Color::hex (0xa6dcfb) } }));
	for (float m : { 0.f, .5f, 1.f }) l.rect (x + 4.5f, y0 + (y1 - y0) * m, 3.6f, .8f, Color::hex (0x8a99ad));
	tirador (l, x, y, 6, 12, false);
	e.zonas.push_back ({ Zona::Vertical, i, x - 9, y0 - 7, 18, y1 - y0 + 14, 0, y1 - y0 });
}

inline void fader_h (Efecto& e, Lienzo& l, int i, float x0, float x1, float y)
{
	const float n = (float) e.params ()[i].a_normal (e.val (i)), x = x0 + (x1 - x0) * n;
	l.redondo (x0 - 7, y - 3.5f, x1 - x0 + 14, 7, 1.5f, Color::hex (0x2a303c));
	l.rect (x0 - 7, y + 4.2f, x1 - x0 + 14, .8f, Color::hex (0x7a8aa0, .7f));
	for (float m : { x0, x1 }) l.rect (m, y + 5, .8f, 3.6f, Color::hex (0x8a99ad));
	tirador (l, x, y, 12, 6, true);
	e.zonas.push_back ({ Zona::Horizontal, i, x0 - 7, y - 7, x1 - x0 + 14, 14, 0, x1 - x0 });
}

inline void perilla_aro (Efecto& e, Lienzo& l, int i, float x, float y, float r)
{
	const float A0 = PI_F * 2 / 3, AR = PI_F * 5 / 3, a = A0 + AR * (float) e.params ()[i].a_normal (e.val (i));
	l.circulo (x, y, r + 1.2f, Pintura::lineal (0, y - r, 0, y + r, { { 0, Color::hex (0x3c4a5d) }, { 1, Color::hex (0x8999ae) } }));
	l.circulo (x, y, r, Pintura::lineal (0, y - r, 0, y + r, { { 0, Color::hex (0x3a3c47) }, { 1, Color::hex (0x1b1e28) } }));
	l.arco (x, y, r * .83f, A0, a, r * .24f, AZUL);
	const float q = r * .7f;
	l.circulo (x, y + .8f, q + .6f, Color (0, 0, 0, .45f));
	l.circulo (x, y, q, Pintura::lineal (0, y - q, 0, y + q, { { 0, Color::hex (0x718094) }, { .5f, Color::hex (0x57667a) }, { .55f, Color::hex (0x4c5b70) }, { 1, Color::hex (0x4a596e) } }));
	const float px = x + q * .62f * std::cos (a), py = y + q * .62f * std::sin (a);
	l.circulo (px, py, 1.9f, Color::hex (0x36435a));
	l.circulo (px, py + .7f, 1.6f, Color::hex (0xa8b5c6, .8f));
	e.zonas.push_back ({ Zona::Perilla, i, x - r, y - r, 2 * r, 2 * r, 0, 200 });
}

} // namespace ol
