/*
 * Faces made of what an audio engineer looks at: Carrier, Echo, Aurora, Riso, Phase.
 *
 * What they show is measured (sound.h), the way they show it is their own.
 * Carrier: how strong each of 22 bands is. Echo: the spectrum and its history. Aurora: the spectrum. Riso: loudness and
 * stereo width. Phase: the stereo field. While nothing plays each of them reads the weather or the seconds instead.
 */
#pragma once
/* The forecast at q = 0 (now) .. 1 (in 24 hours) */
struct ahead {
	float c, pop, wind;
};
static struct ahead ahead(float q)
{
	bool wet = fx.kind == WK_RAIN || fx.kind == WK_STORM || fx.kind == WK_SNOW;
	if (wx_hours.n < 2)
		return (struct ahead){fx.celsius + 4 * sinf(q * 6), wet ? .7f : .1f, fx.wind};
	float h = clampf(q, 0, 1) * (wx_hours.n - 1.001f);
	int a = h;
	h -= a;
	float t = mixf(wx_hours.h[a].temp, wx_hours.h[a + 1].temp, h);
	return (struct ahead){*temp_unit == 'F' ? (t - 32) / 1.8f : t, mixf(wx_hours.h[a].pop, wx_hours.h[a + 1].pop, h) / 100,
			      mixf(wx_hours.h[a].wind, wx_hours.h[a + 1].wind, h)};
}
static void me_dark(uint32_t *out, uint32_t top, uint32_t low)
{
	for (int y = 0; y < PH; y++) {
		uint32_t c = 0xff000000u | fx_mix(top, low, y / 480.f);
		for (int x = 0; x < PW; x++)
			out[y * PW + x] = c;
	}
}
/* Has the time to be laid out again? */
static bool me_changed(char shown[6], bool *rang)
{
	if (!strcmp(shown, fx.now) && *rang == fx.ring)
		return false;
	strcpy(shown, fx.now);
	*rang = fx.ring;
	return true;
}
static void me_palette(uint32_t lut[256], const struct stop *s, int n)
{
	for (int i = 0; i < 256; i++) {
		rgb_t v = grad(s, n, i / 255.f);
		lut[i] = (uint32_t)v.r << 16 | (uint32_t)v.g << 8 | (uint32_t)v.b;
	}
}
static float me_spec(float q) /* the spectrum at 0..1 of its width */
{
	float at = clampf(q, 0, 1) * (SN_SPEC - 1.001f);
	int i = at;
	return mixf(snd.spec[i], snd.spec[i + 1], at - i);
}
/* four 0..1 alphas over what is there */
static inline void me_over(int x, int y, v4u c, v4f a)
{
	fx_over4(x, y, c, v_alpha(a) & fx_open4(x, y));
}

