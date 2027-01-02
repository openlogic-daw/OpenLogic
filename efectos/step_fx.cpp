// Step FX: puerta, panorama, filtro, distorsión, modulación, eco y sala, movidos por tres filas de hasta 128 pasos y un panel XY.
#include "nucleo/phat.hpp"
#include "nucleo/phat_vista.hpp"
#include "nucleo/salas_step.hpp"
using namespace ol;
using namespace ol::phat;

namespace {
enum { F_ON, F_TIPO, F_CORTE, F_RES, F_MEZCLA,
	D_ON, D_EXC, D_SUCIO,
	M_ON, M_RETARDO, M_RITMO, M_PROF, M_VUELTA, M_MEZCLA,
	E_ON, E_FILTRO, E_VUELTA, E_CORTE, E_MEZCLA, E_NOTA, E_MSI, E_MSD, E_NI, E_ND,
	R_ON, R_TIPO, R_TIEMPO, R_MEZCLA,
	ENTRADA, MEZCLA, SALIDA,
	X_ON, X_POS, X_A, X_PA, X_B, X_PB,
	Y_ON, Y_POS, Y_A, Y_PA, Y_B, Y_PB,
	P_ON, P_A, P_PROF, P_RITMO, P_SWING, P_ATAQUE, P_CURVA, P_AGUANTE, P_SOLTAR, P_CURVA2, P_PASOS }; // y otros once por fila
constexpr int OTRA = P_PASOS - P_ON + 1, FILAS = 3, PASOS = 128;
enum { T_CORTE, T_RES, T_FMEZCLA, T_EXC, T_SUCIO, T_MRETARDO, T_MRITMO, T_MPROF, T_MVUELTA, T_MMEZCLA, T_EMEZCLA, T_EVUELTA, T_ECORTE, T_RMEZCLA, T_MEZCLA, T_SALIDA,
	T_FILA, DESTINOS = T_FILA + 6 * FILAS }; // de cada fila: profundidad, ritmo, swing, ataque, aguante y soltar
enum { G_PROF, G_RITMO, G_SWING, G_ATAQUE, G_AGUANTE, G_SOLTAR };
const int QUIEN[T_FILA] = { F_CORTE, F_RES, F_MEZCLA, D_EXC, D_SUCIO, M_RETARDO, M_RITMO, M_PROF, M_VUELTA, M_MEZCLA, E_MEZCLA, E_VUELTA, E_CORTE, R_MEZCLA, MEZCLA, SALIDA };
const int DE_FILA[6] = { P_PROF, P_RITMO, P_SWING, P_ATAQUE, P_AGUANTE, P_SOLTAR };
inline int quien (int d) { return d < T_FILA ? QUIEN[d] : DE_FILA[(d - T_FILA) % 6] + (d - T_FILA) / 6 * OTRA; }
/** A lo que va una fila: puerta que multiplica, puerta que suma, panorama y los mandos. */
enum { A_PUERTA, A_SUMA, A_PAN, A_MANDOS };
const char* const CORTOS[A_MANDOS + T_FILA] = { "Gate Mix", "Gate Add", "Pan", "Filt Cut", "Filt Res", "Filt Mix", "Dist Exciter", "Dist Dirt", "MFX Delay", "MFX Rate", "MFX Depth", "MFX F-back", "MFX Mix", "Delay Mix", "Delay Fback", "Delay Cut", "Rev Mix", "Mast Mix", "Mast Output" };
/** Tipos de filtro en el orden de los menús. */
const int FILTROS[34] = { LP12_SHARP, LP12_SMOOTH, LP12_EDGY, LP12_RICH, LP12_CLEAN, LP12_GRITTY, LP24_EDGY, LP24_RICH, BP6_SHARP, BP6_SMOOTH, BP6_EDGY, BP6_RICH, BP6_CLEAN, BP6_GRITTY, BP12_EDGY, BP12_RICH,
	HP6_SHARP, HP12_SMOOTH, HP12_EDGY, HP12_RICH, HP12_CLEAN, HP12_GRITTY, HP24_EDGY, HP24_RICH, PEINE_NEG, PEINE_PM, PEINE_POS, NOTCH, PEAKING, F_BITS, F_DIRT, F_MUESTRAS, F_GRIT, RING };
const int SALAS[9] = { 0, 1, 2, 3, 4, 5, 8, 6, 7 }; // del menú a su carta
/** Lo que dura un paso, en redondas. */
const double DIVISION[22] = { 1, .75, 2 / 3., .5, .375, 1 / 3., .25, .1875, 1 / 6., .125, .09375, 1 / 12., .0625, .046875, 1 / 24., .03125, .0234375, 1 / 48., .015625, .01171875, 1 / 96., .0078125 };
enum { B_PUERTA, B_PAN, B_FILTRO, B_EXC, B_SUCIO, B_MECE, B_ECO, B_SALA, BLOQUES };
constexpr int TROZO = 16;
/** Dibujos propios de patrón. */
enum { PROPIO, SENO, TRIANGULO, SUBE, BAJA, CUADRADA, CUADRADA_AZAR, TRIANGULO_AZAR, TODOS, MEDIOS, ALTERNOS, CRECE, MENGUA, PATRONES };
const char* const PATRON[PATRONES] = { "Custom", "Sine", "Triangle", "Ramp Up", "Ramp Down", "Square", "Random Square", "Random Triangle", "All Steps On", "All Steps Half", "Alternate", "Rise", "Fall" };

/** Retardo corto que se mece, con realimentación. */
struct Vaiven {
	void preparar (double sr) { _sr = sr; for (auto& l : _l) l.largo ((int) (.036 * sr) + 16); limpiar (); }
	void limpiar () { for (auto& l : _l) l.limpiar (); _f = 0; }
	void tic (const double* x, double* y, double retardo, double prof, double vuelta, double hz)
	{
		for (int c = 0; c < 2; c++) {
			y[c] = _l[c].hace ((retardo + 120 * prof * (1 + std::sin (PI2 * (_f + 6.5 * hz / 48000 + c * .25)))) * _sr / 48000);
			_l[c].mete (x[c] + vuelta * y[c]);
		}
		_f += hz / _sr; _f -= std::floor (_f);
	}
private:
	double _sr = 48000, _f = 0;
	Linea _l[2];
};

/** Eco de dos lados con el filtro dentro de la vuelta. */
struct Eco {
	void preparar (double sr)
	{
		_sr = sr;
		size_t n = 1;
		while (n < 12.1 * sr) n <<= 1;
		for (auto& l : _l) l.assign (n, 0.f);
		_m = n - 1; _usado = 0;
		limpiar ();
	}
	void limpiar ()
	{
		for (auto& l : _l) std::fill_n (l.begin (), std::min (_usado, l.size ()), 0.f);
		for (auto& c : _z) for (double& v : c) v = 0;
		_usado = _p = 0; _d[0] = _d[1] = -1; _mez = 1;
	}
	/** Retardos en muestras. */
	void pon (double i, double d, int tipo, double v)
	{
		const double q[2] = { i, d };
		if (_d[0] < 0) for (int c = 0; c < 2; c++) _d[c] = _a[c] = q[c];
		else if (_mez >= 1 && (q[0] != _d[0] || q[1] != _d[1])) { for (int c = 0; c < 2; c++) _a[c] = _d[c], _d[c] = q[c]; _mez = 0; }
		auto polo = [&] (double f) { const double w = std::tan (PI * std::min (f, .49 * _sr) / _sr); return w / (1 + w); };
		const double f = 20 * std::pow (1000, v);
		_t = tipo;
		_lp = polo (tipo == 1 ? 2 * f : f); _hp = polo (tipo == 1 ? f / 2 : tipo == 2 ? f : 300);
	}
	void tic (const double* x, double* y, double vuelta)
	{
		_mez = std::min (1., _mez + 1 / (.02 * _sr));
		for (int c = 0; c < 2; c++) {
			double v = lee (c, _d[c]);
			if (_mez < 1) v = _mez * v + (1 - _mez) * lee (c, _a[c]);
			if (_t != 2) { const double l = _z[c][0] + _lp * (v - _z[c][0]); _z[c][0] = 2 * l - _z[c][0]; v = l; }
			if (_t != 0) { const double l = _z[c][1] + _hp * (v - _z[c][1]); _z[c][1] = 2 * l - _z[c][1]; v -= l; }
			y[c] = v;
			_l[c][_p & _m] = (float) (x[c] + vuelta * v + 1e-20);
		}
		_p++; _usado = std::max (_usado, _p);
	}
private:
	double _sr = 48000, _z[2][2] = {}, _d[2] = { -1, -1 }, _a[2] = {}, _mez = 1, _lp = 1, _hp = 0;
	int _t = 0;
	std::vector<float> _l[2];
	size_t _m = 0, _p = 0, _usado = 0;
	double lee (int c, double d) const
	{
		d = std::clamp (d, 1., (double) _m - 2);
		const size_t n = (size_t) d;
		const double f = d - n;
		return _l[c][(_p - n) & _m] * (1 - f) + _l[c][(_p - n - 1) & _m] * f;
	}
};

/** Curva de un tramo: 0 recta; positiva, sale deprisa. */
inline double doblar (double t, double c)
{
	const double k = 1 + 1000 * c * c * c * c, a = c > 0 ? 1 / k : k;
	return t / (t + a * (1 - t) + 1e-12);
}

/** Pasos de una fila. La ventana los cambia mientras suenan. */
struct Fila {
	std::atomic<float> valor[PASOS], largo[PASOS];
	std::atomic<uint8_t> liga[PASOS], calla[PASOS];
	std::atomic<int> nombre { PROPIO };
	Fila () { for (int i = 0; i < PASOS; i++) valor[i] = 1, largo[i] = 1, liga[i] = 0, calla[i] = 0; }
	void copia (const Fila& o) { for (int i = 0; i < PASOS; i++) pon (i, o, i); nombre = o.nombre.load (); }
	void pon (int i, const Fila& o, int j) { valor[i] = o.valor[j].load (); largo[i] = o.largo[j].load (); liga[i] = o.liga[j].load (); calla[i] = o.calla[j].load (); }
};

/** Una fila lista para tocar: con sus mandos ya modulados. */
struct Marcha {
	const Fila* f = nullptr;
	double T = .0625, swing = 0, a = 0, h = .5, r = .25, ca = 0, cr = 0;
	int pasos = 16;
	bool doble = false; // de −1 a 1 en vez de 0 a 1
	int toca = 0;
	double v (int i) const { const double x = f->valor[i].load (std::memory_order_relaxed); return doble ? 2 * x - 1 : x; }
	double junta (int i, int j) const
	{
		const double d = 1 - a - h, s = d + a;
		return v (i) + (v (j) - v (i)) * (s > 0 ? d / s : 1);
	}
	/** w: redondas desde el principio de la canción; da el valor dw después, sin salir del tramo en que está ahora. */
	double en (double w, double dw)
	{
		const double larga = pasos * T;
		double x = (w - std::floor (w / larga) * larga) / T;
		int i = std::min ((int) x, pasos - 1);
		const int par = i & ~1;
		double u = x - par;
		double du = dw / T;
		if (u < 1 + swing) { i = par; u /= 1 + swing; du /= 1 + swing; }
		else { i = std::min (par + 1, pasos - 1); u = (u - 1 - swing) / std::max (1e-9, 1 - swing); du /= std::max (1e-9, 1 - swing); }
		toca = i;
		const int ant = (i + pasos - 1) % pasos, sig = (i + 1) % pasos;
		const bool callado = f->calla[i], viene = f->liga[ant] && !f->calla[ant], va = f->liga[i] && !callado;
		const double L = std::max (.001f, f->largo[i].load (std::memory_order_relaxed)), fin = a + h;
		u /= L; du /= L;
		const double de = viene ? junta (ant, i) : 0, x0 = callado ? 0 : v (i);
		if (u < a - 1e-9) return de + (x0 - de) * doblar (std::min (1., (u + du) / a), ca);
		if (u < fin - 1e-9) return x0;
		u += du;
		if (va) return u >= 1 ? junta (i, sig) : x0 + (junta (i, sig) - x0) * (u - fin) / std::max (1e-9, 1 - fin);
		return u < fin + r ? x0 * doblar (1 - (u - fin) / r, cr) : 0;
	}
};

class Step final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Step FX", "Fx|Modulation", { 0x4f4c5374, 0x65704658, 0x20202020, 0x20000001 }, 1028, 706, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> si = { "Off", "On" },
			filtro = { "LP 12dB Sharp", "LP 12dB Smooth", "LP 12dB Edgy", "LP 12dB Rich", "LP 12dB Clean", "LP 12dB Gritty", "LP 24dB Edgy", "LP 24dB Rich", "BP 6dB Sharp", "BP 6dB Smooth", "BP 6dB Edgy", "BP 6dB Rich", "BP 6dB Clean", "BP 6dB Gritty", "BP 12dB Edgy", "BP 12dB Rich",
				"HP 6dB Sharp", "HP 12dB Smooth", "HP 12dB Edgy", "HP 12dB Rich", "HP 12dB Clean", "HP 12dB Gritty", "HP 24dB Edgy", "HP 24dB Rich", "Comb Neg", "Comb PM", "Comb Pos", "Notch", "Peaking", "Bit Crusher", "Dirt", "Downsampler", "Grit", "Ring Mod" },
			nota = { "1/1", "1/2 D", "1/1 T", "1/2", "1/4 D", "1/2 T", "1/4", "1/8 D", "1/4 T", "1/8", "1/16 D", "1/8 T", "1/16", "1/32 D", "1/16 T", "1/32", "1/64 D", "1/32 T", "1/64", "1/128 D", "1/64 T", "1/128" },
			eco = { "1/64 T", "1/64", "1/32 T", "1/64 D", "1/32", "1/16 T", "1/32 D", "1/16", "1/8 T", "1/16 D", "1/8", "1/4 T", "1/8 D", "1/4", "1/2 T", "1/4 D", "1/2", "1/1 T", "1/2 D", "1/1", "2/1 T", "1/1 D", "2/1", "4/1 T", "2/1 D", "4/1", "8/1 T", "4/1 D", "8/1", "16/1 T", "8/1 D", "16/1" },
			mandos = { "Filter Cutoff", "Filter Resonance", "Filter Mix", "Distortion Exciter", "Distortion Dirt", "Mod FX Delay", "Mod FX Rate", "Mod FX Depth", "Mod FX Feedback", "Mod FX Mix", "Delay Mix", "Delay Feedback", "Delay Cutoff", "Reverb Mix", "Master Mix", "Master Output" };
		static const std::vector<const char*> fila = [] { auto v = mandos; v.insert (v.begin (), { "Gate Mix", "Gate Add", "Pan" }); return v; } ();
		static const std::vector<const char*> todos = [] {
			auto v = mandos;
			v.insert (v.begin (), { "None", "Pan" });
			for (auto n : { "Step Mod 1 Depth", "Step Mod 1 Rate", "Step Mod 1 Swing", "Step Mod 1 Attack", "Step Mod 1 Hold", "Step Mod 1 Release", "Step Mod 2 Depth", "Step Mod 2 Rate", "Step Mod 2 Swing", "Step Mod 2 Attack", "Step Mod 2 Hold", "Step Mod 2 Release",
				"Step Mod 3 Depth", "Step Mod 3 Rate", "Step Mod 3 Swing", "Step Mod 3 Attack", "Step Mod 3 Hold", "Step Mod 3 Release" }) v.push_back (n);
			return v;
		} ();
		auto pct = [] (const char* n, double d) { return Param { n, "%", 0, 100, d, Escala::Lineal, 0 }; };
		auto dos = [] (const char* n, double d) { return Param { n, "%", -100, 100, d, Escala::Lineal, 0 }; };
		auto hz = [] (const char* n) { return Param { n, "Hz", 20, 20000, 632.455532, Escala::Log, 1 }; };
		auto on = [&] (const char* n, double d) { return Param { n, "", 0, 1, d, Escala::Pasos, 0, si }; };
		auto lista = [] (const char* n, double d, const std::vector<const char*>& v) { return Param { n, "", 0, (double) v.size () - 1, d, Escala::Pasos, 0, v }; };
		auto quebrado = [] (Param p, std::vector<double> v) { p.puntos = std::move (v); return p; };
		static const std::vector<Param> p = [&] {
			std::vector<Param> v = {
				on ("Filter On/Off", 0), lista ("Filter Type", 1, filtro), hz ("Filter Cutoff"), pct ("Filter Resonance", 0), pct ("Filter Mix", 100),
				on ("Distortion On/Off", 0), pct ("Exciter", 0), pct ("Dirt", 0),
				on ("Mod FX On/Off", 0), { "Mod FX Delay", "ms", .0245, 29.9787, 15.0016 }, quebrado ({ "Mod FX Rate", "Hz", 0, 20, .4, Escala::Lineal, 2 }, { 0, 2, 20 }), pct ("Mod FX Depth", 50), { "Mod FX Feedback", "%", 0, 95, 0, Escala::Lineal, 0 }, pct ("Mod FX Mix", 50),
				on ("Delay On/Off", 0), lista ("Delay Filter", 0, { "LP", "BP", "HP", "LP+LoCut" }), pct ("Delay Feedback", 0), hz ("Delay Cutoff"), pct ("Delay Mix", 50), on ("Delay Sync", 1), { "Delay Time L", "ms", 42, 6000, 500, Escala::Log }, { "Delay Time R", "ms", 42, 6000, 500, Escala::Log }, lista ("Delay Note L", 13, eco), lista ("Delay Note R", 13, eco),
				on ("Reverb On/Off", 0), lista ("Reverb Type", 0, { "Default", "Room", "Hall", "Ambience", "Chamber", "Plate", "Space", "Spring", "Reverse" }), quebrado ({ "Reverb Time", "ms", 200, 20000, 3400, Escala::Lineal, 0 }, { 200, 1800, 3400, 5000, 20000 }), pct ("Reverb Mix", 50),
				{ "Input", "dB", -30, 30, 0 }, pct ("Mix", 100), pct ("Output", 77),
				on ("X On/Off", 1), pct ("X", 0), lista ("X Target 1", 0, todos), dos ("X Depth 1", 0), lista ("X Target 2", 0, todos), dos ("X Depth 2", 0),
				on ("Y On/Off", 1), pct ("Y", 0), lista ("Y Target 1", 0, todos), dos ("Y Depth 1", 0), lista ("Y Target 2", 0, todos), dos ("Y Depth 2", 0),
			};
			static const char* const N[FILAS][OTRA] = {
#define FILA(n) { "Step Mod " n " On/Off", "Step Mod " n " Target", "Step Mod " n " Depth", "Step Mod " n " Rate", "Step Mod " n " Swing", "Step Mod " n " Attack", "Step Mod " n " Attack Curve", "Step Mod " n " Hold", "Step Mod " n " Release", "Step Mod " n " Release Curve", "Step Mod " n " Steps" }
				FILA ("1"), FILA ("2"), FILA ("3") };
#undef FILA
			for (int k = 0; k < FILAS; k++) {
				const char* const* n = N[k];
				auto fino = [] (const char* m, double d) { return Param { m, "%", 0, 100, d }; };
				for (auto& q : { on (n[0], 0), lista (n[1], k == 2 ? A_PAN : A_PUERTA, fila), dos (n[2], 0), lista (n[3], 12, nota), Param { n[4], "%", 0, 100, 0 }, fino (n[5], 0), dos (n[6], 0), fino (n[7], 50), fino (n[8], 25), dos (n[9], 0), Param { n[10], "", 1, PASOS, 16, Escala::Pasos, 0 } }) v.push_back (q);
			}
			return v;
		} ();
		return p;
	}
	double cola () const override { return std::max (val (R_ON) > .5 ? val (R_TIEMPO) * .002 : 0, val (E_ON) > .5 ? 8 : .5); }

	void guardar (std::vector<uint8_t>& o) const override
	{
		o.push_back (1);
		for (auto& b : _orden) o.push_back (b);
		o.push_back (_elegida);
		for (auto& f : _fila) {
			o.push_back (f.nombre);
			for (int i = 0; i < PASOS; i++) {
				for (const float x : { f.valor[i].load (), f.largo[i].load () }) { const int q = (int) std::lround (std::clamp (x, 0.f, 1.f) * 65535); o.push_back (q & 255); o.push_back (q >> 8); }
				o.push_back (f.liga[i] | f.calla[i] << 1);
			}
		}
	}
	void cargar (const uint8_t* d, size_t n) override
	{
		if (n < 1 + BLOQUES + 1 + FILAS * (1 + 5 * PASOS) || *d++ != 1) return;
		int visto = 0;
		for (int i = 0; i < BLOQUES; i++) if (d[i] < BLOQUES) visto |= 1 << d[i];
		if (visto == (1 << BLOQUES) - 1) for (int i = 0; i < BLOQUES; i++) _orden[i] = d[i];
		d += BLOQUES;
		_elegida = std::min<int> (*d++, FILAS - 1);
		for (auto& f : _fila) {
			f.nombre = std::min<int> (*d++, PATRONES - 1);
			for (int i = 0; i < PASOS; i++, d += 5) { f.valor[i] = (d[0] | d[1] << 8) / 65535.f; f.largo[i] = (d[2] | d[3] << 8) / 65535.f; f.liga[i] = d[4] & 1; f.calla[i] = d[4] >> 1 & 1; }
		}
	}

	void preparar (double sr) override
	{
		_sr = sr;
		_filtro.preparar (sr); _vaiven.preparar (sr); _eco.preparar (sr); _sala.preparar (sr);
		limpiar ();
	}
	void limpiar () override
	{
		_filtro.limpiar (); _vaiven.limpiar (); _eco.limpiar (); _sala.limpiar ();
		for (auto& d : _sucio) for (auto& c : d) c.limpiar ();
		for (double& s : _sube) s = -1;
		_antes[0] = -1; _ent = -1; _pu = -1; _libre = 0;
	}

	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const bool anda = suena;
		const double por = tempo / 240 / _sr; // redondas por muestra
		if (anda) _libre = posicion / 4;
		for (int i = 0; i < n; i += TROZO) {
			const int k = std::min (TROZO, n - i);
			double x[TROZO][2];
			for (int j = 0; j < k; j++) for (int c = 0; c < 2; c++) x[j][c] = in[c][i + j];
			trozo (x, k, _libre, por);
			_libre += k * por;
			for (int j = 0; j < k; j++) for (int c = 0; c < 2; c++) out[c][i + j] = (float) x[j][c];
		}
	}

	std::vector<std::pair<int, double>> seguir (int i) override;
	void raton (int z, int fase, float x, float y, bool mayus, bool alt) override;
	std::vector<const char*> acciones (int z) override;
	bool accion (int z, int i) override;
	void pintar (Lienzo& l) override;

