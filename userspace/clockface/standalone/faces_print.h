/*
 * Weather and music, second folder: Poster, Dither, Pack, Intaglio, Relief, Moire.
 * Flat colour, hard edges, ink and paper. The weather is the motif that is printed, the sound sets its measure.
 */
#pragma once
static float pr_band(int k) /* a band while music plays, a slow swell when it does not */
{
	return mixf(.42f + .16f * sinf(fx.t * .5f + k * 1.3f), snd.band[k & 15], wm.live);
}

/* ==== POSTER: the weather in the fewest shapes that say it. Where they meet the time, the colours trade places. = */
static const uint32_t po_ink[SK_N][4] = { /* paper, type, two colours for the shapes */
    {0xf4ead6, 0x161412, 0xff4a1c, 0xffb400}, {0x0f1330, 0xf4efe2, 0xf4c542, 0x4d5fe0}, {0xdcdfdc, 0x1a1e23, 0x8b99a6, 0xf0673a},
    {0xe6ebe6, 0x0d1c2a, 0x1c6cf0, 0x6fc3ff}, {0x17121f, 0xf5f2ff, 0xffe600, 0x6b38ff}, {0xc9dcea, 0x10243d, 0xffffff, 0xe5452f},
    {0xcccdc6, 0x25282a, 0xa5a9a4, 0xecebe3}, {0xeff1de, 0x0f241c, 0x0fa67a, 0xffcc33}};
