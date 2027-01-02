// SubBass: dos voces graves sacadas de la entrada. Cada una filtra una banda, cuenta sus medias ondas y cambia de signo
// una onda cuadrada cada Ratio de ellas; la cuadrada lleva el nivel de la banda y se filtra alrededor de Centro/Ratio.
#include "nucleo/gris.hpp"
using namespace ol;

namespace {

enum { LIMPIO, MEZCLA, RATIO_A, RATIO_B, CENTRO_A, ANCHO_A, CENTRO_B, ANCHO_B, EFECTO };

struct Banda {
	double b = 0, a1 = 0, a2 = 0, x1 = 0, x2 = 0, y1 = 0, y2 = 0;
	void poner (double f, double octavas, double sr)
	{
		const double k = std::tan (PI * std::min (f, sr * .45) / sr), q = 1 / octavas, d = 1 / (1 + k / q + k * k);
		b = k / q * d;
		a1 = 2 * (k * k - 1) * d;
		a2 = (1 - k / q + k * k) * d;
	}
	double operator() (double x)
	{
		const double y = b * (x - x2) - a1 * y1 - a2 * y2;
		x2 = x1; x1 = x; y2 = y1; y1 = y;
		return y;
	}
	void limpiar () { x1 = x2 = y1 = y2 = 0; }
};

struct Voz {
	Banda entra, sale;
	double suave = 0, s1 = 0, s2 = 0, nivel = 0, antes = 0, signo = -1;
	int cuenta = 1;
	void poner (double centro, double octavas, int ratio, double sr)
	{
		entra.poner (centro, octavas, sr);
		sale.poner (centro / ratio, octavas, sr);
		suave = 1 - std::exp (-2 * PI * 3 * centro / ratio / sr);
	}
	void limpiar () { entra.limpiar (); sale.limpiar (); s1 = s2 = nivel = antes = 0; signo = -1; cuenta = 1; }
	double operator() (double x, int ratio, double baja)
	{
		const double v = entra (x);
		nivel = std::max (std::fabs (v), nivel * baja);
		if ((v > 0) != (antes > 0) && ++cuenta >= ratio) { cuenta = 0; signo = -signo; }
		antes = v;
		s1 += suave * (signo * nivel - s1);
		s2 += suave * (s1 - s2);
		return sale (s2 + 1e-25);
	}
};

class SubBass final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "SubBass", "Fx|Generator", { 0x4f4c5375, 0x62426173, 0x656e4c6f, 0x67690001 }, 331, 407, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Dry", "%", 0, 100, 100, Escala::Lineal, 0 },
			{ "Freq. Mix", "", 0, 100, 50, Escala::Lineal, 0 },
			{ "High Ratio", "", 1, 8, 2, Escala::Pasos, 0, { "1", "2", "3", "4", "5", "6", "7", "8" } },
			{ "Low Ratio", "", 1, 8, 2, Escala::Pasos, 0, { "1", "2", "3", "4", "5", "6", "7", "8" } },
			{ "High Center", "Hz", 40, 2000, 82, Escala::Log, 0 },
			{ "High Bandwidth", "Oct", .2, 2, .2, Escala::Log, 2 },
			{ "Low Center", "Hz", 40, 2000, 59, Escala::Log, 0 },
			{ "Low Bandwidth", "Oct", .2, 2, .43, Escala::Log, 2 },
			{ "Wet", "%", 0, 500, 101, Escala::Lineal, 1, {}, 2 },
		};
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr;
		_baja = std::exp (-1 / (.07 * sr));
		_paso = 1 - std::exp (-1 / (.01 * sr));
		_cola.assign ((size_t) std::lround (36.5 / 48000 * sr) + 1, 0.);
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& v : _v) v.limpiar ();
		std::fill (_cola.begin (), _cola.end (), 0.);
		_p = 0;
		_listo = false;
	}
	double cola () const override { return .5; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const double c[2] = { val (CENTRO_A), val (CENTRO_B) }, o[2] = { val (ANCHO_A), val (ANCHO_B) };
		const int r[2] = { (int) std::lround (val (RATIO_A)), (int) std::lround (val (RATIO_B)) };
		const double e = 1.025 * val (EFECTO) / 100, g[3] = { val (LIMPIO) / 100, e * val (MEZCLA) / 100, e * (1 - val (MEZCLA) / 100) };
		if (!_listo) { for (int k = 0; k < 3; k++) _g[k] = g[k]; for (int k = 0; k < 2; k++) { _c[k] = c[k]; _o[k] = o[k]; } _listo = true; }
		for (int i = 0; i < n; i++) {
			if (!(i & 15)) for (int k = 0; k < 2; k++) {
				_c[k] *= std::pow (c[k] / _c[k], .05);
				_o[k] *= std::pow (o[k] / _o[k], .05);
				_v[k].poner (_c[k], _o[k], r[k], _sr);
			}
			for (int k = 0; k < 3; k++) _g[k] += _paso * (g[k] - _g[k]);
			const double x = in[0][i], y = in[1][i];
			_cola[_p] = x + y;
			if (++_p >= _cola.size ()) _p = 0;
			const double m = _cola[_p], w = _g[1] * _v[0] (m, r[0], _baja) + _g[2] * _v[1] (m, r[1], _baja);
			out[0][i] = (float) (_g[0] * x + w);
			out[1][i] = (float) (_g[0] * y + w);
		}
	}
	void pintar (Lienzo& l) override
	{
		l.rect (0, 0, 331, 407, Color::hex (0x1b1b1b));
		chapa (l, 7, 5, 318, 399);
		raya_v (l, 243, 5, 404);
		raya_h (l, 125, 7, 243);
		raya_h (l, 284, 7, 243);
		raya_h (l, 204, 243, 325);
		cabeza (l, "High", 125, 20, 230, 15);
		cabeza (l, "Low", 125, 20, 230, 293);
		cabeza (l, "Output", 282, 250, 317, 15);
		mando (l, RATIO_A, "Ratio", 48, 71);
		mando (l, CENTRO_A, "Center", 126, 71);
		mando (l, ANCHO_A, "Bandwidth", 204, 71);
		mando (l, RATIO_B, "Ratio", 48, 350);
		mando (l, CENTRO_B, "Center", 126, 350);
		mando (l, ANCHO_B, "Bandwidth", 204, 350);
		rotulo (l, "Freq. Mix", 203, 139.3f);
		guia (l, MEZCLA, 204, 154.5f, 253.5f);
		caja (*this, l, MEZCLA, 180, 266, 49, 11);
		rotulo (l, "Dry", 284, 36.4f);
		guia (l, LIMPIO, 284, 52.5f, 151);
		caja (*this, l, LIMPIO, 259, 163, 50, 11);
		rotulo (l, "Wet", 284, 236.4f);
		guia (l, EFECTO, 284, 252.5f, 348);
		caja (*this, l, EFECTO, 259, 363.5f, 50, 11);
		pantalla (l);
	}

