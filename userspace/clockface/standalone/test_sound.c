/* What sound.h measures, against sounds whose numbers are known. Runs anywhere, plays nothing. */
#define _GNU_SOURCE
#include <assert.h>
#include <math.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#define LV_MAX(a, b) ((a) > (b) ? (a) : (b))
#define LV_MIN(a, b) ((a) < (b) ? (a) : (b))
#define SOUND_SOURCE
#include "sound.h"
static double (*play)(long long frame, int side);
static long long speaker;
static double pitch, loud;
static int snd_tap(int16_t *out, long long *next, long long *now)
{
	long long end = speaker + SN_LOOK, from = *next < speaker || *next > end ? speaker : *next;
	if (!play)
		return -1;
	for (long long i = from; i < end; i++)
		for (int s = 0; s < 2; s++)
			out[(i - from) * 2 + s] = lround(32767 * play(i, s));
	*now = speaker;
	*next = end;
	return end - from;
}
static double tone(long long i, int s)
{
	return loud * sin(2 * M_PI * pitch * i / SN_RATE);
}
static double left(long long i, int s)
{
	return s ? 0 : tone(i, 0);
}
static double opposed(long long i, int s)
{
	return s ? -tone(i, 0) : tone(i, 0);
}
static double hiss(long long i, int s)
{
	uint32_t h = (uint32_t)(i * 2 + s) * 2654435761u;
	h = (h ^ h >> 15) * 2246822519u;
	return loud * (((h ^ h >> 13) >> 8) / 8388608. - 1);
}
static double drum(long long i, int s) /* a kick every half second, over a quiet tone */
{
	double t = i % (SN_RATE / 2) / (double)SN_RATE;
	return loud * (sin(2 * M_PI * 55 * t) * exp(-t * 18) + .08 * sin(2 * M_PI * 330 * i / SN_RATE));
}
static double nothing(long long i, int s)
{
	return 0;
}
static void hear(double (*what)(long long, int), double seconds)
{
	snd_off();
	play = what;
	speaker = 0;
	for (double t = 0; t < seconds; t += .033) {
		snd_tick(.033f, false);
		speaker += SN_RATE * .033;
	}
}
static bool close_to(float a, float b, float by)
{
	if (fabsf(a - b) <= by)
		return true;
	fprintf(stderr, "%.3f instead of %.3f\n", a, b);
	return false;
}
int main(void)
{
	hear(nothing, 3);
	assert(!snd.on && snd.lufs < -90 && snd.top < 0);
	hear(NULL, 3);
	assert(!snd.on && !snd.beats);
	/* EBU Tech 3341: 1 kHz at -23 dBFS on both sides is -23 LUFS, on one side 3 less */
	pitch = 1000;
	loud = pow(10, -23 / 20.);
	hear(tone, 2);
	assert(snd.on && close_to(snd.lufs, -23, .1f) && close_to(snd.phase, 1, .01f));
	hear(left, 2);
	assert(close_to(snd.lufs, -26, .1f) && close_to(snd.phase, 0, .05f));
	hear(opposed, 2);
	assert(close_to(snd.phase, -1, .01f));
	hear(hiss, 2);
	assert(close_to(snd.phase, 0, .12f));
	/* Every pitch lands where it belongs, loud or quiet */
	static const float hz[] = {55, 82.4f, 110, 220, 440, 880, 1000, 1760, 3000, 6000, 10000};
	for (int q = 0; q < 2; q++)
		for (unsigned k = 0; k < sizeof hz / sizeof *hz; k++) {
			pitch = hz[k];
			loud = q ? .5 : .01;
			hear(tone, 1.5);
			int top = 0;
			for (int i = 1; i < SN_SPEC; i++)
				if (snd.spec[i] > snd.spec[top])
					top = i;
			float found = 32 * powf(500, top / (SN_SPEC - 1.f));
			assert(close_to(12 * log2f(found / hz[k]), 0, hz[k] < 100 ? 1.6f : .8f)); /* semitones */
			if (hz[k] > 66 && hz[k] < 1900)
				assert(snd.top == lroundf(33 + 12 * log2f(hz[k] / 440)));
			assert(snd.level > .8f && snd.spec[top] > .85f);
		}
	/* Two strikes a second, each noticed once, within 16 ms of when it is heard */
	for (int q = 0; q < 2; q++) {
		loud = q ? .7 : .02;
		snd_off();
		play = drum;
		speaker = 0;
		unsigned from = 0;
		double worst = 0;
		for (double t = 0; t < 12; t += .033) {
			unsigned before = snd.beats;
			snd_tick(.033f, false);
			if (t < 2)
				from = snd.beats;
			else if (snd.beats != before) {
				double heard = (speaker + SN_LAG) / (double)SN_RATE;
				worst = fmax(worst, fabs(fmod(heard, .5) - snd.since));
			}
			speaker += SN_RATE * .033;
		}
		assert(abs((int)(snd.beats - from) - 20) <= 1 && worst < .016);
		assert(snd.alarm == false);
	}
	struct timespec a, b;
	loud = .3;
	hear(hiss, 1);
	clock_gettime(CLOCK_MONOTONIC, &a);
	play = nothing;
	for (int i = 0; i < 1000; i++, speaker += 1584)
		snd_tick(.033f, false);
	clock_gettime(CLOCK_MONOTONIC, &b);
	printf("Loudness, stereo width, pitch and rhythm passed. %.0f us per frame here.\n",
	       ((b.tv_sec - a.tv_sec) * 1e9 + b.tv_nsec - a.tv_nsec) / 1e6);
	return 0;
}
