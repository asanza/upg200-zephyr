/*
 * Custom sequences: a list of pulses, or a PWM modulation table. Turns a
 * sequence into what the pulse engine plays, after checking that the
 * hardware can play it. No hardware access, unit tested on the host
 * (tests/seq).
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SEQ_H
#define SEQ_H

#include <stdint.h>

#include "pulse_calc.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SEQ_NAME_MAX 12

/*
 * Shortest timer period while streaming: the update ISR has this long to
 * load the next period. Initial estimate, to be confirmed on the scope.
 */
#define SEQ_MIN_PERIOD_NS 20000U

/* Longest single high or low phase, as in pulse mode: 100 s */
#define SEQ_MAX_PHASE_NS 100000000000ULL

enum seq_type {
	SEQ_TYPE_PULSES = 1,
	SEQ_TYPE_TABLE = 2,
};

struct seq {
	char name[SEQ_NAME_MAX + 1];
	enum seq_type type;
	uint32_t n; /* pulses or samples */
	union {
		struct {
			uint32_t tick_ns; /* time base, a whole number of timer clocks */
			const struct pulse_pair *list;
		} pulses;
		struct {
			uint8_t bits; /* carrier: timer clock / 2^bits */
			uint32_t sample_hz;
			const void *samples; /* uint8_t for bits <= 8, else uint16_t */
		} table;
	};
};

/* A sequence ready to play. */
struct seq_play {
	enum seq_type type;
	struct pulse_timing timing; /* SEQ_TYPE_PULSES */
	struct pulse_table table;   /* SEQ_TYPE_TABLE */
	uint64_t pass_ns;           /* one pass over the sequence */
	uint64_t carrier_mhz;       /* table: PWM carrier */
	uint64_t sample_mhz;        /* table: actual sample rate */
	uint64_t out_mhz;           /* table: sample rate / samples */
};

/**
 * Check a sequence and work out how to play it `count` times (0 = loop).
 * @param timer_hz clock of the output timer
 * @param sample_timer_hz clock of the table sample timer
 * @return 0, -EINVAL for a malformed sequence, -ERANGE if it is valid but
 * beyond what the hardware can play (period too short, sample rate above
 * the carrier, times out of range).
 */
int seq_prepare(const struct seq *s, uint32_t timer_hz, uint32_t sample_timer_hz,
		uint32_t count, struct seq_play *out);

#ifdef __cplusplus
}
#endif

#endif /* SEQ_H */
