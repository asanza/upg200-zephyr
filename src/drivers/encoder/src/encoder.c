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
#include <kernel.h>


typedef enum enc_state (*enc_state_handler)(enum enc_state st, uint32_t sa, uint32_t sb);

static enum enc_state do_enc_stop_state(enum enc_state st, uint32_t sa, uint32_t sb);
static enum enc_state do_enc_left_state(enum enc_state st, uint32_t sa, uint32_t sb);
static enum enc_state do_enc_right_state(enum enc_state st, uint32_t sa, uint32_t sb);
static enum enc_state do_enc_none_state(enum enc_state st, uint32_t sa, uint32_t sb);

static void timeout(struct k_timer* timer);
  static enum enc_state actual_state = ENC_STOP;

K_TIMER_DEFINE(enc_timer, timeout, NULL);

#define ENC_TIMEOUT (k_timeout_t) {100}

static enc_state_handler enc_state_table[] = {
  do_enc_stop_state,
  do_enc_left_state,
  do_enc_right_state,
  do_enc_none_state,
};


enum enc_state enc_state_update (uint32_t sa, uint32_t sb) {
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

static enum enc_state last_state;

static enum enc_state do_enc_left_state(enum enc_state st, uint32_t sa, uint32_t sb)
{
  assert(st == ENC_STOP);
  if(sa == 1 && sb == 1) {
    last_state = st;
    k_timer_start(&enc_timer, ENC_TIMEOUT, K_NO_WAIT);
    return ENC_NONE;
  }
  return ENC_LEFT;
}

static enum enc_state do_enc_right_state(enum enc_state st, uint32_t sa, uint32_t sb)
{
  assert(st == ENC_STOP);
  if(sa == 1 && sb == 1){
    last_state = st;
    k_timer_start(&enc_timer, ENC_TIMEOUT, K_NO_WAIT);
    return ENC_NONE;
  }
  return ENC_RIGHT;
}

static enum enc_state do_enc_none_state(enum enc_state st, uint32_t sa, uint32_t sb)
{
  return last_state;
}


static void timeout(struct k_timer* timer)
{
  actual_state = ENC_STOP;
}