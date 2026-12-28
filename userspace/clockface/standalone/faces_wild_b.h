/* The wild versions, second part: Phase, Scope, Ferrofluid, Groove, Sand, Knit, Vanes, Murmuration. */
#pragma once

/* ==== PHASE: a map of the mix on a lattice of diamonds. Upwards is pitch. Each row reaches to the left as far as ====
 * the left channel is loud, to the right likewise, and glows where the sound sits between them. White: the raw stereo field. */
static void phase2_step(void)
{
	static float in[PS_ROWS][PS_COLS], now_[PS_ROWS][PS_COLS];
	static char shown[6];
	static bool rang;
	static float wave[3];
	static unsigned seen;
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
	}
	ps_enter(2);
	int rows = st(PS_ROWS - 4, 29);
	float live = snd.live, cool = expf(-fx.dt * 9), cy = st(200, 104), size = st(196, 100);
	if (seen != ear.kicks && live > .3f)
		wave[ear.kicks % 3] = fx.t;
	seen = ear.kicks;
	for (int r = 0; r < rows; r++) {
		float q = 1 - (r + .5f) / rows, l = ear_side(q, 0), v = ear_side(q, 1), at = q * (EA_N - 1), pan = ear.pan[(int)at], loud = fmaxf(l, v),
		      sit = 28.5f + 27 * (pan < 0 ? -1 : 1) * powf(fabsf(pan), .6f), tl = 28.5f - 28.5f * powf(l, 1.4f), tr = 28.5f + 28.5f * powf(v, 1.4f);
		for (int c = 0; c < PS_COLS; c++) {
			float *h = &ps_heat[r][c], here = c + (r & 1) * .5f, a = clampf((here - tl) * .8f, 0, 1) * clampf((tr - here) * .8f, 0, 1) * (.16f + .5f * loud * loud), spot = loud * clampf(1.5f - fabsf(here - sit) / (1.5f + 2.5f * loud), 0, 1);
			*h = fmaxf(*h * cool, fmaxf(a, spot));
			ps_lean[r][c] *= cool;
		}
	}
	for (int i = 0; i < SN_DOTS && live > .1f && !fx.still; i++) { /* mono stands upright */
		float l = snd.dot[i][0], v = snd.dot[i][1], x = 400 + (v - l) * 900, y = cy - (l + v) * size * .75f;
		int r = lroundf(y / PS_PY), c = lroundf((x - (r & 1) * PS_PX / 2.f) / PS_PX);
		if (r >= 0 && r < rows && c >= 0 && c < PS_COLS)
			ps_lean[r][c] = fminf(ps_lean[r][c] + .22f * live, 1);
	}
	rad_ready();
	float shift = 7 * fx.dt;
	uint32_t row_tint[PS_ROWS];
	for (int r = 0; r < rows; r++)
		row_tint[r] = tint(ear.hue + .62f * (1 - r / (float)rows));
	for (int r = 0; r < rows; r++) {
		int slip = h2(r / 4, ear.snares) < .5f ? lroundf((h2(r / 4, ear.snares + 3) - .5f) * 9 * ear.snare * ear.snare * ear.snare * live) : 0;
		for (int c = 0; c < PS_COLS; c++) {
			int from = LV_MIN(LV_MAX(c - slip, 0), PS_COLS - 1), x = c * PS_PX + (r & 1) * PS_PX / 2 - 7, y = r * PS_PY - 7;
			float *m = &now_[r][c], heat = ps_heat[r][c], dot = ps_lean[r][c], bump = 0, far = rad4[LV_MAX(y, 0)][LV_MIN(LV_MAX(x, 0) / 4, PW / 4 - 1)];
			*m += (in[r][from] - *m) * (fx.still ? 1 : slip ? .8f : fminf(shift * 2.4f, 1));
			for (int k = 0; k < 3 && live > .1f; k++) {
				float age = fx.t - wave[k], d = far - age * 720;
				if (age > 0 && age < .8f && fabsf(d) < 46)
					bump += (1 - fabsf(d) / 46) * (1 - age / .8f);
			}
			float big = mixf(1.6f + 10 * sqrtf(heat) + 5 * dot + 6 * bump, 13.0f + 3 * heat - 9 * bump, *m);
			if (big < 2.2f && *m < .1f)
				continue;
			uint32_t cold = fx_mix(fx_mix(0x12141d, row_tint[r], fminf(heat * 1.5f + bump * .5f, 1)), 0xffffff, fmaxf(dot, smooth(.75f, 1, heat) * .6f)),
				 col = fx_mix(cold, fx_mix(0xf4f6ff, row_tint[r], fminf(heat * .45f + bump * .5f, .75f)), *m);
			const uint8_t (*d)[16] = ps_dot[(int)clampf(big, 0, 16)];
			for (int j = 0; j < 15; j++)
				if (d[j][7])
					fx_row(x, y + j, 15, col, d[j], 257, false);
		}
	}
	fx_mark(0, 0, PW - 1, rows * PS_PY + 7);
}

/* ==== SCOPE: three beams, for bass, middle and treble, write the time and around it the ring and the knot their sound ====
 * makes. The screen films itself: what was written flies on, the bass towards you, the middle around, the treble away. */
