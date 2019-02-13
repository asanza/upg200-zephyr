/*
 * Copyright (c) 2019 Diego Asanza
 * 
 * SPDX-License-Identifier: Apache License 2.0
 * 
 * Created Date: Sunday February 10th 2019
 * Author: diego
 */

#include <encoder/encoder.h>
#include <assert.h>


typedef enum enc_state (*enc_state_handler)(enum enc_state st, uint32_t sa, uint32_t sb);

static enum enc_state do_enc_stop_state(enum enc_state st, uint32_t sa, uint32_t sb);
static enum enc_state do_enc_left_state(enum enc_state st, uint32_t sa, uint32_t sb);
static enum enc_state do_enc_left_fast_state(enum enc_state st, uint32_t sa, uint32_t sb);
static enum enc_state do_enc_right_state(enum enc_state st, uint32_t sa, uint32_t sb);
static enum enc_state do_enc_right_fast_state(enum enc_state st, uint32_t sa, uint32_t sb);

static enc_state_handler enc_state_table[] = {
  do_enc_stop_state,
  do_enc_left_state,
  do_enc_left_fast_state,
  do_enc_right_state,
  do_enc_right_fast_state,
};


enum enc_state enc_state_update (uint32_t sa, uint32_t sb) {
  static enum enc_state actual_state = ENC_STOP;
  actual_state = enc_state_table[actual_state](actual_state, sa, sb);
  return actual_state;
}

static enum enc_state do_enc_stop_state(enum enc_state st, uint32_t sa, uint32_t sb)
{
  assert(st == ENC_LEFT || st == ENC_RIGHT);
  if(sa == 1 && sb == 0) {
    return ENC_LEFT;
  }
  if (sa == 0 && sb == 1) {
    return ENC_RIGHT;
  }
  return ENC_STOP;
}

static enum enc_state do_enc_left_state(enum enc_state st, uint32_t sa, uint32_t sb)
{
  assert(st == ENC_STOP);
  if(sa == 0 && sb == 0) {
    return ENC_LEFT_FAST;
  }
  if(sa == 1 && sb == 1) {
    return ENC_STOP;
  }
  return ENC_LEFT;
}
static enum enc_state do_enc_left_fast_state(enum enc_state st, uint32_t sa, uint32_t sb)
{
  assert(st == ENC_LEFT);
  if(sa == 1 && sb == 0){
    return ENC_LEFT;
  }
  return ENC_LEFT_FAST;
}
static enum enc_state do_enc_right_state(enum enc_state st, uint32_t sa, uint32_t sb)
{
  assert(st == ENC_STOP);
  if(sa == 0 && sb == 0){
    return ENC_RIGHT_FAST;
  }
  if(sa == 1 && sb == 1){
    return ENC_STOP;
  }
  return ENC_RIGHT;
}
static enum enc_state do_enc_right_fast_state(enum enc_state st, uint32_t sa, uint32_t sb)
{
  assert(st == ENC_RIGHT);
  if(sa == 0 && sb == 1){
    return ENC_RIGHT;
  }
  return ENC_RIGHT_FAST;
}
