/*
 * SSD1351 8080 parallel bus on the UPG 200 display board.
 *
 * Copyright (c) 2019 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include "hw_deps.h"

#include <soc.h>
#include <zephyr/device.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/kernel.h>

#define ZEPHYR_USER DT_PATH(zephyr_user)

#define DISPL_PIN(prop) BIT(DT_GPIO_PIN(ZEPHYR_USER, prop))

#define DISPL_CS  DISPL_PIN(display_cs_gpios)
#define DISPL_DC  DISPL_PIN(display_dc_gpios)
#define DISPL_RW  DISPL_PIN(display_wr_gpios)
#define DISPL_DAT 0x00FFU

/*
 * The bus is bit-banged through the port registers, which is a lot faster
 * than going through the GPIO API. Make sure the devicetree agrees with
 * what that code assumes.
 */
#define DISPL_PORT_NODE DT_GPIO_CTLR(ZEPHYR_USER, display_data_gpios)
#define DISPL_PORT      ((GPIO_TypeDef *)DT_REG_ADDR(DISPL_PORT_NODE))

#define SAME_PORT(prop) (DT_DEP_ORD(DT_GPIO_CTLR(ZEPHYR_USER, prop)) == DT_DEP_ORD(DISPL_PORT_NODE))
#define DATA_PIN_OK(node, prop, idx) \
	(DT_DEP_ORD(DT_GPIO_CTLR_BY_IDX(node, prop, idx)) == DT_DEP_ORD(DISPL_PORT_NODE) && \
	 DT_GPIO_PIN_BY_IDX(node, prop, idx) == idx)

BUILD_ASSERT(DT_PROP_LEN(ZEPHYR_USER, display_data_gpios) == 8, "8 bit data bus expected");
BUILD_ASSERT(DT_FOREACH_PROP_ELEM_SEP(ZEPHYR_USER, display_data_gpios, DATA_PIN_OK, (&&)),
	     "display D0..D7 must be on pins 0..7 of one port");
BUILD_ASSERT(SAME_PORT(display_cs_gpios) && SAME_PORT(display_dc_gpios) &&
		     SAME_PORT(display_wr_gpios),
	     "display control lines must be on the data bus port");

static const struct gpio_dt_spec data_pins[] = {
	DT_FOREACH_PROP_ELEM_SEP(ZEPHYR_USER, display_data_gpios, GPIO_DT_SPEC_GET_BY_IDX, (,))
};

static const struct gpio_dt_spec ctrl_pins[] = {
	GPIO_DT_SPEC_GET(ZEPHYR_USER, display_cs_gpios),
	GPIO_DT_SPEC_GET(ZEPHYR_USER, display_dc_gpios),
	GPIO_DT_SPEC_GET(ZEPHYR_USER, display_wr_gpios),
	GPIO_DT_SPEC_GET(ZEPHYR_USER, display_rd_gpios),
};

static const struct gpio_dt_spec reset = GPIO_DT_SPEC_GET(ZEPHYR_USER, display_reset_gpios);
static const struct gpio_dt_spec vddio = GPIO_DT_SPEC_GET(ZEPHYR_USER, display_vddio_gpios);

void SSD1351_write_command(unsigned char Data)
{
	DISPL_PORT->ODR &= ~(DISPL_DC | DISPL_CS | DISPL_RW | DISPL_DAT);
	DISPL_PORT->ODR |= Data;
	DISPL_PORT->ODR |= (DISPL_RW | DISPL_CS | DISPL_DC);
}

void SSD1351_write_data(unsigned char Data)
{
	DISPL_PORT->ODR |= DISPL_DC;
	DISPL_PORT->ODR &= ~(DISPL_CS | DISPL_RW | DISPL_DAT);
	DISPL_PORT->ODR |= Data;
	DISPL_PORT->ODR |= (DISPL_RW | DISPL_CS | DISPL_DC);
}

void SSD1351_delay_ms(unsigned int ms)
{
	k_msleep(ms);
}

void SSD1351_reset(void)
{
	gpio_pin_set_dt(&reset, 1);
	/* from datasheet, we need to wait 50ms for display to be reset */
	k_msleep(50);
	gpio_pin_set_dt(&reset, 0);
}

void SSD1351_hw_init(void)
{
	/* hold the controller in reset while its logic supply comes up */
	gpio_pin_configure_dt(&reset, GPIO_OUTPUT_ACTIVE);
	gpio_pin_configure_dt(&vddio, GPIO_OUTPUT_ACTIVE);

	/* bus idle state: all lines high */
	for (size_t i = 0; i < ARRAY_SIZE(data_pins); i++) {
		gpio_pin_configure_dt(&data_pins[i], GPIO_OUTPUT_HIGH);
	}
	for (size_t i = 0; i < ARRAY_SIZE(ctrl_pins); i++) {
		gpio_pin_configure_dt(&ctrl_pins[i], GPIO_OUTPUT_HIGH);
	}

	SSD1351_reset();
}
