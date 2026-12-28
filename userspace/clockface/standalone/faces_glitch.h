/*
 * Abstract faces that listen: Mosh, Smear, Loop, Tracer.
 *
 * Each is one broken picture effect, run on the time itself: a video that lost its key frames, sorted pixels, a
 * camera looking at its own screen, and a machine that watches the picture. The sound says where and how far it
 * breaks; between beats it heals, so the time can always be read. While nothing plays the wind does it, gently.
 */
#pragma once
typedef uint8_t v16 __attribute__((vector_size(16), aligned(1), may_alias));
#define GL_PAD 96
struct gl_time {
	uint8_t mask[PH][PW + 2 * GL_PAD] __attribute__((aligned(16))); /* room to slide sideways */
	char shown[6];
	bool rang;
};
static bool gl_time(struct gl_time *g, struct type t)
{
	static uint8_t flat[PW * PH];
	if (!me_changed(g->shown, &g->rang))
		return false;
	stamp_time(flat, fx.now, t);
	memset(g->mask, 0, sizeof g->mask);
	for (int y = 0; y < PH; y++)
		memcpy(g->mask[y] + GL_PAD, flat + y * PW, PW);
	return true;
}
/* A row of the time as light, its red and blue pulled apart by split. Slid sideways by dx. */
static void gl_row(const struct gl_time *g, int y, int dx, int split, float a)
{
	const int most = GL_PAD - LV_MIN(split, GL_PAD);
	const uint8_t *m = g->mask[y] + GL_PAD - LV_CLAMP(-most, dx, most);
	if (!split) {
		fx_row(0, y, PW, 0xfafaff, m, 257 * a, false);
		return;
	}
	fx_row(0, y, PW, 0xff0020, m + split, 257 * a, true);
	fx_row(0, y, PW, 0x00ff20, m, 257 * a, true);
	fx_row(0, y, PW, 0x0010ff, m - split, 257 * a, true);
}
static float gl_epoch(void) /* changes with every beat, and now and then in silence */
{
	return snd.live > .3f ? snd.beats % 4096 : 5000 + floorf(fx.t / 5);
}
static void glitch_paint(uint32_t *out, const struct sky_job *j)
{
	me_dark(out, 0x050508, 0x050508);
}

