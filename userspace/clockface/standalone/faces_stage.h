/* Faces that listen (sound.h), second part: Ferrofluid, Knit, Vanes, Murmuration. */
#pragma once

/* ==== FERROFLUID: the time in a black liquid that follows a magnet. The bass is the magnet. ========== */
#define FE_Y 0
#define FE_H 400
#define FE_REACH 26 /* how far from an edge the surface still curves */
static float fe_far[2][FE_H][PW]; /* distance to the outline, positive inside. The old and the new time */
static float fe_spike[FE_H][PW], fe_z[FE_H + 2][PW + 8], fe_d[FE_H][PW];
static void ferro_paint(uint32_t *out, const struct sky_job *j)
{
	rgb_t a = hx(j->dark_sky ? 0x6d7288 : 0xe4e6ee), b = hx(j->dark_sky ? 0x3a3d52 : 0xaeb3c6), tint = hx(temp_color(j->celsius));
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float d = hypotf((x - 400) * .62f, y - 150), wall = smooth(60, 420, d), floor_ = smooth(396, 404, y);
			rgb_t c = mixc(mixc(a, b, wall), tint, .07f + .05f * wall);
			c = mixc(c, mulc(c, .80f), floor_);
			PB[y][x][0] = c.r;
			PB[y][x][1] = c.g;
			PB[y][x][2] = c.b;
		}
	paint_flush(out);
}
/* Distance to the outline of the mask, by sweeping twice over it in both directions. Good to about half a pixel. */
static void ferro_distance(const uint8_t *mask, float (*far)[PW], float reach)
{
	static float side[2][FE_H][PW];
	for (int s = 0; s < 2; s++) {
		for (int y = 0; y < FE_H; y++)
			for (int x = 0; x < PW; x++) {
				float in = mask[(FE_Y + y) * PW + x] / 255.f;
				in = s ? in : 1 - in;
				side[s][y][x] = in >= .999f ? 999 : in - .5f > 0 ? in - .5f : 0;
			}
		for (int y = 0; y < FE_H; y++)
			for (int x = 0; x < PW; x++) {
				float *d = &side[s][y][x];
				if (x)
					*d = fminf(*d, d[-1] + 1);
				if (y) {
					*d = fminf(*d, d[-PW] + 1);
					if (x)
						*d = fminf(*d, d[-PW - 1] + 1.414f);
					if (x < PW - 1)
						*d = fminf(*d, d[-PW + 1] + 1.414f);
				}
			}
		for (int y = FE_H - 1; y >= 0; y--)
			for (int x = PW - 1; x >= 0; x--) {
				float *d = &side[s][y][x];
				if (x < PW - 1)
					*d = fminf(*d, d[1] + 1);
				if (y < FE_H - 1) {
					*d = fminf(*d, d[PW] + 1);
					if (x < PW - 1)
						*d = fminf(*d, d[PW + 1] + 1.414f);
					if (x)
						*d = fminf(*d, d[PW - 1] + 1.414f);
				}
			}
	}
	for (int y = 0; y < FE_H; y++)
		for (int x = 0; x < PW; x++)
			far[y][x] = clampf(side[1][y][x] - side[0][y][x], -reach, reach);
	for (int turn = 0; turn < 2; turn++) /* a little rounding: this is a liquid */
		for (int y = 1; y < FE_H - 1; y++)
			for (int x = 1; x < PW - 1; x++)
				side[0][y][x] = (far[y][x] * 4 + far[y][x - 1] * 2 + far[y][x + 1] * 2 + far[y - 1][x] * 2 + far[y + 1][x] * 2 +
						 far[y - 1][x - 1] + far[y - 1][x + 1] + far[y + 1][x - 1] + far[y + 1][x + 1]) / 16,
				far[y - 1][x] = y > 1 && x > 0 ? side[0][y - 1][x] : far[y - 1][x];
}
static void ferro_step(void)
{
	static char shown[6];
	static bool rang;
	static float pull[PW + 4];
	static struct {
		float x, y, vx, vy;
	} drop[9];
	if (!fe_spike[0][0])
		for (int y = 0; y < FE_H; y++)
			for (int x = 0; x < PW; x++) { /* a field of peaks, as magnets make them */
				float near = 99;
				for (int odd = 0; odd < 2; odd++) {
					float dy = remainderf(y - odd * 20, 40), dx = remainderf(x - odd * 11.5f, 23);
					near = fminf(near, hypotf(dx, dy));
				}
				near = clampf(1 - near / 12.8f, 0, 1);
				fe_spike[y][x] = near * near * (1.9f - .9f * near);
			}
	if (strcmp(shown, fx.now) || rang != fx.ring || fx.clock < .1) {
		static uint8_t mask[PW * PH];
		struct type t = {"ExtraBold", st(290, 176), st(180, 108), st(58, 36), st(314, 180)};
		if (strcmp(shown, fx.now) || rang != fx.ring) {
			memcpy(fe_far[0], fe_far[1], sizeof fe_far[0]);
			stamp_time(mask, fx.now, t);
			ferro_distance(mask, fe_far[1], 60);
			if (rang != fx.ring || !*shown || fx.still)
				memcpy(fe_far[0], fe_far[1], sizeof fe_far[0]);
		}
		for (int i = 0; i < 9 && (fx.clock < .1 || !drop[i].x); i++) {
			drop[i].x = 60 + i * 85;
			drop[i].y = 60 + 300 * h2(i, 71);
			drop[i].vx = drop[i].vy = 0;
		}
		COPY(shown, fx.now);
		rang = fx.ring;
	}
	float t = fx.still ? 0 : fx.t, melt = smooth(0, 1, clampf(fx.since / 1.5f, 0, 1)), wind = fx.still ? 0 : .8f + fx.wind * .05f;
	static float strength;
	float want = fx.still ? 0 : snd.live * ((snd.alarm ? 24 : 17) * powf(snd.bass, 1.4f) + 5 * snd.beat);
	strength += (want - strength) * fminf(fx.dt * (want > strength ? 26 : 9), 1);
	for (int x = 0; x < PW; x++) { /* each part of the pool answers to its own band */
		float at = (float)x / PW * (SN_BANDS - 2);
		int b = at;
		pull[x] = strength * .75f + 12 * snd.live * powf(mixf(snd.band[b], snd.band[b + 1], at - b), 2) * !fx.still;
	}
	int rows = st(FE_H, PH - FE_Y - 100);
	rows = LV_MIN(rows, st(FE_H, 330));
	CREW(16) for (int y = 0; y < rows; y++) {
		float sway = wind * sinf(y * .045f + t * 1.3f);
		for (int x = 0; x < PW; x += 4) {
			v4f a = *(v4f *)&fe_far[0][y][x], b = *(v4f *)&fe_far[1][y][x];
			*(v4f *)&fe_d[y][x] = a + (b - a) * melt + sway;
		}
	}
	/* Loose drops circle the digits and join whatever they touch */
	for (int i = 0; i < 9; i++) {
		float r = 7 + 6 * h2(i, 72), a = t * (.16f + .1f * h2(i, 73)) + i * .7f, gx = 400 + 372 * cosf(a), gy = st(200, 116) + st(172, 92) * sinf(a * 1.31f + i);
		if (fx.dt > 0 && !fx.still) {
			drop[i].vx += ((gx - drop[i].x) * 1.2f - drop[i].vx * 1.4f) * fx.dt + (snd.since < .04f ? (h2(i, snd.beats) - .5f) * 260 * snd.live : 0);
			drop[i].vy += ((gy - drop[i].y) * 1.2f - drop[i].vy * 1.4f) * fx.dt + (snd.since < .04f ? (h2(i, snd.beats + 9) - .5f) * 260 * snd.live : 0);
			drop[i].x = clampf(drop[i].x + drop[i].vx * fx.dt, 20, 780);
			drop[i].y = clampf(drop[i].y + drop[i].vy * fx.dt, 34, rows - 44);
		} else if (fx.still) {
			drop[i].x = gx;
			drop[i].y = gy;
		}
		for (int y = LV_MAX((int)(drop[i].y - r - 26) - FE_Y, 0); y < LV_MIN((int)(drop[i].y + r + 26) - FE_Y, rows); y++)
			for (int x = LV_MAX((int)(drop[i].x - r - 26), 0); x < LV_MIN((int)(drop[i].x + r + 26), PW); x++) {
				float d = r - hypotf(x - drop[i].x, y + FE_Y - drop[i].y), *p = &fe_d[y][x], h = clampf(.5f + (d - *p) / 28, 0, 1);
				*p = mixf(*p, d, h) + 14 * h * (1 - h); /* they reach for each other */
			}
	}
	/* height of the surface */
	CREW(16) for (int y = 0; y < rows; y++)
		for (int x = 0; x < PW; x += 4) {
			v4f s = *(v4f *)&fe_spike[y][x] * *(v4f *)&pull[x], d = *(v4f *)&fe_d[y][x] + s * .9f, q = v_clamp(d * (1.f / FE_REACH));
			*(v4f *)&fe_d[y][x] = d;
			*(v4f *)&fe_z[y + 1][x + 4] = q * (2 - q) * FE_REACH * .82f + s * 1.05f * v_clamp(d * .2f);
		}
	memcpy(fe_z[0], fe_z[1], sizeof fe_z[0]);
	memcpy(fe_z[rows + 1], fe_z[rows], sizeof fe_z[0]);
	uint32_t warm = fx_mix(temp_color(fx.celsius), 0xffffff, .15f), cold = fx_mix(warm, 0x6a5bff, .55f);
	const float wr = warm >> 16 & 255, wg = warm >> 8 & 255, wb = warm & 255, cr = cold >> 16 & 255, cg = cold >> 8 & 255, cb = cold & 255;
	CREW(16) for (int y = 0; y < rows; y++) {
		int Y = y + FE_Y, first = PW, last = -1;
		const float *shadow = fe_d[LV_MAX(y - 15, 0)];
		for (int x = 0; x < PW; x += 4) {
			if (fx_shut4(x, Y))
				continue;
			v4f d = *(v4f *)&fe_d[y][x], in = d + .5f, dark = 1 + *(v4f *)&shadow[LV_MAX(x - 8, 0)] * (1 / 20.f);
			v4i some = (in > 0) | (dark > 0);
			if (!(some[0] | some[1] | some[2] | some[3]))
				continue;
			first = LV_MIN(first, x);
			last = x + 3;
			v4u open = fx_open4(x, Y);
			dark = v_clamp(dark);
			fx_over4(x, Y, fx_v4(0x1c1f33), v_alpha(dark * dark * .34f) & open);
			v4i body = in > 0;
			if (!(body[0] | body[1] | body[2] | body[3]))
				continue;
			const float *z = &fe_z[y + 1][x + 4];
			v4f nx = (*(v4f *)(z - 1) - *(v4f *)(z + 1)) * .5f, ny = (*(v4f *)(z - PW - 8) - *(v4f *)(z + PW + 8)) * .5f; /* points away from the slope */
			/* what a glossy black surface mirrors: a wide lamp above, a narrow one at the left, the room below */
			v4f lamp = v_clamp((-ny - .42f) * 5) * v_clamp((1.35f + ny) * 5) * v_clamp((.95f - (v4f)((v4i)nx & 0x7fffffff)) * 3),
			    strip = v_clamp((-nx - .62f) * 5) * v_clamp((1.15f + nx) * 6) * v_clamp((.8f - (v4f)((v4i)ny & 0x7fffffff)) * 3) * .55f,
			    room = v_clamp((ny - .30f) * 1.1f) * .75f, side = v_clamp((nx - .30f) * 1.0f) * .55f, top = .05f + .10f * v_clamp(-ny * .8f + .2f);
			v4f white = v_clamp(lamp + strip) * 250 + top * 150, r = white + room * wr + side * cr, g = white + room * wg + side * cg, b = white + top * 60 + room * wb + side * cb;
			v4u R = v_alpha(r * (1 / 256.f)), G = v_alpha(g * (1 / 256.f)), B = v_alpha(b * (1 / 256.f));
			R -= R >> 8;
			G -= G >> 8;
			B -= B >> 8;
			fx_over4(x, Y, R << 16 | G << 8 | B, v_alpha(in) & open);
		}
		if (last >= 0)
			fx_mark(first, Y, last, Y);
	}
}
static void ferro_layout(void)
{
	listen_footer(406, fx.dark_sky ? 0xf4f5fb : 0x23263a, true);
}

