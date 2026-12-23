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
#define time(x) test_time(x)
static atomic_int stop_requests;
static atomic_bool reject_answer;
static atomic_int play_requests, joins;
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
	if (!strcmp(method, "GET"))
		return strdup("DISCONNECTED\n");
	return strdup("{\"ok\": true}");
}
#include "main.c"
#undef main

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
static void check_shown(void) /* everything that was drawn has reached the panel */
{
	fx_redraw();
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			uint32_t c = wx_work[y * PW + x], p = ((uint32_t *)(fb + (size_t)x * fix.line_length))[PH - 1 - y];
			assert((p & 0xffffff) == ((c & 0xff00) | (c >> 16 & 255) | (c & 255) << 16));
		}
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
static void show_face(int f, double second)
{
	cur_face = f;
	wall = ceil(wall / 60) * 60 + second;
	tm_now = *localtime(&(time_t){time(NULL)});
	memset(fb, 0, PW * fix.line_length);
	render_face();
}
/* Every face, in weather that moves a lot, over a change of the minute. The framebuffer has no spare bytes. */
static void draw_faces(void)
{
	static const char *const skies[] = {"lightning-rainy", "snowy", "fog", "partlycloudy"};
	assert(home_visible() && lv_obj_is_hidden(ring_panel));
	weather_bg = motion = true;
	for (int i = 0; i < 4; i++) {
		char text[4096];
		int n = 0;
		for (int h = 0; h < 24; h++)
			n += snprintf(text + n, sizeof text - n, "%ld|%s|%d|%d|%d\n",
				      (long)(wall / 3600 + h) * 3600, skies[i], 20 + h, h * 4, i ? h : 250);
		sky(skies[i], "72°F  Weather\n79|61|72", i ? "45|230|60|40\n" : "250|230|60|40\n", text);
		for (int f = 0; f < N_FACES; f++) {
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
			assert(glow() > before * .45);
			home();
			advance(200);
			assert(home_visible() && glow() > before * .8);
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
		sky("cloudy", odd[i][0], odd[i][1], odd[i][2]);
		for (int f = 0; f < N_FACES; f++) {
			motion = true;
			show_face(f, 30);
			advance(200);
			wall -= 25;
			advance(200);
			assert(fx.clock >= 0 && fx.since >= 0);
			check_shown();
			motion = false;
			show_face(f, 30);
			advance(200);
			static uint32_t once[PW * PH];
			memcpy(once, wx_work, sizeof once);
			check_shown();
			/* Right the first time: nothing corrects it. These three show the seconds even then. */
			assert(f == FACE_HORIZON || f == FACE_TANK || f == FACE_SHADOW || !memcmp(once, wx_work, sizeof once));
		}
	}
	motion = true;
	unlink(RUNTIME_DIR "hourly");
	unlink(RUNTIME_DIR "wx_now");
	unlink(WEATHER_FILE);
}
int main(void)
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
	draw_faces();
	unlink(ALARM_FILE);
	unlink(UI_SETTINGS_FILE);
	unlink(UI_ALARMS_FILE);
	unlink(UI_SOUNDS_FILE);
	unlink(FORECAST_FILE);
	assert(!chdir("/") && !rmdir(dir));
	puts("Touch navigation, Wi-Fi, brightness and forecast swipes, editor, math keypad and all faces passed");
	return 0;
}