static void po_disc(uint8_t (*at)[PW], float cx, float cy, float r, float hole, int ink) /* hole: inner radius, 0 for none */
{
	for (int y = LV_MAX((int)(cy - r - 1), 0); y <= LV_MIN((int)(cy + r + 1), PH - 1); y++) {
		float dy = y - cy, w = sqrtf(fmaxf((r + 1) * (r + 1) - dy * dy, 0));
		for (int x = LV_MAX((int)(cx - w), 0); x <= LV_MIN((int)(cx + w), PW - 1); x++) {
			float d = sqrtf((x - cx) * (x - cx) + dy * dy), a = clampf(r - d + .5f, 0, 1);
			if (hole > 0)
				a = fminf(a, clampf(d - hole + .5f, 0, 1));
			int v = ink * 128 + a * 127;
			if (a > 0 && (at[y][x] & 127) <= (v & 127))
				at[y][x] = v;
		}
	}
}
static void po_bar(uint8_t (*at)[PW], float x0, float y0, float x1, float y1, float r, int ink) /* a thick line with round ends */
{
	float dx = x1 - x0, dy = y1 - y0, len = dx * dx + dy * dy + 1e-3f;
	for (int y = LV_MAX((int)(fminf(y0, y1) - r - 1), 0); y <= LV_MIN((int)(fmaxf(y0, y1) + r + 1), PH - 1); y++) {
		float lo = fminf(x0, x1) - r - 1, hi = fmaxf(x0, x1) + r + 1;
		if (fabsf(dy) > 1) { /* only the part of the row that can be inside */
			float m = x0 + (y - y0) / dy * dx, w = (r + 1) * sqrtf(1 + dx * dx / (dy * dy)) + 1;
			lo = fmaxf(lo, m - w), hi = fminf(hi, m + w);
		}
		for (int x = LV_MAX((int)lo, 0); x <= LV_MIN((int)hi, PW - 1); x++) {
			float q = clampf(((x - x0) * dx + (y - y0) * dy) / len, 0, 1), ex = x - x0 - dx * q, ey = y - y0 - dy * q, d2 = ex * ex + ey * ey;
			if (d2 >= (r + .5f) * (r + .5f))
				continue;
			int v = ink * 128 + 127 * clampf(r - sqrtf(d2) + .5f, 0, 1);
			if ((at[y][x] & 127) <= (v & 127))
				at[y][x] = v;
		}
	}
}
static void poster_paint(uint32_t *out, const struct sky_job *j)
{
	wm_flat(out, po_ink[wm_job_sky(j)][0], 0);
}
static void poster_step(void)
{
	static uint32_t out[256], in[256];
	wm_begin();
	wm_time(fx.ring ? (struct wm_type){"Archivo-Black", 196, 146, 54, 166, 400, 0} : (struct wm_type){"Archivo-Black", 296, 218, 0, 230, 238, 212});
	wm_move(7, 0);
	const uint32_t *c = po_ink[wm.sky];
	uint8_t(*at)[PW] = wm_b[0];
	int rows = st(PH, 200);
	for (int i = 0; i < 128; i++)
		for (int k = 0; k < 2; k++) {
			bool lit = wm.sky == SK_STORM && wm.bolt > .3f;
			out[k * 128 + i] = fx_mix(lit ? c[2] : c[0], lit ? c[1] : c[2 + k], i / 127.f);
			in[k * 128 + i] = fx_mix(lit ? c[0] : c[1], c[0], i / 127.f);
		}
	memset(at, 0, rows * PW);
	float t = fx.t, bass = pr_band(1), sun = sinf(clampf(fx.day, 0, 1) * (float)M_PI);
	switch (wm.sky) {
	case SK_DAY: {
		float cx = 200 + 260 * fx.day, cy = 330 - 170 * sun, r = 112 + 50 * bass + 16 * wm.kick;
		po_disc(at, cx, cy, r, 0, 0);
		for (int k = 0; k < 3; k++)
			po_disc(at, cx, cy, r + 34 + k * 34 + 12 * pr_band(5 + k * 3), r + 26 + k * 34 - 4 * pr_band(5 + k * 3), 1);
		if (wm.cloud > .3f)
			for (int k = 0; k < 3; k++) {
				float x = fmodf(t * (9 + k * 5 + 40 * wm.wind) + k * 330, 1300) - 300, w = 120 + 90 * pr_band(3 + k * 4);
				po_bar(at, x, 300 + k * 52, x + w, 300 + k * 52, 21, 1);
			}
		break;
	}
	case SK_NIGHT: {
		float cx = 300 + 280 * fx.day, r = 120 + 34 * bass;
		po_disc(at, cx, 190, r, 0, 0);
		for (int y = 0; y < rows; y++) /* the dark side */
			for (int x = LV_MAX((int)(cx - r * .55f), 0); x < LV_MIN((int)(cx + r * 1.6f), PW); x++) {
				float a = clampf(hypotf(x - cx - r * .52f, y - 158) - r * .92f + .5f, 0, 1);
				if (a < 1)
					at[y][x] = at[y][x] * a;
			}
		for (int k = 0; k < 26; k++)
			po_disc(at, 30 + (k * 67) % 790, 24 + (k * 137) % 440, 2.5f + 9 * pr_band(k) * pr_band(k), 0, 1);
		break;
	}
	case SK_CLOUD:
		for (int k = 0; k < 7; k++) {
			float w = 120 + 330 * pr_band(k * 2 + 1), x = fmodf(k * 270 + t * (8 + 5 * (k % 3) + 50 * wm.wind) * (k & 1 ? 1 : .7f), 1500) - 420;
			po_bar(at, x, 32 + k * 70, x + w, 32 + k * 70, 29, k == 2);
		}
		break;
	case SK_STORM:
	case SK_RAIN:
		for (int k = 0; k < 24; k++) {
			float fall = fmodf(h2(k, 1) * 900 + t * (190 + 130 * h2(k, 2)) * (.6f + .6f * wm.wet), 900) - 180, x = h2(k, 8) * 940 + fall * -.30f,
			      len = 40 + 190 * pr_band(k) * (.5f + h2(k, 4));
			po_bar(at, x + len * .29f, fall - len, x, fall, 8 + 7 * h2(k, 3), wm.sky == SK_STORM ? 1 : k % 3 == 0);
		}
		if (wm.sky == SK_STORM) {
			float w = 15 + 16 * bass + 30 * fminf(wm.bolt, 1), x = 560;
			po_bar(at, x + 60, -20, x - 36, 200, w, 0);
			po_bar(at, x - 36, 200, x + 74, 224, w, 0);
			po_bar(at, x + 74, 224, x - 24, 500, w, 0);
		}
		break;
	case SK_SNOW:
		for (int k = 0; k < 70; k++) {
			float gx = (k % 10) * 92 + (k / 10 & 1) * 46 - 40, gy = fmodf((k / 10) * 78 + t * 13, 546) - 40;
			po_disc(at, gx + 10 * sinf(t * .6f + k / 10), gy, 9 + 28 * pr_band(k % 10 + k / 10), 0, k % 13 == 4);
		}
		break;
	case SK_FOG:
		for (int k = 0; k < 11; k++) {
			float y = 22 + k * 45, r = 3 + 17 * pr_band(k + 2) * (.6f + .4f * sinf(t * .4f + k)), x = 120 * sinf(t * .13f + k * 2);
			po_bar(at, x - 300 * h2(k, 1), y, x + 620 + 300 * h2(k, 2), y, r, k & 1);
		}
		break;
	default:
		for (int k = 0; k < 12; k++) {
			float w = 130 + 420 * pr_band(k + 1), x = fmodf(h2(k, 5) * 1700 + t * (90 + 240 * wm.wind) * (.6f + h2(k, 6)), 1700) - 620;
			if (wm.wx < 0)
				x = PW - x - w;
			po_bar(at, x, 20 + k * 40, x + w, 20 + k * 40, 5 + 9 * h2(k, 7), k % 4 == 1);
		}
	}
	wm_index((const uint8_t(*)[PW])at, rows, out, in);
}
static void poster_layout(void)
{
	uint32_t c = po_ink[kind_of(w_cond) == WK_NONE ? (fx.dark_sky ? SK_NIGHT : SK_DAY) : wm_job_sky(&(struct sky_job){.kind = fx.kind, .dark_sky = fx.dark_sky})][1];
	wm_side("Archivo-Black", 498, 26, 284, c, c);
}

