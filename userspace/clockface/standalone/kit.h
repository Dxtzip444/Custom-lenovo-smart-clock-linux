/*
 * kit.h - what the weather-and-music faces share: one reading of the sky and the sound per frame, the time as a
 * mask, colour fields, and the readouts.
 *
 * Every face made with it follows two rules. The weather shapes the picture itself, and is also written out, with or
 * without music. The numerals belong to both: see wm_move(). They stay where they are and can always be read.
 */
#pragma once
enum wm_sky { SK_DAY, SK_NIGHT, SK_CLOUD, SK_RAIN, SK_STORM, SK_SNOW, SK_FOG, SK_WIND, SK_N };
static struct {
	enum wm_sky sky;
	float wet, white, cloud, haze; /* 0..1: rain, snow, cloud cover, fog */
	float wind, wx, wy;	       /* 0 calm .. 1 storm, and where it blows to on a map with north on top */
	float bolt;		       /* lightning right now */
	float live, kick, bass, mid, high; /* the sound, 0 when nothing plays */
	bool enter;			   /* the face has just come up, or starts over */
} wm;
static uint8_t wm_in[PH][PW] __attribute__((aligned(16))); /* the time. It belongs to the face on screen */
static uint8_t wm_rest[PH][PW] __attribute__((aligned(16))); /* the time as it is laid out, before anything moves it */
static float wm_far[FE_H][PW] __attribute__((aligned(16)));
static bool wm_wiping;

static float me_level(float q) /* the spectrum at 0..1 of its width, smoothed over a tenth of it */
{
	float s = 0;
	for (int k = -2; k <= 2; k++)
		s += me_spec(q * .92f + .03f + k * .018f);
	return s / 5;
}
static float wm_bands(int a, int b)
{
	float s = 0;
	for (int i = a; i <= b; i++)
		s += snd.band[i];
	return s / (b - a + 1);
}
static void wm_begin(void) /* first thing in step() */
{
	static int owner = -1;
	static bool rang;
	static double before;
	static signed char places[5];
	signed char now[5] = {info_auto, info_place[0], info_place[1], info_place[2], info_place[3]};
	bool moved = memcmp(places, now, sizeof now);
	memcpy(places, now, sizeof now);
	/* A still picture is made once and from the beginning, so that the same minute always looks the same */
	static struct {
		char now[6];
		int kind, dark, wind, dir, celsius;
	} held, still;
	memset(&still, 0, sizeof still);
	memcpy(still.now, fx.now, sizeof still.now);
	still.kind = fx.kind, still.dark = fx.dark_sky, still.wind = fx.wind, still.celsius = fx.celsius * 10, still.dir = wx_now.wind_dir;
	moved |= fx.still && memcmp(&held, &still, sizeof held);
	held = still;
	if (fx.still)
		wx_rs = 4711;
	wm.enter = owner != (int)cur_face || rang != fx.ring || moved || fx.clock < before || fx.clock < .05;
	owner = cur_face;
	rang = fx.ring;
	before = fx.clock;
	enum wx_kind k = fx.kind;
	wm.sky = k == WK_RAIN ? SK_RAIN : k == WK_STORM ? SK_STORM : k == WK_SNOW ? SK_SNOW : k == WK_FOG ? SK_FOG
		: k == WK_WIND ? SK_WIND : k == WK_CLOUDY ? SK_CLOUD : fx.dark_sky ? SK_NIGHT : SK_DAY;
	bool pours = !strcmp(w_cond, "pouring");
	wm.wet = k == WK_STORM ? .9f : k == WK_RAIN ? (pours ? 1 : .6f) : 0;
	wm.white = k == WK_SNOW;
	wm.haze = k == WK_FOG;
	wm.cloud = k == WK_NONE ? .2f : k == WK_CLEAR ? .05f : k == WK_PARTLY ? .45f : .9f;
	wm.wind = clampf(fx.wind / 50, 0, 1);
	float from = (wx_now.ok ? wx_now.wind_dir : 250) * (float)M_PI / 180;
	wm.wx = -sinf(from);
	wm.wy = cosf(from);
	wm.bolt = flash();
	wm.live = snd.live;
	wm.kick = snd.beat * snd.live;
	wm.bass = snd.bass * snd.live;
	wm.mid = wm_bands(5, 9) * snd.live;
	wm.high = wm_bands(11, 15) * snd.live;
}

