/*
 * Weather and music, fourth folder: Rule, Quad, Truchet, Film, Reeded, Isobar.
 * Small rules repeated many times, and optics. The weather picks the rule, the sound is what it is applied to.
 */
#pragma once

/* ==== RULE: every cell looks at three above it and decides. Eight answers make a rule; the weather has its own. == */
#define RU_PX 4
#define RU_W (PW / RU_PX)
#define RU_H 101
static const uint8_t ru_rule[SK_N] = {22, 18, 110, 30, 45, 90, 54, 62};
static void rule_step(void)
{
	static const uint32_t hue[SK_N][3] = {{0x9c2f1c, 0xf0762a, 0xffc861}, {0x2a2f86, 0x6a74e0, 0xe2cd8c}, {0x3b4853, 0x74858f, 0xd98058}, {0x0b4a62, 0x1f9cb0, 0x8cecea},
					      {0x43209c, 0x9544f2, 0xdcf556}, {0x3a6ea5, 0x8fc0e8, 0xffffff}, {0x535d5b, 0x8d958e, 0xcfc9b6}, {0x0b5c47, 0x2fae78, 0xd9ea78}};
	static uint8_t cell[128][RU_W]; /* 0 dead, or how loud it was here when the cell was born, 1..15 */
	static unsigned line, beats;
	static float run;
	static int since, look = -1;
	wm_begin();
	wm_time((struct wm_type){"Black", st(268, 184), st(164, 115), st(82, 56), st(306, 174), 400, 0});
	wm_move(4, 20);
	int rows = st(404, 200), rule = ru_rule[wm.sky];
	if (wm.enter || look != (int)wm.sky) {
		look = wm.sky;
		run = 128, line = since = 0;
		for (int x = 0; x < RU_W; x++)
			cell[line & 127][x] = rule == 90 || rule == 18 || rule == 22 ? x == RU_W / 2 || x == 37 || x == 151 : h2(x, 3) < .4f;
	}
	run += fx.still ? 0 : fx.dt * mixf(9 + 12 * wm.wind + 8 * wm.wet, 22 + 24 * wm.mid, wm.live);
	bool struck = snd.beats != beats;
	beats = snd.beats;
	for (; run >= 1; run--) {
		const uint8_t *a = cell[line & 127];
		uint8_t *b = cell[++line & 127];
		int alive = 0;
		for (int x = 0; x < RU_W; x++) {
			int at = (a[(x + RU_W - 1) % RU_W] > 0) << 2 | (a[x] > 0) << 1 | (a[(x + 1) % RU_W] > 0);
			int loud = 1 + 14 * clampf(mixf(.30f + .5f * vnoise(x * .06f, line * .05f), me_spec(x / (float)RU_W) * 1.1f, wm.live), 0, 1);
			b[x] = rule >> at & 1 ? loud : 0;
			alive += b[x] > 0;
		}
		bool crystal = rule == 90 || rule == 18 || rule == 22; /* grows in triangles out of single cells */
		if (crystal && (++since > 88 || (struck && wm.live > .2f && since > 15))) {
			since = 0;
			memset(b, 0, RU_W);
			for (int k = 0; k < 3 + (int)(3 * wm.live); k++)
				b[(int)((k + .15f + .7f * h2(line, k)) / (3 + (int)(3 * wm.live)) * RU_W)] = 15;
			alive = RU_W / 2;
		} else if (struck && wm.live > .2f) /* a beat drops in new cells */
			for (int k = 0; k < 4; k++)
				b[(int)(h2(beats, k) * RU_W)] ^= 15;
		struck = false;
		if (alive < 4 || alive == RU_W || h2(line, 9) < .02f)
			b[(int)(h2(line, 1) * RU_W)] ^= 9;
	}
	uint32_t out[256], in[256], ground = 0x08080d;
	for (int i = 0; i < 16; i++) {
		float q = i / 15.f;
		out[i] = i ? fx_mix(q < .5f ? fx_mix(hue[wm.sky][0], hue[wm.sky][1], q * 2) : fx_mix(hue[wm.sky][1], hue[wm.sky][2], q * 2 - 1), 0xffffff, .3f * wm.kick * q + .6f * fminf(wm.bolt, 1)) : ground;
		in[i] = i ? 0xffffff : fx_mix(hue[wm.sky][2], 0xffffff, .62f);
	}
	uint8_t(*at)[PW] = wm_b[0];
	int slip = run * RU_PX;
	for (int y = 0; y < rows; y++) { /* the newest line at the top */
		const uint8_t *c = cell[(line - (unsigned)((y + RU_PX - slip) / RU_PX)) & 127];
		if (y && (y - slip) % RU_PX) {
			memcpy(at[y], at[y - 1], PW);
			continue;
		}
		for (int x = 0; x < RU_W; x++)
			memset(&at[y][x * RU_PX], c[x], RU_PX);
	}
	wm_index((const uint8_t(*)[PW])at, rows, out, in);
}
static void rule_layout(void)
{
	wm_foot("JetBrainsMono-ExtraBold", 24, 0xf2f3f7, 412);
}

