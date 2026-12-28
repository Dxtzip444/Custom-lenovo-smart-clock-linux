/*
 * The wild versions, first part: Mosh, Smear, Loop, Tracer, Carrier, Echo, Aurora, Riso.
 *
 * They take the song apart (ears.h) and give every part of the picture its own part of the sound. Hits may break the
 * time itself. It always finds back together before the next one, so it can be read at any moment between two beats.
 */
#pragma once
typedef float v4fu __attribute__((vector_size(16), aligned(4)));
/* ---- Shared ------------------------------------------------------------------------------- */
static uint32_t wheel[256];
__attribute__((constructor)) static void wheel_ready(void) /* before several cores ask for it at once */
{
	static const struct stop s[] = {{0, 0xff2e63}, {.16f, 0xff7a1a}, {.32f, 0xffd23f}, {.50f, 0x2ff3a0}, {.66f, 0x19c8ff}, {.83f, 0x7a4dff}, {1, 0xff2e63}};
	me_palette(wheel, s, 7);
}
static uint32_t tint(float h) /* around the circle of neon colors */
{
	return wheel[(int)((h - floorf(h)) * 256) & 255];
}
static inline void put4(int x, int y, v4u c)
{
	v4u open = fx_open4(x, y), *p = (v4u *)&wx_work[y * PW + x];
	*p = (*p & ~open) | ((c | 0xff000000u) & open);
}
static inline uint32_t dim(uint32_t c, float k)
{
	return fx_mix(0, c, k);
}
/* Across the screen: low in the middle, high at the edges, the left channel to the left. Read by many faces. */
static float ear_wide(float x)
{
	return ear_side(fabsf(x - 400) / 400, x >= 400);
}
static uint16_t rad4[PH][PW / 4]; /* distance from the middle of the time, for each group of four */
static void rad_ready(void)
{
	static float cy;
	float want = st(200, 110);
	if (cy == want)
		return;
	cy = want;
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW / 4; x++)
			rad4[y][x] = hypotf(x * 4 + 1.5f - 400, y - cy);
}
static unsigned hits(void) /* changes with every kick and snare, slowly in silence */
{
	return snd.live > .3f ? ear.kicks * 7 + ear.snares * 3 : 5000 + (int)(fx.t / 4);
}
static void wild_dark(uint32_t *out, const struct sky_job *j)
{
	me_dark(out, 0x040407, 0x040407);
}

/* ==== MOSH: every row of blocks slides as far as its band is loud, each side by its own channel. The kick blows ====
 * the blocks outwards and drops the key frame: pieces of the time itself are carried off. The snare grinds them. */
static void mosh2_step(void)
{
	static struct gl_time g;
	static int page;
	static float shove[2][25];
	gl_time(&g, (struct type){"Black", st(286, 198), st(174, 120), st(64, 44), st(302, 178)});
	if (fx.clock < .1 || fx.still) {
		memset(mo_film, 0, sizeof mo_film);
		memset(mo_lit, 0, sizeof mo_lit);
	}
	const uint32_t(*from)[PW] = mo_film[page];
	page ^= 1;
	uint32_t(*to)[PW] = mo_film[page];
	int rows = st(MO_H, 192) / 16;
	float live = snd.live, kick = ear.kick * live, snare = ear.snare * live, epoch = hits() % 4096, blast = 34 * kick * kick + 46 * ear.drop * kick, spin = (ear.kicks & 1 ? 1 : -1) * (5 * ear.mids + 16 * snare);
	for (int r = 0; r < rows; r++)
		for (int s = 0; s < 2; s++) {
			float v = ear_side(1 - (r + .5f) / rows, s), want = 2 + 26 * v * v;
			shove[s][r] += (want - shove[s][r]) * (want > shove[s][r] ? .8f : .25f);
		}
	uint32_t flood = tint(ear.hue);
	CREW(1) for (int by = 0; by < rows; by++)
		for (int bx = 0; bx < PW / 16; bx++) {
			float ux = (bx - 24.5f) / 25, uy = (by - rows / 2.f + .5f) / (rows / 2.f), len = hypotf(ux, uy) + .15f;
			float n = vnoise(bx * .16f + epoch * 3.7f, by * .22f + epoch), gate = smooth(.30f, .60f, n), turn = 12 * vnoise(bx * .07f + 9, by * .12f + epoch * 1.3f);
			float fx_ = (ux > 0 ? 1 : -1) * shove[bx >= 25][by] * smooth(.2f, .7f, h2(by, (int)epoch + bx / 7)) + ux / len * blast * gate - uy * spin + cosf(turn) * 3,
			      fy = uy / len * blast * gate * .7f + ux * spin * .8f + sinf(turn) * 3 - 5 * ear.high;
			int mx = lroundf(fx_), my = lroundf(fy), x = bx * 16, y = by * 16, sx = LV_MIN(LV_MAX(x - mx, 0), PW - 16), sy = LV_MIN(LV_MAX(y - my, 0), rows * 16 - 16);
			uint8_t any = mo_lit[!page][sy / 16][sx / 16] | mo_lit[!page][sy / 16][(sx + 15) / 16] | mo_lit[!page][(sy + 15) / 16][sx / 16] | mo_lit[!page][(sy + 15) / 16][(sx + 15) / 16];
			if (any) {
				v16 sum = {0};
				bool ground = snare > .35f && h2(bx + (int)epoch, by * 3) < .4f * snare; /* a block that lost its detail */
				for (int j = 0; j < 16; j++)
					for (int i = 0; i < 16; i += 4) {
						v16 v = ground ? (v16)fx_v4(from[sy + (j & 8) + 4][sx + (i & 8) + 4]) : *(const v16 *)&from[sy + j][sx + i];
						v -= v >> 5;
						v = (v16)(v > 1) & (v - 1);
						*(v16 *)&to[y + j][x + i] = v;
						sum |= v;
					}
				v4u q = (v4u)sum & 0xffffff;
				any = (q[0] | q[1] | q[2] | q[3]) != 0;
			} else if (mo_lit[page][by][bx])
				for (int j = 0; j < 16; j++)
					memset(&to[y + j][x], 0, 64);
			/* the time soaks in, lit by the band above it. On a kick some of it leaves in white. */
			float loud = .45f + .75f * ear_wide(x + 8);
			bool white = kick > .55f && h2(bx * 3, by * 5 + (int)epoch) < .22f + .3f * ear.drop;
			uint32_t c = white ? 0xffffff : dim(fx_mix(flood, tint(ear.hue + .10f + fabsf(ux) * .62f), .8f), fminf(loud, 1));
			v4u ink = fx_v4(c);
			for (int j = 0; j < 16; j++) {
				const uint8_t *m = g.mask[y + j] + GL_PAD + x;
				uint64_t two[2];
				memcpy(two, m, 16);
				if (!(two[0] | two[1]))
					continue;
				any = 1;
				for (int i = 0; i < 16; i += 4) {
					v4u a = {m[i], m[i + 1], m[i + 2], m[i + 3]}, k = 256 - a, *p = (v4u *)&to[y + j][x + i], v = *p;
					*p = ((((v & 0xff00ff) * k + (ink & 0xff00ff) * a) >> 8) & 0xff00ff) | ((((v & 0xff00) * k + (ink & 0xff00) * a) >> 8) & 0xff00);
				}
			}
			mo_lit[page][by][bx] = any;
			if (any)
				for (int j = 0; j < 16; j++)
					for (int i = 0; i < 16; i += 4)
						if (!fx_shut4(x + i, y + j)) {
							v4u *p = (v4u *)&wx_work[(y + j) * PW + x + i];
							*p = fx_sum4(*p, *(v4u *)&to[y + j][x + i] & fx_open4(x + i, y + j));
						}
			/* the time, block by block. A hit sends some of them the wrong way, and a few are missing. */
			float hurt = fmaxf(kick * kick * kick, .7f * snare * snare * snare), luck = h2(bx / 2 + 50, by + (int)epoch * 5);
			int ox = 0, oy = 0, split = lroundf(live * (7 * snare * snare + 5 * kick * kick)), room = GL_PAD - split;
			if (hurt > .02f && luck < .30f + .3f * ear.drop) {
				ox = lroundf(clampf((h2(by, (int)epoch + bx / 3) - .5f) * 190 * hurt, -LV_MIN(room, 90), LV_MIN(room, 90)));
				oy = lroundf((h2(bx / 3, (int)epoch + 7) - .5f) * 70 * hurt);
			}
			if (hurt > .35f && luck > .94f)
				continue;
			for (int j = 0; j < 16; j++) {
				int my_ = y + j - oy;
				if ((unsigned)my_ >= PH)
					continue;
				const uint8_t *m = g.mask[my_] + GL_PAD + x - ox;
				uint64_t two[2];
				memcpy(two, m, 16);
				if (!split) {
					if (two[0] | two[1])
						fx_row(x, y + j, 16, 0xfafaff, m, 257, false);
				} else {
					fx_row(x, y + j, 16, 0xff0020, m + split, 257, true);
					fx_row(x, y + j, 16, 0x00ff20, m, 257, true);
					fx_row(x, y + j, 16, 0x0010ff, m - split, 257, true);
				}
			}
		}
	for (int i = 0; i < 26 * ear.hat * live; i++) { /* the hats: bits that flip */
		int q = ear.hats * 31 + i, x = (int)(h2(q, 1) * 50) * 16, y = (int)(h2(q, 2) * rows * 2) * 8;
		fx_rect(x, y, 16 << (int)(h2(q, 3) * 3), 2 + 4 * h2(q, 4), h2(q, 5) < .3f ? 0xffffff : tint(ear.hue + h2(q, 6)), .9f * ear.hat);
	}
	fx_mark(0, 0, PW - 1, rows * 16 - 1);
}