/* ---- The time ------------------------------------------------------------------------------ */
struct wm_type {
	const char *font;
	float size, step, gap, base; /* step: from digit to digit. gap: room for the colon. base: the baseline */
	float cx, line;		     /* the middle. line: how far below the hours the minutes stand, 0 for one line */
};
static uint32_t wm_tint(void) /* the light of this weather: by temperature under a clear sky */
{
	static const uint32_t c[SK_N] = {0, 0xa9b6ff, 0xc3ced6, 0x5fe0e6, 0xb48cff, 0xd4e6fa, 0xc6c8ba, 0xb9ec7c};
	return wm.sky == SK_DAY ? temp_color(fx.celsius) : c[wm.sky];
}
static bool wm_slim(void) /* 1:00 .. 9:59 on a 12 h clock */
{
	return time_12h && fx.now[0] == '0';
}
static void wm_stamp(uint8_t *out, const char *s, struct wm_type t)
{
	memset(out, 0, PW * PH);
	if (t.line) {
		for (int i = wm_slim(); i < 4; i++) {
			const struct glyph *g = glyph(t.font, t.size, s[i]);
			float x = t.cx + ((i & 1) - (i < 2 && wm_slim() ? 1 : .5f)) * t.step;
			stamp_glyph(out, g, x - g->ox - g->w / 2.f, t.base + (i / 2) * t.line);
		}
		return;
	}
	struct slots d = slots(t.font, t.size, s, t.step, t.gap, t.cx);
	const struct glyph *dot = glyph(t.font, t.size, ':');
	for (int k = 0; k < 4; k++)
		if (d.g[k])
			stamp_glyph(out, d.g[k], d.x[k], t.base);
	if (dot->a)
		stamp_glyph(out, dot, d.colon - dot->ox - dot->w / 2.f, t.base);
}
/* Lays the time out again when it has changed. A new minute is wiped in from the left. True while wm_in changes. */
static bool wm_time(struct wm_type t)
{
	if (info_top() && !fx.ring && !t.line) /* make room for a line above */
		t.base = fmaxf(t.base, 60 + t.size * .73f);
	static uint8_t was[PH][PW];
	static char shown[6];
	if (wm.enter || strcmp(shown, fx.now)) {
		bool turn = !wm.enter && fx.since < 1 && !fx.still;
		if (turn)
			memcpy(was, wm_in, sizeof was);
		strcpy(shown, fx.now);
		wm_stamp(wm_rest[0], fx.now, t);
		wm_wiping = turn;
		if (!turn) {
			memcpy(wm_in, wm_rest, sizeof wm_in);
			return true;
		}
	}
	if (!wm_wiping)
		return false;
	wm_wiping = fx.since < .9f;
	for (int y = 0; y < PH; y++) {
		int x = clampf(ease_out(fx.since / .9f) * (PW + 320) - y * .6f - 30 * h2(y / 9, 7), 0, PW);
		memcpy(wm_in[y], wm_rest[y], x);
		memcpy(wm_in[y] + x, was[y] + x, PW - x);
	}
	return true;
}
/* The distance to its outline, positive inside, up to reach. Slow, but only once a minute. */
static bool wm_distance(float reach)
{
	static char shown[6];
	if (!wm.enter && !strcmp(shown, fx.now))
		return false;
	strcpy(shown, fx.now);
	static uint8_t flat[PH][PW];
	memcpy(flat, wm_rest, sizeof flat);
	ferro_distance(flat[0], wm_far, reach);
	return true;
}

/*
 * The numerals take part. Called after wm_time(), it lays them out again for this frame:
 *   weight  pixels that each digit puts on with its own quarter of the spectrum
 *   slice   pixels that strips of them are thrown aside on a beat
 * Snow settles on their upper edges until a beat shakes it off. Rain runs off below in fine
 * streaks, longer where the sound is louder. Wind leans and frays
 * them, fog swallows their feet, heat makes them shimmer, lightning tears them for a moment.
 */
