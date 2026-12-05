/*
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include "ui_format.h"

#include <stdio.h>

int ui_fmt_digits(char *out, size_t len, const char *pattern, uint32_t value, uint32_t cursor)
{
	uint32_t weight = 1;
	int cursor_idx = -1;
	size_t i = 0;

	if (len == 0) {
		return -1;
	}

	for (const char *p = pattern; *p != '\0'; p++) {
		if (*p == 'd') {
			weight *= 10;
		}
	}
	weight /= 10;

	for (const char *p = pattern; *p != '\0' && i + 1 < len; p++, i++) {
		if (*p == 'd') {
			if (weight == cursor) {
				cursor_idx = (int)i;
			}
			out[i] = (char)('0' + (value / weight) % 10);
			weight /= 10;
		} else {
			out[i] = *p;
		}
	}
	out[i] = '\0';

	return cursor_idx;
}

/* value / 10^decimals, trailing fractional zeros dropped, then the unit. */
static void fmt_fixed(char *out, size_t len, uint64_t value, int decimals, const char *unit)
{
	uint64_t div = 1;
	char frac[24];
	int n;

	for (int i = 0; i < decimals; i++) {
		div *= 10;
	}

	n = snprintf(frac, sizeof(frac), "%0*llu", decimals, (unsigned long long)(value % div));
	while (n > 0 && frac[n - 1] == '0') {
		frac[--n] = '\0';
	}

	if (n > 0) {
		snprintf(out, len, "%llu.%s %s", (unsigned long long)(value / div), frac, unit);
	} else {
		snprintf(out, len, "%llu %s", (unsigned long long)(value / div), unit);
	}
}

void ui_fmt_time(char *out, size_t len, uint32_t t10us)
{
	if (t10us < 100) {
		fmt_fixed(out, len, (uint64_t)t10us * 10, 0, "\u00b5s");
	} else if (t10us < 100000) {
		fmt_fixed(out, len, t10us, 2, "ms");
	} else {
		fmt_fixed(out, len, t10us, 5, "s");
	}
}

void ui_fmt_freq(char *out, size_t len, uint32_t hz)
{
	if (hz < 1000) {
		fmt_fixed(out, len, hz, 0, "Hz");
	} else {
		fmt_fixed(out, len, hz, 3, "kHz");
	}
}

void ui_fmt_freq_mhz(char *out, size_t len, uint64_t mhz)
{
	if (mhz < 1000000) {
		fmt_fixed(out, len, mhz, 3, "Hz");
	} else {
		/* to Hz, rounded, then shown in kHz */
		fmt_fixed(out, len, (mhz + 500) / 1000, 3, "kHz");
	}
}

void ui_fmt_level(char *out, size_t len, uint32_t l10mv)
{
	snprintf(out, len, "%u.%02u V", (unsigned int)(l10mv / 100), (unsigned int)(l10mv % 100));
}

void ui_fmt_duty(char *out, size_t len, uint32_t pct)
{
	snprintf(out, len, "%u %%", (unsigned int)pct);
}

void ui_fmt_count(char *out, size_t len, uint32_t count)
{
	if (count == 0) {
		snprintf(out, len, "cont.");
	} else {
		snprintf(out, len, "%u", (unsigned int)count);
	}
}

void ui_fmt_duration_ns(char *out, size_t len, uint64_t ns)
{
	/* three decimals at most: ns below 1 us, then us, then ms */
	if (ns < 1000000) {
		fmt_fixed(out, len, ns, 3, "\u00b5s");
	} else if (ns < 1000000000) {
		fmt_fixed(out, len, ns / 1000, 3, "ms");
	} else {
		fmt_fixed(out, len, ns / 1000000, 3, "s");
	}
}

static size_t add_point(struct ui_point *pts, size_t n, size_t max, int32_t x, int32_t y)
{
	if (n < max) {
		pts[n].x = x;
		pts[n].y = y;
		n++;
	}
	return n;
}

size_t ui_wave_build(struct ui_point *pts, size_t max, int w, int h, uint32_t high, uint32_t low,
		     uint32_t count, bool inverted)
{
	const int32_t y_hi = inverted ? h - 1 : 0;
	const int32_t y_lo = inverted ? 0 : h - 1;
	const int cell = w / 4;
	uint32_t cycles = (count == 0 || count > 4) ? 4 : count;
	size_t n = 0;
	int32_t x = 0;

	/* constant output */
	if (high == 0 || low == 0) {
		int32_t y = high == 0 ? y_lo : y_hi;

		n = add_point(pts, n, max, 0, y);
		return add_point(pts, n, max, w - 1, y);
	}

	n = add_point(pts, n, max, 0, y_lo);

	for (uint32_t c = 0; c < cycles; c++) {
		uint64_t px = (uint64_t)cell * high / ((uint64_t)high + low);
		int32_t hp = (int32_t)px;

		if (hp < 1) {
			hp = 1;
		} else if (hp > cell - 1) {
			hp = cell - 1;
		}

		n = add_point(pts, n, max, x, y_hi);
		n = add_point(pts, n, max, x + hp, y_hi);
		n = add_point(pts, n, max, x + hp, y_lo);
		x += cell;
		if (x > w - 1) {
			x = w - 1;
		}
		n = add_point(pts, n, max, x, y_lo);
	}

	if (x < w - 1) {
		n = add_point(pts, n, max, w - 1, y_lo);
	}
	return n;
}
