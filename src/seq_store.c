/*
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#include "seq_store.h"

#include "board.h"
#include "pulse_engine.h"
#include "seq_catalog.h"
#include "seq_image.h"

#include <errno.h>
#include <zephyr/kernel.h>
#include <zephyr/logging/log.h>
#include <zephyr/storage/flash_map.h>

LOG_MODULE_REGISTER(seq_store, LOG_LEVEL_INF);

#define PART sequence_partition

/* the engine and DMA read the data in place */
static const uint8_t *const image = (const uint8_t *)PARTITION_ADDRESS(PART);

static const struct flash_area *fa;
static struct seq stored;
static int stored_err = -ENOENT;
static bool published;

/* Take the stored sequence out of use before its flash changes. */
static void detach(void)
{
	static const struct pulse_timing nothing;

	seq_catalog_lock();
	seq_catalog_set_stored(NULL);
	stored_err = -EBUSY;

	/* a running or prepared program may point into the partition */
	pulse_engine_stop();
	pulse_engine_set_timing(&nothing);
	seq_catalog_unlock();

	if (published) {
		published = false;
		board_post_event(SEQ_CATALOG_CHANGED);
	}
}

static int verify_and_publish(void)
{
	int ret = seq_image_parse(image, fa->fa_size, &stored);

	stored_err = ret;
	if (ret == 0) {
		seq_catalog_set_stored(&stored);
		published = true;
		board_post_event(SEQ_CATALOG_CHANGED);
	}
	return ret;
}

int seq_store_init(void)
{
	int ret = flash_area_open(PARTITION_ID(PART), &fa);

	if (ret < 0) {
		LOG_ERR("can't open the sequence partition (%d)", ret);
		return ret;
	}

	ret = verify_and_publish();
	if (ret == 0) {
		LOG_INF("stored sequence \"%s\"", stored.name);
	} else if (ret != -ENOENT) {
		LOG_WRN("stored sequence is not valid (%d)", ret);
	}
	return 0;
}

size_t seq_store_size(void)
{
	return fa != NULL ? fa->fa_size : 0;
}

int seq_store_erase(void)
{
	if (fa == NULL) {
		return -ENODEV;
	}

	detach();
	return flash_area_erase(fa, 0, fa->fa_size);
}

int seq_store_write(uint32_t offset, const void *data, size_t len)
{
	if (fa == NULL) {
		return -ENODEV;
	}
	if ((offset | len) & 1U || offset > fa->fa_size || len > fa->fa_size - offset) {
		return -EINVAL;
	}

	detach();
	return flash_area_write(fa, offset, data, len);
}

int seq_store_commit(void)
{
	if (fa == NULL) {
		return -ENODEV;
	}

	detach();
	return verify_and_publish();
}

const struct seq *seq_store_get(int *err)
{
	*err = stored_err;
	return stored_err == 0 ? &stored : NULL;
}
