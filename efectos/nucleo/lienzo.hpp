// Lienzo: dibujo por software con bordes suavizados, sin dependencias.
// Da los mismos píxeles en Windows (ventana del VST3) y en las pruebas (PNG).
#pragma once
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <functional>
#include <string>
#include <vector>

namespace ol {

constexpr float PI_F = 3.14159265358979f;

struct Color {
	float r = 0, g = 0, b = 0, a = 1;
	Color () {}
	Color (float r_, float g_, float b_, float a_ = 1) : r (r_), g (g_), b (b_), a (a_) {}
	static Color hex (uint32_t rgb, float a = 1)
	{
		return Color (((rgb >> 16) & 255) / 255.f, ((rgb >> 8) & 255) / 255.f, (rgb & 255) / 255.f, a);
	}
	Color alfa (float k) const { return Color (r, g, b, a * k); }
};

inline Color mezcla (Color x, Color y, float t)
{
	return Color (x.r + (y.r - x.r) * t, x.g + (y.g - x.g) * t, x.b + (y.b - x.b) * t, x.a + (y.a - x.a) * t);
}

struct Punto { float x, y; };

/** Contornos cerrados ya aplanados en segmentos. */
struct Trazado {
	std::vector<std::vector<Punto>> partes;

	void mover (float x, float y) { partes.push_back ({ { x, y } }); }
	void linea (float x, float y) { if (partes.empty ()) mover (x, y); else partes.back ().push_back ({ x, y }); }
	void curva (float cx, float cy, float x, float y)
	{
		if (partes.empty ()) mover (cx, cy);
		Punto p = partes.back ().back ();
		float d = std::hypot (p.x - 2 * cx + x, p.y - 2 * cy + y);
		int n = std::clamp ((int) std::ceil (std::sqrt (d * 1.5f)), 1, 24);
		for (int i = 1; i <= n; i++) {
			float t = (float) i / n, u = 1 - t;
			linea (u * u * p.x + 2 * u * t * cx + t * t * x, u * u * p.y + 2 * u * t * cy + t * t * y);
		}
	}
	/** Ángulos en radianes, 0 a la derecha y creciendo en el sentido del reloj. */
	void arco (float cx, float cy, float r, float a0, float a1)
	{
		int n = std::max (3, (int) std::ceil (std::fabs (a1 - a0) * std::sqrt (std::max (r, 1.f)) * 1.6f));
		for (int i = 0; i <= n; i++) {
			float a = a0 + (a1 - a0) * i / n;
			linea (cx + r * std::cos (a), cy + r * std::sin (a));
		}
	}
	static Trazado rect (float x, float y, float w, float h)
	{
		Trazado t;
		t.mover (x, y); t.linea (x + w, y); t.linea (x + w, y + h); t.linea (x, y + h);
		return t;
	}
	static Trazado redondo (float x, float y, float w, float h, float r)
	{
		r = std::min (r, std::min (w, h) / 2);
		if (r <= 0) return rect (x, y, w, h);
		Trazado t;
		t.partes.emplace_back ();
		const float q = PI_F / 2;
		t.arco (x + w - r, y + r, r, -q, 0);
		t.arco (x + w - r, y + h - r, r, 0, q);
		t.arco (x + r, y + h - r, r, q, 2 * q);
		t.arco (x + r, y + r, r, 2 * q, 3 * q);
		return t;
	}
	static Trazado circulo (float cx, float cy, float r)
	{
		Trazado t;
		t.partes.emplace_back ();
		t.arco (cx, cy, r, 0, 2 * PI_F);
		return t;
	}
};

/** Con qué se rellena: color liso, degradado o una función de (x, y) en unidades del dibujo. */
struct Pintura {
	enum Tipo { Liso, Lineal, Radial, Funcion } tipo = Liso;
	std::vector<std::pair<float, Color>> pasos;
	float x0 = 0, y0 = 0, x1 = 0, y1 = 0;
	std::function<Color (float, float)> f;

