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

static UG_GUI gui;

static UG_RESULT _HW_FillFrame(UG_S16 x1, UG_S16 y1, UG_S16 x2, UG_S16 y2,
                               UG_COLOR c)
{
    SSD1351_fillframe(x1, y1, x2, y2, c);
    return UG_RESULT_OK;
}

#define UISIM_RGB(R, G, B) (R << 16 | G << 8 | B)

void main(void)
{
	int cnt = 0;
	struct device *led_port, *power_hold_port;
	led_port = device_get_binding(GREEN_LED_GPIO_CONTROLLER);
	power_hold_port = device_get_binding(POWER_HOLD_GPIO_CONTROLLER);
	gpio_pin_configure(led_port, GREEN_LED_GPIO_PIN, GPIO_DIR_OUT);
	gpio_pin_configure(power_hold_port, POWER_HOLD_GPIO_PIN, GPIO_DIR_OUT);
		
	gpio_pin_write(power_hold_port, POWER_HOLD_GPIO_PIN, 1);


	SSD1351_init();
	SSD1351_on();

	UG_Init(&gui, SSD1351_pset, 128, 128);
  UG_DriverRegister(DRIVER_FILL_FRAME, _HW_FillFrame);


    UG_FontSelect(&FONT_6X10);

    UG_SetBackcolor(UISIM_RGB(0, 0, 0));
    UG_SetForecolor(UISIM_RGB(255, 255, 255));
    UG_FontSetHSpace(0);

		UG_PutString(4, 10, "HELLO");
		UG_FillFrame(0, 0, 127, 127, UISIM_RGB(0, 0, 255));

	while(1)
	{
		// printk("Hello World! %s\n", CONFIG_ARCH);
		gpio_pin_write(led_port, GREEN_LED_GPIO_PIN, cnt % 2);
		cnt++;
		k_sleep(100);
	}
}

void button_pressed(struct device* dev, struct gpio_callback *cb, uint32_t pins)
{
	printk("Button pressed at %d\n", k_cycle_get_32());
}

static struct gpio_callback gpio_cb;

void blink( void )
{
	int cnt = 1;
	struct device *led_port, *power_hold_port;
	led_port = device_get_binding(GREEN_LED_GPIO_CONTROLLER);
	power_hold_port = device_get_binding(POWER_HOLD_GPIO_CONTROLLER);
	gpio_pin_configure(led_port, RED_LED_GPIO_PIN, GPIO_DIR_OUT);

	struct device* gpiob = device_get_binding(ONTIME_BTN_GPIO_CONTROLLER);

	gpio_pin_configure(gpiob, ONTIME_BTN_GPIO_PIN, GPIO_DIR_IN | GPIO_INT | GPIO_PUD_PULL_UP | GPIO_INT_DEBOUNCE | GPIO_INT_EDGE | GPIO_INT_ACTIVE_LOW);

	gpio_init_callback(&gpio_cb, button_pressed, BIT(ONTIME_BTN_GPIO_PIN));
	gpio_add_callback(gpiob, &gpio_cb);
	gpio_pin_enable_callback(gpiob, ONTIME_BTN_GPIO_PIN);

	while(1)
	{
		// printk("Hello World --- >! %s\n", CONFIG_ARCH);
		gpio_pin_write(led_port, RED_LED_GPIO_PIN, cnt % 2);
		static u32_t val = 0U, nval = 0;

		gpio_pin_read(gpiob, ONTIME_BTN_GPIO_PIN, &nval);

		if(nval != val)
		{
			val = nval;
			printk("pressed!!!: %d\n", val);
		}

		cnt++;
		k_sleep(101);
	}
}

K_THREAD_DEFINE(test_id, 1024, blink, NULL, NULL, NULL, 7, 0, K_NO_WAIT);