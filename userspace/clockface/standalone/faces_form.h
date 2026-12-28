/*
 * Weather and music, third folder: Stack, Facet, Corridor, Orb, Lidar, Envelope.
 * Depth: type, terrain and light in space. The weather is the light and the air, the sound moves the bodies.
 */
#pragma once
static uint32_t fo_scale(uint32_t c, float k) /* a colour in more or less light */
{
	return k <= 1 ? fx_mix(0, c, k) : fx_mix(c, 0xffffff, fminf(k - 1, 1));
}

/* ==== STACK: the time pulled out of the screen in stripes. They hold the last second of sound, and lean downwind. = */
#define SK_DEEP 150
static void stack_paint(uint32_t *out, const struct sky_job *j)
{
	static const uint32_t g[SK_N] = {0xf6e3c0, 0x0d1030, 0xd4d8d8, 0x0a2430, 0x140d22, 0xd9e8f2, 0xc9cac2, 0xe3eed2};
	wm_flat(out, g[wm_job_sky(j)], 0);
}
static void stack_step(void)
{
	static const uint32_t dye[SK_N][6] = {{0x1b1a1e, 0xe23b22, 0xf58220, 0xfbc02d, 0x2a9d8f, 0x1d4e6b}, {0xf6edd6, 0x3d47c9, 0x6d5be0, 0xb06be0, 0xf0b85a, 0x222a78},
					      {0x1f252b, 0x5b6b78, 0x8b9aa4, 0xd96f44, 0xb4bcbf, 0x3f4b55}, {0xf0fbfb, 0x0f5f78, 0x1e8fa8, 0x57c4cf, 0xa6e3e0, 0x0c3f55},
					      {0xfbf8ff, 0x5a2bd0, 0x8f4dff, 0xe9ff4a, 0x3a1a86, 0xc06bff}, {0x12304f, 0x3f7db5, 0x7fb2dc, 0xffffff, 0xe0533c, 0xa9cbe6},
					      {0x2a2e2f, 0x6f7a78, 0x929a94, 0xa9a08c, 0x586361, 0x8a8f86}, {0x0c2f26, 0x12805f, 0x3fb37f, 0xd8d74a, 0xf08a2c, 0x1b5a48}};
	static uint8_t *deep; /* how far behind the type a pixel lies, 255 for never */
	static uint8_t gone[PW], up[PW];
	static float lean;
	uint32_t lut[256];
	deep = wm_b[0][0];
	wm_begin();
	wm_time((struct wm_type){"Black", st(268, 174), st(164, 109), st(80, 52), st(236, 142), 400, 0});
	wm_sense();
	int rows = st(404, 200), reach = st(SK_DEEP, 52);
	const uint32_t *c = dye[wm.sky];
	uint32_t ground = ((uint32_t[SK_N]){0xf6e3c0, 0x0d1030, 0xd4d8d8, 0x0a2430, 0x140d22, 0xd9e8f2, 0xc9cac2, 0xe3eed2})[wm.sky];
	float want = clampf(wm.wx * (.25f + 1.1f * wm.wind) + .55f * sinf(fx.t * .23f) * (1 + .5f * wm.mid), -1.5f, 1.5f);
	lean += (want - lean) * (fx.still || wm.enter ? 1 : fminf(fx.dt * 2.5f, 1));
	/* a stripe is as wide as the sound was loud when it left */
	float at = 0, long_ = reach * mixf(.80f + .06f * sinf(fx.t * .8f), .58f + .30f * wm.bass + .12f * wm.kick, wm.live);
	float flow = fx.still ? 0 : fmodf(fx.t * (6 + 18 * wm.live), 60);
	for (int i = 0; i < 256; i++) {
		float loud = mixf(.5f, snd.past[(snd.hop - i) % SN_PAST], wm.live), wide = 9 + 9 * loud;
		at = (i + flow) / 12.f;
		int k = (int)at % 5;
		float edge = smooth(.86f, 1, at - floorf(at)), depth = i / long_, light = 1 - .40f * depth;
		lut[i] = i > long_ ? ground : fo_scale(fx_mix(c[1 + k], c[1 + (k + 1) % 5], edge), light + .12f * (wide - 13.5f) / 9);
		if (i > long_ - 1.2f)
			lut[i] = fx_mix(lut[i], ground, .5f);
	}
	lut[255] = ground;
	memset(up, 255, sizeof up);
	float slide = 0;
	int side = 0;
	for (int y = 0; y < rows; y++) { /* each row is the one above, moved over a little and one step further away */
		slide += lean;
		int d = lroundf(slide) - side;
		side += d;
		uint8_t *row = deep + y * PW;
		for (int x = 0; x < PW; x++) {
			int from = x - d;
			int v = (unsigned)from < PW ? up[from] : 255;
			gone[x] = wm_in[y][x] > 150 ? 0 : v < 254 ? v + 1 : 255;
		}
		memcpy(up, gone, PW);
		memcpy(row, gone, PW);
	}
	uint32_t face_ = c[0];
	CREW(16) for (int y = 0; y < rows; y++) {
		const uint8_t *row = deep + y * PW;
		for (int x = 0; x < PW; x += 4) {
			uint32_t t;
			memcpy(&t, row + x, 4);
			if (t != ~0u)
				wm_store(x, y, (v4u){lut[row[x]], lut[row[x + 1]], lut[row[x + 2]], lut[row[x + 3]]});
		}
	}
	int drops = wm.wet * 60 + wm.white * 90;
	for (int k = 0; k < drops; k++) { /* it falls behind the type */
		float v = wm.white ? 40 + 30 * h2(k, 1) : 620 + 300 * h2(k, 1), y0 = h2(k, 2) * 700 + fx.t * v, lap = floorf(y0 / (rows + 40)), y = y0 - lap * (rows + 40) - 40,
		      x = h2(k, (int)lap + 3) * PW + (wm.white ? 14 * sinf(fx.t + k) : 0);
		if (wm.white) {
			int X = LV_MIN(LV_MAX((int)x, 0), PW - 1), Y = LV_MIN(LV_MAX((int)y, 0), rows - 1);
			if (deep[Y * PW + X] == 255 || deep[Y * PW + X] > long_)
				fx_disc(x, y, 2 + 2.5f * h2(k, 4), 0xffffff, .95f);
		} else
			for (int i = 0; i < 26; i++) {
				int X = x - lean * .3f * i, Y = y + i;
				if (Y >= 0 && Y < rows && (unsigned)X < PW - 1 && (deep[Y * PW + X] == 255 || deep[Y * PW + X] > long_))
					fx_span(X, X + 1, Y, c[4], 150);
			}
	}
	fx_mark(0, 0, PW - 1, rows - 1);
	wm_numerals(WM_BARS, 0, rows, face_, fx_mix(face_, temp_color(fx.celsius), .60f));
}
static void stack_layout(void)
{
	static const uint32_t type[SK_N] = {0x1b1a1e, 0xf6edd6, 0x1f252b, 0xe6fbfb, 0xfbf8ff, 0x12304f, 0x2a2e2f, 0x0c2f26};
	wm_foot("Bold", 28, type[wm_job_sky(&(struct sky_job){.kind = fx.kind, .dark_sky = fx.dark_sky})], 412);
}

