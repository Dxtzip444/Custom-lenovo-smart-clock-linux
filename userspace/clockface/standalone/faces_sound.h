/*
 * Faces that listen (sound.h), first part: Scope, Groove, Sand.
 *
 * Each has a life of its own while nothing plays, and wakes up with snd.live. While an alarm rings the face
 * stays on screen behind the buttons (fx.ring): it then draws the time above y = 200, and layout() is not
 * called. Everything here follows samples that are really on their way to the speaker.
 */
#pragma once
static inline float st(float normal, float ringing)
{
	return fx.ring ? ringing : normal;
}
static bool song_on(void)
{
	return !strcmp(media.state, "playing") && *media.title;
}
/* The usual footer. While music plays, the song takes the place of weather and alarm. */
static void listen_footer(int y, uint32_t col, bool icon)
{
	if (!song_on() || !info_auto) {
		footer(y, col, icon);
		return;
	}
	char s[340];
	foot = box(face, 0, y, 800, 66, 0, 0);
	lv_obj_set_style_bg_opa(foot, 0, 0);
	snprintf(s, sizeof s, "%s%s", today, !time_12h ? "" : tm_now.tm_hour >= 12 ? "   PM" : "   AM");
	text_at(foot, semi(30), col, s, LV_ALIGN_LEFT_MID, 26, 0);
	snprintf(s, sizeof s, *media.artist ? LV_SYMBOL_AUDIO "   %s  ·  %s" : LV_SYMBOL_AUDIO "   %s", media.title, media.artist);
	lv_obj_t *l = text_at(foot, semi(28), col, s, LV_ALIGN_RIGHT_MID, -26, 0);
	lv_obj_set_width(l, 510);
	lv_obj_set_height(l, lv_font_get_line_height(semi(28)));
	lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_RIGHT, 0);
	lv_obj_set_clickable(l, true);
	lv_obj_add_event_cb(l, on_pill_tap, LV_EVENT_CLICKED, NULL);
}
/* The time as one mask of the whole screen, for faces that build it out of something else. */
struct type {
	const char *font;
	float size, step, gap, base;
};
static void stamp_glyph(uint8_t *out, const struct glyph *g, float x, float y)
{
	int X = lroundf(x) + g->ox, Y = lroundf(y) + g->oy;
	for (int j = LV_MAX(0, -Y); j < g->h && Y + j < PH; j++)
		for (int i = LV_MAX(0, -X); i < g->w && X + i < PW; i++)
			out[(Y + j) * PW + X + i] = LV_MAX(out[(Y + j) * PW + X + i], g->a[j * g->w + i]);
}
static void stamp_time(uint8_t *out, const char *s, struct type t)
{
	struct slots d = slots(t.font, t.size, s, t.step, t.gap, 400);
	const struct glyph *dot = glyph(t.font, t.size, ':');
	memset(out, 0, PW * PH);
	for (int k = 0; k < 4; k++)
		if (d.g[k])
			stamp_glyph(out, d.g[k], d.x[k], t.base);
	if (dot->a)
		stamp_glyph(out, dot, d.colon - dot->ox - dot->w / 2.f, t.base);
}
static inline v4f v_clamp(v4f v) /* to 0..1 */
{
	v4i lo = v > 0, hi = v < 1;
	return (v4f)(((v4i)v & lo & hi) | ((v4i)(v4f){1, 1, 1, 1} & ~hi));
}
static inline v4u v_alpha(v4f v) /* 0..1 to 0..256 */
{
	return (v4u)__builtin_convertvector(v_clamp(v) * 256, v4i);
}
static inline v4f v_bytes(const uint8_t *m) /* four bytes to 0..1 */
{
	uint32_t q;
	memcpy(&q, m, 4);
	return __builtin_convertvector((v4i){q & 255, q >> 8 & 255, q >> 16 & 255, q >> 24}, v4f) * (1 / 255.f);
}

