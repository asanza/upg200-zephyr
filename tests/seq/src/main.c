/*
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <zephyr/ztest.h>

#include "seq.h"
#include "seq_catalog.h"

#define TIMER_HZ 72000000U

static struct seq_play play;

static struct seq pulses(const struct pulse_pair *list, uint32_t n, uint32_t tick_ns)
{
	return (struct seq){
		.type = SEQ_TYPE_PULSES,
		.n = n,
		.pulses = {.tick_ns = tick_ns, .list = list},
	};
}

static struct seq table(const void *samples, uint32_t n, uint8_t bits, uint32_t hz)
{
	return (struct seq){
		.type = SEQ_TYPE_TABLE,
		.n = n,
		.table = {.bits = bits, .sample_hz = hz, .samples = samples},
	};
}

ZTEST(seq, test_builtins_play)
{
	zassert_true(seq_catalog_count() >= 1);
	zassert_is_null(seq_catalog_get(seq_catalog_count()));

	for (uint32_t i = 0; i < seq_catalog_count(); i++) {
		const struct seq *s = seq_catalog_get(i);

		zassert_ok(seq_prepare(s, TIMER_HZ, TIMER_HZ, 0, &play), "%s", s->name);
		zassert_ok(seq_prepare(s, TIMER_HZ, TIMER_HZ, 3, &play), "%s", s->name);
	}
}

ZTEST(seq, test_builtin_sine)
{
	const struct seq *s = seq_catalog_get(0);

	zassert_ok(seq_prepare(s, TIMER_HZ, TIMER_HZ, 2, &play));
	zassert_equal(play.type, SEQ_TYPE_TABLE);
	zassert_equal(play.carrier_mhz, 70312500, "72 MHz / 1024");
	zassert_equal(play.sample_mhz, 12800000);
	zassert_equal(play.out_mhz, 50000, "50 Hz");
	zassert_equal(play.pass_ns, 20000000);
	zassert_equal(play.table.sample_size, 2);
	zassert_equal((uint64_t)play.table.sample_prescaler * play.table.sample_period, 5625);
	zassert_equal(play.table.count, 2);
}

ZTEST(seq, test_builtin_pulses)
{
	zassert_ok(seq_prepare(seq_catalog_get(1), TIMER_HZ, TIMER_HZ, 0, &play));
	zassert_equal(play.timing.prescaler, 72, "1 us time base");
	zassert_equal(play.pass_ns, 2360000);
	zassert_not_null(play.timing.list);

	zassert_ok(seq_prepare(seq_catalog_get(2), TIMER_HZ, TIMER_HZ, 1, &play));
	zassert_equal(play.timing.prescaler, 720, "10 us time base");
	zassert_equal(play.pass_ns, 3400000000ULL, "SOS takes 3.4 s");
	zassert_equal(play.timing.count, 1);
}

ZTEST(seq, test_pulses_limits)
{
	static const struct pulse_pair fast[] = {{1, 1}, {1, 1}};
	static const struct pulse_pair empty[] = {{5, 5}, {0, 0}};
	static const struct pulse_pair too_long[] = {{100000001, 1}};
	static const struct pulse_pair one[] = {{1, 1}};
	struct seq s;

	/* time base not a whole number of 72 MHz clocks */
	s = pulses(one, 1, 7);
	zassert_equal(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play), -ERANGE);

	/* 2 us periods are too short to stream */
	s = pulses(fast, 2, 1000);
	zassert_equal(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play), -ERANGE);

	/* one continuous pulse needs no streaming: fine at any speed */
	s = pulses(one, 1, 1000);
	zassert_ok(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play));
	zassert_is_null(play.timing.list, "played like pulse mode");
	zassert_equal(play.timing.high, 1);
	/* but counted it streams */
	zassert_equal(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 5, &play), -ERANGE);

	s = pulses(empty, 2, 10000);
	zassert_equal(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play), -EINVAL);

	/* 100.000001 s phase */
	s = pulses(too_long, 1, 1000);
	zassert_equal(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play), -ERANGE);

	s = pulses(NULL, 1, 1000);
	zassert_equal(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play), -EINVAL);
}

ZTEST(seq, test_table_limits)
{
	static const uint8_t bytes[] = {0, 128, 255, 64};
	static const uint16_t words[] = {0, 1024, 1025};
	static const uint16_t aligned[] = {0, 1, 2};
	struct seq s;

	/* 8 bit: one byte per sample, 281.25 kHz carrier */
	s = table(bytes, 4, 8, 1000);
	zassert_ok(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play));
	zassert_equal(play.table.sample_size, 1);
	zassert_equal(play.carrier_mhz, 281250000);
	zassert_equal(play.out_mhz, 250000, "1 kHz / 4 samples");

	/* sample rate above the carrier */
	s = table(bytes, 4, 8, 281251);
	zassert_equal(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play), -ERANGE);
	s = table(bytes, 4, 8, 281250);
	zassert_ok(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play));

	/* duty above the carrier period (1024 is 100 %, 1025 is not) */
	s = table(words, 2, 10, 1000);
	zassert_ok(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play));
	s = table(words, 3, 10, 1000);
	zassert_equal(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play), -EINVAL);

	/* DMA needs halfword aligned 16 bit samples */
	s = table((const uint8_t *)aligned + 1, 2, 10, 1000);
	zassert_equal(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play), -EINVAL);

	s = table(bytes, 4, PULSE_TABLE_MIN_BITS - 1, 1000);
	zassert_equal(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play), -EINVAL);
	s = table(bytes, 4, PULSE_TABLE_MAX_BITS + 1, 1000);
	zassert_equal(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play), -EINVAL);
	s = table(bytes, 0, 8, 1000);
	zassert_equal(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play), -EINVAL);
	s = table(bytes, 4, 8, 0);
	zassert_equal(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play), -ERANGE);
}

ZTEST(seq, test_bad_type)
{
	struct seq s = {.type = 7, .n = 1};

	zassert_equal(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play), -EINVAL);
}

ZTEST_SUITE(seq, NULL, NULL, NULL, NULL, NULL);