/* ==== SMEAR: sorted pixels, four ways. Left and right run as far as that channel is loud at their pitch; the ====
 * bass melts the time downwards, the snare throws it up. */
static void smear2_step(void)
{
	enum { W = PW / 4 };
	static struct gl_time g;
	static uint8_t on[SM_ROWS][W], heat[SM_ROWS][W];
	static float len[2][SM_ROWS], drip[2][W];
	int rows = st(SM_ROWS, 64);
	if (gl_time(&g, (struct type){"Black", st(276, 192), st(168, 116), st(62, 43), st(288, 172)}))
		for (int r = 0; r < SM_ROWS; r++)
			for (int c = 0; c < W; c++)
				on[r][c] = g.mask[r * 3 + 1][GL_PAD + c * 4 + 2] >= 128;
	uint32_t lut[256];
	float h = ear.hue;
	const struct stop s[] = {{0, 0x040407}, {.10f, fx_mix(0x040407, tint(h + .72f), .45f)}, {.30f, tint(h + .82f)}, {.55f, tint(h)}, {.76f, fx_mix(0x3a0f6e, tint(h + .80f), .55f)}, {.92f, 0x2a0d55}};
	me_palette(lut, s, 6);
	float live = snd.live, kick = ear.kick * live, snare = ear.snare * live;
	unsigned epoch = hits();
	/* as long as they should be at once, when there is no next frame or was none before */
	bool fresh = fx.still || !drip[0][0];
	float up = fminf(fx.dt * 26, 1), down = fminf(fx.dt * 4.5f, 1);
	for (int c = 0; c < W; c++) {
		float luck = h2(c / 2, epoch), fine = h2(c, 7), v = ear_wide(c * 4 + 2),
		      want[2] = {2 + (6 + 95 * v * v + 80 * kick * kick) * luck * luck * (.3f + fine), 2 + (3 + 45 * v * v + 95 * snare * snare) * (1 - luck) * (1 - luck) * (.3f + fine)};
		for (int k = 0; k < 2; k++)
			drip[k][c] += (want[k] - drip[k][c]) * (fresh ? 1 : want[k] > drip[k][c] ? up : down);
	}
	memset(heat, 0, sizeof heat);
	int carry[W] = {0};
	for (int r = 0; r < rows; r++)
		for (int c = 0; c < W; c++) {
			carry[c] = on[r][c] ? 215 : LV_MAX(carry[c] - (int)(215 / drip[0][c]) - 1, 0);
			heat[r][c] = carry[c];
		}
	memset(carry, 0, sizeof carry);
	for (int r = rows - 1; r >= 0; r--)
		for (int c = 0; c < W; c++) {
			carry[c] = on[r][c] ? 215 : LV_MAX(carry[c] - (int)(215 / drip[1][c]) - 1, 0);
			heat[r][c] = LV_MAX(heat[r][c], carry[c]);
		}
	for (int r = 0; r < rows; r++) {
		float q = 1 - (r + .5f) / rows;
		int group = r / (2 + (int)(5 * h2(r / 9, 3))), slice = r / 6, dx = 0;
		float torn = h2(slice, epoch + 5);
		if (torn < .42f)
			dx = lroundf(clampf((h2(slice, epoch + 6) - .5f) * (46 * kick * kick * kick + 26 * snare * snare * snare), -GL_PAD / 4, GL_PAD / 4)) * 4;
		for (int k = 0; k < 2; k++) {
			float luck = h2(group * 2 + k, epoch + 9), fine = h2(r * 2 + k, 11), v = ear_side(.03f + .94f * q, k), want = 3 + 210 * powf(v, 1.7f) * (.04f + luck * luck * luck) * (.15f + .85f * fine);
			len[k][r] += (want - len[k][r]) * (fx.still || !len[k][r] ? 1 : want > len[k][r] ? up : down); /* the lower rows are not there while an alarm rings */
		}
		uint8_t *H = heat[r];
		for (int side = 0; side < 2; side++) { /* to the right by the right channel, to the left by the left */
			float v = 0, fall = 232 / len[!side][r];
			for (int i = 0; i < W; i++) {
				int c = side ? W - 1 - i : i, from = c - dx / 4;
				v = (unsigned)from < W && on[r][from] ? 232 : fmaxf(v - fall, 0);
				H[c] = LV_MAX(H[c], (uint8_t)v);
			}
		}
		for (int j = 0; j < 3; j++) {
			int y = r * 3 + j;
			for (int c = 0; c < W; c++)
				if (H[c] > 6 && !fx_shut4(c * 4, y))
					put4(c * 4, y, fx_v4(lut[H[c]]));
			/* a torn slice glows instead of being white */
			float a = torn < .42f ? 1 - .80f * fmaxf(kick * kick * kick, snare * snare * snare) : 1;
			gl_row(&g, y, dx, 0, a);
		}
	}
	fx_mark(0, 0, PW - 1, rows * 3 - 1);
}