/* ==== QUAD: squares that split in four where something happens. Left is now, right is this time tomorrow. ======= */
static void quad_paint(uint32_t *out, const struct sky_job *j)
{
	me_dark(out, j->dark_sky ? 0x0c0d12 : 0x16171c, j->dark_sky ? 0x0c0d12 : 0x16171c);
}
static uint8_t qu_full[4][40][80]; /* per size: 0 outside the time, 1 across its edge, 2 inside */
static void quad_cell(uint8_t (*at)[PW], int level, int cx, int cy, float epoch)
{
	int size = 80 >> level, x = cx * size, y = cy * size, kind = qu_full[level][cy][cx];
	float q = (x + size / 2) / (float)PW, up = 1 - (y + size / 2) / 400.f, luck = h2(cx * 7 + level * 131, cy * 13 + (int)epoch + level),
	      busy = mixf(.30f + .5f * ahead(q).pop * smooth(1, 0, up), 1.35f * me_spec(q) * (1.1f - .5f * up), wm.live);
	if (level < 3 && (kind == 1 || (luck < busy * (level ? .75f : 1.25f) && kind == 0))) {
		for (int k = 0; k < 4; k++)
			quad_cell(at, level + 1, cx * 2 + (k & 1), cy * 2 + (k >> 1), epoch);
		return;
	}
	/* which colour: the drift of the weather runs through them */
	float t = fx.t, move = wm.sky == SK_WIND ? x * .006f * (wm.wx < 0 ? 1 : -1) + t * (.4f + wm.wind) : wm.wet > 0 ? h2(cx, level) * 3 - y * .005f + t * .55f : t * .12f + h2(cx, cy + level * 50),
	      wave = .5f + .5f * sinf((move + h2(cx + 11, cy)) * 6.283f);
	int tone = wm.white > 0 && h2(cx + level, cy * 3) < smooth(.75f, 0, up) ? 15 : 1 + (int)(wave * 5.99f) + (h2(cx + 3, cy + level * 9) < .30f ? 7 : 0);
	int gap = level < 2 ? 2 : 1, v = tone * 16 + LV_MIN((int)(q * 16), 15);
	for (int j = y + gap; j < y + size; j++)
		memset(&at[j][x + gap], v, size - gap);
}
static void quad_step(void)
{
	static const uint32_t hue[SK_N][6] = {{0x7a1f2b, 0xb8322c, 0xe65c2b, 0xf28f2e, 0xf6bd45, 0x24506b}, {0x12163a, 0x1e2660, 0x33409a, 0x4f5fc8, 0x8a83d8, 0x0d1026},
					      {0x2a323a, 0x3c4751, 0x55636f, 0x74838e, 0x98a4aa, 0x8a5a48}, {0x07303f, 0x0b4a60, 0x116c86, 0x2193a6, 0x54bcc4, 0x0a2230},
					      {0x1c1040, 0x351c78, 0x5a2bc0, 0x8544ee, 0xc6e04a, 0x120a28}, {0x27507c, 0x4078aa, 0x68a0cd, 0x9cc6e4, 0xc8e0f0, 0x1c3a5c},
					      {0x3c4444, 0x515a59, 0x6b7471, 0x868d87, 0xa6a99f, 0x5d5548}, {0x07382e, 0x0d5a48, 0x178064, 0x36a878, 0x9acb62, 0x0a2a24}};
	static float epoch, held;
	wm_begin();
	bool fresh = wm_time((struct wm_type){"Black", st(272, 186), st(166, 116), st(82, 56), st(306, 174), 400, 0});
	int rows = st(400, 200);
	if (fresh || wm.enter)
		for (int l = 0, size = 80; l < 4; l++, size /= 2)
			for (int cy = 0; cy < 400 / size; cy++)
				for (int cx = 0; cx < PW / size; cx++) {
					int on = 0, n = 0;
					for (int j = size / 8; j < size; j += LV_MAX(size / 8, 2))
						for (int i = size / 8; i < size; i += LV_MAX(size / 8, 2), n++)
							on += wm_in[cy * size + j][cx * size + i] > 127;
					qu_full[l][cy][cx] = !on ? 0 : on == n ? 2 : 1;
				}
	held += fx.dt;
	float now = wm_epoch(2.4f);
	if (now != epoch && held > .24f)
		epoch = now, held = 0;
	uint8_t(*at)[PW] = wm_b[0];
	memset(at, 0, rows * PW);
	for (int cy = 0; cy < rows / 80 + (rows % 80 > 0); cy++)
		for (int cx = 0; cx < 10; cx++)
			quad_cell(at, 0, cx, cy, epoch);
	uint32_t out[256], in[256], hour[16];
	for (int i = 0; i < 16; i++)
		hour[i] = temp_color(ahead((i + .5f) / 16).c);
	for (int v = 0; v < 256; v++) { /* half of the squares have the weather's colours, half the temperature of their hour */
		int tone = v >> 4, h = v & 15;
		float loud = mixf(1, .62f + .75f * me_spec((h + .5f) / 16), wm.live);
		uint32_t c = tone == 15 ? 0xf4faff : tone < 7 ? hue[wm.sky][LV_MAX(tone - 1, 0)] : fx_mix(hue[wm.sky][(tone - 7) % 6], hour[h], .30f + .08f * (tone - 7));
		out[v] = tone ? fo_scale(c, fminf(loud, 1.15f) * (wm.white > 0 && tone < 15 ? .7f : .86f) + .5f * fminf(wm.bolt, 1)) : 0x101116;
		in[v] = tone ? fx_mix(c, 0xffffff, .88f) : fx_mix(hue[wm.sky][2], 0xffffff, .55f);
	}
	wm_index((const uint8_t(*)[PW])at, rows, out, in);
}
static void quad_layout(void)
{
	wm_foot("SemiBold", 28, 0xf4f5f8, 410);
}

