/*
 * Weather and music, first folder: Dye, Ripple, Marble, Updraft, Turing, Drift.
 * Each is a small simulation of something that flows. The weather sets its rules, the sound stirs it.
 */
#pragma once
static void wm_dark_paint(uint32_t *out, const struct sky_job *j)
{
	me_dark(out, 0x07080d, 0x07080d);
}
static float wm_epoch(float idle) /* a number that changes with every beat, or every idle seconds */
{
	return snd.live > .3f ? snd.beats % 4096 : 5000 + floorf(fx.t / idle);
}

/* ==== DYE: colours poured into dark water. The weather mixes them, the wind carries them, beats push them. ===== */
static const uint32_t dy_ink[SK_N][5] = {
    /* water, then four dyes */
    {0x07243d, 0xff7a18, 0xffc533, 0x1fa8e0, 0xff4d6d}, {0x080b22, 0x3949d8, 0x9a5cff, 0xf0c36a, 0x1b7fb8},
    {0x15191f, 0x8a9bb0, 0xd8cfc0, 0x4f6d8c, 0xb0796b}, {0x04141c, 0x0f7f92, 0x2fd0c0, 0x1b4fae, 0x86b6d9},
    {0x0d0718, 0x6b2cff, 0xe8ff5a, 0x2a49d8, 0xb23bd6}, {0x10202f, 0xe8f3ff, 0x8fc4f2, 0xb9a8f5, 0x5f8fd0},
    {0x1b1e20, 0xb9bdb6, 0x8d9a98, 0xd9cdb8, 0x6f8186}, {0x06201d, 0x26c08a, 0xd9f06a, 0x139aa8, 0xf2efe0},
};
static uint32_t dy_film[2][FH + 2][FW + 8] __attribute__((aligned(16)));
static inline uint32_t dy_mix(uint32_t a, uint32_t b, uint32_t k) /* 0..256 */
{
	uint32_t l = 256 - k;
	return (((a & 0xff00ff) * l + (b & 0xff00ff) * k + 0x800080) >> 8 & 0xff00ff) | (((a & 0xff00) * l + (b & 0xff00) * k + 0x8000) >> 8 & 0xff00);
}
static void dye_drop(uint32_t (*to)[FW + 8], float cx, float cy, float r, uint32_t c, float a)
{
	for (int y = LV_MAX(cy - r, 0); y <= LV_MIN(cy + r, FH - 1); y++)
		for (int x = LV_MAX(cx - r, 0); x <= LV_MIN(cx + r, FW - 1); x++) {
			float d = 1 - ((x - cx) * (x - cx) + (y - cy) * (y - cy)) / (r * r);
			if (d > 0)
				to[y][x] = dy_mix(to[y][x], c, 256 * fminf(a * d * 1.6f, 1));
		}
}
static void dye_step(void)
{
	static int page;
	static float px, py, push;
	static unsigned beats;
	wm_begin();
	wm_time((struct wm_type){"Black", st(264, 184), st(163, 115), st(80, 54), st(312, 174), 400, 0});
	wm_move(6, 0);
	const uint32_t *ink = dy_ink[wm.sky];
	int rows = st(FH, 100);
	if (wm.enter)
		for (int y = 0; y < FH; y++)
			for (int x = 0; x < FW; x++)
				dy_film[0][y][x] = dy_film[1][y][x] = ink[0];
	if (snd.beats != beats) {
		beats = snd.beats;
		px = 60 + 280 * h2(beats, 1), py = rows * (.15f + .7f * h2(beats, 2));
		push = wm.live;
	}
	push *= expf(-fx.dt * 5);
	for (int turn = wm.enter ? 150 : 1; turn > 0; turn--) {
		float dt = wm.enter ? .04f : fminf(fx.dt, .06f), t = fx.t - turn * .04f, sway = 26 + 34 * wm.wind + 60 * wm.mid;
		if (dt <= 0)
			break;
		uint32_t(*from)[FW + 8] = dy_film[page], (*to)[FW + 8] = dy_film[page ^= 1];
		float vx[FH / 16 + 2][FW / 16 + 2], vy[FH / 16 + 2][FW / 16 + 2];
		for (int j = 0; j < FH / 16 + 2; j++)
			for (int i = 0; i < FW / 16 + 2; i++) { /* the slope of a changing landscape, turned by 90 degrees */
#define PSI(a, b) (vnoise((a) * .21f + t * .10f, (b) * .23f - t * .07f) + .45f * vnoise((a) * .55f - t * .2f, (b) * .5f + 40))
				float p = PSI(i, j), dx = i * 16 - px, dy = j * 16 - py, d = hypotf(dx, dy) + 8,
				      jet = push * 260 * expf(-d / 70);
				vx[j][i] = (PSI(i, j + 1) - p) * sway * 8 + wm.wx * wm.wind * 60 + dx / d * jet;
				vy[j][i] = -(PSI(i + 1, j) - p) * sway * 8 + wm.wy * wm.wind * 24 + dy / d * jet + 14 * wm.wet;
#undef PSI
			}
		int fade = h2(turn, t * 1000) < dt * 22; /* back to clear water within some ten seconds */
		CREW(16) for (int y = 0; y < rows; y++) {
			float v = (y & 15) / 16.f;
			for (int bx = 0; bx < FW / 16; bx++) {
				int j = y / 16;
				float ax = mixf(vx[j][bx], vx[j + 1][bx], v), bx_ = mixf(vx[j][bx + 1], vx[j + 1][bx + 1], v),
				      ay = mixf(vy[j][bx], vy[j + 1][bx], v), by = mixf(vy[j][bx + 1], vy[j + 1][bx + 1], v);
				int sx = (bx * 16 - ax * dt) * 256, sy = (y - ay * dt) * 256, ux = 256 - (bx_ - ax) * dt * 16,
				    uy = -(by - ay) * dt * 16;
				for (int x = bx * 16; x < bx * 16 + 16; x++, sx += ux, sy += uy) {
					int X = LV_MIN(LV_MAX(sx, 0), (FW - 2) << 8), Y = LV_MIN(LV_MAX(sy, 0), (rows - 2) << 8);
					const uint32_t *p = &from[Y >> 8][X >> 8], *q = p + FW + 8;
					uint32_t c = dy_mix(dy_mix(p[0], p[1], X & 255), dy_mix(q[0], q[1], X & 255), Y & 255);
					to[y][x] = fade ? dy_mix(c, ink[0], 5) : c;
				}
			}
		}
		for (int k = 0; k < 4; k++) { /* four outlets, one for each part of the spectrum */
			float loud = mixf(.35f + .3f * sinf(t * .7f + k * 1.9f), wm_bands(k * 4, k * 4 + 3) * 1.1f, wm.live),
			      a = t * (.21f + .05f * k) + k * 1.7f;
			if (loud > .1f)
				dye_drop(to, FW * (.5f + .42f * sinf(a)), rows * (.5f + .40f * cosf(a * 1.37f + k)), 22 + 34 * loud, ink[1 + k],
					 loud * dt * 11);
		}
		if (push > .5f)
			dye_drop(to, px, py, 30 + 40 * wm.bass, ink[1 + beats % 4], .35f);
		for (int k = 0; k < 3; k++) /* rain falls in, snow melts in */
			if (h2(t * 1000, k) < dt * (wm.wet * 16 + wm.white * 6))
				dye_drop(to, FW * h2(t * 1000, k + 9), rows * h2(t * 1000, k + 19), wm.white ? 5 : 3, 0xdff2ff, .9f);
	}
	uint32_t(*now)[FW + 8] = dy_film[page];
	CREW(16) for (int y = 0; y < rows; y++) {
		int deep = fx.ring ? 0 : 150 * smooth(188, 214, y); /* deeper where the writing is */
		if (!deep)
			memcpy(wm_c[y], now[y], FW * 4);
		for (int x = 0; x < FW && deep; x++)
			wm_c[y][x] = dy_mix(now[y][x], ink[0], deep);
	}
	if (wm.bolt > .02f)
		CREW(16) for (int y = 0; y < rows; y++)
			for (int x = 0; x < FW; x++)
				wm_c[y][x] = dy_mix(wm_c[y][x], 0xe9e4ff, 150 * fminf(wm.bolt, 1));
	wm_blit_rgb(rows);
	wm_numerals(WM_GLOW, 0, rows * 2, 0xfffaf0, fx_mix(0xfffaf0, ink[2], .55f));
}
static void dye_layout(void)
{
	wm_foot("Medium", 28, 0xfffaf0, 408);
}