/* ==== LOOP: video feedback. The digits are inked by the spectrum, so their trails are its history. The bass pushes ====
 * the camera in, kicks turn it, the waveform bends its lines, and in a break the picture folds into a mirror. */
static void loop2_step(void)
{
	static struct gl_time g;
	static uint8_t film[2][LO_H + 2][LO_W + 16] __attribute__((aligned(16)));
	static int page;
	static float spin, zoom, fold, roll;
	gl_time(&g, (struct type){"Black", st(258, 184), st(157, 112), st(58, 41), st(294, 170)});
	int rows = st(LO_H, 96);
	float live = snd.live, kick = ear.kick * live, snare = ear.snare * live, t = fx.t;
	uint8_t(*from)[LO_W + 16] = film[page], (*to)[LO_W + 16] = film[page ^= 1];
	if (fx.clock < .1 || fx.still)
		memset(film, 0, sizeof film);
	float dt = fx.dt;
	spin += (mixf(.16f * sinf(t * .31f), .5f * sinf(t * .37f) + (ear.kicks & 1 ? 1 : -1) * (2.6f * kick + 1.2f * ear.low), live) - spin) * fminf(dt * 8, 1);
	zoom += (mixf(.25f, .25f + 1.5f * ear.low + 3.4f * kick - 2.6f * snare, live) - zoom) * fminf(dt * 16, 1);
	fold += (((ear.lull > .5f || ear.drop > .55f) && live > .5f) - fold) * fminf(dt * 5, 1);
	roll += dt * (.05f + .35f * ear.mids + .8f * snare) * live;
	uint32_t lut[256];
	for (int i = 0; i < 256; i++) { /* more than once around the wheel, dark where old */
		float q = i / 255.f, lit = smooth(.02f, .42f, q);
		lut[i] = fx_mix(0x040407, fx_mix(dim(tint(ear.hue + .15f + q * 1.15f - roll), .82f), 0xffffff, ear.hat * live * ((i >> 4) & 1) * .45f), lit * lit);
	}
	int ink[LO_W];
	for (int x = 0; x < LO_W; x++)
		ink[x] = 255 * clampf(mixf(.75f + .25f * sinf(t * 2.1f + x * .02f), .30f + 1.0f * ear_wide(x * 2 + 1), live), 0, 1);
	float z = expf(-dt * zoom), a = spin * dt, cx = LO_W / 2 + 60 * live * (ear.right - ear.left) + 26 * sinf(t * .43f), cy = rows / 2.f + 12 * sinf(t * .59f);
	int ux = cosf(a) * z * 65536, uy = sinf(a) * z * 65536, old = LV_MAX((int)(dt * 130), 1);
	for (int y = 0; y < rows; y++) {
		float bend = live * 5.5f * (ear.wave[1][0][(y * 5 / 2) & 511] * ear.mids + ear.wave[2][1][(y * 2) & 511] * ear.high), lift = live * 3 * ear.wave[0][0][(y * 5 / 2) & 511] * ear.low;
		int sx = (cx - cx * z * cosf(a) - (y - cy) * z * sinf(a) + bend) * 65536, sy = (cy - cx * z * sinf(a) + (y - cy) * z * cosf(a) + lift) * 65536;
		for (int x = 0; x < LO_W; x++, sx += ux, sy += uy) {
			int X = sx >> 16, Y = sy >> 16, v = 0;
			if ((unsigned)X < LO_W - 1 && (unsigned)Y < (unsigned)rows - 1) {
				const uint8_t *p = &from[Y][X], *q = p + LO_W + 16;
				int u = sx >> 8 & 255, w = sy >> 8 & 255;
				v = ((p[0] * (256 - u) + p[1] * u) * (256 - w) + (q[0] * (256 - u) + q[1] * u) * w) >> 16;
			}
			to[y][x] = v > old ? v - old : 0;
		}
		const uint8_t *m = g.mask[y * 2] + GL_PAD;
		for (int x = 0; x < LO_W; x++)
			if (m[x * 2] > 127)
				to[y][x] = ink[x];
		to[y][LO_W] = to[y][LO_W + 1] = to[y][LO_W - 1] = to[y][LO_W - 2];
	}
	int mirror = fold * 256;
	for (int y = 0; y < rows * 2; y++) {
		const uint8_t *p = to[y / 2], *q = to[LV_MIN((y + 1) / 2, rows - 1)], *p2 = to[rows - 1 - y / 2];
		int low = clampf((rows * 2 - y) / st(60, 24), 0, 1) * 256;
		for (int x = 0; x < PW; x += 4) {
			int i = x / 2, A = p[i] + q[i], B = p[i + 1] + q[i + 1], C = p[i + 2] + q[i + 2];
			if (mirror > 4) { /* the brighter of the picture and its reflections */
				int j = LO_W - 1 - i, k = LV_MAX(j - 1, 0);
				A = LV_MAX(A, (LV_MAX(p[j], p2[j]) * 2 * mirror) >> 8);
				B = LV_MAX(B, (LV_MAX(p[k], p2[k]) * 2 * mirror) >> 8);
				C = LV_MAX(C, B);
			}
			A = (A * low) >> 8, B = (B * low) >> 8, C = (C * low) >> 8;
			if ((A | B | C) > 8 && !fx_shut4(x, y))
				put4(x, y, (v4u){lut[A / 2], lut[(A + B) / 4], lut[B / 2], lut[(B + C) / 4]});
		}
		int dx = h2(y / 14, ear.snares) < .5f ? lroundf((h2(y / 14, ear.snares + 9) - .5f) * 90 * snare * snare) : 0;
		gl_row(&g, y, dx, lroundf(5 * kick * kick + 4 * snare), 1);
	}
	fx_mark(0, 0, PW - 1, rows * 2 - 1);
}

/* ==== TRACER: the song as a stream of numbers. It leaves the middle, the left channel to the left, high pitches on ====
 * top, and boxes lock on to the loudest sounds where they sit between the speakers. */
