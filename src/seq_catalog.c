/*
 * The sequences SEQ mode can play: the one stored in flash, if any, then
 * the ones built into the firmware (engine tests and examples).
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include "seq_catalog.h"

#include <zephyr/kernel.h>
#include <zephyr/sys/util.h>

static K_MUTEX_DEFINE(catalog_lock);
static const struct seq *stored;
static uint32_t generation;

/* 50 Hz sine: 256 samples of 10 bit duty (70.3 kHz carrier) at 12.8 kHz,
 * 512 + 511 * sin(2 pi i / 256)
 */
static const uint16_t sine_256[256] = {
	512, 525, 537, 550, 562, 575, 587, 599, 612, 624, 636, 648,
	660, 672, 684, 696, 708, 719, 730, 742, 753, 764, 775, 785,
	796, 806, 816, 826, 836, 846, 855, 864, 873, 882, 891, 899,
	907, 915, 922, 930, 937, 944, 950, 957, 963, 968, 974, 979,
	984, 989, 993, 997, 1001, 1004, 1008, 1011, 1013, 1015, 1017, 1019,
	1021, 1022, 1022, 1023, 1023, 1023, 1022, 1022, 1021, 1019, 1017, 1015,
	1013, 1011, 1008, 1004, 1001, 997, 993, 989, 984, 979, 974, 968,
	963, 957, 950, 944, 937, 930, 922, 915, 907, 899, 891, 882,
	873, 864, 855, 846, 836, 826, 816, 806, 796, 785, 775, 764,
	753, 742, 730, 719, 708, 696, 684, 672, 660, 648, 636, 624,
	612, 599, 587, 575, 562, 550, 537, 525, 512, 499, 487, 474,
	462, 449, 437, 425, 412, 400, 388, 376, 364, 352, 340, 328,
	316, 305, 294, 282, 271, 260, 249, 239, 228, 218, 208, 198,
	188, 178, 169, 160, 151, 142, 133, 125, 117, 109, 102, 94,
	87, 80, 74, 67, 61, 56, 50, 45, 40, 35, 31, 27,
	23, 20, 16, 13, 11, 9, 7, 5, 3, 2, 2, 1,
	1, 1, 2, 2, 3, 5, 7, 9, 11, 13, 16, 20,
	23, 27, 31, 35, 40, 45, 50, 56, 61, 67, 74, 80,
	87, 94, 102, 109, 117, 125, 133, 142, 151, 160, 169, 178,
	188, 198, 208, 218, 228, 239, 249, 260, 271, 282, 294, 305,
	316, 328, 340, 352, 364, 376, 388, 400, 412, 425, 437, 449,
	462, 474, 487, 499,
};

/* Pulse widths doubling from 20 us to 640 us, 20 us apart, then a 1 ms gap.
 * 1 us time base.
 */
static const struct pulse_pair ramp[] = {
	{20, 20}, {40, 20}, {80, 20}, {160, 20}, {320, 20}, {640, 1000},
};

/* SOS in Morse code, 100 ms dot, 10 us time base. */
#define DOT  {10000, 10000}
#define DASH {30000, 10000}
#define LETTER_GAP(last) {last, 30000}
static const struct pulse_pair sos[] = {
	DOT, DOT, LETTER_GAP(10000),
	DASH, DASH, LETTER_GAP(30000),
	DOT, DOT, {10000, 70000}, /* word gap */
};

static const struct seq builtin[] = {
	{
		.name = "sine 50 Hz",
		.type = SEQ_TYPE_TABLE,
		.n = ARRAY_SIZE(sine_256),
		.table = {.bits = 10, .sample_hz = 12800, .samples = sine_256},
	},
	{
		.name = "ramp",
		.type = SEQ_TYPE_PULSES,
		.n = ARRAY_SIZE(ramp),
		.pulses = {.tick_ns = 1000, .list = ramp},
	},
	{
		.name = "SOS",
		.type = SEQ_TYPE_PULSES,
		.n = ARRAY_SIZE(sos),
		.pulses = {.tick_ns = 10000, .list = sos},
	},
};

void seq_catalog_lock(void)
{
	k_mutex_lock(&catalog_lock, K_FOREVER);
}

void seq_catalog_unlock(void)
{
	k_mutex_unlock(&catalog_lock);
}

void seq_catalog_set_stored(const struct seq *s)
{
	seq_catalog_lock();
	stored = s;
	generation++;
	seq_catalog_unlock();
}

uint32_t seq_catalog_generation(void)
{
	return generation;
}

uint32_t seq_catalog_count(void)
{
	return ARRAY_SIZE(builtin) + (stored != NULL ? 1 : 0);
}

const struct seq *seq_catalog_get(uint32_t index)
{
	if (stored != NULL) {
		if (index == 0) {
			return stored;
		}
		index--;
	}
	return index < ARRAY_SIZE(builtin) ? &builtin[index] : NULL;
}
