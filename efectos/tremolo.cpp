// Tremolo: abre y cierra el volumen con una onda cuadrada de flancos regulables, con el canal derecho a su propia fase.
#include "nucleo/ecos_vista.hpp"
#include "nucleo/evoc.hpp"
#include "nucleo/modulacion.hpp"
using namespace ol;

namespace {

enum { HONDO, RITMO, SIMETRIA, SUAVE, FASE, DESVIO };

const Ritmo RT { 200, .03471234, .02, 20 };
const Color AZUL = Color::hex (0x86c4e8);

class Tremolo final : public Efecto {
public:
	const Ficha& ficha () const override
	{
		static const Ficha f = { "Tremolo", "Fx|Modulation", { 0x4f4c5472, 0x5472656d, 0x6f6c6f20, 0x20200001 }, 580, 251, false };
		return f;
	}
	const std::vector<Param>& params () const override
	{
		static const std::vector<Param> p = {
			{ "Depth", "%", 0, 100, 100, Escala::Lineal, 0 },
			{ "Rate", "", 0, (double) RT.pasos () - 1, 18, Escala::Pasos, 0, RT.nombres () },
			{ "Symmetry", "%", 0, 100, 50, Escala::Lineal, 0 },
			{ "Smoothing", "%", 0, 100, 20, Escala::Lineal, 0 },
			{ "Phase", "°", -180, 180, 180, Escala::Lineal, 0 },
			{ "Offset", "°", -180, 180, 0, Escala::Lineal, 0 },
		};
		return p;
	}
	void preparar (double sr) override { _sr = sr; _v.corto = true; limpiar (); }
	void limpiar () override { _v.limpiar (); _listo = false; }
	bool animado () const override { return false; }
	void procesar (const float* const* in, float* const* out, const float* const*, int n) override
	{
		const int r = (int) val (RITMO);
		const bool notas = r < Ritmo::NOTAS;
		if (notas) _v.atado (Ritmo::negras (r), *this, _sr);
		else _v.libre (r == Ritmo::NOTAS ? 0 : RT.hz (r), _sr);
		const double abierto = val (SIMETRIA) / 100, d[2] = { notas ? val (DESVIO) / 360 : 0, (notas ? val (DESVIO) / 360 : 0) + val (FASE) / 360 };
		// Cada flanco dura una parte de su tramo, y nunca menos de lo justo para no chascar
		const double vuelta = _v.dx > 0 ? 1 / (double) _v.dx : 0;
		auto paso_de = [&] (double parte) { return 1 - std::exp (-1 / std::max (vuelta * parte * val (SUAVE) / 100 * TAU, 61.8 * _sr / 48000)); };
		const double sube = paso_de (abierto), baja = paso_de (1 - abierto);
		const double meta = val (HONDO) / 100, paso = 1 - std::exp (-1 / (.01 * _sr));
		// A media vuelta justa, el derecho es el contrario del izquierdo
		const bool contrario = opuesto ();
		auto alto = [&] (double p, int c) { p += d[c]; return p - std::floor (p) < abierto ? 1. : 0.; };
		if (!_listo) { _h = meta; for (int c = 0; c < 2; c++) _y[c] = alto (_v.vuelta (), c); _listo = true; }
		for (int i = 0; i < n; i++) {
			const double p = _v.tic ();
			_h += paso * (meta - _h);
			for (int c = 0; c < 2; c++) {
				if (c && contrario) _y[1] = 1 - _y[0];
				else { const double t = alto (p, c); _y[c] += (t > 0 ? sube : baja) * (t - _y[c]); }
				out[c][i] = (float) (in[c][i] * (1 - _h * (1 - _y[c])));
			}
		}
	}
	void pintar (Lienzo& l) override
	{
		const int r = (int) val (RITMO);
		const bool notas = r < Ritmo::NOTAS;
		fondo_azul (l, 0, 0, 227, 251);
		figura (l, 1, 27.5f, 57.3f, boton_dibujo (l, notas, 29.5f, 53));
		zonas.push_back ({ Zona::Opcion, RITMO, 16, 42.5f, 27, 21, notas ? libre () : nota () });
		const std::string h = RT.nombres ()[r];
		const bool hz = r > Ritmo::NOTAS;
		perilla (*this, l, RITMO, { 78.5f, 104, 25, "Rate", "", "", 14.5f, 1, notas ? 0 : .5, hz ? "Hz" : "", hz ? h.substr (0, h.size () - 2).c_str () : h.c_str (), .74f, 4.6f, RT.giro (r) });
		perilla (*this, l, HONDO, { 172, 104, 27, "Depth", "", "", 14.5f, 1, 0, nullptr, nullptr, .74f, 2.2f });
		deslizador (*this, l, SUAVE, "Smoothing", 41, 193, 148);
		grafica (l);
	}

private:
	static constexpr double TAU = .4342944819; // 1 / ln 10
	double _sr = 48000, _y[2] = { 1, 1 }, _h = 1;
	Vaiven _v;
	bool _listo = false;