/* ==== FACET: folded paper under the real sun. The light comes from where the sun stands. ======================== */
#define FA_X 15
#define FA_Y 10
static void fa_tri(uint8_t (*at)[PW], const float *a, const float *b, const float *c, int v, int rows)
{
	const float *p[3] = {a, b, c};
	for (int i = 0; i < 2; i++)
		for (int k = 0; k < 2 - i; k++)
			if (p[k][1] > p[k + 1][1]) {
				const float *s = p[k];
				p[k] = p[k + 1], p[k + 1] = s;
			}
	for (int y = LV_MAX((int)ceilf(p[0][1]), 0); y < p[2][1] && y < rows; y++) {
		float q = (y - p[0][1]) / (p[2][1] - p[0][1] + 1e-4f), x0 = mixf(p[0][0], p[2][0], q), x1;
		x1 = y < p[1][1] ? mixf(p[0][0], p[1][0], (y - p[0][1]) / (p[1][1] - p[0][1] + 1e-4f)) : mixf(p[1][0], p[2][0], (y - p[1][1]) / (p[2][1] - p[1][1] + 1e-4f));
		int l = LV_MAX((int)ceilf(fminf(x0, x1)), 0), r = LV_MIN((int)ceilf(fmaxf(x0, x1)), PW);
		if (r > l)
			memset(&at[y][l], v, r - l);
	}
}
static void facet_step(void)
{
	static const struct stop paper[SK_N][4] = {{{0, 0x2b1b4f}, {.38f, 0xc2414b}, {.68f, 0xff9a4d}, {1, 0xffe9b8}}, {{0, 0x04061a}, {.4f, 0x182255}, {.72f, 0x4a58b0}, {1, 0xd7dcff}},
						   {{0, 0x1d242b}, {.4f, 0x4c5a66}, {.7f, 0x8f9ca5}, {1, 0xe2e6e6}}, {{0, 0x03171f}, {.4f, 0x0b4b5e}, {.7f, 0x2f93a8}, {1, 0xc9f3f4}},
						   {{0, 0x0b0618}, {.4f, 0x35206f}, {.7f, 0x7d50d8}, {1, 0xf1ffb0}}, {{0, 0x2f5275}, {.4f, 0x7aa6cb}, {.7f, 0xc3dcee}, {1, 0xffffff}},
						   {{0, 0x3b4242}, {.4f, 0x6d7774}, {.7f, 0xa4aaa3}, {1, 0xdedcd0}}, {{0, 0x04241f}, {.4f, 0x107060}, {.7f, 0x55b88c}, {1, 0xf0f7b4}}};
	static uint32_t out[256], in[256];
	static float z[FA_Y][FA_X];
	wm_begin();
	wm_time((struct wm_type){"Bold", st(286, 192), st(178, 118), st(56, 40), st(318, 176), 400, 0});
	wm_move(6, 0);
	int rows = st(PH, 200);
	for (int i = 0; i < 256; i++) {
		rgb_t a = grad(paper[wm.sky], 4, i / 255.f);
		out[i] = (uint32_t)a.r << 16 | (uint32_t)a.g << 8 | (uint32_t)a.b;
		in[i] = wm.sky == SK_SNOW ? fx_mix(0x12304f, 0x2b5a88, i / 255.f) : fx_mix(fx_mix(out[i], 0xffffff, .87f), 0xffffff, i / 255.f);
	}
	float t = fx.t, p[FA_Y][FA_X][3], ang = (fx.day - .5f) * 2.4f, lx = sinf(ang), ly = -.62f * cosf(ang) - .2f, lz = .75f;
	float n = sqrtf(lx * lx + ly * ly + lz * lz);
	lx /= n, ly /= n, lz /= n;
	for (int j = 0; j < FA_Y; j++)
		for (int i = 0; i < FA_X; i++) { /* corners on a loose grid. Wind rolls through, bands lift their part */
			float bx = (i - .75f + (h2(i, j) - .5f) * .62f + (j & 1) * .5f) * 60, by = (j - .5f + (h2(i, j + 40) - .5f) * .55f) * 62, q = clampf(bx / PW, 0, 1);
			float loud = me_spec(q) * wm.live, roll = sinf((bx * wm.wx + by * wm.wy) * .012f - t * (.35f + 1.8f * wm.wind)),
			      want = 26 * (vnoise(i * .7f + t * .13f, j * .7f - t * .09f) - .5f) * 2 + (6 + 22 * wm.wind) * roll + 58 * loud * (h2(i + 7, j) - .35f) + 30 * wm.kick * (h2(i, j + (int)(snd.beats & 1023)) - .5f);
			if (wm.wet > 0 && h2(i * 13 + j, (int)(t * 6) + i * j) < .03f * wm.wet * 2)
				want -= 34; /* a drop dents the paper */
			z[j][i] += (want - z[j][i]) * (fx.still || wm.enter ? 1 : fminf(fx.dt * 9, 1));
			p[j][i][0] = bx + .25f * z[j][i], p[j][i][1] = by - .20f * z[j][i], p[j][i][2] = z[j][i];
		}
	for (int j = 0; j < FA_Y - 1; j++)
		for (int i = 0; i < FA_X - 1; i++)
			for (int k = 0; k < 2; k++) {
				bool odd = (i + j) & 1;
				const float *a = p[j][i], *b = p[j][i + 1], *c = p[j + 1][i], *d = p[j + 1][i + 1], *u = odd ? a : b, *v = k ? (odd ? c : c) : (odd ? b : a), *w = odd ? d : k ? d : c;
				if (odd && k)
					v = d, w = c;
				float ex = v[0] - u[0], ey = v[1] - u[1], ez = v[2] - u[2], gx = w[0] - u[0], gy = w[1] - u[1], gz = w[2] - u[2];
				float nx = ey * gz - ez * gy, ny = ez * gx - ex * gz, nz = ex * gy - ey * gx;
				if (nz < 0)
					nx = -nx, ny = -ny, nz = -nz;
				float len = sqrtf(nx * nx + ny * ny + nz * nz) + 1e-3f, light = (nx * lx + ny * ly + nz * lz) / len;
				light = .43f + (light - lz) * 1.25f * (1 - .45f * wm.cloud) * (1 - .4f * wm.haze) + .10f * (h2(i * 2 + k, j) - .5f) + .5f * fminf(wm.bolt, 1);
				fa_tri(wm_b[0], u, v, w, clampf(light, .02f, 1) * 255, rows);
			}
	wm_index((const uint8_t(*)[PW])wm_b[0], rows, out, in);
}
static void facet_layout(void)
{
	bool snow = fx.kind == WK_SNOW;
	wm_corners("Bold", 28, snow ? 0x12304f : 0xffffff, 28, 418);
}

