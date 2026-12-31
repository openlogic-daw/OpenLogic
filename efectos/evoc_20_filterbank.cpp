// EVOC 20 Filterbank: dos juegos de hasta 20 bandas sobre los mismos filtros, con fundido entre los dos,
// desplazamiento de formantes, reparto en estéreo, saturación y dos osciladores lentos.
#include "nucleo/evoc_vista.hpp"
using namespace ol;
using namespace ol::evoc;

namespace {

enum { BANDAS, BAJA, ALTA, SHIFT, RESO, REFUERZO_A, REFUERZO_B, FUNDIDO, PENDIENTE, FORMA_BAJA, FORMA_ALTA, SATURA, NIVEL, MODO, ANCHO,
	RITMO_S, ONDA_S, MOV_S, RITMO_F, ONDA_F, MOV_F, A1, B1 = A1 + 20, TODOS = B1 + 20 };
constexpr int MAX = 20;
const Ritmo RS { 182, .038196 }, RF { 200, .03471234 };

class Banco final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "EVOC 20 Filterbank", "Fx|Filter", { 0x4f4c464c, 0x45564f43, 0x46420000, 0x00000001 }, 473, 278, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> si = { "Off", "On" }, ondas = { "Triangle", "Falling Saw", "Rising Saw", "Square Up", "Square", "Random", "Smooth Random" };
		static const std::vector<std::string> nombres = [] { std::vector<std::string> v; for (int j = 0; j < 40; j++) v.push_back (std::string ("Level ") + (j < 20 ? "A " : "B ") + std::to_string (j % 20 + 1)); return v; }();
		static const std::vector<Param> p = [] {
			std::vector<Param> v = {
				{ "Bands", "", 5, 20, 20, Escala::Pasos, 0 },
				{ "Low Frequency", "Hz", 75, 750, 80, Escala::Log, 0 },
				{ "High Frequency", "Hz", 800, 8000, 8000, Escala::Log, 0 },
				{ "Formant Shift", "", -2, 2, 0, Escala::Lineal, 2 },
				{ "Resonance", "", .5, 16, 2, Escala::Log, 1 },
				{ "Boost A", "dB", -20, 20, 0, Escala::Lineal, 1 },
				{ "Boost B", "dB", -20, 20, 0, Escala::Lineal, 1 },
				{ "Fade AB", "%", 0, 100, 48, Escala::Lineal, 0 },
				{ "Slope", "", 1, 2, 1, Escala::Pasos, 0, { "1", "2" } },
				{ "Lowest", "", 0, 1, 0, Escala::Pasos, 0, { "Bandpass", "Lowpass" } },
				{ "Highest", "", 0, 1, 0, Escala::Pasos, 0, { "Bandpass", "Highpass" } },
				{ "Overdrive", "", 0, 1, 0, Escala::Pasos, 0, si },
				{ "Level", "dB", -60, 60, 7, Escala::Lineal, 1 },
				{ "Stereo Mode", "", 0, 1, 1, Escala::Pasos, 0, { "m/s", "s/s" } },
				{ "Stereo Width", "", 0, 5, 5, Escala::Lineal, 2 },
				{ "LFO Shift Rate", "", 0, (double) RS.pasos () - 1, 10, Escala::Pasos, 0, RS.nombres () },
				{ "LFO Shift Wave", "", 0, 6, 0, Escala::Pasos, 0, ondas },
				{ "LFO Shift Intensity", "", 0, 1, 0, Escala::Lineal, 2, {}, 2 },
				{ "LFO Fade Rate", "", 0, (double) RF.pasos () - 1, 15, Escala::Pasos, 0, RF.nombres () },
				{ "LFO Fade Wave", "", 0, 6, 0, Escala::Pasos, 0, ondas },
				{ "LFO Fade Intensity", "", 0, 1, 0, Escala::Lineal, 2 },
			};
			static const double d[40] = { 28.4, 62.7, 75.1, 65.3, 27.6, 52.6, 68.1, 66.7, 42.2, 55, 73.7, 88.7, 62.7, 64, 78, 95.1, 73.7, 69.4, 78, 100,
				100, 62.7, 46.7, 53.8, 91.8, 69.4, 52.6, 52.6, 84, 70.8, 51.4, 39.1, 76.6, 81, 70.8, 55, 66.7, 78, 79.5, 61.4 };
			for (int j = 0; j < 40; j++) v.push_back ({ nombres[j].c_str (), "%", 0, 100, d[j], Escala::Lineal, 1, {}, 2 });
			return v;
		}();
		return p;
	}
	void preparar (double sr) override { _sr = sr; _p.preparar (sr); limpiar (); }
	void limpiar () override
	{
		memset (_m, 0, sizeof _m);
		_p.limpiar (); _ls.limpiar (); _lf.limpiar ();
		_listo = false; _cuenta = 0; _vs = _vf = 0;
	}
	double cola () const override { return 1; }

	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const int N = (int) val (BANDAS), os = (int) val (ONDA_S), of = (int) val (ONDA_F);
		const bool satura = val (SATURA) > .5, mono = val (MODO) < .5;
		_ls.pon (RS, (int) val (RITMO_S), _sr, *this, _cuenta);
		_lf.pon (RF, (int) val (RITMO_F), _sr, *this, _cuenta);
		// metas de lo que se suaviza
		double pa[MAX], pb[MAX], cr[MAX];
		const double ga = db (val (REFUERZO_A)), gb = db (val (REFUERZO_B)), an = val (ANCHO) / 5;
		for (int k = 0; k < N; k++) {
			const double t = 2.5 * k / (N - 1);
			pa[k] = ga * val (A1 + k) / 100;
			pb[k] = gb * val (B1 + k) / 100;
			cr[k] = mono ? .5 + .5 * an * triangulo (t - .25) : an * (.5 - .5 * triangulo (t));
		}
		const double fu = val (FUNDIDO) / 100, mf = val (MOV_F), nv = db (val (NIVEL)), ks = _listo ? 1 - std::exp (-1 / (.008 * _sr)) : 1;
		if (N != _n) { memset (_m, 0, sizeof _m); _n = N; std::copy (pa, pa + N, _pa); std::copy (pb, pb + N, _pb); std::copy (cr, cr + N, _cr); }
		for (int i = 0; i < n; i++) {
			const double k = _listo ? ks : 1;
			if (!_cuenta) { _vs = _ls.tic (os); _vf = _lf.tic (of); filtros (); _cuenta = Lento::TRAMO; }
			_cuenta--;
			_fu += (fu - _fu) * k; _mf += (mf - _mf) * k; _nv += (nv - _nv) * k;
			const double b = _fu + _mf * _vf, a = 1 - b; // sin recortar: pasa de 1 y baja de 0
			double y[2] = {};
			const double L = _p.tic (in[0][i], 0), R = _p.tic (in[1][i], 1), M = (L + R) / 2;
			for (int j = 0; j < N; j++) {
				_pa[j] += (pa[j] - _pa[j]) * k; _pb[j] += (pb[j] - _pb[j]) * k; _cr[j] += (cr[j] - _cr[j]) * k;
				const double g = a * _pa[j] + b * _pb[j], c = _cr[j];
				if (mono) {
					const double v = sucia (_b[j].tic (M, _m[j][0]) * g, satura);
					y[0] += v * (1 - c); y[1] += v * c;
				} else {
					const double u = sucia (_b[j].tic (L, _m[j][0]) * g, satura), v = sucia (_b[j].tic (R, _m[j][1]) * g, satura);
					y[0] += u * (1 - c) + v * c; y[1] += v * (1 - c) + u * c;
				}
			}
			_listo = true;
			for (int c = 0; c < 2; c++) out[c][i] = (float) (_nv * y[c]);
		}
		for (auto& b : _m) for (auto& c : b) for (double& v : c) if (std::fabs (v) < 1e-20 || !std::isfinite (v)) v = 0;
	}
	bool animado () const override { return false; }

	void pintar (Lienzo& l) override
	{
		chapa (l, 473, 278);
		cuerpo (l);
		_franja.pintar (*this, l);
		pantalla (l);

		mando (*this, l, SHIFT, { 75.3f, 82.5f });
		static const char* n5[] = { "-2", "-1", "0", "+1", "+2" };
		static const float nx[] = { 52.6f, 50.4f, 76, 101, 98.4f }, ny[] = { 105.6f, 71.2f, 56.6f, 71.2f, 105.6f };
		for (int i = 0; i < 5; i++) {
			const float a = -PI_F * 1.25f + PI_F * .375f * i;
			l.circulo (75.3f + 23.6f * std::cos (a), 82.5f + 23.6f * std::sin (a), 1.4f, h (0x93a5b2, .8f));
			marca (l, n5[i], nx[i], ny[i], 7.8f);
		}
		rotulo (l, "Formant Shift", 75.8f, 114.6f);
		ventanita (*this, l, BANDAS, 37.8f, 117.3f, 20.4f, 11, LIMA, std::to_string ((int) val (BANDAS)), Zona::Vertical, 9.6f);
		forma (*this, l, FORMA_BAJA, 77.8f, 117.3f, true);
		rotulo (l, "Bands", 48.2f, 137.4f);
		rotulo (l, "lowest", 88, 137.4f);
		topes (l, 75.3f, 162);
		mando (*this, l, RESO, { 75.3f, 162, 20, LIMA, 0 });
		marca (l, "low", 56, 185.6f, 8.2f); marca (l, "high", 97, 185.6f, 8.2f);
		rotulo (l, "Resonance", 76, 193.4f);

		for (int j = 0; j < 2; j++) {
			const float y = j ? 164.8f : 83.6f;
			topes (l, 345.2f, y);
			mando (*this, l, j ? REFUERZO_B : REFUERZO_A, { 345.2f, y });
			l.circulo (344.6f, y - 23.2f, 1.4f, h (0x93a5b2, .8f));
			marca (l, "0dB", 356, y - 21, 7.8f); marca (l, "-20", 325, y + 25.4f, 7.8f); marca (l, "+20", 366.6f, y + 25.4f, 7.8f);
			rotulo (l, j ? "Boost B" : "Boost A", 345.3f, y + 31.4f);
		}
		forma (*this, l, FORMA_ALTA, 334.8f, 117.3f, false);
		ventanita (*this, l, PENDIENTE, 369, 117.3f, 20.4f, 11, LIMA, val (PENDIENTE) > 1.5 ? "2" : "1", Zona::Boton, 9.6f);
		rotulo (l, "highest", 346, 137.4f);
		rotulo (l, "slope", 380, 137.4f);
		fundido (l);

		const bool sat = val (SATURA) > .5;
		l.circulo (430, 22.8f, 6.4f, h (0x2c353d, .8f));
		if (sat) {
			l.circulo (429.8f, 22.6f, 11, Pintura::radial (429.8f, 22.6f, 11, { { 0, LIMA.alfa (.5f) }, { 1, LIMA.alfa (0) } }));
			l.circulo (429.8f, 22.6f, 5, Pintura::radial (428.4f, 21, 8, { { 0, h (0xd8ffc8) }, { .4f, h (0x6df04f) }, { 1, h (0x1f8a18) } }));
		} else bola (l, 429.8f, 22.6f, 5);
		zonas.push_back ({ Zona::Boton, SATURA, 418, 14, 24, 26 });
		rotulo (l, "Overdrive", 430, 38);
		ranura_v (*this, l, NIVEL, 430, 51, 94, CIAN);
		marca (l, "full", 443.6f, 57.6f, 8.2f); marca (l, "0", 440, 143, 8.2f);
		rotulo (l, "Level", 430, 155);
		ventanita (*this, l, MODO, 404.8f, 167.8f, 50, 12, CIAN, val (MODO) > .5 ? "s/s" : "m/s", Zona::Boton, 10);
		rotulo (l, "Stereo Mode", 430, 189.2f);
		topes (l, 430.2f, 214.6f);
		mando (*this, l, ANCHO, { 430.2f, 214.6f, 20, ORO, 0 });
		marca (l, "0", 410.4f, 239.4f, 8.2f); marca (l, "full", 452.4f, 239.4f, 8.2f);
		rotulo (l, "Stereo Width", 430, 247.4f);

		oscilador (l, "Shift", RS, RITMO_S, ONDA_S, MOV_S, 170.6f, 110.6f, 138.4f, 77, 201.8f);
		oscilador (l, "Fade", RF, RITMO_F, ONDA_F, MOV_F, 256.4f, 315.6f, 287, 288.4f, 224);
		for (int i = 0; i < 7; i++) onda (l, i, 213.2f, 217.4f + 8.92f * i, h (0xb9c0c6));
	}
	void raton (int z, int fase, float x, float y, bool, bool) override
	{
		if (z == 0) { _franja.raton (*this, fase, x); return; }
		const int N = (int) val (BANDAS), k = std::clamp ((int) ((x - X0 + .1f * W / N) / (W / N)), 0, N - 1);
		const float y1 = z == 1 ? 127.8f : 202.8f, v = std::clamp ((y1 - y) / 67.8f, 0.f, 1.f);
		if (fase < 2) mandar.push_back ({ (z == 1 ? A1 : B1) + k, 100. * v * v });
	}

