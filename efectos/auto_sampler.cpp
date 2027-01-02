// Auto Sampler: toca notas en un instrumento por su salida de notas, graba lo que vuelve por la entrada
// y guarda las muestras (WAV) con un instrumento en formato abierto (SFZ).
#include "nucleo/mandos.hpp"
#include <cmath>
#include <filesystem>
#include <thread>
using namespace ol;

namespace {

enum { DESDE, HASTA, CADA, RONDA, SOSTEN, CAPAS, RESPUESTA, BUCLE, B_INI, B_FIN, DISPARO, GANANCIA };
enum { R_IZQ = 1, R_DER, R_MEDIO, R_CANCELA, R_CAPA, A_GRABA = 50 }; // zonas propias; R_CAPA + k, las velocidades
enum { SIN, BUSCA, FUNDE, FUNDE_REV, PENROSE, IDA_VUELTA };
enum { NOTAS = 120, TECLA0 = 21 };
const float TECLA = 1031.f / NOTAS;

const char* nota_txt (int n)
{
	static std::vector<std::string> t;
	if (t.empty ()) {
		const char* s[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" };
		for (int i = 0; i < 128; i++) t.push_back (std::string (s[i % 12]) + std::to_string (i / 12 - 2));
	}
	return t[std::clamp (n, 0, 127)].c_str ();
}
bool negra (int n) { return (1 << n % 12) & 0x54a; }

std::vector<const char*> numeros (const char* primero, int a)
{
	static const char* const T[] = { "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14", "15", "16", "17", "18", "19", "20", "21", "22", "23", "24", "25", "26", "27", "28", "29", "30", "31", "32" };
	std::vector<const char*> v (T, T + a);
	v[0] = primero;
	return v;
}
std::vector<const char*> todas () { std::vector<const char*> v; for (int i = 0; i < NOTAS; i++) v.push_back (nota_txt (i)); return v; }

FILE* abrir (const std::filesystem::path& p)
{
#ifdef _WIN32
	return _wfopen (p.c_str (), L"wb");
#else
	return fopen (p.c_str (), "wb");
#endif
}

struct Toma { int nota, vel, capa, ronda; };

class AutoSampler final : public Efecto {
public:
	AutoSampler () { for (auto& v : _propias) v = -1; limpiar (); }
	~AutoSampler () { cancela (); }
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Auto Sampler", "Fx|Tools", { 0x4f4c4175, 0x746f5361, 0x6d706c65, 0x67690001 }, 1074, 552, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Range Start", "", 0, NOTAS - 1, 36, Escala::Pasos, 0, todas () },
			{ "Range End", "", 0, NOTAS - 1, 95, Escala::Pasos, 0, todas () },
			{ "Sample Every", "semi", 1, 24, 6, Escala::Pasos, 0 },
			{ "Round Robin", "", 1, 32, 1, Escala::Pasos, 0, numeros ("No", 32) },
			{ "Sustain", "sec", .5, 60, 10, Escala::Lineal, 1 },
			{ "Velocity Layers", "", 1, 16, 1, Escala::Pasos, 0, numeros ("1", 16) },
			{ "Velocity Response", "", 0, 7, 3, Escala::Pasos, 0, { "Exp3", "Exp2", "Exp1", "Linear", "Log 1", "Log 2", "Log 3", "Custom" } },
			{ "Auto Loop", "", 0, 5, 0, Escala::Pasos, 0, { "None", "Search", "Search with XFade", "Search with Rev XFade", "Penrose Machine", "Bidirectional" } },
			{ "Auto Loop Start", "%", 0, 100, 40, Escala::Lineal, 0 },
			{ "Auto Loop End", "%", 0, 100, 90, Escala::Lineal, 0 },
			{ "One Shot", "", 0, 1, 0, Escala::Pasos, 0, { "Off", "On" } },
			{ "Input Gain", "dB", -30, 30, 0, Escala::Lineal, 0 },
		};
		return p;
	}
	bool da_notas () const override { return true; }
	const char* extension () const override { return "sfz"; }

	void preparar (double sr) override { if (sr != _sr) cancela (); _sr = sr; limpiar (); }
	void limpiar () override { for (int c = 0; c < 2; c++) { _e[c] = 0; _pico[c] = 0; _rms[c] = 0; _alto[c] = 0; } }

	void guardar (std::vector<uint8_t>& d) const override { for (auto& v : _propias) d.push_back ((uint8_t) v.load ()); }
	void cargar (const uint8_t* d, size_t n) override { for (size_t i = 0; i < n && i < 16; i++) _propias[i] = d[i] > 127 ? -1 : d[i]; }

	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		for (int c = 0; c < 2; c++) memmove (out[c], in[c], n * sizeof (float));
		const float g = (float) db (val (GANANCIA));
		const double k = 1 - std::exp (-1 / (.15 * _sr)), baja = std::pow (10., -20 / 20. / _sr);
		for (int c = 0; c < 2; c++) {
			double e = _e[c], a = _alto[c];
			for (int q = 0; q < n; q++) {
				const double x = g * in[c][q], m = std::fabs (x);
				e += k * (x * x - e);
				a = std::max (m, a * baja);
			}
			_e[c] = e + 1e-20;
			_alto[c] = a;
			_rms[c] = (float) std::sqrt (e);
			_pico[c] = (float) a;
		}
		if (_para.exchange (false) && _suena >= 0) { notas.push_back ({ 0, _suena, 0, false }); _suena = -1; }
		const int f = _fase.load (std::memory_order_acquire);
		if (f != ESPERA && f != TOCA && f != SUELTA) return;
		for (int q = 0; q < n; q++) {
			const float x = g * in[0][q], y = g * in[1][q], m = std::max (std::fabs (x), std::fabs (y));
			_calma = m > 1e-4f ? 0 : _calma + 1;
			if (_fase == ESPERA) { // un momento de silencio antes de cada nota
				if (++_t < .15 * _sr || (_calma < .05 * _sr && _t < 3 * _sr)) continue;
				const Toma& o = _tomas[_cual];
				notas.push_back ({ q, o.nota, o.vel / 127.f, true });
				_suena = o.nota;
				_t = _n = 0;
				_fase = TOCA;
			}
			const size_t i = _n;
			if (i < _graba[0].size ()) { _graba[0][i] = x; _graba[1][i] = y; _n = i + 1; }
			const int b = (int) (i / _trozo);
			if (b < BARRAS) { if (m > _forma[b]) _forma[b] = m; if (m > _tope) _tope = m; }
			_t++;
			if (_fase == TOCA && _t >= _sosten) {
				notas.push_back ({ q, _suena, 0, false });
				_suena = -1;
				_fin = i + 1;
				_t = 0;
				_fase = SUELTA;
			}
			else if (_fase == SUELTA && ((_calma > .1 * _sr && _t > .1 * _sr) || _t > SUELTA_MAX * _sr || _n >= _graba[0].size ())) {
				_t = 0;
				_fase.store (ESCRIBE, std::memory_order_release);
				return;
			}
		}
	}

	std::vector<std::pair<int, double>> seguir (int i) override
	{
		_ve_capas = i == CAPAS || i == RESPUESTA;
		if (i == DESDE && val (DESDE) > val (HASTA)) return { { HASTA, val (DESDE) } };
		if (i == HASTA && val (DESDE) > val (HASTA)) return { { DESDE, val (HASTA) } };
		if (i == B_INI && val (B_INI) > val (B_FIN) - 1) return { { B_FIN, val (B_INI) + 1 } };
		if (i == B_FIN && val (B_INI) > val (B_FIN) - 1) return { { B_INI, val (B_FIN) - 1 } };
		return {};
	}
	void raton (int id, int fase, float x, float y, bool, bool) override
	{
		if (flecha_raton (*this, id, fase, 1)) {
			if (!fase) { const auto m = mandar.back (); pon (m.first, m.second); for (auto& o : seguir (m.first)) mandar.push_back (o); }
			return;
		}
		if (id == R_CANCELA) { if (!fase) cancela (); return; }
		if (id >= R_CAPA && id < R_CAPA + 16) {
			if (fase == 0) for (int k = 0; k < 16; k++) _propias[k] = velocidad (k); // lo que se ve pasa a ser lo propio
			_propias[id - R_CAPA] = std::clamp ((int) std::lround ((464 - y) / 136 * 127), 1, 127);
			if (val (RESPUESTA) != 7) mandar.push_back ({ RESPUESTA, 7 });
			cambios++;
			return;
		}
		const int t = (int) std::floor ((x - TECLA0) / TECLA);
		if (fase == 0) { _asa = t; _a0 = (int) val (DESDE); _b0 = (int) val (HASTA); return; }
		if (fase != 1) return;
		int a = _a0, b = _b0, d = t - _asa;
		if (id == R_IZQ) a = std::clamp (a + d, 0, b);
		else if (id == R_DER) b = std::clamp (b + d, a, NOTAS - 1);
		else { d = std::clamp (d, -a, NOTAS - 1 - b); a += d; b += d; }
		if (a != val (DESDE)) mandar.push_back ({ DESDE, a });
		if (b != val (HASTA)) mandar.push_back ({ HASTA, b });
	}

	/** Elegido el nombre: empieza la grabación. */
	void destino (int, const std::string& ruta) override
	{
		cancela ();
		_ruta = std::filesystem::u8path (ruta);
		_tomas.clear ();
		for (int q : notas_elegidas ()) for (int c = 0; c < (int) val (CAPAS); c++) for (int r = 0; r < (int) val (RONDA); r++) _tomas.push_back ({ q, velocidad (c), c, r });
		_sosten = val (SOSTEN) * _sr;
		for (auto& g : _graba) g.assign ((size_t) (_sosten + (SUELTA_MAX + 1) * _sr), 0);
		_trozo = std::max (1, (int) (.005 * _sr));
		_opciones = { (int) val (BUCLE), val (B_INI) / 100, val (B_FIN) / 100, val (DISPARO) > .5 };
		_hechas.clear ();
		_cual = 0;
		_corta = false;
		siguiente ();
		_hilo = std::thread ([this] { escribe_todo (); });
	}

	void pintar (Lienzo& l) override
	{
		if (_hilo.joinable () && _acabado) { _hilo.join (); _acabado = false; } // terminó solo
		const bool graba = _hilo.joinable ();
		const float k = graba ? .45f : 1;
		const Color caja = Color::hex (graba ? 0x242424 : 0x303030);
		l.rect (0, 0, 1074, 552, Color::hex (0x1c1c1c));
		teclado (l, graba);
		const int A[] = { DESDE, HASTA, CADA }, C[] = { B_INI, B_FIN };
		const char* NA[] = { "Range Start:", "Range End:", "Sample Every:" }, *NC[] = { "Auto Loop Start:", "Auto Loop End:" };
		for (int q = 0; q < 3; q++) {
			nombre (l, NA[q], 110, 174 + 28.f * q);
			caja_flechas (*this, l, A[q], q == 2 ? std::to_string ((int) val (CADA)) + " semi" : nota_txt ((int) val (A[q])), 121, 174 + 28.f * q, 113, k, caja);
		}
		nombre (l, "Round Robin:", 110, 258);
		caja_menu (*this, l, RONDA, 121, 258, 113, true, k, caja);
		nombre (l, "Sustain:", 413, 174);
		caja_flechas (*this, l, SOSTEN, params ()[SOSTEN].texto (val (SOSTEN)), 423, 174, 113, k, caja);
		nombre (l, "Velocity Layers:", 413, 202);
		caja_menu (*this, l, CAPAS, 423, 202, 113, true, k, caja);
		nombre (l, "Velocity Response:", 413, 230);
		caja_menu (*this, l, RESPUESTA, 423, 230, 113, true, k, caja);
		nombre (l, "Auto Loop:", 715, 174);
		caja_menu (*this, l, BUCLE, 725, 174, 113, true, k, caja);
		for (int q = 0; q < 2; q++) {
			nombre (l, NC[q], 715, 202 + 28.f * q);
			caja_flechas (*this, l, C[q], params ()[C[q]].texto (val (C[q])), 725, 202 + 28.f * q, 113, k, caja);
		}
		nombre (l, "One Shot:", 1020, 174);
		casilla (*this, l, DISPARO, 1033, 174, k);
		if (graba) onda (l);
		else if (_ve_capas) capas (l);
		else {
			nivel (l);
			nombre (l, "Input Gain", 400, 471);
			corredera (*this, l, GANANCIA, 405, 471, 264);
			l.texto (std::to_string ((int) std::lround (val (GANANCIA))) + "dB", 677, 475.6f, LETRA_TAM, LETRA);
		}
		boton_liso (l, "Sample", 984, 498, 67, k, caja);
		if (!graba) { archivo = "Auto Sampled Instrument." + std::string (extension ()); zonas.push_back ({ Zona::Guardar, A_GRABA, 984, 488, 67, 20 }); }
		l.texto ("Auto Sampler", 537, 538, 19.4f, CLARO.alfa (graba ? .6f : 1), Centro);
	}