/* ==== MOSH: a film without key frames. Blocks of the time are carried off along the wrong motion vectors. ======= */
#define MO_H 400
static uint32_t mo_film[2][MO_H][PW] __attribute__((aligned(16)));
static uint8_t mo_lit[2][MO_H / 16][PW / 16];
static void mosh_step(void)
{
	static struct gl_time g;
	static int page, left; /* passes to go before it is shown */
	gl_time(&g, (struct type){"Black", st(286, 198), st(174, 120), st(64, 44), st(302, 178)});
	if (fx.clock < .1 || (fx.still && !left)) {
		memset(mo_film, 0, sizeof mo_film);
		memset(mo_lit, 0, sizeof mo_lit);
	}
	if (fx.still && !left) { /* a moment of it, held */
		for (left = 16; left > 1; left--)
			mosh_step();
		left = 1;
	}
	static const struct stop dye[] = {{0, 0x00d5ff}, {.27f, 0x4a4dff}, {.5f, 0xff1f9c}, {.74f, 0xff4b1a}, {1, 0xffc400}};
	const uint32_t(*from)[PW] = mo_film[page];
	page ^= 1;
	uint32_t(*to)[PW] = mo_film[page];
	int rows = st(MO_H, 192) / 16;
	float live = snd.live, kick = snd.beat * live, epoch = gl_epoch(), push = live * (3 + 9 * snd.level + 30 * kick) + (1 - live) * (fx.still ? 5 : 1.2f + .05f * fx.wind);
	CREW(1) for (int by = 0; by < rows; by++)
		for (int bx = 0; bx < PW / 16; bx++) {
			/* the vector, the same for a patch of blocks */
			float turn = 4 * M_PI * vnoise(bx * .10f + epoch * 3.7f, by * .16f + epoch), gate = smooth(.38f, .62f, vnoise(bx * .3f + epoch * 5.1f, by * .55f));
			int mx = lroundf(cosf(turn) * push * gate * 1.5f), my = lroundf(sinf(turn) * push * gate * .7f), x = bx * 16, y = by * 16,
			    sx = LV_MIN(LV_MAX(x - mx, 0), PW - 16), sy = LV_MIN(LV_MAX(y - my, 0), rows * 16 - 16);
			uint8_t any = mo_lit[!page][sy / 16][sx / 16] | mo_lit[!page][sy / 16][(sx + 15) / 16] | mo_lit[!page][(sy + 15) / 16][sx / 16] | mo_lit[!page][(sy + 15) / 16][(sx + 15) / 16];
			if (any) {
				v16 sum = {0};
				for (int j = 0; j < 16; j++)
					for (int i = 0; i < 16; i += 4) {
						v16 v = *(const v16 *)&from[sy + j][sx + i];
						v -= v >> 5;
						v = (v16)(v > 2) & (v - 2);
						*(v16 *)&to[y + j][x + i] = v;
						sum |= v;
					}
				v4u s = (v4u)sum & 0xffffff;
				any = (s[0] | s[1] | s[2] | s[3]) != 0;
			} else if (mo_lit[page][by][bx])
				for (int j = 0; j < 16; j++)
					memset(&to[y + j][x], 0, 64);
			/* and the time soaks in again, dyed by how loud its part of the spectrum is */
			float q = (bx + .5f) / (PW / 16), loud = mixf(.75f, .45f + 1.0f * me_spec(q), live), hue = q + .12f * sinf(fx.t * .13f) + .10f * (h2(bx, epoch) - .5f);
			rgb_t c = grad(dye, 5, clampf(hue, 0, 1));
			v4u ink = fx_v4((uint32_t)(c.r * loud > 255 ? 255 : c.r * loud) << 16 | (uint32_t)(c.g * loud > 255 ? 255 : c.g * loud) << 8 | (uint32_t)(c.b * loud > 255 ? 255 : c.b * loud));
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
			if (!any || left > 1)
				continue;
			for (int j = 0; j < 16; j++)
				for (int i = 0; i < 16; i += 4)
					if (!fx_shut4(x + i, y + j)) {
						v4u open = fx_open4(x + i, y + j), *p = (v4u *)&wx_work[(y + j) * PW + x + i];
						*p = fx_sum4(*p, *(v4u *)&to[y + j][x + i] & open);
					}
		}
	if (left > 1)
		return;
	left = 0;
	/* the time itself, torn into slices when it is struck */
	int split = lroundf(live * (1 + 8 * kick * kick));
	CREW(16) for (int y = 0; y < rows * 16; y++) {
		int slice = y / 16, dx = 0;
		if (h2(slice / 2, epoch + 77) < .30f)
			dx = lroundf((h2(slice / 2, epoch + 31) - .5f) * 130 * kick * kick * kick);
		gl_row(&g, y, dx, split, 1);
	}
	fx_mark(0, 0, PW - 1, rows * 16 - 1);
}
static void mosh_layout(void)
{
	listen_footer(408, 0xfafaff, true);
}

