/*
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include "seq_image.h"

#include <errno.h>
#include <stddef.h>
#include <string.h>
#include <zephyr/sys/crc.h>
#include <zephyr/sys/util.h>

BUILD_ASSERT(sizeof(struct seq_image_header) == SEQ_IMAGE_HEADER_SIZE, "header layout");
BUILD_ASSERT(offsetof(struct seq_image_header, crc) == 28, "header layout");

uint64_t seq_image_data_size(const struct seq_image_header *h)
{
	switch (h->type) {
	case SEQ_TYPE_PULSES:
		return (uint64_t)h->n * sizeof(struct pulse_pair);
	case SEQ_TYPE_TABLE:
		return (uint64_t)h->n * (h->bits <= 8 ? 1 : 2);
	default:
		return 0;
	}
}

int seq_image_parse(const void *image, size_t size, struct seq *out)
{
	const struct seq_image_header *h = image;
	const uint8_t *data = (const uint8_t *)image + SEQ_IMAGE_HEADER_SIZE;
	uint64_t data_size;
	uint32_t crc;

	if (size < SEQ_IMAGE_HEADER_SIZE) {
		return -EFBIG;
	}
	if (h->magic != SEQ_IMAGE_MAGIC) {
		return -ENOENT;
	}
	if (h->version != SEQ_IMAGE_VERSION || h->n == 0 ||
	    (h->type != SEQ_TYPE_PULSES && h->type != SEQ_TYPE_TABLE)) {
		return -EINVAL;
	}

	data_size = seq_image_data_size(h);
	if (data_size > size - SEQ_IMAGE_HEADER_SIZE) {
		return -EFBIG;
	}

	crc = crc32_ieee((const uint8_t *)h, offsetof(struct seq_image_header, crc));
	crc = crc32_ieee_update(crc, data, (size_t)data_size);
	if (crc != h->crc) {
		return -EBADMSG;
	}

	memset(out, 0, sizeof(*out));
	/* only printable ASCII: the font has nothing else */
	for (size_t i = 0; i < SEQ_NAME_MAX && h->name[i] != '\0'; i++) {
		char c = h->name[i];

		out->name[i] = (c >= 0x20 && c <= 0x7E) ? c : '?';
	}

	out->type = h->type;
	out->n = h->n;
	if (h->type == SEQ_TYPE_PULSES) {
		out->pulses.tick_ns = h->param;
		out->pulses.list = (const struct pulse_pair *)data;
	} else {
		out->table.bits = h->bits;
		out->table.sample_hz = h->param;
		out->table.samples = data;
	}

	return 0;
}

const void *seq_image_make(const struct seq *s, struct seq_image_header *h, size_t *data_size)
{
	const void *data;

	memset(h, 0, sizeof(*h));
	h->magic = SEQ_IMAGE_MAGIC;
	h->version = SEQ_IMAGE_VERSION;
	h->type = s->type;
	h->n = s->n;
	strncpy(h->name, s->name, sizeof(h->name));

	if (s->type == SEQ_TYPE_PULSES) {
		h->param = s->pulses.tick_ns;
		data = s->pulses.list;
	} else if (s->type == SEQ_TYPE_TABLE) {
		h->bits = s->table.bits;
		h->param = s->table.sample_hz;
		data = s->table.samples;
	} else {
		return NULL;
	}

	*data_size = (size_t)seq_image_data_size(h);
	h->crc = crc32_ieee((const uint8_t *)h, offsetof(struct seq_image_header, crc));
	h->crc = crc32_ieee_update(h->crc, data, *data_size);

	return data;
}
