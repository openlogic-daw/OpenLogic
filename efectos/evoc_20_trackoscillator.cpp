// EVOC 20 TrackOscillator: vocoder con su propio oscilador, que sigue la altura de lo que entra.
// Un banco mide cuánto hay en cada banda y otro, desplazable y estirable, lo aplica a la otra señal.
#include "nucleo/evoc_vista.hpp"
#include "nucleo/tono.hpp"
using namespace ol;
using namespace ol::evoc;

namespace {

enum { ANALISIS, SINTESIS, BANDAS, BAJA, ALTA, SHIFT, ESTIRA, RESO, CONGELA, ATAQUE, CAIDA, ANCHO, UV_MODO, UV_SENS, UV_NIVEL,
	GRUESA, RATIO, FM, SENAL, NIVEL, RITMO, ONDA, MOV_S, MOV_P, MAXIMO, GLIDE, FUERZA, NOTA1, AFINA = NOTA1 + 12, MODO, FORMA_BAJA, FORMA_ALTA,
	RAIZ, ESCALA, SEGUIDOR, ONDA_OSC, FIJA };
constexpr int MAX = 20;
const Ritmo RF { 200, .03471234 };
/** Notas de cada escala, un bit por semitono desde la raíz. */
constexpr int ESCALAS[] = { 0, 0xfff, 0xab5, 0x5ad, 0x091, 0x291, 0x295, 0x491, 0x089, 0x489 };

/** Bicuadrado de entrada directa: q es el inverso del factor de calidad. */
struct Bic {
	double b0 = 1, b1 = 0, b2 = 0, a1 = 0, a2 = 0;
	enum { BANDA, BAJO, ALTO };
	void pon (double f, double q, double sr, int tipo)
	{
		const double k = std::tan (PI * std::min (f / sr, .49)), d = 1 + k * q + k * k;
		a1 = 2 * (k * k - 1) / d; a2 = (1 - k * q + k * k) / d;
		if (tipo == BANDA) { b0 = k * q / d; b1 = 0; b2 = -b0; }
		else if (tipo == BAJO) { b0 = b2 = k * k / d; b1 = 2 * b0; }
		else { b0 = b2 = 1 / d; b1 = -2 * b0; }
	}
	double tic (double x, double* z) const
	{
		const double y = b0 * x + z[0];
		z[0] = b1 * x - a1 * y + z[1];
		z[1] = b2 * x - a2 * y;
		return y;
	}
};

/** Lo que gana cada banda de más según su anchura y lo alta que esté (w, radianes por muestra). */
double ganancia (double F, double w)
{
	const double F2 = F * F, F3 = F2 * F, F4 = F3 * F, w2 = w * w;
	return std::exp (1.216612 * F + .51555 * F2 - .114989 * F3 + .252951 * F4 + w * (1.126 * F3 - .85574 * F2 - 1.80051 * F4)
		+ w2 * (.14432 + .22083 * F - .46858 * F2 - .16082 * F3 + 2.28217 * F3 * F3) + w2 * w * (1.60713 * F3 - .2829 * F4) + .02353 * w2 * w2) / (10 * F);
}

/** Ondas de un ciclo con una tabla por cada número de armónicos que cabe. */
struct Tabla {
	enum { L = 2048, T = 14 };
	std::vector<float> t = std::vector<float> ((L + 1) * T);
	int cual = -1;
	static int armonicos (int i) { static const int N[] = { 128, 96, 64, 48, 32, 24, 16, 12, 8, 6, 4, 3, 2, 1 }; return N[i]; }
	/** 0, diente de sierra; 1, seno; de ahí en adelante, timbres con un formante que cambia de sitio. */
	void pon (int w)
	{
		if (w == cual) return;
		cual = w;
		double a[129] = {}, escala = .2723;
		auto fr = [] (double x) { return x - std::floor (x); };
		for (int k = 1; k <= 128; k++) {
			if (w == 0) a[k] = 1. / k;
			else if (w == 1) a[k] = k == 1;
			else {
				const double u = w - 1, c = 2 + 22 * fr (u * .3819660113), an = 1 + 3 * fr (u * .7548776662), p = .9 + .8 * fr (u * .5698402910), d = (k - c) / an;
				a[k] = (std::pow (k, -p) * (k % 2 || w % 3 ? 1 : .15) * .6 + .8 * std::exp (-d * d) / std::sqrt (c)) * (fr (k * u * .618034) < .5 ? 1 : -1);
			}
		}
		std::vector<double> s (L, 0.);
		int hecho = 0;
		for (int i = T - 1; i >= 0; i--) {
			for (int k = hecho + 1; k <= armonicos (i); k++) if (a[k] != 0) {
				double c = 1, z = 0;
				const double dc = std::cos (2 * PI * k / L), ds = std::sin (2 * PI * k / L);
				for (int j = 0; j < L; j++) { s[j] += a[k] * z; const double n = c * dc - z * ds; z = z * dc + c * ds; c = n; }
			}
			hecho = armonicos (i);
			for (int j = 0; j <= L; j++) t[(L + 1) * i + j] = (float) s[j % L];
		}
		if (w) { double m = 1e-9; for (double v : s) m = std::max (m, std::fabs (v)); escala = .5 / m; }
		for (float& v : t) v *= (float) escala;
	}
	double lee (double fase, double f, double sr) const
	{
		int i = 0;
		while (i < T - 1 && armonicos (i) * f > sr / 2) i++;
		const double p = fase * L;
		const int j = std::min ((int) p, L - 1);
		const float* v = &t[(L + 1) * i + j];
		return v[0] + (v[1] - v[0]) * (p - j);
	}
};

class Seguidor final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "EVOC 20 TrackOscillator", "Fx|Filter", { 0x4f4c464c, 0x45564f43, 0x544f0000, 0x00000001 }, 560, 253, true };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<const char*> si = { "Off", "On" }, ondas = { "Triangle", "Falling Saw", "Rising Saw", "Square Up", "Square", "Random", "Smooth Random" };
		static const std::vector<std::string> tono = [] { std::vector<std::string> v = { "track" }; static const char* N[] = { "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" }; for (int i = 1; i < 128; i++) v.push_back (std::string (N[i % 12]) + std::to_string (i / 12 - 2)); return v; }();
		static const std::vector<Param> p = [] {
			std::vector<const char*> t;
			for (auto& s : tono) t.push_back (s.c_str ());
			std::vector<Param> v = {
				{ "Analysis In", "", 0, 1, 0, Escala::Pasos, 0, { "Track", "Side Chain" } },
				{ "Synthesis In", "", 0, 2, 0, Escala::Pasos, 0, { "Track", "Side Chain", "Oscillator" } },
				{ "Bands", "", 5, 20, 10, Escala::Pasos, 0 },
				{ "Low Frequency", "Hz", 75, 750, 80, Escala::Log, 0 },
				{ "High Frequency", "Hz", 800, 8000, 8000, Escala::Log, 0 },
				{ "Formant Shift", "", -1, 1, 0, Escala::Lineal, 2 },
				{ "Formant Stretch", "", .5, 2, 1, Escala::Log, 1 },
				{ "Resonance", "", .5, 4, 1, Escala::Log, 2 },
				{ "Freeze", "", 0, 1, 0, Escala::Pasos, 0, si },
				{ "Attack", "ms", .2, 200, 1, Escala::Log, 1 },
				{ "Release", "ms", 2, 2000, 30, Escala::Log, 0 },
				{ "Stereo Width", "", 0, 5, 0, Escala::Lineal, 2 },
				{ "U/V Mode", "", 0, 3, 3, Escala::Pasos, 0, { "Off", "Noise", "Noise+Syn", "Blend" } },
				{ "U/V Sensitivity", "%", 0, 100, 50, Escala::Lineal, 0 },
				{ "U/V Level", "%", 0, 100, 28, Escala::Lineal, 0 },
				{ "Coarse Tune", "", -24, 24, 0, Escala::Pasos, 0 },
				{ "FM Ratio", "", .5, 3.5, 1, Escala::Lineal, 3 },
				{ "FM Int", "%", 0, 100, 0, Escala::Lineal, 0 },
				{ "Signal", "", 0, 2, 0, Escala::Pasos, 0, { "Voc", "Syn", "Ana" } },
				{ "Level", "dB", -60, 60, -2, Escala::Lineal, 1 },
				{ "LFO Rate", "", 0, (double) RF.pasos () - 1, 102, Escala::Pasos, 0, RF.nombres () },
				{ "LFO Wave", "", 0, 6, 0, Escala::Pasos, 0, ondas },
				{ "LFO Shift Intensity", "", 0, 1, 0, Escala::Lineal, 2 },
				{ "LFO Pitch Intensity", "", 0, 1, 0, Escala::Lineal, 2 },
				{ "Max Track", "Hz", 40, 4000, 200, Escala::Log, 0 },
				{ "Glide", "ms", 0, 1000, 0, Escala::Lineal, 0, {}, 2 },
				{ "Quantize Strength", "%", 0, 100, 0, Escala::Lineal, 0 },
			};
			static const char* N[] = { "Note C", "Note C#", "Note D", "Note D#", "Note E", "Note F", "Note F#", "Note G", "Note G#", "Note A", "Note A#", "Note B" };
			for (const char* n : N) v.push_back ({ n, "", 0, 1, 1, Escala::Pasos, 0, si });
			v.push_back ({ "Fine Tune", "Hz", 425, 455, 440, Escala::Lineal, 2 });
			v.push_back ({ "Stereo Mode", "", 0, 1, 0, Escala::Pasos, 0, { "m/s", "s/s" } });
			v.push_back ({ "Lowest", "", 0, 1, 0, Escala::Pasos, 0, { "Bandpass", "Lowpass" } });
			v.push_back ({ "Highest", "", 0, 1, 0, Escala::Pasos, 0, { "Bandpass", "Highpass" } });
			v.push_back ({ "Root", "", 0, 12, 0, Escala::Pasos, 0, { "None", "C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B" } });
			v.push_back ({ "Scale", "", 0, 9, 1, Escala::Pasos, 0, { "User Scale", "Chromatic", "Major Scale", "Minor Scale", "Major Chord", "Major 6", "Major 6/9", "Dominant 7", "Minor Chord", "Minor 7" } });
			v.push_back ({ "Track Mode", "", 0, 2, 0, Escala::Pasos, 0, { "Old", "Cepstrum", "AKF" } });
			v.push_back ({ "Oscillator Wave", "", 0, 102, 0, Escala::Pasos, 0 });
			v.push_back ({ "Fixed Note", "", 0, 127, 0, Escala::Pasos, 0, t });
			return v;
		}();
		return p;
	}

	void preparar (double sr) override
	{
		_sr = sr;
		_p.preparar (sr);
		_ag.pon (7000, 1 / 1.2, sr, Bic::ALTO);
		_gr.pon (774.3, 2, sr, Bic::BAJO);
		_br.pon (7000, 1 / 1.2, sr, Bic::BANDA);
		_tono.preparar (sr);
		_tabla.pon ((int) val (ONDA_OSC));
		limpiar ();
	}
	void limpiar () override
	{
		memset (_za, 0, sizeof _za); memset (_zs, 0, sizeof _zs); memset (_env, 0, sizeof _env); memset (_zb, 0, sizeof _zb); memset (_zd, 0, sizeof _zd); memset (_zr, 0, sizeof _zr);
		_p.limpiar (); _lfo.limpiar (); _tono.limpiar ();
		_listo = false; _vl = 0; _fase = _fm = 0; _hz = 0; _alto = _bajo = 0; _medio = 0; _cuenta = 0;
	}
	double cola () const override { return 2; }

	void procesar (const float* const* in, float* const* out, const float* const* lateral, int n) override
	{
		_tabla.pon ((int) val (ONDA_OSC));
		_tono.ventana (val (SEGUIDOR) < .5 ? 12.5 : 32);
		for (int i = 0; i < n; i += Lento::TRAMO) tramo (in, out, lateral, i, std::min<int> (Lento::TRAMO, n - i));
		auto limpia = [] (double* v, size_t k) { for (size_t i = 0; i < k; i++) if (std::fabs (v[i]) < 1e-20 || !std::isfinite (v[i])) v[i] = 0; };
		limpia (&_za[0][0], sizeof _za / sizeof (double)); limpia (&_zs[0][0][0], sizeof _zs / sizeof (double)); limpia (_env, sizeof _env / sizeof (double));
		limpia (&_zb[0][0], sizeof _zb / sizeof (double)); limpia (&_zd[0][0], sizeof _zd / sizeof (double)); limpia (_zr, 2);
	}
	bool animado () const override { return false; }

	std::vector<std::pair<int, double>> seguir (int i) override
	{
		std::vector<std::pair<int, double>> v;
		auto notas = [&] (int raiz, int escala) {
			const int m = ESCALAS[escala];
			for (int k = 0; k < 12; k++) v.push_back ({ NOTA1 + (k + std::max (0, raiz - 1)) % 12, (double) (m >> k & 1) });
		};
		int r = (int) val (RAIZ), e = (int) val (ESCALA);
		if (i == RAIZ) {
			if (!r) e = 1; else if (e < 2) e = 2;
			v.push_back ({ ESCALA, (double) e });
			notas (r, e);
		} else if (i == ESCALA && e) {
			if (e == 1) r = 0; else if (!r) r = 1;
			v.push_back ({ RAIZ, (double) r });
			notas (r, e);
		} else if (i >= NOTA1 && i < NOTA1 + 12) {
			bool todas = true;
			for (int k = 0; k < 12; k++) todas &= val (NOTA1 + k) > .5;
			v.push_back ({ RAIZ, 0. }); v.push_back ({ ESCALA, todas ? 1. : 0. });
		}
		return v;
	}
	void raton (int, int fase, float x, float, bool, bool) override { _franja.raton (*this, fase, x); }

	void pintar (Lienzo& l) override
	{
		chapa (l, 560, 253);
		cuerpo (l);
		_franja.pintar (*this, l);
		pantalla (l);
		char b[32];
		// análisis
		topes (l, 50, 33.5f); topes (l, 116.5f, 33.5f);
		mando (*this, l, ATAQUE, { 50, 33.5f, 20, CIAN, 0 });
		mando (*this, l, CAIDA, { 116.5f, 33.5f, 20, CIAN, 0 });
		marca (l, "short", 28.6f, 56.8f); marca (l, "long", 68.2f, 56.8f); marca (l, "short", 93.4f, 56.8f); marca (l, "long", 135.8f, 56.8f);
		rotulo (l, "Attack", 50, 66); rotulo (l, "Release", 116.2f, 66);
		{
			const bool si = val (CONGELA) > .5;
			l.circulo (158.6f, 31.2f, 6.6f, h (0x252c32, .9f));
			if (si) l.circulo (158.6f, 31, 5.4f, Pintura::radial (157.4f, 29.6f, 7.4f, { { 0, h (0xe8fdff) }, { .35f, h (0x8df3fb) }, { .8f, h (0x3fb6c4) }, { 1, h (0x1c6a75) } }));
			else bola (l, 158.2f, 30.8f, 5);
			zonas.push_back ({ Zona::Boton, CONGELA, 150, 22, 17, 28 });
		}
		rotulo (l, "Freeze", 159, 48.8f);
		ventanita (*this, l, ANALISIS, 15, 70, 49.6f, 11.6f, CIAN, texto (ANALISIS), Zona::Menu);
		ventanita (*this, l, SINTESIS, 15, 88, 49.6f, 11.6f, LIMA, texto (SINTESIS), Zona::Menu);
		rotulo (l, "Analysis in", 66.4f, 79.4f, 9.2f, Izq); rotulo (l, "Synthesis in", 66.4f, 96.4f, 9.2f, Izq);
		rotulo (l, "Bands", 152.4f, 76.8f);
		ventanita (*this, l, BANDAS, 142.4f, 79.2f, 22.6f, 13.4f, LIMA, texto (BANDAS), Zona::Vertical, 10.6f);
		// oscilador
		snprintf (b, sizeof b, "%.3f", val (RATIO));
		ventanita (*this, l, RATIO, 20.4f, 121.4f, 32.6f, 13, LIMA, b, Zona::Vertical, 10.4f);
		rotulo (l, "FM Ratio", 37.2f, 152);
		topes (l, 84.8f, 127.4f);
		mando (*this, l, FM, { 84.8f, 127.4f, 20, LIMA, 0 });
		marca (l, "0", 64, 151.2f); marca (l, "full", 107.4f, 151.2f); rotulo (l, "FM Int", 85, 157);
		ventanita (*this, l, GRUESA, 120.4f, 121.4f, 19, 13, LIMA, texto (GRUESA), Zona::Vertical, 10.4f);
		snprintf (b, sizeof b, "%.2f", val (AFINA));
		ventanita (*this, l, AFINA, 142, 121.4f, 40, 13, LIMA, b, Zona::Vertical, 10.4f);
		marca (l, "Coarse", 130, 141.6f, 7.6f); marca (l, "Fine", 160.4f, 141.6f, 7.6f); rotulo (l, "Tune", 146, 152);
		cuantiza (l);
		// formantes
		mando (*this, l, ESTIRA, { 225.2f, 160.4f });
		mando (*this, l, SHIFT, { 290.4f, 161.4f });
		topes (l, 355.6f, 161.4f);
		mando (*this, l, RESO, { 355.6f, 161.4f, 20, LIMA, 0 });
		topes (l, 225.2f, 160.4f);
		l.circulo (225.2f, 136.8f, 1.4f, h (0x93a5b2, .8f));
		for (int i = 0; i < 5; i++) { const float a = -PI_F * 1.25f + PI_F * .375f * i; l.circulo (290.4f + 23.6f * std::cos (a), 161.4f + 23.6f * std::sin (a), 1.4f, h (0x93a5b2, .8f)); }
		marca (l, "0.5", 201.4f, 182.6f, 7.8f); marca (l, "1", 224, 133.6f, 7.8f); marca (l, "2", 246.6f, 182.6f, 7.8f);
		marca (l, "-1", 265, 182.6f, 7.8f); marca (l, "-0.5", 263.6f, 147.2f, 7.8f); marca (l, "0", 290, 133.6f, 7.8f); marca (l, "+0.5", 315.4f, 147.2f, 7.8f); marca (l, "+1", 314.8f, 182.6f, 7.8f);
		marca (l, "low", 329.4f, 182.6f, 7.8f); marca (l, "high", 380.6f, 182.6f, 7.8f);
		rotulo (l, "Formant Stretch", 225, 192.4f); rotulo (l, "Formant Shift", 290, 192.4f); rotulo (l, "Resonance", 355, 192.4f);
		forma (*this, l, FORMA_BAJA, 175, 80.2f, true); rotulo (l, "lowest", 185, 101);
		forma (*this, l, FORMA_ALTA, 385, 80.2f, false); rotulo (l, "highest", 396, 101);
		oscilador (l);
		// sordas y salida
		topes (l, 445.4f, 40.4f); topes (l, 445.4f, 171);
		mando (*this, l, UV_SENS, { 445.4f, 40.4f, 20, LIMA, 0 });
		mando (*this, l, UV_NIVEL, { 445.4f, 171, 20, LIMA, 0 });
		marca (l, "0", 426, 64.4f); marca (l, "full", 469.4f, 64.4f); marca (l, "0", 426, 194.4f); marca (l, "full", 469.4f, 194.4f);
		rotulo (l, "Sensitivity", 445, 73.6f); rotulo (l, "Level", 445, 201.4f);
		ventanita (*this, l, UV_MODO, 420, 94, 49.6f, 11.6f, LIMA, texto (UV_MODO), Zona::Menu);
		rotulo (l, "Mode", 445.4f, 115.4f); rotulo (l, "U/V Detection", 445, 136.8f, 10.8f);
		ventanita (*this, l, SENAL, 492, 12, 49.4f, 11.6f, CIAN, texto (SENAL), Zona::Menu);
		rotulo (l, "Signal", 517.4f, 33.4f);
		ranura_v (*this, l, NIVEL, 517, 45, 88, CIAN);
		marca (l, "full", 530, 48.8f); marca (l, "0", 526.4f, 133.6f); rotulo (l, "Level", 517, 148);
		ventanita (*this, l, MODO, 492, 156.2f, 49.4f, 11.6f, CIAN, texto (MODO), Zona::Menu);
		rotulo (l, "Stereo Mode", 517.4f, 177.4f);
		topes (l, 517.4f, 203.4f);
		mando (*this, l, ANCHO, { 517.4f, 203.4f, 20, CIAN, 0 });
		marca (l, "0", 498, 226.4f); marca (l, "full", 541, 226.4f); rotulo (l, "Stereo Width", 517, 235);
	}