/* ==== SMEAR: sorted pixels. Every row runs out of the time as far as its pitch is loud, left and right apart. = */
#define SM_ROWS 134 /* of 3 pixels */
static void smear_step(void)
{
	static struct gl_time g;
	static float len[2][SM_ROWS];
	static uint32_t lut[256];
	static struct {
		uint8_t n, x[9][2]; /* where the time is, in cells of 4 pixels */
	} run[SM_ROWS];
	int rows = st(SM_ROWS, 64);
	if (!lut[255]) {
		static const struct stop s[] = {{0, 0x050508}, {.16f, 0x1a0d52}, {.40f, 0x6b1fe0}, {.62f, 0xff2a86}, {.82f, 0xff7a1f}, {1, 0xffe9a8}};
		me_palette(lut, s, 6);
	}
	if (gl_time(&g, (struct type){"Black", st(276, 192), st(168, 116), st(62, 43), st(302, 176)}))
		for (int r = 0; r < SM_ROWS; r++) {
			const uint8_t *m = g.mask[r * 3 + 1] + GL_PAD;
			run[r].n = 0;
			for (int c = 0, in = 0; c < PW / 4 && run[r].n < 9; c++) {
				bool on = m[c * 4 + 2] >= 128;
				if (on && !in)
					run[r].x[run[r].n][0] = c;
				if (!on && in)
					run[r].x[run[r].n++][1] = c;
				in = on;
			}
		}
	float live = snd.live, kick = snd.beat * live, epoch = gl_epoch();
	const float *side = snd.sides[snd.hop % SN_HIST];
	for (int r = 0; r < rows; r++) {
		float q = 1 - (r + .5f) / rows, loud = powf(me_spec(.04f + .9f * q), 1.5f), cell[2];
		uint8_t heat[PW / 4] = {0};
		int group = r / (2 + (int)(5 * h2(r / 9, 3))); /* neighbors often go the same way */
		for (int s = 0; s < 2; s++) {
			float luck = h2(group * 2 + s, epoch + 9), fine = h2(r * 2 + s, epoch), far = luck * luck * .75f + fine * fine * fine * .5f,
			      want = live * (4 + 105 * loud * far * (.35f + 1.1f * side[s])) + (1 - live) * (3 + (10 + .5f * fx.wind) * far * (.5f + vnoise(r * .13f, fx.t * .4f + s * 9)));
			if (fx.still)
				len[s][r] = 5 + 16 * far;
			else
				len[s][r] += (want - len[s][r]) * fminf(fx.dt * (want > len[s][r] ? 22 : 3.2f), 1);
			cell[s] = len[s][r];
		}
		int slice = r / 5, dx = h2(slice, epoch + 5) < .3f ? lroundf((h2(slice, epoch + 6) - .5f) * 20 * kick * kick) * 4 : 0;
		for (int k = 0; k < run[r].n; k++) {
			int x0 = run[r].x[k][0] + dx / 4, x1 = run[r].x[k][1] + dx / 4;
			for (int c = LV_MAX(x0 - 1, 0); c <= LV_MIN(x1, PW / 4 - 1); c++) /* below the time as well, so that no gap shows */
				heat[c] = 226;
			for (int s = 0; s < 2; s++)
				for (int i = 1; i < cell[s]; i++) {
					int c = s ? x1 + i : x0 - 1 - i;
					if (c < 0 || c >= PW / 4)
						break;
					uint8_t v = 226 * (1 - i / cell[s]);
					heat[c] = LV_MAX(heat[c], v);
				}
		}
		for (int c = 0; c < PW / 4; c++)
			if (heat[c] > 8) {
				v4u color = fx_v4(0xff000000u | lut[heat[c]]);
				for (int j = 0; j < 3; j++)
					if (!fx_shut4(c * 4, r * 3 + j)) {
						v4u open = fx_open4(c * 4, r * 3 + j), *p = (v4u *)&wx_work[(r * 3 + j) * PW + c * 4];
						*p = (*p & ~open) | (color & open);
					}
			}
		for (int j = 0; j < 3; j++)
			gl_row(&g, r * 3 + j, dx, 0, 1);
	}
	fx_mark(0, 0, PW - 1, rows * 3 - 1);
}
static void smear_layout(void)
{
	listen_footer(410, 0xfff3df, true);
}

