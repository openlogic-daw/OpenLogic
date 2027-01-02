// Beat Breaker: trocea el bucle y vuelve a leer cada trozo en otro orden, a otra velocidad, repetido y con su volumen.
#include "nucleo/piezas.hpp"
#include <chrono>
#include <mutex>
using namespace ol;

namespace {

enum { PATRON, LARGO, CLIC, MEZCLA, IMAN, REJA_X, REJA_Y };
const double LARGOS[] = { .25, .5, 1, 2, 4, 8 };
const int REJAS[] = { 4, 8, 16, 32 };

/** Un trozo. Salida, largo, entrada y pendientes, en bucles; el volumen, en dB. */
struct Trozo {
	double sale = 0, largo = 1, entra = 0, veloz = 1, curva = 0;
	int veces = 1;
	double vol = 0, cuesta = 0, comba = 0;
};
struct Patron {
	int bucle = 4; // de LARGOS
	double clic = .5;
	std::vector<Trozo> t { Trozo () };
};

inline double comba (double u, double c)
{
	if (c == 0) return u;
	const double m = 1 + std::fabs (c) * std::pow (100, std::fabs (c)), a = c > 0 ? m : 1 / m;
	return a * u / (1 + (a - 1) * u);
}
/** Altura de un volumen en la gráfica, de 0 a 1 (+6 dB): raíz de la amplitud. */
inline double altura (double d) { return d <= -60 ? 0 : std::sqrt (db (d) / 2); }
inline double volumen (const Trozo& t, double u)
{
	const double v = altura (t.vol), k = t.cuesta * t.largo, c = comba (u, t.comba);
	return k < 0 ? std::max (0., v + k * c) : std::min (v, std::max (0., v - k) + k * c);
}
/** Lo que duran los fundidos, en milisegundos, según De-click. */
double tramo (double k, std::initializer_list<std::pair<double, double>> p)
{
	auto a = p.begin ();
	for (auto b = a + 1; b != p.end (); a = b++) if (k <= b->first) return a->second + (b->second - a->second) * (k - a->first) / (b->first - a->first);
	return a->second;
}
inline double ms_entra (double k) { return tramo (k, { { 0, 0 }, { .4, .5 }, { .5, 1 }, { .7, 3 }, { 1, 10 } }); }
inline double ms_sale (double k) { return tramo (k, { { 0, 0 }, { .4, 3.5 }, { .5, 5 }, { .7, 8 }, { 1, 15 } }); }

class Rompedor final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Beat Breaker", "Fx|Delay", { 0x4f4c4265, 0x61744272, 0x65616b65, 0x72000001 }, 1028, 511, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> si = { "Off", "On" }, rejas = { "4", "8", "16", "32" };
		static const std::vector<Param> p = {
			{ "Pattern", "", 0, 10, 1, Escala::Pasos, 0, { "Pattern Off", "Pattern 1", "Pattern 2", "Pattern 3", "Pattern 4", "Pattern 5", "Pattern 6", "Pattern 7", "Pattern 8", "Pattern 9", "Pattern 10" } },
			{ "Length", "", 0, 5, 4, Escala::Pasos, 0, { "1/4 Beat", "1/2 Beat", "1 Beat", "2 Beats", "4 Beats", "8 Beats" } },
			{ "De-click", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Mix", "%", 0, 100, 100, Escala::Lineal, 0 },
			{ "Snap", "", 0, 1, 1, Escala::Pasos, 0, si },
			{ "Slice Grid", "", 0, 3, 2, Escala::Pasos, 0, rejas },
			{ "Input Grid", "", 0, 3, 1, Escala::Pasos, 0, rejas },
		};
		return p;
	}
	double cola () const override { return 4; }
	void preparar (double sr) override
	{
		_sr = sr;
		size_t n = 1;
		while (n < (size_t) (24 * sr)) n <<= 1;
		for (auto& m : _mem) m.assign (n, 0.f);
		_mascara = n - 1;
		limpiar ();
	}
	void limpiar () override
	{
		for (auto& m : _mem) std::fill (m.begin (), m.end (), 0.f);
		_w = 0;
		_gana = -1;
		_libre = 0;
		_cual = -1;
	}
	std::vector<std::pair<int, double>> seguir (int i) override
	{
		const int p = (int) val (PATRON) - 1;
		if (p < 0) return {};
		std::lock_guard<std::mutex> c (_llave);
		if (i == PATRON) { _elegido = -1; return { { LARGO, _pat[p].bucle }, { CLIC, _pat[p].clic * 100 } }; }
		if (i == LARGO) _pat[p].bucle = (int) val (LARGO), _version++;
		if (i == CLIC) _pat[p].clic = val (CLIC) * .01, _version++;
		return {};
	}
	void guardar (std::vector<uint8_t>& o) const override
	{
		std::lock_guard<std::mutex> c (_llave);
		auto pon = [&] (double v) { const float f = (float) v; const uint8_t* q = (const uint8_t*) &f; o.insert (o.end (), q, q + 4); };
		pon (1);
		for (auto& p : _pat) {
			pon (p.bucle), pon (p.clic), pon ((double) p.t.size ());
			for (auto& t : p.t) for (double v : { t.sale, t.largo, t.entra, t.veloz, t.curva, (double) t.veces, t.vol, t.cuesta, t.comba }) pon (v);
		}
	}
	void cargar (const uint8_t* d, size_t n) override
	{
		size_t i = 0;
		auto lee = [&] { float f = 0; if (i + 4 <= n) memcpy (&f, d + i, 4); i += 4; return std::isfinite (f) ? (double) f : 0.; };
		if (lee () != 1) return;
		Patron nuevo[10];
		for (auto& p : nuevo) {
			p.bucle = std::clamp ((int) lee (), 0, 5);
			p.clic = std::clamp (lee (), 0., 1.);
			const int k = (int) lee ();
			if (k < 1 || k > 64 || i + k * 36 > n) return;
			p.t.resize (k);
			for (auto& t : p.t) {
				t.sale = std::clamp (lee (), 0., 1.), t.largo = std::clamp (lee (), 1e-4, 1.), t.entra = std::clamp (lee (), 0., 1.), t.veloz = std::clamp (lee (), -8., 8.), t.curva = std::clamp (lee (), -1., 1.);
				t.veces = std::clamp ((int) lee (), 1, 64), t.vol = std::clamp (lee (), -60., 6.), t.cuesta = std::clamp (lee (), -8., 8.), t.comba = std::clamp (lee (), -1., 1.);
			}
		}
		std::lock_guard<std::mutex> c (_llave);
		for (int k = 0; k < 10; k++) _pat[k] = nuevo[k];
		_version++;
	}
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		refresca ();
		const double m = val (MEZCLA) * .01, L = LARGOS[_son.bucle], paso = std::max (20., tempo.load ()) / 60 / _sr, S = L / paso;
		const double ne = ms_entra (_son.clic) * .001 * _sr, ns = ms_sale (_son.clic) * .001 * _sr, k = ns > 0 ? 1 - std::exp (-2.3 / ns) : 1;
		double p = suena ? posicion.load () : _libre;
		for (int i = 0; i < n; i++, p += paso, _w++) {
			for (int c = 0; c < 2; c++) _mem[c][_w & _mascara] = in[c][i];
			if (_cual <= 0) {
				for (int c = 0; c < 2; c++) out[c][i] = in[c][i];
				continue;
			}
			double f = (p - std::floor (p / L) * L) / paso + 1; // cada trozo empieza una muestra antes
			if (f >= S - 1e-6) f = std::max (0., f - S);
			while (_en + 1 < (int) _son.t.size () && _son.t[_en + 1].sale * S <= f + 1e-6) _en++;
			while (_en > 0 && _son.t[_en].sale * S > f + 1e-6) _en--;
			const Trozo& t = _son.t[_en];
			const double largo = t.largo * S, vuelta = largo / t.veces, d = std::max (0., f - t.sale * S);
			const int va = std::min (t.veces - 1, (int) ((d + 1e-6) / vuelta));
			const double q = std::max (0., d - va * vuelta);
			double g = 1;
			if (ne > 0) {
				if (q < ne && (va ? _salta[_en].dentro : _salta[_en].antes)) g *= q / ne;
				if (vuelta - q < ns && (va < t.veces - 1 ? _salta[_en].dentro : _salta[_en].luego)) g *= std::max (0., vuelta - q) / ns;
			}
			double hace = f - t.entra * S - t.veloz * largo * comba (q / largo, t.curva);
			hace = std::max (0., hace - std::floor ((hace + 1e-3) / S) * S);
			if (t.veloz == 1 && t.curva == 0) hace = std::floor (hace + .4999); // a su velocidad, sin interpolar
			const double v = volumen (t, std::min (1., d / largo)), meta = 2 * v * v;
			if (_gana < 0) _gana = meta;
			_gana += k * (meta - _gana);
			g *= _gana;
			for (int c = 0; c < 2; c++) out[c][i] = (float) (in[c][i] * (1 - m) + lee (c, std::min (hace, (double) _mascara - 8)) * g * m);
		}
		_libre = p;
		_fase = _cual > 0 ? p / L - std::floor (p / L) : -1;
	}
	std::vector<const char*> acciones (int z) override
	{
		if (!z) return { "Snap On/Off", "Slice Grid: 4", "Slice Grid: 8", "Slice Grid: 16", "Slice Grid: 32", "Input Grid: 4", "Input Grid: 8", "Input Grid: 16", "Input Grid: 32" };
		return { "Initialize Pattern", "Copy Pattern", "Paste Pattern", "Reverse", "Half Speed", "Stutter", "Gate" };
	}
	bool accion (int z, int i) override
	{
		if (!z) {
			if (!i) mandar.push_back ({ IMAN, val (IMAN) < .5 });
			else mandar.push_back ({ i < 5 ? REJA_X : REJA_Y, (i - 1) % 4 });
			return false;
		}
		std::lock_guard<std::mutex> c (_llave);
		Patron& p = _pat[z - 1];
		if (i == 1) { _copia = p; return false; }
		if (i == 2) p = _copia;
		else {
			p.t = { Trozo () };
			if (i >= 3) {
				const int n = i == 6 ? 16 : i == 5 ? 4 : 2;
				p.t.clear ();
				for (int k = 0; k < n; k++) {
					Trozo t;
					t.sale = t.entra = k / (double) n;
					t.largo = 1. / n;
					if (i == 3) t.entra = (k + 1.) / n, t.veloz = -1;
					if (i == 4) t.veloz = .5;
					if (i == 5) t.veces = 1 << k;
					if (i == 6) t.vol = k % 2 ? -60 : 0;
					p.t.push_back (t);
				}
			}
		}
		_elegido = -1;
		_version++;
		if (z == (int) val (PATRON)) mandar.push_back ({ LARGO, p.bucle }), mandar.push_back ({ CLIC, p.clic * 100 });
		return false;
	}
	void raton (int z, int fase, float x, float y, bool mayus, bool alt) override;
	void pintar (Lienzo& l) override;

