/* What moves on the original faces, and how the weather shows up in them. */
#pragma once

/* ---- Shared by the plain-digit faces --------------------------------------------------------- */
static void roll_in(void *obj, int32_t v)
{
	lv_obj_set_style_translate_y(obj, (100 - v) * 3 / 4, 0);
	lv_obj_set_style_text_opa(obj, v * 255 / 100, 0);
}
static void roll_out(void *obj, int32_t v)
{
	lv_obj_set_style_translate_y(obj, -v * 3 / 4, 0);
	lv_obj_set_style_text_opa(obj, 255 - v * 255 / 100, 0);
}
static void roll_done(lv_anim_t *a)
{
	lv_obj_delete(a->var);
}
static void roll(lv_obj_t *l, bool in, int delay)
{
	lv_anim_t a;
	lv_anim_init(&a);
	lv_anim_set_var(&a, l);
	lv_anim_set_values(&a, 0, 100);
	lv_anim_set_exec_cb(&a, in ? roll_in : roll_out);
	lv_anim_set_duration(&a, in ? 520 : 300);
	lv_anim_set_delay(&a, delay + (in ? 120 : 0));
	lv_anim_set_path_cb(&a, in ? lv_anim_path_ease_out : lv_anim_path_ease_in);
	if (in)
		roll_in(l, 0);
	else
		lv_anim_set_completed_cb(&a, roll_done);
	lv_anim_start(&a);
}
/* A band of light slides over whatever LVGL drew between y1 and y2 */
static void shine(int y1, int y2, float every, uint32_t c)
{
	float q = fmodf(fx.t, every) / 1.5f;
	if (q > 1 || fx.still)
		return;
	fx_front = true;
	float mid = -160 + q * (PW + 320);
	for (int y = y1; y < y2; y++) {
		int x0 = mid - (y - y1) * .45f;
		for (int x = LV_MAX(x0 - 60, 0); x < LV_MIN(x0 + 60, PW); x++)
			if (wx_occ[y * PW + x])
				fx_addpx(x, y, c, 110 - abs(x - x0) * 11 / 6);
	}
	fx_mark(mid - 60 - (y2 - y1) * .45f, y1, mid + 60, y2);
	fx_front = false;
}
static const char *kind_word(enum wx_kind k)
{
	static const char *w[] = {"", "SUNNY", "PARTLY", "CLOUDY", "FOGGY", "RAINY", "STORMY", "SNOWY", "WINDY"};
	return (k == WK_CLEAR || k == WK_PARTLY) && fx.dark_sky ? "CLEAR" : w[k];
}
static float to_c(int temp)
{
	return *temp_unit == 'F' ? (temp - 32) / 1.8f : temp;
}

/* ---- Bold, Duo, Classic, Night --------------------------------------------------------------- */
static void bold_step(void)
{
	shine(80, 300, 24, 0xffffff);
}
static void duo_step(void) /* the outside temperature runs through the hour like heat through metal */
{
	uint32_t c = temp_ok ? temp_color(fx.celsius) : fx_mix(cur_accent, 0xffffff, .5f);
	static float wave[1024];
	if (!wave[256])
		for (int i = 0; i < 1024; i++)
			wave[i] = 72 * sinf(i * 2 * M_PI / 1024);
	const float turn = 1024 / (2 * M_PI);
	for (int y = 84; y < 310; y++) {
		int a = (y * .013f - fx.t * .8f) * turn, b = (fx.t * .5f - y * .007f) * turn;
		for (int x = 12; x < 398; x += 4) {
			uint32_t o;
			memcpy(&o, &wx_occ[y * PW + x], 4);
			if (!o)
				continue;
			int k = 84 + wave[(a + (int)(x * .009f * turn)) & 1023] + wave[(b + (int)(x * .017f * turn)) & 1023];
			fx_over4(x, y, fx_v4(c), fx_v4(LV_MAX(k, 0)) & ~(v4u)((v4u){o & 255, o >> 8 & 255, o >> 16 & 255, o >> 24} == 0));
		}
	}
	fx_mark(12, 84, 397, 309);
}
static void classic_step(void) /* a hairline that fills once a minute */
{
	float end = 120 + 560 * fx.sec / 60;
	uint32_t c = temp_ok ? temp_color(fx.celsius) : cur_accent;
	fx_rect(120, 338, 560, 2, 0xffffff, .16f);
	if (fx.still)
		return;
	for (int x = 120; x < end; x += 8)
		fx_rect(x, 338, LV_MIN(8, (int)(end - x) + 1), 2, c, .25f + .75f * (x - 120) / (end - 119));
	fx_glow(end, 339, 24, c, .55f + .1f * sinf(fx.t * 3));
	fx_disc(end, 339, 4, 0xffffff, 1);
}
static void night_step(void) /* one ember, dim enough to sleep next to */
{
	if (fx.still)
		return;
	float x = 40 + 720 * fx.sec / 60;
	fx_glow(x, 440, 15, 0xc02010, .34f + .12f * sinf(fx.t * 1.2f));
	fx_disc(x, 440, 2.2f, 0xe0402a, .8f);
}

