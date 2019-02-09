// #include "keyboard.h"
// #include <bsp/bsp.h>
// #include <hal/hal_gpio.h>
// #include <hal/hal_timer.h>
// #include <debounce/debounce.h>
// #include <assert.h>

// static debounce_pin_t keys[6];

// static struct os_eventq* evtq;
// static struct os_event* kevt;
// static enum system_event last_evt;

// static void debounce_callback(debounce_pin_t *pin)
// {
//     switch (pin->pin)
//     {
//     case KEY_COUNT:
//         last_evt = EVT_KEY_COUNT;
//         break;
//     case KEY_DUTY:
//         last_evt = EVT_KEY_DUTY;
//         break;
//     case KEY_MODE:
//         last_evt = EVT_KEY_MODE;
//         break;
//     case KEY_FREQ:
//         last_evt = EVT_KEY_FREQ;
//         break;
//     case KEY_LEVEL:
//         last_evt = EVT_KEY_LEVEL;
//         break;
//     case KEY_ENC_CENTER:
//         last_evt = EVT_ENC_PUSH;
//     default:
//         break;
//     }
//     kevt->ev_arg = &last_evt;
//     os_eventq_put(evtq, kevt);
// }

// static void manage_encoder(void *arg)
// {
//     bool sa, sb;
//     sa = hal_gpio_read(KEY_ENC_A);
//     sb = hal_gpio_read(KEY_ENC_B);

//     if (sa != sb)
//     {
//         last_evt = EVT_ENC_DOWN;
//     }
//     else
//     {
//         last_evt = EVT_ENC_UP;
//     }
//     kevt->ev_arg = &last_evt;
//     os_eventq_put(evtq, kevt);
// }

// void keyboard_init(struct os_eventq* _evtq, struct os_event* _kevt)
// {
//     int retval;
//     evtq = _evtq;
//     kevt = _kevt;

//     retval = hal_timer_config(0, 2500);

//     assert(retval != -1);

//     hal_gpio_init_in(KEY_ENC_B, HAL_GPIO_PULL_UP);
//     hal_gpio_irq_init(KEY_ENC_A, manage_encoder, NULL, 
//                   HAL_GPIO_TRIG_RISING, HAL_GPIO_PULL_UP);

//     debounce_init(&keys[0], KEY_COUNT, HAL_GPIO_PULL_UP, 0);
//     debounce_start(&keys[0], DEBOUNCE_CALLBACK_EVENT_FALL, debounce_callback, NULL);

//     debounce_init(&keys[1], KEY_LEVEL, HAL_GPIO_PULL_UP, 0);
//     debounce_start(&keys[1], DEBOUNCE_CALLBACK_EVENT_FALL, debounce_callback, NULL);

//     debounce_init(&keys[2], KEY_MODE, HAL_GPIO_PULL_UP, 0);
//     debounce_start(&keys[2], DEBOUNCE_CALLBACK_EVENT_FALL, debounce_callback, NULL);

//     debounce_init(&keys[3], KEY_FREQ, HAL_GPIO_PULL_UP, 0);
//     debounce_start(&keys[3], DEBOUNCE_CALLBACK_EVENT_FALL, debounce_callback, NULL);

//     debounce_init(&keys[4], KEY_DUTY, HAL_GPIO_PULL_UP, 0);
//     debounce_start(&keys[4], DEBOUNCE_CALLBACK_EVENT_FALL, debounce_callback, NULL);

//     debounce_init(&keys[5], KEY_ENC_CENTER, HAL_GPIO_PULL_UP, 0);
//     debounce_start(&keys[5], DEBOUNCE_CALLBACK_EVENT_FALL, debounce_callback, NULL);

// }