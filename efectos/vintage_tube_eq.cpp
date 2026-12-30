// Vintage Tube EQ: dos ecualizadores pasivos de válvulas, uno detrás del otro.
#include "nucleo/vintage.hpp"
#include "nucleo/vintage_vista.hpp"
using namespace ol;

namespace {

enum { IN1, REALCE_B, RECORTE_B, FREC_B, RECORTE_A, SEL_A, REALCE_A, FREC_A, ANCHO, IN2, PICO_B, FREC_PB, HUECO, FREC_H, PICO_A, FREC_PA, FASE, MODELO, DRIVE, VOL };

using vintage::C;
using Tabla = std::vector<std::pair<double, double>>;

// Recorridos medidos de los potenciómetros: no son lisos (de 5 a 6 no hacen nada).
const Tabla T_REALCE = { { 1, 0 }, { 1.25, .0255 }, { 1.5, .0436 }, { 1.75, .07 }, { 2, .088 }, { 2.25, .1917 }, { 2.5, .2601 }, { 3, .4272 }, { 3.5, .5898 }, { 4, .7478 }, { 4.5, .9674 }, { 5, 1.178 }, { 6, 1.178 },
	{ 6.25, 1.417 }, { 6.5, 1.5696 }, { 7, 1.932 }, { 7.5, 2.562 }, { 8, 3.118 }, { 8.5, 3.843 }, { 9, 4.464 }, { 9.5, 5.178 }, { 10, 5.754 } };
const Tabla T_RECORTE = { { 1, 0 }, { 1.25, .02206 }, { 1.5, .03357 }, { 1.75, .05212 }, { 2, .06345 }, { 2.25, .13014 }, { 2.5, .16905 }, { 3, .25299 }, { 3.5, .32173 }, { 4, .37875 }, { 4.5, .44584 }, { 5, .49978 }, { 6, .49978 },
	{ 6.25, .55112 }, { 6.5, .57981 }, { 7, .63783 }, { 7.5, .71332 }, { 8, .76282 }, { 8.5, .81191 }, { 9, .84415 }, { 9.5, .87404 }, { 10, .89435 } };
const Tabla T_HUECO = { { 0, 0 }, { .5, 62.6 }, { 1, 250.1 }, { 1.25, 370.8 }, { 1.5, 464.4 }, { 1.75, 623.3 }, { 2, 746 }, { 2.25, 954.5 }, { 2.5, 1107.8 }, { 3, 1545 }, { 3.5, 2075.1 }, { 4, 2686.7 }, { 4.5, 2778.4 }, { 5, 2871 },
	{ 5.25, 2953.8 }, { 5.5, 3008.6 }, { 5.75, 3092.2 }, { 6, 3148.9 }, { 6.25, 3236.9 }, { 6.5, 3295.9 }, { 7, 3454 }, { 7.5, 3550.3 }, { 8, 3655.3 }, { 8.5, 3781.3 }, { 9, 3910 }, { 9.5, 4053.1 }, { 10, 4199.1 } };
const Tabla T_FONDO = { { 0, 2000 }, { .5, 3136.1 }, { 1, 4371.8 }, { 1.25, 4824 }, { 1.5, 5092.2 }, { 1.75, 5451.7 }, { 2, 5670 }, { 2.25, 5956.4 }, { 2.5, 6113.4 }, { 3, 6387 }, { 3.5, 6525 }, { 4, 6476.1 }, { 4.5, 6455.8 }, { 5, 6424 },
	{ 5.25, 6408.8 }, { 5.5, 6391.2 }, { 5.75, 6363.1 }, { 6, 6343.5 }, { 6.25, 6310.6 }, { 6.5, 6286.9 }, { 7, 6216 }, { 7.5, 6176.1 }, { 8, 6125.3 }, { 8.5, 6060.2 }, { 9, 5991.1 }, { 9.5, 5909.8 }, { 10, 5823.1 } };

/** Ecualizador de arriba: estante de graves con realce y recorte, campana de agudos y estante de agudos. */
C arriba (const double* k, C s)
{
	static const double FB[4] = { .3003, .478, 1, 1.6667 }, FA[4] = { .294, .5128, 1, 1.6666 }, SEL[3] = { .2361, .5, 1 };
	static const double W[11] = { 1075.6, 2039.4, 3115.3, 4175.9, 5094.1, 6444, 8302.2, 10476.4, 12455.3, 14286.8, 16860.9 };
	static const double B[11] = { 10055, 10055, 10055, 18067, 15235, 29161, 29161, 46437, 46437, 49932, 53998 }, R[11] = { 34, 34, 34, 44, 41, 55, 55, 69, 69, 65, 60 };
	const int fb = (int) k[FREC_B], fa = (int) k[FREC_A];
	const double b = vintage::tabla (T_REALCE, k[REALCE_B]), a = vintage::tabla (T_RECORTE, k[RECORTE_B]);
	const double pb = b ? 320.5 / b * FB[fb] : 0, zb = pb + 320.5 * FB[fb], pa = a ? 673.8 / a * FA[fb] : 0, za = pa - 673.8 * FA[fb];
	C z = 1;
	if (b && a) z = (s * s + s * (pb + pa + 320.5 * FB[fb] - 673.8 * FA[fb]) + pb * pa * (1 + b - a + .07 * a * b)) / ((s + pb) * (s + pa));
	else if (b) z = (s + zb) / (s + pb);
	else if (a) z = (s + za) / (s + pa);
	const double x = k[REALCE_A] / 10, t = k[RECORTE_A] / 10, ap = B[fa] * x * x;
	double K = 1, p = 0;
	if (t > 0) { p = 1e4 / (.3195 + 4.28 * t - .69 * t * t); K = p * (.32 + 4.275 * t - 4.275 * t * t) * 1e-4; p *= SEL[(int) k[SEL_A]]; }
	C dc = 1;
	if (x > 0) {
		const double al = R[fa] + B[fa] * (1.0916 * x + .27287 * k[ANCHO] / 10), w2 = W[fa] * W[fa];
		const C n = s * s + al * s + w2;
		dc = n - ap * s;
		z *= n / dc;
		if (b) z *= (s + pb) * dc / ((s + pb) * dc + .0825 * 320.5 * FB[fb] * ap * s); // se cargan entre sí
		if (a) z *= (s + pa) * dc / ((s + pa) * dc + .0076 * 673.8 * FA[fb] * ap * s);
		if (t > 0) z *= (s + p) * dc / ((s + p) * dc - .0916 * (1 - K) * ap * s * s);
	}
	if (t > 0) {
		const C n = K * s + p, d = s + p;
		z *= n / d;
		if (b) z *= 1. + 377 * (1 - K) * FB[fb] * s / ((s + zb) * n);
		if (a) z *= (s + pa) * d / ((s + pa) * d + 56.1 * (1 - K) * FA[fb] * s);
	}
	return z;
}
/** Ecualizador de abajo: pico de graves, hueco y pico de agudos. */
C abajo (const double* k, C s)
{
	static const double WB[5] = { 203, 305.8, 510.2, 718.4, 1017.2 }, BB[5] = { 532, 717.4, 1075, 1075, 2142.4 }, RB[5] = { 35, 40.8, 48.2, 48.2, 66.4 };
	static const double WA[5] = { 1517, 1949.6, 2990.9, 3997.9, 4903.2 }, BA[5] = { 1828.8, 1828.8, 2478, 2478, 2478 }, RA[5] = { 35.2, 35.2, 40.7, 40.7, 40.7 };
	static const double WH[11] = { 197.6, 298.4, 527.9, 735.1, 1056.5, 1590.9, 2091.3, 3183.7, 4236.7, 5359, 7047.5 };
	static const double NH[11] = { 128.87, 182.66, 419.7, 419.7, 556.6, 971.2, 1624, 1624, 1624, 1624, 1404.3 }, DH[11] = { 399, 587.5, 1415.3, 1415.3, 1905.7, 3401.3, 5823.1, 5823.1, 5823.1, 5823.1, 5035 };
	C z = 1;
	auto pico = [&] (double v, double w, double B, double r, double q) { if (v <= 0) return; const C n = s * s + s * (r + q * B * v) + w * w; z *= n / (n - B * v * v * s); };
	const int fb = (int) k[FREC_PB], fa = (int) k[FREC_PA], fh = (int) k[FREC_H];
	pico (k[PICO_B] / 10, WB[fb], BB[fb], RB[fb], 1.2897);
	pico (k[PICO_A] / 10, WA[fa], BA[fa], RA[fa], 1.4628);
	if (k[HUECO] > 0) { const double d = DH[fh] / 5823.1 * vintage::tabla (T_FONDO, k[HUECO]); const C n = s * s + d * s + WH[fh] * WH[fh]; z *= (n - s * ((DH[fh] - NH[fh]) / 4199.1 * vintage::tabla (T_HUECO, k[HUECO]))) / n; }
	return z;
}

class Valvulas final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Vintage Tube EQ", "Fx|EQ", { 0x4f4c4551, 0x56696e54, 0x75626545, 0x51000001 }, 1028, 667, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> no_si = { "Off", "On" };
		static const std::vector<Param> p = {
			{ "EQ 1", "", 0, 1, 1, Escala::Pasos, 0, no_si },
			{ "Low Boost", "", 0, 10, 0 },
			{ "Low Atten", "", 0, 10, 0 },
			{ "Low Freq", "", 0, 3, 2, Escala::Pasos, 0, { "20 Hz", "30 Hz", "60 Hz", "100 Hz" } },
			{ "High Atten", "", 0, 10, 0 },
			{ "High Atten Sel", "", 0, 2, 2, Escala::Pasos, 0, { "5 kHz", "10 kHz", "20 kHz" } },
			{ "High Boost", "", 0, 10, 0 },
			{ "High Freq", "", 0, 10, 5, Escala::Pasos, 0, { "1 kHz", "2 kHz", "3 kHz", "4 kHz", "5 kHz", "6 kHz", "8 kHz", "10 kHz", "12 kHz", "14 kHz", "16 kHz" } },
			{ "High Bandwidth", "", 0, 10, .5 },
			{ "EQ 2", "", 0, 1, 1, Escala::Pasos, 0, no_si },
			{ "Low Peak", "", 0, 10, 0 },
			{ "Low Peak Freq", "", 0, 4, 0, Escala::Pasos, 0, { "200 Hz", "300 Hz", "500 Hz", "700 Hz", "1 kHz" } },
			{ "Dip", "", 0, 10, 0 },
			{ "Dip Freq", "", 0, 10, 3, Escala::Pasos, 0, { "200 Hz", "300 Hz", "500 Hz", "700 Hz", "1 kHz", "1.5 kHz", "2 kHz", "3 kHz", "4 kHz", "5 kHz", "7 kHz" } },
			{ "High Peak", "", 0, 10, 0 },
			{ "High Peak Freq", "", 0, 4, 0, Escala::Pasos, 0, { "1.5 kHz", "2 kHz", "3 kHz", "4 kHz", "5 kHz" } },
			{ "Phase", "", 0, 1, 0, Escala::Pasos, 0, { "Natural", "Linear" } },
			{ "Output Model", "", 0, 2, 0, Escala::Pasos, 0, { "Silky", "Punchy", "Smooth" } },
			{ "Drive", "", 0, 11, 4 },
			{ "Volume", "dB", -25, 25, 0 },
		};
		return p;
	}
	void preparar (double sr) override { _m.preparar (sr); }
	void limpiar () override { _m.limpiar (); }
	int latencia () const override { return _m.latencia (val (FASE) > .5); }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		_clave.resize (FASE);
		for (int i = 0; i < FASE; i++) _clave[i] = val (i);
		const double* k = _clave.data ();
		_m.procesar (in, out, n, _clave, [k] (C s) { return (k[IN1] > .5 ? arriba (k, s) : C (1)) * (k[IN2] > .5 ? abajo (k, s) : C (1)); }, (int) val (MODELO), val (FASE) > .5, val (DRIVE), db (val (VOL)));
	}
	bool animado () const override { return false; }
	void pintar (Lienzo& l) override
	{
		using namespace vintage;
		static const std::vector<const char*> D = { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10" };
		chapa_vieja (l, 1028, 667, { { 0, Color::hex (0x3a5159) }, { .5f, Color::hex (0x384f57) }, { 1, Color::hex (0x2f4148) } }, .09f, .012f);
		struct K { int i; const char* t; float x, y, yt; };
		for (const K& k : { K { REALCE_B, "LOW BOOST", 158.5f, 111, 41 }, K { RECORTE_B, "LOW ATTEN", 297, 111.5f, 41 }, K { REALCE_A, "HIGH BOOST", 508.5f, 112.5f, 41 }, K { RECORTE_A, "HIGH ATTEN", 752.5f, 111.5f, 41 }, K { ANCHO, "HIGH BANDWIDTH", 438, 273.5f, 202 },
				K { PICO_B, "LOW PEAK", 268.5f, 528, 456 }, K { HUECO, "DIP", 534.5f, 528, 457 }, K { PICO_A, "HIGH PEAK", 782, 528, 457 } }) {
			perilla_negra (*this, l, k.i, k.x, k.y, D);
			titulo (l, k.t, k.x, k.yt, 12.6f, CLARA);
		}
		titulo (l, "LOW FREQ", 234.5f, 202, 12.6f, CLARA);
		pico (*this, l, FREC_B, 228.3f, 274, -135, 30, { "20", "30", "60", "100" }, { { -38, -36 }, { -14, -51 }, { 13.5f, -51 }, { 40, -36 } }, "Hz", 322);
		titulo (l, "HIGH FREQ", 580.5f, 202, 12.6f, CLARA);
		pico (*this, l, FREC_A, 581.2f, 274, 120, 30, { "1", "2", "3", "4", "5", "6", "8", "10", "12", "14", "16" }, { { -24, 42 }, { -42, 25 }, { -48, -1 }, { -43, -25 }, { -26, -43 }, { 0, -50 }, { 25.5f, -43 }, { 44, -26 }, { 50.5f, -1 }, { 44, 25 }, { 27.5f, 42 } }, "kHz", 323);
		titulo (l, "HIGH ATTEN SEL", 752.5f, 202, 12.6f, CLARA);
		pico (*this, l, SEL_A, 752.8f, 274, -120, 30, { "5", "10", "20" }, { { -26, -43.5f }, { 0, -50.5f }, { 28.5f, -43.5f } }, "kHz", 323);
		titulo (l, "LOW FREQ", 146.5f, 457, 12.6f, CLARA);
		pico (*this, l, FREC_PB, 148.5f, 528.5f, -150, 30, { "0.2", "0.3", "0.5", "0.7", "1.0" }, { { -47.5f, -27 }, { -31, -44.5f }, { -.5f, -51 }, { 29.5f, -44.5f }, { 45.5f, -27 } }, "kHz", 577);
		titulo (l, "DIP FREQ", 417.5f, 457, 12.6f, CLARA);
		pico (*this, l, FREC_H, 416.5f, 528.5f, 120, 30, { "0.2", "0.3", "0.5", "0.7", "1", "1.5", "2", "3", "4", "5", "7" }, { { -31, 42 }, { -48, 24 }, { -54.5f, -1 }, { -47.5f, -26 }, { -25.5f, -44.5f }, { -2, -50 }, { 24, -44.5f }, { 40, -26 }, { 47, -1 }, { 40.5f, 24 }, { 23.5f, 42 } }, "kHz", 578);
		titulo (l, "HIGH FREQ", 665, 457, 12.6f, CLARA);
		pico (*this, l, FREC_PA, 666.8f, 528.5f, -150, 30, { "1.5", "2", "3", "4", "5" }, { { -46.5f, -27 }, { -26.5f, -45 }, { -1.5f, -51 }, { 24.5f, -45 }, { 42, -24.5f } }, "kHz", 577);
		for (int k = 0; k < 2; k++) {
			const float y = 317.f * k;
			titulo (l, "IN", 51.5f, 140 + y, 12, CLARA);
			joya (l, 50.8f, 174 + y, val (k ? IN2 : IN1) > .5);
			palanca (*this, l, k ? IN2 : IN1, 50.4f, 223.5f + y);
		}
		const Color raya = Color::hex (0x73868c);
		l.rect (27, 372.5f, 806, 1, raya);
		l.rect (854.5f, 22, 1, 623, raya);
		titulo (l, "OUTPUT", 942, 39, 12.8f, CLARA);
		titulo (l, "DRIVE", 940.5f, 141, 12.6f, CLARA);
		perilla_negra (*this, l, DRIVE, 940.5f, 213, { "0", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11" });
		titulo (l, "Output Model", 942, 290, 12.8f, Color::hex (0xa3b0b4));
		titulo (l, "PHASE", 940.5f, 456, 12.6f, CLARA);
		titulo (l, "VOLUME", 941.5f, 540, 12.6f, CLARA);
		const float y[3] = { 314.5f, 480.5f, 566.5f };
		const int p[3] = { MODELO, FASE, VOL };
		for (int k = 0; k < 3; k++) pildora (*this, l, p[k], 940.5f, y[k], 106, 21, Color::hex (0x263940), Color (1, 1, 1, .05f));
	}

private:
	vintage::Motor _m;
	std::vector<double> _clave;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Valvulas> (); }
