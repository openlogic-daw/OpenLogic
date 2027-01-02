// Pitch Correction: lleva lo que se canta a la nota más cercana de la escala, tan deprisa como se le pida.
#include "nucleo/piezas.hpp"
#include "nucleo/voz.hpp"
using namespace ol;

namespace {

enum { TONICA, ESCALA, NOTA, LIBRE = NOTA + 12, AFINA = LIBRE + 12, RESPUESTA, TOLERA, PASA, GLOBAL, REFERENCIA, MUESTRA, NEURAL, RANGO };

/** Notas de cada escala respecto a la tónica, un bit por semitono. */
constexpr int b (std::initializer_list<int> v) { int s = 0; for (int i : v) s |= 1 << i; return s; }
const struct { const char* nombre; int notas; } ESCALAS[] = {
	{ "User Scale", 0 }, { "Chromatic Scale", 0xfff }, { "Major Scale", b ({ 0, 2, 4, 5, 7, 9, 11 }) }, { "Minor Scale", b ({ 0, 2, 3, 5, 7, 8, 10 }) },
	{ "Maj", b ({ 0, 4, 7 }) }, { "6", b ({ 0, 4, 7, 9 }) }, { "6/9", b ({ 0, 2, 4, 7, 9 }) }, { "7", b ({ 0, 4, 7, 10 }) }, { "7sus4", b ({ 0, 5, 7, 10 }) },
	{ "7/b5", b ({ 0, 4, 6, 10 }) }, { "7/b9", b ({ 0, 1, 4, 7, 10 }) }, { "7/9", b ({ 0, 2, 4, 7, 10 }) }, { "7/#9", b ({ 0, 3, 4, 7, 10 }) }, { "7/#11", b ({ 0, 4, 6, 7, 10 }) },
	{ "7/b13", b ({ 0, 4, 7, 8, 10 }) }, { "7/13", b ({ 0, 4, 7, 9, 10 }) }, { "Maj7", b ({ 0, 4, 7, 11 }) }, { "Maj7/9", b ({ 0, 2, 4, 7, 11 }) }, { "Maj7/#11", b ({ 0, 4, 6, 7, 11 }) },
	{ "Maj/9", b ({ 0, 2, 4, 7 }) }, { "Min", b ({ 0, 3, 7 }) }, { "Min6", b ({ 0, 3, 7, 9 }) }, { "Min7", b ({ 0, 3, 7, 10 }) }, { "Min7/b5", b ({ 0, 3, 6, 10 }) }, { "Min7/9", b ({ 0, 2, 3, 7, 10 }) },
	{ "Min7/11", b ({ 0, 3, 5, 7, 10 }) }, { "Min/maj7", b ({ 0, 3, 7, 11 }) }, { "Min/maj7/9", b ({ 0, 2, 3, 7, 11 }) }, { "Min/9", b ({ 0, 2, 3, 7 }) }, { "Dim", b ({ 0, 3, 6 }) }, { "Dim 7", b ({ 0, 3, 6, 9 }) },
	{ "Aug", b ({ 0, 4, 8 }) }, { "Aug 7", b ({ 0, 4, 8, 10 }) }, { "Aug j7", b ({ 0, 4, 8, 11 }) }, { "Sus2", b ({ 0, 2, 7 }) }, { "Sus4", b ({ 0, 5, 7 }) }, { "Drone", b ({ 0, 7 }) }, { "Single", b ({ 0 }) },
	{ "Harmonic Minor Scale", b ({ 0, 2, 3, 5, 7, 8, 11 }) }, { "Melodic Minor Scale", b ({ 0, 2, 3, 5, 7, 9, 11 }) }, { "Major + b7 Scale", b ({ 0, 2, 4, 5, 7, 9, 10, 11 }) },
	{ "Maj Pentatonic", b ({ 0, 2, 4, 7, 9 }) }, { "Min Pentatonic", b ({ 0, 3, 5, 7, 10 }) } };
constexpr int CUANTAS = sizeof ESCALAS / sizeof *ESCALAS;
const char* const NOMBRES[12] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };

class Afinador final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Pitch Correction", "Fx|Pitch Shift", { 0x4f4c5069, 0x74636843, 0x6f727265, 0x63740001 }, 731, 452, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = [] {
			const std::vector<const char*> si = { "Off", "On" };
			std::vector<Param> v;
			Param r { "Root Note", "", 0, 12, 0, Escala::Pasos, 0, { "None" } };
			for (auto n : NOMBRES) r.pasos.push_back (n);
			v.push_back (r);
			Param e { "Scale/Chord", "", 0, CUANTAS - 1, 1, Escala::Pasos, 0 };
			for (auto& q : ESCALAS) e.pasos.push_back (q.nombre);
			v.push_back (e);
			static const char* const nota[12] = { "Note C", "Note C#", "Note D", "Note D#", "Note E", "Note F", "Note F#", "Note G", "Note G#", "Note A", "Note A#", "Note B" };
			static const char* const libre[12] = { "Bypass C", "Bypass C#", "Bypass D", "Bypass D#", "Bypass E", "Bypass F", "Bypass F#", "Bypass G", "Bypass G#", "Bypass A", "Bypass A#", "Bypass B" };
			for (auto n : nota) v.push_back ({ n, "", 0, 1, 1, Escala::Pasos, 0, si });
			for (auto n : libre) v.push_back ({ n, "", 0, 1, 0, Escala::Pasos, 0, si });
			v.push_back ({ "Detune", "ct", -50, 50, 0, Escala::Lineal, 0 });
			v.push_back ({ "Response", "ms", 0, 999, 0, Escala::Lineal, 2, {}, 2 });
			v.push_back ({ "Tolerance", "Cent", 0, 50, 10, Escala::Lineal, 0 });
			v.push_back ({ "Bypass All", "", 0, 1, 0, Escala::Pasos, 0, si });
			v.push_back ({ "Global Tuning", "", 0, 1, 1, Escala::Pasos, 0, si });
			v.push_back ({ "Reference", "ct", -100, 100, 0, Escala::Lineal, 0 });
			v.push_back ({ "Show Pitch", "", 0, 1, 0, Escala::Pasos, 0, { "Input", "Output" } });
			v.push_back ({ "Neural Pitch Detection", "", 0, 1, 0, Escala::Pasos, 0, si });
			v.push_back ({ "Pitch Range", "", 0, 1, 0, Escala::Pasos, 0, { "Normal", "Low" } });
			return v;
		}();
		return p;
	}
	int latencia () const override { return _retraso; }
	double cola () const override { return .1; }
	void preparar (double sr) override
	{
		_sr = sr;
		_retraso = (int) std::lround (2048 * sr / 48000);
		_montaje.preparar (sr, _retraso);
		for (int i = 0; i < 2; i++) _oido[i].preparar (sr, i ? 24 : 34, i ? 900 : 1500);
		_k = 1 - std::pow (.996, 48000 / sr);
		_media.assign ((size_t) (1.01 * sr / _oido[0].paso ()) + 4, 0.f);
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& o : _oido) o.limpiar ();
		_montaje.limpiar ();
		for (int c = 0; c < 2; c++) _x1[c] = _h[c] = 0;
		for (float& c : _corr) c = 0;
		olvida ();
		_voz = false;
		_espera = 0;
		_nota = -1;
		_marca = 0;
	}
	std::vector<std::pair<int, double>> seguir (int i) override
	{
		std::vector<std::pair<int, double>> v;
		if (i == TONICA || i == ESCALA) {
			const int e = (int) val (ESCALA);
			int r = (int) val (TONICA);
			if (!e) return v;
			if (e > 1 && !r) v.push_back ({ TONICA, r = 1 });
			if (e == 1 && r && i == ESCALA) v.push_back ({ TONICA, r = 0 });
			for (int k = 0; k < 12; k++) v.push_back ({ NOTA + k, ESCALAS[e].notas >> (k - std::max (r, 1) + 13) % 12 & 1 });
		} else if (i >= NOTA && i < NOTA + 12) {
			bool todas = true;
			for (int k = 0; k < 12; k++) todas &= val (NOTA + k) > .5;
			v = { { TONICA, 0 }, { ESCALA, todas } };
		}
		return v;
	}
	void raton (int q, int fase, float, float, bool, bool) override { if (!fase) _libres = q == 1; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const int rango = val (RANGO) > .5;
		if (rango != _rango) { _rango = rango; _oido[rango].limpiar (); }
		Oido& o = _oido[rango];
		for (int i = 0; i < n; i++) {
			double x[2], y[2];
			for (int c = 0; c < 2; c++) {
				_h[c] += -_k * _h[c] + (1 - .5 * _k) * (in[c][i] - _x1[c]);
				_x1[c] = in[c][i];
				x[c] = _h[c];
				if (std::fabs (_h[c]) < 1e-20) _h[c] = 0;
			}
			_montaje.entra (x[0], x[1]);
			if (o.entra ((float) (.5 * (x[0] + x[1])))) _corr[o.casilla ()] = (float) corrige (o.ahora ());
			for (int v = 0; v < 64 && pone (o); v++) {}
			_montaje.sale (y);
			for (int c = 0; c < 2; c++) out[c][i] = (float) y[c];
		}
	}
	void pintar (Lienzo& l) override;

