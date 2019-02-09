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

#ifndef __DAC_STM32F1_H__
#define __DAC_STM32F1_H__

#include <dac/dac.h>

#ifdef __cplusplus
extern "C" {
#endif

/* Mynewt HAL Port pin mapping */
#define DAC_CH1_PIN    4
#define DAC_CH2_PIN    5

struct stm32f1_dac_dev_cfg {
    uint8_t sac_chan_count;
    void *sac_chans;
    void *primarybuf;
    void *secondarybuf;
    int buflen;
    DAC_HandleTypeDef *sac_dac_handle;
};

int stm32f1_dac_dev_init(struct os_dev *, void *);

#ifdef __cplusplus
}
#endif

#endif /* __DAC_H__ */
