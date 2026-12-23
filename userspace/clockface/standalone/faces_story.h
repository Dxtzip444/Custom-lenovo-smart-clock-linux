/* Faces with a little world in them: a pixel town, a planet, a sunlit plaza. */
#pragma once

/* ==== TOWN: the skyline is the time. 200 x 120 fat pixels. ================================== */
#define TW 200
#define TH 120
#define TW_GROUND 97
static uint32_t tw[TH][TW];
/* Classic 5x7 font, columns, top bit first: space - . / 0-9 : A-Z and the degree sign */
static const char TW_CHARS[] = " -./0123456789:ABCDEFGHIJKLMNOPQRSTUVWXYZ\xb0";
static const uint8_t TW_FONT[][5] = {
    {0}, {8, 8, 8, 8, 8}, {0, 0x60, 0x60, 0, 0}, {0x20, 0x10, 8, 4, 2}, {0x3e, 0x51, 0x49, 0x45, 0x3e},
    {0, 0x42, 0x7f, 0x40, 0}, {0x42, 0x61, 0x51, 0x49, 0x46}, {0x21, 0x41, 0x45, 0x4b, 0x31}, {0x18, 0x14, 0x12, 0x7f, 0x10},
    {0x27, 0x45, 0x45, 0x45, 0x39}, {0x3c, 0x4a, 0x49, 0x49, 0x30}, {1, 0x71, 9, 5, 3}, {0x36, 0x49, 0x49, 0x49, 0x36},
    {6, 0x49, 0x49, 0x29, 0x1e}, {0, 0x36, 0x36, 0, 0}, {0x7e, 0x11, 0x11, 0x11, 0x7e}, {0x7f, 0x49, 0x49, 0x49, 0x36},
    {0x3e, 0x41, 0x41, 0x41, 0x22}, {0x7f, 0x41, 0x41, 0x22, 0x1c}, {0x7f, 0x49, 0x49, 0x49, 0x41}, {0x7f, 9, 9, 9, 1},
    {0x3e, 0x41, 0x49, 0x49, 0x7a}, {0x7f, 8, 8, 8, 0x7f}, {0, 0x41, 0x7f, 0x41, 0}, {0x20, 0x40, 0x41, 0x3f, 1},
    {0x7f, 8, 0x14, 0x22, 0x41}, {0x7f, 0x40, 0x40, 0x40, 0x40}, {0x7f, 2, 0xc, 2, 0x7f}, {0x7f, 4, 8, 0x10, 0x7f},
    {0x3e, 0x41, 0x41, 0x41, 0x3e}, {0x7f, 9, 9, 9, 6}, {0x3e, 0x41, 0x51, 0x21, 0x5e}, {0x7f, 9, 0x19, 0x29, 0x46},
    {0x46, 0x49, 0x49, 0x49, 0x31}, {1, 1, 0x7f, 1, 1}, {0x3f, 0x40, 0x40, 0x40, 0x3f}, {0x1f, 0x20, 0x40, 0x20, 0x1f},
    {0x3f, 0x40, 0x38, 0x40, 0x3f}, {0x63, 0x14, 8, 0x14, 0x63}, {7, 8, 0x70, 8, 7}, {0x61, 0x51, 0x49, 0x45, 0x43},
    {6, 9, 9, 6, 0}};
/* floor plans: 6 x 7 rooms, two rooms per wall */
static const uint8_t TW_PLAN[10][7] = {
    {63, 51, 51, 51, 51, 51, 63}, {12, 60, 12, 12, 12, 12, 63}, {63, 3, 3, 63, 48, 48, 63}, {63, 3, 3, 31, 3, 3, 63},
    {51, 51, 51, 63, 3, 3, 3},	  {63, 48, 48, 63, 3, 3, 63},	{63, 48, 48, 63, 51, 51, 63}, {63, 3, 3, 3, 3, 3, 3},
    {63, 51, 51, 63, 51, 51, 63}, {63, 51, 51, 63, 3, 3, 63}};
