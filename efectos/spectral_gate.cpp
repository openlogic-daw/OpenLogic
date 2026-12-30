// Spectral Gate: puerta en el espectro. Cada banda de la FFT que pasa del umbral lleva la ganancia Super;
// la que no llega, la Sub. Lo que queda por debajo y por encima de la franja lleva Low y High Level.
#include "nucleo/conv.hpp"
#include "nucleo/ecos_vista.hpp"
using namespace ol;

namespace {

enum { UMBRAL, SUB, SUPER, VELOCIDAD, CENTRO, ANCHO, MOV_CENTRO, MOV_ANCHO, BAJO, ALTO, GANANCIA };
constexpr int N = 1024, SALTO = N / 2;

class Puerta final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Spectral Gate", "Fx|Filter", { 0x4f4c464c, 0x53706563, 0x47617465, 0x00000001 }, 680, 213, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		// el recorrido de los niveles reparte un tercio a cada tramo: −100, −20, 0, +20
		static const std::vector<double> nivel = { -100, -20, 0, 20 }, mov = { 0, 9.2, 100 };
		static const std::vector<Param> p = {
			{ "Threshold", "dB", -100, 0, -30, Escala::Lineal, 0 },
			{ "Sub Energy", "dB", -100, 20, -20, Escala::Lineal, 1, {}, 1, nivel },
			{ "Super Energy", "dB", -100, 20, 0, Escala::Lineal, 1, {}, 1, nivel },
			{ "Speed", "Hz", .1, 2, .499, Escala::Lineal, 3 },
			{ "Center Freq", "Hz", 20, 20000, 20, Escala::Log, 0 },
			{ "Bandwidth", "Hz", 20, 20000, 20000, Escala::Log, 0 },
			{ "CF Modulation", "%", 0, 100, 0, Escala::Lineal, 1, {}, 1, mov },
			{ "BW Modulation", "%", 0, 100, 0, Escala::Lineal, 1, {}, 1, mov },
			{ "Low Level", "dB", -100, 20, -100, Escala::Lineal, 1, {}, 1, nivel },
			{ "High Level", "dB", -100, 20, -100, Escala::Lineal, 1, {}, 1, nivel },
			{ "Gain", "dB", -20, 20, 0, Escala::Lineal, 0 },
		};
		return p;
	}
	void preparar (double sr) override
	{
		_sr = sr;
		_z.assign (N, 0);
		for (int i = 0; i < N; i++) _w[i] = (float) (.5 - .5 * std::cos (2 * PI * i / N));
		limpiar ();
	}
	void limpiar () override
	{
		memset (_ent, 0, sizeof _ent);
		memset (_sal, 0, sizeof _sal);
		_i = 0; _fase = -1; _g = -1;
	}
	int latencia () const override { return N; }
	double cola () const override { return 2 * N / _sr; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const double meta = db (val (GANANCIA)), k = 1 - std::exp (-1 / (.008 * _sr));
		if (_g < 0) _g = meta;
		for (int i = 0; i < n; i++) {
			_g += (meta - _g) * k;
			for (int c = 0; c < 2; c++) {
				const float x = in[c][i];
				out[c][i] = (float) (_sal[c][_i] * _g);
				_ent[c][SALTO + _i] = std::isfinite (x) ? x : 0;
			}
			if (++_i == SALTO) { _i = 0; trama (); }
		}
	}
	bool animado () const override { return false; }

	void pintar (Lienzo& l) override
	{
		chapa (l);
		corredera (l, UMBRAL, 34.5f, { "Threshold" }, "dB", 11, 0);
		corredera (l, VELOCIDAD, 96.3f, { "Speed" }, "Hz", 73, 0);
		corredera (l, MOV_CENTRO, 156.5f, { "CF", "Modulation" }, "%", 133, 0);
		corredera (l, MOV_ANCHO, 216.5f, { "BW", "Modulation" }, "%", 193, 0);
		corredera (l, BAJO, 441.4f, { "Low Level" }, "dB", 413.5f, 1 / 3.f, 58);
		corredera (l, ALTO, 577.6f, { "High Level" }, "dB", 549.5f, 1 / 3.f, 58);
		corredera (l, GANANCIA, 644.6f, { "Gain" }, "dB", 620, .5f);
		pomo (l, CENTRO, 287.8f, 156.7f, "Center Freq", "Hz");
		pomo (l, ANCHO, 367.8f, 156.7f, "Bandwidth", "Hz");
		pomo (l, SUPER, 509.8f, 50.7f, "Super Energy", "dB");
		pomo (l, SUB, 509.8f, 156.7f, "Sub Energy", "dB");
		pantalla (l);
	}