/* ==== SCOPE: an oscilloscope that draws the time. The sound is on its deflection plates. ======= */
static uint8_t sc_glow[PH][PW]; /* the phosphor: it lights up at once and fades slowly */
static void scope_paint(uint32_t *out, const struct sky_job *j)
{
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float dx = (x - 400) / 400.f, dy = (y - 240) / 240.f, v = 1 - .42f * (dx * dx * .7f + dy * dy * .5f),
			      glass = smooth(.9f, 0, hypotf(dx + .55f, dy + 1.1f)) * .10f,
			      gx = fabsf(remainderf(x - 400, 72)), gy = fabsf(remainderf(y - 216, 72)), line = 0;
			if (fabsf(x - 400.f) <= 361 && y >= 71 && y <= 361) {
				line = fmaxf(clampf(1 - gx, 0, 1), clampf(1 - gy, 0, 1)) * .17f;
				float tick = fmaxf((fabsf(y - 216.f) < 5) * clampf(1 - fabsf(remainderf(x - 400, 14.4f)), 0, 1),
						   (fabsf(x - 400.f) < 5) * clampf(1 - fabsf(remainderf(y - 216, 14.4f)), 0, 1));
				line = fmaxf(line, tick * .30f);
			}
			rgb_t c = mulc(hx(j->dark_sky ? 0x05120e : 0x081a14), v);
			c = mixc(c, hx(0x7fd8b4), line * v);
			PB[y][x][0] = c.r + 150 * glass * .5f;
			PB[y][x][1] = c.g + 190 * glass * .5f;
			PB[y][x][2] = c.b + 180 * glass * .5f;
		}
	paint_flush(out);
	memset(sc_glow, 0, sizeof sc_glow);
}
/* Strokes of a digit one unit high and .58 wide: lines have rx == 0, the rest are arcs in degrees. */
struct stroke {
	float x, y, rx, ry, a, b; /* x, y, 0, 0, to x, to y  or  center, radii, from, to */
};
static const struct stroke sc_digit[10][5] = {
    {{.29f, .5f, .29f, .5f, -90, 270}},
    {{.08f, .21f, 0, 0, .33f, 0}, {.33f, 0, 0, 0, .33f, 1}},
    {{.29f, .28f, .27f, .28f, 192, 398}, {.503f, .452f, 0, 0, .02f, 1}, {.02f, 1, 0, 0, .58f, 1}},
    {{.28f, .24f, .25f, .24f, 200, 450}, {.28f, .74f, .29f, .26f, 270, 520}},
    {{.42f, 1, 0, 0, .42f, 0}, {.42f, 0, 0, 0, 0, .7f}, {0, .7f, 0, 0, .60f, .7f}},
    {{.52f, 0, 0, 0, .10f, 0}, {.10f, 0, 0, 0, .06f, .45f}, {.27f, .68f, .30f, .32f, 226, 510}},
    {{.29f, .68f, .29f, .32f, 180, 540}, {.52f, .68f, .52f, .68f, 180, 256}},
    {{0, 0, 0, 0, .56f, 0}, {.56f, 0, 0, 0, .18f, 1}},
    {{.29f, .24f, .25f, .24f, 90, 450}, {.29f, .74f, .29f, .26f, 270, 630}},
    {{.29f, .32f, .29f, .32f, 0, 360}, {.06f, .32f, .52f, .68f, 0, 76}},
};
static uint8_t sc_beam[32][36] __attribute__((aligned(16)));
static void scope_spot(float x, float y) /* the brightest of what was there and the beam */
{
	int X = lroundf(x) - 16, Y = lroundf(y) - 16;
	if (X < 0 || X > PW - 32 || Y < 0 || Y > PH - 32)
		return;
	typedef uint8_t v16 __attribute__((vector_size(16), aligned(1), may_alias));
	for (int j = 0; j < 32; j++)
		for (int i = 0; i < 32; i += 16) {
			v16 *p = (v16 *)&sc_glow[Y + j][X + i], a = *p, b = *(v16 *)&sc_beam[j][i], m = (v16)(a > b);
			*p = (a & m) | (b & ~m);
		}
}
static float sc_run; /* how far along the waveform the beam is */
static void scope_move(float x, float y, float nx, float ny, float amp)
{
	float w = snd.wave[(int)sc_run & (SN_WAVE - 1)] * amp;
	sc_run += 1.7f;
	scope_spot(x + nx * w, y + ny * w);
}
static void scope_strokes(int d, float x, float y, float h, float upto, float amp)
{
	for (const struct stroke *s = sc_digit[d]; s < sc_digit[d] + 5 && (s->rx || s->a || s->b); s++) {
		float len = s->rx ? fabsf(s->b - s->a) * M_PI / 180 * (s->rx + s->ry) / 2 : hypotf(s->a - s->x, s->b - s->y);
		int n = len * h / 2.4f;
		for (int i = 0; i <= n * clampf(upto, 0, 1); i++) {
			float q = (float)i / n, a = mixf(s->a, s->b, q) * (float)M_PI / 180;
			if (s->rx)
				scope_move(x + (s->x + s->rx * cosf(a)) * h, y + (s->y + s->ry * sinf(a)) * h, cosf(a), sinf(a), amp);
			else
				scope_move(x + mixf(s->x, s->a, q) * h, y + mixf(s->y, s->b, q) * h, (s->b - s->y) / len,
					   (s->x - s->a) / len, amp);
		}
		upto = upto * 2 - 1;
	}
}
static void scope_step(void)
{
	static uint32_t lut[256];
	static uint32_t tint;
	if (!sc_beam[16][16])
		for (int y = 0; y < 32; y++)
			for (int x = 0; x < 32; x++) {
				float d = hypotf(x - 16, y - 16);
				sc_beam[y][x] = fmaxf(255 * clampf(3.1f - d, 0, 1), 104 * expf(-d / 4.4f) - 104 * expf(-15.5f / 4.4f));
			}
	uint32_t c = fx.kind == WK_RAIN ? 0x46cfff : fx.kind == WK_STORM ? 0x9a86ff : fx.kind == WK_SNOW ? 0xcfe6ff
						: fx.celsius > 29 ? 0xffa632 : 0x35ff94;
	if (tint != c || !lut[255])
		for (int i = 0; i < 256; i++) { /* what the phosphor looks like when it is that bright */
			float k = i / 255.f;
			lut[i] = fx_mix(fx_mix(0, c, fminf(1, k * 1.5f)), 0xffffff, smooth(.55f, 1.1f, k) * .85f);
		}
	tint = c;
	typedef uint8_t v16 __attribute__((vector_size(16), may_alias));
	bool calm = fx.still || !fx.dt;
	for (int y = 0; y < PH && fx.dt > 0; y++)
		for (int x = 0; x < PW; x += 16) {
			v16 *p = (v16 *)&sc_glow[y][x], v = *p, fall = (y > 344 ? (v >> 1) + (v >> 3) : (v >> 2) + (v >> 4)) + ((v16)(v > 0) & 1);
			*p = v - fall;
		}
	if (calm)
		memset(sc_glow, 0, sizeof sc_glow);
	sc_run = 0;
	float h = st(212, 142), y0 = st(96, 32), k = h / 212, adv = 166 * k, gap = 58 * k,
	      amp = (fx.still ? 0 : (snd.alarm ? 26 : 15) * k * smooth(.02f, .4f, snd.live) * (.35f + .65f * snd.level));
	int first = time_12h && fx.now[0] == '0';
	float x = 400 - ((4 - first) * adv + gap) / 2 + (adv - .58f * h) / 2;
	for (int i = first; i < 4; i++) {
		if (i == 2) {
			for (int d = 0; d < 2; d++)
				for (int a = 0; a < 20; a++)
					scope_move(x - (adv - .58f * h) / 2 + gap / 2 + 6 * k * cosf(a * .314f),
						   y0 + h * (d ? .70f : .32f) + 6 * k * sinf(a * .314f), cosf(a * .314f), sinf(a * .314f), amp * .6f);
			x += gap;
		}
		/* a new digit is written by the beam, the old one is left to fade */
		float q = fx.was[i] != fx.now[i] ? fx.since * 1.6f - (3 - i) * .25f : 2;
		if (q > 0)
			scope_strokes(fx.now[i] - '0', x, y0, h, q, amp);
		x += adv;
	}
	if (!fx.ring) { /* below: the waveform, or the temperature of the next 24 hours while nothing plays */
		float live = smooth(.1f, .7f, snd.live), lo = 1e9, hi = -1e9, dot = 44 + fmodf(fx.t * 90, 712), last = -1, doty = 396;
		for (int i = 0; i < wx_hours.n; i++) {
			lo = fminf(lo, wx_hours.h[i].temp);
			hi = fmaxf(hi, wx_hours.h[i].temp);
		}
		for (float X = 44; X <= 756; X += 2.4f) {
			float q = (X - 44) / 712 * (wx_hours.n - 1.001f), t = 0, w = 0;
			int i = q;
			if (wx_hours.n > 1) {
				float a = q - i;
				a = a * a * (3 - 2 * a);
				t = 18 - 36 * (mixf(wx_hours.h[i].temp, wx_hours.h[i + 1].temp, a) - lo) / fmaxf(hi - lo, 4);
				t += (h2(X, fx.t * 20) - .5f) * .12f * mixf(wx_hours.h[i].pop, wx_hours.h[i + 1].pop, a) * !fx.still;
			}
			int s = (X - 44) / 712 * (SN_WAVE - 2);
			w = -mixf(snd.wave[s], snd.wave[s + 1], (X - 44) / 712 * (SN_WAVE - 2) - s) * 48;
			w = 396 + mixf(t, w, live);
			for (int k = 1, n = last < 0 ? 1 : 1 + fabsf(w - last) / 2.4f; k <= n; k++)
				scope_spot(X - 2.4f * (n - k) / n, last < 0 ? w : mixf(last, w, (float)k / n));
			last = w;
			if (X <= dot)
				doty = w;
		}
		if (!fx.still && live < .5f)
			fx_glow(dot, doty, 40, c, .45f);
	}
	for (int ty = 0; ty < PH; ty += FX_T)
		for (int tx = 0; tx < PW; tx += FX_T) {
			uint64_t any = 0;
			for (int y = ty; y < ty + FX_T; y++)
				any |= *(uint64_t *)&sc_glow[y][tx] | *(uint64_t *)&sc_glow[y][tx + 8];
			if (!any)
				continue;
			for (int y = ty; y < ty + FX_T; y++)
				for (int X = tx; X < tx + FX_T; X += 4) {
					uint32_t q;
					memcpy(&q, &sc_glow[y][X], 4);
					if (!q || fx_shut4(X, y))
						continue;
					v4u *p = (v4u *)&wx_work[y * PW + X];
					*p = fx_sum4(*p, (v4u){lut[q & 255], lut[q >> 8 & 255], lut[q >> 16 & 255], lut[q >> 24]} & fx_open4(X, y));
				}
			fx_mark(tx, ty, tx + FX_T - 1, ty + FX_T - 1);
		}
}
static void scope_layout(void)
{
	char s[340];
	uint32_t dim = 0x8fe6c0;
	snprintf(s, sizeof s, "CH 1    %s%s", today, !time_12h ? "" : tm_now.tm_hour >= 12 ? "  PM" : "  AM");
	text_at(face, semi(27), dim, s, LV_ALIGN_TOP_LEFT, 40, 22);
	if (*next_alarm_disp) {
		snprintf(s, sizeof s, "TRIG    %s", next_alarm_disp);
		text_at(face, semi(27), dim, s, LV_ALIGN_TOP_RIGHT, -40, 22);
	}
	if (song_on())
		snprintf(s, sizeof s, *media.artist ? "%s  ·  %s" : "%s", media.title, media.artist);
	else
		snprintf(s, sizeof s, "%s   %s", temperature, strstr(w_text, "  ") ? strstr(w_text, "  ") + 2 : "");
	lv_obj_t *l = text_at(face, semi(26), dim, s, LV_ALIGN_TOP_MID, 0, 440);
	lv_obj_set_width(l, 700);
	lv_obj_set_height(l, lv_font_get_line_height(semi(26)));
	lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
}