/* ==== RIPPLE: a tray of water seen from above. Rain falls into it, the wind crosses it, beats are drops. ======= */
static int16_t rp_h[2][FH + 2][FW + 8] __attribute__((aligned(16)));
static void ripple_drop(int16_t (*h)[FW + 8], int rows, float cx, float cy, float r, int deep)
{
	for (int y = LV_MAX(cy - r, 1); y <= LV_MIN(cy + r, rows - 2); y++)
		for (int x = LV_MAX(cx - r, 1); x <= LV_MIN(cx + r, FW - 2); x++) {
			float d = hypotf(x - cx, y - cy) / r;
			if (d < 1)
				h[y][x] = LV_MIN(LV_MAX(h[y][x] - (int)(deep * (.5f + .5f * cosf(d * (float)M_PI))), -7000), 7000);
		}
}
static void ripple_step(void)
{
	static uint32_t out[1024], in[1024];
	static int page, look = -1;
	static unsigned beats;
	static float owed;
	wm_begin();
	wm_time((struct wm_type){"Unbounded-ExtraBold", st(196, 138), st(181, 126), st(62, 44), st(292, 158), 400, 0});
	wm_move(5, 0);
	int rows = st(FH, 100), want = wm.sky + 10 * (int)(fx.celsius / 3);
	if (look != want) {
		static const uint32_t water[SK_N][4] = { /* shade, water, light, glint */
		    {0x063b63, 0x0f7fb0, 0x6fd6e6, 0xffffff}, {0x02040d, 0x0a1230, 0x3f56a6, 0xf6e6b8}, {0x14181d, 0x3b4650, 0x8896a3, 0xeef2f4},
		    {0x03141b, 0x0b3a49, 0x3f93a3, 0xdcfbff}, {0x07040f, 0x1d1540, 0x6250c4, 0xf4ecff}, {0x2c4660, 0x86a9c6, 0xd6e7f3, 0xffffff},
		    {0x33393b, 0x707a7a, 0xb4bbb6, 0xf1f0e8}, {0x02241f, 0x0a5e54, 0x46c4a4, 0xf0fff4}};
		const uint32_t *w = water[wm.sky], warm = temp_color(fx.celsius);
		look = want;
		wm_lut(out, (struct stop[]){{0, w[0]}, {.38f, fx_mix(w[1], w[0], .45f)}, {.5f, w[1]}, {.62f, fx_mix(w[2], warm, .10f)}, {.8f, w[2]}, {1, w[3]}}, 6);
		wm_lut(in, (struct stop[]){{0, fx_mix(w[3], w[1], .75f)}, {.4f, fx_mix(w[3], w[2], .25f)}, {.55f, fx_mix(w[3], 0xffffff, .5f)}, {1, 0xffffff}}, 4);
	}
	if (wm.enter)
		memset(rp_h, 0, sizeof rp_h), owed = 0;
	for (int turn = wm.enter ? 90 : fx.dt > 0 ? 2 : 0; turn > 0; turn--) { /* waves run 2 cells a turn at most */
		int16_t(*a)[FW + 8] = rp_h[page], (*b)[FW + 8] = rp_h[page ^= 1];
		typedef int16_t v8 __attribute__((vector_size(16), aligned(2), may_alias));
		CREW(40) for (int y = 1; y < rows - 1; y++)
			for (int x = 1; x < FW - 1; x += 8) {
				v8 sum = (*(v8 *)&a[y][x - 1] >> 1) + (*(v8 *)&a[y][x + 1] >> 1) + (*(v8 *)&a[y - 1][x] >> 1) + (*(v8 *)&a[y + 1][x] >> 1);
				v8 v = sum - *(v8 *)&b[y][x];
				v -= v >> 6;
				v8 high = v > 9000, deep = v < -9000; /* where many meet: never more than 16 bits can add up */
				v = (v & ~high & ~deep) | (9000 & high) | (-9000 & deep);
				*(v8 *)&b[y][x] = v;
			}
		for (int y = 1; y < rows - 1; y++) /* the edge swallows them */
			b[y][0] = b[y][1] / 2, b[y][FW - 1] = b[y][FW - 2] / 2;
		float s = fx.t * 60 + turn;
		owed += .016f * (wm.wet * 26 + wm.white * 4 + .9f + 10 * wm.high);
		for (; owed > 1; owed--)
			ripple_drop(b, rows, FW * h2(s, 1 + (int)(owed * 3)), rows * h2(s, 11 + (int)(owed * 3)), wm.white ? 9 : 3 + 3 * h2(s, 3),
				    (wm.white ? 260 : 900) * (.5f + h2(s, 4)) * (fx.still ? .6f : 1));
		if (h2(s, 90) < .014f * (1 - wm.live)) /* now and then a larger one, when nothing else moves it */
			ripple_drop(b, rows, FW * h2(s, 91), rows * h2(s, 92), 13, 2600);
		if (wm.wind > .06f) { /* chop, coming from where the wind comes from */
			float p = sinf(s * .11f) + .6f * sinf(s * .173f + 2);
			for (int i = 1; i < (fabsf(wm.wx) > .5f ? rows : FW) - 1; i++) {
				int push = (60 + 170 * wm.wind) * (p + sinf(i * .05f + s * .031f)) * vnoise(i * .04f, s * .01f);
				if (fabsf(wm.wx) > .5f)
					b[i][wm.wx > 0 ? 3 : FW - 4] += push;
				else
					b[wm.wy > 0 ? 3 : rows - 4][i] += push;
			}
		}
		if (snd.beats != beats) {
			beats = snd.beats;
			if (wm.live > .2f)
				ripple_drop(b, rows, FW * (.08f + .84f * h2(beats, 5)), rows * (.1f + .8f * h2(beats, 6)), 10 + 12 * wm.bass, 2600 + 3200 * wm.bass);
		}
	}
	const int16_t(*h)[FW + 8] = rp_h[page];
	CREW(16) for (int y = 0; y < rows; y++) {
		int up = LV_MAX(y - 1, 0), low = LV_MIN(y + 1, rows - 1);
		for (int x = 0; x < FW; x++) {
			int dx = h[y][LV_MIN(x + 1, FW - 1)] - h[y][LV_MAX(x - 1, 0)], dy = h[low][x] - h[up][x];
			int v = 512 + ((dx * 5 + dy * 7) >> 4) + (int)(260 * fminf(wm.bolt, 1));
			wm_f[y][x] = LV_MIN(LV_MAX(v, 0), 1023);
		}
	}
	wm_blit(rows, out, in);
}
static void ripple_layout(void)
{
	wm_corners("SemiBold", 27, fx.kind == WK_SNOW ? 0x17324d : 0xffffff, 30, 416);
}