	bool opuesto () const { return std::fabs (val (FASE)) > 179.5; }
	/** El botón pasa a la nota más parecida, o a los Hz más parecidos. */
	double duracion () const { const int r = (int) val (RITMO); return r < Ritmo::NOTAS ? Ritmo::negras (r) * 60 / tempo.load () : r == Ritmo::NOTAS ? 1 : 1 / RT.hz (r); }
	double cerca (int a, int b, bool en_notas) const
	{
		const double t = duracion ();
		double mejor = 1e9; int cual = a;
		for (int i = a; i < b; i++) { const double e = std::fabs (std::log ((en_notas ? Ritmo::negras (i) * 60 / tempo.load () : 1 / RT.hz (i)) / t)); if (e < mejor) { mejor = e; cual = i; } }
		return cual;
	}
	double nota () const { return cerca (0, Ritmo::NOTAS, true); }
	double libre () const { return cerca (Ritmo::NOTAS + 1, RT.pasos (), false); }

	void grafica (Lienzo& l)
	{
		const float x0 = 227, w = 353, X = 252, V = 156, C[2] = { 35.5f, 129.5f }, H = 83.5f;
		l.rect (x0, 0, w, 251, Color::hex (0x161c26));
		l.rect (x0, 0, 14, 251, Pintura::lineal (x0, 0, x0 + 14, 0, { { 0, Color (0, 0, 0, .35f) }, { 1, Color (0, 0, 0, 0) } }));
		l.rect (566, 0, 14, 251, Pintura::lineal (566, 0, 580, 0, { { 0, Color (0, 0, 0, 0) }, { 1, Color (0, 0, 0, .35f) } }));
		l.rect (x0, 0, w, 12, Pintura::lineal (0, 0, 0, 12, { { 0, Color (0, 0, 0, .3f) }, { 1, Color (0, 0, 0, 0) } }));
		l.rect (x0, 239, w, 12, Pintura::lineal (0, 239, 0, 251, { { 0, Color (0, 0, 0, 0) }, { 1, Color (0, 0, 0, .3f) } }));
		const Color raya = Color::hex (0x4a5566, .2f);
		for (float x = X; x <= X + 2 * V + 1; x += V / 4) for (float y : C) l.rect (x - .4f, y, .8f, H, raya);
		for (float y : C) for (int k = 0; k <= 3; k++) l.rect (X, y + H * k / 3 - .4f, 2 * V, .8f, raya);

		const double a = val (SIMETRIA) / 100, d = val (DESVIO) / 360, f = d + val (FASE) / 360, s = val (SUAVE) / 100 * TAU, h = val (HONDO) / 100;
		// Una vuelta en régimen: qué altura lleva en cada punto
		auto altura = [&] (double p) {
			p -= std::floor (p);
			if (a <= 0 || a >= 1) return a >= 1 ? 1. : 0.;
			if (s < 1e-4) return p < a ? 1. : 0.;
			const double sube = std::exp (-1 / s), baja = sube, arriba = (1 - sube) / (1 - sube * baja), abajo = arriba * baja;
			return p < a ? 1 - (1 - abajo) * std::exp (-p / (s * a)) : arriba * std::exp (-(p - a) / (s * (1 - a)));
		};
		auto quebrada = [&] (double q) { return q - std::floor (q); };
		const Color tinta[2] = { VERDE, AZUL };
		// Líneas que bajan desde los puntos de arriba
		std::vector<float> suben, bajan, bajan_r;
		for (int k = 0; k < 3; k++) {
			auto pon = [&] (std::vector<float>& v, double q) { const double t = quebrada (q) + k; if (t > 1e-6 && t < 2 + 1e-6) v.push_back (X + V * (float) t); };
			pon (suben, -d); pon (bajan, a - d); pon (bajan_r, opuesto () ? -d : a - f);
		}
		if (quebrada (-d) < 1e-9) suben.push_back (X + 2 * V);
		for (float x : suben) l.rect (x - .4f, 32, .8f, 185, Color::hex (0x8fa596, .5f));
		for (int c = 0; c < 2; c++) {
			std::vector<Punto> t;
			Trazado area;
			area.linea (X, C[c] + H);
			const double e = c ? f : d;
			double antes = -1;
			for (float x = 0; x <= 2 * V + .01f; x += .5f) {
				const double z = c && opuesto () ? 1 - altura (x / V + d) : altura (x / V + e), y = 1 - h * (1 - z);
				const Punto p = { X + x, C[c] + H * (float) (1 - y) };
				if (antes >= 0 && std::fabs (y - antes) > .3) { t.push_back ({ p.x, t.back ().y }); area.linea (p.x, t.back ().y); }
				antes = y;
				t.push_back (p); area.linea (p.x, p.y);
			}
			area.linea (X + 2 * V, C[c] + H);
			l.rellenar (area, tinta[c].alfa (.065f));
			l.trazar (t, 1.1f, tinta[c].alfa (.82f));
		}
		for (float x : bajan) { l.rect (x - .5f, 35.5f, 1, H, VERDE.alfa (.45f)); l.circulo (x, 35.5f, 2.7f, VERDE); }
		for (float x : suben) l.circulo (x, 32.5f, 2.7f, VERDE);
		for (float x : bajan_r) { l.rect (x - .5f, 129.5f, 1, 87, AZUL.alfa (.4f)); l.circulo (x, 216.5f, 2.7f, AZUL); }

		auto dato = [&] (int i, const char* t, float xt, float xv, float y, const Color& c) {
			l.texto (t, xt, y, 11.2f, Color::hex (0x707c8c));
			l.texto (params ()[i].texto (val (i), true), xv, y, 11.8f, c, i == DESVIO ? Izq : Der);
		};
		dato (DESVIO, "Offset:", 242.5f, 284, 16.5f, VERDE);
		dato (SIMETRIA, "Symmetry:", 480, 565, 16.5f, VERDE);
		dato (FASE, "Phase:", 499, 565, 243.5f, AZUL);
		zonas.push_back ({ Zona::Horizontal, DESVIO, 240, 4, 75, 17, 0, -V });
		zonas.push_back ({ Zona::Horizontal, SIMETRIA, 478, 4, 90, 17, 0, V });
		zonas.push_back ({ Zona::Horizontal, FASE, 496, 231, 72, 17, 0, -V });
		zonas.push_back ({ Zona::Horizontal, FASE, X, 129.5f, 2 * V, 92, 0, -V });
		for (float x : suben) zonas.push_back ({ Zona::Horizontal, DESVIO, x - 7, 26, 14, 93, 0, -V });
		for (float x : bajan) zonas.push_back ({ Zona::Horizontal, SIMETRIA, x - 7, 26, 14, 93, 0, V });
	}
};

}

std::unique_ptr<Efecto> ol::crear_efecto () { return std::make_unique<Tremolo> (); }