/* ==== CORRIDOR: the sound comes towards you on the floor and the ceiling, half a second for every few metres. ==== */
#define CO_LANES 60
static void corridor_step(void)
{
	static uint8_t past[256][CO_LANES]; /* how loud each lane was, a line for every 2 hops */
	static unsigned line;
	static float run;
	static uint32_t lut[CO_LANES][64];
	static int look = -1;
	wm_begin();
	wm_time((struct wm_type){"Black", st(212, 158), st(135, 101), st(64, 48), st(282, 158), 400, 0});
	wm_move(6, 0);
	int rows = st(PH, 200), mid = st(206, 100), want = wm.sky * 64 + (int)(fx.celsius / 2);
	if (look != want) { /* low notes in the middle, high ones outside */
		static const uint32_t hue[SK_N][3] = {{0xff3b2f, 0xffb02e, 0xfff0b0}, {0x4a3cff, 0x9f7bff, 0xf2d48a}, {0x5a7388, 0xa9b8c2, 0xf08a5a}, {0x0a7fa0, 0x35d0d8, 0xd8fbff},
						      {0x6a22ff, 0xd13bff, 0xeaff5a}, {0x5c9be0, 0xbfe0ff, 0xffffff}, {0x68757a, 0xaab0a8, 0xe6dcc4}, {0x0c9a70, 0x7fe08a, 0xf6f29a}};
		look = want;
		for (int k = 0; k < CO_LANES; k++) {
			float q = fabsf(k - 29.5f) / 29.5f;
			uint32_t c = q < .5f ? fx_mix(hue[wm.sky][0], hue[wm.sky][1], q * 2) : fx_mix(hue[wm.sky][1], hue[wm.sky][2], q * 2 - 1);
			for (int i = 0; i < 64; i++)
				lut[k][i] = i < 40 ? fx_mix(0x050509, c, i / 40.f) : fx_mix(c, 0xffffff, (i - 40) / 30.f);
		}
	}
	run += fx.dt * 46.9f;
	if (wm.enter)
		run = 256, line = 0;
	for (; run >= 1; run--) {
		uint8_t *to = past[++line & 255];
		for (int k = 0; k < CO_LANES; k++) {
			float q = fabsf(k - 29.5f) / 29.5f, v = me_spec(q * .9f), idle = 0;
			struct ahead a = ahead(q); /* silent: the hours to come, in pulses of light */
			float beat = fmodf(line / 47.f * (.5f + h2(k, 3)) + h2(k, 4) * 9, 4);
			idle = (.24f + .8f * expf(-beat * (3 - 2 * wm.haze))) * (.60f + .40f * a.pop);
			to[k] = 255 * clampf(mixf(idle, v * v * 1.35f, wm.live), 0, 1);
		}
	}
	float t = fx.t, sway = 34 * sinf(t * .17f) + 40 * wm.wx * wm.wind, fog = .30f + 1.6f * wm.haze + .5f * wm.white;
	CREW(8) for (int y = 0; y < rows / 2; y++) {
		float d = fabsf(y * 2 - mid) / (st(240, 110)), near = 1 / fmaxf(d, .012f); /* near: how far away */
		if (d < .02f) {
			for (int x = 0; x < FW; x++)
				wm_c[y][x] = 0x050509;
			continue;
		}
		float hop = near * 5.2f - run, cx = FW / 2 + sway / 2 * (1 - d), wide = d * 15.5f;
		const uint8_t *a = past[(line - (int)hop - 1) & 255], *b = past[(line - (int)hop - 2) & 255];
		float u = hop - floorf(hop), dim = clampf(1.15f - near * .034f * (1 + fog), 0, 1) * (hop < 250);
		if (y * 2 < mid) /* the ceiling is the paler of the two */
			dim *= .70f;
		uint32_t row[CO_LANES];
		for (int k = 0; k < CO_LANES; k++)
			row[k] = lut[k][(int)(63 * clampf(mixf(a[k], b[k], u) / 255.f * dim * 1.25f + .30f * fminf(wm.bolt, 1) * dim, 0, 1))];
		float du = 1 / wide, at = CO_LANES / 2 - cx * du;
		int gap = clampf(wide * .16f, 0, 3);
		for (int x = 0; x < FW; x++, at += du) {
			int k = floorf(at);
			float f = (at - k) * wide;
			wm_c[y][x] = (unsigned)k >= CO_LANES || f < gap - 1 ? 0x050509 : f < gap ? wm_avg(0x050509, row[k]) : row[k];
		}
	}
	int drops = wm.wet * 26 + wm.white * 40; /* it falls between you and the far end */
	for (int k = 0; k < drops; k++) {
		float v = wm.white ? .28f : 1.7f, z = 1 + 3 * h2(k, 2), y0 = h2(k, 1) * 7 + t * v / z, lap = floorf(y0), y = (y0 - lap) * rows / 2,
		      x = h2(k, (int)lap + 9) * FW;
		for (int i = 0; i < (wm.white ? 2 : 26 / z); i++) {
			int Y = y + i, X = x + wm.wx * wm.wind * i * .5f;
			if (Y < rows / 2 && (unsigned)X < FW)
				wm_c[Y][X] = wm_avg(wm_c[Y][X], wm.white ? 0xffffff : 0xa8e4ff);
		}
	}
	wm_blit_rgb(rows / 2);
	wm_numerals(WM_BARS, 0, rows, 0xffffff, fx_mix(0xffffff, temp_color(fx.celsius), .60f));
}
static void corridor_layout(void)
{
	wm_corners("SemiBold", 27, 0xffffff, 26, 420);
}

