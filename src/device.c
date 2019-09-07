#include "device.h"
// #include <dac/dac.h>

// static struct da c_dev* dac;

static inline void set_level(int level_mv)
{
    // volatile int dacval = dac_mv_value(dac, 0, level_mv);
    // (void) dacval;
    // dac_write_channel(dac, 0, dacval);
}

void device_init( const struct system_state* state )
{
    // dac = (struct dac_dev*) os_dev_lookup("dac1");
}

void device_update(const struct system_state* state)
{
    // if(state->get_active() == false)
    // {
    //     /* only change state when changing state from inactive 
    //      * to active */
    //     return;
    // } 
    // set_level(params->level);
}
