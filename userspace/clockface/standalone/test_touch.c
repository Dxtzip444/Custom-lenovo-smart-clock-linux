/* Feed a pointer to the same LVGL timers and callbacks used on the device. */
#include <assert.h>
#include <string.h>
#define HEADLESS_TEST
#define RUNTIME_DIR "./"
#define BACKLIGHT_LED "./led"
#define main device_main
#include <stdatomic.h>
#include <stdbool.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <sys/time.h>
#include <time.h>
/* Faces animate against the clock. Time only passes in advance(), so every run draws the same frames. */
static uint32_t now_ms;
static double wall = 1781604500; /* 2026-06-16 10:08:20 UTC */
static double fx_clock(void)
{
	return wall;
}
static uint32_t tick_ms(void)
{
	return now_ms;
}
static time_t test_time(time_t *t)
{
	if (t)
		*t = (time_t)wall;
	return (time_t)wall;
}
#define FX_CLOCK
#define SOUND_SOURCE
#define time(x) test_time(x)
static bool no_memory;
static void *test_malloc(size_t n)
{
	return no_memory ? NULL : malloc(n);
}
#define malloc(n) test_malloc(n)
static atomic_int stop_requests, snooze_requests;
static atomic_bool reject_answer;
static atomic_int play_requests, joins, saves;
static char saved[128]; /* the last settings sent */
static char *http_sync_req(const char *method, const char *path, const char *body)
{
	if (!strcmp(path, "/api/ui/wifi")) {
		assert(!strcmp(method, "POST"));
		if (!strcmp(body, "{\"action\":\"scan\"}"))
			return strdup("LIST Not connected\n486f6d65 psk Home\n43616665 open Cafe");
		joins++;
		if (strstr(body, "\"mode\":\"open\"")) {
			assert(strstr(body, "\"password\":\"\""));
			return strdup("ERROR No IP address received.");
		}
		assert(strstr(body, "\"ssid\":\"486f6d65\"") && strstr(body, "\"password\":\"qqqqqqq^\""));
		return strdup("OK 192.0.2.4");
	}
	if (!strcmp(path, "/api/settings")) {
		snprintf(saved, sizeof saved, "%s", body);
		saves++;
	}
	if (!strcmp(path, "/api/spotify/play")) {
		assert(!strcmp(body, "{\"uri\":\"spotify:track:test\",\"shuffle\":false}"));
		return strdup(play_requests++ ? "{\"ok\": true}" : "{\"ok\": false}");
	}
	if (!strcmp(path, "/api/ui/playlists"))
		return strdup("spotify:collection:tracks|Liked Songs|Collection\n");
	if (!strncmp(path, "/api/ui/tracks?", 15))
		return strdup("spotify:track:test|Test Song|Artist\n");
	if (body && strstr(body, "\"answer\""))
		return strdup(reject_answer ? "{\"ok\": false}" : "{\"ok\": true, \"correct\": false}");
	if (body && strstr(body, "\"stop\""))
		stop_requests++;
	if (body && strstr(body, "\"snooze\""))
		snooze_requests++;
	if (!strcmp(method, "GET"))
		return strdup("DISCONNECTED\n");
	return strdup("{\"ok\": true}");
}
#include "main.c"
#undef main

