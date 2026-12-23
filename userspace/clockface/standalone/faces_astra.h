/* Still ink lives on the painter or in LVGL. Only the moving pieces touch the framebuffer. */
#pragma once

static float as_phase(float x)
{
	return x - floorf(x);
}
static float as_wind(void)
{
	return fx.kind == WK_NONE ? 0 : clampf(fx.wind / 44, 0, 1);
}
static const char *as_sky(void)
{
	static const char *const as_names[] = {"",     "Sunny", "Partly cloudy", "Cloudy", "Fog",
					       "Rain", "Storm", "Snow",		 "Windy"};
	if (fx.kind == WK_CLEAR && fx.dark_sky)
		return "Clear";
	if (fx.kind == WK_SNOW && !strcmp(w_cond, "hail"))
		return "Hail";
	return as_names[fx.kind];
}
static void as_label(int x, int y, int width, const lv_font_t *f, uint32_t c, const char *s)
{
	lv_obj_t *l = text_at(face, f, c, s, LV_ALIGN_CENTER, x - 400, y - 240);
	lv_obj_set_width(l, width);
	lv_obj_set_height(l, lv_font_get_line_height(f));
	lv_label_set_long_mode(l, LV_LABEL_LONG_MODE_DOTS);
	lv_obj_set_style_text_align(l, LV_TEXT_ALIGN_CENTER, 0);
}
static void as_date(int x, int y, uint32_t c)
{
	char s[48];
	strftime(s, sizeof s, time_12h ? "%a, %b %-d    %p" : "%a, %b %-d", &tm_now);
	as_label(x, y, 322, semi(34), c, s);
}
static void as_alarm(int x, int y, uint32_t c)
{
	if (*next_alarm_disp) {
		char s[88];
		snprintf(s, sizeof s, LV_SYMBOL_BELL "  %s", next_alarm_disp);
		as_label(x, y, 310, semi(34), c, s);
	}
}
static void as_weather(int x, int y, uint32_t c)
{
	char s[64];
	snprintf(s, sizeof s, "%s%s%s", as_sky(), temp_ok && fx.kind ? "  " : "", temp_ok ? temperature : "");
	as_label(x, y, 338, semi(36), c, s);
}
static void as_grain(uint32_t *out, float strength)
{
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++)
			p_mul(x, y, 1 + strength * (h2(x, y) - .5f));
	paint_flush(out);
}
/* A pointed, two-tone leaf from base to tip, also used for petals and pine branches. */
static void as_leaf(float x, float y, float dx, float dy, float w, uint32_t c)
{
	float len = hypotf(dx, dy), u = dx / len, v = dy / len;
	rgb_t ink = hx(c);
	for (int j = y + fminf(0, dy) - w - 1; j <= y + fmaxf(0, dy) + w + 1; j++)
		for (int i = x + fminf(0, dx) - w - 1; i <= x + fmaxf(0, dx) + w + 1; i++) {
			float t = ((i - x) * u + (j - y) * v) / len, d = (j - y) * u - (i - x) * v;
			if (t < 0 || t > 1)
				continue;
			float a = 4 * t * (1 - t) * w - fabsf(d) + .5f;
			p_over(i, j, mulc(ink, (.68f + .32f * t) * (d < 0 ? .83f : 1)), a);
		}
}
static void as_fall(int n, uint32_t c)
{
	bool snow = fx.kind == WK_SNOW;
	if (!snow && fx.kind != WK_RAIN && fx.kind != WK_STORM)
		return;
	for (int i = 0; i < n; i++) {
		float s = h2(i, 310), t = fx.t * (.65f + s), wind = as_wind(),
		      x = 840 * as_phase(h2(i, 311) - t * (.01f + .1f * wind)) - 20,
		      y = 510 * as_phase(h2(i, 314) + t * (snow ? .072f : .66f)) - 20;
		if (snow)
			fx_disc(x + 8 * sinf(2 * t + i), y, 1 + s * 2, c, .28f + s * .65f);
		else
			fx_line(x, y, x - 2 - 7 * wind, y + 7 + 10 * s, 1.6f, c, .24f + s * .36f);
	}
}

