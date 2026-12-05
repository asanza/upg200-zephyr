/*
 * pulsegen user interface (LVGL, view only: input is handled by statemgr)
 *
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
 *
 * Layout (128 x 128):
 *
 *   0  header: mode, run state (red when running), ARM / INV chips
 *  20  big field A   ON   | FREQ   | sequence name
 *  52  big field B   OFF  | DUTY   | duration or frequency
 *  86  small row     count | actual frequency | repeats, and level
 * 104  waveform preview (not in SEQ yet)
 */

#include "ui.h"

#include "panel.h"
#include "pulsehw.h"
#include "seq_catalog.h"
#include "ui_format.h"

#include <errno.h>

#include <lvgl.h>
#include <string.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>

#define SCREEN_W 128

#define HEADER_H 18
#define BIG_Y(n) (20 + 32 * (n))
#define BIG_H    32
#define SMALL_Y  86
#define SMALL_H  16
#define WAVE_X   4
#define WAVE_Y   106
#define WAVE_W   120
#define WAVE_H   20

#define COL_BG        lv_color_hex(0x000000)
#define COL_TEXT      lv_color_hex(0xFFFFFF)
#define COL_DIM       lv_color_hex(0x8A8F98)
#define COL_HDR_IDLE  lv_color_hex(0x1E3A5F)
#define COL_HDR_RUN   lv_color_hex(0xC62828)
#define COL_EDIT_BG   lv_color_hex(0x3A2E00)
#define COL_EDIT      lv_color_hex(0xFFD54F)
#define COL_ARM       lv_color_hex(0xFFB300)
#define COL_INV       lv_color_hex(0x26C6DA)
#define COL_WAVE_IDLE lv_color_hex(0x4FC3F7)
#define COL_WAVE_RUN  lv_color_hex(0x66FF66)

/* trimmed fonts (src/fonts/ui_fonts_conf.h); scripts/gen_fonts.sh lists
 * the characters they hold
 */
#define FONT_SMALL (&ui_font_12)
#define FONT_BIG   (&ui_font_20)

#define TEXT_MAX 24

struct field {
	lv_obj_t *box;
	lv_obj_t *name;
	lv_obj_t *value;
	const char *name_text;
	char text[TEXT_MAX];
	int cursor; /* index of the edited digit, -1 for none */
	bool edited;
};

static struct {
	lv_obj_t *header;
	lv_obj_t *title;
	lv_obj_t *chip_arm;
	lv_obj_t *chip_inv;
	struct field big[2];
	struct field small_left;
	struct field small_right;
	lv_obj_t *wave;
	lv_point_precise_t wave_pts[UI_WAVE_MAX_POINTS];

	/* last drawn state, to only touch what changed */
	int mode;
	int running;
	int armed;
	int inverted;
	uint32_t wave_key[4];
	bool ready;
} ui = {.mode = -1, .running = -1, .armed = -1, .inverted = -1};

static lv_obj_t *box_create(lv_obj_t *parent, int x, int y, int w, int h)
{
	lv_obj_t *obj = lv_obj_create(parent);

	lv_obj_remove_style_all(obj);
	lv_obj_set_pos(obj, x, y);
	lv_obj_set_size(obj, w, h);
	lv_obj_set_style_radius(obj, 3, 0);
	lv_obj_set_style_bg_color(obj, COL_EDIT_BG, 0);
	lv_obj_remove_flag(obj, LV_OBJ_FLAG_SCROLLABLE);
	return obj;
}

static lv_obj_t *label_create(lv_obj_t *parent, const lv_font_t *font, lv_color_t color)
{
	lv_obj_t *label = lv_label_create(parent);

	lv_obj_set_style_text_font(label, font, 0);
	lv_obj_set_style_text_color(label, color, 0);
	lv_label_set_text_static(label, "");
	/* cursor digit: inverted colours */
	lv_obj_set_style_bg_color(label, COL_EDIT, LV_PART_SELECTED);
	lv_obj_set_style_text_color(label, COL_BG, LV_PART_SELECTED);
	return label;
}

