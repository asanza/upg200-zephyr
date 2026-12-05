/*
 * Pulse output engine: drives the output pin from a hardware timer so all
 * edges are timed by the timer, not by software.
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef PULSE_ENGINE_H
#define PULSE_ENGINE_H

#include <stdbool.h>
#include <stdint.h>

#include "pulse_calc.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Called on start and when the output stops (may be from an ISR). */
typedef void (*pulse_engine_state_cb_t)(bool running);

int pulse_engine_init(pulse_engine_state_cb_t cb);

/* Timer input clock, needed to compute a pulse_timing. */
uint32_t pulse_engine_timer_hz(void);

/* Input clock of the modulation table sample timer. */
uint32_t pulse_engine_sample_timer_hz(void);

/*
 * Set the waveform. While running, a continuous single period waveform
 * (PWM) is switched over glitch free at the next period boundary; anything
 * else takes effect on the next start.
 */
void pulse_engine_set_timing(const struct pulse_timing *t);

/*
 * Play a modulation table on the next start, instead of the waveform set
 * with pulse_engine_set_timing(). The samples must stay valid while
 * playing. Whichever of the two was set last is played.
 */
void pulse_engine_set_table(const struct pulse_table *tab);

/* Swap the output levels: idle high, pulses low. */
void pulse_engine_set_inverted(bool inverted);

/* While armed and idle, the trigger input starts the output. */
void pulse_engine_set_armed(bool armed);

int pulse_engine_start(void);
void pulse_engine_stop(void);
bool pulse_engine_running(void);

#ifdef __cplusplus
}
#endif

#endif /* PULSE_ENGINE_H */