/* ==== DITHER: a view of the sky in two colours, as the first computers drew it. ================================ */
static void dither_paint(uint32_t *out, const struct sky_job *j)
{
	me_dark(out, 0x08080c, 0x08080c);
}
static void dither_step(void)
{
	static const uint32_t two[SK_N][2] = {{0x24164f, 0xffb54a}, {0x0a0a1f, 0xb9c6ff}, {0x191d22, 0xccd4d9}, {0x06202c, 0x77e2e0},
					      {0x160a2b, 0xdcff5c}, {0x1d3352, 0xf5fbff}, {0x2b2f2e, 0xdcd8c8}, {0x08261f, 0xa2f2c2}};
	static uint8_t bayer[8][8];
	wm_begin();
	wm_noise();
	if (!bayer[0][1])
		for (int y = 0; y < 8; y++)
			for (int x = 0; x < 8; x++) {
				int v = 0;
				for (int b = 0; b < 3; b++)
					v |= (((x ^ y) >> b & 1) << (5 - 2 * b)) | ((y >> b & 1) << (4 - 2 * b));
				bayer[y][x] = v * 4 + 2;
			}
	wm_time((struct wm_type){"Black", st(264, 184), st(163, 115), st(80, 54), st(254, 172), 400, 0});
	wm_move(4, 18);
	if (!fx.ring)
		wm_distance(30);
	int rows = st(206, 100), sea = 168;
	uint32_t dark = two[wm.sky][0], light = two[wm.sky][1];
	float t = fx.t, up = sinf(clampf(fx.day, 0, 1) * (float)M_PI), cx = FW * (.12f + .76f * fx.day), cy = sea - 10 - 104 * up, r = (wm.sky == SK_NIGHT ? 44 : 62) + 12 * wm.bass,
	      cover = wm.sky == SK_NIGHT || wm.sky == SK_DAY ? wm.cloud * .5f : wm.cloud, go = t * (5 + 46 * wm.wind) * (wm.wx < -.1f ? -1 : 1),
	      glow = wm.sky == SK_DAY ? 1 : wm.sky == SK_NIGHT ? .55f : .30f;
	CREW(8) for (int y = 0; y < rows; y++) {
		bool low = y > sea;
		float depth = low ? (y - sea) / 38.f : 0, haze = (.03f + .17f * smooth(20, sea, y)) * (fx.dark_sky ? .5f : 1) + .3f * wm.haze;
		int shift = low ? lroundf(sinf(y * 1.7f + t * 2.2f) * (1 + depth * 4) * (1 + 2.5f * wm.mid)) : 0;
		for (int x = 0; x < FW; x++) {
			float dx = x - cx + shift, dy = low ? (sea - (y - sea) * 2.4f) - cy : y - cy, d2 = dx * dx + dy * dy, d = sqrtf(d2), v = haze;
			if (glow > .4f || !low) {
				/* rings of light: the bass of the last second and a half on its way out */
				int back = (d - r) * .62f;
				float was = back > 0 && back < 200 ? snd.past[(snd.hop - back) % SN_PAST] * wm.live : 0;
				v += glow * (d < r ? 1.2f : .50f * r * r / (d2 + 1) + .55f * was * was * (1 - back / 200.f));
			}
			if (d < r && wm.sky == SK_NIGHT && !low) /* the moon has seas */
				v = .62f + .5f * wm_cloud(dx * .9f + 60, dy * .9f + 40) - .3f * (dx + dy) / r;
			if (!low && cover > .1f) {
				float c = wm_cloud((x + go) * .42f, y * .85f + 7 * wm.wind * sinf(t * .2f)) - (.86f - .55f * cover) + .10f * (snd.band[(x * 16 / FW) & 15] * wm.live);
				if (c > 0) {
					float lit = .16f + 1.9f * c - .7f * wm.wet * smooth(0, 90, y);
					v = mixf(v, lit * (fx.dark_sky ? .7f : 1), clampf(c * 9, 0, 1));
				}
			}
			if (low) {
				v = v * .75f * (1 - depth * .4f);
				float s = me_spec(x / (float)FW) * wm.live; /* the sea is lit from below by the spectrum */
				v += clampf((s - depth) * 3, 0, 1) * .75f;
				if (y == sea + 1)
					v = 1;
			}
			v *= smooth(3, 17, -wm_far[LV_MIN(y * 2, FE_H - 1)][x * 2]) * .85f + .15f;
			v += wm.bolt * .5f;
			bool on = v * 256 > bayer[y & 7][x & 7] || wm_in[y * 2][x * 2] > (wm.haze ? bayer[y & 7][x & 7] / 2 + 64 : 127);
			wm_c[y][x] = on ? light : dark;
		}
	}
	int drops = wm.wet * 170 + wm.white * 150;
	for (int k = 0; k < drops; k++) { /* one pixel wide: rain in dashes, snow in dots */
		float fast = wm.white ? 17 + 20 * h2(k, 2) : 210 + 120 * h2(k, 2), y0 = h2(k, 1) * 300 + t * fast, lap = floorf(y0 / rows), y = y0 - lap * rows,
		      x = h2(k, (int)lap + 5) * FW + (wm.white ? 7 * sinf(t + k) : 0) + y * wm.wx * wm.wind * .8f;
		for (int i = 0; i < (wm.white ? 2 : 7 + (int)(9 * wm.high)); i++) {
			int X = x + (wm.white ? i & 1 : 0), Y = y + (wm.white ? 0 : i);
			if (X >= 0 && X < FW && Y < rows && wm_in[Y * 2][X * 2] < 128)
				wm_c[Y][X] = light;
		}
	}
	CREW(16) for (int y = 0; y < rows * 2; y++) /* whole pixels, not smoothed */
		for (int x = 0; x < PW; x += 4) {
			uint32_t a = wm_c[y / 2][x / 2], b = wm_c[y / 2][x / 2 + 1];
			wm_store(x, y, (v4u){a, a, b, b});
		}
	fx_mark(0, 0, PW - 1, rows * 2 - 1);
}
static void dither_layout(void)
{
	wm_foot("JetBrainsMono-ExtraBold", 24, 0xffffff, 416);
}

