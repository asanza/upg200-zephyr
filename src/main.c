/*
 * Copyright (c) 2019 Diego Asanza
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "board.h"
#include "pulsehw.h"
#include "remote.h"
#include "seq_store.h"
#include "statemgr.h"
#include "sysdefs.h"
#include "ui.h"

#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(main, LOG_LEVEL_INF);

/* longest wait for input before LVGL and the screen get serviced */
#define UI_MAX_SLEEP_MS 50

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
	case SEQ_CATALOG_CHANGED:
		return EVT_SEQ_CHANGED;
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

	/* publishes a valid stored sequence (SEQ_CATALOG_CHANGED) */
	ret = seq_store_init();
	if (ret < 0) {
		LOG_ERR("sequence storage unavailable (%d)", ret);
	}

	ret = ui_init();
	if (ret < 0) {
		LOG_ERR("display init failed (%d)", ret);
		board_write_led(LED_RED, 1);
	}

	LOG_INF("pulsegen ready");

	while (1) {
		enum board_evt evt;

		uint32_t sleep_ms;

		ui_update(state);
		sleep_ms = MIN(ui_process(), UI_MAX_SLEEP_MS);

		if (board_get_event(&evt, K_MSEC(sleep_ms)) == 0) {
			enum system_event sys_evt = to_system_event(evt);

			if (evt == REMOTE_REQUEST) {
				remote_handle(state);
				continue;
			}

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