/* ==== ORB: a planet of points. One side has day, the other night, as it is outside. ============================= */
#define OR_N 5200
static void orb_paint(uint32_t *out, const struct sky_job *j)
{
	uint32_t c = temp_color(j->celsius);
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			rgb_t v = mixc(hx(0x05060b), hx(c), .13f * smooth(620, 330, hypotf(x - 400, y - 424)));
			PB[y][x][0] = v.r, PB[y][x][1] = v.g, PB[y][x][2] = v.b;
		}
	paint_flush(out);
}
static void orb_step(void)
{
	static float at[OR_N][3];
	wm_begin();
	wm_noise();
	wm_time((struct wm_type){"SemiBold", st(262, 184), st(163, 114), st(54, 40), st(306, 174), 400, 0});
	wm_move(4, 0);
	wm_distance(16);
	if (!at[1][1])
		for (int i = 0; i < OR_N; i++) { /* evenly over a ball, on a golden spiral */
			float y = 1 - (i + .5f) * 2 / OR_N, r = sqrtf(1 - y * y), a = i * 2.39996323f;
			at[i][0] = r * cosf(a), at[i][1] = y, at[i][2] = r * sinf(a);
		}
	int rows = st(404, 200);
	float t = fx.t, spin = t * (.10f + .3f * wm.wind), cs = cosf(spin), sn_ = sinf(spin), cx = 400, cy = st(424, 250), size = st(284, 150), tilt = .55f, ct = cosf(tilt), sit = sinf(tilt);
	/* where the sun is: at noon behind you, at midnight behind the planet */
	float hour = (tm_now.tm_hour + tm_now.tm_min / 60.f - 12) / 24 * 2 * (float)M_PI, sx = sinf(hour), sz = cosf(hour);
	uint32_t warm = temp_color(fx.celsius), lit = wm.sky == SK_SNOW ? 0xffffff : fx_mix(warm, 0xffffff, .35f), night_ = wm.sky == SK_STORM ? 0x6a3cff : 0x3d5bd0, sky_ = wm.wet > 0 ? 0x7fe0ff : 0xffffff;
	float shell[24];
	for (int k = 0; k < 24; k++) /* bands of latitude swell with their pitch */
		shell[k] = 1.30f + .52f * powf(me_spec(k / 23.f), 1.5f) * wm.live + .05f * wm.kick;
	for (int i = 0; i < OR_N; i++) {
		float x = at[i][0] * cs + at[i][2] * sn_, z = -at[i][0] * sn_ + at[i][2] * cs, y = at[i][1], q = (1 - y) * 11.5f, h = shell[(int)q];
		float cloud = wm_cloud(atan2f(at[i][2], at[i][0]) * 40.74f + t * 1.5f, y * 90 + 128); /* clouds, as many as there are */
		bool over = cloud > 1.02f - .62f * wm.cloud;
		if (over)
			h += .07f;
		float fall = 0;
		if (wm.wet + wm.white > 0 && over && h2(i, 5) < .5f) { /* and what falls out of them */
			fall = fmodf(h2(i, 6) + t * (wm.white ? .22f : 1.1f), 1);
			h -= fall * .3f;
		}
		float Y = y * ct - z * sit, Z = y * sit + z * ct;
		if (Z < -.12f) /* behind the planet */
			continue;
		float deep = 1 / (1 + .16f * (1 - Z)), px = cx + x * h * size * deep, py = cy - Y * h * size * deep;
		if (px < 3 || px > PW - 4 || py < 3 || py > rows - 4)
			continue;
		float sun = x * sx + Z * sz, day = smooth(-.18f, .22f, sun), face_ = clampf(1.05f - Z * .55f, .30f, 1); /* brightest on the rim */
		if (wm_far[LV_MIN((int)py, FE_H - 1)][(int)px] > -7)
			continue;
		uint32_t c = fx_mix(night_, over ? sky_ : lit, day);
		float a = face_ * (.35f + .65f * day) * (over ? 1 : .80f) * (1 - .45f * wm.haze) + wm.bolt * .5f, r = (over ? 2.7f : 1.7f) * deep * (.8f + .5f * day);
		if (h2(i, (int)(t * 3)) < .004f + .02f * wm.high) /* a glint, or a town at night */
			c = 0xfff1c0, a = 1, r += .8f;
		fx_disc(px, py, r, c, fminf(a, 1));
	}
	wm_numerals(WM_GLOW, 0, rows, 0xffffff, fx_mix(0xffffff, temp_color(fx.celsius), .55f));
}
static void orb_layout(void)
{
	wm_foot("SemiBold", 28, 0xf4f6fb, 412);
}

