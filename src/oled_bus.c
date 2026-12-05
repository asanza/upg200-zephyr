/*
 * MIPI DBI driver for the UPG 200 OLED: 8080 8-bit bus bit-banged on one
 * GPIO port. Each byte is one BSRR store (data + WR low) and a second one
 * (WR high), about 3x faster than zephyr,mipi-dbi-bitbang, which also
 * lacks the release() call the ssd135x driver needs.
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#define DT_DRV_COMPAT elv_upg200_oled_bus

#include <soc.h>
#include <zephyr/device.h>
#include <zephyr/drivers/display.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/drivers/mipi_dbi.h>
#include <zephyr/kernel.h>

BUILD_ASSERT(DT_NUM_INST_STATUS_OKAY(DT_DRV_COMPAT) <= 1, "one OLED bus supported");

#if DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT)

#define BUS DT_DRV_INST(0)
#define PORT_NODE DT_GPIO_CTLR_BY_IDX(BUS, data_gpios, 0)

#define SAME_PORT(prop) DT_SAME_NODE(DT_GPIO_CTLR(BUS, prop), PORT_NODE)
#define PIN_BIT(prop)   BIT(DT_GPIO_PIN(BUS, prop))

BUILD_ASSERT(DT_PROP_LEN(BUS, data_gpios) == 8, "8-bit bus expected");
#define DATA_PIN_CHECK(node, prop, idx)                                                            \
	BUILD_ASSERT(DT_SAME_NODE(DT_GPIO_CTLR_BY_IDX(node, prop, idx), PORT_NODE) &&             \
			     DT_GPIO_PIN_BY_IDX(node, prop, idx) == idx,                           \
		     "data line " #idx " must be pin " #idx " of the port");
DT_FOREACH_PROP_ELEM(BUS, data_gpios, DATA_PIN_CHECK)
BUILD_ASSERT(SAME_PORT(wr_gpios) && SAME_PORT(rd_gpios) && SAME_PORT(dc_gpios) &&
		     SAME_PORT(cs_gpios) && SAME_PORT(reset_gpios),
	     "control lines must share the data port");
/* the fast path drives raw levels and assumes these polarities */
BUILD_ASSERT((DT_GPIO_FLAGS(BUS, wr_gpios) & GPIO_ACTIVE_LOW) &&
		     (DT_GPIO_FLAGS(BUS, cs_gpios) & GPIO_ACTIVE_LOW) &&
		     !(DT_GPIO_FLAGS(BUS, dc_gpios) & GPIO_ACTIVE_LOW),
	     "wr and cs active low, dc active high expected");

#define DATA_MASK 0xFFU
#define WR        PIN_BIT(wr_gpios)
#define DC        PIN_BIT(dc_gpios)
#define CS        PIN_BIT(cs_gpios)

#define SET(bits)   (bits)
#define RESET(bits) ((uint32_t)(bits) << 16)

static GPIO_TypeDef *const port = (GPIO_TypeDef *)DT_REG_ADDR(PORT_NODE);

static const struct gpio_dt_spec pins[] = {
	GPIO_DT_SPEC_GET(BUS, wr_gpios), GPIO_DT_SPEC_GET(BUS, rd_gpios),
	GPIO_DT_SPEC_GET(BUS, dc_gpios), GPIO_DT_SPEC_GET(BUS, cs_gpios),
	DT_FOREACH_PROP_ELEM_SEP(BUS, data_gpios, GPIO_DT_SPEC_GET_BY_IDX, (,)),
};
static const struct gpio_dt_spec reset_pin = GPIO_DT_SPEC_GET(BUS, reset_gpios);

static K_MUTEX_DEFINE(bus_lock);

/*
 * SSD1351 8080 write timing: cycle >= 300 ns, WR low >= 60 ns, data setup
 * >= 40 ns. At 72 MHz a NOP is >= 13.9 ns, so 8 + 16 NOPs plus the two
 * stores give >= 110 ns low and >= 350 ns per byte. Flash wait states and
 * interrupts only make it slower.
 */
#define NOP4() __NOP(); __NOP(); __NOP(); __NOP()

static ALWAYS_INLINE void put_byte(uint8_t b)
{
	/* set wins over reset in BSRR: data lines get b, WR goes low */
	port->BSRR = RESET(DATA_MASK | WR) | SET(b);
	NOP4();
	NOP4();
	port->BSRR = SET(WR);
	NOP4();
	NOP4();
	NOP4();
	NOP4();
}

static void put_bytes(const uint8_t *buf, size_t len)
{
	for (size_t i = 0; i < len; i++) {
		put_byte(buf[i]);
	}
}

static int check_mode(const struct mipi_dbi_config *config)
{
	return config->mode == MIPI_DBI_MODE_8080_BUS_8_BIT ? 0 : -ENOTSUP;
}

static int oled_bus_command_write(const struct device *dev, const struct mipi_dbi_config *config,
				  uint8_t cmd, const uint8_t *data, size_t len)
{
	int ret = check_mode(config);

	if (ret < 0) {
		return ret;
	}

	k_mutex_lock(&bus_lock, K_FOREVER);
	port->BSRR = RESET(CS | DC);
	put_byte(cmd);
	port->BSRR = SET(DC);
	put_bytes(data, data != NULL ? len : 0);
	port->BSRR = SET(CS);
	k_mutex_unlock(&bus_lock);

	return 0;
}

static int oled_bus_write_display(const struct device *dev, const struct mipi_dbi_config *config,
				  const uint8_t *framebuf, struct display_buffer_descriptor *desc,
				  enum display_pixel_format pixfmt)
{
	int ret = check_mode(config);

	ARG_UNUSED(pixfmt);
	if (ret < 0) {
		return ret;
	}

	k_mutex_lock(&bus_lock, K_FOREVER);
	port->BSRR = RESET(CS) | SET(DC);
	put_bytes(framebuf, desc->buf_size);
	port->BSRR = SET(CS);
	k_mutex_unlock(&bus_lock);

	return 0;
}

static int oled_bus_reset(const struct device *dev, k_timeout_t delay)
{
	int ret = gpio_pin_set_dt(&reset_pin, 1);

	if (ret < 0) {
		return ret;
	}
	k_sleep(delay);
	return gpio_pin_set_dt(&reset_pin, 0);
}

/* every transfer already ends with CS released */
static int oled_bus_release(const struct device *dev, const struct mipi_dbi_config *config)
{
	return 0;
}

static int oled_bus_init(const struct device *dev)
{
	/* all lines idle: CS, WR, RD high, DC low, reset released */
	for (size_t i = 0; i < ARRAY_SIZE(pins); i++) {
		if (!gpio_is_ready_dt(&pins[i])) {
			return -ENODEV;
		}
		int ret = gpio_pin_configure_dt(&pins[i], GPIO_OUTPUT_INACTIVE);

		if (ret < 0) {
			return ret;
		}
	}
	return gpio_pin_configure_dt(&reset_pin, GPIO_OUTPUT_INACTIVE);
}

static DEVICE_API(mipi_dbi, oled_bus_api) = {
	.command_write = oled_bus_command_write,
	.write_display = oled_bus_write_display,
	.reset = oled_bus_reset,
	.release = oled_bus_release,
};

DEVICE_DT_INST_DEFINE(0, oled_bus_init, NULL, NULL, NULL, POST_KERNEL,
		      CONFIG_MIPI_DBI_INIT_PRIORITY, &oled_bus_api);

#endif /* DT_HAS_COMPAT_STATUS_OKAY(DT_DRV_COMPAT) */
