/*
 * Copyright (c) 2019 Diego Asanza
 * 
 * SPDX-License-Identifier: Apache License 2.0
 * 
 * Created Date: Sunday February 10th 2019
 * Author: diego
 */

#ifndef ENC_DRV_H
#define ENC_DRV_H
#ifdef __cplusplus
extern "C"{
#endif

#include <stdint.h>

enum enc_state {
  ENC_STOP = 0,
  ENC_LEFT,
  ENC_LEFT_FAST,
  ENC_RIGHT,
  ENC_RIGHT_FAST
};

enum enc_state enc_state_update (uint32_t sa, uint32_t sb);

#ifdef __cplusplus
}
#endif

#endif /* ENC_DRV_H */
