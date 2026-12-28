/*
 * fx.h - animated drawing for clock faces, without LVGL invalidations.
 *
 * A face's step() draws a complete frame of moving things over what LVGL last flushed. Only the
 * 16x16 tiles it touched are restored, redrawn and pushed to the panel. Everything drawn here stays
 * BEHIND LVGL objects (labels, toasts, the volume bar), unless fx_front is set.
 *
 * Rules for step(): runs on the LVGL thread, never touches lv_ objects, never allocates per frame,
 * derives everything from fx (time, weather, digits). It is also called with dt == 0 to redraw a
 * frame after LVGL has flushed, and with still == true when motion is off or the room is dark.
 *
 * What does not move belongs in the still layer: drawn once, then free until it changes. First thing in step():
 *   if (fx_layer(&key, sizeof key)) { ... draw ...; fx_layer_end(); }
 * key is everything the drawing depends on. fx_solid() lets later drawing pass behind it.
 */
#pragma once
#include "paint.h"
#include "crew.h"
#include <assert.h>
#include <pthread.h>
#include <sys/time.h>
#define FX_T 16
#define FX_TW (PW / FX_T)
#define FX_TH (PH / FX_T)
enum wx_kind { WK_NONE, WK_CLEAR, WK_PARTLY, WK_CLOUDY, WK_FOG, WK_RAIN, WK_STORM, WK_SNOW, WK_WIND };
static struct {
	double clock;	/* seconds the face has been running */
	float t, dt;	/* the same, wrapped every 2 hours so sinf() stays smooth */
	float sec;	/* 0..60, second of the minute with fraction */
	float since;	/* seconds since the digits changed, large when they did not just change */
	/* "HHMM" before and after the change. An "h" follows on a 12 h clock: it hides the leading zero. */
	char was[6], now[6];
	enum wx_kind kind;   /* WK_NONE when the weather is unknown or scenes are off */
	bool dark_sky;	     /* sun is down */
	float day;	     /* 0 sunrise .. 1 sunset, or 0 sunset .. 1 sunrise in the dark */
	float wind;	     /* km/h, plausible default when unknown */
	float celsius;	     /* 18 when unknown */
	bool ring;	     /* the alarm is ringing: the time belongs above y = 200, buttons cover the rest */
	bool still;
} fx;
/* The daemon's richer weather. n == 0 / ok == false when it has not been written yet. */
static struct {
	bool ok;
	int wind, wind_dir, humidity, cloud; /* km/h, degrees, %, % */
} wx_now;
static struct {
	int n;
	struct {
		time_t t;
		char cond[24];
		int temp, pop, wind; /* user's unit, % or -1 when unknown, km/h */
	} h[24];
} wx_hours;
static int temp_now, temp_hi, temp_lo;
static bool temp_ok;

static bool fx_front;		/* draw over LVGL instead of behind it */
static int fx_front_end = PH; /* above this row only, while a toast or the volume bar is up */
static uint8_t fx_new[FX_TH][FX_TW], fx_old[FX_TH][FX_TW], fx_held[FX_TH][FX_TW], fx_fixed[FX_TH][FX_TW];
static bool fx_stale = true; /* LVGL has drawn over the still layer since it was made */
static int fx_torn[4] = {0, 0, PW - 1, PH - 1}; /* where: x1, y1, x2, y2 in whole tiles */
static bool fx_fresh = true; /* LVGL has drawn anywhere: for faces that keep their own record of the panel */

