#ifndef PULSEHW_H
#define PULSEHW_H

#include "statemgr.h"
#include "sysdefs.h"

#ifdef __cplusplus
extern "C" {
#endif

int pulsehw_init(const struct system_state *state);

void pulsehw_update(const struct system_state *state);

#ifdef __cplusplus
}
#endif

#endif /* PULSEHW_H */