#define WM_CAP 22
static uint8_t wm_above[PH][PW], wm_below[PH][PW]; /* pixels down to the next upper edge, and up to the next lower one */
static int wm_top_, wm_end_, wm_left_, wm_right_;  /* where the numerals are */
static float wm_loud[PW];			   /* how loud the part of the spectrum is that belongs to a column */
static void wm_hear(void)
{
	static float eased[4];
	for (int k = 0; k < 4; k++) {
		float want = mixf(.22f + .16f * sinf(fx.t * .8f + k * 1.4f), clampf(wm_bands(k * 4, k * 4 + 3) * 1.25f, 0, 1), wm.live);
		eased[k] += (want - eased[k]) * (wm.enter || fx.still ? 1 : fminf(fx.dt * (want > eased[k] ? 20 : 6), 1));
	}
	float wide = fmaxf(wm_right_ - wm_left_, 1);
	for (int x = 0; x < PW; x++) {
		float at = clampf((x - wm_left_) / wide * 4 - .5f, 0, 2.999f);
		int i = at;
		at = smooth(.25f, .75f, at - i);
		wm_loud[x] = mixf(eased[i], eased[i + 1], at);
	}
}
static void wm_edges(void)
{
	memset(wm_above, 255, sizeof wm_above);
	memset(wm_below, 255, sizeof wm_below);
	wm_top_ = PH, wm_end_ = 0, wm_left_ = PW, wm_right_ = 0;
	for (int x = 0; x < PW; x++) {
		for (int y = PH - 2, n = 255; y >= 0; y--) {
			bool in = wm_rest[y][x] >= 128;
			n = in ? 0 : LV_MIN(n + 1, 255);
			wm_above[y][x] = n;
			if (in) {
				wm_top_ = LV_MIN(wm_top_, y), wm_end_ = LV_MAX(wm_end_, y);
				wm_left_ = LV_MIN(wm_left_, x), wm_right_ = LV_MAX(wm_right_, x);
			}
		}
		for (int y = 1, n = 255; y < PH; y++)
			wm_below[y][x] = n = wm_rest[y][x] >= 128 ? 0 : LV_MIN(n + 1, 255);
	}
}
static void wm_sense(void) /* for numerals that stay as they are, because something flows around them */
{
	static char shown[6];
	wm_distance(30);
	if (wm.enter || strcmp(shown, fx.now)) {
		strcpy(shown, fx.now);
		wm_edges();
	}
	wm_hear();
}
static void wm_move(float weight, float slice)
{
	static float snow, torn;
	static unsigned beats;
	wm_sense();
	if (wm.enter)
		snow = wm.white * .8f;
	if (wm_wiping)
		return;
	float t = fx.still ? 3 : fx.t, room = fx.ring ? 0 : 1;
	if (snd.beats != beats) {
		beats = snd.beats;
		torn = wm.live;
		snow *= 1 - .45f * wm.live;
	}
	torn *= expf(-fx.dt * 7);
	snow = clampf(snow + fx.dt * .12f * (wm.white ? 1 : -4), 0, 1);
	float heat = clampf((fx.celsius - 27) / 10, 0, 1) * (wm.sky == SK_DAY), rip = slice * torn * torn + 26 * wm.bolt * wm.bolt, foot = wm_end_ + 1, high = foot - wm_top_;
	int y0 = LV_MAX(wm_top_ - WM_CAP - 8, 0), y1 = LV_MIN(wm_end_ + 100, fx.ring ? 204 : FE_H);
	float gain[PW + 4] __attribute__((aligned(16))), cap[PW], run[PW], thin[PW];
	for (int x = 0; x < PW; x++) {
		gain[x] = weight * (wm_loud[x] * .95f - .25f) * mixf(.45f, 1, wm.live) + .5f;
		cap[x] = snow * (4 + 8 * vnoise(x * .022f, 3));
		run[x] = 0;
	}
	if (wm.wet > 0)
		for (int x = wm_left_; x <= wm_right_; x++) { /* a hairline here and there, always at the same places, coming and going */
			float h = h2(x, 41), life = .5f + .5f * sinf(t * (.5f + 1.3f * h2(x, 42)) + 40 * h2(x, 43));
			if (h > .30f * wm.wet)
				continue;
			run[x] = life * (14 + 90 * h2(x, 44) * h2(x, 45)) * (.45f + 1.1f * wm_loud[x]);
			thin[x] = .35f + .55f * h2(x, 46);
		}
	bool plain = snow <= 0 && wm.wet <= 0 && wm.haze <= 0;
	CREW(16) for (int y = y0; y < y1; y++) {
		uint8_t *to = wm_in[y];
		float up = clampf((foot - y) / high, 0, 1.2f), dx = -wm.wx * wm.wind * (30 * up * up - 4 + 5 * up * sinf(y * .045f + t * 7)) + heat * 2.6f * sinf(y * .13f - t * 5) * sinf(y * .031f + t);
		if (rip > .5f) { /* strips of uneven height */
			int band = (y + (int)(9 * h2(y / 37, beats))) / 14;
			float toss = h2(band, beats % 997) - .5f;
			dx += fabsf(toss) > .22f ? toss * 2 * rip : 0;
		}
		dx = clampf(dx, -40, 40);
		int s = floorf(dx), a = LV_MAX(1, -s), b = LV_MIN(PW, PW - s);
		float part = dx - s; /* of a pixel, so that a leaning edge stays smooth */
		float sunk = wm.haze * room * .86f * smooth(foot - high * .50f, foot - 4, y + 11 * sinf(t * .4f + y * .02f));
		const float *far = wm_far[y];
		if (s > 0)
			memset(to, 0, s);
		else if (s < 0)
			memset(to + PW + s, 0, -s);
		if (plain) {
			typedef float near4 __attribute__((vector_size(16), aligned(4), may_alias));
			for (int x = 0; x < PW; x += 4) {
				v4f d = *(const v4f *)&far[x], g = *(const v4f *)&gain[x];
				if (x)
					d += (*(const near4 *)&far[x - 1] - d) * part;
				v4i v = __builtin_convertvector(v_clamp(d + g) * 255, v4i);
				if (x + s >= 0 && x + s <= PW - 4)
					for (int k = 0; k < 4; k++)
						to[x + s + k] = v[k];
				else
					for (int k = 0; k < 4; k++)
						if ((unsigned)(x + s + k) < PW)
							to[x + s + k] = v[k];
			}
			continue;
		}
		for (int x = a; x < b; x++) {
			float d = far[x] + (far[x - 1] - far[x]) * part, v = d + gain[x];
			if (cap[x] > 0 && wm_above[y][x] <= WM_CAP)
				v = fmaxf(v, fminf(cap[x] - wm_above[y][x], (d + cap[x] * 1.1f) * 1.2f));
			if (wm_below[y][x] < run[x])
				v = fmaxf(v, thin[x] * (1 - wm_below[y][x] / run[x]));
			v = clampf(v, 0, 1);
			if (sunk > 0 && v > 0)
				v *= 1 - sunk * (.65f + .7f * vnoise(x * .018f + t * .25f, y * .03f));
			to[x + s] = v <= 0 ? 0 : fminf(v, 1) * 255;
		}
	}
}
/* The time in one colour, rows y0 .. y1 */
static void wm_digits(int y0, int y1, uint32_t c, float a)
{
	CREW(32) for (int y = LV_MAX(y0, 0); y < LV_MIN(y1, PH); y++)
		fx_row(0, y, PW, c, wm_in[y], 257 * a, false);
	fx_mark(0, y0, PW - 1, y1 - 1);
}
/*
 * The same, with the sound inside them, in one of three ways:
 *   WM_GLOW   lit from below, as high as the spectrum stands
 *   WM_BARS   the same in thin rows, like a level meter
 *   WM_RINGS  lines that follow the outline and travel inwards, more of them where it is loud
 */
