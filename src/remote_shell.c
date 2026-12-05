/*
 * Shell commands for remote control (the companion app):
 *
 *   dev get                 settings and output state
 *   dev set <key> <value>   change a setting, as from the front panel
 *   dev start | dev stop    the output
 *   dev echo <0|1>          shell echo; off for scripts, halves the traffic
 *
 * Every command answers "ok {json}" with the state after it, or
 * "error <errno> <text>". JSON keys and units:
 *
 *   mode      0 pulse, 1 pwm, 2 seq        running, armed, inverted  bool
 *   on, off   10 us units                  count  pulses per start, 0 = cont.
 *   freq      Hz                           duty   percent
 *   level     mV                           seq    catalog index (seq list)
 *   repeat    sequence passes, 0 = loop    pwm_actual_mhz  PWM as produced
 *   seq_err   0 or why the selected sequence can't play (-ERANGE: too fast)
 *   seq_type, seq_pass_ns, seq_out_mhz     the selected sequence as prepared
 *   catalog   changes when the sequence list does (re-read seq list)
 *
 * Keys for dev set: mode arm inv on off count freq duty level seq repeat.
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include "remote.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/util.h>

#define TIMEOUT K_SECONDS(1)

static const struct {
	const char *name;
	enum remote_key key;
} keys[] = {
	{"mode", REMOTE_MODE}, {"arm", REMOTE_ARM},       {"inv", REMOTE_INVERT},
	{"on", REMOTE_ON},     {"off", REMOTE_OFF},       {"count", REMOTE_COUNT},
	{"freq", REMOTE_FREQ}, {"duty", REMOTE_DUTY},     {"level", REMOTE_LEVEL},
	{"seq", REMOTE_SEQ},   {"repeat", REMOTE_REPEAT},
};

static const char *b(bool v)
{
	return v ? "true" : "false";
}

static int answer(const struct shell *sh, int err, const struct remote_status *st)
{
	if (err < 0) {
		shell_print(sh, "error %d %s", err,
			    err == -EINVAL   ? "bad key or value"
			    : err == -EAGAIN ? "device busy"
					     : "can't start");
		return err;
	}

	shell_print(sh,
		    "ok {\"mode\":%d,\"running\":%s,\"armed\":%s,\"inverted\":%s,"
		    "\"on\":%u,\"off\":%u,\"count\":%u,\"freq\":%u,\"duty\":%u,"
		    "\"level\":%u,\"seq\":%u,\"repeat\":%u,\"catalog\":%u,\"pwm_actual_mhz\":%llu,"
		    "\"seq_err\":%d,\"seq_type\":%u,\"seq_pass_ns\":%llu,\"seq_out_mhz\":%llu}",
		    st->mode, b(st->running), b(st->armed), b(st->inverted), st->on, st->off,
		    st->count, st->freq, st->duty, st->level_mv, st->seq, st->repeat, st->catalog,
		    (unsigned long long)st->pwm_actual_mhz, st->seq_err, st->seq_type,
		    (unsigned long long)st->seq_pass_ns, (unsigned long long)st->seq_out_mhz);
	return 0;
}

static int run(const struct shell *sh, enum remote_op op, enum remote_key key, uint32_t value)
{
	struct remote_status st;
	int err = remote_call(op, key, value, &st, TIMEOUT);

	return answer(sh, err, &st);
}

static int cmd_get(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	return run(sh, REMOTE_OP_GET, 0, 0);
}

static int cmd_set(const struct shell *sh, size_t argc, char **argv)
{
	char *end;
	unsigned long value = strtoul(argv[2], &end, 0);

	ARG_UNUSED(argc);

	if (*end == '\0' && value <= UINT32_MAX) {
		for (size_t i = 0; i < ARRAY_SIZE(keys); i++) {
			if (strcmp(argv[1], keys[i].name) == 0) {
				return run(sh, REMOTE_OP_SET, keys[i].key, value);
			}
		}
	}
	return answer(sh, -EINVAL, NULL);
}

static int cmd_start(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	return run(sh, REMOTE_OP_START, 0, 0);
}

static int cmd_stop(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	return run(sh, REMOTE_OP_STOP, 0, 0);
}

static int cmd_echo(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);

	if (strcmp(argv[1], "0") != 0 && strcmp(argv[1], "1") != 0) {
		return answer(sh, -EINVAL, NULL);
	}
	shell_echo_set(sh, argv[1][0] == '1');
	return run(sh, REMOTE_OP_GET, 0, 0);
}

SHELL_STATIC_SUBCMD_SET_CREATE(dev_cmds,
	SHELL_CMD_ARG(get, NULL, "Settings and output state (JSON)", cmd_get, 1, 0),
	SHELL_CMD_ARG(set, NULL, "<key> <value>: change a setting", cmd_set, 3, 0),
	SHELL_CMD_ARG(start, NULL, "Start the output", cmd_start, 1, 0),
	SHELL_CMD_ARG(stop, NULL, "Stop the output", cmd_stop, 1, 0),
	SHELL_CMD_ARG(echo, NULL, "<0|1>: shell echo", cmd_echo, 2, 0),
	SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(dev, &dev_cmds, "Remote control", NULL);
