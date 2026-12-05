/*
 * Copyright (c) 2019 Diego Asanza
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef BOARD_H
#define BOARD_H

#include <zephyr/kernel.h>

#ifdef __cplusplus
extern "C" {
#endif

enum board_evt {
	ENCODER_STOP,
	ENCODER_LEFT,
	ENCODER_RIGHT,
	KEY_TA1,
	KEY_TA2,
	KEY_TA3,
	KEY_TA4,
	KEY_TA5,
	KEY_TA6,
	KEY_TA2_LONG,
	KEY_TA6_LONG,
	OUTPUT_INACTIVE,
	OUTPUT_ACTIVE,
	SEQ_CATALOG_CHANGED, /* stored sequence added or removed */
	REMOTE_REQUEST,      /* remote_call() waits for the main loop */
};

enum board_led {
	LED_GREEN,
	LED_RED,
};

/* Latch the power supply on and set up the LEDs. */
int board_init(void);

/* Queue an event, callable from ISRs. */
void board_post_event(enum board_evt evt);

/* Wait up to @p timeout for the next front panel event. */
int board_get_event(enum board_evt *evt, k_timeout_t timeout);

void board_write_led(enum board_led led, int value);

#ifdef __cplusplus
}
#endif

#endif /* BOARD_H */
