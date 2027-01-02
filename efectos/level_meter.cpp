// Level Meter: niveles de pico, eficaz y pico real de los dos canales.
#include "nucleo/ecos_vista.hpp"
#include "nucleo/medida.hpp"
using namespace ol;

namespace {

enum { MODO, UMBRAL_P };

class Level final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Level Meter", "Fx|Analyzer", { 0x4f4c4c65, 0x76656c4d, 0x656e4c6f, 0x67690001 }, 516, 135, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Level", "", 0, 4, 0, Escala::Pasos, 0, { "Peak", "RMS", "Peak & RMS", "True Peak", "True Peak & RMS" } },
			{ "Peak Threshold", "dB", -30, 0, -12, Escala::Lineal, 0 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; limpiar (); }
	void limpiar () override
	{
		for (int k = 0; k < 2; k++) { _a[k].limpiar (); _b[k].limpiar (); _q[k] = 0; _r[k] = {}; }
	}
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const int m = (int) val (MODO);
		if (m != _m) { for (int k = 0; k < 2; k++) { _a[k].limpiar (); _b[k].limpiar (); } _m = m; }
		const double g = 1 - std::exp (-1 / (.3 * _sr));
		for (int k = 0; k < 2; k++) {
			double p = 0;
			for (int i = 0; i < n; i++) {
				const double x = in[k][i];
				_q[k] += g * (x * x - _q[k]);
				p = std::max (p, m >= 3 ? _r[k] (x) : std::fabs (x));
				out[k][i] = in[k][i];
			}
			const double e = std::sqrt (_q[k]);
			_a[k].mete (m == 1 ? e : p, n, _sr, 11.8, 2);
			_b[k].mete (e, n, _sr, 400, 2);
		}
	}
	void pintar (Lienzo& l) override
	{
		hondo (l, 0, 0, 516, 135);
		const int m = (int) val (MODO);
		const bool dos = m == 2 || m == 4;
		l.texto ("Level:", 22.5f, 20.5f, 13.8f, GRIS);
		menu (*this, l, MODO, 68, 20.5f, 14.2f, Izq, 1, CIFRA_MED);
		const float X0 = 32, X1 = 427.4f, paso = (X1 - X0) / 13, u = (float) val (UMBRAL_P);
		const auto& e = escala_medidor ();
		for (size_t k = 0; k < e.size (); k++) {
			const float x = X1 - paso * k;
			l.rect (x - .35f, 39, .7f, 59, k == 2 ? Color::hex (0x3e4955) : LINEA);
			l.texto (e[k].first, x, 117, 11, k == 2 ? Color::hex (0xa3afb9) : NUMERO, Centro);
		}
		l.texto ("dB", 463, 117, 11, NUMERO, Centro);
		l.texto ("L", 16.5f, 61, 14, GRIS, Centro);
		l.texto ("R", 16.5f, 89, 14, GRIS, Centro);
		auto X = [&] (float v) { return X1 - (X1 - X0) * sitio (v); };
		auto barra = [&] (float y, float h, float v, float marca) {
			const float lim[4] = { -60, u, 0, 200 };
			const Color c[3] = { BARRA, AVISO, TOPE };
			for (int k = 0; k < 3; k++) {
				const float a = std::max (lim[k], -60.f), b = std::min (v, lim[k + 1]);
				if (b > a) l.rect (X (a), y, X (b) - X (a), h, c[k]);
			}
			if (marca > -60 && marca > v + .2f) l.rect (X (marca) - .7f, y, 1.4f, h, c[marca > 0 ? 2 : marca > u ? 1 : 0]);
		};
		for (int k = 0; k < 2; k++) {
			const float y = 48 + 28 * k;
			if (dos) { barra (y, 7.5f, _a[k].v, _a[k].marca); barra (y + 8.5f, 6.5f, _b[k].v, -200); }
			else barra (y, 15, _a[k].v, _a[k].marca);
			const float t = _a[k].tope;
			if (t > -99) l.texto (decimas (t), 475, 55 + 36 * k, 11.4f, t > 0 ? TOPE : t > u + .05f ? AVISO : CIFRA_MED, Der);
			else l.texto ("--", 475, 55 + 36 * k, 11.4f, CIFRA_MED, Der);
		}
		l.texto (m == 1 ? "RMS" : m >= 3 ? "True Peak" : "Peak", 475, 73, 10.8f, NUMERO, Der);
		zonas.push_back ({ Zona::Opcion, MODO, 436, 40, 48, 56, (double) m });
		const float x = X (u);
		l.rect (x - .45f, 39, .9f, 63, UMBRAL);
		l.trazar ({ { x - 4, 103.5f }, { x, 98.5f }, { x + 4, 103.5f } }, 1.1f, UMBRAL);
		zonas.push_back ({ Zona::Horizontal, UMBRAL_P, x - 7, 39, 14, 66, 0, 182 });
	}

private:
	Aguja _a[2], _b[2];
	PicoReal _r[2];
	double _q[2] = {}, _sr = 48000;
	int _m = -1;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Level> (); }