static uint8_t sc_three[2][3][PH][PW] __attribute__((aligned(16)));
static void spot3(uint8_t (*to)[PW], float x, float y, const uint8_t *beam, int n) /* n is 16 or 32 */
{
	int X = lroundf(x) - n / 2, Y = lroundf(y) - n / 2;
	if (X < 0 || X > PW - n || Y < 0 || Y > PH - n)
		return;
	for (int j = 0; j < n; j++)
		for (int i = 0; i < n; i += 16) {
			v16 *p = (v16 *)&to[Y + j][X + i], a = *p, b = *(const v16 *)&beam[j * n + i], m = (v16)(a > b);
			*p = (a & m) | (b & ~m);
		}
}
static void scope_line(uint8_t (*to)[PW], const float (*p)[2], int n, const uint8_t *beam, float step)
{
	float all = 1;
	for (int i = 1; i < n; i++)
		all += hypotf(p[i][0] - p[i - 1][0], p[i][1] - p[i - 1][1]);
	step = fmaxf(step, all / 1500); /* a wild one gets dotted, it may not take longer */
	float left = 0;
	for (int i = 1; i < n; i++) {
		float len = hypotf(p[i][0] - p[i - 1][0], p[i][1] - p[i - 1][1]);
		for (; left < len; left += step)
			spot3(to, mixf(p[i - 1][0], p[i][0], left / len), mixf(p[i - 1][1], p[i][1], left / len), beam, 16);
		left -= len;
	}
}
static float soft(const float *w, int i)
{
	return (w[i] + 2 * (w[i + 2] + w[i + 4] + w[i + 6]) + w[i + 8]) * .16f;
}
static void scope2_step(void)
{
	static uint8_t fat[32 * 32], thin[16 * 16], bold[16 * 16], hot[32 * 32];
	static uint32_t lut[3][256];
	static int page;
	static float spin, flip = 1;
	static unsigned seen;
	if (!fat[16 * 33]) {
		for (int y = 0; y < 32; y++)
			for (int x = 0; x < 32; x++) {
				float d = hypotf(x - 16, y - 16);
				fat[y * 32 + x] = fmaxf(255 * clampf(5.2f - d, 0, 1), 95 * expf(-d / 4.6f) - 95 * expf(-15.5f / 4.6f));
				hot[y * 32 + x] = fmaxf(255 * clampf(7.2f - d, 0, 1), 150 * expf(-d / 5.5f) - 150 * expf(-15.5f / 5.5f));
			}
		for (int y = 0; y < 16; y++)
			for (int x = 0; x < 16; x++) {
				float d = hypotf(x - 8, y - 8);
				thin[y * 16 + x] = 235 * clampf(2.0f - d, 0, 1);
				bold[y * 16 + x] = fmaxf(245 * clampf(3.2f - d, 0, 1), 110 * clampf(1 - d / 7.5f, 0, 1));
			}
		static const uint32_t c[3] = {0xff2d48, 0x30ff86, 0x3c78ff};
		for (int b = 0; b < 3; b++)
			for (int i = 0; i < 256; i++)
				lut[b][i] = dim(c[b], i / 255.f);
	}
	float live = fx.still ? 0 : snd.live, h = st(214, 142), y0 = st(92, 32), cy = st(200, 104), k = h / 214, adv = 166 * k, gap = 58 * k, part[3] = {ear.low, ear.mids, ear.high}, punch[3] = {ear.kick, ear.snare, ear.hat};
	int last = fx.ring ? 236 : PH, first = time_12h && fx.now[0] == '0';
	if (seen != ear.snares && live > .2f)
		flip = -flip;
	seen = ear.snares;
	spin = fmodf(spin + fx.dt * (.25f + live * (.5f + 1.6f * part[1] + 5 * punch[1] * flip)), 2 * (float)M_PI);
	uint8_t(*old)[PH][PW] = sc_three[page];
	if (fx.dt > 0 || fx.still)
		page ^= 1;
	uint8_t(*now)[PH][PW] = sc_three[page];
	bool fresh = fx.still || fx.clock < .1;
	if (fresh)
		memset(sc_three, 0, sizeof sc_three);
	CREW(1) for (int b = 0; b < 3; b++) { /* each band has a layer of its own */
		if (!fresh && fx.dt > 0) { /* the last picture, a little larger, turned, or smaller, and darker */
			float grow[3] = {.030f + live * (.030f + .085f * punch[0] + .05f * ear.drop), .010f + .03f * live * punch[1], -.012f - .030f * live * part[2]}, turn[3] = {0, live * (.012f + .055f * punch[1]) * flip, -.010f * live * flip};
			int frame = fx.t * 1000;
			for (int y = 0; y < last; y += 8) {
				bool words = !fx.ring && (y < 56 || y >= 440); /* leave them legible */
				for (int x = 0; x < PW; x += 16) {
					float ux = x + 8 - 400, uy = y + 4 - cy, wobble = h2(x + y * 53, frame + b);
					int sx = LV_CLAMP(0, x - (int)floorf(ux * grow[b] - uy * turn[b] + wobble), PW - 16), sy = LV_CLAMP(0, y - (int)floorf(uy * grow[b] + ux * turn[b] + wobble), last - 8);
					for (int j = 0; j < 8; j++) {
						v16 v;
						memcpy(&v, &old[b][sy + j][sx], 16);
						v = v - (v >> 3) - (v >> 5) - ((v16)(v > 0) & 1);
						if (words || !b)
							v -= v >> (words ? 2 : 4);
						*(v16 *)&now[b][y + j][x] = v;
					}
				}
			}
		}
		float path[SN_WAVE + 1][2];
		if (live > .05f && fx.dt > 0) {
			int n = 0;
			if (b == 0) { /* bass: a ring around everything. Its left half is the left channel */
				float rx = st(262, 230) + 60 * punch[0], ry = st(138, 78) + 26 * punch[0];
				for (int i = 0; i <= 180; i++, n++) {
					float a = i * (2 * (float)M_PI / 180) + spin * .3f, c = cosf(a), z = sinf(a);
					int at = abs(i - 90) * 5;
					float w = 1 + live * (.55f * ear.wave[0][0][at] + .5f * (c < 0 ? 1 : -1) * ear.wave[0][1][at]) * (.35f + part[0]);
					path[n][0] = 400 + rx * w * c;
					path[n][1] = cy + ry * w * z;
				}
				scope_line(now[0], path, n, bold, 3);
			} else if (b == 1) { /* middle: the stereo picture as a knot in space, and its mirror image */
				float ca = cosf(spin), sa = sinf(spin), cb = cosf(spin * .61f), sb = sinf(spin * .61f), size = live * (.55f + .75f * part[1]);
				for (int side = -1; side <= 1; side += 2) {
					n = 0;
					for (int i = 0; i < SN_WAVE - 60; i += 3) {
						float X = soft(ear.wave[1][1], i) * 1.6f + soft(ear.wave[1][0], i + 22) * .8f, Y = soft(ear.wave[1][0], i), Z = soft(ear.wave[1][0], i + 45), u = X * ca - Z * sa, v = X * sa + Z * ca, w = Y * cb - v * sb, d = 2.6f / fmaxf(2.6f + Y * sb + v * cb, .4f);
						path[n][0] = 400 + side * (st(120, 100) + u * 330 * size * d);
						path[n++][1] = cy + w * st(235, 120) * size * d;
					}
					scope_line(now[1], path, n, thin, 3);
				}
			} else /* treble: needles from the edge of the picture inwards, one for each band and side */
				for (int i = 0; i < 48; i++) {
					float q = (i % 24) / 23.f, v = ear_side(.5f + .5f * q, i < 24 ? 0 : 1), a = ((i < 24 ? .5f : 0) + (i < 24 ? 1 : -1) * (q - .5f) * .46f) * 2 * (float)M_PI, c = cosf(a), z = sinf(a), out = fminf(392 / fmaxf(fabsf(c), .01f), (z < 0 ? cy - 8 : last - cy - 10) / fmaxf(fabsf(z), .01f)), from = fmaxf(out - 14 - 150 * v * v * live - 30 * punch[2] * h2(i, ear.hats), 0);
					if (!fx.ring) /* the words stay free */
						out = fminf(out, (z < 0 ? cy - 58 : 438 - cy) / fmaxf(fabsf(z), .01f));
					for (float r = from; r < out; r += 5)
						spot3(now[2], 400 + c * r, cy + z * r, bold, 16);
				}
		}
		float off = live * k * (b - 1) * (9 * punch[0] * punch[0] + 8 * punch[1] * punch[1]), sway = live * k * 3.5f * part[b], x = 400 - ((4 - first) * adv + gap) / 2 + (adv - .58f * h) / 2;
		const uint8_t *beam = punch[b] * live > .5f ? hot : fat;
		int run = b * 40;
		for (int i = first; i < 4; i++) {
			if (i == 2) {
				for (int d = 0; d < 2; d++)
					for (int a = 0; a < 14; a++)
						spot3(now[b], x + off - (adv - .58f * h) / 2 + gap / 2 + 5 * k * cosf(a * .449f), y0 + h * (d ? .70f : .32f) + 5 * k * sinf(a * .449f), fat, 32);
				x += gap;
			}
			float upto = fx.was[i] != fx.now[i] ? fx.since * 1.6f - (3 - i) * .25f : 2;
			for (const struct stroke *s = sc_digit[fx.now[i] - '0'], *end = s + 5; upto > 0 && s < end && (s->rx || s->a || s->b); s++) {
				float len = s->rx ? fabsf(s->b - s->a) * M_PI / 180 * (s->rx + s->ry) / 2 : hypotf(s->a - s->x, s->b - s->y);
				int n = len * h / 3.5f;
				for (int j = 0; j <= n * clampf(upto, 0, 1); j++) {
					float q = (float)j / n, a = mixf(s->a, s->b, q) * (float)M_PI / 180, X, Y, w = ear.wave[b][0][(run += 2) & (SN_WAVE - 1)] * sway;
					if (s->rx)
						X = s->x + s->rx * cosf(a), Y = s->y + s->ry * sinf(a);
					else
						X = mixf(s->x, s->a, q), Y = mixf(s->y, s->b, q);
					spot3(now[b], x + X * h + w + off, y0 + Y * h, beam, 32);
				}
				upto = upto * 2 - 1;
			}
			x += adv;
		}
	}
	CREW(3) for (int ty = 0; ty < last; ty += FX_T)
		for (int tx = 0; tx < PW; tx += FX_T) {
			uint64_t any = 0;
			for (int b = 0; b < 3; b++)
				for (int y = ty; y < LV_MIN(ty + FX_T, PH); y++)
					any |= *(uint64_t *)&now[b][y][tx] | *(uint64_t *)&now[b][y][tx + 8];
			if (!any)
				continue;
			for (int y = ty; y < LV_MIN(ty + FX_T, PH); y++)
				for (int X = tx; X < tx + FX_T; X += 4) {
					v4u *p = (v4u *)&wx_work[y * PW + X], sum = {0}, open;
					uint32_t some = 0;
					for (int b = 0; b < 3; b++) {
						uint32_t q;
						memcpy(&q, &now[b][y][X], 4);
						if (!q)
							continue;
						some |= q;
						sum = fx_sum4(sum, (v4u){lut[b][q & 255], lut[b][q >> 8 & 255], lut[b][q >> 16 & 255], lut[b][q >> 24]});
					}
					if (!some || fx_shut4(X, y))
						continue;
					open = fx_open4(X, y);
					*p = fx_sum4(*p, sum & open);
				}
			fx_mark(tx, ty, tx + FX_T - 1, ty + FX_T - 1);
		}
}

/* ==== FERROFLUID: liquid chrome. The bass raises tall spikes, the treble a fine fur, each above its own part of the ====
 * spectrum. Below lies a pool whose peaks are bass and middle, above hangs one for the treble; loud ones reach the time
 * and flow into it. A kick sends a wall of spikes outwards, a snare throws the drops about. The colors are the chord. */
