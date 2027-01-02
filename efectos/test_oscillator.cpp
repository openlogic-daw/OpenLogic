// Test Oscillator: tonos, ruidos y barridos de prueba. Sustituye a lo que entra.
#include "nucleo/ecos_vista.hpp"
using namespace ol;

namespace {

enum { ONDA, LIMPIA, FREC, VISTA, TIEMPO, INICIO, FIN, CURVA, DISPARO, UNO, NIVEL, ATENUA, SUELTOS };

constexpr double R = 4; // muestras a cada lado de cada impulso

/** Impulso sin armónicos por encima de la mitad del muestreo: seno cardinal con ventana de Hann. */
inline double impulso (double x)
{
	if (std::fabs (x) >= R) return 0;
	if (std::fabs (x) < 1e-9) return 1;
	const double c = std::cos (PI * x / (2 * R));
	return std::sin (PI * x) / (PI * x) * c * c;
}

class Oscilador final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Test Oscillator", "Fx|Generator", { 0x4f4c5465, 0x73744f73, 0x656e4c6f, 0x67690001 }, 580, 249, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> no = { "Off", "On" };
		static const std::vector<Param> p = {
			{ "Waveform", "", 0, 4, 0, Escala::Pasos, 0, { "Sine Wave", "White Noise", "Pink Noise", "Square Wave", "Needle Pulse" } },
			{ "Anti Aliased", "", 0, 1, 1, Escala::Pasos, 0, no },
			{ "Frequency", "Hz", 20, 20000, 1000, Escala::Log, 1 },
			{ "Mode", "", 0, 1, 0, Escala::Pasos, 0, { "Test Tone", "Sine Sweep" } },
			{ "Time", "s", 1, 30, 10, Escala::Log, 1 },
			{ "Start Frequency", "Hz", 20, 20000, 20, Escala::Log, 0 },
			{ "End Frequency", "Hz", 20, 20000, 20000, Escala::Log, 0 },
			{ "Sweep Mode", "", 0, 1, 0, Escala::Pasos, 0, { "Linear", "Logarithmic" } },
			{ "Trigger", "", 0, 1, 0, Escala::Pasos, 0, { "Single", "Continuous" } },
			{ "+1", "", 0, 1, 0, Escala::Pasos, 0, no },
			{ "Level", "dB", -96, 6, -12, Escala::Lineal, 0 },
			{ "Dim", "", 0, 1, 0, Escala::Pasos, 0, no },
			{ "Decorrelated", "", 0, 1, 0, Escala::Pasos, 0, no },
		};
		return p;
	}
	double cola () const override { return 1e9; }
	void preparar (double sr) override
	{
		_sr = sr;
		// -3 dB por octava desde 30 Hz; en 1 kHz, la misma densidad que el blanco
		double g = 1;
		for (int k = 0; k < ETAPAS; k++) {
			static const double PO[ETAPAS] = { 36.6, 79.5, 483.4, 1615.3, 7965.3 }, CE[ETAPAS] = { 57, 208.2, 868.5, 3566.5, 12825.2 };
			const double p = std::tan (PI * PO[k] / sr), z = std::tan (PI * CE[k] / sr);
			_b0[k] = (1 + z) / (1 + p);
			_b1[k] = (z - 1) / (1 + p);
			_a1[k] = (p - 1) / (1 + p);
			const double w = 2 * PI * 1000 / sr, c = std::cos (w), s = std::sin (w);
			g *= std::hypot (_b0[k] + _b1[k] * c, _b1[k] * s) / std::hypot (1 + _a1[k] * c, _a1[k] * s);
		}
		_rosa = 1 / g;
		limpiar ();
	}
	void limpiar () override
	{
		_f = 0;
		_t = -1;
		_uno = val (UNO);
		_g = ganancia ();
		_cuad = -1;
		_onda = (int) val (ONDA);
		_lim = val (LIMPIA);
		for (auto& c : _z) for (auto& x : c) x = 0;
	}
	void procesar (const float* const*, float* const* out, const float* const*, int n) override
	{
		const int onda = (int) val (ONDA);
		const bool barre = val (VISTA) > .5, limpia = val (LIMPIA) > .5, sueltos = val (SUELTOS) > .5 && (onda == 1 || onda == 2);
		if (val (UNO) != _uno) { _uno = val (UNO); _t = 0; _f = 0; }
		if (onda != _onda || val (LIMPIA) != _lim) { _onda = onda; _lim = val (LIMPIA); _cuad = _f < .5 ? 1 : -1; }
		const double g1 = ganancia (), k = 1 - std::exp (-1 / (.004 * _sr)), paso = val (FREC) / _sr, T = val (TIEMPO), a = val (INICIO), b = val (FIN);
		const bool sigue = val (DISPARO) > .5, log = val (CURVA) > .5;
		if (barre && sigue && _t < 0) { _t = 0; _f = 0; }
		if (!barre) _t = -1;
		double frec = 0;
		for (int i = 0; i < n; i++) {
			_g += k * (g1 - _g);
			double y[2] = { 0, 0 };
			if (barre) {
				if (_t >= 0) {
					frec = log ? a * std::pow (b / a, _t / T) : a + (b - a) * _t / T;
					y[0] = y[1] = std::sin (2 * PI * _f);
					_f += frec / _sr;
					_f -= std::floor (_f);
					_t += 1 / _sr;
					if (_t >= T) { _t = sigue ? 0 : -1; _f = 0; frec = 0; }
				}
			} else {
				switch (onda) {
				case 0: y[0] = y[1] = std::sin (2 * PI * _f); break;
				case 1: case 2:
					for (int c = 0; c <= (sueltos ? 1 : 0); c++) {
						double x = azar (c);
						if (onda == 2) {
							for (int e = 0; e < ETAPAS; e++) { const double v = _b0[e] * x + _z[c][e]; _z[c][e] = _b1[e] * x - _a1[e] * v + 1e-25; x = v; }
							x *= _rosa;
						}
						y[c] = x;
					}
					if (!sueltos) y[1] = y[0];
					break;
				case 3: {
					double v = _f < .5 ? 1 : -1;
					if (limpia) { // suma de impulsos de signo alterno, con una fuga mínima
						double p = 0;
						for (double e = std::ceil ((_f - R * paso) * 2); e <= (_f + R * paso) * 2; e++) p += (std::fmod (std::fabs (e), 2) < .5 ? 2 : -2) * impulso ((_f - e / 2) / paso);
						v = _cuad = _cuad * .9998 + p;
					}
					y[0] = y[1] = v;
					break;
				}
				default: {
					double v = _f < paso ? 1 : 0;
					if (limpia) {
						v = 0;
						for (double e = std::ceil (_f - R * paso); e <= _f + R * paso; e++) v += impulso ((_f - e) / paso);
					}
					y[0] = y[1] = v;
				}
				}
				_f += paso;
				_f -= std::floor (_f);
			}
			for (int c = 0; c < 2; c++) out[c][i] = (float) (y[c] * _g);
		}
		_ahora = (float) frec;
	}
	void pintar (Lienzo& l) override
	{
		const bool barre = val (VISTA) > .5;
		l.rect (0, 0, 580, 249, Pintura::lineal (0, 0, 0, 249, { { 0, Color::hex (0x30425b) }, { .5f, Color::hex (0x29394e) }, { 1, Color::hex (0x212c3c) } }));
		for (int k = 0; k < 2; k++) {
			const bool si = k == barre;
			const float x = k * 232.5f;
			l.rect (x, 0, 232.5f, 37.5f, si ? Pintura::lineal (0, 0, 0, 37, { { 0, Color::hex (0x1e2b3b) }, { 1, Color::hex (0x202d3f) } }) : Pintura::lineal (0, 0, 0, 37, { { 0, Color::hex (0x3c4d68) }, { 1, Color::hex (0x3d4f6b) } }));
			l.texto (k ? "SINE SWEEP" : "TEST TONE", x + 116.5f, 26, 20.8f, si ? VERDE.alfa (.95f) : Color::hex (0xa9b5c3), Centro);
			zonas.push_back ({ Zona::Opcion, VISTA, x, 0, 232.5f, 37.5f, (double) k });
		}
		raya (l, 465, 8, 1, 232);
		if (barre) sweep (l); else tono (l);
		perilla (*this, l, NIVEL, { 523.5f, 133, 27, "Level", "-96", "6", 14.4f, 1, 0, nullptr, nullptr, .8f, 1 });
		l.texto ("0", 549.5f, 160, 8.6f, GRIS, Centro);
		const bool d = val (ATENUA) > .5;
		chapita (l, 523, 208.5f, 52, 21, "DIM", d, 1);
		zonas.push_back ({ Zona::Boton, ATENUA, 497, 198, 52, 21 });
	}