static uint8_t tr_mask[16][10][8] __attribute__((aligned(16)));
static void tracer2_step(void)
{
	static struct gl_time g;
	static uint8_t in[TR_ROWS][TR_COLS];
	static struct {
		float x, y, w, h, on;
		int band;
	} box[7];
	int rows = st(TR_ROWS, 16);
	if (!tr_mask[8][0][0])
		for (int k = 0; k < 16; k++)
			for (int j = 0; j < 10; j++)
				for (int i = 0; i < 6; i++)
					tr_mask[k][j][i] = tr_font[k] >> (14 - j / 2 * 3 - i / 2) & 1 ? 255 : 0;
	if (gl_time(&g, (struct type){"Black", st(280, 192), st(172, 116), st(66, 46), st(306, 178)}))
		for (int r = 0; r < TR_ROWS; r++)
			for (int c = 0; c < TR_COLS; c++) {
				int sum = 0;
				for (int j = 1; j < TR_H; j += 2)
					for (int i = 1; i < TR_W; i += 2)
						sum += g.mask[r * TR_H + j][GL_PAD + c * TR_W + i];
				in[r][c] = sum / 24;
			}
	float live = snd.live, kick = ear.kick * live, snare = ear.snare * live;
	unsigned epoch = hits();
	uint32_t row_tint[TR_ROWS];
	for (int r = 0; r < rows; r++)
		row_tint[r] = tint(ear.hue + .55f * (1 - r / (float)rows));
	int tick = fx.t * 14;
	for (int r = 0; r < rows; r++) {
		float q = 1 - (r + .5f) / rows;
		int slip = h2(r / 2, epoch) < .45f ? lroundf((h2(r / 2, epoch + 3) - .5f) * (26 * kick * kick * kick + 14 * snare * snare * snare)) : 0;
		for (int c = 0; c < TR_COLS; c++) {
			float back = fabsf(c - 49.5f) * 1.7f, v = ear_past(q, c >= 50, back + 1);
			v = clampf(v * 1.35f - .10f, 0, 1) * (1 - back / 130);
			int x = c * TR_W, y = r * TR_H + 1, from = c - slip, k = clampf(v * 10, 0, 9);
			if ((unsigned)from < TR_COLS && in[r][from] > 110) {
				bool flip = v > .66f + .25f * h2(c * 5, r + tick / 3); /* a loud spot turns the cell inside out */
				uint32_t paper = flip ? 0x040407 : fx_mix(0xe2e5ee, 0xffffff, h2(c * 3 + tick, r)), ink = flip ? 0xffffff : 0x040407;
				fx_rect(x, y - 1, TR_W - 1, TR_H - 1, flip ? row_tint[r] : paper, 1);
				if (!flip)
					fx_rect(x + TR_W - 1, y - 1, 1, TR_H, paper, .5f);
				for (int j = 0; j < 10; j++)
					fx_row(x + 1, y + j, 8, ink, tr_mask[k][j], flip ? 257 : 70, false);
			} else if (v > .07f) {
				uint32_t col = fx_mix(dim(row_tint[r], .22f + .58f * v), 0xffffff, smooth(.7f, 1.1f, v) * .5f);
				if (v > .80f)
					fx_rect(x, y - 1, TR_W - 1, TR_H - 1, col, .75f), col = 0x040407;
				for (int j = 0; j < 10; j++)
					fx_row(x + 1, y + j, 8, col, tr_mask[k][j], 257, false);
			}
		}
	}
	/* the loudest bands, as far apart as it goes */
	int taken[7];
	float high = rows * TR_H;
	for (int i = 0; i < 7; i++) {
		int band = -1;
		float best = .30f;
		for (int k = 0; k < EA_N; k++) {
			float v = fmaxf(ear.l[k], ear.r[k]);
			for (int j = 0; j < i; j++)
				if (abs(taken[j] - k) < 3)
					v = 0;
			if (v > best)
				best = v, band = k;
		}
		taken[i] = band < 0 ? -9 : band;
		float quick = fx.clock < .1 || fx.still ? 1 : fminf(fx.dt * 13, 1);
		if (band >= 0) {
			float size = 40 + 110 * best * best * (band < 8 ? 1 : .6f), spread = ear.pan[band] * .8f + (i & 1 ? 1 : -1) * (.30f + .7f * h2(band, epoch));
			box[i].x += (400 + 330 * clampf(spread, -1, 1) - box[i].x) * quick;
			box[i].y += (high * (1 - (band + .5f) / EA_N) - box[i].y) * quick;
			box[i].w += (size * 1.25f - box[i].w) * quick;
			box[i].h += (size * .75f - box[i].h) * quick;
			box[i].band = band;
		}
		box[i].on += ((band >= 0) - box[i].on) * quick;
	}
	static uint32_t copy[96][200];
	for (int i = 0; i < 7; i++) {
		if (box[i].on < .15f)
			continue;
		int w = LV_MIN((int)box[i].w, 190) & ~3, h = LV_MIN((int)box[i].h, 92), x0 = (int)clampf(box[i].x - w / 2, 2, PW - w - 3), y0 = clampf(box[i].y - h / 2, 18, high - h - 4);
		uint32_t hot = tint(ear.hue + .5f + box[i].band * .02f);
		bool on_time = y0 + h > high * .27f && y0 < high * .79f;
		if (!fx_front && !on_time) { /* what is in it, seen through a lens */
			for (int y = 0; y < h; y++)
				for (int x = 0; x < w; x++)
					copy[y][x] = wx_work[(y0 + h / 4 + y / 2) * PW + x0 + w / 4 + x / 2];
			for (int y = 0; y < h; y++)
				for (int x = 0; x < w; x++)
					if (fx_can(x0 + x, y0 + y))
						wx_work[(y0 + y) * PW + x0 + x] = i & 1 ? copy[y][x] : 0xff000000u | (~copy[y][x] & 0xffffff);
		}
		if (i)
			fx_line(x0 + w / 2, y0 + h / 2, box[i - 1].x, clampf(box[i - 1].y, 18, high - 4), 1.4f, hot, .9f * box[i - 1].on);
		fx_rect(x0, y0, w, 2, hot, 1);
		fx_rect(x0, y0 + h - 2, w, 2, hot, 1);
		fx_rect(x0, y0, 2, h, hot, 1);
		fx_rect(x0 + w - 2, y0, 2, h, hot, 1);
		char s[24];
		float hz = 40 * powf(375, (box[i].band + .5f) / EA_N);
		snprintf(s, sizeof s, "%.0f/%+.0f", hz, ear.pan[box[i].band] * 100);
		fx_rect(x0, y0 - 14, strlen(s) * TR_W + 5, 14, hot, 1);
		tracer_text(x0 + 3, y0 - 12, s, 0x040407, 1);
	}
	fx_mark(0, 0, PW - 1, high - 1);
	if (fx.ring || live < .5f)
		return;
	static const char *names[12] = {"C", "C#", "D", "D#", "E", "F", "F#", "G", "G#", "A", "A#", "B"};
	char s[64];
	snprintf(s, sizeof s, ear.bpm > 0 ? "%.0f BPM" : "-- BPM", ear.bpm);
	fx_text("SemiBold", 24, s, 24, 34, 0, 0xffffff, .55f + .45f * (1 - ear.beat));
	fx_text("SemiBold", 24, ear.key < 0 ? "-" : names[ear.key], 400, 34, .5f, tint(ear.hue), 1);
	snprintf(s, sizeof s, "SIDE %.0f%%", ear.width * 100);
	fx_text("SemiBold", 24, s, 776, 34, 1, 0xffffff, .9f);
}

