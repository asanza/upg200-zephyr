#include "device.h"
#include "pulsehw.h"
#include "bsp/board.h"
#include <dac/dac.h>
#include <drivers/gpio.h>

void device_init( const struct system_state* state )
{
    dac_init(state->get_level());
}

void device_update(const struct system_state* state)
{
    struct device* dev;
    // dev = device_get_binding(DT_ALIAS_SIGNAL_OUT_GPIOS_CONTROLLER);
    // dac_set_value_mv(state->get_level());
    // // if(state->get_active() == false)
    // // {
    // //     /* only change state when changing state from inactive 
    // //      * to active */
    // //     return;
    // // } 
    // // set_level(params->level);
    // if( state->get_active() )
    // {
    //     gpio_pin_set(dev, DT_ALIAS_SIGNAL_OUT_GPIOS_PIN, 1);
    // } else {
    //     gpio_pin_set(dev, DT_ALIAS_SIGNAL_OUT_GPIOS_PIN, 0);
    // }
}
