/*
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include "panel.h"

#include <zephyr/device.h>
#include <zephyr/drivers/mipi_dbi.h>
#include <zephyr/kernel.h>

#define OLED_NODE DT_CHOSEN(zephyr_display)

BUILD_ASSERT(DT_NODE_HAS_COMPAT(OLED_NODE, solomon_ssd1351), "SSD1351 display expected");

static const struct device *const bus = DEVICE_DT_GET(DT_PARENT(OLED_NODE));
static const struct mipi_dbi_config dbi =
	MIPI_DBI_CONFIG_DT(OLED_NODE, SPI_WORD_SET(9) | SPI_OP_MODE_MASTER, 0);

struct panel_cmd {
	uint8_t cmd;
	uint8_t len;
	const uint8_t *data;
};

#define CMD(c, ...)                                                                                \
	{.cmd = (c), .len = sizeof((uint8_t[]){__VA_ARGS__}), .data = (const uint8_t[]){__VA_ARGS__}}

/* Pulse widths for gray scale levels 1..63 */
static const uint8_t gray_table[63] = {
	0x02, 0x03, 0x04, 0x05, 0x06, 0x07, 0x08, 0x09, 0x0A, 0x0B, 0x0C, 0x0D, 0x0E,
	0x0F, 0x10, 0x11, 0x12, 0x13, 0x15, 0x17, 0x19, 0x1B, 0x1D, 0x1F, 0x21, 0x23,
	0x25, 0x27, 0x2A, 0x2D, 0x30, 0x33, 0x36, 0x39, 0x3C, 0x3F, 0x42, 0x45, 0x48,
	0x4C, 0x50, 0x54, 0x58, 0x5C, 0x60, 0x64, 0x68, 0x6C, 0x70, 0x74, 0x78, 0x7D,
	0x82, 0x87, 0x8C, 0x91, 0x96, 0x9B, 0xA0, 0xA5, 0xAA, 0xAF, 0xB4,
};

static const struct panel_cmd init_cmds[] = {
	CMD(0xB5, 0x00),             /* GPIO: SEG pins low */
	CMD(0xB4, 0xA0, 0xB5, 0x55), /* external VSL (R101, D100/D101) */
	CMD(0xC1, 0xC8, 0x80, 0x8A), /* contrast A/B/C */
	CMD(0xB2, 0xA4, 0x00, 0x00), /* display enhancement */
	{.cmd = 0xB8, .len = sizeof(gray_table), .data = gray_table},
};

int panel_init(void)
{
	if (!device_is_ready(bus)) {
		return -ENODEV;
	}

	for (size_t i = 0; i < ARRAY_SIZE(init_cmds); i++) {
		int ret = mipi_dbi_command_write(bus, &dbi, init_cmds[i].cmd, init_cmds[i].data,
						 init_cmds[i].len);

		if (ret < 0) {
			return ret;
		}
	}

	return 0;
}