private:
	static constexpr float X0 = 108.6f, W = 198;
	double _sr = 48000, _m[MAX][2][4] = {}, _pa[MAX] = {}, _pb[MAX] = {}, _cr[MAX] = {}, _fu = 0, _mf = 0, _nv = 1, _vs = 0, _vf = 0;
	Banda _b[MAX];
	Remate _p;
	Lento _ls, _lf;
	int _n = 0, _cuenta = 0;
	bool _listo = false;
	Franja _franja { 109.6f, 31, 213, BAJA, ALTA, 0 };

	/** Cada banda por su cuenta: tope en ±1, y el lado de arriba dobla más tarde que el de abajo. */
	static double sucia (double x, bool si)
	{
		if (!si) return x;
		x = std::clamp (x, -1., 1.);
		return x < 0 ? x - x * x * x / 3 : x - std::pow (x, 7) / 7;
	}
	void filtros ()
	{
		const int N = _n;
		const double lo = val (BAJA), l = std::log (val (ALTA) / lo) / (N - 1), F = ancho_banda (l), r = val (RESO);
		const double mueve = std::pow (10., .75 * (val (SHIFT) + val (MOV_S) * _vs) + .0001085);
		for (int k = 0; k < N; k++) {
			const int tipo = !k && val (FORMA_BAJA) > .5 ? Estado::BAJO : k == N - 1 && val (FORMA_ALTA) > .5 ? Estado::ALTO : Estado::BANDA;
			_b[k].pon (lo * std::exp (l * k) * mueve, F, r, tipo, val (PENDIENTE) > 1.5, _sr);
		}
	}

	// ---- dibujo ----
	static void cuerpo (Lienzo& l)
	{
		// hueco redondo de los mandos, a cada lado
		for (int s : { -1, 1 }) {
			const float x = s < 0 ? 109.3f : 325.8f, r = s < 0 ? 85.3f : 82;
			l.circulo (x, 124.6f, r, Pintura::funcion ([=] (float X, float Y) {
				const float q = std::hypot (X - x, Y - 124.6f) / r;
				const Color c = s < 0 ? mezcla (h (0x64747f), h (0x54646e), std::clamp ((Y - 60) / 130, 0.f, 1.f)) : mezcla (h (0x55636d), h (0x45515a), std::clamp ((Y - 60) / 130, 0.f, 1.f));
				return con_grano (mezcla (c, h (0x39454e), std::clamp ((q - .9f) * 3, 0.f, .35f)), X, Y);
			}));
		}
		std::vector<Punto> v;
		// media luna izquierda
		curva (v, 18.6f, 18, 8, PI_F, PI_F * 1.5f, 8);
		curva (v, 26, 95.8f, 85.8f, -PI_F / 2, -PI_F * .2206f, 16);
		curva (v, 109.3f, 124.6f, 85.3f, -PI_F * .56f, -PI_F * 1.44f, 48);
		curva (v, 26, 183.7f, 70.3f, PI_F * .112f, PI_F * .5f, 16);
		curva (v, 18.6f, 246, 8, PI_F * .5f, PI_F, 8);
		pieza (l, v, h (0x59676f), h (0x8296a4), 20, 230);
		l.trazar (v, 1, h (0x2f3a42, .55f), true);
		{ std::vector<Punto> c; curva (c, 109.3f, 124.6f, 86.6f, -PI_F * .6f, -PI_F * 1.36f, 48); l.trazar (c, 2.8f, h (0xa3bbcd, .75f)); }
		{ std::vector<Punto> c; curva (c, 19.6f, 19, 8, PI_F, PI_F * 1.5f, 8); curva (c, 26.4f, 96.8f, 85.8f, -PI_F / 2, -PI_F * .24f, 16); l.trazar (c, .8f, h (0xa6b7c3, .55f)); }
		// media luna derecha
		v.clear ();
		curva (v, 455, 18, 8, 0, -PI_F / 2, 8);
		curva (v, 398, 106, 96, -PI_F / 2, -PI_F * .765f, 16);
		curva (v, 325.8f, 124.6f, 83, -PI_F * .465f, PI_F * .465f, 48);
		curva (v, 412, 164, 91, PI_F * .84f, PI_F / 2, 16);
		curva (v, 455, 247, 8, PI_F / 2, 0, 8);
		{ Trazado t; t.partes.push_back (v);
			l.rellenar (t, Pintura::funcion ([] (float x, float y) {
				const float k = std::clamp ((y - 150) / 80, 0.f, 1.f) * std::clamp ((430 - x) / 70, 0.f, 1.f);
				return con_grano (mezcla (mezcla (h (0x55636d), h (0x48535c), std::clamp ((x - 370) / 80, 0.f, 1.f)), h (0x728798), k), x, y); })); }
		l.trazar (v, 1, h (0x2a343b, .55f), true);
		{ std::vector<Punto> c; curva (c, 455, 246, 8.6f, PI_F / 2, 0, 8); curva (c, 454.6f, 19, 9, 0, -PI_F / 2, 8); curva (c, 398, 106.8f, 96.6f, -PI_F / 2, -PI_F * .76f, 16); l.trazar (c, .9f, h (0x93a5b2, .55f)); }
		// arco del hueco del oscilador
		Trazado t;
		std::vector<Punto> a;
		auto techo = [] (float x) { const float u = std::min (1.f, std::fabs (x - 214) / 146); return 210.4f + 50 * (1 - std::cbrt (1 - u * u * u)); };
		for (float x = 68; x <= 360; x += 2) a.push_back ({ x, techo (x) });
		a.push_back ({ 360, 277 }); a.push_back ({ 68, 277 });
		t.partes.push_back (a);
		l.rellenar (t, Pintura::funcion ([=] (float x, float y) {
			const float d = y - techo (x), k = std::clamp (d / 16, 0.f, 1.f);
			return con_grano (mezcla (h (0x080b0e), mezcla (h (0x5a6974), h (0x4c5861), x / 400), std::sqrt (k)), x, y).alfa (std::clamp (d / 1.5f, 0.f, 1.f) * std::clamp ((277 - y) / 30, 0.f, 1.f)); }));
	}
	void pantalla (Lienzo& l)
	{
		l.redondo (107.6f, 44.6f, 211.4f, 161.4f, 9, h (0x303a42, .8f));
		l.redondo (108.8f, 45.6f, 209, 159, 8, h (0x020303));
		l.recortar (108.8f, 59.6f, 209, 145);
		l.rect (109.4f, 60, 207.8f, 74.8f, Pintura::lineal (0, 60, 0, 128, { { 0, h (0x2f5c59) }, { .3f, h (0x1a4543) }, { .6f, h (0x0c2421) }, { 1, h (0x010303) } }));
		l.redondo (109.4f, 135, 207.8f, 69, 7, Pintura::lineal (0, 135, 0, 204, { { 0, h (0x2d5a1a) }, { .3f, h (0x1c430d) }, { .6f, h (0x0c2604) }, { 1, h (0x020602) } }));
		l.rect (109.4f, 135, 207.8f, 20, Pintura::lineal (0, 135, 0, 204, { { 0, h (0x2d5a1a) }, { .3f, h (0x1c430d) }, { .6f, h (0x0c2604) } }));
		l.sin_recorte ();
		const int N = (int) val (BANDAS);
		for (int z = 0; z < 2; z++) {
			const float y0 = z ? 135 : 60, y1 = y0 + 67.8f;
			const Color c = z ? h (0x74d452) : h (0x66cfc8), cab = z ? h (0x86f05c) : h (0x7cf0ee);
			for (int k = 0; k < N; k++) {
				const float x = X0 + (k + 1.3f) * W / N, v = std::sqrt ((float) val ((z ? B1 : A1) + k) / 100), y = y1 - 67.8f * v;
				for (float q = y1 - 1.3f; q > y0; q -= 1.98f) l.rect (x - 1.8f, q, 3.6f, 1.25f, q >= y ? c : Color (0, 0, 0, .3f));
				Trazado t;
				t.partes.push_back ({ { x - 6.6f, std::max (y0 - .4f, y - 2.8f) }, { x + 1.4f, y + .2f }, { x - 6.6f, y + 2.8f } });
				l.rellenar (t, cab);
			}
			zonas.push_back ({ Zona::Raton, 1 + z, 109, y0, 208, 68 });
		}
		char b[32];
		snprintf (b, sizeof b, "%.0fHz", val (BAJA)); l.texto (b, 126, 56.4f, 9.8f, CIAN, Izq, .15f);
		snprintf (b, sizeof b, "%.0fHz", val (ALTA)); l.texto (b, 304.6f, 56.4f, 9.8f, CIAN, Der, .15f);
	}
	void fundido (Lienzo& l)
	{
		const float cx = 325.8f, cy = 124.9f, r = 81.6f, A = .858f, f = (float) val (FUNDIDO) / 100;
		std::vector<Punto> s;
		curva (s, cx - 1.4f, cy - .6f, r, -A - .02f, A + .02f, 60); l.trazar (s, 4.4f, h (0x0c1013, .75f));
		for (int i = 0; i < 60; i++) {
			const float a = -A + 2 * A * i / 60, b = -A + 2 * A * (i + 1.15f) / 60, t = (i + .5f) / 60;
			const Color c = t < f ? mezcla (h (0x70e8ee), h (0x1d5a5e), t / std::max (f, .01f)) : mezcla (h (0x1f5a14), h (0x55ea35), (t - f) / std::max (1 - f, .01f));
			l.arco (cx, cy, r, a, b, 2.6f, c);
		}
		bola (l, cx + r * std::cos (-A + 2 * A * f), cy + r * std::sin (-A + 2 * A * f), 5.8f);
		rotulo (l, "Fade AB", 403.6f, 69.2f);
		zonas.push_back ({ Zona::Vertical, FUNDIDO, 380, 58, 38, 134, 0, -123 });
	}
	void oscilador (Lienzo& l, const char* nombre, const Ritmo& R, int ritmo, int on, int mov, float x, float xt, float xr, float xs, float xl)
	{
		topes (l, x, 239.6f);
		const double r = val (ritmo);
		mando (*this, l, ritmo, { x, 239.6f, 20, ORO, .5f, R.giro (r), 300 });
		ventanita (*this, l, ritmo, x - 21.4f, 266.2f, 43, 9.8f, ORO, params ()[ritmo].pasos[(int) r], Zona::Menu, 9.4f);
		marca (l, "sync", x - 17.4f, 263.4f, 7.8f); marca (l, "free", x + 17.8f, 263.4f, 7.8f);
		rotulo (l, "Rate", xr, 231.4f);
		rotulo (l, "LFO", xt, 233.4f, 11);
		rotulo (l, nombre, xt, 242.4f, 9.4f);
		ranura (*this, l, mov, xs, 249.4f, 61, ORO);
		marca (l, "0", xs + 1.4f, 262.4f, 8); marca (l, "full", xs + 59, 262.4f, 8);
		rotulo (l, "Intensity", xs + 31, 265.4f, 9.4f);
		for (int i = 0; i < 7; i++) {
			const float y = 217.4f + 8.92f * i;
			const bool si = (int) val (on) == i;
			if (si) l.circulo (xl, y, 5.4f, Pintura::radial (xl, y, 5.4f, { { 0, ORO.alfa (.5f) }, { 1, ORO.alfa (0) } }));
			l.circulo (xl, y, 3.4f, si ? h (0xcfe23a) : h (0x090c0f));
			l.circulo (xl, y, 1.9f, si ? h (0x4c5a14) : h (0x4b5862));
			zonas.push_back ({ Zona::Opcion, on, xl - 5.4f, y - 4.4f, 10.8f, 8.8f, (double) i });
		}
	}
};

} // namespace

std::unique_ptr<Efecto> ol::crear_efecto () { return std::unique_ptr<Efecto> (new Banco); }