/* ==== TRUCHET: one tile with two arcs, laid either way. Snow makes them close to circles, wind lines them up. ==== */
#define TC_S 50
static void truchet_paint(uint32_t *out, const struct sky_job *j)
{
	static const uint32_t g[SK_N] = {0xf5e8cd, 0x0e1230, 0xd9dcda, 0xe3efec, 0x150e24, 0xdbe9f3, 0xd3d3ca, 0xecf1da};
	wm_flat(out, g[wm_job_sky(j)], 0);
}
static void truchet_step(void)
{
	static const uint32_t hue[SK_N][5] = { /* ground, core, sleeve, the time, its ground */
	    {0xf5e8cd, 0xe8472b, 0xf7b23b, 0x1c1b22, 0x4a2430}, {0x0e1230, 0x5b6ae0, 0x2b3585, 0xf7ead0, 0xf2c66a}, {0xd9dcda, 0x7b8a96, 0xb4bfc3, 0x1c2228, 0x47535d},
	    {0xe3efec, 0x2b9bb0, 0x9ad3d3, 0x06283a, 0x0f4d68}, {0x150e24, 0x7a3df0, 0x3a1f86, 0xf6f2ff, 0xe4fa55}, {0xdbe9f3, 0xffffff, 0x8fbbdc, 0x14365a, 0x2f6296},
	    {0xd3d3ca, 0xa0a79f, 0xbfc2b8, 0x2c3233, 0x55605e}, {0xecf1da, 0x2fa877, 0xe3cf58, 0x0a3328, 0x136149}};
	static uint8_t tile[TC_S][TC_S], turned[TC_S][TC_S], want[9][16];
	static float angle[9][16];
	static float seen;
	wm_begin();
	wm_time((struct wm_type){"Black", st(272, 186), st(166, 116), st(84, 56), st(306, 174), 400, 0});
	wm_move(5, 0);
	int rows = st(404, 200);
	if (!tile[25][25])
		for (int y = 0; y < TC_S; y++)
			for (int x = 0; x < TC_S; x++) {
				float a = fabsf(hypotf(x + .5f, y + .5f) - TC_S / 2.f), b = fabsf(hypotf(TC_S - x - .5f, TC_S - y - .5f) - TC_S / 2.f);
				tile[y][x] = LV_MAX(fminf(fminf(a, b) * 8, 255), 1);
				turned[x][TC_S - 1 - y] = tile[y][x];
			}
	float epoch = wm_epoch(wm.sky == SK_STORM ? .5f : 1.6f);
	bool again = epoch != seen || wm.enter;
	seen = epoch;
	for (int j = 0; j < 9; j++)
		for (int i = 0; i < 16; i++) {
			int calm = wm.sky == SK_SNOW || wm.sky == SK_DAY ? (i + j) & 1 : wm.sky == SK_WIND ? wm.wx > 0 : wm.wet > 0 ? i & 1 : h2(i, j * 3) < .5f; /* the weather's own order */
			if (again) {
				float loud = mixf(wm.sky == SK_CLOUD || wm.sky == SK_FOG ? .20f : .14f, .10f + .75f * me_spec((i + .5f) / 16), wm.live);
				want[j][i] = h2(i * 5 + j, epoch) < loud ? !calm : calm;
			}
			float to = want[j][i], *a = &angle[j][i];
			*a = wm.enter || fx.still ? to : *a < to ? fminf(*a + fx.dt * 4.5f, to) : fmaxf(*a - fx.dt * 4.5f, to);
		}
	uint8_t(*at)[PW] = wm_b[0];
	CREW(1) for (int j = 0; j < (rows + TC_S - 1) / TC_S; j++)
		for (int i = 0; i < 16; i++) {
			float a = angle[j][i];
			if (a <= 0 || a >= 1) {
				for (int y = 0; y < TC_S && j * TC_S + y < rows; y++)
					memcpy(&at[j * TC_S + y][i * TC_S], a > 0 ? turned[y] : tile[y], TC_S);
				continue;
			}
			a = a * a * (3 - 2 * a) * (float)M_PI / 2;
			int c = cosf(a) * 65536, s = sinf(a) * 65536;
			for (int y = 0; y < TC_S && j * TC_S + y < rows; y++) {
				int u = -25 * c + (y - 25) * s + (25 << 16), v = 25 * s + (y - 25) * c + (25 << 16);
				for (int x = 0; x < TC_S; x++, u += c, v -= s) {
					int U = u >> 16, V = v >> 16;
					at[j * TC_S + y][i * TC_S + x] = (unsigned)U < TC_S && (unsigned)V < TC_S ? tile[V][U] : 255;
				}
			}
		}
	uint32_t out[256], in[256];
	const uint32_t *c = hue[wm.sky];
	float t = fx.t, core = mixf(4.6f + .5f * sinf(t * .8f), 2.6f + 5.5f * wm.bass + 1.2f * wm.kick, wm.live), sleeve = core + mixf(4.6f, 3 + 4 * wm.mid, wm.live);
	uint32_t lit = fx_mix(c[1], 0xffffff, .8f * fminf(wm.bolt, 1)), ring = fx_mix(c[2], temp_color(fx.celsius), .22f);
	for (int i = 0; i < 256; i++) { /* the arcs in section: widths follow the bass */
		float d = i / 8.f, a = clampf(core - d + .5f, 0, 1), b = clampf(sleeve - d + .5f, 0, 1), e = clampf(.9f - fabsf(d - sleeve - 3.2f), 0, 1);
		out[i] = fx_mix(fx_mix(fx_mix(c[0], c[2], e * .8f), ring, b), lit, a);
		in[i] = fx_mix(fx_mix(c[3], c[4], b * .55f), c[3], a);
	}
	wm_index((const uint8_t(*)[PW])at, rows, out, in);
}
static void truchet_layout(void)
{
	static const uint32_t type[SK_N] = {0x1c1b22, 0xf7ead0, 0x1c2228, 0x06283a, 0xf6f2ff, 0x14365a, 0x2c3233, 0x0a3328};
	wm_foot("Bold", 28, type[wm_job_sky(&(struct sky_job){.kind = fx.kind, .dark_sky = fx.dark_sky})], 412);
}

