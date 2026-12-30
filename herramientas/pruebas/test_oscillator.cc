/* OpenLogic - runs the sound of Test Oscillator alone: test_oscillator out.f32 13 values. The notes are those of the tests with Logic */
#include <cstdio>
#include <cstdlib>

#include "../../plugins/test-oscillator/engine.h"

int
main (int argc, char** argv)
{
	if (argc < 2 + TO::n_params) {
		return 2;
	}
	double p[TO::n_params];
	for (int i = 0; i < TO::n_params; ++i) {
		p[i] = atof (argv[2 + i]);
	}
	static double const notes[][2] = { { 0, 72 }, { 3, 72 }, { 6, 60 }, { 9, 48 }, { 12, 36 }, { 15, 48 }, { 15.5, 60 } };
	TO::Engine e (48000);
	e.set_params (p);
	FILE* f = fopen (argv[1], "wb");
	for (int i = 0; i < 1800; ++i) {
		for (auto const& n : notes) {
			if (n[0] * 100 == i) {
				e.note_on ((int) n[1]);
			}
		}
		float l[480], r[480];
		e.run (l, r, 480);
		for (int j = 0; j < 480; ++j) {
			fwrite (l + j, 4, 1, f);
			fwrite (r + j, 4, 1, f);
		}
	}
	fclose (f);
	return 0;
}
