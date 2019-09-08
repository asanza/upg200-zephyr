#include "device.h"
#include "pulsehw.h"
#include "bsp/board.h"
#include <dac/dac.h>
#include <gpio.h>

static inline void set_level(int level_mv)
{
    // volatile int dacval = dac_mv_value(dac, 0, level_mv);
    // (void) dacval;
    // dac_write_channel(dac, 0, dacval);
}

void device_init( const struct system_state* state )
{
    dac_init(state->get_level());
    struct device* dev;
    dev = device_get_binding(DT_ALIAS_SIGNAL_OUT_GPIO_CONTROLLER);
    gpio_pin_write(dev, DT_ALIAS_SIGNAL_OUT_GPIO_PIN, 1);
}

void device_update(const struct system_state* state)
{
    dac_set_value_mv(state->get_level());
    // if(state->get_active() == false)
    // {
    //     /* only change state when changing state from inactive 
    //      * to active */
    //     return;
    // } 
    // set_level(params->level);
}