static lv_obj_t *chip_create(lv_obj_t *parent, const char *text, lv_color_t color)
{
	lv_obj_t *chip = label_create(parent, FONT_SMALL, COL_BG);

	lv_label_set_text_static(chip, text);
	lv_obj_set_style_bg_color(chip, color, 0);
	lv_obj_set_style_bg_opa(chip, LV_OPA_COVER, 0);
	lv_obj_set_style_radius(chip, 3, 0);
	lv_obj_set_style_pad_hor(chip, 3, 0);
	lv_obj_add_flag(chip, LV_OBJ_FLAG_HIDDEN);
	return chip;
}

static void big_field_create(struct field *f, lv_obj_t *scr, int y)
{
	f->box = box_create(scr, 0, y, SCREEN_W, BIG_H);
	f->name = label_create(f->box, FONT_SMALL, COL_DIM);
	lv_obj_align(f->name, LV_ALIGN_TOP_LEFT, 4, 1);
	f->value = label_create(f->box, FONT_BIG, COL_TEXT);
	lv_obj_align(f->value, LV_ALIGN_BOTTOM_RIGHT, -4, 0);
}

static void small_field_create(struct field *f, lv_obj_t *scr, int x, int w)
{
	f->box = box_create(scr, x, SMALL_Y, w, SMALL_H);
	f->name = label_create(f->box, FONT_SMALL, COL_DIM);
	lv_obj_align(f->name, LV_ALIGN_LEFT_MID, 4, 0);
	f->value = label_create(f->box, FONT_SMALL, COL_TEXT);
	lv_obj_align(f->value, LV_ALIGN_RIGHT_MID, -4, 0);
}

static void field_set_name(struct field *f, const char *name)
{
	if (f->name_text != name) {
		f->name_text = name;
		lv_label_set_text_static(f->name, name);
	}
}

static void field_set(struct field *f, const char *text, int cursor, bool edited)
{
	if (f->edited == edited && f->cursor == cursor && strcmp(f->text, text) == 0) {
		return;
	}

	strncpy(f->text, text, sizeof(f->text) - 1);
	f->text[sizeof(f->text) - 1] = '\0';
	f->cursor = cursor;
	f->edited = edited;

	lv_label_set_text(f->value, f->text);
	lv_obj_set_style_bg_opa(f->box, edited ? LV_OPA_COVER : LV_OPA_TRANSP, 0);
	lv_obj_set_style_text_color(f->value, edited ? COL_EDIT : COL_TEXT, 0);
	lv_obj_set_style_text_color(f->name, edited ? COL_EDIT : COL_DIM, 0);

	if (edited && cursor >= 0) {
		lv_label_set_text_selection_start(f->value, cursor);
		lv_label_set_text_selection_end(f->value, cursor + 1);
	} else {
		lv_label_set_text_selection_start(f->value, LV_DRAW_LABEL_NO_TXT_SEL);
		lv_label_set_text_selection_end(f->value, LV_DRAW_LABEL_NO_TXT_SEL);
	}
}

typedef void (*fmt_fn)(char *out, size_t len, uint32_t value);

/* Readable form normally, fixed digits with a cursor while edited. */
static void show_setting(const struct system_state *state, struct field *f,
			 enum system_setting setting, uint32_t value, fmt_fn readable,
			 const char *pattern)
{
	char text[TEXT_MAX];
	uint32_t pos;
	bool edited = state->get_adjust_setting(&pos) == setting;
	int cursor = -1;

	if (edited) {
		cursor = ui_fmt_digits(text, sizeof(text), pattern, value, pos);
	} else {
		readable(text, sizeof(text), value);
	}
	field_set(f, text, cursor, edited);
}

static void show_actual_freq(const struct system_state *state, struct field *f)
{
	char text[TEXT_MAX] = "";
	uint64_t actual = pulsehw_pwm_actual_mhz();

	if (actual != (uint64_t)state->get_frequency() * 1000) {
		text[0] = '~';
		ui_fmt_freq_mhz(text + 1, sizeof(text) - 1, actual);
	}
	field_set(f, text, -1, false);
}

