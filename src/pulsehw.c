/*
 * Copyright (c) 2019 Diego Asanza
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "pulsehw.h"

#include <errno.h>

#include "pulse_calc.h"
#include "pulse_engine.h"
#include "seq_catalog.h"

#include <zephyr/device.h>
#include <zephyr/drivers/dac.h>
#include <zephyr/logging/log.h>

LOG_MODULE_REGISTER(pulsehw, LOG_LEVEL_INF);

#define ZEPHYR_USER DT_PATH(zephyr_user)

static const struct device *const dac = DEVICE_DT_GET(DT_IO_CHANNELS_CTLR(ZEPHYR_USER));
#define DAC_CHANNEL DT_PHA(ZEPHYR_USER, io_channels, output)
#define DAC_RESOLUTION 12

static uint64_t pwm_actual_mhz;
static struct seq_play seq_play;
static int seq_err = -EINVAL;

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

/* SEQ mode: prepare the selected sequence; on error nothing can start. */
static void apply_seq(const struct system_state *state)
{
	static const struct pulse_timing nothing;
	const struct seq *s;

	/* the stored sequence must not go away between here and the engine */
	seq_catalog_lock();

	s = seq_catalog_get(state->get_sequence());
	seq_err = seq_prepare(s, pulse_engine_timer_hz(), pulse_engine_sample_timer_hz(),
			      state->get_repeat(), &seq_play);
	if (seq_err < 0) {
		LOG_WRN("sequence %u can't be played (%d)", state->get_sequence(), seq_err);
		pulse_engine_set_timing(&nothing);
	} else if (seq_play.type == SEQ_TYPE_TABLE) {
		pulse_engine_set_table(&seq_play.table);
	} else {
		pulse_engine_set_timing(&seq_play.timing);
	}

	seq_catalog_unlock();
}

void pulsehw_apply(const struct system_state *state)
{
	uint32_t timer_hz = pulse_engine_timer_hz();
	struct pulse_timing t;
	int ret = 0;

	set_level_mv(state->get_level());
	pulse_engine_set_inverted(state->get_inverted());
	pulse_engine_set_armed(state->get_armed());

	switch (state->get_mode()) {
	case PWM:
		ret = pulse_calc_pwm(timer_hz, state->get_frequency(), state->get_duty(), &t,
				     &pwm_actual_mhz);
		break;
	case PULSE:
		ret = pulse_calc_pulse(timer_hz, state->get_pulse_time(), state->get_pause_time(),
				       state->get_count(), &t);
		break;
	default:
		apply_seq(state);
		return;
	}

	if (ret < 0) {
		LOG_ERR("invalid output settings (%d)", ret);
		return;
	}

	pulse_engine_set_timing(&t);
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

const struct seq_play *pulsehw_seq_play(int *err)
{
	*err = seq_err;
	return &seq_play;
}
