// I/O: saca la señal a un aparato externo por una segunda salida, recoge su vuelta por otra entrada y la mezcla.
// La latencia del aparato se mide con un impulso y se compensa.
#include "nucleo/mandos.hpp"
using namespace ol;

namespace {

enum { VOL_SALE, SALE, ENTRA, VOL_ENTRA, AJUSTE, MEZCLA, FORMATO, PING = 1 };

class Io final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "I/O", "Fx|Tools", { 0x4f4c4961, 0x494f4f70, 0x656e4c6f, 0x67690001 }, 470, 428, true };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Output Volume", "dB", -24, 12, 0, Escala::Lineal, 0 },
			{ "Output", "", 0, 1, 0, Escala::Pasos, 0, { "None", "1-2" } },
			{ "Input", "", 0, 1, 0, Escala::Pasos, 0, { "None", "1-2" } },
			{ "Input Volume", "dB", -24, 12, 0, Escala::Lineal, 0 },
			{ "Latency Offset", "sam", -500, 1000, 0, Escala::Lineal, 0 },
			{ "Dry/Wet", "%", 0, 100, 100, Escala::Lineal, 0 },
			{ "Format", "", 0, 1, 0, Escala::Pasos, 0, { "Stereo", "Mid/Side" } },
		};
		return p;
	}
	const char* lateral_nombre () const override { return "Return"; }
	bool envio () const override { return true; }
	void preparar (double sr) override
	{
		_sr = sr;
		_paso = 1 - std::exp (-1 / (.01 * sr));
		_largo = (int) sr;
		for (auto& b : _buf) b.assign (_largo + 1, 0);
		limpiar ();
	}
	void limpiar () override { for (auto& b : _buf) std::fill (b.begin (), b.end (), 0.f); _p = 0; _listo = false; _busca = 0; _mide = 0; }
	int latencia () const override { return std::max (0, _hay + ajuste ()); }
	bool animado () const override { return false; }
	void guardar (std::vector<uint8_t>& d) const override { const int32_t h = _hay; d.resize (4); memcpy (d.data (), &h, 4); }
	void cargar (const uint8_t* d, size_t n) override { int32_t h; if (n >= 4) { memcpy (&h, d, 4); _hay = std::clamp (h, 0, 192000); } }

	void procesar (const float* const* in, float* const* out, const float* const* lateral, int n) override
	{
		const bool ms = val (FORMATO) > .5;
		const double w = val (MEZCLA) / 100;
		const double m[4] = { val (SALE) > .5 ? db (std::round (val (VOL_SALE))) : 0, val (ENTRA) > .5 ? db (std::round (val (VOL_ENTRA))) : 0, 1 - w, w };
		if (!_listo) { for (int k = 0; k < 4; k++) _m[k] = m[k]; _listo = true; }
		if (_mide.exchange (0)) { _busca = _largo; _alto = .001f; _donde = -1; }
		// Lo seco espera a la vuelta; si el ajuste pide menos que nada, espera todo
		const int hay = std::min<int> (_hay, _largo), falta = std::min (std::max (0, -(_hay + ajuste ())), _largo);
		for (int q = 0; q < n; q++) {
			for (int k = 0; k < 4; k++) _m[k] += _paso * (m[k] - _m[k]);
			double a = in[0][q], b = in[1][q];
			_buf[0][_p] = (float) a;
			_buf[1][_p] = (float) b;
			if (ms) { const double s = (a + b) / 2; b = (a - b) / 2; a = s; }
			double va = lateral ? lateral[0][q] : 0, vb = lateral ? lateral[1][q] : 0;
			if (_busca > 0) { // midiendo: solo sale el impulso
				const float y = (float) std::max (std::fabs (va), std::fabs (vb));
				if (y > _alto) { _alto = y; _donde = _largo - _busca; }
				a = b = _busca == _largo ? .5 : 0;
				va = vb = 0;
				if (!--_busca && _donde >= 0) { _hay = _donde; cambios++; }
			}
			if (envia[0]) { envia[0][q] = (float) (_m[0] * a); envia[1][q] = (float) (_m[0] * b); }
			va *= _m[1];
			vb *= _m[1];
			if (ms) { const double s = va + vb; vb = va - vb; va = s; }
			const int j = (_p - hay + _largo + 1) % (_largo + 1);
			float x = (float) (_m[2] * _buf[0][j] + _m[3] * va), y = (float) (_m[2] * _buf[1][j] + _m[3] * vb);
			_buf[2][_p] = x;
			_buf[3][_p] = y;
			if (falta) { const int f = (_p - falta + _largo + 1) % (_largo + 1); x = _buf[2][f]; y = _buf[3][f]; }
			out[0][q] = x;
			out[1][q] = y;
			_p = _p == _largo ? 0 : _p + 1;
		}
	}

	void raton (int id, int fase, float, float, bool, bool) override
	{
		if (flecha_raton (*this, id, fase, 1)) return;
		if (id == PING && !fase) _mide = 1;
	}
	void pintar (Lienzo& l) override
	{
		l.rect (0, 0, 470, 428, Color::hex (0x1c1c1c));
		l.rect (0, 45, 470, 368, Color::hex (0x262626));
		l.texto ("I/O", 235, 26, 20.5f, CLARO, Centro);
		fila (l, VOL_SALE, "Output Volume:", 61, "dB", true);
		nombre (l, "Output:", 193, 91);
		caja_menu (*this, l, SALE, 199, 91, 244, false);
		nombre (l, "Input:", 193, 151);
		caja_menu (*this, l, ENTRA, 199, 151, 244, false);
		fila (l, VOL_ENTRA, "Input Volume:", 181, "dB", true);
		nombre (l, "Latency Detection:", 193, 241);
		boton_liso (l, "Ping", 199, 241, 118);
		zonas.push_back ({ Zona::Raton, PING, 199, 231, 118, 20 });
		fila (l, AJUSTE, "Latency Offset:", 271, "sam", true);
		fila (l, MEZCLA, "Dry/Wet:", 331, "%", false);
		nombre (l, "Format:", 193, 391);
		redonda (*this, l, FORMATO, 0, "Stereo", 207, 391);
		redonda (*this, l, FORMATO, 1, "Mid/Side", 290, 391);
	}

private:
	double _sr = 48000, _paso = 1, _m[4] = {};
	std::vector<float> _buf[4]; // lo seco y lo que sale
	int _largo = 48000, _p = 0, _busca = 0, _donde = -1;
	float _alto = 0;
	bool _listo = false;
	std::atomic<int> _hay { 0 }, _mide { 0 };

	int ajuste () const { return (int) std::lround (val (AJUSTE)); }
	void fila (Lienzo& l, int i, const char* t, float y, const char* u, bool signo)
	{
		const int v = (int) std::lround (val (i));
		nombre (l, t, 193, y);
		caja_flechas (*this, l, i, (signo && v > 0 ? "+" : "") + std::to_string (v) + (*u == '%' ? " " : "  ") + u, 199, y, 106);
		corredera (*this, l, i, 329, y + 1, 114);
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Io> (); }