private:
	struct Salto { bool antes, dentro, luego; };
	double _sr = 48000, _gana = 1, _libre = 0;
	std::vector<float> _mem[2];
	size_t _w = 0, _mascara = 0;
	int _cual = -1, _en = 0;
	uint32_t _leida = 0;
	Patron _pat[10], _son, _copia;
	std::vector<Salto> _salta;
	mutable std::mutex _llave;
	std::atomic<uint32_t> _version { 1 };
	std::atomic<double> _fase { -1 };
	// ventana
	int _vista = 0, _elegido = -1, _llevo = -1;
	bool _lapiz = false;
	float _x0 = 0, _y0 = 0;
	Trozo _era;
	std::chrono::steady_clock::time_point _pulso {};

	/** Trae el patrón elegido si ha cambiado, sin esperar a la ventana. */
	void refresca ()
	{
		const int c = (int) val (PATRON);
		if (c == _cual && _leida == _version) return;
		std::unique_lock<std::mutex> l (_llave, std::try_to_lock);
		if (!l.owns_lock ()) return;
		_leida = _version;
		if (c != _cual) _gana = -1;
		_cual = c;
		_en = 0;
		if (c < 1) return;
		_son = _pat[c - 1];
		const int n = (int) _son.t.size ();
		_salta.assign (n, {});
		auto lejos = [] (double a) { a -= std::round (a); return std::fabs (a) > 2e-5; };
		auto fin = [] (const Trozo& t) { return t.entra + t.veloz * t.largo * comba (1. / t.veces, t.curva); };
		for (int i = 0; i < n; i++) {
			const Trozo &t = _son.t[i], &s = _son.t[(i + 1) % n];
			_salta[i].luego = _salta[(i + 1) % n].antes = lejos (fin (t) - s.entra);
			_salta[i].dentro = lejos (fin (t) - t.entra);
		}
	}
	double lee (int c, double hace) const
	{
		const int e = (int) hace;
		const double f = hace - e;
		const float* m = _mem[c].data ();
		const double b = m[(_w - e) & _mascara];
		if (f < 1e-6) return b;
		return b + f * (m[(_w - e - 1) & _mascara] - b);
	}
	double iman (double v, int reja, bool suelto) const { return suelto || val (IMAN) < .5 ? std::round (v * 1024) / 1024 : std::round (v * REJAS[(int) val (reja)]) / REJAS[(int) val (reja)]; }
};

