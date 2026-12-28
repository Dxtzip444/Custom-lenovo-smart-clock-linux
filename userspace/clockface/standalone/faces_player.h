/*
 * Weather and music, fifth folder: Preset, Dynamo, Vapor, Needles, Embers, Superscope, Skin, Chrome.
 * What music looked like on a computer around the year 2000: pictures fed back into themselves in a palette of
 * a thousand colours, and players in strange housings. All of it is drawn here, nothing is taken from those programs.
 * The weather chooses the palette and pushes the picture about, the sound draws into it.
 */
#pragma once

/* ---- Feedback: every frame is the last one, bent a little and dimmed, with something new drawn on top ---------- */
#define VZ_C 16
#define VZ_TOP 16000
static int16_t vz_p[2][FH + 2][FW + 8] __attribute__((aligned(16)));
static uint8_t vz_shade[FH][FW]; /* darker around the time and behind the readouts */
static float vz_x[FH / VZ_C + 2][FW / VZ_C + 2], vz_y[FH / VZ_C + 2][FW / VZ_C + 2];
static int vz_page, vz_rows;
static float vz_t, vz_f; /* time, and the length of this step in thirtieths of a second */
typedef void (*vz_map)(float x, float y, float *dx, float *dy); /* from the middle, where the colour comes from */

static inline float vz_ease(float x) /* 0..1 */
{
	return x * x * (3 - 2 * x);
}
static void vz_mesh(vz_map map)
{
	CREW(4) for (int j = 0; j < FH / VZ_C + 2; j++)
		for (int i = 0; i < FW / VZ_C + 2; i++) {
			float x = i * VZ_C - FW / 2, y = j * VZ_C - vz_rows / 2.f, dx = 0, dy = 0;
			map(x, y, &dx, &dy);
			vz_x[j][i] = i * VZ_C + dx * vz_f, vz_y[j][i] = j * VZ_C + dy * vz_f;
		}
}
#define VZ_WALK(type, from, to, ...) \
	CREW(16) for (int y = 0; y < vz_rows; y++) { \
		float v = (y % VZ_C) / (float)VZ_C; \
		int j = y / VZ_C; \
		for (int b = 0; b < FW / VZ_C; b++) { \
			float x0 = mixf(vz_x[j][b], vz_x[j + 1][b], v), x1 = mixf(vz_x[j][b + 1], vz_x[j + 1][b + 1], v), \
			      y0 = mixf(vz_y[j][b], vz_y[j + 1][b], v), y1 = mixf(vz_y[j][b + 1], vz_y[j + 1][b + 1], v); \
			int sx = x0 * 256, sy = y0 * 256, ux = (x1 - x0) * (256.f / VZ_C), uy = (y1 - y0) * (256.f / VZ_C); \
			type *o = &(to)[y][b * VZ_C]; \
			for (int x = 0; x < VZ_C; x++, sx += ux, sy += uy) { \
				int X = LV_MIN(LV_MAX(sx, 0), ((FW - 1) << 8) - 1), Y = LV_MIN(LV_MAX(sy, 0), ((vz_rows - 1) << 8) - 1); \
				const type *p = &(from)[Y >> 8][X >> 8], *q = p + FW + 8; \
				int fx_ = X & 255, fy = Y & 255; \
				__VA_ARGS__; \
			} \
		} \
	}
static void vz_warp(vz_map map, float keep, int less) /* keep: what is left after a second */
{
	vz_mesh(map);
	const int16_t(*from)[FW + 8] = vz_p[vz_page];
	int16_t(*to)[FW + 8] = vz_p[vz_page ^= 1];
	int k = 65536 * powf(keep, vz_f / 30);
	VZ_WALK(int16_t, from, to, {
		int a = p[0] * (256 - fx_) + p[1] * fx_, c = q[0] * (256 - fx_) + q[1] * fx_;
		a = ((a >> 8) * (256 - fy) + (c >> 8) * fy) >> 8;
		a = (int)((unsigned)a * k >> 16) - less;
		o[x] = a & ~(a >> 31);
	})
}
static void vz_warp_rgb(vz_map map, float keep, uint32_t ground)
{
	vz_mesh(map);
	const uint32_t(*from)[FW + 8] = dy_film[vz_page];
	uint32_t(*to)[FW + 8] = dy_film[vz_page ^= 1];
	int k = 256 * (1 - powf(keep, vz_f / 30)) + .5f;
	VZ_WALK(uint32_t, from, to, o[x] = dy_mix(dy_mix(dy_mix(p[0], p[1], fx_), dy_mix(q[0], q[1], fx_), fy), ground, k))
}
static inline void vz_lit(int x, int y, int v)
{
	if ((unsigned)x < FW && (unsigned)y < (unsigned)vz_rows) {
		int16_t *p = &vz_p[vz_page][y][x];
		if (*p < v)
			*p = v;
	}
}
static void vz_spot(float cx, float cy, float r, float a) /* a soft spot */
{
	for (int y = cy - r; y <= cy + r; y++)
		for (int x = cx - r; x <= cx + r; x++) {
			float d = 1 - ((x - cx) * (x - cx) + (y - cy) * (y - cy)) / (r * r);
			if (d > 0)
				vz_lit(x, y, a * d * VZ_TOP);
		}
}
static void vz_line(float x0, float y0, float x1, float y1, float r, float a)
{
	float l = hypotf(x1 - x0, y1 - y0);
	int n = LV_MIN(ceilf(l / fmaxf(r * .6f, .7f)), 600);
	for (int i = 0; i <= n; i++)
		vz_spot(mixf(x0, x1, n ? i / (float)n : 0), mixf(y0, y1, n ? i / (float)n : 0), r, a);
}
static float vz_wave(float u) /* the waveform at 0..1, or a slow swell in silence */
{
	float q = clampf(u, 0, 1) * (SN_WAVE - 1.01f), idle = .30f * sinf(u * 9 + vz_t * 1.1f) * sinf(u * 4 - vz_t * .7f) + .10f * sinf(u * 23 + vz_t * 2);
	int i = q;
	return mixf(idle, mixf(snd.wave[i], snd.wave[i + 1], q - i), wm.live);
}
static float vz_band(float u) /* loudness at 0..1 of the spectrum, or a slow swell */
{
	return mixf(.30f + .22f * sinf(u * 11 + vz_t * .9f) * sinf(u * 5 - vz_t * .6f), me_spec(u), wm.live);
}
/* Rain, snow and lightning, drawn into the feedback so that it carries them off */
static void vz_weather(void)
{
	float n = vz_t * 1000;
	for (int k = 0; k < 5; k++) {
		if (h2(n, k + 40) < wm.wet * .5f * vz_f) {
			float x = h2(n, k) * FW, y = h2(n, k + 9) * vz_rows, l = 9 + 12 * h2(n, k + 5);
			vz_line(x, y, x + wm.wx * wm.wind * l, y + l, 1.3f, .62f);
		}
		if (wm.white && h2(n, k + 50) < .4f * vz_f)
			vz_spot(h2(n, k) * FW, h2(n, k + 9) * vz_rows, 1.6f + 1.4f * h2(n, k + 3), .95f);
	}
	if (wm.bolt > .55f) {
		int n = fx.t / 6;
		float x = FW * (.15f + .7f * h2(n, 70)), y = 0;
		for (int k = 0; y < vz_rows; k++) {
			float nx = x + 34 * (h2(n * 31 + k, 71) - .5f), ny = y + 9 + 9 * h2(n * 31 + k, 72);
			vz_line(x, y, nx, ny, 1.8f, 1);
			x = nx, y = ny;
		}
	}
}
/* The outline of the time shines into the picture, each digit as bright as its part of the sound: the light that flies
 * about started there. */
