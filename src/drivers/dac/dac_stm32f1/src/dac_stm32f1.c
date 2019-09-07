/*
 * File: dac_stm32f1.c
 * 
 * Copyright (c) 2019 Diego Asanza <f.asanza@gmail.com>
 * 
 * SPDX-License-Identifier: Apache-2.0
 */

#include <assert.h>
#include "dac/dac.h"
#include "stm32f1xx_hal.h"
#include "stm32f1xx_hal_dac.h"

#define STM32F1_IS_DMA_DAC_CHANNEL(CHANNEL) ((CHANNEL) <= DMA_CHANNEL_2)