/* ==== LIDAR: the time as a scanner sees it, a cloud of measured points that turns a little. ====================== */
#define LI_N 16000
static struct {
	int16_t x, y, z;
	uint8_t edge, seed;
} li[LI_N];
static int li_n;
static void lidar_step(void)
{
	static uint32_t lut[64];
	static int look = -999;
	wm_begin();
	bool fresh = wm_time((struct wm_type){"ExtraBold", st(250, 176), st(154, 108), st(54, 40), st(306, 170), 400, 0});
	(void)fresh;
	int rows = st(404, 200), want = (int)fx.celsius / 2 + 100 * wm.sky;
	if (wm_distance(24)) {
		li_n = 0;
		for (int y = 0; y < LV_MIN(rows, FE_H); y++) /* the front in scan lines, the sides in slices */
			for (int x = 0; x < PW; x++) {
				float far = wm_far[y][x];
				bool edge = far >= 0 && far < 1.3f, line = far >= 1.3f && y % 6 == 0 && x % 4 == 0;
				for (int k = 0; k < (edge ? 7 : line) && li_n < LI_N; k++) {
					if (edge && h2(x + k * 977, y) > .42f)
						continue;
					li[li_n].x = x - 400, li[li_n].y = y;
					li[li_n].z = edge ? k * 14 : 0;
					li[li_n].edge = edge;
					li[li_n++].seed = 255 * h2(x, y * 3 + k);
				}
			}
	}
	if (look != want) { /* near to far */
		uint32_t c = wm_tint();
		look = want;
		static const struct stop far_[] = {{0, 0xffffff}, {.18f, 0}, {.45f, 0}, {1, 0x1b1f6a}};
		struct stop s[4];
		memcpy(s, far_, sizeof s);
		s[1].c = fx_mix(c, 0xffffff, .30f);
		s[2].c = wm.sky == SK_STORM ? 0xa03cff : wm.sky == SK_DAY ? fx_mix(c, 0xff2d78, .45f) : fx_mix(c, 0x1b3fd0, .45f);
		for (int i = 0; i < 64; i++) {
			rgb_t v = grad(s, 4, i / 63.f);
			lut[i] = (uint32_t)v.r << 16 | (uint32_t)v.g << 8 | (uint32_t)v.b;
		}
	}
	float t = fx.t, yaw = fx.still ? .30f : .38f * sinf(t * .33f) + .05f * wm.kick, cy = cosf(yaw), sy = sinf(yaw), mid = st(214, 104), sweep = fmodf(t * .28f, 1.4f) * 900 - 480;
	/* the ground: a surface of points that carries the last seconds of the spectrum away from you */
	for (int r = 0; r < 26 && !fx.ring; r++)
		for (int k = 0; k < 64; k++) {
			float z = 40 + r * 26 - fmodf(t * 26, 26), x = (k - 31.5f) * 26, loud = r < 1 ? me_spec(k / 63.f) * wm.live : snd.hist[(snd.hop - r * 5) % SN_HIST][k < 20 ? 0 : k < 44 ? 1 : 2] * wm.live * (.4f + .6f * h2(k, 1)),
			      h = 26 * loud + 14 * vnoise(k * .23f, (z + t * 26) * .012f) * (1 + wm.wind), X = x * cy + z * sy, Z = -x * sy + z * cy, s = 760 / (760 + Z);
			int px = 400 + X * s, py = mid + (168 - h) * s;
			if ((unsigned)px < PW - 2 && (unsigned)py < (unsigned)rows - 2 && Z > -400) {
				int a = 256 * clampf((1 - z / 760) * (.30f + loud), 0, 1) * (1 - .6f * wm.haze);
				fx_span(px, px + 1, py, lut[LV_MIN(63, 14 + r * 2)], a);
				fx_span(px, px + 1, py + 1, lut[LV_MIN(63, 14 + r * 2)], a);
			}
		}
	float gust = 3 + 26 * wm.wind;
	for (int i = 0; i < li_n; i++) {
		float x = li[i].x, y = li[i].y - mid, z = li[i].z, seed = li[i].seed / 255.f, q = (x + 400) / PW, loud = me_spec(q) * wm.live;
		z = z * (.55f + 1.1f * loud) - 45;		   /* deeper where it is loud */
		if (seed > .90f) { /* some are carried off by the wind */
			float off = fmodf(seed * 97 + t * .35f, 1);
			x += wm.wx * gust * off * 3, y += (sinf(seed * 40 + off * 5) * 9 - 6 * off) * (.4f + wm.wind), z += 30 * off;
		}
		float X = x * cy + z * sy, Z = -x * sy + z * cy, s = 760 / (760 + Z), dist = fabsf(X - sweep);
		int px = 400 + X * s, py = mid + y * s;
		if ((unsigned)px >= PW - 2 || (unsigned)py >= (unsigned)rows - 2)
			continue;
		float scan = dist < 26 ? 1 - dist / 26 : 0, a = (li[i].z ? .62f : li[i].edge ? 1 : .85f) * (1 - .35f * wm.haze * seed);
		int tone = clampf(li[i].z * .62f - 20 * scan - 10 * wm.kick + (li[i].edge ? 0 : 7), 0, 63);
		uint32_t c = wm.bolt > .2f ? 0xffffff : lut[tone];
		fx_span(px, px + 1, py, c, a * 256);
		fx_span(px, px + (li[i].edge && !li[i].z), py + 1, c, a * 256);
	}
	int drops = wm.wet * 210 + wm.white * 190;
	for (int k = 0; k < drops; k++) { /* rain gives echoes too */
		float z = h2(k, 2) * 500 - 180, s = 760 / (760 + z), v = wm.white ? 34 : 560, y0 = h2(k, 1) * 500 + t * v, lap = floorf(y0 / 420), y = (y0 - lap * 420) * s,
		      x = 400 + (h2(k, (int)lap + 4) - .5f) * 1000 * s;
		for (int i = 0; i < (wm.white ? 1 : 4); i++)
			if ((int)y + i * 5 < rows - 2)
				fx_rect(x + wm.wx * wm.wind * i * 3, y + i * 5, 2, 2, lut[(int)clampf((z + 180) * .09f, 0, 50)], .8f - .18f * i);
	}
	fx_mark(0, 0, PW - 1, rows - 1);
}
static void lidar_layout(void)
{
	wm_foot("JetBrainsMono-ExtraBold", 24, 0xe9ecf5, 414);
}