/* ==== FILM: a soap film between you and the sky. Its thickness is its colour, worked out from the light. ========= */
static void film_step(void)
{
	static uint32_t out[1024], in[1024];
	static int look = -1;
	static float ring[6][3];
	static unsigned beats;
	static float owed;
	wm_begin();
	wm_time((struct wm_type){"Archivo-Black", st(230, 156), st(168, 117), st(76, 52), st(302, 162), 400, 0});
	wm_move(6, 0);
	int rows = st(FH, 100), want = wm.sky + 10 * (int)(fx.celsius / 3) + 1000 * fx.dark_sky;
	if (look != want) {
		look = want;
		float grey = fmaxf(.75f * wm.haze, wm.sky == SK_CLOUD ? .62f : wm.white > 0 ? .55f : .30f), dim = fx.dark_sky ? .50f : 1;
		uint32_t air = wm.wet > 0 ? 0x4fa8c8 : wm.white > 0 ? 0xe6f2ff : wm.sky == SK_STORM ? 0x7a4df0 : temp_color(fx.celsius);
		for (int i = 0; i < 1024; i++) { /* 70 .. 520 nm: light from the back meets light from the front half a wave late */
			float d = 70 + 450 * i / 1023.f, v[3];
			static const float wave[3] = {640, 535, 452};
			for (int k = 0; k < 3; k++) {
				float s = sinf(2 * (float)M_PI * 1.33f * d / wave[k]);
				v[k] = fx.dark_sky ? .05f + .95f * s * s : .16f + .84f * sqrtf(s * s + .01f);
			}
			float mean = (v[0] + v[1] + v[2]) / 3;
			uint32_t c = 0;
			for (int k = 0; k < 3; k++)
				c = c << 8 | (uint32_t)(255 * clampf(mixf(v[k], mean, grey) * dim, 0, 1));
			out[i] = fx_mix(c, air, .14f);
			in[i] = fx.dark_sky ? fx_mix(0xffffff, c, .14f) : fx_mix(0x0a0a10, c, .10f);
		}
	}
	if (snd.beats != beats) {
		beats = snd.beats;
		if (wm.live > .2f) {
			float *r = ring[beats % 6];
			r[0] = FW * h2(beats, 1), r[1] = rows * h2(beats, 2), r[2] = 1;
		}
	}
	owed += fx.dt * wm.wet * 2.2f * (1 - wm.live);
	if (owed > 1) { /* rain touches it */
		owed = 0;
		float *r = ring[(int)(h2(fx.t * 99, 1) * 6) % 6];
		r[0] = FW * h2(fx.t * 99, 2), r[1] = rows * h2(fx.t * 99, 3), r[2] = 1;
	}
	for (int k = 0; k < 6; k++)
		ring[k][2] = ring[k][2] > 0 ? ring[k][2] + fx.dt * 150 : 0;
	float t = fx.t * (.018f + .05f * wm.wind), slant = wm.wx * wm.wind * .5f, thin = .50f + .10f * sinf(fx.t * .07f) + .10f * wm.bass, fold = .10f + .05f * wm.wind + .07f * wm.mid;
	CREW(8) for (int y = 0; y < rows; y++) {
		v4f Y = {y, y, y, y};
		float sag = .55f * (y / (float)rows - .5f); /* it drains downwards */
		for (int x = 0; x < FW; x += 4) {
			v4f X = {x, x + 1, x + 2, x + 3}, u = X * .0021f + Y * .0008f * slant, v = Y * .0032f;
			v4f a = v_sin(v * 1.1f + t + v_sin(u * 1.3f - t) * .30f), b = v_sin(u * 1.2f - t * 1.4f + a * .26f), c = v_sin(v * 2.1f + u * .9f + b * .34f + t * .8f), d = v_sin(u * 3.1f - v * 1.4f + c * .22f - t * 2);
			v4f h = thin + sag + a * fold + b * .12f + c * .09f + d * .035f;
			for (int k = 0; k < 6; k++)
				if (ring[k][2] > 0 && ring[k][2] < 260) {
					v4f dx = X - ring[k][0], dy = Y - ring[k][1], r = v_sqrt(dx * dx + dy * dy + 1) - ring[k][2], near = v_clamp(1 - v_abs(r) * (1 / 26.f));
					h += near * near * v_sin(r * (1 / 26.f)) * (.16f * (1 - ring[k][2] / 260));
				}
			/* fold it back at the ends, so that no edge shows */
			h = 1 - v_abs(1 - v_abs(h));
			wm_put(x, y, h);
		}
	}
	wm_blit(rows, out, in);
	if (wm.bolt > .1f)
		wm_digits(0, rows * 2, 0xffffff, .5f * fminf(wm.bolt, 1));
}
static void film_layout(void)
{
	wm_corners("Archivo-Black", 24, fx.dark_sky ? 0xffffff : 0x0a0a10, 30, 418);
}