static struct {
	int16_t x, y;
} vz_rim[6000];
static int vz_rims;
static void vz_radiate(float a)
{
	for (int i = (int)(vz_t * 997) & 1; i < vz_rims; i += 2)
		vz_lit(vz_rim[i].x, vz_rim[i].y, VZ_TOP * a * clampf(.25f + .95f * wm_loud[LV_MIN(vz_rim[i].x * 2, PW - 1)] + .3f * wm.kick, 0, 1));
}
static void vz_begin(struct wm_type t, float weight, float slice)
{
	static char shown[6];
	wm_begin();
	wm_time(t);
	wm_move(weight, slice);
	int rows = st(FH, 100);
	if (wm.enter) {
		memset(vz_p, 0, sizeof vz_p);
		memset(dy_film, 0, sizeof dy_film);
	}
	vz_rows = rows;
	if (wm.enter || strcmp(shown, fx.now)) {
		strcpy(shown, fx.now);
		vz_rims = 0;
		for (int y = 0; y < rows; y++) {
			float edge = fx.ring ? 1 : clampf(fminf(y - 4, rows - 3 - y) / 34.f, 0, 1);
			for (int x = 0; x < FW; x++) {
				float d = wm_far[LV_MIN(y * 2, FE_H - 1)][x * 2];
				vz_shade[y][x] = 255 * (d > 0 ? 1 : mixf(.30f, 1, vz_ease(fminf(-d / 30, 1)))) * mixf(.40f, 1, edge);
				if (d > -2.5f && d < 0 && vz_rims < 6000)
					vz_rim[vz_rims].x = x, vz_rim[vz_rims++].y = y;
			}
		}
	}
}
static int vz_turns(void) /* a new face starts with a picture that has already been running */
{
	return wm.enter ? 70 : fx.dt > 0;
}
static void vz_tick(int turn)
{
	float dt = wm.enter ? .033f : fminf(fx.dt, .08f);
	vz_f = dt * 30;
	vz_t = fx.t - (turn - 1) * dt;
}
static void vz_show(const uint32_t *out, const uint32_t *in)
{
	int16_t(*p)[FW + 8] = vz_p[vz_page];
	CREW(16) for (int y = 0; y < vz_rows; y++) {
		for (int x = 0; x < FW; x++)
			wm_f[y][x] = p[y][x] * vz_shade[y][x] >> 12;
		wm_f[y][FW] = wm_f[y][FW - 1];
	}
	wm_blit(vz_rows, out, in);
}
/* Dark, body, glow and light of a palette; digits stay close to white */
static void vz_colours(uint32_t *out, uint32_t *in, const uint32_t c[4])
{
	static uint32_t have[6];
	uint32_t want[6] = {c[0], c[1], c[2], c[3], wm.haze * 100, cur_face};
	float flash = .35f * fminf(wm.bolt, 1);
	want[4] += flash * 40;
	if (!memcmp(have, want, sizeof have))
		return;
	memcpy(have, want, sizeof have);
	uint32_t v[4];
	for (int i = 0; i < 4; i++)
		v[i] = fx_mix(fx_mix(c[i], 0x9aa09c, .30f * wm.haze), 0xffffff, flash * .5f);
	wm_lut(out, (struct stop[]){{0, v[0]}, {.12f, fx_mix(v[0], v[1], .35f)}, {.40f, v[1]}, {.72f, v[2]}, {1, v[3]}}, 5);
	for (int i = 0; i < 1024; i++)
		in[i] = fx_mix(fx_mix(0xffffff, v[3], .35f), fx_mix(v[2], v[3], .25f), vz_ease(clampf(i / 700.f, 0, 1)) * .85f);
}
static void vz_layout(void)
{
	wm_corners("SemiBold", 26, 0xffffff, 18, 432);
}

/* ==== PRESET: the waveform thrown into a space that keeps changing its shape. Every eight bars, another one. ===== */
static struct {
	int now, was;
	float mix, kick;
} pr;
static void preset_bend(int kind, float x, float y, float *dx, float *dy)
{
	float r = sqrtf(x * x + y * y) + .01f, t = vz_t, z = 0, spin = 0; /* z: pulled towards the middle, as a share of r */
	*dx = *dy = 0;
	switch (kind) {
	case 0: /* a tunnel that turns */
		z = -.030f, spin = .016f;
		break;
	case 1: /* a whirl with arms */
		z = -.020f, spin = .040f * sinf(r * .022f - t * .6f);
		break;
	case 2: /* a flower */
		z = -.024f - .016f * sinf(atan2f(y, x) * 5 + t * .8f), spin = .006f;
		break;
	case 3: /* rings run outwards */
		z = -.018f + .030f * sinf(r * .085f - t * 2.4f);
		break;
	case 4: /* two curtains part */
		*dx = -x * .034f, *dy = 1.3f * sinf(x * .035f + t);
		break;
	case 5: /* everything falls in */
		z = .026f, spin = -.026f;
		break;
	case 6: /* stretched one way, squeezed the other */
		*dx = -x * .026f + y * .012f, *dy = y * .016f;
		break;
	default: /* two whirls side by side */
		for (int k = -1; k < 2; k += 2) {
			float u = x - k * 95, v = y, d = 1 / (1 + (u * u + v * v) / 3600);
			*dx += k * -v * .055f * d - u * .012f * d, *dy += k * u * .055f * d - v * .012f * d;
		}
	}
	*dx += x * z - y * spin, *dy += y * z + x * spin;
}
static void preset_map(float x, float y, float *dx, float *dy)
{
	float ax, ay;
	preset_bend(pr.now, x, y, dx, dy);
	if (pr.mix < 1) {
		preset_bend(pr.was, x, y, &ax, &ay);
		*dx = mixf(ax, *dx, pr.mix), *dy = mixf(ay, *dy, pr.mix);
	}
	float push = 1 + 1.1f * wm.bass + 1.6f * pr.kick;
	*dx = *dx * push - wm.wx * wm.wind * 1.6f, *dy = *dy * push - wm.wy * wm.wind * .8f;
}
static void preset_step(void)
{
	static const uint32_t c[SK_N][4] = {
	    {0x12031f, 0xc21c5a, 0xff9a1f, 0xfff6c4}, {0x03041a, 0x2b2bd0, 0x9f6bff, 0xffe9b8}, {0x0b0f16, 0x3d5a80, 0xc79a86, 0xf6ede2}, {0x010e18, 0x066a8f, 0x2fe0c8, 0xe9fff4},
	    {0x0a0218, 0x6413d6, 0xc4ff2e, 0xffffff}, {0x061427, 0x3c78c4, 0xaedcff, 0xffffff}, {0x121514, 0x5d6f6b, 0xb9b8a0, 0xf4efdc}, {0x021410, 0x0c8a55, 0xc6e83a, 0xffffe0},
	};
	static uint32_t out[1024], in[1024];
	static int seen = -1;
	vz_begin((struct wm_type){"Black", st(264, 184), st(163, 115), st(78, 54), st(338, 174), 400, 0}, 6, 0);
	int epoch = snd.live > .3f ? 1000 + snd.beats / 24 : (int)(fx.t / 16);
	if (wm.enter || epoch != seen) {
		seen = epoch;
		pr.was = pr.now, pr.now = (pr.now + 1 + (int)(h2(epoch, 3) * 6.99f)) % 8, pr.mix = wm.enter;
		if (wm.enter)
			pr.now = wm.sky;
	}
	pr.mix = fminf(pr.mix + fx.dt * .6f, 1);
	pr.kick = wm.kick * wm.kick;
	for (int turn = vz_turns(); turn > 0; turn--) {
		vz_tick(turn);
		vz_warp(preset_map, .22f, 14);
		vz_radiate(.75f);
		float mid = vz_rows / 2.f, high = mid * (.55f + .5f * snd.level * wm.live), light = .80f + .2f * wm.kick, px = 0, py = 0;
		for (int i = 0; i <= 150; i++) {
			float u = i / 150.f, w = vz_wave(u) * high, x, y, a = u * 2 * (float)M_PI + vz_t * .3f;
			if (pr.now == 1 || pr.now == 2 || pr.now == 3) { /* a ring, closed by fading into its own start */
				float end = vz_ease(clampf((u - .85f) / .15f, 0, 1)), r = mid * .60f + mixf(w, vz_wave(0) * high, end) * .5f;
				x = FW / 2 + r * 1.35f * cosf(a), y = mid + r * sinf(a);
			} else if (pr.now == 4 || pr.now == 7)
				x = FW / 2 + w * 1.1f, y = u * vz_rows;
			else
				x = u * FW, y = mid + w * sinf(u * (float)M_PI);
			if (i)
				vz_line(px, py, x, y, 1.5f, light);
			px = x, py = y;
		}
		vz_weather();
	}
	vz_colours(out, in, c[wm.sky]);
	vz_show(out, in);
}

