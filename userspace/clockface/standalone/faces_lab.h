/* Faces that build their digits out of something alive: liquid, sound waves, fireflies. */
#pragma once
/* Pen positions that center each digit in its own slot. A leading zero is dropped in the 12 h format. */
struct slots {
	const struct glyph *g[4]; /* NULL where the leading zero was */
	float x[4], colon;
};
static struct slots slots(const char *font, int size, const char *s, float step, float gap, float cx)
{
	struct slots o = {0};
	int first = time_12h && s[0] == '0';
	float x = cx - ((4 - first) * step + gap) / 2;
	for (int i = first; i < 4; i++) {
		if (i == 2) {
			o.colon = x + gap / 2;
			x += gap;
		}
		o.g[i] = glyph(font, size, s[i]);
		o.x[i] = x + step / 2 - o.g[i]->ox - o.g[i]->w / 2.f;
		x += step;
	}
	return o;
}
/* Distant lightning: mostly 0, then a double flicker. Repeats differently every few seconds. */
static float flash(void)
{
	if (fx.kind != WK_STORM || fx.still)
		return 0;
	int n = fx.t / 6;
	float s = fx.t - n * 6 - h2(n, 5) * 4.5f;
	return s < 0 ? 0 : expf(-s * 9) + (s > .22f ? .7f * expf(-(s - .22f) * 7) : 0);
}
/* Date on the left, weather in the middle, alarm on the right. Shared by most faces. */
static bool wm_info(const char *f, int size, uint32_t c, int y, bool plate);
static void footer(int y, uint32_t col, bool icon)
{
	char s[96];
	if (wm_info("SemiBold", 27, col, y, true))
		return;
	foot = box(face, 0, y, 800, 66, 0, 0);
	lv_obj_set_style_bg_opa(foot, 0, 0);
	snprintf(s, sizeof s, "%s%s", today, !time_12h ? "" : tm_now.tm_hour >= 12 ? "   PM" : "   AM");
	text_at(foot, semi(30), col, s, LV_ALIGN_LEFT_MID, 26, 0);
	if (*w_cond) {
		if (icon)
			weather_icon_at(foot, 313, 5, 0);
		text_at(foot, semi(34), col, temperature, LV_ALIGN_CENTER, icon ? 25 : 0, 0);
	}
	if (*next_alarm_disp) {
		snprintf(s, sizeof s, LV_SYMBOL_BELL "  %s", next_alarm_disp);
		text_at(foot, semi(27), col, s, LV_ALIGN_RIGHT_MID, -24, 0);
	}
}

