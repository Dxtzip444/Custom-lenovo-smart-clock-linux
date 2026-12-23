/*
 * sound.h - what the speaker is playing right now, for faces that move with it.
 *
 * Spotify (both players), alarms and Bluetooth all end up in one place: the ring buffer that ALSA's dmix
 * shares between them. snd_tap() reads the samples the speaker is about to play straight from that buffer,
 * so a face follows the real sound, whatever made it. The microphones are never opened.
 *
 * It must never get in the way of an alarm:
 *   - O_APPEND only joins a stream that somebody else is playing. It cannot open, start or configure the
 *     speaker, and fails when nothing plays.
 *   - A stream that is still joined when its last player leaves would keep the speaker busy for the next
 *     one. So every look joins, copies a few milliseconds and leaves again, all within a fraction of a
 *     millisecond, instead of staying connected.
 *   - The buffer is mapped read-only.
 *
 * dmix clears what has been played, but holds up to half a second that is still to come. Reading ahead makes
 * up for the time a frame needs to reach the glass.
 */
#pragma once
#include "paint.h"
#include <fcntl.h>
#include <stdbool.h>
#include <stdio.h>
#include <sys/ioctl.h>
#include <sys/mman.h>
#include <unistd.h>
#define SN_RATE 48000
#define SN_LOOK 4608 /* frames read ahead of the speaker, 96 ms */
#define SN_LAG 1300  /* drawing and scanning out a frame takes about this long */
#define SN_HOP 512   /* one step of the envelopes, 10.7 ms */
#define SN_BANDS 16  /* 45 Hz .. 14 kHz */
#define SN_NOTES 60  /* C2 .. B6 */
#define SN_WAVE 512
#define SN_PAST 256 /* hops */
#define SN_SPEC 160 /* the spectrum in detail, 32 Hz .. 16 kHz */
#define SN_HIST 1024 /* hops, 10.9 s */
#define SN_DOTS 512
#define SN_GATE 38   /* hops, 0.4 s */

/* Everything is 0..1 and follows the loudness of the song, so quiet music moves a face just as well. */
static struct {
	bool on;     /* something can be heard, with short gaps filled in */
	bool alarm;  /* and it is the alarm */
	float live;  /* the same as on, but eased: how awake the face should be */
	float level, bass;
	float band[SN_BANDS];
	float beat;	 /* 1 when a note or drum is struck, then dies away */
	float since;	 /* seconds since then, large when there was none */
	unsigned beats;	 /* how many there were */
	float wave[SN_WAVE]; /* -1..1, 21 ms of the waveform, held still by starting where it rises */
	float note[SN_NOTES];
	int top;		       /* the loudest note, -1 when there is none */
	float past[SN_PAST];	       /* bass of the last 2.7 s: past[(hop - k) & 255] is k hops ago */
	unsigned hop;
	/* For the faces that are measuring instruments */
	float ago;		       /* how long ago the last hop ended, in hops: makes scrolling smooth */
	float hist[SN_HIST][3];	       /* bass, middle and treble of each hop as amplitudes, hist[(hop - k) & 1023] */
	float spec[SN_SPEC];	       /* louder than the range's floor, 54 dB below its top */
	float sides[SN_HIST][2];       /* left and right of each hop, like hist */
	float dot[SN_DOTS][2];	       /* left and right of the last 11 ms, -1..1 */
	float phase;		       /* 1 mono .. 0 unrelated .. -1 out of phase */
	float lufs;		       /* loudness over 0.4 s as broadcasters measure it, before the volume control. -99 is silence */
} snd = {.since = 100, .top = -1, .phase = 1, .lufs = -99};

/*
 * Copy the frames from *next up to SN_LOOK ahead of the speaker into out, which has room for 2 * SN_LOOK
 * frames. *now is the frame playing at this moment. Returns how many were copied and moves *next, or -1
 * when the speaker is off.
 */
