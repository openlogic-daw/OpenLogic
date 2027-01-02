// Prueba en el escritorio, sin anfitrión:
//   prueba png salida.png [escala] [i=v …]
//   prueba wav entrada.wav salida.wav [referencia.wav] [i=v …]
// Con referencia dice cuánto queda al restarla, tramo a tramo.
#include "efecto.hpp"
#include <chrono>
using namespace ol;

static bool leer (const char* r, std::vector<float> v[2], int& sr)
{
	FILE* f = fopen (r, "rb");
	if (!f) return false;
	char id[4];
	uint32_t n;
	fseek (f, 12, SEEK_SET);
	while (fread (id, 1, 4, f) == 4 && fread (&n, 4, 1, f) == 1) {
		if (!memcmp (id, "fmt ", 4)) { uint8_t c[64] = {}; fread (c, 1, std::min<uint32_t> (n, 64), f); memcpy (&sr, c + 4, 4); fseek (f, n > 64 ? n - 64 : 0, SEEK_CUR); continue; }
		if (!memcmp (id, "data", 4)) {
			std::vector<float> d (n / 4);
			size_t k = fread (d.data (), 4, d.size (), f) / 2;
			for (int c = 0; c < 2; c++) { v[c].resize (k); for (size_t i = 0; i < k; i++) v[c][i] = d[2 * i + c]; }
			fclose (f);
			return true;
		}
		fseek (f, n + (n & 1), SEEK_CUR);
	}
	fclose (f);
	return false;
}

int main (int c, char** v)
{
	if (c < 3) return 1;
	auto e = crear_efecto ();
	e->iniciar ();
	std::vector<const char*> a;
	struct Cambio { double cuando; int p; double x; };
	std::vector<Cambio> cambios; // segundos:parámetro=valor
	for (int i = 2; i < c; i++) {
		int p; double x;
		if (!strncmp (v[i], "estado=", 7)) { // datos propios del efecto
			std::vector<uint8_t> d (1 << 20);
			FILE* f = fopen (v[i] + 7, "rb");
			if (!f) return 1;
			d.resize (fread (d.data (), 1, d.size (), f));
			fclose (f);
			e->cargar (d.data (), d.size ());
			continue;
		}
		if (double q; sscanf (v[i], "%lf:%d=%lf", &q, &p, &x) == 3) { cambios.push_back ({ q, p, x }); continue; }
		if (sscanf (v[i], "%d=%lf", &p, &x) == 2) e->pon (p, x); else a.push_back (v[i]);
	}
	if (!strcmp (v[1], "lista")) { for (size_t i = 0; i < e->params ().size (); i++) { auto& p = e->params ()[i]; printf ("%zu %s %g..%g = %s\n", i, p.nombre, p.min, p.max, p.texto (e->val (i)).c_str ()); } return 0; }
	int sr = 48000;
	std::vector<float> in[2], out[2], ref[2];
	const bool img = !strcmp (v[1], "png");
	if (!leer (img ? (a.size () > 2 ? a[2] : "") : a[0], in, sr) && !img) { puts ("no se puede leer la entrada"); return 1; }
	e->preparar (sr);
	e->limpiar ();
	const size_t n = in[0].size (), lat = e->latencia ();
	for (int k = 0; k < 2; k++) { in[k].resize (n + lat); out[k].resize (n + lat); }
	auto t0 = std::chrono::steady_clock::now ();
	const size_t paso = cambios.empty () ? 256 : 32;
	for (size_t p = 0; p < n + lat; p += paso) {
		int m = std::min<size_t> (paso, n + lat - p);
		for (auto& q : cambios) if (q.cuando * sr >= p && q.cuando * sr < p + paso) e->pon (q.p, q.x);
		const float* i[2] = { &in[0][p], &in[1][p] };
		float* o[2] = { &out[0][p], &out[1][p] };
		e->suena = !getenv ("PARADO"); // la canción corre desde el principio
		e->posicion = p * e->tempo / 60 / sr;
		e->procesar (i, o, nullptr, m);
	}
	double seg = std::chrono::duration<double> (std::chrono::steady_clock::now () - t0).count ();
	if (img) {
		Lienzo l (e->ficha ().ancho, e->ficha ().alto, a.size () > 1 ? atof (a[1]) : 2, &fuente_comun ());
		t0 = std::chrono::steady_clock::now ();
		e->zonas.clear ();
		e->pintar (l);
		printf ("%s: %dx%d, %.1f ms, %zu zonas\n", e->ficha ().nombre, l.w, l.h, 1000 * std::chrono::duration<double> (std::chrono::steady_clock::now () - t0).count (), e->zonas.size ());
		return !l.png (a[0]);
	}
	uint32_t datos = n * 8, x;
	uint16_t s;
	FILE* f = fopen (a[1], "wb");
	if (!f) return 1;
	auto u4 = [&] (uint32_t y) { x = y; fwrite (&x, 4, 1, f); };
	auto u2 = [&] (int y) { s = y; fwrite (&s, 2, 1, f); };
	fwrite ("RIFF", 1, 4, f); u4 (36 + datos); fwrite ("WAVEfmt ", 1, 8, f); u4 (16); u2 (3); u2 (2); u4 (sr); u4 (sr * 8); u2 (8); u2 (32); fwrite ("data", 1, 4, f); u4 (datos);
	std::vector<float> d (2 * n);
	for (size_t i = 0; i < n; i++) { d[2 * i] = out[0][i + lat]; d[2 * i + 1] = out[1][i + lat]; }
	fwrite (d.data (), 4, d.size (), f);
	fclose (f);
	printf ("%s: latencia %zu, %.2f%% de un núcleo\n", e->ficha ().nombre, lat, 100 * seg / (n / (double) sr));
	if (a.size () > 2) {
		if (!leer (a[2], ref, sr)) { puts ("no se puede leer la referencia"); return 1; }
		struct { const char* n; size_t a, b; } t[] = { { "impulso", 20000, 71000 }, { "barrido", 72001, 552001 }, { "escalera", 600001, 1344001 }, { "rafaga 1k", 1392001, 1584001 }, { "rafaga 100", 1608001, 1800001 }, { "rafaga 8k", 1824001, 2016001 }, { "solo izq", 2040001, 2100001 }, { "rosa", 2112001, 2400000 } };
		printf ("resta (dB bajo la referencia):");
		for (auto& q : t) {
			double r = 1e-20, m = 1e-20;
			for (int k = 0; k < 2; k++) for (size_t i = q.a; i < q.b && i < n && i < ref[k].size (); i++) { double u = out[k][i + lat] - ref[k][i]; r += u * u; m += (double) ref[k][i] * ref[k][i]; }
			printf (" %s %.1f |", q.n, 10 * std::log10 (r / m));
		}
		puts ("");
	}
	return 0;
}
