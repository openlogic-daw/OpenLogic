/* OpenLogic - runs the sound of ES M alone: es_m out.f32 seconds "time on key velocity;..." 15 values */
#include <cstdio>
#include <cstdlib>
#include <cstring>

#include "../../plugins/es-m/engine.h"

int
main (int argc, char** argv)
{
	if (argc < 4 + ESM::n_params) {
		return 2;
	}
	double p[ESM::n_params];
	for (int i = 0; i < ESM::n_params; ++i) {
		p[i] = atof (argv[4 + i]);
	}
	struct Event { int64_t at; int on, key; double v; };
	std::vector<Event> ev;
	for (char* t = strtok (argv[3], ";"); t; t = strtok (0, ";")) {
		double at, v;
		Event  e;
		if (sscanf (t, "%lf %d %d %lf", &at, &e.on, &e.key, &v) == 4) {
			e.at = (int64_t) (at * 48000 + .5);
			e.v  = v;
			ev.push_back (e);
		}
	}
	ESM::Engine   e (48000);
	e.set_params (p);
	FILE*         f = fopen (argv[1], "wb");
	const int64_t end = (int64_t) (atof (argv[2]) * 48000);
	size_t        k = 0;
	int           size = 0;
	for (int64_t now = 0; now < end;) {
		for (; k < ev.size () && ev[k].at <= now; ++k) {
			ev[k].on ? e.note_on (ev[k].key, ev[k].v) : e.note_off (ev[k].key);
		}
		size      = (size * 7 + 61) % 509 + 1;
		int64_t n = size < end - now ? size : end - now;
		if (k < ev.size () && ev[k].at - now < n) {
			n = ev[k].at - now;
		}
		std::vector<float> l (n), r (n);
		e.run (l.data (), r.data (), n);
		fwrite (l.data (), 4, n, f);
		now += n;
	}
	fclose (f);
	return 0;
}
