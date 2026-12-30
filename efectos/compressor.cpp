// Compressor: siete modelos, limitador, distorsión y filtro en la cadena lateral.
#include "nucleo/compresor.hpp"
#include "nucleo/compresor_vista.hpp"
using namespace ol;

namespace {

enum { MODELO, UMBRAL, RATIO, SUBIR, RODILLA, ATAQUE, SOLTAR, AUTO, AUTOGAN, ENTRADA, SALIDA, MEZCLA, LIM, LIM_U, DIST,
	CANALES, DETECTOR, FILTRO, F_MODO, F_FREC, F_Q, F_GAN, VISTA, PESTANA };

/** El Attack reparte 0–50 ms en la primera mitad y 50–200 en la segunda. */
std::vector<double> recorrido ()
{
	static const double A[6] = { 0, 5, 10, 15, 20, 50 }, B[5] = { 50, 80, 120, 160, 200 };
	std::vector<double> v;
	for (int i = 0; i < 20; i++) v.push_back (A[i / 4] + (A[i / 4 + 1] - A[i / 4]) * (i % 4) / 4.);
	for (int i = 0; i < 20; i++) v.push_back (B[i / 5] + (B[i / 5 + 1] - B[i / 5]) * (i % 5) / 5.);
	v.push_back (200);
	return v;
}

class Compressor final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Compressor", "Fx|Dynamics", { 0x4f4c4551, 0x436f6d70, 0x72657373, 0x6f720001 }, 1028, 669, true };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Circuit Type", "", 0, 6, 0, Escala::Pasos, 0, { "Platinum Digital", "Studio VCA", "Studio FET", "Classic VCA", "Vintage VCA", "Vintage FET", "Vintage Opto" } },
			{ "Threshold", "dB", -50, 0, -20, Escala::Lineal, 1 },
			{ "Ratio", ":1", 1, 30, 2.1, Escala::Log, 1 },
			{ "Make Up", "dB", -20, 50, 0, Escala::Lineal, 1, {}, 1, { -20, -15, -10, -5, 0, 5, 10, 15, 20, 30, 40, 50 } },
			{ "Knee", "", 0, 1, .7, Escala::Lineal, 1 },
			{ "Attack", "ms", 0, 200, 15, Escala::Lineal, 1, {}, 1, recorrido () },
			{ "Release", "ms", 5, 5000, 51, Escala::Lineal, 0, {}, 1, { 5, 10, 20, 50, 100, 150, 200, 500, 1000, 2000, 5000 } },
			{ "Auto Release", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } },
			{ "Auto Gain", "", 0, 2, 2, Escala::Pasos, 0, { "Off", "0 dB", "-12 dB" } },
			{ "Input Gain", "dB", -30, 30, 0, Escala::Lineal, 1 },
			{ "Output Gain", "dB", -30, 30, 0, Escala::Lineal, 1 },
			{ "Mix", "%", 0, 100, 100, Escala::Lineal, 0 },
			{ "Limiter", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Limiter Threshold", "dB", -10, 0, 0, Escala::Lineal, 1 },
			{ "Output Distortion", "", 0, 3, 0, Escala::Pasos, 0, { "Off", "Soft", "Hard", "Clip" } },
			{ "Side Chain Detection", "", 0, 1, 0, Escala::Pasos, 0, { "Max", "Sum" } },
			{ "Side Chain Level", "", 0, 1, 1, Escala::Pasos, 0, { "Peak", "RMS" } },
			{ "Side Chain Filter", "", 0, 2, 0, Escala::Pasos, 0, { "Off", "Listen", "On" } },
			{ "Side Chain Filter Mode", "", 0, 4, 0, Escala::Pasos, 0, { "LP", "BP", "HP", "ParEQ", "HS" } },
			{ "Side Chain Filter Frequency", "Hz", 20, 20000, 7040, Escala::Log, 0 },
			{ "Side Chain Filter Q", "", .5, 5, 1, Escala::Log, 2 },
			{ "Side Chain Filter Gain", "dB", -24, 24, 0, Escala::Lineal, 1 },
			{ "Display", "", 0, 1, 0, Escala::Pasos, 0, { "Meter", "Graph" } },
			{ "Panel", "", 0, 1, 1, Escala::Pasos, 0, { "Side Chain", "Output" } },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; _c.preparar (sr); limpiar (); }
	void limpiar () override
	{
		_c.limpiar (); _f.limpiar (); _lim = 1; _limp = 0; _ruta = 0; _pg = 1; _n = 0;
		for (int c = 0; c < 2; c++) { ent[c].limpiar (); sal[c].limpiar (); }
		aguja = 0; for (auto& h : historia) h = -200.f;
	}
	void poner ()
	{
		_c.modelo = (int) val (MODELO); _c.umbral = val (UMBRAL); _c.ratio = val (RATIO); _c.rodilla = val (RODILLA);
		_c.ataque = val (ATAQUE); _c.soltar = val (SOLTAR); _c.automatico = val (AUTO) > .5; _c.rms = val (DETECTOR) > .5;
		_c.ajustar ();
	}
	void procesar (const float* const* in, float* const* out, const float* const* lado, int n) override
	{
		poner ();
		const int ag = (int) val (AUTOGAN), filtro = (int) val (FILTRO), tipo = (int) val (DIST);
		const double E = db (val (ENTRADA)), S = db (val (SALIDA)), G = db (val (SUBIR) + (ag ? _c.automatica (ag == 1 ? 0 : -12) : 0));
		const double m = val (MEZCLA) * .01, techo = db (val (LIM_U));
		const double crece = std::exp (-1 / (.0715 * _sr));
		const bool lim = val (LIM) > .5, suma = val (CANALES) > .5;
		if (filtro) {
			const double f = val (F_FREC), q = val (F_Q), h = val (F_GAN), A = std::pow (10., std::fabs (h) / 40);
			switch ((int) val (F_MODO)) {
			case 0: _f.paso_bajo (f, q, _sr); break;
			case 1: _f.paso_banda (f, q, _sr); break;
			case 2: _f.paso_alto (f, q, _sr); break;
			case 3: _f.campana (f, q / A, h, _sr); break;
			default: _f.estante_alto (f, 1 / std::sqrt (std::max (.04, (A + 1 / A) * (1 / q - 1) + 2)), h, _sr); // aquí Q es la pendiente
			}
		}
		float pe[2] = {}, ps[2] = {}, rojo = 0;
		double pg = 1, px = 0;
		for (int i = 0; i < n; i++) {
			const double x[2] = { in[0][i] * E, in[1][i] * E };
			double k[2] = { lado ? lado[0][i] : x[0], lado ? lado[1][i] : x[1] };
			if (filtro) for (int c = 0; c < 2; c++) k[c] = _f.tic (k[c], c);
			const double v = suma ? std::fabs (k[0] + k[1]) / 2 : std::max (std::fabs (k[0]), std::fabs (k[1]));
			const double g = _c.tic (v);
			pg = std::min (pg, g); px = std::max (px, v);
			double y[2] = { x[0] * g * G, x[1] * g * G };
			if (lim) {
				_limp = std::max (std::max (std::fabs (y[0]), std::fabs (y[1])), _limp * crece);
				const double r = std::min (1., techo / std::max (_limp, 1e-9));
				if (r < .999) rojo = 1;
				for (double& z : y) z *= r;
			}
			for (int c = 0; c < 2; c++) {
				double z = m * recorte (y[c], tipo) + (1 - m) * x[c];
				if (filtro == 1) z = k[c];
				z *= S;
				pe[c] = std::max (pe[c], (float) std::fabs (x[c]));
				ps[c] = std::max (ps[c], (float) std::fabs (z));
				out[c][i] = (float) z;
			}
		}
		for (int c = 0; c < 2; c++) { ent[c].mete (pe[c], n, _sr); sal[c].mete (ps[c], n, _sr); }
		rojo_lim.mete (rojo, n, _sr);
		aguja.store ((float) a_db (pg), std::memory_order_relaxed);
		_pg = std::min (_pg, pg); _px = std::max (_px, px); _n += n;
		if (_n >= _sr * .02) { // un punto de la gráfica cada 20 ms
			const int w = _ruta.load (std::memory_order_relaxed);
			historia[2 * w] = (float) a_db (_px); historia[2 * w + 1] = (float) a_db (_pg);
			_ruta.store ((w + 1) % 160, std::memory_order_relaxed);
			_pg = 1; _px = 0; _n = 0;
		}
	}
	void pintar (Lienzo& l) override
	{
		const int m = (int) val (MODELO);
		const bool graf = val (VISTA) > .5, lado = val (PESTANA) < .5;
		Vista v { *this, l, cara (m) };
		// Lo que solo cambia al mover un mando se guarda; así cada cuadro cuesta poco.
		std::vector<double> clave = { (double) l.w, (double) l.h };
		for (size_t i = 0; i < params ().size (); i++) clave.push_back (val (i));
		if (clave == _clave) { l.px = _fondo; zonas = _zonas; }
		else {
			if (_base.empty () || _clave.empty () || _clave[0] != clave[0] || _clave[1] != clave[1] || _clave[2] != clave[2]) { v.fondo (1028, 669); v.separar (); _base = l.px; }
			else l.px = _base;
			quieto (v, m, graf, lado);
			_clave = clave; _fondo = l.px; _zonas = zonas;
		}
		const float gr = -aguja.load (std::memory_order_relaxed);
		_ag += (gr - _ag) * (gr > _ag ? .6f : .35f);
		if (graf) grafica (v);
		else v.aguja (_ag);
		v.nivel (67, ent[0].db (), ent[1].db ());
		v.caja (67, 109, 58, pico (ent));
		if (!lado) {
			v.nivel (950, sal[0].db (), sal[1].db ());
			v.caja (950, 109, 58, pico (sal));
			v.led (876, 107, rojo_lim.v.load () > .5f && val (LIM) > .5);
		}
	}

