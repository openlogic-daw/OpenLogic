// Modulation Delay: un retardo corto que se mueve con dos osciladores, del flanger al chorus.
#include "nucleo/ecos_vista.hpp"
#include "nucleo/modulacion.hpp"
using namespace ol;

namespace {

enum { MEZCLA, TIEMPO, HONDURA, RITMO1I, RITMO1D, RITMO2I, RITMO2D, ENTRE, VUELTA, VOLUMEN, DEWARBLE, CONSTANTE, DMODE, FILTRO, GRAVES, AGUDOS, UNIDOS, FASE };

/** Corte de cuatro polos con algo de rizado, medido en el original. */
struct Corte {
	double z[2][2] = {}, b0[2] = { 1, 1 }, b1[2] = {}, a1[2] = {}, a2[2] = {};
	double hz = -1;
	bool alto = false;
	void pon (double f, bool pasa_altos, double sr)
	{
		if (f == hz && alto == pasa_altos) return;
		hz = f; alto = pasa_altos;
		const double F[2] = { .49171, .92471 }, Q[2] = { .88782, 3.566 }, t = std::tan (PI * std::min (f, .49 * sr) / sr);
		for (int k = 0; k < 2; k++) {
			const double w = alto ? t / F[k] : t * F[k], d = 1 + w / Q[k] + w * w;
			b0[k] = (alto ? 1 : w * w) / d; b1[k] = alto ? -2 * b0[k] : 2 * b0[k];
			a1[k] = 2 * (w * w - 1) / d; a2[k] = (1 - w / Q[k] + w * w) / d;
		}
	}
	void limpiar () { memset (z, 0, sizeof z); }
	double tic (double x)
	{
		for (int k = 0; k < 2; k++) {
			const double y = b0[k] * x + z[k][0];
			z[k][0] = b1[k] * x - a1[k] * y + z[k][1];
			z[k][1] = b0[k] * x - a2[k] * y;
			x = y;
		}
		return x;
	}
};

class ModulationDelay final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Modulation Delay", "Fx|Modulation", { 0x4f4c4d44, 0x4d6f6475, 0x6c446c79, 0x20200001 }, 772, 502, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		auto ritmo = [] (const char* n, double d) { return Param { n, "Hz", 0, 20, d, Escala::Lineal, 3, {}, 1, { 0, 2, 20 } }; };
		static const std::vector<Param> p = {
			{ "Output Mix", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Time", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Mod Intensity", "%", 0, 100, 10, Escala::Lineal, 1, {}, 1, { 0, 20, 60, 100 } },
			ritmo ("Rate 1 Left", .5), ritmo ("Rate 1 Right", .5), ritmo ("Rate 2 Left", 5.6), ritmo ("Rate 2 Right", 5.6),
			{ "LFO Mix", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Feedback", "%", -99, 99, 1, Escala::Lineal, 0 },
			{ "Volume Mod", "%", 0, 100, 0, Escala::Lineal, 0 },
			{ "De-Warble", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Constant Mod", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "D-Mode", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Filter", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } },
			{ "Low Cut", "Hz", 20, 500, 20, Escala::Log, 0 },
			{ "High Cut", "kHz", 1, 20, 20, Escala::Log, 1 },
			{ "Link L & R", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } },
			{ "Phase", "°", -180, 180, 0, Escala::Lineal, 0 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; for (auto& l : _l) l.preparar (.05 * sr); for (auto& l : _s) l.preparar (.05 * sr); limpiar (); }
	void limpiar () override
	{
		for (auto& l : _l) l.limpiar ();
		for (auto& l : _s) l.limpiar ();
		for (auto& c : _v) for (auto& v : c) v.limpiar ();
		for (auto& c : _c) for (auto& f : c) f.limpiar ();
		_listo = false;
	}
	double cola () const override { return std::fabs (val (VUELTA)) > 90 ? 3 : .5; }
	bool animado () const override { return false; }
	std::vector<std::pair<int, double>> seguir (int i) override
	{
		if (i == UNIDOS && val (i) > .5) return { { RITMO1D, val (RITMO1I) }, { RITMO2D, val (RITMO2I) } };
		if (val (UNIDOS) > .5 && i >= RITMO1I && i <= RITMO2D) return { { RITMO1I + ((i - RITMO1I) ^ 1), val (i) } };
		return {};
	}
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const bool unidos = val (UNIDOS) > .5, dm = val (DMODE) > .5, dw = val (DEWARBLE) > .5 && !dm, fija = val (CONSTANTE) > .5, fil = val (FILTRO) > .5;
		const double u = _sr / 48000, base = std::max (5., 2 + std::floor (1088.435 * val (TIEMPO) / 100)), tope = 2046 - base;
		const double hz[2][2] = { { val (RITMO1I), val (RITMO2I) }, { val (unidos ? RITMO1I : RITMO1D), val (unidos ? RITMO2I : RITMO2D) } };
		const double x = val (ENTRE) / 100, giro = unidos ? val (FASE) / 360 : 0, h = val (HONDURA) / 100;
		double meta[10] = { base, val (VUELTA) / 100, dm ? .5 : val (MEZCLA) / 100, dm ? .5 : 0., val (VOLUMEN) / 100 };
		for (int c = 0; c < 2; c++) {
			for (int k = 0; k < 2; k++) {
				_v[c][k].libre (hz[c][k], _sr);
				const double r = std::max (.05, hz[c][0]), a = 1088.435 * h * (k ? x : 1 - x) / (fija ? r : 1);
				meta[5 + 2 * c + k] = hz[c][k] > 0 ? a : 0;
			}
			const double s = meta[5 + 2 * c] + meta[6 + 2 * c];
			if (s > tope) { meta[5 + 2 * c] *= tope / s; meta[6 + 2 * c] *= tope / s; }
			_c[c][0].pon (val (GRAVES), true, _sr); _c[c][1].pon (val (AGUDOS) * 1000, false, _sr);
		}
		const bool lp = fil && val (AGUDOS) < 19.95, hp = fil && val (GRAVES) > 20.4;
		if (!_listo) for (int k = 0; k < 9; k++) _m[k] = meta[k];
		const double paso = 1 - std::exp (-1 / (.01 * _sr)), kt = .001 / u;
		for (int i = 0; i < n; i++) {
			for (int k = 0; k < 9; k++) _m[k] += paso * (meta[k] - _m[k]);
			double w[2];
			for (int c = 0; c < 2; c++) {
				const double g = c ? giro : 0;
				const double t1 = triangulo_01 (_v[c][0].tic () + g), t2 = triangulo_01 (_v[c][1].tic () + g), A = _m[5 + 2 * c] + _m[6 + 2 * c];
				const double y = _m[5 + 2 * c] * t1 + _m[6 + 2 * c] * t2;
				if (!_listo) _y[c] = y;
				double r = _l[c].cubica ((_m[0] + _y[c]) * u - 2);
				const double z = in[c][i] + _m[1] * r;
				_s[c].mete (r);
				_y[c] += kt * (y - _y[c]);
				if (dw) r = _s[c].cubica (std::max (1., (A - _y[c]) * u)); // segunda línea que se mueve al revés: el tono apenas cambia
				_l[c].mete_suave (std::fabs (z) < 1e-20 ? 0 : z);
				if (hp) r = _c[c][0].tic (r);
				if (lp) r = _c[c][1].tic (r);
				w[c] = r * (1 - _m[4] * ((1 - x) * t1 + x * t2));
			}
			_listo = true;
			for (int c = 0; c < 2; c++) out[c][i] = (float) ((1 - _m[2]) * in[c][i] + _m[2] * (w[c] - _m[3] * w[1 - c]));
		}
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 0, 0, 772, 502);
		raya (l, 430.5f, 10, 1, 240); raya (l, 14, 250, 654, 1); raya (l, 669, 10, 1, 478);
		titular (l, "DELAY", 203.5f, 27); titular (l, "LFO", 333, 277);
		const bool dm = val (DMODE) > .5, fil = val (FILTRO) > .5, u = val (UNIDOS) > .5;
		auto mando = [&] (int i, float x, float y, const char* t, float r = 25, const char* a = "", const char* b = "", double desde = 0, float k = 1) {
			std::string v = params ()[i].texto (val (i), false);
			if (i == VUELTA && val (i) > 0) v = "+" + v;
			perilla (*this, l, i, { x, y, r, t, a, b, 14.5f, k, desde, nullptr, v.c_str (), .76f, 3.2f });
		};
		mando (HONDURA, 89, 113, "Mod Intensity");
		mando (TIEMPO, 217, 120, "Time", 31.5f);
		l.texto ("Flanger", 194.5f, 162.6f, 7.8f, GRIS, Centro); l.texto ("Chorus", 237.5f, 162.6f, 7.8f, GRIS, Centro);
		mando (VUELTA, 347, 113, "Feedback", 25, "", "", .5);
		auto boton = [&] (int i, float x, const char* t, float k) {
			l.texto (t, x, 194.5f, 11, GRIS.alfa (k), Centro);
			si_no (*this, l, i, x, 211.5f);
			if (k < 1) { l.rect (x - 16, 199, 32, 25, Color::hex (0x2a394f, .6f)); zonas.pop_back (); }
		};
		boton (DEWARBLE, 87.5f, "De-Warble", dm ? .5f : 1); boton (CONSTANTE, 217, "Constant Mod", 1); boton (DMODE, 345, "D-Mode", 1);

		// Filtro
		encendido (l, 514.5f, 20.5f, 6, fil ? VERDE : Color::hex (0xb9c4cf), 1.2f);
		zonas.push_back ({ Zona::Boton, FILTRO, 504, 9, 86, 23 });
		l.texto ("FILTER", 560, 27, 20.4f, fil ? CELESTE : Color::hex (0x8a99a8, .8f), Centro);
		const float kf = fil ? 1 : .55f;
		barra (*this, l, GRAVES, "Low Cut", 503, 89, 215, kf); barra (*this, l, AGUDOS, "High Cut", 595, 89, 215, kf);
		barra (*this, l, VOLUMEN, "Volume Mod", 721, 89, 215); barra (*this, l, MEZCLA, "Output Mix", 721, 338, 464, dm ? .55f : 1);

		// Osciladores
		auto par = [&] (int a, int b, float x, const char* t) {
			mando (a, x, 361.5f, "Left", 25, "0", "20"); mando (b, x + 113, 361.5f, "Right", 25, "0", "20");
			l.texto (t, x + 56, 307.5f, 11, GRIS, Centro);
		};
		par (RITMO1I, RITMO1D, 88.5f, "-  Rate 1  -"); par (RITMO2I, RITMO2D, 345, "-  Rate 2  -");
		reparto (*this, l, ENTRE, "Mix", 142, 401, 450, 140.5f, 272, 400.5f, 433);
		l.texto ("Link L & R", 588, 307.5f, 11, GRIS, Centro);
		eslabon (l, u);
		perilla_fase (*this, l, FASE, 588, 423.5f, 25, (val (FASE) > .5 ? "+" : "") + params ()[FASE].texto (val (FASE), false));
		if (!u) { l.rect (555, 358, 66, 94, Color::hex (0x243146, .55f)); zonas.pop_back (); }
	}

private:
	void eslabon (Lienzo& l, bool si)
	{
		const Color c = boton_dibujo (l, si, 588, 324.5f);
		for (int k : { -1, 1 }) {
			const float x = 588 + k * 3.f, y = 324.5f - k * 1.6f, g = -.5f, a = 3.9f, b = 2.5f;
			std::vector<Punto> p;
			for (int i = 0; i < 20; i++) { const float q = 2 * PI_F * i / 20, X = a * std::cos (q), Y = b * std::sin (q); p.push_back ({ x + X * std::cos (g) - Y * std::sin (g), y + X * std::sin (g) + Y * std::cos (g) }); }
			l.trazar (p, 1.2f, c, true);
		}
		zonas.push_back ({ Zona::Boton, UNIDOS, 574, 313, 28, 22 });
	}
	double _sr = 48000, _m[9] = {}, _y[2] = {};
	LineaSuave _l[2], _s[2];
	Vaiven _v[2][2];
	Corte _c[2][2];
	bool _listo = false;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<ModulationDelay> (); }
