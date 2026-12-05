#ifndef PULSEHW_H
#define PULSEHW_H

#include <stdbool.h>
#include <stdint.h>

#include "statemgr.h"
#include "sysdefs.h"

#ifdef __cplusplus
extern "C" {
#endif

/* Set up the output stage. @p state_cb gets output start/stop (from ISRs). */
int pulsehw_init(void (*state_cb)(bool running));

/* Push the current settings to the hardware. */
void pulsehw_apply(const struct system_state *state);

int pulsehw_start(void);
void pulsehw_stop(void);
bool pulsehw_running(void);

/* PWM frequency actually produced for the last applied settings, in mHz. */
uint64_t pulsehw_pwm_actual_mhz(void);

#ifdef __cplusplus
}
#endif

#endif /* PULSEHW_H */