/* ==== CARRIER: the time, modulated onto stacked signals. Each line is one band of the sound. ============ */
#define CA_N 22
#define CA_GAP 16
static uint32_t ca_color(float q) /* low to high */
{
	static const struct stop s[] = {{0, 0xff4f3f}, {.25f, 0xffa23c}, {.5f, 0x5fe08a}, {.75f, 0x36c8f0}, {1, 0x9a7bff}};
	rgb_t v = grad(s, 5, q);
	return (uint32_t)v.r << 16 | (uint32_t)v.g << 8 | (uint32_t)v.b;
}
static void carrier_paint(uint32_t *out, const struct sky_job *j)
{
	me_dark(out, 0x07070c, 0x07070c);
}
static void carrier_step(void)
{
	static float in[CA_N][PW + 4], ph[CA_N][PW + 4], wave[1024 + 1];
	static char shown[6];
	static bool rang;
	if (!wave[1])
		for (int i = 0; i <= 1024; i++)
			wave[i] = sinf(i * 2 * M_PI / 1024);
	int lines = st(CA_N, 12), y0 = st(48, 20);
	static float goal[CA_N][PW + 4];
	bool fresh = me_changed(shown, &rang);
	if (fresh) {
		static uint8_t mask[PW * PH];
		stamp_time(mask, fx.now, (struct type){"Black", st(312, 206), st(186, 124), st(44, 32), st(331, 185)});
		for (int l = 0; l < lines; l++)
			for (int x = 0; x < PW; x++) {
				int sum = 0, n = 0;
				for (int k = -6; k <= 6; k += 3)
					for (int i = -3; i <= 3; i++, n++)
						if (x + i >= 0 && x + i < PW)
							sum += mask[(y0 + l * CA_GAP + k) * PW + x + i];
				goal[l][x] = smooth(.25f, .7f, sum / 255.f / n);
			}
	}
	float sweep = fx.since * 900 - 60;
	bool moving = fx.since < 2 && !fx.still;
	if (fresh || moving)
		for (int l = 0; l < lines; l++) {
			float q = 1 - l / (lines - 1.f), wide = 150 * powf(.12f, q), p = l * 1.7f;
			for (int x = 0; x < PW; x++) {
				if (!moving || (x < sweep && x > sweep - 90))
					in[l][x] = goal[l][x];
				p += 2 * M_PI / (in[l][x] > 0 ? mixf(wide, 9.5f, sqrtf(in[l][x])) : wide);
				ph[l][x] = p * (1024 / (2 * (float)M_PI));
			}
		}
	static float y[PW + 5];
	static float run[CA_N];
	float highest = PH, lowest = 0; /* loud lines reach further */
	for (int l = 0; l < lines; l++) {
		float q = 1 - l / (lines - 1.f), base = y0 + l * CA_GAP, loud = fmaxf(me_spec(q * .96f + .01f), me_spec(q * .96f + .035f));
		int part = q < .3f ? 0 : q < .68f ? 1 : 2;
		run[l] = fmodf(run[l] + fx.dt * !fx.still * (260 + 900 * loud * snd.live), 1024);
		float inside = 6.4f + (4.4f * loud - 1.6f) * snd.live, outside = 26 * loud * loud * snd.live;
		for (int x = 0; x < PW; x++) {
			struct {
				float a;
			} v;
			float m = in[l][x];
			if (m < 1) {
				float idle = .5f + 3.2f * (1 - snd.live) * vnoise(x * .012f - fx.t * (.25f + fx.wind * .012f), l * .7f) * (.25f + fx.wind * .02f);
				float back = fmaxf((PW - 1 - x) * .25f - snd.ago, 0);
				unsigned h = snd.hop - (int)back;
				float was = mixf(snd.hist[h % SN_HIST][part], snd.hist[(h - 1) % SN_HIST][part], back - (int)back);
				v.a = idle + outside * fminf(was * (part ? 1.1f + part * .9f : 1.9f), 1);
				v.a += (inside - v.a) * m;
			} else
				v.a = inside;
			y[x] = base - v.a * wave[(int)(ph[l][x] - run[l] + 1024) & 1023];
		}
		y[PW] = y[PW - 1];
		uint32_t c = ca_color(q), shade[17];
		for (int k = 0; k < 17; k++)
			shade[k] = fx_mix(fx_mix(0x07070c, c, .55f + .35f * loud * snd.live), fx_mix(c, 0xffffff, .82f), k / 16.f);
		for (int x = 0; x < PW; x += 4) {
			v4f a = *(v4f *)&y[x], b = {y[x + 1], y[x + 2], y[x + 3], y[x + 4]}, m = *(v4f *)&in[l][x];
			v4i less = a < b;
			v4f top = (v4f)(((v4i)a & less) | ((v4i)b & ~less)), end = (v4f)(((v4i)b & less) | ((v4i)a & ~less)) + 1.2f + m * .9f;
			v4u ink = {shade[(int)(m[0] * 16)], shade[(int)(m[1] * 16)], shade[(int)(m[2] * 16)], shade[(int)(m[3] * 16)]};
			float hi = fminf(fminf(top[0], top[1]), fminf(top[2], top[3])), lo = fmaxf(fmaxf(end[0], end[1]), fmaxf(end[2], end[3]));
			highest = fminf(highest, hi);
			lowest = fmaxf(lowest, lo);
			for (int p = LV_MAX((int)hi, 0); p < lo && p < PH; p++)
				if (!fx_shut4(x, p)) {
					v4f from = p + 1.f - top, to = end - (float)p;
					v4i f = from < to;
					me_over(x, p, ink, v_clamp((v4f)(((v4i)from & f) | ((v4i)to & ~f))));
				}
		}
	}
	fx_mark(0, highest, PW - 1, lowest);
}
static void carrier_layout(void)
{
	listen_footer(412, 0xeef0f7, true);
}