/* ==== CARRIER: each line is a band. What it does runs from the middle outwards, left and right by themselves, as a ====
 * mountain with the band's own wave riding on it, short for the high ones. Where the time is, a white carrier swings.
 * The kick rolls through all lines, the snare tears them apart. */
static void carrier2_step(void)
{
	static float in[CA_N][PW + 4], sum[CA_N][PW + 4], run[CA_N];
	static char shown[6];
	static bool rang;
	int lines = st(CA_N, 12), y0 = st(66, 30);
	if (me_changed(shown, &rang)) {
		static uint8_t mask[PW * PH];
		stamp_time(mask, fx.now, (struct type){"Black", st(304, 206), st(183, 124), st(44, 32), st(335, 190)});
		for (int l = 0; l < lines; l++)
			for (int x = 0; x < PW; x++) {
				int n = 0, all = 0;
				for (int k = -6; k <= 6; k += 3)
					for (int i = -3; i <= 3; i++, n++)
						if (x + i >= 0 && x + i < PW)
							all += mask[(y0 + l * CA_GAP + k) * PW + x + i];
				in[l][x] = smooth(.25f, .7f, all / 255.f / n);
				sum[l][x] = (x ? sum[l][x - 1] : 0) + (in[l][x] > 0 ? mixf(1 / 46.f, 1 / 9.f, sqrtf(in[l][x])) : 1 / 46.f);
			}
	}
	float live = snd.live, kick = ear.kick * live, snare = ear.snare * live;
	uint32_t paper = 0x040407;
	float live_fill = .35f + .65f * live;
	static float ridge[CA_N][PW / 8 + 2];
	static float packet[CA_N][PW / 8 + 2], phase[CA_N];
	float tall = st(118, 58) * (1 + .5f * ear.drop), shift[CA_N], loud[CA_N], roll[CA_N];
	for (int l = 0; l < lines; l++) {
		float q = 1 - l / (lines - 1.f);
		loud[l] = fmaxf(ear_side(q, 0), ear_side(q, 1));
		run[l] = fmodf(run[l] + fx.dt * !fx.still * (.6f + 6 * loud[l]), 1);
		phase[l] = fmodf(phase[l] + fx.dt * !fx.still * (1.0f + 5 * loud[l]), 1);
		roll[l] = 13 * kick * sinf(l * .55f + ear.kick * 7);
		shift[l] = h2(l, ear.snares) < .45f ? (h2(l, ear.snares + 5) - .5f) * 190 * snare * snare * snare : 0;
		for (int i = 0; i <= PW / 8 + 1; i++) {
			float X = i * 8, back = fabsf(X - 400) * .13f, v = ear_past(q, X >= 400, back), out = 1 - fabsf(X - 400) / 900;
			ridge[l][i] = tall * powf(v, 1.5f) * out * .72f + 2.5f * vnoise(i * .4f - fx.t, l);
			packet[l][i] = 1 + live * st(30, 16) * v * v * out;
		}
	}
	CREW(1) for (int x0 = 0; x0 < PW; x0 += 80) /* in strips from top to bottom, as the lines cover each other */
	for (int time_ = 0; time_ < 2; time_++) /* the ridges, each in front of the one behind it, then the time over all of them */
		for (int l = 0; l < lines; l++) {
			float q = 1 - l / (lines - 1.f), base = y0 + l * CA_GAP + roll[l] * (time_ ? .35f : 1), beat = 1 / mixf(74, 17, q), carrier = 6.4f + 3.0f * loud[l] + 6 * kick * kick * (h2(l, ear.kicks) - .1f);
			uint32_t cl = tint(ear.hue + .62f * q), cr = tint(ear.hue + .62f * q + .16f);
			float y[PW + 5];
			for (int x = x0; x < LV_MIN(x0 + 81, PW); x++) {
				int from = LV_MIN(LV_MAX((int)(x - shift[l] * (time_ ? .4f : 1)), 0), PW - 1), i = x / 8;
				float f = (x & 7) / 8.f, p = sum[l][from] - run[l], saw = p - floorf(p);
				saw = fabsf(saw * 2 - 1) * 2 - 1;
				if (time_)
					saw *= carrier * smooth(0, .5f, in[l][from]);
				else {
					p = abs(from - 400) * beat - phase[l];
					p = (p - floorf(p)) * 2 - 1;
					saw = p * (1 - fabsf(p)) * 4 * mixf(packet[l][i], packet[l][i + 1], f); /* nearly a sine */
				}
				y[x + 1] = y[x] = base - (time_ ? .10f : 1) * mixf(ridge[l][i], ridge[l][i + 1], f) - saw;
			}
			for (int x = x0; x < x0 + 80; x += 4) {
				v4f a = *(v4fu *)&y[x], b = {y[x + 1], y[x + 2], y[x + 3], y[x + 4]}, m = *(v4f *)&in[l][LV_MIN(LV_MAX((int)(x - shift[l] * .4f), 0), PW - 4)];
				if (time_ && m[0] + m[1] + m[2] + m[3] < .05f)
					continue;
				v4i less = a < b;
				v4f top = (v4f)(((v4i)a & less) | ((v4i)b & ~less)), end = (v4f)(((v4i)b & less) | ((v4i)a & ~less)) + (time_ ? 4.6f : 1.8f + 2.2f * loud[l] * live);
				float hi = fminf(fminf(top[0], top[1]), fminf(top[2], top[3])), lo = fmaxf(fmaxf(end[0], end[1]), fmaxf(end[2], end[3])), up = clampf((base - top[0]) / tall * 1.7f, 0, 1);
				uint32_t side = dim(x < 400 ? cl : cr, 1 - .62f * in[l][x + 1]), c = time_ ? 0xffffff : fx_mix(dim(side, .55f + .45f * fmaxf(up, loud[l])), 0xffffff, up * .65f);
				for (int p = LV_MAX((int)hi, 0); p < LV_MIN(time_ ? (int)lo + 1 : (int)base + 9, PH); p++) {
					if (fx_shut4(x, p))
						continue;
					if (!time_) /* hides what is behind, glowing a little */
						me_over(x, p, fx_v4(fx_mix(paper, side, (.10f + .62f * up) * live_fill * clampf(1 - (p - hi) / 90, 0, 1))), v_clamp((float)p - top));
					if (p < lo) {
						v4f from = p + 1.f - top, to = end - (float)p;
						v4i f = from < to;
						v4f ink = v_clamp((v4f)(((v4i)from & f) | ((v4i)to & ~f)));
						me_over(x, p, fx_v4(c), time_ ? (v4f)(ink * m) : (v4f)ink);
					}
				}
			}
		}
	fx_mark(0, 0, PW - 1, y0 + lines * CA_GAP);
}

/* ==== ECHO: shock waves around the time. The kick sends a heavy one, the snare a double white one, each hat a ====
 * thin broken one. Every wave keeps the stereo spectrum of the moment it left, and digs into the digits as well. */