/* ==== PACK: circles that never touch, as on the plates of an eye test. Two families of colour, one is the time. == */
#define PK_N 2600
static struct {
	float x, y, r;
	uint8_t in, tone;
} pk[PK_N];
static int pk_n;
static void pack_fill(int rows)
{
	static int16_t head[PH / 32 + 1][PW / 32 + 1], next[PK_N];
	memset(head, -1, sizeof head);
	pk_n = 0;
	wx_rs = 77 + fx.now[3];
	for (float size = 15; size > 1.9f; size *= .84f)
		for (int tries = 0; tries < 1700 && pk_n < PK_N; tries++) {
			float x = wx_rnd() * PW, y = wx_rnd() * rows, far = fabsf(wm_far[LV_MIN((int)y, FE_H - 1)][(int)x]);
			if (far < size + 1 || y + size > rows - 2)
				continue;
			bool free = true;
			for (int j = LV_MAX((int)(y / 32) - 1, 0); j <= LV_MIN((int)(y / 32) + 1, PH / 32) && free; j++)
				for (int i = LV_MAX((int)(x / 32) - 1, 0); i <= LV_MIN((int)(x / 32) + 1, PW / 32) && free; i++)
					for (int k = head[j][i]; k >= 0 && free; k = next[k]) {
						float dx = pk[k].x - x, dy = pk[k].y - y, r = pk[k].r + size + .7f;
						free = dx * dx + dy * dy > r * r;
					}
			if (!free)
				continue;
			pk[pk_n].x = x, pk[pk_n].y = y, pk[pk_n].r = size;
			pk[pk_n].in = wm_far[LV_MIN((int)y, FE_H - 1)][(int)x] > 0;
			pk[pk_n].tone = wx_rnd() * 4;
			next[pk_n] = head[(int)y / 32][(int)x / 32];
			head[(int)y / 32][(int)x / 32] = pk_n++;
		}
}
static void pack_paint(uint32_t *out, const struct sky_job *j)
{
	wm_flat(out, j->dark_sky || j->kind == WK_STORM ? 0x14151c : 0xf3efe4, .025f);
}
static void pack_step(void)
{
	static const uint32_t ground[SK_N][4] = {{0xf2b84b, 0xe9d08a, 0xd9c7a0, 0xf4cf6b}, {0x2a3160, 0x3a4488, 0x22274a, 0x4f5aa8}, {0xa9b2b8, 0xc5cacb, 0x8f9aa3, 0xb7b3a8},
						 {0x5fa8c4, 0x8cc7d6, 0x3f86a8, 0xa8d5dc}, {0x4b3a86, 0x6a55b0, 0x382c66, 0x8570c8}, {0xb9d3e6, 0xd6e6f1, 0x98bcd8, 0xe9f2f8},
						 {0xbfc1b8, 0xd2d1c6, 0xa9ada6, 0xc9c4b4}, {0x8cc9a4, 0xb5dcb4, 0x66b08e, 0xd2e4b0}},
			      type[SK_N][4] = {{0xd8362a, 0xe8562f, 0xb92a3a, 0xf0713c}, {0xf6d27a, 0xf2e3b8, 0xe0a94a, 0xffe9a8}, {0x2b3540, 0x44505c, 0xd0562f, 0x394550},
					       {0x0d2f4f, 0x14456e, 0x0a2238, 0x1f5c86}, {0xe9ff57, 0xd2ee3a, 0xf6ffa0, 0xbfe02a}, {0x1f4a7c, 0x2f669e, 0x163458, 0xd6452f},
					       {0x3c4444, 0x515a58, 0x2b3132, 0x6a5b4c}, {0x0a4a3a, 0x12634c, 0x07382c, 0xe08a1e}};
	static char laid[6];
	wm_begin();
	bool turn = wm_time((struct wm_type){"Black", st(278, 192), st(168, 119), st(82, 56), st(308, 176), 400, 0});
	(void)turn;
	int rows = st(404, 200);
	if (wm_distance(20) || strcmp(laid, fx.now)) {
		strcpy(laid, fx.now);
		pack_fill(rows);
	}
	float t = fx.t, fresh = fx.since < 1.5f ? fx.since : 9, reach = 9 + 20 * wm.wind;
	for (int i = 0; i < pk_n; i++) {
		float x = pk[i].x, y = pk[i].y, q = x / PW, v = me_spec(.02f + .9f * q) * wm.live, grow = pk[i].in ? .93f + .07f * wm.kick : .74f;
		/* the wind runs over them, the sound climbs from below, rain makes them blink on its way down */
		grow += (pk[i].in ? .4f : 1) * (.08f + .10f * wm.wind) * (1 - .7f * wm.live) * sinf((x * wm.wx + y * wm.wy) * .016f - t * (1.1f + 3 * wm.wind));
		if (!pk[i].in) {
			float level = clampf((v * 1.15f - (1 - y / rows)) * 5, 0, 1);
			grow += .34f * level * wm.live - .22f * wm.live * (1 - level);
		}
		uint32_t c = pk[i].in ? type[wm.sky][pk[i].tone] : ground[wm.sky][pk[i].tone];
		if (wm.wet > 0 && !pk[i].in) {
			int col = x / 22;
			float at = fmodf(h2(col, 3) * 900 + t * (260 + 160 * h2(col, 4)), 900) - 60, d = at - y;
			if (d > 0 && d < 110) {
				grow *= 1.25f - .5f * (1 - d / 110);
				c = fx_mix(c, fx.dark_sky ? 0xe6f7ff : 0x0c4a78, .85f * (1 - d / 110));
			}
		}
		if (wm.white > 0 && !pk[i].in && h2(i, 9) < smooth(120, 400, y))
			c = 0xffffff;
		if (wm.bolt > .05f)
			c = fx_mix(c, 0xffffff, fminf(wm.bolt, 1) * .8f);
		if (fresh < 2)
			grow *= ease_back(fresh * 1.6f - q * .8f);
		float r = pk[i].r * clampf(grow, 0, 1.06f);
		if (r > .6f)
			fx_ellipse(x + (pk[i].in ? 0 : reach * .12f * sinf(t * .9f + y * .02f)), y, r, r, c, 1);
	}
}
static void pack_layout(void)
{
	wm_foot("Unbounded-ExtraBold", 21, fx.dark_sky || fx.kind == WK_STORM ? 0xf4ecd2 : 0x1d1f24, 412);
}