static void show_header(const struct system_state *state)
{
	int mode = state->get_mode();
	int running = state->get_active();
	int armed = state->get_armed();
	int inverted = state->get_inverted();

	if (mode == ui.mode && running == ui.running && armed == ui.armed &&
	    inverted == ui.inverted) {
		return;
	}

	static const char *const titles[MODE_COUNT][2] = {
		[PULSE] = {LV_SYMBOL_STOP " PULSE", LV_SYMBOL_PLAY " PULSE"},
		[PWM] = {LV_SYMBOL_STOP " PWM", LV_SYMBOL_PLAY " PWM"},
		[SEQ] = {LV_SYMBOL_STOP " SEQ", LV_SYMBOL_PLAY " SEQ"},
	};

	lv_label_set_text_static(ui.title, titles[mode][running ? 1 : 0]);
	lv_obj_set_style_bg_color(ui.header, running ? COL_HDR_RUN : COL_HDR_IDLE, 0);
	lv_obj_set_style_line_color(ui.wave, running ? COL_WAVE_RUN : COL_WAVE_IDLE, 0);

	if (armed) {
		lv_obj_remove_flag(ui.chip_arm, LV_OBJ_FLAG_HIDDEN);
	} else {
		lv_obj_add_flag(ui.chip_arm, LV_OBJ_FLAG_HIDDEN);
	}
	if (inverted) {
		lv_obj_remove_flag(ui.chip_inv, LV_OBJ_FLAG_HIDDEN);
		lv_obj_align_to(ui.chip_arm, ui.chip_inv, LV_ALIGN_OUT_LEFT_MID, -3, 0);
	} else {
		lv_obj_add_flag(ui.chip_inv, LV_OBJ_FLAG_HIDDEN);
		lv_obj_align(ui.chip_arm, LV_ALIGN_RIGHT_MID, -3, 0);
	}

	if (mode != ui.mode) {
		static const char *const names[MODE_COUNT][3] = {
			[PULSE] = {"ON", "OFF", "N"},
			[PWM] = {"FREQUENCY", "DUTY", ""},
			[SEQ] = {"SEQUENCE", "", "N"},
		};

		field_set_name(&ui.big[0], names[mode][0]);
		field_set_name(&ui.big[1], names[mode][1]);
		field_set_name(&ui.small_left, names[mode][2]);

		/* the big font only holds digits and units: names use the small one */
		lv_obj_set_style_text_font(ui.big[0].value, mode == SEQ ? FONT_SMALL : FONT_BIG, 0);
		if (mode == SEQ) {
			lv_obj_add_flag(ui.wave, LV_OBJ_FLAG_HIDDEN);
		} else {
			lv_obj_remove_flag(ui.wave, LV_OBJ_FLAG_HIDDEN);
		}
	}

	ui.mode = mode;
	ui.running = running;
	ui.armed = armed;
	ui.inverted = inverted;
}

static void show_seq(const struct system_state *state)
{
	const struct seq *seq;
	uint32_t pos;
	char text[TEXT_MAX];
	int err;
	const struct seq_play *play = pulsehw_seq_play(&err);

	seq_catalog_lock();
	seq = seq_catalog_get(state->get_sequence());
	field_set(&ui.big[0], seq != NULL ? seq->name : "", -1,
		  state->get_adjust_setting(&pos) == SEQUENCE);
	seq_catalog_unlock();

	if (err == 0 && play->type == SEQ_TYPE_TABLE) {
		field_set_name(&ui.big[1], "FREQUENCY");
		ui_fmt_freq_mhz(text, sizeof(text), play->out_mhz);
	} else if (err == 0) {
		field_set_name(&ui.big[1], "DURATION");
		ui_fmt_duration_ns(text, sizeof(text), play->pass_ns);
	} else {
		field_set_name(&ui.big[1], err == -ERANGE ? "TOO FAST TO PLAY" : "INVALID");
		strcpy(text, "--");
	}
	field_set(&ui.big[1], text, -1, false);

	show_setting(state, &ui.small_left, REPEAT, state->get_repeat(), ui_fmt_count,
		     UI_PAT_COUNT);
}

static void show_wave(uint32_t high, uint32_t low, uint32_t count, bool inverted)
{
	struct ui_point pts[UI_WAVE_MAX_POINTS];
	uint32_t key[4] = {high, low, count, inverted};
	size_t n;

	if (memcmp(key, ui.wave_key, sizeof(key)) == 0) {
		return;
	}
	memcpy(ui.wave_key, key, sizeof(key));

	n = ui_wave_build(pts, ARRAY_SIZE(pts), WAVE_W, WAVE_H, high, low, count, inverted);
	for (size_t i = 0; i < n; i++) {
		ui.wave_pts[i].x = pts[i].x;
		ui.wave_pts[i].y = pts[i].y;
	}
	lv_line_set_points_mutable(ui.wave, ui.wave_pts, n);
}

