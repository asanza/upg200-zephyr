#ifndef BOARD_H
#define BOARD_H
#ifdef __cplusplus
extern "C"{
#endif

#include <zephyr.h>

enum board_evt {
  ENCODER_STOP,
  ENCODER_LEFT,
  ENCODER_RIGHT,
  KEY_TA1,
  KEY_TA2,
  KEY_TA3,
  KEY_TA4,
  KEY_TA5,
  KEY_TA6,
  KEY_TA7,
  OUTPUT_INACTIVE,
  OUTPUT_ACTIVE
};

#define LEDS_PORT   0//DT_GPIO_LEDS_GREEN_GPIOS_CONTROLLER
#define LED_GREEN   0//DT_NODELABEL(led_green)
#define LED_RED     0//DT_NODELABEL(led_red)
#define BTN_PORT    0//DT_GPIO_KEYS_BUTTON_GPIOS_CONTROLLER_0
#define BTN_TA1     0//DT_GPIO_KEYS_BUTTON_GPIOS_PIN_0
#define BTN_TA2     0//DT_GPIO_KEYS_BUTTON_GPIOS_PIN_1
#define BTN_TA3     0//DT_GPIO_KEYS_BUTTON_GPIOS_PIN_2
#define BTN_TA4     0//DT_GPIO_KEYS_BUTTON_GPIOS_PIN_3
#define BTN_TA5     0//DT_GPIO_KEYS_BUTTON_GPIOS_PIN_4
#define BTN_TA6     0//DT_GPIO_KEYS_BUTTON_GPIOS_PIN_5
#define BTN_DRA     0//DT_GPIO_KEYS_BUTTON_GPIOS_PIN_6
#define BTN_DRB     0//DT_GPIO_KEYS_BUTTON_GPIOS_PIN_7
#define POWER_HOLD  0//DT_GPIO_LEDS_PIN_0_GPIOS_PIN

#define SIGNAL_OUT  DT_ALIAS_SIGNAL_OUT_GPIOS_PIN

void board_init( struct k_poll_signal* signal );
void board_write_led(uint32_t pin, uint32_t val);

#ifdef __cplusplus
}
#endif

#endif /* BOARD_H */
