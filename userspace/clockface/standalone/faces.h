/* A single painter thread owns the floating-point canvas. LVGL only reads completed frames. */
struct sky_job {
	int style;
	bool storm;
	struct tm tm;
	time_t rise, set, now;
	enum wx_kind kind;
	bool dark_sky;
	float day, celsius, wind;
};
enum { CLOUDS = 10, HORIZON, ORBIT, OWN_SKY = 100 /* + face_id */ };
/*
 * What makes a face move. All members are optional.
 *   paint   full-screen art into out[], on the painter thread (paint.h). Slow work belongs here.
 *   every   seconds between repaints. 0 repaints only when the weather or day/night changes.
 *   layout  creates the LVGL objects of a new face on `face`, on every minute or data change.
 *   step    one animation frame, see fx.h
 *   ms      wanted frame period, raised automatically when the CPU is too slow
 *   scene   also run the shared snow/rain/star particles over the art
 *   hears   follows what the speaker plays (sound.h), and keeps going behind the buttons of a ringing alarm
 */
struct face_op {
	void (*paint)(uint32_t *out, const struct sky_job *j);
	int every;
	void (*layout)(void);
	void (*step)(void);
	int ms;
	bool scene, hears;
};
static const struct face_op face_ops[N_FACES];
static void (*face_step(int f))(void); /* the calm or the wild version */
static int face_ms(int f);
static void (*face_paint(int f))(uint32_t *out, const struct sky_job *j);
static pthread_mutex_t sky_mu = PTHREAD_MUTEX_INITIALIZER;
static pthread_cond_t sky_cond = PTHREAD_COND_INITIALIZER;
static struct sky_job sky_job;
static unsigned requested, complete, shown;
static uint32_t sky_result[PW * PH];
static time_t sunrise, sunset;
static lv_obj_t *background, *anim_icon;
static bool animate_clock(void)
{
	return motion && (!night || ring_live());
}
/* A face that hears stays on screen while the alarm rings, so that it can move with the alarm. */
static bool ring_live(void)
{
	return motion && face_ops[cur_face].hears && !strcmp(alarm_state, "ringing") && !solving && ring_panel &&
	       !lv_obj_is_hidden(ring_panel);
}
static void *paint_sky(void *unused)
{
	static uint32_t tmp[PW * PH];
	if (nice(10) == -1 && errno)
		perror("nice");
	unsigned seen = 0;
	for (;;) {
		pthread_mutex_lock(&sky_mu);
		while (requested == seen)
			pthread_cond_wait(&sky_cond, &sky_mu);
		struct sky_job j = sky_job;
		seen = requested;
		pthread_mutex_unlock(&sky_mu);
		switch (j.style) {
		case HORIZON: {
			bool moon = j.now < j.rise || j.now >= j.set;
			double t = moon ? (j.now < j.rise ? j.now + 86400 - j.set : j.now - j.set) /
					      (double)(86400 - j.set + j.rise)
					: (j.now - j.rise) / (double)(j.set - j.rise);
			face_horizon(tmp,
				     moon	? &SKY_NIGHT
				     : t < 0.60 ? &SKY_DAWN
						: &SKY_DUSK,
				     clampf(t, 0, 1), moon,
				     fmod(j.now / 86400.0 - 10962.76, 29.530588) / 29.530588,
				     moon ? 0 : .56f);
			break;
		}
		case ORBIT:
			face_orbit(tmp, (j.tm.tm_hour % 12 + j.tm.tm_min / 60.f) / 12.f, j.tm.tm_min / 60.f);
			break;
		case WX_SNOW:
			sc_snow(tmp);
			break;
		case WX_RAIN:
		case CLOUDS:
			sc_rain(tmp, j.storm);
			break;
		case WX_STARS:
			sc_stars(tmp);
			break;
		case WX_SUN:
			sc_sun(tmp);
			break;
		default:
			if (j.style < OWN_SKY)
				continue;
			face_paint(j.style - OWN_SKY)(tmp, &j);
		}
		pthread_mutex_lock(&sky_mu);
		if (seen == requested) {
			memcpy(sky_result, tmp, sizeof tmp);
			complete = seen;
		}
		pthread_mutex_unlock(&sky_mu);
	}
	return NULL;
}
static bool sun_times(time_t now, time_t *rise, time_t *set)
{
	if (sunrise < sunset && sunset - sunrise < 86400 && llabs(now - sunrise) < 86400) {
		*rise = sunrise;
		*set = sunset;
		return true;
	}
	struct tm day = tm_now;
	day.tm_sec = day.tm_min = 0;
	day.tm_hour = 6;
	*rise = mktime(&day);
	*set = *rise + 43200;
	return false;
}
/* Fill in everything a step() or paint() may want to know, apart from the clock itself. */
static void fx_facts(time_t now)
{
	time_t rise, set;
	sun_times(now, &rise, &set);
	fx.dark_sky = now < rise || now >= set;
	fx.day = fx.dark_sky ? (now < rise ? now + 86400 - set : now - set) / (float)(86400 - set + rise)
			     : (now - rise) / (float)(set - rise);
	fx.kind = weather_bg ? kind_of(w_cond) : WK_NONE;
	fx.celsius = clampf(!temp_ok ? 18 : *temp_unit == 'F' ? (temp_now - 32) / 1.8f : temp_now, -70, 70);
	fx.wind = wx_now.ok ? wx_now.wind : fx.kind == WK_WIND || fx.kind == WK_STORM ? 34 : 9;
	fx.still = !animate_clock();
	fx.ring = ring_live();
}
static void backdrop(void)
{
	static lv_image_dsc_t art = {.header = {.magic = LV_IMAGE_HEADER_MAGIC,
						.cf = LV_COLOR_FORMAT_XRGB8888,
						.w = PW,
						.h = PH,
						.stride = PW * 4},
				     .data = (const uint8_t *)wx_bg,
				     .data_size = sizeof wx_bg};
	int sc = WX_NONE;
	bool storm = strstr(w_cond, "lightning") != NULL;
	if (weather_bg && !night && supports_weather() && *w_cond) {
		if (strstr(w_cond, "snow") || !strcmp(w_cond, "hail"))
			sc = WX_SNOW;
		else if (strstr(w_cond, "rain") || storm || !strcmp(w_cond, "pouring"))
			sc = WX_RAIN;
		else if (strstr(w_cond, "night"))
			sc = WX_STARS;
		else if (!strcmp(w_cond, "sunny") || !strcmp(w_cond, "partlycloudy"))
			sc = WX_SUN;
		else
			sc = CLOUDS;
	}
	int style = sc;
	if (cur_face == FACE_HORIZON) {
		style = HORIZON;
		if (sc != WX_RAIN && sc != WX_SNOW)
			sc = WX_NONE;
	}
	if (cur_face == FACE_ORBIT) {
		style = ORBIT;
		if (sc == WX_SUN)
			sc = WX_NONE;
	}
	const struct face_op *op = &face_ops[cur_face];
	if (op->paint)
		style = OWN_SKY + cur_face + (is_v2(cur_face) ? N_FACES : 0);
	else if (op->layout)
		style = 0;
	if (sc == CLOUDS || (op->layout && (!op->scene || (sc != WX_SNOW && sc != WX_RAIN))))
		sc = WX_NONE;
	if (sc != wx_scene)
		wx_init(sc, 1);
	fx_live = op->step != NULL;
	time_t now = time(NULL);
	fx_facts(now);
	time_t rise, set;
	sun_times(now, &rise, &set);
	pthread_mutex_lock(&sky_mu);
	bool change = style != sky_job.style || storm != sky_job.storm;
	if (style == ORBIT)
		change |= now / 60 != sky_job.now / 60;
	if (style == HORIZON)
		change |= now / 300 != sky_job.now / 300 || rise != sky_job.rise || set != sky_job.set;
	if (style >= OWN_SKY)
		change |= fx.kind != sky_job.kind || fx.dark_sky != sky_job.dark_sky ||
			  fabsf(fx.celsius - sky_job.celsius) > 1.5f ||
			  (op->every && now / op->every != sky_job.now / op->every);
	if (change) {
		if (style != sky_job.style)
			memset(wx_bg, 0, sizeof wx_bg);
		sky_job = (struct sky_job){style,   storm,	 tm_now, rise,	     set,    now,
					   fx.kind, fx.dark_sky, fx.day, fx.celsius, fx.wind};
		++requested;
		pthread_cond_signal(&sky_cond);
	}
	pthread_mutex_unlock(&sky_mu);
	background = NULL;
	if (style) {
		background = lv_image_create(face);
		lv_image_set_src(background, &art);
	}
}
static double fx_entered, fx_changed;
static double fx_now(void) /* network time may set the clock back while a face is up */
{
	double now = fx_clock();
	if (now < fx_entered)
		fx_entered = now;
	if (now < fx_changed)
		fx_changed = 0;
	return now;
}
static void fx_draw(void)
{
	fx_restore();
	face_step(cur_face)();
}
static void fx_frame(float dt)
{
	static bool listening;
	bool hears = fx_live && face_ops[cur_face].hears && !fx.still;
	crew_call(hears && snd.on);
	if (hears && dt > 0) {
		snd_tick(dt, !strcmp(alarm_state, "ringing"));
		ear_tick(dt, fx.t, fx.wind);
	} else if (listening && !hears)
		snd_off();
	listening = hears;
	if (fx_live) {
		bool over = !lv_obj_is_hidden(toast_box) || !lv_obj_is_hidden(vol_panel) || !lv_obj_is_hidden(np_pill);
		fx_front_end = over ? 364 : PH;
		double now = fx_now();
		fx.clock = fx.still ? 20 : now - fx_entered;
		fx.t = fmod(fx.clock, 7200);
		fx.dt = dt;
		fx.sec = fmod(now, 60);
		fx.since = fx.still ? 1000 : fminf(now - fx_changed, 1000);
	}
	wx_between = fx_live ? fx_draw : fx_restore;
	wx_step(dt, push_fb);
	fx_push(push_fb);
}
static void fx_redraw(void)
{
	fx_frame(0);
}
static void step_scene(lv_timer_t *timer)
{
	if (!home_visible() && !ring_live()) {
		crew_call(false);
		return;
	}
	pthread_mutex_lock(&sky_mu);
	if (background && complete == requested && shown != complete) {
		shown = complete;
		memcpy(wx_bg, sky_result, sizeof wx_bg);
		lv_obj_invalidate(background);
	}
	pthread_mutex_unlock(&sky_mu);
	bool moving = fx_live && !fx.still;
	if ((night && !ring_live()) || (!moving && (!wx_scene || shown != requested))) {
		crew_call(false);
		return;
	}
	static uint32_t last, window;
	static double cpu;
	static float slow = 1;
	static int face_seen = -1;
	struct timespec ts;
	uint32_t now = tick_ms();
	int want = moving	 ? face_ms(cur_face)
		   : wx_scene == WX_STARS || wx_scene == WX_SUN ? 100
							       : 67;
	if (moving && fx.since < 2) /* digits are rolling */
		want = LV_MIN(want, 33);
	clock_gettime(CLOCK_THREAD_CPUTIME_ID, &ts);
	double used = ts.tv_sec * 1000. + ts.tv_nsec / 1e6;
	int drawn = cur_face + (is_v2(cur_face) ? N_FACES : 0);
	if (face_seen != drawn) {
		face_seen = drawn;
		slow = 1;
		window = now;
		cpu = used;
	}
	/* Leave room for touch, audio and the daemon: at most ~45% of one of the four cores for a moving face, and
	 * ~60% when others help, as the players then have a core of their own. */
	if (now - window > 4000) {
		double load = (used - cpu) / (now - window), limit = !moving ? .12 : crew > 1 ? .6 : .45;
		if (load > limit)
			slow = fminf(slow * 1.25f, 3);
		else if (load < limit * .6 && slow > 1)
			slow = fmaxf(slow / 1.12f, 1);
		cpu = used;
		window = now;
	}
	lv_timer_set_period(timer, want * slow);
	fx_frame(fminf((now - last) / 1000.f, .25f));
	last = now;
	ioctl(fb_fd, FBIOPAN_DISPLAY, &var);
}
static void weather_icon_at(lv_obj_t *p, int x, int y, int large)
{
	if (!*w_cond)
		return;
	int idx = find_icon_idx(w_cond);
	lv_obj_t *o;
	if (icon_style == STYLE_METEOCONS && !night) {
		static uint32_t pixels[96 * 96];
		int sz = large ? 96 : 56;
		o = anim_icon = lv_lottie_create(p);
		lv_lottie_set_buffer(o, sz, sz, pixels);
		lv_lottie_set_src_data(o, weather_icons[idx].lottie,
				       weather_icons[idx].lottie_end - weather_icons[idx].lottie + 1);
	} else {
		o = lv_image_create(p);
		lv_image_set_src(o, &ha_dsc[idx][large]);
	}
	lv_obj_set_pos(o, x, y);
}
static bool rolling; /* render_face() is drawing a new minute */
static void roll(lv_obj_t *l, bool in, int delay);
static void digits(lv_obj_t *p, const char *weight, int size, const char *s, int cx, int top, double step,
		   double colon, uint32_t color)
{
	const lv_font_t *f = font(weight, size);
	double w = 0;
	for (const char *q = s; *q; q++)
		w += (*q == ':' ? colon : step) * size;
	double x = cx - w / 2;
	int asc = lv_font_get_line_height(f) - f->base_line;
	int n = 0, at = 0; /* which of the four digits of the time comes next */
	for (const char *q = s; *q; q++)
		n += *q != ':';
	at = n == 2 && !strncmp(s, fx.now + 2, 2) && color == W_ ? 2 : n == 2 ? 0 : 4 - n;
	for (int k = 0; s[k]; k++) {
		double cw = (s[k] == ':' ? colon : step) * size;
		char str[2] = {s[k], 0};
		lv_obj_t *l = text_at(p, f, color, str, LV_ALIGN_TOP_LEFT, x + cw / 2 - size * .45,
				      top - asc + .727 * size - (s[k] == ':' ? .09 * size : 0));
		lv_obj_set_width(l, size * .9);
		lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
		if (s[k] != ':' && p == face) {
			if (rolling && fx.was[at] != fx.now[at]) {
				char gone[2] = {fx.was[at], 0};
				if (at || !time_12h || *gone != '0') {
					lv_obj_t *o = text_at(p, f, color, gone, LV_ALIGN_TOP_LEFT, x + cw / 2 - size * .45,
							      top - asc + .727 * size);
					lv_obj_set_width(o, size * .9);
					lv_obj_set_style_text_align(o, LV_TEXT_ALIGN_CENTER, 0);
					roll(o, false, (3 - at) * 70);
				}
				roll(l, true, (3 - at) * 70);
			}
			at++;
		}
		x += cw;
	}
}
static lv_point_precise_t line_points[80][2], orbit_path[241];
static lv_obj_t *hands[2];
static int nlines;
static void aim(lv_obj_t *l, int idx, double deg, int r0, int r1)
{
	double a = (deg - 90) * M_PI / 180;
	lv_point_precise_t *p = line_points[idx];
	p[0].x = 240 + cos(a) * r0;
	p[0].y = 240 + sin(a) * r0;
	p[1].x = 240 + cos(a) * r1;
	p[1].y = 240 + sin(a) * r1;
	lv_line_set_points(l, p, 2);
	lv_obj_invalidate(l);
}
static lv_obj_t *line_at(double deg, int r0, int r1, int width, uint32_t c)
{
	lv_obj_t *l = lv_line_create(face);
	lv_obj_set_style_line_color(l, lv_color_hex(c), 0);
	lv_obj_set_style_line_width(l, width, 0);
	lv_obj_set_style_line_rounded(l, true, 0);
	aim(l, nlines++, deg, r0, r1);
	return l;
}
static void update_hands(void)
{
	if (cur_face == FACE_WATCH_ANALOG) {
		aim(hands[0], nlines - 2, (tm_now.tm_hour + tm_now.tm_min / 60.) * 30, 0, 112);
		aim(hands[1], nlines - 1, tm_now.tm_min * 6, 0, 190);
	}
}
static void analog(void)
{
	const char *arabic[] = {"12", "1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11"};
	const char *cal[] = {"▽", "I", "II", "", "4", "5", "", "7", "8", "", "X", "XI"};
	nlines = 0;
	for (int i = 0; i < 60; i++)
		line_at(i * 6, i % 5 ? 214 : 204, 222, i % 5 ? 2 : 6,
			i % 5	 ? 0x74747f
			: i % 15 ? W_
				 : cur_accent);
	for (int i = 0; i < 12; i++) {
		double a = (i * 30 - 90) * M_PI / 180;
		if (california && i % 3 == 0)
			line_at(i * 30, 152, 184, 13, i ? W_ : cur_accent);
		else
			text_at(face, semi(46), W_, california ? cal[i] : arabic[i], LV_ALIGN_CENTER,
				-160 + cos(a) * 168, sin(a) * 168);
	}
	hands[0] = line_at(0, 0, 112, 16, W_);
	hands[1] = line_at(0, 0, 190, 12, W_);
	box(face, 231, 231, 18, 18, cur_accent, 10);
	update_hands();
	title(face, 514, 62, 274, today, 56, W_);
	weather_icon_at(face, 514, 204, 0);
	title(face, 586, 207, 192, temperature, 42, W_);
	if (*w_cond)
		title(face, 514, 268, 274, strstr(w_text, "  ") ? strstr(w_text, "  ") + 2 : "", 26, G_);
	title(face, 514, 304, 274, hi_lo, 26, G_);
	title(face, 514, 378, 274, next_alarm_disp, 32, AMB);
}
static void seconds_track(void)
{
	double len = 640 + 2 * M_PI * 218;
	for (int i = 0; i <= 240; i++) {
		double d = len * i / 240, x = 0, y = 0;
		if (d < 160) {
			x = d;
			y = -218;
		} else if (d < 160 + M_PI * 218) {
			double a = (d - 160) / 218 - M_PI / 2;
			x = 160 + 218 * cos(a);
			y = 218 * sin(a);
		} else if (d < 480 + M_PI * 218) {
			x = 320 + M_PI * 218 - d;
			y = 218;
		} else if (d < len - 160) {
			double a = (d - 480 - M_PI * 218) / 218 + M_PI / 2;
			x = -160 + 218 * cos(a);
			y = 218 * sin(a);
		} else {
			x = d - len;
			y = -218;
		}
		orbit_path[i] = (lv_point_precise_t){400 + x, 240 + y};
	}
}
static void flap_frame(void *obj, int32_t v)
{
	lv_obj_t *flap = obj;
	int h = abs(v) * 158 / 100;
	lv_obj_set_height(flap, h);
	lv_obj_set_y(flap, v < 0 ? 158 - h : 158);
	lv_obj_set_hidden(lv_obj_get_child(flap, 0), v >= 0);
	lv_obj_set_hidden(lv_obj_get_child(flap, 1), v < 0);
	lv_obj_set_style_bg_color(flap, lv_color_hex(v < 0 ? 0x37322e : 0x211d1a), 0);
}
static void flip_card(int i, char old, char now, bool animate)
{
	int x = 20 + i * 186 + (i >= 2 ? 26 : 0);
	lv_obj_t *card = box(face, x, 26, 176, 316, 0x302b27, 16);
	lv_obj_set_style_clip_corner(card, true, 0);
	box(card, 0, 158, 176, 158, 0x211d1a, 0);
	char val[] = {now, 0}, prev[] = {old, 0};
	const lv_font_t *f = font("BarlowCondensed-SemiBold", 340);
	int y = 158 + 119 - (lv_font_get_line_height(f) - f->base_line);
	text_at(card, f, 0xf6ecd8, val, LV_ALIGN_TOP_MID, 0, y);
	if (animate) {
		lv_obj_t *bottom = box(card, 0, 158, 176, 158, 0x211d1a, 0);
		text_at(bottom, f, 0xf6ecd8, prev, LV_ALIGN_TOP_MID, 0, y - 158);
		lv_obj_t *flap = box(card, 0, 0, 176, 158, 0x36322d, 0);
		text_at(flap, f, 0xf6ecd8, prev, LV_ALIGN_TOP_MID, 0, y);
		text_at(flap, f, 0xf6ecd8, val, LV_ALIGN_TOP_MID, 0, y - 158);
		flap_frame(flap, -100);
		lv_anim_t a;
		lv_anim_init(&a);
		lv_anim_set_var(&a, flap);
		lv_anim_set_values(&a, -100, 100);
		lv_anim_set_exec_cb(&a, flap_frame);
		lv_anim_set_duration(&a, 500);
		lv_anim_set_delay(&a, (3 - i) * 83);
		lv_anim_start(&a);
	}
	box(card, 0, 156, 176, 5, 0x0b0907, 0);
}
static lv_image_dsc_t *nixie_tube(int d)
{
	static lv_image_dsc_t tubes[10];
	lv_image_dsc_t *desc = &tubes[d];
	if (!desc->data) {
		char path[256];
		size_t n = 0;
		snprintf(path, sizeof path, ART_DIR "nixie/tube_%d.raw", d);
		void *bytes = read_file(path, &n);
		if (!bytes || n != 176 * 420 * 4) {
			free(bytes);
			return NULL;
		}
		*desc = (lv_image_dsc_t){.header = {.magic = LV_IMAGE_HEADER_MAGIC,
						    .cf = LV_COLOR_FORMAT_XRGB8888,
						    .w = 176,
						    .h = 420,
						    .stride = 704},
					 .data = bytes,
					 .data_size = n};
	}
	return desc;
}
static void nixie_spin(void *img, int32_t v)
{
	lv_image_dsc_t *desc = nixie_tube(((intptr_t)lv_obj_get_user_data(img) + v * 7) % 10);
	if (desc && lv_image_get_src(img) != desc)
		lv_image_set_src(img, desc);
}
static void nixie(int i, int d, bool animate)
{
	lv_image_dsc_t *desc = nixie_tube(d);
	if (!desc)
		return;
	lv_obj_t *img = lv_image_create(face);
	lv_image_set_src(img, desc);
	lv_obj_set_pos(img, 24 + i * 172 + (i >= 2 ? 60 : 0), 0);
	if (animate) { /* run through the other cathodes first, as real clocks do to keep them clean */
		lv_obj_set_user_data(img, (void *)(intptr_t)d);
		lv_anim_t a;
		lv_anim_init(&a);
		lv_anim_set_var(&a, img);
		lv_anim_set_values(&a, 11, 0);
		lv_anim_set_exec_cb(&a, nixie_spin);
		lv_anim_set_duration(&a, 900);
		lv_anim_set_delay(&a, (3 - i) * 110);
		lv_anim_start(&a);
	}
}
#include "faces_lab.h"
#include "faces_story.h"
#include "faces_motion.h"
#include "faces_astra.h"
#include "faces_sound.h"
#include "faces_stage.h"
#include "faces_meter.h"
#include "faces_glitch.h"
#include "kit.h"
#include "faces_liquid.h"
#include "faces_print.h"
#include "faces_form.h"
#include "faces_code.h"
#include "faces_player.h"
#include "faces_wild_a.h"
#include "faces_wild_b.h"
static void render_face(void)
{
	static char old[6];
	static int previous = -1, version, turn;
	static bool rang;
	if (version != is_v2(cur_face)) { /* the two share buffers: neither may trust what it left there */
		version = is_v2(cur_face);
		turn = (turn + 1) % 26;
		previous = -1;
	}
	bool changing = previous == cur_face && animate_clock() && (home_visible() || ring_live());
	if (previous != cur_face) {
		fx_entered = fx_clock();
		fx_changed = 0;
	}
	if (previous != cur_face || rang != ring_live())
		fx_key_size = 0; /* the still layer was another face's, or somewhere else */
	rang = ring_live();
	lv_obj_clean(face);
	foot = mod_sp_lbl = anim_icon = NULL;
	backdrop();
	char hour[8], mins[8], four[8], date[64], detail[130];
	int h = time_12h ? ((tm_now.tm_hour + 11) % 12 + 1) : tm_now.tm_hour;
	snprintf(hour, sizeof hour, "%02d", h);
	snprintf(mins, sizeof mins, "%02d", tm_now.tm_min);
	snprintf(four, sizeof four, "%02d%02d%c", h, tm_now.tm_min, (time_12h ? 'a' : 'A') + turn); /* what else the picture of the time depends on */
	changing = changing && strncmp(old, four, 4);
	COPY(fx.was, changing || fx_now() - fx_changed < 5 ? fx.was : four);
	if (changing) {
		COPY(fx.was, old);
		fx_changed = fx_clock();
	}
	COPY(fx.now, four);
	rolling = changing;
	strftime(date, sizeof date, "%A, %B %e", &tm_now);
	if (face_ops[cur_face].layout) {
		if (!fx.ring)
			(is_v2(cur_face) && wild_ops[cur_face].layout ? wild_ops[cur_face].layout : face_ops[cur_face].layout)();
		previous = cur_face;
		COPY(old, four);
		return;
	}
	switch (cur_face) {
	case FACE_WATCH_ANALOG:
		analog();
		break;
	case FACE_WATCH_MODULAR: {
		digits(face, "Bold", 236, hour, 186, 46, .62, .2, cur_accent);
		digits(face, "Bold", 236, mins, 186, 262, .62, .2, W_);
		lv_obj_t *p = box(face, 384, 24, 392, 200, CARD, 28);
		weather_icon_at(p, 16, 12, 1);
		title(p, 128, 10, 140, temperature, 68, W_);
		title(p, 130, 84, 244, strstr(w_text, "  ") ? strstr(w_text, "  ") + 2 : "Weather", 24, G_);
		if (temp_ok) {
			char hl[24];
			snprintf(hl, sizeof hl, "%d°\n%d°", temp_hi, temp_lo);
			text_at(p, f_tiny, G_, hl, LV_ALIGN_TOP_RIGHT, -22, 18);
		}
		bind_click(p, quick_action, 2);
		p = box(face, 384, 240, 188, 216, CARD, 28);
		bind_click(p, quick_action, 0);
		text_at(p, &lv_font_montserrat_28, AMB, LV_SYMBOL_BELL, LV_ALIGN_TOP_LEFT, 20, 20);
		title(p, 18, 106, 160, *next_alarm_disp ? next_alarm_disp : "Alarms", 24, W_);
		title(p, 18, 155, 160, today, 23, G_);
		p = box(face, 588, 240, 188, 216, CARD, 28);
		bind_click(p, quick_action, 1);
		text_at(p, &lv_font_montserrat_28, GRN, LV_SYMBOL_AUDIO, LV_ALIGN_TOP_LEFT, 20, 20);
		mod_sp_lbl = title(p, 18, 106, 154, media_active() ? media.title : "Spotify", 25, W_);
		title(p, 18, 155, 154, "Music", 23, G_);
		break;
	}
	case FACE_ORBIT:
		seconds_track();
		digits(face, "Bold", 196, walltime, 400, 148, .62, .27, W_);
		if (*w_cond) {
			weather_icon_at(face, 326, 72, 0);
			text_at(face, semi(40), W_, temperature, LV_ALIGN_TOP_LEFT, 394, 78);
		}
		snprintf(detail, sizeof detail, *next_alarm_disp ? "%.24s    " LV_SYMBOL_BELL " %.90s" : "%.24s", today, next_alarm_disp);
		text_at(face, semi(29), G_, detail, LV_ALIGN_TOP_MID, 0, 316);
		break;
	case FACE_HORIZON:
		digits(face, "SemiBold", 212, walltime, 400, 148, .62, .27, W_);
		break;
	case FACE_CLASSIC:
		digits(face, "Light", 240, walltime, 400, 110, .62, .27, W_);
		break;
	case FACE_NUMERALS_DUO:
		digits(face, "Black", 300, hour, 205, 84, .63, .2, cur_accent);
		digits(face, "Black", 300, mins, 595, 84, .63, .2, W_);
		break;
	case FACE_FLOAT: /* float_step() */
		break;
	case FACE_STANDBY_NIGHT:
		digits(face, "Medium", 270, walltime, 400, 100, .60, .27, RED);
		break;
	case FACE_FLIP:
	case FACE_NIXIE:
		for (int i = 0; i < 4; i++) {
			bool animate = changing && old[i] != four[i];
			if (cur_face == FACE_FLIP)
				flip_card(i, old[i], four[i], animate);
			else
				nixie(i, four[i] - '0', animate);
		}
		break;
	default:
		digits(face, "ExtraBold", 264, walltime, 400, 84, .63, .29, cur_accent);
		break;
	}
	previous = cur_face;
	COPY(old, four);
	if (cur_face == FACE_ORBIT || cur_face == FACE_WATCH_ANALOG || cur_face == FACE_WATCH_MODULAR)
		return;
	if (cur_face == FACE_FLIP) {
		board_fill();
		return;
	}
	int y = cur_face == FACE_NIXIE ? 420 : cur_face == FACE_HORIZON ? 404 : 360;
	uint32_t col = cur_face == FACE_NIXIE ? 0xd89a68 : W_;
	if (wm_info("SemiBold", 27, cur_face == FACE_STANDBY_NIGHT ? 0xc42a20 : col, y, true)) {
		if (!lv_obj_is_hidden(np_pill) && cur_face != FACE_NIXIE)
			lv_obj_set_hidden(foot, true);
		return;
	}
	foot = box(face, 0, y, 800, 66, 0, 0);
	lv_obj_set_style_bg_opa(foot, 0, 0);
	if (cur_face == FACE_CLASSIC) {
		snprintf(detail, sizeof detail, *w_text ? "%s   ·   %s" : "%s", date, w_text);
		text_at(foot, semi(strlen(detail) > 44 ? 28 : 32), 0xe4e4ea, detail, LV_ALIGN_CENTER, 0, 0);
		if (*next_alarm_disp) {
			snprintf(detail, sizeof detail, LV_SYMBOL_BELL "  %s", next_alarm_disp);
			text_at(face, semi(26), 0xe4e4ea, detail, LV_ALIGN_TOP_MID, 0, 36);
		}
	} else if (cur_face == FACE_STANDBY_NIGHT) {
		snprintf(detail, sizeof detail, "%.40s%s%s%s", w_text, *w_text && *next_alarm_disp ? "        " : "",
			 *next_alarm_disp ? LV_SYMBOL_BELL "  " : "", next_alarm_disp);
		text_at(foot, semi(32), 0xc42a20, detail, LV_ALIGN_CENTER, 0, -8);
	} else {
		char left[96];
		snprintf(left, sizeof left, "%s%s", today,
			 !time_12h		? ""
			 : tm_now.tm_hour >= 12 ? "   PM"
						: "   AM");
		text_at(foot, semi(30), col, left, LV_ALIGN_LEFT_MID, 26, 0);
		if (cur_face == FACE_HORIZON && sunrise && sunset) {
			bool day = time(NULL) >= sunrise && time(NULL) < sunset;
			time_t t = day ? sunset : sunrise;
			char timebuf[40];
			strftime(timebuf, sizeof timebuf, time_12h ? "%l:%M" : "%H:%M", localtime(&t));
			snprintf(detail, sizeof detail, "%s %s", day ? "Sunset" : "Sunrise", timebuf + (*timebuf == ' '));
			text_at(face, semi(26), 0xffe2b8, detail, LV_ALIGN_TOP_MID, 0, 84);
		}
		if (*w_cond) {
			weather_icon_at(foot, 313, 5, 0);
			text_at(foot, semi(34), col, temperature, LV_ALIGN_CENTER, 25, 0);
		}
		if (*next_alarm_disp) {
			snprintf(detail, sizeof detail, LV_SYMBOL_BELL "  %s", next_alarm_disp);
			text_at(foot, semi(27), col, detail, LV_ALIGN_RIGHT_MID, -24, 0);
		}
	}
	if (!lv_obj_is_hidden(np_pill) && cur_face != FACE_NIXIE)
		lv_obj_set_hidden(foot, true);
}

