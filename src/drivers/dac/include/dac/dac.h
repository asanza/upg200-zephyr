/*
 * File: dac.h
 * 
 * Copyright (c) 2019 Diego Asanza <f.asanza@gmail.com>
 * 
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef __DAC_H__
#define __DAC_H__

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void dac_init( uint32_t val );
void dac_set_value_mv( uint32_t val );
uint32_t dac_get_value_mv( void );

#ifdef __cplusplus
}
#endif

#endif /* __ADC_H__ */
