// Overdrive: transistor de efecto campo, 1,5·u − 0,5·u³ entre topes, con un polo de tono detrás.
#include "nucleo/sucio.hpp"
using namespace ol;

namespace {

double curva (double u) { u = std::clamp (u, -1., 1.); return u * (1.5 - .5 * u * u); }
double compensa (double d) { return d * -.62497; }
const Sucio DATOS = { { "Overdrive", "Fx|Distortion", { 0x4f4c4453, 0x4f766572, 0x64726976, 0x65000001 }, 551, 252, false }, 24, 2, 6, 980, 0, curva, compensa };

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Suciedad> (DATOS); }