/* ==== DYNAMO: six mirrors around a core. Its palette goes round, so that the bands keep flowing when it is quiet. = */
static void dynamo_map(float x, float y, float *dx, float *dy)
{
	float r = sqrtf(x * x + y * y), z = -.020f - .022f * wm.bass - .030f * wm.kick - .010f * sinf(r * .045f - vz_t * 1.4f), spin = .010f * sinf(vz_t * .23f) + .010f * wm.wind;
	*dx = x * z - y * spin, *dy = y * z + x * spin;
}
static void dynamo_step(void)
{
	static const uint32_t c[SK_N][4] = {
	    {0x1a0410, 0xe0531a, 0xffc93a, 0x9c1a4c}, {0x04051a, 0x2430a8, 0x6a7dff, 0xd9b36a}, {0x0d1118, 0x50687f, 0xc7b8a8, 0x6d4d52}, {0x02131a, 0x0a7f99, 0x7ff0dc, 0x14449a},
	    {0x0b0419, 0x7a1fe0, 0xd6ff45, 0x2636c0}, {0x0a1c30, 0x5b97d8, 0xf0faff, 0x7a78d0}, {0x141817, 0x6b7b76, 0xd3cfb6, 0x4d5f6b}, {0x03170f, 0x159a62, 0xd9ee52, 0x0c6a7a},
	};
	static uint32_t out[1024], in[1024];
	vz_begin((struct wm_type){"Archivo-Black", st(222, 156), st(161, 116), st(74, 52), st(318, 162), 400, 0}, 6, 0);
	for (int turn = vz_turns(); turn > 0; turn--) {
		vz_tick(turn);
		vz_warp(dynamo_map, .52f, 8);
		vz_radiate(.60f);
		float mid = vz_rows / 2.f, a0 = vz_t * .17f;
		for (int arm = 0; arm < 12; arm++) { /* a spectrum curve in one twelfth, mirrored into the others */
			float base = (arm / 2) * (float)M_PI / 3 + a0, px = 0, py = 0;
			for (int i = 0; i <= 14; i++) {
				float q = i / 14.f, loud = vz_band(.04f + q * .8f), a = base + (arm & 1 ? -1 : 1) * q * (float)M_PI / 6, r = mid * (.24f + .62f * loud + .10f * sinf(vz_t * .8f + q * 5)), x = FW / 2 + r * cosf(a), y = mid + r * sinf(a);
				if (i)
					vz_line(px, py, x, y, 1.7f, .55f + .45f * loud);
				px = x, py = y;
			}
			float a = base + (float)M_PI / 6, r = mid * (.9f + .5f * sinf(vz_t * .37f)) * (.6f + .5f * wm.mid);
			vz_spot(FW / 2 + r * cosf(a), mid + r * sinf(a), 4 + 5 * wm.kick, .85f);
		}
		vz_spot(FW / 2, mid, 16 + 26 * wm.bass, .5f + .5f * wm.kick);
		vz_weather();
	}
	const uint32_t *p = c[wm.sky];
	float turn = fx.still ? .2f : fmodf(fx.t * (.05f + .10f * wm.live), 1);
	for (int i = 0; i < 1024; i++) {
		float v = i / 1023.f, at = fmodf(v * 1.7f - turn + 2, 1) * 3, glow = clampf(v * 5, 0, 1) * (.35f + .65f * v);
		int k = at;
		uint32_t band = fx_mix(p[1 + k], p[1 + (k + 1) % 3], vz_ease(at - k));
		out[i] = fx_mix(fx_mix(p[0], band, clampf(glow * 1.5f, 0, 1)), 0xffffff, .55f * vz_ease(clampf((v - .80f) / .2f, 0, 1)) + .3f * fminf(wm.bolt, 1));
		in[i] = fx_mix(0xffffff, fx_mix(band, 0xffffff, .30f), clampf(v * 1.6f, 0, .85f));
	}
	vz_show(out, in);
}

/* ==== VAPOR: veils of light, hung from the waveform and drawn out by a slow wind. ================================== */
static void vapor_map(float x, float y, float *dx, float *dy)
{
	float t = vz_t * .16f, e = .5f, go = 5.5f + 9 * wm.mid + 7 * wm.wind;
#define PSI(a, b) (vnoise((a) * .0105f + t, (b) * .015f - t * .6f) + .4f * vnoise((a) * .027f - t, (b) * .030f + 9))
	float p = PSI(x, y);
	*dx = (PSI(x, y + e * 16) - p) * go + wm.wx * (.3f + wm.wind), *dy = -(PSI(x + e * 16, y) - p) * go + y * -.004f + (y > 0 ? -1 : 1) * (.25f + .8f * wm.kick);
#undef PSI
}
static void vapor_step(void)
{
	static const uint32_t c[SK_N][4] = {
	    {0x1c0b2b, 0xb23a6b, 0xffb27a, 0xfff3dc}, {0x030716, 0x1c3f9c, 0x55b9e8, 0xf3e6ff}, {0x10151b, 0x4c6173, 0xa9b3b8, 0xfaf3ea}, {0x021018, 0x0b5570, 0x45b7c4, 0xe6fffb},
	    {0x090414, 0x4a22a8, 0xb07cff, 0xf3ffb8}, {0x0c1c30, 0x4f82b8, 0xc2e0f6, 0xffffff}, {0x171b1b, 0x687673, 0xbcbfb2, 0xfbf7ea}, {0x03130f, 0x0f6b58, 0x7fce8f, 0xfaffdc},
	};
	static uint32_t out[1024], in[1024];
	vz_begin((struct wm_type){"Light", st(300, 200), st(166, 116), st(66, 46), st(344, 178), 400, 0}, 4, 0);
	for (int turn = vz_turns(); turn > 0; turn--) {
		vz_tick(turn);
		vz_warp(vapor_map, .45f, 10);
		vz_radiate(.55f);
		for (int k = 0; k < 3; k++) {
			float part = k * 5, amp = vz_rows * (.10f + .30f * (wm.live > .1f ? wm_bands(part, part + 4) * wm.live : .3f)), light = .42f + .34f * wm_bands(part, part + 4) * wm.live + .12f * k;
			for (int x = 0; x < FW; x += 2) {
				float u = x / (float)FW, y = vz_rows * (.5f + .24f * sinf(u * (2.2f + k) + vz_t * (.23f + .07f * k) + k * 2.1f)) + vz_wave(fmodf(u * .8f + k * .07f, 1)) * amp;
				vz_spot(x, y, 2.1f, light);
			}
		}
		vz_weather();
	}
	vz_colours(out, in, c[wm.sky]);
	vz_show(out, in);
}

