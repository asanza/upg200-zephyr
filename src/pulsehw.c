/*
 * Copyright (c) 2019 Diego Asanza
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "pulsehw.h"

#include "pulse_calc.h"
#include "pulse_engine.h"

#include <zephyr/device.h>
#include <zephyr/drivers/dac.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(pulsehw, LOG_LEVEL_INF);

#define ZEPHYR_USER DT_PATH(zephyr_user)

static const struct device *const dac = DEVICE_DT_GET(DT_IO_CHANNELS_CTLR(ZEPHYR_USER));
#define DAC_CHANNEL DT_PHA(ZEPHYR_USER, io_channels, output)
#define DAC_RESOLUTION 12

static uint64_t pwm_actual_mhz;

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

int pulsehw_init(void (*state_cb)(bool running))
{
	const struct dac_channel_cfg cfg = {
		.channel_id = DAC_CHANNEL,
		.resolution = DAC_RESOLUTION,
		.buffered = true,
	};
	int ret;

	/* first, so the output is driven low as early as possible */
	ret = pulse_engine_init(state_cb);
	if (ret < 0) {
		LOG_ERR("pulse engine init failed (%d)", ret);
		return ret;
	}

	if (!device_is_ready(dac)) {
		return -ENODEV;
	}

	ret = dac_channel_setup(dac, &cfg);
	if (ret < 0) {
		LOG_ERR("DAC setup failed (%d)", ret);
		return ret;
	}

	return 0;
}

void pulsehw_apply(const struct system_state *state)
{
	uint32_t timer_hz = pulse_engine_timer_hz();
	struct pulse_timing t;
	int ret;

	set_level_mv(state->get_level());

	if (state->get_mode() == PWM) {
		ret = pulse_calc_pwm(timer_hz, state->get_frequency(), state->get_duty(), &t,
				     &pwm_actual_mhz);
	} else {
		ret = pulse_calc_pulse(timer_hz, state->get_pulse_time(), state->get_pause_time(),
				       state->get_count(), &t);
	}

	if (ret < 0) {
		LOG_ERR("invalid output settings (%d)", ret);
		return;
	}

	pulse_engine_set_timing(&t);
	pulse_engine_set_inverted(state->get_inverted());
	pulse_engine_set_armed(state->get_armed());
}

int pulsehw_start(void)
{
	return pulse_engine_start();
}

void pulsehw_stop(void)
{
	pulse_engine_stop();
}

bool pulsehw_running(void)
{
	return pulse_engine_running();
}

uint64_t pulsehw_pwm_actual_mhz(void)
{
	return pwm_actual_mhz;
}
