// Vocal Transformer: cambia por separado el tono y los formantes de una voz, o la pone a cantar una sola nota.
#include "nucleo/madera_vista.hpp"
#include "nucleo/piezas.hpp"
#include "nucleo/voz.hpp"
using namespace ol;

namespace {

enum { TONO, FORMANTE, MEZCLA, ROBOT, SIGUE, DESLIZA, GRANO, SORDAS, FINO };

const char* const NOTAS[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

class Transformador final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Vocal Transformer", "Fx|Pitch Shift", { 0x4f4c566f, 0x63616c54, 0x72616e73, 0x666d0001 }, 404, 347, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Pitch", "", -24, 24, 0, Escala::Pasos, 0 },
			{ "Formant", "", -24, 24, 0, Escala::Lineal, 0 },
			{ "Mix", "%", 0, 100, 100, Escala::Lineal, 0 },
			{ "Robotize", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Tracking", "%", -100, 200, 0, Escala::Lineal, 0 },
			{ "Glide", "ms", 0, 1000, 0, Escala::Lineal, 2, {}, 1.5 },
			{ "Grain Size", "ms", 0, 20, 0, Escala::Pasos, 0, { "Auto", "1 ms", "2 ms", "3 ms", "4 ms", "5 ms", "6 ms", "7 ms", "8 ms", "9 ms", "10 ms", "11 ms", "12 ms", "13 ms", "14 ms", "15 ms", "16 ms", "17 ms", "18 ms", "19 ms", "20 ms" } },
			{ "Formants", "", 0, 1, 0, Escala::Pasos, 0, { "Process Always", "Keep Unvoiced Formants" } },
			{ "Fine Pitch", "ct", -100, 100, 0, Escala::Lineal, 0 },
		};
		return p;
	}
	int latencia () const override { return _retraso - 1; }
	double cola () const override { return .1; }
	bool animado () const override { return false; }
	void preparar (double sr) override
	{
		_sr = sr;
		_retraso = (int) std::lround (1536 * sr / 48000);
		_oido.preparar (sr);
		_montaje.preparar (sr, _retraso);
		_k = 1 - std::pow (.996, 48000 / sr);
		limpiar ();
	}
	void limpiar () override
	{
		_oido.limpiar ();
		_montaje.limpiar ();
		for (int c = 0; c < 2; c++) _x1[c] = _h[c] = 0;
		_f = 0;
		_mez = val (MEZCLA) / 100;
	}
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const double mezcla = val (MEZCLA) / 100, k = 1 - std::exp (-1 / (.01 * _sr));
		for (int i = 0; i < n; i++) {
			double x[2], y[2];
			for (int c = 0; c < 2; c++) {
				_h[c] += -_k * _h[c] + (1 - .5 * _k) * (in[c][i] - _x1[c]);
				_x1[c] = in[c][i];
				x[c] = _h[c];
				if (std::fabs (_h[c]) < 1e-20) _h[c] = 0;
			}
			_montaje.entra (x[0], x[1]);
			_oido.entra ((float) (.5 * (x[0] + x[1])));
			for (int v = 0; v < 64 && pone (); v++) {}
			_montaje.sale (y);
			_mez += k * (mezcla - _mez);
			for (int c = 0; c < 2; c++) out[c][i] = (float) (_mez * y[c] + (1 - _mez) * _montaje.seco (c, 1));
		}
	}
	void pintar (Lienzo& l) override;

private:
	Oido _oido;
	Montaje _montaje;
	double _sr = 48000, _k = .004, _x1[2] = {}, _h[2] = {}, _mez = 1;
	double _f = 0; // tono que lleva la salida, en Hz
	int _retraso = 1536;

	/** El grano que toca, si toca. */
	bool pone ()
	{
		const double G = val (GRANO), F0 = std::exp2 (val (FORMANTE) / 12), cents = val (FINO) / 100, base = val (TONO);
		double t, nuevo, F = F0;
		bool quieto = false;
		if (G > .5) {
			t = G * .001 * _sr;
			nuevo = t / std::exp2 ((base + cents) / 12);
		} else {
			const Oido::Dato& o = _oido.hace (_montaje.ahora () - _montaje.centro () - _oido.atraso ());
			if (!o.voz) {
				t = nuevo = _sr * 512 / 48000;
				if (val (SORDAS) > .5) F = 1;
				quieto = true;
			} else {
				t = o.t;
				const double f = _sr / t, meta = val (ROBOT) > .5 ? 220 * std::exp2 ((base + cents) / 12) * std::pow (f / 220, val (SIGUE) / 100) : f * std::exp2 ((base + cents) / 12);
				const double tau = val (DESLIZA) * .001 / 2.302585;
				if (_montaje.toca (t / F)) _f = _f > 0 && tau > 0 ? meta + (_f - meta) * std::exp (-_ultimo / (tau * _sr)) : meta;
				nuevo = _sr / std::clamp (_f, 20., 4000.);
				quieto = F == 1 && std::fabs (nuevo - t) < 1e-6 * t; // nada que cambiar: pasa tal cual
			}
		}
		if (!_montaje.toca (t / F)) return false;
		_montaje.grano (t, nuevo, F, quieto);
		_ultimo = nuevo;
		return true;
	}
	double _ultimo = 0;
};