/* ==== NEEDLES: the spectrum as spikes around the time. The highest ones throw off a ring. ======================= */
static float nd_push;
static void needles_map(float x, float y, float *dx, float *dy)
{
	float z = -.026f - .05f * nd_push, spin = .012f + .02f * wm.wind;
	*dx = x * z - y * spin, *dy = y * z + x * spin;
}
static void needles_step(void)
{
	static const uint32_t c[SK_N][4] = {
	    {0x0d0508, 0x8c1d10, 0xff7a1a, 0xffe27a}, {0x03040f, 0x22248a, 0x7a7dff, 0xffdf9e}, {0x0a0c10, 0x38424e, 0x93a3b0, 0xffb489}, {0x010b10, 0x07465a, 0x17b5c4, 0xb8fff0},
	    {0x07030f, 0x3f1390, 0xa24bff, 0xe4ff4a}, {0x07101c, 0x2f5b8f, 0x8cc6f5, 0xffffff}, {0x0e1010, 0x444f4d, 0x99a39c, 0xf3e7c4}, {0x020e0a, 0x0b5a3e, 0x2ec47f, 0xf2f06a},
	};
	static uint32_t out[1024], in[1024];
	static float tall[96];
	vz_begin((struct wm_type){"Unbounded-ExtraBold", st(150, 120), st(136, 112), st(50, 40), st(294, 150), 400, 0}, 5, 0);
	nd_push = wm.kick * wm.kick;
	static float px[96], py[96], qx[96], qy[96]; /* kept for frames in which nothing moves */
	for (int turn = vz_turns(); turn > 0; turn--) {
		vz_tick(turn);
		vz_warp(needles_map, .10f, 12);
		vz_radiate(.70f);
		float mid = vz_rows / 2.f;
		for (int k = 0; k < 96; k++) {
			float q = k < 48 ? k / 48.f : (95 - k) / 48.f, loud = vz_band(.03f + q * .85f), a = k * (float)M_PI / 48 + vz_t * (.10f + .15f * wm.wind) + (float)M_PI / 2, s = sinf(a), co = cosf(a);
			tall[k] = loud > tall[k] ? loud : fmaxf(tall[k] - .035f * vz_f, loud);
			float r0 = 1 + .05f * wm.kick, r1 = r0 + 1.25f * tall[k] * tall[k] + .06f; /* on an ellipse that holds the time */
			px[k] = FW / 2 + 168 * r0 * co, py[k] = mid + 62 * r0 * s;
			qx[k] = px[k] + co * 150 * (r1 - r0), qy[k] = py[k] + s * 130 * (r1 - r0);
			vz_line(px[k], py[k], qx[k], qy[k], 1.3f, .30f + .35f * tall[k]);
			if (tall[k] > .5f)
				vz_spot(qx[k], qy[k], 2.2f, .9f);
		}
		vz_weather();
	}
	vz_colours(out, in, c[wm.sky]);
	vz_show(out, in);
	int high = vz_rows * 2;
	for (int k = 0; k < 96; k++) { /* and sharp, on top */
		float x0 = px[k] * 2, y0 = py[k] * 2, x1 = qx[k] * 2, y1 = qy[k] * 2, dx = x1 - x0, dy = y1 - y0, l = hypotf(dx, dy) + .01f, w = 3.2f;
		if (l > 5 && fmaxf(y0, y1) < high - 4)
			fx_poly((float[]){x0 - dy / l * w, y0 + dx / l * w, x0 + dy / l * w, y0 - dx / l * w, x1, y1}, 3, out[(int)(420 + 603 * tall[k])], .95f);
	}
}

/* ==== EMBERS: bars with falling caps, on fire. In rain they are spray, in snow they smoke with cold. ============ */
static void embers_map(float x, float y, float *dx, float *dy)
{
	float t = vz_t, sway = 1.5f * sinf(y * .055f + t * 2.1f + x * .02f) + 1.1f * sinf(x * .071f - t * 1.7f + y * .03f);
	*dx = sway - wm.wx * (.4f + 3.2f * wm.wind), *dy = 2.3f + 2.2f * wm.bass + .9f * sinf(x * .043f + t * 1.3f);
}
static void embers_step(void)
{
	static const uint32_t c[SK_N][4] = {
	    {0x0c0204, 0xb01505, 0xff8a12, 0xfff3a8}, {0x03030f, 0x2a1f9a, 0x8d6bff, 0xffe6c0}, {0x0a0c0f, 0x4a4f57, 0xc98a5e, 0xffe9cf}, {0x010d16, 0x06508c, 0x25c0d8, 0xe2fff6},
	    {0x08020f, 0x5510b8, 0xd43cff, 0xf0ff8a}, {0x081526, 0x3a6fae, 0xa6d6fa, 0xffffff}, {0x101312, 0x55615d, 0xb4b7a4, 0xfbf3da}, {0x02110b, 0x0c7044, 0x96dc3c, 0xfdffc8},
	};
	enum { N = 32 };
	static uint32_t out[1024], in[1024];
	static float bar[N], cap[N], fall[N];
	vz_begin((struct wm_type){"Black", st(228, 184), st(146, 115), st(68, 54), st(238, 174), 400, 0}, 4, 0);
	if (wm.enter)
		memset(cap, 0, sizeof cap);
	float floor_ = st(418, 200), room = st(300, 140);
	for (int turn = vz_turns(); turn > 0; turn--) {
		vz_tick(turn);
		vz_warp(embers_map, .16f, 26);
		vz_radiate(.80f);
		for (int i = 0; i < N; i++) {
			float want = clampf(vz_band(.02f + .9f * (i + .5f) / N), .02f, 1);
			bar[i] += (want - bar[i]) * fminf((want > bar[i] ? .6f : .16f) * vz_f, 1);
			fall[i] = cap[i] <= bar[i] ? 0 : fall[i] + .0016f * vz_f;
			cap[i] = fmaxf(cap[i] - fall[i] * vz_f, bar[i]);
			float x = (i + .5f) * FW / N, y = (floor_ - room * bar[i]) / 2;
			for (int k = -5; k <= 5; k++) /* flames start at the top of a bar */
				for (int j = 0; j < 4; j++)
					vz_lit(x + k, y + j, VZ_TOP * (.40f + .60f * bar[i]) * (.55f + .45f * h2(vz_t * 1000 + k, i * 7 + j)));
		}
		vz_weather();
	}
	vz_colours(out, in, c[wm.sky]);
	vz_show(out, in);
	for (int i = 0; i < N; i++) {
		int x = i * PW / N + 3, w = PW / N - 6, top = floor_ - room * bar[i], at = floor_ - room * cap[i] - 7;
		for (int y = LV_MAX(top, 0); y < floor_; y += 6) { /* in segments */
			float q = (floor_ - y) / room, near = y < st(262, 190) && y > 60 ? .45f : .80f;
			fx_rect(x, y, w, 4, out[LV_MIN((int)(330 + 700 * q), 1023)], near);
		}
		fx_rect(x, at, w, 4, out[1000], .95f);
	}
	wm_numerals(WM_BARS, 0, st(300, 200), 0xffffff, fx_mix(c[wm.sky][3], c[wm.sky][2], .55f));
}