#define EO_COLS (PW / 4)
#define EO_FAR 200
static void echo2_step(void)
{
	static float far_[FE_H][PW] __attribute__((aligned(16)));
	static struct wave {
		float age, power;
		int kind;
		uint32_t c;
		uint8_t lit[EO_COLS];
	} wave[14];
	static int next;
	static unsigned seen[3];
	static char shown[6];
	static bool rang;
	static uint32_t glow[EO_FAR * 2][EO_COLS];
	static float warp[PW + 4] __attribute__((aligned(16)));
	if (me_changed(shown, &rang)) {
		static uint8_t mask[PW * PH];
		stamp_time(mask, fx.now, (struct type){"Black", st(262, 164), st(164, 104), st(56, 38), st(296, 166)});
		ferro_distance(mask, far_, 190);
	}
	unsigned count[3] = {ear.kicks, ear.snares, ear.hats};
	float live = snd.live;
	if (live < .3f)
		count[0] = 90000 + (int)(fx.t * .8f), count[1] = seen[1], count[2] = seen[2];
	for (int k = 0; k < 3; k++) {
		if (seen[k] == count[k] || fx.dt <= 0)
			continue;
		seen[k] = count[k];
		struct wave *w = &wave[next = (next + 1) % 14];
		*w = (struct wave){.power = live < .3f ? .35f : k == 0 ? 1 : k == 1 ? .95f : .7f, .kind = k, .c = k == 1 ? fx_mix(tint(ear.hue + .5f), 0xffffff, .35f) : tint(ear.hue + (k ? .33f : 0) + .05f * (count[k] % 3))};
		for (int c = 0; c < EO_COLS; c++) {
			float v = ear_wide(c * 4 + 2);
			w->lit[c] = 255 * clampf(k == 2 ? (h2(c / 3, count[k]) < .55f ? .35f + v : 0) : .30f + 1.0f * v, 0, 1);
		}
	}
	/* light by distance and column */
	uint32_t near_[EO_COLS];
	for (int c = 0; c < EO_COLS; c++) {
		float v = ear_wide(c * 4 + 2), q = fabsf(c - 99.5f) / 100;
		near_[c] = dim(tint(ear.hue + .55f * q), .10f + .62f * v * v);
	}
	int reach = EO_FAR * 2;
	for (int d = 0; d < reach; d++) {
		if (d & 1) {
			memcpy(glow[d], glow[d - 1], sizeof glow[d]);
			continue;
		}
		float k = expf(-d / 62.f), grid = .35f + .65f * (((d + (int)(fx.t * 26)) % 28) < 3); /* faint contour lines */
		for (int c = 0; c < EO_COLS; c++)
			glow[d][c] = dim(near_[c], fmaxf(k, .34f * (grid > .5f)));
	}
	static const float speed[3] = {420, 300, 230}, width[3] = {17, 4.5f, 2.6f}, life[3] = {.75f, .70f, .55f};
	float inner[30] = {0};
	for (int i = 0; i < 14; i++) {
		struct wave *w = &wave[i];
		if (w->power <= 0)
			continue;
		w->age += fx.dt;
		float q = w->age / life[w->kind], r = speed[w->kind] * w->age * (1 - .25f * q), wide = width[w->kind] * (1 + 1.2f * q);
		if (q >= 1) {
			w->power = 0;
			continue;
		}
		for (int e = 0; e < (w->kind == 1 ? 2 : 1); e++, r -= 16)
			for (int d = LV_MAX((int)((r - wide * 2.4f) * 2), 0); d < LV_MIN((int)((r + wide) * 2), reach); d++) {
				float off = d / 2.f - r, a = off > 0 ? 1 - off / wide : 1 + off / (wide * 2.4f); /* sharp in front, soft behind */
				a = clampf(a * 1.6f, 0, 1) * w->power * (1 - q * q);
				if (a <= 0)
					continue;
				uint32_t c0 = fx_mix(w->c, 0xffffff, smooth(.8f, 1, a) * .22f);
				for (int c = 0; c < EO_COLS; c++) {
					int k = a * w->lit[c] * 1.004f;
					uint32_t v = glow[d][c], rb = (v & 0xff00ff) * (256 - k) + (c0 & 0xff00ff) * k, gr = (v & 0xff00) * (256 - k) + (c0 & 0xff00) * k;
					glow[d][c] = (rb >> 8 & 0xff00ff) | (gr >> 8 & 0xff00);
				}
			}
		if (w->kind < 2) /* and inwards */
			for (int d = 0; d < 30; d++)
				inner[d] = fmaxf(inner[d], w->power * live * clampf(1.2f - fabsf(d - w->age * 130) / 4.5f, 0, 1) * (1 - q));
	}
	for (int d = 0; d < 14; d++)
		for (int c = 0; c < EO_COLS; c++)
			glow[d][c] = dim(glow[d][c], smooth(2, 14, d));
	float push = 5 * ear.kick * live, base = 0;
	for (int x = 0; x < PW; x++) { /* the outline itself leans to the spectrum */
		float v = ear_wide(x) * 26 * live + 5 * ear.wave[1][x >= 400][(x * 2) & 511] * ear.mids * live;
		base = x ? mixf(base, v, .14f) : v;
		warp[x] = base;
	}
	int rows = st(EC_H - 4, 236);
	CREW(16) for (int y = 0; y < rows; y++) {
		int low = clampf((rows - y) / 26.f, 0, 1) * 256;
		for (int x = 0; x < PW; x += 4) {
			if (fx_shut4(x, y))
				continue;
			v4f in = *(v4f *)&far_[y][x] + push;
			v4i d = __builtin_convertvector((-in - *(v4f *)&warp[x] * v_clamp(in * (-1 / 40.f))) * 2, v4i);
			if (in[0] < 1 || in[1] < 1 || in[2] < 1 || in[3] < 1) {
				d &= ~(d >> 31);
				v4u c;
				for (int k = 0; k < 4; k++)
					c[k] = d[k] < reach ? glow[d[k]][x / 4] : 0;
				if (c[0] | c[1] | c[2] | c[3])
					fx_add4(x, y, c, low & fx_open4(x, y));
			}
			v4f edge = v_clamp(in + .5f);
			v4i some = edge > 0;
			if (some[0] | some[1] | some[2] | some[3]) {
				for (int k = 0; k < 4; k++)
					if (in[k] > 0 && in[k] < 29)
						edge[k] *= 1 - .92f * inner[(int)in[k]];
				me_over(x, y, fx_v4(0xfffaf2), edge);
			}
		}
	}
	fx_mark(0, 0, PW - 1, rows - 1);
}

/* ==== AURORA: the time stands in front of three lamps and light streams past it. Bass, middle and treble each have ====
 * their own lamp, color and reach. All three lean to where the sound is between the speakers. */