/* ==== TANK: glass digits. The level is the minute, the color is the temperature. ============ */
#define TK_BASE 310
#define TK_TOP 92
static void tank_paint(uint32_t *out, const struct sky_job *j)
{
	rgb_t liq = hx(temp_color(j->celsius)), top = j->dark_sky ? hx(0x05070d) : hx(0x101a26);
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float shelf = smooth(TK_BASE + 8, TK_BASE + 10, y), d = (y - TK_BASE - 9) / 160.f;
			rgb_t wall = mixc(top, mulc(liq, .20f), smooth(20, 320, y) * .8f),
			      c = mixc(wall, mixc(mulc(liq, .30f), hx(0x030406), smooth(0, .9f, d)), shelf);
			PB[y][x][0] = c.r;
			PB[y][x][1] = c.g;
			PB[y][x][2] = c.b;
		}
	if (j->kind == WK_CLEAR || j->kind == WK_PARTLY) {
		rgb_t sun = hx(j->dark_sky ? 0x9fb8e8 : 0xffd9a0);
		for (int y = 0; y < TK_BASE + 8; y++)
			for (int x = 0; x < PW; x++) { /* window light falling in from the upper left */
				float u = x + y * .62f, bar = smooth(150, 190, u) * (1 - smooth(330, 380, u)) +
							      smooth(410, 450, u) * (1 - smooth(560, 620, u));
				p_glow(x, y, sun, (j->dark_sky ? .10f : .20f) * bar * (1 - y / 420.f));
			}
	}
	for (int k = 0; k < 4; k++) /* the liquid glows onto the shelf */
		for (int y = TK_BASE + 9; y < PH; y++)
			for (int x = 0; x < PW; x++)
				p_glow(x, y, liq,
				       .26f * expf(-powf((x - 110 - k * 193) / 80.f, 2)) *
					   expf(-(y - TK_BASE - 9) / 34.f));
	if (j->kind == WK_FOG || j->kind == WK_CLOUDY)
		for (int y = 0; y < PH; y++)
			for (int x = 0; x < PW; x++)
				p_glow(x, y, hx(0x8fa0b4),
				       (j->kind == WK_FOG ? .34f : .14f) *
					   smooth(.35f, .8f, fbm(x * .005f, y * .012f, 4)));
	paint_flush(out);
}
static float tk_surf[PW];
enum { TK_GLASS = 1, TK_LIQUID = 2 }; /* which part to draw */
/* Where a digit catches light (1, upper left) and where it is in the shade (2). Worked out once per digit. */
static const uint8_t *tank_edges(const struct glyph *g)
{
	static struct {
		const struct glyph *g;
		uint8_t *edge;
	} seen[12];
	int k = 0;
	while (k < 11 && seen[k].g && seen[k].g != g)
		k++;
	if (seen[k].g != g) {
		free(seen[k].edge);
		seen[k].g = g;
		seen[k].edge = malloc(g->w * g->h + 1);
		if (!seen[k].edge) {
			seen[k].g = NULL;
			return NULL; /* flat digits, until there is memory */
		}
		for (int j = 0; j < g->h; j++)
			for (int i = 0; i < g->w; i++)
				seen[k].edge[j * g->w + i] = !glyph_at(g, i - 4, j - 4) ? 1 : !glyph_at(g, i + 5, j + 5) ? 2 : 0;
	}
	return seen[k].edge;
}
static void tank_digit(const struct glyph *g, float pen, float drop, uint32_t hi, uint32_t lo, float lit, int part)
{
	int X = lroundf(pen) + g->ox, Y = TK_BASE + g->oy;
	const uint8_t *edges = tank_edges(g);
	bool sun = (fx.kind == WK_CLEAR || fx.kind == WK_PARTLY) && !fx.dark_sky, ice = fx.kind == WK_SNOW;
	int first = 0;
	if (part == TK_LIQUID) {
		float high = PH;
		for (int x = LV_MAX(X, 0); x < LV_MIN(X + g->w, PW); x++)
			high = fminf(high, tk_surf[x]);
		first = LV_CLAMP(0, (int)(high + drop) - Y, g->h);
	}
	for (int j = first; j < g->h; j++) {
		int y = Y + j;
		uint32_t glass = fx_mix(fx_mix(0x8b9cb6, 0x465368, (float)j / g->h), 0xdfe6ff, lit),
			 liquid = fx_mix(hi, lo, (y - TK_TOP) / 250.f);
		const uint8_t *mask = g->a + j * g->w, *edge = edges ? edges + j * g->w : NULL;
		uint32_t dry[] = {glass, fx_mix(glass, 0xffffff, .6f), fx_mix(glass, 0, .3f)},
			 deep[] = {liquid, fx_mix(liquid, 0xffffff, .6f), fx_mix(liquid, 0, .3f)};
		if (y < 0 || y >= PH)
			continue;
		for (int i = 0; i < g->w; i += 4) {
			v4u ink = {0}, a = {0};
			int x = X + i, n = LV_MIN(4, g->w - i);
			for (int q = 0; q < n; q++) {
				int m = mask[i + q], xx = x + q, side = edge ? edge[i + q] : 0;
				if (!m || (unsigned)xx >= PW)
					continue;
				float d = y - tk_surf[xx] - drop;
				uint32_t c = dry[side];
				if (d <= 0 && part == TK_LIQUID)
					continue;
				if (d > 0 && part != TK_GLASS) {
					bool surface = d < (ice ? 13 : 3);
					float w = 0;
					if (sun && !surface) /* caustics */
						w = sinf(xx * .045f + y * .03f + fx.t * .9f) * sinf(xx * .021f - y * .05f - fx.t * .6f);
					c = deep[side];
					if (surface || w > .45f) {
						c = surface ? fx_mix(ice ? 0xf4fbff : 0xffffff, liquid, ice ? d / 13 : .25f + d / 4)
							    : fx_mix(liquid, 0xffffff, (w - .45f) * .7f);
						if (side)
							c = side == 1 ? fx_mix(c, 0xffffff, .6f) : fx_mix(c, 0, .3f);
					}
				}
				ink[q] = c;
				a[q] = m + 1;
			}
			if (x >= 0 && x + 3 < PW)
				fx_over4(x, y, ink, a & fx_open4(x, y));
			else
				for (int q = 0; q < n; q++)
					fx_px(x + q, y, ink[q], a[q]);
		}
	}
	fx_mark(X, Y + first, X + g->w, Y + g->h);
	if (!ice || part == TK_LIQUID)
		return;
	for (int i = 2; i < g->w - 2; i++) { /* snow settles on whatever faces up */
		int j = 0;
		while (j < g->h / 2 && glyph_at(g, i, j) < 100)
			j++;
		if (j < g->h / 2)
			fx_rect(X + i, Y + j - 5 - 7 * vnoise((X + i) * .05f, 3), 1, 12, 0xf2f8ff, .96f);
	}
	fx_mark(X, Y - 14, X + g->w, Y + g->h);
}
static void tank_step(void)
{
	static const float SIZE = 300;
	struct slots now = slots("Black", SIZE, fx.now, 177, 48, 400), was = slots("Black", SIZE, fx.was, 177, 48, 400);
	uint32_t hi = temp_color(fx.celsius), lo = fx_mix(fx_mix(hi, 0xff4020, .25f), 0x180818, .34f);
	float full = (tm_now.tm_min + fx.sec / 60) / 60, amp = 2.5f + fx.wind * .10f, tilt = 0, lit = flash();
	float level = mixf(TK_BASE - 26, TK_TOP + 14, full), kick = fx.since < 6 ? expf(-fx.since * .8f) : 0;
	hi = fx_mix(hi, 0xffffff, .08f + .4f * lit);
	if (fx.kind == WK_WIND)
		tilt = .035f * sinf(fx.t * .7f);
	if (fx.kind == WK_SNOW)
		amp = kick = 0;
	amp += kick * 9;
	for (int x = 0; x < PW; x++)
		tk_surf[x] = level + tilt * (x - 400) + amp * sinf(x * .019f + fx.t * 2.1f) +
			     amp * .5f * sinf(x * .047f - fx.t * 3.3f);
	/* glass stays, unless it is being filled or lit up by lightning */
	bool busy[4];
	int key[7] = {lit * 32, fx.kind == WK_SNOW, [6] = fx.now[4]};
	for (int k = 0; k < 4; k++) {
		busy[k] = fx.was[k] != fx.now[k] && fx.since - (3 - k) * .15f < 1.7f;
		key[k + 2] = busy[k] ? 0 : fx.now[k];
	}
	if (fx_layer(key, sizeof key)) {
		for (int k = 0; k < 4; k++)
			if (now.g[k] && !busy[k])
				tank_digit(now.g[k], now.x[k], 0, hi, lo, lit, TK_GLASS);
		fx_layer_end();
	}
	float cy = TK_BASE - 70;
	for (int i = 0; i < 2; i++, cy -= 90) {
		fx_disc(now.colon, cy, 14, cy > level ? hi : 0x465468, 1);
		fx_disc(now.colon - 4, cy - 5, 4, 0xffffff, .55f);
	}
	for (int k = 0; k < 4; k++) {
		bool changed = fx.was[k] != fx.now[k];
		float s = fx.since - (3 - k) * .15f, drop = 0;
		const struct glyph *g = now.g[k];
		float x = now.x[k];
		if (changed && s < .5f) { /* the old digit drains ... */
			g = was.g[k];
			x = was.x[k];
			drop = fmaxf(s, 0) * 2 * (TK_BASE - level + 12);
		} else if (changed && s < 1.7f) { /* ... and the new one is poured */
			float f = ease_out((s - .5f) / 1.2f);
			drop = (1 - f) * (TK_BASE - level + 12);
			if (g && s < 1.35f) {
				float cx = x + g->ox + g->w / 2.f;
				int from = s > 1.05f ? (s - 1.05f) * 900 : 0;
				fx_rect(cx - 5, from, 11, LV_MAX(TK_BASE - 30 - from, 0), hi, .9f);
				fx_rect(cx - 2, from, 3, LV_MAX(TK_BASE - 30 - from, 0), 0xffffff, .4f);
			}
		}
		if (g)
			tank_digit(g, x, drop, hi, lo, lit, busy[k] ? TK_GLASS | TK_LIQUID : TK_LIQUID);
	}
	for (int i = 0; i < 44; i++) { /* bubbles and, in the rain, drops running down the glass */
		bool drip = i >= 28;
		if (drip && fx.kind != WK_RAIN && fx.kind != WK_STORM)
			break;
		float seed = h2(i, 1), speed = drip ? 34 + 60 * seed : 26 + 46 * seed,
		      room = drip ? TK_BASE - TK_TOP : TK_BASE - level, q = fx.t * speed + seed * 999;
		if (room < 20 || (fx.kind == WK_SNOW && i > 6))
			continue;
		int run = q / room, k = h2(i, run * 2 + 7) * 4;
		const struct glyph *g = now.g[k];
		if (!g)
			continue;
		float r = drip ? 3 : 2 + 4 * h2(i, 3), y = drip ? TK_TOP + fmodf(q, room) : TK_BASE - fmodf(q, room),
		      x = now.x[k] + g->ox + 8 + h2(i, run + 90) * (g->w - 16) + (drip ? 0 : 3 * sinf(fx.t * 3 + i));
		fx_mark(x - r - 1, y - r * (drip ? 4 : 1) - 1, x + r + 1, y + r + 1);
		for (int b = y - r * (drip ? 4 : 1) - 1; b <= y + r + 1; b++)
			for (int a = x - r - 1; a <= x + r + 1; a++) {
				float d = drip && b < y ? fabsf(a - x) + (y - b) * .22f : hypotf(a - x, b - y);
				int m = glyph_at(g, a - lroundf(now.x[k]) - g->ox, b - TK_BASE - g->oy);
				if (m > 200 && d < r + .5f && (drip || b > tk_surf[LV_CLAMP(0, a, PW - 1)] + 3))
					fx_px(a, b, 0xffffff,
					      drip ? 130 * clampf(r - d + .5f, 0, 1)
						   : 60 + 130 * clampf(1 - fabsf(d - r + .8f), 0, 1));
			}
	}
}
static void tank_layout(void)
{
	footer(378, 0xf3f7fb, true);
}

