// Noise Gate: puerta y ducker con histéresis, espera y anticipación.
#include "nucleo/piezas.hpp"
using namespace ol;

namespace {

/** Dos polos iguales con -3 dB en total en la frecuencia de corte. */
struct Doble {
	double a = 0, z[2][2] = {};
	void pon (bool alto, double f, double sr)
	{
		const double c = std::sqrt (std::sqrt (2.) - 1), t = std::tan (PI * std::min (f, sr * .499) / sr), k = alto ? t * c : t / c;
		a = k / (1 + k);
	}
	double bajo (double x, int c)
	{
		for (double& s : z[c]) { const double v = (x - s) * a; x = v + s; s = x + v; }
		return x;
	}
	double alto (double x, int c)
	{
		for (double& s : z[c]) { const double v = (x - s) * a, y = v + s; s = y + v; x -= y; }
		return x;
	}
	void limpiar () { z[0][0] = z[0][1] = z[1][0] = z[1][1] = 0; }
};

enum { MODO, UMBRAL, REDUC, ATAQUE, ESPERA, SOLTAR, HIST, ANTES, FILTRO, CLASE, AGUDOS, GRAVES, OIR };

class NoiseGate final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Noise Gate", "Fx|Dynamics", { 0x4f4c4551, 0x4e6f6973, 0x65476174, 0x65000001 }, 772, 252, true };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Mode", "", 0, 1, 0, Escala::Pasos, 0, { "Gate", "Ducker" } },
			{ "Threshold", "dB", -100, 0, -50, Escala::Lineal, 0 },
			{ "Reduction", "dB", -100, 0, -100, Escala::Lineal, 0 },
			{ "Attack", "ms", 0, 100, 3, Escala::Lineal, 0 },
			{ "Hold", "ms", 0, 1000, 40, Escala::Lineal, 0 },
			{ "Release", "ms", 0, 10000, 10, Escala::Lineal, 1, {}, 2.2 },
			{ "Hysteresis", "dB", -20, 0, -3, Escala::Lineal, 1 },
			{ "Lookahead", "ms", 0, 20, 0, Escala::Lineal, 1 },
			{ "Side Chain Filter", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Characteristics", "", 0, 1, 0, Escala::Pasos, 0, { "Bandpass", "Bandstop" } },
			{ "High Cutoff", "Hz", 20, 20000, 20000, Escala::Log, 0 },
			{ "Low Cutoff", "Hz", 20, 20000, 20, Escala::Log, 0 },
			{ "Monitor", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; _cola.assign (2 * ((size_t) (sr * .02) + 2), 0); limpiar (); }
	void limpiar () override
	{
		std::fill (_cola.begin (), _cola.end (), 0.f);
		_g1.limpiar (); _g2.limpiar ();
		_env = _g = 0; _abierta = false; _resta = 0; _w = 0;
	}
	int latencia () const override { return (int) std::lround (val (ANTES) * .001 * _sr); }
	void procesar (const float* const* in, float* const* out, const float* const* lado, int n) override
	{
		const double suelo = db (val (REDUC)), abre = db (val (UMBRAL)), cierra = abre * db (val (HIST));
		const double sube = val (ATAQUE) > 0 ? 1 / (val (ATAQUE) * .001 * _sr) : 1;
		const double baja = val (SOLTAR) > 0 ? std::exp (-std::log (10.) / (val (SOLTAR) * .001 * _sr)) : 0;
		const double cae = std::exp (-96 / _sr); // el detector cae con una constante de 10,4 ms
		const int espera = (int) std::lround (val (ESPERA) * .001 * _sr), N = (int) _cola.size () / 2, L = std::min (latencia (), N - 1);
		const bool ducker = val (MODO) > .5, filtro = val (FILTRO) > .5, tapa = val (CLASE) > .5, oir = val (OIR) > .5;
		if (filtro) {
			_g1.pon (!tapa, val (GRAVES), _sr);
			_g2.pon (tapa, val (AGUDOS), _sr);
		}
		const float* const* k = lado ? lado : in;
		for (int i = 0; i < n; i++) {
			double s[2] = { k[0][i], k[1][i] };
			if (filtro) { // el filtro trabaja en mono
				const double m = (s[0] + s[1]) / 2;
				s[0] = s[1] = tapa ? _g1.bajo (m, 0) - _g2.alto (m, 0) : _g2.bajo (_g1.alto (m, 0), 0);
			}
			const double x = std::max (std::fabs (s[0]), std::fabs (s[1]));
			_env = std::max (x, x + (_env - x) * cae);
			if (_env > abre * 1.00001) _abierta = true;
			else if (_env < cierra) _abierta = false;
			if (_abierta) _resta = espera;
			else if (_resta > 0) _resta--;
			if (_abierta) _g = std::min (1., _g + sube);
			else if (!_resta) _g *= baja;
			const double g = ducker ? 1 - (1 - suelo) * _g : suelo + (1 - suelo) * _g;
			for (int c = 0; c < 2; c++) {
				_cola[2 * _w + c] = in[c][i];
				const float y = _cola[2 * ((_w + N - L) % N) + c];
				out[c][i] = (float) (oir ? s[c] : y * g);
			}
			_w = (_w + 1) % N;
		}
		_luz.store (_abierta || _resta > 0, std::memory_order_relaxed);
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 0, 0, 772, 252);
		for (float x : { 236.5f, 545.f }) { l.rect (x, 14, .8f, 212, Color (0, 0, 0, .25f)); l.rect (x + .8f, 14, .8f, 212, Color (1, 1, 1, .05f)); }
		segmentos (*this, l, MODO, 67, 12, 105, 20, 11.9f, { { "Gate", 0 }, { "Ducker", 1 } });
		perilla (*this, l, UMBRAL, { 65, 122, 32, "Threshold", "-100", "0" });
		perilla (*this, l, REDUC, { 174, 122, 32, "Reduction", "-100", "0" });
		deslizador (*this, l, HIST, "Hysteresis", 35, 214, 152);
		const bool si = _luz.load (std::memory_order_relaxed);
		luz (l, "Open", 367, 23, si);
		luz (l, "Close", 430, 23, !si);
		perilla (*this, l, ATAQUE, { 298, 115, 25, "Attack", "0", "100" });
		perilla (*this, l, ESPERA, { 392, 115, 25, "Hold", "0", "1 k" });
		perilla (*this, l, SOLTAR, { 486, 115, 25, "Release", "0", "10 k" });
		deslizador (*this, l, ANTES, "Lookahead", 315, 214, 152);
		l.texto ("Characteristics", 627, 62, 11.9f, GRIS, Centro);
		menu (*this, l, CLASE, 627, 79);
		l.texto ("Monitor", 727, 62, 11.9f, GRIS, Centro);
		si_no (*this, l, OIR, 726, 79);
		const float k = val (FILTRO) > .5 ? 1 : .5f;
		deslizador (*this, l, AGUDOS, "High Cutoff", 589, 152, 153, k);
		deslizador (*this, l, GRAVES, "Low Cutoff", 589, 215, 153, k, false);
		const Color u = Color::hex (0x8b98a8, .7f);
		l.trazar ({ { 580, 152 }, { 570, 152 }, { 570, 172 } }, 1, u);
		l.trazar ({ { 570, 195 }, { 570, 215 }, { 580, 215 } }, 1, u);
		const Color c = k == 1 ? VERDE : Color::hex (0xaeb9c4);
		l.arco (570, 184, 5.5f, -PI_F * .3f, PI_F * 1.3f, 1.4f, c);
		l.linea (570, 176.5f, 570, 183, 1.4f, c);
		zonas.push_back ({ Zona::Boton, FILTRO, 560, 174, 20, 20 });
	}

private:
	double _sr = 48000, _env = 0, _g = 0;
	bool _abierta = false;
	int _resta = 0, _w = 0;
	std::vector<float> _cola;
	Doble _g1, _g2;
	std::atomic<bool> _luz { false };

	static void luz (Lienzo& l, const char* t, float x, float y, bool si)
	{
		l.texto (t, x, y + 4, 11.9f, GRIS, Der);
		if (si) l.circulo (x + 8, y, 7, Pintura::radial (x + 8, y, 7, { { 0, VERDE.alfa (.45f) }, { 1, VERDE.alfa (0) } }));
		l.circulo (x + 8, y, 3.4f, si ? VERDE : Color::hex (0x141c29));
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<NoiseGate> (); }