	Pintura (Color c) { pasos = { { 0, c } }; }
	static Pintura lineal (float x0, float y0, float x1, float y1, std::vector<std::pair<float, Color>> p)
	{
		Pintura q (Color {});
		q.tipo = Lineal; q.x0 = x0; q.y0 = y0; q.x1 = x1; q.y1 = y1; q.pasos = std::move (p);
		return q;
	}
	static Pintura radial (float cx, float cy, float r, std::vector<std::pair<float, Color>> p)
	{
		Pintura q (Color {});
		q.tipo = Radial; q.x0 = cx; q.y0 = cy; q.x1 = r; q.pasos = std::move (p);
		return q;
	}
	static Pintura funcion (std::function<Color (float, float)> f)
	{
		Pintura q (Color {});
		q.tipo = Funcion; q.f = std::move (f);
		return q;
	}
	Color en (float x, float y) const
	{
		if (tipo == Liso) return pasos[0].second;
		if (tipo == Funcion) return f (x, y);
		float t;
		if (tipo == Lineal) {
			float dx = x1 - x0, dy = y1 - y0;
			t = ((x - x0) * dx + (y - y0) * dy) / std::max (1e-9f, dx * dx + dy * dy);
		} else {
			t = std::hypot (x - x0, y - y0) / std::max (1e-9f, x1);
		}
		if (t <= pasos.front ().first) return pasos.front ().second;
		for (size_t i = 1; i < pasos.size (); i++) {
			if (t <= pasos[i].first) {
				float d = pasos[i].first - pasos[i - 1].first;
				return mezcla (pasos[i - 1].second, pasos[i].second, d > 0 ? (t - pasos[i - 1].first) / d : 1);
			}
		}
		return pasos.back ().second;
	}
};

/** Lector mínimo de TrueType: cmap 4 y 12, glyf simple y compuesto, hmtx. */
class Fuente {
public:
	Fuente (const uint8_t* datos, size_t n) : _d (datos), _n (n)
	{
		int tablas = u16 (4);
		for (int i = 0; i < tablas; i++) {
			size_t e = 12 + 16 * i;
			if (e + 16 > n) break;
			uint32_t o = u32 (e + 8);
			if (!memcmp (_d + e, "cmap", 4)) _cmap = o;
			if (!memcmp (_d + e, "glyf", 4)) _glyf = o;
			if (!memcmp (_d + e, "loca", 4)) _loca = o;
			if (!memcmp (_d + e, "hmtx", 4)) _hmtx = o;
			if (!memcmp (_d + e, "head", 4)) { _em = u16 (o + 18); _largo = u16 (o + 50); }
			if (!memcmp (_d + e, "hhea", 4)) _nhm = u16 (o + 34);
			if (!memcmp (_d + e, "maxp", 4)) _glifos = u16 (o + 4);
		}
		for (int i = 0, k = u16 (_cmap + 2); i < k; i++) {
			uint32_t o = _cmap + u32 (_cmap + 4 + 8 * i + 4);
			int f = u16 (o);
			if (f == 12 || (f == 4 && !_sub)) _sub = o;
		}
	}
	int glifo (uint32_t c) const
	{
		if (!_sub) return 0;
		if (u16 (_sub) == 12) {
			for (uint32_t i = 0, k = u32 (_sub + 12); i < k; i++) {
				uint32_t e = _sub + 16 + 12 * i;
				if (c >= u32 (e) && c <= u32 (e + 4)) return u32 (e + 8) + c - u32 (e);
			}
			return 0;
		}
		int s = u16 (_sub + 6) / 2;
		for (int i = 0; i < s; i++) {
			uint32_t fin = u16 (_sub + 14 + 2 * i), ini = u16 (_sub + 16 + 2 * s + 2 * i);
			if (c > fin) continue;
			if (c < ini) return 0;
			uint32_t d = u16 (_sub + 16 + 4 * s + 2 * i), po = _sub + 16 + 6 * s + 2 * i, ro = u16 (po);
			if (!ro) return (c + d) & 0xffff;
			int g = u16 (po + ro + 2 * (c - ini));
			return g ? (g + d) & 0xffff : 0;
		}
		return 0;
	}
	float avance (int g) const { return u16 (_hmtx + 4 * std::min (g, _nhm - 1)) / (float) _em; }