enum wm_inside { WM_GLOW, WM_BARS, WM_RINGS };
static void wm_numerals(enum wm_inside how, int y0, int y1, uint32_t c, uint32_t lit)
{
	float line[PW], high = wm_end_ - wm_top_ + 1, t = fx.still ? 2 : fx.t, flash = fminf(wm.bolt, 1);
	for (int x = 0; x < PW; x++) {
		float u = clampf((x - wm_left_) / fmaxf(wm_right_ - wm_left_, 1), 0, 1);
		line[x] = high * clampf(.12f + .95f * mixf(wm_loud[x], me_level(u), .45f * wm.live), 0, 1.1f) - (u - .5f) * wm.wx * wm.wind * 50;
	}
	c = fx_mix(c, 0xffffff, .6f * flash), lit = fx_mix(lit, 0xffffff, .6f * flash);
	wm_digits(y0, y1, c, 1);
	CREW(16) for (int y = LV_MAX(y0, wm_top_ - 4); y < LV_MIN(y1, LV_MIN(wm_end_ + 4, FE_H)); y++) {
		float up = wm_end_ - y;
		uint8_t m[PW];
		if (how == WM_BARS && (wm_end_ - y) % 7 > 3)
			continue;
		for (int x = 0; x < PW; x++) {
			float k = 0;
			if (!wm_in[y][x])
				;
			else if (how == WM_GLOW)
				k = clampf((line[x] - up) / (high * .55f), 0, 1);
			else if (how == WM_BARS)
				k = clampf(line[x] - up, 0, 1);
			else {
				float d = wm_far[y][x], at = d * .125f - t * .35f;
				k = d < 4 ? 0 : clampf(1.2f + 2.2f * wm_loud[x] - 8 * fabsf(at - floorf(at) - .5f), 0, 1) * clampf(d - 4, 0, 1);
			}
			m[x] = wm_in[y][x] * k;
		}
		fx_row(0, y, PW, lit, m, 256, false);
	}
}
/* A hairline, for drawings made of thousands of them. The caller marks the area. */
static void wm_wire(float x0, float y0, float x1, float y1, uint32_t c, float a, bool add)
{
	float dx = x1 - x0, dy = y1 - y0;
	bool flat = fabsf(dx) >= fabsf(dy);
	float s0 = flat ? x0 : y0, s1 = flat ? x1 : y1, o = flat ? y0 : x0, m = flat ? (dx ? dy / dx : 0) : dx / dy;
	if (s0 > s1) {
		o = flat ? y1 : x1;
		float s = s0;
		s0 = s1, s1 = s;
	}
	int from = LV_MAX((int)ceilf(s0), 0), to = LV_MIN((int)ceilf(s1) - 1, flat ? PW - 1 : PH - 1), k = a * 256, at = (o + (from - s0) * m) * 65536, step = m * 65536;
	for (int s = from; s <= to; s++, at += step) {
		int p = at >> 16, f = at >> 8 & 255, x = flat ? s : p, y = flat ? p : s, b = k * f >> 8;
		if (add) {
			fx_addpx(x, y, c, k - b);
			fx_addpx(flat ? x : x + 1, flat ? y + 1 : y, c, b);
		} else {
			fx_px(x, y, c, k - b);
			fx_px(flat ? x : x + 1, flat ? y + 1 : y, c, b);
		}
	}
}