static enum wx_kind kind_of(const char *c)
{
	if (!*c)
		return WK_NONE;
	if (strstr(c, "lightning"))
		return WK_STORM;
	if (strstr(c, "snow") || !strcmp(c, "hail"))
		return WK_SNOW;
	if (strstr(c, "rain") || !strcmp(c, "pouring"))
		return WK_RAIN;
	if (!strcmp(c, "fog"))
		return WK_FOG;
	if (strstr(c, "wind"))
		return WK_WIND;
	if (strstr(c, "partly"))
		return WK_PARTLY;
	if (!strcmp(c, "sunny") || strstr(c, "clear"))
		return WK_CLEAR;
	return WK_CLOUDY;
}
/* cold blue .. mild green .. hot red, for liquids, lines and accents */
static uint32_t temp_color(float c)
{
	static const struct stop s[] = {{-15, 0xb9a6ff}, {-2, 0x6fb4ff}, {9, 0x2fd0e6}, {16, 0x2fdca0},
					{19, 0x9be15a},	 {22, 0xffcf45}, {28, 0xff953a}, {35, 0xff4f48}};
	rgb_t v = grad(s, 8, c);
	return (uint32_t)v.r << 16 | (uint32_t)v.g << 8 | (uint32_t)v.b;
}
static inline uint32_t fx_mix(uint32_t a, uint32_t b, float t)
{
	int k = clampf(t, 0, 1) * 256;
	int r = (a >> 16 & 255) + ((((int)(b >> 16 & 255) - (int)(a >> 16 & 255)) * k) >> 8);
	int g = (a >> 8 & 255) + ((((int)(b >> 8 & 255) - (int)(a >> 8 & 255)) * k) >> 8);
	int l = (a & 255) + ((((int)(b & 255) - (int)(a & 255)) * k) >> 8);
	return r << 16 | g << 8 | l;
}
/* easing: back-out overshoots a little, good for things that land */
static inline float ease_out(float x)
{
	x = 1 - clampf(x, 0, 1);
	return 1 - x * x * x;
}
static inline float ease_back(float x)
{
	x = clampf(x, 0, 1) - 1;
	return 1 + 2.4f * x * x * x + 1.4f * x * x;
}

/* ---- Pixels ------------------------------------------------------------------------------ */
static void fx_mark(float left, float top, float right, float bottom) /* rounds outwards */
{
	int x1 = LV_MAX((int)floorf(left), 0) / FX_T, y1 = LV_MAX((int)floorf(top), 0) / FX_T,
	    x2 = LV_MIN((int)ceilf(right), PW - 1), y2 = LV_MIN((int)ceilf(bottom), PH - 1);
	if (x2 < 0 || y2 < 0)
		return;
	x2 /= FX_T;
	y2 /= FX_T;
	for (int y = y1; y <= y2; y++)
		for (int x = x1; x <= x2; x++)
			fx_new[y][x] = 1;
}
static inline bool fx_can(int x, int y)
{
	return (unsigned)x < PW && (unsigned)y < PH &&
	       (fx_front ? y < fx_front_end : !wx_occ[y * PW + x]);
}
/* a is 0..256. The caller marks the area. */
static inline void fx_px(int x, int y, uint32_t c, int a)
{
	if (a <= 0 || !fx_can(x, y))
		return;
	uint32_t *p = &wx_work[y * PW + x], v = *p;
	if (a >= 256) {
		*p = 0xff000000u | c;
		return;
	}
	uint32_t rb = v & 0xff00ff, g = v & 0xff00;
	rb = (rb + ((((c & 0xff00ff) - rb) * a) >> 8)) & 0xff00ff;
	g = (g + ((((c & 0xff00) - g) * a) >> 8)) & 0xff00;
	*p = 0xff000000u | rb | g;
}
static inline void fx_addpx(int x, int y, uint32_t c, int a) /* light: adds up, never wraps */
{
	if (a <= 0 || !fx_can(x, y))
		return;
	uint32_t *p = &wx_work[y * PW + x], v = *p;
	int r = (v >> 16 & 255) + (((c >> 16 & 255) * a) >> 8),
	    g = (v >> 8 & 255) + (((c >> 8 & 255) * a) >> 8), b = (v & 255) + (((c & 255) * a) >> 8);
	*p = 0xff000000u | LV_MIN(r, 255) << 16 | LV_MIN(g, 255) << 8 | LV_MIN(b, 255);
}

/*
 * The same for four pixels next to each other, alpha 0..256 each. x is a multiple of 4, so a group never
 * crosses the edge of the screen. fx_open4() is all ones where drawing is allowed.
 */