/* ==== GROOVE: one engraved line, wound from the middle outwards. It swells to form the time. ==== */
#define GR_CX 400
#define GR_PITCH 8.4f
#define GR_END 404 /* the paper below stays plain */
static int gr_cy; /* the middle these are for */
static float gr_turn[PH][PW];	  /* how many windings out, where the line is */
static uint16_t gr_r[PH][PW / 4]; /* distance from the middle, and direction, of each group of four */
static uint8_t gr_dir[PH][PW / 4], gr_mask[2][PH * PW];
static void groove_paint(uint32_t *out, const struct sky_job *j)
{
	rgb_t paper = hx(j->dark_sky ? 0x141a33 : 0xf1e6d0);
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float n = (fbm(x * .02f, y * .02f, 3) - .5f) * .05f + (h2(x, y) - .5f) * .035f,
			      v = 1 - .10f * smooth(200, 520, hypotf(x - 400, (y - 230) * 1.2f));
			rgb_t c = mulc(paper, v * (1 + n));
			PB[y][x][0] = c.r;
			PB[y][x][1] = c.g;
			PB[y][x][2] = c.b;
		}
	paint_flush(out);
}
static void groove_step(void)
{
	static char shown[6];
	int middle = st(206, 118);
	const int cy = middle;
	if (gr_cy != middle || !gr_turn[0][0]) {
		gr_cy = middle;
		*shown = 0;
		for (int y = 0; y < PH; y++)
			for (int x = 0; x < PW; x++) {
				float r = hypotf(x - GR_CX, y - cy), a = atan2f(y - cy, x - GR_CX) / (2 * (float)M_PI) + .5f;
				gr_turn[y][x] = r / GR_PITCH - a + 2;
				if ((x & 3) == 1) {
					gr_r[y][x / 4] = r;
					gr_dir[y][x / 4] = fminf(a * 256, 255);
				}
			}
	}
	struct type t = {"Black", st(276, 180), st(181, 118), st(64, 42), st(306, 182)};
	if (strcmp(shown, fx.now)) {
		memcpy(gr_mask[0], gr_mask[1], sizeof gr_mask[0]);
		stamp_time(gr_mask[1], fx.now, t);
		COPY(shown, fx.now);
	}
	uint32_t ink = fx.dark_sky ? 0xe9dfc6 : 0x1b2140, line = fx_mix(ink, fx.dark_sky ? 0x141a33 : 0xf1e6d0, .38f),
		 hot = fx.dark_sky ? 0xff9a5a : 0xd8391f;
	/* The bass leaves the middle and travels outwards, so each ring is a moment of the last 1.5 seconds. */
	static float push[1024], wide[1024];
	static uint32_t color[1024];
	float wind = fx.still ? 0 : .06f + fx.wind * .003f;
	bool drops = !fx.still && (fx.kind == WK_RAIN || fx.kind == WK_STORM);
	for (int r = 0; r < 640; r++) {
		float ago = r / 3.4f, f = ago - (int)ago, p = mixf(snd.past[(snd.hop - (int)ago) & 255], snd.past[(snd.hop - (int)ago - 1) & 255], f),
		      out = 1 - r / 900.f, hit = ago < 250 ? smooth(.30f, 1, p) * out * snd.live : 0;
		if (drops) {
			float d = fmodf(fx.t * 150, 560) - r;
			hit = fmaxf(hit, .55f * expf(-d * d / 420) * out);
		}
		push[r] = wind * sinf(r * .035f - fx.t * 1.1f) * smooth(10, 120, r) - .42f * hit;
		wide[r] = .85f + 1.7f * hit;
		color[r] = fx_mix(line, hot, hit * 1.2f);
	}
	float sweep = fx.since * 190 - 10; /* the new minute is cut in one turn of the record */
	int last = fx.ring ? PH : GR_END;
	for (int y = 0; y < last; y++) {
		float low = smooth(0, 26, last - y) + fx.ring;
		for (int x = 0; x < PW; x += 4) {
			if (fx_shut4(x, y))
				continue;
			int r = gr_r[y][x / 4], i = y * PW + x;
			const uint8_t *m = gr_mask[gr_dir[y][x / 4] < sweep] + i;
			uint32_t q;
			memcpy(&q, m, 4);
			v4f turn = *(v4f *)&gr_turn[y][x] + push[r], d = turn - __builtin_convertvector(__builtin_convertvector(turn, v4i), v4f) - .5f;
			d = (v4f)((v4i)d & 0x7fffffff) * GR_PITCH;
			v4f w = q ? wide[r] + v_bytes(m) * (3.1f - .5f * wide[r]) : wide[r] - (v4f){0};
			v4u a = v_alpha((w - d) * fminf(low, 1)) & fx_open4(x, y);
			fx_over4(x, y, q ? fx_v4(fx_mix(color[r], ink, (q & 255) / 255.f)) : fx_v4(color[r]), a);
		}
	}
	fx_mark(0, 0, PW - 1, last - 1);
}
static void groove_layout(void)
{
	listen_footer(408, fx.dark_sky ? 0xf1e7d0 : 0x1b2140, true);
}