private:
	double _sr = 48000;
	std::atomic<int> _orden[BLOQUES] = { { 0 }, { 1 }, { 2 }, { 3 }, { 4 }, { 5 }, { 6 }, { 7 } }, _elegida { 0 }, _toca[FILAS] = {};
	Fila _fila[FILAS], _cortado;
	bool _hay = false; // algo en el portapapeles
	double _copia[6] = {};
	Filtro _filtro;
	Distorsion _sucio[2][2];
	Vaiven _vaiven;
	Eco _eco;
	Sala _sala;
	int _carta = -1;
	double _sube[BLOQUES] = {}, _antes[T_FILA] = {}, _ent = -1, _libre = 0, _pu = -1, _pan = 0;
	std::atomic<float> _ahora[DESTINOS] = {};

	double normal (int i) const { return params ()[i].a_normal (val (i)); }
	static void mueve (double* v, int d, double q) { v[d] = std::clamp (v[d] + q, 0., 1.); }
	double fila (int k, int q) const { return val (q + k * OTRA); }

	void trozo (double (*x)[2], int k, double w, double por)
	{
		w += .02 * por; // que un paso que cae justo aquí no se quede atrás por el redondeo
		// dónde está cada mando: su sitio, lo que mueve el panel y lo que mueven las filas
		double v[DESTINOS], pan = 0;
		for (int d = 0; d < DESTINOS; d++) v[d] = normal (quien (d));
		for (int b : { X_ON, Y_ON }) if (val (b) > .5) for (int c : { 2, 4 }) if (const int d = (int) val (b + c)) {
			const double q = val (b + c + 1) * .01 * val (b + 1) * .01;
			if (d == 1) pan += q;
			else mueve (v, d - 2, q * (d - 2 >= T_FILA && (d - 2 - T_FILA) % 6 == G_PROF ? .5 : 1));
		}
		Marcha m[FILAS];
		double prof[FILAS];
		bool puerta = false;
		for (int r = 0; r < FILAS; r++) {
			const double* g = v + T_FILA + 6 * r;
			Marcha& a = m[r];
			const int va = (int) fila (r, P_A);
			a.f = &_fila[r];
			a.T = DIVISION[std::clamp ((int) std::lround (g[G_RITMO] * 21), 0, 21)];
			a.swing = std::min (.999, g[G_SWING]);
			const double s = std::max (1., g[G_ATAQUE] + g[G_AGUANTE] + g[G_SOLTAR]);
			a.a = g[G_ATAQUE] / s; a.h = g[G_AGUANTE] / s; a.r = g[G_SOLTAR] / s;
			a.ca = fila (r, P_CURVA) * .005; a.cr = fila (r, P_CURVA2) * .005;
			a.pasos = (int) fila (r, P_PASOS);
			a.doble = va == A_PAN;
			prof[r] = 2 * g[G_PROF] - 1;
			const bool si = fila (r, P_ON) > .5;
			if (!si || va > A_PAN) {
				const double e = a.en (w, TROZO * por);
				if (si) mueve (v, va - A_MANDOS, e * prof[r]);
			}
			if (si && va <= A_SUMA) puerta = true;
		}
		// los mandos que se mueven llegan con 2,5 ms de retraso, suavizados
		if (_antes[0] < 0) for (int d = 0; d < T_FILA; d++) _antes[d] = v[d];
		const double corre = 1 - std::exp (-k / (.0026 * _sr));
		for (int d = 0; d < T_FILA; d++) v[d] = std::fabs (v[d] - _antes[d]) < 1e-6 ? v[d] : _antes[d] + (v[d] - _antes[d]) * corre;
		for (int d = 0; d < DESTINOS; d++) _ahora[d] = (float) v[d];

		// puerta y panorama: un valor por trozo, unidos con rectas
		double pu = -1;
		for (int r = 0; r < FILAS; r++) {
			const int va = (int) fila (r, P_A);
			if (fila (r, P_ON) < .5 || va > A_PAN) continue;
			const double d = prof[r];
			const double e = m[r].en (w, TROZO * por);
			if (va == A_PAN) pan -= d * e;
			else if (va == A_SUMA) pu = std::max (0., pu) + d * e;
			else pu = (pu < 0 ? 1 : pu) * (d >= 0 ? 1 - d + d * e : 1 + d * e);
		}
		pu = puerta ? std::clamp (pu, 0., 1.) : 1; pan = std::clamp (pan, -1., 1.);
		for (int r = 0; r < FILAS; r++) _toca[r] = m[r].toca;

		double seco[TROZO][2];
		const double ent = db (val (ENTRADA));
		if (_ent < 0) _ent = ent;
		for (int j = 0; j < k; j++) for (int c = 0; c < 2; c++) { seco[j][c] = x[j][c]; x[j][c] *= _ent + (ent - _ent) * (j + 1) / k; }
		_ent = ent;
		if (_pu < 0) _pu = pu, _pan = pan;
		for (auto& o : _orden) bloque (o, x, k, v, pu, pan);
		_pu = pu; _pan = pan;
		for (int j = 0; j < k; j++) {
			const double f = (j + 1.) / k, z = va (T_MEZCLA, v, f), g = 2.0508 * std::pow (va (T_SALIDA, v, f), 2.736);
			for (int c = 0; c < 2; c++) x[j][c] = (seco[j][c] + z * (x[j][c] - seco[j][c])) * g;
		}
		for (int d = 0; d < T_FILA; d++) _antes[d] = v[d];
	}
	double va (int d, const double* v, double f) const { return _antes[d] + (v[d] - _antes[d]) * f; }

	void bloque (int b, double (*x)[2], int k, const double* v, double pu, double pan)
	{
		if (b == B_PUERTA) {
			if (pu < 1 || _pu < 1) for (int j = 0; j < k; j++) for (int c = 0; c < 2; c++) x[j][c] *= _pu + (pu - _pu) * j / TROZO;
			return;
		}
		if (b == B_PAN) {
			if (pan || _pan) for (int j = 0; j < k; j++) {
				const double p = _pan + (pan - _pan) * j / TROZO, q = std::fabs (p);
				const int de = p > 0 ? 0 : 1;
				const double s = x[j][de];
				x[j][de] = (1 - q * q) * s;
				x[j][1 - de] += (1 - (1 - q) * (1 - q)) * s;
			}
			return;
		}
		static const int LLAVE[BLOQUES] = { -1, -1, F_ON, D_ON, D_ON, M_ON, E_ON, R_ON };
		const bool meta = val (LLAVE[b]) > .5;
		if (_sube[b] < 0) _sube[b] = meta;
		if (_sube[b] <= 0) {
			if (!meta) return;
			borra (b);
		}
		const double paso = 1 / (.005 * _sr);
		double g[TROZO];
		for (int j = 0; j < k; j++) g[j] = _sube[b] = tope (_sube[b] + (meta ? paso : -paso), 0, 1);
		auto funde = [&] (int j, const double* y, double m = 1) { for (int c = 0; c < 2; c++) x[j][c] += g[j] * m * (y[c] - x[j][c]); };
		/** Mezcla de eco y sala: hasta la mitad el seco no baja. */
		auto suma = [&] (int j, const double* y, double m) { const double s = std::min (1., 2 * (1 - m)); for (int c = 0; c < 2; c++) x[j][c] += g[j] * (s * x[j][c] + m * y[c] - x[j][c]); };
		switch (b) {
		case B_FILTRO: {
			const auto t = Filtro::tono (FILTROS[(int) val (F_TIPO)], v[T_CORTE], v[T_RES], 0, _sr);
			for (int j = 0; j < k; j++) { double y[2] = { x[j][0], x[j][1] }; _filtro.tic (y, t); funde (j, y, va (T_FMEZCLA, v, (j + 1.) / k)); }
			break;
		}
		case B_EXC: case B_SUCIO: {
			const int q = b == B_SUCIO;
			const auto t = Distorsion::tono (q ? D_DIRT : D_EXCITER, v[q ? T_SUCIO : T_EXC], _sr);
			if (t.a <= 0) break;
			for (int j = 0; j < k; j++) { const double y[2] = { _sucio[q][0].tic (x[j][0], t), _sucio[q][1].tic (x[j][1], t) }; funde (j, y); }
			break;
		}
		case B_MECE: {
			const double hz = Mece::ritmo (v[T_MRITMO]);
			for (int j = 0; j < k; j++) {
				const double f = (j + 1.) / k;
				double y[2];
				_vaiven.tic (x[j], y, 1.177 + 1437.824 * va (T_MRETARDO, v, f), va (T_MPROF, v, f), .95 * va (T_MVUELTA, v, f), hz);
				funde (j, y, va (T_MMEZCLA, v, f));
			}
			break;
		}
		case B_ECO: {
			// las notas del eco van de 1/96 a 16 redondas, las mismas divisiones repetidas
			static const double NOTA[32] = { 1 / 96., 1 / 64., 1 / 48., 3 / 128., 1 / 32., 1 / 24., 3 / 64., 1 / 16., 1 / 12., 3 / 32., 1 / 8., 1 / 6., 3 / 16., 1 / 4., 1 / 3., 3 / 8., 1 / 2., 2 / 3., 3 / 4., 1, 4 / 3., 3 / 2., 2, 8 / 3., 3, 4, 16 / 3., 6, 8, 32 / 3., 12, 16 };
			double d[2];
			for (int c = 0; c < 2; c++) d[c] = std::min (12., val (E_NOTA) > .5 ? NOTA[(int) val (E_NI + c)] * 240 / tempo : val (E_MSI + c) * .001) * _sr;
			_eco.pon (d[0], d[1], (int) val (E_FILTRO), v[T_ECORTE]);
			for (int j = 0; j < k; j++) { const double f = (j + 1.) / k; double y[2]; _eco.tic (x[j], y, va (T_EVUELTA, v, f)); suma (j, y, va (T_EMEZCLA, v, f)); }
			break;
		}
		case B_SALA: {
			const int c = SALAS[(int) val (R_TIPO)];
			if (c != _carta) { if (_carta >= 0) _sala.limpiar (); _carta = c; }
			const double z = normal (R_TIEMPO) * 4;
			const int i = std::min (3, (int) z);
			_sala.pon (salas_step ()[c], CAIDA_STEP[c][i] + (CAIDA_STEP[c][i + 1] - CAIDA_STEP[c][i]) * (z - i));
			for (int j = 0; j < k; j++) { double y[2]; _sala.tic (x[j], y); suma (j, y, va (T_RMEZCLA, v, (j + 1.) / k)); }
			break;
		}
		}
	}
	void borra (int b)
	{
		switch (b) {
		case B_FILTRO: _filtro.limpiar (); break;
		case B_EXC: case B_SUCIO: for (auto& c : _sucio[b == B_SUCIO]) c.limpiar (); break;
		case B_MECE: _vaiven.limpiar (); break;
		case B_ECO: _eco.limpiar (); break;
		case B_SALA: _sala.limpiar (); break;
		default: break;
		}
	}

	// ---- ventana
	Mirada _mira;
	int _coge = -1, _borde = -1, _pinta = 0;
	bool _pone = false, _ordena = false;
	float _lleva = 0, _desde = 0, _corre = 0;

	static constexpr float ANCHO_PASO = 59, X0 = 12, ALTO0 = 502, ALTO1 = 586;
	void sitios (float* a, float* w) const
	{
		static const float W[BLOQUES] = { 80, 80, 90, 100, 80, 100, 90, 100 };
		float x = 141;
		for (int i = 0; i < BLOQUES; i++) a[i] = x, w[i] = W[_orden[i]], x += w[i] + 3;
	}
	void tocado () { _fila[_elegida].nombre = PROPIO; cambios.fetch_add (1); }
	float tope_corre () const { const int n = (int) fila (_elegida, P_PASOS); return n > 16 ? std::max (0.f, ANCHO_PASO * (n + 1) - 1028) : 0; }
	void dibuja (int k, int cual);
	void mando (Lienzo& l, int d, const char* t, float x, float y, bool vivo, bool doble = false) { perilla (*this, l, quien (d), t, x, y, vivo, _mira, doble, aro (d)); }
	void titulo (Lienzo& l, int llave, const char* t, float x, float y)
	{
		const bool vivo = llave < 0 || val (llave) > .5;
		if (llave >= 0) boton_encender (*this, l, llave, x, y);
		l.texto (t, llave < 0 ? x : x + 16, y + 7.2f, 20.6f, apaga (TITULO, vivo), Izq);
	}
	/** Hasta dónde llevan a un mando el panel y las filas, y dónde está ahora. */
	Mueve aro (int d) const
	{
		Mueve m;
		const double n = normal (quien (d));
		double a = n, b = n;
		auto suma = [&] (double q) { m.si = true; a += std::min (q, 0.); b += std::max (q, 0.); };
		const double medio = d >= T_FILA && (d - T_FILA) % 6 == G_PROF ? .005 : .01;
		for (int z : { X_ON, Y_ON }) if (val (z) > .5) for (int c : { 2, 4 }) if (val (z + c) == d + 2 && val (z + c + 1) != 0) suma (val (z + c + 1) * medio);
		for (int k = 0; k < FILAS; k++) if (fila (k, P_ON) > .5 && fila (k, P_A) == d + A_MANDOS && fila (k, P_PROF) != 0) suma (fila (k, P_PROF) * .01);
		m.a = a; m.b = b; m.ahora = _ahora[d];
		if (!suena) { // en reposo, donde lo deja el panel
			double v[DESTINOS] = {};
			v[d] = n;
			for (int z : { X_ON, Y_ON }) if (val (z) > .5) for (int c : { 2, 4 }) if (val (z + c) == d + 2) mueve (v, d, val (z + c + 1) * medio * val (z + 1) * .01);
			m.ahora = (float) v[d];
		}
		return m;
	}
	void pinta_filas (Lienzo& l);
	void pinta_pasos (Lienzo& l);
};
enum { Z_XY, Z_PASOS, Z_CURVA, Z_FILA, Z_ANTES = Z_FILA + FILAS, Z_SIGUE, Z_ORDEN, Z_PATRON = Z_ORDEN + BLOQUES, Z_OBRA };

