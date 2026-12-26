/*
 * OpenLogic - the four reverbs
 *
 * This program is free software; you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation; either version 2 of the License, or
 * (at your option) any later version.
 */


#include "effect.h"
#include "ports.h"
#include "fft.h"
#include "tank.h"

namespace OpenLogic {

/* ---- SilverVerb ---- */

struct Silververb : Effect, SilververbPorts {
	Tank   _tank;
	Line   _pre[2];
	Biquad _low, _high;

	void start ()
	{
		_tank.start (_rate);
		_pre[0].size (int (ms (200)) + 8);
		_pre[1].size (int (ms (200)) + 8);
	}
	void set ()
	{
		_low.high_pass (p (LowCut) / _rate, .7071);
		_high.low_pass (p (HighCut) / _rate, .7071);
		const double size = p (Size) / 90, r = p (Reflectivity) / 100;
		/* the harder the walls the longer it lasts, more so in a big room */
		const double seconds = (.25 + 7 * r * r) * (.4 + size);
		_tank._late = p (Phase) / 360;
		_tank.set (size, seconds, 1, 200, .7, 6000, p (DensityTime) / 100, on (Modulation) ? 1.5 * p (Intensity) / 100 : 0, p (Rate));
	}
	void run (Frame& s)
	{
		_pre[0].put (s.l);
		_pre[1].put (s.r);
		const int t = int (ms (p (Predelay)));
		Frame     w = Frame (_high.run (_low.run (_pre[0].tap (t), 0), 0), _high.run (_low.run (_pre[1].tap (t), 1), 1));
		_tank.run (w, 0);
		s.l = s.l * p (Dry) / 100 + w.l * p (Wet) / 100;
		s.r = s.r * p (Dry) / 100 + w.r * p (Wet) / 100;
	}
};

/* ---- ChromaVerb ---- */

struct Chromaverb : Effect, ChromaverbPorts {
	enum { Echoes = 8 };

	Tank   _tank;
	Line   _pre[2];
	Pole   _air;
	Glide  _glide;
	double _near = 0;
	double _slow = 0;
	double _size = 1;

	void start ()
	{
		_tank.start (_rate);
		_pre[0].size (int (ms (700)));
		_pre[1].size (int (ms (700)));
	}
	/** The rooms, by what one expects of each name: size x, how much its low and
	 * its high part last, density x, ms that it moves, Hz, reflections, how
	 * slowly it begins */
	double room (int what) const
	{
		static const double rooms[14][8] = {
			{ .6, 1, 1, 1, .1, .3, 1, 0 },       /* Room */
			{ .75, 1, 1.1, 1.2, .1, .4, .6, 0 }, /* Chamber */
			{ 1.5, 1.2, .8, .9, .2, .3, .7, .2 }, /* Concert Hall */
			{ 1.2, 1.1, .8, .8, .15, .3, .9, .1 }, /* Theatre */
			{ 1.4, 1, 1.2, 1, .9, .7, .3, .3 },  /* Synth Hall */
			{ .9, .9, 1.4, .7, .5, .9, .6, 0 },  /* Digital */
			{ .8, 1.2, .45, 1, .1, .3, .6, 0 },  /* Dark Room */
			{ .5, 1, .9, 1.4, .1, .3, .8, 0 },   /* Dense Room */
			{ 1.1, 1, .9, 1.4, .4, .4, .1, .4 }, /* Smooth Space */
			{ 1.2, .8, 1.1, 1.1, .3, .5, .4, .1 }, /* Vocal Hall */
			{ 1.4, 1, 1, .6, .2, .3, 1.5, 0 },   /* Reflective Hall */
			{ 1, .7, 1.5, .4, 2.5, 1.7, .7, .3 }, /* Strange Room */
			{ 1.2, .6, 1.6, 1.1, .5, .6, .2, .3 }, /* Airy */
			{ 1.7, 1, 1, 1.3, .7, .3, 0, 1 },    /* Bloomy */
		};
		return rooms[choice (RoomType)][what];
	}
	void set ()
	{
		_size = room (0) * (.25 + 1.4 * p (Size) / 100);
		_slow = clamp (room (7) + p (Attack) / 100, 0, 1);
		_near = 1 - p (Distance) / 100;
		_air.set (9000 / _rate);
		_tank.set (_size, on (Freeze) ? -1 : p (Decay), room (1) * p (DampingLow) / 100, p (DampingLowFrequency), room (2) * p (DampingHigh) / 100, p (DampingHighFrequency),
		           lo (1, room (3) * (.3 + .7 * p (Density) / 100)), on (Freeze) ? 0 : room (4), room (5));
	}
	void run (Frame& s)
	{
		static const double times[] = { 5.3, 9.1, 13.7, 17.9, 23.3, 31.1, 41.9, 53.7 };
		static const double loud[]  = { .8, -.65, .6, .5, -.45, .4, -.33, .27 };
		_pre[0].put (s.l);
		_pre[1].put (s.r);
		const double t = _glide.run (ms (p (Predelay)) + 1, .001);
		double       l = 0, r = 0;
		for (int i = 0; i < Echoes; ++i) {
			const double d = t + ms (times[i]) * _size;
			l += _pre[i % 2].at (d) * loud[i];
			r += _pre[1 - i % 2].at (d * 1.03) * loud[i];
		}
		Frame w = Frame (_pre[0].at (t), _pre[1].at (t));
		if (on (Freeze)) {
			w.l = 0;
			w.r = 0;
		}
		_tank.run (w, _slow);
		const double e = _near * room (6) * .6, k = .55 + .45 * p (Distance) / 100;
		s.l = s.l * p (Dry) / 100 + (w.l * k + _air.low (l, 0) * e) * p (Wet) / 100;
		s.r = s.r * p (Dry) / 100 + (w.r * k + _air.low (r, 1) * e) * p (Wet) / 100;
	}
};

/* ---- with an impulse response ---- */

/** Convolves both channels with a room that it makes itself: noise that changes
 * its level and its tone as time goes by. The room is in blocks; when a control
 * moves they are made again one by one, and the products of each block are done
 * while the next one comes, so that no cycle of the engine has all the work */
struct Space : Effect {
	enum { Block = 1024 };