private:
	static std::string pico (const Medidor* m)
	{
		const float d = std::max (m[0].pico_db (), m[1].pico_db ());
		char b[24];
		if (d < -99) return "-\u221e dB";
		snprintf (b, sizeof b, "%.1f", d);
		return b;
	}
	void quieto (Vista& v, int m, bool graf, bool lado)
	{
		Lienzo& l = v.l;
		const Cara& c = v.c;
		v.fila (MODELO, 152, 21, 84.1f, 50, { "Platinum\nDigital", "Studio\nVCA", "Studio\nFET", "Classic\nVCA", "Vintage\nVCA", "Vintage\nFET", "Vintage\nOpto" }, 13);
		v.fila (PESTANA, 807, 28, 84.1f, 34, { "Side Chain", "Output" }, 13.5f, c.boton == ROJO);
		v.escala_lado (67);
		v.marco_pantalla ();
		v.conmutador (VISTA);
		if (graf) v.rejilla ();
		else v.escala_aguja ();

		const auto once = Vista::reparto (11), nueve = Vista::reparto (9);
		const std::vector<Vista::Marca> G = { { "-30", -145 }, { "0", 0 }, { "30", 145 } };
		v.perilla (ENTRADA, "INPUT GAIN", 67, 594, 30, G, nueve, "dB");
		v.perilla (UMBRAL, "THRESHOLD", 246, 436, 42, { { "-50", -145 }, { "-40", -87 }, { "-30", -29 }, { "-20", 29 }, { "-10", 87 }, { "0", 145 } }, once, "dB");
		{
			static const std::pair<const char*, double> T[9] = { { "1", 1 }, { "1.4", 1.4 }, { "2", 2 }, { "3", 3 }, { "5", 5 }, { "8", 8 }, { "12", 12 }, { "20", 20 }, { "30", 30 } };
			std::vector<Vista::Marca> k; std::vector<float> r;
			for (auto& t : T) { r.push_back ((float) (params ()[RATIO].a_normal (t.second) - .5) * 290); k.push_back ({ t.first, r.back () }); }
			v.perilla (RATIO, "RATIO", 406, 436, 42, k, r, ":1");
		}
		{
			static const char* T[12] = { "-20", "-15", "-10", "-5", "0", "5", "10", "15", "20", "30", "40", "50" };
			const auto r = Vista::reparto (12);
			std::vector<Vista::Marca> k;
			for (int i = 0; i < 12; i++) k.push_back ({ T[i], r[i] });
			v.perilla (SUBIR, "MAKE UP", 564, 436, 42, k, r, "dB");
		}
		const bool tiempos = m != CLASSIC_VCA;
		if (m == PLATINUM || m >= VINTAGE_VCA)
			v.perilla (RODILLA, "KNEE", 244, 594, 30, { { "0", -145 }, { "0.2", -87 }, { "0.4", -29 }, { "0.6", 29 }, { "0.8", 87 }, { "1.0", 145 } }, once, "", m == VINTAGE_VCA ? .55f : 1);
		{
			std::vector<Vista::Marca> k = { { "0", -145 }, { "5", -116 }, { "10", -87 }, { "15", -58 }, { "20", -29 }, { "50", 0 }, { "80", 36.25f }, { "120", 72.5f }, { "160", 108.75f }, { "200", 145 } };
			std::vector<float> r;
			for (auto& q : k) r.push_back (q.g);
			v.perilla (ATAQUE, tiempos ? "ATTACK" : "", 405, 594, 30, k, r, "ms", m == VINTAGE_VCA ? .55f : tiempos ? 1 : .22f);
			k = { { "5", -145 }, { "10", -116 }, { "20", -87 }, { "50", -58 }, { "100", -27 }, { "200", 27 }, { "500", 58 }, { "1k", 87 }, { "2k", 116 }, { "5k", 145 } };
			v.perilla (SOLTAR, tiempos ? "RELEASE" : "", 565, 594, 30, k, once, "ms", m == VINTAGE_VCA ? .55f : tiempos ? 1 : .22f);
		}
		l.texto (v.may ("AUTO GAIN"), 686, 360, 14.6f, v.txt (), Centro, c.boton == BLANCO ? .6f : .15f);
		const char* off = c.minusculas ? "Off" : "OFF";
		v.boton (AUTOGAN, 0, off, 686, 394, true);
		v.boton (AUTOGAN, 1, "0 dB", 686, 444, true);
		v.boton (AUTOGAN, 2, "-12 dB", 686, 494, true);
		if (tiempos) v.boton (AUTO, -1, "AUTO", 686, 598, true);

		if (!lado) {
			v.escala_lado (950);
			l.texto (v.may ("LIMITER"), 834, 113, 14.6f, v.txt (), Centro, c.boton == BLANCO ? .6f : .15f);
			v.boton (LIM, -1, c.boton == ROJO || c.boton == AMBAR || c.boton == BLANCO ? "" : "ON", 834, 149, true);
			v.perilla (LIM_U, "THRESHOLD", 835, 249, 30, { { "-10", -145 }, { "-8", -87 }, { "-6", -29 }, { "-4", 29 }, { "-2", 87 }, { "0", 145 } }, once, "dB", 1, 60);
			static const float D[4] = { -62, -20, 20, 62 };
			v.perilla (DIST, "DISTORTION", 835, 442, 30, { { "Off", -62 }, { "Soft", -20 }, { "Hard", 22 }, { "Clip", 62 } }, { -62, -20, 20, 62 }, "", 1, 66, D[(int) val (DIST)]);
			v.perilla (MEZCLA, "MIX", 835, 594, 30, { { "Input", -139 }, { "1:1", 0 }, { "Output", 139 } }, nueve);
			v.perilla (SALIDA, "OUTPUT GAIN", 950, 594, 30, G, nueve, "dB");
			return;
		}
		auto rotulo = [&] (const char* t, float x, float y) { l.texto (v.may (t), x, y, 14.6f, v.txt (), Centro, c.boton == BLANCO ? .6f : .15f); };
		rotulo ("DETECTION", 891, 112);
		v.boton (CANALES, 0, "MAX", 860, 149);
		v.boton (CANALES, 1, "SUM", 922, 149);
		v.boton (DETECTOR, 0, "PEAK", 860, 201);
		v.boton (DETECTOR, 1, "RMS", 922, 201);
		rotulo ("FILTER", 892, 271);
		v.boton (FILTRO, 0, off, 832, 307);
		v.boton (FILTRO, 1, "LISTEN", 892, 307);
		v.boton (FILTRO, 2, "ON", 952, 307);
		{
			std::vector<Vista::Marca> k; std::vector<float> r;
			auto g = [&] (double f) { return (float) (params ()[F_FREC].a_normal (f) - .5) * 290; };
			for (double f = 32; f < 17000; f *= 2) r.push_back (g (f));
			for (auto& t : { std::pair<const char*, double> { "32", 32 }, { "130", 130 }, { "520", 520 }, { "2k", 2000 }, { "8k", 8000 } }) k.push_back ({ t.first, g (t.second) });
			v.perilla (F_FREC, "FREQUENCY", 835, 442, 30, k, r, "Hz", 1, 69);
		}
		static const float M[5] = { -62, -31, 0, 31, 62 };
		v.perilla (F_MODO, "MODE", 950, 442, 30, { { "LP", -62 }, { "BP", -34 }, { "HP", 0 }, { "ParEQ", 38 }, { "HS", 62 } }, { -62, -31, 0, 31, 62 }, "", 1, 66, M[(int) val (F_MODO)]);
		v.perilla (F_Q, "Q", 835, 594, 30, { { "0.5", -145 }, { "5", 145 } }, nueve);
		v.perilla (F_GAN, "GAIN", 950, 594, 30, { { "-24", -145 }, { "-12", -72.5f }, { "0", 0 }, { "12", 72.5f }, { "24", 145 } }, nueve, "dB", val (F_MODO) >= 3 ? 1 : .45f);
	}
	void grafica (Vista& v)
	{
		Lienzo& l = v.l;
		const Color r = Color::hex (v.c.raya);
		auto Y = [] (double d) { return (float) (165 - std::clamp (d, -40., 0.) * 3.125); };
		Compresor c;
		c.modelo = (int) val (MODELO); c.umbral = val (UMBRAL); c.ratio = val (RATIO); c.rodilla = val (RODILLA); c.rms = val (DETECTOR) > .5;
		const int ag = (int) val (AUTOGAN);
		const double G = val (SUBIR) + (ag ? c.automatica (ag == 1 ? 0 : -12) : 0);
		std::vector<Punto> k;
		Trazado t;
		t.mover (210, 290);
		for (int i = 0; i <= 64; i++) {
			const double x = -40 + i * .625;
			k.push_back ({ 210 + 129 * i / 64.f, Y (x - c.fijo (x - c.umbral) + G) });
			t.linea (k.back ().x, k.back ().y);
		}
		t.linea (339, 290);
		l.rellenar (t, r.alfa (.32f));
		l.trazar (k, 1.3f, r);
		const int w = _ruta.load (std::memory_order_relaxed);
		k.clear ();
		Trazado h;
		h.mover (351, 290);
		for (int i = 0; i < 160; i++) {
			const int j = (w + i) % 160;
			const float x = 351 + 311 * i / 159.f;
			h.linea (x, Y (historia[2 * j].load (std::memory_order_relaxed)));
			const float g = historia[2 * j + 1].load (std::memory_order_relaxed);
			if (g > -150) k.push_back ({ x, Y (g) });
		}
		h.linea (662, 290);
		l.rellenar (h, r.alfa (.3f));
		if (k.size () > 1) l.trazar (k, 1.6f, r);
		const float y = Y (-_ag);
		if (y > 165.3f) l.rect (667, 165, 14, y - 165, r.alfa (.75f));
	}

	std::vector<double> _clave;
	std::vector<uint32_t> _base, _fondo;
	std::vector<Zona> _zonas;
	float _ag = 0;
	double _sr = 48000, _lim = 1, _limp = 0, _pg = 1, _px = 0;
	int _n = 0;
	Compresor _c;
	Biquad _f;
	Medidor ent[2], sal[2], rojo_lim;
	std::atomic<float> aguja { 0 }, historia[320];
	std::atomic<int> _ruta { 0 };
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Compressor> (); }