/* ==== INTAGLIO: engraved like a banknote. Its value is the temperature. The rosettes turn with the bands. ======= */
static const uint32_t ig_ink[SK_N][4] = { /* paper, rosettes, type */
    {0xf3e7cf, 0xc9572b, 0xd99a2b, 0x5a1f1a}, {0x11162b, 0x5d6fc9, 0xb8954a, 0xf0e4c4}, {0xe3e4df, 0x76828d, 0x9a8f7e, 0x262d34}, {0xdfeae8, 0x2b7f97, 0x4f9ec0, 0x0d3346},
    {0x1a1428, 0x7a52d6, 0xc9d94a, 0xf3efff}, {0xe9f0f5, 0x5f93bd, 0x8b8fc9, 0x1d3d63}, {0xdddcd3, 0x7f8a85, 0xa6977e, 0x343b3b}, {0xe6eddb, 0x2c8f6d, 0xb7a83a, 0x0d3d30}};
static void intaglio_paint(uint32_t *out, const struct sky_job *j)
{
	wm_flat(out, ig_ink[wm_job_sky(j)][0], .03f);
}
/* Lace: curves of one shape, each a little further round than the last */
static void ig_rosette(float cx, float cy, float r, int lobes, float turn, uint32_t c, uint32_t d, float a, int first)
{
	enum { STEPS = 180, RINGS = 4, WIRES = 9 };
	static float ring[STEPS + 1][2];
	if (!ring[1][1])
		for (int i = 0; i <= STEPS; i++)
			ring[i][0] = cosf(i * 2 * (float)M_PI / STEPS), ring[i][1] = sinf(i * 2 * (float)M_PI / STEPS);
	float far = 0;
	for (int k = 0; k < RINGS; k++) {
		float loud = pr_band(first + k * 3), size = r * (.26f + .20f * k), deep = r * (.055f + .13f * loud);
		int n = lobes * (k > 1 ? 2 : 1);
		far = fmaxf(far, size + deep);
		for (int w = 0; w < WIRES; w++) {
			float px = 0, py = 0, phase = w * 2 * (float)M_PI / WIRES + turn * (k & 1 ? -1 : 1);
			for (int i = 0; i <= STEPS; i++) {
				float e = size + deep * sinf(n * i * 2 * (float)M_PI / STEPS + phase), x = cx + e * ring[i][0], y = cy + e * ring[i][1];
				if (i)
					wm_wire(px, py, x, y, k & 1 ? d : c, a, false);
				px = x, py = y;
			}
		}
	}
	fx_mark(cx - far - 1, cy - far - 1, cx + far + 1, cy + far + 1);
}
static void intaglio_step(void)
{
	static const uint8_t lobes[SK_N] = {12, 9, 5, 8, 7, 6, 4, 10};
	static float turn;
	wm_begin();
	wm_time((struct wm_type){"BodoniModa-Bold", st(290, 198), st(184, 122), st(64, 44), st(322, 172), 400, 0});
	wm_move(3, 0);
	const uint32_t *c = ig_ink[wm.sky];
	int n = lobes[wm.sky], low = st(404, 200);
	turn += fx.dt * (.10f + .5f * wm.wind + 1.4f * wm.mid + 2.2f * wm.kick);
	float t = fx.still ? 0 : turn;
	ig_rosette(st(196, 140), st(214, 100), st(232, 120) * (1 + .05f * wm.kick), n, t, c[1], c[2], .75f, 1);
	ig_rosette(st(610, 660), st(214, 100), st(232, 120) * (1 + .05f * wm.kick), n, -t, c[2], c[1], .75f, 4);
	float px[14] = {0};
	for (int x = -8; x <= PW + 8; x += 8) /* the woven border: rain and wind make it steep */
		for (int k = 0; k < 14; k++) {
			float w = .018f + .010f * wm.wet, y = low - 36 + (12 + 14 * pr_band(k)) * sinf(x * w * (1 + (k & 1) * .5f) + k * .45f + t * (k & 1 ? 1.4f : -1.1f));
			if (x > -8)
				wm_wire(x - 8, px[k], x, y, c[1 + (k & 1)], .8f, false);
			px[k] = y;
		}
	fx_mark(0, 0, PW - 1, low - 1);
	uint32_t ink = wm.bolt > .2f ? c[2] : c[3];
	CREW(16) for (int y = 0; y < low; y++) { /* the time: cut in lines that open up towards the light, solid below */
		const uint8_t *m = wm_in[y];
		int row = y & 3;
		float open = clampf(.62f - (y - st(104, 34)) / st(300, 200) + .55f * wm.bass, 0, 1);
		fx_row(0, y, PW, row == 1 ? fx_mix(ink, c[0], open) : row == 2 ? fx_mix(ink, c[0], open * .45f) : ink, m, 257, false);
	}
}
static void intaglio_layout(void)
{
	const uint32_t *c = ig_ink[wm_job_sky(&(struct sky_job){.kind = fx.kind, .dark_sky = fx.dark_sky})];
	wm_label(face, "BodoniModa-Bold", 50, c[3], temperature, LV_ALIGN_TOP_LEFT, 26, 14, 0);
	wm_label(face, "BodoniModa-Bold", 50, c[3], temperature, LV_ALIGN_TOP_RIGHT, -20, 14, 0);
	wm_label(face, "BodoniModa-Bold", 25, c[3], wm_words(), LV_ALIGN_TOP_MID, 0, 28, 460);
	lv_obj_t *p = wm_strip(416, 60);
	wm_label(p, "BodoniModa-Bold", 27, c[3], wm_date(), LV_ALIGN_LEFT_MID, 26, 0, 0);
	wm_next(p, "BodoniModa-Bold", 27, c[3], LV_ALIGN_RIGHT_MID, -26, 0, 480);
}