/* ==== REEDED: the sky behind fluted glass. The sun stands where it stands, each rod is a band of the sound. ====== */
#define RE_W 16 /* of a rod, in half pixels */
static void reeded_step(void)
{
	static const uint32_t sky[SK_N][4] = { /* above, below, sun, clouds */
	    {0x2f7fd6, 0xffb37a, 0xffe27a, 0xff6a4d}, {0x080c2a, 0x2c2f78, 0xf4dfa0, 0x5b47b8}, {0x59666f, 0xa9b1b3, 0xe8e2d2, 0x37424b}, {0x0b2b40, 0x2c7f93, 0x9be0e0, 0x0a4a66},
	    {0x120a2a, 0x3b2380, 0xe7ff66, 0x7a35d8}, {0x7fa9cd, 0xe6f1f8, 0xffffff, 0x9db4e6}, {0x868f8d, 0xc4c4b8, 0xe9e3d0, 0xa2a89f}, {0x0c5c5c, 0x9fd49a, 0xf6ef9c, 0x18937f}};
	static float swell[FW / RE_W];
	wm_begin();
	wm_time((struct wm_type){"Bold", st(280, 190), st(174, 116), st(56, 40), st(318, 176), 400, 0});
	wm_move(5, 0);
	enum { BANDS = 61 };
	static float thin[BANDS][3][FW + 8] __attribute__((aligned(16)));
	int rows = st(FH, 100), n = rows / 4 + 1;
	float t = fx.t, up = sinf(clampf(fx.day, 0, 1) * (float)M_PI);
	const uint32_t *s = sky[wm.sky];
	struct {
		float x, y, r, a;
		rgb_t c;
	} blob[6];
	blob[0].x = FW * (.10f + .80f * fx.day), blob[0].y = FH * (.86f - .62f * up), blob[0].r = 58 + 34 * wm.bass, blob[0].a = 1.25f * (1 - .45f * wm.cloud), blob[0].c = hx(s[2]);
	for (int k = 1; k < 6; k++) { /* clouds go with the wind, and swell with their part of the sound */
		float go = t * (3 + 34 * wm.wind) * (wm.wx < 0 ? -1 : 1) + k * 173;
		blob[k].x = fmodf(go + 60000, FW + 240) - 120, blob[k].y = FH * (.16f + .15f * k) + 12 * sinf(t * .21f + k * 2);
		blob[k].r = 46 + 16 * (k & 1) + 46 * wm_bands(k * 2 + 2, k * 2 + 4) * wm.live;
		blob[k].a = (.40f + .55f * wm.cloud) * (.8f + .4f * wm.mid);
		blob[k].c = hx(k & 1 ? s[3] : fx_mix(s[3], temp_color(fx.celsius), .55f));
	}
	float bend[FW];
	for (int x = 0; x < FW; x++) { /* where the light at x comes from */
		int r = x / RE_W;
		float in = (x % RE_W + .5f) / (RE_W / 2.f) - 1;
		if (x % RE_W == 0) {
			float loud = mixf(.35f + .20f * sinf(t * .4f + r * .5f), me_spec((r + .5f) / (FW / RE_W)) * 1.2f, wm.live);
			swell[r] += (loud - swell[r]) * (fx.still || wm.enter ? 1 : fminf(fx.dt * (loud > swell[r] ? 16 : 4), 1));
		}
		bend[x] = (r + .5f) * RE_W - in * (22 + 64 * swell[r]) + 6 * wm.wet * sinf(t * 2 + r * 1.7f);
	}
	rgb_t a = hx(s[0]), b = hx(s[1]);
	CREW(8) for (int j = 0; j < n; j++) {
		float y = j * 4, q = smooth(0, FH, y);
		rgb_t base = mixc(a, b, q);
		for (int x = 0; x < FW; x += 4) {
			v4f X = *(v4f *)&bend[x], c[3] = {{base.r, base.r, base.r, base.r}, {base.g, base.g, base.g, base.g}, {base.b, base.b, base.b, base.b}};
			for (int k = 5; k >= 0; k--) {
				float dy = (y - blob[k].y) * (k ? 1.9f : 1), inv = 1 / (blob[k].r * blob[k].r);
				v4f dx = X - blob[k].x, d = 1 + (dx * dx + dy * dy) * inv, w = v_clamp(blob[k].a / (d * d));
				c[0] += (blob[k].c.r - c[0]) * w, c[1] += (blob[k].c.g - c[1]) * w, c[2] += (blob[k].c.b - c[2]) * w;
			}
			for (int k = 0; k < 3; k++)
				*(v4f *)&thin[j][k][x] = c[k];
		}
	}
	static float shade[FW + 8];
	for (int x = 0; x < FW; x++) { /* round rods: a dark seam, a line of light on the left */
		float in = (x % RE_W + .5f) / (RE_W / 2.f) - 1, sw = swell[x / RE_W];
		shade[x] = (1.02f - .34f * in * in * in * in) + (.16f + .30f * sw * wm.live) * expf(-(in + .52f) * (in + .52f) * 26) + .5f * fminf(wm.bolt, 1);
	}
	CREW(16) for (int y = 0; y < rows; y++) {
		float u = (y & 3) * .25f;
		const float(*p)[FW + 8] = thin[y / 4], (*q)[FW + 8] = thin[LV_MIN(y / 4 + 1, n - 1)];
		for (int x = 0; x < FW; x += 4) {
			v4f k = *(v4f *)&shade[x];
			v4u c = {0};
			for (int i = 0; i < 3; i++) {
				v4f v = v_mix(*(v4f *)&p[i][x], *(v4f *)&q[i][x], (v4f){u, u, u, u}) * k + (.25f + .5f * ((y ^ x >> 2) & 1));
				v = v_clamp(v * (1 / 255.f)) * 255;
				c = c << 8 | (v4u)__builtin_convertvector(v, v4i);
			}
			*(v4u *)&wm_c[y][x] = c;
		}
	}
	int drops = wm.wet * 46 + wm.white * 40; /* drops run down the glass, snow lies on the other side */
	for (int k = 0; k < drops; k++) {
		int r = h2(k, 1) * (FW / RE_W);
		float v = wm.white ? 12 + 9 * h2(k, 2) : 26 + 90 * h2(k, 2), y0 = h2(k, 3) * 400 + t * v, lap = floorf(y0 / (rows + 30)), y = y0 - lap * (rows + 30) - 20, len = wm.white ? 3 : 8 + 22 * h2(k, 4);
		int x = (r + .2f + .6f * h2(k, (int)lap + 6)) * RE_W;
		for (int i = 0; i < len; i++)
			if (y + i >= 0 && y + i < rows)
				for (int w = 0; w < 2; w++)
					wm_c[(int)y + i][LV_MIN(x + w, FW - 1)] = dy_mix(wm_c[(int)y + i][LV_MIN(x + w, FW - 1)], 0xffffff, wm.white ? 190 : 30 + 130 * i / len);
	}
	wm_blit_rgb(rows);
	uint8_t pale[PW];
	for (int x = 0; x < PW; x++)
		pale[x] = 255 * clampf(.80f + (shade[x / 2] - .85f) * .9f, .70f, 1);
	CREW(16) for (int y = 0; y < rows * 2; y++) { /* the time is ground into the rods and takes their light */
		const uint8_t *m = wm_in[y];
		uint8_t both[PW] __attribute__((aligned(16)));
		for (int x = 0; x < PW; x++)
			both[x] = m[x] * pale[x] >> 8;
		fx_row(0, y, PW, wm.white > 0 ? 0x1b3f66 : 0xffffff, both, 257, false);
	}
}
static void reeded_layout(void)
{
	wm_corners("SemiBold", 28, fx.kind == WK_SNOW ? 0x1b3f66 : 0xffffff, 26, 420);
}

