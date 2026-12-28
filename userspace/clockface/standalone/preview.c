/*
 * Render a face to image files, with the real LVGL, particle and framebuffer code.
 *   preview OUT_DIR [face=pulse] [cond=rainy] [temp=72] [time=10:47:57] [frames=60] [step=66] ...
 *   preview OUT_DIR face=carrier sound=/path/song.wav [from=3.5] [media=playing]    what the speaker plays
 *   preview OUT_DIR face=carrier sound=/path/chime.wav ring=1                       the alarm screen
 *   preview OUT_DIR face=carrier v=2 ...                                            its second version
 * A sound is 48 kHz 16 bit stereo WAV and starts with the first image. Nothing is ever played.
 * Writes OUT_DIR/0000.ppm ... and prints the CPU time per frame. See tools/preview_faces.py.
 */
#define _GNU_SOURCE
#include <stdint.h>
#include <stdlib.h>
#include <sys/time.h>
#include <time.h>
static double sim_now;
static uint32_t sim_ms = 1000;
static time_t sim_time(time_t *t)
{
	if (t)
		*t = (time_t)sim_now;
	return (time_t)sim_now;
}
static double fx_clock(void)
{
	return sim_now;
}
static uint32_t tick_ms(void)
{
	return sim_ms;
}
#define FX_CLOCK
#define SOUND_SOURCE
#define time(x) sim_time(x)
#define HEADLESS_TEST
#define RUNTIME_DIR "./"
#define main device_main
#include <string.h>
static char *http_sync_req(const char *method, const char *path, const char *body)
{
	return strdup(strcmp(method, "GET") ? "{\"ok\": true}" : "DISCONNECTED\n");
}
#include "main.c"
#undef main
static int16_t *song;
static long long song_frames;
static double song_from;
static int snd_tap(int16_t *out, long long *next, long long *now) /* the speaker, on simulated time */
{
	long long hw = (sim_now - song_from) * SN_RATE, end = hw + SN_LOOK, from = *next < hw || *next > end ? hw : *next;
	if (!song || hw < 0 || hw >= song_frames)
		return -1;
	for (long long i = from; i < end; i++)
		for (int k = 0; k < 2; k++)
			out[(i - from) * 2 + k] = i < song_frames ? song[i * 2 + k] : 0;
	*now = hw;
	*next = end;
	return end - from;
}
static void load_song(const char *path)
{
	size_t n = 0;
	char *wav = read_file(path, &n);
	for (size_t i = 12; wav && i + 8 < n;) {
		uint32_t len;
		memcpy(&len, wav + i + 4, 4);
		if (!memcmp(wav + i, "data", 4)) {
			song = (int16_t *)(wav + i + 8);
			song_frames = LV_MIN(len, n - i - 8) / 4;
			return;
		}
		i += 8 + len;
	}
	fprintf(stderr, "no sound in %s\n", path);
	exit(1);
}