/* ==== SAND: grains on a steel plate. Its patterns are the ones a violin bow draws (Chladni). ===== */
#define SA_N 6200
#define SA_HOME 4300
#define SA_GW 201
#define SA_GH 121
static struct {
	float x, y, z, vx, vy, vz, tx, ty;
} sa[SA_N];
static float sa_field[SA_GH][SA_GW]; /* how much the plate moves there. Sand gathers where it does not. */
static void sand_paint(uint32_t *out, const struct sky_job *j)
{
	for (int y = 0; y < PH; y++) {
		float streak = vnoise(3, y * .9f) * .5f + vnoise(9, y * .21f) * .5f;
		for (int x = 0; x < PW; x++) {
			float grain = .5f * streak + .5f * vnoise(x * .012f, y * 1.7f), dx = (x - 260) / 620.f, dy = (y - 60) / 420.f,
			      sheen = expf(-(dx * dx + dy * dy) * 1.6f), edge = -sd_rr(x, y, 399.5f, 239.5f, 392, 232, 26);
			rgb_t c = mixc(hx(j->dark_sky ? 0x15181f : 0x20242c), hx(j->dark_sky ? 0x3a4354 : 0x5a6272), sheen * .75f);
			c = mulc(c, .82f + .36f * grain);
			c = mulc(c, 1 - .25f * smooth(1.2f, 0, edge / 9)); /* bevel */
			c = mixc(c, hx(0xaab6c8), .5f * smooth(2, 0, fabsf(edge - 1.5f)));
			c = mixc(hx(0x07080a), c, smooth(-.5f, .5f, edge));
			PB[y][x][0] = c.r;
			PB[y][x][1] = c.g;
			PB[y][x][2] = c.b;
		}
	}
	for (int k = 0; k < 4; k++) { /* the screws that hold it */
		float cx = k & 1 ? 768 : 32, cy = k & 2 ? 448 : 32;
		p_disc(cx + 1, cy + 2, 11, hx(0x050608), .7f);
		p_disc(cx, cy, 10, hx(0x6d7686), 1);
		p_disc(cx - 1, cy - 1, 8, hx(0x8d97a8), .8f);
		for (int i = -7; i <= 7; i++)
			for (int w = -1; w <= 1; w++)
				p_over(cx + i * cosf(k * 1.3f + .4f) - w * sinf(k * 1.3f + .4f), cy + i * sinf(k * 1.3f + .4f) + w * cosf(k * 1.3f + .4f), hx(0x20242c), .9f);
	}
	paint_flush(out);
}
static void sand_mode(int which)
{
	static const uint8_t modes[12][2] = {{2, 5}, {3, 5}, {1, 6}, {3, 7}, {4, 7}, {2, 7}, {5, 8}, {3, 8}, {4, 9}, {6, 9}, {5, 7}, {2, 9}};
	int m = modes[which % 12][0], n = modes[which % 12][1];
	float cx[2][SA_GW], cy[2][SA_GH];
	for (int k = 0; k < 2; k++) {
		for (int i = 0; i < SA_GW; i++)
			cx[k][i] = cosf((k ? n : m) * (float)M_PI * i / (SA_GW - 1));
		for (int i = 0; i < SA_GH; i++)
			cy[k][i] = cosf((k ? n : m) * (float)M_PI * i / (SA_GH - 1));
	}
	for (int y = 0; y < SA_GH; y++)
		for (int x = 0; x < SA_GW; x++) {
			sa_field[y][x] = cx[0][x] * cy[1][y] - cx[1][x] * cy[0][y];
		}
}
static void sand_targets(void)
{
	struct slots s = slots("Black", st(276, 180), fx.now, st(181, 118), st(64, 42), 400);
	const struct glyph *g[5] = {s.g[0], s.g[1], s.g[2], s.g[3], glyph("Black", st(276, 180), ':')};
	float area[5] = {0}, sum = 0, base = st(306, 182);
	for (int k = 0; k < 5; k++)
		if (g[k]) {
			for (int i = 0; i < g[k]->w * g[k]->h; i += 5)
				area[k] += g[k]->a[i] > 128;
			sum += area[k];
		}
	for (int n = 0, k = 0; k < 5; k++) {
		if (!g[k])
			continue;
		int want = k == 4 ? SA_HOME - n : SA_HOME * area[k] / sum;
		float pen = k < 4 ? s.x[k] : s.colon - g[k]->ox - g[k]->w / 2.f;
		for (int q = 0; q < 60000 && want > 0 && n < SA_HOME; q++) {
			float u = fmodf(q * .7548777f, 1), v = fmodf(q * .5698403f, 1);
			if (glyph_at(g[k], u * g[k]->w, v * g[k]->h) < 128)
				continue;
			float x = pen + g[k]->ox + u * g[k]->w, y = base + g[k]->oy + v * g[k]->h;
			if (fabsf(sa[n].tx - x) + fabsf(sa[n].ty - y) > 2 && !fx.still) {
				sa[n].vz = 90 + 150 * h2(n, 3); /* the plate is struck, everything that has to move jumps */
				sa[n].z += .01f;
			}
			sa[n].tx = x;
			sa[n++].ty = y;
			want--;
		}
	}
}
static void sand_step(void)
{
	static char shown[6];
	static bool rang;
	static int mode = -1;
	static unsigned struck;
	static float heard;
	if ((fx.clock < .1 && !fx.still) || !sa[0].y || rang != fx.ring) {
		for (int i = 0; i < SA_N && (!sa[0].y || fx.clock < .1); i++) {
			sa[i].x = 20 + h2(i, 11) * 760;
			sa[i].y = 20 + h2(i, 12) * 440;
			sa[i].z = sa[i].vx = sa[i].vy = sa[i].vz = 0;
		}
		*shown = 0;
		rang = fx.ring;
	}
	bool minute = strcmp(shown, fx.now);
	if (minute) {
		sand_targets();
		COPY(shown, fx.now);
	}
	/* One pattern per pitch. Without sound, one per minute. */
	int want = snd.on && snd.top >= 0 ? snd.top : mode < 0 || minute ? tm_now.tm_min + 5 : mode;
	heard += fx.dt;
	if (want % 12 != mode % 12 && (heard > 1.6f || mode < 0 || minute)) {
		mode = want;
		heard = 0;
		sand_mode(mode);
		for (int i = SA_HOME; i < SA_N && !snd.on && !fx.still; i++)
			sa[i].vz = 60 + 80 * h2(i, 3);
	}
	bool kick = snd.beats != struck && snd.live > .2f;
	struck = snd.beats;
	float force = kick ? (snd.alarm ? 1.35f : .55f + .6f * snd.bass) : 0, shake = snd.level * snd.live, dt = fminf(fx.dt, .05f);
	uint32_t c = fx.kind == WK_SNOW ? 0xf3f7ff : fx_mix(0xffd993, temp_color(fx.celsius), .12f);
	const uint32_t bright[4] = {c, fx_mix(c, 0xffffff, .35f), fx_mix(c, 0x8a5a2a, .25f), fx_mix(c, 0xffffff, .12f)},
		       dull[4] = {fx_mix(c, 0x6b5a48, .55f), fx_mix(c, 0x6b5a48, .40f), fx_mix(c, 0x4b4038, .65f), fx_mix(c, 0x6b5a48, .5f)};
	uint32_t seed = fx.t * 1000;
	for (int i = 0; i < SA_N; i++) {
		bool home = i < SA_HOME;
		if (fx.still) {
			if (home) {
				sa[i].x = sa[i].tx;
				sa[i].y = sa[i].ty;
			}
			sa[i].z = 0;
		} else if (dt > 0) {
			uint32_t r = h32(seed + i * 7919);
			float a = (r & 1023) * (2 * (float)M_PI / 1024), b = (r >> 10 & 1023) / 1023.f;
			if (kick && (r >> 20 & 7) < 6) {
				sa[i].vz += force * (70 + 230 * b * b);
				sa[i].z += .01f;
				sa[i].vx += force * (home ? 60 : 25) * b * cosf(a);
				sa[i].vy += force * (home ? 60 : 25) * b * sinf(a);
			}
			if (sa[i].z > 0) {
				sa[i].vz -= 900 * dt;
				sa[i].z += sa[i].vz * dt;
				if (sa[i].z <= 0)
					sa[i].z = sa[i].vz = 0;
			}
			if (home) {
				float dx = sa[i].tx - sa[i].x, dy = sa[i].ty - sa[i].y;
				if (fabsf(dx) + fabsf(dy) > .4f || sa[i].z > 0) {
					sa[i].vx += (dx * 60 - sa[i].vx * 13) * dt;
					sa[i].vy += (dy * 60 - sa[i].vy * 13) * dt;
				} else
					sa[i].vx = sa[i].vy = 0;
				if (shake > .1f && (r >> 28) < 5) {
					sa[i].x += shake * 1.6f * cosf(a);
					sa[i].y += shake * 1.6f * sinf(a);
				}
			} else {
				int gx = LV_CLAMP(1, (int)(sa[i].x / 4), SA_GW - 2), gy = LV_CLAMP(1, (int)(sa[i].y / 4), SA_GH - 2);
				float f = sa_field[gy][gx], gxf = (sa_field[gy][gx + 1] - sa_field[gy][gx - 1]) / 8, gyf = (sa_field[gy + 1][gx] - sa_field[gy - 1][gx]) / 8,
				      slope = gxf * gxf + gyf * gyf + 4e-5f, away = fabsf(f);
				if (away > .05f || kick) { /* walks to the nearest line that stays quiet, thrown about where the plate swings most */
					float gox = -f * gxf / slope * 9, goy = -f * gyf / slope * 9, fast = hypotf(gox, goy), most = 150 + 160 * shake;
					if (fast > most)
						gox *= most / fast, goy *= most / fast;
					sa[i].vx += ((gox + cosf(a) * away * 70 - sa[i].vx) * 9) * dt;
					sa[i].vy += ((goy + sinf(a) * away * 70 - sa[i].vy) * 9) * dt;
				} else
					sa[i].vx = sa[i].vy = 0;
			}
			sa[i].x = clampf(sa[i].x + sa[i].vx * dt, 12, 787);
			sa[i].y = clampf(sa[i].y + sa[i].vy * dt, 12, 467);
		}
		int x = sa[i].x, y = sa[i].y - sa[i].z, big = home ? 3 : 2;
		uint32_t ink = (home ? bright : dull)[i & 3];
		if (sa[i].z > 1)
			for (int k = 0; k < 2; k++)
				fx_px(x + 2 + sa[i].z * .35f, y + sa[i].z + 2 + k, 0, 90);
		else if (home)
			fx_span(x + 1, x + 3, y + 3, 0, 80);
		for (int k = 0; k < big; k++)
			for (int q = 0; q < big; q++)
				fx_px(x + q, y + k, ink, k + q == 4 ? 120 : 256);
		fx_mark(x, y, x + 4 + sa[i].z * .35f, y + 4 + sa[i].z);
	}
}
static void sand_layout(void)
{
	listen_footer(390, 0xf6efe2, true);
}