/* ==== KNIT: a temperature blanket. A row a second: the hours ahead, or the song that is playing. ===== */
#define KN_W 10
#define KN_H 8
#define KN_COLS 80
#define KN_ROWS 60
static uint8_t kn_tile[2][KN_H][KN_W]; /* shade and shine of one stitch */
static void knit_paint(uint32_t *out, const struct sky_job *j)
{
	p_fill(hx(0x1c1a22));
	paint_flush(out);
}
static uint32_t knit_wool(float c) /* like temp_color(), but yarn */
{
	static const struct stop s[] = {{-15, 0x6a5aa8}, {-4, 0x3d5fa6}, {6, 0x2f7f9c}, {13, 0x2f8a78}, {19, 0x7a9446}, {24, 0xd29a2e}, {30, 0xc85f2c}, {37, 0xa8322f}};
	rgb_t v = grad(s, 8, c);
	return (uint32_t)v.r << 16 | (uint32_t)v.g << 8 | (uint32_t)v.b;
}
static void knit_stitch(int c, int r, uint32_t yarn)
{
	int x0 = c * KN_W, y0 = PH - (r + 1) * KN_H;
	float mottle = .93f + .14f * h2(c, r * 3 + 1);
	uint32_t shade[2] = {fx_mix(0x0b0910, yarn, mottle), fx_mix(yarn, 0xffffff, .30f * mottle)};
	for (int y = 0; y < KN_H; y++)
		for (int x = 0; x < KN_W; x++) {
			uint32_t c2 = fx_mix(0x100d15, shade[0], kn_tile[0][y][x] / 255.f);
			fx_px(x0 + x, y0 + y, fx_mix(c2, shade[1], kn_tile[1][y][x] / 255.f), 256);
		}
}
static void knit_step(void)
{
	static uint32_t yarn[KN_ROWS][KN_COLS], cloth[KN_ROWS][KN_COLS];
	static uint8_t digit[KN_ROWS][KN_COLS]; /* 1 the time, 2 its outline */
	static char shown[6];
	static bool rang;
	static float at; /* where the needles are, in rows */
	static uint32_t still_key;
	if (!kn_tile[0][4][3])
		for (int y = 0; y < KN_H; y++)
			for (int x = 0; x < KN_W; x++) { /* a V of two strands. It continues into the stitch above. */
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
	bool fresh = strcmp(shown, fx.now) || rang != fx.ring || fx.clock < .1;
	if (strcmp(shown, fx.now) || rang != fx.ring) {
		static uint8_t mask[PW * PH];
		stamp_time(mask, fx.now, (struct type){"Black", st(272, 180), st(181, 120), st(66, 46), st(336, 184)});
		for (int r = 0; r < KN_ROWS; r++)
			for (int c = 0; c < KN_COLS; c++) {
				int sum = 0;
				for (int y = 0; y < KN_H; y += 2)
					for (int x = 0; x < KN_W; x += 2)
						sum += mask[(PH - (r + 1) * KN_H + y) * PW + c * KN_W + x];
				digit[r][c] = sum > 20 * 120;
			}
		for (int r = 0; r < KN_ROWS; r++)
			for (int c = 0; c < KN_COLS; c++)
				if (!digit[r][c] && ((c && digit[r][c - 1] == 1) || (c < KN_COLS - 1 && digit[r][c + 1] == 1) ||
						     (r && digit[r - 1][c] == 1) || (r < KN_ROWS - 1 && digit[r + 1][c] == 1)))
					digit[r][c] = 2;
		COPY(shown, fx.now);
		rang = fx.ring;
	}
	uint32_t plan[KN_ROWS]; /* the hours from now, upwards */
	for (int r = 0; r < KN_ROWS; r++) {
		float h = r * (LV_MAX(wx_hours.n, 2) - 1.001f) / KN_ROWS;
		int i = h;
		float c = wx_hours.n > 1 ? to_c(mixf(wx_hours.h[i].temp, wx_hours.h[i + 1].temp, h - i)) : fx.celsius + 5 * sinf(r * .2f);
		int pop = wx_hours.n > 1 ? wx_hours.h[i].pop : 0;
		plan[r] = fx_mix(knit_wool(c), r % 2 && pop > 45 ? 0xdce9f5 : 0, r % 2 && pop > 45 ? .55f : r % 5 == 4 ? .14f : 0);
	}
	uint32_t first = plan[0] ^ plan[20] << 1 ^ plan[40] << 2;
	if (fresh || still_key != first || fx.still) { /* start with a finished blanket */
		for (int r = 0; r < KN_ROWS; r++)
			for (int c = 0; c < KN_COLS && (still_key != first || fx.still || fx.clock < .1); c++)
				yarn[r][c] = plan[r];
		still_key = first;
	}
	float before = at;
	if (!fx.still && fx.dt > 0)
		at = snd.on ? at + fx.dt * 11 : fmodf(fx.sec, 60) - .001f + (fx.sec < .001f ? 60 : 0);
	if (at >= KN_ROWS)
		at -= KN_ROWS;
	static const uint32_t skeins[6] = {0x2b2440, 0x4a2f6e, 0xa82f5e, 0xe0563a, 0xf2a53a, 0xfff0c2};
	if (!fx.still && fx.dt > 0)
		for (int r = (int)before, n = 0; n < KN_ROWS; r = (r + 1) % KN_ROWS, n++) {
			for (int c = 0; c < KN_COLS && r != (int)at; c++) {
				float q = fabsf(c - 39.5f) / 40 * (SN_BANDS - 1.01f);
				int b = q, level = clampf(mixf(snd.band[b], snd.band[b + 1], q - b) * 1.25f - .22f + (snd.beat > .8f ? .12f : 0), 0, .999f) * 6;
				yarn[r][c] = snd.on ? skeins[level] : plan[r];
			}
			if (r == (int)at || (snd.on ? 0 : fabsf(at - before) > 5 && fabsf(at - before) < 55 && n > 8))
				break;
		}
	/* Only rows that changed are drawn again, on the cloth that is already there. */
	int key[] = {fx.ring, fx.now[0] << 24 | fx.now[1] << 16 | fx.now[2] << 8 | fx.now[3]};
	bool whole = fx_layer(key, sizeof key);
	for (int r = 0; r < KN_ROWS; r++) {
		if (!whole && !memcmp(cloth[r], yarn[r], sizeof yarn[r]))
			continue;
		memcpy(cloth[r], yarn[r], sizeof yarn[r]);
		for (int c = 0; c < KN_COLS; c++)
			knit_stitch(c, r, digit[r][c] == 1 ? 0xfff3df : digit[r][c] == 2 ? fx_mix(yarn[r][c], 0x17131d, .72f) : yarn[r][c]);
		if (!whole)
			fx_layer_rows(PH - (r + 1) * KN_H, PH - r * KN_H - 1);
	}
	if (whole) {
		fx_mark(0, 0, PW - 1, PH - 1);
		fx_layer_end();
	}
	if (fx.still)
		return;
	/* the needles, meeting where the next stitch goes */
	float y = PH - (int)at * KN_H - 5, x = snd.on ? 400 + 330 * sinf(fx.t * 5) : (at - (int)at) * PW, dip = 5 * sinf(fx.t * (snd.on ? 30 : 9));
	for (int s = -1; s <= 1; s += 2) {
		float tx = x + s * 6, ty = y + dip * s * .6f, ex = tx + s * 128, ey = ty - 74 + dip * s;
		fx_line(tx + 3, ty + 5, ex + 3, ey + 5, 9, 0, .28f);
		fx_line(tx, ty, ex, ey, 8, 0xc98b4e, 1);
		fx_line(tx, ty - 2, ex, ey - 2, 2, 0xf0c48c, .9f);
		fx_disc(ex, ey, 9, 0xb5372f, 1);
		fx_disc(ex - 2, ey - 3, 3, 0xf08a7c, 1);
	}
}
static void knit_layout(void)
{
	/* a woven label, sewn on */
	lv_obj_t *tag = box(face, 60, 408, 680, 56, 0xf3e8d2, 6);
	lv_obj_set_style_border_width(tag, 2, 0);
	lv_obj_set_style_border_color(tag, lv_color_hex(0xb8a583), 0);
	char s[340];
	uint32_t ink = 0x3b2a2a;
	snprintf(s, sizeof s, "%s%s", today, !time_12h ? "" : tm_now.tm_hour >= 12 ? "  PM" : "  AM");
	text_at(tag, semi(28), ink, s, LV_ALIGN_LEFT_MID, 20, 0);
	if (song_on()) {
		snprintf(s, sizeof s, *media.artist ? "%s  ·  %s" : "%s", media.title, media.artist);
		lv_obj_t *l = text_at(tag, semi(27), 0xa8322f, s, LV_ALIGN_RIGHT_MID, -20, 0);
		lv_obj_set_width(l, 440);
		lv_obj_set_height(l, lv_font_get_line_height(semi(27)));
		lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
		lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_RIGHT, 0);
		return;
	}
	if (*w_cond) {
		snprintf(s, sizeof s, "%s %s", temperature, strstr(w_text, "  ") ? strstr(w_text, "  ") + 2 : "");
		text_at(tag, semi(28), ink, s, LV_ALIGN_CENTER, *next_alarm_disp ? -16 : 0, 0);
	}
	if (*next_alarm_disp) {
		snprintf(s, sizeof s, LV_SYMBOL_BELL " %s", next_alarm_disp);
		text_at(tag, semi(27), 0xa8322f, s, LV_ALIGN_RIGHT_MID, -18, 0);
	}
}