/* ==== SUPERSCOPE: one line, wound through space and turned. Red, green and blue leave at different speeds. ======= */
static float ss_push;
static void scope3_map(float x, float y, float *dx, float *dy)
{
	float z = -.016f - .030f * ss_push, spin = .009f;
	*dx = x * z - y * spin - wm.wx * wm.wind * 1.2f, *dy = y * z + x * spin - 1.1f * wm.wet;
}
static void superscope_step(void)
{
	static const uint32_t hue[SK_N][3] = {{0xff3d2e, 0xffb01f, 0xff4fa3}, {0x4a5bff, 0xc36bff, 0x35d0ff}, {0x7fa3c4, 0xe0a88c, 0xb9c2cc}, {0x12b8d6, 0x3affc3, 0x2f6dff},
					      {0x9a3bff, 0xddff3a, 0x3b5bff}, {0x8fd0ff, 0xffffff, 0xb0a6ff}, {0xa9b8b0, 0xe6dcbc, 0x7f9aa0}, {0x1fd68a, 0xe6f04a, 0x1fb3c9}};
	static const uint8_t knot[SK_N][2] = {{2, 3}, {3, 2}, {2, 5}, {3, 4}, {3, 7}, {5, 6}, {1, 3}, {2, 7}}; /* times round, times through */
	enum { N = 420 };
	vz_begin((struct wm_type){"BigShoulders-Black", st(330, 220), st(158, 112), st(62, 44), st(356, 186), 400, 0}, 5, 16);
	uint32_t ground = 0x07070c;
	ss_push = wm.kick * wm.kick;
	float X[N + 1], Y[N + 1];
	for (int turn = vz_turns(); turn > 0; turn--) {
		vz_tick(turn);
		if (wm.enter && turn == 70)
			for (int y = 0; y < FH; y++)
				for (int x = 0; x < FW + 8; x++)
					dy_film[vz_page][y][x] = ground;
		vz_warp_rgb(scope3_map, .03f, ground);
		for (int i = (int)(vz_t * 997) & 3; i < vz_rims; i += 4) {
			uint32_t *o = &dy_film[vz_page][vz_rim[i].y][vz_rim[i].x];
			*o = dy_mix(*o, hue[wm.sky][vz_rim[i].x * 3 / FW], 200 * clampf(wm_loud[vz_rim[i].x * 2], 0, 1));
		}
		float mid = vz_rows / 2.f, a = vz_t * .43f, b = vz_t * .31f, ca = cosf(a), sa = sinf(a), cb = cosf(b), sb = sinf(b), big = vz_rows * (.42f + .10f * wm.bass);
		int p = knot[wm.sky][0], q = knot[wm.sky][1];
		for (int i = 0; i <= N; i++) {
			float u = (i % N) / (float)N, w = u * 2 * (float)M_PI, join = fminf(fminf(u, 1 - u) * 10, 1), r = 1.05f + .42f * cosf(q * w) + .55f * vz_wave(u) * join,
			      x = r * cosf(p * w), y = r * sinf(p * w), z = .42f * sinf(q * w) + .3f * vz_wave(fmodf(u + .5f, 1)) * join;
			float y2 = y * ca - z * sa, z2 = y * sa + z * ca, x2 = x * cb + z2 * sb, z3 = -x * sb + z2 * cb, per = 2.6f / (3.4f + z3);
			X[i] = FW / 2 + x2 * per * big * 1.35f, Y[i] = mid + y2 * per * big;
		}
		for (int i = 0; i < N; i++) {
			float at = fmodf(i / (float)N * 3 + vz_t * .2f, 3);
			uint32_t c = fx_mix(hue[wm.sky][(int)at], hue[wm.sky][((int)at + 1) % 3], at - (int)at);
			int n = LV_MIN(1 + (int)hypotf(X[i + 1] - X[i], Y[i + 1] - Y[i]), 40);
			for (int k = 0; k < n; k++) {
				int x = mixf(X[i], X[i + 1], k / (float)n) + .5f, y = mixf(Y[i], Y[i + 1], k / (float)n) + .5f;
				if (x > 0 && x < FW - 1 && y > 0 && y < vz_rows - 1)
					dy_film[vz_page][y][x] = c, dy_film[vz_page][y][x + 1] = dy_mix(dy_film[vz_page][y][x + 1], c, 150), dy_film[vz_page][y + 1][x] = dy_mix(dy_film[vz_page][y + 1][x], c, 150);
			}
		}
		for (int k = 0; k < 6; k++) /* rain and snow go by on their own */
			if (h2(vz_t * 1000, k) < (wm.wet * .6f + wm.white * .5f) * vz_f) {
				int x = 1 + h2(vz_t * 1000, k + 9) * (FW - 3), y = 1 + h2(vz_t * 1000, k + 19) * (vz_rows - 16);
				for (int j = 0; j < (wm.white ? 2 : 10); j++)
					dy_film[vz_page][y + j][x] = dy_film[vz_page][y + j][x + 1] = 0xe6f6ff;
			}
	}
	CREW(16) for (int y = 0; y < vz_rows; y++) {
		for (int x = 0; x < FW; x++)
			wm_c[y][x] = dy_mix(ground, dy_film[vz_page][y][x], vz_shade[y][x] + 1);
		wm_c[y][FW] = wm_c[y][FW - 1];
	}
	if (wm.bolt > .02f)
		for (int y = 0; y < vz_rows; y++)
			for (int x = 0; x < FW; x++)
				wm_c[y][x] = dy_mix(wm_c[y][x], 0xd9d0ff, 90 * fminf(wm.bolt, 1));
	wm_blit_rgb(vz_rows);
	wm_numerals(WM_RINGS, 0, vz_rows * 2, 0xffffff, fx_mix(0xffffff, hue[wm.sky][wm.white > 0 ? 2 : 1], .75f));
}

/* ==== SKIN: a small grey window from 1998, three times as large. Its equalizer holds the next hours' temperatures. = */
#define SN_PX 3
static const char sk_font[] = /* 5 x 7, columns, low bit on top, from the space to the underscore */
    "\x00\x00\x00\x00\x00" "\x00\x00\x5f\x00\x00" "\x00\x03\x00\x03\x00" "\x14\x7f\x14\x7f\x14" "\x24\x2a\x7f\x2a\x12" "\x23\x13\x08\x64\x62" "\x36\x49\x55\x22\x50" "\x00\x00\x03\x00\x00"
    "\x00\x1c\x22\x41\x00" "\x00\x41\x22\x1c\x00" "\x14\x08\x3e\x08\x14" "\x08\x08\x3e\x08\x08" "\x00\x50\x30\x00\x00" "\x08\x08\x08\x08\x08" "\x00\x60\x60\x00\x00" "\x20\x10\x08\x04\x02"
    "\x3e\x51\x49\x45\x3e" "\x00\x42\x7f\x40\x00" "\x42\x61\x51\x49\x46" "\x21\x41\x45\x4b\x31" "\x18\x14\x12\x7f\x10" "\x27\x45\x45\x45\x39" "\x3c\x4a\x49\x49\x30" "\x01\x71\x09\x05\x03"
    "\x36\x49\x49\x49\x36" "\x06\x49\x49\x29\x1e" "\x00\x36\x36\x00\x00" "\x00\x56\x36\x00\x00" "\x08\x14\x22\x41\x00" "\x14\x14\x14\x14\x14" "\x00\x41\x22\x14\x08" "\x02\x01\x51\x09\x06"
    "\x32\x49\x79\x41\x3e" "\x7e\x11\x11\x11\x7e" "\x7f\x49\x49\x49\x36" "\x3e\x41\x41\x41\x22" "\x7f\x41\x41\x22\x1c" "\x7f\x49\x49\x49\x41" "\x7f\x09\x09\x09\x01" "\x3e\x41\x49\x49\x7a"
    "\x7f\x08\x08\x08\x7f" "\x00\x41\x7f\x41\x00" "\x20\x40\x41\x3f\x01" "\x7f\x08\x14\x22\x41" "\x7f\x40\x40\x40\x40" "\x7f\x02\x0c\x02\x7f" "\x7f\x04\x08\x10\x7f" "\x3e\x41\x41\x41\x3e"
    "\x7f\x09\x09\x09\x06" "\x3e\x41\x51\x21\x5e" "\x7f\x09\x19\x29\x46" "\x46\x49\x49\x49\x31" "\x01\x01\x7f\x01\x01" "\x3f\x40\x40\x40\x3f" "\x1f\x20\x40\x20\x1f" "\x3f\x40\x38\x40\x3f"
    "\x63\x14\x08\x14\x63" "\x07\x08\x70\x08\x07" "\x61\x51\x49\x45\x43" "\x00\x7f\x41\x41\x00" "\x02\x04\x08\x10\x20" "\x00\x41\x41\x7f\x00" "\x06\x09\x09\x06\x00" "\x40\x40\x40\x40\x40";