	Fft                              _fft;
	std::vector<double>              _re, _im, _yr, _yi, _sr, _si;
	std::vector<double>              _back[2];
	std::vector<std::vector<double> > _hr[2], _hi[2], _xr[2], _xi[2];
	std::vector<double>              _noise;
	Line                             _dry[2];
	Pole                             _split, _dark, _dark2;
	int                              _parts = 0;
	int                              _used = 0;
	int                              _pos = 0;
	int                              _head = 0;
	int                              _next = 0;
	int                              _done = 1;
	bool                             _ready = false;

	/** seconds of the longest room */
	virtual double longest () const { return 1; }
	virtual double length () const { return 1; }
	/** level at a moment, 0 to 1 */
	virtual double level (double) const { return 1; }
	/** part of the noise that sounds, 0 to 1 */
	virtual double grains (double) const { return 1; }
	/** highest Hz at a moment */
	virtual double tone (double) const { return 20000; }
	virtual double border () const { return 700; }
	virtual double spread_low () const { return 1; }
	virtual double spread_high () const { return 1; }
	virtual double level_low () const { return 1; }

	void start ()
	{
		Dice dice;
		_fft.size (2 * Block);
		_re.assign (2 * Block, 0);
		_im.assign (2 * Block, 0);
		_sr.assign (2 * Block, 0);
		_si.assign (2 * Block, 0);
		_yr.assign (Block + 1, 0);
		_yi.assign (Block + 1, 0);
		_noise.assign (131071, 0);
		for (int i = 0; i < 131071; ++i) {
			_noise[i] = dice.both ();
		}
		_parts = int (longest () * _rate / Block) + 1;
		for (int c = 0; c < 2; ++c) {
			_back[c].assign (2 * Block, 0);
			_hr[c].assign (_parts, _yr);
			_hi[c].assign (_parts, _yr);
			_xr[c].assign (_parts, _yr);
			_xi[c].assign (_parts, _yr);
			_dry[c].size (Block + int (ms (200)) + 8);
		}
		_latency = Block;
		_ready   = false;
	}
	void set ()
	{
		_split.set (border () / _rate);
		if (!_ready) {
			_ready = true;
			_used  = int (lo (_parts, floor (length () * _rate / Block) + 1));
			for (int i = 0; i < _used; ++i) {
				make (i);
			}
		}
		_next = 0;
	}
	/** the noise at any moment, always the same one */
	double noise (int i, int c) const { return _noise[(i + c * 50021) % 131071] + _noise[(i + c * 30011 + 40009) % 99991]; }
	/** a block of the room and its spectrum */
	void make (int part)
	{
		/* the filters need some time to begin */
		const int    from = part * Block, before = part ? 256 : 0;
		const double t = from / _rate, wide_low = spread_low (), wide_high = spread_high (), low = level_low (), loud = 3.2 / sqrt (length () * _rate);
		_split._y[0] = 0;
		_split._y[1] = 0;
		_dark        = Pole ();
		_dark2       = Pole ();
		_dark.set (tone (t) / _rate);
		_dark2.set (tone (t) / _rate);
		for (int i = 0; i < 2 * Block; ++i) {
			_re[i] = 0;
			_im[i] = 0;
		}
		for (int i = -before; i < Block; ++i) {
			const int    k = from + i;
			const double now = k / _rate, much = grains (now);
			double       a = noise (k, 0), b = noise (k, 1);
			if (much < 1 && fabs (_noise[(k * 7 + 13) % 131071]) > much) {
				a = 0;
				b = 0;
			}
			const double m = (a + b) / 2, d = (a - b) / 2, u = _split.low (m, 0), v = _split.low (d, 1);
			/* the same energy for any spread */
			const double x = u * low, y = v * low * wide_low, z = m - u, w = (d - v) * wide_high;
			const double l = _dark2.low (_dark.low (x + y + z + w, 0), 0), r = _dark2.low (_dark.low (x - y + z - w, 1), 1);
			if (i >= 0) {
				const double g = level (now) * loud / sqrt (hi (.05, much));
				_re[i] = l * g;
				_im[i] = r * g;
			}
		}
		_fft.run (_re, _im, -1);
		split (_hr, _hi, part);
	}
	/** the spectra of the two channels, out of the one of both */
	void split (std::vector<std::vector<double> >* re, std::vector<std::vector<double> >* im, int part)
	{
		const int n = 2 * Block;
		for (int i = 0; i <= Block; ++i) {
			const int k = (n - i) % n;
			re[0][part][i] = (_re[i] + _re[k]) / 2;
			im[0][part][i] = (_im[i] - _im[k]) / 2;
			re[1][part][i] = (_im[i] + _im[k]) / 2;
			im[1][part][i] = (_re[k] - _re[i]) / 2;
		}
	}
	/** a block of the room again, if a control has moved */
	void again ()
	{
		const int want = int (lo (_parts, floor (length () * _rate / Block) + 1));
		if (_next < want) {
			make (_next);
			_next += 1;
			_used = int (hi (_used, _next));
		}
		if (_next >= want) {
			_used = want;
		}
	}
	/** both products go in one spectrum: left + i right */
	void add (int at, int k)
	{
		const std::vector<double>& ar = _xr[0][at];
		const std::vector<double>& ai = _xi[0][at];
		const std::vector<double>& br = _xr[1][at];
		const std::vector<double>& bi = _xi[1][at];
		const std::vector<double>& cr = _hr[0][k];
		const std::vector<double>& ci = _hi[0][k];
		const std::vector<double>& dr = _hr[1][k];
		const std::vector<double>& di = _hi[1][k];
		for (int i = 0; i <= Block; ++i) {
			const double lr = ar[i] * cr[i] - ai[i] * ci[i], li = ar[i] * ci[i] + ai[i] * cr[i];
			const double rr = br[i] * dr[i] - bi[i] * di[i], ri = br[i] * di[i] + bi[i] * dr[i];
			_sr[i] += lr - ri;
			_si[i] += li + rr;
			if (i > 0 && i < Block) {
				_sr[2 * Block - i] += lr + ri;
				_si[2 * Block - i] += rr - li;
			}
		}
	}
	/** @param s goes in; comes out the room alone, a block later */
	void convolve (Frame& s)
	{
		_yr[_pos] = s.l;
		_yi[_pos] = s.r;
		s.l       = _back[0][_pos];
		s.r       = _back[1][_pos];
		_pos += 1;
		if (_pos % 256 == 128) {
			again ();
		}
		/* what came before this block */
		while (_done < _used && _done * Block <= _pos * _used) {
			add ((_head + _done - 1) % _parts, _done);
			++_done;
		}
		if (_pos < Block) {
			return;
		}
		/* and this block */
		for (int i = 0; i < Block; ++i) {
			_re[i]         = _yr[i];
			_im[i]         = _yi[i];
			_re[i + Block] = 0;
			_im[i + Block] = 0;
		}
		_fft.run (_re, _im, -1);
		_head = (_head + _parts - 1) % _parts;
		split (_xr, _xi, _head);
		add (_head, 0);
		_fft.run (_sr, _si, 1);
		for (int i = 0; i < Block; ++i) {
			_back[0][i]         = _back[0][i + Block] + _sr[i];
			_back[1][i]         = _back[1][i + Block] + _si[i];
			_back[0][i + Block] = _sr[i + Block];
			_back[1][i + Block] = _si[i + Block];
		}
		for (int i = 0; i < 2 * Block; ++i) {
			_sr[i] = 0;
			_si[i] = 0;
		}
		_pos  = 0;
		_done = 1;
	}
};

/* ---- EnVerb ---- */

/** The envelope of the room is drawn like that of a synthesizer */
struct Enverb : Space, EnverbPorts {
	double longest () const { return 6.5; }
	double length () const { return (p (Predelay) + p (Attack) + p (Decay) + p (Hold) + p (Release) * 1.5) / 1000 + .01; }
	double level (double t) const
	{
		double       x = t * 1000 - p (Predelay);
		const double s = p (Sustain) / 100;
		if (x < 0) {
			return 0;
		}
		if (x < p (Attack)) {
			return x / p (Attack);
		}
		x -= p (Attack);
		if (x < p (Decay)) {
			return blend (1, s, x / p (Decay));
		}
		x -= p (Decay);
		if (x < p (Hold)) {
			return s;
		}
		x -= p (Hold);
		/* 60 dB in the time of the release */
		return s * exp (-6.9 * x / p (Release));
	}
	double grains (double) const { return hi (.005, pow (p (Density) / 100, 3)); }
	double tone (double) const { return p (HighCut); }
	double border () const { return p (Crossover); }
	double spread_low () const { return p (Spread) / 100; }
	double spread_high () const { return p (Spread) / 100; }
	double level_low () const { return from_db (p (LowFreqLevel)); }
	void run (Frame& s)
	{
		_dry[0].put (s.l);
		_dry[1].put (s.r);
		convolve (s);
		const int d = Block + int (ms (p (DrySignalDelay)));
		s.l = _dry[0].tap (d) * p (Dry) / 100 + s.l * p (Wet) / 100;
		s.r = _dry[1].tap (d) * p (Dry) / 100 + s.r * p (Wet) / 100;
	}
};

/* ---- Space Designer ---- */

/** Only its synthesized rooms: it does not read recorded ones yet */
struct SpaceDesigner : Space, SpaceDesignerPorts {
	double longest () const { return 8.6; }
	double length () const { return p (Predelay) / 1000 + p (Length); }
	/** 0 at the beginning of the room, 1 at its end */
	double part (double t) const
	{
		const double x = clamp ((t - p (Predelay) / 1000) / p (Length), 0, 1);
		return on (Reverse) ? 1 - x : x;
	}
	double level (double t) const
	{
		if (t < p (Predelay) / 1000) {
			return 0;
		}
		const double x = part (t) * p (Length), a = lo (p (Attack), p (Length) * .9), end = p (EndLevel) / 100;
		if (x < a) {
			return blend (p (InitLevel) / 100, 1, x / a);
		}
		const double y = clamp ((x - a) / hi (.001, lo (p (Decay), p (Length) - a)), 0, 1);
		return choice (Envelope) ? end + (1 - end) * (exp (-6.9 * y) - .001 * y) : blend (1, end, y);
	}
	double grains (double t) const { return hi (.002, pow (blend (p (DensityStart), p (DensityEnd), part (t)) / 100, 3)); }
	double tone (double t) const { return on (Filter) ? p (FilterStart) * pow (p (FilterEnd) / p (FilterStart), part (t)) : 20000; }
	double border () const { return p (XOver); }
	double spread_low () const { return p (LoSpread) / 100; }
	double spread_high () const { return p (HiSpread) / 100; }
	void run (Frame& s)
	{
		_dry[0].put (s.l);
		_dry[1].put (s.r);
		convolve (s);
		const double d = p (Dry) < -59.9 ? 0 : from_db (p (Dry)), w = p (Wet) < -59.9 ? 0 : from_db (p (Wet));
		s.l = _dry[0].tap (Block) * d + s.l * w;
		s.r = _dry[1].tap (Block) * d + s.r * w;
	}
};

void
add_reverb (std::vector<Kind>& l)
{
	l.push_back (kind<Silververb> ());
	l.push_back (kind<Chromaverb> ());
	l.push_back (kind<Enverb> ());
	l.push_back (kind<SpaceDesigner> ());
}

} // namespace OpenLogic