static inline void tpx(int x, int y, uint32_t c)
{
	if ((unsigned)x < TW && (unsigned)y < TH)
		tw[y][x] = c;
}
static inline void tmix(int x, int y, uint32_t c, float a)
{
	if ((unsigned)x < TW && (unsigned)y < TH)
		tw[y][x] = fx_mix(tw[y][x], c, a);
}
static void trect(int x, int y, int w, int h, uint32_t c)
{
	for (int j = 0; j < h; j++)
		for (int i = 0; i < w; i++)
			tpx(x + i, y + j, c);
}
static int ttext(const char *s, int x, int y, uint32_t c)
{
	for (; *s; s++) {
		int ch = (unsigned char)*s;
		if (ch == 0xc2)
			continue; /* UTF-8 lead byte of the degree sign */
		const char *q = strchr(TW_CHARS, toupper(ch));
		if (q && *q)
			for (int i = 0; i < 5; i++)
				for (int j = 0; j < 7; j++)
					if (TW_FONT[q - TW_CHARS][i] >> j & 1)
						tpx(x + i, y + j, c);
		x += 6;
	}
	return x;
}
static void town_tower(int digit, int x, int sunk, int k, bool snow)
{
	static const uint32_t day[] = {0xc8443c, 0x1f7f86, 0x8a3f9c, 0xd26a1e}, dusk[] = {0x9c3f66, 0x2f6a98, 0x7446a8, 0xa84e44};
	uint32_t wall = fx.dark_sky ? dusk[k] : day[k], edge = fx_mix(wall, 0xffffff, .28f), dim = fx_mix(wall, 0, .32f);
	for (int r = 0; r < 7; r++)
		for (int c = 0; c < 6; c++) {
			if (!(TW_PLAN[digit][r] >> (5 - c) & 1))
				continue;
			int X = x + c * 6, Y = TW_GROUND - 63 + r * 9 + sunk;
			bool top = !r || !(TW_PLAN[digit][r - 1] >> (5 - c) & 1), left = !c || !(TW_PLAN[digit][r] >> (6 - c) & 1),
			     right = c == 5 || !(TW_PLAN[digit][r] >> (4 - c) & 1);
			/* somebody turns a light on or off now and then */
			int hour = fx.t / 40 + h2(r * 7 + c, k) * 9;
			bool lit = h2(r * 31 + c + hour * 7, k + digit) < (fx.dark_sky ? .90f : .22f);
			uint32_t glass = lit ? (fx.dark_sky ? 0xffd76a : 0xfff0b8) : fx.dark_sky ? 0x1c2148 : 0xa9d6ea;
			for (int j = 0; j < 9 && Y + j < TW_GROUND; j++)
				for (int i = 0; i < 6; i++) {
					uint32_t p = (i >= 1 && i <= 4 && j >= 2 && j <= 6) ? (i == 2 && !lit ? fx_mix(glass, 0xffffff, .3f) : glass)
						     : (left && !i) || (top && !j)	       ? edge
						     : right && i == 5			       ? dim
											       : wall;
					tpx(X + i, Y + j, p);
				}
			if (top && snow && Y < TW_GROUND)
				for (int i = 0; i < 6; i++)
					trect(X + i, Y - 1 - (h2(X + i, 4) > .4f), 1, 3, 0xf4faff);
		}
}
static void town_car(int x, int y, uint32_t c, bool right)
{
	trect(x, y, 13, 3, c);
	trect(x + 3, y - 3, 7, 3, fx_mix(c, 0, .2f));
	trect(x + 4, y - 2, 2, 2, 0xcdeefa);
	trect(x + 7, y - 2, 2, 2, 0xcdeefa);
	trect(x + 2, y + 3, 2, 2, 0x0c0c12);
	trect(x + 9, y + 3, 2, 2, 0x0c0c12);
	tpx(right ? x + 12 : x, y + 1, 0xfff6c0);
	tpx(right ? x : x + 12, y + 1, 0xff4030);
	if (fx.dark_sky)
		for (int i = 0; i < 12; i++)
			for (int j = -i / 4; j <= i / 4; j++)
				tmix(right ? x + 13 + i : x - 1 - i, y + 1 + j, 0xfff0a0, .4f * (1 - i / 12.f));
}
static void town_step(void)
{
	static const uint32_t skies[][3] = {
	    {0x0a0c26, 0x141a42, 0x2b2c62}, /* night */
	    {0x3a7bd0, 0x62a8e8, 0xa8dcf4}, /* day */
	    {0x3b2a6e, 0xc4506a, 0xffb060}, /* dawn and dusk */
	    {0x5b6b80, 0x8496a8, 0xaab8c2}, /* overcast */
	    {0x10131e, 0x1e2432, 0x333b4c}, /* overcast night */
	};
	bool wet = fx.kind == WK_RAIN || fx.kind == WK_STORM, snow = fx.kind == WK_SNOW,
	     dull = wet || snow || fx.kind == WK_CLOUDY || fx.kind == WK_FOG;
	bool gold = !fx.dark_sky && (fx.day < .08f || fx.day > .9f);
	const uint32_t *sky = skies[dull ? (fx.dark_sky ? 4 : 3) : fx.dark_sky ? 0 : gold ? 2 : 1];
	float bolt = flash(), t = fx.t;
	for (int y = 0; y < TW_GROUND; y++) {
		float v = y * 2 / (float)TW_GROUND, f = (v - (int)v) * 4;
		uint32_t a = sky[(int)v], b = sky[(int)v + 1];
		uint32_t c0 = fx_mix(a, b, floorf(f) / 4), c1 = fx_mix(a, b, floorf(f + .5f) / 4);
		for (int x = 0; x < TW; x++) /* checkerboard dither between the bands */
			tw[y][x] = fx_mix((x + y) & 1 ? c1 : c0, 0xe8e4ff, bolt * .75f);
	}
	if (fx.dark_sky && !dull)
		for (int i = 0; i < 70; i++)
			tmix(h2(i, 1) * TW, h2(i, 2) * 70, 0xffffff, .35f + .45f * sinf(t * (.6f + h2(i, 3) * 2) + i));
	if (!dull || fx.kind == WK_CLOUDY) { /* sun or moon where it really is */
		int sx = 14 + fx.day * 172, sy = 34 - 24 * sinf(fx.day * M_PI), r = fx.dark_sky ? 7 : 8;
		for (int y = -r - 5; y <= r + 5; y++)
			for (int x = -r - 5; x <= r + 5; x++) {
				float d = hypotf(x, y);
				uint32_t c = fx.dark_sky ? 0xf4f0dc : gold ? 0xffe08a : 0xffe25a;
				if (d <= r)
					tpx(sx + x, sy + y, fx.dark_sky && hypotf(x - 3, y + 1) < r - 1 && fx.day < 2 ? fx_mix(c, 0x8c8cb0, .25f) : c);
				else if (!fx.dark_sky && d < r + 4 + sinf(t * 2) && fmodf(atan2f(y, x) * 8 / (2 * M_PI) + 8 + t * .12f, 1) < .34f)
					tpx(sx + x, sy + y, c);
			}
	}
	int clouds = fx.kind == WK_NONE || fx.kind == WK_CLEAR ? 1 : dull ? 10 : 5;
	for (int i = 0; i < clouds; i++) {
		float speed = (.6f + fx.wind * .07f) * (.6f + .8f * h2(i, 31)), x = fmodf(h2(i, 32) * 260 + t * speed, 260) - 40;
		int y = 3 + h2(i, 33) * (dull ? 16 : 24), w = 20 + h2(i, 34) * 18;
		uint32_t top = dull ? (fx.dark_sky ? 0x4a5366 : 0xd0d8de) : fx.dark_sky ? 0x454c86 : gold ? 0xffd0b0 : 0xffffff,
			 low = fx_mix(top, fx.dark_sky ? 0x10142c : 0x5a7090, .38f);
		top = fx_mix(top, 0xffffff, bolt);
		trect(x + 3, y + 3, w - 6, 3, top);
		trect(x + w / 4, y, w / 3, 4, top);
		trect(x + w / 2, y + 1, w / 4, 3, top);
		trect(x, y + 5, w, 3, top);
		trect(x + 2, y + 8, w - 5, 1, low);
	}
	if (bolt > .5f) {
		int x = 20 + h2(fx.t / 6, 8) * 160;
		for (int y = 12; y < TW_GROUND; y++) {
			x += (int)(h2(y / 3, fx.t / 6) * 3) - 1;
			trect(x, y, 2, 1, 0xfffbd0);
		}
	}
	for (int x = 0; x < TW; x++) { /* far away blocks */
		int h = 12 + h2(x / 9, 77) * 26;
		uint32_t far = fx_mix(sky[2], fx.dark_sky ? 0x090b20 : 0x46688c, fx.dark_sky ? .55f : .34f);
		for (int y = TW_GROUND - h; y < TW_GROUND; y++)
			tpx(x, y, fx.dark_sky && x % 3 == 1 && y % 4 == 1 && h2(x, y) > .72f ? fx_mix(far, 0xffd76a, .45f) : far);
	}
	int first = time_12h && fx.now[0] == '0', x0 = 100 - ((4 - first) * 36 + 24 - first * 4) / 2;
	for (int k = first, x = x0; k < 4; k++, x += 40) {
		float s = fx.since - k * .1f;
		int digit = fx.now[k] - '0', sunk = 0;
		if (k == 2)
			x += 12;
		if (fx.was[k] != fx.now[k] && s < 2.6f) { /* the old tower goes down, the new one goes up */
			if (s < 1.1f && fx.was[k] >= '0') {
				digit = fx.was[k] - '0';
				sunk = fmaxf(s, 0) * s * 54;
			} else
				sunk = 64 * (1 - ease_out((s - 1.1f) / 1.5f));
			x += (int)(s * 20) & 1;
		}
		town_tower(digit, x, sunk, k, snow);
		if (sunk)
			for (int i = 0; i < 16; i++) { /* dust */
				float a = fmodf(s * 1.6f + h2(i, 40), 1);
				trect(x + h2(i, 41) * 40 - 2 + (h2(i, 42) - .5f) * 16 * a, TW_GROUND - 2 - a * 12, 3, 3,
				      fx_mix(0xd8c8b0, sky[2], a));
			}
		if (k == 2) {
			uint32_t neon = (int)fx.sec & 1 && !fx.still ? fx_mix(cur_accent, 0, .35f) : cur_accent;
			for (int i = 0; i < 2; i++) {
				trect(x - 11, TW_GROUND - 22 - i * 24, 6, 6, 0xffffff);
				trect(x - 10, TW_GROUND - 21 - i * 24, 4, 4, neon);
			}
			trect(x - 9, TW_GROUND - 16, 2, 16, 0x20222c);
			trect(x - 9, TW_GROUND - 40, 2, 18, 0x20222c);
		}
	}
	/* street */
	trect(0, TW_GROUND, TW, 2, snow ? 0xeaf3fb : fx.dark_sky ? 0x3c4058 : 0x9aa0a8);
	trect(0, TW_GROUND + 2, TW, 12, fx_mix(fx.dark_sky ? 0x171a28 : 0x3e434e, 0xffffff, snow ? .3f : 0));
	for (int x = 0; x < TW; x += 10)
		trect(x, TW_GROUND + 7, 5, 1, fx.dark_sky ? 0x8a7a40 : 0xe8d070);
	for (int i = 0; i < 3; i++) { /* walkers, with umbrellas when it rains */
		float p = h2(i, 51) * 220 + t * (2.2f + i * .9f) * (i & 1 ? -1 : 1);
		int x = (int)fmodf(p + 22000, 220) - 10, leg = (int)(t * 4 + i) & 1 && !fx.still;
		static const uint32_t coat[] = {0xffd23f, 0xff6b8a, 0x6fe0c0};
		trect(x, TW_GROUND - 7, 3, 4, coat[i]);
		trect(x, TW_GROUND - 9, 3, 2, 0xf2c6a0);
		tpx(x + leg, TW_GROUND - 3, 0x181822);
		tpx(x + leg, TW_GROUND - 2, 0x181822);
		tpx(x + 2 - leg, TW_GROUND - 3, 0x181822);
		tpx(x + 2, TW_GROUND - 2, 0x181822);
		if (wet || snow) {
			trect(x - 2, TW_GROUND - 12, 7, 1, coat[(i + 1) % 3]);
			trect(x - 1, TW_GROUND - 13, 5, 1, coat[(i + 1) % 3]);
			tpx(x + 1, TW_GROUND - 11, 0x181822);
		}
	}
	for (int i = 0; i < 2; i++) { /* lamps */
		int x = i ? 193 : 6;
		trect(x, TW_GROUND - 18, 1, 18, 0x22242e);
		trect(x - 1, TW_GROUND - 20, 3, 2, fx.dark_sky ? 0xfff2b0 : 0x5a5e6a);
		if (fx.dark_sky)
			for (int y = 0; y < 18; y++)
				for (int q = -y / 3; q <= y / 3; q++)
					tmix(x + q, TW_GROUND - 18 + y, 0xffe28a, .30f * (1 - y / 20.f));
	}
	/* The tram needs exactly one minute to cross the town. */
	int tram = fx.sec / 60 * (TW + 46) - 40;
	trect(tram, TW_GROUND - 5, 38, 9, fx_mix(cur_accent, 0, .12f));
	trect(tram, TW_GROUND - 1, 38, 1, 0xf6f1e4);
	for (int i = 0; i < 6; i++)
		trect(tram + 2 + i * 6, TW_GROUND - 4, 4, 3, fx.dark_sky ? 0xffe9a0 : 0xbfe6f4);
	trect(tram + 5, TW_GROUND + 4, 4, 1, 0x0c0c12);
	trect(tram + 29, TW_GROUND + 4, 4, 1, 0x0c0c12);
	town_car(TW + 20 - (int)fmodf(t * 17, 330), TW_GROUND + 3, 0x4fa3ff, false);
	town_car((int)fmodf(t * 23 + 90, 410) - 30, TW_GROUND + 8, 0xffc83d, true);
	if (wet)
		for (int i = 0; i < 130; i++) {
			float y = fmodf(h2(i, 61) * 120 + t * (95 + 40 * h2(i, 62)), 118), x = fmodf(h2(i, 63) * 240 - y * .16f + 240, 240) - 20;
			for (int j = 0; j < 3; j++)
				tmix(x, y - j, 0xc8e4ff, .62f - j * .16f);
			if (y > TW_GROUND + 10)
				tmix(x + 1, y - 2, 0xffffff, .5f);
		}
	if (snow)
		for (int i = 0; i < 120; i++) {
			float y = fmodf(h2(i, 64) * 120 + t * (7 + 9 * h2(i, 65)), 112), x = h2(i, 66) * TW + 3 * sinf(t * .8f + i);
			trect(x, y, 1 + (i % 5 == 0), 1 + (i % 5 == 0), 0xffffff);
		}
	if (fx.kind == WK_FOG)
		for (int y = 30; y < TW_GROUND + 14; y++)
			for (int x = 0; x < TW; x++)
				tmix(x, y, fx.dark_sky ? 0x6a7488 : 0xdfe5e8,
				     .62f * smooth(.38f, .75f, vnoise(x * .03f + t * .12f, (y / 3) * .30f)) * smooth(30, 80, y));
	if (fx.kind == WK_WIND)
		for (int i = 0; i < 16; i++) {
			float x = fmodf(h2(i, 67) * 240 + t * (40 + 30 * h2(i, 68)), 240) - 20,
			      y = 20 + h2(i, 69) * 74 + 7 * sinf(t * 2.4f + i * 2);
			trect(x, y, 2, 1 + ((int)(t * 6 + i) & 1), i & 1 ? 0xe8963a : 0x9bc04a);
		}
	/* sign board */
	static const char *words[] = {"", "SUNNY", "PARTLY", "CLOUDY", "FOG", "RAIN", "STORM", "SNOW", "WINDY"};
	enum wx_kind k = kind_of(w_cond);
	char s[64];
	trect(0, TW_GROUND + 14, TW, TH - TW_GROUND - 14, 0x0a0b12);
	ttext(today, 3, 112, 0xf4f4ea);
	snprintf(s, sizeof s, "%s %s", temperature, k == WK_CLEAR && fx.dark_sky ? "CLEAR" : words[k]);
	if (k)
		ttext(s, 100 - (int)strlen(s) * 3 + 6, 112, 0x7fe0ff);
	COPY(s, next_alarm_disp);
	int n = strlen(s);
	if (n > 3 && s[n - 1] == 'M' && s[n - 3] == ' ') /* no room for AM and PM */
		s[n -= 3] = 0;
	ttext(s, TW - 2 - n * 6, 112, 0xffb84d);
	/* Nothing else is drawn on this face, so cells of 4x4 fat pixels that look the same can stay. */
	static uint32_t seen[TH][TW];
	for (int cy = 0; cy < FX_TH; cy++)
		for (int cx = 0; cx < FX_TW; cx++) {
			bool same = !fx_fresh;
			for (int j = 0; j < 4 && same; j++)
				same = !memcmp(&seen[cy * 4 + j][cx * 4], &tw[cy * 4 + j][cx * 4], 16);
			if (same)
				continue;
			fx_held[cy][cx] = 1;
			for (int j = 0; j < 4; j++) {
				const uint32_t *from = memcpy(&seen[cy * 4 + j][cx * 4], &tw[cy * 4 + j][cx * 4], 16);
				for (int y = (cy * 4 + j) * 4; y < (cy * 4 + j) * 4 + 4; y++)
					for (int i = 0; i < 4; i++) {
						int x = cx * FX_T + i * 4;
						v4u *p = (v4u *)&wx_work[y * PW + x], open = fx_open4(x, y);
						*p = *(v4u *)&wx_comp[y * PW + x] = (*p & ~open) | ((from[i] | 0xff000000u) & open);
					}
			}
		}
	fx_fresh = false;
}
static void town_layout(void)
{
}