constexpr float X0 = 113.5f, X1 = 1001, Y0 = 105, Y1 = 433, AN = X1 - X0, AL = Y1 - Y0;

void Rompedor::raton (int z, int fase, float x, float y, bool mayus, bool alt)
{
	if (z < 3) { if (!fase) _vista = z; return; }
	if (z == 3) { if (!fase) _lapiz = !_lapiz; return; }
	const int c = (int) val (PATRON) - 1;
	if (c < 0) return;
	std::lock_guard<std::mutex> cierra (_llave);
	auto& t = _pat[c].t;
	const double u = std::clamp ((x - X0) / AN, 0.f, .9999f);
	if (!fase) {
		_x0 = x, _y0 = y;
		const auto ya = std::chrono::steady_clock::now ();
		const bool doble = ya - _pulso < std::chrono::milliseconds (350);
		_pulso = ya;
		if (z == 10) {
			_llevo = -1;
			for (int i = 1; i < (int) t.size (); i++) { const float m = X0 + AN * (float) t[i].sale; if (x > m - 5 && x < m + 15) _llevo = i; }
			if (_llevo > 0 && (doble || alt)) {
				t[_llevo - 1].largo += t[_llevo].largo;
				t.erase (t.begin () + _llevo);
				_elegido = _llevo = -1;
				_version++;
				return;
			}
			if (_llevo < 0 && t.size () < 64) {
				const double s = iman (u, REJA_X, mayus);
				for (int i = 0; i < (int) t.size (); i++) {
					Trozo& a = t[i];
					if (s <= a.sale + 1e-3 || s >= a.sale + a.largo - 1e-3) continue;
					Trozo b = a;
					b.sale = s;
					b.largo = a.sale + a.largo - s;
					if (a.veces == 1 && a.curva == 0) { b.entra = a.entra + a.veloz * (s - a.sale); b.entra -= std::floor (b.entra); }
					else b.entra = s, b.veloz = 1, b.curva = 0, b.veces = 1;
					a.largo = s - a.sale;
					t.insert (t.begin () + i + 1, b);
					_llevo = i + 1;
					break;
				}
			}
			_elegido = _llevo;
			_version++;
		} else if (z == 11) {
			for (int i = 0; i < (int) t.size (); i++) if (u >= t[i].sale) _elegido = i;
		}
		if (_elegido >= 0 && _elegido < (int) t.size ()) _era = t[_elegido];
		return;
	}
	if (fase != 1 || _elegido < 0 || _elegido >= (int) t.size ()) return;
	Trozo& a = t[_elegido];
	const double dx = x - _x0, dy = _y0 - y;
	if (z == 10) {
		if (_elegido < 1) return;
		Trozo& b = t[_elegido - 1];
		const double s = std::clamp (iman (u, REJA_X, mayus), b.sale + 1 / 64., a.sale + a.largo - 1 / 64.);
		a.largo += a.sale - s;
		a.sale = s;
		b.largo = s - b.sale;
	} else if (z == 11 || z >= 20) {
		const bool campo = z >= 20, lado = !campo && std::fabs (dx) > std::fabs (dy);
		const int que = campo ? z - 20 : alt ? 2 : lado ? 1 : 0;
		const double k = campo ? dy : lado ? dx : dy, fino = mayus && campo ? .1 : 1;
		if (!campo) a = _era;
		if (_vista == 0) {
			if (que == 0) { double e = iman (_era.entra + (campo ? k / 400 * fino : k / AL), REJA_Y, mayus); a.entra = e - std::floor (e); }
			if (que == 1) a.veloz = std::clamp (mayus && !campo ? _era.veloz + k / 240 : campo ? _era.veloz + k * .059 * fino : _era.veloz + std::round (k / 15) * .0625, -8., 8.);
			if (que == 2) a.curva = std::clamp (_era.curva + k / 155 * fino, -1., 1.);
		} else if (_vista == 1) a.veces = std::clamp (_era.veces + (int) std::lround (k / (campo ? 12 : 45)), 1, 16);
		else {
			if (que == 0) {
				const double v = campo ? 0 : std::clamp (altura (_era.vol) + k / AL, 0., 1.);
				a.vol = std::clamp (campo ? _era.vol + k * .2 * fino : 20 * std::log10 (std::max (2 * v * v, 1e-3)), -60., 6.);
				a.vol = std::round (a.vol * 10) / 10;
			}
			if (que == 1) a.cuesta = std::clamp (std::round ((_era.cuesta + k * (campo ? .02 * fino : .00933)) * 100) / 100, -8., 8.);
			if (que == 2) a.comba = std::clamp (_era.comba + k / 155 * fino, -1., 1.);
		}
	}
	_version++;
}

