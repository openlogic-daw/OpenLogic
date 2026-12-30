// Vintage Console EQ: corte de graves, estante de graves, media y estante de agudos de una consola clásica.
#include "nucleo/vintage.hpp"
#include "nucleo/vintage_vista.hpp"
using namespace ol;

namespace {

enum { G_ALTA, G_MEDIA, F_MEDIA, G_BAJA, F_BAJA, F_CORTE, ON_BAJA, ON_MEDIA, ON_ALTA, ON_CORTE, FASE, MODELO, DRIVE, IN, VOL };

const double U[4] = { .25, .5, .75, 1 };
/** Amortiguación de la banda media según su mando, de octavo en octavo entre -1 y 1; el realce es el recorte dado la vuelta. */
const std::vector<std::pair<double, double>> MEDIA = {
	{ -1, 2148.7 }, { -.875, 3832 }, { -.75, 5326.5 }, { -.625, 6881 }, { -.5, 8255.9 }, { -.375, 9680.6 }, { -.25, 10936.4 }, { -.125, 12233.9 }, { 0, 13341 },
	{ .125, 14447.7 }, { .25, 15547 }, { .375, 16504.2 }, { .5, 17477.4 }, { .625, 18316.1 }, { .75, 19159 }, { .875, 19877.6 }, { 1, 20591 } };

/** Los dos estantes comparten etapa y se influyen. Este circuito equivalente, ajustado a lo medido,
 *  da cuánto se aparta la pareja del producto de los dos por separado. */
struct Red { double r1, p, sp, ss, r3, sw, sab, sg, sa, s3; };
vintage::C estantes (const Red& baja, double xb, const Red& alta, double xa, vintage::C s)
{
	using vintage::C;
	C n = 9.5386, d = n;
	auto red = [&] (const Red& r, double x) {
		const C y1 = 1. / (r.r1 + r.ss / s), yc = s / r.sp, ya = 1. / std::max (1e-9 * r.p, (1 - x) / 2 * r.p) + yc, yb = 1. / std::max (1e-9 * r.p, (1 + x) / 2 * r.p) + yc;
		const C yab = s / r.sab, y3 = 1. / (1. / (1. / r.r3 + s / r.s3) + r.sw / s), yt = s / r.sa, w = ya + yb + y3 + s / r.sg;
		const C aa = y1 + ya + yab + yt - ya * ya / w, bb = y1 + yb + yab + yt - yb * yb / w, ab = -yab - ya * yb / w, k = y3 * y1 / (w * (aa * bb - ab * ab));
		n += k * (ya * bb - yb * ab); d += k * (yb * aa - ya * ab);
	};
	red (baja, xb); red (alta, xa);
	return n / d;
}
vintage::C influencia (int f, double xb, double xa, vintage::C s)
{
	static const Red ALTA = { 1e-15, .0044323, 2234.7, 5.977, .0080736, .11895, 50.617, 3.3697, 12.312, 7.2299 };
	static const Red BAJA[4] = {
		{ .00074756 * .2718, .009167, 1e12, 1e-15, .004382 * 1.9163, 1e-13, 1e12, 1e13, .0099092, 1e13 }, { .00074756 * .6221, .009167, 1e12, 1e-15, .004382 * 1.3422, 1e-13, 1e12, 1.9219, .030161, 1e13 },
		{ .00074756, .009167, 1e12, 1e-15, .004382, 1e-13, 1e12, 2.5234, .061469, 1e13 }, { .00074756 * 1.0309, .009167, 1e12, 1e-15, .004382 * 1.0633, 1e-13, 1e12, 12.511, .1096, 1e13 } };
	return estantes (BAJA[f], xb, ALTA, xa, s) / (estantes (BAJA[f], xb, ALTA, 0, s) * estantes (BAJA[f], 0, ALTA, xa, s));
}

class Consola final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Vintage Console EQ", "Fx|EQ", { 0x4f4c4551, 0x56696e43, 0x6f6e736f, 0x6c650001 }, 1028, 337, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> no_si = { "Off", "On" };
		static const std::vector<Param> p = {
			{ "High Gain", "", -1, 1, 0, Escala::Lineal, 2 },
			{ "Mid Gain", "", -1, 1, 0, Escala::Lineal, 2 },
			{ "Mid Frequency", "", 0, 5, 3, Escala::Pasos, 0, { "360 Hz", "700 Hz", "1.6 kHz", "3.2 kHz", "4.8 kHz", "7.2 kHz" } },
			{ "Low Gain", "", -1, 1, 0, Escala::Lineal, 2 },
			{ "Low Frequency", "", 0, 3, 2, Escala::Pasos, 0, { "35 Hz", "60 Hz", "110 Hz", "220 Hz" } },
			{ "Low Cut Frequency", "", 0, 3, 0, Escala::Pasos, 0, { "50 Hz", "80 Hz", "160 Hz", "300 Hz" } },
			{ "Low On", "", 0, 1, 1, Escala::Pasos, 0, no_si },
			{ "Mid On", "", 0, 1, 1, Escala::Pasos, 0, no_si },
			{ "High On", "", 0, 1, 1, Escala::Pasos, 0, no_si },
			{ "Low Cut On", "", 0, 1, 0, Escala::Pasos, 0, no_si },
			{ "Phase", "", 0, 1, 0, Escala::Pasos, 0, { "Natural", "Linear" } },
			{ "Output Model", "", 0, 2, 2, Escala::Pasos, 0, { "Silky", "Punchy", "Smooth" } },
			{ "Drive", "", 0, 11, 4 },
			{ "EQ", "", 0, 1, 1, Escala::Pasos, 0, no_si },
			{ "Volume", "dB", -25, 25, 0 },
		};
		return p;
	}
	void preparar (double sr) override { _m.preparar (sr); }
	void limpiar () override { _m.limpiar (); }
	int latencia () const override { return _m.latencia (val (FASE) > .5); }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		using vintage::C;
		const bool on = val (IN) > .5;
		_clave = { (double) on, on && val (ON_ALTA) > .5 ? val (G_ALTA) : 0, on && val (ON_MEDIA) > .5 ? val (G_MEDIA) : 0, val (F_MEDIA), on && val (ON_BAJA) > .5 ? val (G_BAJA) : 0, val (F_BAJA), on && val (ON_CORTE) > .5 ? val (F_CORTE) + 1 : 0 };
		const auto& k = _clave;
		_m.procesar (in, out, n, k, [&] (C s) {
			static const double W[6] = { 355.9, 699.9, 1599.6, 3222, 5192, 7264.6 }, A[6] = { .1, .1818, .4445, 1, 1, 1 };
			if (!k[0]) return C (1);
			C z = .9953 * (1. + s / 40600.) / (1. + s / 20100.); // el circuito, aun plano, redondea un poco los agudos
			if (k[1]) z *= vintage::intermedia (vintage::CONSOLA_AGUDOS, U, 4, k[1], s);
			if (k[4]) z *= vintage::intermedia (vintage::CONSOLA_GRAVES[(int) k[5]], U, 4, k[4], s);
			if (k[1] && k[4] && s != 0.) z *= influencia ((int) k[5], k[4], k[1], s);
			if (k[2]) { const int f = (int) k[3]; const C q = s * s + W[f] * W[f]; z *= (q + s * (A[f] * vintage::tabla (MEDIA, k[2]))) / (q + s * (A[f] * vintage::tabla (MEDIA, -k[2]))); }
			if (k[6]) z *= vintage::respuesta (vintage::CONSOLA_CORTE[(int) k[6] - 1], s);
			return z;
		}, (int) val (MODELO), val (FASE) > .5, val (DRIVE), db (val (VOL)));
	}
	bool animado () const override { return false; }
	void pintar (Lienzo& l) override
	{
		using namespace vintage;
		const Color azul = Color::hex (0x31588a), arr = Color::hex (0x505256), ab = Color::hex (0x26282a);
		chapa_vieja (l, 1028, 337, { { 0, Color::hex (0x363b42) }, { .35f, Color::hex (0x2d3037) }, { .65f, Color::hex (0x23272a) }, { 1, Color::hex (0x1a1c20) } }, .03f, .006f);
		lampara (l, 55, 138.6f, val (IN) > .5);
		tecla (*this, l, IN, 44.2f, 166, 21.6f, 48.5f, true);

		// Botones con el dibujo de cada curva
		struct B { int i; float x; };
		for (const B& b : { B { ON_CORTE, 213 }, B { ON_BAJA, 383 }, B { ON_MEDIA, 553 }, B { ON_ALTA, 723 } }) {
			const bool on = val (b.i) > .5;
			const float x = b.x, y = 27.3f;
			const Color c = on ? Color::hex (0x8dc3f2) : Color::hex (0x7b8087);
			l.redondo (x - 25.6f, y - 14, 51.2f, 28.6f, 2.5f, Color::hex (0x17191d));
			l.rect (x - 24, y + 14.6f, 48, .8f, Color (1, 1, 1, .08f));
			l.redondo (x - 24.4f, y - 12.8f, 48.8f, 26, 1.6f, on ? Pintura::lineal (0, y - 13, 0, y + 13, { { 0, Color::hex (0x292c31) }, { 1, Color::hex (0x2f3238) } }) : Pintura::lineal (0, y - 13, 0, y + 13, { { 0, Color::hex (0x3b4047) }, { 1, Color::hex (0x33373d) } }));
			if (b.i == ON_CORTE) l.trazar ({ { x - 11, y + 7 }, { x - 6.5f, y + 3 }, { x - 2.5f, y - 2.4f }, { x + .5f, y - 5 }, { x + 3.5f, y - 5.8f }, { x + 11, y - 5.8f } }, 1.5f, c);
			else if (b.i == ON_MEDIA) {
				l.trazar ({ { x - 6, y }, { x - 3.5f, y - 1.6f }, { x - 1.4f, y - 4.6f }, { x, y - 5.6f }, { x + 1.4f, y - 4.6f }, { x + 3.5f, y - 1.6f }, { x + 6, y }, { x + 3.5f, y + 1.6f }, { x + 1.4f, y + 4.6f }, { x, y + 5.6f }, { x - 1.4f, y + 4.6f }, { x - 3.5f, y + 1.6f } }, 1.5f, c, true);
				l.linea (x - 12, y, x - 6, y, 1.5f, c); l.linea (x + 6, y, x + 12, y, 1.5f, c);
			} else {
				const float d = b.i == ON_BAJA ? 1 : -1;
				for (float s : { -1.f, 1.f }) l.trazar ({ { x - 12 * d, y + 5.6f * s }, { x - 6 * d, y + 5.6f * s }, { x - 3 * d, y + 4.6f * s }, { x + 1 * d, y + 1.2f * s }, { x + 3.6f * d, y }, { x + 12 * d, y } }, 1.5f, c);
			}
			zonas.push_back ({ Zona::Boton, b.i, x - 26, y - 14, 52, 28 });
		}
		// Selectores azules
		struct S { int i; const char* t; float x, y, a0; const char* u; std::vector<const char*> n; std::vector<Punto> p; };
		static const std::vector<S> sel = {
			{ F_CORTE, "LOW CUT", 212.6f, 171.4f, 150, "Hz", { "50", "80", "160", "300" }, { { -43, 23 }, { -48, -8 }, { -37, -36 }, { -1, -46 } } },
			{ F_BAJA, "LOW FREQ", 383.4f, 259.4f, -150, "Hz", { "35", "60", "110", "220" }, { { -43.5f, -23 }, { -14, -46 }, { 14.5f, -46 }, { 45, -23 } } },
			{ F_MEDIA, "MID FREQ", 553.4f, 259.4f, 170, "kHz", { "0.36", "0.7", "1.6", "3.2", "4.8", "7.2" }, { { -53.5f, 8 }, { -44, -23 }, { -18.5f, -44.5f }, { 17, -44.5f }, { 43, -23 }, { 48, 8 } } },
		};
		for (const S& s : sel) {
			titulo (l, s.t, s.x, s.y - 66 + (s.i == F_CORTE ? 0 : 1.4f), 11.8f);
			std::vector<Punto> z;
			for (size_t k = 0; k < s.n.size (); k++) { z.push_back ({ s.x + s.p[k].x, s.y + s.p[k].y }); l.texto (s.n[k], z[k].x, z[k].y + 4.2f, 11.6f, LETRA, Centro, .15f); }
			plato (l, s.x, s.y, 38.2f, arr, ab);
			selector_barra (l, s.x, s.y, (s.a0 + 40 * (float) val (s.i)) * RAD, azul);
			l.texto (s.u, s.x - .6f, s.y + 50, 11.6f, LETRA, Centro, .15f);
			agarre (*this, s.i, s.x, s.y, 36, 40.f * s.n.size ());
			opciones (*this, s.i, z);
		}
		// Ganancias
		struct G { int i; const char* t; float x, y; };
		for (const G& g : { G { G_BAJA, "LOW GAIN", 383.4f, 122.4f }, G { G_MEDIA, "MID GAIN", 553.4f, 122.4f }, G { G_ALTA, "HIGH GAIN", 723.4f, 169.4f } }) {
			titulo (l, g.t, g.x, g.y - 64.4f, 11.8f);
			puntos (l, g.x, g.y, 45, 10);
			l.texto ("0", g.x, g.y - 42.2f, 11.4f, LETRA, Centro, .15f);
			l.rect (g.x - 45, g.y - 48.6f, 8, 1.2f, LETRA);
			l.rect (g.x + 38.6f, g.y - 48.6f, 9, 1.2f, LETRA); l.rect (g.x + 42.5f, g.y - 52.5f, 1.2f, 9, LETRA);
			plato (l, g.x, g.y, 38.6f, Color::hex (0x66696d), Color::hex (0x33353a));
			perilla_dentada (l, g.x, g.y, angulo (*this, g.i));
			agarre (*this, g.i, g.x, g.y, 38);
		}
		l.rect (854, 23, 2, 288, Color::hex (0x595c61));
		titulo (l, "OUTPUT", 941, 27, 15, LETRA);
		titulo (l, "DRIVE", 941, 58, 11.8f, LETRA);
		puntos (l, 940.4f, 122.4f, 45, -1);
		plato (l, 940.4f, 122.4f, 37.8f, Color::hex (0x4d5156), Color::hex (0x2e3135));
		selector_barra (l, 940.4f, 122.4f, angulo (*this, DRIVE), Color::hex (0x6e3225));
		agarre (*this, DRIVE, 940.4f, 122.4f, 38);
		static const char* T[3] = { "Output Model", "Phase", "Volume" };
		static const int P[3] = { MODELO, FASE, VOL };
		for (int k = 0; k < 3; k++) { titulo (l, T[k], 941.5f, 186.5f + 48 * k, 12.6f, Color::hex (0xa3a6aa)); pildora (*this, l, P[k], 941, 207 + 48 * k); }
	}

private:
	vintage::Motor _m;
	std::vector<double> _clave;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Consola> (); }