/* ==== RELIEF: seven sheets of coloured paper, cut and stacked. The light comes from the upper left. ============= */
#define RL_LAYERS 7
static void relief_step(void)
{
	static const struct stop sheets[SK_N][4] = {{{0, 0x5c1238}, {.35f, 0xb52a3a}, {.7f, 0xe8622c}, {1, 0xf6a13a}},
						    {{0, 0x05071a}, {.35f, 0x111a44}, {.7f, 0x27348a}, {1, 0x5060c0}},
						    {{0, 0x1b2128}, {.35f, 0x36414c}, {.7f, 0x5b6975}, {1, 0x8b9aa5}},
						    {{0, 0x03161f}, {.35f, 0x07394a}, {.7f, 0x116a80}, {1, 0x2f9db0}},
						    {{0, 0x0a0518}, {.35f, 0x24104f}, {.7f, 0x4b2a98}, {1, 0x8052d0}},
						    {{0, 0x16304f}, {.35f, 0x33608f}, {.7f, 0x6796c0}, {1, 0x9cc2de}},
						    {{0, 0x33393a}, {.35f, 0x555d5c}, {.7f, 0x7c8480}, {1, 0xa3a89f}},
						    {{0, 0x03201b}, {.35f, 0x0a4a3c}, {.7f, 0x17806a}, {1, 0x55b98e}}};
	static uint32_t out[1024];
	static int look = -1;
	static float roll;
	wm_begin();
	wm_time((struct wm_type){"Unbounded-ExtraBold", st(188, 134), st(176, 122), st(64, 46), st(296, 158), 400, 0});
	wm_move(4, 0);
	int rows = st(FH, 100);
	if (look != (int)wm.sky) {
		look = wm.sky;
		for (int i = 0; i < 1024; i++) { /* flat steps with a soft edge between them */
			float v = i / 1023.f * RL_LAYERS, n = floorf(v), edge = smooth(.94f, 1, v - n);
			rgb_t a = grad(sheets[look], 4, n / (RL_LAYERS - 1)), b = grad(sheets[look], 4, fminf(n + 1, RL_LAYERS - 1) / (RL_LAYERS - 1));
			a = mixc(a, b, edge);
			out[i] = (uint32_t)a.r << 16 | (uint32_t)a.g << 8 | (uint32_t)a.b;
		}
	}
	roll += fx.dt * (.012f + .05f * wm.wind + .05f * wm.mid);
	/* the grain of the hills: rain draws them long, wind lays them flat, snow makes them small and round */
	float t = roll, fx_ = wm.wet > 0 ? .0042f : wm.sky == SK_WIND ? .0012f : wm.white ? .0044f : .0024f, fy = wm.wet > 0 ? .0014f : wm.sky == SK_WIND ? .0072f : wm.white ? .0050f : .0038f,
	      down = wm.wet * fx.t * .06f + wm.white * fx.t * .015f, cx = FW * (.12f + .76f * fx.day), cy = rows * (.85f - .75f * sinf(clampf(fx.day, 0, 1) * (float)M_PI)),
	      sun = wm.sky == SK_DAY || wm.sky == SK_NIGHT ? 1 : 0;
	float lift[FW + 4] __attribute__((aligned(16)));
	for (int x = 0; x < FW; x++) { /* smooth, so that the paper still looks cut by hand */
		float q = x * 13.f / FW + .5f, u = q - floorf(q);
		int k = q;
		lift[x] = .30f * mixf(snd.band[k], snd.band[k + 1], u * u * (3 - 2 * u)) * wm.live;
	}
	float(*h)[FW + 8] = wm_v[0];
	CREW(8) for (int y = 0; y < rows; y++) {
		v4f Y = {y, y, y, y};
		float up = y / (float)rows;
		for (int x = 0; x < FW; x += 4) {
			v4f X = {x, x + 1, x + 2, x + 3}, u = X * fx_, v = Y * fy - down;
			v4f a = v_sin(u + v_sin(v * 1.3f + t) * .16f + t), b = v_sin(v * 1.7f - t * .7f + v_sin(u * 2.1f - t * .4f) * .20f),
			    c = v_sin(u * 2.6f - v * 1.9f + t * 1.7f + a * .12f), s = .46f + a * .20f + b * .19f + c * .09f;
			if (sun) {
				v4f dx = X - cx, dy = Y - cy;
				s = s * .55f + .62f / (1 + (dx * dx + dy * dy) * (1.f / (90 * 90)) * (1 - .25f * wm.kick));
			}
			s += *(v4f *)&lift[x] * up + .05f * wm.kick;
			*(v4f *)&h[y][x] = v_clamp(s) * .999f;
			wm_put(x, y, s);
		}
	}
	wm_blit(rows, out, NULL);
	/* what lies higher to the upper left keeps the light away, and so does the time, which is the topmost sheet */
	static uint8_t dark[FH + 2][FW + 8];
	CREW(16) for (int y = 0; y < rows; y++)
		for (int x = 0; x < FW; x++) {
			int here = h[y][x] * RL_LAYERS, k = 0;
			for (int i = 1; i <= 3; i++) {
				int X = LV_MAX(x - i * 2, 0), Y = LV_MAX(y - i * 3 + i / 2, 0), n = (int)(h[Y][X] * RL_LAYERS) - here;
				k += n > 0 ? 34 - i * 4 : 0;
				k += wm_in[Y * 2][X * 2] >> 7 ? 46 - i * 6 : 0;
			}
			dark[y][x] = LV_MIN(k, 170);
		}
	CREW(16) for (int y = 0; y < rows * 2; y++) {
		const uint8_t *p = dark[y / 2], *q = dark[LV_MIN((y + 1) / 2, rows - 1)];
		for (int x = 0; x < PW; x += 4) {
			int i = x / 2, j = LV_MIN(i + 2, FW - 1), a = p[i] + q[i], b = p[i + 1] + q[i + 1], c = p[j] + q[j];
			if ((a | b | c) && !fx_shut4(x, y))
				fx_over4(x, y, fx_v4(0), (v4u){a / 2, (a + b) / 4, b / 2, (b + c) / 4} & fx_open4(x, y));
		}
	}
	wm_numerals(WM_GLOW, 0, rows * 2, 0xfff6e6, fx_mix(0xfff6e6, temp_color(fx.celsius), .55f));
}
static void relief_layout(void)
{
	wm_corners("SemiBold", 28, 0xfff6e6, 30, 416);
}

