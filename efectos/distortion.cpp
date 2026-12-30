// Distortion: transistor asimétrico, (1 + u)² − 1 entre topes, con un polo de tono detrás.
#include "nucleo/sucio.hpp"
using namespace ol;

namespace {

double curva (double u) { return u <= -1 ? -1 : u >= .41421356 ? 1 : u * (2 + u); }
/** Compensación medida cada 6 dB; recta hasta 12 y casi plana desde 24. */
double compensa (double d)
{
	static const double T[] = { 0, -2.7211, -5.4426, -7.9575, -9.8333, -9.8798, -9.6 };
	if (d >= 36) return T[6];
	if (d <= 12) return d * -.45355;
	const int i = (int) (d / 6);
	const double t = d / 6 - i, a = T[i - 1], b = T[i], c = T[i + 1], e = i < 5 ? T[i + 2] : T[6];
	return b + .5 * t * (c - a + t * (2 * a - 5 * b + 4 * c - e + t * (3 * (b - c) + e - a)));
}
const Sucio DATOS = { { "Distortion", "Fx|Distortion", { 0x4f4c4453, 0x44697374, 0x6f727469, 0x6f6e0001 }, 551, 252, false }, 50, 1, 6, 980, 0, curva, compensa };

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Suciedad> (DATOS); }