/* ---- Fields: a value for every second pixel, coloured after it has been smoothed -------------- */
#define FW 400
#define FH 240
static int16_t wm_f[FH + 2][FW + 8] __attribute__((aligned(16)));   /* 0..1023 */
static uint32_t wm_c[FH + 2][FW + 8] __attribute__((aligned(16)));  /* or a colour each */
static float wm_v[2][FH + 2][FW + 8] __attribute__((aligned(16))); /* working space */
static uint8_t wm_b[2][PH][PW] __attribute__((aligned(16)));
static inline v4f v_sin(v4f turns) /* sin(2 pi x) to about .1 % */
{
	v4f t = turns - __builtin_convertvector(__builtin_convertvector(turns + 4096, v4i), v4f) + 4095.5f;
	v4f a = (v4f)((v4i)t & 0x7fffffff), p = t * (a * 16 - 8);
	a = (v4f)((v4i)p & 0x7fffffff);
	return p * (.775f + .225f * a);
}
static inline v4f v_sqrt(v4f v) /* to about .1 %, 0 for 0 */
{
	v4f y = (v4f)(0x5f3759df - (v4u)((v4i)v >> 1));
	y *= 1.5f - .5f * v * y * y;
	y *= 1.5f - .5f * v * y * y;
	return v * y;
}
static inline v4f v_abs(v4f v)
{
	return (v4f)((v4i)v & 0x7fffffff);
}
static inline v4f v_floor(v4f v)
{
	return __builtin_convertvector(__builtin_convertvector(v + 4096, v4i) - 4096, v4f);
}
static inline v4f v_mix(v4f a, v4f b, v4f t)
{
	return a + (b - a) * t;
}
static inline void wm_put(int x, int y, v4f v) /* 0..1 into the field */
{
	v4i i = __builtin_convertvector(v_clamp(v) * 1023, v4i);
	for (int k = 0; k < 4; k++)
		wm_f[y][x + k] = i[k];
}
static void wm_lut(uint32_t lut[1024], const struct stop *s, int n)
{
	for (int i = 0; i < 1024; i++) {
		rgb_t v = grad(s, n, i / 1023.f);
		lut[i] = (uint32_t)v.r << 16 | (uint32_t)v.g << 8 | (uint32_t)v.b;
	}
}
static inline v4u wm_blend(v4u a, v4u b, v4u k) /* k: 0..256 */
{
	v4u l = 256 - k;
	return ((((a & 0xff00ff) * l + (b & 0xff00ff) * k) >> 8) & 0xff00ff) | ((((a & 0xff00) * l + (b & 0xff00) * k) >> 8) & 0xff00);
}
static inline void wm_store(int x, int y, v4u c) /* four pixels, opaque, behind what LVGL drew */
{
	v4u *p = (v4u *)&wx_work[y * PW + x];
	uint32_t o;
	memcpy(&o, &wx_occ[y * PW + x], 4);
	if (!o || fx_front) {
		if (!fx_front || y < fx_front_end)
			*p = c | 0xff000000u;
		return;
	}
	v4u open = fx_open4(x, y);
	*p = (*p & ~open) | ((c | 0xff000000u) & open);
}
/* The field in the colours of out, and of in where the time is. shade: optional, 0..255 per cell, multiplied in */
static void wm_blit(int rows, const uint32_t *out, const uint32_t *in)
{
	CREW(16) for (int y = 0; y < rows * 2; y++) {
		const int16_t *p = wm_f[y / 2], *q = wm_f[LV_MIN((y + 1) / 2, rows - 1)];
		const uint8_t *m = wm_in[y];
		int a = p[0] + q[0];
		for (int x = 0; x < PW; x += 4) {
			int i = x / 2, b = p[i + 1] + q[i + 1], c = x + 4 < PW ? p[i + 2] + q[i + 2] : b;
			int k0 = a / 2, k1 = (a + b) / 4, k2 = b / 2, k3 = (b + c) / 4;
			a = c;
			uint32_t t;
			memcpy(&t, m + x, 4);
			v4u v;
			if (!t || !in)
				v = (v4u){out[k0], out[k1], out[k2], out[k3]};
			else {
				v = (v4u){in[k0], in[k1], in[k2], in[k3]};
				if (t != ~0u)
					v = wm_blend((v4u){out[k0], out[k1], out[k2], out[k3]}, v,
						     (v4u){m[x] + (m[x] >> 7), m[x + 1] + (m[x + 1] >> 7), m[x + 2] + (m[x + 2] >> 7), m[x + 3] + (m[x + 3] >> 7)});
			}
			wm_store(x, y, v);
		}
	}
	fx_mark(0, 0, PW - 1, rows * 2 - 1);
}
static inline uint32_t wm_avg(uint32_t a, uint32_t b)
{
	return ((a ^ b) >> 1 & 0x7f7f7f) + (a & b);
}
static void wm_blit_rgb(int rows) /* the same for a field of colours. The time is up to the caller */
{
	CREW(16) for (int y = 0; y < rows * 2; y++) {
		const uint32_t *p = wm_c[y / 2], *q = wm_c[LV_MIN((y + 1) / 2, rows - 1)];
		uint32_t a = y & 1 ? wm_avg(p[0], q[0]) : p[0];
		for (int x = 0; x < PW; x += 4) {
			int i = x / 2, j = LV_MIN(i + 2, FW - 1);
			uint32_t b = y & 1 ? wm_avg(p[i + 1], q[i + 1]) : p[i + 1], c = y & 1 ? wm_avg(p[j], q[j]) : p[j];
			wm_store(x, y, (v4u){a, wm_avg(a, b), b, wm_avg(b, c)});
			a = c;
		}
	}
	fx_mark(0, 0, PW - 1, rows * 2 - 1);
}
/* A whole-screen picture of palette indexes: outside and inside the time */
static void wm_index(const uint8_t (*at)[PW], int rows, const uint32_t out[256], const uint32_t in[256])
{
	CREW(16) for (int y = 0; y < rows; y++) {
		const uint8_t *m = wm_in[y], *p = at[y];
		for (int x = 0; x < PW; x += 4) {
			uint32_t t;
			memcpy(&t, m + x, 4);
			v4u v;
			if (!t)
				v = (v4u){out[p[x]], out[p[x + 1]], out[p[x + 2]], out[p[x + 3]]};
			else {
				v = (v4u){in[p[x]], in[p[x + 1]], in[p[x + 2]], in[p[x + 3]]};
				if (t != ~0u)
					v = wm_blend((v4u){out[p[x]], out[p[x + 1]], out[p[x + 2]], out[p[x + 3]]}, v,
						     (v4u){m[x] + (m[x] >> 7), m[x + 1] + (m[x + 1] >> 7), m[x + 2] + (m[x + 2] >> 7), m[x + 3] + (m[x + 3] >> 7)});
			}
			wm_store(x, y, v);
		}
	}
	fx_mark(0, 0, PW - 1, rows - 1);
}
static uint8_t wm_tile[256][256]; /* smooth noise that repeats, about 8 bumps across */
static void wm_noise(void)
{
	if (wm_tile[1][1])
		return;
	for (int y = 0; y < 256; y++)
		for (int x = 0; x < 256; x++) {
			float s = 0, a = .55f;
			for (int o = 0, n = 8; o < 4; o++, n *= 2, a *= .5f) {
				float u = x * n / 256.f, v = y * n / 256.f;
				int i = u, j = v;
				u -= i, v -= j;
				u = u * u * (3 - 2 * u), v = v * v * (3 - 2 * v);
#define LAT(a, b) h2(((a) % n) + o * 97, ((b) % n) + o * 31)
				s += a * mixf(mixf(LAT(i, j), LAT(i + 1, j), u), mixf(LAT(i, j + 1), LAT(i + 1, j + 1), u), v);
#undef LAT
			}
			wm_tile[y][x] = clampf((s / 1.03f - .5f) * 1.7f + .5f, .004f, 1) * 255;
		}
}
static inline float wm_cloud(float x, float y) /* 0..1, repeats every 256 */
{
	int xi = floorf(x), yi = floorf(y);
	float u = x - xi, v = y - yi;
	const uint8_t *a = wm_tile[yi & 255], *b = wm_tile[(yi + 1) & 255];
	return mixf(mixf(a[xi & 255], a[(xi + 1) & 255], u), mixf(b[xi & 255], b[(xi + 1) & 255], u), v) * (1 / 255.f);
}

