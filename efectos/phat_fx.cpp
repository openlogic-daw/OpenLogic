// Phat FX: nueve módulos en el orden que se quiera, con panel XY, seguidor de envolvente y dos LFO.
#include "nucleo/phat.hpp"
#include "nucleo/phat_vista.hpp"
using namespace ol;
using namespace ol::phat;

namespace {
enum { BP_ON, BP_TIPO, BP_BAJO, BP_ALTO, BP_RB, BP_RA, BP_RECHAZO,
	D_ON, D1_TIPO, D1, D2_TIPO, D2, D3_TIPO, D3,
	F_ON, F_TIPO, F_CORTE, F_RES, F_DRIVE, F_MEZCLA,
	M_ON, M_TIPO, M_MEZCLA, M_RITMO,
	B_ON, B_TIPO, B_CUANTO, B_TONO,
	C_ON, C_TIPO, C_CUANTO, C_SOLTAR,
	X_ON, X_POS, X_A, X_PA, X_B, X_PB,
	Y_ON, Y_POS, Y_A, Y_PA, Y_B, Y_PB,
	E_ON, E_A, E_ATAQUE, E_SOLTAR, E_PROF,
	L_ON, L_A, L_ONDA, L_SINC, L_HZ, L_DIV, L_PROF, // y otros siete del segundo
	TOPE = L_ON + 14, ENTRADA, MEZCLA, SALIDA };
constexpr int OTRO_LFO = L_PROF - L_ON + 1;
enum { T_BAJO, T_ALTO, T_RB, T_RA, T_RECHAZO, T_D1, T_D2, T_D3, T_ATAQUE, T_SOLTAR, T_PROF, T_CORTE, T_RES, T_DRIVE, T_FMEZCLA, T_MMEZCLA, T_RITMO,
	T_GRAVES, T_TONO, T_COMP, T_CSOLTAR, T_MEZCLA, T_SALIDA, T_L1, T_P1, T_L2, T_P2, DESTINOS };
/** El parámetro que mueve cada destino. */
const int QUIEN[DESTINOS] = { BP_BAJO, BP_ALTO, BP_RB, BP_RA, BP_RECHAZO, D1, D2, D3, E_ATAQUE, E_SOLTAR, E_PROF, F_CORTE, F_RES, F_DRIVE, F_MEZCLA, M_MEZCLA, M_RITMO,
	B_CUANTO, B_TONO, C_CUANTO, C_SOLTAR, MEZCLA, SALIDA, L_HZ, L_PROF, L_HZ + OTRO_LFO, L_PROF + OTRO_LFO };
/** Tipos en el orden de los menús. */
const int FILTROS[34] = { LP12_SHARP, LP12_SMOOTH, LP12_EDGY, LP12_RICH, LP12_CLEAN, LP12_GRITTY, LP24_EDGY, LP24_RICH, BP6_SHARP, BP6_SMOOTH, BP6_EDGY, BP6_RICH, BP6_CLEAN, BP6_GRITTY, BP12_EDGY, BP12_RICH,
	HP6_SHARP, HP12_SMOOTH, HP12_EDGY, HP12_RICH, HP12_CLEAN, HP12_GRITTY, HP24_EDGY, HP24_RICH, PEINE_NEG, PEINE_PM, PEINE_POS, NOTCH, PEAKING, F_BITS, F_DIRT, F_MUESTRAS, F_GRIT, RING };
const int SUCIOS[11] = { D_SUAVE, D_DIODO, D_TUBO, D_SCREAM, D_DRIVE, D_SQUARED, D_DIRT, D_GRIT, D_BITS, D_MUESTRAS, D_EXCITER };
const char* const CORTOS[11] = { "Sat", "Diode", "Tube", "Scream", "Drive", "Squared", "Dirt", "Grit", "Bit Crush", "Downsmp", "Exciter" };
const int BAJOS[3] = { 2, 0, 1 }; // Warm, Classic, Clip
enum { SENO, TRIANGULO, SUBE, BAJA, CUADRADA, SALTOS, PASEO };
/** Divisiones en redondas. */
const double DIVISION[28] = { 16, 12, 8, 6, 4, 3, 2, 1.5, 1, .75, 2 / 3., .5, .375, 1 / 3., .25, .1875, 1 / 6., .125, .09375, 1 / 12., .0625, .046875, 1 / 24., .03125, .0234375, 1 / 48., .015625, 1 / 96. };
enum { B_BANDA, B_D1, B_D2, B_FILTRO, B_MECE, B_D3, B_GRAVES, B_COMP, B_RECHAZO, BLOQUES };
constexpr int TROZO = 16;

inline double onda (int t, double f)
{
	switch (t) {
	case SENO: return std::sin (PI2 * f);
	case TRIANGULO: return f < .25 ? 4 * f : f < .75 ? 2 - 4 * f : 4 * f - 4;
	case SUBE: return 2 * f - 1;
	case BAJA: return 1 - 2 * f;
	default: return f < .5 ? 1 : -1;
	}
}
/** Azar que depende solo del número de vuelta. */
inline double azar (int64_t n, int k)
{
	uint64_t z = (uint64_t) n * 0x9e3779b97f4a7c15ull + (uint64_t) (k + 1) * 0xbf58476d1ce4e5b9ull;
	z = (z ^ (z >> 30)) * 0xbf58476d1ce4e5b9ull; z = (z ^ (z >> 27)) * 0x94d049bb133111ebull; z ^= z >> 31;
	return (double) (z >> 11) / 4503599627370496. - 1;
}

class Phat final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Phat FX", "Fx|Distortion", { 0x4f4c5068, 0x61744658, 0x20202020, 0x20000001 }, 1028, 706, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> si = { "Off", "On" },
			sucio = { "Soft Saturation", "Diode", "Tube", "Scream", "Vari Drive", "Squared", "Dirt", "Grit", "Bit Crusher", "Downsampler", "Exciter" },
			filtro = { "LP 12dB Sharp", "LP 12dB Smooth", "LP 12dB Edgy", "LP 12dB Rich", "LP 12dB Clean", "LP 12dB Gritty", "LP 24dB Edgy", "LP 24dB Rich", "BP 6dB Sharp", "BP 6dB Smooth", "BP 6dB Edgy", "BP 6dB Rich", "BP 6dB Clean", "BP 6dB Gritty", "BP 12dB Edgy", "BP 12dB Rich",
				"HP 6dB Sharp", "HP 12dB Smooth", "HP 12dB Edgy", "HP 12dB Rich", "HP 12dB Clean", "HP 12dB Gritty", "HP 24dB Edgy", "HP 24dB Rich", "Comb Neg", "Comb PM", "Comb Pos", "Notch", "Peaking", "Bit Crusher", "Dirt", "Downsampler", "Grit", "Ring Mod" },
			ondas = { "Sine", "Triangle", "Ramp Up", "Ramp Down", "Square", "Random Hold", "Random Glide" },
			nota = { "16 Bars", "12 Bars", "8 Bars", "6 Bars", "4 Bars", "3 Bars", "2 Bars", "1 Bar D", "1 Bar", "1/2 D", "1 Bar T", "1/2", "1/4 D", "1/2 T", "1/4", "1/8 D", "1/4 T", "1/8", "1/16 D", "1/8 T", "1/16", "1/32 D", "1/16 T", "1/32", "1/64 D", "1/32 T", "1/64", "1/64 T" },
			destino = { "Bandpass Low Cutoff", "Bandpass High Cutoff", "Bandpass Low Resonance", "Bandpass High Resonance", "Bandpass Reject Mix", "Distortion 1", "Distortion 2", "Distortion 3", "Envelope Attack", "Envelope Release", "Envelope Depth",
				"Filter Cutoff", "Filter Resonance", "Filter Drive", "Filter Mix", "Mod FX Mix", "Mod FX Rate", "Bass Enhancer Amount", "Bass Enhancer Tune", "Compressor Amount", "Compressor Release", "Master Mix", "Master Output" };
		static const std::vector<const char*> todos = [] { auto v = destino; v.insert (v.begin (), "None"); for (auto n : { "LFO 1 Rate", "LFO 1 Depth", "LFO 2 Rate", "LFO 2 Depth" }) v.push_back (n); return v; } ();
		auto pct = [] (const char* n, double d) { return Param { n, "%", 0, 100, d, Escala::Lineal, 0 }; };
		auto dos = [] (const char* n, double d) { return Param { n, "%", -100, 100, d, Escala::Lineal, 0 }; };
		auto hz = [] (const char* n, double d) { return Param { n, "Hz", 20, 20000, d, Escala::Log, 0 }; };
		auto on = [&] (const char* n, double d) { return Param { n, "", 0, 1, d, Escala::Pasos, 0, si }; };
		auto lista = [] (const char* n, double d, const std::vector<const char*>& v) { return Param { n, "", 0, (double) v.size () - 1, d, Escala::Pasos, 0, v }; };
		static const std::vector<Param> p = {
			on ("Bandpass On/Off", 0), lista ("Bandpass Type", 0, { "Classic", "Smooth", "Edgy", "Rich", "Sharp", "Gritty" }), hz ("Bandpass Low Cutoff", 20), hz ("Bandpass High Cutoff", 20000), pct ("Bandpass Low Resonance", 50), pct ("Bandpass High Resonance", 50), pct ("Bandpass Reject Mix", 0),
			on ("Distortion On/Off", 0), lista ("Distortion 1 Type", 8, sucio), { "Distortion 1", "%", 0, 100, 0 }, lista ("Distortion 2 Type", 7, sucio), { "Distortion 2", "%", 0, 100, 0 }, lista ("Distortion 3 Type", 6, sucio), { "Distortion 3", "%", 0, 100, 0 },
			on ("Filter On/Off", 0), lista ("Filter Type", 1, filtro), hz ("Filter Cutoff", 632.455532), pct ("Filter Resonance", 0), pct ("Filter Drive", 0), pct ("Filter Mix", 100),
			on ("Mod FX On/Off", 0), lista ("Mod FX Type", 0, { "Classic", "Soft", "Doubler", "Heavy" }), pct ("Mod FX Mix", 50), pct ("Mod FX Rate", 10),
			on ("Bass Enhancer On/Off", 0), lista ("Bass Enhancer Type", 0, { "Warm", "Classic", "Clip" }), pct ("Bass Enhancer Amount", 50), pct ("Bass Enhancer Tune", 50),
			on ("Compressor On/Off", 0), lista ("Compressor Type", 0, { "Classic", "Clip", "Platinum", "Studio VCA", "Studio FET", "Classic VCA", "Vintage VCA", "Vintage FET", "Vintage Opto" }), pct ("Compressor Amount", 50), pct ("Compressor Release", 50),
			on ("X On/Off", 1), pct ("X", 0), lista ("X Target 1", 1 + T_PROF, todos), dos ("X Depth 1", 0), lista ("X Target 2", 0, todos), dos ("X Depth 2", 0),
			on ("Y On/Off", 1), pct ("Y", 0), lista ("Y Target 1", 1 + T_RES, todos), dos ("Y Depth 1", 0), lista ("Y Target 2", 0, todos), dos ("Y Depth 2", 0),
			on ("Envelope On/Off", 1), lista ("Envelope Target", T_RES, destino), pct ("Envelope Attack", 50), pct ("Envelope Release", 50), dos ("Envelope Depth", 0),
			on ("LFO 1 On/Off", 0), lista ("LFO 1 Target", T_PROF, destino), lista ("LFO 1 Waveform", TRIANGULO, ondas), on ("LFO 1 Sync", 1), { "LFO 1 Rate", "Hz", .01, 200, 2, Escala::Log, 2 }, lista ("LFO 1 Note", 14, nota), dos ("LFO 1 Depth", 0),
			on ("LFO 2 On/Off", 0), lista ("LFO 2 Target", T_RES, destino), lista ("LFO 2 Waveform", TRIANGULO, ondas), on ("LFO 2 Sync", 1), { "LFO 2 Rate", "Hz", .01, 200, 2, Escala::Log, 2 }, lista ("LFO 2 Note", 14, nota), dos ("LFO 2 Depth", 0),
			lista ("Limiter", 1, { "Off", "Hard Clipping", "Soft Limiting" }), dos ("Input", 0), pct ("Mix", 100), pct ("Output", 100),
		};
		return p;
	}
	double cola () const override { return val (F_ON) > .5 ? 4 : .5; }

	void guardar (std::vector<uint8_t>& o) const override { for (auto& b : _orden) o.push_back (b); }
	void cargar (const uint8_t* d, size_t n) override
	{
		if (n < BLOQUES) return;
		int visto = 0;
		for (int i = 0; i < BLOQUES; i++) if (d[i] < BLOQUES) visto |= 1 << d[i];
		if (visto == (1 << BLOQUES) - 1) for (int i = 0; i < BLOQUES; i++) _orden[i] = d[i];
	}

	void preparar (double sr) override
	{
		_sr = sr;
		_filtro.preparar (sr); _graves.preparar (sr); _comp.preparar (sr); _mece.preparar (sr); _techo.preparar (sr);
		limpiar ();
	}
	void limpiar () override
	{
		_filtro.limpiar (); _banda.limpiar (); _graves.limpiar (); _comp.limpiar (); _mece.limpiar (); _techo.limpiar ();
		for (auto& d : _sucio) for (auto& c : d) c.limpiar ();
		for (auto& s : _sube) s = -1;
		_pico = _env = 0; _sal = _mez = _ent = -1; _sonaba = false;
		for (double& f : _fase) f = 0;
	}

	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const bool suena_ya = suena;
		if (suena_ya && !_sonaba) for (double& f : _fase) f = 0;
		_sonaba = suena_ya;
		const double por = tempo / 60 / _sr; // negras por muestra
		for (int i = 0; i < n; i += TROZO) {
			const int k = std::min (TROZO, n - i);
			double x[TROZO][2];
			for (int j = 0; j < k; j++) for (int c = 0; c < 2; c++) x[j][c] = in[c][i + j];
			trozo (x, k, posicion + i * por, por, suena_ya);
			for (int j = 0; j < k; j++) for (int c = 0; c < 2; c++) out[c][i + j] = (float) x[j][c];
		}
	}

	void raton (int z, int fase, float x, float y, bool, bool) override
	{
		if (z == 0) {
			if (fase < 2) mandar.push_back ({ X_POS, std::clamp ((x - 294) / 204, 0.f, 1.f) * 100 }), mandar.push_back ({ Y_POS, std::clamp ((224.5f - y) / 204, 0.f, 1.f) * 100 });
			return;
		}
		if (fase == 0) { _coge = z - 1; _lleva = 0; _desde = x; }
		if (_coge < 0) return;
		_lleva = x - _desde;
		// cambia de sitio en cuanto el medio del bloque pasa el medio del vecino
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
		if (fase == 2) _coge = -1;
	}
	void pintar (Lienzo& l) override;