static inline v4u fx_v4(uint32_t v)
{
	return (v4u){v, v, v, v};
}
static inline v4u fx_open4(int x, int y)
{
	uint32_t o;
	memcpy(&o, &wx_occ[y * PW + x], 4);
	if (fx_front || !o)
		return fx_v4(fx_front && y >= fx_front_end ? 0 : ~0u);
	return (v4u)((v4u){o & 255, o >> 8 & 255, o >> 16 & 255, o >> 24} == 0);
}
static inline bool fx_shut4(int x, int y) /* nothing to do here: all four are covered */
{
	uint32_t o;
	memcpy(&o, &wx_occ[y * PW + x], 4);
	return !fx_front && (o & 255) && (o & 0xff00) && (o & 0xff0000) && o >> 24;
}
static inline void fx_over4(int x, int y, v4u c, v4u a)
{
	v4u *p = (v4u *)&wx_work[y * PW + x], v = *p, k = 256 - a;
	*p = 0xff000000u | ((((v & 0xff00ff) * k + (c & 0xff00ff) * a) >> 8) & 0xff00ff) |
	     ((((v & 0xff00) * k + (c & 0xff00) * a) >> 8) & 0xff00);
}
static inline v4u fx_sum4(v4u a, v4u b) /* saturating */
{
	v4u rb = (a & 0xff00ff) + (b & 0xff00ff), g = (a & 0xff00) + (b & 0xff00), o = rb & 0x1000100, h = g & 0x10000;
	return 0xff000000u | ((rb | (o - (o >> 8))) & 0xff00ff) | ((g | (h - (h >> 8))) & 0xff00);
}
static inline void fx_add4(int x, int y, v4u c, v4u a)
{
	v4u *p = (v4u *)&wx_work[y * PW + x];
	*p = fx_sum4(*p, ((((c & 0xff00ff) * a) >> 8) & 0xff00ff) | ((((c & 0xff00) * a) >> 8) & 0xff00));
}
/* One row of color c through an 8 bit mask, times k / 256. k is 0..257. add: as light */
static void fx_row(int x, int y, int n, uint32_t c, const uint8_t *m, int k, bool add)
{
	if ((unsigned)y >= PH || k <= 0)
		return;
	if (x < 0) {
		m -= x;
		n += x;
		x = 0;
	}
	n = LV_MIN(n, PW - x);
	for (; n > 0 && (x & 3 || n < 4); x++, m++, n--) {
		if (*m && add)
			fx_addpx(x, y, c, (*m * k) >> 8);
		else if (*m)
			fx_px(x, y, c, (*m * k) >> 8);
	}
	v4u color = fx_v4(c);
	for (; n >= 4; x += 4, m += 4, n -= 4) {
		uint32_t q;
		memcpy(&q, m, 4);
		if (!q || fx_shut4(x, y))
			continue;
		v4u a = (((v4u){q & 255, q >> 8 & 255, q >> 16 & 255, q >> 24} * (uint32_t)k) >> 8) & fx_open4(x, y);
		if (add)
			fx_add4(x, y, color, a);
		else
			fx_over4(x, y, color, a);
	}
	for (; n > 0; x++, m++, n--) {
		if (*m && add)
			fx_addpx(x, y, c, (*m * k) >> 8);
		else if (*m)
			fx_px(x, y, c, (*m * k) >> 8);
	}
}

static inline void fx_span(int x1, int x2, int y, uint32_t c, int a) /* inclusive */
{
	x1 = LV_MAX(x1, 0);
	x2 = LV_MIN(x2, PW - 1);
	if ((unsigned)y >= PH || (fx_front && y >= fx_front_end))
		return;
	if (a < 256) {
		if (a <= 0)
			return;
		for (; x1 <= x2 && x1 & 3; x1++)
			fx_px(x1, y, c, a);
		v4u color = fx_v4(c), alpha = fx_v4(a);
		for (; x1 + 3 <= x2; x1 += 4)
			if (!fx_shut4(x1, y))
				fx_over4(x1, y, color, alpha & fx_open4(x1, y));
		for (; x1 <= x2; x1++)
			fx_px(x1, y, c, a);
		return;
	}
	uint32_t *p = &wx_work[y * PW];
	const uint8_t *occ = &wx_occ[y * PW];
	for (; x1 <= x2; x1++)
		if (!occ[x1] || fx_front)
			p[x1] = 0xff000000u | c;
}