private:
	Oido _oido[2];
	Montaje _montaje;
	double _sr = 48000, _k = .004, _x1[2] = {}, _h[2] = {};
	int _retraso = 2048, _rango = 0;
	float _corr[Oido::PASADO] = {}; // corrección en cents de cada mirada
	std::vector<float> _media;      // las últimas, para la respuesta
	size_t _m = 0;
	double _antes = 0;
	int _espera = 0;
	bool _voz = false, _libres = false;
	std::atomic<float> _nota { -1 }, _cents { 0 }, _marca { 0 };

	void olvida () { std::fill (_media.begin (), _media.end (), 0.f); }

	/** Cents hasta la nota que le toca. En la franja de en medio de dos notas no corrige: su ancho es la tolerancia, en tanto por ciento de lo que las separa. */
	double busca (double c) const
	{
		const double ref = val (GLOBAL) > .5 ? 0 : val (REFERENCIA), p = (c - ref) / 100; // semitonos desde la 440
		const int base = (int) std::floor (p);
		auto hay = [&] (int s) { return val (NOTA + ((s + 9) % 12 + 12) % 12) > .5; };
		int a = base, z = base + 1;
		while (a > base - 12 && !hay (a)) a--;
		while (z < base + 13 && !hay (z)) z++;
		if (!hay (a) || !hay (z)) return 0;
		const double medio = .5 * (a + z), lejos = p - medio;
		if (std::fabs (lejos) < val (TOLERA) * .005 * (z - a)) return 0;
		const int s = lejos < 0 ? a : z;
		if (val (LIBRE + ((s + 9) % 12 + 12) % 12) > .5) return 0;
		return (s - p) * 100;
	}
	double corrige (const Oido::Dato& o)
	{
		const int n = std::min ((int) std::lround (val (RESPUESTA) * .001 * _sr / _oido[0].paso ()), (int) _media.size () - 1);
		double d = 0;
		if (o.voz) {
			const double c = 1200 * std::log2 (_sr / o.t / 440);
			if (!_voz) { olvida (); _espera = 0; }
			else if (std::fabs (c - _antes) > 190) { olvida (); _espera = n; }
			_antes = c;
			if (_espera > 0) _espera--;
			else d = val (PASA) > .5 ? 0 : busca (c);
		} else _espera = 0;
		_voz = o.voz;
		_media[_m = (_m + 1) % _media.size ()] = (float) d;
		if (n > 1) {
			double s = 0;
			for (int i = 0; i < n; i++) s += _media[(_m + _media.size () - i) % _media.size ()];
			d = o.voz ? s / n : 0;
		}
		// lo que enseña la ventana
		const float k = .03f;
		_cents = _cents + k * ((float) d - _cents);
		_nota = o.voz ? (float) (_antes + (val (MUESTRA) > .5 ? d + val (AFINA) : 0) - (val (GLOBAL) > .5 ? 0 : val (REFERENCIA))) : -1e6f;
		return d;
	}
	bool pone (const Oido& o)
	{
		const double hace = _montaje.ahora () - _montaje.centro () - o.atraso ();
		const Oido::Dato& q = o.hace (hace);
		if (!q.voz) {
			const double t = _sr * 512 / 48000;
			if (!_montaje.toca (t)) return false;
			_montaje.grano (t, t, 1, true);
			return true;
		}
		if (!_montaje.toca (q.t)) return false;
		const double c = _corr[o.casilla (hace)] + val (AFINA);
		_montaje.grano (q.t, q.t * std::exp2 (-c / 1200), 1, false, std::fabs (c) < 1e-6);
		return true;
	}
};

const Color CIELO = Color::hex (0x62cbf5), TECLA = Color::hex (0x50a8cd), APAGADO = Color::hex (0x292d36), TITULO = Color::hex (0x868c94), OSCURO = Color::hex (0x0d1c26), NARANJA = Color::hex (0xd29c4b);

void boton (Lienzo& l, float x, float y, float w, float h, const char* a, const char* b, bool si, Color c = TECLA, Color fondo = APAGADO)
{
	l.redondo (x, y, w, h, 5, si ? c : fondo);
	const Color t = si ? OSCURO : Color::hex (0xd2d5d9);
	if (b) { l.texto (a, x + w / 2, y + h / 2 - 2.8f, 11, t, Centro); l.texto (b, x + w / 2, y + h / 2 + 11, 11, t, Centro); }
	else l.texto (a, x + w / 2, y + h / 2 + 4, 11, t, Centro);
}

