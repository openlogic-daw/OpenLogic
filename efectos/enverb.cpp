// EnVerb: reverberación con envolvente. Hasta siete bucles de distinto largo reparten la envolvente
// en el tiempo y cuatro difusores los mezclan.
#include "nucleo/ecos_vista.hpp"
using namespace ol;

namespace {

enum { DIRECTO, PREVIO, ATAQUE, CAIDA, SOSTIENE, MANTIENE, SUELTA, DENSIDAD, AMPLITUD, ALTO, CRUCE, GRAVE, SECO, ECO };
constexpr int BUCLES = 7;
/** Orden en que entran los bucles al subir la densidad, y su largo a 48 kHz. */
constexpr int BUCLE[BUCLES] = { 882, 1279, 1075, 1509, 1634, 1193, 978 };
constexpr double DIFUSOR[2][4] = { { 48, 280.8, 446, 945.6 }, { 48, 285.4, 444, 912 } };
constexpr double VUELTA = .984375; // lo que pierde cada bucle por vuelta

class EnVerb final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "EnVerb", "Fx|Reverb", { 0x4f4c456e, 0x56657262, 0x20202020, 0x20200001 }, 772, 501, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Dry Signal Delay", "ms", 0, 5000, 0, Escala::Lineal, 0 },
			{ "Predelay", "ms", 10, 1000, 10, Escala::Lineal, 0 },
			{ "Attack", "ms", 10, 1000, 10, Escala::Lineal, 0 },
			{ "Decay", "ms", 10, 1000, 10, Escala::Lineal, 0 },
			{ "Sustain", "%", 0, 100, 100, Escala::Lineal, 0 },
			{ "Hold", "ms", 10, 1000, 10, Escala::Lineal, 0 },
			{ "Release", "ms", 10, 1000, 20, Escala::Lineal, 0 },
			{ "Density", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Spread", "%", 0, 200, 100, Escala::Lineal, 0 },
			{ "High Cut", "Hz", 1000, 12000, 5000, Escala::Log, 0 },
			{ "Crossover", "Hz", 100, 1000, 500, Escala::Log, 0 },
			{ "Low Freq Level", "dB", -100, 12, 0, Escala::Lineal, 1, {}, 1, graves () },
			{ "Dry", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Wet", "%", 0, 100, 50, Escala::Lineal, 0 },
		};
		return p;
	}
	int latencia () const override { return (int) std::round (val (DIRECTO) * .001 * _sr); } // el directo se retrasa: el programa anfitrión lo compensa
	double cola () const override { return 6; }
	bool animado () const override { return false; }
	void preparar (double sr) override
	{
		_sr = sr;
		size_t n = 1;
		while (n < 5.2 * sr + 4096) n <<= 1;
		_m = n - 1;
		for (auto& c : _c) {
			c.x.assign (n, 0.f);
			for (auto& d : c.dif) d.assign ((size_t) (.032 * sr) + 16, 0.f);
		}
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& c : _c) {
			std::fill (c.x.begin (), c.x.end (), 0.f);
			for (auto& d : c.dif) std::fill (d.begin (), d.end (), 0.f);
			for (int& q : c.q) q = 0;
			for (double& z : c.z) z = 0;
		}
		_p = 0;
		_mezcla = 1;
		for (double& v : _clave) v = -1e9;
		tomas ();
		_viejas = _tomas;
		_seco = val (SECO) / 100;
		_eco = val (ECO) / 100;
	}
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		auto polo = [&] (double f) { const double t = std::tan (PI * std::min (f / _sr, .49)) / .6436; return std::fabs ((1 - t) / (1 + t)); };
		const double pa = polo (val (ALTO)), ga = (1 - pa) / 2, t = std::tan (PI * val (CRUCE) / _sr), ph = (1 - .6436 * t) / (1 + .6436 * t), pg = (1 - t / .6436) / (1 + t / .6436);
		const double nivel = val (GRAVE) <= -99.5 ? 0 : db (val (GRAVE)), seco = val (SECO) / 100, eco = val (ECO) / 100, k = 1 - std::exp (-1 / (.01 * _sr));
		const size_t directo = (size_t) std::round (val (DIRECTO) * .001 * _sr);
		int largo[2][4];
		for (int c = 0; c < 2; c++) for (int q = 0; q < 4; q++) largo[c][q] = std::max (1, (int) (DIFUSOR[c][q] * (.5 + val (AMPLITUD) / 200) * _sr / 48000));
		if (_mezcla >= 1 && cambia ()) { _viejas.swap (_tomas); tomas (); _mezcla = 0; }
		for (int a = 0; a < n; a += TROZO) {
			const int b = std::min (TROZO, n - a);
			float s[2][TROZO], v[2][TROZO];
			for (int c = 0; c < 2; c++) for (int i = 0; i < b; i++) _c[c].x[(_p + i) & _m] = in[c][a + i];
			for (int c = 0; c < 2; c++) {
				suma (_c[c].x, _tomas, s[c], b);
				if (_mezcla < 1) suma (_c[c].x, _viejas, v[c], b);
			}
			if (_mezcla < 1) for (int i = 0; i < b; i++) {
				_mezcla = std::min (1., _mezcla + 1 / (.03 * _sr));
				for (int c = 0; c < 2; c++) s[c][i] = (float) (v[c][i] + _mezcla * (s[c][i] - v[c][i]));
			}
			for (int i = 0; i < b; i++) {
				_seco += k * (seco - _seco);
				_eco += k * (eco - _eco);
				for (int c = 0; c < 2; c++) {
					Canal& h = _c[c];
					double x = s[c][i];
					// dos polos iguales por lado: agudos de la banda alta, y la banda grave con su nivel
					auto dos = [] (double e, double p, double g, double signo, double* z) {
						for (int q = 0; q < 2; q++) { const double w = g * e + z[q]; z[q] = signo * g * e + p * w; e = w; }
						return e;
					};
					x = dos (x, pa, ga, 1, h.z);
					const double gr = dos (x, pg, (1 - pg) / 2, 1, h.z + 2);
					x = dos (x, ph, (1 + ph) / 2, -1, h.z + 4) - nivel * gr;
					for (int q = 0; q < 4; q++) {
						if (h.q[q] >= largo[c][q]) h.q[q] = 0;
						float& celda = h.dif[q][h.q[q]++];
						const double w = celda, u = x + .7 * w;
						celda = (float) u;
						x = w - .7 * u;
					}
					out[c][a + i] = (float) (_seco * h.x[(_p + i - directo) & _m] + _eco * x);
				}
			}
			_p += b;
		}
	}
	void pintar (Lienzo& l) override
	{
		l.rect (0, 0, 772, 288, Color::hex (0x161e29));
		l.rect (0, 0, 772, 288, Pintura::funcion ([] (float x, float y) {
			const float d = std::min (std::min (x, 772 - x), std::min (y, 288 - y));
			return Color (.03f, .05f, .08f, .55f * std::max (0.f, 1 - d / 16));
		}));
		grafica (l);
		auto dato = [&] (int i, const char* t, float x, float y, float fin, Color c) {
			const std::string titulo = std::string (t) + ": ";
			const float a = l.ancho (titulo, 11.2f);
			l.texto (titulo, x, y, 11.2f, Color::hex (0x6f7b87));
			l.texto (params ()[i].texto (val (i)), x + a, y, 11.2f, c);
			zonas.push_back ({ Zona::Vertical, i, x, y - 12, fin - x, 16, 0, 300 });
		};
		dato (ATAQUE, "Attack", 9, 16.5f, 110, VERDE);
		dato (CAIDA, "Decay", 231.5f, 16.5f, 330, VERDE);
		dato (SOSTIENE, "Sustain", 458.5f, 16.5f, 550, VERDE);
		dato (SUELTA, "Release", 671, 16.5f, 768, VERDE);
		dato (DIRECTO, "Dry Signal Delay", 8, 280.5f, 150, CELESTE);
		dato (PREVIO, "Predelay", 341, 280.5f, 440, VERDE);
		dato (MANTIENE, "Hold", 687, 280.5f, 768, VERDE);

		l.rect (0, 288, 772, 213, Pintura::lineal (0, 288, 0, 501, { { 0, Color::hex (0x2b3b53) }, { .5f, Color::hex (0x26344a) }, { 1, Color::hex (0x212c40) } }));
		raya (l, 583, 300, 1, 190);
		titular (l, "REVERBERATOR", 292.5f, 316);
		perilla (*this, l, DENSIDAD, { 63.0f, 415, 25, "Density", "", "", 14.5f, 1, 0, nullptr, nullptr, .78f, 2.2f });
		perilla (*this, l, AMPLITUD, { 175.0f, 415, 25, "Spread", "0", "200", 14.5f, 1, 0, nullptr, nullptr, .78f, 2.2f });
		perilla (*this, l, ALTO, { 287.5f, 415, 25, "High Cut", "1 k", "12 k", 14.5f, 1, 0, nullptr, nullptr, .78f, 2.2f });
		perilla (*this, l, CRUCE, { 400.0f, 415, 25, "Crossover", "100", "1 k", 14.5f, 1, 0, nullptr, nullptr, .78f, 2.2f });
		perilla (*this, l, GRAVE, { 513.0f, 415, 25, "Low Freq Level", "-100", "12", 14.5f, 1, 0, nullptr, nullptr, .78f, 2.2f });
		l.texto ("0", 547, 415, 8.7f, GRIS, Centro);
		barra (*this, l, SECO, "Dry", 648.5f, 347.5f, 474);
		barra (*this, l, ECO, "Wet", 708.5f, 347.5f, 474);
	}

