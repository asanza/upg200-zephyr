/*
 * Copyright (c) 2016 Nordic Semiconductor ASA.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __INC_BOARD_H
#define __INC_BOARD_H

#include <soc.h>

#define LEDS_PORT LED_GPIO_CONTROLLER_0
#define LED_GREEN LED_GPIO_PIN_0
#define LED_RED   LED_GPIO_PIN_0
#define BTN_PORT  BUTTON_GPIO_CONTROLLER_0
#define BTN_TA1   BUTTON_GPIO_PIN_0
#define BTN_TA2   BUTTON_GPIO_PIN_1
#define BTN_TA3   BUTTON_GPIO_PIN_2
#define BTN_TA4   BUTTON_GPIO_PIN_3
#define BTN_TA5   BUTTON_GPIO_PIN_4
#define BTN_TA6   BUTTON_GPIO_PIN_5
#define BTN_DR1   BUTTON_GPIO_PIN_6
#define BTN_DR2   BUTTON_GPIO_PIN_7

void board_init( void );

#endif /* __INC_BOARD_H */