/* ==== MARBLE: ink dropped on water and lifted off with paper. Every beat is a drop that pushes the others away. == */
#define MB_N 11
static void marble_paint(uint32_t *out, const struct sky_job *j)
{
	static const uint32_t paper[SK_N] = {0xf4ead4, 0xe9e2d2, 0xe6e3da, 0xe4e9e4, 0xe6e0e4, 0xf3f5f6, 0xe9e7df, 0xeeedd8};
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			rgb_t c = mulc(hx(paper[wm_job_sky(j)]), 1 - .03f * h2(x, y) - .03f * vnoise(x * .03f, y * .5f));
			PB[y][x][0] = c.r, PB[y][x][1] = c.g, PB[y][x][2] = c.b;
		}
	paint_flush(out);
}
static void marble_step(void)
{
	static const uint32_t inks[SK_N][5] = {
	    {0xc8361d, 0xe98a15, 0x123a5c, 0xf3d9a2, 0x1c7c8c}, {0x141a3d, 0x2c3f8f, 0xb08a3e, 0x0c0f24, 0x5a4a8c},
	    {0x3c4650, 0x76828a, 0xb9b2a3, 0x232a31, 0x8c6f62}, {0x0b3c49, 0x16697a, 0x82b8b8, 0x082630, 0x3f7fa0},
	    {0x1b1330, 0x4a2c8f, 0xd9c94a, 0x0d0a18, 0x7446b8}, {0x4d7ea8, 0x9cc4dd, 0xdfeaf2, 0x2c4e74, 0x8c93c8},
	    {0x5c6664, 0x98a09a, 0xcfccbf, 0x474f50, 0xa39888}, {0x0f5b4a, 0x3d9a74, 0xd4cf74, 0x083a33, 0x1d7f8a}};
	static struct {
		float x, y, r, grow;
		int c;
	} drop[MB_N];
	static int id;
	static float seen;
	wm_begin();
	wm_time((struct wm_type){"InstrumentSerif-Regular", st(420, 268), st(180, 116), st(60, 42), st(352, 194), 400, 0});
	wm_move(4, 0);
	int rows = st(206, 100);
	float epoch = wm_epoch(wm.wet > 0 ? 1.4f : 2.6f);
	if (wm.enter && fx.still)
		id = 0;
	int fresh = wm.enter ? MB_N : epoch != seen && fx.dt > 0;
	seen = epoch;
	for (; fresh > 0; fresh--) {
		int i = id % MB_N, n = id++;
		float small = wm.wet > 0 ? .62f : wm.white ? .75f : 1;
		drop[i].x = FW * (.04f + .92f * h2(n, 3));
		drop[i].y = rows * (.05f + .9f * h2(n, 4));
		drop[i].r = small * (54 + 66 * h2(n, 5) + 40 * wm.bass);
		drop[i].grow = wm.enter ? 1 : 0;
		drop[i].c = n;
	}
	float x0[MB_N], y0[MB_N], r2[MB_N];
	int tint[MB_N];
	for (int k = 0; k < MB_N; k++) { /* newest first */
		int i = (id - 1 - k + MB_N * 2) % MB_N;
		drop[i].grow = fminf(drop[i].grow + fx.dt * 1.8f, 1);
		float old = clampf((MB_N - k - (1 - ease_out(drop[(id - 1) % MB_N].grow)) * -1) / 3.f - .33f, 0, 1),
		      r = drop[i].r * ease_out(drop[i].grow) * old * (1 + .05f * sinf(fx.t * .6f + i) + .10f * wm.mid);
		x0[k] = drop[i].x, y0[k] = drop[i].y, r2[k] = r * r + .01f;
		tint[k] = drop[i].c;
	}
	const uint32_t *ink = inks[wm.sky];
	float comb = 4 + 16 * wm.wind + 7 * wm.high, t = fx.t * .05f;
	static uint32_t raw[FH][FW + 8];
	CREW(4) for (int y = 0; y < rows; y++) {
		v4f row = {y, y, y, y};
		for (int x = 0; x < FW; x += 4) {
			v4f X = {x, x + 1, x + 2, x + 3}, Y = row;
			X += v_sin(Y * .009f + t) * comb + v_sin(Y * .021f - t * 2) * comb * .22f;
			Y += v_sin(X * .007f - t) * comb * .8f + v_sin(X * .017f + t * 1.6f) * comb * .2f;
			v4i done = {0};
			v4f ring = {0}, who = {-1, -1, -1, -1};
			for (int k = 0; k < MB_N; k++) {
				v4f dx = X - x0[k], dy = Y - y0[k], d2 = dx * dx + dy * dy + .5f;
				v4i inside = (d2 < r2[k]) & ~done;
				v4f q = d2 / r2[k], kk = {k, k, k, k};
				ring = (v4f)(((v4i)ring & ~inside) | ((v4i)q & inside));
				who = (v4f)(((v4i)who & ~inside) | ((v4i)kk & inside));
				done |= inside;
				if (done[0] & done[1] & done[2] & done[3])
					break;
				v4f s = 1 - r2[k] / d2, keep = __builtin_convertvector((v4i)(s > 0) & 1, v4f);
				s = v_sqrt(s * keep);
				v4f nx = x0[k] + dx * s, ny = y0[k] + dy * s;
				X = (v4f)(((v4i)X & done) | ((v4i)nx & ~done));
				Y = (v4f)(((v4i)Y & done) | ((v4i)ny & ~done));
			}
			for (int i = 0; i < 4; i++) { /* a drop is four rings of ink; what no drop covers is striped by the comb */
				int w = who[i], band = w >= 0 ? tint[w] * 2 + (int)(ring[i] * 4) : (int)((X[i] + Y[i] * .4f + 900) / 26);
				raw[y][x + i] = ink[band % 5];
			}
		}
	}
	CREW(16) for (int y = 0; y < rows; y++) { /* ink bleeds a little into wet paper, which also rounds the edges */
		const uint32_t *c = raw[y], *up = raw[LV_MAX(y - 1, 0)], *low = raw[LV_MIN(y + 1, rows - 1)];
		for (int x = 0; x < FW; x++)
			wm_c[y][x] = wm_avg(wm_avg(wm_avg(c[LV_MAX(x - 1, 0)], c[LV_MIN(x + 1, FW - 1)]), wm_avg(up[x], low[x])), c[x]);
	}
	wm_blit_rgb(rows);
	CREW(16) for (int y = 0; y < rows * 2; y++) /* paper, where wax kept the ink away */
		fx_row(0, y, PW, wm.sky == SK_SNOW ? 0xffffff : 0xfbf3e1, wm_in[y], 257, false);
}
static void marble_layout(void)
{
	wm_foot("InstrumentSerif-Regular", 37, 0x1d1c26, 415);
}