	void contorno (int g, float x, float y, float s, Trazado& t, int nivel = 0) const { trazar (g, x, y, s / _em, 0, 0, s / _em, t, nivel); }

private:
	const uint8_t* _d;
	size_t _n;
	uint32_t _cmap = 0, _glyf = 0, _loca = 0, _hmtx = 0, _sub = 0;
	int _em = 1000, _largo = 0, _nhm = 1, _glifos = 0;

	int u16 (size_t o) const { return o + 2 <= _n ? _d[o] << 8 | _d[o + 1] : 0; }
	int s16 (size_t o) const { return (int16_t) u16 (o); }
	uint32_t u32 (size_t o) const { return (uint32_t) u16 (o) << 16 | u16 (o + 2); }

	void trazar (int g, float x, float y, float a, float b, float c, float d, Trazado& t, int nivel) const
	{
		if (g < 0 || g >= _glifos || nivel > 5) return;
		uint32_t o = _largo ? u32 (_loca + 4 * g) : 2 * u16 (_loca + 2 * g);
		uint32_t f = _largo ? u32 (_loca + 4 * g + 4) : 2 * u16 (_loca + 2 * g + 2);
		if (f <= o) return;
		o += _glyf;
		int nc = s16 (o);
		uint32_t p = o + 10;
		if (nc < 0) {
			int fl;
			do {
				fl = u16 (p);
				int h = u16 (p + 2);
				p += 4;
				float dx, dy, m[4] = { 1, 0, 0, 1 };
				if (fl & 1) { dx = s16 (p); dy = s16 (p + 2); p += 4; } else { dx = (int8_t) _d[p]; dy = (int8_t) _d[p + 1]; p += 2; }
				if (fl & 8) { m[0] = m[3] = s16 (p) / 16384.f; p += 2; }
				else if (fl & 64) { m[0] = s16 (p) / 16384.f; m[3] = s16 (p + 2) / 16384.f; p += 4; }
				else if (fl & 128) { for (int i = 0; i < 4; i++) m[i] = s16 (p + 2 * i) / 16384.f; p += 8; }
				trazar (h, x + a * dx + c * dy, y - (b * dx + d * dy), a * m[0] + c * m[1], b * m[0] + d * m[1], a * m[2] + c * m[3], b * m[2] + d * m[3], t, nivel + 1);
			} while (fl & 32);
			return;
		}
		std::vector<int> fin (nc);
		for (int i = 0; i < nc; i++, p += 2) fin[i] = u16 (p);
		int np = nc ? fin.back () + 1 : 0;
		p += 2 + u16 (p);
		std::vector<uint8_t> fl;
		while ((int) fl.size () < np && p < _n) {
			uint8_t v = _d[p++];
			fl.push_back (v);
			if (v & 8 && p < _n) for (int k = _d[p++]; k-- && (int) fl.size () < np;) fl.push_back (v);
		}
		if ((int) fl.size () < np) return;
		std::vector<Punto> q (np);
		for (int eje = 0, v = 0; eje < 2; eje++, v = 0) {
			int corto = eje ? 4 : 2, igual = eje ? 32 : 16;
			for (int i = 0; i < np; i++) {
				if (fl[i] & corto) { if (p >= _n) return; v += fl[i] & igual ? _d[p] : -_d[p]; p++; }
				else if (!(fl[i] & igual)) { v += s16 (p); p += 2; }
				(eje ? q[i].y : q[i].x) = v;
			}
		}
		auto T = [&] (Punto v) { return Punto { x + a * v.x + c * v.y, y - (b * v.x + d * v.y) }; };
		for (int k = 0, i0 = 0; k < nc; i0 = fin[k++] + 1) {
			int n = fin[k] - i0 + 1;
			if (n < 2) continue;
			auto P = [&] (int i) { return q[i0 + (i % n + n) % n]; };
			auto en = [&] (int i) { return fl[i0 + (i % n + n) % n] & 1; };
			int s = 0;
			while (s < n && !en (s)) s++;
			Punto ini = s < n ? P (s) : Punto { (P (0).x + P (n - 1).x) / 2, (P (0).y + P (n - 1).y) / 2 };
			if (s == n) s = -1;
			Punto z = T (ini);
			t.mover (z.x, z.y);
			for (int j = 1; j <= n; j++) {
				if (en (s + j)) { z = T (P (s + j)); t.linea (z.x, z.y); continue; }
				Punto ct = P (s + j), sig = P (s + j + 1);
				bool e = en (s + j + 1);
				if (!e) sig = { (ct.x + sig.x) / 2, (ct.y + sig.y) / 2 };
				if (j == n) sig = ini;
				Punto c1 = T (ct), z1 = T (sig);
				t.curva (c1.x, c1.y, z1.x, z1.y);
				if (e) j++;
			}
		}
	}
};

enum Alinear { Izq, Centro, Der };

class Lienzo {
public:
	Lienzo (int ancho, int alto, float escala, const Fuente* fuente)
		: w (std::max (1, (int) std::lround (ancho * escala))), h (std::max (1, (int) std::lround (alto * escala))), s (escala), px ((size_t) w * h, 0xff000000u), _f (fuente), _ac ((size_t) (w + 2) * h) {}