private:
	Voz _v[2];
	std::vector<double> _cola;
	size_t _p = 0;
	double _sr = 48000, _baja = 0, _paso = 1, _g[3] = {}, _c[2] = { 82, 59 }, _o[2] = { .2, .43 };
	bool _listo = false;

	void cabeza (Lienzo& l, const char* t, float x, float a, float b, float y)
	{
		const float w = l.ancho (t, 9.4f) / 2 + 7;
		for (auto q : { std::pair<float, float> (a, x - w), { x + w, b } }) {
			l.rect (q.first, y - .8f, q.second - q.first, .8f, Color::hex (0x9fb0c4, .75f));
			l.rect (q.first, y, q.second - q.first, .8f, Color (0, 0, 0, .25f));
		}
		rotulo (l, t, x, y + 3.2f);
	}
	void mando (Lienzo& l, int i, const char* t, float x, float y)
	{
		rotulo (l, t, x, y - 34.6f);
		perilla_aro (*this, l, i, x, y, 26.5f);
		caja (*this, l, i, x - 27, y + 35.5f, 54, 11);
	}
	void guia (Lienzo& l, int i, float x, float y0, float y1)
	{
		const float y = y1 - (y1 - y0) * (float) params ()[i].a_normal (val (i));
		l.redondo (x - 4, y0 - 7.5f, 8, y1 - y0 + 14, 1.5f, Color::hex (0x2a303c));
		l.rect (x - 4, y1 + 6.5f, 8, .8f, Color::hex (0x7a8aa0, .7f));
		l.rect (x - 3, y, 6, y1 - y + 5, Pintura::lineal (x - 3, 0, x + 3, 0, { { 0, Color::hex (0x8ac6ec) }, { 1, Color::hex (0xa6dcfb) } }));
		for (float m : { y0, i == MEZCLA ? (y0 + y1) / 2 : y0, y1 }) l.rect (x + 4.5f, m, 3.6f, .8f, Color::hex (0x8a99ad));
		tirador (l, x, y, 6, 12, false);
		zonas.push_back ({ Zona::Vertical, i, x - 9, y0 - 7, 18, y1 - y0 + 14, 0, y1 - y0 });
	}
	/** Una onda por voz, con menos vueltas cuanto más se divide, y la banda que recoge. */
	void pantalla (Lienzo& l)
	{
		const float X = 13, W = 152;
		l.redondo (11.5f, 131.5f, 155, 147, 2.5f, Color::hex (0x171c26));
		l.redondo (12.5f, 132.5f, 153, 145, 2, Color::hex (0x272c38));
		l.rect (12.5f, 264, 153, 13.5f, Color::hex (0x12161e));
		for (int k = 1; k < 9; k++) l.rect (X + 17 * k, 133, .8f, 131, Color::hex (0x49505e, .6f));
		const int p[2][3] = { { RATIO_A, CENTRO_A, ANCHO_A }, { RATIO_B, CENTRO_B, ANCHO_B } };
		for (int k = 0; k < 2; k++) {
			const float y = k ? 232.5f : 165.5f, c = X + W * (float) params ()[p[k][1]].a_normal (val (p[k][1])), a = W * (float) params ()[p[k][2]].a_normal (val (p[k][2])) / 2;
			const float x0 = std::max (X, c - a - .5f), x1 = std::min (X + W, c + a + .5f), y0 = k ? 205.5f : 136, y1 = k ? 262 : 198;
			const Color f = Color::hex (k ? 0x3d8f80 : 0xa7a66a), r = Color::hex (k ? 0x4fc0a8 : 0xc9c48a);
			if (x1 - x0 > 2.5f) {
				l.rect (x0, y0, x1 - x0, y1 - y0, f.alfa (k ? .72f : .55f));
				l.marco (x0, y0, x1 - x0, y1 - y0, 0, .8f, r.alfa (.8f));
			} else l.rect (x0, y0, x1 - x0, y1 - y0, r.alfa (.75f));
			const double v = 9 - val (p[k][0]);
			Trazado t;
			std::vector<Punto> s;
			t.mover (X, y);
			for (float x = X; x <= X + W; x += .5f) {
				s.push_back ({ x, y - 20 * (float) std::sin (2 * PI * v * (x - X) / W) });
				t.linea (s.back ().x, s.back ().y);
			}
			t.linea (X + W, y);
			for (int d = 0; d < 2; d++) { // fuera y dentro de la banda
				if (d && x1 - x0 <= 2.5f) break;
				const Color q = Color::hex (!d ? 0x5f86a4 : k ? 0x6fc6cb : 0xa5cdc6), z = Color::hex (!d ? 0x8fb6d2 : k ? 0xa5edf0 : 0xd0ece4);
				if (d) l.recortar (x0, y0, x1 - x0, y1 - y0);
				else l.recortar (X, 132, W, 132);
				l.rellenar (t, q);
				l.trazar (s, .7f, z.alfa (.8f));
				l.sin_recorte ();
			}
		}
		const char* n[4] = { "20", "200", "2k", "20k" };
		const float q[4] = { 21, 63, 112, 155 };
		for (int k = 0; k < 4; k++) l.texto (n[k], q[k], 274.5f, 8.6f, Color::hex (0x8d97a5), Centro);
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<SubBass> (); }