/* ---- Shapes. Coordinates and alpha are floats, edges are antialiased. ------------------------ */
static void fx_rect(int x, int y, int w, int h, uint32_t c, float a)
{
	int k = a * 256;
	for (int j = LV_MAX(y, 0); j < LV_MIN(y + h, PH); j++)
		fx_span(x, x + w - 1, j, c, k);
	fx_mark(x, y, x + w - 1, y + h - 1);
}
static void fx_ellipse(float cx, float cy, float rx, float ry, uint32_t c, float a)
{
	int y1 = LV_MAX((int)floorf(cy - ry - 1), 0), y2 = LV_MIN((int)ceilf(cy + ry + 1), PH - 1);
	int k = a * 256;
	for (int y = y1; y <= y2; y++) {
		float dy = (y - cy) / (ry + .5f), q = 1 - dy * dy;
		if (q <= 0)
			continue;
		float half = (rx + .5f) * sqrtf(q), edge = clampf(ry * q + .4f, 0, 1);
		int x1 = floorf(cx - half), x2 = ceilf(cx + half), in1 = ceilf(cx - half + .5f), in2 = cx + half - .5f;
		if (in1 > in2)
			in1 = in2 = x2 + 1;
		else
			fx_span(in1, in2, y, c, k * edge);
		for (int x = x1; x <= x2; x = x + 1 == in1 ? in2 + 1 : x + 1)
			fx_px(x, y, c, k * edge * clampf(half - fabsf(x - cx) + .5f, 0, 1));
	}
	fx_mark(cx - rx - 1, y1, cx + rx + 1, y2);
}
static inline void fx_disc(float cx, float cy, float r, uint32_t c, float a)
{
	fx_ellipse(cx, cy, r, r, c, a);
}
static void fx_ring(float cx, float cy, float r, float w, uint32_t c, float a)
{
	float ro = r + w / 2 + 1, ri = fmaxf(r - w / 2 - 1, 0);
	int k = a * 256;
	for (int y = LV_MAX((int)(cy - ro), 0); y <= LV_MIN((int)ceilf(cy + ro), PH - 1); y++) {
		float dy = y - cy, out = sqrtf(fmaxf(ro * ro - dy * dy, 0)),
		      in = sqrtf(fmaxf(ri * ri - dy * dy, 0));
		for (int side = -1; side <= 1; side += 2) {
			int x1 = floorf(side < 0 ? cx - out : cx + in), x2 = ceilf(side < 0 ? cx - in : cx + out);
			if (in <= 0 && side > 0)
				x1 = floorf(cx - in) + 1;
			for (int x = x1; x <= x2; x++)
				fx_px(x, y, c,
				      k * clampf(w / 2 - fabsf(hypotf(x - cx, dy) - r) + .5f, 0, 1));
			fx_mark(x1, y, x2, y);
		}
	}
}
/* additive soft light, radius r where it reaches zero */
static void fx_glow(float cx, float cy, float r, uint32_t c, float a)
{
	int y1 = LV_MAX((int)(cy - r), 0), y2 = LV_MIN((int)(cy + r), PH - 1);
	float k = 256 * clampf(a, 0, 1), inv = 1 / (r * r);
	const v4u color = fx_v4(c);
	if (k < 1)
		return;
	CREW(16) for (int y = y1; y <= y2; y++) {
		float dy2 = (y - cy) * (y - cy), half = sqrtf(fmaxf(r * r - dy2, 0)), top = 1 - dy2 * inv;
		int x = LV_MAX((int)(cx - half), 0) & ~3, x2 = LV_MIN((int)(cx + half), PW - 1);
		if (k * top * top < 1)
			continue;
		v4f d = {x - cx, x + 1 - cx, x + 2 - cx, x + 3 - cx};
		for (; x <= x2; x += 4, d += 4) {
			if (fx_shut4(x, y))
				continue;
			v4f q = top - d * d * inv;
			fx_add4(x, y, color,
				(v4u)__builtin_convertvector(k * q * q, v4i) & (v4u)(q > 0) & fx_open4(x, y));
		}
	}
	fx_mark(cx - r, cy - r, cx + r, cy + r);
}
/* round-capped line of width w. Cost follows its length, not its bounding box. */
static void fx_line_in(int top, int low, float x0, float y0, float x1, float y1, float w, uint32_t c, float a) /* only the rows top .. low */
{
	float dx = x1 - x0, dy = y1 - y0, len2 = dx * dx + dy * dy, r = w / 2 + .5f;
	bool flat = fabsf(dx) >= fabsf(dy);
	float m = flat ? (dx ? dy / dx : 0) : dx / dy, half = r * sqrtf(1 + m * m) + 1;
	float s0 = flat ? x0 : y0, s1 = flat ? x1 : y1, o = flat ? y0 : x0;
	int from = LV_MAX((int)floorf(fminf(s0, s1) - r), flat ? 0 : top),
	    to = LV_MIN((int)ceilf(fmaxf(s0, s1) + r), flat ? PW - 1 : low), k = a * 256;
	float upright = 1 / sqrtf(1 + m * m), body0 = fminf(s0, s1) + 2 * r + 1, body1 = fmaxf(s0, s1) - 2 * r - 1;
	for (int s = from; s <= to; s++) {
		float mid = o + (clampf(s, fminf(s0, s1), fmaxf(s0, s1)) - s0) * m;
		int p1 = floorf(mid - half), p2 = ceilf(mid + half), end = p2, start = p1;
		if (flat) {
			p1 = LV_MAX(p1, top);
			p2 = LV_MIN(p2, low);
		}
		if (s > body0 && s < body1) { /* away from the round ends the distance is a plain difference */
			for (int p = p1; p <= p2; p++) {
				float cover = r - fabsf(p - mid) * upright;
				if (cover > 0)
					fx_px(flat ? s : p, flat ? p : s, c, cover >= 1 ? k : (int)(k * cover));
			}
			p2 = p1 - 1;
		}
		for (int p = p1; p <= p2; p++) {
			float px = flat ? s : p, py = flat ? p : s,
			      u = len2 > 0 ? clampf(((px - x0) * dx + (py - y0) * dy) / len2, 0, 1) : 0,
			      ex = px - x0 - dx * u, ey = py - y0 - dy * u, d2 = ex * ex + ey * ey;
			if (d2 < r * r)
				fx_px(px, py, c, k * clampf(r - sqrtf(d2), 0, 1));
		}
		if (flat)
			fx_mark(s, start, s, end);
		else
			fx_mark(start, s, end, s);
	}
}
static void fx_line(float x0, float y0, float x1, float y1, float w, uint32_t c, float a)
{
	fx_line_in(0, PH - 1, x0, y0, x1, y1, w, c, a);
}
/* filled polygon, any simple shape, up to 64 points as x,y pairs */
static void fx_poly(const float *p, int n, uint32_t c, float a)
{
	static float cover[PW + 2];
	float lo = 1e9, hi = -1e9, left = 1e9, right = -1e9;
	for (int i = 0; i < n; i++) {
		lo = fminf(lo, p[i * 2 + 1]);
		hi = fmaxf(hi, p[i * 2 + 1]);
		left = fminf(left, p[i * 2]);
		right = fmaxf(right, p[i * 2]);
	}
	int x1 = clampf(floorf(left), 0, PW - 1), x2 = clampf(ceilf(right), 0, PW - 1), k = a * 256;
	for (int y = LV_MAX((int)floorf(lo), 0); y <= LV_MIN((int)ceilf(hi), PH - 1); y++) {
		memset(cover + x1, 0, (x2 - x1 + 2) * sizeof *cover);
		for (int sub = 0; sub < 4; sub++) {
			float sy = y - .375f + sub * .25f, xs[64];
			int m = 0;
			for (int i = 0, j = n - 1; i < n; j = i++) {
				float ay = p[j * 2 + 1], by = p[i * 2 + 1];
				if ((ay <= sy) != (by <= sy) && m < 64)
					xs[m++] = p[j * 2] + (sy - ay) / (by - ay) * (p[i * 2] - p[j * 2]);
			}
			for (int i = 1; i < m; i++)
				for (int j = i; j && xs[j] < xs[j - 1]; j--) {
					float v = xs[j];
					xs[j] = xs[j - 1];
					xs[j - 1] = v;
				}
			for (int i = 0; i + 1 < m; i += 2) {
				float l = clampf(xs[i] + .5f, x1, x2 + 1), r = clampf(xs[i + 1] + .5f, x1, x2 + 1);
				int il = l, ir = r;
				if (il == ir) {
					cover[il] += .25f * (r - l);
					continue;
				}
				cover[il] += .25f * (il + 1 - l);
				for (int x = il + 1; x < ir; x++)
					cover[x] += .25f;
				cover[ir] += .25f * (r - ir);
			}
		}
		for (int x = x1; x <= x2; x++)
			if (cover[x] > 0)
				fx_px(x, y, c, cover[x] > .999f ? k : (int)(k * cover[x]));
	}
	fx_mark(x1, lo, x2, hi);
}

