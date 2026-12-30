// Multipressor: cuatro bandas con cruces de un polo, cada una con su compresor y su expansor.
#include "nucleo/dinamica.hpp"
#include "nucleo/gris.hpp"
using namespace ol;

namespace {

enum { LOOK, AUTOGAN, SALIDA, B0 }; // luego, por cada banda desde la 1 (grave)
enum { CRUCE, DET, REDUCE, E_UMBRAL, E_RATIO, C_UMBRAL, C_RATIO, SUBIR, ATAQUE, SOLTAR, BYPASS, SOLO, ACTIVA, POR_BANDA };
constexpr int de (int b, int q) { return B0 + b * POR_BANDA + q; }

class Multipressor final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Multipressor", "Fx|Dynamics", { 0x4f4c4551, 0x4d756c74, 0x69707265, 0x73730001 }, 714, 487, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = [] {
			std::vector<Param> v = {
				{ "Lookahead", "ms", 0, 20, 2, Escala::Lineal, 3 },
				{ "Autogain", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
				{ "Out", "dB", -20, 20, 0, Escala::Lineal, 1 },
			};
			static const double D[4][5] = { { 160, 200, -18, 2.511, 61 }, { 1100, 100, -15, 2.022, 49 }, { 7500, 100, -15, 2.022, 49 }, { 7500, 50, -12, 2.022, 49 } };
			static std::string N[4 * POR_BANDA];
			static const char* T[POR_BANDA] = { "Crossover", "Peak/RMS", "Reduction", "Expander Threshold", "Expander Ratio", "Compressor Threshold", "Compressor Ratio", "Gain Make-up", "Attack", "Release", "Bypass", "Solo", "On" };
			for (int b = 0; b < 4; b++) {
				auto n = [&] (int q) { return (N[b * POR_BANDA + q] = "Band " + std::to_string (b + 1) + " " + T[q]).c_str (); };
				v.push_back ({ n (CRUCE), "Hz", 20, 20000, D[b][0], Escala::Log, 0 }); // la frontera con la banda de arriba; la 4 no la usa
				v.push_back ({ n (DET), "ms", 0, 200, D[b][1], Escala::Lineal, 0 });
				v.push_back ({ n (REDUCE), "dB", -50, 0, 0, Escala::Lineal, 1 });
				v.push_back ({ n (E_UMBRAL), "dB", -60, 0, -50, Escala::Lineal, 1 });
				v.push_back ({ n (E_RATIO), "", 1, 30, 1, Escala::Log, 1 });
				v.push_back ({ n (C_UMBRAL), "dB", -60, 0, D[b][2], Escala::Lineal, 1 });
				v.push_back ({ n (C_RATIO), "", 1, 30, D[b][3], Escala::Log, 1 });
				v.push_back ({ n (SUBIR), "dB", -20, 20, 0, Escala::Lineal, 1 });
				v.push_back ({ n (ATAQUE), "ms", 0, 200, 2, Escala::Lineal, 0 });
				v.push_back ({ n (SOLTAR), "ms", 0, 2000, D[b][4], Escala::Lineal, 0 });
				v.push_back ({ n (BYPASS), "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } });
				v.push_back ({ n (SOLO), "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } });
				v.push_back ({ n (ACTIVA), "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } });
			}
			return v;
		}();
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr;
		for (auto& c : _linea) c.assign ((size_t) (.025 * sr) + 2, 0.f);
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& c : _linea) std::fill (c.begin (), c.end (), 0.f);
		_w = 0; _nuevo = true;
		for (int b = 0; b < 4; b++) { _g[b] = _gc[b] = _ge[b] = 1; _pot[b] = 0; ent[b].limpiar (); sal[b].limpiar (); gan[b] = 0; _pb[b].limpiar (); }
		for (auto& m : master) m.limpiar ();
	}
	int latencia () const override { return (int) std::lround (val (LOOK) * .001 * _sr); }
	/** dB que baja cada parte de la banda b con un nivel L. */
	double comprime (int b, double L) const { return std::max (0., L - val (de (b, C_UMBRAL))) * (1 - 1 / val (de (b, C_RATIO))); }
	double expande (int b, double L) const { return std::min (-val (de (b, REDUCE)), std::max (0., val (de (b, E_UMBRAL)) - L) * (val (de (b, E_RATIO)) - 1)); }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const int L = _linea[0].size (), ret = std::min (latencia (), L - 1);
		double a[4], r[4], kd[4], sube[4];
		bool solo = false, pasa[4], mudo[4];
		for (int b = 0; b < 4; b++) solo |= val (de (b, SOLO)) > .5;
		for (int b = 0; b < 4; b++) {
			a[b] = paso (val (de (b, ATAQUE)), _sr); r[b] = paso (val (de (b, SOLTAR)), _sr);
			kd[b] = paso (val (de (b, DET)) + 2, _sr);
			sube[b] = db (val (de (b, SUBIR)) + (val (AUTOGAN) > .5 ? comprime (b, 0) : 0));
			pasa[b] = val (de (b, BYPASS)) > .5; mudo[b] = solo && val (de (b, SOLO)) < .5;
			if (b < 3) _pb[b].paso_bajo1 (val (de (b, CRUCE)), _sr);
		}
		// Una banda apagada cede su sitio a la de encima. Sin la 1 se pierde lo que hay por debajo de 51 Hz.
		int baja[4], arriba = -1; // la siguiente encendida por debajo; -1, ninguna
		_pb[3].paso_bajo1 (51, _sr);
		for (int b = 0, j = -1; b < 4; b++) { baja[b] = j; if (val (de (b, ACTIVA)) > .5) arriba = j = b; }
		const double S = db (val (SALIDA)), cae = paso (200, _sr);
		float pe[4] = {}, ps[4] = {}, pm[2] = {};
		if (_nuevo) for (int b = 0; b < 4; b++) _ge[b] = db (-expande (b, -200)); // el silencio de antes ya lo tenía cerrado
		_nuevo = false;
		for (int i = 0; i < n; i++) {
			double x[4][2], y[2] = {};
			for (int c = 0; c < 2; c++) { // de agudo a grave: lo que no deja pasar cada filtro es la banda de arriba
				double v = in[c][i];
				for (int b = 0; b < 4; b++) x[b][c] = 0;
				for (int b = arriba; b >= 0; b = baja[b]) {
					if (b == 0) { x[0][c] = v; break; }
					const double q = _pb[baja[b] < 0 ? 3 : baja[b]].tic (v, c);
					x[b][c] = v - q;
					v = q;
				}
			}
			for (int b = 0; b < 4; b++) {
				const double m = std::max (std::fabs (x[b][0]), std::fabs (x[b][1])), p = m * m;
				_pot[b] = p + (_pot[b] - p) * (p > _pot[b] ? kd[b] : cae); // sube con Peak/RMS, baja siempre igual
				const double nivel = 10 * std::log10 (_pot[b] + 1e-18), gc = db (-comprime (b, nivel)), ge = db (-expande (b, nivel));
				_gc[b] = gc + (_gc[b] - gc) * (gc < _gc[b] ? a[b] : r[b]);
				_ge[b] = ge + (_ge[b] - ge) * (ge > _ge[b] ? a[b] : r[b]);
				_g[b] = _gc[b] * _ge[b];
				pe[b] = std::max (pe[b], (float) m);
				for (int c = 0; c < 2; c++) {
					float& z = _linea[b * 2 + c][_w];
					z = (float) x[b][c];
					const double v = _linea[b * 2 + c][(_w - ret + L) % L] * (pasa[b] ? 1 : _g[b] * sube[b]);
					ps[b] = std::max (ps[b], (float) std::fabs (v));
					if (!mudo[b]) y[c] += v;
				}
			}
			_w = (_w + 1) % L;
			for (int c = 0; c < 2; c++) { out[c][i] = (float) (y[c] * S); pm[c] = std::max (pm[c], std::fabs (out[c][i])); }
		}
		for (int b = 0; b < 4; b++) { ent[b].mete (pe[b], n, _sr); sal[b].mete (ps[b], n, _sr); gan[b].store ((float) (a_db (_g[b]) + val (de (b, SUBIR))), std::memory_order_relaxed); }
		for (int c = 0; c < 2; c++) master[c].mete (pm[c], n, _sr);
	}
	void pintar (Lienzo& l) override
	{
		const Color panel = Color::hex (0x272e39), borde = Color::hex (0x838a95), claro = Color::hex (0x99a4b1), tenue = Color::hex (0x565d69), luz = Color::hex (0x97d6fb);
		l.rect (0, 0, 714, 487, Color::hex (0x1b1c1e));
		l.redondo (7, 5, 700, 479, 5, Pintura::lineal (0, 5, 0, 484, { { 0, Color::hex (0x8393a8) }, { .008f, Color::hex (0x5c6b80) }, { .03f, Color::hex (0x4c5b70) }, { 1, Color::hex (0x46546a) } }));
		raya_h (l, 225.5f, 8, 706);
		for (auto p : { std::pair<float, float> { 13, 204 }, { 231, 236 } }) {
			l.redondo (11, p.first - 1, 563, p.second + 2.6f, 4, Color::hex (0x64748a));
			l.redondo (12, p.first, 561, p.second, 3.5f, panel);
			l.rect (14, p.first, 557, 2.5f, Color (0, 0, 0, .28f));
		}
		auto texto = [&] (const std::string& t, float x, float y, Color c, Alinear al = Der, float tam = 9.6f) { l.texto (t, x, y + tam * .35f, tam, c, al, .22f); };
		auto cifra = [&] (int i, float x, float y, float w, const char* u, int dec = -1) {
			const Param& p = params ()[i];
			char b[32];
			if (dec < 0) dec = p.decimales;
			snprintf (b, sizeof b, "%.*f%s", dec, val (i), u);
			l.rect (x, y - 6, w, 12, Color::hex (0x1c222c));
			l.marco (x, y - 6, w, 12, 0, 1, borde);
			l.texto (b, x + w / 2, y + 3.4f, 9.6f, luz, Centro);
			zonas.push_back ({ Zona::Vertical, i, x, y - 6, w, 12, 0, 200 });
		};
		// Gráfica: ganancia de cada banda
		const float gx = 102.5f, gw = 460, y0 = 92;
		auto X = [&] (double f) { return (float) (gx + gw * std::log10 (f / 20) / 3); };
		auto Y = [&] (double d) { return (float) (y0 - std::clamp (d, -20., 20.) * 3.23); };
		float lim[5] = { gx, X (val (de (0, CRUCE))), X (val (de (1, CRUCE))), X (val (de (2, CRUCE))), gx + gw };
		for (int b = 0; b < 4; b++) {
			const float g = gan[b].load (std::memory_order_relaxed), y = Y (g);
			if (lim[b + 1] > lim[b] && std::fabs (g) > .05f && val (de (b, BYPASS)) < .5)
				l.rect (lim[b], std::min (y, y0), lim[b + 1] - lim[b], std::fabs (y - y0), Color::hex (0x4f93c4, .8f));
		}
		l.marco (gx, 27.5f, gw, 129.5f, 0, 1.2f, Color::hex (0x6b717c));
		l.rect (gx, y0 - .7f, gw, 1.4f, Color::hex (0xb9bcc2));
		for (int b = 0; b < 3; b++) {
			l.rect (lim[b + 1] - 1, 28, 2, 129, Color::hex (0x8c8f98));
			zonas.push_back ({ Zona::Horizontal, de (b, CRUCE), lim[b + 1] - 5, 28, 10, 129, 0, gw });
		}
		static const char* DB[5] = { "+20 dB", "+10", "0", "-10", "-20 dB" };
		for (int i = 0; i < 9; i++) {
			const float y = 27.5f + 16.15f * i;
			l.rect (gx - (i & 1 ? 2.5f : 4), y - .4f, i & 1 ? 2.5f : 4, .8f, Color::hex (0x6b717c));
			if (!(i & 1)) texto (DB[i / 2], gx - 6, y, tenue);
		}
		texto ("Gain Change", 86, y0, claro);
		for (auto& f : { std::pair<const char*, double> { "20 Hz", 20 }, { "50", 50 }, { "100", 100 }, { "200", 200 }, { "500", 500 }, { "1 k", 1000 }, { "2 k", 2000 }, { "5 k", 5000 }, { "10 k", 10000 }, { "20 k", 20000 } })
			texto (f.first, X (f.second) + (f.second < 21 ? 8 : f.second > 19000 ? -5 : 0), 166.5f, tenue, Centro);
		for (int b = 0; b < 4; b++) {
			const float x = (lim[b] + lim[b + 1]) / 2;
			l.redondo (x - 13.5f, y0 - 14, 27, 27, 2.5f, Color::hex (0x656a74, .55f));
			l.texto (std::to_string (b + 1), x, y0 + 6.6f, 20, Color::hex (0x2b3039), Centro, .7f);
		}
		texto ("Crossover", 86, 185, claro);
		texto ("Gain Make-up", 86, 202.5f, claro);
		static const char* T[8] = { "Compr Thrsh", "Ratio", "Peak/RMS", "Attack", "Release", "Expnd Thrsh", "Ratio", "Reduction" };
		static const float F[8] = { 247, 266, 306, 326, 346, 385, 404.5f, 425 };
		static const int Q[8] = { C_UMBRAL, C_RATIO, DET, ATAQUE, SOLTAR, E_UMBRAL, E_RATIO, REDUCE };
		static const char* U[8] = { "dB", "", "ms", "ms", "ms", "dB", "", "dB" };
		static const int D[8] = { 1, 3, 0, 1, 1, 1, 2, 1 };
		for (int i = 0; i < 8; i++) texto (T[i], 86, F[i], claro);
		static const float MD[9] = { 10, 5, 0, -5, -10, -20, -30, -40, -60 };
		static const char* MT[9] = { "+10", "+5", "0", "-5", "-10", "-20", "-30", "-40", "-60" };
		auto alt = [] (float d, float a, float paso) {
			if (d >= 10) return a;
			for (int i = 0; i < 8; i++) if (d >= MD[i + 1]) return a + paso * (i + (MD[i] - d) / (MD[i] - MD[i + 1]));
			return a + paso * 8;
		};
		for (int b = 0; b < 4; b++) {
			const float x = 120.f * b;
			l.rect (x + 93.5f, 233, 1, 232, Color (0, 0, 0, .35f)); l.rect (x + 94.5f, 233, 1, 232, Color (1, 1, 1, .07f));
			if (b < 3) cifra (de (b, CRUCE), x + 154, 185, 69, "Hz");
			cifra (de (b, SUBIR), x + 103, 202.5f, 51, "dB");
			for (int i = 0; i < 8; i++) cifra (de (b, Q[i]), x + 102, F[i], 51, U[i], D[i]);
			const bool on = val (de (b, ACTIVA)) > .5;
			l.redondo (x + 176, 241, 27, 28, 2.5f, on ? Pintura::lineal (0, 241, 0, 269, { { 0, Color::hex (0xaadffb) }, { 1, Color::hex (0x92d0f6) } }) : Pintura (Color::hex (0x4c525d)));
			l.texto (std::to_string (b + 1), x + 189.5f, 262, 20, on ? Color::hex (0x33538c) : panel, Centro, .7f);
			zonas.push_back ({ Zona::Boton, de (b, ACTIVA), x + 176, 241, 27, 28 });
			for (int k = 0; k < 2; k++) {
				const int q = de (b, k ? SOLO : BYPASS);
				const float y = k ? 293.f : 274.5f;
				const bool si = val (q) > .5;
				const Color c = Color::hex (k ? 0xb9ad62 : 0xc8602c);
				l.redondo (x + 175.5f, y, 27, 15.5f, 4, si ? c : Color::hex (0x4a4a4a));
				l.marco (x + 175.5f, y, 27, 15.5f, 4, 1, Color::hex (0x74787f));
				l.texto (k ? "Solo" : "Byp", x + 189, y + 11.3f, 10.2f, si ? Color::hex (0x1c1c1c) : c, Centro, .3f);
				zonas.push_back ({ Zona::Boton, q, x + 175.5f, y, 27, 15.5f });
			}
			const float a = 314.5f, p = 16;
			for (int i = 0; i < 9; i++) { texto (MT[i], x + 176, a + p * i, tenue); if (i && i < 8) l.rect (x + 178, a + p * i - .4f, 22, .8f, Color::hex (0x434a55)); }
			for (int k = 0; k < 2; k++) {
				const float y = alt ((k ? sal : ent)[b].db (), a, p), fin = a + p * 8;
				if (y < fin - .3f) l.rect (x + 179 + 10.5f * k, y, 9.5f, fin - y, Pintura::lineal (0, a, 0, fin, { { 0, Color::hex (0xb8e6ff) }, { 1, Color::hex (0x5aa5d8) } }));
			}
			l.marco (x + 178, a, 22, p * 8, 0, 1.1f, Color::hex (0x5d646f));
			l.rect (x + 188.6f, a, .8f, p * 8, Color::hex (0x434a55));
			for (int k = 0; k < 2; k++) { // flechas de los umbrales
				const int q = de (b, k ? E_UMBRAL : C_UMBRAL);
				const float y = alt ((float) val (q), a, p);
				Trazado t;
				if (k) { t.mover (x + 172, y - 4); t.linea (x + 177.5f, y - 4); t.linea (x + 172, y + 1.5f); }
				else { t.mover (x + 172, y - 3); t.linea (x + 177.5f, y + 2.5f); t.linea (x + 172, y + 2.5f); }
				l.rellenar (t, luz);
				zonas.push_back ({ Zona::Vertical, q, x + 168, y - 5, 12, 9, 0, p * 8 });
			}
			texto ("I", x + 183.5f, 455, claro, Centro); texto ("O", x + 194, 455, claro, Centro);
		}
		// Lado derecho
		rotulo (l, "Autogain", 638, 85);
		rotulo (l, "Lookahead", 639, 125);
		{
			l.redondo (601, 92.5f, 77, 13, 1.5f, Pintura::lineal (0, 92, 0, 106, { { 0, Color::hex (0x262f3f) }, { .5f, Color::hex (0x10161f) }, { 1, Color::hex (0x0b1018) } }));
			l.marco (601, 92.5f, 77, 13, 1.5f, .8f, Color::hex (0x6f7f96, .6f));
			l.texto (val (AUTOGAN) > .5 ? "On" : "Off", 635, 102.6f, 9.8f, CIFRA, Centro);
			for (float k : { -1.f, 1.f }) { Trazado t; t.mover (670, 99 + 4.5f * k); t.linea (672.2f, 99 + 1.6f * k); t.linea (667.8f, 99 + 1.6f * k); l.rellenar (t, Color::hex (0x8a99ad)); }
			zonas.push_back ({ Zona::Menu, AUTOGAN, 601, 92, 77, 14 });
		}
		caja (*this, l, LOOK, 601, 132, 77, 13, 9.8f, "ms");
		for (float x : { 588.f, 652.f }) l.rect (x, 242, 40, .8f, Color::hex (0x8b99ab));
		rotulo (l, "Out", 640, 245.5f);
		fader (*this, l, SALIDA, 612, 287, 407, true);
		caja (*this, l, SALIDA, 587, 418, 54, 13, 10.5f, "");
		for (int i = 0; i < 9; i++) texto (MT[i], 660, 286.5f + 15 * i, Color::hex (0x27303d));
		for (int k = 0; k < 2; k++) {
			const float x = 666 + 15.f * k, y = alt (master[k].db (), 286.5f, 15);
			l.redondo (x, 281, 8, 130, 1.5f, Color::hex (0x262c37));
			l.rect (x + 1, std::min (y, 408.5f), 6, 409.5f - std::min (y, 408.5f), Pintura::lineal (0, 286, 0, 409, { { 0, Color::hex (0xc6ecff) }, { 1, Color::hex (0x6db7e4) } }));
			rotulo (l, k ? "R" : "L", x + 4, 427);
		}
	}

private:
	double _sr = 48000, _g[4] = { 1, 1, 1, 1 }, _gc[4] = { 1, 1, 1, 1 }, _ge[4] = { 1, 1, 1, 1 }, _pot[4] = {};
	int _w = 0;
	bool _nuevo = true;
	std::vector<float> _linea[8];
	Biquad _pb[4];
	Medidor ent[4], sal[4], master[2];
	std::atomic<float> gan[4];
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Multipressor> (); }
