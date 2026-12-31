// Rotor Cabinet: el altavoz giratorio del órgano, con sus motores, sus muebles y sus micrófonos.
#include "nucleo/madera_vista.hpp"
#include "nucleo/rotores.hpp"
using namespace ol;
using namespace ol::vintage;
using namespace ol::rotores;

namespace {

enum { GIRO, TIPO, DEFLECTOR, MOTOR, MAXIMA, ACELERA, DISTANCIA, ANGULO, SITIO, ANCHO_B, ANCHO_T, BALANCE, MIC_B, MIC_T };
enum { MADERA, PROLINE, UNICO, PARTIDO, MADERA_IR, PROLINE_IR, PARTIDO_IR, REAL };

class RotorCabinet final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Rotor Cabinet", "Fx|Modulation", { 0x4f4c5243, 0x526f746f, 0x72436162, 0x696e6501 }, 898, 628, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Rotation", "", 0, 2, 0, Escala::Pasos, 0, { "Slow", "Brake", "Fast" } },
			{ "Cabinet Type", "", 0, 7, 7, Escala::Pasos, 0, { "Wood", "Proline", "Single", "Split", "Wood & Horn IR", "Proline & Horn IR", "Split & Horn IR", "Real Cabinet" } },
			{ "Deflector", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } },
			{ "Motor Control", "", 0, 3, 0, Escala::Pasos, 0, { "Normal", "Inv", "910", "Sync" } },
			{ "Max Rate", "Hz", 0, 8, 6.2, Escala::Lineal, 2 },
			{ "Acceleration", "", 0, 4, 1, Escala::Lineal, 2 },
			{ "Mic Distance", "", 0, 1, .6, Escala::Lineal, 2 },
			{ "Mic Angle", "°", 0, 180, 120, Escala::Lineal, 0 },
			{ "Mic Position", "", 0, 1, 0, Escala::Pasos, 0, { "Front", "Rear" } },
			{ "Horn Stereo Width", "", 0, 2, 1, Escala::Lineal, 2 },
			{ "Drum Stereo Width", "", 0, 2, 1, Escala::Lineal, 2 },
			{ "Balance", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Horn Mic", "", 0, 2, 0, Escala::Pasos, 0, { "Dynamic", "Condenser", "Mid-Side" } },
			{ "Drum Mic", "", 0, 1, 0, Escala::Pasos, 0, { "Dynamic", "Condenser" } },
		};
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr; _r = sr / 48000;
		for (auto& a : _sal) a.preparar ((size_t) (1400 * _r) + 16);
		for (int c = 0; c < 2; c++) { _b.tomas[c].reserve (64); _t.tomas[c].reserve (64); }
		_cifra = -1;
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& a : _sal) a.limpiar ();
		_b.limpiar (); _t.limpiar ();
		for (auto& f : _f) f.limpiar ();
		for (auto& f : _eq) f.limpiar ();
		_b.giro = .25; _t.giro = 0;
		_b.vel = meta (false); _t.vel = meta (true);
		_mic = _nivel[0] = _nivel[1] = _nivel[2] = _nivel[3] = -1;
		_fundido = 1; _cambio = false;
	}
	double cola () const override { return .1; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const int cifra = pedido ();
		if (_cifra < 0) { monta (cifra); _fundido = 1; }
		else if (cifra != _cifra) _cambio = true;
		const int tipo = _cifra & 7;
		const bool real = tipo == REAL;
		const double b = val (BALANCE) / 100, cerca = 1 - val (DISTANCIA);
		// A partes iguales, los dos rotores bajan 2,5 dB
		const double B = 1 - (1 - b) * (1 - b), T = 1 - b * b;
		const float nivel[4] = { (float) B, (float) (real ? 0 : B * 2.5 * cerca), (float) (real ? 0 : B * 2.5 * .232 * cerca * cerca), (float) (tipo == UNICO ? 1 : T) };
		const float mic = (float) (real ? 0 : 26.9 * val (ANGULO) / 180);
		if (_mic < 0) { _mic = mic; for (int j = 0; j < 4; j++) _nivel[j] = nivel[j]; }
		const float a = (float) (1 - std::exp (-1 / (.01 * _sr))), am = (float) (1 - std::exp (-1 / (.05 * _sr))), paso = (float) (1 / (.006 * _sr));
		const double e = std::max (val (ACELERA), .02) * _sr, v[2] = { meta (false), meta (true) };
		const bool junto = (int) val (MOTOR) == 3;
		// La bocina es ligera; el tambor tarda cuatro veces más. Los dos frenan algo más despacio de lo que arrancan
		const double tb = 1 - std::exp (-1 / (e * (v[0] > _b.vel ? .32 : .42))), tt = 1 - std::exp (-1 / (e * (v[1] > _t.vel ? 1.3 : 1.6) * (junto ? .25 : 1)));
		for (int i = 0; i < n; i++) {
			for (int j = 0; j < 4; j++) _nivel[j] += a * (nivel[j] - _nivel[j]);
			_mic += am * (mic - _mic);
			_b.vel += tb * (v[0] - _b.vel); _t.vel += tt * (v[1] - _t.vel);
			if (std::fabs (_b.vel - v[0]) < 1e-4) _b.vel = v[0];
			if (std::fabs (_t.vel - v[1]) < 1e-4) _t.vel = v[1];
			_b.giro += _b.vel / _sr; _b.giro -= std::floor (_b.giro);
			_t.giro += _t.vel / _sr; _t.giro -= std::floor (_t.giro);
			float x = in[0][i]; // el original solo escucha el canal izquierdo
			if (std::fabs (x) < 1e-15f) x = 0;
			if (tipo != UNICO) {
				double y = _f[1].tic (_f[0].tic (x, 0), 0);
				if (tipo >= MADERA_IR) for (int j : { 0, 1, 4, 5 }) y = _eq[j].tic (y, 0);
				_b.rebota ((float) (y * _nivel[0]));
				if (!real) { const double d = _f[3].tic (y, 0); _b.s[SENALES - 2] = (float) (d * _nivel[1]); _b.s[SENALES - 1] = (float) (d * _nivel[2]); }
				reparte (_b, _sal, std::cos (2 * PI * _b.giro), std::sin (2 * PI * _b.giro), _mic, (float) _r);
			}
			double y = _f[2].tic (x, 0) * _nivel[3];
			if (real) y = _eq[3].tic (_eq[2].tic (y, 0), 0);
			_t.rebota ((float) y);
			reparte (_t, _sal, std::cos (2 * PI * _t.giro), std::sin (2 * PI * _t.giro), _mic, (float) _r);
			float s[2] = { _sal[0].saca (), _sal[1].saca () };
			if (_cambio) {
				_fundido -= paso;
				if (_fundido <= 0) { _fundido = 0; _cambio = false; const float m = _mic; monta (pedido ()); _mic = m; for (auto& z : _sal) z.limpiar (); }
			} else if (_fundido < 1) _fundido = std::min (1.f, _fundido + paso);
			for (int c = 0; c < 2; c++) out[c][i] = s[c] * _fundido;
		}
	}

	bool animado () const override { return false; }
	void pintar (Lienzo& l) override
	{
		fondo (l);
		const Color oro = Color::hex (0x8c7748);
		const bool real = (int) val (TIPO) == REAL;
		auto cartel = [&] (const char* t, float y, float x0, float x1, float a) {
			l.texto (t, 241.5f, y + 5, 14.4f, oro, Centro, .5f, .25f);
			l.rect (x0, y - .6f, 241.5f - a - x0, 1.3f, oro.alfa (.75f)); l.rect (241.5f + a, y - .6f, x1 - 241.5f - a, 1.3f, oro.alfa (.75f));
		};
		cartel ("MIC PROCESSING", 97.6f, 45, 439, 69.5f);
		cartel ("MOTOR", 300, 45, 438, 36);
		auto mando = [&] (int i, float x, float y, const char* t, bool reves = false) {
			const Param& p = params ()[i];
			float n = (float) ((val (i) - p.min) / (p.max - p.min));
			if (reves) n = 1 - n;
			for (int j = -5; j <= 5; j++) {
				if (i == BALANCE && !j) { l.rellenar (poligono ({ { x - 4, y - 50 }, { x + 4, y - 50 }, { x, y - 43 } }), Color::hex (0x6a6a6a)); continue; }
				const Giro g (x, y, (j * 30 - 90) * RAD);
				l.rellenar (g.barra (43, 50, .75f, .75f), Color::hex (0x787878, .75f));
			}
			boton_negro (l, x, y, (-240 + 300 * n) * RAD, 1);
			l.texto (t, x, y + 61.6f, 10.8f, oro, Centro, .3f);
			zonas.push_back ({ Zona::Perilla, i, x - 40, y - 40, 80, 80, 0, reves ? -200.f : 200.f });
		};
		auto corchete = [&] (float x0, float x1, float y, const char* t, float a, float tam, float alto) {
			const float m = (x0 + x1) / 2;
			const Color c = oro.alfa (.65f);
			l.rect (x0 - .5f, y - alto, 1, alto, c); l.rect (x1 - .5f, y - alto, 1, alto, c);
			l.rect (x0 - .5f, y - .5f, m - a - x0, 1, c); l.rect (m + a, y - .5f, x1 - m - a + .5f, 1, c);
			l.texto (t, m, y + tam * .33f, tam, oro, Centro, .25f);
		};
		if (real) {
			mando (ANCHO_B, 85, 166, "HORN"); mando (ANCHO_T, 232, 166, "DRUM");
			corchete (85.5f, 232, 244.7f, "STEREO WIDTH", 36, 9.2f, 6);
		} else { mando (DISTANCIA, 85, 166, "DISTANCE"); mando (ANGULO, 232, 166, "ANGLE"); }
		mando (BALANCE, 390, 166, "BALANCE", true);
		corchete (325, 370.5f, 215.8f, "HORN", 14.5f, 9.2f, 7); corchete (409, 455.5f, 215.8f, "DRUM", 14.8f, 9.2f, 7);
		mando (ACELERA, 97, 369, "ACCELERATION"); mando (MAXIMA, 233, 369, "MAX RATE");
		l.texto ("MOTOR CONTROL", 376, 348.7f, 10.8f, oro, Centro, .3f, .1f);
		l.redondo (322, 358.8f, 108, 22.6f, 11.3f, Color (1, 1, 1, .14f));
		l.redondo (322, 358, 108, 22.4f, 11.2f, Pintura::lineal (0, 358, 0, 380, { { 0, Color::hex (0x0b0b0b) }, { 1, Color::hex (0x1c1c1c) } }));
		l.texto (params ()[MOTOR].pasos[(int) val (MOTOR)], 375, 373.2f, 12, Color::hex (0x909090), Centro, .4f);
		zonas.push_back ({ Zona::Menu, MOTOR, 322, 358, 108, 22 });
		palanca_giro (l);
		pantalla (l, real);
	}

