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

	*t = (struct pulse_timing){
		.prescaler = timer_hz / PULSE_TICK_HZ,
		.high = on,
		.low = off,
		.count = count,
	};

	return 0;
}

int pulse_calc_divider(uint32_t timer_hz, uint32_t freq_hz, uint32_t *prescaler,
		       uint32_t *period, uint64_t *actual_mhz)
{
	uint32_t cycles, psc_min, psc, ticks;

	if (freq_hz == 0 || freq_hz > timer_hz / 2) {
		return -EINVAL;
	}

	/* timer clock cycles per output period */
	cycles = (uint32_t)(((uint64_t)timer_hz + freq_hz / 2) / freq_hz);

	/* smallest prescaler that fits the period in the counter */
	psc_min = (cycles + PULSE_MAX_PERIOD - 1) / PULSE_MAX_PERIOD;

	/*
	 * Prefer a prescaler that divides the period exactly. Only look up to
	 * twice the minimum, which keeps at least 15 bits of resolution.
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

	*prescaler = psc;
	*period = ticks;

	if (actual_mhz != NULL) {
		uint64_t div = (uint64_t)psc * ticks;

		*actual_mhz = ((uint64_t)timer_hz * 1000 + div / 2) / div;
	}

	return 0;
}

int pulse_calc_pwm(uint32_t timer_hz, uint32_t freq_hz, uint32_t duty_pct,
		   struct pulse_timing *t, uint64_t *actual_mhz)
{
	uint32_t psc, ticks, high;
	int ret;

	if (duty_pct > 100) {
		return -EINVAL;
	}

	ret = pulse_calc_divider(timer_hz, freq_hz, &psc, &ticks, actual_mhz);
	if (ret < 0) {
		return ret;
	}

	high = (uint32_t)(((uint64_t)ticks * duty_pct + 50) / 100);

	*t = (struct pulse_timing){
		.prescaler = psc,
		.high = high,
		.low = ticks - high,
	};

	return 0;
}

static void load_pair(struct pulse_seg_gen *g)
{
	if (g->t.list != NULL) {
		g->rem_high = g->t.list[g->index].high;
		g->rem_low = g->t.list[g->index].low;
	} else {
		g->rem_high = g->t.high;
		g->rem_low = g->t.low;
	}
}

void pulse_seg_init(struct pulse_seg_gen *g, const struct pulse_timing *t)
{
	g->t = *t;
	g->index = 0;
	g->cycles = 0;
	load_pair(g);
}

static inline uint32_t min_u32(uint32_t a, uint32_t b)
{
	return a < b ? a : b;
}

/* Take up to `room` ticks from `rem`, never leaving a tail shorter than
 * PULSE_MIN_SPLIT behind.
 */
static uint32_t take(uint32_t rem, uint32_t room)
{
	uint32_t n = min_u32(rem, room);
	uint32_t tail = rem - n;

	if (tail > 0 && tail < PULSE_MIN_SPLIT) {
		n = rem > PULSE_MIN_SPLIT ? rem - PULSE_MIN_SPLIT : 0;
	}
	return n;
}

uint32_t pulse_pair_min_period(const struct pulse_pair *p)
{
	uint64_t total = (uint64_t)p->high + p->low;
	uint32_t m = PULSE_MIN_SPLIT;

	if (total <= PULSE_MAX_PERIOD) {
		return (uint32_t)total;
	}
	/*
	 * Split: pieces are >= PULSE_MIN_SPLIT. A short high phase always
	 * shares its period with low time; a short low phase ends up alone
	 * when it doesn't fit behind a full length high period.
	 */
	if (p->low > 0 && p->low < m) {
		m = p->low;
	}
	return m;
}

bool pulse_seg_next(struct pulse_seg_gen *g, uint32_t *period, uint32_t *ccr)
{
	uint32_t h = take(g->rem_high, PULSE_MAX_PERIOD);
	uint32_t l = 0;

	g->rem_high -= h;

	/* once the high phase is done, fill the period up with low time */
	if (g->rem_high == 0) {
		l = take(g->rem_low, PULSE_MAX_PERIOD - h);
		g->rem_low -= l;
	}

	*period = h + l;
	*ccr = h;

	if (g->rem_high == 0 && g->rem_low == 0) {
		bool cycle_end = true;

		if (g->t.list != NULL && ++g->index < g->t.n) {
			cycle_end = false;
		} else {
			g->index = 0;
			g->cycles++;
		}
		load_pair(g);
		return cycle_end;
	}

	return false;
}