/* ==== UPDRAFT: the air above the time, made visible as in a wind tunnel. Sound is warm, rain falls through it. === */
static uint32_t updraft_air(enum wm_sky k, bool dark)
{
	static const uint32_t c[SK_N] = {0xd6cbb4, 0x12151f, 0x9da6ab, 0x15323d, 0x1f1833, 0xcbdae6, 0xb8bab0, 0x9fc0ae};
	return dark ? fx_mix(c[k], 0x0d1016, k == SK_RAIN || k == SK_STORM ? .4f : .85f) : c[k];
}
static bool updraft_light(void) /* light numerals on dark air */
{
	return fx.dark_sky || fx.kind == WK_RAIN || fx.kind == WK_STORM;
}
static void updraft_paint(uint32_t *out, const struct sky_job *j)
{
	wm_flat(out, updraft_air(wm_job_sky(j), j->dark_sky), .02f);
}
static void updraft_step(void)
{
	static uint32_t out[1024];
	static int look = -999;
	static float wave[4], wx[4], wy[4];
	static unsigned beats;
	wm_begin();
	wm_noise();
	bool fresh = wm_time((struct wm_type){"Bold", st(276, 190), st(172, 116), st(54, 40), st(388, 188), 400, 0});
	wm_sense();
	(void)fresh;
	int rows = st(FH, 100), want = (int)(fx.celsius / 2) * 2 + fx.dark_sky + 500 * wm.sky;
	if (look != want) {
		uint32_t base = updraft_air(wm.sky, fx.dark_sky), warm = temp_color(fx.celsius + 9), cold = temp_color(fx.celsius - 14);
		look = want;
		wm_lut(out, (struct stop[]){{0, fx_mix(cold, 0x000000, .55f)}, {.25f, fx_mix(base, cold, .55f)}, {.44f, fx_mix(base, 0x000000, .12f)}, {.5f, base},
					    {.56f, fx_mix(base, 0xffffff, .12f)}, {.76f, fx_mix(base, warm, .8f)}, {1, 0xfffdf4}}, 7);
	}
	float(*from)[FW + 8] = wm_v[0], (*to)[FW + 8] = wm_v[1];
	if (wm.enter)
		memset(wm_v, 0, sizeof wm_v);
	for (int turn = wm.enter ? 220 : fx.dt > 0 ? 2 : 0; turn > 0; turn--) {
		float t = fx.t * 60 + turn, lean = wm.wx * wm.wind * 1.5f;
		CREW(16) for (int y = 0; y < rows; y++) {
			int below = y + 1;
			for (int bx = 0; bx < FW; bx += 8) {
				float n = wm_cloud(bx * .30f + t * .15f, y * .55f + t * .8f) - .5f, s = -(lean + n * 2.6f);
				int i = floorf(s);
				float u = s - i, cool = .993f - .008f * wm.wet;
				for (int x = bx; x < bx + 8; x++) {
					int X = LV_MIN(LV_MAX(x + i, 1), FW - 3);
					const float *h = &from[below][X];
					to[y][x] = below < rows ? (.86f * mixf(h[0], h[1], u) + .07f * (h[-1] + h[2])) * cool : 0;
				}
			}
		}
		CREW(16) for (int y = 0; y < rows; y++) /* the time is warm, more so where its pitch is loud */
			for (int x = 0; x < FW; x += 2) {
				const uint8_t *m = &wm_in[y * 2][x * 2];
				if (!(m[0] | m[2]))
					continue;
				float q = x / (float)FW, heat = wm_cloud(x * 1.6f + 90, t * .9f + y * .3f), loud = mixf(.75f, .2f + 1.2f * me_spec(q) + .4f * wm.kick, wm.live);
				heat = heat * heat * 1.9f * loud;
				if (m[0])
					to[y][x] = fmaxf(to[y][x], heat);
				if (m[2])
					to[y][x + 1] = fmaxf(to[y][x + 1], heat);
			}
		if (wm.wet + wm.white > 0) /* cold things fall */
			for (int k = 0; k < (wm.white ? 30 : 24); k++) {
				float v = wm.white ? .5f : 3.4f + 2 * h2(k, 2), y = fmodf(h2(k, 1) * 700 + t * v, rows + 40) - 20;
				int x = (int)(h2(k, (int)((h2(k, 1) * 700 + t * v) / (rows + 40)) + 7) * FW + (y - 120) * lean * .3f + 4000) % FW;
				for (int i = 0; i < (wm.white ? 3 : 9); i++)
					if (y - i >= 0 && y - i < rows && x < FW - 2)
						to[(int)y - i][x] -= wm.white ? .16f : .10f, to[(int)y - i][x + 1] -= wm.white ? .16f : .06f;
			}
		float(*swap)[FW + 8] = from;
		from = to;
		to = swap;
	}
	if (from != wm_v[0])
		memcpy(wm_v[0], from, sizeof wm_v[0]);
	if (snd.beats != beats) { /* a beat is a shock wave */
		int k = (beats = snd.beats) % 4;
		wave[k] = wm.live > .2f ? 1 : 0;
		wx[k] = FW * (.15f + .7f * h2(beats, 8));
		wy[k] = rows * .55f;
	}
	const float(*h)[FW + 8] = wm_v[0];
	float r[4], a[4];
	for (int k = 0; k < 4; k++) {
		wave[k] += fx.dt * 420 * (wave[k] > 0);
		r[k] = wave[k];
		a[k] = wave[k] > 0 ? 170 * expf(-wave[k] / 130) : 0;
	}
	CREW(16) for (int y = 0; y < rows; y++)
		for (int x = 0; x < FW; x++) {
			float g = (h[y][LV_MIN(x + 1, FW - 1)] - h[y][LV_MAX(x - 1, 0)]) * 1500 + (h[LV_MIN(y + 1, rows - 1)][x] - h[LV_MAX(y - 1, 0)][x]) * 700;
			for (int k = 0; k < 4; k++)
				if (a[k] > 3) {
					float dx = x - wx[k], dy = y - wy[k], far = dx * dx + dy * dy, near = (far - r[k] * r[k]) / (2 * r[k] + 8);
					if (near > -7 && near < 7)
						g += a[k] * (dx + dy) / (r[k] + 6) * (1 - fabsf(near) / 7);
				}
			int v = 512 + g + 330 * fminf(wm.bolt, 1);
			wm_f[y][x] = LV_MIN(LV_MAX(v, 0), 1023);
		}
	wm_blit(rows, out, NULL);
	uint32_t type = updraft_light() ? 0xeef3ef : 0x12181b;
	wm_numerals(WM_GLOW, 0, rows * 2, type, fx_mix(type, temp_color(fx.celsius + 4), .65f));
}
static void updraft_layout(void)
{
	wm_corners("SemiBold", 27, updraft_light() ? 0xe6ece9 : 0x12181b, 26, 424);
}

