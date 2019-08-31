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
#include "bsp/board.h"
#include "ui.h"
#include "sysdefs.h"
#include "statemgr.h"
#include "keyboard.h"

/* ui context */
static UG_GUI gui;

/* create the global system state */
const struct system_state* state;

static struct k_poll_signal signal;

/* driver function for ugui library */
static UG_RESULT 
_HW_FillFrame(UG_S16 x1, UG_S16 y1, UG_S16 x2, UG_S16 y2, UG_COLOR c)
{
    SSD1351_fillframe(x1, y1, x2, y2, c);
    return UG_RESULT_OK;
}

static void key_handler(struct k_work* item) {
    struct board_evt_info *the_device = CONTAINER_OF(item, struct board_evt_info, work);
		k_poll_signal_raise(&signal, the_device->evt);
};

/* entry point. initialize the system */
void main(void)
{
	/* initialize the board */
	board_init(key_handler);

	/* initialize display */
	SSD1351_init();
	SSD1351_on();
	UG_Init(&gui, SSD1351_pset, 128, 128);
  UG_DriverRegister(DRIVER_FILL_FRAME, _HW_FillFrame);
	ui_init(&gui);

  state = state_init();

	k_poll_signal_init(&signal);

	struct k_poll_event events[1] = {
		K_POLL_EVENT_INITIALIZER(K_POLL_TYPE_SIGNAL,
		K_POLL_MODE_NOTIFY_ONLY,
		&signal)
	};

	while(1)
	{
		ui_update(state);
		k_poll(events, 1, 250);
		if( events[0].state == K_POLL_STATE_SIGNALED ) {
			switch(events[0].signal->result)
			{
				case ENCODER_LEFT: state->update(EVT_ENC_DOWN, NULL); break;
				case ENCODER_RIGHT: state->update(EVT_ENC_UP, NULL); break;
				case KEY_TA1: state->update(EVT_KEY_FREQ, NULL); break;
				case KEY_TA2: state->update(EVT_KEY_LEVEL, NULL); break;
				case KEY_TA3: state->update(EVT_KEY_DUTY, NULL); break;
				case KEY_TA4: state->update(EVT_KEY_MODE, NULL); break;
				case KEY_TA5: state->update(EVT_KEY_COUNT, NULL); break;
				case KEY_TA6: state->update(EVT_ENC_PUSH, NULL); break;
				default: break;
			}
			events[0].signal->signaled = 0;
			events[0].state = K_POLL_STATE_NOT_READY;
		}
	}
}

void blink( void )
{

	int cnt = 0;
	while(1)
	{
		// printk("Hello World --- >! %s\n", CONFIG_ARCH);
		board_write_led(LED_RED, cnt % 2);
		static u32_t val = 0U, nval = 0;

		// gpio_pin_read(gpiob, ONTIME_BTN_GPIO_PIN, &nval);

		if(nval != val)
		{
			val = nval;
			// printk("pressed!!!: %d\n", val);
		}

		cnt++;
		k_sleep(101);
	}
}

K_THREAD_DEFINE(test_id, 1024, blink, NULL, NULL, NULL, 7, 0, K_NO_WAIT);