/* ---- Float: the digits are balloons ----------------------------------------------------------- */
static void float_step(void)
{
	int first = time_12h && fx.now[0] == '0';
	float sway = 5 + fx.wind * .16f;
	for (int k = 0; k < 4; k++) {
		bool changed = fx.was[k] != fx.now[k];
		float s = fx.since - (3 - k) * .12f, x = 400 + (k - 1.5f) * 182 + (first ? -91 : 0),
		      dy = sway * sinf(fx.t * (.9f + k * .07f) + k * 1.9f), dx = sway * .5f * sinf(fx.t * .63f + k * 2.3f);
		uint32_t c = fx_mix(cur_accent, 0xffbe80, 1 - k * .22f);
		for (int old = changed && s < 1.3f; old >= 0; old--) {
			char ch = old ? fx.was[k] : fx.now[k];
			float y = 325 + dy;
			if (time_12h && !k && ch == '0')
				continue;
			if (old)
				y -= 330 * fmaxf(s, 0) * fmaxf(s, 0); /* lets go of its string ... */
			else if (changed)
				y += 420 * (1 - ease_out((s - .25f) / 1.3f)); /* ... and the next one comes up */
			const struct glyph *g = glyph("Black", 320, ch);
			float pen = x + dx - g->ox - g->w / 2.f;
			fx_glyph(g, pen + 7, y + 9, 0x000000, .22f);
			fx_glyph(g, pen, y, c, .90f);
			fx_ellipse(x + dx - g->w * .20f, y + g->oy + 26, 16, 7, 0xffffff, .30f);
		}
	}
}

/* ---- Analog: a sweeping hand, and the next 12 hours of weather around the dial ------------------ */
static void analog_step(void)
{
	fx_front = true;
	for (int i = 0; i < 12 && i < wx_hours.n; i++) {
		struct tm h = *localtime(&wx_hours.h[i].t);
		float a = (h.tm_hour % 12 * 30 - 90) * M_PI / 180, pulse = fmaxf(0, sinf(fx.t * 1.4f - i * .5f)),
		      x = 240 + cosf(a) * 134, y = 240 + sinf(a) * 134;
		bool wet = wx_hours.h[i].pop >= 40;
		uint32_t c = wet ? 0x4db4ff : temp_color(to_c(wx_hours.h[i].temp));
		if (!fx.still)
			fx_glow(x, y, 13, c, .35f * pulse * pulse);
		if (wet) { /* a drop where rain or snow is likely */
			float d[] = {x, y - 9, x + 5, y + 1, x - 5, y + 1};
			fx_poly(d, 3, c, 1);
			fx_disc(x, y + 2, 4.6f, c, 1);
		} else
			fx_disc(x, y, 4.6f, c, 1);
	}
	if (!fx.still) {
		float a = (fx.sec * 6 - 90) * M_PI / 180, cx = cosf(a), cy = sinf(a);
		fx_line(240 - cx * 34 + 3, 240 - cy * 34 + 5, 240 + cx * 206 + 3, 240 + cy * 206 + 5, 4, 0x000000, .28f);
		fx_line(240 - cx * 34, 240 - cy * 34, 240 + cx * 208, 240 + cy * 208, 3.4f, cur_accent, 1);
		fx_glow(240 + cx * 204, 240 + cy * 204, 20, cur_accent, .5f);
		fx_disc(240, 240, 9, cur_accent, 1);
		fx_disc(240, 240, 3.4f, 0x101014, 1);
	}
	fx_front = false;
}