private:
	double _sr = 48000;
	std::atomic<int> _orden[BLOQUES] = { { 0 }, { 1 }, { 2 }, { 3 }, { 4 }, { 5 }, { 6 }, { 7 }, { 8 } };
	Banda _banda;
	Filtro _filtro;
	Distorsion _sucio[3][2];
	Mece _mece;
	Graves _graves;
	Apretado _comp;
	Techo _techo;
	double _sube[BLOQUES] = {}, _pico = 0, _env = 0, _sal = -1, _mez = -1, _ent = -1, _fase[2] = {};
	bool _sonaba = false;
	std::atomic<float> _ahora[DESTINOS] = {};

	double normal (int i) const { return params ()[i].a_normal (val (i)); }

	void mueve (double* v, int d, double q) const { v[d] = std::clamp (v[d] + q, 0., 1.); }
	/** Los mandos de dos lados van de 0 a 1 por dentro; su modulación se mide en el recorrido entero. */
	static double lados (double n) { return 2 * n - 1; }

	void modula (double* v, int k, double p, double por, bool anda, const double (*x)[2])
	{
		for (int d = 0; d < DESTINOS; d++) v[d] = normal (QUIEN[d]);
		for (int q = 0; q < 2; q++) if (val (q ? L_SINC + OTRO_LFO : L_SINC) > .5) v[q ? T_L2 : T_L1] = .5;
		const int XY[2] = { X_ON, Y_ON };
		for (int b : XY) if (val (b) > .5) for (int c : { 2, 4 }) if (const int d = (int) val (b + c)) {
			const bool doble = d - 1 == T_PROF || d - 1 == T_P1 || d - 1 == T_P2;
			mueve (v, d - 1, val (b + c + 1) * .01 * val (b + 1) * .01 * (doble ? .5 : 1));
		}
		for (int q = 0; q < 2; q++) {
			const int b = L_ON + q * OTRO_LFO;
			const bool sinc = val (b + L_SINC - L_ON) > .5;
			const int t = (int) val (b + L_ONDA - L_ON);
			double f;
			if (sinc) { // a compás, el ritmo modulado se mueve por la lista
				const double D = DIVISION[std::clamp ((int) std::lround (val (b + L_DIV - L_ON) + (v[q ? T_L2 : T_L1] - .5) * 27), 0, 27)] * 4;
				if (anda) f = p / D; else { f = _fase[q]; _fase[q] += k * por / D; }
				if (anda) _fase[q] = f;
			} else { f = _fase[q]; _fase[q] += k * .01 * std::pow (20000, v[q ? T_L2 : T_L1]) / _sr; }
			if (val (b) < .5) continue;
			const double e = std::floor (f), r = f - e;
			const double w = t == SALTOS ? azar ((int64_t) e, q) : t == PASEO ? azar ((int64_t) e, q) + r * (azar ((int64_t) e + 1, q) - azar ((int64_t) e, q)) : onda (t, r);
			mueve (v, (int) val (b + L_A - L_ON), .5 * lados (v[q ? T_P2 : T_P1]) * w * ((int) val (b + L_A - L_ON) == T_PROF ? .5 : 1));
		}
		auto tau = [&] (double n) { const double T = n <= .5 ? 2 * n : 1 + 18 * (n - .5); return 1 - std::exp (-2.302585 / (std::max (.005, T) * _sr)); };
		const double a = tau (v[T_ATAQUE]), s = tau (v[T_SOLTAR]), baja = std::exp (-1 / (.01 * _sr));
		for (int j = 0; j < k; j++) {
			_pico = std::max (std::max (std::fabs (x[j][0]), std::fabs (x[j][1])), _pico * baja);
			_env += (_pico - _env) * (_pico > _env ? a : s);
		}
		if (val (E_ON) > .5) mueve (v, (int) val (E_A), lados (v[T_PROF]) * _env * 10 * ((int) val (E_A) == T_PROF ? .5 : 1));
		for (int d = 0; d < DESTINOS; d++) _ahora[d] = (float) v[d];
	}

	void trozo (double (*x)[2], int k, double p, double por, bool anda)
	{
		double v[DESTINOS], seco[TROZO][2], rechazo[TROZO][2] = {};
		modula (v, k, p, por, anda, x);
		const double ent = db (1.023 * val (ENTRADA) * .01), sal = std::pow (v[T_SALIDA], 2.732), mez = v[T_MEZCLA];
		if (_ent < 0) { _ent = ent; _sal = sal; _mez = mez; }
		for (int j = 0; j < k; j++) for (int c = 0; c < 2; c++) { seco[j][c] = x[j][c]; x[j][c] *= _ent + (ent - _ent) * (j + 1) / k; }
		_ent = ent;
		for (auto& o : _orden) bloque (o, x, rechazo, k, v);
		const int tope_ = (int) val (TOPE);
		for (int j = 0; j < k; j++) {
			const double f = (j + 1.) / k, m = _mez + (mez - _mez) * f, g = _sal + (sal - _sal) * f;
			for (int c = 0; c < 2; c++) x[j][c] = (seco[j][c] + m * (x[j][c] - seco[j][c])) * g;
			if (tope_ == 1) for (int c = 0; c < 2; c++) x[j][c] = tope (x[j][c], -1, 1);
			else if (tope_ == 2) _techo.tic (x[j]);
		}
		_mez = mez; _sal = sal;
	}

	void bloque (int b, double (*x)[2], double (*rechazo)[2], int k, const double* v)
	{
		static const int LLAVE[BLOQUES] = { BP_ON, D_ON, D_ON, F_ON, M_ON, D_ON, B_ON, C_ON, BP_ON };
		const double meta = val (LLAVE[b]) > .5;
		if (_sube[b] < 0) _sube[b] = meta;
		if (_sube[b] <= 0 && meta <= 0) return;
		if (_sube[b] <= 0) borra (b);
		const double paso = 1 / (.005 * _sr);
		double g[TROZO];
		for (int j = 0; j < k; j++) g[j] = _sube[b] = tope (_sube[b] + (meta > .5 ? paso : -paso), 0, 1);
		auto funde = [&] (int j, const double* y, double m = 1) { for (int c = 0; c < 2; c++) x[j][c] += g[j] * m * (y[c] - x[j][c]); };
		switch (b) {
		case B_BANDA: {
			const auto t = Banda::tono ((int) val (BP_TIPO), v[T_BAJO], v[T_ALTO], v[T_RB], v[T_RA], _sr);
			for (int j = 0; j < k; j++) {
				double y[2] = { x[j][0], x[j][1] };
				_banda.tic (y, t);
				for (int c = 0; c < 2; c++) rechazo[j][c] = g[j] * (x[j][c] - y[c]);
				funde (j, y);
			}
			break;
		}
		case B_D1: case B_D2: case B_D3: {
			const int q = b == B_D1 ? 0 : b == B_D2 ? 1 : 2;
			const auto t = Distorsion::tono (SUCIOS[(int) val (D1_TIPO + 2 * q)], v[T_D1 + q], _sr);
			if (t.a <= 0) break;
			for (int j = 0; j < k; j++) { const double y[2] = { _sucio[q][0].tic (x[j][0], t), _sucio[q][1].tic (x[j][1], t) }; funde (j, y); }
			break;
		}
		case B_FILTRO: {
			const auto t = Filtro::tono (FILTROS[(int) val (F_TIPO)], v[T_CORTE], v[T_RES], v[T_DRIVE], _sr);
			for (int j = 0; j < k; j++) { double y[2] = { x[j][0], x[j][1] }; _filtro.tic (y, t); funde (j, y, v[T_FMEZCLA]); }
			break;
		}
		case B_MECE:
			for (int j = 0; j < k; j++) { double y[2] = { x[j][0], x[j][1] }; _mece.tic (y, (int) val (M_TIPO), v[T_MMEZCLA], Mece::ritmo (v[T_RITMO])); funde (j, y); }
			break;
		case B_GRAVES:
			_graves.pon (BAJOS[(int) val (B_TIPO)], v[T_GRAVES], v[T_TONO]);
			for (int j = 0; j < k; j++) { double y[2] = { x[j][0], x[j][1] }; _graves.tic (y); funde (j, y); }
			break;
		case B_COMP:
			_comp.pon ((int) val (C_TIPO), v[T_COMP], v[T_CSOLTAR]);
			for (int j = 0; j < k; j++) { double y[2] = { x[j][0], x[j][1] }; _comp.tic (y); funde (j, y); }
			break;
		case B_RECHAZO:
			for (int j = 0; j < k; j++) for (int c = 0; c < 2; c++) x[j][c] += v[T_RECHAZO] * rechazo[j][c];
			break;
		}
	}
	void borra (int b)
	{
		switch (b) {
		case B_BANDA: _banda.limpiar (); break;
		case B_D1: case B_D2: case B_D3: for (auto& c : _sucio[b == B_D1 ? 0 : b == B_D2 ? 1 : 2]) c.limpiar (); break;
		case B_FILTRO: _filtro.limpiar (); break;
		case B_MECE: _mece.limpiar (); break;
		case B_GRAVES: _graves.limpiar (); break;
		case B_COMP: _comp.limpiar (); break;
		default: break;
		}
	}

	// ---- ventana
	Mirada _mira;
	int _coge = -1;
	float _lleva = 0, _desde = 0;

	const char* corto (int q) const { return CORTOS[(int) val (D1_TIPO + 2 * q)]; }
	void sitios (float* a, float* w) const
	{
		static const float W[BLOQUES] = { 105, 90, 90, 90, 90, 90, 150, 125, 125 };
		float x = 23;
		for (int i = 0; i < BLOQUES; i++) a[i] = x, w[i] = W[_orden[i]], x += w[i] + 3;
	}
	/** Nombre del destino, con el tipo de cada distorsión; entre corchetes si ahora no hace nada. */
	std::string destino (int d, const char* lista) const
	{
		if (d < 0) return "None";
		std::string s = lista;
		const int t = FILTROS[(int) val (F_TIPO)];
		if (d >= T_D1 && d <= T_D3) s = std::string ("Distortion ") + params ()[D1_TIPO].pasos[(int) val (D1_TIPO + 2 * (d - T_D1))];
		const bool sin_res = t == F_BITS || t == F_GRIT || t == F_DIRT || t == F_MUESTRAS || t == RING, sin_drive = sin_res || t == NOTCH || t == LP12_CLEAN || t == BP6_CLEAN || t == HP12_CLEAN;
		return (d == T_RES && sin_res) || (d == T_DRIVE && sin_drive) ? "[" + s + "]" : s;
	}
	/** Lo que mueve a un mando: el primer modulador encendido que lo tenga de destino. */
	Mueve aro (int d) const
	{
		Mueve m;
		const double n = normal (QUIEN[d]);
		double a = n, b = n;
		auto suma = [&] (double lo, double hi) { m.si = true; a += std::min (lo, hi); b += std::max (lo, hi); };
		for (int z : { X_ON, Y_ON }) if (val (z) > .5) for (int c : { 2, 4 }) if (val (z + c) == d + 1 && val (z + c + 1) != 0) suma (0, val (z + c + 1) * .01);
		for (int z : { (int) L_ON, L_ON + OTRO_LFO }) if (val (z) > .5 && val (z + L_A - L_ON) == d && val (z + L_PROF - L_ON) != 0) { const double h = .005 * std::fabs (val (z + L_PROF - L_ON)); suma (-h, h); }
		if (val (E_ON) > .5 && val (E_A) == d && val (E_PROF) != 0) suma (0, val (E_PROF) * .01);
		m.a = a; m.b = b; m.ahora = _ahora[d];
		return m;
	}
	void mando (Lienzo& l, int d, const char* t, float x, float y, bool vivo, bool doble = false) { perilla (*this, l, QUIEN[d], t, x, y, vivo, _mira, doble, aro (d)); }
	void titulo (Lienzo& l, int llave, const char* t, float x, float y)
	{
		const bool vivo = llave < 0 || val (llave) > .5;
		if (llave >= 0) boton_encender (*this, l, llave, x, y);
		l.texto (t, llave < 0 ? x : x + 16, y + 7.2f, 20.6f, llave < 0 ? TITULO.alfa (.7f) : apaga (TITULO, vivo), Izq);
	}
};