static float fe_pool[2][PW + 4] __attribute__((aligned(16))), fe_lean[2][PW + 4] __attribute__((aligned(16))); /* how far it reaches, and its slope */
static float ferro_deep(int y) /* 0 where the time is, 1 in the pools */
{
	return fmaxf(smooth(st(306, 182), st(334, 200), y), smooth(st(96, 50), st(72, 30), y));
}
static float ferro_pool(int top, float live, float t) /* returns how far at most */
{
	static float high[2][64];
	const float w = top ? 24 : 43, k = st(1, .50f);
	const int n = top ? 17 : 10;
	float most = 0;
	for (int i = -n; i <= n; i++) {
		float q = abs(i) / (float)n, v = i ? ear_side(top ? .55f + .43f * q : .52f * q, i > 0) : fmaxf(ear_side(top ? .55f : 0, 0), ear_side(top ? .55f : 0, 1)), vary = .7f + .6f * h2(i, 81 + top),
		      want = k * (top ? 6 + live * (72 * v * v + 16 * ear.hat) : 12 + live * (112 * powf(v, 1.6f) + 58 * ear.kick * ear.kick * (1 - q) + 40 * ear.drop)) * vary + 5 * sinf(t * 1.1f + i * 1.7f);
		float *h = &high[top][i + n];
		*h = fx.still ? want : *h + (want - *h) * (want > *h ? .75f : fminf(fx.dt * 9, 1));
	}
	for (int x = 0; x < PW + 4; x++) {
		float X = (x - 400 - 9 * sinf(t * .5f + x * .006f)) / w, at = roundf(X), u = fmaxf(1 - sqrtf((X - at) * (X - at) + .0016f) * 2, 0);
		int i = LV_CLAMP(-n, (int)at, n);
		fe_pool[top][x] = k * (top ? 12 : 30) + 3 * sinf(x * .021f + t * 1.4f) + high[top][i + n] * u * u * (1.5f - .5f * u);
		most = fmaxf(most, fe_pool[top][x]);
	}
	float lean[PW + 4], sum = 0;
	for (int x = 0; x < PW + 4; x++) {
		float slope = (fe_pool[top][LV_MIN(x + 2, PW + 3)] - fe_pool[top][LV_MAX(x - 2, 0)]) * .25f;
		lean[x] = 1 / sqrtf(1 + slope * slope);
	}
	const int wide = top ? 5 : 9; /* smoothed, or it shows as stripes */
	for (int x = -wide; x < PW + 4; x++) {
		sum += lean[LV_MIN(x + wide, PW + 3)] - (x > wide ? lean[x - wide - 1] : x > -wide ? lean[0] : -2 * wide * lean[0]);
		if (x >= 0)
			fe_lean[top][x] = sum / (2 * wide + 1);
	}
	return most;
}
static void ferro2_paint(uint32_t *out, const struct sky_job *j)
{
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float d = hypotf((x - 400) * .62f, y - 170);
			rgb_t c = mixc(hx(0x1b1d2b), hx(0x07070c), smooth(40, 330, d));
			PB[y][x][0] = c.r;
			PB[y][x][1] = c.g;
			PB[y][x][2] = c.b;
		}
	paint_flush(out);
}
static void ferro2_step(void)
{
	enum { DROPS = 20 };
	static char shown[6];
	static bool rang;
	static float fine[FE_H][PW] __attribute__((aligned(16))), tall[2][PW + 4] __attribute__((aligned(16)));
	static struct {
		float x, y, vx, vy;
	} drop[DROPS];
	static unsigned seen[2];
	static float shock[3];
	if (!fe_spike[0][0] || !fine[0][0])
		for (int y = 0; y < FE_H; y++)
			for (int x = 0; x < PW; x++)
				for (int f = 0; f < 2; f++) {
					float near = 99, w = f ? 13 : 23, h = f ? 22 : 40;
					for (int odd = 0; odd < 2; odd++)
						near = fminf(near, hypotf(remainderf(x - odd * w / 2, w), remainderf(y - odd * h / 2, h)));
					near = clampf(1 - near / (f ? 7.2f : 12.8f), 0, 1);
					(f ? fine : fe_spike)[y][x] = near * near * (1.9f - .9f * near);
				}
	rad_ready();
	if (strcmp(shown, fx.now) || rang != fx.ring || fx.clock < .1) {
		static uint8_t mask[PW * PH];
		if (strcmp(shown, fx.now) || rang != fx.ring) {
			memcpy(fe_far[0], fe_far[1], sizeof fe_far[0]);
			stamp_time(mask, fx.now, (struct type){"ExtraBold", st(286, 176), st(178, 108), st(58, 36), st(306, 180)});
			ferro_distance(mask, fe_far[1], 60);
			if (rang != fx.ring || !*shown || fx.still)
				memcpy(fe_far[0], fe_far[1], sizeof fe_far[0]);
		}
		for (int i = 0; i < DROPS && (fx.clock < .1 || !drop[i].x); i++) {
			drop[i].x = 40 + i * 37;
			drop[i].y = 60 + 280 * h2(i, 71);
			drop[i].vx = drop[i].vy = 0;
		}
		COPY(shown, fx.now);
		rang = fx.ring;
	}
	float live = fx.still ? 0 : snd.live, t = fx.still ? 0 : fx.t, melt = smooth(0, 1, clampf(fx.since / 1.5f, 0, 1)), swell = live * (2.5f * ear.low + 5 * ear.kick * ear.kick) - .5f;
	bool kick = seen[0] != ear.kicks && live > .2f, snare = seen[1] != ear.snares && live > .2f;
	seen[0] = ear.kicks;
	seen[1] = ear.snares;
	if (kick)
		shock[ear.kicks % 3] = fx.t;
	for (int x = 0; x < PW; x++) {
		float q = fabsf(x - 400) / 400;
		int s = x >= 400;
		tall[0][x] = live * (17 * powf(ear_side(q * .45f, s), 2.6f) + 8 * ear.kick * ear.kick);
		tall[1][x] = live * (7 * powf(ear_side(.55f + q * .42f, s), 3) + 3 * ear.hat * ear.hat);
	}
	float wall[620] = {0};
	for (int k = 0; k < 3 && live > 0; k++) {
		float age = fx.t - shock[k], r = age * 620;
		if (age > 0 && age < .9f)
			for (int i = LV_MAX((int)r - 60, 0); i < LV_MIN((int)r + 60, 620); i++)
				wall[i] += (1 - fabsf(i - r) / 60) * (1 - age / .9f) * 17 * live;
	}
	int rows = st(FE_H, 236);
	int deep_[2] = {ferro_pool(0, live, t) + 34, ferro_pool(1, live, t) + 34};
	CREW(16) for (int y = 0; y < rows; y++) {
		float sway = (.8f + fx.wind * .05f) * sinf(y * .045f + t * 1.3f) * !fx.still + swell;
		for (int x = 0; x < PW; x += 4) {
			v4f a = *(v4f *)&fe_far[0][y][x], b = *(v4f *)&fe_far[1][y][x];
			*(v4f *)&fe_d[y][x] = a + (b - a) * melt + sway;
		}
		for (int top = 0; top < 2; top++)
			for (int x = 0; x < PW && (top ? y < deep_[1] : y >= rows - deep_[0]); x += 4) {
				v4f *p = (v4f *)&fe_d[y][x], d = (*(v4f *)&fe_pool[top][x] - (float)(top ? y : rows - y)) * *(v4f *)&fe_lean[top][x], h = v_clamp((d - *p) * (1.f / 36) + .5f);
				*p += (d - *p) * h + 18 * h * (1 - h);
			}
	}
	for (int i = 0; i < DROPS; i++) {
		float r = 6 + 8 * h2(i, 72) + 7 * live * ear_wide(drop[i].x), a = t * (.20f + .14f * h2(i, 73)) + i * .7f, gx = 400 + (372 + 30 * live * (ear.right - ear.left)) * cosf(a), gy = st(200, 116) + st(176, 92) * sinf(a * 1.31f + i);
		if (fx.dt > 0 && !fx.still) {
			float dx = drop[i].x - 400, dy = drop[i].y - st(200, 110), len = hypotf(dx, dy) + 1, jump = kick ? (420 + 500 * ear.drop) * live : 0;
			drop[i].vx += ((gx - drop[i].x) * 4 - drop[i].vx * 2.4f) * fx.dt + dx / len * jump + (snare ? (h2(i, ear.snares) - .5f) * 1500 * live : 0);
			drop[i].vy += ((gy - drop[i].y) * 4 - drop[i].vy * 2.4f) * fx.dt + dy / len * jump * .6f + (snare ? (h2(i, ear.snares + 9) - .5f) * 1100 * live : 0);
			drop[i].x = clampf(drop[i].x + drop[i].vx * fx.dt, 16, 784);
			drop[i].y = clampf(drop[i].y + drop[i].vy * fx.dt, 30, rows - 34);
		} else if (fx.still) {
			drop[i].x = gx;
			drop[i].y = gy;
		}
		for (int y = LV_MAX((int)(drop[i].y - r - 24), 0); y < LV_MIN((int)(drop[i].y + r + 24), rows); y++)
			for (int x = LV_MAX((int)(drop[i].x - r - 24), 0); x < LV_MIN((int)(drop[i].x + r + 24), PW); x++) {
				float d = r - hypotf(x - drop[i].x, y - drop[i].y), *p = &fe_d[y][x], h = clampf(.5f + (d - *p) / 28, 0, 1);
				*p = mixf(*p, d, h) + 14 * h * (1 - h);
			}
	}
	CREW(16) for (int y = 0; y < rows; y++) {
		float fade = clampf((rows - y) / 10.f, 0, 1), fur = 1 - .92f * ferro_deep(y); /* the pools are smooth */
		for (int x = 0; x < PW; x += 4) {
			float w = wall[LV_MIN(rad4[y][x / 4], 619)];
			v4f s = *(v4f *)&fe_spike[y][x] * (*(v4f *)&tall[0][x] + w) + *(v4f *)&fine[y][x] * *(v4f *)&tall[1][x], d;
			s *= fur;
			d = *(v4f *)&fe_d[y][x] + s * .9f;
			v4f q = v_clamp(d * (1.f / FE_REACH));
			d -= 40 * (1 - fade);
			*(v4f *)&fe_d[y][x] = d;
			*(v4f *)&fe_z[y + 1][x + 4] = q * (2 - q) * FE_REACH * .82f + s * 1.05f * v_clamp(d * .2f);
		}
	}
	memcpy(fe_z[0], fe_z[1], sizeof fe_z[0]);
	memcpy(fe_z[rows + 1], fe_z[rows], sizeof fe_z[0]);
	uint32_t env[4] = {tint(ear.hue), tint(ear.hue + .10f), dim(tint(ear.hue + .42f), .8f), dim(tint(ear.hue + .52f), .5f)}; /* from the right, below, the left, above */
	float col[4][3], glare = .75f + .5f * live * ear.kick;
	for (int k = 0; k < 4; k++)
		for (int c = 0; c < 3; c++)
			col[k][c] = (env[k] >> (16 - 8 * c) & 255) * (1.f / 256);
	CREW(16) for (int y = 0; y < rows; y++) {
		int first = PW, last = -1;
		float deep = 1 - .58f * ferro_deep(y); /* darker than the time, too */
		for (int x = 0; x < PW; x += 4) {
			if (fx_shut4(x, y))
				continue;
			v4f d = *(v4f *)&fe_d[y][x], in = d + .5f, halo = v_clamp(1 + d * (1 / 24.f));
			v4i some = halo > 0;
			if (!(some[0] | some[1] | some[2] | some[3]))
				continue;
			first = LV_MIN(first, x);
			last = x + 3;
			v4u open = fx_open4(x, y);
			v4i body = in > 0;
			if (!(body[0] & body[1] & body[2] & body[3])) /* it shines on the ground */
				fx_add4(x, y, fx_v4(env[(x * 4 / PW) & 3]), v_alpha(halo * halo * (.10f + .30f * ear.low * live)) & open);
			if (!(body[0] | body[1] | body[2] | body[3]))
				continue;
			const float *z = &fe_z[y + 1][x + 4];
			v4f nx = (*(v4f *)(z - 1) - *(v4f *)(z + 1)) * .5f, ny = (*(v4f *)(z - PW - 8) - *(v4f *)(z + PW + 8)) * .5f, ax = (v4f)((v4i)nx & 0x7fffffff), ay = (v4f)((v4i)ny & 0x7fffffff);
			v4f lamp = (v_clamp((-ny - .36f) * 5) * v_clamp((1.25f + ny) * 5) * v_clamp((.95f - ax) * 3) + v_clamp((-nx - .62f) * 5) * v_clamp((1.15f + nx) * 6) * v_clamp((.8f - ay) * 3) * .7f) * glare,
			    face_ = v_clamp(1 - (ax + ay) * 1.6f), to[4] = {v_clamp(nx * 1.1f), v_clamp(ny * 1.1f), v_clamp(-nx * 1.1f), v_clamp(-ny * .8f)}, rgb[3];
			for (int c = 0; c < 3; c++)
				rgb[c] = v_clamp(lamp * .92f * deep + deep * face_ * (.10f + .34f * col[3][c]) + (to[0] * col[0][c] + to[1] * col[1][c] + to[2] * col[2][c] + to[3] * col[3][c] * .6f) * .80f * deep);
			v4u R = v_alpha(rgb[0] * .996f), G = v_alpha(rgb[1] * .996f), B = v_alpha(rgb[2] * .996f);
			fx_over4(x, y, R << 16 | G << 8 | B, v_alpha(in) & open);
		}
		if (last >= 0)
			fx_mark(first, y, last, y);
	}
}