std::vector<std::pair<int, double>> Step::seguir (int i)
{
	const int k = (i - P_ON) / OTRA, q = i < P_ON ? -1 : (i - P_ON) % OTRA + P_ON;
	if (q != P_ATAQUE && q != P_AGUANTE && q != P_SOLTAR) return {};
	// entre los tres no pasan del paso entero: ceden los otros dos
	double sobra = fila (k, P_ATAQUE) + fila (k, P_AGUANTE) + fila (k, P_SOLTAR) - 100;
	std::vector<std::pair<int, double>> o;
	static const int CEDE[3][2] = { { P_AGUANTE, P_SOLTAR }, { P_SOLTAR, P_ATAQUE }, { P_AGUANTE, P_ATAQUE } };
	for (int c : CEDE[q == P_ATAQUE ? 0 : q == P_AGUANTE ? 1 : 2]) if (sobra > 1e-6) { const double v = fila (k, c), n = std::max (0., v - sobra); sobra -= v - n; o.push_back ({ c + k * OTRA, n }); }
	return o;
}

/** Pone en la fila k uno de los dibujos propios. */
void Step::dibuja (int k, int cual)
{
	Fila& f = _fila[k];
	static unsigned s = 12345;
	auto azar = [] { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.f; };
	float x[16], ult = azar ();
	bool suave = cual == SENO || cual == TRIANGULO || cual == TRIANGULO_AZAR;
	for (int i = 0; i < 16; i++) {
		const float t = i / 16.f;
		switch (cual) {
		case SENO: x[i] = .5f + .5f * std::sin (2 * PI_F * t); break;
		case TRIANGULO: x[i] = t < .25f ? .5f + 2 * t : t < .75f ? 1.5f - 2 * t : 2 * t - 1.5f; break;
		case SUBE: case CRECE: x[i] = cual == SUBE ? i / 15.f : (i % 4 + 1) * .25f; break;
		case BAJA: case MENGUA: x[i] = cual == BAJA ? 1 - i / 15.f : 1 - (i % 4) * .25f; break;
		case CUADRADA: x[i] = i < 8; break;
		case CUADRADA_AZAR: if (i % 2 == 0) ult = azar (); x[i] = ult; break;
		case TRIANGULO_AZAR: x[i] = azar (); break;
		case MEDIOS: x[i] = .5f; break;
		case ALTERNOS: x[i] = i % 2 ? .25f : 1; break;
		default: x[i] = 1;
		}
	}
	for (int i = 0; i < PASOS; i++) f.valor[i] = x[i % 16], f.largo[i] = 1, f.liga[i] = suave, f.calla[i] = 0;
	f.nombre = cual;
	const int o = k * OTRA;
	const bool lleno = cual >= SUBE && cual <= CUADRADA_AZAR;
	for (auto& q : { std::pair<int, double> { P_PASOS, 16 }, { P_ATAQUE, suave ? 50 : 0 }, { P_AGUANTE, suave ? 0 : lleno ? 100 : 50 }, { P_SOLTAR, suave ? 50 : lleno ? 0 : 25 }, { P_CURVA, 0 }, { P_CURVA2, 0 } }) mandar.push_back ({ q.first + o, q.second });
	cambios.fetch_add (1);
}

