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
#include <stddef.h>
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

/*
 * Shortest piece a phase longer than one timer period is split into. Keeps
 * the streaming ISR from getting a period too short to service when a long
 * time is just above a multiple of PULSE_MAX_PERIOD.
 */
#define PULSE_MIN_SPLIT 1024U

/* One pulse: `high` ticks high, then `low` ticks low. */
struct pulse_pair {
	uint32_t high;
	uint32_t low;
};

/*
 * Output waveform: `count` cycles of `high` ticks high then `low` ticks
 * low. With a list, one cycle is the whole list played in order and
 * high/low are not used.
 */
struct pulse_timing {
	uint32_t prescaler; /* timer clock division, 1..PULSE_MAX_PRESCALER */
	uint32_t high;      /* ticks */
	uint32_t low;       /* ticks */
	uint32_t count;     /* cycles, 0 = continuous */
	const struct pulse_pair *list; /* NULL: a single high/low pair */
	uint32_t n;                    /* entries in list, each high + low > 0 */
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

/*
 * Modulation table: a PWM carrier of 2^bits timer clocks (prescaler 1)
 * whose duty is set from the next sample at every tick of a second timer.
 */
struct pulse_table {
	uint8_t bits;          /* carrier period 2^bits clocks, PULSE_TABLE_MIN/MAX_BITS */
	uint8_t sample_size;   /* bytes per sample: 1 for bits <= 8, else 2 */
	const void *samples;   /* duty in timer clocks; 2 byte samples aligned */
	uint32_t n;            /* samples, 1..PULSE_TABLE_MAX_SAMPLES */
	uint32_t sample_prescaler; /* sample timer division */
	uint32_t sample_period;    /* sample timer period in prescaled ticks */
	uint32_t count;            /* passes over the table, 0 = continuous */
};

#define PULSE_TABLE_MIN_BITS    6U
#define PULSE_TABLE_MAX_BITS    16U
#define PULSE_TABLE_MAX_SAMPLES 65535U /* DMA transfer counter */

/**
 * Shortest timer period the segment generator produces for this pair.
 * The streaming ISR has that long to load the following period.
 */
uint32_t pulse_pair_min_period(const struct pulse_pair *p);

/**
 * Divide the timer clock down to a periodic event at freq_hz: prescaler
 * and period (in prescaled ticks, <= PULSE_MAX_PERIOD), preferring an
 * exact division.
 * @param actual_mhz if not NULL, receives the rate actually produced in
 * mHz.
 * @return 0, or -EINVAL for freq 0 or above timer_hz / 2.
 */
int pulse_calc_divider(uint32_t timer_hz, uint32_t freq_hz, uint32_t *prescaler,
		       uint32_t *period, uint64_t *actual_mhz);

/* True if the whole cycle fits in one timer period. */
static inline bool pulse_single_period(const struct pulse_timing *t)
{
	return t->list == NULL && t->high + t->low <= PULSE_MAX_PERIOD;
}

/*
 * Splits the waveform into timer periods. Each period is `ccr` ticks high
 * followed by `period - ccr` ticks low, with period <= PULSE_MAX_PERIOD.
 * A phase longer than one period is split into pieces of at least
 * PULSE_MIN_SPLIT ticks.
 */
struct pulse_seg_gen {
	struct pulse_timing t;
	uint32_t index; /* list entry being produced */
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