#ifndef SOUND_SOURCE
#include <sound/asound.h>
#define SND_DEV "/dev/snd/pcmC0D0p"
#define SND_INFO "/proc/asound/card0/pcm0p/sub0/hw_params"
static int snd_ring(void) /* frames in dmix's buffer, 0 when it is not what we can read */
{
	char line[80];
	int size = 0, good = 0;
	FILE *f = fopen(SND_INFO, "r");
	if (!f)
		return 0;
	while (fgets(line, sizeof line, f)) {
		good += !strcmp(line, "access: MMAP_INTERLEAVED\n") || !strcmp(line, "format: S16_LE\n") ||
			!strcmp(line, "channels: 2\n");
		sscanf(line, "buffer_size: %d", &size);
	}
	fclose(f);
	return good == 3 && size > SN_LOOK && size < 1 << 20 ? size : 0;
}
static int snd_tap(int16_t *out, long long *next, long long *now)
{
	static int ring;
	if (!ring && !(ring = snd_ring()))
		return -1;
	int fd = open(SND_DEV, O_RDWR | O_APPEND | O_NONBLOCK | O_CLOEXEC), n = -1;
	if (fd < 0) {
		ring = 0; /* the next stream may be a different one */
		return -1;
	}
	struct snd_pcm_status st;
	memset(&st, 0, sizeof st);
	if (!ioctl(fd, SNDRV_PCM_IOCTL_STATUS, &st) && st.state == SNDRV_PCM_STATE_RUNNING) {
		const int16_t *pcm = mmap(NULL, ring * 4, PROT_READ, MAP_SHARED, fd, SNDRV_PCM_MMAP_OFFSET_DATA);
		if (pcm != MAP_FAILED) {
			long long hw = st.hw_ptr, end = hw + SN_LOOK, from = *next < hw || *next > end ? hw : *next;
			int at = from % ring, first;
			n = end - from;
			first = n < ring - at ? n : ring - at;
			memcpy(out, pcm + at * 2, first * 4);
			memcpy(out + first * 2, pcm, (n - first) * 4);
			munmap((void *)pcm, ring * 4);
			*now = hw;
			*next = end;
		}
	}
	close(fd);
	return n;
}
#else
static int snd_tap(int16_t *out, long long *next, long long *now);
#endif

