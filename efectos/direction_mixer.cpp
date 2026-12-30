// Direction Mixer: anchura y dirección de la imagen estéreo, también por separado para graves y agudos.
#include "nucleo/conv.hpp"
#include "nucleo/ecos_vista.hpp"
using namespace ol;

namespace {

enum { ENTRADA, DIR, ANCHO, PARTIR, CRUCE, DIR_G, ANCHO_G };

class DirectionMixer final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Direction Mixer", "Fx|Spatial", { 0x4f4c444d, 0x44697265, 0x63744d69, 0x78720001 }, 388, 249, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Input", "", 0, 1, 0, Escala::Pasos, 0, { "LR", "MS" } },
			{ "Direction", "°", -180, 180, 0, Escala::Lineal, 1 },
			{ "Spread", "", 0, 2, 1, Escala::Lineal, 2 },
			{ "Split", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Crossover", "Hz", 20, 20000, 200, Escala::Log, 0 },
			{ "Direction Low", "°", -180, 180, 0, Escala::Lineal, 1 },
			{ "Spread Low", "", 0, 2, 1, Escala::Lineal, 2 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; _fc = 0; for (auto& l : _l) l.assign (4 * N, 0); limpiar (); }
	void limpiar () override { for (auto& l : _l) std::fill (l.begin (), l.end (), 0.f); _pos = 0; _listo = false; }
	int latencia () const override { return val (PARTIR) > .5 ? N / 2 : 0; }
	double cola () const override { return .02; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const bool partir = val (PARTIR) > .5;
		if (partir && _fc != val (CRUCE)) filtro (val (CRUCE));
		Matriz fin[2] = { matriz (DIR, ANCHO), matriz (DIR_G, ANCHO_G) };
		if (!_listo) { _m[0] = fin[0]; _m[1] = fin[1]; _listo = true; }
		const double paso = 1 - std::exp (-1 / (.01 * _sr));
		for (int i = 0; i < n; i++) {
			for (int b = 0; b <= partir; b++) for (int k = 0; k < 4; k++) _m[b].c[k] += paso * (fin[b].c[k] - _m[b].c[k]);
			const float x[2] = { in[0][i], in[1][i] };
			for (int c = 0; c < 2; c++) _l[c][_pos] = _l[c][_pos + 2 * N] = x[c];
			double a[2] = { x[0], x[1] }, g[2] = { 0, 0 };
			if (partir) for (int c = 0; c < 2; c++) {
				const float* h = &_l[c][_pos + 2 * N - (N - 1)];
				float s[2][8] = {};
				for (int k = 0; k < N; k += 8) for (int j = 0; j < 8; j++) { s[0][j] += h[k + j] * _h[0][k + j]; s[1][j] += h[k + j] * _h[1][k + j]; }
				a[c] = 0;
				for (int j = 0; j < 8; j++) { a[c] += s[0][j]; g[c] += s[1][j]; }
			}
			_pos = (_pos + 1) & (2 * N - 1);
			for (int c = 0; c < 2; c++) {
				double y = _m[0].c[2 * c] * a[0] + _m[0].c[2 * c + 1] * a[1];
				if (partir) y += _m[1].c[2 * c] * g[0] + _m[1].c[2 * c + 1] * g[1];
				out[c][i] = (float) y;
			}
		}
	}
	void pintar (Lienzo& l) override
	{
		const bool partir = val (PARTIR) > .5;
		fondo_azul (l, 0, 0, 388, 249);
		raya (l, 102, 17, 1, 220);
		l.texto ("Input", 54, 28, 10.9f, GRIS, Centro);
		segmentos (*this, l, ENTRADA, 25.5f, 34, 54, 21, 11.9f, { { "LR", 0 }, { "MS", 1 } });
		l.texto ("Split", 52, 143, 10.9f, GRIS, Centro);
		si_no (*this, l, PARTIR, 52.5f, 159.5f);
		const float k = partir ? 1 : .55f;
		l.texto ("Crossover", 52, 197, 10.9f, GRIS.alfa (k), Centro);
		cifra (l, params ()[CRUCE].texto (val (CRUCE), false), "Hz", 52, 213, 14.5f, VERDE.alfa (k));
		if (partir) zonas.push_back ({ Zona::Vertical, CRUCE, 12, 186, 80, 32, 0, 200 });
		if (partir) {
			aguja (l, DIR, "Direction High", 156, 80, 25.5f);
			ancho (l, ANCHO, "Spread High", 212, 81.5f, 152);
			aguja (l, DIR_G, "Direction Low", 156, 196.5f, 25.5f);
			ancho (l, ANCHO_G, "Spread Low", 212, 197, 152);
		} else {
			aguja (l, DIR, "Direction", 244.5f, 102, 31);
			ancho (l, ANCHO, "Spread", 165, 197, 160);
		}
	}

private:
	enum { N = 1024 };
	struct Matriz { double c[4]; } _m[2];
	double _sr = 48000, _fc = 0;
	std::vector<float> _l[2];
	float _h[2][N]; // agudos y graves
	int _pos = 0;
	bool _listo = false;

	/** Lo que va de cada entrada a cada salida: izquierda y luego derecha. */
	Matriz matriz (int dir, int ancho) const
	{
		const double s = val (ancho), a = val (dir) * PI / 180, g = s > 1 ? 1 - .7 * (s - 1) : 1, k = std::min (s, 1.);
		const double mi = g - k * std::sin (a), md = g + k * std::sin (a), si = k * std::cos (a); // centro a cada lado, y lados
		if (val (ENTRADA) > .5) return { { .5 * mi, .5 * si, .5 * md, -.5 * si } };
		return { { .5 * (mi + si), .5 * (mi - si), .5 * (md - si), .5 * (md + si) } };
	}
	/** Fase lineal con ventana de Hann: graves 1 / (1 + (f / fc)²), y agudos lo que falta hasta uno. */
	void filtro (double fc)
	{
		_fc = fc;
		for (int b = 0; b < 2; b++) {
			std::vector<Complejo> v (N);
			for (int k = 0; k < N; k++) {
				const double f = std::min (k, N - k) * _sr / N / fc, g = 1 / (1 + f * f);
				v[k] = (b ? g : 1 - g) * (k == N / 2 ? .5 : 1);
			}
			fft (v, true);
			for (int k = 0; k < N; k++) {
				const int m = k - (N / 2 - 1);
				_h[b][k] = std::abs (m) < N / 2 ? (float) (v[(m + N) % N].real () * (.5 + .5 * std::cos (2 * PI * m / N))) : 0;
			}
		}
	}
	void aguja (Lienzo& l, int i, const char* titulo, float x, float y, float r)
	{
		const double v = val (i);
		const float a = (float) ((v - 90) * PI / 180);
		l.circulo (x, y, r, Pintura::lineal (0, y - r, 0, y + r, { { 0, Color::hex (0x3c4a5e) }, { 1, Color::hex (0x37414f) } }));
		l.arco (x, y, r, 0, 2 * PI_F, 1.5f, Color (0, 0, 0, .95f));
		l.linea (x, y, x + (r + 2) * std::cos (a), y + (r + 2) * std::sin (a), 1.3f, VERDE);
		l.texto (titulo, x, y - r - 28.5f, 11.f, GRIS, Centro);
		std::string t = params ()[i].texto (v, false);
		if (v >= .05) t = "+" + t;
		cifra (l, t, "°", x, y - r - 12, 14.5f, VERDE);
		zonas.push_back ({ Zona::Perilla, i, x - r - 3, y - r - 3, 2 * r + 6, 2 * r + 6, 0, 240 });
	}
	void ancho (Lienzo& l, int i, const char* titulo, float x, float y, float w)
	{
		const float n = (float) val (i) / 2, c = x + w / 2, d = w / 2 * n;
		l.texto (titulo, x, y - 16, 11.f, GRIS);
		cifra (l, params ()[i].texto (val (i), false), "", x + w, y - 17, 14.5f, VERDE, Der);
		l.rect (x, y - 1, w, 2, Color (0, 0, 0, .8f));
		l.rect (c - d, y - 1.7f, 2 * d, 3.4f, VERDE);
		for (float X : { c - d, c + d }) pomo_v (l, X, y);
		zonas.push_back ({ Zona::Horizontal, i, x - 6, y - 12, w / 2 + 6, 24, 0, -w / 2 });
		zonas.push_back ({ Zona::Horizontal, i, c, y - 12, w / 2 + 6, 24, 0, w / 2 });
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<DirectionMixer> (); }