private:
	static void fondo (Lienzo& l)
	{
		static thread_local std::vector<uint32_t> hecho;
		static thread_local float escala = 0;
		if (escala == l.s && hecho.size () == l.px.size ()) { l.px = hecho; return; }
		marco_madera (l, 898, 628, 39, 563);
		hecho = l.px;
		escala = l.s;
	}
	void palanca_giro (Lienzo& l)
	{
		Trazado t;
		t.mover (40, 566); t.linea (221, 566); t.curva (225.5f, 566, 223.5f, 570.5f); t.curva (196, 613.8f, 131, 613.8f); t.curva (66, 613.8f, 37.5f, 570.5f); t.curva (35.5f, 566, 40, 566);
		Trazado s = t;
		for (auto& p : s.partes[0]) p.y += 1.5f;
		l.rellenar (s, Color (0, 0, 0, .55f));
		l.rellenar (t, Pintura::lineal (0, 566, 0, 614, { { 0, Color::hex (0x43322d) }, { .4f, Color::hex (0x382925) }, { 1, Color::hex (0x271b18) } }));
		l.rect (40, 566, 182, 1, Color::hex (0x7a5a4a, .5f));
		const Color c = Color::hex (0x80746e);
		static const float X[3] = { 67.5f, 130, 196.5f };
		static const char* const T[3] = { "SLOW", "BRAKE", "FAST" };
		for (int i = 0; i < 3; i++) { l.texto (T[i], X[i], 578.4f, 8.7f, c, Centro, .3f); zonas.push_back ({ Zona::Opcion, GIRO, X[i] - 24, 567, 48, 32, (double) i }); }
		// ROTATION, siguiendo la curva
		static const char* const R = "ROTATION";
		for (int i = 0; i < 8; i++) { const float x = 107.5f + 6.55f * i - (i > 3 ? 1.2f : 0), d = (x - 130) / 25; l.texto (std::string (1, R[i]), x, 607.8f - 3.8f * d * d, 8.7f, c, Centro, .3f); }
		l.rect (103, 583.3f, 53, 4.4f, Color (0, 0, 0, .55f));
		l.rect (103.5f, 584, 52, 3, Pintura::lineal (103, 0, 156, 0, { { 0, Color::hex (0x6e625c) }, { 1, Color::hex (0xa09490) } }));
		const float x = 104 + 27 * (float) val (GIRO), y = 585;
		l.circulo (x + 3.5f, y + 4, 15, Pintura::radial (x + 3.5f, y + 4, 15, { { 0, Color (0, 0, 0, .7f) }, { .65f, Color (0, 0, 0, .45f) }, { 1, Color (0, 0, 0, 0) } }));
		l.circulo (x, y, 12.5f, Color::hex (0x211713));
		l.circulo (x, y, 12, Pintura::lineal (x - 6, y - 12, x + 6, y + 12, { { 0, Color::hex (0x6a5650) }, { .5f, Color::hex (0x46352f) }, { 1, Color::hex (0x2c201c) } }));
		l.circulo (x - .4f, y - .6f, 10.4f, Pintura::lineal (0, y - 11, 0, y + 11, { { 0, Color::hex (0x55433d) }, { 1, Color::hex (0x3a2b26) } }));
	}
	void pantalla (Lienzo& l, bool real)
	{
		l.redondo (471, 49, 381, 491, 4, Color::hex (0x2e2e2e));
		l.redondo (472, 50, 379, 488.5f, 3.5f, Color (0, 0, 0));
		l.redondo (473, 51, 377, 486.5f, 3, Pintura::lineal (0, 51, 0, 537, { { 0, Color (0, 0, 0) }, { .55f, Color (0, 0, 0) }, { .72f, Color::hex (0x14110c) }, { 1, Color::hex (0x272118) } }));
		const Color letra = Color::hex (0xa58d50), claro = Color::hex (0xfff4a8), chapa = Color::hex (0x221d0f), puesta = Color::hex (0x41381d);
		l.texto ("TYPE", 547, 73.4f, 12.8f, letra, Centro, .25f, .2f);
		l.redondo (481, 89, 132, 21, 10.5f, chapa);
		l.texto (params ()[TIPO].pasos[(int) val (TIPO)], 542.5f, 100.4f, 12.6f, Color::hex (0xc0a860), Centro, .25f, .15f);
		zonas.push_back ({ Zona::Menu, TIPO, 481, 89, 132, 21 });
		auto pareja = [&] (int i, const char* t, float x, float w, float corte, const char* a, double va, const char* b, double vb, float k) {
			l.texto (t, x + w / 2, 73.4f, 12.8f, letra.alfa (k), Centro, .25f, .2f);
			for (int j = 0; j < 2; j++) {
				const float x0 = j ? corte + .5f : x, x1 = j ? x + w : corte - .5f;
				const bool si = val (i) == (j ? vb : va);
				l.redondo (x0, 85.5f, x1 - x0, 20.5f, 2.5f, mezcla (Color::hex (0x14110a), si ? puesta : chapa, k));
				l.texto (j ? b : a, (x0 + x1) / 2, 99.8f, 11.6f, (si ? claro : letra).alfa (si ? k : k * .85f), Centro, si ? .35f : .2f, .1f);
				if (k == 1) zonas.push_back ({ Zona::Opcion, i, x0, 85, x1 - x0, 21, j ? vb : va });
			}
		};
		pareja (DEFLECTOR, "DEFLECTOR", 629, 69, 663, "ON", 1, "OFF", 0, real && val (SITIO) == 0 ? .5f : 1);
		if (real) pareja (SITIO, "MIC POSITION", 723, 113, 781, "FRONT", 0, "REAR", 1, 1);
		const bool atras = real && val (SITIO) == 1;
		mueble (l, atras);
		if (!real) return;
		// Micrófonos: se cambian tocándolos
		const int b = (int) val (MIC_B);
		if (b == 0 && !atras) { lapiz (l, 521, 196, 584, 207.5f, 5.6f); lapiz (l, 766, 181, 716, 201, 6.4f); }
		else if (b == 0) { lapiz (l, 541, 219, 588, 213, 5.6f); lapiz (l, 760, 199, 712, 209, 6.4f); }
		else if (b == 1) { condensador (l, 572, 201, 65, 17.5f); condensador (l, 719, 189, 72, 18.5f); }
		else medio_lado (l);
		if (b == 2) zonas.push_back ({ Zona::Menu, MIC_B, 612, 156, 34, 96 });
		else { zonas.push_back ({ Zona::Menu, MIC_B, 520, 185, 68, 82 }); zonas.push_back ({ Zona::Menu, MIC_B, 706, 178, 62, 84 }); }
		if (val (MIC_T) == 0) dinamico (l); else condensador (l, 636, 334, 77, 19);
		zonas.push_back ({ Zona::Menu, MIC_T, 594, 334, 60, 116 });
	}
	/** Punto del mueble: medidas de un dibujo de 1000 × 1360. */
	static Punto P (float x, float y) { return { 537 + x / 4, 155 + y / 4 }; }
	static Trazado cara (std::vector<Punto> p) { for (auto& q : p) q = P (q.x, q.y); return poligono (p); }
	/** Tabla: color de arriba, de abajo y brillo hacia la derecha; de pie la veta sube. */
	static void tabla (Lienzo& l, std::vector<Punto> p, uint32_t a, uint32_t b, float brillo = 0, bool pie = false)
	{
		float y0 = 1e9f, y1 = 0, x0 = 1e9f, x1 = 0;
		for (auto& q : p) { const Punto z = P (q.x, q.y); y0 = std::min (y0, z.y); y1 = std::max (y1, z.y); x0 = std::min (x0, z.x); x1 = std::max (x1, z.x); }
		// el barniz de noche: menos rojo que la madera del marco
		auto noche = [] (uint32_t h) { const Color c = Color::hex (h); return Color (c.r * .80f, c.g * .84f, c.b * .90f); };
		const Color A = noche (a), B = noche (b);
		l.rellenar (cara (p), Pintura::funcion ([=] (float x, float y) {
			Color c = pie ? madera (y * 1.7f, x * 2.2f, mezcla (A, B, (y - y0) / (y1 - y0))) : madera (x * 1.1f, y * 1.25f, mezcla (A, B, (y - y0) / (y1 - y0)));
			const float t = (x - x0) / (x1 - x0), h = 1 + brillo * std::exp (-(t - .88f) * (t - .88f) * 60) + .12f * suave (x * .03f + 5, y * .035f);
			return Color (c.r * h, c.g * h, c.b * h);
		}));
	}
	static void ranura (Lienzo& l, float x0, float y0, float x1, float y1, float h, bool lado)
	{
		const Punto a = P (x0, y0), b = P (x1, y1);
		h /= 4;
		const float c = lado ? 1.5f : 5;
		l.rellenar (poligono ({ a, b, { b.x - c, b.y + h * .8f }, { a.x + c, a.y + h } }), Color::hex (lado ? 0x1c0b06 : 0x2e130a));
		l.rellenar (poligono ({ { a.x + c * .5f, a.y + h * .5f }, { b.x - c * .5f, b.y + h * .45f }, { b.x - c, b.y + h * .85f }, { a.x + c, a.y + h * 1.05f } }), Color::hex (lado ? 0x6a3420 : 0x8a4a30, .8f));
		l.linea (a.x, a.y, b.x, b.y, .8f, Color::hex (0x120603));
	}
	static void mueble (Lienzo& l, bool atras)
	{
		// reflejo en el suelo
		l.rellenar (cara ({ { 60, 1245 }, { 832, 1306 }, { 940, 1190 }, { 940, 1300 }, { 832, 1440 }, { 60, 1370 } }), Pintura::lineal (0, 466, 0, 512, { { 0, Color::hex (0x4a2415, .38f) }, { 1, Color::hex (0x4a2415, 0) } }));
		tabla (l, { { 822, 84 }, { 932, 178 }, { 932, 1140 }, { 826, 1230 } }, 0x3a1a10, 0x54281a, 0, true);
		for (int i = 0; i < 2; i++) ranura (l, 838, 130 + 62 * i, 924, 208 + 56 * i, 18, true);
		for (int i = 0; i < 4; i++) ranura (l, 838, 988 + 62 * i, 924, 938 + 56 * i, 18, true);
		if (!atras) {
			tabla (l, { { 72, 136 }, { 824, 82 }, { 828, 1232 }, { 74, 1180 } }, 0x6e341c, 0x5c2a17, .38f);
			for (int i = 0; i < 2; i++) { ranura (l, 122, 172 + 60 * i, 412, 150 + 61 * i, 24, false); ranura (l, 428, 149 + 62 * i, 752, 122 + 63 * i, 26, false); }
			for (int i = 0; i < 4; i++) ranura (l, 130, 962 + 59 * i, 746, 990 + 62 * i, 22, false);
		} else {
			tabla (l, { { 66, 136 }, { 824, 82 }, { 828, 1306 }, { 66, 1236 } }, 0x5c2d1c, 0x4a2214, .2f);
			// hueco de la bocina
			tabla (l, { { 90, 150 }, { 782, 98 }, { 782, 218 }, { 90, 262 } }, 0x241009, 0x3a1c10);
			tabla (l, { { 90, 150 }, { 190, 143 }, { 300, 205 }, { 300, 248 }, { 90, 262 } }, 0x3c1c10, 0x2c140b);
			tabla (l, { { 300, 205 }, { 782, 170 }, { 782, 218 }, { 300, 248 } }, 0x6a4030, 0x583020);
			auto trompa = [&] (float x, float y, float u, float v) {
				l.rellenar (cara ({ { x, y - 38 * v }, { x + u * 40, y - 22 * v }, { x + u * 180, y + 32 * v }, { x + u * 160, y + 42 * v }, { x + u * 40, y + 32 * v }, { x + u * 8, y + 38 * v } }), Pintura::lineal (0, P (0, y - 40).y, 0, P (0, y + 40).y, { { 0, Color::hex (0x3a3a3c) }, { .35f, Color::hex (0x111113) }, { 1, Color::hex (0x040404) } }));
				const Punto c = P (x, y);
				std::vector<Punto> o; for (int i = 0; i < 32; i++) o.push_back ({ c.x + 5.4f * std::cos (i * PI_F / 16), c.y + 9.6f * v * std::sin (i * PI_F / 16) });
				l.rellenar (poligono (o), Pintura::lineal (c.x - 5, 0, c.x + 5, 0, { { 0, Color::hex (0x303032) }, { .4f, Color::hex (0x0c0c0d) }, { 1, Color (0, 0, 0) } }));
			};
			trompa (440, 192, 1, 1); trompa (765, 190, -1, .8f);
			tabla (l, { { 84, 262 }, { 822, 212 }, { 822, 240 }, { 84, 286 } }, 0x7a4634, 0x643422);
			// panel con sus tornillos
			tabla (l, { { 84, 288 }, { 802, 242 }, { 802, 932 }, { 84, 906 } }, 0x7c3c22, 0x74371f, .05f);
			for (Punto p : { Punto { 227, 290 }, { 622, 268 }, { 92, 451 }, { 298, 441 }, { 790, 424 }, { 92, 741 }, { 790, 750 }, { 232, 900 }, { 624, 913 } }) {
				const Punto c = P (p.x, p.y);
				l.circulo (c.x, c.y, 2.9f, Color::hex (0x180c08)); l.circulo (c.x, c.y - .2f, 2.2f, Color::hex (0x4a4240));
				l.linea (c.x - 1.4f, c.y - 1.4f, c.x + 1.4f, c.y + 1, .7f, Color::hex (0x181414));
			}
			// hueco del tambor
			tabla (l, { { 104, 934 }, { 800, 958 }, { 800, 1284 }, { 104, 1222 } }, 0x140805, 0x2a130b);
			tabla (l, { { 104, 934 }, { 300, 940 }, { 300, 1080 }, { 118, 1130 } }, 0x3a1b10, 0x2c140b);
			for (int i = 0; i < 4; i++) ranura (l, 122, 972 + 42 * i, 292, 954 + 34 * i, 14, true);
			tabla (l, { { 90, 1220 }, { 300, 1160 }, { 802, 1200 }, { 802, 1284 } }, 0x5a2a1a, 0x6a3420);
			// amplificador y válvulas
			l.rellenar (cara ({ { 122, 1140 }, { 245, 1086 }, { 372, 1092 }, { 280, 1154 } }), Color::hex (0x8d8886));
			l.rellenar (cara ({ { 122, 1140 }, { 280, 1154 }, { 280, 1226 }, { 122, 1212 } }), Pintura::lineal (0, 440, 0, 462, { { 0, Color::hex (0xa8a4a2) }, { 1, Color::hex (0x6e6a69) } }));
			l.rellenar (cara ({ { 280, 1154 }, { 372, 1092 }, { 372, 1170 }, { 280, 1226 } }), Color::hex (0x57504e));
			for (float x : { 290.f, 330.f }) { const Punto p = P (x, 1030); l.redondo (p.x - 4, p.y, 8.4f, 18, 3.5f, Pintura::lineal (p.x - 4, 0, p.x + 4, 0, { { 0, Color::hex (0xd8d0cc, .5f) }, { .4f, Color::hex (0x6a605c, .4f) }, { 1, Color::hex (0xb8aca8, .5f) } })); }
			// tambor: cilindro de tela gris
			const Punto a = P (368, 0), b = P (786, 0);
			const float y0 = P (0, 950).y, y1 = P (0, 1222).y, m = (a.x + b.x) / 2, r = (b.x - a.x) / 2;
			Trazado t; t.mover (a.x, y0 + 1);
			for (int i = 0; i <= 24; i++) t.linea (m - r * std::cos (i * PI_F / 24), y0 + 1.5f + 3 * std::sin (i * PI_F / 24));
			for (int i = 24; i >= 0; i--) t.linea (m - r * std::cos (i * PI_F / 24), y1 + 7.5f * std::sin (i * PI_F / 24));
			l.rellenar (t, Pintura::funcion ([=] (float x, float y) { const float u = (x - m) / r, k = .235f - .12f * u * u + .03f * u + .035f * suave (x * .5f, y * 3) + .03f * grano (x, y); return Color (k, k, k * 1.01f); }));
			tabla (l, { { 802, 214 }, { 824, 212 }, { 828, 1306 }, { 804, 1300 } }, 0x6a3826, 0x5a2a1a, 0, true);
		}
		// cornisa y zócalo
		tabla (l, { { 54, 108 }, { 834, 41 }, { 834, 78 }, { 72, 138 } }, 0x7e4229, 0x57281a, .4f);
		l.linea (P (54, 108).x, P (54, 108).y, P (834, 41).x, P (834, 41).y, .9f, Color::hex (0xc48a6a, .55f));
		l.linea (P (72, 138).x, P (72, 138).y + .6f, P (826, 80).x, P (826, 80).y + .6f, 1.6f, Color (0, 0, 0, .4f));
		tabla (l, { { 834, 41 }, { 945, 158 }, { 938, 188 }, { 834, 78 } }, 0x5a2b1c, 0x34160d);
		if (!atras) {
			tabla (l, { { 54, 1176 }, { 834, 1230 }, { 836, 1306 }, { 52, 1240 } }, 0x6a321c, 0x4a2213, .3f);
			l.linea (P (54, 1176).x, P (54, 1176).y, P (834, 1230).x, P (834, 1230).y, 1, Color::hex (0xa8684a, .5f));
			l.linea (P (70, 1171).x, P (70, 1171).y, P (826, 1224).x, P (826, 1224).y, 1.4f, Color (0, 0, 0, .45f));
		}
		tabla (l, { { 834, 1230 }, { 944, 1132 }, { 944, 1186 }, { 836, 1306 } }, 0x562819, 0x34170d);
		l.linea (P (834, 1230).x, P (834, 1230).y, P (944, 1132).x, P (944, 1132).y, .9f, Color::hex (0xa8684a, .45f));
	}
	/** Micrófono de lápiz: la punta en (x1, y1). */
	static void lapiz (Lienzo& l, float x0, float y0, float x1, float y1, float r)
	{
		const Giro g (x0, y0, std::atan2 (y1 - y0, x1 - x0));
		const float d = std::hypot (x1 - x0, y1 - y0);
		const Pintura negro = Pintura::lineal (g (0, -r).x, g (0, -r).y, g (0, r).x, g (0, r).y, { { 0, Color::hex (0x0e0e0f) }, { .3f, Color::hex (0x57585b) }, { .55f, Color::hex (0x1d1d1f) }, { 1, Color::hex (0x050505) } });
		l.rellenar (g.barra (1, d * .34f, r * .72f, r * .8f), negro);
		l.rellenar (g.barra (d * .34f, d * .97f, r, r), negro);
		l.rellenar (g.barra (d * .74f, d * .755f, r, r), Color::hex (0x050505));
		std::vector<Punto> o; for (int i = 0; i < 24; i++) o.push_back (g (d * .97f + r * .45f * std::cos (i * PI_F / 12), r * std::sin (i * PI_F / 12)));
		l.rellenar (poligono (o), Color::hex (0x2b2c2e));
	}
	/** Condensador de cápsula grande, colgado: rejilla arriba y cuerpo plateado. */
	static void condensador (Lienzo& l, float x, float y, float h, float w)
	{
		const float a = w / 2, c = y + h * .31f;
		l.sombra (x - a, y + 3, w, h - 4, 6, 5, Color (0, 0, 0, .5f));
		l.redondo (x - a, y, w, h * .33f, 2, Pintura::lineal (x - a, 0, x + a, 0, { { 0, Color::hex (0x4b4b4b) }, { .5f, Color::hex (0x767676) }, { 1, Color::hex (0x3c3c3c) } }));
		for (float u = y + 2; u < c; u += 1.6f) l.rect (x - a + 1, u, w - 2, .5f, Color (0, 0, 0, .35f));
		const auto plata = Pintura::lineal (x - a, 0, x + a, 0, { { 0, Color::hex (0x6d6d6b) }, { .25f, Color::hex (0xb9b9b5) }, { .6f, Color::hex (0x8f8f8c) }, { 1, Color::hex (0x4a4a49) } });
		Trazado t; t.mover (x - a, c); t.linea (x + a, c); t.linea (x + a, y + h * .87f); t.curva (x + a, y + h, x + a * .35f, y + h); t.linea (x - a * .35f, y + h); t.curva (x - a, y + h, x - a, y + h * .87f);
		l.rellenar (t, plata);
		l.rect (x - a, c, w, 1, Color::hex (0xe0e0dc, .5f)); l.rect (x - a, c + h * .06f, w, .7f, Color (0, 0, 0, .45f)); l.rect (x - a, y + h * .87f, w, .7f, Color (0, 0, 0, .5f));
	}
	/** Dinámico plateado ante el tambor, visto desde atrás. */
	static void dinamico (Lienzo& l)
	{
		const Giro g (597, 446.5f, std::atan2 (-23.5f, 54.f));
		auto metal = [&] (float r, float k) { const Punto a = g (0, -r), b = g (0, r); return Pintura::lineal (a.x, a.y, b.x, b.y, { { 0, Color (.55f * k, .54f * k, .49f * k) }, { .3f, Color (.95f * k, .94f * k, .87f * k) }, { .6f, Color (.66f * k, .65f * k, .59f * k) }, { 1, Color (.28f * k, .27f * k, .24f * k) } }); };
		l.rellenar (g.barra (2, 13, 5.2f, 5.8f), metal (5.8f, .95f));
		l.rellenar (g.barra (12, 30, 8.2f, 9.2f), metal (9.2f, 1));
		l.rellenar (g.barra (29, 52, 9.3f, 9.8f), metal (9.8f, .86f));
		for (int i = 0; i < 8; i++) l.rellenar (g.barra (31.5f + 2.2f * i, 32.6f + 2.2f * i, 8.6f, 8.8f), Color::hex (0x23221e, .8f));
		l.rellenar (g.barra (50, 58, 10.6f, 9.8f), metal (10.6f, .8f));
		for (int i = 0; i < 3; i++) l.rellenar (g.barra (51.5f + 2.2f * i, 52.4f + 2.2f * i, 10, 9.8f), Color::hex (0x23221e, .6f));
		const Punto c = g (2, 0);
		l.circulo (c.x, c.y, 5.4f, Color::hex (0xc9c7ba)); l.circulo (c.x, c.y, 4.2f, Color::hex (0x4a4944)); l.circulo (c.x, c.y, 3.2f, Color::hex (0x141412));
		for (int i = 0; i < 3; i++) l.circulo (c.x + 1.5f * std::cos (i * 2.1f + .5f), c.y + 1.5f * std::sin (i * 2.1f + .5f), .6f, Color::hex (0xd8d2b4));
	}
	/** Dos cápsulas cruzadas, una sobre otra. */
	static void medio_lado (Lienzo& l)
	{
		auto bloque = [&] (float x, float y, float w, float h, bool dorado, bool abajo) {
			const float k = w * .62f, c = 3;
			Trazado a = poligono ({ { x + (abajo ? 0 : c), y }, { x + k, y }, { x + k, y + h }, { x + (abajo ? c * .6f : 0), y + h } });
			l.rellenar (a, Pintura::lineal (0, y, 0, y + h, { { 0, Color::hex (0x53575b) }, { 1, Color::hex (0x3a3d41) } }));
			Trazado b = poligono ({ { x + k, y }, { x + w - 1, y + 1 }, { x + w, y + h - 1 }, { x + k, y + h } });
			l.rellenar (b, dorado ? Pintura::lineal (0, y, 0, y + h, { { 0, Color::hex (0xc79c4e) }, { 1, Color::hex (0x8a6424) } }) : Pintura::lineal (0, y, 0, y + h, { { 0, Color::hex (0x35383b) }, { 1, Color::hex (0x26282b) } }));
			l.rect (x + k - .4f, y, .8f, h, Color (1, 1, 1, .12f));
		};
		l.sombra (618, 160, 22, 90, 4, 6, Color (0, 0, 0, .5f));
		bloque (619, 159, 19, 22.5f, false, false);
		bloque (619, 181, 19, 21.5f, true, false);
		bloque (618, 203.5f, 21, 20.5f, false, true);
		l.rect (631, 205, 8, 18, Color::hex (0x8a6a30, .55f));
		bloque (618, 224, 21.5f, 23, false, true);
		l.redondo (625, 246.5f, 7, 2.6f, 1, Color::hex (0x1b1c1e));
	}

	/** Vueltas por segundo que pide la palanca. */
	double meta (bool tambor) const
	{
		int g = (int) val (GIRO);
		const int m = (int) val (MOTOR);
		if (g == 1) return 0;
		if (tambor && m == 1) g = 2 - g;
		if (g == 0) return tambor ? (m == 2 ? 0 : .6003) : .6496;
		return val (MAXIMA) * (tambor ? .98992 : 1.01004);
	}
	int pedido () const
	{
		const int t = (int) val (TIPO);
		if (t != REAL) return t | (int) val (DEFLECTOR) << 3;
		return t | (int) (val (SITIO) == 0 || val (DEFLECTOR)) << 3 | (int) val (SITIO) << 4 | (int) val (MIC_B) << 5 | (int) val (MIC_T) << 7 | (int) std::lround (val (ANCHO_B) * 60) << 8 | (int) std::lround (val (ANCHO_T) * 60) << 16;
	}
	static void matriz (Biquad& q, double r, double f, double z1, double z2, double g, double hz, double sr)
	{
		// Polos y ceros dados a 48 kHz: mismo decaimiento y mismo tono a cualquier frecuencia, y nivel igualado en hz
		const double e = 48000 / sr;
		auto pon = [] (double r, double w, double z1, double z2, double g, Biquad& q) { q.pon (g, -g * (z1 + z2), g * z1 * z2, 1, -2 * r * std::cos (w), r * r); };
		Biquad a;
		pon (r, 2 * PI * f / 48000, z1, z2, g, a);
		pon (std::pow (r, e), 2 * PI * f / sr, std::pow (z1, e), std::pow (z2, e), g, q);
		const double k = a.ganancia (hz, 48000) / q.ganancia (hz, sr);
		pon (std::pow (r, e), 2 * PI * f / sr, std::pow (z1, e), std::pow (z2, e), g * k, q);
	}
	void monta (int cifra)
	{
		_cifra = cifra;
		const int tipo = cifra & 7, base = tipo >= MADERA_IR && tipo <= PARTIDO_IR ? tipo - MADERA_IR + (tipo == PARTIDO_IR) : tipo;
		const bool def = cifra >> 3 & 1;
		_b.limpiar (); _t.limpiar ();
		for (int c = 0; c < 2; c++) { _b.tomas[c].clear (); _t.tomas[c].clear (); }
		for (auto& f : _f) f.limpiar ();
		for (auto& f : _eq) f.limpiar ();
		_f[0].paso_alto (1184, 1.008, _sr);
		_f[1].paso_banda (2497, .9067, _sr);
		matriz (_f[3], .55, 3500, .9956, .107, 1.2927, 1500, _sr);
		// La bocina «Horn IR»: más cuerpo y menos filo. Son filtros, no una grabación
		_eq[4].estante_alto (2300, .8, -6, _sr); _eq[5].campana (4200, 1.6, -4, _sr);
		_eq[0].campana (700, 1.2, 1.5, _sr); _eq[1].paso_bajo (9500, .8, _sr);
		const double R = _r;
		if (tipo == REAL) { monta_real (cifra); return; }
		// Bocina
		const double K = -.4078 * (def ? 1 : .771), g2 = def ? -.142 : .481;
		_b.frente.preparar ({ .3066, .4798, .0418, -.0477 }, R); _b.fondo.preparar ({ .175, .3128, .0915, -.0204 }, R);
		_b.lado.preparar ({ .2545, .3795, .0076, -.0316 }, R);
		double directo = -.4078;
		if (base == PROLINE) {
			_b.lado.preparar ({ .1541, .228, .002023, -.01252 }, R);
			_b.frente.preparar ({ .03008, .1394, .1272, .147, .03941, .08524, -.01026, .05548 }, R);
			_b.fondo.preparar ({ .173, .3167, .07844, -.0172 }, R);
			_b.caja (23, -11.85, 104.2, 192, 33, -105, 140, { -K, -K }, { -.9008 * K, -1.863 * K }, g2, -1);
			directo *= -1.158;
		} else if (base == PARTIDO) _b.caja (23, -11.922, 104.217, 192, 33, -105, 140, { .306 * K, 1.093 * K }, { .673 * K, 1.597 * K }, g2, -1);
		else _b.caja (23, -11.922, 104.217, 192, 33, -105, 140, { K, K }, { .609 * K, 1.609 * K }, g2, -1);
		for (int c = 0; c < 2; c++) _b.tomas[c].push_back ({ SENALES - 2 + c, 145.215f, (float) (c ? -1 : 1), 23, 0, (float) (directo * (base == PARTIDO ? (c ? 1.09 : .3) : 1)), 0, def ? 1 : 2 });
		// Tambor
		if (base == UNICO) {
			_f[2].paso_bajo (1889, .9937, _sr);
			_t.lado.preparar ({ .292 }, R); _t.frente.preparar ({ .6426 }, R); _t.fondo.preparar ({ .4242 }, R);
			_t.caja (28.75, 6.193, 123.7, 195, 32.86, -106.3, 142.8, { .6057, .6012 }, { .2854, .2863 }, .1324, 1);
		} else {
			_f[2].paso_bajo (538.2, .996, _sr);
			if (base == PROLINE) {
				_t.lado.preparar ({ .3009 }, R); _t.frente.preparar ({ .6414 }, R); _t.fondo.preparar ({ .4482 }, R);
				_t.caja (25.91, 5.949, 123.9, 194.8, 32, -105, 142, { .22, .2174 }, { .1923, .1932 }, .1293, 1);
			} else {
				const double l = base == PARTIDO ? .3907 : .3523, d = base == PARTIDO ? .1057 : .3523;
				_t.lado.preparar ({ .7521 }, R); _t.frente.preparar ({ .8902 }, R); _t.fondo.preparar ({ .43 }, R);
				_t.caja (25.8, 6.022, 123.9, 195.1, 32.64, -107.5, 143.9, { l, d }, { .4754 * l, .4754 * d }, .1332, 1);
			}
		}
	}
	/** Mueble de verdad: modelo propio. Un directo que gira ante cada micrófono, y rebotes que se van apagando. */
	void monta_real (int cifra)
	{
		const bool atras = cifra >> 4 & 1, abierta = !(cifra >> 3 & 1); // el deflector solo cuenta por detrás
		const int mb = cifra >> 5 & 3, mt = cifra >> 7 & 1;
		const double ab = (cifra >> 8 & 255) / 60. * 45, at = (cifra >> 16 & 255) / 60. * 45;
		_f[2].paso_bajo (570, .8, _sr);
		_b.lado.preparar ({ .33, .42, .13 }, _r); _t.lado.preparar ({ .5, .4 }, _r);
		_b.frente.preparar ({ 0 }, _r); _b.fondo.preparar ({ 0 }, _r); _t.frente.preparar ({ 0 }, _r); _t.fondo.preparar ({ 0 }, _r);
		// Con anchura cero los dos canales son el mismo; en medio-lateral, a los lados oyen lo contrario
		for (int c = 0; c < 2; c++) {
			const double s = c ? -1 : 1, abre = std::min (1., ab / 45);
			auto toma = [&] (Rotor& r, int senal, double d, double A, double grados, double g, double onda, double haz) {
				const double w = grados * PI / 180;
				r.tomas[c].push_back ({ senal, (float) d, 0, (float) (A * std::cos (w)), (float) (A * std::sin (w)), (float) g, (float) onda, 0, (float) haz });
			};
			const double base = atras ? 180 : 0, hb = abierta ? .55 : atras ? 0 : .2, ht = atras ? .17 : .1, nb = abierta ? 1.12 : 1;
			toma (_b, 0, atras ? 48 : 63, 25, base + s * ab, 1.1 * nb, .25, hb);
			toma (_b, 0, atras ? 61 : 78, 20, base + s * ab + 38, -.42 * nb, -.3, hb);
			toma (_t, 0, atras ? 40 : 52, 22, -base - s * at, .62, .22, ht);
			toma (_t, 0, atras ? 70 : 96, 14, -base - s * at + 120, .30, -.25, ht);
			for (int i = 0; i < 22; i++) {
				const double d = 95 + 38 * i + 26 * (azar (i, 48) + (c ? 0 : abre * (azar (i, 41) - azar (i, 48)))), cae = std::exp (-d / 260), gr = 360 * azar (i, 17) + s * ab * (i % 3 ? 1 : .4);
				toma (_b, std::min (1 + i / 4, ORDEN - 1), d, 9 + 20 * (azar (i, 5) + .5), base + gr, (i % 2 ? -1 : 1) * cae * nb * (.95 + azar (i, 23)), .5 * azar (i, 29), hb);
				if (i % 2 == 0) toma (_t, std::min (i / 8, 3), d + 20, 8 + 16 * (azar (i, 7) + .5), base + gr + 60, (azar (i, 3) > -.1 ? 1 : -1) * std::exp (-d / 330) * .34, .4 * azar (i, 31), ht);
			}
			if (mb == 2) for (size_t i = 0; i < _b.tomas[c].size (); i++) if (i % 3 == 1) _b.tomas[c][i].g *= (float) (c ? 1 - 2 * abre : 1);
		}
		// Cuatro retoques por micrófono y posición: cuerpo, techo, presencia y brillo (Hz, dB, Q)
		static const double EQ[2][3][12] = {
			{ { 1600, 5, 1.7, 7500, -9, .7, 2300, -2.5, .8, 2700, -4, 1.4 }, { 2600, 2, .8, 8000, -6, .7, 2200, -10, .8, 1100, 4, 1.2 }, { 1500, 3, 1, 5200, -6, .8, 2100, -6, .8, 800, 1.5, 1.5 } },
			{ { 1500, 6, 2, 7000, -5, .7, 1900, -9.5, .8, 1200, -3, 2 }, { 1500, 6, 1, 9000, -4, .7, 1900, -9.5, .8, 1200, -2, 2 }, { 1300, 5, 1, 6000, -7, .8, 1900, -8, .8, 1200, -2, 2 } } };
		const double* q = EQ[atras][std::min (mb, 2)];
		_eq[0].campana (q[0], q[2], q[1], _sr); _eq[1].estante_alto (q[3], q[5], q[4], _sr);
		_eq[4].estante_alto (q[6], q[8], q[7], _sr); _eq[5].campana (q[9], q[11], q[10], _sr);
		_eq[2].estante_bajo (mt ? 62 : 70, .9, (mt ? -15 : -17) + (atras ? 9 : 2), _sr); _eq[3].campana (mt ? 260 : 160, .8, mt ? .8 : atras ? .5 : 1, _sr);
	}

	double _sr = 48000, _r = 1;
	Rotor _b, _t;
	Anillo _sal[2];
	Biquad _f[4], _eq[6];
	float _mic = -1, _nivel[4] = {}, _fundido = 1;
	int _cifra = -1;
	bool _cambio = false;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<RotorCabinet> (); }