#define AR_W 200
#define AR_H 100
static void aurora2_step(void)
{
	static struct gl_time g;
	static float src[AR_H][AR_W];
	static float buf[2][3][AR_H][AR_W], lx = 100, ly = 50, reach[3];
	static uint32_t film[AR_H + 1][AR_W + 1];
	if (gl_time(&g, (struct type){"SemiBold", st(268, 172), st(170, 110), st(56, 40), st(312, 178)})) {
		static uint8_t full[AR_H][AR_W];
		for (int y = 0; y < AR_H; y++)
			for (int x = 0; x < AR_W; x++) {
				int sum = 0;
				for (int j = 0; j < 4; j++)
					for (int i = 0; i < 4; i++)
						sum += g.mask[y * 4 + j][GL_PAD + x * 4 + i];
				full[y][x] = sum / 16;
			}
		for (int y = 0; y < AR_H; y++) /* only the outline shines, unevenly: that makes the rays */
			for (int x = 0; x < AR_W; x++) {
				int a = full[y][x], b = 255;
				for (int k = 0; k < 4; k++)
					b = LV_MIN(b, full[LV_CLAMP(0, y + (k < 2 ? k * 2 - 1 : 0), AR_H - 1)][LV_CLAMP(0, x + (k < 2 ? 0 : k * 2 - 5), AR_W - 1)]);
				src[y][x] = LV_MAX(a - b, a / 10) * (.15f + 1.7f * powf(h2(x, y), 2));
			}
	}
	int rows = st(AR_H, 52);
	float live = snd.live, kick = ear.kick * live, snare = ear.snare * live, k = fminf(fx.dt * 5, 1);
	if (fx.still)
		k = 1;
	float pan = clampf((ear.right - ear.left) * 3, -1, 1), t = fx.still ? 0 : fx.t;
	lx += (100 + 74 * pan * live + 46 * sinf(t * .47f) + (ear.snares & 1 ? 40 : -40) * snare - lx) * k;
	ly += (rows * (.58f + .30f * sinf(t * .61f)) - ly) * k;
	float want[3] = {.35f + .75f * ear.low + .6f * kick, .25f + 1.0f * ear.mids + .5f * snare, .2f + 1.1f * ear.high + .4f * ear.hat * live};
	CREW(1) for (int c = 0; c < 3; c++) {
		reach[c] += (want[c] - reach[c]) * (want[c] > reach[c] ? fminf(fx.dt * 24, 1) : fminf(fx.dt * 6, 1));
		if (fx.dt <= 0)
			reach[c] = want[c];
		for (int x = 0; x < AR_W; x++) { /* what each column sends out */
			float q = fabsf(x - 99.5f) / 100, v = ear_side(c == 0 ? q * .3f : c == 1 ? .3f + q * .38f : .68f + q * .32f, x >= 100), a = (.10f + 1.6f * v * v) / 255;
			for (int y = 0; y < rows; y++)
				buf[0][c][y][x] = src[y][x] * a;
		}
		/* light along the rays: each pass adds the picture seen from twice as far away */
		float step = .004f + .024f * fminf(reach[c], 1.7f), hold = .975f;
		int at = 0;
		float cx = clampf(lx + (c == 0 ? 0 : c == 1 ? -72 : 72) * (.8f + .2f * sinf(t * .8f + c)), 6, AR_W - 6), cy = clampf(ly + (c ? 14 * sinf(t * .7f + c * 2) : 0), 4, rows - 4);
		for (int pass = 0; pass < 5; pass++, at ^= 1) {
			float z = powf(1 - step, 1 << pass), w = powf(hold, 1 << pass);
			for (int y = 0; y < rows; y++) {
				float sy = clampf(cy + (y - cy) * z, 0, rows - 1.01f);
				int Y = sy;
				float v = sy - Y;
				const float *p = buf[at][c][Y], *q = buf[at][c][Y + 1], *here = buf[at][c][y];
				float *out = buf[!at][c][y];
				for (int x = 0; x < AR_W; x++) {
					float sx = cx + (x - cx) * z;
					int X = LV_MIN((int)sx, AR_W - 2);
					float u = sx - X, a = p[X] + (p[X + 1] - p[X]) * u, b = q[X] + (q[X + 1] - q[X]) * u;
					out[x] = here[x] + (a + (b - a) * v) * w;
				}
			}
		}
	}
	/* five passes: the result is in buffer 1 */
	uint32_t hue[3] = {tint(ear.hue), tint(ear.hue + .36f), tint(ear.hue + .66f)};
	float amount[3];
	for (int c = 0; c < 3; c++)
		amount[c] = (.10f + .30f * fminf(reach[c], 1.4f)) * (1 + .5f * ear.drop);
	CREW(8) for (int y = 0; y < rows; y++) {
		for (int x = 0; x < AR_W; x++) {
			float rgb[3] = {0};
			for (int c = 0; c < 3; c++) {
				float v = buf[1][c][y][x] * amount[c];
				v = v * sqrtf(v) / (.6f + v);
				rgb[0] += v * (hue[c] >> 16 & 255);
				rgb[1] += v * (hue[c] >> 8 & 255);
				rgb[2] += v * (hue[c] & 255);
			}
			float gray = .60f * fminf(rgb[0], fminf(rgb[1], rgb[2])); /* where lamps overlap they stay colored */
			for (int c = 0; c < 3; c++)
				rgb[c] = (rgb[c] - gray) * 1.9f;
			float most = fmaxf(rgb[0], fmaxf(rgb[1], rgb[2])), k = 1 / (1 + most * (1 / 240.f)); /* keeps its color, and stays darker than the time */
			for (int c = 0; c < 3; c++)
				rgb[c] *= k;
			film[y][x] = (uint32_t)fminf(rgb[0], 255) << 16 | (uint32_t)fminf(rgb[1], 255) << 8 | (uint32_t)fminf(rgb[2], 255);
		}
		film[y][AR_W] = film[y][AR_W - 1];
	}
	memcpy(film[rows], film[rows - 1], sizeof film[0]);
	const v4u across = {0, 64, 128, 192};
	int last = fx.ring ? rows * 4 : PH;
	CREW(16) for (int y = 0; y < last; y++) {
		int d = y - AR_H * 4, shift = 0, k = 256; /* below: the lake */
		float at = y / 4.f;
		if (d >= 0) {
			at = AR_H - 1.1f - d * .9f / 4 * 3;
			shift = lroundf((1 + d * .05f) * sinf(d * .8f + t * 3) + ear.wave[0][0][d * 6 & 511] * 5 * live);
			k = 150 * (1 - d / 95.f);
		}
		int Y = at, v = (at - Y) * 256;
		uint32_t row[AR_W + 1];
		for (int x = 0; x <= AR_W; x++) {
			uint32_t a = film[Y][x], b = film[Y + 1][x];
			row[x] = ((((a & 0xff00ff) * (256 - v) + (b & 0xff00ff) * v) >> 8) & 0xff00ff) | ((((a & 0xff00) * (256 - v) + (b & 0xff00) * v) >> 8) & 0xff00);
		}
		for (int x = 0; x < PW; x += 4) {
			int i = LV_MIN(LV_MAX(x / 4 + shift, 0), AR_W - 1);
			uint32_t a = row[i], b = row[i + 1];
			if (!(a | b) || fx_shut4(x, y))
				continue;
			v4u c = ((((a & 0xff00ff) * (256 - across) + (b & 0xff00ff) * across) >> 8) & 0xff00ff) | ((((a & 0xff00) * (256 - across) + (b & 0xff00) * across) >> 8) & 0xff00);
			fx_add4(x, y, c, k & fx_open4(x, y));
		}
		if (d < 0)
			gl_row(&g, y, 0, lroundf(4 * kick * kick), 1);
	}
	fx_mark(0, 0, PW - 1, last - 1);
}