/* ==== GROOVE: the record itself. Outwards is back in time, around is pitch: low at the bottom, high on top, the left ====
 * channel on the left. The groove swings and swells with it, turns with the beat, and the snare scratches it back. */
static void groove2_step(void)
{
	enum { RS = 156, DS = 128 };
	static char shown[6];
	static float turned, speed;
	static float push[RS][DS], wide[RS][DS];
	static uint32_t color[RS][DS];
	int middle = st(206, 118);
	const int cy = middle;
	if (gr_cy != middle || !gr_turn[0][0]) {
		gr_cy = middle;
		*shown = 0;
		for (int y = 0; y < PH; y++)
			for (int x = 0; x < PW; x++) {
				float r = hypotf(x - GR_CX, y - cy), a = atan2f(y - cy, x - GR_CX) / (2 * (float)M_PI) + .5f;
				gr_turn[y][x] = r / GR_PITCH - a + 2;
				if ((x & 3) == 1) {
					gr_r[y][x / 4] = r;
					gr_dir[y][x / 4] = fminf(a * 256, 255);
				}
			}
	}
	if (strcmp(shown, fx.now)) {
		memcpy(gr_mask[0], gr_mask[1], sizeof gr_mask[0]);
		stamp_time(gr_mask[1], fx.now, (struct type){"Black", st(276, 180), st(181, 118), st(64, 42), st(306, 182)});
		COPY(shown, fx.now);
	}
	bool dark = fx.dark_sky;
	uint32_t paper = dark ? 0x141a33 : 0xf1e6d0, ink = dark ? 0xfff3dc : 0x14182f, line = fx_mix(ink, paper, .45f);
	const uint32_t inks[3] = {dark ? 0xff5a3c : 0xe02a1a, dark ? 0xffc23c : 0xe0731a, dark ? 0x3cc8ff : 0x1a5fd8};
	float live = snd.live, kick = ear.kick * live, snare = ear.snare * live;
	speed += (mixf(.35f, .5f + 2.6f * ear.low + 5 * kick - 13 * snare * snare, live) - speed) * fminf(fx.dt * 18, 1);
	turned = fmodf(turned + speed * fx.dt * !fx.still + 64, 64);
	float swing[DS];
	for (int d = 0; d < DS; d++)
		swing[d] = ear.wave[1][d < DS / 4 || d >= DS * 3 / 4 ? 0 : 1][d * 4 & 511];
	CREW(8) for (int d = 0; d < DS; d++) {
		float a = (d + .5f) / DS * 2 * (float)M_PI, right = -cosf(a) , up = sinf(a), q = clampf(.5f + .5f * up, 0, 1); /* a = 0 points to the left */
		float s = smooth(-.45f, .45f, right); /* the sides flow into each other at the top and at the bottom */
		uint32_t hot = q < .5f ? fx_mix(inks[0], inks[1], smooth(.22f, .44f, q)) : fx_mix(inks[1], inks[2], smooth(.56f, .78f, q));
		for (int r = 0; r < RS; r++) {
			float back = r * 4 / 5.2f, v = r < 150 ? mixf(ear_past(q, 0, back), ear_past(q, 1, back), s) : 0, out = 1 - r / 210.f, hit = smooth(.12f, .85f, v) * out * live;
			push[r][d] = turned - 1.6f * hit + .10f * sinf(r * .14f - fx.t * 1.1f) * !fx.still + .28f * swing[d] * live * ear.mids;
			wide[r][d] = .75f + 2.7f * hit;
			color[r][d] = fx_mix(line, hot, hit * 1.7f);
		}
	}
	float sweep = fx.since * 190 - 10;
	int last = fx.ring ? 236 : GR_END;
	CREW(16) for (int y = 0; y < last; y++) {
		float low = smooth(0, 26, last - y);
		int slip = h2(y / 18, ear.kicks) < .35f ? lroundf((h2(y / 18, ear.kicks + 5) - .5f) * 20 * kick * kick * kick) * 4 : 0;
		for (int x = 0; x < PW; x += 4) {
			if (fx_shut4(x, y))
				continue;
			int r = LV_MIN(gr_r[y][x / 4] / 4, RS - 1), d = gr_dir[y][x / 4] / 2, from = LV_MIN(LV_MAX(x - slip, 0), PW - 4);
			const uint8_t *m = gr_mask[gr_dir[y][x / 4] < sweep] + y * PW + from;
			uint32_t q;
			memcpy(&q, m, 4);
			v4f turn = *(v4f *)&gr_turn[y][x] + push[r][d], off = turn - __builtin_convertvector(__builtin_convertvector(turn, v4i), v4f) - .5f;
			off = (v4f)((v4i)off & 0x7fffffff) * GR_PITCH;
			float w0 = wide[r][d];
			v4f w = q ? w0 + v_bytes(m) * (4.0f - .55f * w0) : w0 - (v4f){0};
			fx_over4(x, y, q ? fx_v4(fx_mix(color[r][d], ink, (q & 255) / 255.f)) : fx_v4(color[r][d]), v_alpha((w - off) * low) & fx_open4(x, y));
		}
	}
	fx_mark(0, 0, PW - 1, last - 1);
}