/* The speaker: silent, or a drum over a chord, a little different left and right */
static bool playing;
static int snd_tap(int16_t *out, long long *next, long long *now)
{
	long long hw = fmod(wall, 100000) * SN_RATE, end = hw + SN_LOOK, from = *next < hw || *next > end ? hw : *next;
	if (!playing)
		return -1;
	for (long long i = from; i < end; i++) {
		double t = i % 24000 / 48000., kick = 9000 * sin(345 * t) * exp(-14 * t), chord = 0;
		for (int k = 0; k < 4; k++)
			chord += 2500 * sin(i * (.02881 + .0091 * k)) * exp(-3 * t);
		out[(i - from) * 2] = kick + chord;
		out[(i - from) * 2 + 1] = kick + chord * .4;
	}
	*now = hw;
	*next = end;
	return end - from;
}
static lv_indev_data_t pointer;
static void advance(unsigned ms)
{
	for (unsigned n = 0; n < ms; n += 20) {
		now_ms += 20;
		wall += .02;
		lv_timer_handler();
	}
}
static void read_pointer(lv_indev_t *indev, lv_indev_data_t *data)
{
	data->state = pointer.state;
	data->point = pointer.point;
}
static void press(int x, int y, unsigned ms)
{
	pointer.point.x = x;
	pointer.point.y = y;
	pointer.state = LV_INDEV_STATE_PRESSED;
	advance(ms);
}
static void release(void)
{
	pointer.state = LV_INDEV_STATE_RELEASED;
	advance(120);
}
static void tap(int x, int y, enum view expected)
{
	press(x, y, 120);
	release();
	if (view != expected)
		fprintf(stderr, "tapped %d,%d: view %d, not %d\n", x, y, view, expected);
	assert(view == expected);
}
static void fixture(const char *name, const char *text)
{
	FILE *fp = fopen(name, "w");
	assert(fp);
	fputs(text, fp);
	assert(!fclose(fp));
}
static void swipe_up(void)
{
	press(400, 420, 80);
	press(400, 310, 80);
	press(400, 170, 80);
	release();
	assert(view == BRIGHTNESS && lv_obj_is_hidden(forecast_panel));
}
static void test_brightness(void)
{
	assert(brightness_level(1) == 1 && brightness_level(100) == 255);
	for (int i = 1; i <= 100; i++)
		assert(brightness_percent(brightness_level(i)) == i);
	fixture(BRIGHTNESS_FILE, "101\n");
	assert(!brightness_override());
	assert(!unlink(BRIGHTNESS_FILE));
	fixture(BACKLIGHT_LED, "128\n");
	swipe_up();
	assert(brightness_auto && lv_slider_get_value(brightness_slider) == 51);
	assert(access(BRIGHTNESS_FILE, F_OK) != 0);
	tap(680, 326, BRIGHTNESS);
	assert(brightness_override() == 51);
	tap(680, 326, BRIGHTNESS);
	fixture(BACKLIGHT_LED, "255\n");
	advance(240);
	assert(!strcmp(lv_label_get_text(brightness_label), "100%"));
	press(730, 404, 80);
	press(400, 404, 80);
	assert(!brightness_auto && brightness_override() == lv_slider_get_value(brightness_slider));
	press(56, 404, 80);
	release();
	assert(brightness_override() == 1);
	tap(400, 144, HOME);
	swipe_up();
	assert(!brightness_auto && lv_slider_get_value(brightness_slider) == 1);
	tap(744, 404, BRIGHTNESS);
	assert(brightness_override() == 100);
	tap(680, 326, BRIGHTNESS);
	assert(brightness_auto && access(BRIGHTNESS_FILE, F_OK) != 0);
	press(390, 294, 80);
	press(390, 432, 80);
	release();
	assert(home_visible());
	lv_obj_set_hidden(np_pill, false);
	swipe_up();
	assert(lv_obj_is_hidden(np_panel));
	advance(8400);
	assert(home_visible());
	unlink(BACKLIGHT_LED);
}
static void wait_wifi(enum view expected)
{
	for (int i = 0; i < 500 && (view != expected || (expected == WIFI && !wifi_count)); i++) {
		usleep(1000);
		responses();
	}
	assert(view == expected && wifi_count == 2);
	advance(120);
}
static void test_wifi(void)
{
	tap(350, 124, WIFI);
	wait_wifi(WIFI);
	tap(75, 40, SYSTEM);
	tap(350, 124, WIFI);
	wait_wifi(WIFI);
	tap(698, 42, WIFI);
	wait_wifi(WIFI);
	tap(230, 260, WIFI_INPUT);
	assert(!joins);
	press(694, 42, 120);
	release();
	wait_wifi(WIFI);
	assert(joins == 1 && !strcmp(wifi_status, "No IP address received."));
	tap(230, 180, WIFI_INPUT);
	assert(lv_textarea_get_password_mode(wifi_password));
	tap(108, 211, WIFI_INPUT);
	tap(694, 42, WIFI_INPUT);
	assert(joins == 1);
	tap(75, 40, WIFI);
	tap(230, 180, WIFI_INPUT);
	assert(!*lv_textarea_get_text(wifi_password));
	for (int i = 0; i < 7; i++)
		tap(108, 211, WIFI_INPUT);
	tap(528, 125, WIFI_INPUT);
	press(730, 432, 120); /* Keyboard check mark */
	release();
	wait_wifi(SYSTEM);
	assert(joins == 2 && !strcmp(cur_ip, "192.0.2.4"));
}
static long glow(void) /* of the part of the screen above the brightness panel */
{
	long sum = 0;
	for (int x = 0; x < PW; x++)
		for (int y = 0; y < 264; y++) {
			uint32_t c = ((uint32_t *)(fb + (size_t)x * fix.line_length))[PH - 1 - y];
			sum += (c & 255) + (c >> 8 & 255) + (c >> 16 & 255);
		}
	return sum;
}
static bool shown_now(void) /* everything that was drawn has reached the panel */
{
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			uint32_t c = wx_work[y * PW + x], p = ((uint32_t *)(fb + (size_t)x * fix.line_length))[PH - 1 - y];
			if ((p & 0xffffff) != ((c & 0xff00) | (c >> 16 & 255) | (c & 255) << 16))
				return false;
		}
	return true;
}
static void check_shown(void)
{
	/* What LVGL drew last may wait for the next frame of the face, never for longer. */
	for (int i = 0; i < 8 && !shown_now(); i++)
		advance(20);
	assert(shown_now());
	fx_redraw();
	assert(shown_now());
}
static void sky(const char *cond, const char *temps, const char *now, const char *hours)
{
	static double stamp = 1781604500; /* a new time for every version of the files */
	char text[128];
	snprintf(text, sizeof text, "%s\n%s\n", cond, temps);
	fixture(WEATHER_FILE, text);
	fixture(RUNTIME_DIR "wx_now", now);
	fixture(RUNTIME_DIR "hourly", hours);
	stamp = LV_MAX(stamp + 1, wall);
	struct timespec at[2] = {{stamp}, {stamp}};
	assert(!utimensat(AT_FDCWD, WEATHER_FILE, at, 0) && !utimensat(AT_FDCWD, RUNTIME_DIR "hourly", at, 0) &&
	       !utimensat(AT_FDCWD, RUNTIME_DIR "wx_now", at, 0));
	read_weather();
	assert(!strcmp(w_cond, cond) && temp_ok);
}
static void painted(void) /* the sky comes from another thread */
{
	bool done = false;
	for (int i = 0; i < 5000 && !done; i++) {
		pthread_mutex_lock(&sky_mu);
		done = !background || complete == requested;
		pthread_mutex_unlock(&sky_mu);
		if (!done)
			usleep(1000);
	}
	assert(done);
	advance(200);
}
static bool shows_seconds(int f) /* even when motion is off */
{
	return f == FACE_HORIZON || f == FACE_TANK || f == FACE_SHADOW || f == FACE_TOWN;
}
/* Tests count past the last face to the second versions. */
#define ALL_FACES (2 * N_FACES)
static bool pick(int f)
{
	if (f >= N_FACES && !two_versions(f - N_FACES))
		return false;
	cur_face = f % N_FACES;
	face_v2[cur_face] = f >= N_FACES;
	return true;
}
static void picture(uint32_t *out, int f, bool twelve, double at)
{
	pick(f);
	time_12h = twelve;
	wall = at;
	tm_now = *localtime(&(time_t){time(NULL)});
	render_face();
	painted();
	memcpy(out, wx_work, PW * PH * 4);
}
static int unlike(const uint32_t *a, const uint32_t *b)
{
	int n = 0;
	for (int i = 0; i < PW * PH; i++)
		n += a[i] != b[i];
	return n;
}
/* At half past nine the digits are the same on a 12 h and a 24 h clock, but the leading zero is not there. */
static void test_time_format(void)
{
	static uint32_t zero[PW * PH], none[PW * PH], again[PW * PH];
	struct tm t = tm_now;
	t.tm_hour = 9;
	t.tm_min = 30;
	t.tm_sec = 30;
	double at = mktime(&t);
	motion = false;
	sky("cloudy", "72°F  Weather\n79|61|72", "14|230|60|40\n", "1781604000|cloudy|71|55|10\n");
	for (int f = 0; f < ALL_FACES; f++) {
		if (!pick(f))
			continue;
		if (f >= N_FACES) { /* the versions share buffers and leave no trace in each other */
			picture(zero, f - N_FACES, true, at);
			picture(none, f, true, at);
			picture(again, f - N_FACES, true, at);
			assert(unlike(zero, none) > 8000 && !unlike(zero, again));
			picture(again, f, true, at);
			assert(!unlike(none, again));
		}
		picture(zero, f, false, at - 60);
		picture(zero, f, false, at);
		picture(none, f, true, at);
		picture(again, f, false, at);
		assert(unlike(zero, again) <= (shows_seconds(f) ? 2000 : 0));
		if (f == FACE_PULSE || f == FACE_SWARM || f == FACE_TANK || f == FACE_HALO || f == FACE_SHADOW || f == FACE_FLOAT)
			assert(unlike(zero, none) > 8000);
	}
	motion = time_12h = true;
}
static bool on_board(const char *s)
{
	board_fill();
	for (int i = 0; i < board_n; i++)
		if (strstr(board_msg[i], s))
			return true;
	return false;
}
static void test_details(void) /* the hours and the wind are optional, and go stale on their own */
{
	static const char temps[] = "72°F  Weather\n79|61|72";
	char text[2048];
	int n = 0;
	for (int h = 0; h < 24; h++)
		n += snprintf(text + n, sizeof text - n, "%ld|cloudy|70|5|9\n", (long)(wall / 3600 + h) * 3600);
	sky("cloudy", temps, "14|230|60|40\n", text);
	assert(wx_now.ok && wx_hours.n == 24 && on_board("DRY FOR THE NEXT DAY"));
	snprintf(text, sizeof text, "%ld|cloudy|70|5|9\n%ld|cloudy|70|5|9\n", (long)wall, (long)wall + 3600);
	sky("cloudy", temps, "14|230|60|40\n", text);
	assert(on_board("DRY FOR 2 HOURS") && !on_board("DAY"));
	/* Hours that are missing or unknown are not dry. */
	snprintf(text, sizeof text, "%ld|cloudy|70|5|9\n%ld|cloudy|70|5|9\n", (long)wall, (long)wall + 23 * 3600);
	sky("cloudy", temps, "14|230|60|40\n", text);
	assert(!on_board("DRY"));
	snprintf(text, sizeof text, "%ld|cloudy|70|5|9\n%ld|cloudy|70|-1|9\n%ld|cloudy|70|5|9\n", (long)wall,
		 (long)wall + 3600, (long)wall + 7200);
	sky("cloudy", temps, "14|230|60|40\n", text);
	assert(!on_board("DRY"));
	n = 0;
	for (int h = 0; h < 24; h++)
		n += snprintf(text + n, sizeof text - n, "%ld|cloudy|70|%d|9\n", (long)wall + h * 3600, h == 22 ? -1 : 5);
	sky("cloudy", temps, "14|230|60|40\n", text);
	assert(on_board("DRY FOR 22 HOURS") || on_board("DRY FOR 21 HOURS"));
	n = 0;
	for (int h = 0; h < 24; h++) /* fetched before the hour changed */
		n += snprintf(text + n, sizeof text - n, "%ld|cloudy|70|%d|9\n", (long)(wall / 3600 - 1 + h) * 3600, h ? 5 : -1);
	sky("cloudy", temps, "14|230|60|40\n", text);
	assert(!on_board("DAY") && on_board("DRY FOR 2"));
	/* Without motion the board stands still, on the alarm if there is one. */
	COPY(next_alarm_disp, "Wed 12:00 AM");
	board_fill();
	assert(!strcmp(board_msg[board_quiet], "72\xb0 ALARM WED 12:00 AM"));
	COPY(temperature, "-40°");
	board_fill();
	assert(strstr(board_msg[board_quiet], "  ALARM WED 12:00 AM  "));
	*next_alarm_disp = 0;
	board_fill();
	assert(!board_quiet && strstr(board_msg[0], "JUN"));
	snprintf(text, sizeof text, "%ld|rainy|70|90|9\n%ld|cloudy|70|5|9\n", (long)wall - 3700, (long)wall - 100);
	sky("cloudy", temps, "14|230|60|40\n", text);
	assert(!on_board("RAIN") && !on_board("DRY"));
	struct timespec old[2] = {{wall - WEATHER_MAX_AGE - 5}, {wall - WEATHER_MAX_AGE - 5}};
	assert(!utimensat(AT_FDCWD, RUNTIME_DIR "wx_now", old, 0));
	read_weather();
	assert(!wx_now.ok && wx_hours.n == 2 && temp_ok);
	unlink(RUNTIME_DIR "hourly");
	read_weather();
	assert(!wx_hours.n && temp_ok);
}
static void test_marks(void) /* a shape that ends between two rows of tiles marks both */
{
	static const float shape[] = {96, 20, 120, 20, 120, 2 * FX_T - .3f, 96, 2 * FX_T - .3f};
	uint32_t *below = &wx_work[2 * FX_T * PW + 104];
	memset(wx_occ, 0, sizeof wx_occ);
	memset(fx_new, 0, sizeof fx_new);
	*below = 0xff000000;
	fx_poly(shape, 4, 0xffffff, 1);
	assert(*below != 0xff000000 && fx_new[2][104 / FX_T]);
	fx_mark(0, -9, 9, -.2f);
	assert(fx_new[0][0]);
}
static void test_no_memory(void)
{
	static uint8_t ink[16] = {[5] = 255, [6] = 255};
	static const struct glyph dot = {.a = ink, .w = 4, .h = 4};
	no_memory = true;
	assert(!tank_edges(&dot));
	tank_digit(&dot, 400, 0, 0xffffff, 0, 0, TK_GLASS);
	no_memory = false;
	assert(tank_edges(&dot));
}
static void show_face(int f, double second)
{
	pick(f);
	wall = ceil(wall / 60) * 60 + second;
	tm_now = *localtime(&(time_t){time(NULL)});
	memset(fb, 0, PW * fix.line_length);
	render_face();
}
/* Every face, in weather that moves a lot, over a change of the minute. The framebuffer has no spare bytes. */
static void draw_faces(int part)
{
	static const char *const skies[] = {"lightning-rainy", "snowy", "fog", "partlycloudy"};
	assert(home_visible() && lv_obj_is_hidden(ring_panel));
	weather_bg = motion = true;
	for (int i = 0; i < 10; i++)
		assert(nixie_tube(i) && glyph("Black", 288, '0' + i)->w); /* or there is no time to check */
	for (int i = 0; i < 4; i++) {
		if (part >= 0 && part != i)
			continue;
		char text[4096];
		int n = 0;
		for (int h = 0; h < 24; h++)
			n += snprintf(text + n, sizeof text - n, "%ld|%s|%d|%d|%d\n",
				      (long)(wall / 3600 + h) * 3600, skies[i], 20 + h, h * 4, i ? h : 250);
		sky(skies[i], "72°F  Weather\n79|61|72", i ? "45|230|60|40\n" : "250|230|60|40\n", text);
		for (int f = 0; f < ALL_FACES; f++) {
			if (!pick(f))
				continue;
			show_face(f, 59.5);
			advance(1400);
			size_t lit = 0;
			for (int px = 0; px < PW * PH; px++)
				lit += (((uint32_t *)fb)[px] & 0xffffff) != 0;
			assert(lit > 5000);
			check_shown();
			if (i % 2)
				continue;
			/* The brightness panel dims the face behind it. The time must stay. */
			long before = glow();
			lv_display_trigger_activity(NULL);
			open_brightness();
			advance(400);
			assert(view == BRIGHTNESS);
			assert(glow() > before * .45 && glow() < before * .75);
			home();
			advance(200);
			assert(home_visible() && glow() > before * .8);
			check_shown();
		}
	}
	/* Forecasts nobody expects, network time that sets the clock back, and motion switched off. */
	static const char *const odd[][3] = {
	    {"72°F  Weather\n79|61|72", "14|230|60|40\n", "1781604000|cloudy|71|55|10\n"},
	    {"9999°F  Weather\n9999|-9999|9999", "2000000000|-5|900|-1\n",
	     "9223372036854775807|cloudy|71|55|10\n1781604000|rainy|2000000000|2000000000|2000000000\n"
	     "1781607600|rainy|-2000000000|-5|-5\n"},
	    {"-40°F  Weather\n-30|-50|-40", "nonsense", "nonsense"},
	};
	for (int i = 0; i < 3; i++) {
		if (part >= 0 && part != i)
			continue;
		for (int f = 0; f < ALL_FACES; f++) {
			if (!pick(f))
				continue;
			sky("cloudy", odd[i][0], odd[i][1], odd[i][2]);
			motion = true;
			show_face(f, 30);
			advance(200);
			wall -= 25;
			advance(200);
			assert(fx.clock >= 0 && fx.since >= 0);
			check_shown();
			motion = false;
			show_face(f, 30);
			painted();
			static uint32_t once[PW * PH];
			memcpy(once, wx_work, sizeof once);
			check_shown();
			/* Right the first time: nothing corrects it. */
			assert(shows_seconds(f) || !memcmp(once, wx_work, sizeof once));
			open_brightness();
			advance(100);
			home();
			painted();
			assert(home_visible() && (shows_seconds(f) || !memcmp(once, wx_work, sizeof once)));
			check_shown();
		}
	}
	motion = true;
	if (part < 0 || part == 3) {
		test_time_format();
		test_details();
		test_no_memory();
		test_marks();
	}
	unlink(RUNTIME_DIR "hourly");
	unlink(RUNTIME_DIR "wx_now");
	unlink(WEATHER_FILE);
}
static uint32_t pixel(int x, int y) /* what the panel shows there. Its red and blue are swapped */
{
	uint32_t c = ((uint32_t *)fb)[x * PH + PH - 1 - y];
	return (c & 255) << 16 | (c & 0xff00) | (c >> 16 & 255);
}
static uint32_t top_of_screen(void)
{
	uint32_t h = 0;
	for (int x = 0; x < PW; x++)
		for (int y = 0; y < 196; y++)
			h = h * 31 + pixel(x, y);
	return h;
}
static void expect(atomic_int *requests, int n)
{
	for (int tries = 0; *requests != n && tries < 1000; tries++)
		usleep(1000);
	assert(*requests == n);
}
/* Faces that hear: with music, then behind the buttons of a ringing alarm, over a change of the minute. */
static void listen_to_faces(void)
{
	int heard = 0;
	playing = true;
	for (int f = 0; f < ALL_FACES; f++) {
		if (!pick(f) || !face_ops[cur_face].hears)
			continue;
		heard++;
		dirty = true;
		advance(900);
		assert(snd.on && !snd.alarm && snd.live > .9f && snd.beats);
	}
	assert(heard == 64);
	for (int f = 0; f < ALL_FACES; f++) { /* the face can change while the alarm rings */
		if (!pick(f))
			continue;
		bool hears = face_ops[cur_face].hears;
		if (!f)
			fixture(ALARM_FILE, "state=ringing\noccurrence=a\nlabel=Morning\nmath_total=0\nsnoozes_left=-1\n");
		wall = ceil(wall / 60) * 60 + 59.5;
		advance(500);
		assert(ring_live() == hears && ring_shows_face == hears && !home_visible());
		assert(pixel(100, 300) == AMB && pixel(700, 300) == AMB && pixel(690, 416) == (hears ? CARD2 : pixel(690, 416)));
		uint32_t before = top_of_screen();
		advance(300);
		assert((before != top_of_screen()) == hears || !hears);
		assert(!hears || snd.alarm);
	}
	cur_face = FACE_PHASE;
	advance(300);
	int snoozed = snooze_requests, stopped = stop_requests;
	tap(400, 300, HOME);
	expect(&snooze_requests, snoozed + 1);
	press(83, 416, 100);
	press(381, 416, 100);
	press(710, 416, 100);
	release();
	expect(&stop_requests, stopped + 1);
	/* the keypad is a screen of its own */
	fixture(ALARM_FILE, "state=ringing\noccurrence=a\nlabel=Morning\nmath_idx=0\nmath_total=2\nmath_q=9 × 7 + 14\nsnoozes_left=1\n");
	advance(300);
	assert(ring_live());
	tap(560, 416, HOME);
	assert(solving && !ring_live() && pixel(4, 4) == pixel(796, 476));
	/* motion off, or silence: the old screen, and nothing keeps listening */
	fixture(ALARM_FILE, "state=ringing\noccurrence=b\nlabel=Morning\nmath_total=0\nsnoozes_left=-1\n");
	motion = false;
	advance(400);
	assert(!solving && !ring_live() && !ring_shows_face && ring_clock);
	motion = true;
	fixture(ALARM_FILE, "state=idle\n");
	playing = false;
	advance(4000);
	assert(home_visible() && !snd.on && snd.live < .01f);
}
/* Both versions of Phase draw with the same dots. None of the first one's are left in the second, moving or still. */
static int first_dots(void)
{
	int n = 0;
	for (int r = 0; r < PS_ROWS; r++)
		for (int c = 0; c < PS_COLS; c++)
			n += ps_lean[r][c] < -.01f;
	return n;
}
static void test_phase_dots(void)
{
	static uint32_t after[PW * PH], clean[PW * PH];
	playing = true;
	for (int still = 0; still < 2; still++) {
		motion = true;
		pick(FACE_PHASE);
		dirty = true;
		advance(900);
		assert(first_dots()); /* only the first version leans to the left */
		motion = !still;
		if (still) {
			picture(after, FACE_PHASE + N_FACES, true, wall);
			memset(ps_heat, 0, sizeof ps_heat);
			memset(ps_lean, 0, sizeof ps_lean);
			picture(clean, FACE_PHASE + N_FACES, true, wall);
			assert(!unlike(after, clean));
		} else {
			pick(FACE_PHASE + N_FACES);
			dirty = true;
			advance(60);
		}
		assert(!first_dots());
	}
	motion = true;
	playing = false;
	pick(FACE_STANDBY_BOLD);
	dirty = true;
	advance(4000);
}
static void expect_saved(const char *body)
{
	for (int tries = 0; !saves && tries < 2000; tries++)
		usleep(1000);
	assert(saves == 1 && !strcmp(saved, body));
	saves = 0;
}
/* Every face is in one folder. A folder opens, its faces can be chosen, and the readouts can be moved. */
static void test_folders(void)
{
	int seen[N_FACES] = {0};
	for (int i = 0; i < N_FOLDERS; i++) {
		assert(folders[i].n > 3 && folders[i].n <= 12);
		for (int k = 0; k < folders[i].n; k++)
			seen[folders[i].face[k]]++;
	}
	for (int i = 0; i < N_FACES; i++)
		assert(seen[i] == 1);
	saves = 0;
	cur_face = folders[0].face[1];
	settings(GALLERY);
	advance(60);
	tap(560, 170, GALLERY); /* the second folder */
	assert(open_folder == 1);
	tap(90, 42, GALLERY);
	assert(open_folder == -1);
	tap(200, 170, GALLERY);
	assert(open_folder == 0);
	tap(300, 140, HOME); /* its second face */
	char want[80];
	snprintf(want, sizeof want, "{\"face\":\"%s\"}", face_defs[folders[0].face[1]].id);
	expect_saved(want);

	settings(STYLE);
	advance(60);
	tap(575, 330, LAYOUT);
	assert(info_auto);
	tap(270, 335, LAYOUT); /* the date, below in the middle */
	expect_saved("{\"info\":\"bc,tr,bl,br\"}");
	fixture(UI_SETTINGS_FILE, "face=standby_bold\nweather_bg=0\ninfo=bc,tr,bl,br\n");
	advance(1200);
	assert(view == LAYOUT && !info_auto && info_place[0] == 4);
	tap(650, 196, LAYOUT); /* weather */
	assert(info_item == 1);
	tap(110, 335, LAYOUT); /* where high and low stand: they change places */
	expect_saved("{\"info\":\"bc,bl,tr,br\"}");
	tap(650, 430, LAYOUT);
	expect_saved("{\"info\":\"bc,off,bl,br\"}");
	tap(200, 430, LAYOUT);
	expect_saved("{\"info\":\"auto\"}");
	assert(!info_read("tl,tr,bl") && !info_read("auto") && info_place[0] == 4);
	fixture(UI_SETTINGS_FILE, "face=standby_bold\nweather_bg=0\ninfo=auto\n");
	advance(1200);
	assert(info_auto);
	info_item = 0;
	tap(95, 42, STYLE);
	tap(82, 42, HOME);
}
/* A face with two versions asks which. Every other one is chosen at once. */
static void test_versions(void)
{
	fixture(UI_SETTINGS_FILE, "face=carrier\nv2_faces=ferro,nixie,nonsense,,echo\nweather_bg=0\n");
	struct timespec at[2] = {{1781604600}, {1781604600}};
	assert(!utimensat(AT_FDCWD, UI_SETTINGS_FILE, at, 0));
	read_settings();
	assert(cur_face == FACE_CARRIER && !is_v2(FACE_CARRIER) && is_v2(FACE_FERRO) && is_v2(FACE_ECHO) && !is_v2(FACE_NIXIE));
	settings(GALLERY);
	open_folder = 5; /* Glitch: Mosh and Carrier have two versions, Signal, the last one, has not */
	settings(GALLERY);
	advance(120);
	tap(110, 136, VERSIONS);
	assert(version_of == folders[5].face[0] && two_versions(version_of) && !two_versions(FACE_SIGNAL));
	tap(90, 42, GALLERY);
	assert(open_folder == 5); /* back to where it was chosen */
	tap(303, 136, VERSIONS);
	assert(version_of == folders[5].face[1]);
	saves = 0;
	press(590, 250, 120);
	release();
	assert(home_visible());
	char want[96];
	snprintf(want, sizeof want, "{\"face\":\"%s\",\"version\":2}", face_defs[folders[5].face[1]].id);
	expect_saved(want);
	open_folder = -1;
	versions(FACE_FERRO);
	advance(120);
	fixture(UI_SETTINGS_FILE, "face=standby_bold\nv2_faces=\nweather_bg=0\n"); /* changed on the phone meanwhile */
	at[0].tv_sec = at[1].tv_sec = 1781604700;
	assert(!utimensat(AT_FDCWD, UI_SETTINGS_FILE, at, 0));
	read_settings();
	advance(120);
	assert(view == VERSIONS && version_of == FACE_FERRO && !is_v2(FACE_FERRO));
	home();
}
/* Without arguments everything. With 0 to 3 a quarter of the face checks, to run them side by side. */
int main(int argc, char **argv)
{
	char dir[] = "/tmp/clock-ui-XXXXXX";
	assert(mkdtemp(dir) && !chdir(dir));
	fixture(UI_SETTINGS_FILE, "face=standby_bold\nweather_bg=0\n");
	fixture(UI_ALARMS_FILE,
		"1|1|7|0|Weekdays|spotify|Wake up|1|chime.wav|spotify:playlist:x|Morning|hard|65|30\n");
	fixture(UI_SOUNDS_FILE, "chime.wav\n");
	fixture(ALARM_FILE, "state=idle\n");
	fixture(FORECAST_FILE, "sunny|Today|28|12\n");
	fix.line_length = PH * 4;
	var.xres = PH;
	fb_fd = -1;
	fb = calloc(PW, fix.line_length);
	assert(fb);
	static uint32_t buffers[2][PW * 60];
	lv_init();
	lv_tick_set_cb(tick_ms);
	init_ha_icons();
	lv_display_t *d = lv_display_create(PW, PH);
	lv_display_set_color_format(d, LV_COLOR_FORMAT_XRGB8888);
	lv_display_set_buffers(d, buffers[0], buffers[1], sizeof buffers[0], LV_DISPLAY_RENDER_MODE_PARTIAL);
	lv_display_set_flush_cb(d, flush_cb);
	setup_ui();
	lv_indev_t *touch = lv_indev_create();
	lv_indev_set_type(touch, LV_INDEV_TYPE_POINTER);
	lv_indev_set_read_cb(touch, read_pointer);
	advance(120);
	test_brightness();
	tap(340, 180, QUICK);
	tap(650, 380, STYLE);
	tap(715, 42, SYSTEM);
	test_wifi();
	fixture(HARDWARE_DIR "security", "0 0 0 0\nLocked\n");
	tap(600, 383, PRIVACY);
	tap(160, 160, PIN_ENTRY);
	for (int i = 0; i < 6; i++)
		tap(448, 125, PIN_ENTRY);
	tap(702, 403, PIN_ENTRY);
	assert(!*test_admin);
	for (int i = 0; i < 6; i++)
		tap(448, 125, PIN_ENTRY);
	tap(702, 403, PRIVACY);
	assert(!strcmp(test_admin, "create 111111 111111"));
	assert(!*pin_digits && !*pin_first);
	tap(555, 164, PRIVACY);
	assert(!strcmp(test_admin, "pair"));
	tap(86, 43, SYSTEM);
	fixture(HARDWARE_DIR "security", "1 0 0 0\nLocked\n");
	tap(600, 383, PRIVACY);
	tap(160, 160, PIN_ENTRY);
	tap(448, 125, PIN_ENTRY);
	tap(85, 35, PRIVACY);
	assert(!*pin_digits && !*pin_first);
	tap(160, 160, PIN_ENTRY);
	for (int i = 0; i < 6; i++)
		tap(448, 125, PIN_ENTRY);
	tap(702, 403, PRIVACY);
	assert(!strcmp(test_admin, "unlock 111111"));
	tap(86, 43, SYSTEM);
	fixture(HARDWARE_DIR "security", "1 900 0 0\nUnlocked\n");
	tap(600, 383, PRIVACY);
	tap(160, 160, PRIVACY);
	assert(!strcmp(test_admin, "lock"));
	tap(86, 43, SYSTEM);
	unlink(HARDWARE_DIR "security");

	tap(416, 44, GALLERY);
	tap(82, 42, HOME);
	press(330, 180, 800);
	release();
	assert(view == GALLERY);
	tap(95, 47, HOME);
	test_folders();
	press(150, 200, 120);
	for (int i = 1; i <= 6; i++)
		press(150 + i * 60, 200, 110);
	release();
	assert(!lv_obj_is_hidden(forecast_panel));
	tap(250, 310, HOME);
	assert(home_visible());
	tap(420, 120, QUICK);
	tap(154, 180, ALARMS);
	tap(355, 142, EDIT);
	tap(522, 415, LEVELS);
	tap(600, 176, EDIT);
	assert(!strcmp(draft.math, "easy"));
	tap(490, 181, SOUNDS);
	tap(635, 54, MUSIC);
	tap(420, 58, SEARCH);
	tap(75, 40, SOUNDS);
	tap(64, 30, EDIT);
	tap(78, 42, ALARMS);
	tap(80, 42, HOME);
	tap(340, 180, QUICK);
	tap(395, 180, MUSIC);
	for (int i = 0; i < 2; i++) {
		for (int tries = 0; !lv_obj_is_hidden(status_label) && tries < 200; tries++) {
			usleep(1000);
			responses();
		}
		assert(lv_obj_is_hidden(status_label));
		tap(300, 135, i == 0 ? TRACKS : ACTIONS);
	}
	for (int i = 0; i < 2; i++) {
		tap(200, 180, ACTIONS);
		const char *msg = i ? "Playing on Smart Clock" : "Spotify playback did not start";
		for (int tries = 0; strcmp(lv_label_get_text(toast_lbl), msg) && tries < 200; tries++) {
			usleep(1000);
			responses();
		}
		assert(play_requests == i + 1 && !strcmp(lv_label_get_text(toast_lbl), msg));
	}
	home();
	test_versions();
	swipe_up();
	fixture(
	    ALARM_FILE,
	    "state=ringing\nlabel=Morning\nmath_idx=1\nmath_total=3\nmath_q=9 × 7 + 14\nsnoozes_left=1\n");
	poll_alarm();
	advance(120);
	tap(560, 400, HOME);
	assert(solving);
	tap(453, 60, HOME);
	assert(!strcmp(answer, "1"));
	tap(470, 412, HOME);
	assert(!*answer);
	for (int rejected = 0; rejected <= 1; rejected++) {
		reject_answer = rejected;
		tap(453, 60, HOME);
		tap(713, 413, HOME);
		for (int tries = 0; answer_pending && tries < 100; tries++) {
			usleep(1000);
			responses();
		}
		assert(!answer_pending);
		assert(!strcmp(answer, rejected ? "1" : ""));
		assert(!strcmp(lv_label_get_text(feedback),
			       rejected ? "Could not stop. Try again." : "Not quite. Try again."));
	}
	fixture(
	    ALARM_FILE,
	    "state=snoozed\nlabel=Morning\nmath_idx=0\nmath_total=3\nmath_q=9 × 7 + 14\nsnoozes_left=0\n");
	poll_alarm();
	advance(120);
	tap(420, 120, QUICK);
	tap(154, 180, HOME);
	assert(!lv_obj_is_hidden(ring_panel));
	tap(560, 400, HOME);
	assert(solving);
	fixture(
	    ALARM_FILE,
	    "state=snoozed\nlabel=Morning\nmath_idx=1\nmath_total=3\nmath_q=5 × 8 + 11\nsnoozes_left=0\n");
	poll_alarm();
	advance(120);
	assert(solving && problem_index == 1 && !lv_obj_is_hidden(ring_panel));
	fixture(ALARM_FILE, "state=ringing\nlabel=Morning\nmath_total=0\nsnoozes_left=-1\n");
	poll_alarm();
	advance(120);
	tap(708, 416, HOME);
	usleep(50000);
	assert(!stop_requests);
	press(83, 416, 100);
	press(381, 416, 100);
	press(710, 416, 100);
	release();
	usleep(50000);
	assert(stop_requests == 1);
	fixture(ALARM_FILE, "state=idle\n");
	poll_alarm();
	home();
	advance(120);
	draw_faces(argc > 1 ? atoi(argv[1]) : -1);
	if (argc < 2 || atoi(argv[1]) == 3) {
		listen_to_faces();
		test_phase_dots();
	}
	unlink(ALARM_FILE);
	unlink(UI_SETTINGS_FILE);
	unlink(UI_ALARMS_FILE);
	unlink(UI_SOUNDS_FILE);
	unlink(FORECAST_FILE);
	assert(!chdir("/") && !rmdir(dir));
	puts("Touch navigation, Wi-Fi, brightness and forecast swipes, editor, math keypad, all faces, music and live alarm screens passed");
	return 0;
}