void Phat::pintar (Lienzo& l)
{
	_mira.mira (*this);
	l.rect (0, 0, 1028, 706, Color::hex (0x1b1b1b));
	static const float X[5] = { 0, 274.5f, 517, 760, 1028 };
	for (int c = 0; c < 4; c++) {
		const float w = X[c + 1] - X[c];
		if (c == 0 || c == 3) panel (l, X[c], 0, w, 244, 0x603d39, 0x563530);
		panel (l, X[c], 244, w, 188, 0x553331, 0x4f2e29);
		panel (l, X[c], 432, w, 202, 0x37211e, 0x2f1815);
	}
	panel (l, 517, 0, 243, 123, 0x432b29, 0x3e2724);
	panel (l, 517, 123, 243, 121, 0x402826, 0x3c2520);
	cuadro_xy (*this, l, 0, val (X_POS) * .01, val (Y_POS) * .01);
	const Color raya = Color::hex (0x1b0c0b, .6f);
	for (int c = 1; c < 4; c++) l.rect (X[c] - .5f, 0, 1, 634, raya);
	for (float y : { 244.f, 432.f }) l.rect (0, y - .5f, 1028, 1, raya);
	l.rect (517, 122.5f, 243, 1, raya);
	l.rect (0, 634, 1028, 36, Color::hex (0x452321));
	l.texto ("Phat FX", 513.5f, 691.5f, 19.5f, Color::hex (0x9a9a9a), Centro);

	// Bandpass
	bool v = val (BP_ON) > .5;
	titulo (l, BP_ON, "BANDPASS", 26, 20);
	menu (*this, l, BP_TIPO, 253, 22, Der, v);
	l.texto ("Low", 47, 62, 14.8f, apaga (ROTULO, v), Centro);
	l.texto ("High", 223.5f, 62, 14.8f, apaga (ROTULO, v), Centro);
	{
		auto cifra_hz = [&] (int i, float x) { const double f = val (i); char b[24]; snprintf (b, sizeof b, f < 100 ? "%.1f" : "%.0f", f); valor (l, b, "Hz", x, 81, apaga (NARANJA.alfa (.9f), v)); };
		cifra_hz (BP_BAJO, 47.5f);
		cifra_hz (BP_ALTO, 224);
		const float a = 48 + 175 * (float) normal (BP_BAJO), b = 48 + 175 * (float) normal (BP_ALTO), y = 115;
		const Color c = apaga (NARANJA, v);
		l.rect (std::min (a, b), y - 2.2f, std::fabs (b - a), 4.4f, a < b ? c : Color::hex (0x1b0b0b, .7f));
		const float m = (a + b) / 2;
		for (int q = 0; q < 2; q++) {
			const float x = q ? b : a;
			l.rect (x - 4.7f, y - 14.5f, 9.4f, 29, Color::hex (0xa58884, v ? .4f : .3f));
			l.rect (x - .9f, y - 9.5f, 1.8f, 19, c);
			const Mueve w = aro (q ? T_ALTO : T_BAJO);
			if (w.si) {
				const float r0 = 48 + 175 * (float) std::clamp (std::min (w.a, w.b), 0., 1.), r1 = 48 + 175 * (float) std::clamp (std::max (w.a, w.b), 0., 1.);
				l.rect (r0, y + 17, r1 - r0, 1.9f, MARCA);
				l.circulo (48 + 175 * (float) w.ahora, y + 18, 2.3f, Color::hex (0xf4f6fb));
			}
		}
		const float z0 = std::min (30.f, a - 8), z1 = std::max (243.f, b + 8);
		if (a <= b) zonas.push_back ({ Zona::Horizontal, BP_BAJO, z0, y - 16, m - z0, 32, 0, 175 }), zonas.push_back ({ Zona::Horizontal, BP_ALTO, m, y - 16, z1 - m, 32, 0, 175 });
		else zonas.push_back ({ Zona::Horizontal, BP_ALTO, z0, y - 16, m - z0, 32, 0, 175 }), zonas.push_back ({ Zona::Horizontal, BP_BAJO, m, y - 16, z1 - m, 32, 0, 175 });
	}
	mando (l, T_RB, "Low Res", 53, 203, v);
	mando (l, T_RECHAZO, "Reject Mix", 137, 203, v);
	mando (l, T_RA, "High Res", 219, 203, v);

	// X e Y
	for (int q = 0; q < 2; q++) {
		const int b = q ? Y_ON : X_ON;
		const float y = q ? 124.f : 0;
		const bool si = val (b) > .5;
		titulo (l, b, q ? "Y" : "X", 538.5f, y + 20);
		l.texto ("Depth", 736, y + 27, 14.8f, apaga (ROTULO, si), Der);
		for (int k = 0; k < 2; k++) {
			const int t = b + 2 + 2 * k, d = (int) val (t) - 1;
			const float Y = y + 58 + 31 * k;
			menu (*this, l, t, 532, Y, Izq, si, destino (d, params ()[t].pasos[d + 1]));
			valor (l, params ()[t + 1].texto (val (t + 1), false), "%", 727, Y, apaga (NARANJA.alfa (.9f), si && d >= 0), Der);
			zonas.push_back ({ Zona::Perilla, t + 1, 682, Y - 14, 70, 28, 0, 200 });
		}
	}

	// Filter
	v = val (F_ON) > .5;
	titulo (l, F_ON, "FILTER", 784, 20);
	menu (*this, l, F_TIPO, 1008, 22, Der, v);
	{
		const int t = FILTROS[(int) val (F_TIPO)];
		const bool peine = t == PEINE_NEG || t == PEINE_PM || t == PEINE_POS, cantidad = t == F_BITS || t == F_GRIT || t == F_DIRT, frec = t == RING || t == F_MUESTRAS, limpio = t == LP12_CLEAN || t == BP6_CLEAN || t == HP12_CLEAN;
		mando (l, T_CORTE, peine || frec ? "Freq" : cantidad ? "Amount" : "Cutoff", 835, 103, v);
		if (!cantidad && !frec) mando (l, T_RES, peine ? "F-Back" : t == NOTCH || t == PEAKING ? "Gain" : "Res", 951, 103, v, t == PEINE_PM || t == PEAKING);
		if (!cantidad && !frec && !limpio && t != NOTCH) mando (l, T_DRIVE, peine ? "Damp" : t == PEAKING ? "BW" : "Drive", 835, 203, v);
		mando (l, T_FMEZCLA, "Mix", 951, 203, v);
	}

	// Distortion
	v = val (D_ON) > .5;
	titulo (l, D_ON, "DISTORTION", 26, 263);
	for (int q = 0; q < 3; q++) {
		const float x = q ? 54 + 83.f * q : 53.5f;
		valor (l, params ()[D1].texto (val (D1 + 2 * q), false), "%", x, 311, apaga (NARANJA.alfa (.9f), v));
		mando (l, T_D1 + q, nullptr, x, 359, v);
		menu (*this, l, D1_TIPO + 2 * q, x + 1, 407, Centro, v, corto (q));
	}

	// Mod FX, Bass Enhancer y Compressor
	struct Modulo { int llave, tipo; const char* nombre; int a, b; const char* na, *nb; float x, xa, xb; };
	static const Modulo M[3] = { { M_ON, M_TIPO, "MOD FX", T_MMEZCLA, T_RITMO, "Mix", "Rate", 295.5f, 338, 449.5f },
		{ B_ON, B_TIPO, "BASS ENHANCER", T_GRAVES, T_TONO, "Amount", "Tune", 538.5f, 584, 693 }, { C_ON, C_TIPO, "COMPRESSOR", T_COMP, T_CSOLTAR, "Amount", "Release", 782.5f, 835, 951 } };
	for (const auto& m : M) {
		v = val (m.llave) > .5;
		titulo (l, m.llave, m.nombre, m.x, 264);
		mando (l, m.a, m.na, m.xa, 359, v);
		mando (l, m.b, m.nb, m.xb, 359, v);
		const float x = m.x - (m.llave == C_ON ? 4.5f : 2);
		l.texto ("Type", x, 412, 14.8f, apaga (ROTULO.alfa (.8f), v));
		menu (*this, l, m.tipo, x + 40.5f, 407, Izq, v);
	}

	// Env Follower
	v = val (E_ON) > .5;
	titulo (l, E_ON, "ENV FOLLOWER", 26, 452);
	l.texto ("Target", 23, 505, 14.8f, apaga (ROTULO.alfa (.8f), v));
	menu (*this, l, E_A, 73, 500, Izq, v, destino ((int) val (E_A), params ()[E_A].pasos[(int) val (E_A)]));
	mando (l, T_ATAQUE, "Attack", 53, 588, v);
	mando (l, T_SOLTAR, "Release", 136.5f, 588, v);
	mando (l, T_PROF, "Depth", 219.5f, 588, v, true);

	// LFO
	for (int q = 0; q < 2; q++) {
		const int b = L_ON + q * OTRO_LFO;
		const float x = q ? 242.5f : 0;
		v = val (b) > .5;
		titulo (l, b, q ? "LFO 2" : "LFO 1", 295.5f + x, 452);
		menu (*this, l, b + L_ONDA - L_ON, 496 + x, 454, Der, v);
		l.texto ("Target", 292 + x, 505, 14.8f, apaga (ROTULO.alfa (.8f), v));
		const int a = b + L_A - L_ON;
		menu (*this, l, a, 342 + x, 500, Izq, v, destino ((int) val (a), params ()[a].pasos[(int) val (a)]));
		if (val (b + L_SINC - L_ON) > .5) perilla (*this, l, b + L_DIV - L_ON, "Rate", 338.5f + x, 588, v, _mira, false, {}, Zona::Menu);
		else mando (l, q ? T_L2 : T_L1, "Rate", 338.5f + x, 588, v);
		boton_nota (*this, l, b + L_SINC - L_ON, 393 + x + q * 1.5f, 590.5f, v);
		mando (l, q ? T_P2 : T_P1, "Depth", 448 + x + q, 588, v, true);
	}

	// Master
	titulo (l, -1, "MASTER", 776.5f, 452);
	l.texto ("Limiter", 776, 505, 14.8f, ROTULO.alfa (.8f));
	menu (*this, l, TOPE, 832, 500);
	perilla (*this, l, ENTRADA, "Input", 809.5f, 588, true, _mira, true);
	mando (l, T_MEZCLA, "Mix", 892, 588, true);
	mando (l, T_SALIDA, "Output", 975, 588, true);

	// orden
	float a[BLOQUES], w[BLOQUES];
	sitios (a, w);
	static const int LLAVE[BLOQUES] = { BP_ON, D_ON, D_ON, F_ON, M_ON, D_ON, B_ON, C_ON, BP_ON };
	auto pieza = [&] (int i, float x, bool alza) {
		const int b = _orden[i];
		const bool si = val (LLAVE[b]) > .5;
		static const char* const N[BLOQUES] = { "Bandpass", "", "", "Filter", "Mod FX", "", "Bass Enhancer", "Compressor", "Band Reject" };
		const std::string t = b == B_D1 ? corto (0) : b == B_D2 ? corto (1) : b == B_D3 ? corto (2) : N[b];
		l.rect (x, 641, w[i], 23, alza ? Color::hex (0x7d5854) : si ? Color::hex (0x66433f) : Color::hex (0x573330));
		l.texto (t, x + w[i] / 2, 657.8f, 14.8f, apaga (ROTULO, si || alza), Centro);
	};
	for (int i = 0; i < BLOQUES; i++) {
		if (i != _coge) pieza (i, a[i], false);
		zonas.push_back ({ Zona::Raton, 1 + i, a[i], 638, w[i], 29 });
	}
	if (_coge >= 0) pieza (_coge, a[_coge] + _lleva, true);
}

} // namespace

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Phat> (); }