/* Koi. The scallops are a woodblock wave pattern seen through the pond. */
static void as_koi_paint(uint32_t *out, const struct sky_job *j)
{
	uint32_t water = j->kind == WK_STORM  ? 0x514574
			 : j->kind == WK_SNOW ? 0x5486aa
			 : j->kind == WK_FOG  ? 0x648386
			 : j->kind == WK_RAIN ? 0x146587
					      : 0x08867e;
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float d = hypotf((x - 420) * .65f, y - 80),
			      m = smooth(80, 520, d) * (.64f + .48f * vnoise(x * .009f, y * .021f));
			p_over(x, y, mixc(hx(0x051628), hx(water), m * (j->dark_sky ? .6f : 1)), 1);
			float u = x % 96 - 48, v = y % 36;
			if ((y / 36) & 1)
				u = fabsf(u) - 48;
			float r = hypotf(u, 66 - v);
			if (r > 66)
				r = hypotf(48 - fabsf(u), 102 - v);
			float line = fabsf(fmodf(r, 11) - 9);
			p_glow(x, y, hx(0x8debd7), smooth(1.8f, .25f, line) * .17f * m);
		}
	static const int as_pads[][3] = {{-10, 315, 62}, {42, 377, 61},	 {118, 451, 69}, {3, 488, 44},
					 {163, 396, 25}, {718, 459, 55}, {780, 401, 49}, {825, 476, 58},
					 {777, 13, 42},	 {19, -6, 61}};
	for (int k = 0; k < 10; k++) {
		int cx = as_pads[k][0], cy = as_pads[k][1], r = as_pads[k][2];
		p_disc(cx, cy + 6, r, hx(0x021421), .42f);
		for (int y = -r; y <= r; y++)
			for (int x = -r; x <= r; x++) {
				float d = hypotf(x, y), a = atan2f(y, x) + k * 4.1f;
				if (d > r || cosf(a) > .965f)
					continue;
				float l = .38f + .42f * d / r + .13f * sinf(a * 12);
				rgb_t c = mixc(hx(0x093641), hx(k % 3 ? 0x63b07a : 0xb2c855), l);
				if (j->kind == WK_SNOW)
					c = mixc(c, hx(0xd9faff), .55f);
				p_over(cx + x, cy + y, mulc(c, j->dark_sky ? .68f : 1), clampf(r - d, 0, 1));
			}
	}
	for (int k = 0; k < 2; k++) {
		float x = k ? 732 : 85, y = k ? 418 : 393;
		for (int i = 0; i < 20; i++) {
			float a = i * .62832f + (i >= 10 ? .31f : 0), r = (i < 10 ? 47 : 31) * (k ? .7f : 1);
			as_leaf(x, y, r * cosf(a), r * sinf(a), r * .26f, i < 10 ? 0xff8a99 : 0xfff4dc);
		}
		p_disc(x, y, k ? 7 : 10, hx(0xffbf41), 1);
	}
	as_grain(out, .13f);
}
static void as_koi_layout(void)
{
	as_date(*next_alarm_disp ? 226 : 400, 44, 0xb0e7df);
	as_alarm(574, 44, 0xf5dcad);
	as_label(400, 172, 792, font("Medium", 266), 0xfff8e8, walltime);
	as_weather(400, 301, 0xffe1ac);
}
/* Sample transverse slices along a flexing spine. Wavelength shrinks toward the tail. */
static void as_fish(float x, float y, int dir, float t, float size, uint32_t patch)
{
	/* Let the fish dive under the lily pads near the edges. */
	float depth = smooth(378, 237, fabsf(x - dir * 50 * size - 400));
	if (depth <= 0)
		return;
	float spine[151], wave = sinf(t - 5);
	for (int i = 0; i <= 150; i++) {
		float u = i / 150.f;
		spine[i] = y + size * (2 + 19 * u * u) * sinf(t - 3 * u - 2 * u * u);
	}
	for (int s = -1; s <= 1; s += 2) {
		float v = s * size, p[] = {x - dir * 33 * size, y,
					   x - dir * 40 * size, y + 35 * v,
					   x - dir * 56 * size, y + 40 * v + 4 * wave,
					   x - dir * 60 * size, y + 33 * v,
					   x - dir * 49 * size, y};
		float fin[] = {x - dir * 70 * size, y,		x - dir * 80 * size, y + 21 * v,
			       x - dir * 90 * size, y + 22 * v, x - dir * 79 * size, y};
		fx_poly(p, 5, 0xffead0, .72f * depth);
		fx_poly(fin, 4, 0xffead0, .72f * depth);
	}
	for (int i = 0; i <= 150; i++) {
		float u = i / 115.f,
		      w = i <= 115 ? 42 * sqrtf(u * (1 - u)) * (1.42f - u) + 2 : 2 + (i - 115) * .53f;
		float half = w * size, cy = spine[i], cx = x - i * dir * size;
		int X = lroundf(cx);
		fx_mark(X, cy - half - 1, X, cy + half + 1);
		for (int j = floorf(cy - half); j <= cy + half + 1; j++) {
			float v = (j - cy) / half, z = (j - cy) / size;
			if (i > 135 && fabsf(v) < (i - 135) * .052f)
				continue;
			bool spot = (i - 21) * (i - 21) + z * z < 152 ||
				    (i - 54) * (i - 54) + (z - 7) * (z - 7) < 345 ||
				    (i - 82) * (i - 82) + (z + 6) * (z + 6) < 170 || i > 118;
			uint32_t c = spot ? patch : 0xfff2cd;
			if ((i - 38) * (i - 38) + (z + 11) * (z + 11) < 62 ||
			    (i - 71) * (i - 71) + (z - 6) * (z - 6) < 35)
				c = 0x242334;
			fx_px(X, j, fx_mix(c, 0x08263b, .31f * v * v),
			      depth * (i > 115 ? 198 : 256) * clampf(half - fabsf(j - cy) + .5f, 0, 1));
		}
	}
	for (int s = -1; s <= 1; s += 2) {
		float ex = x - dir * size * 14, ey = spine[14] + s * 11 * size;
		fx_disc(ex, ey, 3, 0x1e1722, depth);
		fx_disc(ex, ey - 1, 1, 0xffffff, depth);
	}
}
static void as_koi_step(void)
{
	float leap = sinf(smooth(0, 2, fx.since) * M_PI);
	float t = fx.still ? 2 : fx.t, a = t * (3.2f + as_wind()) + leap * 3;
	for (int i = 0; i < 2; i++) {
		float q = as_phase(.474f + i * .158f + t / 32);
		float x = 46 + q * 818;
		as_fish(i ? 800 - x : x, (i ? 433 : 363) + 12 * sinf(6.283f * q + i) - 18 * leap, i ? -1 : 1,
			a + i * 3, i ? .79f : 1, i ? 0xffb429 : 0xfb4521);
	}
	bool rain = fx.kind == WK_RAIN || fx.kind == WK_STORM;
	int n = rain ? 18 : 4;
	for (int i = 0; i < n; i++) {
		float q = as_phase(t * (rain ? .66f : .35f) + h2(i, 90)), x = h2(i, 22) * 800,
		      y = h2(i, 70) * 480;
		fx_ring(x, y, 2 + q * 39, 1.6f, 0xb8eeff, .52f * (1 - q));
		if (rain)
			fx_ring(x, y, 2 + q * 25, 1, 0xccf6ff, .39f * (1 - q));
	}
	if (fx.since < 2)
		for (int i = 0; i < 3; i++)
			fx_ring(400, 385, 6 + fx.since * (42 + i * 18), 2, 0xfff6d2, .8f - .4f * fx.since);
	as_fall(47, 0xd0faff);
}

