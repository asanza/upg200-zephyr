/*
 * pulsegen
 * Copyright (C) 2018  Diego Asanza <f.asanza@gmail.com>
 *
 * This program is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with this program.  If not, see <http://www.gnu.org/licenses/>.
 */

#include "ui.h"

#include "pulsehw.h"

#include <stdio.h>
#include <string.h>

#define RGB(R, G, B) ((R) << 16 | (G) << 8 | (B))

#define COL_BG       RGB(0, 0, 0)
#define COL_TEXT     RGB(255, 255, 255)
#define COL_SELECTED RGB(255, 200, 0)
#define COL_TITLE    RGB(0, 160, 255)
#define COL_RUNNING  RGB(220, 0, 0)
#define COL_STOPPED  RGB(0, 150, 0)

/* 6x10 font on 128 px */
#define LINE_CHARS 21
#define LINE_X     1
#define Y_TITLE    2
#define Y_LINE(n)  (20 + 14 * (n))
#define Y_STATUS   111

/*
 * Render @p value following @p pattern: every 'd' takes the next digit,
 * most significant first, anything else is copied. The digit of weight
 * @p cursor (1, 10, 100, ...) is replaced by '_' when @p blank is set.
 */
static char *fmt_digits(char *out, const char *pattern, uint32_t value, uint32_t cursor,
			bool blank)
{
	uint32_t weight = 1;

	for (const char *p = pattern; *p != '\0'; p++) {
		if (*p == 'd') {
			weight *= 10;
		}
	}
	weight /= 10;

	for (const char *p = pattern; *p != '\0'; p++) {
		if (*p == 'd') {
			*out++ = (blank && weight == cursor) ? '_' : (char)('0' + (value / weight) % 10);
			weight /= 10;
		} else {
			*out++ = *p;
		}
	}
	*out = '\0';
	return out;
}

/* Draw one padded line, highlighted if it is the setting being edited. */
static void draw_line(int line, bool selected, const char *text)
{
	char buf[LINE_CHARS + 1];

	snprintf(buf, sizeof(buf), "%-*s", LINE_CHARS, text);
	UG_SetBackcolor(COL_BG);
	UG_SetForecolor(selected ? COL_SELECTED : COL_TEXT);
	UG_PutString(LINE_X, Y_LINE(line), buf);
}

/* "<label><value>" line for a digit edited setting */
static void draw_setting(const struct system_state *state, int line, enum system_setting setting,
			 const char *label, const char *pattern, uint32_t value, bool blink)
{
	char buf[LINE_CHARS + 1];
	uint32_t cursor;
	bool selected = state->get_adjust_setting(&cursor) == setting;
	char *p = buf + strlen(strcpy(buf, label));

	fmt_digits(p, pattern, value, cursor, selected && blink);
	draw_line(line, selected, buf);
}

static void draw_count(const struct system_state *state, int line, bool blink)
{
	uint32_t cursor;
	bool selected = state->get_adjust_setting(&cursor) == COUNT;

	if (state->get_count() == 0 && !selected) {
		draw_line(line, false, "Count  cont.");
	} else {
		draw_setting(state, line, COUNT, "Count  ", "dddd", state->get_count(), blink);
	}
}

static void draw_actual_freq(const struct system_state *state, int line)
{
	char buf[LINE_CHARS + 1] = "";
	uint64_t actual = pulsehw_pwm_actual_mhz();

	if (actual != (uint64_t)state->get_frequency() * 1000) {
		snprintf(buf, sizeof(buf), "  is %6u.%03u Hz", (unsigned int)(actual / 1000),
			 (unsigned int)(actual % 1000));
	}
	draw_line(line, false, buf);
}

static void draw_title(const struct system_state *state)
{
	char buf[LINE_CHARS + 1];

	snprintf(buf, sizeof(buf), "%-*s", LINE_CHARS,
		 state->get_mode() == PULSE ? "    PULSE GENERATOR" : "        PWM");
	UG_SetBackcolor(COL_BG);
	UG_SetForecolor(COL_TITLE);
	UG_PutString(LINE_X, Y_TITLE, buf);
}

static void draw_status(const struct system_state *state, bool force)
{
	static int last = -1;
	int now = state->get_active() | state->get_armed() << 1 | state->get_inverted() << 2;
	UG_COLOR bg = state->get_active() ? COL_RUNNING : COL_STOPPED;
	char buf[LINE_CHARS + 1];

	if (now == last && !force) {
		return;
	}
	last = now;

	snprintf(buf, sizeof(buf), "%-8s %-4s%s", state->get_active() ? "RUNNING" : "STOPPED",
		 state->get_armed() ? "ARM" : "", state->get_inverted() ? "INV" : "");

	UG_FillFrame(0, 108, 127, 127, bg);
	UG_SetBackcolor(bg);
	UG_SetForecolor(COL_TEXT);
	UG_PutString(4, Y_STATUS + 2, buf);
}

void ui_init(UG_GUI *gui)
{
	(void)gui;

	UG_FontSelect(&FONT_6X10);
	UG_SetBackcolor(COL_BG);
	UG_SetForecolor(COL_TEXT);
	UG_FontSetHSpace(0);
}

void ui_update(const struct system_state *state)
{
	static bool blink;
	static int old_mode = -1;
	bool force = false;

	if (old_mode != (int)state->get_mode()) {
		UG_FillFrame(0, 0, 127, 107, COL_BG);
		old_mode = state->get_mode();
		force = true;
	}

	blink = !blink;

	draw_title(state);

	if (state->get_mode() == PULSE) {
		draw_setting(state, 0, PULSE_TIME, "On     ", "dd.ddddd s", state->get_pulse_time(),
			     blink);
		draw_setting(state, 1, PAUSE_TIME, "Off    ", "dd.ddddd s", state->get_pause_time(),
			     blink);
		draw_count(state, 2, blink);
	} else {
		draw_setting(state, 0, FREQUENCY, "Freq   ", "dddddd Hz", state->get_frequency(),
			     blink);
		draw_actual_freq(state, 1);
		draw_setting(state, 2, DUTY, "Duty   ", "ddd %", state->get_duty(), blink);
	}

	/* get_level() is in mV, the setting in 10 mV steps */
	draw_setting(state, 3, LEVEL, "Level  ", "d.dd V", state->get_level() / 10, blink);
	draw_status(state, force);
}
