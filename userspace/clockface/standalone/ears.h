/*
 * ears.h - takes the song apart, for the wild faces. Built on what sound.h has already read; plays and opens nothing.
 *
 *   where     32 bands, each for the left and the right, the middle and the sides, and where between them it sits
 *   when      kick, snare and hat apart from each other; the tempo; the moment everything comes back in (a drop)
 *   what      the chord as a color, how bright and how wide the mix is, three bands of the waveform
 *
 * Every band is measured against its own recent past, so a dense, loud master moves as much as a sparse one.
 * While nothing plays the same numbers drift slowly with the wind, so a face needs no second way to move.
 */
#pragma once
#include "sound.h"
#define EA_N 32	    /* bands, 40 Hz .. 15 kHz */
#define EA_PAST 256 /* hops, 2.7 s */
#define EA_ONS 512  /* hops, 5.5 s */
static struct {
	float l[EA_N], r[EA_N], mid[EA_N], side[EA_N]; /* 0..1 */
	float pan[EA_N];			       /* -1 left .. 1 right */
	float low, mids, high;			       /* 0..1, quick */
	float left, right;			       /* how loud each side is */
	float kick, snare, hat;			       /* 1 when struck, then dies away */
	unsigned kicks, snares, hats, drops;
	float drop;   /* 1 when the bass returns after a break, gone after some 3 s */
	float lull;   /* 0..1, how much of a break this is */
	float width;  /* 0 mono .. 1 wide */
	float bright; /* 0 dull .. 1 brilliant */
	float hue;    /* 0..1, turns with the chords along the circle of fifths */
	float chroma[12]; /* C, C#, .. how much of each */
	int key;	  /* the strongest of them, -1 when there is none */
	float bpm, beat;  /* tempo, 0 when unsure, and 0..1 how far into the beat */
	float wave[3][2][SN_WAVE]; /* bass, middle, treble: what both sides share, and what they do not. -1..1 */
	float past[EA_PAST][EA_N][2]; /* l and r of the hops before: past[(snd.hop - k) & 255] */
	float bin[SN_FFT / 2][2];     /* left and right power, 23 Hz apart */
	float bin_top;		      /* what counts as loud there, in dB */
} ear = {.key = -1};
static struct {
	long long done, struck[3];
	float lp[4], hp[4], ref[3], e[3][2], flux[3], top[EA_N], mean[EA_N], all, slow, fast, gain[3], turn[2];
	float ons[EA_ONS], period, off;
	unsigned hop, seen;
	float calm;
} ea;