/* ==== ECHO: the digits send out rings. Each ring is the spectrum of the moment it left. =================== */
#define EC_H 404
#define EC_GAP 12.f
#define EC_RATE 5.6f /* rings a second */
#define EC_KEPT 16
static float ec_far[FE_H][PW] __attribute__((aligned(16)));
static uint32_t ec_color(float q) /* low to high */
{
	static const struct stop s[] = {{0, 0xff3d6e}, {.3f, 0xff8a3c}, {.55f, 0xffd84a}, {.78f, 0x4fe3c1}, {1, 0x5b8cff}};
	rgb_t v = grad(s, 5, q);
	return (uint32_t)v.r << 16 | (uint32_t)v.g << 8 | (uint32_t)v.b;
}
static void echo_paint(uint32_t *out, const struct sky_job *j)
{
	me_dark(out, 0x08070d, 0x08070d);
}
static void echo_step(void)
{
	static float ring[EC_KEPT][PW] __attribute__((aligned(16))), now_[PW] __attribute__((aligned(16))), level[PW / 4 + 1], phase;
	static uint32_t hue[PW / 4];
	static long id;
	static char shown[6];
	static bool rang;
	if (me_changed(shown, &rang)) {
		static uint8_t mask[PW * PH];
		stamp_time(mask, fx.now, (struct type){"ExtraBold", st(248, 158), st(160, 102), st(52, 36), st(294, 162)});
		ferro_distance(mask, ec_far, 190);
	}
	float live = snd.live, raw[PW / 4];
	for (int i = 0; i < PW / 4; i++) {
		float q = (i + .5f) / (PW / 4), idle = 0;
		uint32_t c = ec_color(q);
		if (live < 1) {
			struct ahead a = ahead(q);
			idle = .10f + (.10f + .5f * a.pop + .006f * a.wind) * vnoise(i * .06f + fx.t * .23f, fx.t * .55f);
			c = fx_mix(temp_color(a.c), c, live);
		}
		raw[i] = mixf(idle, powf(me_spec(q), 1.25f), live);
		hue[i] = c;
	}
	for (int i = 0; i < PW / 4; i++) { /* a fifth of an octave wide, so that the outline stays round */
		float v = 0;
		for (int k = -4; k <= 4; k++)
			v += raw[LV_MIN(LV_MAX(i + k, 0), PW / 4 - 1)] * (5 - abs(k)) / 25.f;
		level[i] = v > level[i] ? v : fmaxf(v, level[i] - fx.dt * 2.2f);
	}
	level[PW / 4] = level[PW / 4 - 1];
	for (int x = 0; x < PW; x++)
		now_[x] = mixf(level[x / 4], level[x / 4 + 1], (x & 3) * .25f);
	phase += fx.still ? 0 : fx.dt * EC_RATE;
	if (fx.clock < .1)
		for (int k = 0; k < EC_KEPT; k++)
			memcpy(ring[k], now_, sizeof now_);
	for (; phase >= 1; phase--) /* another ring leaves */
		memcpy(ring[++id % EC_KEPT], now_, sizeof now_);
	for (int x = 0; x < PW; x++) /* the youngest is still growing */
		ring[id % EC_KEPT][x] = fmaxf(ring[id % EC_KEPT][x], now_[x]);
	int rows = st(EC_H - 4, 236);
	float grow = fx.still ? 1 : ease_out(fx.since / .8f), beat = (1 + 2 * snd.beat * live) * grow - (1 - grow) * 14;
	const v4u ink = fx_v4(0xfffaf2);
	const v4f none = {0};
	for (int y = 0; y < rows; y++) {
		float low = clampf((rows - y) / 26.f, 0, 1);
		for (int x = 0; x < PW; x += 4) {
			v4f in = *(v4f *)&ec_far[y][x] + *(v4f *)&now_[x] * (6 * live) + beat, u = -in * (1 / EC_GAP) - phase + 1;
			if (fx_shut4(x, y))
				continue;
			v4i n = __builtin_convertvector(u + 8.5f, v4i) - 8; /* which ring is the nearest */
			v4f away = u - __builtin_convertvector(n, v4f);
			away = (v4f)((v4i)away & 0x7fffffff) * EC_GAP;
			v4i near = (away < 3.4f) & (in < -1) & (n >= 0) & (n < EC_KEPT - 1);
			if (near[0] | near[1] | near[2] | near[3]) {
				v4f v;
				if (n[0] == n[3] && n[1] == n[2] && n[0] == n[1])
					v = *(v4f *)&ring[(id - n[0] + EC_KEPT) % EC_KEPT][x];
				else
					for (int k = 0; k < 4; k++)
						v[k] = near[k] ? ring[(id - n[k] + EC_KEPT) % EC_KEPT][x + k] : 0;
				v4f a = v_clamp(.35f + 2.4f * v - away + .5f) * v_clamp(.16f + 1.15f * v) * v_clamp(1.12f + in * (1 / (EC_GAP * (EC_KEPT - 2)))) * low;
				me_over(x, y, fx_v4(fx_mix(hue[x / 4], 0xffffff, (v[0] + v[3]) * .22f)), (v4f)((v4i)a & near));
			}
			v4f edge = v_clamp(in + .5f);
			v4i some = edge > none;
			if (some[0] | some[1] | some[2] | some[3])
				me_over(x, y, ink, edge);
		}
	}
	fx_mark(0, 0, PW - 1, rows - 1);
}
static void echo_layout(void)
{
	listen_footer(410, 0xf3eef5, true);
}