/* ---- Modular: the day as a bar chart inside the weather card, and a live equalizer -------------- */
static void modular_step(void)
{
	int n = wx_hours.n, lo = 999, hi = -999;
	fx_front = true;
	for (int i = 0; i < n; i++) {
		lo = LV_MIN(lo, wx_hours.h[i].temp);
		hi = LV_MAX(hi, wx_hours.h[i].temp);
	}
	for (int i = 0; i < n; i++) {
		float grow = ease_out(fx.clock * 1.4f - i * .05f), wave = .5f + .5f * sinf(fx.t * 1.6f - i * .42f),
		      h = (12 + 42 * (wx_hours.h[i].temp - lo) / (float)LV_MAX(hi - lo, 1)) * grow, x = 404 + i * 353.f / n;
		uint32_t c = temp_color(to_c(wx_hours.h[i].temp));
		fx_line(x + 5, 206 - h + 4, x + 5, 202, 9, c, i ? .55f + .35f * wave * !fx.still : 1);
		if (wx_hours.h[i].pop >= 40) /* rain on the way */
			fx_disc(x + 5, 211, 2.6f, 0x4db4ff, 1);
	}
	if (media_active() && !strcmp(media.state, "playing"))
		for (int i = 0; i < 7; i++) {
			float h = 7 + 30 * vnoise(fx.t * 4.5f + i * 9, i * 3.7f);
			fx_line(668 + i * 14, 296 - h, 668 + i * 14, 296, 8, i & 1 ? 0x30d158 : 0x7be89a, 1);
		}
	/* seconds, as a slim track under the alarm */
	fx_line(408, 440, 548, 440, 5, 0x3a3a3e, 1);
	if (!fx.still && fx.sec > .4f)
		fx_line(408, 440, 408 + 140 * fx.sec / 60, 440, 5, AMB, 1);
	fx_front = false;
}