/* ==== LOOP: a camera filming its own screen. Each trip around, the time gets larger, turns, and ages. =========== */
#define LO_W 400
#define LO_H 200
static void loop_step(void)
{
	static struct gl_time g;
	static uint8_t film[2][LO_H + 2][LO_W + 16] __attribute__((aligned(16)));
	static int page;
	static uint32_t lut[256];
	static float spin, zoom;
	if (!lut[255]) {
		static const struct stop s[] = {{0, 0x050508}, {.10f, 0x07123a}, {.30f, 0x0b48c8}, {.50f, 0x12c2b4}, {.68f, 0xc8f04a}, {.84f, 0xff8a1f}, {1, 0xff2f4f}};
		me_palette(lut, s, 7);
	}
	gl_time(&g, (struct type){"Black", st(258, 184), st(157, 112), st(58, 41), st(294, 170)});
	int rows = st(LO_H, 96);
	float live = snd.live, kick = snd.beat * live, t = fx.t;
	uint8_t(*from)[LO_W + 16] = film[page], (*to)[LO_W + 16] = film[page ^= 1];
	if (fx.clock < .1 || fx.still)
		memset(film, 0, sizeof film);
	spin += (mixf(.16f * sinf(t * .31f), .55f * sinf(t * .37f) + (snd.beats & 1 ? 1 : -1) * 1.3f * kick, live) - spin) * fminf(fx.dt * 5, 1);
	zoom += (mixf(.22f + .004f * fx.wind, .30f + 1.0f * snd.bass + 1.4f * kick, live) - zoom) * fminf(fx.dt * 9, 1);
	for (int turns = fx.still ? 40 : 1; turns > 0; turns--) {
		float dt = fx.still ? .033f : fx.dt, z = expf(-dt * (fx.still ? .4f : zoom)), a = fx.still ? .004f : spin * dt, cx = LO_W / 2 + 40 * sinf(t * .23f), cy = rows / 2.f + 14 * sinf(t * .29f);
		int ux = cosf(a) * z * 65536, uy = sinf(a) * z * 65536, old = LV_MAX((int)(dt * 175), 1);
		for (int y = 0; y < rows; y++) {
			int sx = (cx - cx * z * cosf(a) - (y - cy) * z * sinf(a)) * 65536, sy = (cy - cx * z * sinf(a) + (y - cy) * z * cosf(a)) * 65536;
			for (int x = 0; x < LO_W; x++, sx += ux, sy += uy) {
				int X = sx >> 16, Y = sy >> 16, v = 0;
				if ((unsigned)X < LO_W - 1 && (unsigned)Y < (unsigned)rows - 1) {
					const uint8_t *p = &from[Y][X], *q = p + LO_W + 16;
					int u = sx >> 8 & 255, w = sy >> 8 & 255;
					v = ((p[0] * (256 - u) + p[1] * u) * (256 - w) + (q[0] * (256 - u) + q[1] * u) * w) >> 16;
				}
				to[y][x] = v > old ? v - old : 0;
			}
			/* as bright as the sound is loud right now: the layers are its history */
			int ink = 255 * mixf(.80f + .20f * sinf(t * 2.1f + turns), .35f + .65f * clampf(snd.past[(snd.hop - 1) % SN_PAST] * .7f + snd.beat * .5f, 0, 1), live);
			const uint8_t *m = g.mask[y * 2] + GL_PAD;
			for (int x = 0; x < LO_W; x++)
				if (m[x * 2] > 127)
					to[y][x] = ink;
			to[y][LO_W] = to[y][LO_W + 1] = to[y][LO_W - 1] = to[y][LO_W - 2];
		}
		if (turns > 1) {
			uint8_t(*swap)[LO_W + 16] = from;
			from = to;
			to = swap;
		} else
			page = to == film[1];
	}
	for (int y = 0; y < rows * 2; y++) {
		const uint8_t *p = to[y / 2], *q = to[LV_MIN((y + 1) / 2, rows - 1)];
		int low = clampf((rows * 2 - y) / st(70, 24), 0, 1) * 256;
		for (int x = 0; x < PW; x += 4) {
			int i = x / 2, a = ((p[i] + q[i]) * low) >> 8, b = ((p[i + 1] + q[i + 1]) * low) >> 8, c = ((p[i + 2] + q[i + 2]) * low) >> 8;
			if (!(a | b | c) || fx_shut4(x, y))
				continue;
			v4u color = {lut[a / 2], lut[(a + b) / 4], lut[b / 2], lut[(b + c) / 4]}, open = fx_open4(x, y), *to4 = (v4u *)&wx_work[y * PW + x];
			*to4 = (*to4 & ~open) | ((color | 0xff000000u) & open);
		}
		gl_row(&g, y, 0, 0, 1);
	}
	fx_mark(0, 0, PW - 1, rows * 2 - 1);
}
static void loop_layout(void)
{
	listen_footer(408, 0xfafaff, true);
}