void Afinador::pintar (Lienzo& l)
{
	l.rect (0, 0, 731, 270, Color::hex (0x171e28));
	l.rect (0, 270, 731, 182, Color::hex (0x1a2634));
	auto titulo = [&] (const char* t, float x, float y, float k = 1) { l.texto (t, x, y, 11.3f, TITULO.alfa (k), Centro); };
	auto flechas = [&] (float x, float y) { for (float s : { -1.f, 1.f }) l.trazar ({ { x - 3, y + s * 2.2f }, { x, y + s * 5 }, { x + 3, y + s * 2.2f } }, 1, Color::hex (0x5d646d)); };
	auto elige = [&] (int i, float x, float y) {
		const std::string t = params ()[i].texto (val (i));
		const size_t corte = l.ancho (t, 13) > 80 ? t.rfind (' ') : std::string::npos;
		const std::string a = corte == std::string::npos ? t : t.substr (0, corte), b = corte == std::string::npos ? "" : t.substr (corte + 1);
		const float w = l.ancho (a, 13), x0 = x - w / 2 - 6;
		l.texto (a, x0, y, 13, CIELO);
		if (!b.empty ()) l.texto (b, x0, y + 16, 13, CIELO);
		flechas (x0 + w + 10, y - 4.5f + (b.empty () ? 0 : 8));
		zonas.push_back ({ Zona::Menu, i, x0 - 5, y - 14, w + 24, b.empty () ? 20.f : 36.f });
	};
	titulo ("Root Note", 71.5f, 27.5f);
	elige (TONICA, 71.5f, 45.5f);
	titulo ("Scale/Chord", 71.5f, 77.5f);
	elige (ESCALA, 71.5f, 95.5f);
	titulo ("Show Pitch", 71.5f, 203.5f);
	l.redondo (22, 211, 100, 32, 5, APAGADO);
	boton (l, 22, 211, 50, 32, "Input", nullptr, val (MUESTRA) < .5);
	boton (l, 72, 211, 50, 32, "Output", nullptr, val (MUESTRA) > .5);
	zonas.push_back ({ Zona::Opcion, MUESTRA, 22, 211, 50, 32, 0 });
	zonas.push_back ({ Zona::Opcion, MUESTRA, 72, 211, 50, 32, 1 });

	// teclado
	l.redondo (187, 41, 115, 32, 5, APAGADO);
	boton (l, 187, 41, 57, 32, "Edit", "Scale", !_libres);
	boton (l, 244.5f, 41, 57.5f, 32, "Bypass", "Notes", _libres, NARANJA);
	zonas.push_back ({ Zona::Raton, 0, 187, 41, 57, 32 });
	zonas.push_back ({ Zona::Raton, 1, 244, 41, 58, 32 });
	boton (l, 489, 41, 53, 32, "Bypass", "All", val (PASA) > .5, NARANJA);
	zonas.push_back ({ Zona::Boton, PASA, 489, 41, 53, 32 });
	const int blancas[] = { 0, 2, 4, 5, 7, 9, 11 }, negras[] = { 1, 3, 6, 8, 10 };
	const float donde[] = { 236, 287.5f, 388.5f, 440.5f, 492.5f };
	const float c = _nota;
	const int suena = c < -1e5f ? -1 : (((int) std::lround (c / 100) + 9) % 12 + 12) % 12;
	float px = 0, py = 0;
	auto color = [&] (int n) { return val (LIBRE + n) > .5 ? NARANJA : val (NOTA + n) > .5 ? TECLA : APAGADO; };
	auto letra = [&] (int n) { return val (LIBRE + n) > .5 || val (NOTA + n) > .5 ? OSCURO : Color::hex (0xc4c8cd); };
	const Color hueco = Color::hex (0x171e28);
	for (int i = 0; i < 7; i++) {
		const int n = blancas[i];
		const float x = 187 + 50.85f * i, w = 49.6f;
		l.redondo (x, 94, w, 147, 4.5f, color (n));
		l.texto (NOMBRES[n], x + w / 2, 236.5f, 11, letra (n), Centro);
		if (n == suena) { px = x + w / 2; py = 218.5f; }
	}
	for (int i = 0; i < 5; i++) {
		const int n = negras[i];
		const float x = donde[i] - 20.5f;
		l.redondo (x, 88, 41, 89, 5, hueco);
		l.redondo (x + 1.6f, 90, 37.8f, 85.4f, 4, color (n));
		l.texto (NOMBRES[n], x + 20.5f, 171, 11, letra (n), Centro);
		if (n == suena) { px = x + 20.5f; py = 153; }
	}
	l.rect (186, 86, 357, 8, hueco);
	if (suena >= 0) l.circulo (px, py, 4, Color::hex (0xffffff));
	const int donde_va = _libres ? LIBRE : NOTA;
	for (int i = 0; i < 7; i++) zonas.push_back ({ Zona::Boton, donde_va + blancas[i], 187 + 50.85f * i, 94, 50, 147 });
	for (int i = 0; i < 5; i++) zonas.push_back ({ Zona::Boton, donde_va + negras[i], donde[i] - 20, 94, 40, 82 });

	// corrección
	const float cents = _cents;
	titulo ("Correction", 644.5f, 26.5f);
	char t[24];
	snprintf (t, sizeof t, "%s%d Cent", std::lround (cents) > 0 ? "+" : "", (int) std::lround (cents));
	l.texto (t, 644.5f, 46.5f, 13, CIELO, Centro);
	const char* const marcas[] = { "+ 100", "50", "0", "50", "- 100" };
	for (int i = 0; i < 9; i++) {
		const float y = 65 + 22.1f * i;
		const bool cero = i == 4;
		if (i % 2 == 0) l.texto (marcas[i / 2], 634, y + 4, 11, cero ? Color::hex (0xffffff) : TITULO, Der);
		l.rect (638.5f, y - .5f, 4, 1, cero ? Color::hex (0xffffff) : Color::hex (0x5a616b));
	}
	l.redondo (655.5f, 65, 6, 177.5f, 2, APAGADO);
	if (c > -1e5f) {
		const float y = 153.4f + std::clamp (cents, -100.f, 100.f) * .884f;
		l.rect (656.3f, std::min (y, 153.4f) - 1, 4.4f, std::fabs (y - 153.4f) + 2, CIELO);
	}

	// ajustes
	l.texto ("Settings", 27, 300.5f, 14.4f, Color::hex (0xd9dce0), Izq, .35f);
	l.texto ("Tuning", 461, 300.5f, 14.4f, Color::hex (0xd9dce0), Izq, .35f);
	l.rect (435, 286, 1, 151, Color::hex (0x333f4d));
	boton (l, 29, 329, 76, 32, "Neural Pitch", "Detection", val (NEURAL) > .5, CIELO, Color::hex (0x252f3b));
	zonas.push_back ({ Zona::Boton, NEURAL, 29, 329, 76, 32 });
	titulo ("Pitch Range", 66.5f, 401.5f);
	elige (RANGO, 66.5f, 418.5f);
	boton (l, 459, 329, 84, 32, "Global Tuning", nullptr, val (GLOBAL) > .5, CIELO, Color::hex (0x252f3b));
	zonas.push_back ({ Zona::Boton, GLOBAL, 459, 329, 84, 32 });
	const float k = val (GLOBAL) > .5 ? .4f : 1;
	titulo ("Reference", 500.5f, 401.5f, k);
	l.texto (params ()[REFERENCIA].texto (val (REFERENCIA)), 500.5f, 418.5f, 13, CIELO.alfa (k), Centro);
	if (k == 1) zonas.push_back ({ Zona::Vertical, REFERENCIA, 470, 404, 62, 20, 0, 310 });
	auto pomo = [&] (int i, const char* nombre, float x, double desde) {
		const Param& p = params ()[i];
		const float y = 398.5f, A0 = PI_F * 2 / 3, AR = PI_F * 5 / 3, a = A0 + AR * (float) p.a_normal (val (i)), d = A0 + AR * (float) desde;
		titulo (nombre, x, 339);
		l.texto (p.texto (val (i)), x, 356.5f, 13, CIELO, Centro);
		l.arco (x, y, 27.3f, A0, A0 + AR, 3.4f, Color::hex (0x27313e));
		if (std::fabs (a - d) > .01f) l.arco (x, y, 27.3f, std::min (a, d), std::max (a, d), 3, CIELO);
		l.circulo (x, y + 1, 22.3f, Color (0, 0, 0, .3f));
		l.circulo (x, y, 21.4f, Pintura::lineal (0, y - 21, 0, y + 21, { { 0, Color::hex (0x4b5361) }, { 1, Color::hex (0x353e4b) } }));
		l.linea (x + std::cos (a) * 11.5f, y + std::sin (a) * 11.5f, x + std::cos (a) * 20.5f, y + std::sin (a) * 20.5f, 1.5f, CIELO);
		zonas.push_back ({ Zona::Perilla, i, x - 29, y - 29, 58, 58, 0, 200 });
	};
	pomo (RESPUESTA, "Response", 221, 0);
	pomo (TOLERA, "Tolerance", 375, 0);
	pomo (AFINA, "Detune", 666, .5);
}

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Afinador> (); }