/* ==== TURING: two chemicals that eat each other. Spots, stripes or coral: the weather decides which. ============ */
#define TU_W 200
#define TU_H 120
static float tu_u[2][TU_H + 2][TU_W + 8] __attribute__((aligned(16))), tu_v[2][TU_H + 2][TU_W + 8] __attribute__((aligned(16)));
static void turing_step(void)
{
	static const struct {
		float feed, kill;
		uint32_t c[5]; /* ground, edge, body, core, the time */
	} rule[SK_N] = {
	    {.0545f, .0620f, {0x12324a, 0xe0572f, 0xff9d3c, 0xffd98a, 0xfff6e3}}, {.0545f, .0620f, {0x090b1c, 0x3d3aa0, 0x7d7be0, 0xe6d6a0, 0xf6f1e2}},
	    {.0390f, .0580f, {0x22272c, 0x566470, 0x93a1a9, 0xd3d3cb, 0xffffff}}, {.0367f, .0649f, {0x061a22, 0x146c80, 0x35b6bd, 0xb9f3ee, 0xf2ffff}},
	    {.0260f, .0530f, {0x0e0718, 0x5524b8, 0xa04dff, 0xeaff6a, 0xfbfff0}}, {.0300f, .0620f, {0x24405c, 0x6f9fc8, 0xbcd9ee, 0xffffff, 0xffffff}},
	    {.0460f, .0594f, {0x4a5250, 0x7c8580, 0xa9aea6, 0xd0cfc4, 0xfffdf4}}, {.0460f, .0630f, {0x052420, 0x178a6b, 0x63cf8f, 0xe8f7a8, 0xfbfff0}}};
	static uint32_t out[1024];
	static uint8_t solid[TU_H + 2][TU_W + 8];
	static int page, warm;
	static unsigned beats;
	wm_begin();
	const uint32_t *c = rule[wm.sky].c;
	bool fresh = wm_time((struct wm_type){"ExtraBold", st(276, 190), st(172, 116), st(56, 40), st(318, 176), 400, 0});
	wm_sense();
	int rows = (int)st(TU_H, 50) & ~1;
	if (fresh)
		for (int y = 0; y < rows; y++)
			for (int x = 0; x < TU_W; x++)
				solid[y + 1][x + 4] = wm_in[y * 4 + 2][x * 4 + 2] >= 90 || (!fx.ring && y >= 103); /* the last rows are for writing */
	if (wm.enter) {
		warm = fx.still ? 900 : 700;
		for (int y = 0; y < TU_H + 2; y++)
			for (int x = 0; x < TU_W + 8; x++) {
				bool seed = h2(x / 5, y / 5) < .24f;
				tu_u[0][y][x] = tu_u[1][y][x] = seed ? .5f : 1;
				tu_v[0][y][x] = tu_v[1][y][x] = seed ? .25f + .1f * h2(x, y) : 0;
			}
	}
	int turns = fx.dt <= 0 && !wm.enter ? 0 : warm > 0 ? (fx.still || wm.enter ? 260 : 44) : 6 + 5 * wm.live;
	if (fx.still && warm > 0)
		turns = warm;
	warm = LV_MAX(warm - turns, 0);
	float feed = rule[wm.sky].feed + .004f * wm.bass, kill = rule[wm.sky].kill;
	for (; turns > 0; turns--) {
		float(*u)[TU_W + 8] = tu_u[page], (*v)[TU_W + 8] = tu_v[page];
		page ^= 1;
		float(*nu)[TU_W + 8] = tu_u[page], (*nv)[TU_W + 8] = tu_v[page];
		CREW(40) for (int y = 1; y <= rows; y++)
			for (int x = 4; x < TU_W + 4; x += 4) {
#define LAP(a) (.2f * (*(v4f *)&a[y - 1][x] + *(v4f *)&a[y + 1][x] + *(v4f *)&a[y][x - 1] + *(v4f *)&a[y][x + 1]) + \
		.05f * (*(v4f *)&a[y - 1][x - 1] + *(v4f *)&a[y - 1][x + 1] + *(v4f *)&a[y + 1][x - 1] + *(v4f *)&a[y + 1][x + 1]) - a4)
				v4f a4 = *(v4f *)&u[y][x], U = a4, lu = LAP(u);
				a4 = *(v4f *)&v[y][x];
				v4f V = a4, lv = LAP(v), eat = U * V * V;
#undef LAP
				*(v4f *)&nu[y][x] = U + lu - eat + feed * (1 - U);
				*(v4f *)&nv[y][x] = V + .5f * lv + eat - (feed + kill) * V;
				uint32_t s;
				memcpy(&s, &solid[y][x], 4);
				if (s) /* nothing grows inside the time */
					for (int i = 0; i < 4; i++)
						if (solid[y][x + i])
							nv[y][x + i] = 0, nu[y][x + i] = .75f;
			}
		for (int y = 1; y <= rows; y++) /* the picture goes on at the other side */
			for (int i = 0; i < 4; i++) {
				nu[y][i] = nu[y][TU_W + i], nu[y][TU_W + 4 + i] = nu[y][4 + i];
				nv[y][i] = nv[y][TU_W + i], nv[y][TU_W + 4 + i] = nv[y][4 + i];
			}
		memcpy(nu[0], nu[rows], sizeof nu[0]), memcpy(nv[0], nv[rows], sizeof nv[0]);
		memcpy(nu[rows + 1], nu[1], sizeof nu[0]), memcpy(nv[rows + 1], nv[1], sizeof nv[0]);
	}
	if (snd.beats != beats || (wm.live < .3f && h2(fx.t * 30, 3) < .02f)) { /* a beat scatters new cells */
		beats = snd.beats;
		for (int k = 0; k < 5 && fx.dt > 0; k++) {
			int x = 6 + h2(beats * 7 + k, fx.t) * (TU_W - 8), y = 2 + h2(beats * 5 + k, fx.t + 3) * (rows - 5);
			for (int j = 0; j < 4; j++)
				for (int i = 0; i < 4; i++)
					tu_v[page][y + j][x + i] = .5f, tu_u[page][y + j][x + i] = .25f;
		}
	}
	/* the sound swells every shape at once */
	float cut = .150f - .055f * wm.bass - .025f * wm.kick;
	uint32_t body = fx_mix(c[2], temp_color(fx.celsius), .18f);
	for (int i = 0; i < 1024; i++) {
		float v = i / 1023.f * .45f, a = smooth(cut - .018f, cut + .006f, v), b = smooth(cut + .015f, cut + .045f, v), d = smooth(cut + .08f, cut + .19f, v);
		out[i] = fx_mix(fx_mix(fx_mix(c[0], c[1], a), body, b), c[3], d * (.55f + .45f * wm.mid + wm.bolt));
	}
	const float(*v)[TU_W + 8] = tu_v[page];
	CREW(16) for (int y = 0; y < rows * 2; y++) {
		float q = (y & 1) * .5f;
		const float *a = v[y / 2 + 1], *b = v[y / 2 + 2];
		for (int x = 0; x < TU_W; x++) {
			float l = mixf(a[x + 4], b[x + 4], q), r = mixf(a[x + 5], b[x + 5], q);
			wm_f[y][x * 2] = fminf(l * (1023 / .45f), 1023);
			wm_f[y][x * 2 + 1] = fminf((l + r) * (511 / .45f), 1023);
		}
	}
	wm_blit(rows * 2, out, NULL);
	wm_numerals(WM_RINGS, 0, rows * 4, c[4], fx_mix(c[4], c[1], .60f));
}
static void turing_layout(void)
{
	wm_foot("Bold", 28, 0xffffff, 416);
}

