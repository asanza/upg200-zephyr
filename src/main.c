/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include <zephyr.h>
#include <device.h>
#include <gpio.h>
#include <misc/printk.h>

void main(void)
{
	int cnt = 0;
	struct device *dev;
	dev = device_get_binding(GREEN_LED_GPIO_CONTROLLER);
	gpio_pin_configure(dev, GREEN_LED_GPIO_PIN, GPIO_DIR_OUT);
	gpio_pin_configure(dev, RED_LED_GPIO_PIN, GPIO_DIR_OUT);
	while(1)
	{
		printk("Hello World! %s\n", CONFIG_ARCH);
		gpio_pin_write(dev, GREEN_LED_GPIO_PIN, cnt % 2);
		gpio_pin_write(dev, RED_LED_GPIO_PIN, cnt % 2);
		cnt++;
		k_sleep(100);
	}
}