/* ==== MOIRE: two gratings that pass through each other. Neither moves much; the pattern between them does. ====== */
static void moire_step(void)
{
	static const float period = 12.5f;
	static float push[2][1024];
	wm_begin();
	wm_time((struct wm_type){"Black", st(264, 184), st(163, 115), st(82, 56), st(302, 174), 400, 0});
	wm_move(6, 0);
	wm_distance(12);
	int rows = st(404, 200);
	float t = fx.t, a = t * .11f, b = t * .083f + 2, near = 46 + 40 * wm.wind + 60 * wm.bass;
	float ax = 400 + near * cosf(a) - 60 * wm.wx, ay = rows / 2.f + near * .6f * sinf(a * 1.3f), bx = 400 + near * cosf(b) * -1 + 60 * wm.wx,
	      by = rows / 2.f - near * .6f * sinf(b * 1.1f), run = t * (.10f + .5f * wm.wet + .3f * wm.wind);
	for (int i = 0; i < 1024; i++) { /* the bass runs outwards, and pushes the lines on its way */
		float was = i < 760 ? snd.past[(snd.hop - i / 3) % SN_PAST] * wm.live : 0;
		push[1][i] = 7 * (1 - wm.live) * wm.wind * sinf(i * .021f - t * 1.2f);
		push[0][i] = push[1][i] + was * was * 9 * (1 - i / 760.f);
	}
	uint32_t one = fx_mix(temp_color(fx.celsius), wm.sky == SK_STORM ? 0x8a4dff : 0xff2f5e, .22f), two = ((255 - (one >> 16)) & 255) << 16 | (255 - (one >> 8 & 255)) << 8 | (255 - (one & 255));
	two = fx_mix(two, 0x1f6dff, .35f);
	uint32_t ground = 0x07070b, flash_ = 60 * fminf(wm.bolt, 1);
	float slope = wm.sky == SK_WIND ? 1.45f : .30f, ca = cosf(slope), sa = sinf(slope);
	const v4u c1 = fx_v4(one), c2 = fx_v4(two), base = fx_v4(ground + flash_ * 0x010101);
	CREW(8) for (int y = 0; y < rows; y++) {
		v4f dya = {y - ay, y - ay, y - ay, y - ay}, dyb = {y - by, y - by, y - by, y - by};
		const uint8_t *m = wm_in[y];
		for (int x = 0; x < PW; x += 4) {
			v4f X = {x, x + 1, x + 2, x + 3}, da = X - ax, db = X - bx, ra, rb;
			switch (wm.sky) { /* the weather is the shape of the grating */
			case SK_RAIN:
			case SK_STORM:
			case SK_WIND: /* lines, slanted or lying */
				ra = da * ca + dya * sa;
				rb = db * ca + dyb * (sa * .86f);
				break;
			case SK_SNOW: { /* six sides */
				v4f p = v_abs(da), q = v_abs(da * .5f) + v_abs(dya * .866f), r = v_abs(db), s = v_abs(db * .5f) + v_abs(dyb * .866f);
				v4i u = p > q, w = r > s;
				ra = (v4f)(((v4i)p & u) | ((v4i)q & ~u));
				rb = (v4f)(((v4i)r & w) | ((v4i)s & ~w));
				break;
			}
			case SK_CLOUD:
			case SK_FOG: /* lying ellipses */
				ra = v_sqrt(da * da * .22f + dya * dya + 1);
				rb = v_sqrt(db * db * .22f + dyb * dyb + 1);
				break;
			default:
				ra = v_sqrt(da * da + dya * dya + 1);
				rb = v_sqrt(db * db + dyb * dyb + 1);
			}
			v4i ia = __builtin_convertvector(v_abs(ra), v4i) & 1023, ib = __builtin_convertvector(v_abs(rb), v4i) & 1023;
			ra += (v4f){push[0][ia[0]], push[0][ia[1]], push[0][ia[2]], push[0][ia[3]]};
			rb -= (v4f){push[1][ib[0]], push[1][ib[1]], push[1][ib[2]], push[1][ib[3]]};
			v4f u = ra * (1 / period) - run + 64, v = rb * (1 / period * 1.045f) + run * .7f + 64;
			u = v_abs(u - v_floor(u) - .5f), v = v_abs(v - v_floor(v) - .5f);
			v4f la = v_clamp((.25f - u) * period + .5f), lb = v_clamp((.25f - v) * period + .5f);
			v4u c = fx_sum4(fx_sum4(base, wm_blend(fx_v4(0), c1, v_alpha(la))), wm_blend(fx_v4(0), c2, v_alpha(lb)));
			const v4f *far = (const v4f *)&wm_far[LV_MIN(y, FE_H - 1)][x];
			if ((*far)[0] > -10 || (*far)[3] > -10) /* a dark edge sets the time off */
				c = wm_blend(c, fx_v4(ground), v_alpha((*far + 9) * .34f));
			uint32_t some;
			memcpy(&some, m + x, 4);
			if (some) { /* the time is white; the first grating only scratches it */
				v4f thin = v_clamp((u - .40f) * period + .2f);
				v4u in = wm_blend(fx_v4(0xffffff), fx_v4(0x1a1a22), v_alpha(thin * .75f));
				c = wm_blend(c, in, v_alpha(v_bytes(m + x)));
			}
			wm_store(x, y, c);
		}
	}
	fx_mark(0, 0, PW - 1, rows - 1);
}
static void moire_layout(void)
{
	wm_foot("SemiBold", 28, 0xffffff, 412);
}