/* ==== PULSE: ridgelines. Left to right is the next 24 hours. ================================ */
#define PL_N 44
#define PL_X 173
#define PL_LEFT 56
static float pl_lift[PL_N][PL_X];
static float pl_y(int l)
{
	return 84 + l * 7.2f;
}
static void pulse_paint(uint32_t *out, const struct sky_job *j)
{
	rgb_t c = mulc(hx(temp_color(j->celsius)), j->dark_sky ? .05f : .09f);
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float v = 1 - smooth(100, 470, hypotf((x - 400) * .7f, y - 230));
			PB[y][x][0] = 4 + c.r * v;
			PB[y][x][1] = 4 + c.g * v;
			PB[y][x][2] = 7 + c.b * v;
		}
	paint_flush(out);
}
static void pulse_step(void)
{
	static char shown[6];
	static float goal[PL_N][PL_X], amp[PL_X], y[PL_N][PL_X];
	static uint32_t col[PL_X];
	if (strcmp(shown, fx.now) || fx.clock < .1) {
		struct slots s = slots("Black", 292, fx.now, 172, 26, 400);
		memset(goal, 0, sizeof goal);
		for (int l = 0; l < PL_N; l++)
			for (int i = 0; i < PL_X; i++)
				for (int k = 0; k < 4; k++)
					if (s.g[k])
						goal[l][i] += glyph_at(s.g[k], PL_LEFT + i * 4 - lroundf(s.x[k]) - s.g[k]->ox,
								       (int)pl_y(l) - 338 - s.g[k]->oy) / 255.f;
		if (fx.still || fx.since > 5)
			memcpy(pl_lift, goal, sizeof goal);
		COPY(shown, fx.now);
	}
	float bolt = flash(), sweep = fx.since * 520 - 60;
	for (int i = 0; i < PL_X; i++) {
		float h = i * (LV_MAX(wx_hours.n, 2) - 1.001f) / PL_X;
		int a = h;
		float wind = fx.wind, pop = fx.kind == WK_RAIN || fx.kind == WK_STORM || fx.kind == WK_SNOW ? 70 : 0,
		      c = fx.celsius;
		if (wx_hours.n > 1) {
			float t = mixf(wx_hours.h[a].temp, wx_hours.h[a + 1].temp, h - a);
			c = *temp_unit == 'F' ? (t - 32) / 1.8f : t;
			pop = fmaxf(pop * expf(-h), mixf(wx_hours.h[a].pop, wx_hours.h[a + 1].pop, h - a));
			wind = mixf(wx_hours.h[a].wind, wx_hours.h[a + 1].wind, h - a);
		}
		if (fx.kind == WK_NONE)
			pop = 0;
		float x = i * 4 + PL_LEFT, edge = smooth(0, 60, i * 4) * smooth(0, 60, (PL_X - i) * 4);
		amp[i] = edge * (5 + wind * .20f + pop * .19f + 40 * bolt * h2(i / 5, fx.t * 14)) +
			 (fx.since < 3 ? 34 * expf(-powf((x - sweep) / 46, 2)) : 0);
		col[i] = temp_color(c);
	}
	float speed = .5f + fx.wind * .02f, peak = 20;
	for (int l = 0; l < PL_N; l++)
		for (int i = 0; i < PL_X; i++) {
			float n = vnoise(i * .16f - fx.t * speed, l * .55f + fx.t * .13f), *lift = &pl_lift[l][i];
			if (fx.still)
				*lift = goal[l][i];
			else if (PL_LEFT + i * 4 < sweep)
				*lift += (goal[l][i] - *lift) * fminf(fx.dt * 5, 1);
			y[l][i] = pl_y(l) - amp[i] * n * n * 1.6f * (1 - .75f * *lift) - *lift * (17 + 4 * n);
		}
	for (int i = 0; i < PL_X - 1; i++) {
		uint32_t shade[33];
		for (int k = 0; k < 33; k++)
			shade[k] = fx_mix(fx_mix(0x05050a, col[i], .62f), 0xffffff, k / 32.f * .95f + bolt * .5f);
		int x = PL_LEFT + i * 4; /* four columns at a time */
		v4f horizon = {PH, PH, PH, PH};
		for (int l = PL_N - 1; l >= 0; l--) { /* front to back: nearer lines hide farther ones */
			float step = (y[l][i + 1] - y[l][i]) / 4, rise = (pl_lift[l][i + 1] - pl_lift[l][i]) / 4, high = PH, low = 0;
			v4f top, end;
			v4u ink;
			for (int s = 0; s < 4; s++) {
				float a = y[l][i] + step * s, lift = pl_lift[l][i] + rise * s;
				top[s] = fminf(a, a + step);
				end[s] = fminf(fmaxf(a, a + step) + 1.1f + 1.7f * lift, horizon[s]);
				ink[s] = shade[(int)(clampf(lift, 0, 1) * 32 + .5f)];
				if (top[s] < horizon[s]) {
					high = fminf(high, top[s]);
					low = fmaxf(low, end[s]);
				}
			}
			peak = fminf(peak, high);
			for (int p = high; p < low; p++) {
				if (p < 0 || p >= PH || fx_shut4(x, p))
					continue;
				v4f in = p + 1.f - top, out = end - (float)p;
				v4i less = in < out, some, most;
				in = (v4f)(((v4i)in & less) | ((v4i)out & ~less));
				some = in > 0;
				most = in > 1;
				v4u a = (v4u)__builtin_convertvector(in * 256, v4i);
				fx_over4(x, p, ink, ((a & (v4u)~most) | (256 & (v4u)most)) & (v4u)some & fx_open4(x, p));
			}
			v4i nearer = top < horizon;
			horizon = (v4f)(((v4i)top & nearer) | ((v4i)horizon & ~nearer));
		}
	}
	fx_mark(PL_LEFT, peak, PL_LEFT + PL_X * 4, 408);
}
static void pulse_layout(void)
{
	char s[96];
	text_at(face, semi(30), W_, today, LV_ALIGN_TOP_LEFT, 56, 12);
	snprintf(s, sizeof s, "%s  %s", temperature, strstr(w_text, "  ") ? strstr(w_text, "  ") + 2 : "");
	if (*w_cond)
		text_at(face, semi(30), temp_color(fx.celsius), s, LV_ALIGN_TOP_MID, 0, 12);
	if (*next_alarm_disp)
		text_at(face, semi(28), AMB, next_alarm_disp, LV_ALIGN_TOP_RIGHT, -56, 13);
	for (int i = 0; i < wx_hours.n && i < 24; i += 5) { /* what the ridges below them mean */
		int x = PL_LEFT + 4 + i * (PL_X * 4 - 8) / LV_MAX(wx_hours.n - 1, 1);
		struct tm h = *localtime(&wx_hours.h[i].t);
		char hour[12];
		strftime(hour, sizeof hour, time_12h ? "%l %p" : "%H:00", &h);
		lv_obj_t *l = text_at(face, semi(24), G_, i ? hour + (*hour == ' ') : "Now", LV_ALIGN_TOP_LEFT, x - 60, 446);
		lv_obj_set_width(l, 120);
		lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
		snprintf(s, sizeof s, "%d°", wx_hours.h[i].temp);
		l = text_at(face, semi(30), temp_color(*temp_unit == 'F' ? (wx_hours.h[i].temp - 32) / 1.8f : wx_hours.h[i].temp),
			    s, LV_ALIGN_TOP_LEFT, x - 60, 410);
		lv_obj_set_width(l, 120);
		lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
	}
}