/* ==== HALO: a planet's edge, seen from orbit. Weather is what the atmosphere does. ============ */
#define HA_CY 690
#define HA_R 600
#define HA_UP 104 /* rows of atmosphere above the edge, and below it */
#define HA_DOWN 40
static float halo_y(float x)
{
	return HA_CY - sqrtf(HA_R * HA_R - (x - 400) * (x - 400));
}
static uint32_t halo_color(enum wx_kind k, float celsius, bool dark)
{
	uint32_t c = fx_mix(0x4f9dff, temp_color(celsius), .42f);
	if (k == WK_CLOUDY || k == WK_FOG || k == WK_SNOW)
		c = fx_mix(c, 0xb9cbe2, .55f);
	else if (k == WK_RAIN || k == WK_STORM)
		c = fx_mix(c, k == WK_STORM ? 0x8a7dff : 0x4a7fd0, .6f);
	return dark ? fx_mix(c, 0x3a55c8, .3f) : c;
}
static void halo_paint(uint32_t *out, const struct sky_job *j)
{
	rgb_t c = hx(halo_color(j->kind, j->celsius, j->dark_sky));
	float sun = j->dark_sky ? -900 : 40 + j->day * 720, base = j->dark_sky ? .20f : .30f;
	bool dull = j->kind >= WK_CLOUDY && j->kind != WK_WIND;
	p_fill(hx(0x020307));
	for (int i = 0; i < 150; i++) {
		float x = h2(i, 1) * PW, m = powf(h2(i, 3), 4);
		p_halo(x, h2(i, 2) * halo_y(x), .42f + .5f * m, hx(0xdfe8ff), (dull ? .16f : .34f) + .5f * m);
	}
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float d = hypotf(x - 400, y - HA_CY) - HA_R, near = expf(-powf((x - sun) / 190, 2));
			if (d < 0) { /* the night side, barely lit from its rim */
				rgb_t in = mixc(hx(0x010205), mulc(c, .16f + .20f * near), expf(d / 46));
				p_over(x, y, in, clampf(-d, 0, 1));
			} else
				p_glow(x, y, mixc(c, hx(0xfff0dc), near * .5f), (base + .5f * near) * expf(-d / (dull ? 34 : 22)));
		}
	paint_flush(out);
}
/* The digits that stay as they are, or else the ones that change right now */
static void halo_digits(uint32_t c, bool still, bool turning)
{
	struct slots now = slots("Light", 246, fx.now, 152, 54, 400), was = slots("Light", 246, fx.was, 152, 54, 400);
	const struct glyph *colon = glyph("Light", 246, ':');
	for (int i = 0; i < 5; i++) {
		/* a new digit appears as the light passes over it */
		float s = i < 4 ? clampf((fx.since - .35f - i * .22f) / .7f, 0, 1) : 1;
		bool changed = i < 4 && turning && fx.was[i] != fx.now[i];
		if (changed == still)
			continue;
		for (int old = changed && s < 1; old >= 0; old--) {
			const struct glyph *g = i == 4 ? colon : old ? was.g[i] : now.g[i];
			float x = i == 4 ? now.colon - colon->ox - colon->w / 2.f : old ? was.x[i] : now.x[i], a = !changed ? 1 : old ? 1 - s : s;
			if (!g || a <= 0)
				continue;
			int X = lroundf(x) + g->ox, Y = 372 + g->oy;
			for (int j = 0; j < g->h; j++) {
				fx_row(X, Y + j, g->w, fx_mix(0xffffff, c, .05f + .38f * smooth(230, 372, Y + j)), g->a + j * g->w, 257 * a, false);
				if (still)
					fx_solid(X, Y + j, g->w, g->a + j * g->w);
			}
			fx_mark(X, Y, X + g->w, Y + g->h);
		}
	}
}
static void halo_step(void)
{
	static const v4u bayer[4] = {{0, 8, 2, 10}, {12, 4, 14, 6}, {3, 11, 1, 9}, {15, 7, 13, 5}};
	static float edge[PW], lean[PW];
	if (!edge[0])
		for (int x = 0; x < PW; x++) {
			edge[x] = halo_y(x);
			lean[x] = (HA_CY - edge[x]) / HA_R;
		}
	enum wx_kind k = fx.kind;
	bool wet = k == WK_RAIN || k == WK_STORM, thick = k == WK_CLOUDY || k == WK_FOG || k == WK_SNOW;
	uint32_t c = halo_color(k, fx.celsius, fx.dark_sky), hot = fx_mix(c, 0xffffff, .72f);
	float t = fx.t, bolt = flash(), bead = fx.sec / 60 * (PW + 40) - 20, wave = fx.since < 2.4f ? fx.since * 560 - 120 : -999,
	      restless = k == WK_WIND ? 1 : k == WK_STORM ? .8f : thick ? .5f : .32f, pace = .10f + fx.wind * .006f;
	struct {
		uint32_t c;
		char now[5], old[4], pad[3];
	} key = {c, {fx.now[0], fx.now[1], fx.now[2], fx.now[3], fx.now[4]}, {0}, {0}};
	bool turning = fx.since < 1.8f;
	if (turning)
		memcpy(key.old, fx.was, 4);
	if (fx_layer(&key, sizeof key)) {
		halo_digits(c, true, turning);
		fx_layer_end();
	}
	if (bolt > .02f) { /* lightning below the clouds, seen from above */
		int n = t / 6;
		float x = 120 + h2(n, 6) * 560;
		fx_glow(x, edge[(int)x] + 70, 120, 0x8f86ff, .5f * bolt);
		fx_glow(x + 40, edge[(int)x] + 46, 46, 0xe6e2ff, .5f * bolt);
	}
	static float power[PW], inv[PW], bright[PW];
	static uint32_t red[PW], green[PW], blue[PW];
	for (int x = 0; x < PW; x++) {
		float curtain = vnoise(x * .011f + t * pace, t * .12f), fine = vnoise(x * .05f - t * pace * 2, 7 + t * .2f),
		      pulse = fabsf(x - wave) < 300 ? expf(-(x - wave) * (x - wave) / 8100) : 0,
		      tail = x < bead ? expf((x - bead) / 120) : x < bead + 60 ? expf((bead - x) / 7) : 0;
		uint32_t tint = fx_mix(c, 0x6affd8, restless > .9f || (k <= WK_CLEAR && fx.dark_sky) ? .6f * fine : .12f * fine);
		power[x] = 65536 * (.10f + restless * (.55f * curtain * curtain + .25f * curtain * fine) + .30f * pulse + (fx.still ? 0 : .16f * tail));
		inv[x] = lean[x] / (15 + (thick ? 16 : 6) * curtain + 44 * restless * curtain * curtain + 26 * pulse) / 16;
		bright[x] = clampf(.42f + .35f * curtain + pulse + (fx.still ? 0 : .5f * tail), 0, 1);
		red[x] = tint >> 16 & 255;
		green[x] = tint >> 8 & 255;
		blue[x] = tint & 255;
	}
	for (int y = 0; y < (int)edge[0] + HA_DOWN; y++) { /* light falls off as (1 - d / 16)^16, very nearly exp(-d) */
		float a = HA_CY - HA_UP - y, b = HA_CY + HA_DOWN - y;
		int far = a > 0 ? sqrtf(fmaxf(HA_R * HA_R - a * a, 0)) : 400, near = b < HA_R ? sqrtf(HA_R * HA_R - b * b) : 0;
		far = LV_MIN(far, 400);
		for (int side = 0; side < 2; side++) {
			int from = side ? 400 + near : 400 - far, to = side ? 400 + far : 400 - near;
			for (int x = from & ~3; x < LV_MIN(to, PW); x += 4) {
				if (fx_shut4(x, y))
					continue;
				v4f d = *(v4f *)&edge[x] - (float)y, up = d * *(v4f *)&inv[x], down = d * (-1 / 7.f / 16);
				v4i over = d >= 0;
				v4f q = 1 - (v4f)(((v4i)up & over) | ((v4i)down & ~over)), fade = (HA_UP - d) * (1 / 32.f);
				v4i lit = (q > 0) & (fade > 0), full = fade > 1;
				fade = (v4f)(((v4i)fade & ~full) | ((v4i)(v4f){1, 1, 1, 1} & full));
				q *= q;
				q *= q;
				q *= q;
				v4i v = __builtin_convertvector(*(v4f *)&power[x] * q * q * fade, v4i) & lit, big = v > 65535;
				v4u w = (v4u)((v & ~big) | (65535 & big)) & fx_open4(x, y), n = (bayer[y & 3] << 12) & (v4u)(w > 200);
				v4u *p = (v4u *)&wx_work[y * PW + x];
				*p = fx_sum4(*p, ((*(v4u *)&red[x] * w + n) >> 16) << 16 | ((*(v4u *)&green[x] * w + n) >> 16) << 8 | (*(v4u *)&blue[x] * w + n) >> 16);
			}
			fx_mark(from, y, to - 1, y);
		}
	}
	for (int x = 0; x < PW; x++) /* the edge itself */
		for (int y = (int)edge[x] - 1; y <= (int)edge[x] + 2; y++)
			fx_px(x, y, hot, 256 * bright[x] * clampf(1.5f - fabsf(y - edge[x]) * lean[x], 0, 1));
	if (!fx.still && bead > 0 && bead < PW) {
		float y = edge[(int)bead];
		fx_glow(bead, y, 26, hot, .55f);
		fx_disc(bead, y, 3.2f, 0xffffff, 1);
	}
	if (wet || k == WK_SNOW)
		for (int i = 0; i < 54; i++) { /* fine and faint, dissolving before it reaches the bottom */
			float x = h2(i, 31) * PW, top = halo_y(x) + 6, span = 440 - top,
			      q = fmodf(h2(i, 32) + t * (wet ? .55f + .35f * h2(i, 33) : .05f + .05f * h2(i, 33)), 1), y = top + q * span,
			      a = sinf(q * M_PI) * (.25f + .35f * h2(i, 34));
			if (wet)
				fx_line(x, y, x, y + 12 + 16 * h2(i, 35), 1.3f, hot, a);
			else
				fx_disc(x + 9 * sinf(t * .5f + i), y, 1.1f + 1.1f * h2(i, 35), 0xffffff, a + .15f);
		}
	if (turning)
		halo_digits(c, false, true);
}
static void halo_layout(void)
{
	char s[256];
	snprintf(s, sizeof s, "%s%s%s%s%s%s", today, *temperature ? "      " : "", temperature,
		 strstr(w_text, "  ") ? strstr(w_text, "  ") + 1 : "", *next_alarm_disp ? "      " LV_SYMBOL_BELL "  " : "", next_alarm_disp);
	text_at(face, font("Medium", 28), 0xa9b9cf, s, LV_ALIGN_TOP_MID, 0, 420);
}