/* ==== VANES: a wall of needles. They point where the wind goes, except where they show the time. ===== */
#define VA_P 13
#define VA_COLS 61
#define VA_ROWS 31
#define VA_S 16
#define VA_TURNS 64 /* over half a turn: a needle looks the same after that */
static uint8_t va_dot[2][VA_TURNS][VA_S][VA_S]; /* the second is broader, for the time */
static struct {
	float a, v;
} va[VA_ROWS][VA_COLS];
static void vanes_paint(uint32_t *out, const struct sky_job *j)
{
	rgb_t a = hx(j->dark_sky ? 0x2c3140 : 0xf3efe8), b = hx(j->dark_sky ? 0x1b1e29 : 0xd3cdc4);
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float n = (vnoise(x * .35f, y * .35f) - .5f) * .035f, d = smooth(0, 900, hypotf(x - 80, y + 60));
			rgb_t c = mulc(mixc(a, b, d), 1 + n);
			PB[y][x][0] = c.r;
			PB[y][x][1] = c.g;
			PB[y][x][2] = c.b;
		}
	paint_flush(out);
}
static void vanes_step(void)
{
	static uint8_t mask[PW * PH], level[2][VA_ROWS][VA_COLS];
	static char shown[6];
	static bool rang;
	if (!va_dot[0][0][8][8])
		for (int k = 0; k < VA_TURNS; k++)
			for (int y = 0; y < VA_S; y++)
				for (int x = 0; x < VA_S; x++) {
					float a = k * (float)M_PI / VA_TURNS, u = (x - 7.5f) * cosf(a) + (y - 7.5f) * sinf(a), v = (y - 7.5f) * cosf(a) - (x - 7.5f) * sinf(a),
					      w = 2.3f - fabsf(u) * .16f; /* widest at the pivot */
					va_dot[0][k][y][x] = 255 * clampf(w - fabsf(v) + .4f, 0, 1) * clampf(7.1f - fabsf(u), 0, 1);
					va_dot[1][k][y][x] = 255 * clampf(4.4f - fabsf(u) * .20f - fabsf(v) + .4f, 0, 1) * clampf(7.6f - fabsf(u), 0, 1);
				}
	int rows = st(VA_ROWS, 15);
	if (strcmp(shown, fx.now) || rang != fx.ring) {
		stamp_time(mask, fx.now, (struct type){"Black", st(280, 184), st(182, 120), st(62, 46), st(302, 180)});
		memcpy(level[0], level[1], sizeof level[0]);
		for (int r = 0; r < VA_ROWS; r++)
			for (int c = 0; c < VA_COLS; c++) {
				int sum = 0;
				for (int y = 0; y < 12; y += 3)
					for (int x = 0; x < 12; x += 3)
						sum += mask[LV_MIN(r * VA_P + y + 2, PH - 1) * PW + LV_MIN(c * VA_P + x + 4, PW - 1)];
				level[1][r][c] = sum / 16;
			}
		if (rang != fx.ring || !*shown)
			memcpy(level[0], level[1], sizeof level[0]);
		COPY(shown, fx.now);
		rang = fx.ring;
	}
	bool night_ = fx.dark_sky;
	uint32_t pale = night_ ? 0x5a627c : 0xb4aa9c, ink = night_ ? 0xf5f1e8 : 0x20222e, dark = night_ ? 0x0b0d14 : 0x8d857b,
		 live = night_ ? 0xffb04a : 0xe2452c;
	float north = wx_now.ok ? (wx_now.wind_dir + 90) * (float)M_PI / 180 : .35f, gust = fx.still ? 0 : .10f + fx.wind * .010f, dt = fminf(fx.dt, .05f),
	      seconds = fx.still ? -1 : fx.sec * VA_COLS / 60;
	static float ring[4];
	static unsigned struck;
	if (struck != snd.beats && snd.live > .1f)
		ring[snd.beats & 3] = fx.t;
	struck = snd.beats;
	for (int r = 0; r < rows; r++)
		for (int c = 0; c < VA_COLS; c++) {
			float x = c * VA_P + 10, y = r * VA_P + 9, far = hypotf(x - 400, (y - st(200, 100)) * 1.15f), wave = 0,
			      in = (fx.since * 620 > x ? level[1] : level[0])[r][c] / 255.f;
			for (int k = 0; k < 4 && snd.live > 0; k++) { /* each beat runs outwards */
				float age = fx.t - ring[k], d = far - age * 560;
				if (age > 0 && age < 1.2f && d > -70 && d < 70)
					wave += (1 - d * d / 4900) * (1 - age / 1.2f);
			}
			bool foot_ = !fx.ring && r == VA_ROWS - 1;
			float want = north + gust * 2.2f * (vnoise(c * .13f - fx.t * (.25f + fx.wind * .012f), r * .16f) - .5f);
			want += (wave * 1.5f + .5f * snd.level * snd.live * sinf(c * .5f + fx.t * 6)) * (1 - in);
			want = mixf(want, (float)M_PI / 2 + wave * .32f, in); /* upright where the time is */
			if (foot_)
				want = c < seconds ? (float)M_PI / 2 : 0;
			if (fx.still)
				va[r][c].a = want;
			else {
				va[r][c].v += ((want - va[r][c].a) * 130 - va[r][c].v * 15) * dt;
				va[r][c].a += va[r][c].v * dt;
			}
			int k = lroundf(va[r][c].a * VA_TURNS / (float)M_PI) & (VA_TURNS - 1), X = lroundf(x) - 8, Y = lroundf(y) - 8;
			float hot = clampf(wave, 0, 1);
			uint32_t color = fx_mix(fx_mix(pale, live, hot * .75f), ink, in);
			if (foot_)
				color = c < seconds ? live : pale;
			for (int j = 0; j < VA_S; j++) {
				fx_row(X + 2, Y + j + 3, VA_S, dark, va_dot[in > .5f][k][j], 90 + 60 * in, false);
				fx_row(X, Y + j, VA_S, color, va_dot[in > .5f][k][j], 257, false);
			}
			fx_mark(X, Y, X + VA_S + 1, Y + VA_S + 2);
		}
}
static void vanes_layout(void)
{
	listen_footer(412, fx.dark_sky ? 0xf5f1e8 : 0x20222e, true);
}