std::vector<const char*> Step::acciones (int z)
{
	if (z == Z_OBRA) return { "Random Full", "Random Deviation", "Shift Left", "Shift Right", "Double Note Length", "Reverse", "Invert", "Append Duplicate", "Append Reverse Duplicate" };
	std::vector<const char*> v = { "Recall Default", "Copy", "Paste" };
	v.insert (v.end (), PATRON + 1, PATRON + PATRONES);
	return v;
}
bool Step::accion (int z, int i)
{
	const int k = _elegida, o = k * OTRA, n = (int) fila (k, P_PASOS);
	Fila& f = _fila[k];
	static const int COPIA[6] = { P_PASOS, P_ATAQUE, P_AGUANTE, P_SOLTAR, P_CURVA, P_CURVA2 };
	if (z == Z_PATRON) {
		if (i == 0) { dibuja (k, TODOS); f.nombre = PROPIO; }
		else if (i == 1) { _cortado.copia (f); for (int q = 0; q < 6; q++) _copia[q] = fila (k, COPIA[q]); _hay = true; }
		else if (i == 2) { if (_hay) { f.copia (_cortado); for (int q = 0; q < 6; q++) mandar.push_back ({ COPIA[q] + o, _copia[q] }); cambios.fetch_add (1); } }
		else dibuja (k, i - 2);
		return false;
	}
	Fila a;
	a.copia (f);
	static unsigned s = 777;
	auto azar = [] { s = s * 1664525u + 1013904223u; return (s >> 8) / 16777216.f; };
	switch (i) {
	case 0: for (int j = 0; j < n; j++) f.valor[j] = azar (); break;
	case 1: for (int j = 0; j < n; j++) f.valor[j] = std::clamp (f.valor[j] + .3f * (azar () - .5f), 0.f, 1.f); break;
	case 2: for (int j = 0; j < n; j++) f.pon (j, a, (j + 1) % n); break;
	case 3: for (int j = 0; j < n; j++) f.pon (j, a, (j + n - 1) % n); break;
	case 4: mandar.push_back ({ P_RITMO + o, std::max (0., fila (k, P_RITMO) - 3) }); return false;
	case 5: for (int j = 0; j < n; j++) { f.pon (j, a, n - 1 - j); f.liga[j] = a.liga[(2 * n - 2 - j) % n].load (); } break;
	case 6: for (int j = 0; j < n; j++) f.valor[j] = 1 - f.valor[j]; break;
	default: {
		const int m = std::min (2 * n, PASOS);
		for (int j = n; j < m; j++) { f.pon (j, a, i == 7 ? j - n : 2 * n - 1 - j); if (i == 8) f.liga[j] = a.liga[(3 * n - 2 - j) % n].load (); }
		mandar.push_back ({ P_PASOS + o, m });
	}
	}
	tocado ();
	return false;
}