private:
	double _sr = 48000;
	double _za[MAX][4] = {}, _zs[MAX][2][4] = {}, _env[MAX] = {}, _g[MAX] = {}, _cr[MAX] = {};
	double _zb[2][6] = {}, _zd[2][2] = {}, _zr[2] = {};
	double _medio = 0, _alto = 0, _bajo = 0, _vl = 0, _nv = 1, _fase = 0, _fm = 0, _hz = 0;
	Bic _a[MAX], _ag, _gr, _br;
	Banda _b[MAX];
	Remate _p;
	Lento _lfo;
	Tono _tono;
	Tabla _tabla;
	uint32_t _azar = 0x9e3779b9;
	int _n = 0, _cuenta = 0;
	bool _listo = false;
	Franja _franja { 214.5f, 31, 153, BAJA, ALTA, 0 };

	std::string texto (int i) const { return params ()[i].texto (val (i), false); }

	/** Coloca los dos bancos: el de medir, fijo, y el de sonar, desplazado y estirado. */
	void filtros (int N)
	{
		const double lo = val (BAJA), hi = val (ALTA), l = std::log (hi / lo) / (N - 1), F = ancho_banda (l), r = val (RESO);
		// se mueve a décimas, y las mitades bajan
		const double st = std::clamp (std::ceil (val (ESTIRA) * 10 - .5 - 1e-6) / 10, .5, 2.), centro = std::sqrt (lo * hi);
		const double lo2 = st < 1 ? centro * std::pow (lo / centro, st) : lo / st, l2 = st < 1 ? l * st : std::log (hi * st / lo2) / (N - 1), F2 = ancho_banda (l2);
		const double mueve = std::pow (10., .75 * (val (SHIFT) + val (MOV_S) * _vl) + .0001085);
		for (int k = 0; k < N; k++) {
			const double f = lo * std::exp (l * k) * 1.00025 * (1 - F / 2);
			const double w = 2 * PI * f / _sr, a = std::sin (w) * F / 2;
			Bic& b = _a[k];
			b.b0 = a / (1 + a); b.b1 = 0; b.b2 = -b.b0; b.a1 = -2 * std::cos (w) / (1 + a); b.a2 = (1 - a) / (1 + a);
			_g[k] = 10 * F * ganancia (F, w);
			const int tipo = !k && val (FORMA_BAJA) > .5 ? Estado::BAJO : k == N - 1 && val (FORMA_ALTA) > .5 ? Estado::ALTO : Estado::BANDA;
			_b[k].pon (lo2 * std::exp (l2 * k) * mueve, F2, r, tipo, true, _sr);
		}
	}

	/** Frecuencia del oscilador antes del glide: la altura, bajada por octavas hasta Max Track, y acercada a su nota. */
	double nota () const
	{
		const double a4 = val (AFINA);
		if (val (FIJA) > .5) return 440 * std::pow (2., (val (FIJA) - 69) / 12); // esta no hace caso de Fine Tune
		double f = _tono.hz;
		if (f <= 0) return 0;
		while (f > val (MAXIMO) * 1.01) f /= 2;
		const double k = val (FUERZA) / 100;
		if (k <= 0) return f;
		const double m = 12 * std::log2 (f / a4) + 69;
		double mejor = 1e9, q = m;
		for (int j = (int) std::floor (m) - 12; j <= (int) std::floor (m) + 13; j++)
			if (val (NOTA1 + ((j % 12) + 12) % 12) > .5 && std::fabs (j - m) < mejor) { mejor = std::fabs (j - m); q = j; }
		return f + (a4 * std::pow (2., (q - 69) / 12) - f) * k;
	}

	void tramo (const float* const* in, float* const* out, const float* const* lateral, int i0, int n)
	{
		const int N = (int) val (BANDAS), senal = (int) val (SENAL), uv = (int) val (UV_MODO), si = (int) val (SINTESIS);
		const bool mono = val (MODO) < .5, congela = val (CONGELA) > .5, osc = si == 2;
		const int C = mono ? 1 : 2;
		const float* const* A = val (ANALISIS) > .5 && lateral ? lateral : in;
		const float* const* S = si == 1 && lateral ? lateral : in;
		_lfo.pon (RF, (int) val (RITMO), _sr, *this, _cuenta);
		if (!_cuenta) { const double p = _lfo.fase; _vl = _lfo.tic ((int) val (ONDA)); if (val (ONDA) < .5) _vl = triangulo (p); // aquí empieza subiendo desde cero
		 _cuenta = Lento::TRAMO; }
		_cuenta = std::max (0, _cuenta - n);
		if (N != _n) { memset (_za, 0, sizeof _za); memset (_zs, 0, sizeof _zs); memset (_env, 0, sizeof _env); _n = N; }
		filtros (N);
		const double nv = db (val (NIVEL)), k8 = _listo ? 1 - std::exp (-1 / (.008 * _sr)) : 1;
		double cr[MAX];
		for (int k = 0; k < N; k++) {
			// m/s: abre las bandas desde el centro y, al pasarse de un lado, rebotan; s/s: cruza parte de cada lado al otro
			const double a = std::floor (val (ANCHO) * 25 + .5) * .04, x = (double) k / (N - 1), t = .5 + a * (x - .5), u = t - 2 * std::floor (t / 2);
			cr[k] = mono ? (u > 1 ? 2 - u : u) : a / 5 * (.5 - .5 * triangulo (2.5 * x));
			if (!_listo) _cr[k] = cr[k]; }
		auto cae = [this] (double ms) { return 1 - std::pow (10., -1 / (ms * .001 * _sr)); };
		const double ka = cae (val (ATAQUE)), kr = cae (val (CAIDA)), k10 = cae (10), k100 = cae (100);

		// lo que se analiza y lo que se filtra
		double x[16], s[2][16], y[2][16] = {}, bl[2][16] = {};
		const double sens = val (UV_SENS) / 50, ruido = val (UV_NIVEL) / 100;
		const double meta = nota (), glide = val (GLIDE), kg = glide > 0 ? cae (glide / 16) : 1, sube = std::pow (2., val (GRUESA) / 12) * std::max (0., 1 + val (MOV_P) * _vl);
		const double indice = 2 * PI * val (FM) / 10, razon = val (RATIO);
		for (int i = 0; i < n; i++) {
			const double L = A[0][i0 + i], R = A[1][i0 + i], M = (L + R) / 2;
			x[i] = M; // el análisis siempre es la suma
			_tono.tic (M);
			// sorda o sonora: compara los agudos con los graves
			_alto += std::max (std::fabs (_ag.tic (M, _zd[0])) - _alto, -_alto * k10);
			_bajo += std::max (std::fabs (_gr.tic (M, _zd[1])) - _bajo, -_bajo * k100);
			const bool sorda = _alto * sens > .9724 * _bajo && _alto > 1e-7;
			_azar ^= _azar << 13; _azar ^= _azar >> 17; _azar ^= _azar << 5;
			const double r = 2 * ruido * _br.tic (_azar / 4294967296. - .5, _zr);
			if (osc) {
				if (_hz <= 0) _hz = meta;
				_hz += (meta - _hz) * kg;
				const double f = std::min (_hz * sube, _sr * .45);
				s[0][i] = 2 * (indice > 0 ? .5 * std::sin (2 * PI * _fase + indice * std::sin (2 * PI * _fm)) : _tabla.lee (_fase, f, _sr));
				_fase += f / _sr; _fase -= std::floor (_fase);
				_fm += f * razon / _sr; _fm -= std::floor (_fm);
				s[1][i] = s[0][i];
			} else {
				const double u = S[0][i0 + i], v = S[1][i0 + i];
				s[0][i] = mono ? (u + v) / 2 : u; s[1][i] = mono ? s[0][i] : v;
			}
			if (sorda && (uv == 1 || uv == 2)) for (int c = 0; c < 2; c++) s[c][i] = uv == 1 ? r : s[c][i] + r;
			_medio += (std::fabs (M) - _medio) * k100;
			// Blend: los agudos de la propia voz, a su propio volumen
			for (int c = 0; c < C; c++) {
				const double z = _ag.tic (_ag.tic (_ag.tic (mono ? M : c ? R : L, _zb[c]), _zb[c] + 2), _zb[c] + 4);
				bl[c][i] = uv == 3 ? 6.9404 * ruido * z * _medio * (mono ? 1 : 2) : 0;
			}
			if (mono) bl[1][i] = bl[0][i];
		}
		if (senal) {
			for (int c = 0; c < 2; c++) for (int i = 0; i < n; i++) y[c][i] = senal == 1 ? .5 * s[c][i] : A[c][i0 + i];
		} else {
			double p[2][16];
			for (int c = 0; c < C; c++) for (int i = 0; i < n; i++) p[c][i] = _p.tic (s[c][i], c);
			for (int k = 0; k < N; k++) {
				double e = _env[k];
				for (int i = 0; i < n; i++) {
					const double d = std::fabs (_a[k].tic (_a[k].tic (x[i], _za[k]), _za[k] + 2)) * _g[k];
					if (!congela) e += (d - e) * (d > e ? ka : kr);
				}
				_env[k] = e;
				// el volumen va entre los dos filtros, a escalones
				const Banda& b = _b[k];
				const double w0 = _cr[k];
				for (int c = 0; c < C; c++) {
					double w = _cr[k] = w0;
					for (int i = 0; i < n; i++) {
						const double v = b.e[1].tic (b.e[0].tic (p[c][i] * b.g[0], _zs[k][c], b.tipo) * e * b.g[1], _zs[k][c] + 2, b.tipo);
						w += (cr[k] - w) * k8;
						y[c][i] += v * (1 - w); y[!c][i] += v * w;
					}
					_cr[k] = w;
				}
			}
			for (int c = 0; c < 2; c++) for (int i = 0; i < n; i++) y[c][i] = 2 * y[c][i] + bl[c][i];
		}
		if (!_listo) _nv = nv;
		_listo = true;
		for (int i = 0; i < n; i++) { _nv += (nv - _nv) * k8; for (int c = 0; c < 2; c++) out[c][i0 + i] = (float) (_nv * y[c][i]); }
	}

	// ---- dibujo ----
	static void cuerpo (Lienzo& l)
	{
		// zona central, más oscura abajo
		Trazado z;
		z.partes.push_back ({ { 200, 126 }, { 386, 126 }, { 384, 160 }, { 398, 190 }, { 424, 218 }, { 424, 252 }, { 158, 252 }, { 158, 220 }, { 184, 194 }, { 200, 160 } });
		l.rellenar (z, Pintura::funcion ([] (float x, float y) { return con_grano (mezcla (h (0x51606a), h (0x4c5963), x / 560), x, y).alfa (std::clamp ((y - 126) / 14, 0.f, 1.f)); }));
		for (int s : { -1, 1 }) {
			const float x = s < 0 ? 221.6f : 360, r = 55;
			l.circulo (x, 85.6f, r, Pintura::funcion ([=] (float X, float Y) {
				const float q = std::hypot (X - x, Y - 85.6f) / r;
				const Color c = s < 0 ? mezcla (h (0x748795), h (0x4d5b65), std::clamp ((Y - 60) / 62, 0.f, 1.f)) : mezcla (h (0x64747f), h (0x46525b), std::clamp ((Y - 60) / 62, 0.f, 1.f));
				return con_grano (mezcla (c, h (0x39454e), std::clamp ((q - .9f) * 3, 0.f, .3f)), X, Y);
			}));
		}
		std::vector<Punto> v;
		auto suave = [] (std::vector<Punto>& d, std::vector<Punto> p) { // Catmull-Rom por los puntos
			for (size_t i = 0; i + 1 < p.size (); i++) {
				const Punto a = i ? p[i - 1] : p[0], b = p[i], c = p[i + 1], e = i + 2 < p.size () ? p[i + 2] : p[i + 1];
				for (int k = 0; k <= 10; k++) {
					const float t = k / 10.f, u = t * t, w = u * t;
					auto f = [&] (float A, float B, float C, float D) { return .5f * (2 * B + (C - A) * t + (2 * A - 5 * B + 4 * C - D) * u + (3 * B - A - 3 * C + D) * w); };
					d.push_back ({ f (a.x, b.x, c.x, e.x), f (a.y, b.y, c.y, e.y) });
				}
			}
		};
		// panel izquierdo
		curva (v, 17, 14.4f, 7, PI_F, PI_F * 1.5f, 8);
		suave (v, { { 118, 7.4f }, { 136, 9 }, { 156, 15.6f }, { 175, 27 }, { 190, 42.4f } });
		suave (v, { { 190, 42.4f }, { 175, 55.6f }, { 167.4f, 72 }, { 166, 88 }, { 169, 105 }, { 178, 120 }, { 190, 128 }, { 206.6f, 131.6f } });
		suave (v, { { 206.6f, 131.6f }, { 200.6f, 159 }, { 183.4f, 193 }, { 158.6f, 218 }, { 133, 232 }, { 108, 239 }, { 83, 240.6f } });
		curva (v, 17, 233.6f, 7, PI_F * .5f, PI_F, 8);
		Trazado t;
		t.partes.push_back (v);
		l.rellenar (t, Pintura::funcion ([] (float x, float y) {
			const Color a = mezcla (h (0x5c6b75), h (0x54626c), x / 190), b = mezcla (h (0x6d7f8c), h (0x879cab), std::clamp ((y - 85) / 110, 0.f, 1.f));
			return con_grano (y < 84.6f ? a : b, x, y); }));
		l.trazar (v, 1.1f, h (0x2f3a42, .6f), true);
		{ std::vector<Punto> c; curva (c, 18, 15.4f, 7, PI_F, PI_F * 1.5f, 8); suave (c, { { 118, 8.4f }, { 136, 10 }, { 155.6f, 16.6f }, { 174, 27.8f }, { 188.6f, 42.4f } }); l.trazar (c, .8f, h (0xa9bac6, .6f)); }
		{ std::vector<Punto> c; suave (c, { { 190, 43.4f }, { 176.4f, 56 }, { 168.8f, 72 }, { 167.4f, 88 }, { 170.4f, 105 }, { 179, 119 } }); l.trazar (c, 1.6f, h (0xa3bbcd, .65f)); }
		{ std::vector<Punto> c; suave (c, { { 205.6f, 132 }, { 199.6f, 159 }, { 182.4f, 192.6f }, { 157.8f, 217.2f }, { 132.6f, 231 }, { 108, 238 }, { 83, 239.6f }, { 18, 239.6f } }); l.trazar (c, 1.6f, h (0xa3bbcd, .7f)); }
		l.linea (10.6f, 84, 142, 84, 1, h (0x2f3a42, .7f)); l.linea (10.6f, 85.1f, 142, 85.1f, 1, h (0x9fb2bf, .5f));
		// panel derecho
		v.clear ();
		curva (v, 542.6f, 14.6f, 7, 0, -PI_F / 2, 8);
		suave (v, { { 452, 7.4f }, { 436, 9 }, { 421, 13.6f }, { 404, 24.6f }, { 388.6f, 42 } });
		suave (v, { { 388.6f, 42 }, { 403, 54 }, { 412, 69 }, { 414, 86 }, { 411, 104 }, { 402, 119 }, { 390, 128 }, { 375.4f, 132.4f } });
		suave (v, { { 375.4f, 132.4f }, { 383, 159 }, { 397, 187.6f }, { 421.6f, 216 }, { 447, 231 }, { 480, 239.6f }, { 498, 240.6f } });
		curva (v, 542.6f, 233.6f, 7, PI_F / 2, 0, 8);
		t.partes.clear (); t.partes.push_back (v);
		l.rellenar (t, Pintura::funcion ([] (float x, float y) {
			return con_grano (mezcla (mezcla (h (0x424d56), h (0x4e5b65), std::clamp ((x - 480) / 6, 0.f, 1.f)), h (0x5b6a75), std::clamp ((y - 90) / 130, 0.f, 1.f) * .8f), x, y); }));
		l.trazar (v, 1, h (0x2a343b, .6f), true);
		{ std::vector<Punto> c; curva (c, 542.6f, 15.6f, 7, 0, -PI_F / 2, 8); suave (c, { { 452, 8.6f }, { 436.4f, 10 }, { 421.6f, 14.6f }, { 405, 25.4f }, { 390, 42 } }); l.trazar (c, .9f, h (0x93a5b2, .55f)); }
		{ std::vector<Punto> c; suave (c, { { 377, 134 }, { 384, 159 }, { 398, 187 }, { 422.4f, 215 }, { 447.6f, 230 }, { 480, 238.6f }, { 498, 239.6f }, { 542, 239.6f } }); l.trazar (c, .9f, h (0x93a5b2, .5f)); }
		l.linea (479.6f, 8, 479.6f, 239, 1, h (0x2a343b, .7f)); l.linea (480.8f, 8, 480.8f, 239.4f, 1, h (0x8ea1ae, .5f));
		// hueco del oscilador lento
		std::vector<Punto> a;
		auto techo = [] (float x) { const float u = std::min (1.f, std::fabs (x - 291) / 130); return 194.6f + 52 * (1 - std::cbrt (1 - u * u * u)); };
		for (float x = 161; x <= 421; x += 2) a.push_back ({ x, techo (x) });
		a.push_back ({ 421, 252 }); a.push_back ({ 161, 252 });
		t.partes.clear (); t.partes.push_back (a);
		l.rellenar (t, Pintura::funcion ([=] (float x, float y) {
			const float d = y - techo (x), k = std::clamp (d / 16, 0.f, 1.f);
			return con_grano (mezcla (h (0x080b0e), mezcla (h (0x5d6d78), h (0x4c5861), (x - 160) / 260), std::sqrt (k)), x, y).alfa (std::clamp (d / 1.5f, 0.f, 1.f) * std::clamp ((252 - y) / 26, 0.f, 1.f)); }));
	}
	void pantalla (Lienzo& l)
	{
		l.redondo (199.4f, 43.8f, 183, 82.8f, 9, h (0x303a42, .8f));
		l.redondo (200.6f, 44.8f, 180.6f, 80.6f, 8, h (0x020303));
		l.rect (201, 57, 179.8f, 27.8f, Pintura::lineal (0, 57, 0, 70, { { 0, h (0x2f6366) }, { .4f, h (0x1c4243) }, { .8f, h (0x081312) }, { 1, h (0x010303) } }));
		l.redondo (201, 85, 179.8f, 40, 7, Pintura::lineal (0, 85, 0, 116, { { 0, h (0x32701c) }, { .4f, h (0x1f4d10) }, { .8f, h (0x0b2204) }, { 1, h (0x020602) } }));
		l.rect (201, 85, 179.8f, 20, Pintura::lineal (0, 85, 0, 116, { { 0, h (0x32701c) }, { .4f, h (0x1f4d10) }, { .8f, h (0x0b2204) } }));
		// cada banda: dónde se mide arriba y dónde suena abajo
		l.recortar (201, 56, 179.8f, 69);
		const int N = (int) val (BANDAS);
		auto px = [] (double f) { return (float) (291.05 + 15.96 * std::log (f / 800)); };
		const float a = px (val (BAJA)), b = px (val (ALTA)), m = (a + b) / 2, st = (float) val (ESTIRA), d = 57.5f * (float) val (SHIFT);
		for (int k = 0; k < N; k++) {
			const float x = a + (b - a) * k / (N - 1), y = m + (x - m) * st + d;
			l.trazar ({ { x, 56 }, { x, 66 }, { y, 85 }, { y, 125 } }, 1.7f, h (0xc8c43c, .55f));
		}
		l.sin_recorte ();
		char t[32];
		snprintf (t, sizeof t, "%.0fHz", val (BAJA)); l.texto (t, 220, 55, 9.8f, CIAN, Izq, .15f);
		snprintf (t, sizeof t, "%.0fHz", val (ALTA)); l.texto (t, 365, 55, 9.8f, CIAN, Der, .15f);
		zonas.push_back ({ Zona::Plano, SHIFT, 201, 57, 180, 68, 0, 115, ESTIRA, 100 });
	}
	void cuantiza (Lienzo& l)
	{
		const Color AZUL = h (0x3a7590), HONDO = h (0x1b3d4e);
		auto marco = [] (float g) {
			std::vector<Punto> v;
			curva (v, 19.4f, 173.4f, 5.4f - g, PI_F, PI_F * 1.5f, 8);
			curva (v, 181.6f, 173.4f, 5.4f - g, -PI_F / 2, .3f, 8);
			for (Punto p : std::vector<Punto> { { 182, 187.4f }, { 173, 199.4f }, { 160, 211 }, { 141.6f, 222.6f }, { 117, 232 }, { 98, 235 } }) v.push_back ({ p.x - g * .7f, p.y - g * .8f });
			curva (v, 19.4f, 229.6f, 5.4f - g, PI_F / 2, PI_F, 8);
			return v;
		};
		Trazado t;
		t.partes.push_back (marco (0));
		l.trazar (marco (-1), 1.4f, h (0x93a9b8, .45f), true);
		l.rellenar (t, h (0x030506));
		l.redondo (18, 172, 68, 8.6f, 2.6f, AZUL); l.rect (89.6f, 199, 47.6f, 9, AZUL); l.redondo (137.4f, 172, 44.6f, 8.6f, 2.6f, AZUL);
		l.trazar ({ { 18, 173 }, { 18, 231.4f }, { 88.6f, 231.4f }, { 88.6f, 173 } }, 1, AZUL);
		l.trazar ({ { 89.8f, 199 }, { 89.8f, 173 }, { 137.4f, 173 }, { 137.4f, 207.6f } }, 1, AZUL);
		const Color tinta = h (0x04090c);
		l.texto ("Pitch Quantize", 52, 179.6f, 9, tinta, Centro, .1f, -.1f); l.texto ("Root/Scale", 113.4f, 206.8f, 8.8f, tinta, Centro, .1f, -.1f); l.texto ("Max Track", 159.6f, 179.6f, 8.8f, tinta, Centro, .1f, -.1f);
		auto barra = [&] (int i, float y, const char* a, const char* b, const char* n) {
			const float x0 = 21, w = 64, X = x0 + w * (float) params ()[i].a_normal (val (i));
			for (float x = x0 - 1; x < x0 + w + 1; x += 1.6f) l.rect (x, y, 1.1f, 7, x < X ? h (0xb79a2c) : HONDO);
			l.rect (X - .7f, y - 1, 1.4f, 8, LIMA);
			Trazado c; c.partes.push_back ({ { X - 3.8f, y - 2 }, { X + 3.8f, y - 2 }, { X, y + 2.6f } }); l.rellenar (c, LIMA);
			l.texto (a, 19.6f, y + 14, 7.4f, AZUL, Izq); l.texto (b, 85.6f, y + 14, 7.4f, AZUL, Der); l.texto (n, 53, y + 16.4f, 9, AZUL, Centro);
			zonas.push_back ({ Zona::Horizontal, i, 17, y - 4, 71, 14, 0, w });
		};
		barra (FUERZA, 186, "0", "full", "Strength");
		barra (GLIDE, 211, "fast", "slow", "Glide");
		// teclado de las notas permitidas
		static const int B[] = { 0, 2, 4, 5, 7, 9, 11 }, S[] = { 1, 3, -1, 6, 8, 10 };
		auto tecla = [&] (int n) { return val (NOTA1 + n) > .5 ? h (0x6cf04a) : h (0x2f6680); };
		for (int i = 0; i < 7; i++) { l.rect (92 + 5.95f * i, 178, 5.2f, 15.6f, tecla (B[i])); zonas.push_back ({ Zona::Boton, NOTA1 + B[i], 91.7f + 5.95f * i, 187.4f, 5.9f, 7 }); }
		for (int i = 0; i < 6; i++) if (S[i] >= 0) {
			const float x = 95.6f + 5.95f * i;
			l.rect (x - .8f, 177.6f, 5.2f, 9.6f, h (0x030506)); l.rect (x, 178, 3.6f, 8.4f, tecla (S[i]));
			zonas.push_back ({ Zona::Boton, NOTA1 + S[i], x - .8f, 177, 5.2f, 10 });
		}
		char b[24];
		snprintf (b, sizeof b, "%.0fHz", val (MAXIMO)); l.texto (b, 139, 192, 10, LIMA, Izq, .1f);
		zonas.push_back ({ Zona::Vertical, MAXIMO, 138, 181, 44, 14, 0, 160 });
		l.texto (texto (RAIZ), 90.6f, 220.6f, 10.2f, LIMA, Izq, .15f, -.2f); l.texto (texto (ESCALA), 110.6f, 219.4f, 7.2f, LIMA, Izq, .1f, -.25f);
		zonas.push_back ({ Zona::Menu, RAIZ, 90, 210, 25, 14 }); zonas.push_back ({ Zona::Menu, ESCALA, 113, 210, 46, 14 });
	}
	void oscilador (Lienzo& l)
	{
		for (int i = 0; i < 7; i++) {
			const float x = 226.8f + 20.9f * i, y = 204.4f;
			const bool si = (int) val (ONDA) == i;
			l.redondo (x - 8.8f, y - 6.6f, 17.6f, 13.2f, 3.4f, si ? h (0xdbe640) : h (0x12181c));
			l.redondo (x - 7.2f, y - 5, 14.4f, 10, 2.2f, Pintura::lineal (0, y - 5, 0, y + 5, { { 0, h (0x9da1a4) }, { 1, h (0x74797d) } }));
			onda (l, i, x, y, h (0x15191c), 1.2f);
			zonas.push_back ({ Zona::Opcion, ONDA, x - 10, y - 7, 20, 14, (double) i });
		}
		rotulo (l, "Wave", 290.4f, 219.6f); rotulo (l, "LFO", 290, 244, 11); rotulo (l, "Rate", 310, 233.6f);
		ranura (*this, l, MOV_S, 173, 220.6f, 62, ORO); ranura (*this, l, MOV_P, 173, 240.6f, 62, ORO);
		marca (l, "0", 172.6f, 233.8f, 7.6f); marca (l, "full", 230.6f, 233.8f, 7.6f); marca (l, "Shift", 252, 223.4f, 7.6f); marca (l, "Pitch", 252.6f, 243.4f, 7.6f);
		rotulo (l, "Intensity", 260.4f, 234.2f);
		const double r = val (RITMO);
		topes (l, 386.4f, 227.4f);
		mando (*this, l, RITMO, { 386.4f, 227.4f, 20, ORO, .5f, RF.giro (r), 300 });
		ventanita (*this, l, RITMO, 320.6f, 226, 42.4f, 10, ORO, params ()[RITMO].pasos[(int) r], Zona::Menu, 9.6f);
		marca (l, "sync", 361.4f, 250, 7.8f); marca (l, "free", 411.4f, 250, 7.8f);
	}
};

} // namespace

std::unique_ptr<Efecto> ol::crear_efecto () { return std::unique_ptr<Efecto> (new Seguidor); }