/* Airmail. A screen-printed sky and a little banner tow. */
static void as_airmail_paint(uint32_t *out, const struct sky_job *j)
{
	static const uint32_t as_sky_inks[] = {0x275b77, 0x047598, 0x23648b, 0x566c82, 0x697e80,
					       0x385576, 0x433b5e, 0x487d99, 0x157979};
	rgb_t ink = hx(as_sky_inks[j->kind]), paper = hx(0xffe8bf);
	if (j->dark_sky)
		ink = mulc(ink, .41f);
	bool sunny = j->kind == WK_CLEAR || j->kind == WK_PARTLY;
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float a = atan2f(y - 343, x - 687), ray = sunny && sinf(23 * a) > 0 ? .045f : 0;
			p_over(x, y, mixc(ink, paper, .2f * smooth(130, 415, y) + ray), 1);
		}
	if (sunny) {
		if (!j->dark_sky)
			p_disc(687, 344, 59, hx(0xffae39), 1);
		else /* a crescent, with the sky showing through the rest */
			for (int y = 284; y < 405; y++)
				for (int x = 627; x < 748; x++)
					p_over(x, y, paper,
					       clampf(59.5f - hypotf(x - 687, y - 344), 0, 1) *
						   clampf(hypotf(x - 667, y - 326) - 50.5f, 0, 1));
	}
	for (int k = 0; k < 3; k++) {
		rgb_t c = mixc(ink, paper, (j->dark_sky ? .19f : .44f) + k * .18f);
		for (int i = 0; i < 19; i++) {
			float r = 32 + 62 * h2(i, k + 2), y = 440 + k * 37 - 54 * cosf(i * .63f + k);
			if (!sunny)
				y -= 20;
			p_disc(i * 48, y, r, c, 1);
		}
	}
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			int d = LV_MIN(LV_MIN(x, 799 - x), LV_MIN(y, 479 - y));
			if (d < 19) {
				int s = (x + y + 8) % 76;
				p_over(x, y, d < 14 && s % 38 < 22 ? hx(s < 38 ? 0xcc442d : 0x143656) : paper,
				       1);
			}
		}
	as_grain(out, .115f);
}
static char as_banner[64];
static float as_banner_width;
static void as_airmail_layout(void)
{
	as_date(*next_alarm_disp ? 208 : 400, 58, 0xfff0cc);
	as_alarm(592, 58, 0xfff0cc);
	const lv_font_t *f = font("BarlowCondensed-SemiBold", 320);
	as_label(406, 196, 750, f, 0x142c49, walltime);
	as_label(400, 188, 750, f, 0xffedc1, walltime);
	snprintf(as_banner, sizeof as_banner, "%s%s%s", as_sky(), temp_ok && fx.kind ? "  " : "",
		 temp_ok ? temperature : "");
	if (!*as_banner)
		COPY(as_banner, "Air Mail");
	/* Prime the glyph masks here, never while the plane is moving. */
	as_banner_width = text_width("Bold", 34, as_banner);
}
static void as_airmail_step(void)
{
	float t = fx.t, u = t * (1.1f + as_wind()), loop = 6.283f * smooth(0, 2.5f, fx.since);
	float x = 556 + 96 * sinf(.24f * t) + 30 * sinf(loop), y = 384 + 12 * sinf(u) - 11 * (1 - cosf(loop));
	uint32_t red = fx_mix(0xd22f20, cur_accent, .24f), ink = 0x142840, cream = 0xffeaba;
	float w = as_banner_width + 48;
	x = mixf(fmaxf(w + 184, 416), 684, (x - 430) / 252);
	float end = x - 153, l = end - w;
	float flap = 7 * sinf(4 * u);
	for (int i = 0; i < 2; i++) {
		float p = i ? 30 : -30;
		fx_line(end, y + p, x - 89, y, 2, ink, 1);
	}
	float banner[] = {end, y - 32, l, y - 32 + flap, l + 17, y + flap, l, y + 32 + flap, end, y + 32};
	fx_poly(banner, 5, red, 1);
	for (int i = -1; i <= 1; i += 2)
		fx_line(l + 9, y + i * 26 + flap, end - 5, y + i * 26, 1.6f, cream, .92f);
	fx_text("Bold", 34, as_banner, end - w / 2 + 5, y + 12 + flap / 2, .5f, 0xfffaea, 1);
	/* Tail, undercarriage, fuselage, wing struts and spinning propeller. */
	float tail[] = {x - 97, y,	x - 103, y - 37, x - 88, y - 37, x - 65,
			y - 5,	x - 42, y - 2,	 x - 42, y + 11, x - 93, y + 4};
	fx_poly(tail, 7, red, 1);
	fx_line(x - 96, y - 31, x - 90, y - 13, 5, cream, 1);
	fx_line(x - 106, y - 2, x - 69, y - 2, 6, ink, 1);
	fx_line(x + 2, y + 7, x + 20, y + 32, 5, ink, 1);
	fx_disc(x + 21, y + 32, 10, ink, 1);
	fx_disc(x + 21, y + 32, 4, cream, 1);
	fx_ellipse(x - 5, y - 12, 16, 14, ink, 1);
	fx_ellipse(x - 2, y - 16, 10, 7, 0x9ce0ec, 1);
	fx_ellipse(x - 10, y, 65, 17, red, 1);
	fx_line(x - 74, y, x + 32, y, 4, cream, 1);
	fx_rect(x + 32, y - 15, 14, 31, ink, 1);
	for (int i = -1; i <= 1; i += 2)
		fx_line(x - 4 + i * 19, y - 34, x - 3 + i * 15, y + 13, 4, ink, 1);
	fx_line(x - 41, y - 35, x + 29, y - 35, 10, red, 1);
	fx_line(x - 37, y + 12, x + 27, y + 12, 10, ink, 1);
	fx_ellipse(x + 54, y, 5, 38, cream, .52f);
	float blade = 34 * sinf(t * 18);
	fx_line(x + 54, y - blade, x + 54, y + blade, 5, ink, .83f);
	fx_disc(x + 54, y, 6, red, 1);
	if (fx.since < 2.5f)
		for (int i = 0; i < 14; i++) {
			float q = as_phase(fx.since * .4f + i * .07143f);
			fx_disc(l - 12 - q * 133, y + flap + 24 * sinf(6 * q), 3 + 9 * q, cream, 1 - q);
		}
	as_fall(38, 0xffffff);
}

