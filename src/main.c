/*
 * Copyright (c) 2012-2014 Wind River Systems, Inc.
 *
 * SPDX-License-Identifier: Apache-2.0
 */

#include "bsp/board.h"
#include "pulsehw.h"
#include "statemgr.h"
#include "sysdefs.h"
#include "ui.h"
#include <device.h>
#include <ssd1351/ssd1351.h>
#include <sys/printk.h>
#include <ugui/ugui.h>
#include <zephyr.h>

/* ui context */
static UG_GUI gui;

/* create the global system state */
const struct system_state *state;

static struct k_poll_signal signal;

/* driver function for ugui library */
static UG_RESULT _HW_FillFrame(UG_S16 x1, UG_S16 y1, UG_S16 x2, UG_S16 y2,
                               UG_COLOR c) {
  SSD1351_fillframe(x1, y1, x2, y2, c);
  return UG_RESULT_OK;
}

/* process incomming event */
static bool update_state(const struct system_state *state,
                         struct k_poll_event *event) {
  if (event->state == K_POLL_STATE_SIGNALED) {
    switch (event->signal->result) {
    case ENCODER_LEFT:
      state->update(EVT_ENC_DOWN, NULL);
      break;
    case ENCODER_RIGHT:
      state->update(EVT_ENC_UP, NULL);
      break;
    case KEY_TA1:
      state->update(EVT_KEY_FREQ, NULL);
      break;
    case KEY_TA2:
      state->update(EVT_KEY_LEVEL, NULL);
      break;
    case KEY_TA3:
      state->update(EVT_KEY_DUTY, NULL);
      break;
    case KEY_TA4:
      state->update(EVT_KEY_MODE, NULL);
      break;
    case KEY_TA5:
      state->update(EVT_KEY_COUNT, NULL);
      break;
    case KEY_TA6:
      state->update(EVT_ENC_PUSH, NULL);
      break;
    case OUTPUT_INACTIVE:
      state->update(EVT_OUTPUT_INACTIVE, NULL);
      break;
    default:
      break;
    }
    event->signal->signaled = 0;
    event->state = K_POLL_STATE_NOT_READY;
    return true;
  }
  return false;
}

/* entry point. initialize the system */
void main(void) {
  k_poll_signal_init(&signal);

  /* initialize the board */
  board_init(&signal);

  /* initialize display */
  SSD1351_init();
  SSD1351_on();
  UG_Init(&gui, SSD1351_pset, 128, 128);
  UG_DriverRegister(DRIVER_FILL_FRAME, _HW_FillFrame);
  ui_init(&gui);

  state = state_init();

  device_init(state);

  struct k_poll_event events[1] = {K_POLL_EVENT_INITIALIZER(
      K_POLL_TYPE_SIGNAL, K_POLL_MODE_NOTIFY_ONLY, &signal)};

  while (1) {
    k_timeout_t timeout = {.ticks = 250};
    ui_update(state);
    k_poll(events, 1, timeout);
    if (update_state(state, &events[0]) == true) {
      /* update device state */
      device_update(state);
    }
  }
}

void blink(void) {

  int cnt = 0;
  while (1) {
    board_write_led(LED_RED, cnt % 2);
    static uint32_t val = 0U, nval = 0;
    if (nval != val) {
      val = nval;
    }

    cnt++;
    k_timeout_t timeout = {.ticks = 250};
    k_sleep(timeout);
  }
}

K_THREAD_DEFINE(test_id, 1024, blink, NULL, NULL, NULL, 7, 0, 0);