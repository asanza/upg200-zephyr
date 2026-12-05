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

/*
 * The stored sequence (NULL: none) becomes entry 0, ahead of the built-in
 * ones. Its data must stay valid until it is replaced.
 */
void seq_catalog_set_stored(const struct seq *s);

uint32_t seq_catalog_count(void);

/* Changes whenever the stored sequence is set or removed. */
uint32_t seq_catalog_generation(void);

/* NULL for an index out of range. */
const struct seq *seq_catalog_get(uint32_t index);

/*
 * Hold while using a sequence from the catalog, so the stored one can't
 * be removed (and its flash erased) under the user. Recursive.
 */
void seq_catalog_lock(void);
void seq_catalog_unlock(void);

#ifdef __cplusplus
}
#endif

#endif /* SEQ_CATALOG_H */