/* Bloom. Petals on a cut-paper vine open wider in sun, close in rain and turn icy in snow. */
static const struct {
	int x, y, r, n;
	uint32_t color;
} as_flowers[] = {{32, 62, 93, 8, 0xff6545},   {163, 25, 60, 12, 0xffbc3d},   {774, 120, 80, 6, 0xea89b6},
		  {651, 32, 70, 9, 0x9c8aff},  {780, 428, 109, 11, 0xff6738}, {600, 460, 68, 7, 0xffbe36},
		  {103, 452, 96, 7, 0xe986bd}, {262, 464, 56, 8, 0xff704c},   {-8, 310, 65, 11, 0xa18bff}};
static void as_bloom_paint(uint32_t *out, const struct sky_job *j)
{
	p_fill(hx(j->dark_sky ? 0x110d28 : 0x092523));
	bool frost = j->kind == WK_SNOW;
	for (int i = 0; i < 68; i++) {
		float a = i * 2.4f, x = 400 + 444 * cosf(a), y = 240 + 284 * sinf(a);
		float b = a + (i % 2 ? .86f : -.96f), len = 104 + h2(i, 44) * 114;
		uint32_t c = frost ? 0x82bace : (uint32_t[]){0x5b9b56, 0x178871, 0xa6bd53, 0x47baa0}[i % 4];
		as_leaf(x, y, -len * cosf(b), -len * sinf(b), len * .135f, c);
	}
	for (int i = 0; i < 190; i++) {
		float x = h2(i, 85) * 800, y = h2(i, 90) * 480;
		if (hypotf((x - 400) / 380, (y - 240) / 184) > 1)
			p_disc(x, y, 1 + 4 * h2(i, 354), hx(0xffd289), .8f);
	}
	/* Alternate painted blooms with the four swaying ones. */
	for (int i = 0; i < 9; i += 2) {
		float x = as_flowers[i].x, y = as_flowers[i].y, r = as_flowers[i].r;
		uint32_t c = as_flowers[i].color;
		if (frost || j->dark_sky)
			c = fx_mix(c, frost ? 0xd2f6ff : 0x856aff, .57f);
		int n = as_flowers[i].n;
		for (int k = 0; k < n; k++) {
			float a = i + k * 6.283f / n;
			as_leaf(x, y, r * cosf(a), r * sinf(a), r * 1.55f / n, c);
		}
		p_disc(x, y, .28f * r, hx(0x401634), 1);
		for (int k = 0; k < n; k++) {
			float a = i + k * 6.283f / n;
			p_disc(x + r * .19f * cosf(a), y + r * .19f * sinf(a), r * .039f, hx(0xffce66), 1);
		}
		p_disc(x, y, .1f * r, hx(0xff926a), 1);
	}
	as_grain(out, .11f);
}
static void as_bloom_layout(void)
{
	as_date(400, 78, 0xffd495);
	as_label(400, 212, 760, font("Black", 220), 0xfff8de, walltime);
	as_weather(400, 335, 0xffe1a2);
	as_alarm(400, 392, 0xffe4ce);
}
static void as_bloom_step(void)
{
	bool wet = fx.kind == WK_RAIN || fx.kind == WK_STORM;
	float open = fx.kind == WK_CLEAR ? 1 : wet ? .75f : fx.kind == WK_FOG ? .8f : .9f;
	for (int i = 1; i < 9; i += 2) {
		float t = fx.t * (.91f + as_wind()) + i * 3.6f;
		float q = clampf((fx.since - .1f * i) * .8f, 0, 1), bloom = sinf(q * M_PI);
		float x = as_flowers[i].x + (4 + 10 * as_wind()) * sinf(t), y = as_flowers[i].y + 4 * cosf(t);
		float r = as_flowers[i].r * (open - .08f * fx.dark_sky + .2f * bloom + .034f * cosf(t));
		uint32_t c = as_flowers[i].color;
		if (fx.kind == WK_SNOW)
			c = fx_mix(c, 0xc6eaff, .78f);
		else if (wet || fx.dark_sky)
			c = fx_mix(c, 0x847aff, .4f);
		int n = as_flowers[i].n;
		float ang = i + .12f * sinf(t) + 6.283f * q / n;
		float p[120];
		for (int k = 0; k < 5 * n; k++) {
			float a = ang + k * 1.256637f / n;
			float d = r * (float[]){.48f, .898f, 1, 1, .898f}[k % 5];
			p[2 * k] = x + d * cosf(a);
			p[2 * k + 1] = y + d * sinf(a);
		}
		fx_poly(p, 5 * n, c, 1);
		for (int k = 0; k < n; k++) {
			float a = ang + (k + .5f) * 6.283f / n, u = r * cosf(a), v = r * sinf(a);
			fx_line(x + u * .23f, y + v * .23f, x + u * .67f, y + v * .67f, r * .067f, 0x6a173b,
				.49f);
			if (wet && k % 2 == 0) {
				float d = .71f + .1f * sinf(t + k);
				fx_disc(x + u * d, y + v * d, r * .074f, 0xcbf8ff, .77f);
				fx_disc(x + u * d - 1, y + v * d - 2, r * .028f, 0xffffff, .98f);
			}
		}
		fx_disc(x, y, .34f * r, 0x371534, 1);
		for (int k = 0; k < n; k++) {
			float a = ang + k * 6.283f / n;
			fx_disc(x + r * .237f * cosf(a), y + r * .237f * sinf(a), r * .049f, 0xffdb84, 1);
		}
		fx_disc(x, y, r * .134f, fx_mix(cur_accent, 0xffba52, .6f), 1);
		/* A puff of pollen follows each opening flower. */
		if (q > 0 && q < 1)
			for (int k = 0; k < n; k++) {
				float a = ang + k * 6.283f / n, d = r * (.4f + q * (1 + h2(i, k)));
				fx_disc(x + d * cosf(a), y + d * sinf(a), 3, 0xffec9c, bloom);
			}
	}
	as_fall(28, 0xe9f9ff);
}