/* ==== SAND: three sands on a plate of lights. Each band makes the plate swing in a pattern of its own, which slides ====
 * into the next one with the notes: it glows where the plate moves, and the sand of that color gathers where it does not.
 * The kick throws the sand at you, the snare whirls it around, and the plate tilts to the louder side. */
#define SB_N 8300
#define SB_HOME SA_HOME /* these belong to the time */
static struct {
	float x, y, z, vx, vy, vz;
} sb[SB_N];
static float punch_of(int b)
{
	return b == 0 ? ear.kick : b == 1 ? ear.snare : ear.hat;
}
static float sb_f[3][SA_GH][SA_GW + 3] __attribute__((aligned(16)));
static void sand2_paint(uint32_t *out, const struct sky_job *j)
{
	me_dark(out, 0x05060a, 0x05060a);
}
static void sand2_step(void)
{
	static char shown[6];
	static bool rang;
	static unsigned seen[3];
	static float form[3][2], whirl;
	static const uint8_t modes[12][2] = {{2, 5}, {3, 5}, {1, 6}, {3, 7}, {4, 7}, {2, 7}, {5, 8}, {3, 8}, {4, 6}, {1, 4}, {5, 7}, {2, 6}};
	bool start = (fx.clock < .1 && !fx.still) || !sb[0].y;
	if (start || rang != fx.ring || strcmp(shown, fx.now)) {
		rang = fx.ring;
		*shown = 0;
	}
	for (int i = 0; start && i < SB_N; i++) {
		sb[i].x = 20 + h2(i, 11) * 760;
		sb[i].y = 20 + h2(i, 12) * 440;
		sb[i].z = sb[i].vx = sb[i].vy = sb[i].vz = 0;
	}
	if (!*shown) {
		sand_targets();
		COPY(shown, fx.now);
	}
	float live = snd.live, dt = fminf(fx.dt, .05f), tilt = clampf((ear.right - ear.left) * 5, -1, 1) * live, part[3] = {ear.low, ear.mids, ear.high}, cy = st(200, 110);
	int note = ear.key >= 0 && live > .2f ? ear.key : tm_now.tm_min % 12, last = fx.ring ? 236 : PH;
	bool hit[3] = {seen[0] != ear.kicks && live > .2f, seen[1] != ear.snares && live > .2f, seen[2] != ear.hats && live > .2f};
	seen[0] = ear.kicks, seen[1] = ear.snares, seen[2] = ear.hats;
	if (hit[1])
		whirl = ear.snares & 1 ? 1 : -1;
	whirl *= expf(-dt * 5);
	/* how the plate swings, for each band */
	uint32_t c[3][4], glow[3];
	CREW(1) for (int b = 0; b < 3; b++) {
		float cx[2][SA_GW + 3], cv[2][SA_GH], swing = fx.still ? 0 : .10f * sinf(fx.t * (.7f + b * .5f)) + .5f * punch_of(b) * live;
		for (int k = 0; k < 2; k++) {
			float want = modes[(note + b * 5) % 12][k] * (.62f + .42f * b);
			form[b][k] += (want - form[b][k]) * (fx.still || start ? 1 : fminf(fx.dt * 5, 1));
			for (int i = 0; i < SA_GW + 3; i++)
				cx[k][i] = cosf((form[b][k] + swing * (k ? -.4f : .6f)) * (float)M_PI * (i - 100) / 200 + (k ? b : 0));
			for (int i = 0; i < SA_GH; i++)
				cv[k][i] = cosf((form[b][k] + swing * (k ? .5f : -.3f)) * (float)M_PI * (i * 4 - cy) / 480);
		}
		for (int y = 0; y < SA_GH; y++)
			for (int x = 0; x < SA_GW; x += 4)
				*(v4f *)&sb_f[b][y][x] = *(v4fu *)&cx[0][x] * cv[1][y] - *(v4fu *)&cx[1][x] * cv[0][y];
		uint32_t hue = tint(ear.hue + b * .30f);
		glow[b] = hue;
		for (int k = 0; k < 4; k++)
			c[b][k] = fx_mix(hue, 0xffffff, .10f + .07f * k + .25f * part[b] * live);
	}
	float power[3], rgb[3][3];
	for (int b = 0; b < 3; b++) {
		power[b] = .12f + live * (.85f * part[b] * part[b] + .60f * punch_of(b) * punch_of(b));
		for (int k = 0; k < 3; k++)
			rgb[b][k] = (glow[b] >> (16 - 8 * k) & 255) * power[b];
	}
	CREW(4) for (int y = 0; y < last / 4; y++)
		for (int x = 0; x < PW / 4; x += 4) { /* four lights, 3 x 3 pixels each */
			v4f sum[3] = {{0}, {0}, {0}};
			for (int b = 0; b < 3; b++) {
				v4f f = *(v4f *)&sb_f[b][y][x] * .5f, e = f * f;
				e *= e * 1.2f + .5f;
				for (int k = 0; k < 3; k++)
					sum[k] += e * rgb[b][k];
			}
			v4u px = {0};
			for (int k = 0; k < 3; k++)
				px = px << 8 | (v4u)__builtin_convertvector(v_clamp(sum[k] * (1 / 255.f)) * 255.f, v4i);
			for (int i = 0; i < 4; i++) {
				if (!(px[i] & 0xf8f8f8))
					continue;
				v4u light = fx_v4(px[i]) & (v4u){~0u, ~0u, ~0u, 0};
				for (int j = 0; j < 3; j++)
					if (!fx_shut4((x + i) * 4, y * 4 + j)) {
						v4u *p = (v4u *)&wx_work[(y * 4 + j) * PW + (x + i) * 4];
						*p = fx_sum4(*p, light & fx_open4((x + i) * 4, y * 4 + j));
					}
			}
		}
	fx_mark(0, 0, PW - 1, last - 1);
	static const uint32_t white[4] = {0xfff4de, 0xffffff, 0xf3e6cf, 0xfffaf0};
	uint32_t seed = fx.t * 1000;
	float blast = 1 + .7f * ear.drop;
	for (int i = SB_N - 1; i >= 0; i--) { /* the time last, so that it lies on top */
		bool home = i < SB_HOME;
		int b = i % 3;
		float tx = sa[i % SA_HOME].tx, ty = sa[i % SA_HOME].ty;
		if (fx.still) {
			if (home)
				sb[i].x = tx, sb[i].y = ty;
			sb[i].z = 0;
		} else if (dt > 0) {
			uint32_t r = h32(seed + i * 7919);
			float a = (r & 1023) * (2 * (float)M_PI / 1024), n = (r >> 10 & 1023) / 1023.f, dx = sb[i].x - 400, dy = sb[i].y - cy;
			if (hit[0] && n > .45f) { /* up, towards you: a few very high */
				float up = (n - .45f) * 1.7f;
				sb[i].vz = fmaxf(sb[i].vz, blast * (home ? 400 : 860) * (.2f + up * up));
				sb[i].z += .01f;
				if (!home)
					sb[i].vx += dx * 1.1f * n, sb[i].vy += dy * 1.1f * n;
			}
			if (hit[1] && (home ? b == 1 : 1)) {
				sb[i].vx += -dy * whirl * (home ? 3.4f : 4.4f) * n + 200 * cosf(a) * home;
				sb[i].vy += dx * whirl * (home ? .9f : 2.2f) * n + 200 * sinf(a) * home;
			}
			if (hit[2] && b == 2 && n > .5f) {
				sb[i].vz = fmaxf(sb[i].vz, 260 * n);
				sb[i].z += .01f;
			}
			if (sb[i].z > 0) {
				sb[i].vz -= 2400 * dt;
				sb[i].z += sb[i].vz * dt;
				if (sb[i].z <= 0)
					sb[i].z = sb[i].vz = 0;
			}
			if (home) {
				sb[i].vx += ((tx - sb[i].x) * 150 - sb[i].vx * 17) * dt;
				sb[i].vy += ((ty - sb[i].y) * 150 - sb[i].vy * 17) * dt;
				float shake = part[b] * part[b] * live * 1.8f;
				sb[i].x += shake * cosf(a);
				sb[i].y += shake * sinf(a);
			} else {
				int gx = LV_CLAMP(1, (int)(sb[i].x / 4), SA_GW - 2), gy = LV_CLAMP(1, (int)(sb[i].y / 4), SA_GH - 2);
				const float(*g)[SA_GW + 3] = sb_f[b];
				float f = g[gy][gx], gxf = (g[gy][gx + 1] - g[gy][gx - 1]) / 8, gyf = (g[gy + 1][gx] - g[gy - 1][gx]) / 8, pull = -f / (gxf * gxf + gyf * gyf + 4e-5f) * 14, gox = pull * gxf, goy = pull * gyf, fast = fabsf(gox) + fabsf(goy), most = 220 + 420 * part[b] * live;
				if (fast > most)
					gox *= most / fast, goy *= most / fast;
				float stir = (fabsf(f) + .22f * part[b] * live) * 130;
				sb[i].vx += (gox + 260 * tilt * part[b] + cosf(a) * stir - sb[i].vx) * 7 * dt;
				sb[i].vy += (goy + sinf(a) * stir - sb[i].vy) * 7 * dt;
			}
			sb[i].x += sb[i].vx * dt;
			sb[i].y = clampf(sb[i].y + sb[i].vy * dt, 4, last - 4);
			if (home)
				sb[i].x = clampf(sb[i].x, 2, 796);
			else if (sb[i].x < 2 || sb[i].x > 796) /* what falls off one side comes back on the other */
				sb[i].x += sb[i].x < 2 ? 794 : -794;
		}
		float near = 1 + sb[i].z * .0085f, moved = home ? clampf((fabsf(sb[i].x - tx) + fabsf(sb[i].y - ty)) * .11f + sb[i].z * .05f - .15f, 0, 1) : 1; /* thrown grains show their color */
		int x = 400 + (sb[i].x - 400) * near, y = cy + (sb[i].y - cy) * near, n = (home ? 4 : 3) * fminf(near, 3.2f), fly = LV_CLAMP(-9, (int)(sb[i].vx * .022f), 9);
		if (x < 0 || y < 0 || x > PW - 14 || y > last - 12)
			continue;
		uint32_t ink = home ? fx_mix(white[i & 3], c[b][i & 3], moved) : c[b][i & 3];
		for (int k = 0; k < n; k++)
			fx_span(LV_MAX(LV_MIN(x, x - fly), 0), LV_MIN(LV_MAX(x, x - fly) + n - 1, PW - 1), y + k, ink, 256);
	}
}