private:
	static constexpr int ETAPAS = 5;
	double _sr = 48000, _f = 0, _t = -1, _uno = 0, _g = 0, _rosa = 1, _cuad = 0, _b0[ETAPAS] = {}, _b1[ETAPAS] = {}, _a1[ETAPAS] = {}, _z[2][ETAPAS] = {};
	uint64_t _s[2] = { 0x9e3779b97f4a7c15ull, 0xbf58476d1ce4e5b9ull };
	int _onda = 0;
	double _lim = 1;
	std::atomic<float> _ahora { 0 };

	double ganancia () const { return db (val (NIVEL) - (val (ATENUA) > .5 ? 18 : 0)); }
	double azar (int c)
	{
		uint64_t& s = _s[c];
		s ^= s << 13;
		s ^= s >> 7;
		s ^= s << 17;
		return (double) (int64_t) s / 9223372036854775808.;
	}
	void chapita (Lienzo& l, float x, float y, float w, float h, const char* t, bool si, float k)
	{
		l.redondo (x - w / 2, y - h / 2, w, h, 2.5f, si ? Pintura (Color::hex (0x16202d, k)) : Pintura::lineal (0, y - h / 2, 0, y + h / 2, { { 0, Color::hex (0x45546c, .75f * k) }, { 1, Color::hex (0x3c4a61, .75f * k) } }));
		l.texto (t, x, y + 4.2f, 11.6f, (si ? VERDE : Color::hex (0xaeb9c4)).alfa (k), Centro);
	}
	void tono (Lienzo& l)
	{
		const int onda = (int) val (ONDA);
		l.texto ("Generator", 167.5f, 80, 11.9f, GRIS, Centro);
		static const char* N[5][2] = { { "Sine", "Wave" }, { "White", "Noise" }, { "Pink", "Noise" }, { "Square", "Wave" }, { "Needle", "Pulse" } };
		l.redondo (22, 87, 292, 20, 2.5f, Pintura::lineal (0, 87, 0, 107, { { 0, Color::hex (0x45546c) }, { 1, Color::hex (0x3c4a61) } }));
		for (int k = 0; k < 5; k++) {
			const float x = 22 + 58.4f * k, c = x + 29.2f, y = 97;
			const bool si = k == onda;
			if (si) l.redondo (x, 87, 58.4f, 20, 2.5f, Color::hex (0x16202d));
			else if (k && k != onda + 1) l.rect (x, 87, .7f, 20, Color (0, 0, 0, .25f));
			const Color q = si ? VERDE : Color::hex (0xaeb9c4);
			std::vector<Punto> p;
			auto dibujo = [&] (std::initializer_list<float> v, float paso) { float X = c - paso * (v.size () - 1) / 2; for (float a : v) { p.push_back ({ X, y - a }); X += paso; } };
			if (k == 0) for (int i = 0; i <= 32; i++) p.push_back ({ c - 9 + 18 * i / 32.f, y - 4.6f * std::sin (2 * PI_F * i / 32) });
			else if (k == 1) dibujo ({ -1.5f, -1, 1.5f, -1.5f, 2, -2, 1, 2.5f, -2.5f, 1.5f, -1, 2.5f, -2, 3.5f, -1.5f, -1.5f }, 1.35f);
			else if (k == 2) dibujo ({ -1, 0, 1.5f, -.5f, -2.5f, 0, 3.5f, 1, -2.5f, -1, 2.5f, 0, -2, .5f, 0 }, 1.5f);
			else if (k == 3) p = { { c - 9, y + 3.5f }, { c - 4.5f, y + 3.5f }, { c - 4.5f, y - 4 }, { c + 4, y - 4 }, { c + 4, y + 3.5f }, { c + 9, y + 3.5f }, { c + 9, y - 4 } };
			else p = { { c - 10, y + 3.5f }, { c - 6, y + 3.5f }, { c - 4.5f, y - 4.5f }, { c - 3, y + 3.5f }, { c + 3, y + 3.5f }, { c + 4.5f, y - 4.5f }, { c + 6, y + 3.5f }, { c + 10, y + 3.5f } };
			l.trazar (p, 1, q);
			for (int r = 0; r < 2; r++) l.texto (N[k][r], c, 123 + 14 * r, 11.6f, si ? VERDE : Color::hex (0xa9b5c3), Centro);
			zonas.push_back ({ Zona::Opcion, ONDA, x, 87, 58.4f, 52, (double) k });
		}
		const bool ruido = onda == 1 || onda == 2, borde = onda >= 3;
		interruptor (l, SUELTOS, "Decorrelated", 139, ruido);
		interruptor (l, LIMPIA, "Anti Aliased", 256, borde);
		const float k = ruido ? .35f : 1;
		perilla (*this, l, FREC, { 399, 132.5f, 27, "Frequency", "20", "20 k", 14.4f, k, 0, nullptr, nullptr, .8f, 1 });
	}
	void interruptor (Lienzo& l, int i, const char* t, float x, bool vale)
	{
		const float k = vale ? 1 : .5f;
		const bool si = val (i) > .5;
		l.texto (t, x, 191, 11.6f, GRIS.alfa (k), Centro);
		chapita (l, x, 208, 27, 20, si ? "ON" : "OFF", si, k);
		if (vale) zonas.push_back ({ Zona::Boton, i, x - 13.5f, 198, 27, 20 });
	}
	void sweep (Lienzo& l)
	{
		perilla (*this, l, TIEMPO, { 69, 131.5f, 27, "Time", "1", "30", 14.4f, 1, 0, nullptr, nullptr, .8f, 1 });
		perilla (*this, l, INICIO, { 188.5f, 131.5f, 25.5f, "Start Frequency", "20", "20 k", 14.4f, 1, 0, nullptr, nullptr, .8f, 2 });
		perilla (*this, l, FIN, { 289.5f, 131.5f, 27, "End Frequency", "20", "20 k", 14.4f, 1, 0, nullptr, nullptr, .8f, 1 });
		l.texto ("Sweep Mode", 70, 194, 11.6f, GRIS, Centro);
		menu (*this, l, CURVA, 70, 211.5f, 14.2f);
		l.texto ("Frequency", 238, 194.5f, 11.6f, GRIS, Centro);
		const float f = _ahora;
		char b[24] = "--";
		if (f > 0) snprintf (b, sizeof b, "%.0f Hz", f);
		l.texto (b, 238, 211, 13.4f, f > 0 ? VERDE : GRIS, Centro);
		l.texto ("Trigger", 400.5f, 79, 11.6f, GRIS, Centro);
		menu (*this, l, DISPARO, 401, 96, 14.2f);
		chapita (l, 401.5f, 114, 27, 20, "+1", false, 1);
		zonas.push_back ({ Zona::Boton, UNO, 388, 104, 27, 20 });
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Oscilador> (); }