/* Signal. The sweep samples twelve hourly precipitation probabilities, clockwise from the top. */
static void as_signal_paint(uint32_t *out, const struct sky_job *j)
{
	rgb_t phosphor = hx(j->kind == WK_STORM ? 0x9d92ff : j->kind == WK_SNOW ? 0x70d4ff : 0x36ffb2);
	p_fill(hx(0x020d12));
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float dx = x - 583, dy = y - 240, d = hypotf(dx, dy);
			if (d > 199)
				continue;
			float a = atan2f(dx, -dy), tick = fabsf(sinf(30 * a)), grid = fabsf(sinf(6 * a));
			float l = .05f + .085f * (d / 199);
			if (fabsf(d - 191) < 1 || fabsf(d - 103) < 1 || fabsf(d - 143) < .6f)
				l += .29f;
			if ((d > 103 && grid < .032f) || (d > 181 && tick < .13f))
				l += .35f;
			p_glow(x, y, phosphor, l);
		}
	for (int y = 0; y < PH; y += 4)
		for (int x = 0; x < PW; x++)
			p_mul(x, y, .72f);
	as_grain(out, .10f);
}
static char as_readings[12][28];
static int as_pop[12];
static bool as_hourly;
static void as_signal_layout(void)
{
	static const uint8_t as_segs[] = {0x3f, 6, 0x5b, 0x4f, 0x66, 0x6d, 0x7d, 7, 0x7f, 0x6f};
	static const int as_bars[][4] = {{17, 0, 86, 19},   {100, 16, 20, 61}, {100, 82, 20, 61},
					 {17, 140, 86, 19}, {0, 82, 20, 61},   {0, 16, 20, 61},
					 {17, 70, 86, 19}};
	as_date(183, 37, 0xcdffed);
	as_alarm(183, 444, 0xc6ffec);
	for (int i = 0; i < 4; i++) {
		int x = 50 + 146 * (i % 2), y = 68 + 185 * (i / 2);
		uint32_t lit = i < 2 ? 0xe5fff8 : 0x56fabe;
		for (int k = 0; k < 7; k++) {
			const int *b = as_bars[k];
			uint32_t c = (as_segs[fx.now[i] - '0'] >> k & 1) ? lit : 0x0c2426;
			box(face, x + b[0], y + b[1], b[2], b[3], c, 7);
		}
	}
	if (temp_ok)
		as_label(583, 231, 199, font("Bold", 68), 0xe2fff4, temperature);
	if (fx.kind)
		as_label(583, temp_ok ? 179 : 215, 194, semi(31), 0x7cfed6, as_sky());
	else if (!temp_ok) {
		char month[16], day[8];
		strftime(month, sizeof month, "%b", &tm_now);
		strftime(day, sizeof day, "%d", &tm_now);
		as_label(583, 179, 194, semi(31), 0x7cfed6, month);
		as_label(583, 231, 199, font("Bold", 68), 0xe2fff4, day);
	}
	time_t now = time(NULL);
	as_hourly = false;
	for (int i = 0; i < 12; i++) {
		as_readings[i][0] = 0;
		as_pop[i] = 0;
		for (int k = 0; fx.kind && k < wx_hours.n; k++) {
			if (wx_hours.h[k].pop < 0 || wx_hours.h[k].t <= now + i * 3600 || wx_hours.h[k].t > now + (i + 1) * 3600)
				continue;
			as_pop[i] = clampf(wx_hours.h[k].pop, 0, 100);
			snprintf(as_readings[i], 28, "+%dh  %d%%", i + 1, as_pop[i]);
			as_hourly = true;
			break;
		}
	}
	text_width("SemiBold", 31, "+0123456789h %:-");
	as_label(583, 459, 374, semi(34), 0x96d8c7, as_hourly ? "Precipitation" : "");
}
static void as_signal_step(void)
{
	float sec = fx.still ? 2.5f : fx.sec;
	float a = 6.283185f * sec / 60;
	int slot = LV_MIN((int)(sec / 5), 11);
	uint32_t beam = fx_mix(0x7bffdc, cur_accent, .23f);
	for (int i = 0; i < 12; i++) {
		if (as_hourly && !*as_readings[i])
			continue;
		int pop = as_pop[i];
		float b = (i + .5f) * M_PI / 6, ux = sinf(b), uy = -cosf(b);
		for (int k = 0; k <= pop / 10; k++) {
			float d = 113 + k * 6;
			uint32_t c = fx_mix(0x37dba7, 0x89caff, k * .1f);
			fx_line(583 + d * ux - 15 * uy, 240 + d * uy + 15 * ux, 583 + d * ux + 15 * uy,
				240 + d * uy - 15 * ux, 3.8f, c, i == slot ? 1 : .57f);
		}
	}
	for (int i = 0; i < 18; i++) {
		float b = a - i * .034f, ux = sinf(b), uy = -cosf(b);
		fx_line(583 + 107 * ux, 240 + 107 * uy, 583 + 188 * ux, 240 + 188 * uy, i ? 7 : 3, beam,
			i ? .32f - i * .017f : 1);
	}
	fx_glow(583 + 191 * sinf(a), 240 - 191 * cosf(a), 25, beam, .9f);
	fx_disc(583 + 191 * sinf(a), 240 - 191 * cosf(a), 5, 0xdbfff7, 1);
	if (fx.since < 1.4f) {
		float q = fx.since / 1.4f;
		fx_ring(583, 240, 105 + 89 * q, 4, beam, 1 - q);
	}
	char seconds[8];
	snprintf(seconds, sizeof seconds, ":%02d", (int)sec);
	const char *s = as_hourly ? (*as_readings[slot] ? as_readings[slot] : "--") : fx.still ? "" : seconds;
	fx_text("SemiBold", 31, s, 583, 286, .5f, 0xc3ffef, 1);
}