void Step::raton (int z, int fase, float x, float y, bool mayus, bool)
{
	const int k = _elegida, o = k * OTRA, n = (int) fila (k, P_PASOS);
	Fila& f = _fila[k];
	if (z == Z_XY) {
		if (fase < 2) mandar.push_back ({ X_POS, std::clamp ((x - 294) / 204, 0.f, 1.f) * 100 }), mandar.push_back ({ Y_POS, std::clamp ((224.5f - y) / 204, 0.f, 1.f) * 100 });
		return;
	}
	if (z >= Z_FILA && z < Z_ANTES) { if (fase == 0) _elegida = z - Z_FILA, _corre = 0, cambios.fetch_add (1); return; }
	if (z == Z_ANTES || z == Z_SIGUE) {
		if (fase == 0) dibuja (k, (f.nombre + (z == Z_SIGUE ? 1 : f.nombre ? PATRONES - 2 : PATRONES - 1) - (z == Z_SIGUE ? 1 : 0)) % (PATRONES - 1) + 1);
		return;
	}
	if (z == Z_CURVA) {
		const double A = fila (k, P_ATAQUE) * .01, H = fila (k, P_AGUANTE) * .01, R = fila (k, P_SOLTAR) * .01;
		if (fase == 0) { // el tirador más cercano
			const double px[5] = { A, A + H, A + H + R, A / 2, A + H + R / 2 }, py[5] = { 1, 1, 0, .5 + fila (k, P_CURVA) * .005, .5 + fila (k, P_CURVA2) * .005 };
			double mejor = 20 * 20;
			_coge = -1;
			for (int i : { 3, 4, 0, 1, 2 }) { const double d = std::pow (776 + 228 * px[i] - x, 2) + std::pow (459 - 49 * py[i] - y, 2); if (d <= mejor) mejor = d, _coge = i; }
		}
		const double t = std::clamp ((x - 776) / 228., 0., 1.), c = std::clamp (((459 - y) / 49. - .5) * 200, -100., 100.);
		auto pon = [&] (int q, double v) { mandar.push_back ({ q + o, v }); };
		if (_coge == 0) pon (P_ATAQUE, 100 * std::min (t, 1 - H - R));
		else if (_coge == 1) pon (P_AGUANTE, 100 * std::clamp (t - A, 0., 1 - A - R));
		else if (_coge == 2) pon (P_SOLTAR, 100 * std::max (0., t - A - H));
		else if (_coge == 3) pon (P_CURVA, c);
		else if (_coge == 4) pon (P_CURVA2, c);
		if (fase == 2) _coge = -1;
		return;
	}
	if (z == Z_PASOS) {
		const float X = x + _corre - X0;
		const int i = std::clamp ((int) std::floor (X / ANCHO_PASO), 0, n - 1);
		enum { NADA, BARRA, BORDE, CALLA, LIGA, PASOS_, CORRE };
		if (fase == 0) {
			_pinta = NADA; _desde = x; _lleva = _corre;
			const float r = X - ANCHO_PASO * i;
			if (y >= 622 && n > 16) _pinta = CORRE;
			else if (std::fabs (X - ANCHO_PASO * n - 7) < 9 && y < ALTO1 + 2) _pinta = PASOS_;
			else if (X >= ANCHO_PASO * n) return;
			else if (y > ALTO1 + 4) {
				const int j = (int) std::floor ((X - 27.5f) / ANCHO_PASO);
				const bool medio = std::fabs (X - 27.5f - ANCHO_PASO * (j + .5f)) < 14;
				_pinta = mayus || medio ? LIGA : CALLA;
				_borde = _pinta == LIGA && medio ? j : i;
				if (_borde < 0) { _pinta = NADA; return; }
				auto& q = _pinta == LIGA ? f.liga[_borde] : f.calla[_borde];
				_pone = !q; q = _pone; tocado ();
				return;
			}
			else if (std::fabs (r - 55 * f.largo[i]) < 5) _pinta = BORDE, _borde = i;
			else _pinta = BARRA;
		}
		switch (_pinta) {
		case BARRA: f.valor[i] = std::clamp ((ALTO1 - y) / (ALTO1 - ALTO0), 0.f, 1.f); tocado (); break;
		case BORDE: f.largo[_borde] = std::clamp ((X - ANCHO_PASO * _borde) / 55, .02f, 1.f); tocado (); break;
		case CALLA: if (!f.calla[i] != !_pone) f.calla[i] = _pone, tocado (); break;
		case LIGA: if (!f.liga[i] != !_pone) f.liga[i] = _pone, tocado (); break;
		case PASOS_: mandar.push_back ({ P_PASOS + o, std::clamp ((int) std::lround ((X - 7) / ANCHO_PASO), 1, PASOS) }); break;
		case CORRE: _corre = std::clamp (_lleva + (x - _desde) * ANCHO_PASO * (n + 1) / 1028, 0.f, tope_corre ()); cambios.fetch_add (1); break;
		default: break;
		}
		if (fase == 2) _pinta = NADA;
		return;
	}
	// orden de los bloques
	if (fase == 0) { _coge = z - Z_ORDEN; _lleva = 0; _desde = x; _ordena = true; }
	if (_coge < 0 || _coge >= BLOQUES) return;
	_lleva = x - _desde;
	float a[BLOQUES], w[BLOQUES];
	sitios (a, w);
	const float m = a[_coge] + w[_coge] / 2 + _lleva;
	for (int d : { -1, 1 }) {
		const int v = _coge + d;
		if (v < 0 || v >= BLOQUES || (d < 0 ? m > a[v] + w[v] / 2 : m < a[v] + w[v] / 2)) continue;
		const float salto = d * (w[v] + 3);
		const int t = _orden[v]; _orden[v] = _orden[_coge].load (); _orden[_coge] = t;
		_coge = v; _desde += salto; _lleva -= salto;
		cambios.fetch_add (1);
		break;
	}
	if (fase == 2) _coge = -1, _ordena = false;
}