/* ==== KNIT: a jumper that is being knitted faster than anyone can wear it. New rows start in the middle and run up ====
 * and down; to the left the left channel, low pitches inside. A kick drops stitches: whole rows slide. */
#define KW_YARNS 17
static void knit2_step(void)
{
	static uint32_t tile[KW_YARNS + 2][2][KN_H][KN_W + 2];
	static uint8_t digit[KN_ROWS][KN_COLS], cloth[KN_ROWS][KN_COLS];
	static char shown[6];
	static bool rang;
	static float slide[KN_ROWS];
	if (!kn_tile[0][4][3])
		for (int y = 0; y < KN_H; y++)
			for (int x = 0; x < KN_W; x++) {
				float best = 0, shine = 0;
				for (int up = -1; up <= 1; up++)
					for (int s = -1; s <= 1; s += 2) {
						float u = s * (x - 4.5f), v = y - up * KN_H, mid = KN_H * 1.05f - u * 1.55f, d = (v - mid) * .54f;
						if (u < -.6f)
							continue;
						float a = clampf(1.15f - fabsf(d) / 2.5f, 0, 1);
						if (a > best) {
							best = a;
							shine = clampf(1 - fabsf(d + .8f) / 1.2f, 0, 1);
						}
					}
				kn_tile[0][y][x] = 255 * powf(best, .8f);
				kn_tile[1][y][x] = 255 * shine * .8f;
			}
	if (me_changed(shown, &rang)) {
		static uint8_t mask[PW * PH];
		stamp_time(mask, fx.now, (struct type){"Black", st(272, 180), st(181, 120), st(66, 46), st(310, 180)});
		for (int r = 0; r < KN_ROWS; r++)
			for (int c = 0; c < KN_COLS; c++) {
				int sum = 0;
				for (int y = 0; y < KN_H; y += 2)
					for (int x = 0; x < KN_W; x += 2)
						sum += mask[(r * KN_H + y) * PW + c * KN_W + x];
				digit[r][c] = sum > 20 * 120;
			}
		for (int r = 0; r < KN_ROWS; r++)
			for (int c = 0; c < KN_COLS; c++)
				if (!digit[r][c] && ((c && digit[r][c - 1] == 1) || (c < KN_COLS - 1 && digit[r][c + 1] == 1) || (r && digit[r - 1][c] == 1) || (r < KN_ROWS - 1 && digit[r + 1][c] == 1)))
					digit[r][c] = 2;
	}
	/* the skeins of the moment: from night blue through the chord's colors to cream */
	float live = snd.live, h = ear.hue;
	const struct stop s[] = {{0, 0x15122a}, {.18f, fx_mix(0x15122a, tint(h + .72f), .45f)}, {.42f, fx_mix(tint(h + .82f), 0x15122a, .12f)}, {.66f, tint(h)}, {.86f, tint(h + .16f)}, {1, 0xfff0c2}};
	for (int k = 0; k < KW_YARNS + 2; k++) {
		rgb_t v = grad(s, 6, k / (KW_YARNS - 1.f));
		uint32_t yarn = k == KW_YARNS ? 0xfffaf0 : k == KW_YARNS + 1 ? 0x0d0b18 : (uint32_t)v.r << 16 | (uint32_t)v.g << 8 | (uint32_t)v.b;
		for (int m = 0; m < 2; m++)
			for (int y = 0; y < KN_H; y++)
				for (int x = 0; x < KN_W; x++) {
					uint32_t deep = fx_mix(0x0b0910, yarn, m ? 1 : .88f);
					tile[k][m][y][x] = 0xff000000u | fx_mix(fx_mix(0x07060c, deep, kn_tile[0][y][x] / 255.f), fx_mix(yarn, 0xffffff, .30f), kn_tile[1][y][x] / 255.f);
				}
	}
	int rows = st(KN_ROWS, 30), middle = st(25, 14);
	for (int r = 0; r < rows; r++) {
		float away = fabsf(r - middle + .5f), back = away * 3.0f;
		for (int c = 0; c < KN_COLS; c++) {
			float q = fabsf(c - 39.5f) / 40, v = ear_past(q, c >= 40, back), out = 1 - away / 62;
			v = powf(v, 1.15f) * out + ((r + c) % 6 == 0 || (r - c + 600) % 6 == 0 ? .09f : 0) * (1 - v); /* a quiet pattern in the ground */
			cloth[r][c] = clampf(v * (KW_YARNS - 1) + .5f, 0, KW_YARNS - 1);
		}
		float hit = fmaxf(ear.kick * ear.kick * ear.kick, .5f * ear.snare * ear.snare * ear.snare) * live, want = h2(r / 3, hits()) < .5f ? (h2(r / 3, hits() + 1) - .5f) * 20 * hit : 0;
		slide[r] = want * want > slide[r] * slide[r] ? want : slide[r] * expf(-fx.dt * 16);
	}
	for (int r = 0; r < rows; r++) {
		int off = lroundf(slide[r]), y0 = r * KN_H;
		for (int c = 0; c < KN_COLS; c++) {
			int from = c - off, d = (unsigned)from < KN_COLS ? digit[r][from] : 0, k = d == 1 ? KW_YARNS : d == 2 ? KW_YARNS + 1 : cloth[r][c];
			if (d == 1 && off && h2(from, r * 3 + (int)ear.kicks) < .3f)
				k = KW_YARNS - 2;
			const uint32_t (*t)[KN_W + 2] = tile[k][h32(c * 31 + r) & 1];
			for (int y = 0; y < KN_H; y++) {
				const uint8_t *occ = &wx_occ[(y0 + y) * PW + c * KN_W];
				uint32_t *p = &wx_work[(y0 + y) * PW + c * KN_W];
				uint64_t busy;
				memcpy(&busy, occ, 8);
				if (!busy && !occ[8] && !occ[9])
					memcpy(p, t[y], KN_W * 4);
				else
					for (int x = 0; x < KN_W; x++)
						if (fx_can(c * KN_W + x, y0 + y))
							p[x] = t[y][x];
			}
		}
	}
	fx_mark(0, 0, PW - 1, rows * KN_H - 1);
}

