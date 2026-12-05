/*
 * Copyright (c) 2019 Diego Asanza
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "board.h"

#include <stdlib.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/input/input.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(board, LOG_LEVEL_INF);

#define ZEPHYR_USER DT_PATH(zephyr_user)

static const struct gpio_dt_spec hold = GPIO_DT_SPEC_GET(ZEPHYR_USER, hold_gpios);

static const struct gpio_dt_spec leds[] = {
	[LED_GREEN] = GPIO_DT_SPEC_GET(DT_ALIAS(led0), gpios),
	[LED_RED] = GPIO_DT_SPEC_GET(DT_ALIAS(led1), gpios),
};

/* TA2 and TA6 come through the long press filter, the others directly */
static const struct device *const longpress = DEVICE_DT_GET(DT_NODELABEL(longpress));

K_MSGQ_DEFINE(board_events, sizeof(enum board_evt), 16, 4);

void board_post_event(enum board_evt evt)
{
	if (k_msgq_put(&board_events, &evt, K_NO_WAIT) != 0) {
		LOG_WRN("event queue full, dropped %d", evt);
	}
}

/* Runs in the input subsystem thread. */
static void input_cb(struct input_event *evt, void *user_data)
{
	ARG_UNUSED(user_data);

	if (evt->type == INPUT_EV_KEY) {
		if (evt->value == 0) {
			/* act on press only */
			return;
		}

		bool filtered = evt->dev == longpress;

		switch (evt->code) {
		case INPUT_KEY_1:
			board_post_event(KEY_TA1);
			break;
		case INPUT_KEY_2:
			if (filtered) {
				board_post_event(KEY_TA2);
			}
			break;
		case INPUT_KEY_F2:
			board_post_event(KEY_TA2_LONG);
			break;
		case INPUT_KEY_3:
			board_post_event(KEY_TA3);
			break;
		case INPUT_KEY_4:
			board_post_event(KEY_TA4);
			break;
		case INPUT_KEY_5:
			board_post_event(KEY_TA5);
			break;
		case INPUT_KEY_ENTER:
			if (filtered) {
				board_post_event(KEY_TA6);
			}
			break;
		case INPUT_KEY_F6:
			board_post_event(KEY_TA6_LONG);
			break;
		default:
			break;
		}
	} else if (evt->type == INPUT_EV_REL && evt->code == INPUT_REL_WHEEL) {
		enum board_evt dir = evt->value > 0 ? ENCODER_RIGHT : ENCODER_LEFT;

		for (int i = abs(evt->value); i > 0; i--) {
			board_post_event(dir);
		}
	}
}
INPUT_CALLBACK_DEFINE(NULL, input_cb, NULL);

/*
 * The supply is only on while TA6 ("Power ON") is held, until the self
 * holding transistor T7 is switched on, so do it as early as possible.
 */
static int power_hold_init(void)
{
	if (!gpio_is_ready_dt(&hold)) {
		return -ENODEV;
	}
	return gpio_pin_configure_dt(&hold, GPIO_OUTPUT_ACTIVE);
}
SYS_INIT(power_hold_init, PRE_KERNEL_2, 0);

int board_init(void)
{
	for (size_t i = 0; i < ARRAY_SIZE(leds); i++) {
		if (!gpio_is_ready_dt(&leds[i])) {
			return -ENODEV;
		}
		int ret = gpio_pin_configure_dt(&leds[i], GPIO_OUTPUT_INACTIVE);

		if (ret < 0) {
			return ret;
		}
	}

	return 0;
}

int board_get_event(enum board_evt *evt, k_timeout_t timeout)
{
	return k_msgq_get(&board_events, evt, timeout);
}

void board_write_led(enum board_led led, int value)
{
	gpio_pin_set_dt(&leds[led], value);
}