/* ==== ISOBAR: a weather chart. The stronger the wind, the closer the lines, as on real ones. ===================== */
static const uint32_t is_ink[SK_N][4] = { /* low ground, high ground, lines, type */
    {0xdfe9d8, 0xfbe3b4, 0xb5633a, 0x2a1d18}, {0x0a1024, 0x1b2550, 0x5f74c8, 0xf2ecd8}, {0xcfd5d7, 0xe6e6e0, 0x7d8a94, 0x1e252c}, {0xc6dfe4, 0xe6efe9, 0x2c7f9c, 0x0a2c3e},
    {0x120c22, 0x2b1c55, 0x8458e0, 0xf4f0ff}, {0xdbe8f2, 0xffffff, 0x6f9fc6, 0x16365a}, {0xcfcfc6, 0xe2e0d6, 0x909890, 0x2e3535}, {0xd3e8d2, 0xf2f3cf, 0x2f9470, 0x0b3a2d}};
static void isobar_paint(uint32_t *out, const struct sky_job *j)
{
	wm_flat(out, is_ink[wm_job_sky(j)][0], 0);
}
static void isobar_step(void)
{
	static float roll;
	wm_begin();
	wm_time((struct wm_type){"Bold", st(286, 192), st(178, 118), st(56, 40), st(330, 178), 400, 0});
	wm_move(4, 0);
	wm_distance(20);
	const uint32_t *c = is_ink[wm.sky];
	int rows = st(404, 200);
	roll += fx.dt * (.010f + .05f * wm.wind);
	float t = roll, many = 7 + 13 * wm.wind + 2 * wm.bass, tilt = wm.wx * wm.wy;
	float bump[3][3]; /* pressure that comes and goes with bass, middle and treble */
	for (int k = 0; k < 3; k++) {
		bump[k][0] = FW * (.2f + .3f * k + .10f * sinf(t * 5 + k * 2)), bump[k][1] = rows * .25f * (1 + .6f * sinf(t * 7 + k * 4));
		bump[k][2] = (k == 0 ? .30f * wm.bass : k == 1 ? -.30f * wm.mid : .34f * wm.high) + .05f * sinf(fx.t * .5f + k);
	}
	int half = rows / 2 + 1;
	CREW(8) for (int y = 0; y < half; y++) {
		v4f Y = {y, y, y, y};
		for (int x = 0; x < FW + 4; x += 4) {
			v4f X = {x, x + 1, x + 2, x + 3}, u = X * .0026f, v = Y * .0040f + X * .0007f * tilt;
			v4f a = v_sin(u + v_sin(v * 1.2f + t) * .20f - t), b = v_sin(v * 1.5f + t * .8f + a * .16f), d = v_sin(u * 2.3f + v * 1.8f - t * 1.6f + b * .14f), h = .5f + a * .20f + b * .20f + d * .07f;
			for (int k = 0; k < 3; k++) {
				v4f dx = X - bump[k][0], dy = Y - bump[k][1];
				h += bump[k][2] / (1 + (dx * dx + dy * dy * 1.6f) * (1 / 2600.f));
			}
			*(v4f *)&wm_v[0][y][x] = h * many;
		}
	}
#define ROW(to, y) \
	do { /* one full row out of the half-size field */ \
		const float *p = wm_v[0][LV_MIN((y) / 2, half - 1)], *q = wm_v[0][LV_MIN(((y) + 1) / 2, half - 1)]; \
		for (int x = 0; x < PW + 4; x += 2) { \
			float l = (p[x / 2] + q[x / 2]) * .5f, r = (p[x / 2 + 1] + q[x / 2 + 1]) * .5f; \
			to[x] = l, to[x + 1] = (l + r) * .5f; \
		} \
	} while (0)
	uint32_t low = c[0], high = fx_mix(c[1], temp_color(fx.celsius), .10f), line = c[2];
	v4u tone[2] = {fx_v4(low), fx_v4(high)};
	CREW(1) for (int top = 0; top < rows; top += 16) {
		float f[2][PW + 8] __attribute__((aligned(16)));
		ROW(f[0], top);
		for (int y = top; y < LV_MIN(top + 16, rows); y++) {
			float *now = f[y & 1], *next = f[~y & 1];
			ROW(next, y + 1);
			for (int x = 0; x < PW; x += 4) {
				v4f h = *(v4f *)&now[x], gx = *(v4f *)&now[x + 1] - h, gy = *(v4f *)&next[x] - h, at = v_floor(h + .5f), away = v_abs(h - at), slope = v_sqrt(gx * gx + gy * gy + 1e-6f);
				v4i n = __builtin_convertvector(at + 400, v4i), fourth = (n & 3) == 0;
				v4f wide = (v4f)(((v4i)(v4f){1.35f, 1.35f, 1.35f, 1.35f} & fourth) | ((v4i)(v4f){.62f, .62f, .62f, .62f} & ~fourth)); /* every fourth is bold */
				v4f a = v_clamp(wide + .5f - away / slope) * (.88f - .25f * wm.haze), k = v_clamp(v_floor(h) * (1 / many));
				v4u v = wm_blend(wm_blend(tone[0], tone[1], v_alpha(k)), fx_v4(line), v_alpha(a));
				const v4f *far = (const v4f *)&wm_far[LV_MIN(y, FE_H - 1)][x];
				if ((*far)[0] > -9 || (*far)[3] > -9) /* lines stop short of lettering, as on charts */
					v = wm_blend(v, fx_v4(fx_mix(low, high, .5f)), v_alpha((*far + 8) * .5f));
				wm_store(x, y, v);
			}
		}
	}
#undef ROW
	if (wm.wet > 0 && !fx.ring) { /* a front: teeth for cold air coming in, half moons for warm */
		bool cold = fx.celsius < 14 || wm.sky == SK_STORM;
		uint32_t ink = cold ? (wm.sky == SK_STORM ? 0xe9ff5a : 0x1d5fd0) : 0xd8432f;
		float px = 0, py = 0, amp = 10 + 26 * wm.bass, base = 372;
		for (int i = 0; i <= 40; i++) {
			float x = i * 20, y = base + amp * sinf(x * .008f + fx.t * .5f) + 10 * me_spec(i / 40.f) * wm.live * sinf(i * 1.3f + fx.t * 3);
			if (i)
				fx_line(px, py, x, y, 3.4f, ink, 1);
			if (i % 4 == 2) {
				float dx = x - px, dy = y - py, l = hypotf(dx, dy), ux = dx / l, uy = dy / l, r = 11 + 5 * wm.kick;
				if (cold)
					fx_poly((float[]){x - ux * r, y - uy * r, x + ux * r, y + uy * r, x + uy * r * 1.5f, y - ux * r * 1.5f}, 3, ink, 1);
				else {
					float p[24];
					for (int k = 0; k < 12; k++) {
						float w = k / 11.f * (float)M_PI, ca = cosf(w) * r, sa = sinf(w) * r;
						p[k * 2] = x + ux * ca + uy * sa, p[k * 2 + 1] = y + uy * ca - ux * sa;
					}
					fx_poly(p, 12, ink, 1);
				}
			}
			px = x, py = y;
		}
	}
	int fall = wm.white * 70; /* snow is drawn as charts do it, with small stars */
	for (int k = 0; k < fall; k++) {
		float y = fmodf(h2(k, 1) * 460 + fx.t * (12 + 14 * h2(k, 2)), 460) - 20, x = h2(k, 3) * PW + 10 * sinf(fx.t * .7f + k), r = 4 + 3 * h2(k, 4);
		if (y > 6 && y < rows - 8 && x > 6 && x < PW - 8 && wm_far[LV_MIN((int)y, FE_H - 1)][(int)x] < -12)
			for (int i = 0; i < 3; i++) {
				float w = i * 1.0472f + .5f + fx.t * .1f;
				fx_line(x - r * cosf(w), y - r * sinf(w), x + r * cosf(w), y + r * sinf(w), 1.6f, line, .9f);
			}
	}
	uint32_t ink = c[3];
	if (!fx.ring && wx_hours.n > 18 && !info_top()) /* stations: the next hours */
		for (int k = 0; k < 5; k++) {
			int h = k * 4;
			struct tm at;
			localtime_r(&wx_hours.h[h].t, &at);
			char s[40];
			if (!k)
				snprintf(s, sizeof s, "Now %d\xc2\xb0", wx_hours.h[h].temp);
			else if (time_12h)
				snprintf(s, sizeof s, "%d %s %d\xc2\xb0", (at.tm_hour + 11) % 12 + 1, at.tm_hour >= 12 ? "PM" : "AM", wx_hours.h[h].temp);
			else
				snprintf(s, sizeof s, "%02d:00 %d\xc2\xb0", at.tm_hour, wx_hours.h[h].temp);
			float x = 34 + k * 154, y = 50 + 16 * (k & 1), w = text_width("SemiBold", 22, s);
			fx_rect(x + 11, y - 24, w + 12, 32, fx_mix(low, high, .5f), .86f);
			fx_disc(x, y - 8, 6, ink, 1);
			fx_disc(x, y - 8, 3.4f, temp_color(*temp_unit == 'F' ? (wx_hours.h[h].temp - 32) / 1.8f : wx_hours.h[h].temp), 1);
			fx_text("SemiBold", 22, s, x + 16, y, 0, ink, 1);
		}
	wm_numerals(WM_RINGS, 0, rows, ink, fx_mix(ink, temp_color(fx.celsius), .60f));
	fx_mark(0, 0, PW - 1, rows - 1);
}
static void isobar_layout(void)
{
	wm_foot("SemiBold", 28, is_ink[wm_job_sky(&(struct sky_job){.kind = fx.kind, .dark_sky = fx.dark_sky})][3], 412);
}