/* ==== SHADOW: digits on a plaza. Their shadows follow the real sun or moon. ================= */
#define SH_BASE 268
#define SH_TOP 40
#define SH_ROWS (SH_BASE + 8 - SH_TOP)
static struct shadow_art {
	uint32_t rgb[SH_ROWS][PW];
	uint8_t a[SH_ROWS][PW], cast[PH - SH_BASE][PW];
} sh, sh_next;
_Static_assert(SH_ROWS >= PH - SH_BASE, "shadow_build() counts in rows of the digits");
static uint8_t sh_mist[128][256];
static uint32_t shadow_ground(enum wx_kind k, bool dark, float day)
{
	static const uint32_t looks[] = {0xc0633f, 0xc9653a, 0xbf6645, 0x6b7a8a, 0x7d8785, 0x46607a, 0x3b3f63, 0x7f9fc2, 0xb07a3c};
	if (dark)
		return fx_mix(looks[k], 0x141c40, .84f);
	float low = 1 - smooth(0, .22f, fminf(day, 1 - day)); /* golden hour turns everything plum */
	return fx_mix(looks[k], 0x9a3358, low * .7f);
}
static void shadow_paint(uint32_t *out, const struct sky_job *j)
{
	rgb_t g = hx(shadow_ground(j->kind, j->dark_sky, j->day));
	float lx = j->day * PW;
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float light = 1.18f - .55f * smooth(60, 780, hypotf(x - lx, (y - 60) * 1.3f)),
			      floor = smooth(SH_BASE - 34, SH_BASE + 30, y);
			rgb_t c = mulc(g, light * mixf(.74f, 1.08f, floor));
			if (y > SH_BASE - 20) { /* paving, in perspective */
				float z = 270 / (y - 205.f), u = (x - 400) * z / 150, v = z * 5,
				      seam = fminf(fabsf(u - roundf(u)) * 150 / z, fabsf(v - roundf(v)) * 54 / (z * z));
				floor *= smooth(290, 350, y);
				c = mulc(c, 1 - .16f * floor * (1 - clampf(seam - .3f, 0, 1)));
				c = mulc(c, 1 + (.09f * h2(roundf(u) * 2 + (u > roundf(u)), roundf(v) * 2 + (v > roundf(v))) - .05f) * floor);
			}
			c = mulc(c, .985f + .03f * vnoise(x * .4f, y * .4f));
			PB[y][x][0] = c.r;
			PB[y][x][1] = c.g;
			PB[y][x][2] = c.b;
		}
	paint_flush(out);
}
/* Rebuild the standing digits and what they cast. up[] is how far each digit has risen, 0..1. */
/* quick: coarser walls and blur, for the frames in which digits fall over and stand up */
/* Rows from..to-1 of the digits and of their shadows. */
static void shadow_build(struct shadow_art *o, const struct slots *s, const float *up, bool quick, int from, int to)
{
	float shear = (.5f - fx.day) * 2.9f, height = sinf(fx.day * M_PI) * .95f + .14f,
	      len = clampf(.62f / height, .62f, 1.75f);
	bool soft = fx.kind >= WK_CLOUDY && fx.kind != WK_WIND;
	int side = shear > 0 ? 1 : -1; /* the wall facing away from the light */
	uint32_t top = fx.dark_sky ? 0xe6ecff : 0xfffaf0, wall = fx_mix(shadow_ground(fx.kind, fx.dark_sky, fx.day), 0x10061c, .45f);
	int floor_to = LV_MIN(to, PH - SH_BASE);
	memset(o->a[from], 0, (to - from) * PW);
	if (floor_to > from)
		memset(o->cast[from], 0, (floor_to - from) * PW);
	for (int k = 0; k < 5; k++) {
		const struct glyph *g = k < 4 ? s->g[k] : glyph("Black", 288, ':');
		if (!g || up[k] < .03f)
			continue;
		int X = k < 4 ? lroundf(s->x[k]) + g->ox : lroundf(s->colon - g->w / 2.f);
		for (int d = 9; d >= 0; d -= quick ? 3 : 1) {
			uint32_t side_c = fx_mix(wall, 0x000000, d * .02f);
			for (int y = from; y < to; y++) {
				int j = (y + SH_TOP - SH_BASE + d * .45f) / up[k] - g->oy;
				if (j < 0 || j >= g->h)
					continue;
				uint32_t c = d ? side_c : fx_mix(top, fx_mix(top, wall, .35f), (float)j / g->h * .7f);
				for (int i = 0; i < g->w; i++) {
					int m = g->a[j * g->w + i], x = X + i + side * d;
					if (!m || (unsigned)x >= PW)
						continue;
					o->rgb[y][x] = m > 250 || !o->a[y][x] ? c : fx_mix(o->rgb[y][x], c, m / 255.f);
					o->a[y][x] = LV_MAX(o->a[y][x], m);
				}
			}
		}
		for (int y = from; y < floor_to; y++) {
			float h = y / (len * up[k]), blur = soft ? 2 + y * .10f : .8f + y * .022f, fade = 1 - .55f * y / (PH - SH_BASE);
			int j = -h - g->oy;
			if (j < 0)
				break;
			for (int x = LV_MAX(0, (int)(X + y * shear - 16)); x < LV_MIN(PW, X + g->w + y * shear + 16); x++) {
				int i = x - X - y * shear, sum = 0;
				if (quick)
					sum = (glyph_at(g, i - blur, j) + glyph_at(g, i, j) + glyph_at(g, i + blur, j)) / 3;
				else {
					for (int q = -2; q <= 2; q++)
						sum += glyph_at(g, i + q * blur, j) + glyph_at(g, i + q * blur * .5f, j + q * blur * .6f);
					sum /= 10;
				}
				sum *= fade;
				if (sum > o->cast[y][x])
					o->cast[y][x] = sum;
			}
		}
	}
}
static void shadow_ground_light(uint32_t dark, int strength, bool clouds, bool wet, int ox, int oy, const int r[4])
{
	uint8_t over[PW] = {0};
	for (int y = LV_MAX(0, r[1] - SH_BASE); y <= r[3] - SH_BASE; y++) {
		float d = (float)y / (PH - SH_BASE), t = fx.t;
		int ripple = wet ? 5 * d * sinf(y * .42f + t * 4) + 3 * d * sinf(y * .17f - t * 2.6f) : 0;
		const uint8_t *mist = sh_mist[(int)(y * (1.4f - .5f * d) + oy) & 127];
		int up = SH_BASE - 2 - y * 1.05f - SH_TOP; /* row that mirrors here */
		if (clouds) /* cloud shadows drift over the plaza */
			for (int x = 0; x < PW; x += 2)
				over[x] = over[x + 1] = mist[((x >> 1) - ox) & 255] * 96 >> 8;
		for (int x = r[0]; x <= r[2]; x += 4) {
			uint32_t s, m;
			memcpy(&s, &sh.cast[y][x], 4);
			memcpy(&m, &over[x], 4);
			if (!(s | m) || fx_shut4(x, y + SH_BASE))
				continue;
			v4u a = ((v4u){s & 255, s >> 8 & 255, s >> 16 & 255, s >> 24} * (uint32_t)strength) >> 8,
			    b = {m & 255, m >> 8 & 255, m >> 16 & 255, m >> 24}, more = (v4u)(b > a);
			a = (a & ~more) | (b & more);
			fx_over4(x, y + SH_BASE, fx_v4(dark), a & (v4u)(a > 2) & fx_open4(x, y + SH_BASE));
		}
		if (wet && up >= 0)
			for (int x = 0; x < PW; x++)
				if ((unsigned)(x + ripple) < PW && sh.a[up][x + ripple])
					fx_px(x, y + SH_BASE, sh.rgb[up][x + ripple], sh.a[up][x + ripple] * (.46f * (1 - d * .7f)));
	}
	fx_mark(0, SH_BASE, PW - 1, PH - 1);
}
static void shadow_digits(float bolt, bool drifts, bool solid)
{
	for (int y = 0; y < SH_BASE + 8 - SH_TOP; y++) {
		int first = PW, last = -1;
		for (int x = 0; x < PW; x += 4) {
			uint32_t m;
			memcpy(&m, &sh.a[y][x], 4);
			if (!m)
				continue;
			first = LV_MIN(first, x);
			last = x + 3;
			if (fx_shut4(x, y + SH_TOP))
				continue;
			v4u a = {m & 255, m >> 8 & 255, m >> 16 & 255, m >> 24}, c = *(v4u *)&sh.rgb[y][x];
			if (bolt > .05f)
				for (int i = 0; i < 4; i++)
					c[i] = fx_mix(c[i], 0xffffff, bolt);
			fx_over4(x, y + SH_TOP, c, (a + (a >> 7)) & fx_open4(x, y + SH_TOP));
		}
		if (last >= 0)
			fx_mark(first, y + SH_TOP, last, y + SH_TOP);
	}
	for (int x = 0; drifts && x < PW; x++) { /* snow on every ledge that faces up */
		int run = 0;
		for (int y = 0; y < SH_BASE - SH_TOP; y++) {
			if (sh.a[y][x] > 120 && !run) {
				fx_rect(x, SH_TOP + y - 4 - 7 * vnoise(x * .06f, y / 40), 1, 11, 0xffffff, .97f);
				run = 1;
			} else if (!sh.a[y][x])
				run = 0;
		}
	}
	for (int y = 0; solid && y < SH_BASE + 8 - SH_TOP; y++)
		fx_solid(0, y + SH_TOP, PW, sh.a[y]);
}
static void shadow_step(void)
{
	static char built[6];
	static float built_day;
	static enum wx_kind built_kind;
	static bool built_dark;
	static int version;
	static double last = 1e9;
	bool wet = fx.kind == WK_RAIN || fx.kind == WK_STORM, snow = fx.kind == WK_SNOW,
	     soft = fx.kind >= WK_CLOUDY && fx.kind != WK_WIND, turning = fx.since < 1.7f;
	float t = fx.t, bolt = flash();
	if (!sh_mist[0][0])
		for (int y = 0; y < 128; y++)
			for (int x = 0; x < 256; x++) { /* wraps around */
				float a = x * 2 * M_PI / 256, b = y * 2 * M_PI / 128;
				sh_mist[y][x] = 1 + 254 * smooth(.50f, .72f, fbm(cosf(a) * 2.2f + cosf(b) * 1.1f + 9, sinf(a) * 2.2f + sinf(b) * 1.1f + 5, 4));
			}
	static struct slots next;
	static int row = SH_ROWS; /* of sh_next, SH_ROWS when there is nothing to do */
	static const float standing[5] = {1, 1, 1, 1, 1};
	bool fresh = fx.clock < last; /* the face was just opened */
	last = fx.clock;
	if (fresh || turning || strcmp(built, fx.now) || fabsf(built_day - fx.day) > .004f || built_kind != fx.kind || built_dark != fx.dark_sky) {
		struct slots s = slots("Black", 288, fx.now, 166, 74, 400), old = slots("Black", 288, fx.was, 166, 74, 400);
		float up[5] = {1, 1, 1, 1, 1};
		for (int k = 0; k < 4; k++) {
			float q = fx.since - (3 - k) * .12f;
			if (fx.was[k] == fx.now[k])
				continue;
			if (q < .45f) { /* lies down ... */
				s.g[k] = old.g[k];
				s.x[k] = old.x[k];
				up[k] = 1 - powf(fmaxf(q, 0) / .45f, 2);
			} else /* ... and the next one stands up */
				up[k] = ease_back((q - .45f) / .8f);
		}
		/* The full picture takes half a second to work out: a few rows per frame, behind a quick one. */
		if (turning || fresh || fx.still || strcmp(built, fx.now)) {
			shadow_build(&sh, &s, up, !fx.still, 0, SH_ROWS);
			version++;
		}
		next = s;
		row = turning || fx.still ? SH_ROWS : 0;
		COPY(built, fx.now);
		if (turning)
			*built = 0; /* once more when everything stands */
		built_day = fx.day;
		built_kind = fx.kind;
		built_dark = fx.dark_sky;
	}
	if (row < SH_ROWS) {
		int to = LV_MIN(row + 5, SH_ROWS);
		shadow_build(&sh_next, &next, standing, false, row, to);
		row = to;
		if (row == SH_ROWS) {
			sh = sh_next;
			version++;
		}
	}
	uint32_t ground = shadow_ground(fx.kind, fx.dark_sky, fx.day), dark = fx_mix(ground, fx.dark_sky ? 0x02030c : 0x2a0a26, .88f);
	int strength = 256 * (soft ? .40f + .5f * bolt : fx.dark_sky ? .72f : .74f);
	int ox = t * (4 + fx.wind * .9f), oy = t * 1.5f;
	bool clouds = fx.kind != WK_NONE && fx.kind != WK_CLEAR && !soft;
	/* digits and shadows only move with the minute, unless there are clouds, puddles or lightning */
	bool quiet = !clouds && !wet;
	int key[] = {turning, version, quiet, snow, dark, strength, bolt > .05f ? bolt * 256 : 0};
	if (turning)
		memset(key + 1, 0, sizeof key - sizeof *key);
	static const int whole[4] = {0, 0, PW - 1, PH - 1};
	int part[4];
	if (fx_patch(key, sizeof key, SH_BASE + 8, part)) {
		if (quiet && !turning)
			shadow_ground_light(dark, strength, false, false, 0, 0, part);
		fx_patch_end(part);
	}
	if (fx_layer(key, sizeof key)) {
		if (quiet && !turning)
			shadow_ground_light(dark, strength, false, false, 0, 0, whole);
		if (!turning)
			shadow_digits(bolt, snow, fx.kind != WK_FOG);
		fx_layer_end();
	}
	if (turning || !quiet)
		shadow_ground_light(dark, strength, clouds, wet, ox, oy, whole);
	/* beetle: crosses the plaza once a minute */
	float bx = -20 + fx.sec / 60 * (PW + 40), by = 352 + 7 * sinf(fx.sec * .5f), bd = 3.5f * cosf(fx.sec * .5f);
	for (int i = -1; i <= 1; i++)
		for (int s = -1; s <= 1; s += 2) {
			float w = 4 * sinf(t * 13 + i * 2 + s);
			fx_line(bx + i * 6, by, bx + i * 7 + w, by + s * 11, 2.2f, 0x140a14, .9f);
		}
	fx_ellipse(bx + (.5f - fx.day) * 20, by + 7, 13, 5, dark, .5f);
	fx_ellipse(bx, by, 12, 8, 0x140a14, 1);
	fx_ellipse(bx - 1, by - 1, 10, 6, cur_accent, 1);
	fx_line(bx - 10, by - 1, bx + 7, by - 1 + bd * .2f, 1.6f, 0x140a14, 1);
	fx_disc(bx + 11, by, 5, 0x140a14, 1);
	if (fx.kind <= WK_PARTLY && !fx.dark_sky) { /* a bird's shadow */
		float q = fmodf(t, 23) / 5, wing = 10 * sinf(t * 9), x = q * (PW + 120) - 60, y = 440 - q * 70;
		if (q < 1.1f && !fx.still) {
			float p[] = {x - 9, y, x - 34, y - 12 - wing, x - 12, y + 7, x, y + 5, x + 16, y + 9, x + 34, y - 8 + wing, x + 9, y - 2, x + 3, y - 7};
			fx_poly(p, 8, dark, .5f);
		}
	}
	if (wet)
		for (int i = 0; i < 16; i++) { /* rain rings on the wet stone */
			float q = t * 1.3f + h2(i, 71), life = q - (int)q, z = h2(i, (int)q + 72), y = SH_BASE + 24 + z * 180, x = h2(i, (int)q + 90) * PW,
			      r = (4 + 22 * life) * (.5f + z);
			for (int a = 0; a < 26; a++) {
				float u = a * 2 * M_PI / 26;
				fx_disc(x + cosf(u) * r, y + sinf(u) * r * .34f, .8f, 0xe8f4ff, .6f * (1 - life));
			}
		}
	if (fx.kind == WK_WIND)
		for (int i = 0; i < 14; i++) {
			float x = fmodf(h2(i, 73) * 900 + t * (120 + 110 * h2(i, 74)), 900) - 50, y = 290 + h2(i, 75) * 170, z = 14 + 12 * fabsf(sinf(t * 2.4f + i));
			fx_ellipse(x + z * (.5f - fx.day) * 2, y + z * .5f, 7, 2.5f, dark, .5f);
			fx_ellipse(x, y - z, 5 + 4 * fabsf(cosf(t * 6 + i)), 4, i & 1 ? 0xf0b040 : 0xe06a30, 1);
		}
	if (turning)
		shadow_digits(bolt, false, false);
	if (fx.kind == WK_FOG) {
		fx_mark(0, 150, PW - 1, SH_BASE + 59);
		for (int y = 150; y < SH_BASE + 60; y++)
			for (int x = 0; x < PW; x++)
				fx_px(x, y, 0xb8c0be, (mixf(0, 150, smooth(150, SH_BASE, y)) * (150 + (sh_mist[(y + oy) & 127][((x >> 1) - ox) & 255] >> 1)) * (1 - smooth(SH_BASE, SH_BASE + 60, y))) / 256);
	}
}
static void shadow_layout(void)
{
	footer(408, 0xfff6e8, true);
}
