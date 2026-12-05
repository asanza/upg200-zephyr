/*
 * Stored sequence image: a 32 byte header followed by the data, all
 * little endian. The host builds the whole image (CRC included); the
 * device only checks it. Pure functions, tested on the host (tests/seq).
 *
 *   offset size
 *        0    4  magic "PSEQ"
 *        4    1  version (1)
 *        5    1  type: 1 pulse list, 2 modulation table
 *        6    1  table: carrier bits (6..16); pulses: 0
 *        7    1  reserved, 0
 *        8    4  n: pulses or samples
 *       12    4  pulses: time base in ns; table: sample rate in Hz
 *       16   12  name, printable ASCII, NUL padded
 *       28    4  CRC-32 (IEEE, as zlib) over bytes 0..27 and the data
 *       32       data: pulses as n x (uint32 high, uint32 low) ticks;
 *                table as n x uint8 (bits <= 8) or uint16 duty values
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SEQ_IMAGE_H
#define SEQ_IMAGE_H

#include <stddef.h>
#include <stdint.h>

#include "seq.h"

#ifdef __cplusplus
extern "C" {
#endif

#define SEQ_IMAGE_MAGIC   0x51455350U /* "PSEQ" */
#define SEQ_IMAGE_VERSION 1U

struct seq_image_header {
	uint32_t magic;
	uint8_t version;
	uint8_t type;
	uint8_t bits;
	uint8_t reserved;
	uint32_t n;
	uint32_t param;
	char name[SEQ_NAME_MAX];
	uint32_t crc;
};

#define SEQ_IMAGE_HEADER_SIZE 32U

/**
 * Check an image in memory and describe it as a sequence whose data points
 * into the image (so it must stay mapped).
 * @param size bytes available at @p image
 * @return 0; -ENOENT if there's no image (erased); -EINVAL for a bad or
 * unsupported header; -EFBIG if the data runs past @p size; -EBADMSG if
 * the CRC does not match.
 */
int seq_image_parse(const void *image, size_t size, struct seq *out);

/* Bytes of data after the header, 0 for an unknown type. */
uint64_t seq_image_data_size(const struct seq_image_header *h);

/**
 * Describe a sequence as an image (to read it back): fill the header, CRC
 * included, and return where its data is.
 * @return the data, or NULL for an unknown type.
 */
const void *seq_image_make(const struct seq *s, struct seq_image_header *h, size_t *data_size);

#ifdef __cplusplus
}
#endif

#endif /* SEQ_IMAGE_H */
