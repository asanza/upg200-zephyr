/*
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr/ztest.h>

#include "ui_format.h"

static char buf[32];

ZTEST(ui_format, test_digits)
{
	zassert_equal(ui_fmt_digits(buf, sizeof(buf), UI_PAT_TIME, 1000, 1), 7);
	zassert_str_equal(buf, "00.01000 s");

	/* cursor on the 1 s digit, which sits left of the point */
	zassert_equal(ui_fmt_digits(buf, sizeof(buf), UI_PAT_TIME, 9999999, 100000), 1);
	zassert_str_equal(buf, "99.99999 s");

	zassert_equal(ui_fmt_digits(buf, sizeof(buf), UI_PAT_LEVEL, 340, 100), 0);
	zassert_str_equal(buf, "3.40 V");

	zassert_equal(ui_fmt_digits(buf, sizeof(buf), UI_PAT_FREQ, 500000, 100000), 0);
	zassert_str_equal(buf, "500000 Hz");

	zassert_equal(ui_fmt_digits(buf, sizeof(buf), UI_PAT_DUTY, 5, 10), 1);
	zassert_str_equal(buf, "005 %");

	zassert_equal(ui_fmt_digits(buf, sizeof(buf), UI_PAT_COUNT, 0, 0), -1, "no cursor");
	zassert_str_equal(buf, "0000");

	/* truncated, still terminated */
	char small[4];

	ui_fmt_digits(small, sizeof(small), UI_PAT_TIME, 1234567, 1);
	zassert_str_equal(small, "12.");
}

ZTEST(ui_format, test_time)
{
	ui_fmt_time(buf, sizeof(buf), 1);
	zassert_str_equal(buf, "10 \u00b5s");
	ui_fmt_time(buf, sizeof(buf), 99);
	zassert_str_equal(buf, "990 \u00b5s");
	ui_fmt_time(buf, sizeof(buf), 100);
	zassert_str_equal(buf, "1 ms");
	ui_fmt_time(buf, sizeof(buf), 150);
	zassert_str_equal(buf, "1.5 ms");
	ui_fmt_time(buf, sizeof(buf), 1001);
	zassert_str_equal(buf, "10.01 ms");
	ui_fmt_time(buf, sizeof(buf), 99999);
	zassert_str_equal(buf, "999.99 ms");
	ui_fmt_time(buf, sizeof(buf), 100000);
	zassert_str_equal(buf, "1 s");
	ui_fmt_time(buf, sizeof(buf), 250000);
	zassert_str_equal(buf, "2.5 s");
	ui_fmt_time(buf, sizeof(buf), 9999999);
	zassert_str_equal(buf, "99.99999 s");
}

ZTEST(ui_format, test_freq)
{
	ui_fmt_freq(buf, sizeof(buf), 1);
	zassert_str_equal(buf, "1 Hz");
	ui_fmt_freq(buf, sizeof(buf), 999);
	zassert_str_equal(buf, "999 Hz");
	ui_fmt_freq(buf, sizeof(buf), 1000);
	zassert_str_equal(buf, "1 kHz");
	ui_fmt_freq(buf, sizeof(buf), 1500);
	zassert_str_equal(buf, "1.5 kHz");
	ui_fmt_freq(buf, sizeof(buf), 123456);
	zassert_str_equal(buf, "123.456 kHz");
	ui_fmt_freq(buf, sizeof(buf), 500000);
	zassert_str_equal(buf, "500 kHz");

	ui_fmt_freq_mhz(buf, sizeof(buf), 486486486ULL);
	zassert_str_equal(buf, "486.486 kHz");
	ui_fmt_freq_mhz(buf, sizeof(buf), 500000000ULL);
	zassert_str_equal(buf, "500 kHz");
	ui_fmt_freq_mhz(buf, sizeof(buf), 6999ULL);
	zassert_str_equal(buf, "6.999 Hz");
}

ZTEST(ui_format, test_misc)
{
	ui_fmt_level(buf, sizeof(buf), 340);
	zassert_str_equal(buf, "3.40 V");
	ui_fmt_level(buf, sizeof(buf), 205);
	zassert_str_equal(buf, "2.05 V");
	ui_fmt_duty(buf, sizeof(buf), 100);
	zassert_str_equal(buf, "100 %");
	ui_fmt_count(buf, sizeof(buf), 0);
	zassert_str_equal(buf, "cont.");
	ui_fmt_count(buf, sizeof(buf), 9999);
	zassert_str_equal(buf, "9999");
}

