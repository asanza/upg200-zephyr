/*
 * Text and shape helpers for the UI. No LVGL or hardware dependencies, so
 * they are unit tested on the host (tests/ui_format).
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef UI_FORMAT_H
#define UI_FORMAT_H

#include <stdbool.h>
#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Edit patterns: every 'd' is one digit, most significant first. */
#define UI_PAT_TIME  "dd.ddddd s"
#define UI_PAT_FREQ  "dddddd Hz"
#define UI_PAT_DUTY  "ddd %"
#define UI_PAT_LEVEL "d.dd V"
#define UI_PAT_COUNT "dddd"

/**
 * Render @p value with a fixed number of digits following @p pattern.
 * @return index in @p out of the digit with weight @p cursor (1, 10,
 * 100, ...), or -1 if the pattern has no such digit.
 */
int ui_fmt_digits(char *out, size_t len, const char *pattern, uint32_t value, uint32_t cursor);

/* Readable forms, used while a value is not being edited. */
void ui_fmt_time(char *out, size_t len, uint32_t t10us);  /* "990 µs", "1.5 ms", "2 s" */
void ui_fmt_freq(char *out, size_t len, uint32_t hz);     /* "999 Hz", "1.5 kHz" */
void ui_fmt_freq_mhz(char *out, size_t len, uint64_t mhz); /* "486.486 kHz", "0.5 Hz" */
void ui_fmt_level(char *out, size_t len, uint32_t l10mv); /* "3.40 V" */
void ui_fmt_duty(char *out, size_t len, uint32_t pct);    /* "50 %" */
void ui_fmt_count(char *out, size_t len, uint32_t count); /* "cont.", "12" */
void ui_fmt_duration_ns(char *out, size_t len, uint64_t ns); /* "2.36 ms", "3.4 s" */

struct ui_point {
	int32_t x;
	int32_t y;
};

/*
 * Polyline for the waveform preview in a w x h box: up to four cycles
 * (fewer for a burst of 1..3), the on/off ratio to scale, at least one
 * pixel for each non-zero phase. y = 0 is the top.
 * @return number of points written (at most max).
 */
size_t ui_wave_build(struct ui_point *pts, size_t max, int w, int h, uint32_t high, uint32_t low,
		     uint32_t count, bool inverted);

/* Points needed by ui_wave_build() in the worst case. */
#define UI_WAVE_MAX_POINTS (2 + 4 * 4)

#ifdef __cplusplus
}
#endif

#endif /* UI_FORMAT_H */
