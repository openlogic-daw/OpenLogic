// SilverVerb: reverberación de cuatro difusores en serie dentro de un lazo con filtros.
#include "nucleo/ecos_vista.hpp"
using namespace ol;

namespace {

enum { PREVIO, REFLEJO, TAMANO, DENSIDAD, BAJO, ALTO, MODULA, RITMO, FASE, INTENSIDAD, SECO, ECO };

class SilverVerb final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "SilverVerb", "Fx|Reverb", { 0x4f4c5369, 0x6c766572, 0x56657262, 0x20200001 }, 772, 250, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Predelay", "ms", 0, 200, 20, Escala::Lineal, 0, {}, 1.26 },
			{ "Reflectivity", "%", 0, 100, 20, Escala::Lineal, 0 },
			{ "Size", "", 10, 200, 100, Escala::Lineal, 0 },
			{ "Density/Time", "%", 0, 100, 100, Escala::Lineal, 0 },
			{ "Low Cut", "Hz", 20, 6000, 390, Escala::Log, 0 },
			{ "High Cut", "Hz", 1200, 12000, 6000, Escala::Log, 0 },
			{ "Modulation", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Rate", "Hz", .1, 100, 1, Escala::Log, 2 },
			{ "Phase", "°", -180, 180, 0, Escala::Lineal, 0 },
			{ "Intensity", "", 0, 1, 0, Escala::Lineal, 2 },
			{ "Dry", "%", 0, 100, 80, Escala::Lineal, 0 },
			{ "Wet", "%", 0, 100, 20, Escala::Lineal, 0 },
		};
		return p;
	}
	double cola () const override { return 20; }
	bool animado () const override { return false; }
	void preparar (double sr) override
	{
		_sr = sr;
		for (auto& c : _c) {
			c.previo.assign ((size_t) (.23 * sr) + 64, 0.f);
			for (auto& d : c.dif) d.assign ((size_t) (.21 * sr) + 64, 0.f);
		}
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& c : _c) {
			std::fill (c.previo.begin (), c.previo.end (), 0.f);
			for (auto& d : c.dif) std::fill (d.begin (), d.end (), 0.f);
			c.p = 0;
			for (int& q : c.q) q = 0;
			c.grave = c.agudo = c.vuelta = 0;
		}
		_fase = 0;
		_seco = val (SECO) / 100;
		_eco = val (ECO) / 100;
		_int = val (MODULA) > .5 ? val (INTENSIDAD) : 0;
	}
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		auto polo = [&] (double f) { const double t = std::tan (PI * std::min (f / _sr, .49)); return t / (1 + t); };
		const double a = polo (val (ALTO)), b = polo (val (BAJO)), refl = val (REFLEJO) / 100, g = .7 * val (DENSIDAD) / 100, paso = val (RITMO) / _sr;
		const double k = 1 - std::exp (-1 / (.01 * _sr)), seco = val (SECO) / 100, eco = val (ECO) / 100, inten = val (MODULA) > .5 ? val (INTENSIDAD) : 0, ancho = 200 * _sr / 48000;
		int largo[2][4], espera[2];
		for (int c = 0; c < 2; c++) {
			// el tamaño da el recorrido total, que se reparte entre los cuatro difusores; el derecho es un 1 % más largo
			static constexpr double PARTE[4] = { .078565, .239966, .269735, .4 };
			const double total = .0025 * std::round (val (TAMANO)) * _sr * (c ? 1.01 : 1);
			int suma = 0;
			for (int q = 0; q < 4; q++) suma += largo[c][q] = (int) std::ceil (PARTE[q] * total - 1e-6);
			espera[c] = std::max (1, (int) (total + 1e-6) - suma + (int) (std::round (val (PREVIO)) * .001 * _sr));
		}
		for (int i = 0; i < n; i++) {
			_seco += k * (seco - _seco);
			_eco += k * (eco - _eco);
			_int += k * (inten - _int);
			for (int c = 0; c < 2; c++) {
				Canal& h = _c[c];
				const int m = (int) h.previo.size ();
				h.previo[h.p] = (float) (in[c][i] + refl * h.vuelta);
				double f = _fase - paso * espera[c] + (c ? val (FASE) / 360 : 0); // el vaivén va delante de la espera
				f -= std::floor (f);
				const double d = espera[c] + _int * ancho * (f < .5 ? 2 * f : 2 - 2 * f);
				int j = h.p - (int) d;
				if (j < 0) j += m;
				const double w = d - std::floor (d), x0 = h.previo[j];
				double x = x0 + w * (h.previo[j ? j - 1 : m - 1] - x0);
				if (++h.p >= m) h.p = 0;
				for (int q = 0; q < 4; q++) {
					if (h.q[q] >= largo[c][q]) h.q[q] = 0;
					float& celda = h.dif[q][h.q[q]++];
					const double v = celda, u = x + g * v;
					celda = (float) u;
					x = v - g * u;
				}
				h.agudo += a * (x - h.agudo);
				const double y = h.agudo - h.grave;
				h.grave += b * y;
				h.vuelta = y;
				out[c][i] = (float) (_seco * in[c][i] + _eco * y);
			}
			_fase += paso;
			if (_fase >= 1) _fase -= 1;
		}
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 0, 0, 772, 250);
		raya (l, 392, 9, 1, 230);
		raya (l, 606, 9, 1, 230);
		titular (l, "ROOM", 197, 28);
		perilla (*this, l, PREVIO, { 61, 117, 25, "Predelay", "0", "200" });
		perilla (*this, l, REFLEJO, { 150.5f, 117, 25, "Reflectivity" });
		perilla (*this, l, TAMANO, { 240.5f, 117, 25, "Size", "10", "200" });
		perilla (*this, l, DENSIDAD, { 330, 117, 25, "Density/Time" });
		deslizador (*this, l, BAJO, "Low Cut", 30.5f, 219, 152.5f);
		deslizador (*this, l, ALTO, "High Cut", 212, 219, 152.5f);
		const bool si = val (MODULA) > .5;
		encendido (l, 426, 20.5f, 5.6f, si ? VERDE : Color::hex (0x7fb0a0), 1.2f);
		zonas.push_back ({ Zona::Boton, MODULA, 415, 9, 22, 22 });
		titular (l, "MODULATION", 512, 28);
		perilla (*this, l, RITMO, { 448, 117, 25, "Rate", "0.1", "100" });
		perilla_fase (*this, l, FASE, 550, 117, 25, params ()[FASE].texto (val (FASE), false), "Phase", 3.4f);
		deslizador (*this, l, INTENSIDAD, "Intensity", 424.5f, 219, 152.5f);
		titular (l, "OUTPUT", 689, 28);
		barra (*this, l, SECO, "Dry", 658.5f, 92, 218);
		barra (*this, l, ECO, "Wet", 718.5f, 92, 218);
	}

private:
	struct Canal {
		std::vector<float> previo, dif[4];
		int p = 0, q[4] = {};
		double agudo = 0, grave = 0, vuelta = 0;
	} _c[2];
	double _sr = 48000, _fase = 0, _seco = .8, _eco = .2, _int = 0;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<SilverVerb> (); }