private:
	enum { QUIETO, ESPERA, TOCA, SUELTA, ESCRIBE };
	enum { BARRAS = 16384, SUELTA_MAX = 10 };
	struct Opciones { int bucle; double ini, fin; bool disparo; };
	struct Hecha { Toma t; std::string archivo; size_t a = 0, b = 0; double suelta = 0; }; // a, b: bucle

	double _sr = 48000, _e[2] = {}, _alto[2] = {};
	std::atomic<float> _rms[2], _pico[2];
	std::atomic<int> _propias[16];
	bool _ve_capas = false;
	int _asa = 0, _a0 = 0, _b0 = 0;

	// Grabación: el sonido avanza las fases hasta ESCRIBE; el hilo guarda la toma y pone la siguiente en ESPERA
	std::atomic<int> _fase { QUIETO }, _cual { 0 };
	std::atomic<bool> _corta { false }, _acabado { false }, _para { false };
	std::atomic<size_t> _n { 0 };
	std::vector<Toma> _tomas;
	std::vector<float> _graba[2];
	std::atomic<float> _forma[BARRAS] = {}, _tope { 0 };
	int _trozo = 240, _suena = -1;
	double _sosten = 0, _t = 0, _calma = 0;
	size_t _fin = 0;
	Opciones _opciones {};
	std::vector<Hecha> _hechas;
	std::filesystem::path _ruta;
	std::thread _hilo;

	int velocidad (int k) const
	{
		static const double P[] = { 2, 1.56, 1.25, 1, .8, .5, .25 };
		const int n = (int) val (CAPAS), r = (int) val (RESPUESTA);
		if (r == 7 && _propias[k] > 0) return _propias[k];
		return std::clamp ((int) std::lround (127 * std::pow (std::min (1., (k + 1.) / n), r == 7 ? 1 : P[r])), 1, 127);
	}
	std::vector<int> notas_elegidas () const
	{
		std::vector<int> v;
		const int a = (int) val (DESDE), b = (int) val (HASTA), c = (int) val (CADA);
		for (int q = a; q < b; q += c) v.push_back (q);
		v.push_back (std::max (a, b)); // la última siempre
		return v;
	}

	void siguiente ()
	{
		for (auto& f : _forma) f = 0;
		_tope = 0;
		_n = 0;
		_t = _calma = 0;
		_fase.store (ESPERA, std::memory_order_release);
	}
	void cancela ()
	{
		_corta = true;
		if (_hilo.joinable ()) _hilo.join ();
		if (_fase.exchange (QUIETO) != QUIETO) _para = true;
		_acabado = false;
	}
	void escribe_todo ()
	{
		namespace fs = std::filesystem;
		std::error_code mal;
		fs::path dir = _ruta;
		dir.replace_extension ();
		fs::create_directories (dir, mal);
		while (!_corta) {
			if (_fase.load (std::memory_order_acquire) != ESCRIBE) { std::this_thread::sleep_for (std::chrono::milliseconds (5)); continue; }
			guarda_toma (dir);
			if (_cual + 1 >= (int) _tomas.size ()) break;
			_cual++;
			siguiente ();
		}
		if (_corta) { // se cancela: fuera lo que se llevaba escrito
			for (auto& h : _hechas) fs::remove (dir / fs::u8path (h.archivo), mal);
			fs::remove (dir, mal); // solo si ha quedado vacía
			return;
		}
		if (!_hechas.empty ()) instrumento (dir.filename ().u8string ());
		else fs::remove (dir, mal);
		_fase = QUIETO;
		_acabado = true;
	}

	void guarda_toma (const std::filesystem::path& dir)
	{
		const Toma& t = _tomas[_cual];
		const size_t n = _n;
		float alto = 0;
		for (auto& g : _graba) for (size_t i = 0; i < n; i++) alto = std::max (alto, std::fabs (g[i]));
		if (alto < 1e-4f) return; // no ha sonado nada
		auto fuerte = [&] (size_t i) { return std::max (std::fabs (_graba[0][i]), std::fabs (_graba[1][i])) > alto * .001f; };
		size_t a = 0, z = n;
		while (a < n && !fuerte (a)) a++;
		while (z > a + 1 && !fuerte (z - 1)) z--;
		a -= std::min (a, (size_t) (.0005 * _sr));
		std::vector<float> v[2];
		for (int c = 0; c < 2; c++) v[c].assign (_graba[c].begin () + a, _graba[c].begin () + z);
		Hecha h;
		h.t = t;
		h.suelta = std::clamp ((double) z - (double) _fin, .03 * _sr, 10 * _sr) / _sr;
		if (_opciones.bucle && !_opciones.disparo) bucle (v, _fin > a ? std::min (_fin - a, v[0].size ()) : v[0].size (), h);
		char b[96];
		snprintf (b, sizeof b, " %s V%d", nota_txt (t.nota), t.vel);
		h.archivo = dir.filename ().u8string () + b + (val (RONDA) > 1 ? " RR" + std::to_string (t.ronda + 1) : "") + ".wav";
		if (wav (dir / std::filesystem::u8path (h.archivo), v, h)) _hechas.push_back (h);
	}

	/** Busca un bucle entre los dos puntos pedidos y, según el modo, retoca el sonido para que no se note. */
	void bucle (std::vector<float>* v, size_t largo, Hecha& h)
	{
		const int W = (int) (.02 * _sr), R = (int) (.06 * _sr);
		if (largo < (size_t) (4 * W + 2 * R)) return;
		auto m = [&] (size_t i) { return v[0][i] + v[1][i]; };
		size_t s = std::clamp ((size_t) (_opciones.ini * largo), (size_t) W, largo - 3 * W), e = std::clamp ((size_t) (_opciones.fin * largo), s + 2 * W, largo - W);
		// Empieza al cruzar por cero; si el sonido va a darse la vuelta, en una cresta, donde no se nota el giro
		const bool gira = _opciones.bucle == FUNDE_REV || _opciones.bucle == IDA_VUELTA;
		auto cresta = [&] (size_t i) { return (m (i) - m (i - 1)) * (m (i + 1) - m (i)) <= 0; };
		for (size_t i = s; i < std::min (s + R, e - 2 * W); i++) if (gira ? cresta (i) : m (i - 1) < 0 && m (i) >= 0) { s = i; break; }
		if (_opciones.bucle != IDA_VUELTA) {
			double mejor = -2;
			size_t donde = e;
			for (size_t q = std::max (e - std::min (e, (size_t) R), s + 2 * W); q < std::min (e + R, largo - W); q++) {
				double xy = 0, xx = 1e-12, yy = 1e-12;
				for (int i = -W; i < W; i += 2) { const double x = m (s + i), y = m (q + i); xy += x * y; xx += x * x; yy += y * y; }
				const double salto = std::fabs (m (q) - m (s)) + std::fabs (m (q - 1) - m (s - 1)); // lo que se oiría en la juntura
				const double r = xy / std::sqrt (xx * yy) - .05 * std::fabs (std::log (xx / yy)) - .5 * salto / std::sqrt (xx / W);
				if (r > mejor) { mejor = r; donde = q; }
			}
			e = donde;
		}
		else for (size_t i = e; i > s + 2 * W; i--) if (cresta (i)) { e = i + 1; break; }
		const size_t X = std::min ({ (size_t) ((_opciones.bucle == BUSCA ? .002 : .1) * _sr), s, (e - s) / 2 }); // al buscar sin fundido, lo justo para que no haya chasquido
		for (int c = 0; c < 2; c++) {
			auto& x = v[c];
			const std::vector<float> o = x;
			switch (_opciones.bucle) {
				case BUSCA: case FUNDE: for (size_t i = 0; i < X; i++) { const float t = (i + 1.f) / X; x[e - X + i] = o[e - X + i] * (1 - t) + o[s - X + i] * t; } break;
				case FUNDE_REV: for (size_t i = 0; i < X; i++) { const float t = (i + 1.f) / X; x[e - X + i] = o[e - X + i] * (1 - t) + o[s + X - i] * t; } break;
				case PENROSE: { // las dos mitades del bucle, una entrando mientras sale la otra
					const size_t N = (e - s) / 2;
					for (size_t i = 0; i < N; i++) { const float t = (float) i / N * PI_F / 2; x[s + i] = o[s + i] * std::sin (t) + o[s + N + i] * std::cos (t); }
					for (size_t i = 0; i < X; i++) { const float t = (i + 1.f) / X; x[s - X + i] = o[s - X + i] * (1 - t) + o[s + N - X + i] * t; }
					break;
				}
				case IDA_VUELTA: x.resize (e); for (size_t i = e - 1; i-- > s + 1;) x.push_back (o[i]); break;
				default: break;
			}
		}
		if (_opciones.bucle == PENROSE) e = s + (e - s) / 2;
		if (_opciones.bucle == IDA_VUELTA) e = v[0].size ();
		for (int c = 0; c < 2; c++) { v[c].resize (e); for (int i = 0; i < 8; i++) v[c].push_back (v[c][s + i]); } // unas muestras de más para quien interpole
		h.a = s;
		h.b = e;
	}

	bool wav (const std::filesystem::path& p, const std::vector<float>* v, const Hecha& h)
	{
		FILE* f = abrir (p);
		if (!f) return false;
		const uint32_t n = (uint32_t) v[0].size (), datos = n * 6, sr = (uint32_t) _sr, extra = h.b ? 68 : 0;
		auto u4 = [&] (uint32_t x) { fwrite (&x, 4, 1, f); };
		auto u2 = [&] (uint16_t x) { fwrite (&x, 2, 1, f); };
		fwrite ("RIFF", 1, 4, f); u4 (36 + datos + extra); fwrite ("WAVEfmt ", 1, 8, f); u4 (16); u2 (1); u2 (2); u4 (sr); u4 (sr * 6); u2 (6); u2 (24);
		if (extra) { fwrite ("smpl", 1, 4, f); u4 (60); u4 (0); u4 (0); u4 (1000000000u / sr); u4 (h.t.nota); u4 (0); u4 (0); u4 (0); u4 (1); u4 (0); u4 (0); u4 (0); u4 ((uint32_t) h.a); u4 ((uint32_t) h.b - 1); u4 (0); u4 (0); }
		fwrite ("data", 1, 4, f); u4 (datos);
		std::vector<uint8_t> d (datos);
		for (uint32_t i = 0, j = 0; i < n; i++) for (int c = 0; c < 2; c++) {
			const int32_t x = (int32_t) std::lround (std::clamp (v[c][i], -1.f, 1.f) * 8388607.);
			d[j++] = (uint8_t) x; d[j++] = (uint8_t) (x >> 8); d[j++] = (uint8_t) (x >> 16);
		}
		const bool bien = fwrite (d.data (), 1, d.size (), f) == d.size ();
		return !fclose (f) && bien;
	}

	void instrumento (const std::string& carpeta)
	{
		FILE* f = abrir (_ruta);
		if (!f) return;
		std::vector<int> ns;
		for (auto& t : _tomas) if (ns.empty () || ns.back () != t.nota) ns.push_back (t.nota);
		fprintf (f, "// OpenLogic Auto Sampler\n<control>\ndefault_path=%s/\n", carpeta.c_str ());
		for (auto& h : _hechas) {
			// Cada muestra llega hasta la mitad del camino a sus vecinas; en velocidad, desde la capa de abajo
			size_t k = std::find (ns.begin (), ns.end (), h.t.nota) - ns.begin ();
			const int a = k ? (ns[k - 1] + ns[k]) / 2 + 1 : 0, b = k + 1 < ns.size () ? (ns[k] + ns[k + 1]) / 2 : 127;
			int lo = 1, hi = h.t.vel;
			bool ultima = true;
			for (auto& t : _tomas) { if (t.vel < h.t.vel) lo = std::max (lo, t.vel + 1); if (t.vel > h.t.vel) ultima = false; }
			if (ultima) hi = 127;
			fprintf (f, "\n<region> sample=%s\nlokey=%d hikey=%d pitch_keycenter=%d lovel=%d hivel=%d amp_veltrack=0 ampeg_release=%.3f\n", h.archivo.c_str (), a, b, h.t.nota, lo, hi, h.suelta);
			int rondas = 0;
			for (auto& t : _tomas) if (t.nota == h.t.nota && t.capa == h.t.capa) rondas++;
			if (rondas > 1) fprintf (f, "seq_length=%d seq_position=%d\n", rondas, h.t.ronda + 1);
			if (h.b) fprintf (f, "loop_mode=loop_continuous loop_start=%zu loop_end=%zu\n", h.a, h.b - 1);
			else fprintf (f, "loop_mode=%s\n", _opciones.disparo ? "one_shot" : "no_loop");
		}
		fclose (f);
	}

	// Dibujo
	static void pantalla (Lienzo& l, float h)
	{
		l.rect (21.5f, 307.5f, 1030, h + 1, Color (0, 0, 0));
		l.rect (22.5f, 308.5f, 1028, h - 1, Pintura::funcion ([=] (float x, float y) {
			const float d = std::min (std::min (x - 22, 1051 - x), std::min (y - 308, 308 + h - y)), t = std::min (1.f, d / 24), r = ((int) y & 1) * .002f;
			return Color (.062f + .026f * t + r, .087f + .027f * t + r, .12f + .036f * t + r, 1);
		}));
	}
	void teclado (Lienzo& l, bool graba)
	{
		static const float B[] = { 0, 1.53f, 3.35f, 5, 6.63f, 8.48f, 10.35f, 12 }; // bordes de las blancas, en semitonos
		static const int S[] = { 0, 2, 4, 5, 7, 9, 11 };
		const int a = (int) val (DESDE), b = (int) val (HASTA), toca = graba ? _tomas[std::min ((int) _tomas.size () - 1, (int) _cual)].nota : -1;
		const auto v = notas_elegidas ();
		auto color = [&] (int q, bool neg) {
			if (q == toca) return Color::hex (0xf7c65c);
			if (!graba && std::find (v.begin (), v.end (), q) != v.end ()) return Color::hex (0xc2dbfb);
			return neg ? Color (0, 0, 0) : Color::hex (!graba && q >= a && q <= b ? 0xcccccc : 0x3e3e3e);
		};
		l.rect (TECLA0, 10, 1031, 116, Color (0, 0, 0));
		for (int o = 0; o < NOTAS / 12; o++) for (int w = 0; w < 7; w++) l.rect (TECLA0 + (o * 12 + B[w]) * TECLA + .4f, 39, (B[w + 1] - B[w]) * TECLA - .8f, 86, color (o * 12 + S[w], false));
		for (int q = 0; q < NOTAS; q++) if (negra (q)) {
			const Color c = color (q, true);
			l.rect (TECLA0 + q * TECLA, 39, TECLA, 54, Color (0, 0, 0));
			if (c.r > .1f) l.rect (TECLA0 + q * TECLA + .9f, 39, TECLA - 1.8f, 53, c);
		}
		for (int o = 0; o < NOTAS / 12; o++) l.texto (nota_txt (o * 12), TECLA0 + o * 12 * TECLA, 137, 11.2f, Color::hex (0x8c8c8c));
		if (graba) return;
		const float x0 = TECLA0 + a * TECLA, x1 = TECLA0 + (b + 1) * TECLA + (a == b ? 4 : 0);
		l.rect (x0, 15, x1 - x0, 20, Color::hex (0x1a2336));
		auto asa = [&] (float x) { l.rect (x, 15, 12, 20, Color::hex (0x23344b)); for (int i = 0; i < 4; i++) l.rect (x + 2 + 2.4f * i, 19, 1, 12, Color::hex (0x53779c)); };
		asa (x0);
		if (b > a) asa (x1 - 12);
		if (x1 - x0 > 140) l.texto ("Sample Note Range", (x0 + x1) / 2, 29, 11.2f, Color::hex (0x8a9ab2), Centro);
		if (b > a) zonas.push_back ({ Zona::Raton, R_MEDIO, x0 + 10, 12, x1 - x0 - 20, 25 });
		zonas.push_back ({ Zona::Raton, R_IZQ, x0 - 4, 12, 14, 25 });
		zonas.push_back ({ Zona::Raton, R_DER, x1 - (b > a ? 10 : 3), 12, 14, 25 });
	}
	void nivel (Lienzo& l)
	{
		pantalla (l, 139);
		l.rect (42, 383, 987, .8f, Color::hex (0x222c39));
		for (int c = 0; c < 2; c++) {
			auto X = [] (float v) { return 120 + 7.567f * (float) std::clamp (a_db (v) + 100, 0., 120.); };
			const float y = c ? 378 : 338, r = X (_rms[c]), p = X (_pico[c]);
			if (p <= 120.5f) continue;
			l.rect (120, y, p - 120, 12, Color::hex (0x3a4454));
			l.rect (120, y, r - 120, 12, Color::hex (0xa3b5d3));
			l.rect (p - 1.4f, y, 1.4f, 12, Color::hex (0xb5974a));
		}
		for (int d = -100; d <= 20; d += 10) l.texto (std::to_string (d), 120 + 7.567f * (d + 100), 414.6f, 11.6f, Color::hex (0x7a828d), Centro);
	}
	void capas (Lienzo& l)
	{
		pantalla (l, 176);
		l.rect (42, 328, 990, 136, Color::hex (0x263341));
		l.marco (42, 328, 990, 136, 0, .8f, Color::hex (0x53677d));
		for (int y = 332; y < 464; y += 8) l.rect (43, (float) y, 988, .6f, Color::hex (0x2c3a49));
		const int n = (int) val (CAPAS);
		for (int k = 0; k < n; k++) { const float y = 464 - velocidad (k) * 136 / 127.f; l.rect (42, y - .5f, 990, 1, Color::hex (0x566b82)); }
		for (int k = 0; k < n; k++) {
			const float x = n > 1 ? 56 + k * 958.f / (n - 1) : 1014, y = 464 - velocidad (k) * 136 / 127.f;
			l.redondo (x - 15, y - 8, 30, 16, 4, Color::hex (0x4f81bd));
			l.texto (std::to_string (velocidad (k)), x, y + 4.4f, 12.2f, Color (1, 1, 1), Centro, .5f);
			zonas.push_back ({ Zona::Raton, R_CAPA + k, x - 15, y - 9, 30, 18 });
		}
	}
	void onda (Lienzo& l)
	{
		pantalla (l, 139);
		const double seg = std::max (.45, _n / _sr);
		l.rect (22.5f, 308.5f, 1028, 11, Color::hex (0x1f2d40));
		for (int q = 0; q < 8; q++) {
			char b[24];
			snprintf (b, sizeof b, "%.1fs", seg * q * 134 / 1028);
			const float x = 22.5f + 134 * q;
			if (q) l.rect (x, 309, 1, 10, Color::hex (0x0c1119));
			l.texto (b, x + 1.5f, 317.6f, 10.6f, Color::hex (0x090d14));
			for (int i = 1; i < 5; i++) l.rect (x + i * 26.8f, 315, 1, 2, Color::hex (0x0c1119));
		}
		const int n = (int) std::min<size_t> (BARRAS, _n / _trozo);
		for (int x = 0; x < 1028; x++) {
			const double a = x * seg * _sr / 1028 / _trozo, b = (x + 1) * seg * _sr / 1028 / _trozo;
			float m = 0;
			if (a >= n) break;
			for (int i = (int) a; i < n && i <= (int) b; i++) m = std::max (m, _forma[i].load ());
			m = std::min (m, 1.f) * 62;
			l.rect (22.5f + x, 383.5f - m, 1, 2 * m + .6f, Color::hex (0xa3b5d3));
		}
		l.redondo (999, 331, 50, 21.5f, 4, Color::hex (0x16181c));
		l.marco (999, 331, 50, 21.5f, 4, 1.2f, Color::hex (0x8c9096));
		char b[64];
		snprintf (b, sizeof b, "%.2f dB", _tope > 1e-5f ? a_db (_tope) : 0.);
		l.texto (b, 1024, 344.6f, 8.2f, Color::hex (0xe8e8e8), Centro, .3f);
		const Toma& t = _tomas[std::min ((int) _tomas.size () - 1, (int) _cual)];
		snprintf (b, sizeof b, "Note %s, Velocity %d", nota_txt (t.nota), t.vel);
		l.texto (b, 29, 474.6f, LETRA_TAM, LETRA);
		boton_liso (l, "Cancel", 903, 498, 67);
		zonas.push_back ({ Zona::Raton, R_CANCELA, 903, 488, 67, 20 });
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<AutoSampler> (); }
