/*
 * Copyright (c) 2019 Diego Asanza
 * 
 * SPDX-License-Identifier: Apache License 2.0
 * 
 * Created Date: Wednesday February 13th 2019
 * Author: diego
 */

#include "board.h"
#include <encoder/encoder.h>
#include <device.h>
#include <drivers/gpio.h>
#include <assert.h>

struct board_evt_info {
  struct k_work work;
  struct device* dev;
  uint32_t evt;
};

#define BTN_GPIO_FLAGS ( GPIO_INPUT | GPIO_INT_ENABLE | GPIO_PULL_UP \
                    | GPIO_INT_EDGE | GPIO_INT_LOW_0 )

#define ENC_GPIO_FLAGS ( GPIO_INPUT | GPIO_INT_ENABLE | GPIO_PULL_UP \
                    | GPIO_INT_EDGE | GPIO_INT_HIGH_1 )

static struct device* leds_port;
static struct device* power_hold_port;
static struct device* buttons_port;
static struct gpio_callback gpio_cb;

static struct board_evt_info board_q;

static struct k_poll_signal* signal;

static const uint32_t btn_array[] = { 
  BTN_TA1, BTN_TA2, BTN_TA3, BTN_TA4, BTN_TA5, BTN_TA6 
};

void button_pressed(struct device* dev, struct gpio_callback *cb, uint32_t pins)
{
  board_q.evt = pins;
  board_q.dev = dev;
	k_work_submit(&board_q.work);
}


static void handler(struct k_work* item) {
    struct board_evt_info *the_device = CONTAINER_OF(item, struct board_evt_info, work);
  
  enum board_evt evt = ENCODER_STOP;
  uint32_t pins = the_device->evt;
  struct device* dev = the_device->dev;

  if(pins & (BIT(BTN_DRA) | BIT(BTN_DRB)))
  {
    uint32_t sa, sb;
    
    sa = gpio_pin_get(dev, BTN_DRA);
    sb = gpio_pin_get(dev, BTN_DRB);

    enum enc_state st = enc_state_update(sa, sb);

    switch (st)
    {
      case ENC_STOP:
        /* not need to send this event */
        return;
      case ENC_LEFT:
        evt = ENCODER_LEFT;
        break;
      case ENC_RIGHT:
        evt = ENCODER_RIGHT;
        break;
      case ENC_NONE:
      break;
    }
  } else {
    for( int i = 0; i < ARRAY_SIZE(btn_array); i++ )
    {
      if( pins & BIT(btn_array[i]) )
      {
        evt = KEY_TA1 + i;
        break;
      }
    }
  }

  if(evt != ENCODER_STOP )
  {
    k_poll_signal_raise(signal, evt);
  }
};

void board_init( struct k_poll_signal* s )
{
	int i = 0;

  signal = s;

  // struct device* out_port = device_get_binding(DT_ALIAS_SIGNAL_OUT_GPIOS_CONTROLLER);

  leds_port = device_get_binding(LEDS_PORT);
	// power_hold_port = device_get_binding(DT_GPIO_LEDS_PIN_0_GPIOS_CONTROLLER);
	buttons_port = device_get_binding(BTN_PORT);
	
  gpio_pin_configure(leds_port, LED_GREEN, GPIO_OUTPUT);
	gpio_pin_configure(leds_port, LED_RED, GPIO_OUTPUT);
	
  gpio_pin_configure(power_hold_port, POWER_HOLD, GPIO_OUTPUT);
  // gpio_pin_configure(out_port, DT_ALIAS_SIGNAL_OUT_GPIOS_PIN, GPIO_OUTPUT);

	gpio_init_callback(&gpio_cb, button_pressed, BIT(BTN_TA1) | BIT(BTN_TA2)
    | BIT(BTN_TA3) | BIT(BTN_TA4) | BIT(BTN_TA5) | BIT(BTN_TA6) 
    | BIT(BTN_DRA) | BIT(BTN_DRB)
  );

	gpio_add_callback(buttons_port, &gpio_cb);
  
  for( i = 0; i < ARRAY_SIZE(btn_array); i++)
  {
    gpio_pin_configure(buttons_port, btn_array[i], BTN_GPIO_FLAGS);
  	// gpio_enable_callback(buttons_port, btn_array[i]);
  }

  gpio_pin_configure(buttons_port, BTN_DRA, ENC_GPIO_FLAGS);
	// gpio_enable_callback(buttons_port, BTN_DRA);

  gpio_pin_configure(buttons_port, BTN_DRB, ENC_GPIO_FLAGS);
	// gpio_enable_callback(buttons_port, BTN_DRB);

  gpio_pin_set(power_hold_port, POWER_HOLD, 1);

  k_work_init(&board_q.work, handler);

}

void board_write_led(uint32_t pin, uint32_t value)
{
  gpio_pin_set(leds_port, pin, value);
}