static void ear_hop(long long at)
{
	float sum[3] = {0};
	for (int i = 0; i < SN_HOP; i++) {
		float v = sn.in[(at + i) & 8191];
		ea.lp[0] += (v - ea.lp[0]) * .0155f; /* 120 Hz, twice */
		ea.lp[1] += (ea.lp[0] - ea.lp[1]) * .0155f;
		ea.hp[0] += (v - ea.hp[0]) * .18f; /* 1.5 kHz .. 5 kHz */
		float m = v - ea.hp[0];
		ea.hp[1] += (m - ea.hp[1]) * .48f;
		ea.hp[2] += (v - ea.hp[2]) * .65f; /* above 8 kHz, twice */
		float h = v - ea.hp[2];
		ea.hp[3] += (h - ea.hp[3]) * .65f;
		h -= ea.hp[3];
		sum[0] += ea.lp[1] * ea.lp[1];
		sum[1] += ea.hp[1] * ea.hp[1];
		sum[2] += h * h;
	}
	static const float least[3] = {.40f, .42f, .10f}, gap[3] = {.15f, .15f, .08f}, share[3] = {1, .7f, .25f};
	float onset = 0;
	for (int k = 0; k < 3; k++) {
		float a = sqrtf(sum[k] / SN_HOP);
		ea.ref[k] = fmaxf(fmaxf(ea.ref[k] * .9985f, a), k ? .0012f : .003f);
		float q = a / ea.ref[k], e = logf(1 + 30 * q), rise = fmaxf(0, e - fminf(ea.e[k][0], ea.e[k][1]));
		if (rise > .32f + 2.2f * ea.flux[k] && q > least[k] && at - ea.struck[k] > gap[k] * SN_RATE) {
			ea.struck[k] = at;
			++*(k == 0 ? &ear.kicks : k == 1 ? &ear.snares : &ear.hats);
			if (!k && ear.lull > .55f) {
				ear.drops++;
				ear.drop = 1;
				ea.calm = 0;
			}
		}
		ea.flux[k] += (rise - ea.flux[k]) * .02f;
		ea.e[k][1] = ea.e[k][0];
		ea.e[k][0] = e;
		onset += rise * share[k];
		if (!k) { /* a break: hardly any bass for a while, in a song that has some */
			ea.fast = fmaxf(q, ea.fast * .985f);
			ea.slow += (q - ea.slow) * .001f;
			ea.calm = ea.fast < .30f ? ea.calm + SN_HOP / (float)SN_RATE : fmaxf(ea.calm - .1f, 0);
		}
	}
	ea.ons[ea.hop++ % EA_ONS] = onset;
}
/* Which spacing of strikes repeats best, and where in it we are */
static void ear_tempo(void)
{
	float x[EA_ONS], mean = 0, best = 0, zero = 1e-6f, score[100] = {0};
	for (int i = 0; i < EA_ONS; i++)
		mean += (x[i] = ea.ons[(ea.hop + i) % EA_ONS]) / EA_ONS;
	for (int i = 0; i < EA_ONS; i++) {
		x[i] -= mean;
		zero += x[i] * x[i];
	}
	int at = 0;
	for (int lag = 29; lag < 99; lag++) {
		float a = 0, b = 0;
		for (int i = 0; i + lag < EA_ONS; i++)
			a += x[i] * x[i + lag];
		for (int i = 0; i + lag * 2 < EA_ONS; i++)
			b += x[i] * x[i + lag * 2];
		float far = log2f(lag / 45.f); /* 125 a minute is the most likely */
		score[lag] = (a / (EA_ONS - lag) + b / (EA_ONS - lag * 2)) * EA_ONS / zero * expf(-far * far * 1.1f);
		if (lag > 29 && lag < 98 && score[lag] > best) {
			best = score[lag];
			at = lag;
		}
	}
	if (best < .22f) {
		ear.bpm = 0;
		return;
	}
	float l = score[at - 1], m = score[at], r = score[at + 1] ? score[at + 1] : l, period = at + .5f * (l - r) / fminf(l - 2 * m + r, -1e-4f);
	period = clampf(period, at - 1, at + 1);
	ea.period = fabsf(period - ea.period) < 1.5f ? mixf(ea.period, period, .3f) : period;
	ear.bpm = 60 * SN_RATE / (float)SN_HOP / ea.period;
	float bin[32] = {0}, top = -1;
	for (int i = 0; i < EA_ONS; i++) {
		float q = fmod((ea.hop + (double)i) / ea.period + 64 - EA_ONS / ea.period, 1); /* never below 0: a period is 28 hops or more */
		bin[(int)(q * 32) & 31] += x[i];
	}
	for (int i = 0; i < 32; i++)
		if (bin[i] > top) {
			top = bin[i];
			ea.off = (i + .5f) / 32;
		}
}
static void ear_bands(long long now, float dt)
{
	static float x[SN_FFT][2];
	for (int i = 0; i < SN_FFT; i++) {
		long long at = (now - SN_FFT / 2 + i) & 8191;
		x[i][0] = sn.in[at] * snd_hann[i];
		x[i][1] = sn.side[at] * snd_hann[i];
	}
	snd_fft(x);
	static float midp[SN_FFT / 2], sidep[SN_FFT / 2];
	for (int i = 1; i < SN_FFT / 2; i++) {
		float *a = x[i], *b = x[SN_FFT - i], mr = a[0] + b[0], mi = a[1] - b[1], sr = a[1] + b[1], si = b[0] - a[0];
		midp[i] = mr * mr + mi * mi;
		sidep[i] = sr * sr + si * si;
		ear.bin[i][0] = (mr + sr) * (mr + sr) + (mi + si) * (mi + si);
		ear.bin[i][1] = (mr - sr) * (mr - sr) + (mi - si) * (mi - si);
	}
	float loud[EA_N][5], most = -99, num = 0, den = 1e-6f, wide = 0, all = 1e-6f;
	for (int k = 0; k < EA_N; k++) {
		float f0 = 40 * powf(375, k / (float)EA_N), f1 = 40 * powf(375, (k + 1.f) / EA_N), a = f0 * SN_FFT / SN_RATE, b = f1 * SN_FFT / SN_RATE, s[4] = {0};
		if (b - a < 1)
			b = a + 1;
		for (int i = a; i <= (int)b; i++) {
			float part = fminf(b, i + 1) - fmaxf(a, i);
			int n = LV_MAX(i, 1);
			s[0] += ear.bin[n][0] * part;
			s[1] += ear.bin[n][1] * part;
			s[2] += midp[n] * part;
			s[3] += sidep[n] * part;
		}
		float pan = (sqrtf(s[1]) - sqrtf(s[0])) / (sqrtf(s[1]) + sqrtf(s[0]) + 1e-4f), tilt = f0 / 40;
		ear.pan[k] += (pan - ear.pan[k]) * fminf(dt * 14, 1);
		for (int j = 0; j < 4; j++)
			loud[k][j] = 10 * log10f(s[j] * tilt + 1e-9f);
		loud[k][4] = fmaxf(loud[k][0], loud[k][1]);
		most = fmaxf(most, loud[k][4]);
		float w = sqrtf((s[0] + s[1]) * tilt);
		num += w * k;
		den += w;
		wide += sqrtf(s[3] * tilt);
		all += sqrtf(s[2] * tilt) + sqrtf(s[3] * tilt);
	}
	ea.all = fmaxf(fmaxf(ea.all - 2 * dt, most), 4);
	ear.bin_top = ea.all;
	ear.bright += (clampf(num / den / (EA_N - 1) * 1.6f - .3f, 0, 1) - ear.bright) * fminf(dt * 8, 1);
	ear.width += (clampf(wide / all * 2.2f, 0, 1) - ear.width) * fminf(dt * 6, 1);
	for (int k = 0; k < EA_N; k++) {
		ea.top[k] = fmaxf(fmaxf(ea.top[k] - 2.5f * dt, loud[k][4]), ea.all - 26); /* each band has its own idea of loud */
		float *out[4] = {ear.l, ear.r, ear.mid, ear.side}, now_ = clampf(1 + (loud[k][4] - ea.top[k]) / 26, 0, 1);
		ea.mean[k] += (now_ - ea.mean[k]) * fminf(dt * 1.6f, 1);
		for (int j = 0; j < 4; j++) {
			float v = clampf(1 + (loud[k][j] - ea.top[k] - (j == 2 ? 0 : 0)) / 26, 0, 1);
			v = clampf(.62f * v * v + 1.3f * fmaxf(v - ea.mean[k], 0) + .12f * v, 0, 1); /* what changes counts most */
			float *p = &out[j][k];
			*p = v > *p ? mixf(*p, v, .85f) : fmaxf(v, *p * expf(-dt * 7));
		}
	}
}
static void ear_waves(long long now)
{
	float gain = .9f / fmaxf(sn.ref * 2.2f, .01f), lp[2][4] = {{0}}, most[3] = {0};
	for (int i = -1024; i < SN_WAVE * 2; i++) {
		int at = (now - 512 + i) & 8191;
		float in[2] = {sn.in[at], sn.side[at]};
		for (int s = 0; s < 2; s++) {
			float *z = lp[s], v = in[s];
			z[0] += (v - z[0]) * .026f; /* 200 Hz */
			z[1] += (z[0] - z[1]) * .026f;
			z[2] += (v - z[2]) * .28f; /* 2.5 kHz */
			z[3] += (z[2] - z[3]) * .28f;
			if (i >= 0 && !(i & 1)) {
				float part[3] = {z[1], z[3] - z[1], v - z[3]};
				for (int b = 0; b < 3; b++) {
					ear.wave[b][s][i / 2] = part[b];
					most[b] = fmaxf(most[b], fabsf(part[b]));
				}
			}
		}
	}
	for (int b = 0; b < 3; b++) { /* treble is much weaker than bass: show both */
		ea.gain[b] = fmaxf(fmaxf(ea.gain[b] * .99f, most[b]), .25f / gain);
		for (int s = 0; s < 2; s++)
			for (int i = 0; i < SN_WAVE; i++)
				ear.wave[b][s][i] = clampf(ear.wave[b][s][i] / ea.gain[b], -1, 1);
	}
}
/* Once per animation frame, right after snd_tick(). t: seconds, wind: km/h, for the time without music */
static void ear_tick(float dt, float t, float wind)
{
	if (dt <= 0)
		return;
	float fall[3] = {6.5f, 8, 13}, *hit[3] = {&ear.kick, &ear.snare, &ear.hat};
	bool heard = sn.next && sn.quiet < .05f;
	ear.drop = ear.drop < .01f ? 0 : ear.drop * expf(-dt * 1.1f);
	if (sn.next) {
		long long now = sn.done + (long long)(snd.ago * SN_HOP);
		if (ea.done > sn.done) /* a new stream counts from the start again */
			for (int k = 0; k < 3; k++)
				ea.struck[k] = sn.done - SN_RATE * 10;
		if (ea.done > sn.done || sn.done - ea.done > 6 * SN_HOP)
			ea.done = sn.done;
		for (; ea.done < sn.done; ea.done += SN_HOP)
			ear_hop(ea.done);
		for (int k = 0; k < 3; k++) {
			float ago = (now - ea.struck[k]) / (float)SN_RATE;
			*hit[k] = ago >= 0 && ago < 2 ? expf(-ago * fall[k]) : 0;
		}
		if (heard) {
			ear_bands(now, dt);
			ear_waves(now);
		}
		if (ea.hop - ea.seen > 46) {
			ea.seen = ea.hop;
			ear_tempo();
		}
		ear.beat = ear.bpm > 0 ? fmod((ea.hop + (double)snd.ago) / ea.period - ea.off + 1, 1) : 0;
	}
	if (!heard) {
		float fade = expf(-dt * 5);
		for (int k = 0; k < EA_N; k++) {
			ear.l[k] *= fade;
			ear.r[k] *= fade;
			ear.mid[k] *= fade;
			ear.side[k] *= fade;
		}
		for (int k = 0; k < 3; k++) {
			*hit[k] *= fade;
			for (int i = 0; i < SN_WAVE; i++) {
				ear.wave[k][0][i] *= fade;
				ear.wave[k][1][i] *= fade;
			}
		}
		if (!snd.on)
			ear.bpm = ea.calm = 0;
	}
	ear.lull = snd.on ? smooth(.5f, 1.3f, ea.calm) : 0;
	/* the chord: fifths lie next to each other on the circle, so related chords have related colors */
	float x = 0, y = 0, most = .12f;
	ear.key = -1;
	for (int k = 0; k < 12; k++) {
		float v = 0;
		for (int n = k; n < SN_NOTES; n += 12)
			v += snd.note[n];
		ear.chroma[k] += (v - ear.chroma[k]) * fminf(dt * 5, 1);
		x += ear.chroma[k] * cosf(k * 7 * (float)M_PI / 6);
		y += ear.chroma[k] * sinf(k * 7 * (float)M_PI / 6);
		if (ear.chroma[k] > most) {
			most = ear.chroma[k];
			ear.key = k;
		}
	}
	float len = hypotf(x, y), k = fminf(dt * 2.2f, 1), slow = t * .05f;
	if (len < .05f || snd.live < .3f)
		x = cosf(slow), y = sinf(slow), len = 1, k *= .3f;
	ea.turn[0] += (x / len - ea.turn[0]) * k;
	ea.turn[1] += (y / len - ea.turn[1]) * k;
	ear.hue = atan2f(ea.turn[1], ea.turn[0]) / (2 * (float)M_PI) + .5f;
	if (snd.live < 1) /* without music: a slow breeze through the bands */
		for (int k = 0; k < EA_N; k++) {
			float a = (.10f + .004f * fminf(wind, 60) + .34f * vnoise(k * .22f - t * .35f, t * .23f)) * (1 - snd.live), b = (.10f + .004f * fminf(wind, 60) + .34f * vnoise(k * .22f + 40 + t * .31f, t * .21f)) * (1 - snd.live);
			ear.l[k] = fmaxf(ear.l[k], a);
			ear.r[k] = fmaxf(ear.r[k], b);
			ear.mid[k] = fmaxf(ear.mid[k], (a + b) / 2);
			ear.side[k] = fmaxf(ear.side[k], fabsf(a - b));
		}
	float part[3] = {0}, both[2] = {0};
	for (int k = 0; k < EA_N; k++) {
		float v = fmaxf(ear.l[k], ear.r[k]);
		part[k < 8 ? 0 : k < 22 ? 1 : 2] += v / (k < 8 ? 8 : k < 22 ? 14 : 10);
		both[0] += ear.l[k] / EA_N;
		both[1] += ear.r[k] / EA_N;
	}
	float *to[5] = {&ear.low, &ear.mids, &ear.high, &ear.left, &ear.right}, want[5] = {part[0] * 1.3f, part[1] * 1.4f, part[2] * 1.4f, both[0] * 1.5f, both[1] * 1.5f};
	for (int i = 0; i < 5; i++) {
		float v = fminf(want[i], 1);
		*to[i] += (v - *to[i]) * fminf(dt * (v > *to[i] ? 40 : 9), 1);
	}
	static unsigned last;
	for (last = snd.hop - last > 12 ? snd.hop - 1 : last; last != snd.hop;) {
		last++;
		for (int k = 0; k < EA_N; k++) {
			ear.past[last % EA_PAST][k][0] = ear.l[k];
			ear.past[last % EA_PAST][k][1] = ear.r[k];
		}
	}
}
/* The band at 0 (low) .. 1 (high) of one side: 0 left, 1 right */
static float ear_side(float q, int s)
{
	const float *v = s ? ear.r : ear.l;
	float at = clampf(q, 0, 1) * (EA_N - 1.001f);
	int i = at;
	return mixf(v[i], v[i + 1], at - i);
}
static float ear_past(float q, int s, float hops)
{
	float at = clampf(q, 0, 1) * (EA_N - 1.001f), h = clampf(hops, 0, EA_PAST - 3), f = h - (int)h, a = at - (int)at;
	const float (*v)[2] = ear.past[(snd.hop - (int)h) % EA_PAST], (*w)[2] = ear.past[(snd.hop - (int)h - 1) % EA_PAST];
	int i = at;
	return mixf(mixf(v[i][s], v[i + 1][s], a), mixf(w[i][s], w[i + 1][s], a), f);
}