/* ---- Type. Glyph masks at any size, from the fonts in ART_DIR. Safe on the painter thread too. */
#pragma GCC diagnostic push
#pragma GCC diagnostic ignored "-Wunused-function"
#define STB_TRUETYPE_IMPLEMENTATION
#define STBTT_STATIC
#include "src/libs/tiny_ttf/stb_truetype_htcw.h"
#pragma GCC diagnostic pop
static void *read_file(const char *path, size_t *len);
static pthread_mutex_t font_mu = PTHREAD_MUTEX_INITIALIZER;
/* File bytes shared by LVGL's fonts and the masks below. Never freed. */
static const void *font_bytes(const char *name, size_t *len)
{
	static struct {
		const char *name;
		void *bytes;
		size_t length;
	} files[24];
	int k = 0;
	pthread_mutex_lock(&font_mu);
	while (k < 23 && files[k].name && strcmp(files[k].name, name))
		k++;
	if (!files[k].name) {
		char path[256];
		snprintf(path, sizeof path, ART_DIR "fonts/%s%s.ttf",
			 strchr(name, '-') ? "" : "InterDisplay-", name);
		files[k].bytes = read_file(path, &files[k].length);
		files[k].name = name;
	}
	pthread_mutex_unlock(&font_mu);
	*len = files[k].length;
	return strcmp(files[k].name, name) ? NULL : files[k].bytes;
}
struct glyph {
	const char *font; /* string literal */
	int size, ch;
	int w, h, ox, oy; /* bitmap, and its offset from the pen on the baseline */
	float adv;
	uint8_t *a;
};
static const struct glyph *glyph(const char *font, int size, int ch)
{
	static struct glyph cache[1536]; /* every size a face uses, for ten digits, and again while an alarm rings */
	static int n;
	static pthread_mutex_t mu = PTHREAD_MUTEX_INITIALIZER;
	static const struct glyph none;
	const struct glyph *found = &none;
	pthread_mutex_lock(&mu);
	for (int i = 0; i < n; i++)
		if (cache[i].ch == ch && cache[i].size == size && !strcmp(cache[i].font, font)) {
			found = &cache[i];
			goto out;
		}
	size_t len = 0;
	const void *bytes = font_bytes(font, &len);
	stbtt_fontinfo info;
	if (n < 1536 && bytes && stbtt_InitFont(&info, bytes, 0)) {
		struct glyph *g = &cache[n++];
		float s = stbtt_ScaleForMappingEmToPixels(&info, size);
		int adv, lsb;
		*g = (struct glyph){.font = font, .size = size, .ch = ch};
		stbtt_GetCodepointHMetrics(&info, ch, &adv, &lsb);
		g->adv = adv * s;
		g->a = stbtt_GetCodepointBitmap(&info, s, s, ch, &g->w, &g->h, &g->ox, &g->oy);
		if (!g->a)
			g->w = g->h = 0;
		found = g;
	}
out:
	pthread_mutex_unlock(&mu);
	return found;
}
static inline int glyph_at(const struct glyph *g, int x, int y)
{
	return (unsigned)x < (unsigned)g->w && (unsigned)y < (unsigned)g->h ? g->a[y * g->w + x] : 0;
}
/* pen position x on the baseline y */
static void fx_glyph(const struct glyph *g, float x, float y, uint32_t c, float a)
{
	int X = lroundf(x) + g->ox, Y = lroundf(y) + g->oy, k = a * 257;
	for (int j = LV_MAX(0, -Y); j < g->h && Y + j < PH; j++)
		fx_row(X, Y + j, g->w, c, g->a + j * g->w, k, false);
	if (g->w)
		fx_mark(X, Y, X + g->w - 1, Y + g->h - 1);
}
static float text_width(const char *font, int size, const char *s)
{
	float w = 0;
	while (*s) {
		int ch = (unsigned char)*s++;
		if (ch == 0xc2 && *s) /* Latin-1, enough for the degree sign */
			ch = (unsigned char)*s++;
		w += glyph(font, size, ch)->adv;
	}
	return w;
}
/* anchor: 0 left, .5 centered, 1 right */
static void fx_text(const char *font, int size, const char *s, float x, float y, float anchor, uint32_t c,
		    float a)
{
	x -= text_width(font, size, s) * anchor;
	while (*s) {
		int ch = (unsigned char)*s++;
		if (ch == 0xc2 && *s)
			ch = (unsigned char)*s++;
		const struct glyph *g = glyph(font, size, ch);
		fx_glyph(g, x, y, c, a);
		x += g->adv;
	}
}