/* ==== SWARM: a few hundred lights that agree on the time ==================================== */
#define SW_N 620
static struct {
	float x, y, vx, vy, tx, ty, wait;
	bool home; /* part of a digit, otherwise wandering */
} sw[SW_N];
static void swarm_paint(uint32_t *out, const struct sky_job *j)
{
	static const struct stop night[] = {{0, 0x02050f}, {.5f, 0x071427}, {.85f, 0x12302f}, {1, 0x1b3d30}},
				 day[] = {{0, 0x0b2b45}, {.5f, 0x14485a}, {.85f, 0x2c6a55}, {1, 0x3f7a4c}},
				 grey[] = {{0, 0x0e141d}, {.5f, 0x1b2733}, {.85f, 0x2a3a40}, {1, 0x2d4240}};
	bool dull = j->kind >= WK_CLOUDY && j->kind != WK_WIND;
	const struct stop *s = j->dark_sky ? night : dull ? grey : day;
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			rgb_t c = mulc(grad(s, 4, y / 460.f), j->dark_sky ? 1 : .72f);
			float mist = smooth(.4f, .8f, fbm(x * .004f, y * .012f + 7, 4)) * smooth(120, 420, y);
			c = mixc(c, hx(j->dark_sky ? 0x2a5a58 : 0x9ac0a8), mist * (j->kind == WK_FOG ? .5f : .22f));
			PB[y][x][0] = c.r;
			PB[y][x][1] = c.g;
			PB[y][x][2] = c.b;
		}
	if (j->dark_sky && !dull)
		for (int i = 0; i < 170; i++)
			p_halo(h2(i, 1) * PW, powf(h2(i, 2), 1.4f) * 330, .5f + .7f * powf(h2(i, 3), 5), hx(0xdfe8ff),
			       .35f + .5f * h2(i, 4));
	for (int l = 0; l < 3; l++) { /* tree lines */
		rgb_t c = mixc(hx((uint32_t[]){0x1c4540, 0x0f2c2b, 0x061413}[l]), hx(0x3b7a5c), j->dark_sky ? 0 : .28f - l * .1f);
		for (int x = 0; x < PW; x++) {
			float t = (float[]){360, 392, 428}[l] - (float[]){52, 44, 30}[l] * fbm(x * .012f * (l + 1) + l * 9, l, 5) *
				  (.7f + .6f * vnoise(x * .15f, l));
			for (int y = t; y < PH; y++)
				p_over(x, y, c, clampf(y - t, 0, 1));
		}
	}
	paint_flush(out);
}
static void swarm_targets(void)
{
	struct slots s = slots("ExtraBold", 300, fx.now, 180, 34, 400);
	int n = 0;
	for (int k = 0; k <= 4; k++) {
		int from = n, want = k == 4 ? 12 : 150;
		const struct glyph *g = k < 4 ? s.g[k] : NULL;
		int area = 0;
		if (k < 4 && !g)
			continue;
		if (g) {
			for (int i = 0; i < g->w * g->h; i += 7)
				area += g->a[i] > 128;
			want = LV_MIN(want, area * 7 / 118);
		}
		for (int q = 0; q < 900 && n - from < want && n < SW_N; q++) {
			float u = fmodf(q * .7548777f, 1), v = fmodf(q * .5698403f, 1), x, y; /* even, never a grid */
			if (g) {
				if (glyph_at(g, u * g->w, v * g->h) < 160)
					continue;
				x = s.x[k] + g->ox + u * g->w;
				y = 312 + g->oy + v * g->h;
			} else {
				float a = q * 2.4f, r = 4 * sqrtf(q % 6);
				x = s.colon + cosf(a) * r;
				y = (q < 6 ? 160 : 248) + sinf(a) * r;
			}
			if (fabsf(sw[n].tx - x) + fabsf(sw[n].ty - y) > 1 || !sw[n].home) {
				sw[n].wait = fx.still ? 0 : h2(n, q) * .9f;
				/* a startled hop away from the old place */
				sw[n].vx += (h2(n, 1) - .5f) * 420;
				sw[n].vy += (h2(n, 2) - .8f) * 420;
			}
			sw[n].tx = x;
			sw[n].ty = y;
			sw[n++].home = true;
		}
	}
	for (; n < SW_N; n++)
		sw[n].home = false;
}
static void swarm_step(void)
{
	static char shown[6];
	static uint8_t dot[3][4][15][20]; /* once for each x & 3, so that fx_row() finds whole groups */
	if (!dot[0][0][7][7])
		for (int s = 0; s < 12; s++)
			for (int y = 0; y < 15; y++)
				for (int x = 0; x < 15; x++) {
					float d = hypotf(x - 7, y - 7);
					int v = 255 * fminf(1, clampf(3.3f + s / 4 * .55f - d, 0, 1) +
									  .42f * powf(clampf(1 - d / 7.5f, 0, 1), 2));
					dot[s / 4][s % 4][y][x + s % 4] = v > 3 ? v : 0;
				}
	if ((fx.clock < .1 && !fx.still) || !sw[0].y)
		for (int i = 0; i < SW_N; i++) {
			sw[i].x = h2(i, 11) * PW;
			sw[i].y = 200 + h2(i, 12) * 280;
			sw[i].vx = sw[i].vy = 0;
			sw[i].home = false;
			*shown = 0;
		}
	if (strcmp(shown, fx.now)) {
		swarm_targets();
		COPY(shown, fx.now);
	}
	static const uint32_t looks[][3] = {
	    [WK_NONE] = {0xffd25a, 0xffb02e, 0xe8ff8a},	 [WK_CLEAR] = {0xffd25a, 0xffb02e, 0xe8ff8a},
	    [WK_PARTLY] = {0xffd98a, 0xffc04a, 0xf4ffb0}, [WK_CLOUDY] = {0xe6ecf5, 0xbfd0e6, 0xffe2b0},
	    [WK_FOG] = {0xf5e6c8, 0xe0d2b8, 0xffffff},	 [WK_RAIN] = {0x7fd0ff, 0x4aa8ff, 0xb8ecff},
	    [WK_STORM] = {0xc4a8ff, 0x8f8cff, 0xffffff}, [WK_SNOW] = {0xffffff, 0xd8ebff, 0xbfe0ff},
	    [WK_WIND] = {0xffb35a, 0xff7f3f, 0xffe07a}};
	const uint32_t *look = looks[fx.kind];
	float gust = fx.wind * (1 + .8f * sinf(fx.t * .5f) + .5f * sinf(fx.t * 1.3f)), bolt = flash();
	struct slots s = slots("ExtraBold", 300, fx.now, 180, 34, 400);
	bool settled = fx.since > 2.4f;
	int key[] = {settled ? look[1] : 0, fx.now[0], fx.now[1], fx.now[2], fx.now[3], fx.now[4]};
	bool draw = fx_layer(key, settled ? sizeof key : sizeof *key);
	for (int pass = 0; pass < 2; pass++) {
		for (int k = 0; k < 4 && (pass ? !settled : draw && settled); k++)
			if (s.g[k]) /* their glow fills the shape, so it reads from across the room */
				fx_glyph(s.g[k], s.x[k], 312, look[1], .17f * (fx.was[k] == fx.now[k] ? 1 : clampf(fx.since * .7f - .6f, 0, 1)));
		if (!pass && draw)
			fx_layer_end();
	}
	for (int i = 0; i < SW_N; i++) {
		float px = sw[i].x, py = sw[i].y;
		if (fx.still && sw[i].home) {
			px = sw[i].x = sw[i].tx;
			py = sw[i].y = sw[i].ty;
		} else if (fx.dt > 0) {
			for (float left = fx.dt; left > 0; left -= .034f) {
				float dt = fminf(left, .034f), ax, ay, a = i * 2.4f + fx.t * (.4f + h2(i, 4) * .6f);
				sw[i].wait -= dt;
				if (sw[i].home && sw[i].wait <= 0) {
					ax = (sw[i].tx + 1.7f * sinf(a * 3) - sw[i].x) * 46 - sw[i].vx * 9.5f + gust * .9f * h2(i, 6);
					ay = (sw[i].ty + 1.7f * cosf(a * 2.6f) - sw[i].y) * 46 - sw[i].vy * 9.5f;
				} else { /* wander low over the grass */
					ax = 60 * cosf(a) - sw[i].vx * .9f + gust;
					ay = 60 * sinf(a * 1.3f) - sw[i].vy * .9f +
					     (sw[i].home ? 0 : (330 + 120 * h2(i, 8) - sw[i].y) * .6f);
				}
				sw[i].vx += ax * dt;
				sw[i].vy += ay * dt;
				sw[i].x += sw[i].vx * dt;
				sw[i].y += sw[i].vy * dt;
			}
			if (!sw[i].home)
				sw[i].x = sw[i].x < -12 ? PW + 10 : sw[i].x > PW + 12 ? -10 : sw[i].x;
		}
		float glow = .80f + .20f * sinf(fx.t * (1.2f + h2(i, 3) * 2) + i);
		if (!sw[i].home)
			glow *= .5f + .5f * sinf(fx.t * .8f + i * 1.7f);
		uint32_t c = fx_mix(look[(i * 7) % 3], 0xffffff, bolt * .7f);
		int X = lroundf(px) - 7, Y = lroundf(py) - 7, k = 256 * clampf(glow, 0, 1);
		for (int y = 0; y < 15; y++)
			fx_row(X & ~3, Y + y, 20, c, dot[i % 3][X & 3][y], k, true);
		fx_mark(X, Y, X + 14, Y + 14);
	}
	uint32_t blade = fx.dark_sky ? 0x04100d : 0x0c2a20;
	for (int i = 0; i < 70; i++) { /* grass, bending with the real wind */
		float x = i * 11.7f + 8 * h2(i, 21), h = 26 + 44 * h2(i, 22),
		      lean = (.12f + fx.wind * .012f) * h * (.7f + .5f * sinf(fx.t * (1 + fx.wind * .03f) + i * .35f));
		fx_line(x, PH + 2, x + lean * .4f, PH - h * .55f, 4, blade, 1);
		fx_line(x + lean * .4f, PH - h * .55f, x + lean, PH - h, 2, blade, 1);
	}
}
static void swarm_layout(void)
{
	footer(366, 0xf6fbef, true);
}