static void put(const char *name, const char *fmt, ...)
{
	va_list ap;
	va_start(ap, fmt);
	FILE *f = fopen(name, "w");
	vfprintf(f, fmt, ap);
	va_end(ap);
	fclose(f);
	struct timespec ts[2] = {{sim_now, 0}, {sim_now, 0}};
	utimensat(AT_FDCWD, name, ts, 0);
}
static void run(int ms)
{
	for (int i = 0; i < ms; i += 11) {
		sim_ms += 11;
		sim_now += .011;
		lv_timer_handler();
	}
}
static int by_size(const void *a, const void *b)
{
	return (*(const float *)a > *(const float *)b) - (*(const float *)a < *(const float *)b);
}
static void shoot(const char *path)
{
	FILE *f = fopen(path, "wb");
	static uint8_t rgb[PW * PH * 3];
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++)
			memcpy(&rgb[(y * PW + x) * 3], fb + x * fix.line_length + (PH - 1 - y) * 4, 3);
	fprintf(f, "P6 %d %d 255\n", PW, PH);
	fwrite(rgb, 1, sizeof rgb, f);
	fclose(f);
}
static const char *opt(int argc, char **argv, const char *key, const char *def)
{
	size_t n = strlen(key);
	for (int i = 2; i < argc; i++)
		if (!strncmp(argv[i], key, n) && argv[i][n] == '=')
			return argv[i] + n + 1;
	return def;
}
static void wait_painter(void) /* it runs in real time */
{
	bool done = false;
	for (int i = 0; i < 3000 && !done; i++) {
		pthread_mutex_lock(&sky_mu);
		done = !background || complete == requested;
		pthread_mutex_unlock(&sky_mu);
		if (!done)
			usleep(2000);
	}
}
int main(int argc, char **argv)
{
#define OPT(k, d) opt(argc, argv, k, d)
	if (argc < 2 || chdir(argv[1])) {
		fprintf(stderr, "usage: preview EXISTING_OUT_DIR [key=value ...]\n");
		return 1;
	}
	setenv("TZ", "UTC", 1);
	int hh = 10, mm = 8, ss = 20, temp = atoi(OPT("temp", "72"));
	sscanf(OPT("time", "10:08:20"), "%d:%d:%d", &hh, &mm, &ss);
	struct tm day = {.tm_year = 126, .tm_mon = 5, .tm_mday = 16};
	time_t midnight = timegm(&day);
	int lead = atoi(OPT("lead", "1500")); /* simulated ms on screen before the first image */
	sim_now = midnight + hh * 3600 + mm * 60 + ss - lead / 1000.;
	const char *cond = OPT("cond", "partlycloudy");
	static const char *labels[][2] = {{"sunny", "Clear"},	 {"clear", "Clear"},	  {"partly", "Partly cloudy"},
					  {"cloudy", "Cloudy"}, {"fog", "Fog"},		  {"lightning", "Thunderstorm"},
					  {"rainy", "Rain"},	 {"pouring", "Heavy rain"}, {"snowy", "Snow"}, {"windy", "Windy"}};
	const char *label = cond;
	for (int i = 0; i < 10 && label == cond; i++)
		if (!strncmp(cond, labels[i][0], strlen(labels[i][0])))
			label = labels[i][1];
	put(WEATHER_FILE, "%s\n%d°F  %s\n%d|%d|%d\n", cond, temp, OPT("label", label), temp + 7, temp - 11, temp);
	put("wx_now", "%s|230|60|40\n", OPT("wind", "14"));
	FILE *f = fopen("hourly", "w");
	static const char *later[] = {"sunny", "partlycloudy", "cloudy", "rainy", "rainy", "lightning-rainy",
				      "cloudy", "clear-night"};
	for (int i = 0; i < 24; i++)
		fprintf(f, "%ld|%s|%d|%d|%d\n", (long)(sim_now / 3600) * 3600 + i * 3600,
			i ? later[i / 3 % 8] : cond, temp + (int)(8 * sin(i / 3.8)), i >= 9 && i < 18 ? 70 : 5,
			10 + i % 7);
	fclose(f);
	put("sun", "%ld|%ld|05:40|20:50\n", (long)midnight + 20400, (long)midnight + 75000);
	put(FORECAST_FILE, "partlycloudy|Today|79|61\nrainy|Wed|74|60\nsunny|Thu|81|62\nsnowy|Fri|30|20\ncloudy|Sat|70|58\n");
	if (*OPT("sound", ""))
		load_song(OPT("sound", ""));
	song_from = sim_now + lead / 1000. - atof(OPT("from", "0"));
	bool ring = atoi(OPT("ring", "0"));
	put(ALARM_FILE, ring ? "state=ringing\noccurrence=x\nlabel=Morning\nmath_total=%s\nsnoozes_left=%s\n" : "state=idle\n",
	    OPT("math", "0"), OPT("snoozes", "-1"));
	put(ALARM_NEXT_FILE, "%s", OPT("alarm", "Wed 07:00\n"));
	put(MEDIA_FILE, "state=%s\ntitle=%s\nartist=%s\n", OPT("media", "idle"), OPT("title", "Midnight City"), OPT("artist", "M83"));
	put(VOLUME_FILE, "50\n");
	put("lux", "200\n");
	put(UI_ALARMS_FILE, "1|1|7|0|Weekdays|sound|chime.wav|1|chime.wav||Morning|off|65|30\n");
	put(UI_SOUNDS_FILE, "chime.wav\n");
	put(UI_SETTINGS_FILE,
	    "face=%s\ninfo=%s\naccent=%s\ntime_format=%s\nweather_bg=%s\nclock_anim=%s\nnight_mode_manual=%s\n"
	    "icon_style=%s\nnumerals=%s\nsp_connected=1\nv2_faces=%s\n",
	    OPT("face", "standby_bold"), OPT("info", "auto"), OPT("accent", "#ff9f0a"), OPT("format", "12"), OPT("scene", "1"),
	    OPT("motion", "1"), OPT("night", "0"), OPT("icons", "ha"), OPT("numerals", "arabic"),
	    atoi(OPT("v", "1")) == 2 ? OPT("face", "standby_bold") : OPT("v2", ""));

	bool bench = *OPT("bench", ""); /* time only, no images */
	crew = atoi(OPT("cores", "1"));
	fix.line_length = PH * 4;
	var.xres = PH;
	fb_fd = -1;
	if (bench) { /* the panel's third page: real framebuffer memory, but never on screen */
		int dev = open("/dev/fb0", O_RDWR);
		fb = dev < 0 ? MAP_FAILED
			     : mmap(NULL, PW * fix.line_length, PROT_READ | PROT_WRITE, MAP_SHARED, dev,
				    2 * PW * fix.line_length);
	}
	if (!bench || fb == MAP_FAILED)
		fb = calloc(PW, fix.line_length);
	static uint32_t buf[2][PW * DRAW_LINES];
	lv_init();
	lv_tick_set_cb(tick_ms);
	init_ha_icons();
	lv_display_t *d = lv_display_create(PW, PH);
	lv_display_set_color_format(d, LV_COLOR_FORMAT_XRGB8888);
	lv_display_set_buffers(d, buf[0], buf[1], sizeof buf[0], LV_DISPLAY_RENDER_MODE_PARTIAL);
	lv_display_set_flush_cb(d, flush_cb);
	setup_ui();
	if (*OPT("panel", "")) {
		home();
		if (!strcmp(OPT("panel", ""), "versions"))
			versions(cur_face);
		else if (strcmp(OPT("panel", ""), "brightness"))
			settings(!strcmp(OPT("panel", ""), "style") ? STYLE : GALLERY);
		for (int i = 0; i < N_FOLDERS; i++)
			if (!strcmp(OPT("panel", ""), folders[i].name)) {
				open_folder = i;
				settings(GALLERY);
			}
		if (!strcmp(OPT("panel", ""), "info"))
			info_page(NULL);
	}
	wait_painter();
	run(lead);
	if (!strcmp(OPT("panel", ""), "brightness")) {
		open_brightness();
		run(400);
	}
	int frames = atoi(OPT("frames", "1")), step = atoi(OPT("step", "66"));
	struct timespec a, b;
	if (bench) { /* as on the clock: the face decides when it draws, and slows down when it takes too much */
		static float took[20000];
		int n = 0, ms = frames * step;
		double total = 0, wall = 0, seen = fx.t;
		struct timespec c, d, e, f_;
		for (int i = 0; i < ms / 11; i++) {
			clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &c);
			clock_gettime(CLOCK_MONOTONIC, &e);
			run(11);
			clock_gettime(CLOCK_MONOTONIC, &f_);
			clock_gettime(CLOCK_PROCESS_CPUTIME_ID, &d);
			double used = (f_.tv_sec - e.tv_sec) * 1e3 + (f_.tv_nsec - e.tv_nsec) / 1e6;
			wall += used;
			total += (d.tv_sec - c.tv_sec) * 1e3 + (d.tv_nsec - c.tv_nsec) / 1e6;
			if (seen != fx.t && n < 20000)
				took[n++] = used;
			seen = fx.t;
			if (!(i % 90))
				wait_painter();
		}
		qsort(took, n, sizeof *took, by_size);
		printf("%-8s V%d %d cores  %5.2f ms a frame, 95%% under %5.2f, slowest %5.2f | %4.1f frames/s | %5.1f%% of a core, %5.2f ms a frame\n", face_defs[cur_face].id, 1 + is_v2(cur_face), crew,
		       wall / LV_MAX(n, 1), took[n * 95 / 100], took[LV_MAX(n - 1, 0)], n * 1000. / ms, total * 100 / ms, total / LV_MAX(n, 1));
		fflush(stdout);
		_exit(0);
	}
	double total = 0;
	for (int i = 0; i < frames; i++) {
		char name[32];
		snprintf(name, sizeof name, "%04d.ppm", i);
		shoot(name);
		clock_gettime(CLOCK_THREAD_CPUTIME_ID, &a);
		run(step);
		clock_gettime(CLOCK_THREAD_CPUTIME_ID, &b);
		total += (b.tv_sec - a.tv_sec) * 1e3 + (b.tv_nsec - a.tv_nsec) / 1e6;
		wait_painter();
	}
	printf("%s %s: %.2f ms CPU per %d ms\n", face_defs[cur_face].id, cond, total / frames, step);
	fflush(stdout);
	_exit(0);
}