/* ---- Still layer -------------------------------------------------------------------------- */
#define FX_SOLID 4 /* in wx_occ: covered by the still layer, not by LVGL */
static void fx_hold_fixed(void) /* have those tiles pushed with this frame */
{
	for (int y = 0; y < FX_TH; y++)
		for (int x = 0; x < FX_TW; x++)
			fx_held[y][x] |= fx_fixed[y][x];
}
static void fx_drawn(int x1, int y1, int x2, int y2)
{
	fx_fresh = true;
	bool over = false;
	for (int y = y1 / FX_T; y <= y2 / FX_T && !over; y++)
		over = memchr(&fx_fixed[y][x1 / FX_T], 1, x2 / FX_T - x1 / FX_T + 1) != NULL;
	if (!over)
		return;
	fx_stale = true;
	fx_torn[0] = LV_MIN(fx_torn[0], x1 / FX_T * FX_T);
	fx_torn[1] = LV_MIN(fx_torn[1], y1 / FX_T * FX_T);
	fx_torn[2] = LV_MAX(fx_torn[2], x2 / FX_T * FX_T + FX_T - 1);
	fx_torn[3] = LV_MAX(fx_torn[3], y2 / FX_T * FX_T + FX_T - 1);
}
static void fx_mended(void)
{
	fx_stale = false;
	fx_torn[0] = PW;
	fx_torn[1] = PH;
	fx_torn[2] = fx_torn[3] = -1;
}
/*
 * Optional, right before fx_layer(): when LVGL only drew over a small part of the layer below row top,
 * such as the weather icon, returns true with that part in r. Draw it again, r only, then fx_patch_end(r).
 */
