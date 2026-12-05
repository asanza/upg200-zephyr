/*
 * Timer arithmetic for the pulse output. No hardware access, so it can be
 * unit tested on the host (tests/pulse_calc).
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef PULSE_CALC_H
#define PULSE_CALC_H

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Longest timer period in ticks (16 bit counter, ARR + 1). Kept one below
 * 65536 so a whole period can be held high with CCR = period > ARR.
 */
#define PULSE_MAX_PERIOD 65535U

/* Largest prescaler division (PSC + 1). */
#define PULSE_MAX_PRESCALER 65536U

/* Pulse mode time base: 10 us */
#define PULSE_TICK_HZ 100000U

/* Output waveform: `count` cycles of `high` ticks high then `low` ticks low. */
struct pulse_timing {
	uint32_t prescaler; /* timer clock division, 1..PULSE_MAX_PRESCALER */
	uint32_t high;      /* ticks */
	uint32_t low;       /* ticks */
	uint32_t count;     /* cycles, 0 = continuous */
};

/**
 * Pulse mode. on/off in 10 us units (>= 1), count 0 = continuous.
 * @return 0, or -EINVAL if the timer clock is not a multiple of 100 kHz or
 * a time is zero.
 */
int pulse_calc_pulse(uint32_t timer_hz, uint32_t on, uint32_t off, uint32_t count,
		     struct pulse_timing *t);

/**
 * PWM mode, always continuous and always a single timer period per cycle.
 * @param actual_mhz if not NULL, receives the frequency actually produced
 * in mHz.
 * @return 0, or -EINVAL for freq 0, freq above timer_hz / 2 or duty > 100.
 */
int pulse_calc_pwm(uint32_t timer_hz, uint32_t freq_hz, uint32_t duty_pct,
		   struct pulse_timing *t, uint64_t *actual_mhz);

/* True if the whole cycle fits in one timer period. */
static inline bool pulse_single_period(const struct pulse_timing *t)
{
	return t->high + t->low <= PULSE_MAX_PERIOD;
}

/*
 * Splits the waveform into timer periods. Each period is `ccr` ticks high
 * followed by `period - ccr` ticks low, with period <= PULSE_MAX_PERIOD.
 */
struct pulse_seg_gen {
	struct pulse_timing t;
	uint32_t rem_high;
	uint32_t rem_low;
	uint32_t cycles; /* completed cycles */
};

void pulse_seg_init(struct pulse_seg_gen *g, const struct pulse_timing *t);

/**
 * Produce the next timer period.
 * @return true if this period completes a cycle.
 */
bool pulse_seg_next(struct pulse_seg_gen *g, uint32_t *period, uint32_t *ccr);

#ifdef __cplusplus
}
#endif

#endif /* PULSE_CALC_H */