/* ==== AURORA: light rises from the digits, as high as each pitch is loud. A lake doubles it. ============== */
#define AU_LAKE 392
static uint8_t au_light[AU_LAKE + 1][PW] __attribute__((aligned(16)));
static void aurora_paint(uint32_t *out, const struct sky_job *j)
{
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			bool lake = y > AU_LAKE;
			float q = lake ? (y - AU_LAKE) / (float)(PH - AU_LAKE) : y / (float)AU_LAKE, star = h2(x * 7 + 3, y * 13 + 1);
			rgb_t c = lake ? mixc(hx(0x0c1a2b), hx(0x05080f), q) : mixc(hx(0x04060f), hx(0x0d1d30), q * q);
			float s = !lake && star > .9989f ? (star - .9989f) * 900 * (1 - q * .6f) : 0;
			float hill = AU_LAKE - 10 - 22 * vnoise(x * .011f, 4) - 5 * vnoise(x * .06f, 9);
			if (!lake && y > hill)
				c = mixc(c, hx(0x03050a), clampf(y - hill, 0, 1));
			else
				c = mixc(c, hx(0xdfe8ff), fminf(s, .85f));
			PB[y][x][0] = c.r;
			PB[y][x][1] = c.g;
			PB[y][x][2] = c.b;
		}
	paint_flush(out);
}
static void aurora_step(void)
{
	static uint8_t mask[PW * PH];
	static uint32_t lut[256];
	static float height[PW / 4], keep[PW] __attribute__((aligned(16))), gain[PW] __attribute__((aligned(16)));
	static char shown[6];
	static bool rang;
	if (!lut[255]) {
		static const struct stop s[] = {{0, 0}, {.10f, 0x140a38}, {.28f, 0x3f1d86}, {.50f, 0x1c7f9e}, {.74f, 0x2fe08c}, {1, 0xc8ffd6}};
		me_palette(lut, s, 6);
	}
	if (me_changed(shown, &rang))
		stamp_time(mask, fx.now, (struct type){"SemiBold", st(268, 172), st(170, 110), st(56, 40), st(364, 186)});
	float live = snd.live;
	for (int i = 0; i < PW / 4; i++) {
		float q = (i + .5f) / (PW / 4), v = me_spec(q), idle = 0;
		if (live < 1) /* a calm night. Wind moves it, rain and cloud keep it low. */
			idle = (.20f + .55f * vnoise(i * .035f - fx.t * (.05f + fx.wind * .003f), fx.t * .11f)) * (1 - .55f * ahead(q).pop);
		v = mixf(idle, powf(v, 1.35f), live);
		height[i] = v > height[i] || fx.dt <= 0 ? mixf(height[i], v, fx.dt <= 0 ? 1 : .7f) : fmaxf(v, height[i] - fx.dt * 1.5f);
	}
	for (int x = 0; x < PW; x++) { /* every column its own ray */
		float at = clampf(x / 4.f - .5f, 0, PW / 4 - 1.001f);
		int i = at;
		float h = mixf(height[i], height[i + 1], at - i), ray = vnoise(x * .21f + fx.t * .5f, fx.t * .35f) * .6f + vnoise(x * .06f - fx.t * .3f, 5) * .4f;
		keep[x] = expf(-1.7f / (5 + st(205, 120) * h * (.55f + .7f * ray)));
		gain[x] = .30f + .55f * ray + .25f * h;
	}
	int base = st(AU_LAKE - 1, 200);
	v4f run[PW / 4];
	memset(run, 0, sizeof run);
	memset(au_light, 0, sizeof au_light);
	for (int y = base; y >= 0; y--) {
		float out = fminf(y / 24.f, 1);
		for (int x = 0; x < PW; x += 4) {
			uint32_t some;
			memcpy(&some, &mask[y * PW + x], 4);
			v4f *r = &run[x / 4];
			*r *= *(v4f *)&keep[x];
			if (some) {
				v4f m = v_bytes(&mask[y * PW + x]) * *(v4f *)&gain[x];
				v4i more = m > *r;
				*r = (v4f)(((v4i)m & more) | ((v4i)*r & ~more));
			}
			v4f v = *r;
			if (v[0] + v[1] + v[2] + v[3] < .03f)
				continue;
			v4i k = __builtin_convertvector(v_clamp(v) * (255 * out), v4i);
			for (int j = 0; j < 4; j++)
				au_light[y][x + j] = k[j];
			if (some != ~0u && !fx_shut4(x, y))
				fx_add4(x, y, (v4u){lut[k[0]], lut[k[1]], lut[k[2]], lut[k[3]]}, 256 & fx_open4(x, y));
			if (some)
				me_over(x, y, fx_v4(0xf4fff8), v_bytes(&mask[y * PW + x]));
		}
	}
	fx_mark(0, 0, PW - 1, base);
	if (fx.ring)
		return;
	for (int y = AU_LAKE + 1; y < PH; y++) { /* the lake, with small waves */
		int d = y - AU_LAKE, from = AU_LAKE - 18 - d * 3, k = 150 * (1 - d / (float)(PH - AU_LAKE + 10));
		int shift = lroundf((1 + d * .07f) * sinf(d * .9f + fx.t * 2.1f) + d * .05f * sinf(d * .31f - fx.t * 1.3f));
		if (from < 0)
			break;
		for (int x = 4; x < PW - 4; x += 4) {
			const uint8_t *s = &au_light[from][LV_MIN(LV_MAX(x + shift, 0), PW - 4)], *m = &mask[from * PW + LV_MIN(LV_MAX(x + shift, 0), PW - 4)];
			if ((s[0] | s[3] | m[0] | m[3]) && !fx_shut4(x, y))
				fx_add4(x, y, (v4u){lut[LV_MAX(s[0], m[0] * 4 / 5)], lut[LV_MAX(s[1], m[1] * 4 / 5)], lut[LV_MAX(s[2], m[2] * 4 / 5)], lut[LV_MAX(s[3], m[3] * 4 / 5)]},
					k & fx_open4(x, y));
		}
	}
	fx_mark(0, AU_LAKE, PW - 1, PH - 1);
}
static void aurora_layout(void)
{
	listen_footer(412, 0xeafff4, true);
}

