/*
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include <errno.h>
#include <zephyr/ztest.h>

#include <string.h>
#include <zephyr/sys/crc.h>

#include "seq.h"
#include "seq_catalog.h"
#include "seq_image.h"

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

/* An image as the host tool would build it. */
static uint32_t image_buf[64];

static size_t build_image(uint8_t type, uint8_t bits, uint32_t n, uint32_t param,
			  const char *name, const void *data, size_t data_size)
{
	struct seq_image_header *h = (struct seq_image_header *)image_buf;
	uint8_t *d = (uint8_t *)image_buf + SEQ_IMAGE_HEADER_SIZE;

	memset(image_buf, 0xFF, sizeof(image_buf)); /* erased flash */
	*h = (struct seq_image_header){
		.magic = SEQ_IMAGE_MAGIC,
		.version = SEQ_IMAGE_VERSION,
		.type = type,
		.bits = bits,
		.n = n,
		.param = param,
	};
	strncpy(h->name, name, sizeof(h->name));
	memcpy(d, data, data_size);
	h->crc = crc32_ieee((const uint8_t *)h, offsetof(struct seq_image_header, crc));
	h->crc = crc32_ieee_update(h->crc, d, data_size);

	return SEQ_IMAGE_HEADER_SIZE + data_size;
}

ZTEST(seq, test_image_pulses)
{
	static const struct pulse_pair list[] = {{100, 200}, {300, 400}};
	struct seq s;
	size_t size = build_image(SEQ_TYPE_PULSES, 0, 2, 10000, "burst", list, sizeof(list));

	zassert_ok(seq_image_parse(image_buf, sizeof(image_buf), &s));
	zassert_str_equal(s.name, "burst");
	zassert_equal(s.type, SEQ_TYPE_PULSES);
	zassert_equal(s.n, 2);
	zassert_equal(s.pulses.tick_ns, 10000);
	zassert_equal(s.pulses.list[1].low, 400);
	zassert_ok(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play));
	zassert_equal(play.pass_ns, 10000000);

	/* the image may end exactly at the end of the area */
	zassert_ok(seq_image_parse(image_buf, size, &s));
	zassert_equal(seq_image_parse(image_buf, size - 1, &s), -EFBIG);
}

ZTEST(seq, test_image_table)
{
	static const uint8_t samples[] = {0, 64, 128, 255};
	struct seq s;

	build_image(SEQ_TYPE_TABLE, 8, 4, 1000, "saw", samples, sizeof(samples));
	zassert_ok(seq_image_parse(image_buf, sizeof(image_buf), &s));
	zassert_equal(s.table.bits, 8);
	zassert_equal(s.table.sample_hz, 1000);
	zassert_mem_equal(s.table.samples, samples, sizeof(samples));
	zassert_ok(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play));
}

ZTEST(seq, test_image_errors)
{
	static const uint16_t samples[] = {1, 2};
	struct seq s;
	struct seq_image_header *h = (struct seq_image_header *)image_buf;

	/* erased flash */
	memset(image_buf, 0xFF, sizeof(image_buf));
	zassert_equal(seq_image_parse(image_buf, sizeof(image_buf), &s), -ENOENT);
	zassert_equal(seq_image_parse(image_buf, 8, &s), -EFBIG);

	/* any changed byte breaks the CRC */
	build_image(SEQ_TYPE_TABLE, 10, 2, 1000, "x", samples, sizeof(samples));
	((uint8_t *)image_buf)[SEQ_IMAGE_HEADER_SIZE + 1] ^= 1;
	zassert_equal(seq_image_parse(image_buf, sizeof(image_buf), &s), -EBADMSG);
	build_image(SEQ_TYPE_TABLE, 10, 2, 1000, "x", samples, sizeof(samples));
	h->param++;
	zassert_equal(seq_image_parse(image_buf, sizeof(image_buf), &s), -EBADMSG);

	/* unknown version or type, or data past the area */
	build_image(SEQ_TYPE_TABLE, 10, 2, 1000, "x", samples, sizeof(samples));
	h->version = 2;
	zassert_equal(seq_image_parse(image_buf, sizeof(image_buf), &s), -EINVAL);
	build_image(3, 10, 2, 1000, "x", samples, sizeof(samples));
	zassert_equal(seq_image_parse(image_buf, sizeof(image_buf), &s), -EINVAL);
	build_image(SEQ_TYPE_TABLE, 10, 1000, 1000, "x", samples, sizeof(samples));
	zassert_equal(seq_image_parse(image_buf, sizeof(image_buf), &s), -EFBIG);

	/* full 12 character name, and non-printable characters replaced */
	build_image(SEQ_TYPE_TABLE, 10, 2, 1000, "abcdefghijkl", samples, sizeof(samples));
	zassert_ok(seq_image_parse(image_buf, sizeof(image_buf), &s));
	zassert_str_equal(s.name, "abcdefghijkl");
	build_image(SEQ_TYPE_TABLE, 10, 2, 1000, "a\tb", samples, sizeof(samples));
	zassert_ok(seq_image_parse(image_buf, sizeof(image_buf), &s));
	zassert_str_equal(s.name, "a?b");
}

ZTEST(seq, test_image_make_roundtrip)
{
	/* every built-in serializes to an image that parses back the same */
	for (uint32_t i = 0; i < seq_catalog_count(); i++) {
		const struct seq *s = seq_catalog_get(i);
		struct seq_image_header h;
		struct seq back;
		size_t size;
		const void *data = seq_image_make(s, &h, &size);
		static uint8_t img[SEQ_IMAGE_HEADER_SIZE + 1024];

		zassert_not_null(data);
		zassert_true(size <= sizeof(img) - SEQ_IMAGE_HEADER_SIZE, "%s too big", s->name);
		memcpy(img, &h, sizeof(h));
		memcpy(img + SEQ_IMAGE_HEADER_SIZE, data, size);

		zassert_ok(seq_image_parse(img, SEQ_IMAGE_HEADER_SIZE + size, &back), "%s", s->name);
		zassert_str_equal(back.name, s->name);
		zassert_equal(back.type, s->type);
		zassert_equal(back.n, s->n);
		zassert_mem_equal(img + SEQ_IMAGE_HEADER_SIZE, data, size);
	}
}

ZTEST(seq, test_catalog_stored_first)
{
	static const struct seq mine = {.name = "mine"};
	uint32_t builtins = seq_catalog_count();
	const struct seq *first = seq_catalog_get(0);

	seq_catalog_set_stored(&mine);
	zassert_equal(seq_catalog_count(), builtins + 1);
	zassert_equal_ptr(seq_catalog_get(0), &mine);
	zassert_equal_ptr(seq_catalog_get(1), first);
	zassert_is_null(seq_catalog_get(builtins + 1));

	seq_catalog_set_stored(NULL);
	zassert_equal(seq_catalog_count(), builtins);
	zassert_equal_ptr(seq_catalog_get(0), first);
}

ZTEST(seq, test_bad_type)
{
	struct seq s = {.type = 7, .n = 1};

	zassert_equal(seq_prepare(&s, TIMER_HZ, TIMER_HZ, 0, &play), -EINVAL);
}

ZTEST_SUITE(seq, NULL, NULL, NULL, NULL, NULL);