/* In capitals. A degree sign becomes '^', accents are dropped. False when it is written in other letters. */
static bool sk_plain(char *out, size_t n, const char *s)
{
	static const char latin[] = "AAAAAAACEEEEIIIIDNOOOOOXOUUUUYTSAAAAAAACEEEEIIIIDNOOOOO/OUUUUYTY";
	size_t k = 0;
	for (const unsigned char *p = (const unsigned char *)s; *p && k + 1 < n; p++) {
		if (*p < 128)
			out[k++] = *p >= 'a' && *p <= 'z' ? *p - 32 : *p == '`' ? '\'' : *p > '_' || *p < ' ' ? ' ' : *p;
		else if (*p == 0xc3 && p[1])
			out[k++] = latin[*++p & 63];
		else if (*p == 0xc2 && p[1])
			out[k++] = *++p == 0xb0 ? '^' : ' ';
		else if (*p == 0xe2 && p[1] == 0x80 && p[2])
			out[k++] = p[2] >= 0x98 && p[2] <= 0x9d ? '\'' : '-', p += 2;
		else
			return false;
	}
	out[k] = 0;
	return true;
}
static void sk_rect(float x, float y, float w, float h, uint32_t c)
{
	fx_rect(x * SN_PX, y * SN_PX, w * SN_PX, h * SN_PX, c, 1);
}
/* Text at x, y in skin pixels, cut off at x0 .. x1 */
static void sk_text(const char *s, int x, int y, int x0, int x1, uint32_t c, int size)
{
	for (; *s; s++, x += 6 * size)
		for (int i = 0; i < 5; i++) {
			int px = x + i * size, bits = sk_font[(LV_MIN(LV_MAX(*s, ' '), '_') - ' ') * 5 + i];
			if (px < x0 || px + size > x1)
				continue;
			for (int j = 0; j < 7; j++)
				if (bits >> j & 1) {
					int run = j;
					while (bits >> (run + 1) & 1)
						run++;
					sk_rect(px, y + j * size, size, (run - j + 1) * size, c);
					j = run;
				}
		}
}
static void sk_bevel(int x, int y, int w, int h, uint32_t light, uint32_t dark) /* one pixel of light above, of shade below */
{
	sk_rect(x, y, w, 1, light), sk_rect(x, y, 1, h, light);
	sk_rect(x, y + h - 1, w, 1, dark), sk_rect(x + w - 1, y, 1, h, dark);
}
/* One digit of an LCD: seven bars with pointed ends, x and y in skin pixels */
static void sk_seven(float x, float y, float w, float h, float t, int on, uint32_t c, float a)
{
	static const uint8_t seg[10] = {0x3f, 0x06, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 0x07, 0x7f, 0x6f};
	float half = t / 2, m = h / 2, e = .5f;
	const float at[7][4] = {{half, half, w - half, half}, {w - half, half, w - half, m}, {w - half, m, w - half, h - half}, {half, h - half, w - half, h - half}, {half, m, half, h - half}, {half, half, half, m}, {half, m, w - half, m}};
	for (int s = 0; s < 7; s++) {
		if (on >= 0 && !(seg[on] >> s & 1))
			continue;
		float x0 = x + at[s][0], y0 = y + at[s][1], x1 = x + at[s][2], y1 = y + at[s][3];
		bool flat = y0 == y1;
		if (flat)
			x0 += e, x1 -= e;
		else
			y0 += e, y1 -= e;
		float p[12] = {x0, y0, x0 + half, y0 - half, x1 - half, y1 - half, x1, y1, x1 - half, y1 + half, x0 + half, y0 + half};
		float q[12] = {x0, y0, x0 + half, y0 + half, x1 + half, y1 - half, x1, y1, x1 - half, y1 - half, x0 - half, y0 + half};
		float *v = flat ? p : q;
		for (int i = 0; i < 12; i++)
			v[i] *= SN_PX;
		fx_poly(v, 6, c, a);
	}
}
static const uint32_t sk_look[SK_N][4] = { /* metal, lettering, meter below, meter above */
    {0x5a5148, 0xffb52e, 0xe85d1c, 0xffe26a}, {0x3b3f5c, 0x8fa8ff, 0x4a50d8, 0xffd98a}, {0x4c5258, 0xc9d6dc, 0x6f8592, 0xf0b48c}, {0x33505a, 0x42e8d8, 0x1583b0, 0xb6fff0},
    {0x453a5e, 0xd8ff3c, 0x8a35f0, 0xe8ff70}, {0x56687c, 0xc6e8ff, 0x6fa8e0, 0xffffff}, {0x565c59, 0xdcdcc4, 0x84908a, 0xf5efd8}, {0x38544a, 0x5cf08a, 0x1f9a5a, 0xf0f05a}};