/* ==== TRACER: the picture as numbers, and a machine that keeps track of what is loud in it. ===================== */
#define TR_W 8
#define TR_H 12
#define TR_COLS (PW / TR_W)
#define TR_ROWS 33
static const uint16_t tr_font[16] = {/* 3 x 5: 0..9 . - + : / space */
				     0x7b6f, 0x2c97, 0x73e7, 0x73cf, 0x5bc9, 0x79cf, 0x79ef, 0x7249, 0x7bef, 0x7bcf, 0x0002, 0x01c0, 0x05d0, 0x0410, 0x12a4, 0};
static void tracer_char(int x, int y, int k, uint32_t c, float a) /* 6 x 10 pixels */
{
	for (int j = 0; j < 5; j++)
		for (int i = 0; i < 3; i++)
			if (tr_font[k] >> (14 - j * 3 - i) & 1) {
				fx_span(x + i * 2, x + i * 2 + 1, y + j * 2, c, a * 256);
				fx_span(x + i * 2, x + i * 2 + 1, y + j * 2 + 1, c, a * 256);
			}
}
static void tracer_text(int x, int y, const char *s, uint32_t c, float a)
{
	static const char known[] = "0123456789.-+:/ ";
	for (; *s; s++, x += TR_W) {
		const char *k = strchr(known, *s);
		tracer_char(x, y, k ? k - known : 15, c, a);
	}
}
static void tracer_step(void)
{
	static struct gl_time g;
	static uint8_t in[TR_ROWS][TR_COLS];
	static struct box {
		float x, y, w, h, on, q;
	} box[6];
	int rows = st(TR_ROWS, 16);
	if (gl_time(&g, (struct type){"Black", st(288, 198), st(175, 120), st(66, 46), st(309, 180)}))
		for (int r = 0; r < TR_ROWS; r++)
			for (int c = 0; c < TR_COLS; c++) {
				int sum = 0;
				for (int j = 1; j < TR_H; j += 2)
					for (int i = 1; i < TR_W; i += 2)
						sum += g.mask[r * TR_H + j][GL_PAD + c * TR_W + i];
				in[r][c] = sum / 24;
			}
	float live = snd.live, kick = snd.beat * live, epoch = gl_epoch();
	int tick = fx.still ? 0 : fx.t * 12;
	for (int r = 0; r < rows; r++)
		for (int c = 0; c < TR_COLS; c++) {
			/* what is written: the waveform outside, the seconds of the day inside */
			float q = c / (TR_COLS - 1.f), w = snd.wave[(c * 5 + r * 3) % SN_WAVE], level = mixf(.15f + .35f * vnoise(c * .09f + fx.t * .1f, r * .15f), me_spec(q), live),
			      up = 1 - (r + .5f) / rows, near = clampf(1.15f - fabsf(up - .5f) * 2 / fmaxf(level * 1.5f, .05f), 0, 1);
			int k = snd.live > .5f ? (int)(fabsf(w) * 99) % 10 : (int)(h2(c + tick / 6 * (h2(c, r) < .1f), r) * 10);
			int x = c * TR_W, y = r * TR_H + 1;
			if (in[r][c] > 110) {
				float lit = .80f + .20f * h2(c * 3 + tick, r) + .2f * kick;
				fx_rect(x, y - 1, TR_W - 1, TR_H - 1, fx_mix(0xb9bec9, 0xffffff, lit), fminf(lit, 1));
				tracer_char(x + 1, y, k, 0x050508, .55f);
			} else if (near > .02f || h2(c, r + tick / 9) < .02f)
				tracer_char(x + 1, y, k, fx_mix(0x2f3442, 0x35ff9a, near * live), .30f + .60f * near);
		}
	/* boxes around the loudest pitches, or around the hours to come */
	float taken[6];
	for (int i = 0; i < 6; i++) {
		struct box *b = &box[i];
		float best = 0, q = (i + .5f) / 6;
		for (int k = 4; k < SN_SPEC - 4 && live > .3f; k++) {
			bool far = snd.spec[k] >= snd.spec[k - 1] && snd.spec[k] >= snd.spec[k + 1];
			for (int j = 0; j < i; j++)
				far &= fabsf(taken[j] - k / (float)SN_SPEC) > .11f;
			if (far && snd.spec[k] > best) {
				best = snd.spec[k];
				q = k / (float)SN_SPEC;
			}
		}
		struct ahead a = ahead(q);
		taken[i] = q;
		if (live <= .3f)
			best = .3f + .5f * a.pop;
		float size = 26 + 70 * best * best, high = rows * TR_H, want[4] = {q * PW, high * (.5f + (h2(i, epoch) - .5f) * .75f), size * (.8f + .7f * h2(i, epoch + 3)), size * .8f}, k = fx.still || fx.clock < .1 ? 1 : fminf(fx.dt * 11, 1);
		b->x += (want[0] - b->x) * k;
		b->y += (want[1] - b->y) * k;
		b->w += (want[2] - b->w) * k;
		b->h += (want[3] - b->h) * k;
		b->q = q;
		b->on += ((best > .25f) - b->on) * k;
	}
	const uint32_t hot = 0xff3b2f;
	for (int i = 0; i < 6; i++) {
		struct box *b = &box[i];
		if (b->on < .1f)
			continue;
		int x0 = clampf(b->x - b->w / 2, 2, PW - 60), y0 = clampf(b->y - b->h / 2, 2, rows * TR_H - 30), x1 = LV_MIN(x0 + (int)b->w, PW - 3), y1 = LV_MIN(y0 + (int)b->h, rows * TR_H - 3);
		if (i) /* to the one before */
			fx_line(b->x, b->y, box[i - 1].x, box[i - 1].y, 1.4f, hot, .8f * b->on);
		fx_rect(x0, y0, x1 - x0, 2, hot, b->on);
		fx_rect(x0, y1 - 2, x1 - x0, 2, hot, b->on);
		fx_rect(x0, y0, 2, y1 - y0, hot, b->on);
		fx_rect(x1 - 2, y0, 2, y1 - y0, hot, b->on);
		char s[16];
		if (live > .3f)
			snprintf(s, sizeof s, "%.0f", 32 * powf(500, b->q));
		else {
			float c = ahead(b->q).c;
			snprintf(s, sizeof s, "%.0f", *temp_unit == 'F' ? c * 1.8f + 32 : c);
		}
		int w = strlen(s) * TR_W + 4, ty = y0 >= 16 ? y0 - 14 : y1;
		fx_rect(x0, ty, w, 14, hot, b->on);
		tracer_text(x0 + 3, ty + 2, s, 0xffffff, b->on);
	}
	fx_mark(0, 0, PW - 1, rows * TR_H - 1);
}
static void tracer_layout(void)
{
	listen_footer(408, 0xf4f6fa, true);
}
