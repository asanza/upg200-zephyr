/*
 * Shell commands to load the stored sequence:
 *
 *   seq info                  what is stored and whether it can be played
 *   seq erase                 erase the sequence partition
 *   seq write <off> <base64>  write image bytes at a partition offset
 *   seq commit                verify the image and make it playable
 *   seq list                  ok [{"name":..,"type":..,"n":..,"stored":..},..]
 *   seq read <index> <off>    ok <image size> <base64 of up to 192 bytes>
 *
 * Each command ends with a line starting "ok" or "error <errno>", for
 * scripts (scripts/seqtool.py, the companion app). The image format is in
 * seq_image.h; seq read serves any catalog entry in that format, built-in
 * ones included. Uploading stops the output.
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include "pulse_engine.h"
#include "seq_catalog.h"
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
		return "out of range or beyond what the hardware can play";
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

/* "name" as a JSON string: printable ASCII, quotes and backslashes escaped */
static void print_json_name(const struct shell *sh, const char *name)
{
	shell_fprintf_normal(sh, "\"");
	for (const char *c = name; *c != '\0'; c++) {
		shell_fprintf_normal(sh, (*c == '"' || *c == '\\') ? "\\%c" : "%c", *c);
	}
	shell_fprintf_normal(sh, "\"");
}

static int cmd_list(const struct shell *sh, size_t argc, char **argv)
{
	int err;

	ARG_UNUSED(argc);
	ARG_UNUSED(argv);

	seq_catalog_lock();
	const struct seq *stored = seq_store_get(&err);

	shell_fprintf_normal(sh, "ok [");
	for (uint32_t i = 0; i < seq_catalog_count(); i++) {
		const struct seq *s = seq_catalog_get(i);

		shell_fprintf_normal(sh, "%s{\"name\":", i > 0 ? "," : "");
		print_json_name(sh, s->name);
		shell_fprintf_normal(sh, ",\"type\":%u,\"n\":%u,\"stored\":%s}", s->type, s->n,
				     s == stored ? "true" : "false");
	}
	shell_fprintf_normal(sh, "]\n");
	seq_catalog_unlock();

	return 0;
}

#define READ_MAX 192

static int cmd_read(const struct shell *sh, size_t argc, char **argv)
{
	/* header and CRC of the entry last read, the CRC covers all data */
	static struct {
		const struct seq *seq;
		uint32_t generation;
		struct seq_image_header h;
		const uint8_t *data;
		size_t size;
	} cache;
	static uint8_t chunk[READ_MAX];
	static char b64[READ_MAX * 4 / 3 + 4];
	char *end1, *end2;
	unsigned long index = strtoul(argv[1], &end1, 0);
	unsigned long offset = strtoul(argv[2], &end2, 0);
	size_t total, len, olen;
	int ret = 0;

	ARG_UNUSED(argc);

	if (*end1 != '\0' || *end2 != '\0') {
		return result(sh, -EINVAL);
	}

	seq_catalog_lock();

	const struct seq *s = seq_catalog_get(index);

	if (s == NULL) {
		ret = -ERANGE;
		goto out;
	}
	if (cache.seq != s || cache.generation != seq_catalog_generation()) {
		cache.data = seq_image_make(s, &cache.h, &cache.size);
		cache.seq = cache.data != NULL ? s : NULL;
		cache.generation = seq_catalog_generation();
		if (cache.data == NULL) {
			ret = -EINVAL;
			goto out;
		}
	}

	total = SEQ_IMAGE_HEADER_SIZE + cache.size;
	if (offset > total) {
		ret = -EINVAL;
		goto out;
	}
	len = MIN(total - offset, READ_MAX);

	/* the chunk may span the header and the data */
	for (size_t i = 0; i < len; i++) {
		size_t at = offset + i;

		chunk[i] = at < SEQ_IMAGE_HEADER_SIZE ? ((const uint8_t *)&cache.h)[at]
						      : cache.data[at - SEQ_IMAGE_HEADER_SIZE];
	}
	base64_encode(b64, sizeof(b64), &olen, chunk, len);
	shell_print(sh, "ok %u %s", (unsigned int)total, b64);

out:
	seq_catalog_unlock();
	return ret < 0 ? result(sh, ret) : 0;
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
	SHELL_CMD_ARG(list, NULL, "List the playable sequences (JSON)", cmd_list, 1, 0),
	SHELL_CMD_ARG(read, NULL, "<index> <offset>: read a sequence as image bytes", cmd_read,
		      3, 0),
	SHELL_SUBCMD_SET_END);

SHELL_CMD_REGISTER(seq, &seq_cmds, "Stored sequence", NULL);