const Color AZUL = Color::hex (0x5789ce), AZUL_VIVO = Color::hex (0x6199f8), NOCHE = Color::hex (0x1e1d23);

void Step::pinta_filas (Lienzo& l)
{
	const int e = _elegida, o = e * OTRA;
	for (int k = 0; k < FILAS; k++) {
		const float y = 393 + 35 * k, h = k == 2 ? 34 : 35;
		const int i = P_ON + k * OTRA;
		const bool si = val (i) > .5;
		if (k != e) panel (l, 0, y, 202, h, 0x482926, 0x452624);
		l.rect (171.5f, y, 1, h, Color::hex (0x2d1715, .6f));
		if (k) l.rect (0, y - .5f, 202, 1, Color::hex (0x573530, .35f));
		zonas.push_back ({ Zona::Raton, Z_FILA + k, 0, y, 171, h });
		boton_encender (*this, l, i, 26.5f, y + 18);
		const int va = (int) val (i + P_A - P_ON);
		l.texto (CORTOS[va], 42, y + 22.8f, 14.8f, apaga (NARANJA, si), Izq, .25f);
		flechas (l, 186.5f, y + 18, apaga (NARANJA.alfa (.9f), si));
		zonas.push_back ({ Zona::Menu, i + P_A - P_ON, 173, y + 2, 28, h - 4 });
	}
	const bool v = val (P_ON + o) > .5;
	l.texto ("STEP MODULATOR", 224, 419.2f, 20.6f, TITULO.alfa (.95f), Izq);
	{
		const std::string t = PATRON[_fila[e].nombre];
		const float a = l.ancho (t, 15), x0 = 312.5f - (a + 14.5f) / 2;
		const Color c = NARANJA.alfa (.8f);
		l.texto (t, x0, 446.3f, 15, c);
		flechas (l, x0 + a + 10, 441, c);
		zonas.push_back ({ Zona::Accion, Z_PATRON, x0 - 4, 430, a + 24, 22 });
		const Color caja = Color::hex (0xffffff, .075f), p = Color::hex (0xb9a9a6, .9f);
		l.redondo (265.5f, 461, 49, 26, 2, caja); l.rect (290, 461, 1, 26, Color::hex (0x2d1715, .7f));
		l.redondo (320, 461, 38, 26, 2, caja);
		l.trazar ({ { 280, 469.5f }, { 275.5f, 474 }, { 280, 478.5f } }, 1.3f, p);
		l.trazar ({ { 300.5f, 469.5f }, { 305, 474 }, { 300.5f, 478.5f } }, 1.3f, p);
		zonas.push_back ({ Zona::Raton, Z_ANTES, 265, 461, 25, 26 });
		zonas.push_back ({ Zona::Raton, Z_SIGUE, 290, 461, 25, 26 });
		for (int q = 0; q < 8; q++) { const float a = q * PI_F / 4, c = std::cos (a), s = std::sin (a); l.linea (339 + 4.5f * c, 474 + 4.5f * s, 339 + 8 * c, 474 + 8 * s, 2.7f, p); }
		l.arco (339, 474, 4.4f, 0, 2 * PI_F, 3.1f, p);
		zonas.push_back ({ Zona::Accion, Z_OBRA, 320, 461, 38, 26 });
	}
	const int d = T_FILA + 6 * e;
	mando (l, d + G_PROF, "Depth", 524.5f, 457.5f, v, true);
	mando (l, d + G_RITMO, "Rate", 607.5f, 457.5f, v);
	mando (l, d + G_SWING, "Swing", 691.5f, 457.5f, v);

	// la envolvente de un paso
	l.rect (764, 399.5f, 254.5f, 89, NOCHE);
	const float k = v ? 1 : .55f;
	const double todo = std::max (100., fila (e, P_ATAQUE) + fila (e, P_AGUANTE) + fila (e, P_SOLTAR)); // si no caben, se reparten el paso
	const double A = fila (e, P_ATAQUE) / todo, H = fila (e, P_AGUANTE) / todo, R = fila (e, P_SOLTAR) / todo;
	auto X = [] (double t) { return 776.5f + 228 * (float) t; };
	auto Y = [] (double q) { return 459 - 48.5f * (float) q; };
	const Color eje = Color::hex (0x314057);
	l.linea (776.5f, 410, 776.5f, 459, 1.8f, eje);
	l.linea (776.5f, 459, 1004.5f, 459, 1.8f, eje);
	std::vector<Punto> c;
	const double ca = fila (e, P_CURVA) * .005, cr = fila (e, P_CURVA2) * .005;
	auto curva = [] (double t, double q) { const double p = std::log2 (1 / std::max (.004, .5 - std::fabs (q))); return q < 0 ? std::pow (t, p) : 1 - std::pow (1 - t, p); };
	for (int i = 0; i <= 24; i++) c.push_back ({ X (A * i / 24), Y (curva (i / 24., ca)) });
	for (int i = 0; i <= 24; i++) c.push_back ({ X (A + H + R * i / 24), Y (curva (1 - i / 24., cr)) });
	l.trazar (c, 1.4f, AZUL.alfa (k));
	for (int q = 0; q < 2; q++) l.circulo (X (q ? A + H + R / 2 : A / 2), Y (.5 + (q ? cr : ca)), 3.7f, Color::hex (0x3f5f92, v ? 1 : .8f));
	for (double t : { A, A + H }) l.circulo (X (t), Y (1), 3.9f, AZUL_VIVO.alfa (k));
	l.circulo (X (A + H + R), Y (0), 3.9f, AZUL_VIVO.alfa (k));
	zonas.push_back ({ Zona::Raton, Z_CURVA, 766, 401, 250, 66 });
	static const struct { const char* n; int p; float x, v; } N[3] = { { "A:", P_ATAQUE, 770.5f, 810 }, { "H:", P_AGUANTE, 856.5f, 897 }, { "R:", P_SOLTAR, 943.5f, 980 } };
	for (auto& q : N) {
		l.texto (q.n, q.x, 484.7f, 14, Color::hex (0x8b8e96, k));
		valor (l, params ()[q.p].texto (fila (e, q.p) * 100 / todo, false), "%", q.v, 480, AZUL.alfa (k), Centro, 15);
		zonas.push_back ({ Zona::Vertical, q.p + o, q.x - 3, 469, 76, 19, 0, 200 });
	}
}

