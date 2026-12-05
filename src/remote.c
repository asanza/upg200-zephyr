/*
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include "remote.h"

#include "board.h"
#include "pulsehw.h"
#include "seq_catalog.h"

#include <errno.h>

/* one request at a time */
static K_MUTEX_DEFINE(call_lock);
static K_SEM_DEFINE(done, 0, 1);

static struct {
	enum remote_op op;
	enum remote_key key;
	uint32_t value;
	struct remote_status *status;
	int result;
	bool pending;
} req;

int remote_call(enum remote_op op, enum remote_key key, uint32_t value,
		struct remote_status *status, k_timeout_t timeout)
{
	int ret;

	k_mutex_lock(&call_lock, K_FOREVER);

	k_sem_reset(&done);
	req.op = op;
	req.key = key;
	req.value = value;
	req.status = status;
	req.pending = true;
	board_post_event(REMOTE_REQUEST);

	ret = k_sem_take(&done, timeout);
	if (ret == 0) {
		ret = req.result;
	} else {
		/* too late: the main loop must not touch status any more */
		unsigned int key_irq = irq_lock();

		req.pending = false;
		irq_unlock(key_irq);
		ret = -EAGAIN;
	}

	k_mutex_unlock(&call_lock);
	return ret;
}

static void fill_status(const struct system_state *state, struct remote_status *st)
{
	int err;
	const struct seq_play *play = pulsehw_seq_play(&err);

	*st = (struct remote_status){
		.mode = state->get_mode(),
		.running = pulsehw_running(),
		.armed = state->get_armed(),
		.inverted = state->get_inverted(),
		.on = state->get_pulse_time(),
		.off = state->get_pause_time(),
		.count = state->get_count(),
		.freq = state->get_frequency(),
		.duty = state->get_duty(),
		.level_mv = state->get_level(),
		.seq = state->get_sequence(),
		.repeat = state->get_repeat(),
		.catalog = seq_catalog_generation(),
		.pwm_actual_mhz = pulsehw_pwm_actual_mhz(),
		.seq_err = err,
		.seq_type = play->type,
		.seq_pass_ns = play->pass_ns,
		.seq_out_mhz = play->out_mhz,
	};
}

void remote_handle(const struct system_state *state)
{
	enum state_action action = ACTION_NONE;
	int ret = 0;

	if (!req.pending) {
		return;
	}

	switch (req.op) {
	case REMOTE_OP_SET:
		ret = state->remote_set(req.key, req.value, &action);
		if (ret == 0) {
			if (action == ACTION_STOP) {
				pulsehw_stop();
			}
			pulsehw_apply(state);
		}
		break;
	case REMOTE_OP_START:
		ret = pulsehw_running() ? 0 : pulsehw_start();
		break;
	case REMOTE_OP_STOP:
		pulsehw_stop();
		break;
	case REMOTE_OP_GET:
	default:
		break;
	}

	unsigned int key = irq_lock();

	if (req.pending) {
		fill_status(state, req.status);
		req.result = ret;
		req.pending = false;
		k_sem_give(&done);
	}
	irq_unlock(key);
}