	const int w, h;
	const float s;
	std::vector<uint32_t> px; // 0xAARRGGBB

	void rellenar (const Trazado& t, const Pintura& p)
	{
		int x0 = w, x1 = 0, y0 = h, y1 = 0;
		for (auto& c : t.partes) for (auto& q : c) {
			x0 = std::min (x0, (int) std::floor (q.x * s)); x1 = std::max (x1, (int) std::ceil (q.x * s));
			y0 = std::min (y0, (int) std::floor (q.y * s)); y1 = std::max (y1, (int) std::ceil (q.y * s));
		}
		x0 = std::max (x0, 0); y0 = std::max (y0, 0); x1 = std::min (x1, w); y1 = std::min (y1, h);
		if (_rec) { x0 = std::max (x0, _rx0); y0 = std::max (y0, _ry0); x1 = std::min (x1, _rx1); y1 = std::min (y1, _ry1); }
		if (x0 >= x1 || y0 >= y1) return;
		for (int y = y0; y < y1; y++) std::fill_n (&_ac[(size_t) y * (w + 2)], w + 2, 0.f);
		for (auto& c : t.partes) for (size_t i = 0, n = c.size (); i < n; i++) borde (c[i], c[(i + 1) % n], y0, y1);
		const bool liso = p.tipo == Pintura::Liso;
		Color col = liso ? p.pasos[0].second : Color {};
		for (int y = y0; y < y1; y++) {
			const float* a = &_ac[(size_t) y * (w + 2)];
			float suma = 0;
			for (int x = 0; x < x0; x++) suma += a[x];
			for (int x = x0; x < x1; x++) {
				suma += a[x];
				float k = std::min (1.f, std::fabs (suma));
				if (k < 0.002f) continue;
				if (!liso) col = p.en ((x + .5f) / s, (y + .5f) / s);
				punto (px[(size_t) y * w + x], col, k * col.a);
			}
		}
	}
	/** Línea quebrada con extremos y uniones redondos. */
	void trazar (const std::vector<Punto>& v, float grosor, const Pintura& p, bool cerrado = false)
	{
		Trazado t;
		float r = grosor / 2;
		for (size_t i = 0; i + (cerrado ? 0 : 1) < v.size (); i++) {
			Punto a = v[i], b = v[(i + 1) % v.size ()];
			float d = std::hypot (b.x - a.x, b.y - a.y);
			if (d < 1e-4f) continue;
			float nx = -(b.y - a.y) / d * r, ny = (b.x - a.x) / d * r, k = std::atan2 (ny, nx);
			t.partes.emplace_back ();
			t.arco (a.x, a.y, r, k, k + PI_F);
			t.arco (b.x, b.y, r, k + PI_F, k + 2 * PI_F);
		}
		rellenar (t, p);
	}
	void linea (float x0, float y0, float x1, float y1, float g, const Pintura& p) { trazar ({ { x0, y0 }, { x1, y1 } }, g, p); }
	void rect (float x, float y, float a, float b, const Pintura& p) { rellenar (Trazado::rect (x, y, a, b), p); }
	void redondo (float x, float y, float a, float b, float r, const Pintura& p) { rellenar (Trazado::redondo (x, y, a, b, r), p); }
	void circulo (float x, float y, float r, const Pintura& p) { rellenar (Trazado::circulo (x, y, r), p); }
	void marco (float x, float y, float a, float b, float r, float g, const Pintura& p)
	{
		Trazado t = Trazado::redondo (x, y, a, b, r), i = Trazado::redondo (x + g, y + g, a - 2 * g, b - 2 * g, r - g);
		for (auto& c : i.partes) { std::reverse (c.begin (), c.end ()); t.partes.push_back (c); }
		rellenar (t, p);
	}
	void arco (float cx, float cy, float r, float a0, float a1, float g, const Pintura& p)
	{
		Trazado t;
		t.partes.emplace_back ();
		t.arco (cx, cy, r + g / 2, a0, a1);
		t.arco (cx, cy, r - g / 2, a1, a0);
		rellenar (t, p);
	}
	/** Sombra difusa de un rectángulo redondeado. */
	void sombra (float x, float y, float a, float b, float r, float difuso, Color c)
	{
		auto f = [=] (float X, float Y) {
			float dx = std::max (std::fabs (X - x - a / 2) - a / 2 + r, 0.f), dy = std::max (std::fabs (Y - y - b / 2) - b / 2 + r, 0.f);
			float d = std::hypot (dx, dy) - r, k = std::clamp (.5f - d / (2 * difuso), 0.f, 1.f);
			return c.alfa (k * k * (3 - 2 * k));
		};
		rect (x - difuso, y - difuso, a + 2 * difuso, b + 2 * difuso, Pintura::funcion (f));
	}
	float ancho (const std::string& t, float tam, float aire = 0) const
	{
		float x = 0;
		for (size_t i = 0; i < t.size ();) x += _f->avance (_f->glifo (letra (t, i))) * tam + aire;
		return x;
	}
	/** y es la línea base. */
	void texto (const std::string& t, float x, float y, float tam, const Pintura& p, Alinear al = Izq, float negrita = 0, float aire = 0)
	{
		if (al != Izq) x -= ancho (t, tam, aire) / (al == Centro ? 2 : 1);
		Trazado tr;
		for (size_t i = 0; i < t.size ();) {
			int g = _f->glifo (letra (t, i));
			_f->contorno (g, x, y, tam, tr);
			x += _f->avance (g) * tam + aire;
		}
		rellenar (tr, p);
		if (negrita > 0) for (auto& c : tr.partes) trazar (c, negrita, p, true);
	}
	/** Texto girado, que se lee de abajo arriba, centrado en (x, y). */
	void texto_v (const std::string& t, float x, float y, float tam, const Pintura& p, float aire = 0)
	{
		Trazado tr;
		float a = -ancho (t, tam, aire) / 2;
		for (size_t i = 0; i < t.size ();) {
			const int g = _f->glifo (letra (t, i));
			_f->contorno (g, a, 0, tam, tr);
			a += _f->avance (g) * tam + aire;
		}
		for (auto& c : tr.partes) for (auto& q : c) q = { x + tam * .36f + q.y, y - q.x };
		rellenar (tr, p);
	}
	void recortar (float x, float y, float a, float b)
	{
		_rec = true;
		_rx0 = (int) std::lround (x * s); _ry0 = (int) std::lround (y * s); _rx1 = (int) std::lround ((x + a) * s); _ry1 = (int) std::lround ((y + b) * s);
	}
	void sin_recorte () { _rec = false; }

