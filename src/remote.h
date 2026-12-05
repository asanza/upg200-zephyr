/*
 * Remote control: requests from other threads (the shell) run in the main
 * loop, which owns the settings and the output, like a front panel event.
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef REMOTE_H
#define REMOTE_H

#include <stdbool.h>
#include <stdint.h>

#include <zephyr/kernel.h>

#include "statemgr.h"
#include "sysdefs.h"

#ifdef __cplusplus
extern "C" {
#endif

enum remote_op {
	REMOTE_OP_GET,
	REMOTE_OP_SET,
	REMOTE_OP_START,
	REMOTE_OP_STOP,
};

/* Settings and output state, units as in enum remote_key. */
struct remote_status {
	enum mode mode;
	bool running;
	bool armed;
	bool inverted;
	uint32_t on;
	uint32_t off;
	uint32_t count;
	uint32_t freq;
	uint32_t duty;
	uint32_t level_mv;
	uint32_t seq;
	uint32_t repeat;
	uint32_t catalog; /* changes when the sequence list changes */
	uint64_t pwm_actual_mhz;
	/* the selected sequence as prepared for SEQ mode */
	int seq_err;
	uint32_t seq_type;
	uint64_t seq_pass_ns;
	uint64_t seq_out_mhz;
};

/**
 * Run a request in the main loop and wait for it; every op fills
 * @p status with the state after it.
 * @return 0, -EINVAL for a bad set, an error from starting the output, or
 * -EAGAIN if the main loop did not answer within @p timeout.
 */
int remote_call(enum remote_op op, enum remote_key key, uint32_t value,
		struct remote_status *status, k_timeout_t timeout);

/* Main loop: run the pending request (on REMOTE_REQUEST). */
void remote_handle(const struct system_state *state);

#ifdef __cplusplus
}
#endif

#endif /* REMOTE_H */