/* ---- Flip: a split-flap message board below the time -------------------------------------------- */
#define BOARD 22
static char board_msg[5][BOARD + 1];
static int board_n, board_quiet; /* how many take turns, and the one to show when nothing moves */
static void board_add(const char *fmt, ...)
{
	char s[96];
	va_list ap;
	va_start(ap, fmt);
	vsnprintf(s, sizeof s, fmt, ap);
	va_end(ap);
	int n = 0;
	char clean[BOARD + 1], *q = board_msg[board_n++];
	for (const char *p = s; *p && n < BOARD; p++)
		if ((unsigned char)*p != 0xc2) /* the degree sign becomes one byte */
			clean[n++] = toupper((unsigned char)*p);
	memset(q, ' ', BOARD);
	memcpy(q + (BOARD - n) / 2, clean, n);
	q[BOARD] = 0;
}
static void board_fill(void)
{
	char day[32], hour[16];
	board_n = board_quiet = 0;
	strftime(day, sizeof day, "%a %e %b", &tm_now);
	board_add(temp_ok ? "%s  %s %s" : "%s", day, temperature, kind_word(kind_of(w_cond)));
	if (*next_alarm_disp)
		board_add(*snooze_label ? "%s" : "Alarm %s", next_alarm_disp);
	if (temp_ok)
		board_add("High %d°   Low %d°", temp_hi, temp_lo);
	time_t now = time(NULL), dry = now; /* no rain until then: every hour up to it is known */
	int i = 0;
	for (; i < wx_hours.n; i++) {
		time_t t = wx_hours.h[i].t;
		if (t + 3600 <= now)
			continue;
		if (wx_hours.h[i].pop >= 40)
			break;
		if (wx_hours.h[i].pop >= 0 && t <= dry)
			dry = t + 3600;
	}
	bool whole = wx_hours.n == 24 && dry == wx_hours.h[23].t + 3600;
	dry = (dry - now) / 3600;
	if (i < wx_hours.n) {
		struct tm h = *localtime(&wx_hours.h[i].t);
		strftime(hour, sizeof hour, time_12h ? "%l %p" : "%H:00", &h);
		const char *what = kind_of(wx_hours.h[i].cond) == WK_SNOW ? "Snow" : "Rain";
		if (wx_hours.h[i].t > now)
			board_add("%s around %s", what, hour + (*hour == ' '));
		else
			board_add("%s likely now", what);
	} else if (whole)
		board_add("Dry for the next day");
	else if (dry > 1)
		board_add("Dry for %d hours", (int)dry);
	if (*next_alarm_disp) { /* the alarm must not wait for its turn then */
		snprintf(day, sizeof day, "%s%s%s", temperature, *temperature ? " " : "", *snooze_label ? "" : "Alarm ");
		bool fits = strlen(day) - (*temperature != 0) + strlen(next_alarm_disp) <= BOARD;
		board_add("%s%s", fits ? day : *snooze_label ? "" : "Alarm ", next_alarm_disp);
		board_quiet = --board_n;
	}
}
static void flip_step(void)
{
	static const char reel[] = " ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789:-.\xb0";
	static uint8_t at[BOARD], to[BOARD];
	static float next;
	enum { N = sizeof reel - 1 };
	/* 2 marks the board as covered, for the rain and snow that are drawn after it */
	for (uint8_t *o = wx_occ + 376 * PW, *end = o + 52 * PW; o < end; o++)
		*o &= 1;
	if (!board_n || !lv_obj_is_hidden(np_pill))
		return;
	const char *msg = board_msg[fx.still ? board_quiet : (int)(fx.t / 20) % board_n];
	if (fx.t < next - 1)
		next = 0;
	bool turn = fx.dt > 0 && fx.t >= next;
	if (turn)
		next = fx.t + .06f;
	for (int i = 0; i < BOARD; i++) {
		const char *q = strchr(reel, msg[i]);
		int goal = q && *q ? q - reel : 0;
		if (goal != to[i]) { /* every reel turns forward only, but never for longer than a second or so */
			to[i] = goal;
			int left = (goal - at[i] + N) % N, most = 5 + (i * 7) % 9;
			if (left > most)
				at[i] = (goal - most + N) % N;
		}
		if (fx.still)
			at[i] = to[i];
		bool moving = at[i] != to[i];
		if (moving && turn)
			at[i] = (at[i] + 1) % N;
		int x = 400 - BOARD * 34 / 2 + i * 34 + 1, y = 376;
		fx_rect(x, y, 32, 26, 0x322d29, 1);
		fx_rect(x, y + 26, 32, 26, 0x23201d, 1);
		int next_ch = (unsigned char)reel[moving ? (at[i] + 1) % N : at[i]], ch = (unsigned char)reel[at[i]];
		for (int half = 0; half < 2; half++) {
			const struct glyph *g = glyph("BarlowSemiCondensed-SemiBold", 41, half ? ch : next_ch);
			int X = x + 16 - g->w / 2, Y = y + 41 + g->oy;
			for (int j = 0; j < g->h; j++)
				if ((Y + j >= y + 26) == half)
					for (int k = 0; k < g->w; k++)
						fx_px(X + k, Y + j, 0xf6ecd8, g->a[j * g->w + k] + 1);
		}
		fx_rect(x, y + 25, 32, 2, 0x0b0907, 1);
		for (int j = y; j < y + 52; j++)
			for (int k = x; k < x + 32; k++)
				if (!wx_occ[j * PW + k])
					wx_occ[j * PW + k] = 2;
	}
}

