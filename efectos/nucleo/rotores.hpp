// El mueble de dos rotores: bocina de agudos y tambor de graves que giran dentro de una caja.
// Las reflexiones son las de una fuente que da vueltas entre cuatro paredes: fuentes imagen a distancias que cambian con el giro.
#pragma once
#include "dsp.hpp"
#include "efecto.hpp"
#include <array>

namespace ol::rotores {

/** Rebote en una pared: unas pocas muestras de respuesta, dadas a 48 kHz y llevadas a la frecuencia que haya. */
class Pared {
public:
	void preparar (std::initializer_list<double> c, double r)
	{
		std::fill (_c, _c + 48, 0.f);
		int j = 0;
		for (double x : c) { const double p = j++ * r; const int i = (int) p; _c[i] += (float) (x * (1 - p + i)); _c[i + 1] += (float) (x * (p - i)); _n = i + 2; }
	}
	float ganancia () const { float s = 0; for (int i = 0; i < _n; i++) s += _c[i]; return s; }
	struct Memoria { float z[64] = {}; int i = 0; };
	float tic (Memoria& m, float x) const
	{
		m.i = (m.i - 1) & 63;
		m.z[m.i] = x;
		float y = 0;
		for (int k = 0; k < _n; k++) y += _c[k] * m.z[(m.i + k) & 63];
		return y;
	}
private:
	float _c[48] = {};
	int _n = 1;
};

/** Una toma: de qué señal sale, a qué distancia queda y cómo se mueve con el giro. */
struct Toma {
	int senal;
	float d, mic;       // muestras a 48 kHz; mic: cuánto la mueve abrir los micrófonos
	float ax, ay;       // vaivén con el coseno y el seno del giro
	float g, g2 = 0;    // nivel, y cuánto cambia dos veces por vuelta
	int directo = 0;    // 1: camino directo con deflector; 2: sin él
	float haz = 0;      // cuánto más se oye al apuntar hacia el micrófono
};

enum { ORDEN = 12, SENALES = 2 * ORDEN + 2 };

/** Un rotor con sus señales ya filtradas por cada número de rebotes, y las tomas de cada canal. */
struct Rotor {
	std::vector<Toma> tomas[2];
	Pared lado, frente, fondo;
	Pared::Memoria m[2 * ORDEN];
	float s[SENALES] = {};
	double giro = 0, vel = 0;

	void limpiar () { for (auto& x : m) x = {}; std::fill (s, s + SENALES, 0.f); }
	/** 0…ORDEN-1: rebotes en los lados. ORDEN…: pares frente-fondo, y con uno más de cada. */
	void rebota (float x)
	{
		s[0] = x;
		for (int i = 1; i < ORDEN; i++) s[i] = lado.tic (m[i], s[i - 1]);
		float b = x;
		for (int k = 0, j = ORDEN; k < 4; k++, j += 3) {
			s[j] = b;
			s[j + 1] = frente.tic (m[j], b);
			s[j + 2] = fondo.tic (m[j + 1], b);
			b = fondo.tic (m[j + 2 < 2 * ORDEN ? j + 2 : 0], s[j + 1]);
		}
	}
	/** La red de imágenes. x1, x2, p: lados; y1, y2, q: frente y fondo; gx, gy por canal. */
	void caja (double A, double x1, double x2, double p, double y1, double y2, double q, const double (&gx)[2], const double (&gy)[2], double g2, int signo)
	{
		for (int c = 0; c < 2; c++) {
			const float mic = c ? -1 : 1;
			auto mete = [&] (int s, double d, double m, double ax, double ay, double g, double h) { tomas[c].push_back ({ s, (float) d, (float) m, (float) ax, (float) ay, (float) g, (float) h }); };
			for (int k = -5; k <= 5; k++) {
				mete (2 * std::abs (k), x1 + p * k, mic, A, 0, gx[c], g2);
				const int n = k >= 0 ? 2 * k + 1 : -2 * k - 1;
				if (n < ORDEN) mete (n, x2 + p * k, -mic, A, 0, gx[c], g2);
			}
			for (int k = -3; k <= 3; k++) {
				mete (ORDEN + 3 * std::abs (k), y1 + q * k, 0, 0, signo * A, gy[c], -g2);
				mete (ORDEN + 3 * (k <= 0 ? -k : k - 1) + (k <= 0 ? 1 : 2), y2 + q * k, 0, 0, signo * A, gy[c], -g2);
			}
		}
	}
};

/** Salida donde cada toma deja su muestra adelantada en el tiempo que le falta por llegar. */
struct Anillo {
	std::vector<float> b;
	size_t m = 0, i = 0;
	void preparar (size_t max) { size_t n = 1; while (n < max + 8) n <<= 1; b.assign (n, 0.f); m = n - 1; i = 0; }
	void limpiar () { std::fill (b.begin (), b.end (), 0.f); }
	void deja (float d, float x) { const int k = (int) d; const float f = d - k; b[(i + k) & m] += x * (1 - f); b[(i + k + 1) & m] += x * f; }
	float saca () { const float x = b[i]; b[i] = 0; i = (i + 1) & m; return x; }
};

inline void reparte (Rotor& r, Anillo (&sal)[2], double C, double S, float mic, float escala)
{
	const float c = (float) C, s = (float) S, c2 = c * c - s * s;
	// El camino directo no se alarga al abrir los micrófonos: llega girado
	const float w = .9f * mic / 26.9f * PI_F / 2, cw = std::cos (w), sw = std::sin (w);
	for (int ch = 0; ch < 2; ch++)
		for (const Toma& t : r.tomas[ch]) {
			const float v = t.ax * c + t.ay * s;
			float g = t.g;
			if (t.directo) {
				const float u = -(c * cw + t.mic * s * sw);
				g *= t.directo == 1 ? .85f + u * (.418f + u * (-.435f + u * .167f)) : .49f + u * (1.42f + u * (-.497f + u * (-1.861f + u * 1.463f)));
			} else if (t.haz != 0) g *= 1 + t.g2 * c2 - t.haz * v / std::sqrt (t.ax * t.ax + t.ay * t.ay);
			else g *= 1 + t.g2 * c2;
			const float d = t.directo ? t.d + t.ax * (c * cw + t.mic * s * sw) : t.d + t.mic * mic + v;
			sal[ch].deja (std::max (0.f, (std::fabs (d) - .5f) * escala), g * r.s[t.senal]);
		}
}

} // namespace ol::rotores