std::string nota (double s)
{
	const int n = (int) std::lround (s) + 9 + 12 * 4; // 0 = A 2
	char b[16];
	snprintf (b, sizeof b, "%s%s%d", NOTAS[n % 12], NOTAS[n % 12][1] ? "" : " ", n / 12 - 2);
	return b;
}

/** Chapa fundida: el grano es un relieve con la luz de arriba a la izquierda. */
Pintura chapa_fundida (Color a, Color m, Color b, float y0, float ym, float y1)
{
	return Pintura::funcion ([=] (float x, float y) {
		auto h = [] (float x, float y) { return .7f * vintage::suave (x * .3f + y * .15f, y * .5f) + .45f * vintage::suave (x * .75f + 40 + y * .3f, y * 1.1f + x * .2f); };
		const Color c = y < ym ? mezcla (a, m, std::clamp ((y - y0) / (ym - y0), 0.f, 1.f)) : mezcla (m, b, std::clamp ((y - ym) / (y1 - ym), 0.f, 1.f));
		const float n = 1 + .11f * (h (x + .5f, y + .5f) - h (x - .5f, y - .5f));
		return Color (c.r * n, c.g * n, c.b * n);
	});
}
void visor (Lienzo& l, float x, float y, float w, float h, const std::string& t, Color c, float tam = 10.5f)
{
	l.redondo (x - .8f, y - .6f, w + 1.6f, h + 1.8f, 4.6f, Color::hex (0x8fa2b2, .5f));
	l.redondo (x, y, w, h, 4, Color::hex (0x020402));
	l.texto (t, x + w / 2, y + h / 2 + tam * .37f, tam, c, Centro);
}
void pomo (Lienzo& l, float x, float y, double n)
{
	l.circulo (x + 2, y + 3, 21, Pintura::radial (x + 2, y + 3, 21, { { 0, Color (0, 0, 0, .55f) }, { .8f, Color (0, 0, 0, .4f) }, { 1, Color (0, 0, 0, 0) } }));
	l.circulo (x, y, 20, Pintura::lineal (x - 12, y - 16, x + 12, y + 16, { { 0, Color::hex (0xaeb0b4) }, { .5f, Color::hex (0x8d8f94) }, { 1, Color::hex (0xa4a7ac) } }));
	l.circulo (x, y, 18.4f, Pintura::lineal (x - 12, y - 14, x + 12, y + 14, { { 0, Color::hex (0xa09a9b) }, { .5f, Color::hex (0x837d80) }, { 1, Color::hex (0xaaa2a4) } }));
	// sombra del sombrerete
	for (int i = 0; i < 7; i++) l.circulo (x + 1 + i * .95f, y + 1.3f + i * 1.05f, 10.6f - i * .45f, Color (.1f, .09f, .1f, .17f));
	l.circulo (x, y, 12, Pintura::radial (x - 4, y - 5, 19, { { 0, Color::hex (0xf2f2f2) }, { .45f, Color::hex (0xb9b9ba) }, { .8f, Color::hex (0x7d7d7f) }, { 1, Color::hex (0x555557) } }));
	l.circulo (x, y, 7, Pintura::lineal (x - 5, y - 5, x + 5, y + 5, { { 0, Color::hex (0xa3a3a4) }, { 1, Color::hex (0x969697) } }));
	const float a = (float) ((-135 + 270 * n) * PI / 180), c = std::sin (a), s = -std::cos (a);
	l.linea (x + c * 12.4f - s * .9f, y + s * 12.4f + c * .9f, x + c * 19.2f - s * .9f, y + s * 19.2f + c * .9f, 1.3f, Color::hex (0xe4e4e4, .9f));
	l.linea (x + c * 12, y + s * 12, x + c * 19.6f, y + s * 19.6f, 1.5f, Color::hex (0x2c2a2b));
}
void bola (Lienzo& l, float x, float y, float r = 6)
{
	l.circulo (x + 1, y + 2, r + 1, Color (0, 0, 0, .35f));
	l.circulo (x, y, r, Pintura::radial (x - r * .35f, y - r * .4f, r * 1.5f, { { 0, Color::hex (0xffffff) }, { .3f, Color::hex (0xc4c4c6) }, { .7f, Color::hex (0x6f7074) }, { 1, Color::hex (0x35363a) } }));
}
void claro (Lienzo& l, const std::string& t, float x, float y, float tam, Alinear al = Centro)
{
	l.texto (t, x + .5f, y + .8f, tam, Color (0, 0, 0, .35f), al);
	l.texto (t, x, y, tam, Color::hex (0xe4e9ec), al);
}