static void skin_paint(uint32_t *out, const struct sky_job *j)
{
	uint32_t m = sk_look[wm_job_sky(j)][0];
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) { /* hammered metal, in skin pixels */
			int px = x / SN_PX, py = y / SN_PX;
			out[y * PW + x] = 0xff000000u | fx_mix(fx_mix(m, 0xffffff, .10f * (1 - py / 160.f)), 0, .30f * py / 160.f + .07f * h2(px, py));
		}
}
static void skin_step(void)
{
	enum { BARS = 19 };
	static float bar[BARS], cap[BARS], roll;
	wm_begin();
	const uint32_t *c = sk_look[wm.sky];
	uint32_t light = fx_mix(c[0], 0xffffff, .42f), dark = fx_mix(c[0], 0, .62f), lcd = 0x05070a, ghost = fx_mix(lcd, c[1], .075f);
	bool ring = fx.ring;
	int top = ring ? 5 : 17, tall = ring ? 57 : 67;
	struct {
		int sky, ring, n;
		int8_t temp[10];
		uint8_t hour[10];
		char date[60], head[80];
	} key;
	memset(&key, 0, sizeof key);
	key.sky = wm.sky, key.ring = ring;
	if (!ring) {
		snprintf(key.date, sizeof key.date, "%.59s", wm_date());
		snprintf(key.head, sizeof key.head, "%.79s", wm_weather());
		key.n = LV_MIN(wx_hours.n, 10);
		for (int i = 0; i < key.n; i++) {
			struct tm at;
			localtime_r(&wx_hours.h[i].t, &at);
			key.temp[i] = wx_hours.h[i].temp, key.hour[i] = at.tm_hour;
		}
	}
	if (fx_layer(&key, sizeof key)) {
		char s[100];
		sk_rect(5, top, 256, tall, lcd);
		sk_bevel(4, top - 1, 258, tall + 2, dark, light);
		if (!ring) {
			for (int i = 0; i < 3; i++) /* grip */
				for (int k = 0; k < 2; k++)
					sk_rect(k ? 170 : 6, 4 + i * 3, 90, 1, light), sk_rect(k ? 170 : 6, 5 + i * 3, 90, 1, dark);
			sk_text("SMARTCLOCK", 103, 4, 0, 266, fx_mix(light, 0xffffff, .5f), 1);
			for (int i = 0; i < 2; i++) {
				sk_rect(5, 88 + i * 13, 256, 11, lcd);
				sk_bevel(4, 87 + i * 13, 258, 13, dark, light);
			}
			if (sk_plain(s, sizeof s, key.date))
				sk_text(s, 9, 90, 0, 262, c[1], 1);
			if (sk_plain(s, sizeof s, key.head))
				sk_text(s, 257 - 6 * (int)strlen(s), 90, 100, 262, c[1], 1);
			int lo = 999, hi = -999;
			for (int i = 0; i < key.n; i++)
				lo = LV_MIN(lo, key.temp[i]), hi = LV_MAX(hi, key.temp[i]);
			if (hi - lo < 8)
				lo -= (8 - hi + lo) / 2, hi = lo + 8;
			for (int i = 0; i < key.n; i++) { /* the equalizer */
				int x = 6 + i * 26, y = 131 - 11 * (key.temp[i] - lo) / (hi - lo);
				uint32_t warm = temp_color(*temp_unit == 'F' ? (key.temp[i] - 32) / 1.8f : key.temp[i]);
				sk_rect(x + 1, 116, 4, 25, lcd);
				sk_bevel(x, 115, 6, 27, dark, light);
				sk_rect(x + 2, y + 4, 2, 137 - y, warm);
				sk_rect(x - 2, y + 1, 10, 7, fx_mix(c[0], 0xffffff, .30f));
				sk_bevel(x - 2, y + 1, 10, 7, fx_mix(light, 0xffffff, .4f), dark);
				sk_rect(x, y + 4, 6, 1, dark);
				snprintf(s, sizeof s, "%d", key.temp[i]);
				sk_text(s, x + 10, 119, 0, 266, 0xffffff, 1);
				if (time_12h)
					snprintf(s, sizeof s, "%d%c", (key.hour[i] + 11) % 12 + 1, key.hour[i] >= 12 ? 'P' : 'A');
				else
					snprintf(s, sizeof s, "%02d", key.hour[i]);
				sk_text(i ? s : "NOW", x + (i ? 0 : -1), 147, 0, 266, fx_mix(light, 0xffffff, .55f), 1);
			}
		}
		fx_layer_end();
	}
	/* the time */
	float h = tall - 12, w = ring ? 32 : 35, t = 7.5f, x = 11;
	wm_left_ = 33, wm_right_ = ring ? 500 : 540;
	wm_hear();
	for (int i = 0; i < 4; i++) {
		if (i == 2)
			x += 9;
		sk_seven(x, top + 6, w, h, t, -1, ghost, 1);
		if (i || !wm_slim())
			sk_seven(x, top + 6, w, h, t, fx.now[i] - '0', fx_mix(fx_mix(c[1], lcd, .16f), 0xffffff, .75f * wm_loud[(int)((x + w / 2) * SN_PX)] * wm.live + .5f * fminf(wm.bolt, 1)), 1); /* brighter with its part of the sound */
		if (i == 1) {
			sk_rect(x + w + 5, top + 6 + h * .28f, 5, 5, c[1]);
			sk_rect(x + w + 5, top + 6 + h * .64f, 5, 5, c[1]);
		}
		x += w + 5;
	}
	/* the analyser, its caps, and the weather that falls through it */
	int ax = 184, ay = top + 6, ah = tall - 12;
	for (int i = 0; i < BARS; i++) {
		vz_t = fx.t;
		float want = vz_band(.02f + .92f * (i + .5f) / BARS);
		bar[i] += (want - bar[i]) * (wm.enter || fx.still ? 1 : fminf(fx.dt * (want > bar[i] ? 22 : 7), 1));
		cap[i] = fmaxf(cap[i] - fx.dt * .28f, bar[i]);
		int n = clampf(bar[i], 0, 1) * ah;
		for (int k = 0; k < n; k += 2)
			sk_rect(ax + i * 4, ay + ah - 1 - k, 3, 1, fx_mix(c[2], c[3], k / (float)ah));
		sk_rect(ax + i * 4, ay + ah - 2 - (int)(clampf(cap[i], 0, 1) * (ah - 2)), 3, 1, 0xffffff);
	}
	for (int k = 0; k < (int)(wm.wet * 26 + wm.white * 24); k++) {
		float y = fmodf(h2(k, 1) + fx.t * (wm.white ? .16f : .9f) * (.7f + .6f * h2(k, 2)), 1) * (ah - 3), q = h2(k, 3) * 74 + (wm.white ? 2 * sinf(fx.t + k) : 0);
		sk_rect((int)(ax + clampf(q, 0, 74)), (int)(ay + y), 1, wm.white ? 1 : 3, wm.white ? 0xffffff : 0x9fdcff);
	}
	if (wm.bolt > .4f)
		for (int k = 0, bx = ax + 20 + 30 * h2(fx.t / 6, 3); k < ah - 6; k += 5, bx += 5 * h2(k, (int)(fx.t / 6)) - 2)
			sk_rect(bx, ay + k, 2, 6, 0xffffff);
	if (ring)
		return;
	/* what plays */
	char s[200], raw[340];
	if (song_on())
		snprintf(raw, sizeof raw, "%.150s%s%.120s", media.title, *media.artist ? " - " : "", media.artist);
	else
		snprintf(raw, sizeof raw, "%s%s", *next_alarm_disp ? "ALARM " : "NO ALARM SET", next_alarm_disp);
	if (sk_plain(s, sizeof s, raw)) {
		int wide = strlen(s) * 6, gap = wide + 36;
		roll = wide <= 248 ? 0 : fmodf(roll + (fx.still ? 0 : fx.dt * 22), gap);
		sk_text(s, 9 - (int)roll, 103, 8, 258, c[1], 1);
		if (wide > 248)
			sk_text(s, 9 - (int)roll + gap, 103, 8, 258, c[1], 1);
	}
}
static void skin_layout(void)
{
	char s[200];
	foot = wm_strip(300, 40);
	if (song_on()) { /* the line of the song opens the player. Letters the skin does not know are written here */
		bool plain = sk_plain(s, sizeof s, media.title) && sk_plain(s, sizeof s, media.artist);
		snprintf(s, sizeof s, "%.90s - %.90s", media.title, media.artist);
		lv_obj_t *l = wm_label(foot, "SemiBold", 24, sk_look[SK_NIGHT][1], plain ? " " : s, LV_ALIGN_LEFT_MID, 26, 0, 740);
		lv_obj_set_width(l, 740);
		lv_obj_set_clickable(l, true);
		lv_obj_add_event_cb(l, on_pill_tap, LV_EVENT_CLICKED, NULL);
	}
}

/* ==== CHROME: a player poured out of metal. It mirrors the weather; the porthole has it inside. ================== */
static const uint32_t ch_sky[SK_N][6] = { /* above, horizon, ground, far ground, glass, light in the glass */
    {0x2f7fd0, 0xffffff, 0x3a1f10, 0xd8a05a, 0x2a0d05, 0xffa62e}, {0x0a1238, 0xb9c4ff, 0x05060f, 0x3a4488, 0x04081f, 0x7f9bff},
    {0x6d7c8a, 0xf7f7f4, 0x23282d, 0x8d8f8c, 0x0b1014, 0xc4d6df}, {0x1c4356, 0xd9f4f6, 0x06151b, 0x3f7f88, 0x02131a, 0x3fe6dc},
    {0x251546, 0xe9dcff, 0x09040f, 0x6a4bb0, 0x0c0420, 0xcfff3c}, {0x7aa7d2, 0xffffff, 0x34506e, 0xc6dcef, 0x081a2e, 0xbfe6ff},
    {0x8a9390, 0xf3f1e6, 0x3c4442, 0xa7aca2, 0x111615, 0xe3e0c6}, {0x1e7a6a, 0xf1fff0, 0x08231c, 0x6fb27a, 0x02180f, 0x7cf59a}};