void Step::pinta_pasos (Lienzo& l)
{
	const int e = _elegida, n = (int) fila (e, P_PASOS), toca = suena && val (P_ON + e * OTRA) > .5 ? _toca[e].load () : 0;
	const Fila& f = _fila[e];
	const bool v = fila (e, P_ON) > .5, doble = (int) fila (e, P_A) == A_PAN;
	const float k = v ? 1 : .55f;
	_corre = std::clamp (_corre, 0.f, tope_corre ());
	l.rect (0, 497, 1028, 138, NOCHE);
	l.recortar (0, 497, 1028, 138);
	for (int i = std::max (0, (int) ((_corre - X0) / ANCHO_PASO) - 1); i < n; i++) {
		const float x = X0 + ANCHO_PASO * i - _corre;
		if (x > 1028) break;
		const bool calla = f.calla[i], liga = f.liga[i] && !calla && i + 1 < n, viene = i && f.liga[i - 1] && !f.calla[i - 1];
		const float q = f.valor[i], a = f.largo[i] * 55 + (liga && f.largo[i] > .99f ? 3 : 0), alto = ALTO1 - ALTO0, m = (ALTO0 + ALTO1) / 2;
		const float y0 = doble ? m - std::max (0.f, q - .5f) * alto : ALTO1 - q * alto, y1 = doble ? m + std::max (0.f, .5f - q) * alto : ALTO1;
		const Color c = calla ? Color::hex (0x242834) : (i == toca ? AZUL_VIVO : AZUL).alfa (k);
		l.rect (x, y0 - .6f, a, y1 - y0 + 1.2f, c);
		const float cx = x + 27.5f;
		char b[8];
		snprintf (b, sizeof b, "%d", i + 1);
		if (liga || viene) {
			if (liga) l.linea (cx, 604, cx + ANCHO_PASO, 604, 1.6f, AZUL_VIVO.alfa (k));
			l.circulo (cx, 604, 13.6f, v ? AZUL_VIVO : Color::hex (0x42608f));
		}
		l.texto (b, cx, 609.2f, 14.6f, liga || viene ? Color::hex (0x1c2330) : Color::hex (0xb4bbc4, calla ? .25f : v ? .95f : .5f), Centro);
	}
	// las rayas de las ligaduras quedan debajo de los círculos
	for (int i = 1; i < n; i++) if (f.liga[i - 1] && !f.calla[i - 1]) {
		const float cx = X0 + ANCHO_PASO * i - _corre + 27.5f;
		if (cx < -20 || cx > 1050) continue;
		char b[8];
		snprintf (b, sizeof b, "%d", i + 1);
		l.circulo (cx, 604, 13.6f, v ? AZUL_VIVO : Color::hex (0x42608f));
		l.texto (b, cx, 609.2f, 14.6f, Color::hex (0x1c2330), Centro);
	}
	const float x = X0 + ANCHO_PASO * n - _corre;
	if (x < 1028) {
		l.redondo (x - 8, ALTO0, 22, ALTO1 - ALTO0, 8, Color::hex (v ? 0x364a69 : 0x273246));
		l.rect (x - 9, ALTO0 - 1, 9, ALTO1 - ALTO0 + 2, NOCHE);
		l.rect (x + 4.8f, 530, 3.4f, 28, Color::hex (0x1b1f2b));
	}
	l.sin_recorte ();
	zonas.push_back ({ Zona::Raton, Z_PASOS, 0, 497, 1028, 138 });
	if (n > 16) {
		const float w = 17544.f / (n + 1), t = tope_corre (), a = 4 + (t > 0 ? _corre / t : 0) * (1020 - w);
		l.redondo (a, 626, w, 9, 4.5f, Color::hex (0x42608f, v ? 1 : .7f));
	}
}