static uint8_t fx_key[192];
static size_t fx_key_size;
static bool fx_patch(const void *key, size_t n, int top, int r[4])
{
	memcpy(r, fx_torn, sizeof fx_torn);
	if (!fx_stale || n != fx_key_size || memcmp(fx_key, key, n) || r[1] < top ||
	    (r[2] - r[0]) * (r[3] - r[1]) > PW * PH / 8)
		return false;
	for (int y = r[1]; y <= r[3]; y++) {
		size_t i = y * PW + r[0], size = (r[2] - r[0] + 1) * 4;
		memcpy(&wx_comp[i], &wx_lv[i], size);
		memcpy(&wx_work[i], &wx_lv[i], size);
		for (int k = 0; k <= r[2] - r[0]; k++)
			if (wx_occ[i + k] == FX_SOLID)
				wx_occ[i + k] = 0;
	}
	fx_mended();
	return true;
}
static void fx_patch_end(const int r[4])
{
	memset(fx_new, 0, sizeof fx_new);
	for (int y = r[1]; y <= r[3]; y++) {
		memcpy(&wx_comp[y * PW + r[0]], &wx_work[y * PW + r[0]], (r[2] - r[0] + 1) * 4);
		memset(&fx_held[y / FX_T][r[0] / FX_T], 1, (r[2] - r[0] + 1) / FX_T);
	}
}
static bool fx_layer(const void *key, size_t n)
{
	if (!fx_stale && n == fx_key_size && !memcmp(fx_key, key, n))
		return false;
	assert(n <= sizeof fx_key);
	memcpy(fx_key, key, fx_key_size = n);
	fx_mended();
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x += FX_T) {
			if (!fx_fixed[y / FX_T][x / FX_T])
				continue;
			int i = y * PW + x;
			memcpy(&wx_comp[i], &wx_lv[i], FX_T * 4);
			memcpy(&wx_work[i], &wx_lv[i], FX_T * 4);
			for (int k = i; k < i + FX_T; k++)
				if (wx_occ[k] == FX_SOLID)
					wx_occ[k] = 0;
		}
	fx_hold_fixed();
	return true;
}
static void fx_layer_end(void)
{
	memcpy(fx_fixed, fx_new, sizeof fx_fixed);
	memset(fx_new, 0, sizeof fx_new);
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x += FX_T)
			if (fx_fixed[y / FX_T][x / FX_T])
				memcpy(&wx_comp[y * PW + x], &wx_work[y * PW + x], FX_T * 4);
	fx_hold_fixed();
}
/* When fx_layer() says the layer is still good: draw over whole rows y0..y1 of it, opaquely, then call this. */
static void fx_layer_rows(int y0, int y1)
{
	memcpy(&wx_comp[y0 * PW], &wx_work[y0 * PW], (y1 - y0 + 1) * PW * 4);
	memset(fx_held[y0 / FX_T], 1, (y1 / FX_T - y0 / FX_T + 1) * FX_TW);
}
static void fx_solid(int x, int y, int n, const uint8_t *m) /* one row of a mask */
{
	for (int i = LV_MAX(0, -x); i < n && x + i < PW && (unsigned)y < PH; i++)
		if (m[i] >= 128 && !wx_occ[y * PW + x + i])
			wx_occ[y * PW + x + i] = FX_SOLID;
}

