// Expander: sube lo que pasa del umbral.
#include "nucleo/dinamica.hpp"
#include "nucleo/piezas.hpp"
using namespace ol;

namespace {

enum { UMBRAL, RATIO, GANANCIA, RODILLA, ATAQUE, SOLTAR, AUTO, RECORTE, MODO };

class Expander final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Expander", "Fx|Dynamics", { 0x4f4c4551, 0x45787061, 0x6e646572, 0x00000001 }, 729, 252, true };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Threshold", "dB", -50, 0, -20, Escala::Lineal, 1 },
			{ "Ratio", ":1", .5, 1, .8, Escala::Lineal, 2 },
			{ "Gain", "dB", -50, 20, 0, Escala::Lineal, 1 },
			{ "Knee", "", 0, 1, 1, Escala::Lineal, 1 },
			{ "Attack", "ms", 0, 200, 0, Escala::Lineal, 1 },
			{ "Release", "ms", 2, 2000, 98, Escala::Log, 1 },
			{ "Auto Gain", "", 0, 1, 1, Escala::Pasos, 0, { "Off", "On" } },
			{ "Output Clip", "", 0, 2, 1, Escala::Pasos, 0, { "Off", "Soft", "Hard" } },
			{ "Mode", "", 0, 1, 0, Escala::Pasos, 0, { "Peak", "RMS" } },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; _n.preparar (sr); limpiar (); }
	void limpiar () override { _n.limpiar (); _s.g = 1; for (int c = 0; c < 2; c++) { ent[c].limpiar (); sal[c].limpiar (); } sube.limpiar (); }
	void procesar (const float* const* in, float* const* out, const float* const* lado, int n) override
	{
		const double u = val (UMBRAL), r = val (RATIO), k = val (RODILLA);
		const double cae = paso (val (SOLTAR), _sr), crece = paso (val (ATAQUE), _sr);
		const double G = db (val (GANANCIA) - (val (AUTO) > .5 ? rodilla_exp (-u, r, k) * (val (MODO) > .5 ? .6 : 1) : 0));
		const int tipo = (int) val (RECORTE);
		const bool rms = val (MODO) > .5;
		const float* const* d = lado ? lado : in;
		float pe[2] = {}, ps[2] = {}, pg = 1;
		for (int i = 0; i < n; i++) {
			const double x = _n.tic (std::max (std::fabs (d[0][i]), std::fabs (d[1][i])), rms);
			const double g = _s.tic (db (rodilla_exp (a_db (x) - u, r, k)), cae, crece);
			pg = std::max (pg, (float) g);
			for (int c = 0; c < 2; c++) {
				pe[c] = std::max (pe[c], std::fabs (in[c][i]));
				out[c][i] = (float) recorte (in[c][i] * g * G, tipo);
				ps[c] = std::max (ps[c], std::fabs (out[c][i]));
			}
		}
		for (int c = 0; c < 2; c++) { ent[c].mete (pe[c], n, _sr); sal[c].mete (ps[c], n, _sr); }
		sube.mete (pg - 1, n, _sr);
	}
	void pintar (Lienzo& l) override
	{
		fondo_azul (l, 298, 0, 431, 252);
		static const std::vector<std::pair<const char*, float>> E = { { "12", 12 }, { "9", 9 }, { "6", 6 }, { "3", 3 }, { "1.5", 1.5f }, { "0", 0 }, { "-1.5", -1.5f }, { "-3", -3 }, { "-6", -6 }, { "-9", -9 }, { "-12", -12 }, { "-20", -20 }, { "-30", -30 }, { "-60", -60 } };
		static const std::vector<std::pair<const char*, float>> X = { { "30", 30 }, { "27", 27 }, { "24", 24 }, { "21", 21 }, { "18", 18 }, { "15", 15 }, { "12", 12 }, { "9", 9 }, { "7.5", 7.5f }, { "6", 6 }, { "4.5", 4.5f }, { "3", 3 }, { "1.5", 1.5f }, { "0", 0 } };
		medidores (l, 298, 252, {
			{ "INPUT", 80, 40, 60, E, 5, { ent[0].db (), ent[1].db () }, true, false },
			{ "EXPANSION", 158, 137, 40, X, 13, { (float) a_db (1 + sube.v.load ()), 0 }, false, false },
			{ "OUTPUT", 241, 204, 66, escala_salida (), 0, { sal[0].db (), sal[1].db () }, true, false } });
		perilla (*this, l, UMBRAL, { 355.5f, 85, 25.5f, "Threshold", "-50", "0" });
		perilla (*this, l, RATIO, { 453, 85, 25.5f, "Ratio", "0.5", "1" });
		perilla (*this, l, GANANCIA, { 551, 85, 25.5f, "Gain", "-50", "20" });
		perilla (*this, l, RODILLA, { 355.5f, 201, 25.5f, "Knee" });
		perilla (*this, l, ATAQUE, { 453, 201, 25.5f, "Attack", "0", "200" });
		perilla (*this, l, SOLTAR, { 551, 201, 25.5f, "Release", "2", "2000" });
		l.texto ("Auto Gain", 656, 32, 11.9f, GRIS, Centro);
		si_no (*this, l, AUTO, 656, 49);
		l.texto ("Output Clip", 656, 119, 11.9f, GRIS, Centro);
		menu (*this, l, RECORTE, 656, 137);
		l.texto ("Mode", 655, 197, 11.9f, GRIS, Centro);
		segmentos (*this, l, MODO, 602, 203, 104, 21, 11.9f, { { "Peak", 0 }, { "RMS", 1 } });
	}

private:
	double _sr = 48000;
	Nivel _n;
	Suave _s;
	Medidor ent[2], sal[2], sube;
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Expander> (); }