private:
	double _sr = 48000, _fase = -1, _g = -1;
	float _w[N], _ent[2][N], _sal[2][N];
	int _i = 0;
	std::vector<Complejo> _z;

	static double nivel (double d) { return d <= -100 ? 0 : db (d); }

	/** Una trama: entra sin ventana, sale con Hann y la mitad de solape. */
	void trama ()
	{
		for (int i = 0; i < N; i++) _z[i] = Complejo (_ent[0][i], _ent[1][i]);
		for (int c = 0; c < 2; c++) memmove (_ent[c], _ent[c] + SALTO, SALTO * sizeof (float));
		fft (_z, false);
		// triángulo de 0 a la mitad de la frecuencia de muestreo: sube el centro y ensancha por los dos lados
		if (_fase < 0) _fase = 1 - val (VELOCIDAD) * SALTO / _sr; // empieza a contar en la segunda
		const double t = (_fase < .5 ? 2 * _fase : 2 - 2 * _fase) * _sr / 2;
		_fase += val (VELOCIDAD) * SALTO / _sr;
		_fase -= std::floor (_fase);
		const double cf = val (CENTRO) + val (MOV_CENTRO) / 100 * t, m = val (ANCHO) / 2 + val (MOV_ANCHO) / 100 * t;
		const double g[4] = { nivel (val (BAJO)), nivel (val (SUB)), nivel (val (SUPER)), nivel (val (ALTO)) };
		const double u = std::pow (db (val (UMBRAL)) * N, 2);
		for (int k = 0; k <= N / 2; k++) {
			const int q = (N - k) % N;
			const double f = k * _sr / N;
			const Complejo a = _z[k], b = std::conj (_z[q]);
			Complejo x[2] = { (a + b) * .5, (a - b) * Complejo (0, -.5) };
			for (auto& v : x) v *= !k || f <= cf - m ? g[0] : f > cf + m ? g[3] : std::norm (v) >= u ? g[2] : g[1];
			_z[k] = x[0] + Complejo (0, 1) * x[1];
			if (q != k) _z[q] = std::conj (x[0]) + Complejo (0, 1) * std::conj (x[1]);
		}
		fft (_z, true);
		for (int c = 0; c < 2; c++) {
			memmove (_sal[c], _sal[c] + SALTO, SALTO * sizeof (float));
			memset (_sal[c] + SALTO, 0, SALTO * sizeof (float));
			for (int i = 0; i < N; i++) _sal[c][i] += (float) ((c ? _z[i].imag () : _z[i].real ()) * _w[i]);
		}
	}

	// ---- dibujo ----
	static void chapa (Lienzo& l)
	{
		auto h = [] (uint32_t c, float a = 1) { return Color::hex (c, a); };
		l.redondo (0, 0, 680, 213, 4.5f, Pintura::lineal (0, 0, 0, 213, { { 0, h (0xa5aebd) }, { .006f, h (0x8b94a3) }, { .014f, h (0x6c7888) }, { .038f, h (0x5e6e7f) }, { .078f, h (0x485366) }, { .97f, h (0x485366) }, { .986f, h (0x4e5565) }, { 1, h (0x3f4553) } }));
		l.linea (.8f, 5, .8f, 208, 1, Color (0, 0, 0, .16f));
		l.linea (679.2f, 5, 679.2f, 208, 1, Color (0, 0, 0, .16f));
		for (float x : { 66.f, 246.f, 408.5f, 610.f }) {
			l.rect (x - 1.4f, .8f, 1.6f, 211.4f, h (0x36435a, .85f));
			l.rect (x + .2f, .8f, 1.6f, 211.4f, h (0x6c7a90, .55f));
		}
	}
	static void rotulo (Lienzo& l, const char* t, float x, float y)
	{
		l.texto (t, x, y - .8f, 9.6f, Color (0, 0, 0, .35f), Centro, .25f);
		l.texto (t, x, y, 9.6f, Color::hex (0xa0a9ba), Centro, .4f);
	}
	void casilla (Lienzo& l, int i, float x, float y, float w, const char* unidad)
	{
		l.redondo (x, y, w, 13.4f, 1.4f, Pintura::lineal (0, y, 0, y + 13.4f, { { 0, Color::hex (0x181d2b) }, { .1f, Color::hex (0x4a5160) }, { .22f, Color::hex (0x2a2e3a) }, { .55f, Color::hex (0x242834) }, { .62f, Color::hex (0x1b1f2b) }, { 1, Color::hex (0x171b28) } }));
		l.marco (x, y, w, 13.4f, 1.4f, .7f, Color::hex (0x1b2230, .8f));
		l.rect (x + 1, y + 13.4f, w - 2, .8f, Color::hex (0x6b7587, .7f));
		std::string t = params ()[i].texto (val (i), false);
		if (val (i) > 0 && !strcmp (unidad, "dB") && t.find_first_not_of ("0.") != std::string::npos) t = "+" + t;
		l.texto (t + unidad, x + w / 2, y + 10.4f, 10.4f, Color::hex (0xa5dcf6), Centro, .22f);
	}
	void corredera (Lienzo& l, int i, float x, std::vector<const char*> t, const char* unidad, float caja, float marca, float w = 50)
	{
		const float n = (float) params ()[i].a_normal (val (i)), y = 154.1f - 100 * n, y0 = 48.6f, y1 = 160.2f;
		for (size_t k = 0; k < t.size (); k++) rotulo (l, t[k], x, 41.3f - 11 * (t.size () - 1 - k));
		for (float m : { 0.f, marca, 1.f }) {
			const float Y = 155.3f - 99.4f * (m == marca && marca > 0 && marca < .4f ? 2 / 3.f : m);
			l.rect (x + 4.6f, Y - 1.1f, 4.6f, 1, Color::hex (0x39455a, .8f));
			l.rect (x + 4.6f, Y - .1f, 4.6f, 1.1f, Color::hex (0x7a8696, .9f));
		}
		l.redondo (x - 4, y0, 8, y1 - y0, 1.5f, Pintura::lineal (x - 4, 0, x + 4, 0, { { 0, Color::hex (0x3d4757) }, { .18f, Color::hex (0x2c3440) }, { .4f, Color::hex (0x353d49) }, { .85f, Color::hex (0x323a46) }, { 1, Color::hex (0x434c5b) } }));
		l.rect (x - 3.8f, y0, 7.6f, 2.4f, Pintura::lineal (0, y0, 0, y0 + 2.4f, { { 0, Color::hex (0x141926) }, { 1, Color::hex (0x141926, 0) } }));
		l.rect (x - 3, y1 - .3f, 6, 1.6f, Color::hex (0x6b8090, .6f));
		if (n > .001f) {
			l.rect (x - 2.7f, y, 5.7f, y1 - y - .7f, Color::hex (0x9acfef));
			l.rect (x - 2.7f, y + 5.5f, 5.7f, 2.6f, Pintura::lineal (0, y + 5.5f, 0, y + 8.4f, { { 0, Color::hex (0x4a5e70) }, { 1, Color::hex (0x4a5e70, 0) } }));
		}
		// tirador: tres lomos claros
		l.redondo (x - 3.4f, y - 6, 6.8f, 12, 1, Color::hex (0x59606a));
		l.redondo (x - 3, y - 5.7f, 6, 11.3f, .8f, Pintura::lineal (0, y - 5.7f, 0, y + 5.6f, { { 0, Color::hex (0xc6cad1) }, { .25f, Color::hex (0xd6d4cf) }, { .4f, Color::hex (0xb6bcb5) }, { .47f, Color::hex (0x858f8a) }, { .53f, Color::hex (0x959f98) }, { .62f, Color::hex (0xcad2cc) }, { .75f, Color::hex (0xb6b4b8) }, { .9f, Color::hex (0xcac7ce) }, { 1, Color::hex (0xa9aab5) } }));
		casilla (l, i, caja - 2.5f, 166.8f, w, unidad);
		zonas.push_back ({ Zona::Vertical, i, x - 12, y0 - 4, 24, y1 - y0 + 8, 0, 100 });
	}
	void pomo (Lienzo& l, int i, float x, float y, const char* t, const char* unidad)
	{
		const float A0 = PI_F * 2 / 3, a = A0 + PI_F * 5 / 3 * (float) params ()[i].a_normal (val (i));
		rotulo (l, t, x, y - 35.2f);
		l.circulo (x, y + .3f, 26.9f, Pintura::lineal (0, y - 27, 0, y + 27, { { 0, Color::hex (0x1c2431) }, { .5f, Color::hex (0x5f6b7b) }, { 1, Color::hex (0xa7b0ba) } }));
		l.circulo (x, y, 26, Pintura::lineal (0, y - 26, 0, y + 26, { { 0, Color::hex (0x2b303e) }, { .08f, Color::hex (0x3b3e4a) }, { .45f, Color::hex (0x34343f) }, { .55f, Color::hex (0x21232f) }, { 1, Color::hex (0x20232e) } }));
		if (a > A0 + .01f) l.arco (x, y, 21.6f, A0, a, 7.4f, Pintura::lineal (0, y - 26, 0, y + 26, { { 0, Color::hex (0xa6d8f7) }, { .5f, Color::hex (0x8fc9f1) }, { 1, Color::hex (0x86c0ea) } }));
		l.circulo (x, y + .4f, 18.2f, Color::hex (0x222936));
		l.circulo (x, y, 17.4f, Pintura::lineal (0, y - 17.4f, 0, y + 17.4f, { { 0, Color::hex (0x9ca3af) }, { .1f, Color::hex (0x848c9a) }, { .35f, Color::hex (0x687484) }, { .53f, Color::hex (0x596575) }, { .6f, Color::hex (0x4a5767) }, { .85f, Color::hex (0x444f62) }, { 1, Color::hex (0x49546a) } }));
		const float px = x + 10.4f * std::cos (a), py = y + 10.4f * std::sin (a);
		l.redondo (px - 2.1f, py - 1.1f, 4.2f, 2.2f, 1, Color::hex (0x343c49));
		l.redondo (px - 1.9f, py + .5f, 3.8f, 1.2f, .6f, Color::hex (0xaab3bf, .85f));
		casilla (l, i, x - 27, y + 34.6f, 54, unidad);
		zonas.push_back ({ Zona::Perilla, i, x - 28, y - 28, 56, 56, 0, 200 });
	}
	/** Franja y niveles: de +20 dB arriba a −90 abajo; de 20 Hz a 20 kHz de lado a lado. */
	void pantalla (Lienzo& l)
	{
		const float X0 = 256.4f, X1 = 398.6f, Y0 = 11.3f, Y1 = 101.4f, dB = (Y1 - Y0) / 110;
		l.redondo (252.4f, 7.6f, 150.2f, 98.2f, 2, Color::hex (0x232d3b));
		l.redondo (X0 - 1, Y0 - 1, X1 - X0 + 2, Y1 - Y0 + 2, 3, Color::hex (0x282d39));
		l.rect (253.4f, 105.8f, 148.2f, .8f, Color::hex (0x6b7587, .6f));
		auto Y = [&] (double d) { return std::clamp (Y0 + (float) (20 - d) * dB - .7f, Y0, Y1); };
		const float c = X0 + (X1 - X0) * (float) params ()[CENTRO].a_normal (val (CENTRO)), m = (float) (val (ANCHO) / 20000) * (X1 - X0) + 1;
		const float a = std::clamp (c - m, X0, X1), b = std::clamp (c + m, X0, X1), u = Y (val (UMBRAL));
		auto lado = [&] (int i, float x, float w) {
			const float y = Y (val (i));
			if (w <= 0 || y >= Y1) return;
			// cinco verdes, más oscuros cuanto más abajo
			const uint32_t v[] = { 0x5bc5a1, 0x53b395, 0x438c79, 0x386f67, 0x325a59 };
			for (int k = 0; k < 5; k++) {
				const float p = k ? 25.2f + 16.4f * (k - 1) : Y0, q = k < 4 ? 25.2f + 16.4f * k : Y1, s = std::max (p, y);
				if (s < q) l.rect (x, s, w, q - s, Color::hex (v[k]));
			}
			l.rect (x, y, w, 1.3f, Color (1, 1, 1, .14f));
		};
		lado (BAJO, X0, a - X0);
		lado (ALTO, b, X1 - b);
		if (b > a) {
			const float r = std::clamp (u - 2 * dB * (float) val (SUPER), Y0, Y1 - 3.2f), s = std::clamp (u - dB * (float) val (SUB), Y0, Y1);
			auto listas = [&] (float d, float y, float h, Color fondo, Color raya) {
				if (h <= .3f) return;
				l.rect (a, y, b - a, h, fondo);
				for (float x = X0 + d; x < b; x += 6) if (x + 3.6f > a) l.rect (std::max (a, x), y, std::min (b, x + 3.6f) - std::max (a, x), h, raya);
			};
			listas (4, Y0, r - Y0, Color::hex (0x4a2629), Color::hex (0xcc4a3b));
			// donde se pisan, el azul aclara el rojo
			const float corte = std::max (s, r);
			listas (1.2f, corte, Y1 - corte, Color::hex (0x23374c), Color::hex (0x9ed0ee));
			if (r > s) listas (1.2f, s, r - s, Color::hex (0xc05a52, .75f), Color::hex (0xbfc8e4, .8f));
			l.rect (a, u - .6f, b - a, 1.3f, Color (1, 1, 1, .72f));
			for (float x : { c - m, c, c + m }) if (x >= X0 + .5f && x <= X1 - .5f) l.rect (x - .8f, Y0, 1.6f, Y1 - Y0, Color (1, 1, 1, .5f));
		}
		zonas.push_back ({ Zona::Plano, CENTRO, X0, Y0, X1 - X0, Y1 - Y0, 0, X1 - X0, UMBRAL, 90 });
	}
};

} // namespace

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Puerta> (); }