int ui_init(void)
{
	const struct device *display = DEVICE_DT_GET(DT_CHOSEN(zephyr_display));
	lv_obj_t *scr = lv_screen_active();
	int ret;

	if (!device_is_ready(display)) {
		return -ENODEV;
	}

	ret = panel_init();
	if (ret < 0) {
		return ret;
	}

	/* the SSD1351 takes the high byte of each pixel first */
	lv_display_set_color_format(lv_display_get_default(), LV_COLOR_FORMAT_RGB565_SWAPPED);

	lv_obj_set_style_bg_color(scr, COL_BG, 0);
	lv_obj_set_style_bg_opa(scr, LV_OPA_COVER, 0);
	lv_obj_remove_flag(scr, LV_OBJ_FLAG_SCROLLABLE);

	ui.header = box_create(scr, 0, 0, SCREEN_W, HEADER_H);
	lv_obj_set_style_radius(ui.header, 0, 0);
	lv_obj_set_style_bg_opa(ui.header, LV_OPA_COVER, 0);
	ui.title = label_create(ui.header, FONT_SMALL, COL_TEXT);
	lv_obj_align(ui.title, LV_ALIGN_LEFT_MID, 4, 0);
	ui.chip_inv = chip_create(ui.header, "INV", COL_INV);
	lv_obj_align(ui.chip_inv, LV_ALIGN_RIGHT_MID, -3, 0);
	ui.chip_arm = chip_create(ui.header, "ARM", COL_ARM);
	lv_obj_align(ui.chip_arm, LV_ALIGN_RIGHT_MID, -3, 0);

	big_field_create(&ui.big[0], scr, BIG_Y(0));
	big_field_create(&ui.big[1], scr, BIG_Y(1));
	small_field_create(&ui.small_left, scr, 0, 78);
	small_field_create(&ui.small_right, scr, 78, SCREEN_W - 78);

	ui.wave = lv_line_create(scr);
	lv_obj_set_pos(ui.wave, WAVE_X, WAVE_Y);
	lv_obj_set_size(ui.wave, WAVE_W, WAVE_H);
	lv_obj_set_style_line_width(ui.wave, 2, 0);
	lv_obj_set_style_line_rounded(ui.wave, false, 0);

	ret = display_blanking_off(display);
	ui.ready = ret == 0;
	return ret;
}

void ui_update(const struct system_state *state)
{
	if (!ui.ready) {
		return;
	}

	show_header(state);

	if (state->get_mode() == PULSE) {
		show_setting(state, &ui.big[0], PULSE_TIME, state->get_pulse_time(), ui_fmt_time,
			     UI_PAT_TIME);
		show_setting(state, &ui.big[1], PAUSE_TIME, state->get_pause_time(), ui_fmt_time,
			     UI_PAT_TIME);
		show_setting(state, &ui.small_left, COUNT, state->get_count(), ui_fmt_count,
			     UI_PAT_COUNT);
		show_wave(state->get_pulse_time(), state->get_pause_time(), state->get_count(),
			  state->get_inverted());
	} else if (state->get_mode() == SEQ) {
		show_seq(state);
	} else {
		show_setting(state, &ui.big[0], FREQUENCY, state->get_frequency(), ui_fmt_freq,
			     UI_PAT_FREQ);
		show_setting(state, &ui.big[1], DUTY, state->get_duty(), ui_fmt_duty, UI_PAT_DUTY);
		show_actual_freq(state, &ui.small_left);
		show_wave(state->get_duty(), 100 - state->get_duty(), 0, state->get_inverted());
	}

	/* get_level() is in mV, the setting in 10 mV steps */
	show_setting(state, &ui.small_right, LEVEL, state->get_level() / 10, ui_fmt_level,
		     UI_PAT_LEVEL);
}

uint32_t ui_process(void)
{
	if (!ui.ready) {
		return UINT32_MAX;
	}
	return lv_timer_handler();
}
