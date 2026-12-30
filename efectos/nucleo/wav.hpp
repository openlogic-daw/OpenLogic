// Lee un WAV de 16, 24 o 32 bits, entero o de coma flotante, a dos canales.
#pragma once
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <vector>

namespace ol {

inline bool leer_wav (FILE* f, std::vector<float> v[2], int& sr)
{
	if (!f) return false;
	char id[4];
	uint32_t n;
	uint8_t c[40] = {};
	bool bien = false;
	if (fread (id, 1, 4, f) == 4 && !memcmp (id, "RIFF", 4)) fseek (f, 12, SEEK_SET); else { fclose (f); return false; }
	while (fread (id, 1, 4, f) == 4 && fread (&n, 4, 1, f) == 1) {
		const uint32_t salta = n + (n & 1);
		if (!memcmp (id, "fmt ", 4)) {
			const uint32_t k = n < sizeof c ? n : (uint32_t) sizeof c;
			if (fread (c, 1, k, f) != k) break;
			fseek (f, (long) (salta - k), SEEK_CUR);
			continue;
		}
		if (memcmp (id, "data", 4)) { fseek (f, (long) salta, SEEK_CUR); continue; }
		int tipo = c[0] | c[1] << 8;
		const int canales = c[2] | c[3] << 8, bits = c[14] | c[15] << 8, b = bits / 8;
		memcpy (&sr, c + 4, 4);
		if (tipo == 0xfffe) tipo = c[24] | c[25] << 8;
		if (canales < 1 || sr < 8000 || !((tipo == 1 && (b == 2 || b == 3 || b == 4)) || (tipo == 3 && b == 4))) break;
		std::vector<uint8_t> m ((size_t) canales * b * 4096);
		for (size_t queda = n; queda;) {
			const size_t k = fread (m.data (), 1, queda < m.size () ? queda : m.size (), f) / (canales * b);
			if (!k) break;
			for (size_t i = 0; i < k; i++) for (int h = 0; h < 2; h++) {
				const uint8_t* p = &m[(i * canales + (canales > 1 ? h : 0)) * b];
				float x;
				if (tipo == 3) memcpy (&x, p, 4);
				else { int32_t y = 0; memcpy ((uint8_t*) &y + 4 - b, p, b); x = y / 2147483648.f; }
				v[h].push_back (x);
			}
			queda -= k * canales * b;
		}
		bien = !v[0].empty ();
		break;
	}
	fclose (f);
	return bien;
}

} // namespace ol
