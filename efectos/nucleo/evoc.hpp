// Lo que comparten los dos EVOC 20: banco de filtros, oscilador lento y paso bajo de salida.
#pragma once
#include "dsp.hpp"
#include "efecto.hpp"

namespace ol {

/** Los compases y notas de la mitad izquierda de Rate; en el centro, parado; a la derecha, de 0,1 a 100 Hz.
    Cada mando tiene su rejilla: libres pasos de razón e^paso. */
struct Ritmo {
	enum { NOTAS = 35 };
	int libres;
	double paso, base = .1, tope = 100;
	int pasos () const { return NOTAS + 1 + libres; }
	/** Con tres cifras, como lo enseña. */
	double hz (int i) const
	{
		const double h = std::min (tope, base * std::exp (paso * (i - NOTAS - 1))), k = std::pow (10., std::floor (std::log10 (h) + 1e-9) - 2);
		return std::round (h / k) * k;
	}
	std::vector<const char*> nombres () const
	{
		static std::vector<std::unique_ptr<std::string>> guardados;
		std::vector<const char*> v = { "32 Bars", "28 Bars", "24 Bars", "20 Bars", "16 Bars", "12 Bars", "10 Bars", "8 Bars", "6 Bars", "5 Bars", "4 Bars", "3 Bars", "2 Bars", "1 Bar", "1/1d", "1/1", "1/1t", "1/2d", "1/2", "1/2t", "1/4d", "1/4", "1/4t", "1/8d", "1/8", "1/8t", "1/16d", "1/16", "1/16t", "1/32d", "1/32", "1/32t", "1/64d", "1/64", "1/64t", "DC" };
		for (int i = NOTAS + 1; i < pasos (); i++) {
			char b[24];
			const double h = hz (i);
			snprintf (b, sizeof b, "%.*fHz", h < 99.5 ? 2 : 0, (float) h);
			guardados.emplace_back (new std::string (b));
			v.push_back (guardados.back ()->c_str ());
		}
		return v;
	}
	/** Recorrido del mando: media vuelta para las notas y media para los Hz. */
	float giro (double i) const { return (float) (i <= NOTAS ? .5 * i / NOTAS : .5 + .5 * (i - NOTAS) / libres); }
	/** Negras que dura una vuelta. */
	static double negras (int i)
	{
		static const double compases[] = { 32, 28, 24, 20, 16, 12, 10, 8, 6, 5, 4, 3, 2, 1 };
		if (i < 14) return 4 * compases[i];
		const int k = i - 14;
		static const double tipo[] = { 1.5, 1, 2 / 3. };
		return 4 * std::pow (.5, k / 3) * tipo[k % 3];
	}
};

/** Oscilador lento con las siete formas; cambia cada TRAMO muestras y empieza arriba. */
struct Lento {
	enum { TRAMO = 16 };
	double fase = 0, dv = 0, a = 0, y = 0;
	uint32_t semilla = 0x2545f491;
	void limpiar () { *this = Lento {}; }
	double azar () { semilla ^= semilla << 13; semilla ^= semilla >> 17; semilla ^= semilla << 5; return semilla / 2147483648. - 1; }
	/** Al empezar cada bloque; faltan son las muestras que quedan para el próximo tic. */
	void pon (const Ritmo& r, int i, double sr, const Efecto& e, int faltan)
	{
		if (i < Ritmo::NOTAS) {
			const double t = Ritmo::negras (i), v = e.tempo.load () / 60 / sr;
			dv = v / t;
			if (e.suena.load ()) { const double p = (e.posicion.load () + faltan * v) / t; fase = p - std::floor (p); }
		} else dv = i == Ritmo::NOTAS ? 0 : r.hz (i) / sr;
	}
	double tic (int onda)
	{
		const double p = std::max (0., fase - 1e-6);
		double v = 0;
		switch (onda) {
		case 0: v = p < .5 ? 1 - 4 * p : 4 * p - 3; break;
		case 1: v = 1 - 2 * p; break;
		case 2: v = 2 * p - 1; break;
		case 3: case 4: v = y += ((p < .5 ? 1 : onda == 3 ? 0 : -1) - y) * std::min (1., 426.6 * TRAMO * dv); break; // flancos redondeados
		case 5: v = a; break;
		default: v = y += (a - y) * std::min (1., 2.302585 * TRAMO * dv); break; // se acerca al azar siguiente
		}
		fase += TRAMO * dv;
		if (fase > 1 + 1e-6) { fase -= std::floor (fase); a = azar (); }
		return v;
	}
};

/** Ancho relativo de cada banda según lo separadas que estén (logaritmo del cociente de centros). */
inline double ancho_banda (double l)
{
	static const double T[][2] = {
		{ .09749, .064429 }, { .197114, .130667 }, { .346574, .231797 }, { .498108, .337999 }, { .599474, .412636 }, { .693147, .485107 }, { .804719, .577912 }, { .866434, .633548 },
		{ .951666, .717938 }, { 1.001833, .773613 }, { 1.031784, .80997 }, { 1.062124, .850105 }, { 1.088464, .888655 }, { 1.12296, .947366 }, { 1.138469, .978698 }, { 1.151293, 1.00839 }, { 1.167457, 1.05512 } };
	constexpr int N = sizeof T / sizeof *T;
	auto g = [] (int i) { const double q = T[i][1] * T[i][1]; return (q - .44 * q * q) / (T[i][0] * T[i][0]); }; // casi recta frente a l²
	// a partir de aquí cambia de rama: bandas muy separadas
	static const double U[][2] = { { 1.167457, 1.05512 }, { 1.1991, 1.18287 }, { 1.2822, 1.24698 }, { 1.3193, 1.2749 }, { 1.3537, 1.30064 }, { 1.3856, 1.32451 }, { 1.4158, 1.34673 }, { 1.4443, 1.36755 }, { 1.4712, 1.38712 }, { 1.4972, 1.40516 } };
	if (l > U[0][0]) {
		int j = 0;
		while (j + 2 < 10 && l > U[j + 1][0]) j++;
		return std::min (1.45, U[j][1] + (U[j + 1][1] - U[j][1]) * (l - U[j][0]) / (U[j + 1][0] - U[j][0]));
	}
	const double x = l * l;
	if (l <= T[0][0]) return .6605 * l * (1 + .11 * x);
	int i = 0;
	while (i + 2 < N && l > T[i + 1][0]) i++;
	const double a = T[i][0] * T[i][0], b = T[i + 1][0] * T[i + 1][0], t = (x - a) / (b - a);
	const double q = (g (i) * (1 - t) + g (i + 1) * t) * x;
	return std::sqrt ((1 - std::sqrt (std::max (0., 1 - 1.76 * q))) / .88);
}

/** Filtro de estado variable de Chamberlin. */
struct Estado {
	double f = 0, q = 1;
	void pon (double fc, double q_, double sr)
	{
		q = q_;
		f = std::min (2 * std::sin (PI * std::min (fc / sr, .5)), 1.7 - .85 * q + .1761 * q * q); // tope para que no se dispare
	}
	enum { BANDA, BAJO, ALTO };
	double tic (double x, double* m, int cual) const
	{
		const double h = x - m[0] - q * m[1];
		m[1] += f * h;
		m[0] += f * m[1];
		return cual == BANDA ? m[1] : cual == BAJO ? m[0] : h;
	}
};

/** Una banda: uno o dos filtros. Con dos, los centros se separan y el pico baja con la resonancia. */
struct Banda {
	Estado e[2];
	double g[2] = { 1, 1 };
	int tipo = Estado::BANDA;
	bool dos = false;
	void pon (double fc, double ancho, double reso, int tipo_, bool dos_, double sr)
	{
		tipo = tipo_; dos = dos_;
		const double q = tipo == Estado::BANDA ? std::clamp (ancho / reso, .01, 1.4) : 1.4, a = 1 - ancho / 2;
		if (dos) { e[0].pon (std::max (20., fc * a), q, sr); e[1].pon (std::max (20., fc / a), q, sr); }
		else e[0].pon (fc, q, sr);
		g[0] = tipo == Estado::BANDA ? q * reso : 1; // el pico vale la resonancia
		g[1] = tipo == Estado::BANDA ? q * 10 : 1;
	}
	double tic (double x, double* m) const
	{
		double y = e[0].tic (x * g[0], m, tipo);
		return dos ? e[1].tic (y * g[1], m + 2, tipo) : y;
	}
};

/** Paso bajo de Butterworth de cuatro polos a 10 kHz. */
struct Remate {
	double b[2] = {}, a1[2] = {}, a2[2] = {}, m[2][2][2] = {};
	void preparar (double sr)
	{
		const double k = std::tan (PI * std::min (10000., sr * .45) / sr);
		static const double Q[] = { 1.3065629648763766, .5411961001461969 };
		for (int i = 0; i < 2; i++) { const double d = 1 + k / Q[i] + k * k; b[i] = k * k / d; a1[i] = 2 * (k * k - 1) / d; a2[i] = (1 - k / Q[i] + k * k) / d; }
		limpiar ();
	}
	void limpiar () { memset (m, 0, sizeof m); }
	double tic (double x, int c)
	{
		for (int i = 0; i < 2; i++) {
			double* z = m[c][i];
			const double y = b[i] * x + z[0];
			z[0] = 2 * b[i] * x - a1[i] * y + z[1];
			z[1] = b[i] * x - a2[i] * y;
			x = y;
		}
		return x;
	}
};

/** Onda triangular entre −1 y 1; vale 0 y sube en p = 0. */
inline double triangulo (double p)
{
	p -= std::floor (p);
	return p < .25 ? 4 * p : p < .75 ? 2 - 4 * p : 4 * p - 4;
}

} // namespace ol