/* ---- Analysis ---------------------------------------------------------------------------- */
#define SN_FFT 2048
static struct {
	float in[8192], side[8192], low[8192]; /* rings of the mono signal: every sample, and every 4th of a smoothed copy */
	long long next, done;	   /* frames read, frames of whole hops used */
	float acc, lp[2], bass_lp[2];
	int n4;
	float ref, bref;	   /* loudness everything is measured against */
	float e[2][2], flux[2];	   /* per detector: last energies, average rise */
	long long struck;
	float quiet;		   /* seconds of silence */
	float bandref;
	float two_k;
	double k[2][4];		   /* the loudness filter, per side */
	float power[SN_HIST];	   /* of each hop, weighted */
} sn = {.quiet = 100};
static float snd_twiddle[SN_FFT][2], snd_hann[SN_FFT];
static void snd_fft(float (*x)[2])
{
	for (int i = 1, j = 0; i < SN_FFT; i++) {
		int bit = SN_FFT >> 1;
		for (; j & bit; bit >>= 1)
			j ^= bit;
		j ^= bit;
		if (i < j)
			for (int k = 0; k < 2; k++) {
				float t = x[i][k];
				x[i][k] = x[j][k];
				x[j][k] = t;
			}
	}
	for (int len = 2; len <= SN_FFT; len <<= 1)
		for (int half = len / 2, step = SN_FFT / len, k = 0; k < half; k++) {
			float wr = snd_twiddle[k * step][0], wi = snd_twiddle[k * step][1];
			for (int i = k; i < SN_FFT; i += len) {
				float *a = x[i], *b = x[i + half], r = b[0] * wr - b[1] * wi, m = b[0] * wi + b[1] * wr;
				b[0] = a[0] - r;
				b[1] = a[1] - m;
				a[0] += r;
				a[1] += m;
			}
		}
}
static void snd_reset(void)
{
	memset(&sn, 0, sizeof sn);
	sn.ref = sn.bref = sn.bandref = 0;
	sn.quiet = 100;
}
static void snd_struck(long long at)
{
	if (at - sn.struck < SN_RATE * 17 / 100)
		return;
	sn.struck = at;
	snd.beats++;
}
/* A hop's power as loudness meters weigh it (ITU-R BS.1770): treble up 4 dB, rumble cut. Both sides added up. */
static float snd_weigh(long long at)
{
	double sum = 0;
	for (int s = 0; s < 2; s++) {
		double *z = sn.k[s];
		for (int i = 0; i < SN_HOP; i++) {
			int n = (at + i) & 8191;
			double x = sn.in[n] + (s ? -sn.side[n] : sn.side[n]), y = 1.53512485958697 * x + z[0];
			z[0] = -2.69169618940638 * x + 1.69065929318241 * y + z[1];
			z[1] = 1.19839281085285 * x - .73248077421585 * y;
			x = y;
			y = x + z[2];
			z[2] = -2 * x + 1.99004745483398 * y + z[3];
			z[3] = x - .99007225036621 * y;
			sum += y * y;
		}
	}
	return sum / SN_HOP;
}
static void snd_hop_done(float low, float mid, float high, float left, float right, float power)
{
	unsigned h = ++snd.hop;
	snd.hist[h % SN_HIST][0] = low;
	snd.hist[h % SN_HIST][1] = mid;
	snd.hist[h % SN_HIST][2] = high;
	snd.sides[h % SN_HIST][0] = left;
	snd.sides[h % SN_HIST][1] = right;
	sn.power[h % SN_HIST] = power;
}
/* Envelopes and strikes, on a fixed grid of hops so that they do not depend on the frame rate. */
static void snd_hops(long long now)
{
	for (; sn.done + SN_HOP <= now && sn.done + SN_HOP <= sn.next; sn.done += SN_HOP) {
		float all = 0, low = 0, high = 0, was = sn.in[(sn.done - 1) & 8191], most[3] = {0}, side[2] = {0};
		for (int i = 0; i < SN_HOP; i++) {
			float v = sn.in[(sn.done + i) & 8191];
			sn.bass_lp[0] += (v - sn.bass_lp[0]) * .018f; /* 140 Hz, twice */
			sn.bass_lp[1] += (sn.bass_lp[0] - sn.bass_lp[1]) * .018f;
			all += v * v;
			low += sn.bass_lp[1] * sn.bass_lp[1];
			high += (v - was) * (v - was);
			was = v;
			sn.two_k += (v - sn.two_k) * .23f;
			most[0] = fmaxf(most[0], fabsf(sn.bass_lp[1]));
			most[1] = fmaxf(most[1], fabsf(sn.two_k - sn.bass_lp[1]));
			most[2] = fmaxf(most[2], fabsf(v - sn.two_k));
			float wide = sn.side[(sn.done + i) & 8191];
			side[0] += (v + wide) * (v + wide);
			side[1] += (v - wide) * (v - wide);
		}
		all = sqrtf(all / SN_HOP);
		low = sqrtf(low / SN_HOP);
		sn.quiet = all > .0008f ? 0 : sn.quiet + SN_HOP / (float)SN_RATE;
		sn.ref = fmaxf(fmaxf(sn.ref * .9985f, all), .004f); /* forgets half in 5 s */
		sn.bref = fmaxf(fmaxf(sn.bref * .9985f, low), .003f);
		float loud = 1 / fmaxf(sn.ref * 2.6f, .01f);
		snd_hop_done(clampf(most[0] * loud, 0, 1), clampf(most[1] * loud, 0, 1), clampf(most[2] * loud, 0, 1),
			     clampf(sqrtf(side[0] / SN_HOP) * loud * 1.8f, 0, 1), clampf(sqrtf(side[1] / SN_HOP) * loud * 1.8f, 0, 1), snd_weigh(sn.done));
		snd.past[snd.hop % SN_PAST] = clampf(low / sn.bref, 0, 1);
		/* A strike is a rise that stands out: in the bass for drums, anywhere for bells and beeps. */
		float e[2] = {logf(1 + 40 * low / sn.bref), logf(1 + 40 * sqrtf(high / SN_HOP) / sn.ref)};
		for (int k = 0; k < 2; k++) {
			float rise = fmaxf(0, e[k] - fminf(sn.e[k][0], sn.e[k][1]));
			if (rise > .30f + 2.6f * sn.flux[k] && all > .12f * sn.ref && !sn.quiet)
				snd_struck(sn.done);
			sn.flux[k] += (rise - sn.flux[k]) * .02f;
			sn.e[k][1] = sn.e[k][0];
			sn.e[k][0] = e[k];
		}
	}
}
static void snd_spectrum(long long now, float dt)
{
	static float x[SN_FFT][2], power[2][SN_FFT / 2];
	if (!snd_hann[1])
		for (int i = 0; i < SN_FFT; i++) {
			snd_hann[i] = .5f - .5f * cosf(i * 2 * M_PI / SN_FFT);
			snd_twiddle[i][0] = cosf(i * 2 * M_PI / SN_FFT);
			snd_twiddle[i][1] = -sinf(i * 2 * M_PI / SN_FFT);
		}
	/* Two real signals in one transform: 43 ms for the bands, 171 ms of the smoothed copy for the pitch. */
	long long low = sn.next / 4;
	for (int i = 0; i < SN_FFT; i++) {
		x[i][0] = sn.in[(now - SN_FFT / 2 + i) & 8191] * snd_hann[i];
		x[i][1] = sn.low[(low - SN_FFT + i) & 8191] * snd_hann[i];
	}
	snd_fft(x);
	for (int i = 1; i < SN_FFT / 2; i++) {
		float *a = x[i], *b = x[SN_FFT - i];
		power[0][i] = (a[0] + b[0]) * (a[0] + b[0]) + (a[1] - b[1]) * (a[1] - b[1]);
		power[1][i] = (a[1] + b[1]) * (a[1] + b[1]) + (b[0] - a[0]) * (b[0] - a[0]);
	}
	float loud[SN_BANDS], most = 0;
	for (int k = 0; k < SN_BANDS; k++) {
		float f0 = 45 * powf(311, k / (float)SN_BANDS), f1 = 45 * powf(311, (k + 1.f) / SN_BANDS), s = 0,
		      a = f0 * SN_FFT / SN_RATE, b = f1 * SN_FFT / SN_RATE;
		for (int i = a; i <= (int)b; i++)
			s += power[0][LV_MAX(i, 1)] * (fminf(b, i + 1) - fmaxf(a, i));
		loud[k] = 10 * log10f(s * f0 / 45 + 1e-9f); /* music gets weaker with pitch: even that out */
		most = fmaxf(most, loud[k]);
	}
	sn.bandref = fmaxf(fmaxf(sn.bandref - 1.2f * dt, most), 8);
	for (int k = 0; k < SN_BANDS; k++) {
		float v = clampf(1 + (loud[k] - sn.bandref) / 30, 0, 1);
		snd.band[k] = v > snd.band[k] ? mixf(snd.band[k], v, .8f) : fmaxf(v, snd.band[k] * expf(-dt * 6));
	}
	/* The same in detail. The long spectrum tells low tones apart, the short one is quicker. */
	for (int k = 0; k < SN_SPEC; k++) {
		static float hz[SN_SPEC];
		if (!hz[k])
			hz[k] = 32 * powf(500, k / (SN_SPEC - 1.f));
		float a = hz[k] * SN_FFT / SN_RATE, b = a * 1.04f, s = 0;
		int i = a;
		if (b - a < 1)
			s = mixf(power[0][LV_MAX(i, 1)], power[0][i + 1], a - i);
		else
			for (int j = 0; i + j <= (int)b; j++)
				s = fmaxf(s, power[0][i + j]);
		if (hz[k] < 700) {
			a *= 4;
			i = a;
			s = mixf(mixf(power[1][LV_MAX(i, 1)], power[1][i + 1], a - i), s, smooth(350, 700, hz[k]));
		}
		float v = clampf(1 + (10 * log10f(s * powf(hz[k] / 45, .85f) + 1e-9f) - sn.bandref - 1) / 54, 0, 1);
		snd.spec[k] = v > snd.spec[k] ? mixf(snd.spec[k], v, .8f) : fmaxf(v, snd.spec[k] * expf(-dt * 5));
	}
	/* Notes: peaks of the long spectrum, 5.9 Hz apart, found to a fraction of that by their neighbors. */
	float note[SN_NOTES] = {0}, strongest = 0;
	for (int i = 9; i < 345; i++)
		strongest = fmaxf(strongest, power[1][i]);
	for (int i = 9; i < 345 && strongest > .05f; i++) {
		float p = power[1][i];
		if (p < strongest * .004f || p < power[1][i - 1] || p < power[1][i + 1])
			continue;
		float l = logf(power[1][i - 1] + 1e-9f), m = logf(p), r = logf(power[1][i + 1] + 1e-9f),
		      f = (i + .5f * (l - r) / fminf(l - 2 * m + r, -1e-3f)) * SN_RATE / 4 / SN_FFT, v = sqrtf(p / strongest);
		int k = lroundf(33 + 12 * log2f(f / 440)), below = i / 2;
		if (fmaxf(power[1][below], power[1][below + 1]) > .3f * p) /* an overtone of a note already found */
			v *= .4f;
		if (k >= 0 && k < SN_NOTES)
			note[k] = fmaxf(note[k], v);
	}
	snd.top = -1;
	for (int k = 0; k < SN_NOTES; k++) {
		float v = note[k] * snd.level;
		snd.note[k] = v > snd.note[k] ? mixf(snd.note[k], v, .7f) : fmaxf(v, snd.note[k] * expf(-dt * 9));
		if (snd.note[k] > .15f && (snd.top < 0 || snd.note[k] > snd.note[snd.top]))
			snd.top = k;
	}
}
/* Stereo width and loudness, for the moment that is heard */
static void snd_measure(long long now, float dt)
{
	float l2 = 0, r2 = 0, lr = 0, power = 0, gain = .8f / fmaxf(sn.ref * 2.2f, .01f);
	for (int i = -1536; i < 512; i++) {
		float m = sn.in[(now + i) & 8191], s = sn.side[(now + i) & 8191], l = m + s, r = m - s;
		l2 += l * l;
		r2 += r * r;
		lr += l * r;
		if (i >= 0) {
			snd.dot[i][0] = clampf(l * gain, -1, 1);
			snd.dot[i][1] = clampf(r * gain, -1, 1);
		}
	}
	float both = sqrtf(l2 * r2), same = both > 1e-3f ? lr / both : l2 + r2 > 1e-3f ? 0 : 1;
	snd.phase += (same - snd.phase) * fminf(dt * 6, 1);
	for (int k = 0; k < SN_GATE; k++)
		power += sn.power[(snd.hop - k) % SN_HIST];
	snd.lufs = power > 1e-7f ? 10 * log10f(power / SN_GATE) - .691f : -99;
}
/* Once per animation frame of a face that listens. dt: seconds since the last one */
static void snd_tick(float dt, bool ringing)
{
	static int16_t fresh[SN_LOOK * 4];
	static float idle;
	float gap = 100, k = clampf(dt * 14, 0, 1);
	if ((idle -= dt) <= 0) {
		long long before = sn.next, now = 0, next = sn.next;
		int n = snd_tap(fresh, &next, &now);
		if (n < 0) {
			idle = .12f;
			sn.quiet += .12f;
			sn.next = 0;
			snd.lufs = -99;
		} else {
			if (next - n != before) { /* a new stream, or we were away for too long */
				float ref = sn.ref, bref = sn.bref, bandref = sn.bandref;
				snd_reset();
				sn.ref = ref;
				sn.bref = bref;
				sn.bandref = bandref;
				sn.done = next - n;
				sn.struck = now - SN_RATE * 10;
			}
			for (int i = 0; i < n; i++) {
				long long at = next - n + i;
				float v = (fresh[i * 2] + fresh[i * 2 + 1]) / 65536.f;
				sn.in[at & 8191] = v;
				sn.side[at & 8191] = (fresh[i * 2] - fresh[i * 2 + 1]) / 65536.f;
				sn.lp[0] += (v - sn.lp[0]) * .32f; /* 2.5 kHz, twice */
				sn.lp[1] += (sn.lp[0] - sn.lp[1]) * .32f;
				if (!(at & 3))
					sn.low[at >> 2 & 8191] = sn.lp[1];
			}
			sn.next = next;
			now += SN_LAG;
			snd_hops(now);
			float e = 0;
			for (int i = -512; i < 512; i++)
				e += sn.in[(now + i) & 8191] * sn.in[(now + i) & 8191];
			e = sqrtf(e / 1024) / fmaxf(sn.ref, .004f);
			snd.level += (clampf(e * 1.15f, 0, 1) - snd.level) * (e > snd.level ? .75f : k);
			snd_spectrum(now, dt);
			snd_measure(now, dt);
			snd.ago = (now - sn.done) / (float)SN_HOP;
			snd.bass = fmaxf(fmaxf(snd.band[0], snd.band[1]), snd.band[2]) * snd.past[snd.hop % SN_PAST];
			int start = 0; /* hold the picture still: start at the steepest rise through zero */
			float steep = 0, gain = .9f / fmaxf(sn.ref * 2.2f, .01f);
			for (int i = 0; i < 700; i++) {
				float a = sn.in[(now - 512 + i) & 8191], b = sn.in[(now - 508 + i) & 8191];
				if (a <= 0 && b > 0 && b - a > steep) {
					steep = b - a;
					start = i;
				}
			}
			for (int i = 0; i < SN_WAVE; i++)
				snd.wave[i] = clampf(sn.in[(now - 512 + start + i * 2) & 8191] * gain, -1, 1);
			gap = (now - sn.struck) / (float)SN_RATE;
			snd.since = clampf(gap, 0, 100);
		}
	}
	snd.on = sn.quiet < 1.4f;
	snd.alarm = snd.on && ringing;
	snd.live = clampf(snd.live + (snd.on ? dt / .5f : -dt / 1.6f), 0, 1);
	if (sn.quiet > .05f) { /* fade what is left */
		float fade = expf(-dt * 6);
		snd.level *= fade;
		snd.bass *= fade;
		for (int i = 0; i < SN_BANDS; i++)
			snd.band[i] *= fade;
		for (int i = 0; i < SN_NOTES; i++)
			snd.note[i] *= fade;
		for (int i = 0; i < SN_WAVE; i++)
			snd.wave[i] *= fade;
		snd.since = fminf(snd.since + dt, 100);
		for (int i = 0; i < SN_SPEC; i++)
			snd.spec[i] *= fade;
		for (int i = 0; i < SN_DOTS; i++) {
			snd.dot[i][0] *= fade;
			snd.dot[i][1] *= fade;
		}
		if (!snd.on)
			snd.top = -1;
	}
	if (!sn.next) { /* no player: time goes on */
		static float run;
		for (run += dt * SN_RATE / SN_HOP; run >= 1; run--) {
			snd_hop_done(0, 0, 0, 0, 0, 0);
			snd.past[snd.hop % SN_PAST] = 0;
		}
		snd.ago = run;
	}
	snd.beat = expf(-snd.since * 6);
}
static void snd_off(void) /* the face stops listening */
{
	unsigned beats = snd.beats, hop = snd.hop;
	memset(&snd, 0, sizeof snd);
	snd.beats = beats;
	snd.hop = hop;
	snd.since = 100;
	snd.top = -1;
	snd.phase = 1;
	snd.lufs = -99;
	snd_reset();
}
