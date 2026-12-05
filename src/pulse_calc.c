/*
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include "pulse_calc.h"

#include <errno.h>
#include <stddef.h>

int pulse_calc_pulse(uint32_t timer_hz, uint32_t on, uint32_t off, uint32_t count,
		     struct pulse_timing *t)
{
	if (timer_hz % PULSE_TICK_HZ != 0 || on == 0 || off == 0) {
		return -EINVAL;
	}

	t->prescaler = timer_hz / PULSE_TICK_HZ;
	t->high = on;
	t->low = off;
	t->count = count;

	return 0;
}

int pulse_calc_pwm(uint32_t timer_hz, uint32_t freq_hz, uint32_t duty_pct,
		   struct pulse_timing *t, uint64_t *actual_mhz)
{
	uint32_t cycles, psc_min, psc, ticks, high;

	if (freq_hz == 0 || freq_hz > timer_hz / 2 || duty_pct > 100) {
		return -EINVAL;
	}

	/* timer clock cycles per output period */
	cycles = (uint32_t)(((uint64_t)timer_hz + freq_hz / 2) / freq_hz);

	/* smallest prescaler that fits the period in the counter */
	psc_min = (cycles + PULSE_MAX_PERIOD - 1) / PULSE_MAX_PERIOD;

	/*
	 * Prefer a prescaler that divides the period exactly. Only look up to
	 * twice the minimum, which keeps at least 15 bits of duty resolution.
	 */
	psc = psc_min;
	for (uint32_t p = psc_min; p <= 2 * psc_min && p <= PULSE_MAX_PRESCALER; p++) {
		if (cycles % p == 0) {
			psc = p;
			break;
		}
	}

	ticks = (cycles + psc / 2) / psc;
	if (ticks > PULSE_MAX_PERIOD) {
		ticks = PULSE_MAX_PERIOD;
	}

	high = (uint32_t)(((uint64_t)ticks * duty_pct + 50) / 100);

	t->prescaler = psc;
	t->high = high;
	t->low = ticks - high;
	t->count = 0;

	if (actual_mhz != NULL) {
		uint64_t div = (uint64_t)psc * ticks;

		*actual_mhz = ((uint64_t)timer_hz * 1000 + div / 2) / div;
	}

	return 0;
}

void pulse_seg_init(struct pulse_seg_gen *g, const struct pulse_timing *t)
{
	g->t = *t;
	g->rem_high = t->high;
	g->rem_low = t->low;
	g->cycles = 0;
}

static inline uint32_t min_u32(uint32_t a, uint32_t b)
{
	return a < b ? a : b;
}

bool pulse_seg_next(struct pulse_seg_gen *g, uint32_t *period, uint32_t *ccr)
{
	uint32_t h = 0, l;

	if (g->rem_high > 0) {
		h = min_u32(g->rem_high, PULSE_MAX_PERIOD);
		g->rem_high -= h;
	}

	/* once the high phase is done, fill the period up with low time */
	l = g->rem_high == 0 ? min_u32(g->rem_low, PULSE_MAX_PERIOD - h) : 0;
	g->rem_low -= l;

	*period = h + l;
	*ccr = h;

	if (g->rem_high == 0 && g->rem_low == 0) {
		g->rem_high = g->t.high;
		g->rem_low = g->t.low;
		g->cycles++;
		return true;
	}

	return false;
}
