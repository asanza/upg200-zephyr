/*
 * Shell commands to load the stored sequence:
 *
 *   seq info                  what is stored and whether it can be played
 *   seq erase                 erase the sequence partition
 *   seq write <off> <base64>  write image bytes at a partition offset
 *   seq commit                verify the image and make it playable
 *
 * Each command ends with a line starting "ok" or "error <errno>", for
 * scripts (scripts/seqtool.py). The image format is in seq_image.h.
 * Uploading stops the output.
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include "pulse_engine.h"
#include "seq_image.h"
#include "seq_store.h"
#include "ui_format.h"

#include <errno.h>
#include <stdlib.h>
#include <string.h>
#include <zephyr/shell/shell.h>
#include <zephyr/sys/base64.h>

/* decoded bytes per write; the base64 form must fit the shell buffer */
#define WRITE_MAX 256
BUILD_ASSERT(WRITE_MAX * 4 / 3 + 32 < CONFIG_SHELL_CMD_BUFF_SIZE, "shell buffer too small");

static const char *err_text(int err)
{
	switch (err) {
	case -ENOENT:
		return "nothing stored";
	case -EINVAL:
		return "bad header or data";
	case -EFBIG:
		return "larger than the partition";
	case -EBADMSG:
		return "CRC mismatch";
	case -ERANGE:
		return "beyond what the hardware can play";
	case -EBUSY:
		return "being written, not committed";
	default:
		return "failed";
	}
}

static int result(const struct shell *sh, int err)
{
	if (err < 0) {
		shell_print(sh, "error %d %s", err, err_text(err));
		return err;
	}
	shell_print(sh, "ok");
	return 0;
}

static int cmd_info(const struct shell *sh, size_t argc, char **argv)
{
	struct seq_play play;
	char text[24];
	int err;
	const struct seq *s = seq_store_get(&err);

	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	shell_print(sh, "partition: %u bytes", (unsigned int)seq_store_size());
	if (s == NULL) {
		return result(sh, err);
	}

	if (s->type == SEQ_TYPE_PULSES) {
		shell_print(sh, "\"%s\": %u pulses, %u ns time base", s->name, s->n,
			    s->pulses.tick_ns);
	} else {
		shell_print(sh, "\"%s\": %u samples, %u bit, %u Hz", s->name, s->n,
			    s->table.bits, s->table.sample_hz);
	}

	err = seq_prepare(s, pulse_engine_timer_hz(), pulse_engine_sample_timer_hz(), 0, &play);
	if (err == 0) {
		if (play.type == SEQ_TYPE_TABLE) {
			ui_fmt_freq_mhz(text, sizeof(text), play.out_mhz);
		} else {
			ui_fmt_duration_ns(text, sizeof(text), play.pass_ns);
		}
		shell_print(sh, "plays as: %s", text);
	}
	return result(sh, err);
}

static int cmd_erase(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	return result(sh, seq_store_erase());
}

static int cmd_write(const struct shell *sh, size_t argc, char **argv)
{
	static uint8_t buf[WRITE_MAX + 3];
	char *end;
	unsigned long offset = strtoul(argv[1], &end, 0);
	size_t len;

	ARG_UNUSED(argc);

	if (*end != '\0' ||
	    base64_decode(buf, sizeof(buf), &len, argv[2], strlen(argv[2])) != 0 ||
	    len > WRITE_MAX) {
		return result(sh, -EINVAL);
	}

	return result(sh, seq_store_write(offset, buf, len));
}

static int cmd_commit(const struct shell *sh, size_t argc, char **argv)
{
	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	return result(sh, seq_store_commit());
}

SHELL_STATIC_SUBCMD_SET_CREATE(seq_cmds,
	SHELL_CMD_ARG(info, NULL, "Show the stored sequence", cmd_info, 1, 0),
	SHELL_CMD_ARG(erase, NULL, "Erase the stored sequence", cmd_erase, 1, 0),
	SHELL_CMD_ARG(write, NULL, "<offset> <base64>: write image bytes", cmd_write, 3, 0),
	SHELL_CMD_ARG(commit, NULL, "Verify the image and make it playable", cmd_commit, 1,
		      0),
	SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(seq, &seq_cmds, "Stored sequence", NULL);