/* ==== RISO: three plates. Pink prints the bass as rings, blue the stereo spectrum, yellow what only the sides have. ====
 * Each plate is knocked out of register by its own drum, and the drop prints with a coarser screen. */
static uint8_t rs_screen[2][3][PH][PW] __attribute__((aligned(16)));
static void riso2_step(void)
{
	static uint8_t mask[PH + 1][PW + 2 * GL_PAD];
	static char shown[6];
	static bool rang;
	static float slip[3][2], ink = .8f;
	if (!rs_screen[0][0][0][1])
		for (int z = 0; z < 2; z++)
			for (int k = 0; k < 3; k++)
				for (int y = 0; y < PH; y++)
					for (int x = 0; x < PW; x++) {
						float a = (const float[]){.26f, 1.31f, .79f}[k], p = 2 * (float)M_PI / (z ? 19 : 9.5f), u = (x * cosf(a) + y * sinf(a)) * p, v = (y * cosf(a) - x * sinf(a)) * p;
						rs_screen[z][k][y][x] = 1 + 254 * (.5f - .25f * (cosf(u) + cosf(v)));
					}
	rad_ready();
	if (me_changed(shown, &rang)) {
		static uint8_t flat[PW * PH];
		stamp_time(flat, fx.now, (struct type){"Black", st(300, 200), st(182, 121), st(46, 34), st(310, 180)});
		memset(mask, 0, sizeof mask);
		for (int y = 0; y < PH; y++)
			memcpy(mask[y] + GL_PAD, flat + y * PW, PW);
	}
	float live = snd.live, hit[3] = {ear.kick * live, ear.snare * live, ear.hat * live}, rest = 3 + 2 * sinf(fx.t * .6f) * !fx.still;
	const unsigned count[3] = {ear.kicks, ear.snares, ear.hats};
	for (int k = 0; k < 3; k++) { /* knocked away at once, pulled back by a spring */
		float a = k * 2.1f + 2.4f * count[k], far = rest + hit[k] * hit[k] * (k == 2 ? 16 : 38 + 24 * ear.drop);
		for (int i = 0; i < 2; i++) {
			float want = (i ? sinf(a) * .6f : cosf(a)) * far + (k == 1 && !i ? 40 * (ear.right - ear.left) * live : 0);
			slip[k][i] += (want - slip[k][i]) * (fx.dt <= 0 ? 1 : fminf(fx.dt * 30, 1));
		}
	}
	ink += (.70f + .28f * fmaxf(ear.low, ear.kick) * live - ink) * (fx.dt <= 0 ? 1 : fminf(fx.dt * 14, 1));
	int low = st(RI_BASE, 206), coarse = ear.drop > .45f || (ear.snare > .6f && live > .5f);
	float ring[620], bar[PW + 4] __attribute__((aligned(16))), edge[PW + 4] __attribute__((aligned(16)));
	for (int r = 0; r < 620; r++) {
		float back = r / 4.6f, v = (ear_past(.05f, 0, back) + ear_past(.05f, 1, back) + ear_past(.14f, 0, back) + ear_past(.14f, 1, back)) / 4;
		ring[r] = .06f + .62f * powf(clampf(v * 1.25f, 0, 1), 1.8f) * (1 - r / 900.f);
	}
	for (int x = 0; x < PW; x++) {
		int cell = x / 25;
		bar[x] = low / 2.f * clampf(ear_wide(cell * 25 + 12.5f) * 1.15f, .02f, 1); /* 32 bars, from the edge at the top and at the bottom */
		float q = fabsf(x - 400) / 400, back = (1 - q) * 70;
		edge[x] = .60f * clampf(1.5f * (ear_past(.75f, x >= 400, back) + ear_past(.92f, x >= 400, back)) / 2 - .1f, 0, 1) * smooth(.12f, 1, q);
	}
	static const uint32_t inks[3] = {0xff3f7d, 0x1f7fd8, 0xffd21f};
	int dx[3], dy[3];
	for (int k = 0; k < 3; k++) {
		dx[k] = clampf(lroundf(slip[k][0]), -90, 90);
		dy[k] = lroundf(slip[k][1]);
	}
	const v4f one = {1, 1, 1, 1};
	CREW(16) for (int y = 0; y < low; y++) {
		const uint8_t *m[3];
		for (int k = 0; k < 3; k++)
			m[k] = mask[LV_MIN(LV_MAX(y - dy[k], 0), PH)] + GL_PAD - dx[k];
		float away = fminf(y, low - y), fade = clampf((low - y) / 10.f, 0, 1);
		for (int x = 0; x < PW; x += 4) {
			if (fx_shut4(x, y))
				continue;
			float r = ring[LV_MIN(rad4[y][x / 4], 619)];
			v4f tone[3] = {r - (v4f){0}, v_clamp((*(v4f *)&bar[x] - away) * .10f) * .55f, *(v4f *)&edge[x]}, left[3] = {one, one, one};
			bool any = false;
			for (int k = 0; k < 3; k++) {
				uint32_t q;
				memcpy(&q, m[k] + x, 4);
				if (q)
					tone[k] += v_bytes(m[k] + x) * (ink - tone[k]);
				v4f a = v_clamp((tone[k] * 1.04f - v_bytes(&rs_screen[coarse][k][y][x])) * (coarse ? 10.f : 6.f) + .35f) * .95f * fade;
				v4i some = a > 0;
				if (!(some[0] | some[1] | some[2] | some[3]))
					continue;
				any = true;
				for (int c = 0; c < 3; c++) /* inks take light away */
					left[c] *= 1 - a * (1 - (inks[k] >> (16 - 8 * c) & 255) / 255.f);
			}
			if (!any)
				continue;
			v4u *p = (v4u *)&wx_work[y * PW + x], v = *p, open = fx_open4(x, y);
			v4u R = (v4u)__builtin_convertvector(__builtin_convertvector((v4i)(v >> 16 & 255), v4f) * left[0], v4i), G = (v4u)__builtin_convertvector(__builtin_convertvector((v4i)(v >> 8 & 255), v4f) * left[1], v4i),
			    B = (v4u)__builtin_convertvector(__builtin_convertvector((v4i)(v & 255), v4f) * left[2], v4i);
			*p = (v & ~open) | ((0xff000000u | R << 16 | G << 8 | B) & open);
		}
	}
	fx_mark(0, 0, PW - 1, low);
}