/* ==== RISO: printed with two inks, one for each side of the stereo sound. ================================
 * The louder it is, the more ink. The wider it is, the further the two plates slip apart; mono is in register. */
#define RI_BASE 404
static uint8_t ri_screen[2][PH][PW] __attribute__((aligned(16))); /* the halftone screens: how much ink it takes to reach a pixel */
static void riso_paint(uint32_t *out, const struct sky_job *j)
{
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float n = 1 - .035f * h2(x, y) - .03f * vnoise(x * .05f, y * .08f);
			rgb_t c = mulc(hx(0xf4eddd), n);
			PB[y][x][0] = c.r;
			PB[y][x][1] = c.g;
			PB[y][x][2] = c.b;
		}
	paint_flush(out);
}
static void riso_step(void)
{
	static uint8_t mask[PH + 1][PW + 64];
	static char shown[6];
	static bool rang;
	static float ink = .5f, slip = 2, hill[2][PW + 4] __attribute__((aligned(16)));
	if (!ri_screen[0][0][1])
		for (int k = 0; k < 2; k++)
			for (int y = 0; y < PH; y++)
				for (int x = 0; x < PW; x++) {
					float a = k ? 1.31f : .26f, u = (x * cosf(a) + y * sinf(a)) * 2 * M_PI / 9.5f, v = (y * cosf(a) - x * sinf(a)) * 2 * M_PI / 9.5f;
					ri_screen[k][y][x] = 1 + 254 * (.5f - .25f * (cosf(u) + cosf(v)));
				}
	if (me_changed(shown, &rang)) {
		static uint8_t flat[PW * PH];
		stamp_time(flat, fx.now, (struct type){"Black", st(312, 206), st(186, 124), st(46, 34), st(318, 182)});
		memset(mask, 0, sizeof mask);
		for (int y = 0; y < PH; y++)
			memcpy(mask[y] + 32, flat + y * PW, PW);
	}
	float live = snd.live, loud = clampf((snd.lufs - -38) / 28, 0, 1), k = fx.dt <= 0 ? 1 : fminf(fx.dt * 9, 1);
	ink += (mixf(.62f, .30f + .75f * loud, live) - ink) * k;
	slip += (fx.still ? 2 - slip : mixf(2.5f + fx.wind * .10f + 1.5f * sinf(fx.t * .6f), 1 + 22 * clampf(1 - snd.phase, 0, 1) + 3 * snd.beat, live) - slip) * k;
	int late = snd.ago, low = st(RI_BASE, 206);
	for (int x = 0; x < PW; x++) {
		const float *a = snd.sides[(snd.hop - LV_MAX((PW - 1 - x) / 2 - late, 0)) % SN_HIST];
		struct ahead h = ahead(x / 799.f);
		float idle[2] = {.30f + .02f * (h.c - fx.celsius) + .03f * sinf(x * .012f + fx.t * .5f), .10f + .7f * h.pop + .03f * sinf(x * .017f - fx.t * .6f)};
		for (int s = 0; s < 2; s++) {
			float v = mixf(clampf(idle[s], .04f, .8f), a[s], live), *p = &hill[s][x];
			*p = low - st(230, 130) * v;
		}
		if (x && live > 0) /* a hop is two pixels wide */
			for (int s = 0; s < 2; s++)
				hill[s][x] = mixf(hill[s][x], hill[s][x - 1], .6f * live);
	}
	const uint32_t blue = 0x1c63b7, pink = 0xff4f79, both = 0x3b2a78;
	int dx = lroundf(slip), dy = lroundf(slip * .35f);
	CREW(16) for (int y = 2; y < low; y++) {
		const uint8_t *ma = mask[LV_MIN(LV_MAX(y + dy, 0), PH)] + 32 + dx, *mb = mask[LV_MIN(LV_MAX(y - dy, 0), PH)] + 32 - dx;
		float deep = .22f + .30f * smooth(low - 220, low, y);
		for (int x = 0; x < PW; x += 4) {
			if (fx_shut4(x, y))
				continue;
			v4f here = {y, y, y, y}, ta = v_clamp((here - *(v4f *)&hill[0][x]) * .05f) * deep, tb = v_clamp((here - *(v4f *)&hill[1][x]) * .05f) * deep;
			uint32_t qa, qb;
			memcpy(&qa, ma + x, 4);
			memcpy(&qb, mb + x, 4);
			if (qa)
				ta += v_bytes(ma + x) * (.30f + .85f * ink - ta);
			if (qb)
				tb += v_bytes(mb + x) * (.30f + .85f * ink - tb);
			v4f most = ta + tb;
			if (most[0] + most[1] + most[2] + most[3] < .01f)
				continue;
			v4f a = v_clamp((ta * 1.04f - v_bytes(&ri_screen[0][y][x])) * 6 + .35f), b = v_clamp((tb * 1.04f - v_bytes(&ri_screen[1][y][x])) * 6 + .35f);
			v4u open = fx_open4(x, y);
			fx_over4(x, y, fx_v4(pink), v_alpha(b * .93f) & open);
			v4u over = v_alpha(b), left = 256 - over; /* the blue ink on paper, or on the pink that is there */
			v4u c = ((((blue & 0xff00ff) * left + (both & 0xff00ff) * over) >> 8) & 0xff00ff) | ((((blue & 0xff00) * left + (both & 0xff00) * over) >> 8) & 0xff00);
			fx_over4(x, y, c, v_alpha(a * .94f) & open);
		}
	}
	fx_mark(0, 0, PW - 1, low);
}
static void riso_layout(void)
{
	listen_footer(410, 0x2c2560, true);
}