/* ---- Horizon: glitter, birds, a boat, falling stars ---------------------------------------------- */
static void horizon_step(void)
{
	float an = M_PI * (1 - fx.day), sx = 400 + 356 * cosf(an), t = fx.t;
	bool dull = fx.kind >= WK_CLOUDY && fx.kind != WK_WIND;
	uint32_t warm = fx.dark_sky ? 0xdfe8ff : 0xffe2a8;
	for (int i = 0; i < 70; i++) { /* light on the waves, under the sun or moon */
		float d = h2(i, 81), life = t * (.5f + h2(i, 82)) + h2(i, 83), y = 356 + d * d * 118,
		      x = sx + (h2(i, (int)life + 84) - .5f) * (50 + 260 * d), w = 5 + 22 * d;
		fx_line(x - w, y, x + w, y, 1.4f + d, warm, (dull ? .22f : .75f) * smooth(424, 388, y) * powf(sinf((life - (int)life) * M_PI), 2));
	}
	float bx = 40 + fmodf(tm_now.tm_min * 60 + fx.sec, 3600) / 3600 * 720, by = 351 + 1.4f * sinf(t * 1.1f), /* sails once an hour */
	      hull[] = {bx - 17, by, bx + 17, by, bx + 11, by + 7, bx - 11, by + 7}, sail[] = {bx + 1, by - 32, bx + 1, by - 3, bx + 15, by - 3},
	      jib[] = {bx - 2, by - 27, bx - 2, by - 3, bx - 12, by - 3};
	fx_poly(hull, 4, 0x1c1030, 1);
	fx_poly(sail, 3, fx.dark_sky ? 0x8c9cc0 : 0xfff0dc, 1);
	fx_poly(jib, 3, fx.dark_sky ? 0x6f80a8 : 0xf3cfae, 1);
	if (fx.dark_sky)
		fx_glow(bx, by - 2, 16, 0xffb84d, .8f);
	if (fx.still)
		return;
	if (!fx.dark_sky && fx.kind != WK_STORM) {
		float q = fmodf(t, 34) / 20;
		for (int i = 0; i < 7 && q < 1.1f; i++) { /* a flock, now and then */
			int row = (i + 1) / 2, side = i & 1 ? 1 : -1;
			float x = q * 900 - 40 - row * 20, y = 128 - q * 46 + side * row * 9 + 5 * sinf(t * 1.2f + i), w = 6 * sinf(t * 8 + i * .8f);
			fx_line(x, y, x - 7, y - 3 - w * .7f, 2, 0x241436, .85f);
			fx_line(x, y, x + 7, y - 3 - w * .7f, 2, 0x241436, .85f);
		}
	}
	if (fx.dark_sky && !dull) {
		int n = t / 13;
		float s = (t - n * 13 - h2(n, 91) * 9) / .8f, x = 120 + h2(n, 92) * 520 + s * 190, y = 30 + h2(n, 93) * 60 + s * 62;
		if (s > 0 && s < 1)
			for (int i = 0; i < 9; i++)
				fx_line(x - i * 9, y - i * 3, x - i * 9 - 9, y - i * 3 - 3, 2.6f - i * .22f, 0xffffff, sinf(s * M_PI) * (1 - i / 9.f));
	}
}