/* Kindling. Tiny campsite under a canopy of stars. */
static void as_kindling_paint(uint32_t *out, const struct sky_job *j)
{
	bool snow = j->kind == WK_SNOW, wet = j->kind == WK_STORM || j->kind == WK_RAIN;
	rgb_t sky = hx(snow		   ? 0x668aba
		       : wet		   ? 0x5a5187
		       : j->kind == WK_FOG ? 0x76818b
		       : j->dark_sky	   ? 0x283e76
					   : 0x965266);
	for (int y = 0; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float l = .09f + .91f * smooth(0, 390, y);
			float cloud = fbm(x * .004f, y * .013f, 3);
			p_over(x, y, mulc(sky, l * (.55f + cloud)), 1);
		}
	if (!wet && j->kind != WK_CLOUDY && j->kind != WK_FOG && !snow)
		for (int i = 0; i < 210; i++) {
			float x = h2(i, 99) * 800, y = h2(i, 92) * 330;
			p_disc(x, y, .6f + h2(i, 93), hx(0xffdfb9), .8f);
		}
	p_halo(400, 394, 131, hx(0xff6a23), snow ? .26f : .52f);
	for (int layer = 0; layer < 3; layer++) {
		for (int i = 0; i < 36; i++) {
			float x = i * 24 + h2(i, layer) * 21, base = 346 + layer * 23;
			float h =
			    (56 + 96 * h2(i, 10 + layer)) * (.32f + powf(fabsf(x - 400) / 400, 3) * 1.6f);
			if (layer == 2 && fabsf(x - 400) < 225)
				continue;
			rgb_t c = mixc(sky, hx(0x060913), .46f + .26f * layer);
			for (int y = base - h; y <= base; y++) {
				float u = (y - base + h) / h, v = as_phase(u * 7);
				float w = 1 + h * (.04f + .18f * u) * (.55f + v * .52f) + h2(i, y) * 2;
				for (int k = x - w; k <= x + w; k++)
					p_over(k, y,
					       snow && v > .86f && fabsf(k - x) > w * .43f
						   ? mixc(c, hx(0xcfeaff), .43f)
						   : c,
					       1);
			}
		}
		rgb_t floor = mixc(sky, hx(0x060913), .46f + .26f * layer); /* the woods stand on something */
		for (int y = 343 + layer * 23; y < 410; y++)
			for (int x = 0; x < PW; x++)
				p_over(x, y, floor, 1);
	}
	for (int y = 320; y < PH; y++)
		for (int x = 0; x < PW; x++) {
			float ground = 374 + 14 * sinf(x * .009f) + 9 * sinf(x * .021f);
			float r = hypotf((x - 400) * .42f, (y - 416) * 1.32f);
			rgb_t c = hx(snow ? 0x314263 : 0x0e0d1b);
			p_over(x, y, mixc(c, hx(0xff7028), .68f * expf(-r / 47)), y - ground);
		}
	for (int i = 0; i < 14; i++) {
		float a = i * .4488f, x = 400 + 88 * cosf(a), y = 424 + 18 * sinf(a);
		p_disc(x, y, 10 + h2(i, 17) * 7, hx(0x201724), 1);
		p_disc(x, y - 4, 9 + h2(i, 17) * 6, hx(0x603c35), 1);
	}
	p_halo(400, 398, 59, hx(0xff7520), .75f);
	as_grain(out, .19f);
}
static void as_kindling_layout(void)
{
	as_date(400, 43, 0xffd299);
	as_label(400, 171, 788, font("BarlowSemiCondensed-SemiBold", 295), 0xffefce, walltime);
	as_weather(152, 435, 0xffe1b1);
	as_alarm(644, 435, 0xffdeb8);
}
static void as_kindling_step(void)
{
	float gust = as_wind(), t = fx.t * (3 + gust * 2), flare = sinf(M_PI * smooth(0, 1.7f, fx.since));
	float wind = (fx.kind == WK_WIND ? 32 : gust * 22) + 7 * sinf(t * .6f);
	uint32_t coal = fx_mix(0xff4e04, temp_color(fx.celsius), .22f);
	fx_glow(400, 397, 102, coal, .33f + .06f * sinf(t * 2) + .41f * flare);
	for (int i = 0; i < 7; i++) {
		float x = 400 + (i % 3 - 1) * 28, y = 411 - i * 2, seed = i * 2.39f + t;
		float h = (i < 3 ? 83 : i < 6 ? 55 : 39) * (1 + .23f * sinf(seed) + flare * .42f);
		float p[52];
		for (int k = 0; k < 13; k++) {
			float u = k / 12.f, w = (1 - u) * (.68f + .67f * sinf(u * 4)) * (i < 3 ? 29 : 18);
			float cx =
			    x + u * (wind + 13 * sinf(seed * 1.3f - u * 6) + 7 * sinf(seed * 2.4f - u * 3));
			p[2 * k] = cx - w;
			p[50 - 2 * k] = cx + w;
			p[2 * k + 1] = p[51 - 2 * k] = y - u * h;
		}
		fx_poly(p, 26, i < 3 ? coal : i < 6 ? 0xffad21 : 0xfff4a5, .95f);
	}
	for (int s = -1; s <= 1; s += 2) {
		fx_line(400 - s * 54, 405, 400 + s * 49, 427, 21, 0x321d24, 1);
		fx_line(400 - s * 54, 398, 400 + s * 49, 420, 4, 0xe15b20, 1);
		fx_disc(400 + s * 49, 427, 10, 0x935136, 1);
		fx_ring(400 + s * 49, 427, 6, 2, 0x462025, 1);
	}
	for (int i = 0; i < 42; i++) {
		float u = as_phase(t * (.1f + .16f * h2(i, 55)) + h2(i, 31));
		if (i >= 12)
			u = fx.since * (.43f + h2(i, 36) * .4f);
		if (u >= 1)
			continue;
		float x = 400 + (h2(i, 14) - .5f) * (86 + u * (i >= 12 ? 250 : 32)) + u * wind * 3 +
			  7 * sinf(t + i + u * 9);
		float y = 391 - u * (i >= 12 ? 124 : 98);
		fx_glow(x, y, 8, coal, .77f * (1 - u));
		fx_disc(x, y, 1.9f, 0xffde72, 1 - u);
	}
	as_fall(67, 0xf4f8ff);
}