/* ==== ENVELOPE: straight threads between points on a rim. Point k goes to point k times n, and n follows the sound. */
static void envelope_step(void)
{
	enum { PINS = 230 };
	static float n;
	wm_begin();
	wm_time((struct wm_type){"Light", st(268, 190), st(166, 116), st(54, 40), st(306, 174), 400, 0});
	wm_move(3, 0);
	wm_distance(24);
	int rows = st(404, 200);
	/* each kind of weather has its own family of curves: the hearts, the many-leaved flowers, the nets */
	static const float base[SK_N] = {2, 3, 4, 7, 34, 6, 5, 11};
	static const uint32_t hue[SK_N][3] = {{0xff5a2a, 0xffb43a, 0xffe08a}, {0x4456ff, 0x8d7bff, 0xe8c878}, {0x6d8496, 0xa9b9c4, 0xe08a62}, {0x1277a8, 0x2fc3cf, 0xaef2f0},
					      {0x7a2cff, 0xd44dff, 0xe9ff66}, {0x74b2f0, 0xcfe6ff, 0xffffff}, {0x7d8a88, 0xb0b5ac, 0xdcd3bd}, {0x13a374, 0x7fdc7c, 0xf1ee8c}};
	n = fx.still ? base[wm.sky] : base[wm.sky] + .5f * sinf(fx.t * (.05f + .1f * wm.wind)) + .10f * wm.mid;
	float t = fx.t, cx = 400, cy = rows / 2.f, rx = 392, ry = rows / 2.f - 4, pin[PINS + 1][2], turn = t * .02f;
	(void)turn;
#define PIN(q, x, y) \
	do { /* a rounded oblong that fills the screen; loud pitches push the rim inwards */ \
		float w = (q) * 2 * (float)M_PI / PINS - (float)M_PI / 2, c_ = cosf(w), s_ = sinf(w), e = powf(powf(fabsf(c_), 3.2f) + powf(fabsf(s_), 3.2f), -1 / 3.2f), \
		      in_ = 1 - .13f * me_spec(fabsf(fmodf((q) / PINS * 2, 2) - 1)) * wm.live; \
		x = cx + rx * c_ * e * in_, y = cy + ry * s_ * e * in_; \
	} while (0)
	for (int k = 0; k <= PINS; k++)
		PIN((float)k, pin[k][0], pin[k][1]);
	for (int k = 1; k < PINS; k++) {
		float to = fmodf(k * n, PINS), q = fabsf(k * 2.f / PINS - 1), x, y, loud = me_spec(1 - q) * wm.live, u = to - floorf(to);
		int i = to;
		x = mixf(pin[i][0], pin[i + 1][0], u), y = mixf(pin[i][1], pin[i + 1][1], u);
		uint32_t c = q < .5f ? fx_mix(hue[wm.sky][0], hue[wm.sky][1], q * 2) : fx_mix(hue[wm.sky][1], hue[wm.sky][2], q * 2 - 1);
		float drop = wm.wet > 0 ? expf(-6 * fmodf(h2(k, 3) + t * .8f, 1)) * wm.wet : 0; /* rain runs along single threads */
		wm_wire(pin[k][0], pin[k][1], x, y, c, fminf(.26f + .55f * loud + .5f * drop + .25f * wm.kick + .6f * fminf(wm.bolt, 1), 1), true);
	}
#undef PIN
	CREW(16) for (int y = 0; y < rows; y++) /* a quiet place for thin type */
		for (int x = 0; x < PW; x += 4) {
			v4f far = *(v4f *)&wm_far[LV_MIN(y, FE_H - 1)][x];
			if (far[0] > -16 || far[3] > -16)
				me_over(x, y, fx_v4(0x07080d), v_clamp((far + 15) * .09f) * .92f);
		}
	fx_mark(0, 0, PW - 1, rows - 1);
	wm_numerals(WM_GLOW, 0, rows, 0xffffff, fx_mix(0xffffff, temp_color(fx.celsius), .60f));
}
static void envelope_layout(void)
{
	wm_foot("Medium", 28, 0xffffff, 412);
}