/* ==== VANES: compass needles among magnets. The left and the right channel are two poles, the bass a third in the ====
 * middle. Kicks run outwards and spin the needles right around, snares come in from both sides. */
static void vanes2_paint(uint32_t *out, const struct sky_job *j)
{
	me_dark(out, 0x0a0b12, 0x0a0b12);
}
static void vanes2_step(void)
{
	static uint8_t mask[PW * PH], level[VA_ROWS][VA_COLS];
	static char shown[6];
	static bool rang;
	static float ring[2][3], poles[3];
	static unsigned seen[2];
	if (!va_dot[0][0][8][8])
		for (int k = 0; k < VA_TURNS; k++)
			for (int y = 0; y < VA_S; y++)
				for (int x = 0; x < VA_S; x++) {
					float a = k * (float)M_PI / VA_TURNS, u = (x - 7.5f) * cosf(a) + (y - 7.5f) * sinf(a), v = (y - 7.5f) * cosf(a) - (x - 7.5f) * sinf(a), w = 2.3f - fabsf(u) * .16f;
					va_dot[0][k][y][x] = 255 * clampf(w - fabsf(v) + .4f, 0, 1) * clampf(7.1f - fabsf(u), 0, 1);
					va_dot[1][k][y][x] = 255 * clampf(4.4f - fabsf(u) * .20f - fabsf(v) + .4f, 0, 1) * clampf(7.6f - fabsf(u), 0, 1);
				}
	if (me_changed(shown, &rang)) {
		stamp_time(mask, fx.now, (struct type){"Black", st(280, 184), st(182, 120), st(62, 46), st(302, 180)});
		for (int r = 0; r < VA_ROWS; r++)
			for (int c = 0; c < VA_COLS; c++) {
				int sum = 0;
				for (int y = 0; y < 12; y += 3)
					for (int x = 0; x < 12; x += 3)
						sum += mask[LV_MIN(r * VA_P + y + 2, PH - 1) * PW + LV_MIN(c * VA_P + x + 4, PW - 1)];
				level[r][c] = sum / 16;
			}
	}
	float live = snd.live, dt = fminf(fx.dt, .05f), t = fx.still ? 0 : fx.t, cy = st(200, 104);
	unsigned count[2] = {ear.kicks, ear.snares};
	for (int k = 0; k < 2; k++) {
		if (seen[k] != count[k] && live > .2f)
			ring[k][count[k] % 3] = fx.t;
		seen[k] = count[k];
	}
	float want[3] = {ear.left, ear.right, ear.low};
	for (int k = 0; k < 3; k++)
		poles[k] += (want[k] - poles[k]) * (fx.dt <= 0 ? 1 : fminf(fx.dt * 12, 1));
	float at[3][3] = {{180 + 90 * sinf(t * .5f), cy + 110 * cosf(t * .7f), .3f + 2.2f * poles[0]}, {620 + 90 * sinf(t * .43f + 2), cy + 110 * cosf(t * .6f + 1), -.3f - 2.2f * poles[1]}, {400 + 60 * sinf(t * .9f), cy + 60 * sinf(t * 1.1f), 2.6f * poles[2] * (ear.kicks & 1 ? 1 : -1) * live}};
	int rows = st(VA_ROWS, 16);
	for (int r = 0; r < rows; r++)
		for (int c = 0; c < VA_COLS; c++) {
			float x = c * VA_P + 10, y = r * VA_P + 9, in = level[r][c] / 255.f, fx_ = .25f, fy = .02f, far = hypotf(x - 400, (y - cy) * 1.1f), edge = 400 - fabsf(x - 400), wave[2] = {0};
			for (int k = 0; k < 3; k++) {
				float dx = x - at[k][0], dy = y - at[k][1], d2 = dx * dx + dy * dy + 900, f = at[k][2] * 60 / d2 * 10;
				fx_ += dx * f * .1f;
				fy += dy * f * .1f;
			}
			for (int k = 0; k < 2; k++)
				for (int i = 0; i < 3 && live > 0; i++) {
					float age = fx.t - ring[k][i], d = (k ? edge : far) - age * (k ? 700 : 640);
					if (age > 0 && age < .9f && fabsf(d) < 80)
						wave[k] += (1 - d * d / 6400) * (1 - age / .9f);
				}
			float v = ear_past(1 - (r + .5f) / rows, x >= 400, fabsf(x - 400) * .10f) * live, field = atan2f(fy, fx_), up = (float)M_PI / 2;
			/* the needles that show the time stand upright, whatever happens around them, but they do tremble */
			float now_ = va[r][c].a, goal = in > .5f ? up + (wave[0] * .9f + wave[1] * -.9f + v * .35f * sinf(t * 31 + c)) : field + wave[0] * 2.6f - wave[1] * 2.6f + v * 1.1f * sinf(t * 9 + r * .7f + c * .3f);
			goal += roundf((now_ - goal) / (float)M_PI) * (float)M_PI; /* a needle has no front: take the short way */
			if (fx.still || fx.clock < .1)
				va[r][c].a = goal;
			else {
				va[r][c].v += ((goal - now_) * 420 - va[r][c].v * 22) * dt;
				va[r][c].a += va[r][c].v * dt;
			}
			int k = (int)lroundf(va[r][c].a * VA_TURNS / (float)M_PI) & (VA_TURNS - 1), X = lroundf(x) - 8, Y = lroundf(y) - 8;
			float power = clampf(hypotf(fx_, fy) * .5f, 0, 1), heat = clampf(.16f + .32f * power + .75f * v + wave[0] + wave[1], 0, 1);
			uint32_t cold = tint(ear.hue + .66f * (1 - r / (float)rows) + (x >= 400 ? .10f : 0)), col = fx_mix(dim(cold, .14f + .66f * heat), 0xffffff, .45f * clampf(wave[1], 0, 1));
			bool thick = in > .5f || (v > .72f && in < .05f);
			col = fx_mix(col, fx_mix(0xffffff, cold, clampf(wave[0] * .8f, 0, .7f)), in);
			for (int j = 0; j < VA_S; j++)
				fx_row(X, Y + j, VA_S, col, va_dot[thick][k][j], 257, false);
			fx_mark(X, Y, X + VA_S, Y + VA_S);
		}
}

/* ==== MURMURATION: three flocks. The time breaks up with every kick and closes again; free birds draw the spectrum ====
 * of the left and the right channel in the air, and when the bass returns all of them go around in one great wheel. */
