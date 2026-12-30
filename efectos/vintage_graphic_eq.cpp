// Vintage Graphic EQ: diez bandas por octavas con Q proporcional a la ganancia.
#include "nucleo/vintage.hpp"
#include "nucleo/vintage_vista.hpp"
using namespace ol;

namespace {

enum { B0, FASE = 10, TUNE, MODELO, DRIVE, IN, VOL };

/** Posición eléctrica de cada fader según los dB que marca: el potenciómetro no es liso. */
const std::vector<std::pair<double, double>> RECORRIDO = {
	{ 0, 0 }, { .5, .01 }, { 1, .0261 }, { 1.5, .0372 }, { 2, .054 }, { 2.5, .0661 }, { 3, .0871 }, { 3.5, .0961 }, { 4, .1101 }, { 4.5, .1204 }, { 5, .1378 }, { 5.5, .15 }, { 6, .1722 },
	{ 6.5, .191 }, { 7, .2242 }, { 7.5, .2499 }, { 8, .2993 }, { 8.5, .3402 }, { 9, .4212 }, { 9.5, .4395 }, { 10, .4714 }, { 10.5, .4951 }, { 11, .5332 }, { 11.5, .561 }, { 12, .61 } };
const double U[4] = { .0871, .1722, .4212, .61 };

class Grafico final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Vintage Graphic EQ", "Fx|EQ", { 0x4f4c4551, 0x56696e47, 0x72617068, 0x69630001 }, 1028, 337, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = [] {
			std::vector<Param> v;
			for (const char* n : { "16K", "8K", "4K", "2K", "1K", "500", "250", "125", "63", "31" }) v.push_back ({ n, "dB", -12, 12, 0 });
			v.push_back ({ "Phase", "", 0, 1, 0, Escala::Pasos, 0, { "Natural", "Linear" } });
			v.push_back ({ "Tune", "semi", -12, 12, 0, Escala::Lineal, 0 });
			v.push_back ({ "Output Model", "", 0, 2, 1, Escala::Pasos, 0, { "Silky", "Punchy", "Smooth" } });
			v.push_back ({ "Drive", "", 0, 11, 5 });
			v.push_back ({ "EQ", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } });
			v.push_back ({ "Volume", "dB", -25, 25, 0 });
			return v;
		} ();
		return p;
	}
	void preparar (double sr) override { _m.preparar (sr); }
	void limpiar () override { _m.limpiar (); }
	int latencia () const override { return _m.latencia (val (FASE) > .5); }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		std::vector<double>& k = _clave;
		k.clear ();
		const bool on = val (IN) > .5;
		for (int i = 0; i < 10; i++) k.push_back (on ? std::copysign (vintage::tabla (RECORRIDO, std::fabs (val (i))), val (i)) : 0);
		k.push_back (std::pow (2., val (TUNE) / 12));
		_m.procesar (in, out, n, k, [&] (vintage::C s) {
			vintage::C z = 1;
			s /= k[10];
			for (int i = 0; i < 10; i++) if (k[i]) z *= vintage::intermedia (vintage::GRAFICO[i], U, 4, k[i], s);
			return z;
		}, (int) val (MODELO), val (FASE) > .5, val (DRIVE), db (val (VOL)));
	}
	bool animado () const override { return false; }
	void pintar (Lienzo& l) override
	{
		using namespace vintage;
		static const char* N[10] = { "31", "63", "125", "250", "500", "1.0K", "2.0K", "4.0K", "8.0K", "16.0K" };
		const Color azul = Color::hex (0x4a83a3), azul2 = Color::hex (0x3b6a85), gris = Color::hex (0x8f8f8f);
		chapa_vieja (l, 1028, 337, { { 0, Color::hex (0x2e2e2e) }, { .55f, Color::hex (0x222222) }, { 1, Color::hex (0x1a1a1a) } }, .06f, .012f);
		titulo (l, "Tune", 91.5f, 36, 12.6f, gris);
		pildora (*this, l, TUNE, 92.5f, 60, 62, 21, Color::hex (0x161616));
		titulo (l, "IN", 54.5f, 123, 11.8f, Color::hex (0xc4c4c4));
		lampara (l, 55, 156, val (IN) > .5);
		tecla (*this, l, IN, 45, 184.5f, 20, 20, false);
		static const float Y[5] = { 98, 140, 182, 224, 266 };
		for (int k = 0; k < 5; k++) l.rect (162, Y[k] - (k % 2 ? 1 : 2), 612, k % 2 ? 2 : 4, k % 2 ? azul2 : azul);
		l.texto ("+12", 140.5f, 102.5f, 12.2f, gris, Der, .15f);
		l.texto ("0", 140.5f, 186.5f, 12.2f, gris, Der, .15f);
		l.texto ("-12", 140.5f, 270.5f, 12.2f, gris, Der, .15f);
		for (int k = 0; k < 10; k++) {
			const int i = 9 - k;
			const float x = 162 + 68 * k, y = 182 - 7 * (float) val (i);
			titulo (l, N[k], x, 60, 12.6f, Color::hex (0xf2f2f2));
			l.redondo (x - 9.4f, 78.6f, 18.8f, 207.6f, 9.4f, Color (1, 1, 1, .07f));
			l.redondo (x - 9, 78.5f, 18, 206.5f, 9, Pintura::lineal (x - 9, 0, x + 9, 0, { { 0, Color::hex (0x080707) }, { .3f, Color::hex (0x141311) }, { .7f, Color::hex (0x141311) }, { 1, Color::hex (0x080707) } }));
			const bool rojo = i == 4;
			l.redondo (x - 8.6f, y - 12, 17.2f, 28.5f, 6, Color (0, 0, 0, .5f));
			l.redondo (x - 8, y - 14, 16, 28, 5.6f, rojo ? Color::hex (0x4d0f0a) : Color::hex (0x6c6c6a));
			l.redondo (x - 7.7f, y - 14, 15.4f, 27, 5.4f, Pintura::lineal (0, y - 14, 0, y + 14, rojo ? std::vector<std::pair<float, Color>> { { 0, Color::hex (0xdb7a6f) }, { .1f, Color::hex (0xc03a2e) }, { .5f, Color::hex (0x9e261b) }, { 1, Color::hex (0x74190f) } }
				: std::vector<std::pair<float, Color>> { { 0, Color::hex (0xf4f4f4) }, { .1f, Color::hex (0xcfcecd) }, { .5f, Color::hex (0xa6a6a6) }, { .85f, Color::hex (0x8a8a88) }, { 1, Color::hex (0x757573) } }));
			zonas.push_back ({ Zona::Vertical, i, x - 14, 78, 28, 207, 0, 168 });
		}
		l.rect (854, 23, 2, 288, Color::hex (0x3a6c89));
		titulo (l, "OUTPUT", 942, 28.5f, 14.6f, gris);
		titulo (l, "DRIVE", 941.5f, 60.5f, 11.8f, gris);
		corona (l, 941.6f, 124.4f, 47.4f, 120, 300.f / 11, { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11" }, 10.4f, gris);
		perilla_crema (l, 941.6f, 124.4f, angulo (*this, DRIVE));
		agarre (*this, DRIVE, 941.6f, 124.4f, 40);
		static const char* T[3] = { "Output Model", "Phase", "Volume" };
		static const int P[3] = { MODELO, FASE, VOL };
		for (int k = 0; k < 3; k++) { titulo (l, T[k], 941.5f, 186.5f + 48 * k, 12.6f, gris); pildora (*this, l, P[k], 941, 207 + 48 * k, 106, 21, Color::hex (0x161616)); }
	}

private:
	vintage::Motor _m;
	std::vector<double> _clave;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Grafico> (); }
