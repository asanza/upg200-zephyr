/*
 * Licensed to the Apache Software Foundation (ASF) under one
 * or more contributor license agreements.  See the NOTICE file
 * distributed with this work for additional information
 * regarding copyright ownership.  The ASF licenses this file
 * to you under the Apache License, Version 2.0 (the
 * "License"); you may not use this file except in compliance
 * with the License.  You may obtain a copy of the License at
 *
 *  http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing,
 * software distributed under the License is distributed on an
 * "AS IS" BASIS, WITHOUT WARRANTIES OR CONDITIONS OF ANY
 * KIND, either express or implied.  See the License for the
 * specific language governing permissions and limitations
 * under the License.
 */

#ifndef __DAC_H__
#define __DAC_H__

#include "os/mynewt.h"

#ifdef __cplusplus
extern "C" {
#endif

struct dac_dev;

typedef int (*dac_write_channel_func_t)(struct dac_dev*, uint8_t, int);
typedef int (*dac_configure_channel_func_t)(struct dac_dev *dev, uint8_t,
        void *);
typedef int (*dac_buf_set_func_t)(struct dac_dev *, void *, void *, int);
typedef int (*dac_buf_release_func_t)(struct dac_dev *, void *, int);
typedef int (*dac_buf_size_func_t)(struct dac_dev *, int, int);
typedef int (*dac_buf_write_func_t)(struct dac_dev *, void *, int, int, int);

struct dac_driver_funcs {
    dac_configure_channel_func_t af_configure_channel;
    dac_write_channel_func_t af_write_channel;
    dac_buf_set_func_t af_set_buffer;
    dac_buf_release_func_t af_release_buffer;
    dac_buf_size_func_t af_size_buffer;
    dac_buf_write_func_t af_write_buffer;
};

struct dac_chan_config {
    uint16_t c_refmv;
    uint8_t c_res;
    uint8_t c_configured;
    uint8_t c_cnum;
};

struct dac_dev {
    struct os_dev dev;
    struct os_mutex lock;
    struct dac_driver_funcs funcs;
    struct dac_chan_config* chans;
    int chan_count;
};

int dac_chan_config(struct dac_dev* , uint8_t, void *);
int dac_chan_write(struct dac_dev*, uint8_t, int);

static inline int
dac_write_channel(struct dac_dev *dev, uint8_t ch, int value) {
    return dev->funcs.af_write_channel(dev, ch, value);
}

static inline int
dac_buf_set(struct dac_dev* dev, void* buf1, void* buf2, int buf_len) {
    return dev->funcs.af_set_buffer(dev, buf1, buf2, buf_len);
}

static inline int
dac_buf_release(struct dac_dev* dev, void* buf, int buf_len) {
    return dev->funcs.af_release_buffer(dev, buf, buf_len);
}

static inline int
dac_buf_write(struct dac_dev* dev, void* buf, int buf_len, int entry,
    int value)
{
    return (dev->funcs.af_write_buffer(dev, buf, buf_len, entry, value));
}

static inline int
dac_buf_size(struct dac_dev* dev, int chans, int samples) {
    return(dev->funcs.af_size_buffer(dev, chans, samples));
}

static inline int
dac_mv_value(struct dac_dev* dev, uint8_t cnum, int mv) {
    int res;
    int refmv;
    int ret;

    refmv = dev->chans[cnum].c_refmv;
    res = dev->chans[cnum].c_res;

    ret = mv * (1 << res);
    ret /= refmv;

    return ret;
}

#ifdef __cplusplus
}
#endif

#endif /* __ADC_H__ */
