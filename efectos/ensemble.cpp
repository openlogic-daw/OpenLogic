// Ensemble: hasta ocho copias que se retrasan con dos osciladores y uno aleatorio, repartidas en el estéreo.
#include "nucleo/ecos_vista.hpp"
#include "nucleo/modulacion.hpp"
using namespace ol;

namespace {

enum { MEZCLA, VOLUMEN, VOCES, RITMO1, HONDURA1, RITMO2, HONDURA2, RITMO3, HONDURA3, FASE, ANCHO, SI1, SI2, SI3 };

/** Azar suave: ruido sin graves que hace vibrar una resonancia afinada al ritmo. */
struct Azar {
	double x = 0, v = 0, _p = 0, w = 0;
	uint32_t s = 1;
	void limpiar (uint32_t semilla) { x = v = _p = 0; s = semilla; }
	void ritmo (double hz) { w = 2 * PI * hz; }
	double tic (double sr)
	{
		s = s * 1664525u + 1013904223u;
		const double r = ((int32_t) s) / 2147483648. * 1.7320508 * std::sqrt (sr); // densidad 1 por hercio
		const double dt = 1 / sr;
		_p += 2 * PI * 8 * dt * (r - _p);
		v += dt * (2160 * (r - _p) - .1194 * w * v - w * w * x);
		x += dt * v;
		return x;
	}
};

class Ensemble final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Ensemble", "Fx|Modulation", { 0x4f4c456e, 0x456e7365, 0x6d626c65, 0x20200001 }, 772, 502, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<std::string> no { "Off", "On" };
		static const std::vector<Param> p = {
			{ "Output Mix", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Volume Compensation", "dB", -10, 10, 0, Escala::Lineal, 1 },
			{ "Voices", "", 1, 8, 3, Escala::Lineal, 0 },
			{ "LFO 1 Rate", "Hz", .1, 10, .7, Escala::Lineal, 3, {}, 1, { .1, 1, 10 } },
			{ "LFO 1 Intensity", "%", 0, 100, 20, Escala::Lineal, 0 },
			{ "LFO 2 Rate", "Hz", .1, 10, 5.6, Escala::Lineal, 3, {}, 1, { .1, 1, 10 } },
			{ "LFO 2 Intensity", "%", 0, 100, 5, Escala::Lineal, 0 },
			{ "Random Rate", "Hz", 1, 10, 2, Escala::Log, 1 },
			{ "Random Intensity", "%", 0, 100, 0, Escala::Lineal, 0 },
			{ "Phase", "%", -90, 100, 0, Escala::Lineal, 0 },
			{ "Stereo Spread", "%", 0, 200, 100, Escala::Lineal, 0 },
			{ "LFO 1", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } },
			{ "LFO 2", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } },
			{ "Random", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; for (auto& l : _l) l.preparar (.12 * sr); limpiar (); }
	void limpiar () override
	{
		for (auto& l : _l) l.limpiar ();
		for (auto& v : _v) v.limpiar ();
		for (int k = 0; k < 8; k++) _z[k].limpiar (77777u * (k + 1));
		_listo = false;
	}
	double cola () const override { return .15; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const int N = std::clamp ((int) std::lround (val (VOCES)), 1, 8);
		const double u = _sr / 48000, P = val (FASE) / 100, salto = N < 2 ? 0 : P < 0 ? 1. / (N - 1) + P / N : P / N;
		const double h1 = val (SI1) > .5 ? 500 * val (HONDURA1) / 100 : 0, h2 = val (SI2) > .5 ? 200 * val (HONDURA2) / 100 : 0, h3 = val (SI3) > .5 ? val (HONDURA3) / 100 : 0;
		const double g = (N < 2 ? 1 : .5 / std::sqrt ((double) N)) * std::pow (10., val (VOLUMEN) / 20), s = 1 + val (ANCHO) / 100, mz = val (MEZCLA) / 100;
		const double hz = std::max (1., val (RITMO3));
		for (auto& z : _z) z.ritmo (hz);
		_v[0].libre (std::clamp (val (RITMO1), .1, 10.), _sr); _v[1].libre (std::clamp (val (RITMO2), .1, 10.), _sr);
		const double paso = 1 - std::exp (-1 / (.01 * _sr)), kt = .001 / u;
		for (int i = 0; i < n; i++) {
			const double meta[4] = { h1, h2, h3, mz };
			for (int k = 0; k < 4; k++) _m[k] = _listo ? _m[k] + paso * (meta[k] - _m[k]) : meta[k];
			const double a = _v[0].tic (), b = _v[1].tic ();
			double w[2] = { 0, 0 };
			for (int c = 0; c < 2; c++) _l[c].mete (in[c][i]);
			for (int k = 0; k < 8; k++) {
				const double azar = _m[2] > 1e-6 || h3 > 0 ? 100 * hz + _z[k].tic (_sr) : 0;
				if (k >= N) { _d[k] = _d[0]; continue; }
				const double meta = _m[0] * onda (a, k * salto) + _m[1] * onda (b, k * salto) + _m[2] * azar;
				_d[k] = _listo ? _d[k] + kt * (meta - _d[k]) : meta;
				const double d = std::max (0., _d[k]) * u;
				const double pos = N < 2 ? 0 : k == 0 ? -1 : N == 2 ? 1 : 1 - 2. * (k - 1) / (N - 1);
				for (int c = 0; c < 2; c++) {
					const double p = _l[c].pareja (d + 2) * g;
					w[c] += p * (1 + (c ? pos : -pos) * s);
				}
			}
			_listo = true;
			for (int c = 0; c < 2; c++) out[c][i] = (float) ((1 - _m[3]) * in[c][i] + _m[3] * w[c]);
		}
	}
	void pintar (Lienzo& l) override
	{
		// Gráfica
		l.rect (0, 0, 772, 323, Pintura::lineal (0, 0, 0, 323, { { 0, Color::hex (0x151d28) }, { .5f, Color::hex (0x171f2b) }, { 1, Color::hex (0x131a25) } }));
		l.rect (0, 0, 14, 322, Pintura::lineal (0, 0, 14, 0, { { 0, Color (0, 0, 0, .3f) }, { 1, Color (0, 0, 0, 0) } }));
		l.rect (758, 0, 14, 322, Pintura::lineal (758, 0, 772, 0, { { 0, Color (0, 0, 0, 0) }, { 1, Color (0, 0, 0, .3f) } }));
		l.rect (0, 0, 772, 14, Pintura::lineal (0, 0, 0, 14, { { 0, Color (0, 0, 0, .3f) }, { 1, Color (0, 0, 0, 0) } }));
		l.rect (0, 308, 772, 14, Pintura::lineal (0, 308, 0, 322, { { 0, Color (0, 0, 0, 0) }, { 1, Color (0, 0, 0, .3f) } }));
		const Color verde = VERDE, azul = Color::hex (0x8cc6f2), claro = Color::hex (0xcfd4dc);
		cabeza (l, 110, "LFO1", SI1, RITMO1, HONDURA1, 38, 145, verde);
		cabeza (l, 366, "LFO2", SI2, RITMO2, HONDURA2, 294, 401, azul);
		cabeza (l, 607, "RANDOM", SI3, RITMO3, HONDURA3, 549, 656, claro);
		curva (l, SI3, RITMO3, HONDURA3, 40, claro, true);
		curva (l, SI2, RITMO2, HONDURA2, 128, azul, false);
		curva (l, SI1, RITMO1, HONDURA1, 128, verde, false);

		// Mandos
		fondo_azul (l, 0, 323, 772, 179);
		l.rect (0, 322, 772, 1.2f, Color (0, 0, 0, .6f));
		raya (l, 584.5f, 334, 1, 152);
		auto mando = [&] (int i, float x, float y, float r, const char* t, const char* a = "", const char* b = "", double desde = 0) { perilla (*this, l, i, { x, y, r, t, a, b, 14.5f, 1, desde, nullptr, nullptr, .76f, 2.6f }); };
		mando (VOCES, 86, 418.5f, 25.5f, "Voices", "1", "8");
		l.texto ("Stereo Spread", 162.5f, 383, 11, GRIS);
		cifra (l, params ()[ANCHO].texto (val (ANCHO), false), "%", 317, 382, 14.5f, VERDE, Der);
		const float m = 239.7f, q = 75.8f * (float) val (ANCHO) / 200;
		l.rect (164, 397.6f, 151.6f, 2, Color (0, 0, 0, .85f));
		pomo_v (l, m - q, 398.6f); if (q > .5f) pomo_v (l, m + q, 398.6f);
		l.rect (m - q, 397, 2 * q, 3.2f, VERDE);
		zonas.push_back ({ Zona::Horizontal, ANCHO, 160, 386, 160, 25, 0, 76 });
		fase (l, 389, 418.5f, 25);
		mando (VOLUMEN, 502, 418.5f, 25.5f, "Compensation", "-10", "10", .5);
		l.texto ("Volume", 502.5f, 351.7f, 11, GRIS, Centro);
		mando (MEZCLA, 676, 425, 33, "Output Mix");
	}

private:
	/** Triángulo de 0 a 1 en la fase del oscilador, adelantado. */
	static double onda (double x, double corrido)
	{
		double p = x + corrido;
		p -= std::floor (p);
		return 1 - std::fabs (2 * p - 1);
	}
	void cabeza (Lienzo& l, float x, const char* t, int si, int ritmo, int honda, float xr, float xi, Color c)
	{
		const bool on = val (si) > .5;
		const Color tit = Color::hex (0x9fb0c0, on ? 1 : .6f), rot = Color::hex (0x7a8592, on ? .75f : .45f), v = on ? c : Color::hex (0x9aa3ae, .7f);
		encendido (l, x + 1.5f, 14, 4.7f, on ? c : Color::hex (0x9aa3ae, .8f), 1);
		l.texto (t, x + 14, 18.2f, 14.2f, tit);
		zonas.push_back ({ Zona::Boton, si, x - 7, 5, 18, 18 });
		auto dato = [&] (int i, const char* r, float x) {
			l.texto (r, x, 37, 10.6f, rot);
			const float a = x + l.ancho (r, 10.6f) + 4;
			const std::string s = params ()[i].texto (val (i));
			l.texto (s, a, 37, 11, v);
			zonas.push_back ({ Zona::Perilla, i, a - 3, 26, l.ancho (s, 11) + 6, 15, 0, 200 });
		};
		dato (ritmo, "Rate:", xr); dato (honda, "Intensity:", xi);
	}
	void curva (Lienzo& l, int si, int ritmo, int honda, float alto, Color c, bool azar)
	{
		const bool on = val (si) > .5;
		const float x0 = 12, x1 = 760, y0 = 183.7f, H = alto * (float) val (honda) / 100 * (azar ? 3.2f : 1);
		const double hz = val (ritmo);
		const int N = std::clamp ((int) std::lround (val (VOCES)), 1, 8);
		auto traza = [&] (float corre) {
			std::vector<Punto> p;
			auto y = [&] (double x) {
				const double t = std::max (0., (x - x0 - corre) / (x1 - x0) * hz), s = std::cos (2 * PI * t);
				double a = H;
				if (azar) { // cada medio ciclo, otra altura
					uint32_t k = (uint32_t) std::floor (2 * t + .5) * 2654435761u + 12345u; k ^= k >> 13; k *= 1274126177u; k ^= k >> 16;
					a *= .35 + .65 * (k % 1000) / 1000.;
				}
				return y0 - (float) (a * (s < 0 ? -1 : 1) * std::pow (std::fabs (s), .2));
			};
			for (double x = x0; x <= x1; x += .5) p.push_back ({ (float) x, y (x) });
			return p;
		};
		const auto base = traza (0);
		if (!on) { l.trazar (base, 1, Color::hex (0x8a94a0, .22f)); return; }
		if (N > 1 && H > .5f) {
			const float ancho = 2.2f * (N - 1);
			const auto fin = traza (ancho);
			Trazado t;
			t.mover (base[0].x, base[0].y);
			for (auto& q : base) t.linea (q.x, q.y);
			for (size_t i = fin.size (); i--;) t.linea (fin[i].x, fin[i].y);
			l.rellenar (t, c.alfa (.15f));
			for (int k = 1; k < N; k++) l.trazar (traza (2.2f * k), .7f, c.alfa (.13f));
		}
		l.trazar (base, 1.1f, c.alfa (.62f));
	}
	void fase (Lienzo& l, float x, float y, float r)
	{
		const float v = (float) val (FASE), a = (-90 + 8 + 1.72f * v) * PI_F / 180, c = -PI_F / 2, g = r * .15f;
		l.circulo (x, y, r, Pintura::lineal (0, y - r, 0, y + r, { { 0, Color::hex (0x3c4a5e) }, { 1, Color::hex (0x37414f) } }));
		l.arco (x, y, r, -PI_F * 1.31f, PI_F * .5f, g * .42f, Color (0, 0, 0, .95f));
		if (std::fabs (v) > .5f) l.arco (x, y, r, std::min (a, c), std::max (a, c), g, VERDE);
		l.linea (x, y, x + (r + g * .3f) * std::cos (a), y + (r + g * .3f) * std::sin (a), r * .045f, VERDE);
		l.texto ("Phase", x, y - r * 1.2f - 21.8f, 11, GRIS, Centro);
		cifra (l, (v > .5f ? "+" : "") + params ()[FASE].texto (v, false), "%", x, y - r * 1.2f - 5.2f, 14.5f, VERDE);
		zonas.push_back ({ Zona::Perilla, FASE, x - r * 1.15f, y - r * 1.15f, r * 2.3f, r * 2.3f, 0, 200 });
	}

	double _sr = 48000, _d[8] = {}, _m[4] = {};
	LineaSuave _l[2];
	Vaiven _v[2];
	Azar _z[8];
	bool _listo = false;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Ensemble> (); }
