#ifndef DEVICE_H
#define DEVICE_H
#ifdef __cplusplus

extern "C"{
#endif

#include "sysdefs.h"
#include "statemgr.h"

void device_init(const struct system_state* state);

void device_update(const struct system_state* state);

#ifdef __cplusplus
}
#endif

#endif /* DEVICE_H */
