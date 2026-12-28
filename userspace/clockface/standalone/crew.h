/*
 * crew.h - more than one core for faces that draw a lot.
 *
 *   CREW(8) for (int y = 0; y < rows; y++) ...      eight rows at a time, whoever is free takes the next
 *
 * Rounds must not depend on each other: each writes its own rows. fx_mark() is fine, all it ever writes is a 1.
 *
 * The clock keeps three of its four cores switched off and is slow to wake them, so they are asked for while a face
 * moves with music or an alarm, and sent home afterwards. When the chip gets hot the face goes on with one.
 */
#pragma once
#include <stdlib.h>
#define CREW_MOST 3 /* the fourth is for the players and the daemon */
#ifdef _OPENMP
#define CREW_DO(x) _Pragma(#x)
#define CREW(n) CREW_DO(omp parallel for num_threads(crew) if (crew > 1) schedule(dynamic, n))
#else
#define CREW(n)
#endif
static int crew = 1;
/* Who waits, sleeps. This is read once, before anything else in the program. */
__attribute__((constructor(101))) static void crew_manners(void)
{
	setenv("OMP_WAIT_POLICY", "passive", 0);
}
static uint32_t tick_ms(void);
#ifndef HEADLESS_TEST
#define CREW_AWAKE "/proc/hps/num_base_perf_serv"      /* MediaTek: at least this many cores stay on */
#define CREW_HEAT "/sys/class/thermal/thermal_zone1/temp" /* of the processor, in 1/1000 degrees */
static long crew_file(const char *path, int write)
{
	FILE *f = fopen(path, write ? "w" : "r");
	long v = 0;
	if (!f)
		return 0;
	if (write)
		fprintf(f, "%d\n", write);
	else if (fscanf(f, "%ld", &v) != 1)
		v = 0;
	fclose(f);
	return v;
}
static void crew_call(bool busy) /* every frame */
{
	static int awake; /* 0: unknown, a crash may have left them on */
	static uint32_t asked;
	static bool hot;
	uint32_t now = tick_ms();
	if (busy && (!asked || now - asked > 3000)) {
		long heat = crew_file(CREW_HEAT, 0);
		hot = heat > (hot ? 66000 : 75000);
		asked = now | 1;
	}
	crew = busy && !hot ? CREW_MOST : 1;
	if (awake != crew) {
		crew_file(CREW_AWAKE, crew);
		awake = crew;
	}
}
#else
static void crew_call(bool busy)
{
}
#endif
