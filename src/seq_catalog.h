/*
 * The sequences SEQ mode can play.
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef SEQ_CATALOG_H
#define SEQ_CATALOG_H

#include <stdint.h>

#include "seq.h"

#ifdef __cplusplus
extern "C" {
#endif

uint32_t seq_catalog_count(void);

/* NULL for an index out of range. */
const struct seq *seq_catalog_get(uint32_t index);

#ifdef __cplusplus
}
#endif

#endif /* SEQ_CATALOG_H */