ZTEST(ui_format, test_duration)
{
	ui_fmt_duration_ns(buf, sizeof(buf), 1500);
	zassert_str_equal(buf, "1.5 \u00b5s");
	ui_fmt_duration_ns(buf, sizeof(buf), 640000);
	zassert_str_equal(buf, "640 \u00b5s");
	ui_fmt_duration_ns(buf, sizeof(buf), 2360000);
	zassert_str_equal(buf, "2.36 ms");
	ui_fmt_duration_ns(buf, sizeof(buf), 20000000);
	zassert_str_equal(buf, "20 ms");
	ui_fmt_duration_ns(buf, sizeof(buf), 3400000000ULL);
	zassert_str_equal(buf, "3.4 s");
	ui_fmt_duration_ns(buf, sizeof(buf), 1234567890123ULL);
	zassert_str_equal(buf, "1234.567 s");
}

static void check_wave(int w, int h, uint32_t high, uint32_t low, uint32_t count, bool inv)
{
	struct ui_point pts[UI_WAVE_MAX_POINTS];
	size_t n = ui_wave_build(pts, UI_WAVE_MAX_POINTS, w, h, high, low, count, inv);

	zassert_true(n >= 2 && n <= UI_WAVE_MAX_POINTS, "n %zu", n);
	zassert_equal(pts[0].x, 0);
	for (size_t i = 0; i < n; i++) {
		zassert_true(pts[i].x >= 0 && pts[i].x < w, "x %d", pts[i].x);
		zassert_true(pts[i].y == 0 || pts[i].y == h - 1, "y %d", pts[i].y);
		if (i > 0) {
			zassert_true(pts[i].x >= pts[i - 1].x, "x goes back at %zu", i);
			/* only horizontal or vertical segments */
			zassert_true(pts[i].x == pts[i - 1].x || pts[i].y == pts[i - 1].y);
		}
	}
}

ZTEST(ui_format, test_wave)
{
	struct ui_point pts[UI_WAVE_MAX_POINTS];
	size_t n;

	/* 50 %: four cycles, high for half a 30 px cell */
	n = ui_wave_build(pts, UI_WAVE_MAX_POINTS, 120, 20, 1, 1, 0, false);
	zassert_equal(n, 17, "last cycle ends on the right edge");
	zassert_equal(pts[1].y, 0, "starts with the rising edge");
	zassert_equal(pts[2].x, 15);

	/* one pulse burst */
	n = ui_wave_build(pts, UI_WAVE_MAX_POINTS, 120, 20, 1, 1, 1, false);
	zassert_equal(n, 6);
	zassert_equal(pts[n - 1].x, 119);

	/* extreme ratios stay visible */
	n = ui_wave_build(pts, UI_WAVE_MAX_POINTS, 120, 20, 1, 9999999, 0, false);
	zassert_equal(pts[2].x - pts[1].x, 1, "tiny pulse is 1 px");
	n = ui_wave_build(pts, UI_WAVE_MAX_POINTS, 120, 20, 9999999, 1, 0, false);
	zassert_equal(pts[2].x - pts[1].x, 29, "tiny pause is 1 px");

	/* constant and inverted */
	n = ui_wave_build(pts, UI_WAVE_MAX_POINTS, 120, 20, 0, 10, 0, false);
	zassert_equal(n, 2);
	zassert_equal(pts[0].y, 19);
	n = ui_wave_build(pts, UI_WAVE_MAX_POINTS, 120, 20, 10, 0, 0, false);
	zassert_equal(pts[0].y, 0);
	n = ui_wave_build(pts, UI_WAVE_MAX_POINTS, 120, 20, 1, 1, 0, true);
	zassert_equal(pts[0].y, 0, "inverted idles high");
	zassert_equal(pts[1].y, 19);

	for (uint32_t c = 0; c <= 6; c++) {
		check_wave(120, 20, 3, 7, c, false);
		check_wave(121, 18, 7, 3, c, true);
	}
	check_wave(120, 20, 1, 9999999, 2, false);
}

ZTEST_SUITE(ui_format, NULL, NULL, NULL, NULL, NULL);
