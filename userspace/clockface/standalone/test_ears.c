/* What ears.h takes out of a song, against songs whose parts are known. Runs anywhere, plays nothing. */
#define main sound_main
#include "test_sound.c"
#undef main
#include "ears.h"
static double beat_len = .5;
static double kit(long long i, int s) /* kick on 1 and 3, snare on 2 and 4, hats between, hats on the right only */
{
	double t = i / (double)SN_RATE, b = t / beat_len, in = fmod(t, beat_len), half = fmod(t + beat_len / 2, beat_len);
	double v = 0;
	if ((int)b % 2 == 0)
		v += .8 * sin(2 * M_PI * 50 * in) * exp(-in * 14);
	else
		v += .5 * hiss(i, 0) / loud * exp(-in * 24) + .3 * sin(2 * M_PI * 190 * in) * exp(-in * 24);
	if (s) {
		double h = hiss(i, 0) - hiss(i - 1, 0);
		v += .12 * h / loud * exp(-half * 60);
	}
	return v * .6;
}
static double drops(long long i, int s) /* eight seconds, three without bass, then again */
{
	double t = i / (double)SN_RATE;
	return (t < 8 || t >= 11 ? kit(i, s) : 0) + .05 * sin(2 * M_PI * 440 * t);
}
static double sides(long long i, int s) /* low on the left, high on the right */
{
	return .3 * sin(2 * M_PI * (s ? 4000 : 200) * i / SN_RATE);
}
static void listen(double (*what)(long long, int), double seconds) /* a stream counts from 0 */
{
	play = what;
	speaker = 0;
	for (double t = 0; t < seconds; t += .033) {
		snd_tick(.033f, false);
		ear_tick(.033f, t, 10);
		speaker += SN_RATE * .033;
	}
}
static void attend(double (*what)(long long, int), double seconds)
{
	snd_off();
	memset(&ea, 0, sizeof ea);
	memset(&ear, 0, sizeof ear);
	listen(what, seconds);
}
int main(void)
{
	loud = .5;
	static const double tempo[] = {.5, 60 / 140., 60 / 96., 60 / 174.};
	for (int k = 0; k < 4; k++) {
		beat_len = tempo[k];
		attend(kit, 12);
		double beats = 12 / beat_len;
		float ratio = ear.bpm * beat_len / 60;
		printf("%.0f bpm: heard %.1f, %u kicks, %u snares, %u hats in %.0f beats\n", 60 / beat_len, ear.bpm, ear.kicks, ear.snares, ear.hats, beats);
		assert(fabs(ear.kicks - beats / 2) <= 2 && fabs(ear.snares - beats / 2) <= 2 && ear.hats >= beats * .8);
		assert(close_to(ratio, 1, .03f) || close_to(ratio, .5f, .02f));
		assert(ear.drops == 0);
	}
	beat_len = .5;
	attend(kit, 20);
	unsigned before = ear.kicks;
	snd_off(); /* a menu, or the end of the song. The next one is heard from its first beat */
	listen(kit, 8);
	assert(ear.kicks - before >= 6 && ear.kick >= 0);
	attend(drops, 10.9);
	assert(ear.drops == 0 && ear.lull > .9f);
	attend(drops, 12);
	assert(ear.drops == 1 && ear.drop > .2f && ear.lull < .5f);
	attend(sides, 3);
	int a = log(200 / 40.) / log(375) * EA_N, b = log(4000 / 40.) / log(375) * EA_N;
	assert(ear.pan[a] < -.8f && ear.pan[b] > .8f && ear.l[a] > .4f && ear.r[a] < .2f && ear.r[b] > .4f && ear.l[b] < .2f && ear.width > .6f);
	pitch = 440;
	attend(tone, 3);
	assert(ear.key == 9 && ear.width < .05f);
	attend(nothing, 3);
	assert(!ear.kicks && !ear.drops && ear.bpm == 0 && ear.key < 0);
	loud = .3;
	attend(hiss, 1);
	struct timespec x, y;
	double sum = 0;
	for (int i = 0; i < 1000; i++, speaker += 1584) {
		snd_tick(.033f, false);
		clock_gettime(CLOCK_MONOTONIC, &x);
		ear_tick(.033f, i * .033f, 10);
		clock_gettime(CLOCK_MONOTONIC, &y);
		sum += (y.tv_sec - x.tv_sec) * 1e6 + (y.tv_nsec - x.tv_nsec) / 1e3;
	}
	printf("Kick, snare, hat, tempo, drop, stereo and key passed. %.0f us per frame here.\n", sum / 1000);
	return 0;
}