#define CH_X 140 /* the porthole */
#define CH_Y 176
#define CH_R 104
static inline float ch_box(float x, float y, float cx, float cy, float hx_, float hy, float r) /* distance, negative inside */
{
	float dx = fabsf(x - cx) - hx_ + r, dy = fabsf(y - cy) - hy + r;
	return hypotf(fmaxf(dx, 0), fmaxf(dy, 0)) + fminf(fmaxf(dx, dy), 0) - r;
}
static inline float ch_melt(float a, float b, float k) /* two shapes run together */
{
	float h = clampf(.5f + .5f * (b - a) / k, 0, 1);
	return mixf(b, a, h) - k * h * (1 - h);
}
static float ch_shell(float x, float y)
{
	float d = hypotf(x - CH_X, y - CH_Y) - 134;
	d = ch_melt(d, ch_box(x, y, 500, 176, 284, 126, 92), 46);
	d = ch_melt(d, ch_box(x, y, 440, 398, 300, 58, 58), 60);
	return d;
}
static float ch_glass(float x, float y)
{
	return fminf(fminf(hypotf(x - CH_X, y - CH_Y) - CH_R, ch_box(x, y, 518, 176, 248, 92, 62)), ch_box(x, y, 440, 400, 272, 32, 32));
}
static void chrome_paint(uint32_t *out, const struct sky_job *j)
{
	const uint32_t *c = ch_sky[wm_job_sky(j)];
	const struct stop env[] = {{0, fx_mix(c[0], 0, .45f)}, {.30f, c[0]}, {.485f, c[1]}, {.515f, c[2]}, {.72f, fx_mix(c[2], c[3], .6f)}, {1, c[3]}};
	uint32_t lut[1024], room = fx_mix(0x040406, c[4], .35f);
	wm_lut(lut, env, 6);
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float d = ch_shell(x, y), g = ch_glass(x, y);
			uint32_t v = fx_mix(room, c[0], .10f * expf(-fmaxf(d, 0) / 40)); /* a trace of light around it */
			if (d < 1 && g > -1) {
				float sx = ch_shell(x + 1, y) - ch_shell(x - 1, y), sy = ch_shell(x, y + 1) - ch_shell(x, y - 1), gx = ch_glass(x + 1, y) - ch_glass(x - 1, y), gy = ch_glass(x, y + 1) - ch_glass(x, y - 1);
				float rim = clampf(1 + d / 26, 0, 1), lip = clampf(1 - g / 15, 0, 1); /* round at the edge, a groove at the glass */
				rim = rim * rim, lip = lip * lip * (3 - 2 * lip);
				float ny = clampf(sy * .5f * rim * 1.0f - gy * .5f * lip * .95f + (y - 230) / 2600.f, -1, 1), nx = clampf(sx * .5f * rim - gx * .5f * lip, -1, 1);
				float at = .5f + .5f * clampf(ny * 1.05f + .16f * nx + .018f * sinf(x * .011f + ny * 5), -1, 1); /* what this piece mirrors */
				if (rim + lip < .02f || at < 0)
					at = .5f;
				uint32_t metal = fx_mix(fx_mix(c[1], c[0], .35f), 0x30343a, .42f + .16f * (y / 480.f) + .05f * h2(y, x / 90)), mirror = lut[(int)(at * 1023)];
				uint32_t m = fx_mix(metal, mirror, clampf((rim + lip) * 1.9f, 0, 1));
				v = fx_mix(v, m, clampf(.5f - d, 0, 1));
			}
			if (g < .5f) {
				float deep = clampf(-g / 26, 0, 1);
				uint32_t in = fx_mix(0x000000, c[4], .35f + .65f * deep);
				v = fx_mix(v, in, clampf(.5f - g, 0, 1));
			}
			out[y * PW + x] = 0xff000000u | v;
		}
}
static void chrome_map(float x, float y, float *dx, float *dy)
{
	float r = sqrtf(x * x + y * y), z = -.030f - .03f * wm.kick, spin = .050f * sinf(r * .05f - vz_t) + .02f + .04f * wm.wind;
	*dx = x * z - y * spin, *dy = y * z + x * spin;
}
static void chrome_step(void)
{
	static uint32_t out[1024], in[1024];
	wm_begin();
	const uint32_t *c = ch_sky[wm.sky];
	wm_time((struct wm_type){"Bold", st(164, 160), st(104, 100), st(44, 38), st(243, 188), 518, 0});
	wm_move(3, 0);
	if (wm.enter)
		memset(vz_p, 0, sizeof vz_p);
	vz_rows = 104;
	int cx = CH_X, cy = CH_Y;
	for (int turn = vz_turns(); turn > 0; turn--) { /* the porthole uses the middle of a feedback picture */
		vz_tick(turn);
		vz_warp(chrome_map, .20f, 14);
		float px = 0, py = 0;
		for (int i = 0; i <= 60; i++) {
			float u = i / 60.f, a = u * 2 * (float)M_PI + vz_t * .5f, end = vz_ease(clampf((u - .8f) / .2f, 0, 1)), r = 22 + 26 * mixf(vz_wave(u), vz_wave(0), end), x = FW / 2 + r * cosf(a), y = vz_rows / 2 + r * sinf(a);
			if (i)
				vz_line(px, py, x, y, 1.3f, .8f + .2f * wm.kick);
			px = x, py = y;
		}
		if (wm.wet + wm.white > 0)
			for (int k = 0; k < 2; k++) {
				float x = FW / 2 - 50 + 100 * h2(vz_t * 1000, k), y = 90 * h2(vz_t * 1000, k + 5);
				vz_line(x, y, x, y + (wm.white ? 0 : 9), 1.3f, .7f);
			}
	}
	vz_colours(out, in, (uint32_t[]){c[4], fx_mix(c[4], c[5], .55f), c[5], 0xffffff});
	CREW(16) for (int y = -CH_R + 3; y < CH_R - 3; y++) {
		float half = sqrtf((CH_R - 3) * (CH_R - 3) - y * y);
		const int16_t *p = vz_p[vz_page][vz_rows / 2 + (y >> 1)], *q = p + ((y & 1) ? FW + 8 : 0);
		for (int x = -half; x <= half; x++) {
			int u = FW / 2 + (x >> 1), v = (p[u] + q[u] + p[u + (x & 1)] + q[u + (x & 1)]) >> 6;
			float d = (x * x + y * y) / (float)(CH_R * CH_R), a = clampf(half - fabsf(x), 0, 1);
			uint32_t w = out[LV_MIN((int)(v * (1 - .75f * d * d)), 1023)];
			if (y < -20 && hypotf(x * .74f, y + 26) < 66) /* the lamp above it, in the glass */
				w = fx_mix(w, 0xffffff, .20f * clampf((-y - 20) / 60.f, 0, 1));
			fx_px(cx + x, cy + y, w, a * 256);
		}
	}
	fx_mark(cx - CH_R, cy - CH_R, cx + CH_R, cy + CH_R);
	for (int k = 0; k < 40; k++) { /* lights around it */
		float q = k < 20 ? k / 20.f : (39 - k) / 20.f, a = (k + .5f) * (float)M_PI / 20 + (float)M_PI / 2, on = clampf(vz_band(.03f + q * .85f) * 1.3f, 0, 1), x = cx + 119 * cosf(a), y = cy + 119 * sinf(a);
		fx_disc(x, y, 4.2f, 0x050608, .9f);
		fx_disc(x, y, 3, fx_mix(fx_mix(c[4], c[5], .25f), fx_mix(c[5], 0xffffff, .3f), on), 1);
	}
	/* the display: light rises behind the time */
	float base = st(262, 196);
	for (int i = 0; i < 46; i++) {
		float u = (i + .5f) / 46, h = clampf(vz_band(.02f + .9f * u), 0, 1) * 92 * sinf(clampf(u * 1.0f, 0, 1) * (float)M_PI) + 2;
		for (int k = 0; k < h; k += 5)
			fx_rect(287 + i * 10, base - k - 4, 8, 3, c[5], .50f * (1 - k / 120.f));
	}
	wm_numerals(WM_BARS, 0, st(300, 200), fx_mix(c[5], 0xffffff, .80f), fx_mix(c[5], 0xffffff, .25f));
}
static void chrome_layout(void)
{
	const uint32_t *c = ch_sky[wm_job_sky(&(struct sky_job){.kind = fx.kind, .dark_sky = fx.dark_sky})];
	uint32_t ink = fx_mix(c[5], 0xffffff, .72f);
	foot = wm_strip(368, 64);
	wm_label(foot, "SemiBold", 25, ink, wm_weather(), LV_ALIGN_LEFT_MID, 196, 0, song_on() ? 232 : 260);
	wm_label(face, "SemiBold", 22, ink, wm_date(), LV_ALIGN_TOP_MID, 118, 90, 0);
	wm_next(foot, "SemiBold", 25, ink, LV_ALIGN_RIGHT_MID, -116, 0, song_on() ? 248 : 240);
}