const Color CIAN = Color::hex (0x62cff7), AZUL = Color::hex (0x3c87a5), GRIS = Color::hex (0x285c72);

void Rompedor::pintar (Lienzo& l)
{
	const Color tinte = Color::hex (_vista == 0 ? 0xff793a : _vista == 1 ? 0xff6be9 : 0xe0ce40);
	l.rect (0, 0, 1028, 452, Color::hex (0x030f17));
	l.rect (0, 452, 1028, 59, Color::hex (0x021e2b));
	l.redondo (12, 9, 210, 32, 5, Color::hex (0x0f1e31));
	const char* const vistas[] = { "Time", "Repeat", "Volume" };
	for (int i = 0; i < 3; i++) {
		const float x = 12 + 70.3f * i;
		if (i == _vista) l.redondo (x, 9, 69.5f, 32, 5, tinte);
		l.texto (vistas[i], x + 34.7f, 29.2f, 11, i == _vista ? Color::hex (0x0a0f14) : CIAN, Centro);
		zonas.push_back ({ Zona::Raton, i, x, 9, 70, 32 });
	}

	const int c = (int) val (PATRON) - 1;
	Patron p;
	if (c >= 0) { std::lock_guard<std::mutex> k (_llave); p = _pat[c]; }
	const int n = (int) p.t.size (), sel = c >= 0 && _elegido < n ? _elegido : -1;
	const double L = LARGOS[p.bucle];

	// arriba
	auto campo = [&] (const char* a, const std::string& b, float x, Color k) { l.texto (a, x, 20, 11, AZUL, Centro); l.texto (b, x, 37.5f, 13, k, Centro); };
	char b[40];
	if (sel >= 0) {
		const Trozo& t = p.t[sel];
		auto pon = [&] (int i, const char* a, const char* f, double v, float x) { snprintf (b, sizeof b, f, v); campo (a, b, x, tinte); zonas.push_back ({ Zona::Raton, 20 + i, x - 32, 9, 64, 32 }); };
		if (_vista == 0) { pon (0, "Input Beat", "%.2f", 1 + t.entra * L, 383); pon (1, "Speed", "%.2f %%", t.veloz * 100, 467.5f); pon (2, "Curve", "%.0f %%", t.curva * 100, 551); }
		else if (_vista == 1) pon (0, "Repeats", "%.0f", t.veces, 467.5f);
		else { pon (0, "Volume", "%.1f dB", t.vol, 383); pon (1, "Slope", "%.1f %%", t.cuesta * 100, 467.5f); pon (2, "Curve", "%.0f %%", t.comba * 100, 551); }
	}
	const std::string largo = params ()[LARGO].texto (val (LARGO));
	campo ("Length", "", 753, CIAN);
	l.texto (largo, 746, 37.5f, 13, CIAN, Centro);
	const float fx = 746 + l.ancho (largo, 13) / 2 + 9;
	for (float s : { -1.f, 1.f }) l.trazar ({ { fx - 3, 33 + s * 2.4f }, { fx, 33 + s * 5.2f }, { fx + 3, 33 + s * 2.4f } }, 1.1f, Color::hex (0x2a5266));
	zonas.push_back ({ Zona::Menu, LARGO, 718, 9, 70, 32 });
	campo ("De-click", params ()[CLIC].texto (val (CLIC)), 836.5f, CIAN);
	zonas.push_back ({ Zona::Vertical, CLIC, 806, 9, 62, 32, 0, 200 });
	l.rect (885, 14, 1, 22, Color::hex (0x22323c));
	campo ("Mix", params ()[MEZCLA].texto (val (MEZCLA)), 924, CIAN);
	zonas.push_back ({ Zona::Vertical, MEZCLA, 894, 9, 60, 32, 0, 200 });
	l.arco (994, 25, 8, 0, 2 * PI_F, 1.3f, CIAN.alfa (.8f));
	for (int i = -1; i < 2; i++) l.circulo (994 + 3.7f * i, 25, 1.1f, CIAN.alfa (.9f));
	zonas.push_back ({ Zona::Accion, 0, 984, 15, 20, 20 });

	// rejilla
	l.rect (X0, Y0, AN, AL, Color::hex (0x02131d));
	const Color raya = Color::hex (0x0a212c);
	const int rx = REJAS[(int) val (REJA_X)], ry = REJAS[(int) val (REJA_Y)];
	for (int i = 1; i <= rx; i++) l.rect (X0 + AN * i / rx - .5f, Y0, 1, AL, raya);
	if (_vista < 2) {
		l.texto ("Beat", 106, 93, 11, GRIS, Der);
		for (int i = 0; i <= ry; i++) l.rect (27, Y1 - AL * i / ry - .5f, 974, 1, raya);
		const int q = L < 1 ? 1 : (int) L;
		for (int i = 0; i < q; i++) {
			snprintf (b, sizeof b, "%d", i + 1);
			const float y = Y1 - AL * i / q;
			l.rect (98, y - 14, 12, 15, Color::hex (0x030f17));
			l.texto (b, 108, y - 3, 11, GRIS, Der);
		}
	} else {
		l.texto ("dB", 106, 93, 11, GRIS, Der);
		for (double d : { 6., 0., -6., -18. }) {
			const float y = Y1 - AL * (float) altura (d);
			snprintf (b, sizeof b, "%.0f", d);
			l.texto (b, 82, y + 4, 11, GRIS, Der);
			l.rect (85, y - .5f, 21, 1, Color::hex (0x143440));
			l.rect (X0, y - .5f, AN, 1, raya);
		}
	}
	if (c < 0) { l.rect (X0 - .5f, Y0, 1.2f, AL, Color::hex (0x2c5a6f)); }

	// los trozos
	if (c >= 0) {
		bool recto = true;
		for (auto& t : p.t) recto &= std::fabs (t.entra - t.sale) < 1e-6 && t.veloz == 1 && t.curva == 0 && (t.veces == 1);
		if (_vista < 2 && !recto) for (float a = 0; a < 1; a += .0045f) l.linea (X0 + AN * a, Y1 - AL * a, X0 + AN * (a + .0022f), Y1 - AL * (a + .0022f), .9f, Color::hex (0x42545d));
		const int W = (int) AN + 1;
		std::vector<float> alto (W + 1);
		std::vector<int> trozo (W + 1);
		auto valor = [&] (const Trozo& t, double u) {
			if (_vista == 2) return volumen (t, u);
			const double q = std::fmod (u * t.veces + 1e-9, 1.) / t.veces;
			double v = t.entra + t.veloz * t.largo * comba (q, t.curva);
			return v - std::floor (v + (v > .5 ? -1e-7 : 1e-7));
		};
		for (int i = 0, k = 0; i <= W; i++) {
			const double u = std::min (.99999, i / AN + 0.);
			while (k + 1 < n && p.t[k + 1].sale <= u) k++;
			const Trozo& t = p.t[k];
			alto[i] = Y1 - AL * (float) valor (t, std::clamp ((u - t.sale) / t.largo, 0., 1.));
			trozo[i] = k;
		}
		// resplandor por debajo de la línea
		l.recortar (X0, Y0, AN, AL);
		l.rect (X0, Y0, AN, AL, Pintura::funcion ([&, tinte] (float x, float y) {
			const int i = std::clamp ((int) (x - X0), 0, W);
			if (y < alto[i] - .5f || y > alto[i] + 260) return tinte.alfa (0);
			float h = (y - alto[i]) * (y - alto[i]);
			for (int q = 4; q <= 60; q += 4)
				for (int j : { i - q, i + q })
					if (j >= 0 && j <= W && trozo[j] == trozo[i]) { const float d = y - alto[j]; h = std::min (h, d * d + q * q); }
			return tinte.alfa ((trozo[i] == sel ? .48f : .33f) * std::exp (-h / 1000));
		}));
		l.sin_recorte ();
		for (int k = 0; k < n; k++) {
			const Trozo& t = p.t[k];
			const float g = k == sel ? 4.2f : 1.9f;
			std::vector<Punto> v;
			double antes = 0;
			const int N = std::max (8, (int) (t.largo * AN));
			auto echa = [&] { if (v.size () > 1) { l.trazar (v, g, tinte); if (k == sel) { l.circulo (v[0].x, v[0].y, g / 2, tinte); l.circulo (v.back ().x, v.back ().y, g / 2, tinte); } } v.clear (); };
			for (int i = 0; i <= N; i++) {
				const double u = std::min (i / (double) N, 1 - 1e-6), h = valor (t, u);
				const float x = X0 + AN * (float) (t.sale + t.largo * i / N), y = Y1 - AL * (float) h;
				if (i && _vista < 2) {
					const bool otra = (int) (u * t.veces) != (int) ((i - 1.) / N * t.veces);
					if (otra || std::fabs (h - antes) > .5) {
						const float ya = v.empty () ? y : v.back ().y;
						echa ();
						l.linea (x, otra ? ya : Y0, x, otra ? y : Y1, 1, tinte.alfa (.7f));
					}
				}
				v.push_back ({ x, y });
				antes = h;
			}
			echa ();
		}
		// marcas
		for (int k = 0; k < n; k++) {
			const float x = X0 + AN * (float) p.t[k].sale;
			const Color m = k == sel && k ? CIAN : Color::hex (0x2c5a6f);
			l.rect (x - .6f, k ? 84 : Y0, 1.3f, k ? Y1 - 84 : AL, m);
			if (!k) continue;
			Trazado q;
			q.mover (x - .6f, 84), q.linea (x + 12.5f, 71), q.linea (x + 12.5f, 87), q.linea (x - .6f, 100.5f);
			l.rellenar (q, m);
			const double t = 1 + p.t[k].sale * L;
			snprintf (b, sizeof b, std::fabs (t - std::round (t)) < .005 ? "%.0f" : std::fabs (t * 2 - std::round (t * 2)) < .005 ? "%.1f" : "%.2f", t);
			l.texto (b, x, 446, 11, k == sel ? CIAN : Color::hex (0x357088), Centro);
		}
		if (suena && _fase >= 0) l.rect (X0 + AN * (float) _fase.load () - .5f, Y0, 1.2f, AL, Color (1, 1, 1, .6f));
		zonas.push_back ({ Zona::Raton, 10, X0, 66, AN, 38 });
		zonas.push_back ({ Zona::Raton, 11, X0, Y0, AN, AL });
	}

	// patrones
	for (int i = 0; i < 11; i++) {
		const bool si = i == (int) val (PATRON);
		const float w = _lapiz ? 82 : 82.6f, x = 12 + 86.9f * i;
		l.redondo (x, 459, w, 46, 5, Color::hex (si ? 0x4ca6c8 : 0x0b2937));
		const Color t = si ? Color::hex (0x08141b) : CIAN;
		if (_lapiz && i) {
			snprintf (b, sizeof b, "%d", i);
			l.texto ("Pattern", x + 12, 478, 11, t);
			l.texto (b, x + 12, 493, 11, t);
			for (float s : { -1.f, 1.f }) l.trazar ({ { x + 64, 482 + s * 2.4f }, { x + 67, 482 + s * 5.2f }, { x + 70, 482 + s * 2.4f } }, 1.1f, t.alfa (.5f));
			zonas.push_back ({ Zona::Accion, i, x, 459, w, 46 });
		} else {
			l.texto (params ()[PATRON].pasos[i], x + w / 2, 486, 11, t, Centro);
			zonas.push_back ({ Zona::Opcion, PATRON, x, 459, w, 46, (double) i });
		}
	}
	if (_lapiz) l.redondo (973, 459, 43, 46, 5, Color::hex (0x4ca6c8));
	l.linea (989.5f, 487, 999, 477.5f, 2, _lapiz ? Color::hex (0x08141b) : CIAN);
	l.linea (988, 488.6f, 989.4f, 487.2f, 1, _lapiz ? Color::hex (0x08141b) : CIAN);
	zonas.push_back ({ Zona::Raton, 3, 973, 459, 43, 46 });
}

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Rompedor> (); }
