/*
 * Copyright (c) 2019 Diego Asanza
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "pulsehw.h"

#include <zephyr/device.h>
#include <zephyr/drivers/dac.h>
#include <zephyr/drivers/gpio.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(pulsehw, LOG_LEVEL_INF);

#define ZEPHYR_USER DT_PATH(zephyr_user)

static const struct device *const dac = DEVICE_DT_GET(DT_IO_CHANNELS_CTLR(ZEPHYR_USER));
#define DAC_CHANNEL DT_PHA(ZEPHYR_USER, io_channels, output)
#define DAC_RESOLUTION 12

static const struct gpio_dt_spec signal = GPIO_DT_SPEC_GET(ZEPHYR_USER, signal_gpios);

/*
 * +Uvar = 2 x Vdac (IC5A), Vdac = code / 4096 x 3.3 V.
 * Scale factor kept from the original firmware (3726 / 6000).
 */
static int set_level_mv(uint32_t mv)
{
	uint32_t code = mv * (3727 - 1) / 6000;

	if (code >= BIT(DAC_RESOLUTION)) {
		code = BIT(DAC_RESOLUTION) - 1;
	}
	return dac_write_value(dac, DAC_CHANNEL, code);
}

int pulsehw_init(const struct system_state *state)
{
	const struct dac_channel_cfg cfg = {
		.channel_id = DAC_CHANNEL,
		.resolution = DAC_RESOLUTION,
		.buffered = true,
	};
	int ret;

	if (!device_is_ready(dac) || !gpio_is_ready_dt(&signal)) {
		return -ENODEV;
	}

	ret = dac_channel_setup(dac, &cfg);
	if (ret < 0) {
		LOG_ERR("DAC setup failed (%d)", ret);
		return ret;
	}

	ret = gpio_pin_configure_dt(&signal, GPIO_OUTPUT_INACTIVE);
	if (ret < 0) {
		return ret;
	}

	return set_level_mv(state->get_level());
}

void pulsehw_update(const struct system_state *state)
{
	set_level_mv(state->get_level());

	/*
	 * TODO: pulse/PWM generation. For now the output just follows the
	 * active state.
	 */
	gpio_pin_set_dt(&signal, state->get_active());
}
