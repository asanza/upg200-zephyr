/*
 * Copyright (c) 2019 Diego Asanza
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "board.h"
#include "pulsehw.h"
#include "statemgr.h"
#include "sysdefs.h"
#include "ui.h"

#include <ssd1351/ssd1351.h>
#include <ugui/ugui.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

#define UI_REFRESH_PERIOD K_MSEC(250)

/* ui context */
static UG_GUI gui;

/* driver function for ugui library */
static UG_RESULT _HW_FillFrame(UG_S16 x1, UG_S16 y1, UG_S16 x2, UG_S16 y2, UG_COLOR c)
{
	SSD1351_fillframe(x1, y1, x2, y2, c);
	return UG_RESULT_OK;
}

static enum system_event to_system_event(enum board_evt evt)
{
	switch (evt) {
	case ENCODER_LEFT:
		return EVT_ENC_DOWN;
	case ENCODER_RIGHT:
		return EVT_ENC_UP;
	case KEY_TA1:
		return EVT_KEY_FREQ;
	case KEY_TA2:
		return EVT_KEY_LEVEL;
	case KEY_TA3:
		return EVT_KEY_DUTY;
	case KEY_TA4:
		return EVT_KEY_MODE;
	case KEY_TA5:
		return EVT_KEY_COUNT;
	case KEY_TA6:
		return EVT_ENC_PUSH;
	case KEY_TA2_LONG:
		return EVT_KEY_INVERT;
	case KEY_TA6_LONG:
		return EVT_KEY_ARM;
	case OUTPUT_ACTIVE:
		return EVT_OUTPUT_ACTIVE;
	case OUTPUT_INACTIVE:
		return EVT_OUTPUT_INACTIVE;
	default:
		return EVT_NONE;
	}
}

/* from the pulse engine, possibly in ISR context */
static void output_state_changed(bool running)
{
	board_post_event(running ? OUTPUT_ACTIVE : OUTPUT_INACTIVE);
}

static void handle_event(const struct system_state *state, enum system_event evt)
{
	enum state_action action = state->update(evt, NULL);

	if (action == ACTION_STOP) {
		pulsehw_stop();
	}

	pulsehw_apply(state);

	if (action == ACTION_START_STOP) {
		if (pulsehw_running()) {
			pulsehw_stop();
		} else {
			pulsehw_start();
		}
	}
}

int main(void)
{
	const struct system_state *state;
	int ret;

	ret = board_init();
	if (ret < 0) {
		LOG_ERR("board init failed (%d)", ret);
		return ret;
	}

	/* output stage first, so the output is driven low early */
	state = state_init();
	ret = pulsehw_init(output_state_changed);
	if (ret < 0) {
		LOG_ERR("output init failed (%d)", ret);
		board_write_led(LED_RED, 1);
	} else {
		pulsehw_apply(state);
	}

	/* initialize display */
	SSD1351_init();
	SSD1351_on();
	UG_Init(&gui, SSD1351_pset, 128, 128);
	UG_DriverRegister(DRIVER_FILL_FRAME, _HW_FillFrame);
	ui_init(&gui);

	LOG_INF("pulsegen ready");

	while (1) {
		enum board_evt evt;

		ui_update(state);

		if (board_get_event(&evt, UI_REFRESH_PERIOD) == 0) {
			enum system_event sys_evt = to_system_event(evt);

			if (sys_evt != EVT_NONE) {
				handle_event(state, sys_evt);
			}
		}
	}

	return 0;
}

/* heartbeat */
static void blink(void *p1, void *p2, void *p3)
{
	ARG_UNUSED(p1);
	ARG_UNUSED(p2);
	ARG_UNUSED(p3);

	for (int cnt = 0;; cnt++) {
		board_write_led(LED_GREEN, cnt % 2);
		k_msleep(250);
	}
}

K_THREAD_DEFINE(blink_id, 512, blink, NULL, NULL, NULL, 7, 0, 0);