void Step::pintar (Lienzo& l)
{
	_mira.mira (*this);
	l.rect (0, 0, 1028, 706, Color::hex (0x1b1b1b));
	static const float X[5] = { 0, 274.5f, 517, 760, 1028 };
	for (int c = 0; c < 4; c++) {
		const float w = X[c + 1] - X[c];
		if (c == 0 || c == 3) panel (l, X[c], 0, w, 244, 0x603d39, 0x563530);
		panel (l, X[c], 244, w, 148, 0x553331, 0x4f2e29);
	}
	panel (l, 517, 0, 243, 123, 0x432b29, 0x3e2724);
	panel (l, 517, 123, 243, 121, 0x402826, 0x3c2520);
	panel (l, 0, 392, 1028, 105, 0x36211c, 0x351d1b);
	cuadro_xy (*this, l, Z_XY, val (X_POS) * .01, val (Y_POS) * .01);
	const Color raya = Color::hex (0x1b0c0b, .6f);
	for (int c = 1; c < 4; c++) l.rect (X[c] - .5f, 0, 1, 392, raya);
	for (float y : { 244.f, 392.f }) l.rect (0, y - .5f, 1028, 1, raya);
	l.rect (517, 122.5f, 243, 1, raya);
	l.rect (0, 635, 1028, 35, Color::hex (0x45241f));
	l.texto ("Step FX", 513.5f, 691.5f, 19.5f, Color::hex (0x9a9a9a), Centro);

	bool v = val (M_ON) > .5;
	titulo (l, M_ON, "MOD FX", 26.5f, 20);
	mando (l, T_MRETARDO, "Delay", 53, 105, v);
	mando (l, T_MRITMO, "Rate", 136.5f, 105, v);
	mando (l, T_MPROF, "Depth", 219, 105, v);
	mando (l, T_MVUELTA, "Feedback", 95, 203, v);
	mando (l, T_MMEZCLA, "Mix", 178, 203, v);

	for (int q = 0; q < 2; q++) {
		const int b = q ? Y_ON : X_ON;
		const float y = q ? 124.f : 0;
		const bool si = val (b) > .5;
		titulo (l, b, q ? "Y" : "X", 538.5f, y + 20);
		l.texto ("Depth", 736, y + 27, 14.8f, apaga (ROTULO, si), Der);
		for (int k = 0; k < 2; k++) {
			const int t = b + 2 + 2 * k, d = (int) val (t);
			const float Y = y + 58 + 31 * k;
			menu (*this, l, t, 532, Y, Izq, si);
			valor (l, params ()[t + 1].texto (val (t + 1), false), "%", 727, Y, apaga (NARANJA.alfa (d ? .9f : .5f), si), Der);
			zonas.push_back ({ Zona::Perilla, t + 1, 682, Y - 14, 70, 28, 0, 200 });
		}
	}

	v = val (E_ON) > .5;
	titulo (l, E_ON, "DELAY", 782.5f, 20);
	l.texto ("Filter", 884, 27, 14.8f, apaga (ROTULO.alfa (.8f), v));
	menu (*this, l, E_FILTRO, 926, 22, Izq, v);
	mando (l, T_EVUELTA, "Feedback", 808.5f, 105, v);
	mando (l, T_ECORTE, "Cutoff", 892, 105, v);
	mando (l, T_EMEZCLA, "Mix", 975, 105, v);
	boton_nota (*this, l, E_NOTA, 812, 196, v);
	const bool nota = val (E_NOTA) > .5;
	for (int c = 0; c < 2; c++) perilla (*this, l, (nota ? E_NI : E_MSI) + c, c ? "Time R" : "Time L", 892.5f + 82.5f * c, 203, v, _mira);

	v = val (F_ON) > .5;
	titulo (l, F_ON, "FILTER", 26.5f, 264);
	menu (*this, l, F_TIPO, 252.5f, 266, Der, v);
	mando (l, T_CORTE, "Cutoff", 53, 347, v);
	mando (l, T_RES, "Res", 136.5f, 347, v);
	mando (l, T_FMEZCLA, "Mix", 219, 347, v);

	v = val (D_ON) > .5;
	titulo (l, D_ON, "DISTORTION", 295.5f, 264);
	mando (l, T_EXC, "Exciter", 338, 347, v);
	mando (l, T_SUCIO, "Dirt", 448, 347, v);

	v = val (R_ON) > .5;
	titulo (l, R_ON, "REVERB", 538.5f, 264);
	menu (*this, l, R_TIPO, 740.5f, 266, Der, v);
	perilla (*this, l, R_TIEMPO, "Time", 581.5f, 347, v, _mira);
	mando (l, T_RMEZCLA, "Mix", 691.5f, 347, v);

	titulo (l, -1, "MASTER", 777, 264);
	perilla (*this, l, ENTRADA, "Input", 808.5f, 347, true, _mira, true);
	mando (l, T_MEZCLA, "Mix", 891.5f, 347, true);
	if (_mira.reciente (SALIDA)) {
		mando (l, T_SALIDA, nullptr, 975, 347, true);
		char b[16];
		const double x = val (SALIDA) * .01;
		snprintf (b, sizeof b, "%.1f", a_db (2.0508 * std::pow (x, 2.736)));
		valor (l, x <= 0 ? "-∞" : b, "dB", 975, 300, NARANJA);
	}
	else mando (l, T_SALIDA, "Output", 975, 347, true);

	pinta_filas (l);
	pinta_pasos (l);

	// orden
	float a[BLOQUES], w[BLOQUES];
	sitios (a, w);
	static const int LLAVE[BLOQUES] = { -1, -1, F_ON, D_ON, D_ON, M_ON, E_ON, R_ON };
	bool usa[2] = {};
	for (int k = 0; k < FILAS; k++) if (fila (k, P_ON) > .5 && fila (k, P_A) <= A_PAN) usa[fila (k, P_A) == A_PAN] = true;
	for (int b : { X_ON, Y_ON }) if (val (b) > .5 && (val (b + 2) == 1 || val (b + 4) == 1)) usa[1] = true;
	auto pieza = [&] (int i, float x, bool alza) {
		const int b = _orden[i];
		const bool si = LLAVE[b] < 0 ? usa[b] : val (LLAVE[b]) > .5;
		static const char* const N[BLOQUES] = { "Gate", "Pan", "Filter", "Exciter", "Dirt", "Mod FX", "Delay", "Reverb" };
		l.rect (x, 641, w[i], 23, alza ? Color::hex (0x7d5854) : si ? Color::hex (0x68433f) : Color::hex (0x56332f));
		l.texto (N[b], x + w[i] / 2, 657.8f, 14.8f, apaga (ROTULO, si || alza), Centro);
	};
	const bool mueve_ = _ordena && _coge >= 0;
	for (int i = 0; i < BLOQUES; i++) {
		if (!mueve_ || i != _coge) pieza (i, a[i], false);
		zonas.push_back ({ Zona::Raton, Z_ORDEN + i, a[i], 638, w[i], 29 });
	}
	if (mueve_) pieza (_coge, a[_coge] + _lleva, true);
}
} // namespace

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Step> (); }
