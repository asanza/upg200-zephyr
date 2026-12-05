/*
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <zephyr/ztest.h>

#include "pulse_calc.h"

#define TIMER_HZ 72000000U

static struct pulse_pair entry(const struct pulse_timing *t, uint32_t i)
{
	return t->list != NULL ? t->list[i] : (struct pulse_pair){t->high, t->low};
}

/*
 * Run the generator over `cycles` cycles and check every period: each
 * entry's time comes out exactly, high before low, cycle ends flagged at
 * the end of the last entry, and split pieces not shorter than needed.
 */
static void check_segments(const struct pulse_timing *t, uint32_t cycles)
{
	const uint32_t n = t->list != NULL ? t->n : 1;
	struct pulse_seg_gen g;
	uint64_t acc_h = 0, acc_l = 0;
	uint32_t index = 0, done = 0;

	pulse_seg_init(&g, t);

	while (done < cycles) {
		struct pulse_pair e = entry(t, index);
		uint32_t period, ccr;
		bool end = pulse_seg_next(&g, &period, &ccr);
		uint32_t floor = pulse_pair_min_period(&e);

		zassert_true(period >= 1 && period <= PULSE_MAX_PERIOD, "period %u", period);
		zassert_true(ccr <= period, "ccr %u > period %u", ccr, period);
		zassert_true(ccr == 0 || acc_l == 0, "entry %u goes high after low", index);
		if (ccr < period) {
			zassert_equal(acc_h + ccr, e.high, "low starts before entry %u is done high",
				      index);
		}

		/* what validation relies on: no period below the entry's minimum */
		zassert_true(period >= floor, "entry %u: period %u < %u", index, period, floor);

		acc_h += ccr;
		acc_l += period - ccr;
		zassert_true(acc_h <= e.high && acc_l <= e.low, "entry %u overshoots", index);

		if (acc_h == e.high && acc_l == e.low) {
			acc_h = 0;
			acc_l = 0;
			if (++index == n) {
				index = 0;
				done++;
				zassert_true(end, "cycle end not flagged");
				zassert_equal(g.cycles, done);
				continue;
			}
		}
		zassert_false(end, "cycle end flagged early");
	}
}

ZTEST(pulse_calc, test_pulse_mode)
{
	struct pulse_timing t;

	zassert_ok(pulse_calc_pulse(TIMER_HZ, 1, 1, 5, &t));
	zassert_equal(t.prescaler, 720, "10 us tick at 72 MHz");
	zassert_equal(t.high, 1);
	zassert_equal(t.low, 1);
	zassert_equal(t.count, 5);
	zassert_true(pulse_single_period(&t));

	zassert_equal(pulse_calc_pulse(TIMER_HZ, 0, 1, 0, &t), -EINVAL);
	zassert_equal(pulse_calc_pulse(TIMER_HZ, 1, 0, 0, &t), -EINVAL);
	zassert_equal(pulse_calc_pulse(1234567, 1, 1, 0, &t), -EINVAL);
}

ZTEST(pulse_calc, test_segments_short)
{
	struct pulse_timing t = {.prescaler = 720, .high = 1, .low = 1};
	struct pulse_seg_gen g;
	uint32_t period, ccr;

	pulse_seg_init(&g, &t);
	zassert_true(pulse_seg_next(&g, &period, &ccr));
	zassert_equal(period, 2);
	zassert_equal(ccr, 1);

	check_segments(&t, 3);
}

ZTEST(pulse_calc, test_segments_long)
{
	/* 99.99999 s on, 99.99999 s off */
	struct pulse_timing t = {.prescaler = 720, .high = 9999999, .low = 9999999};

	check_segments(&t, 2);

	/* short pulse, long pause and the other way round */
	t.high = 1;
	t.low = 9999999;
	check_segments(&t, 2);

	t.high = 9999999;
	t.low = 1;
	check_segments(&t, 2);

	/* exactly around the counter limit */
	t.high = PULSE_MAX_PERIOD;
	t.low = 1;
	check_segments(&t, 2);
	t.high = PULSE_MAX_PERIOD - 1;
	t.low = 1;
	zassert_true(pulse_single_period(&t));
	check_segments(&t, 2);
}