/* ==== PHASE: the stereo field, on a lattice of diamonds that also carries the time. ========================
 * Every quarter of a minute it is measured another way: goniometer, dome, star, left against right.
 * What leans to the left is red, to the right blue, and what both sides share is white. */
#define PS_PX 14
#define PS_PY 7
#define PS_COLS 58
#define PS_ROWS 58
static float ps_heat[PS_ROWS][PS_COLS], ps_lean[PS_ROWS][PS_COLS];
static uint8_t ps_dot[17][15][16]; /* diamonds, growing */
static void ps_enter(int version) /* both versions draw with these: start without the other one's dots */
{
	static int owner;
	if (fx.still || fx.clock < .1 || owner != version) {
		memset(ps_heat, 0, sizeof ps_heat);
		memset(ps_lean, 0, sizeof ps_lean);
	}
	owner = version;
}
static void phase_paint(uint32_t *out, const struct sky_job *j)
{
	me_dark(out, 0x0b0c12, 0x07080c);
}
static void phase_put(float *at, float add, float lean)
{
	int r = lroundf(at[1] / PS_PY), c = lroundf((at[0] - (r & 1) * PS_PX / 2.f) / PS_PX);
	if (r >= 0 && r < PS_ROWS && c >= 0 && c < PS_COLS) {
		ps_heat[r][c] = fminf(ps_heat[r][c] + add, 1.5f);
		ps_lean[r][c] += (lean - ps_lean[r][c]) * .3f;
	}
}
/* Where a sample belongs, for each way of measuring. l and r: -1..1 */
static void phase_map(int way, float l, float r, float *at)
{
	float cx = 400, cy = st(204, 104), size = st(192, 98), m = l + r, s = r - l, a = atan2f(s, fabsf(m)), d = fminf(hypotf(l, r), 1.25f);
	switch (way) {
	case 0: /* mono stands upright, one side alone leans over */
		at[0] = cx + s * size * 1.5f;
		at[1] = cy - m * size * .62f;
		break;
	case 1: /* direction and strength, seen from the listener at the bottom */
		at[0] = cx + sinf(a) * d * st(400, 330);
		at[1] = cy + size - cosf(a) * d * size * 1.75f;
		break;
	case 2: /* the same all around, in steps */
		a = roundf(a / .1964f) * .1964f;
		at[0] = cx + sinf(a) * d * st(380, 300) * (m < 0 ? -1 : 1);
		at[1] = cy - cosf(a) * d * size * .95f * (m < 0 ? -1 : 1);
		break;
	default: /* left upwards, right to the right */
		at[0] = cx + r * size * 1.55f;
		at[1] = cy - l * size * .95f;
	}
}
static void phase_step(void)
{
	static float in[PS_ROWS][PS_COLS], now_[PS_ROWS][PS_COLS], guide[4][PS_ROWS][PS_COLS];
	static char shown[6];
	static bool rang;
	if (!ps_dot[16][7][7])
		for (int k = 0; k < 17; k++)
			for (int y = 0; y < 15; y++)
				for (int x = 0; x < 16; x++)
					ps_dot[k][y][x] = 255 * clampf((k * .47f - fabsf(x - 7.f) - fabsf(y - 7.f)) * .8f + .5f, 0, 1);
	if (me_changed(shown, &rang)) {
		static uint8_t mask[PW * PH];
		stamp_time(mask, fx.now, (struct type){"Black", st(296, 204), st(179, 124), st(64, 44), st(312, 184)});
		for (int r = 0; r < PS_ROWS; r++)
			for (int c = 0; c < PS_COLS; c++) {
				int x = c * PS_PX + (r & 1) * PS_PX / 2, y = r * PS_PY, sum = 0, n = 0;
				for (int j = -4; j <= 4; j += 2)
					for (int i = -4 + abs(j); i <= 4 - abs(j); i += 2, n++)
						if (x + i >= 0 && x + i < PW && y + j >= 0)
							sum += mask[(y + j) * PW + x + i];
				in[r][c] = sum / 255.f / n;
			}
		if (fx.still || fx.clock < .1)
			memcpy(now_, in, sizeof in);
		memset(guide, 0, sizeof guide);
		for (int way = 0; way < 4; way++) /* the outline of each field, and its main directions */
			for (int i = 0; i < 1600; i++) {
				float a = i * (float)M_PI / 800, at[2], k = (i % 200) / 200.f, l = cosf(a), r = sinf(a);
				if (way == 0 || way == 3) {
					float side = fmaxf(fabsf(l), fabsf(r)) * 1.0f;
					l /= side, r /= side;
				}
				for (int spoke = 0; spoke < 2; spoke++) {
					if (spoke) { /* 8 directions */
						float b = i / 200 * (float)M_PI / 4;
						l = k * cosf(b), r = k * sinf(b);
					}
					phase_map(way, l * .98f, r * .98f, at);
					int y = lroundf(at[1] / PS_PY), x = lroundf((at[0] - (y & 1) * PS_PX / 2.f) / PS_PX);
					if (y >= 0 && y < PS_ROWS && x >= 0 && x < PS_COLS)
						guide[way][y][x] = fmaxf(guide[way][y][x], spoke ? .6f : 1);
				}
			}
	}
	ps_enter(1);
	float cool = expf(-fx.dt * 8), quarter = fx.still ? tm_now.tm_min : fx.sec / 15, morph = smooth(.93f, 1, quarter - floorf(quarter));
	int way = (int)quarter & 3, next = (way + 1) & 3;
	for (int r = 0; r < PS_ROWS; r++)
		for (int c = 0; c < PS_COLS; c++)
			ps_heat[r][c] *= cool;
	bool mono = snd.phase > .999f; /* would be nothing but a line: let the right side come a moment later */
	for (int i = 0; i < SN_DOTS && !fx.still; i++) {
		float l = snd.dot[i][0], r = snd.dot[mono && i > 14 ? i - 14 : i][1], add = .15f * snd.live, a[2], b[2];
		if (snd.live < .6f) { /* nothing to measure: two slow tones that drift apart and back */
			float t = fx.t * .9f - i * .0125f, k = .82f * (1 - i / 900.f);
			l = k * sinf(t * 2);
			r = k * sinf(t * (2 + (fx.now[1] & 1)) + 1.1f + .5f * sinf(fx.t * .13f));
			add = .07f * (1 - snd.live) * (1.1f - i / (float)SN_DOTS);
		}
		phase_map(way, l, r, a);
		if (morph > 0) {
			phase_map(next, l, r, b);
			a[0] = mixf(a[0], b[0], morph);
			a[1] = mixf(a[1], b[1], morph);
		}
		if (l * l + r * r > 1e-4f)
			phase_put(a, add, clampf((r * r - l * l) / (l * l + r * r + 1e-4f) * 1.6f, -1, 1));
	}
	int rows = st(PS_ROWS - 4, 29);
	for (int r = 0; r < rows; r++)
		for (int c = 0; c < PS_COLS; c++) {
			float *m = &now_[r][c], heat = fminf(ps_heat[r][c], 1), line = mixf(guide[way][r][c], guide[next][r][c], morph), lean = ps_lean[r][c];
			*m += (in[r][c] - *m) * (fx.still ? 1 : fminf(fx.dt * 7, 1));
			float big = mixf(1.7f + 1.6f * line + 9.5f * sqrtf(heat), 12.4f + 2.8f * heat, *m);
			uint32_t hot = lean < 0 ? fx_mix(0xffffff, 0xff5a4a, -lean) : fx_mix(0xffffff, 0x35c6ff, lean),
				 col = fx_mix(fx_mix(fx_mix(0x1a1d29, 0x4b5371, line), hot, fminf(heat * 1.7f, 1)), fx_mix(0xd9dce6, hot, fminf(heat * 1.6f, 1)), *m);
			int x = c * PS_PX + (r & 1) * PS_PX / 2 - 7, y = r * PS_PY - 7;
			const uint8_t (*d)[16] = ps_dot[(int)clampf(big, 0, 16)];
			for (int j = 0; j < 15; j++)
				if (d[j][7])
					fx_row(x, y + j, 15, col, d[j], 257, false);
		}
	fx_mark(0, 0, PW - 1, rows * PS_PY + 7);
	if (fx.ring)
		return;
	/* how much both sides agree: right is mono, the middle unrelated, left they cancel out */
	float at = fx.still ? -9 : snd.live > .05f ? (snd.phase + 1) * 14 : fx.sec / 60 * 28;
	for (int i = 0; i < 29; i++) {
		float near = clampf(1.3f - fabsf(i - at) * .6f, 0, 1);
		uint32_t c = fx_mix(i % 14 ? 0x2a2f40 : 0x6a7390, i < 14 && snd.live > .05f ? 0xff5a4a : 0xffffff, near);
		const uint8_t (*d)[16] = ps_dot[(int)(6 + 8 * near)];
		for (int j = 0; j < 15; j++)
			fx_row(400 - 7 + (i - 14) * 14, 391 + j, 15, c, d[j], 257, false);
	}
	fx_mark(190, 390, 610, 407);
}
static void phase_layout(void)
{
	listen_footer(412, 0xeceef6, true);
}
