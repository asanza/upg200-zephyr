/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr.h>
#include <device.h>
#include <gpio.h>
#include <misc/printk.h>
#include <ssd1351/ssd1351.h>
#include <ugui/ugui.h>
#include "ui.h"
#include "board.h"
#include "sysdefs.h"
#include "statemgr.h"
#include "keyboard.h"

static UG_GUI gui;

/* driver function for ugui library */
static UG_RESULT 
_HW_FillFrame(UG_S16 x1, UG_S16 y1, UG_S16 x2, UG_S16 y2, UG_COLOR c)
{
    SSD1351_fillframe(x1, y1, x2, y2, c);
    return UG_RESULT_OK;
}

/* entry point. initialize the system */
void main(void)
{
	board_init();

	SSD1351_init();
	SSD1351_on();

	UG_Init(&gui, SSD1351_pset, 128, 128);
  UG_DriverRegister(DRIVER_FILL_FRAME, _HW_FillFrame);

	ui_init(&gui);

	const struct system_state* state;
  state = state_init();

	while(1)
	{
		ui_update(state);
		k_sleep(250);
	}
}

void blink( void )
{

	while(1)
	{
		// printk("Hello World --- >! %s\n", CONFIG_ARCH);
		// gpio_pin_write(led_port, RED_LED_GPIO_PIN, cnt % 2);
		static u32_t val = 0U, nval = 0;

		// gpio_pin_read(gpiob, ONTIME_BTN_GPIO_PIN, &nval);

		if(nval != val)
		{
			val = nval;
			printk("pressed!!!: %d\n", val);
		}

		// cnt++;
		k_sleep(101);
	}
}

K_THREAD_DEFINE(test_id, 1024, blink, NULL, NULL, NULL, 7, 0, K_NO_WAIT);