ZTEST(pulse_calc, test_segments_no_short_tail)
{
	/* 1 tick over the counter limit: split, but not into 65535 + 1 */
	struct pulse_timing t = {.prescaler = 72, .high = PULSE_MAX_PERIOD + 1, .low = 1};
	struct pulse_seg_gen g;
	uint32_t period, ccr;

	pulse_seg_init(&g, &t);
	zassert_false(pulse_seg_next(&g, &period, &ccr));
	zassert_equal(period, PULSE_MAX_PERIOD + 1 - PULSE_MIN_SPLIT);
	zassert_true(pulse_seg_next(&g, &period, &ccr));
	zassert_equal(ccr, PULSE_MIN_SPLIT);
	zassert_equal(period, PULSE_MIN_SPLIT + 1);

	/* the same for a long pause after a short pulse */
	t.high = 1;
	t.low = PULSE_MAX_PERIOD;
	check_segments(&t, 3);
	for (uint32_t x = PULSE_MAX_PERIOD - 3; x <= PULSE_MAX_PERIOD + 3; x++) {
		t.high = x;
		t.low = x;
		check_segments(&t, 2);
		t.high = 2 * x;
		t.low = 3 * x;
		check_segments(&t, 2);
	}
}

ZTEST(pulse_calc, test_segments_list)
{
	static const struct pulse_pair list[] = {
		{20, 20},     {40, 20}, {0, 100}, /* gap */
		{100, 0},                         /* high only */
		{200000, 3}, {1, 70000},
	};
	struct pulse_timing t = {.prescaler = 72, .count = 3, .list = list,
				 .n = ARRAY_SIZE(list)};
	struct pulse_seg_gen g;
	uint32_t period, ccr;

	zassert_false(pulse_single_period(&t), "a list always streams");
	check_segments(&t, 3);

	/* entries in order, cycle end only after the last one */
	pulse_seg_init(&g, &t);
	zassert_false(pulse_seg_next(&g, &period, &ccr));
	zassert_equal(period, 40);
	zassert_equal(ccr, 20);
	zassert_false(pulse_seg_next(&g, &period, &ccr));
	zassert_equal(period, 60);
	zassert_equal(ccr, 40);
	zassert_false(pulse_seg_next(&g, &period, &ccr));
	zassert_equal(ccr, 0, "gap entry is all low");
	zassert_false(pulse_seg_next(&g, &period, &ccr));
	zassert_equal(ccr, period, "high only entry is all high");

	/* a one entry list is the same as a plain pair */
	t.n = 1;
	check_segments(&t, 4);
}

ZTEST(pulse_calc, test_min_period)
{
	zassert_equal(pulse_pair_min_period(&(struct pulse_pair){1, 1}), 2);
	zassert_equal(pulse_pair_min_period(&(struct pulse_pair){0, 100}), 100);
	zassert_equal(pulse_pair_min_period(&(struct pulse_pair){1, PULSE_MAX_PERIOD}),
		      PULSE_MIN_SPLIT);
	zassert_equal(pulse_pair_min_period(&(struct pulse_pair){PULSE_MAX_PERIOD, 5}), 5);
	zassert_equal(pulse_pair_min_period(&(struct pulse_pair){UINT32_MAX, UINT32_MAX}),
		      PULSE_MIN_SPLIT);
}

ZTEST(pulse_calc, test_divider)
{
	uint32_t psc, period;
	uint64_t mhz;

	zassert_ok(pulse_calc_divider(TIMER_HZ, 12800, &psc, &period, &mhz));
	zassert_equal((uint64_t)psc * period, 5625, "72 MHz / 12.8 kHz");
	zassert_equal(mhz, 12800000);

	zassert_ok(pulse_calc_divider(TIMER_HZ, 1, &psc, &period, &mhz));
	zassert_true(period <= PULSE_MAX_PERIOD && psc <= PULSE_MAX_PRESCALER);
	zassert_equal(mhz, 1000);

	zassert_equal(pulse_calc_divider(TIMER_HZ, 0, &psc, &period, NULL), -EINVAL);
	zassert_equal(pulse_calc_divider(TIMER_HZ, TIMER_HZ, &psc, &period, NULL), -EINVAL);
}