/* ---- Orbit: a comet runs the outer track ----------------------------------------------------------- */
static void orbit_step(void)
{
	if (fx.still)
		return;
	uint32_t c0 = 0x0a5cff, c1 = temp_ok ? temp_color(fx.celsius) : 0x39d0ff; /* the comet burns at the outside temperature */
	float head = fx.sec * 4;
	int last = LV_MIN((int)head, 239);
	for (int i = 0; i < last; i++)
		fx_line(orbit_path[i].x, orbit_path[i].y, orbit_path[i + 1].x, orbit_path[i + 1].y, 9 + 7 * smooth(head - 30, head, i),
			fx_mix(c0, c1, smooth(head - 90, head, i)), 1);
	float f = head - last, x = mixf(orbit_path[last].x, orbit_path[last + 1].x, f), y = mixf(orbit_path[last].y, orbit_path[last + 1].y, f);
	fx_glow(x, y, 34, c1, .8f + .15f * sinf(fx.t * 5));
	fx_disc(x, y, 8, 0xffffff, 1);
	for (int i = 0; i < 26; i++) { /* sparks left behind */
		float life = fmodf(fx.t * (.7f + .5f * h2(i, 95)) + h2(i, 96), 1), b = head - life * 26 - 1;
		if (b < 0)
			continue;
		float a = h2(i, 97) * 2 * M_PI, r = 6 + life * 17;
		fx_disc(orbit_path[(int)b].x + cosf(a) * r, orbit_path[(int)b].y + sinf(a) * r, 2.3f * (1 - life), fx_mix(0xffffff, c1, life), 1 - life);
	}
}

/* ---- Words: the last row describes the weather ---------------------------------------------------- */
static char wd_grid[5][11], wd_was[5][11];
static uint8_t wd_on[5][10], wd_old[5][10];
static void words_paint(uint32_t *out, const struct sky_job *j)
{
	static const uint32_t tint[] = {0x0a3a2c, 0x4a3410, 0x33402a, 0x27343c, 0x30383a, 0x0c3350, 0x2a2458, 0x2a4660, 0x1c4640};
	rgb_t c = hx(j->dark_sky ? fx_mix(tint[j->kind], 0x04061c, .62f) : tint[j->kind]);
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			rgb_t p = mulc(c, .95f - .75f * smooth(40, 620, hypotf(x - 400, (y - 150) * 1.2f)));
			PB[y][x][0] = p.r + 2;
			PB[y][x][1] = p.g + 2;
			PB[y][x][2] = p.b + 3;
		}
	paint_flush(out);
}
static void words_layout(void)
{
	char before[5][11];
	uint8_t lit[5][10];
	memcpy(before, wd_grid, sizeof before);
	memcpy(lit, wd_on, sizeof lit);
	words_grid(tm_now.tm_hour, tm_now.tm_min, wd_grid, wd_on);
	strcpy(wd_grid[4], "QXVBZWJKUP");
	memset(wd_on[4], 0, 10);
	enum wx_kind k = kind_of(w_cond);
	if (k) {
		const char *feel = !temp_ok	       ? ""
				   : fx.celsius < 4  ? "COLD"
				   : fx.celsius < 13 ? "COOL"
				   : fx.celsius < 21 ? "MILD"
				   : fx.celsius < 29 ? "WARM"
						     : "HOT";
		const char *sky = k == WK_PARTLY && !fx.dark_sky ? "CLOUDS" : kind_word(k);
		int a = strlen(feel), b = strlen(sky);
		memcpy(wd_grid[4], feel, a);
		memset(wd_on[4], 3, a);
		memcpy(wd_grid[4] + 10 - b, sky, b);
		memset(wd_on[4] + 10 - b, 1, b);
	}
	if (memcmp(before, wd_grid, sizeof before) || memcmp(lit, wd_on, sizeof lit)) {
		memcpy(wd_was, before, sizeof before);
		memcpy(wd_old, lit, sizeof lit);
	}
	footer(416, 0xe9fff6, false);
}
static void words_letter(int r, int i, int ch, int on, uint32_t c)
{
	const struct glyph *g = glyph("BarlowSemiCondensed-SemiBold", 86, ch);
	float x = 58 + 76 * i, y = 76 + 81 * r;
	if (on)
		fx_glow(x, y - 30, 46, c, .16f);
	fx_glyph(g, x - g->ox - g->w / 2.f, y, c, 1);
}
static void words_step(void)
{
	uint32_t off = fx_mix(wx_bg[240 * PW + 20] & 0xffffff, 0x9ff0d8, .17f), warm = temp_color(fx.celsius),
		 ink[] = {off, 0xe9fff6, cur_accent, warm};
	struct {
		uint32_t ink[4], settled;
		char grid[5][11];
		uint8_t on[5][10];
	} key;
	memset(&key, 0, sizeof key);
	key.settled = fx.since > 3;
	if (key.settled) { /* the letters stay, only the ones that shimmer are drawn again */
		memcpy(key.ink, ink, sizeof ink);
		memcpy(key.grid, wd_grid, sizeof wd_grid);
		memcpy(key.on, wd_on, sizeof wd_on);
	}
	if (fx_layer(&key, sizeof key)) {
		for (int k = 0; k < 50 && key.settled; k++)
			words_letter(k / 10, k % 10, wd_grid[k / 10][k % 10], wd_on[k / 10][k % 10], ink[wd_on[k / 10][k % 10]]);
		fx_layer_end();
	}
	for (int r = 0; r < 5; r++)
		for (int i = 0; i < 10; i++) {
			float s = fx.since * 1.5f - (r + i) * .09f; /* the change runs down the diagonal */
			bool past = s < 0 && *wd_was[0];
			int on = past ? wd_old[r][i] : wd_on[r][i], ch = past ? wd_was[r][i] : wd_grid[r][i];
			if (s >= 0 && s < .45f && !fx.still) /* letters shuffle before they settle */
				ch = 'A' + (int)(h2(r * 10 + i, fx.t * 14) * 26);
			float wave = fmaxf(0, 1 - fabsf((r + i * .9f) - fmodf(fx.t * 3.2f, 34)) / 1.7f),
			      flick = h2(r * 10 + i, fx.t / 2.5f) > .965f ? .5f * sinf(fmodf(fx.t, 2.5f) / 2.5f * M_PI) : 0;
			if (key.settled && wave < .02f && (on || flick < .02f))
				continue;
			uint32_t c = on ? ink[on] : fx_mix(off, 0xbfffe8, flick + .22f * wave);
			if (on)
				c = fx_mix(c, 0xffffff, .5f * wave + (s >= 0 ? .8f * expf(-s * 2) : 0));
			words_letter(r, i, ch, on && !key.settled, c);
		}
}