static void murmur2_step(void)
{
	static uint8_t bird[3][4][4][8][16];
	static char shown[6];
	static bool rang;
	static unsigned seen[2];
	if (!bird[0][2][0][4][5])
		for (int w = 0; w < 3; w++)
			for (int z = 0; z < 4; z++)
				for (int s = 0; s < 4; s++)
					for (int y = 0; y < 8; y++)
						for (int x = 0; x < 11; x++) {
							float k = .72f + z * .17f, u = fabsf(x - 5.f) / k, wing = 4 + (w - 1) * u * .62f * (u < 3 ? 1 : .8f), d = fabsf(y - wing) - (1.35f - u * .20f) * k;
							d = fmaxf(d, (u - 4.6f) * k);
							d = fminf(d, hypotf((x - 5) * .8f, y - 4) - 1.35f * k);
							bird[w][z][s][y][x + s] = 255 * clampf(.6f - d, 0, 1);
						}
	bool start = (fx.clock < .1 && !fx.still) || !mu[0].tx;
	if (start || strcmp(shown, fx.now) || rang != fx.ring) {
		murmur_targets();
		for (int i = 0; i < MU_N && start; i++) {
			mu[i].x = 560 + 200 * h2(i, 91) + 80 * h2(i, 92);
			mu[i].y = 330 + 90 * h2(i, 93);
			mu[i].vx = mu[i].vy = 0;
		}
		COPY(shown, fx.now);
		rang = fx.ring;
	}
	float t = fx.t, dt = fminf(fx.dt, .05f), live = snd.live, cy = st(200, 110), wheel = smooth(.55f, .85f, ear.drop) * live, part[3] = {ear.low, ear.mids, ear.high};
	bool kick = seen[0] != ear.kicks && live > .2f, snare = seen[1] != ear.snares && live > .2f;
	seen[0] = ear.kicks;
	seen[1] = ear.snares;
	uint32_t flock[3] = {tint(ear.hue), tint(ear.hue + .30f), tint(ear.hue + .62f)};
	/* a glow behind each half of the sky, as loud as that channel */
	if (!fx.still) {
		fx_glow(130, cy, 300, fx_mix(flock[0], 0x5a2cff, .6f), .10f + .50f * ear.left * live);
		fx_glow(670, cy, 300, fx_mix(flock[2], 0xff2c7a, .6f), .10f + .50f * ear.right * live);
		fx_glow(400, cy, 260, fx_mix(flock[1], 0x1c6cff, .5f), .55f * ear.kick * live);
	}
	struct slots s = slots("ExtraBold", st(290, 184), fx.now, st(182, 116), st(54, 36), 400);
	for (int k = 0; k < 5; k++) {
		const struct glyph *g = k < 4 ? s.g[k] : glyph("ExtraBold", st(290, 184), ':');
		if (g)
			fx_glyph(g, k < 4 ? s.x[k] : s.colon - g->ox - g->w / 2.f, st(306, 182), 0xffffff, .32f + .30f * wheel);
	}
	int home_n = 0;
	for (int i = 0; i < MU_N; i++)
		home_n += mu[i].tx > 0;
	int free_n = LV_MAX(MU_N - home_n, 1);
	static struct {
		uint32_t ink;
		int16_t X, Y;
		uint8_t wing, size;
		bool fast;
	} show[MU_N];
	static int16_t nth[MU_N];
	for (int i = 0, f = 0; i < MU_N; i++)
		nth[i] = mu[i].tx > 0 ? 0 : f++;
	CREW(128) for (int i = 0; i < MU_N; i++) {
		bool home = mu[i].tx > 0;
		float seed = h2(i, 95), gx, gy, pull = 60;
		int b = i % 3;
		if (home) {
			float swell = part[b] * live;
			gx = mu[i].tx + 3 * sinf(t * (1.1f + seed) + i) + 7 * swell * ear.wave[b][0][(int)(mu[i].ty * 1.3f) & 511];
			gy = mu[i].ty + 3 * cosf(t * (1.3f + seed) + i * 1.7f) - 10 * swell * ear.wave[b][0][(int)(mu[i].tx * .64f) & 511];
			if (wheel > 0) {
				float a = i * 2.399f + t * 3.2f, r = 60 + 300 * sqrtf(seed);
				gx = mixf(gx, 400 + r * 1.2f * cosf(a), wheel);
				gy = mixf(gy, cy + r * .52f * sinf(a), wheel);
			}
		} else { /* one point of the spectrum each, mirrored above and below */
			float q = (nth[i] + .5f) / free_n, x = q * 800, v = ear_wide(x), side = i & 1 ? 1 : -1;
			gx = x + 9 * sinf(t * 2 + i);
			gy = cy + side * (st(196, 104) - 150 * v) + 14 * (seed - .5f) - (side > 0) * 8;
			pull = 110;
		}
		if (fx.still) {
			mu[i].x = gx;
			mu[i].y = gy;
		} else if (dt > 0) {
			float dx = mu[i].x - 400, dy = mu[i].y - cy, len = hypotf(dx, dy) + 30, n = h2(i, ear.kicks + 3);
			if (kick && n < .62f) {
				float p = (260 + 700 * n) * (home ? .8f : 1.2f) * (1 + .6f * ear.drop);
				mu[i].vx += dx / len * p - dy / len * p * .5f;
				mu[i].vy += dy / len * p * .8f + dx / len * p * .35f;
			}
			if (snare && b == 1)
				mu[i].vx += (dx < 0 ? -1 : 1) * 620 * h2(i, ear.snares);
			mu[i].vx += ((gx - mu[i].x) * pull - mu[i].vx * 9.5f) * dt;
			mu[i].vy += ((gy - mu[i].y) * pull - mu[i].vy * 9.5f) * dt;
			mu[i].x += mu[i].vx * dt;
			mu[i].y += mu[i].vy * dt;
		}
		float fast = hypotf(mu[i].vx, mu[i].vy), hot = clampf(fast * .0040f - .15f + (home ? .9f * part[b] * live - .35f : .7f), 0, 1);
		uint32_t ink = fx_mix(0xfff6e8, flock[b], hot);
		int size = LV_CLAMP(0, (int)(1.3f + 2.4f * part[b] * live + (b == 2 ? ear.hat * live : 0)), 3), wing = (int)(t * (9 + 5 * seed + 12 * live * ear.high) + i * 1.3f) % 4, X = lroundf(mu[i].x) - 5, Y = lroundf(mu[i].y) - 4;
		wing = fx.still ? i % 3 : wing == 3 ? 1 : wing;
		show[i] = (typeof(show[i])){ink, LV_CLAMP(-9999, X, 9999), LV_CLAMP(-9999, Y, 9999), wing, size, fast > 190};
	}
	CREW(1) for (int top = 0; top < PH; top += 3 * FX_T) /* they overlap: every band draws all of them, in order */
		for (int i = 0; i < MU_N; i++) {
			int X = show[i].X, Y = show[i].Y, low = top + 3 * FX_T - 1;
			if (show[i].fast) { /* a fast bird is a stroke of light */
				float y1 = mu[i].y, y2 = y1 - mu[i].vy * .040f;
				if (fmaxf(y1, y2) + 4 > top && fminf(y1, y2) - 4 < low)
					fx_line_in(top, low, mu[i].x, y1, mu[i].x - mu[i].vx * .040f, y2, 1.8f, show[i].ink, .8f);
			}
			if (Y > low || Y + 7 < top)
				continue;
			for (int y = LV_MAX(0, top - Y); y < LV_MIN(8, low + 1 - Y); y++)
				fx_row(X & ~3, Y + y, 16, show[i].ink, bird[show[i].wing][show[i].size][X & 3][y], 257, false);
			fx_mark(X, LV_MAX(Y, top), X + 11, LV_MIN(Y + 7, low));
		}
}

/* ---- Version 2 of what. A face without an entry has only one version. ----------------------- */
struct wild_op {
	void (*paint)(uint32_t *out, const struct sky_job *j);
	void (*step)(void);
	int ms;
	void (*layout)(void); /* when the calm one does not fit */
};
static const struct wild_op wild_ops[N_FACES] = {
    [FACE_MOSH] = {wild_dark, mosh2_step, 33},
    [FACE_SMEAR] = {wild_dark, smear2_step, 33},
    [FACE_LOOP] = {wild_dark, loop2_step, 33},
    [FACE_TRACER] = {wild_dark, tracer2_step, 33},
    [FACE_CARRIER] = {wild_dark, carrier2_step, 33},
    [FACE_ECHO] = {wild_dark, echo2_step, 33},
    [FACE_AURORA] = {wild_dark, aurora2_step, 33},
    [FACE_RISO] = {riso_paint, riso2_step, 40},
    [FACE_PHASE] = {wild_dark, phase2_step, 33},
    [FACE_SCOPE] = {wild_dark, scope2_step, 33},
    [FACE_FERRO] = {ferro2_paint, ferro2_step, 40, smear_layout},
    [FACE_GROOVE] = {groove_paint, groove2_step, 40},
    [FACE_SAND] = {sand2_paint, sand2_step, 33},
    [FACE_KNIT] = {wild_dark, knit2_step, 33},
    [FACE_VANES] = {vanes2_paint, vanes2_step, 33, smear_layout},
    [FACE_MURMUR] = {wild_dark, murmur2_step, 33},
};
static bool two_versions(int f)
{
	return wild_ops[f].step != NULL;
}
static bool is_v2(int f)
{
	return face_v2[f] && two_versions(f);
}