/* ---- Frame ------------------------------------------------------------------------------- */
static void fx_restore(void)
{
	CREW(3) for (int y = 0; y < FX_TH; y++)
		for (int x = 0; x < FX_TW; x++) {
			int run = x;
			while (run < FX_TW && fx_old[y][run])
				run++;
			if (run == x)
				continue;
			for (int j = y * FX_T; j < (y + 1) * FX_T; j++)
				memcpy(&wx_work[j * PW + x * FX_T], &wx_comp[j * PW + x * FX_T],
				       (run - x) * FX_T * 4);
			x = run;
		}
}
static void fx_push(wx_push_t push)
{
	CREW(3) for (int y = 0; y < FX_TH; y++)
		for (int x = 0; x < FX_TW; x++) {
			int run = x;
			while (run < FX_TW && (fx_old[y][run] | fx_new[y][run] | fx_held[y][run]))
				run++;
			if (run > x)
				push(x * FX_T, y * FX_T, run * FX_T - 1, (y + 1) * FX_T - 1);
			x = run;
		}
	memcpy(fx_old, fx_new, sizeof fx_old);
	memset(fx_new, 0, sizeof fx_new);
	memset(fx_held, 0, sizeof fx_held);
}
static void fx_show_held(wx_push_t push) /* what LVGL drew for a frame that is not coming */
{
	for (int y = 0; y < FX_TH; y++)
		for (int x = 0; x < FX_TW; x++)
			if (fx_held[y][x])
				push(x * FX_T, y * FX_T, x * FX_T + FX_T - 1, y * FX_T + FX_T - 1);
	memset(fx_held, 0, sizeof fx_held);
}
#ifndef FX_CLOCK
static double fx_clock(void)
{
	struct timeval tv;
	gettimeofday(&tv, NULL);
	return tv.tv_sec + tv.tv_usec / 1e6;
}
#endif
