#ifndef BOARD_H
#define BOARD_H
#ifdef __cplusplus
extern "C"{
#endif

#include <zephyr.h>

enum board_evt {
  ENCODER_STOP,
  ENCODER_LEFT,
  ENCODER_LEFT_FAST,
  ENCODER_RIGHT,
  ENCODER_RIGHT_FAST,
  KEY_TA1,
  KEY_TA2,
  KEY_TA3,
  KEY_TA4,
  KEY_TA5,
  KEY_TA6,
  KEY_TA7,
};

struct board_evt_info {
  struct k_work work;
  enum board_evt evt;
};

typedef void(*board_evt_handler)(struct k_work* item);

#define LEDS_PORT   LED_GPIO_CONTROLLER_0
#define LED_GREEN   LED_GPIO_PIN_0
#define LED_RED     LED_GPIO_PIN_1
#define BTN_PORT    DT_GPIO_KEYS_BUTTON_GPIO_CONTROLLER_0
#define BTN_TA1     DT_GPIO_KEYS_BUTTON_GPIO_PIN_0
#define BTN_TA2     DT_GPIO_KEYS_BUTTON_GPIO_PIN_1
#define BTN_TA3     DT_GPIO_KEYS_BUTTON_GPIO_PIN_2
#define BTN_TA4     DT_GPIO_KEYS_BUTTON_GPIO_PIN_3
#define BTN_TA5     DT_GPIO_KEYS_BUTTON_GPIO_PIN_4
#define BTN_TA6     DT_GPIO_KEYS_BUTTON_GPIO_PIN_5
#define BTN_DRA     DT_GPIO_KEYS_BUTTON_GPIO_PIN_6
#define BTN_DRB     DT_GPIO_KEYS_BUTTON_GPIO_PIN_7
#define POWER_HOLD  DT_GPIO_LEDS_PIN_0_GPIO_PIN

void board_init( board_evt_handler fn );
void board_write_led(uint32_t pin, uint32_t val);

#ifdef __cplusplus
}
#endif

#endif /* BOARD_H */