static const struct face_op face_ops[N_FACES] = {
    [FACE_STANDBY_BOLD] = {.step = bold_step, .ms = 33},
    [FACE_STANDBY_NIGHT] = {.step = night_step, .ms = 100},
    [FACE_WATCH_MODULAR] = {.step = modular_step, .ms = 50},
    [FACE_NUMERALS_DUO] = {.step = duo_step, .ms = 50},
    [FACE_WATCH_ANALOG] = {.step = analog_step, .ms = 33},
    [FACE_CLASSIC] = {.step = classic_step, .ms = 40},
    [FACE_FLOAT] = {.step = float_step, .ms = 33},
    [FACE_FLIP] = {.step = flip_step, .ms = 33},
    [FACE_HORIZON] = {.step = horizon_step, .ms = 40},
    [FACE_ORBIT] = {.step = orbit_step, .ms = 33},
    [FACE_WORDS] = {words_paint, 0, words_layout, words_step, 40},
    [FACE_NIXIE] = {.step = nixie_step, .ms = 50},
    [FACE_TANK] = {tank_paint, 0, tank_layout, tank_step, 33, true},
    [FACE_PULSE] = {pulse_paint, 0, pulse_layout, pulse_step, 40},
    [FACE_SWARM] = {swarm_paint, 0, swarm_layout, swarm_step, 40, true},
    [FACE_TOWN] = {NULL, 0, town_layout, town_step, 66},
    [FACE_HALO] = {halo_paint, 600, halo_layout, halo_step, 33},
    [FACE_SHADOW] = {shadow_paint, 600, shadow_layout, shadow_step, 33, true},
    [FACE_KOI] = {as_koi_paint, 0, as_koi_layout, as_koi_step, 33},
    [FACE_AIRMAIL] = {as_airmail_paint, 0, as_airmail_layout, as_airmail_step, 33},
    [FACE_BLOOM] = {as_bloom_paint, 0, as_bloom_layout, as_bloom_step, 33},
    [FACE_SIGNAL] = {as_signal_paint, 0, as_signal_layout, as_signal_step, 33},
    [FACE_KINDLING] = {as_kindling_paint, 0, as_kindling_layout, as_kindling_step, 33},
    [FACE_SCOPE] = {scope_paint, 0, scope_layout, scope_step, 33, .hears = true},
    [FACE_GROOVE] = {groove_paint, 0, groove_layout, groove_step, 40, .hears = true},
    [FACE_SAND] = {sand_paint, 0, sand_layout, sand_step, 33, .hears = true},
    [FACE_FERRO] = {ferro_paint, 0, ferro_layout, ferro_step, 40, .hears = true},
    [FACE_KNIT] = {knit_paint, 0, knit_layout, knit_step, 40, .hears = true},
    [FACE_VANES] = {vanes_paint, 0, vanes_layout, vanes_step, 40, .hears = true},
    [FACE_MURMUR] = {murmur_paint, 900, murmur_layout, murmur_step, 33, true, .hears = true},
    [FACE_CARRIER] = {carrier_paint, 0, carrier_layout, carrier_step, 33, .hears = true},
    [FACE_ECHO] = {echo_paint, 0, echo_layout, echo_step, 33, .hears = true},
    [FACE_AURORA] = {aurora_paint, 0, aurora_layout, aurora_step, 33, .hears = true},
    [FACE_RISO] = {riso_paint, 0, riso_layout, riso_step, 40, .hears = true},
    [FACE_PHASE] = {phase_paint, 0, phase_layout, phase_step, 33, .hears = true},
    [FACE_MOSH] = {glitch_paint, 0, mosh_layout, mosh_step, 33, .hears = true},
    [FACE_SMEAR] = {glitch_paint, 0, smear_layout, smear_step, 33, .hears = true},
    [FACE_LOOP] = {glitch_paint, 0, loop_layout, loop_step, 33, .hears = true},
    [FACE_TRACER] = {glitch_paint, 0, tracer_layout, tracer_step, 33, .hears = true},
    [FACE_DYE] = {wm_dark_paint, 0, dye_layout, dye_step, 40, .hears = true},
    [FACE_RIPPLE] = {wm_dark_paint, 0, ripple_layout, ripple_step, 33, .hears = true},
    [FACE_MARBLE] = {marble_paint, 0, marble_layout, marble_step, 50, .hears = true},
    [FACE_UPDRAFT] = {updraft_paint, 0, updraft_layout, updraft_step, 40, .hears = true},
    [FACE_TURING] = {wm_dark_paint, 0, turing_layout, turing_step, 40, .hears = true},
    [FACE_DRIFT] = {drift_paint, 0, drift_layout, drift_step, 33, .hears = true},
    [FACE_POSTER] = {poster_paint, 0, poster_layout, poster_step, 40, .hears = true},
    [FACE_DITHER] = {dither_paint, 0, dither_layout, dither_step, 50, .hears = true},
    [FACE_PACK] = {pack_paint, 0, pack_layout, pack_step, 40, .hears = true},
    [FACE_INTAGLIO] = {intaglio_paint, 0, intaglio_layout, intaglio_step, 50, .hears = true},
    [FACE_RELIEF] = {wm_dark_paint, 0, relief_layout, relief_step, 40, .hears = true},
    [FACE_MOIRE] = {wm_dark_paint, 0, moire_layout, moire_step, 40, .hears = true},
    [FACE_STACK] = {stack_paint, 0, stack_layout, stack_step, 40, .hears = true},
    [FACE_FACET] = {wm_dark_paint, 0, facet_layout, facet_step, 40, .hears = true},
    [FACE_CORRIDOR] = {wm_dark_paint, 0, corridor_layout, corridor_step, 33, .hears = true},
    [FACE_ORB] = {orb_paint, 0, orb_layout, orb_step, 40, .hears = true},
    [FACE_LIDAR] = {wm_dark_paint, 0, lidar_layout, lidar_step, 40, .hears = true},
    [FACE_ENVELOPE] = {wm_dark_paint, 0, envelope_layout, envelope_step, 40, .hears = true},
    [FACE_RULE] = {wm_dark_paint, 0, rule_layout, rule_step, 40, .hears = true},
    [FACE_QUAD] = {quad_paint, 0, quad_layout, quad_step, 40, .hears = true},
    [FACE_TRUCHET] = {truchet_paint, 0, truchet_layout, truchet_step, 33, .hears = true},
    [FACE_FILM] = {wm_dark_paint, 0, film_layout, film_step, 40, .hears = true},
    [FACE_REEDED] = {wm_dark_paint, 0, reeded_layout, reeded_step, 40, .hears = true},
    [FACE_ISOBAR] = {isobar_paint, 0, isobar_layout, isobar_step, 50, .hears = true},
    [FACE_PRESET] = {wm_dark_paint, 0, vz_layout, preset_step, 33, .hears = true},
    [FACE_DYNAMO] = {wm_dark_paint, 0, vz_layout, dynamo_step, 33, .hears = true},
    [FACE_VAPOR] = {wm_dark_paint, 0, vz_layout, vapor_step, 40, .hears = true},
    [FACE_NEEDLES] = {wm_dark_paint, 0, vz_layout, needles_step, 33, .hears = true},
    [FACE_EMBERS] = {wm_dark_paint, 0, vz_layout, embers_step, 33, .hears = true},
    [FACE_SUPERSCOPE] = {wm_dark_paint, 0, vz_layout, superscope_step, 33, .hears = true},
    [FACE_SKIN] = {skin_paint, 0, skin_layout, skin_step, 40, .hears = true},
    [FACE_CHROME] = {chrome_paint, 0, chrome_layout, chrome_step, 33, .hears = true},
};
static void (*face_step(int f))(void)
{
	return is_v2(f) ? wild_ops[f].step : face_ops[f].step;
}
static int face_ms(int f)
{
	return is_v2(f) ? wild_ops[f].ms : face_ops[f].ms;
}
static void (*face_paint(int f))(uint32_t *out, const struct sky_job *j) /* f + N_FACES: version 2 */
{
	return f < N_FACES ? face_ops[f].paint : wild_ops[f - N_FACES].paint;
}