ZTEST(pulse_calc, test_segments_first_period_starts_high)
{
	struct pulse_timing t = {.prescaler = 720, .high = 100000, .low = 100000};
	struct pulse_seg_gen g;
	uint32_t period, ccr;

	pulse_seg_init(&g, &t);
	zassert_false(pulse_seg_next(&g, &period, &ccr));
	zassert_equal(ccr, period, "first chunk is all high");
	zassert_equal(period, PULSE_MAX_PERIOD);
}

ZTEST(pulse_calc, test_pwm_exact)
{
	struct pulse_timing t;
	uint64_t actual;

	zassert_ok(pulse_calc_pwm(TIMER_HZ, 500000, 50, &t, &actual));
	zassert_equal(t.prescaler, 1);
	zassert_equal(t.high + t.low, 144);
	zassert_equal(t.high, 72);
	zassert_equal(actual, 500000000ULL);

	zassert_ok(pulse_calc_pwm(TIMER_HZ, 1000, 25, &t, &actual));
	zassert_equal(t.prescaler, 2, "72000 cycles does not fit, 2 x 36000 does");
	zassert_equal(t.high + t.low, 36000);
	zassert_equal(t.high, 9000);
	zassert_equal(actual, 1000000ULL);

	/* 1 Hz: smallest fitting prescaler is 1099, 1125 divides exactly */
	zassert_ok(pulse_calc_pwm(TIMER_HZ, 1, 50, &t, &actual));
	zassert_equal(t.prescaler, 1125);
	zassert_equal(t.high + t.low, 64000);
	zassert_equal(actual, 1000ULL);
	zassert_true(pulse_single_period(&t));
	zassert_equal(t.count, 0);
}

ZTEST(pulse_calc, test_pwm_inexact)
{
	struct pulse_timing t;
	uint64_t actual;

	/* 72 MHz / 499 kHz = 144.29 -> 144 cycles -> 500 kHz */
	zassert_ok(pulse_calc_pwm(TIMER_HZ, 499000, 50, &t, &actual));
	zassert_equal(t.high + t.low, 144);
	zassert_equal(actual, 500000000ULL);

	/* 7 Hz has no exact divider, error must stay tiny */
	zassert_ok(pulse_calc_pwm(TIMER_HZ, 7, 50, &t, &actual));
	zassert_within(actual, 7000ULL, 1ULL);
}

ZTEST(pulse_calc, test_pwm_duty_limits)
{
	struct pulse_timing t;

	zassert_ok(pulse_calc_pwm(TIMER_HZ, 10000, 0, &t, NULL));
	zassert_equal(t.high, 0, "0 %% is constant low");

	zassert_ok(pulse_calc_pwm(TIMER_HZ, 10000, 100, &t, NULL));
	zassert_equal(t.low, 0, "100 %% is constant high");

	for (uint32_t f = 1; f <= 500000; f = f * 3 + 1) {
		for (uint32_t d = 0; d <= 100; d += 7) {
			zassert_ok(pulse_calc_pwm(TIMER_HZ, f, d, &t, NULL));
			zassert_true(t.prescaler >= 1 && t.prescaler <= PULSE_MAX_PRESCALER);
			zassert_true(pulse_single_period(&t), "f %u", f);
			zassert_true(t.high + t.low >= 1);
		}
	}

	zassert_equal(pulse_calc_pwm(TIMER_HZ, 0, 50, &t, NULL), -EINVAL);
	zassert_equal(pulse_calc_pwm(TIMER_HZ, 1000, 101, &t, NULL), -EINVAL);
	zassert_equal(pulse_calc_pwm(TIMER_HZ, TIMER_HZ, 50, &t, NULL), -EINVAL);
}

ZTEST_SUITE(pulse_calc, NULL, NULL, NULL, NULL, NULL);