	/** PNG sin comprimir, para las pruebas. */
	bool png (const char* ruta) const
	{
		FILE* f = fopen (ruta, "wb");
		if (!f) return false;
		uint32_t tabla[256];
		for (uint32_t i = 0; i < 256; i++) { uint32_t c = i; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; tabla[i] = c; }
		auto be = [] (std::vector<uint8_t>& v, uint32_t x) { for (int k = 24; k >= 0; k -= 8) v.push_back (x >> k); };
		auto trozo = [&] (const char* n, const std::vector<uint8_t>& d) {
			std::vector<uint8_t> v;
			be (v, d.size ());
			v.insert (v.end (), n, n + 4);
			v.insert (v.end (), d.begin (), d.end ());
			uint32_t c = ~0u;
			for (size_t i = 4; i < v.size (); i++) c = tabla[(c ^ v[i]) & 255] ^ (c >> 8);
			be (v, ~c);
			fwrite (v.data (), 1, v.size (), f);
		};
		fwrite ("\x89PNG\r\n\x1a\n", 1, 8, f);
		std::vector<uint8_t> cab;
		be (cab, w); be (cab, h);
		for (int v : { 8, 2, 0, 0, 0 }) cab.push_back (v);
		trozo ("IHDR", cab);
		std::vector<uint8_t> z = { 0x78, 1 };
		uint32_t a = 1, b = 0;
		for (int y = 0; y < h; y++) {
			size_t n = 1 + 3 * w;
			z.push_back (y == h - 1);
			z.push_back (n & 255); z.push_back (n >> 8); z.push_back (~n & 255); z.push_back ((~n >> 8) & 255);
			auto pon = [&] (uint8_t v) { z.push_back (v); a = (a + v) % 65521; b = (b + a) % 65521; };
			pon (0);
			for (int x = 0; x < w; x++) { uint32_t p = px[(size_t) y * w + x]; pon (p >> 16); pon (p >> 8); pon (p); }
		}
		be (z, b << 16 | a);
		trozo ("IDAT", z);
		trozo ("IEND", {});
		return fclose (f) == 0;
	}

private:
	const Fuente* _f;
	std::vector<float> _ac;
	bool _rec = false;
	int _rx0 = 0, _ry0 = 0, _rx1 = 0, _ry1 = 0;

