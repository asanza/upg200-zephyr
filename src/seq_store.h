/*
 * The sequence stored in the "sequence" flash partition.
 *
 * Changing the partition first takes the stored sequence out of the
 * catalog and stops the output, so nothing plays from flash while it is
 * erased or written. The main loop gets SEQ_CATALOG_CHANGED to re-apply the
 * settings. A new image only becomes playable after seq_store_commit()
 * has verified it.
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SEQ_STORE_H
#define SEQ_STORE_H

#include <stddef.h>
#include <stdint.h>

#include "seq.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Open the partition and publish a valid stored sequence. */
int seq_store_init(void);

/* Partition size: the largest image. */
size_t seq_store_size(void);

/* Erase the whole partition. */
int seq_store_erase(void);

/* Write image bytes; offset and len must be even (16 bit flash writes). */
int seq_store_write(uint32_t offset, const void *data, size_t len);

/*
 * Check the image in the partition and publish it as the stored sequence.
 * @return 0 or a seq_image_parse() error.
 */
int seq_store_commit(void);

/*
 * The stored sequence, or NULL with @p err set to why there is none
 * (see seq_image_parse(); -EBUSY while being changed).
 */
const struct seq *seq_store_get(int *err);

#ifdef __cplusplus
}
#endif

#endif /* SEQ_STORE_H */