/* ---- Nixie: neon breathes, and a bar-graph tube shows the temperature ------------------------------- */
static void nixie_step(void)
{
	fx_front = true;
	for (int i = 0; i < 4 && !fx.still; i++) {
		float x = 112 + i * 172 + (i >= 2 ? 60 : 0), dip = h2(i, fx.t * 11) > .985f ? -.5f : 0;
		fx_glow(x, 218, 84, 0xff7a20, fmaxf(0, .10f + .05f * sinf(fx.t * (1.7f + i * .3f) + i) + .03f * h2(i, fx.t * 13) + dip));
	}
	float beat = fx.still ? 1 : .55f + .45f * cosf(fx.sec * 2 * M_PI);
	for (int i = 0; i < 2; i++) {
		fx_glow(400, 172 + i * 92, 24, 0xff6a1a, .3f + .6f * beat);
		fx_disc(400, 172 + i * 92, 5, fx_mix(0x7a2c08, 0xffc890, beat), 1);
	}
	if (temp_ok) {
		float q = clampf((fx.celsius + 15) / 55, .03f, 1), end = 40 + 720 * q * ease_out(fx.clock * .8f);
		fx_line(38, 406, 762, 406, 11, 0x2a201c, 1);
		fx_line(38, 404, 762, 404, 3, 0x6a5a50, .5f);
		for (int i = 0; i <= 11; i++)
			fx_rect(40 + i * 720 / 11, 415, 2, 5, 0x9a6a48, .7f);
		end += fx.still ? 0 : 1.6f * sinf(fx.t * 9) * h2(3, fx.t * 6);
		fx_line(40, 406, end, 406, 5, 0xff7a24, 1);
		fx_line(40, 406, end, 406, 2, 0xffd9a8, .9f);
		fx_glow(end, 406, 20, 0xff7a20, .8f);
	}
	fx_front = false;
}