private:
	/** El recorrido de Low Freq Level: de -100 a -20 dB deprisa y de ahí a 12 despacio. */
	static std::vector<double> graves ()
	{
		std::vector<double> v;
		for (int i = 0; i <= 51; i++) v.push_back (i <= 20 ? -100 + 4. * i : -20 + 32. * (i - 20) / 31);
		return v;
	}
	/** La envolvente, con puntos que se arrastran. Abarca 1,25, 2,5 o 5 segundos según lo que dure. */
	void grafica (Lienzo& l)
	{
		const float X0 = 18.5f, W = 735, Y0 = 252.5f, Y1 = 50.5f;
		const double total = val (PREVIO) + val (ATAQUE) + val (CAIDA) + val (MANTIENE) + val (SUELTA), t = std::max (total, val (DIRECTO));
		const double abarca = t <= 1250 ? 1250 : t <= 2500 ? 2500 : 5000;
		const float e = (float) (W / abarca);
		const double paso = abarca > 2500 ? 200 : 100;
		for (int i = 1; i * paso <= abarca + 1; i++) {
			const bool fuerte = std::fmod (i * paso, 1000) == 0;
			l.rect (X0 + (float) (i * paso) * e - .5f, 42, fuerte ? 1.f : .8f, 213, Color::hex (fuerte ? 0x2c3640 : 0x1f2731));
		}
		const float xs = X0 + (float) val (DIRECTO) * e;
		l.rect (xs - .5f, 42, 1, 220, CELESTE.alfa (.42f));
		const float ys = Y0 + (Y1 - Y0) * (float) val (SOSTIENE) / 100;
		float x[6] = { X0 }, y[6] = { Y0, Y0, Y1, ys, ys, Y0 };
		const int mando[5] = { PREVIO, ATAQUE, CAIDA, MANTIENE, SUELTA };
		std::vector<Punto> p = { { x[0], y[0] } };
		for (int i = 0; i < 5; i++) {
			x[i + 1] = x[i] + (float) val (mando[i]) * e;
			p.push_back ({ x[i + 1], y[i + 1] });
		}
		l.trazar (p, 1.1f, VERDE.alfa (.8f));
		auto zona = [&] (int i, float X, float Y) {
			const Param& q = params ()[i];
			Zona z = { Zona::Horizontal, i, X - 7, Y - 7, 14, 14, 0, (float) (q.max - q.min) * e };
			if (i == CAIDA || i == MANTIENE) { z.tipo = Zona::Plano; z.param2 = SOSTIENE; z.recorrido2 = Y0 - Y1; }
			zonas.push_back (z);
		};
		for (int i = 1; i <= 5; i++) {
			l.circulo (x[i], y[i], 3, VERDE);
			zona (mando[i - 1], x[i], y[i]);
		}
		l.circulo (xs, 262.5f, 3, CELESTE);
		zona (DIRECTO, xs, 262.5f);
	}
	static constexpr int TROZO = 64;
	struct Canal { std::vector<float> x, dif[4]; int q[4] = {}; double z[6] = {}; } _c[2];
	struct Toma { int d; float g; };
	std::vector<Toma> _tomas, _viejas;
	double _clave[7] = {}, _sr = 48000, _mezcla = 1, _seco = .5, _eco = .5;
	size_t _m = 0, _p = 0;

	bool cambia () const { for (int i = 0; i < 7; i++) if (_clave[i] != val (PREVIO + i)) return true; return false; }
	/** Las cuatro rectas de la envolvente, a pasos de una vuelta de cada bucle. */
	void tomas ()
	{
		for (int i = 0; i < 7; i++) _clave[i] = val (PREVIO + i);
		_tomas.clear ();
		const int bucles = 1 + (int) (val (DENSIDAD) / 100 * (BUCLES - 1) + 1e-6);
		const double e = _sr / 48000, g0 = GANANCIA / std::sqrt ((double) bucles), sos = val (SOSTIENE) / 100;
		for (int b = 0; b < bucles; b++) {
			const double largo = std::round (BUCLE[b] * e);
			double d = std::round (val (PREVIO) * .001 * _sr) + largo + 1;
			auto pasos = [&] (int i) { return std::max (1, (int) (val (i) * .001 * _sr / largo)); };
			auto recta = [&] (double a, double z, int n, int desde) {
				for (int j = desde; j <= n; j++) {
					const double x = (double) j / n, v = a * (1 - x) * std::pow (VUELTA, j) + z * x * std::pow (VUELTA, j - n);
					if (v > 1e-6) _tomas.push_back ({ (int) d, (float) (g0 * v) });
					d += largo;
				}
			};
			recta (0, 1, pasos (ATAQUE) + 1, 1);
			recta (1, sos, pasos (CAIDA), 1);
			recta (sos, sos, pasos (MANTIENE), 1);
			recta (sos, 0, pasos (SUELTA), 1);
		}
	}
	static constexpr double GANANCIA = -1;
	void suma (const std::vector<float>& x, const std::vector<Toma>& ts, float* y, int n) const
	{
		std::fill (y, y + n, 0.f);
		for (const Toma& t : ts) {
			const size_t a = (_p - t.d) & _m;
			if (a + n <= _m + 1) { const float* q = &x[a]; for (int i = 0; i < n; i++) y[i] += t.g * q[i]; }
			else for (int i = 0; i < n; i++) y[i] += t.g * x[(a + i) & _m];
		}
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<EnVerb> (); }