/* ==== MURMURATION: starlings before they go to roost. ================================================= */
#define MU_N 2500
#define MU_HOME 2260
static struct {
	float x, y, vx, vy, tx, ty;
} mu[MU_N];
static void murmur_paint(uint32_t *out, const struct sky_job *j)
{
	static const struct stop dusk[] = {{0, 0x5b6fae}, {.30f, 0x9b8fc4}, {.55f, 0xe8a7a0}, {.75f, 0xf9c58d}, {.9f, 0xffe1ad}, {1, 0xffe9c4}},
				 day[] = {{0, 0x6fb0dc}, {.4f, 0xa5d2ea}, {.75f, 0xe3ecdf}, {1, 0xf8ecd0}},
				 dull[] = {{0, 0x8c98a8}, {.45f, 0xb3bcc6}, {.8f, 0xd5d3cd}, {1, 0xe0dacd}},
				 dark[] = {{0, 0x2f3d6e}, {.4f, 0x54588f}, {.7f, 0x9a7ba0}, {.9f, 0xd49a94}, {1, 0xe5ae92}};
	bool gray = j->kind >= WK_CLOUDY && j->kind != WK_WIND, low = j->day < .16f || j->day > .80f;
	const struct stop *s = j->dark_sky ? dark : gray ? dull : low ? dusk : day;
	int n = j->dark_sky ? 5 : gray || !low ? 4 : 6;
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			rgb_t c = grad(s, n, y / 424.f);
			float veil = smooth(.48f, .78f, fbm(x * .0035f + 2, y * .014f, 5)) * smooth(440, 200, y);
			c = mixc(c, mixc(c, hx(0xffffff), gray ? .35f : .5f), veil);
			if (!gray)
				c = mixc(c, hx(0xfff2d2), .75f * expf(-hypotf(x - 585, (y - 410) * 1.5f) / 95));
			PB[y][x][0] = c.r;
			PB[y][x][1] = c.g;
			PB[y][x][2] = c.b;
		}
	for (int l = 0; l < 3; l++) { /* hills, then the reeds the birds sleep in */
		rgb_t c = mixc(hx((uint32_t[]){0x8a7ba0, 0x54506f, 0x1d1c2b}[l]), hx(0xffffff), gray && l < 2 ? .15f : 0);
		c = j->dark_sky ? mulc(c, .62f) : c;
		for (int x = 0; x < PW; x++) {
			float top = l < 2 ? (float[]){410, 428}[l] - (float[]){40, 26}[l] * fbm(x * .006f * (l + 1) + l * 5, l + 2, 4) : 452 - 9 * vnoise(x * .05f, 8);
			for (int y = top; y < PH; y++)
				p_over(x, y, c, clampf(y - top, 0, 1));
		}
	}
	rgb_t reed = j->dark_sky ? hx(0x100f1a) : hx(0x1d1c2b);
	for (int i = 0; i < 150; i++) {
		float x = i * 5.5f + 4 * h2(i, 81), h = 22 + 50 * powf(h2(i, 82), 2), lean = (h2(i, 83) - .3f) * 10;
		for (int y = 0; y < h; y++) {
			float q = y / h, w = q > .72f && i % 3 == 0 ? 2.4f : 1.1f - q * .5f;
			for (int k = -3; k <= 3; k++)
				p_over(x + lean * q * q + k, PH - 24 - y, reed, clampf(w - fabsf(k - (x + lean * q * q - floorf(x + lean * q * q))) + .5f, 0, 1));
		}
	}
	paint_flush(out);
}
static void murmur_targets(void)
{
	struct slots s = slots("ExtraBold", st(290, 184), fx.now, st(182, 116), st(54, 36), 400);
	int n = 0;
	for (int k = 0; k <= 4; k++) {
		const struct glyph *g = k < 4 ? s.g[k] : glyph("ExtraBold", st(290, 184), ':');
		if (!g || !g->w)
			continue;
		int area = 0;
		for (int i = 0; i < g->w * g->h; i += 7)
			area += g->a[i] > 128;
		float pen = k < 4 ? s.x[k] : s.colon - g->ox - g->w / 2.f, scale = st(1, 2.4f);
		int want = LV_MIN(k == 4 ? 110 : 540, (int)(area * 7 * scale / 38));
		for (int q = 0; q < 9000 && want > 0 && n < MU_HOME; q++) {
			float u = fmodf(q * .7548777f, 1), v = fmodf(q * .5698403f, 1);
			if (glyph_at(g, u * g->w, v * g->h) < 140)
				continue;
			mu[n].tx = pen + g->ox + u * g->w;
			mu[n].ty = st(306, 182) + g->oy + v * g->h;
			n++;
			want--;
		}
	}
	for (; n < MU_N; n++)
		mu[n].tx = -1;
}
static void murmur_step(void)
{
	static uint8_t bird[3][4][4][8][16]; /* wings, size, and x & 3 */
	static char shown[6];
	static bool rang;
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
	float t = fx.t, dt = fminf(fx.dt, .05f), away = fx.since < 1.5f && strcmp(fx.was, fx.now) ? smooth(1.5f, .9f, fx.since) : 0,
	      hx_ = -80 + fmodf(t, 48) * 210, hy = st(190, 110) + 70 * sinf(t * .9f), swell = snd.live * (.35f * snd.level + .65f * snd.bass), wind = fx.still ? 0 : .5f + fx.wind * .03f;
	bool hawk = hx_ < 880 && !fx.still && snd.live < .5f && !fx.ring;
	uint32_t ink = fx.dark_sky ? 0x141528 : 0x232138;
	struct slots s = slots("ExtraBold", st(290, 184), fx.now, st(182, 116), st(54, 36), 400);
	for (int k = 0; k < 5; k++) { /* the flock as a haze, so that the time reads from far away */
		const struct glyph *g = k < 4 ? s.g[k] : glyph("ExtraBold", st(290, 184), ':');
		if (g)
			fx_glyph(g, k < 4 ? s.x[k] : s.colon - g->ox - g->w / 2.f, st(306, 182), ink, (.20f - .06f * swell) * (1 - away) * (fx.since < 3 && k < 4 && fx.was[k] != fx.now[k] ? clampf(fx.since * .7f - .9f, 0, 1) : 1));
	}
	for (int i = 0; i < MU_N; i++) {
		bool home = mu[i].tx > 0;
		float seed = h2(i, 95), gx, gy;
		if (home) { /* everyone keeps moving inside the shape */
			gx = mu[i].tx + 4 * sinf(t * (1.1f + seed) + i);
			gy = mu[i].ty + 4 * cosf(t * (1.3f + seed) + i * 1.7f);
			gy += wind * 2.2f * sinf(mu[i].tx * .016f - t * 1.7f) - 15 * swell * sinf(mu[i].tx * .022f - t * 5.5f);
			if (away > 0) {
				gx = mixf(gx, 400 + (mu[i].tx - 400) * .55f + 190 * sinf(t * 2.2f + mu[i].ty * .012f), away);
				gy = mixf(gy, st(190, 110) + (mu[i].ty - 200) * .4f + 90 * sinf(t * 2.9f + mu[i].tx * .009f), away);
			}
		} else {
			float a = t * (.22f + .06f * seed) + (i % 3) * 2.1f;
			gx = 400 + 460 * sinf(a) + 70 * (seed - .5f) + 26 * sinf(t * 1.4f + i);
			gy = st(140, 90) + 110 * sinf(a * 1.7f + 1) + 60 * (h2(i, 96) - .5f) + 12 * cosf(t * 1.7f + i);
		}
		if (fx.still) {
			mu[i].x = gx;
			mu[i].y = gy;
		} else if (dt > 0) {
			float ax = (gx - mu[i].x) * 26 - mu[i].vx * 7, ay = (gy - mu[i].y) * 26 - mu[i].vy * 7, m = hypotf(ax, ay);
			if (m > 2600)
				ax *= 2600 / m, ay *= 2600 / m;
			if (hawk) {
				float dx = mu[i].x - hx_, dy = mu[i].y - hy, d2 = dx * dx + dy * dy;
				if (d2 < 80 * 80) {
					float f = 4200 * (1 - d2 / 6400) / (sqrtf(d2) + 1);
					ax += dx * f;
					ay += dy * f;
				}
			}
			mu[i].vx += ax * dt;
			mu[i].vy += ay * dt;
			mu[i].x += mu[i].vx * dt;
			mu[i].y += mu[i].vy * dt;
		}
		/* the dark waves that run through a flock: birds turning over together */
		float roll = sinf(mu[i].x * .021f + mu[i].y * .013f - t * (2.1f + 3 * snd.live)), z = 1.2f + .8f * roll + 1.5f * swell + (home ? 0 : .4f);
		int size = LV_CLAMP(0, (int)z, 3), wing = (int)(t * (9 + 5 * seed) + i * 1.3f) % 4, X = lroundf(mu[i].x) - 5, Y = lroundf(mu[i].y) - 4;
		wing = fx.still ? i % 3 : wing == 3 ? 1 : wing;
		for (int y = 0; y < 8; y++)
			fx_row(X & ~3, Y + y, 16, ink, bird[wing][size][X & 3][y], 200 + 28 * size, false);
		fx_mark(X, Y, X + 11, Y + 7);
	}
	if (hawk) {
		/* seen from the side, gliding, with a slow beat of long bent wings now and then */
		float a = fmodf(t, 3) < 1.2f ? sinf(t * 11) * 13 : -3;
		const float body[] = {hx_ + 19, hy + 1, hx_ + 12, hy - 4, hx_ + 5, hy - 3, hx_ + 9, hy - 14 + a * .5f, hx_ + 1, hy - 25 + a, hx_ - 14, hy - 31 + a * 1.5f,
				      hx_ - 5, hy - 18 + a * .7f, hx_ - 6, hy - 3, hx_ - 26, hy + 1, hx_ - 29, hy + 7, hx_ - 10, hy + 5, hx_ + 6, hy + 5};
		const float wing[] = {hx_ + 6, hy - 1, hx_ + 17, hy - 17 + a * .6f, hx_ + 12, hy - 28 + a, hx_ + 3, hy - 36 + a * 1.6f, hx_ + 5, hy - 19 + a * .8f, hx_ - 3, hy - 1};
		fx_poly(wing, 6, 0x7a4a3a, 1);
		fx_poly(body, 12, 0x4a2622, 1);
	}
}
static void murmur_layout(void)
{
	listen_footer(412, 0xffffff, true);
}