/* ---- Readouts ------------------------------------------------------------------------------ */
static const char *wm_words(void) /* "Rain" */
{
	const char *s = strstr(w_text, "  ");
	return *w_cond ? s ? s + 2 : "" : "";
}
/* A song may be written in letters the display fonts lack */
static const lv_font_t *wm_font_for(const char *name, int size, const char *s)
{
	for (const char *p = s; *p; p++)
		if ((unsigned char)*p >= 0xc6 && (unsigned char)*p != 0xe2 && (unsigned char)*p != 0xef)
			return semi(size);
	return font(name, size);
}
static lv_obj_t *wm_label(lv_obj_t *p, const char *f, int size, uint32_t c, const char *s, lv_align_t a, int x, int y, int width)
{
	const lv_font_t *type = wm_font_for(f, size, s);
	lv_obj_t *l = text_at(p, type, c, s, a, x, y);
	lv_point_t need;
	lv_text_get_size(&need, s, type, 0, 0, LV_COORD_MAX, LV_TEXT_FLAG_NONE);
	if (width && need.x > width) {
		lv_obj_set_width(l, width);
		lv_obj_set_height(l, lv_font_get_line_height(type));
		lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
	}
	return l;
}
static const char *wm_date(void)
{
	static char s[80];
	snprintf(s, sizeof s, "%s%s", today, !time_12h ? "" : tm_now.tm_hour >= 12 ? "  PM" : "  AM");
	return s;
}
static const char *wm_weather(void) /* "72°  Rain" */
{
	static char s[96];
	snprintf(s, sizeof s, "%s  %s", temperature, wm_words());
	return *w_cond ? s : "";
}
/* The song that plays, or else the next alarm. Tap a song for the player. */
static void wm_next(lv_obj_t *p, const char *f, int size, uint32_t c, lv_align_t a, int x, int y, int width)
{
	char s[340];
	if (song_on())
		snprintf(s, sizeof s, *media.artist && width >= 300 ? LV_SYMBOL_AUDIO "  %s, %s" : LV_SYMBOL_AUDIO "  %s", media.title, media.artist);
	else if (*next_alarm_disp)
		snprintf(s, sizeof s, LV_SYMBOL_BELL "  %s", next_alarm_disp);
	else
		return;
	lv_obj_t *l = wm_label(p, f, size, c, s, a, x, y, width);
	if (song_on()) {
		lv_obj_set_clickable(l, true);
		lv_obj_add_event_cb(l, on_pill_tap, LV_EVENT_CLICKED, NULL);
	}
}
static lv_obj_t *wm_strip(int y, int h)
{
	foot = box(face, 0, y, 800, h, 0, 0);
	lv_obj_set_style_bg_opa(foot, 0, 0);
	return foot;
}
/* The user's own arrangement. False when the face decides. plate: what stands above the time gets a ground of its own */
static bool wm_info(const char *f, int size, uint32_t c, int y, bool plate)
{
	if (info_auto)
		return false;
	static const lv_align_t top[] = {LV_ALIGN_TOP_LEFT, LV_ALIGN_TOP_MID, LV_ALIGN_TOP_RIGHT}, low[] = {LV_ALIGN_LEFT_MID, LV_ALIGN_CENTER, LV_ALIGN_RIGHT_MID};
	wm_strip(y, LV_MIN(60, PH - y));
	uint32_t light = (c >> 16 & 255) * 3 + (c >> 8 & 255) * 6 + (c & 255);
	for (int i = 0; i < 4; i++) {
		int at = info_place[i], col = at % 3;
		if (at < 0)
			continue;
		bool above = at < 3, mid = false;
		for (int k = 0; k < 4; k++)
			mid |= info_place[k] == (above ? 1 : 4);
		lv_obj_t *p = above ? face : foot;
		int x = col == 0 ? 28 : col == 1 ? 0 : -28, width = mid ? 238 : 366;
		uint32_t before = lv_obj_get_child_count(p);
		if (i == 3)
			wm_next(p, f, size, c, above ? top[col] : low[col], x, above ? 16 : 0, width);
		else {
			const char *s = i == 0 ? wm_date() : i == 1 ? wm_weather() : temp_ok ? hi_lo : "";
			if (*s)
				wm_label(p, f, size, c, s, above ? top[col] : low[col], x, above ? 16 : 0, width);
		}
		if (plate && above && lv_obj_get_child_count(p) > before) {
			lv_obj_t *l = lv_obj_get_child(p, -1);
			lv_obj_set_style_bg_color(l, lv_color_hex(light > 1280 || cur_face == FACE_STANDBY_NIGHT ? 0x0b0c11 : 0xf6f5ef), 0);
			lv_obj_set_style_bg_opa(l, LV_OPA_COVER, 0);
			lv_obj_set_style_radius(l, 12, 0);
			lv_obj_set_style_pad_hor(l, 12, 0);
			lv_obj_set_style_pad_ver(l, 3, 0);
			lv_obj_set_pos(l, col == 0 ? 16 : col == 1 ? 0 : -16, 12);
		}
	}
	return true;
}
/* One line at the bottom: date, weather, song or alarm */
static void wm_foot(const char *f, int size, uint32_t c, int y)
{
	if (wm_info(f, size, c, y, true))
		return;
	lv_obj_t *p = wm_strip(y, 60);
	wm_label(p, f, size, c, wm_date(), LV_ALIGN_LEFT_MID, 26, 0, 0);
	wm_label(p, f, size, c, wm_weather(), LV_ALIGN_CENTER, song_on() ? -92 : 0, 0, song_on() ? 266 : 280);
	wm_next(p, f, size, c, LV_ALIGN_RIGHT_MID, -26, 0, song_on() ? 330 : 250);
}
/* The four corners: date and weather above, high and low and what comes next below */
static void wm_corners(const char *f, int size, uint32_t c, int top, int low)
{
	if (wm_info(f, size, c, LV_MIN(low - 12, 420), false))
		return;
	wm_label(face, f, size, c, wm_date(), LV_ALIGN_TOP_LEFT, 28, top, 0);
	wm_label(face, f, size, c, wm_weather(), LV_ALIGN_TOP_RIGHT, -28, top, 400);
	lv_obj_t *p = wm_strip(low, 480 - low);
	if (temp_ok)
		wm_label(p, f, size, c, hi_lo, LV_ALIGN_TOP_LEFT, 28, 0, 0);
	wm_next(p, f, size, c, LV_ALIGN_TOP_RIGHT, -28, 0, 440);
}
/* A column beside a time in two lines */
static void wm_side(const char *f, int x, int y, int width, uint32_t c, uint32_t dim)
{
	wm_label(face, f, 92, c, temperature, LV_ALIGN_TOP_LEFT, x - 4, y, width);
	wm_label(face, f, strlen(wm_words()) > 10 ? 26 : 34, c, wm_words(), LV_ALIGN_TOP_LEFT, x, y + 104, width);
	if (temp_ok)
		wm_label(face, f, 25, dim, hi_lo, LV_ALIGN_TOP_LEFT, x, y + 150, width);
	lv_obj_t *p = wm_strip(380, 100);
	wm_label(p, f, 25, c, wm_date(), LV_ALIGN_TOP_LEFT, x, 8, width);
	wm_next(p, f, 25, dim, LV_ALIGN_TOP_LEFT, x, 44, width);
}
static void wm_flat(uint32_t *out, uint32_t c, float grain)
{
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			rgb_t v = mulc(hx(c), 1 + (h2(x, y) - .5f) * grain);
			PB[y][x][0] = v.r;
			PB[y][x][1] = v.g;
			PB[y][x][2] = v.b;
		}
	paint_flush(out);
}
static enum wm_sky wm_job_sky(const struct sky_job *j) /* for paint(), which runs on its own thread */
{
	enum wx_kind k = j->kind;
	return k == WK_RAIN ? SK_RAIN : k == WK_STORM ? SK_STORM : k == WK_SNOW ? SK_SNOW : k == WK_FOG ? SK_FOG
	       : k == WK_WIND ? SK_WIND : k == WK_CLOUDY ? SK_CLOUD : j->dark_sky ? SK_NIGHT : SK_DAY;
}