void Transformador::pintar (Lienzo& l)
{
	const float W = 404, H = 166;
	const bool robot = val (ROBOT) > .5;
	const float K = robot ? 1 : .55f;
	const Color verde = Color::hex (0x49f03c), celeste = Color::hex (0x6fdde6);
	l.rect (0, 0, W, 347, Color::hex (0x1c1c1c));
	l.rect (1, 1, W - 2, H - 1, chapa_fundida (Color::hex (0x6b7d8b), Color::hex (0x46535d), Color::hex (0x55646f), 20, 118, H));

	// paneles de los lados
	auto lado = [&] (bool der) {
		auto X = [=] (float x) { return der ? 403 - x : x; };
		Trazado t;
		const float s = der ? -1 : 1, o = der ? 3 : 0;
		t.mover (X (18), 7.5f);
		t.linea (X (62), 7.5f);
		t.curva (X (90), 9, X (106), 33);
		t.curva (X (85), 48, X (85), 72);
		t.curva (X (85), 99, X (109 - o), 116);
		t.curva (X (91), 153, X (60), 157);
		t.linea (X (17), 157);
		t.curva (X (9.5f), 157, X (9.5f), 149);
		t.linea (X (9.5f), 15);
		t.curva (X (9.5f), 7.5f, X (18), 7.5f);
		const std::vector<Punto> v = t.partes[0];
		std::vector<Punto> a = v, b = v;
		for (auto& p : a) { p.x -= .8f; p.y -= .9f; }
		for (auto& p : b) { p.x += .7f; p.y += .9f; }
		l.trazar (a, 1.4f, der ? Color::hex (0x2a343c, .8f) : Color::hex (0x33404a, .6f), true);
		l.trazar (b, 1.4f, Color::hex (0xa8c0d2, .55f), true);
		if (der) l.rellenar (t, chapa_fundida (Color::hex (0x4c5a66), Color::hex (0x53636f), Color::hex (0x748fa8), 8, 70, 157));
		else l.rellenar (t, chapa_fundida (Color::hex (0x62727f), Color::hex (0x788c9d), Color::hex (0x94acbf), 8, 70, 157));
		// el hueco del centro proyecta sombra a la derecha y coge luz a la izquierda
		std::vector<Punto> hueco;
		for (int i = 0; i <= 24; i++) {
			const float u = i / 24.f, q = 1 - u;
			hueco.push_back (u < .5f ? Punto { X (q * 2 - 1 > 0 ? 85 + 21 * (q * 2 - 1) * (q * 2 - 1) : 85), 33 + 78 * u } : Punto { X (85 + (24 - o) * (2 * u - 1) * (2 * u - 1)), 33 + 78 * u + 5 * (2 * u - 1) });
		}
		if (der) for (int i = 0; i < 7; i++) { auto h = hueco; for (auto& p : h) p.x += .6f + i * 1.1f; l.trazar (h, 2.2f, Color (0, .02f, .05f, .17f - i * .02f)); }
		else { l.trazar (hueco, 2, Color::hex (0xb4cadb, .75f)); for (auto& p : hueco) p.x += 1.6f; l.trazar (hueco, 1.2f, Color::hex (0x2c3840, .5f)); }
		(void) s;
		const float cx = der ? 356 : 47.7f;
		struct { const char* t; float x, y, px, py; Alinear al; } m[] = { { "0", 0, 49.5f, 0, 53.5f, Centro }, { "-12", -23, 66, -22, 68, Der }, { "+12", 22, 66, 21.5f, 68, Izq }, { "-24", -20.5f, 99, -16.5f, 95, Der }, { "+24", 20, 99, 16.5f, 95, Izq } };
		for (auto& q : m) {
			l.texto (q.t, cx + q.x, q.y, 8.2f, Color::hex (0x10161b), q.al);
			l.marco (cx + q.px - 1.3f, q.py - 1.3f, 2.6f, 2.6f, 1, .6f, Color::hex (0x2c3a44, .8f));
			l.rect (cx + q.px - .8f, q.py + 1, 2.2f, .6f, Color::hex (0xb0c6d6, .7f));
		}
		const int i = der ? FORMANTE : TONO;
		pomo (l, cx, 76.7f, params ()[i].a_normal (val (i)));
		zonas.push_back ({ Zona::Perilla, i, cx - 20, 57, 40, 40 });
		visor (l, cx - 13.5f, 102.5f, 27, 12.5f, !der && robot ? nota (val (TONO)) : params ()[i].texto (val (i), false), der ? Color::hex (0xe4e03c) : verde);
		claro (l, der ? "Formant" : "Pitch", cx, 125, 9.2f);
	};
	lado (false);
	lado (true);

	// Robotize
	l.circulo (130.3f, 40.6f, 6.2f, Color::hex (0x1f2930, .8f));
	l.circulo (130.7f, 41, 5.4f, robot ? Pintura::radial (129, 39, 8, { { 0, Color::hex (0xd4ffd0) }, { .5f, Color::hex (0x6bf36a) }, { 1, Color::hex (0x2fae38) } }) : Pintura::radial (129, 39, 8, { { 0, Color::hex (0xf0f0f0) }, { .4f, Color::hex (0x9a9b9e) }, { 1, Color::hex (0x3c3e42) } }));
	claro (l, "Robotize", 140, 44.8f, 9.4f, Izq);
	zonas.push_back ({ Zona::Boton, ROBOT, 123, 33, 52, 15 });

	// visor de la nota
	l.redondo (125, 52, 152.5f, 31, 4.5f, Color::hex (0x91a5b5, .5f));
	l.redondo (125, 51.5f, 151.5f, 30, 4, Color::hex (0x010301));
	l.marco (127.8f, 55, 146.7f, 13, .5f, .9f, Color::hex (0x3c8f2a, K));
	l.rect (128, 55.2f, 46, 12.7f, Color::hex (0x3f9a2b, robot ? 1 : .85f));
	l.texto ("Pitch Base", 130, 65.2f, 8.8f, Color::hex (0x0a1c08), Izq);
	l.texto (nota (val (TONO)), 269.5f, 65.8f, 10.4f, verde.alfa (K), Der);
	l.rect (131.8f, 75.5f, 1.3f, 5.5f, Color::hex (0x3fb02e, K));
	{
		const float x = 132.4f + 134.2f * (float) params ()[TONO].a_normal (val (TONO));
		Trazado t;
		t.mover (x - 4.3f, 69.3f); t.linea (x + 4.3f, 69.3f); t.linea (x, 74.3f);
		l.rellenar (t, verde);
	}
	zonas.push_back ({ Zona::Horizontal, TONO, 126, 52, 150, 29, 0, 134 });

	// Tracking
	auto carril = [&] (float x0, float x1, float y) {
		l.redondo (x0, y - 4.5f, x1 - x0, 9, 1.5f, Color::hex (0x2b353d));
		l.rect (x0 + 2, y + 1.3f, x1 - x0 - 1, 3, Color::hex (0x8ca2b4));
		l.rect (x1 - 2, y - 3, 2, 7, Color::hex (0x8ca2b4, .8f));
	};
	carril (125.5f, 236, 91);
	l.rect (129, 90.3f, 103, 1.8f, Color (0, 0, 0, .95f));
	const char* const pasos[] = { "-1", "0", "1", "2" };
	for (int i = 0; i < 4; i++) {
		const float x = 130.5f + 33.2f * i;
		l.redondo (x - 5.5f, 99.5f, 11, 8.5f, 1.2f, Color::hex (0xa9b2b8, .8f));
		l.redondo (x - 5.2f, 99.5f, 10.4f, 7.9f, 1, Pintura::lineal (0, 99.5f, 0, 107.5f, { { 0, Color::hex (0x8c8984) }, { 1, Color::hex (0x6d6a66) } }));
		l.texto (pasos[i], x, 106.2f, 7.4f, Color::hex (0x1c1a18, robot ? 1 : .6f), Centro);
		if (robot) zonas.push_back ({ Zona::Opcion, SIGUE, x - 6, 99, 12, 9.5f, i * 100. - 100 });
	}
	bola (l, 130.5f + 99.6f * (float) params ()[SIGUE].a_normal (val (SIGUE)), 91);
	if (robot) zonas.push_back ({ Zona::Horizontal, SIGUE, 124, 84, 113, 14, 0, 99.6f });
	visor (l, 243.5f, 85.5f, 33, 12.3f, params ()[SIGUE].texto (val (SIGUE), false) + "%", verde.alfa (K));
	claro (l, "Tracking", 180, 119, 9.2f);

	// Mix, en su arco
	{
		std::vector<Punto> v;
		for (int i = 0; i <= 60; i++) {
			const float x = 99 + 206 * i / 60.f, d = std::max (0.f, std::fabs (x - 202) - 50) / 53;
			v.push_back ({ x, 123.5f + 24 * (1 - std::sqrt (std::max (0.f, 1 - d * d))) });
		}
		const Pintura sombra[2] = { Pintura::funcion ([] (float, float y) { return Color (0, .01f, .03f, .6f * std::clamp ((146 - y) / 18, 0.f, 1.f)); }), Pintura::funcion ([] (float, float y) { return Color (0, .01f, .03f, .15f * std::clamp ((146 - y) / 18, 0.f, 1.f)); }) };
		for (int i = 0; i < 6; i++) { auto a = v; for (auto& p : a) p.y -= i * 1.1f - .5f; l.trazar (a, 1.8f, sombra[i > 0]); }
	}
	carril (125.5f, 232, 138.3f);
	const float mx = 130 + 100.2f * (float) val (MEZCLA) / 100;
	l.rect (128.5f, 137, mx - 128.5f, 3.1f, celeste);
	bola (l, mx, 138.3f);
	zonas.push_back ({ Zona::Horizontal, MEZCLA, 124, 131, 113, 14, 0, 100.2f });
	visor (l, 243.5f, 132.3f, 33, 12.3f, params ()[MEZCLA].texto (val (MEZCLA), false) + "%", celeste);
	l.texto ("dry", 129.5f, 152.3f, 8.4f, Color::hex (0x12181d), Centro);
	l.texto ("wet", 230, 152.3f, 8.4f, Color::hex (0x12181d), Centro);
	claro (l, "Mix", 180, 156.3f, 9.4f);

	// título y parámetros de debajo
	l.rect (0, H, W, 32, Color::hex (0x1b1b1b));
	l.texto ("Vocal Transformer", 202, 187, 20, Color::hex (0xffffff), Centro);
	l.rect (0, 198, W, 129, Color::hex (0x262626));
	const struct { const char* t; int p; float y; } filas[] = { { "Glide:", DESLIZA, 215 }, { "Grain Size:", GRANO, 245 }, { "Formants:", SORDAS, 275 }, { "Fine Pitch:", FINO, 304.5f } };
	for (auto& f : filas) {
		const float y = f.y;
		const Param& p = params ()[f.p];
		l.texto (f.t, 190, y + 4.6f, 13, Color::hex (0xb4b4b4), Der);
		const float w = f.p == SORDAS ? 181 : 88;
		l.redondo (196, y - 9.5f, w, 19, 4.5f, Color::hex (0x3a3a3a));
		auto punta = [&] (float x, float y, float s) { l.trazar ({ { x - 4, y - s }, { x, y + s }, { x + 4, y - s } }, 1.3f, Color::hex (0xa0a0a0)); };
		if (f.p == SORDAS) {
			l.texto (p.texto (val (f.p)), 206, y + 4.6f, 13, Color::hex (0xe6e6e6));
			punta (367, y - 3.6f, -2);
			punta (367, y + 3.6f, 2);
			zonas.push_back ({ Zona::Menu, f.p, 196, y - 10, w, 20 });
			continue;
		}
		l.texto (p.texto (val (f.p), f.p == FINO), 240, y + 4.6f, 13, Color::hex (0xe6e6e6), Centro);
		punta (206, y, 2);
		punta (274, y, -2);
		l.rect (308, y - .7f, 69, 1.5f, Color::hex (0x161616));
		l.circulo (317.5f + 50 * (float) p.a_normal (val (f.p)), y, 9.7f, Color::hex (0x9a9a9a));
		zonas.push_back ({ Zona::Vertical, f.p, 196, y - 10, w, 20, 0, 200 });
		zonas.push_back ({ Zona::Horizontal, f.p, 306, y - 10, 73, 20, 0, 50 });
	}
}

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Transformador> (); }
