/* OpenLogic - runs the engine of Quick Sampler without OpenLogic.
 *
 *   quick_sampler in.f32 rate out.f32 seconds "0 144 60 100;0.5 128 60 0" name=value ...
 *
 * The files are mono, of 32 bit floats. It writes at 48000, left and right by turns,
 * in blocks of odd sizes, so that a fault at their edges is heard. */
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <string>

#include "../../ardour/libs/plugins/a-quicksampler.lv2/engine.h"

int
main (int argc, char** argv)
{
	if (argc < 6) {
		return 2;
	}
	std::map<std::string, int> by;
#define QS(symbol, name, lo, hi, def, kind) by[#symbol] = QuickSampler::P_##symbol;
	QS_PARAMS
#undef QS
	float p[QuickSampler::n_params];
	memcpy (p, QuickSampler::defaults, sizeof (p));
	for (int i = 6; i < argc; ++i) {
		const std::string a = argv[i];
		const size_t      e = a.find ('=');
		if (e == std::string::npos || !by.count (a.substr (0, e))) {
			fprintf (stderr, "what is %s?\n", argv[i]);
			return 2;
		}
		p[by[a.substr (0, e)]] = atof (a.c_str () + e + 1);
	}
	QuickSampler::Sample s;
	s.rate  = atof (argv[2]);
	FILE* f = fopen (argv[1], "rb");
	float x;
	while (f && fread (&x, 4, 1, f) == 1) {
		s.channel[0].push_back (x);
	}
	f = fopen (argv[3], "wb");
	const double         rate = 48000;
	QuickSampler::Engine e (rate);
	e.set_params (p);
	e.set_sample (&s);
	struct Event { int64_t at; uint8_t d[3]; };
	std::vector<Event> ev;
	for (char* t = strtok (argv[5], ";"); t; t = strtok (0, ";")) {
		double at;
		int    a, b, c;
		if (sscanf (t, "%lf %d %d %d", &at, &a, &b, &c) == 4) {
			ev.push_back ({ llrint (at * rate), { (uint8_t) a, (uint8_t) b, (uint8_t) c } });
		}
	}
	const int64_t end = atof (argv[4]) * rate;
	int64_t       now = 0;
	size_t        k = 0;
	int           size = 0;
	while (now < end) {
		while (k < ev.size () && ev[k].at <= now) {
			e.midi (ev[k++].d, 3);
		}
		size            = (size * 7 + 61) % 509 + 1;
		int64_t n = std::min<int64_t> (size, end - now);
		if (k < ev.size ()) {
			n = std::min (n, ev[k].at - now);
		}
		std::vector<float> l (n), r (n);
		e.run (l.data (), r.data (), n);
		for (int64_t i = 0; i < n; ++i) {
			fwrite (&l[i], 4, 1, f);
			fwrite (&r[i], 4, 1, f);
		}
		now += n;
	}
	fclose (f);
	return 0;
}
