#ifndef DEVICE_H
#define DEVICE_H
#ifdef __cplusplus

extern "C"{
#endif

#include "sysdefs.h"

void device_init( struct system_parameters* parameters );

void device_update(struct system_parameters* parameters);

#ifdef __cplusplus
}
#endif

#endif /* DEVICE_H */