	static uint32_t letra (const std::string& t, size_t& i)
	{
		uint8_t c = t[i++];
		int n = c >= 0xf0 ? 3 : c >= 0xe0 ? 2 : c >= 0xc0 ? 1 : 0;
		uint32_t u = n == 3 ? c & 7 : n == 2 ? c & 15 : n == 1 ? c & 31 : c;
		while (n-- && i < t.size ()) u = u << 6 | (t[i++] & 63);
		return u;
	}
	static void punto (uint32_t& d, Color c, float k)
	{
		auto m = [k] (uint32_t v, float n) { return (uint32_t) std::clamp (v + (n * 255 - v) * k + .5f, 0.f, 255.f); };
		d = 0xff000000u | m ((d >> 16) & 255, c.r) << 16 | m ((d >> 8) & 255, c.g) << 8 | m (d & 255, c.b);
	}
	/** Acumula la cobertura con signo que deja un borde en cada píxel de su fila. */
	void borde (Punto a, Punto b, int y0, int y1)
	{
		a.x *= s; a.y *= s; b.x *= s; b.y *= s;
		if (a.y == b.y) return;
		float dir = 1;
		if (a.y > b.y) { std::swap (a, b); dir = -1; }
		float dxdy = (b.x - a.x) / (b.y - a.y), x = a.x;
		if (a.y < y0) x += (y0 - a.y) * dxdy;
		for (int y = std::max (y0, (int) std::floor (a.y)); y < std::min (y1, (int) std::ceil (b.y)); y++) {
			float* fila = &_ac[(size_t) y * (w + 2)];
			float dy = std::min (y + 1.f, b.y) - std::max ((float) y, a.y);
			float xs = x + dxdy * dy, d = dy * dir;
			float l = std::clamp (std::min (x, xs), 0.f, (float) w), r = std::clamp (std::max (x, xs), 0.f, (float) w);
			x = xs;
			int i0 = (int) l, i1 = (int) std::ceil (r);
			if (i1 <= i0 + 1) {
				float m = (l + r) / 2 - i0;
				fila[i0] += d * (1 - m);
				fila[i0 + 1] += d * m;
				continue;
			}
			float k = 1 / (r - l), f0 = 1 - (l - i0), a0 = .5f * k * f0 * f0, f1 = r - i1 + 1, am = .5f * k * f1 * f1;
			fila[i0] += d * a0;
			if (i1 == i0 + 2) {
				fila[i0 + 1] += d * (1 - a0 - am);
			} else {
				float a1 = k * (1.5f - (l - i0));
				fila[i0 + 1] += d * (a1 - a0);
				for (int i = i0 + 2; i < i1 - 1; i++) fila[i] += d * k;
				fila[i1 - 1] += d * (1 - (a1 + (i1 - i0 - 3) * k) - am);
			}
			fila[i1] += d * am;
		}
	}
};

} // namespace ol
