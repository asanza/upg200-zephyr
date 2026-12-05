/*
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include "seq.h"

#include <errno.h>
#include <string.h>

#define NS_PER_S 1000000000ULL

static int prepare_pulses(const struct seq *s, uint32_t timer_hz, uint32_t count,
			  struct seq_play *out)
{
	const uint32_t tick_ns = s->pulses.tick_ns;
	uint64_t clocks = (uint64_t)timer_hz * tick_ns;
	uint64_t prescaler = clocks / NS_PER_S;
	uint64_t pass_ticks = 0;
	uint32_t min_ticks;
	bool streams;

	if (s->pulses.list == NULL || s->n == 0 || tick_ns == 0) {
		return -EINVAL;
	}
	/* the time base must be a whole number of timer clocks */
	if (clocks % NS_PER_S != 0 || prescaler == 0 || prescaler > PULSE_MAX_PRESCALER) {
		return -ERANGE;
	}

	out->timing = (struct pulse_timing){
		.prescaler = (uint32_t)prescaler,
		.count = count,
		.list = s->pulses.list,
		.n = s->n,
	};

	/* one pulse is played like pulse mode: no ISR if continuous and short */
	if (s->n == 1) {
		out->timing.high = s->pulses.list[0].high;
		out->timing.low = s->pulses.list[0].low;
		out->timing.list = NULL;
		out->timing.n = 0;
	}

	streams = count != 0 || !pulse_single_period(&out->timing);
	min_ticks = UINT32_MAX;

	for (uint32_t i = 0; i < s->n; i++) {
		const struct pulse_pair *p = &s->pulses.list[i];
		uint32_t m;

		if ((uint64_t)p->high + p->low == 0) {
			return -EINVAL;
		}
		if ((uint64_t)p->high * tick_ns > SEQ_MAX_PHASE_NS ||
		    (uint64_t)p->low * tick_ns > SEQ_MAX_PHASE_NS) {
			return -ERANGE;
		}

		m = pulse_pair_min_period(p);
		if (m < min_ticks) {
			min_ticks = m;
		}
		pass_ticks += (uint64_t)p->high + p->low;
	}

	if (streams && (uint64_t)min_ticks * tick_ns < SEQ_MIN_PERIOD_NS) {
		return -ERANGE;
	}

	out->pass_ns = pass_ticks * tick_ns;
	return 0;
}

static int prepare_table(const struct seq *s, uint32_t timer_hz, uint32_t sample_timer_hz,
			 uint32_t count, struct seq_play *out)
{
	const uint8_t bits = s->table.bits;
	uint32_t top, psc, period;
	uint64_t sample_mhz;
	uint8_t size;
	int ret;

	if (s->table.samples == NULL || s->n == 0 || s->n > PULSE_TABLE_MAX_SAMPLES ||
	    bits < PULSE_TABLE_MIN_BITS || bits > PULSE_TABLE_MAX_BITS) {
		return -EINVAL;
	}

	top = 1U << bits; /* carrier period in timer clocks */
	size = bits <= 8 ? 1 : 2;
	if (size == 2) {
		const uint16_t *v = s->table.samples;

		/* DMA reads halfwords */
		if (((uintptr_t)v & 1U) != 0) {
			return -EINVAL;
		}
		/* duty can't exceed the carrier period */
		for (uint32_t i = 0; i < s->n; i++) {
			if (v[i] > top) {
				return -EINVAL;
			}
		}
	}

	/* each sample has to last at least one carrier period */
	if (s->table.sample_hz == 0 || s->table.sample_hz > timer_hz / top) {
		return -ERANGE;
	}

	ret = pulse_calc_divider(sample_timer_hz, s->table.sample_hz, &psc, &period, &sample_mhz);
	if (ret < 0) {
		return -ERANGE;
	}

	out->table = (struct pulse_table){
		.bits = bits,
		.sample_size = size,
		.samples = s->table.samples,
		.n = s->n,
		.sample_prescaler = psc,
		.sample_period = period,
		.count = count,
	};
	out->carrier_mhz = (uint64_t)timer_hz * 1000 / top;
	out->sample_mhz = sample_mhz;
	out->out_mhz = sample_mhz / s->n;
	out->pass_ns = (uint64_t)s->n * NS_PER_S * 1000 / sample_mhz;

	return 0;
}

int seq_prepare(const struct seq *s, uint32_t timer_hz, uint32_t sample_timer_hz,
		uint32_t count, struct seq_play *out)
{
	if (s == NULL || out == NULL) {
		return -EINVAL;
	}

	memset(out, 0, sizeof(*out));
	out->type = s->type;

	switch (s->type) {
	case SEQ_TYPE_PULSES:
		return prepare_pulses(s, timer_hz, count, out);
	case SEQ_TYPE_TABLE:
		return prepare_table(s, timer_hz, sample_timer_hz, count, out);
	default:
		return -EINVAL;
	}
}