/* ==== DRIFT: a wind map. A thousand threads of air run with the real wind and part around the time. ============== */
#define DR_N 1700
#define DR_H 400
static void drift_paint(uint32_t *out, const struct sky_job *j)
{
	me_dark(out, 0x060a12, 0x060a12);
}
static void drift_step(void)
{
	static struct {
		float x, y, age, life;
	} p[DR_N];
	static uint32_t lut[256];
	static int look = -1;
	wm_begin();
	wm_time((struct wm_type){"SemiBold", st(272, 188), st(170, 116), st(54, 40), st(300, 178), 400, 0});
	wm_move(4, 0);
	wm_distance(60);
	uint8_t(*glow)[PW] = wm_b[0];
	int rows = st(DR_H, 200), want = wm.sky * 100 + (int)(fx.celsius / 2);
	if (look != want) {
		uint32_t c = temp_color(fx.celsius), cool = fx.celsius > 15 ? fx_mix(0xb0216b, c, clampf((fx.celsius - 24) / 30, 0, .4f)) : 0x2448d8;
		if (wm.sky != SK_DAY) {
			static const uint32_t deep[SK_N] = {0, 0x3a45b0, 0x53657d, 0x0f4f8f, 0x3a2a9c, 0x2448d8, 0x59676b, 0x0c7a5c};
			c = wm_tint(), cool = deep[wm.sky];
		}
		look = want;
		me_palette(lut, (struct stop[]){{0, 0x060a12}, {.22f, fx_mix(0x060a12, cool, .6f)}, {.42f, cool}, {.72f, c}, {1, fx_mix(c, 0xffffff, .75f)}}, 5);
	}
	if (wm.enter) {
		memset(wm_b[0], 0, sizeof wm_b[0]);
		for (int i = 0; i < DR_N; i++)
			p[i].life = 0, p[i].age = 1;
	}
	float speed = 48 + 190 * wm.wind + 70 * wm.wet, wx = wm.wx, wy = wm.wy * .7f;
	if (wm.wet > 0 || wm.white > 0) /* what falls pulls the air along */
		wx = mixf(wx, .25f * wm.wx, .5f), wy = mixf(wy, 1, wm.wet > 0 ? .75f : .5f);
	for (int turn = wm.enter ? 70 : fx.dt > 0 ? 1 : 0; turn > 0; turn--) {
		float dt = wm.enter ? .035f : fminf(fx.dt, .07f), t = fx.t * .10f;
		typedef uint8_t u16 __attribute__((vector_size(16), aligned(1), may_alias));
		CREW(40) for (int y = 0; y < rows; y++)
			for (int x = 0; x < PW; x += 16) {
				u16 *v = (u16 *)&glow[y][x];
				*v -= (*v >> 4) + ((u16)(*v > 0) & 1);
			}
		for (int i = 0; i < DR_N; i++) {
			float q = p[i].x / PW, loud = mixf(.35f, .15f + 1.1f * me_spec(q), wm.live);
			if ((p[i].age += dt) > p[i].life || p[i].x < 0 || p[i].y < 0 || p[i].x >= PW - 1 || p[i].y >= rows - 1) {
				p[i].x = wx_rnd() * (PW - 2);
				p[i].y = wx_rnd() * (rows - 2);
				p[i].life = 1.2f + 2.6f * wx_rnd();
				p[i].age = 0;
				if (wm_far[(int)p[i].y][(int)p[i].x] > -2)
					p[i].life = 0;
				continue;
			}
			float a = (vnoise(p[i].x * .0065f + t, p[i].y * .008f - t) - .5f) * (5.5f - 2.5f * wm.wind) + (vnoise(p[i].x * .02f, p[i].y * .02f + t * 3) - .5f) * 3.5f * wm.high,
			      ca = cosf(a), sa = sinf(a), go = speed * (.55f + loud + .9f * wm.kick), vx = (wx * ca - wy * sa) * go, vy = (wx * sa + wy * ca) * go;
			int X = LV_MIN(LV_MAX((int)p[i].x, 1), PW - 2), Y = LV_MIN(LV_MAX((int)p[i].y, 1), FE_H - 2);
			float far = wm_far[Y][X];
			if (far > -34) { /* slide along the outline instead of through it */
				float nx = wm_far[Y][X + 1] - wm_far[Y][X - 1], ny = wm_far[Y + 1][X] - wm_far[Y - 1][X], n = hypotf(nx, ny) + 1e-3f;
				nx /= n, ny /= n;
				float into = vx * nx + vy * ny, near = 1 - clampf(-far / 34, 0, 1);
				if (into > 0)
					vx -= nx * into * near * 1.15f, vy -= ny * into * near * 1.15f;
				if (far > -3)
					vx -= nx * 60, vy -= ny * 60;
			}
			float nx = p[i].x + vx * dt, ny = p[i].y + vy * dt, n = fmaxf(fmaxf(fabsf(nx - p[i].x), fabsf(ny - p[i].y)), 1);
			int lit = clampf(hypotf(vx, vy) / (speed * 1.25f), .42f, 1) * 245 * fminf(p[i].age * 4, 1);
			for (float s = 0; s < n; s++) {
				int x = mixf(p[i].x, nx, s / n), y = mixf(p[i].y, ny, s / n);
				if ((unsigned)x < PW - 1 && (unsigned)y < (unsigned)rows - 1) {
					glow[y][x] = LV_MAX(glow[y][x], lit);
					glow[y][x + 1] = LV_MAX(glow[y][x + 1], lit * 5 / 8);
					glow[y + 1][x] = LV_MAX(glow[y + 1][x], lit * 5 / 8);
				}
			}
			p[i].x = nx, p[i].y = ny;
		}
	}
	CREW(16) for (int y = 0; y < rows; y++) {
		for (int x = 0; x < PW; x += 4) {
			uint32_t g;
			memcpy(&g, &glow[y][x], 4);
			if (g)
				wm_store(x, y, (v4u){lut[g & 255], lut[g >> 8 & 255], lut[g >> 16 & 255], lut[g >> 24]});
		}
	}
	fx_mark(0, 0, PW - 1, rows - 1);
	wm_numerals(WM_GLOW, 0, rows, 0xf7fafc, fx_mix(0xffffff, temp_color(fx.celsius), .50f));
}
static void drift_layout(void)
{
	if (!info_auto) {
		wm_foot("SemiBold", 28, 0xe8eef6, 410);
		return;
	}
	static const char *const from[] = {"N", "NE", "E", "SE", "S", "SW", "W", "NW"};
	char s[140];
	lv_obj_t *p = wm_strip(410, 60);
	wm_label(p, "SemiBold", 28, 0xe8eef6, wm_date(), LV_ALIGN_LEFT_MID, 26, 0, 0);
	snprintf(s, sizeof s, "%s", wm_weather());
	if (wx_now.ok && !song_on())
		snprintf(s, sizeof s, *temp_unit == 'F' ? "%s  %s %d mph" : "%s  %s %d km/h", wm_weather(), from[(wx_now.wind_dir + 22) / 45 % 8],
			 *temp_unit == 'F' ? (int)lroundf(wx_now.wind * .6214f) : wx_now.wind);
	wm_label(p, "SemiBold", 28, 0xe8eef6, s, LV_ALIGN_CENTER, song_on() ? -92 : -18, 0, song_on() ? 266 : 380);
	wm_next(p, "SemiBold", 28, 0xe8eef6, LV_ALIGN_RIGHT_MID, -26, 0, song_on() ? 330 : 250);
}
