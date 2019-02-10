#include "board.h"
#include "encdrv.h"
#include <device.h>
#include <gpio.h>
#include <assert.h>

#define BTN_GPIO_FLAGS ( GPIO_DIR_IN | GPIO_INT | GPIO_PUD_PULL_UP \
                    | GPIO_INT_EDGE | GPIO_INT_ACTIVE_LOW )

#define ENC_GPIO_FLAGS ( GPIO_DIR_IN | GPIO_INT | GPIO_PUD_PULL_UP \
                    | GPIO_INT_EDGE | GPIO_INT_ACTIVE_HIGH )

static struct device* leds_port;
static struct device* power_hold_port;
static struct device* buttons_port;
static struct gpio_callback gpio_cb;

static const uint32_t btn_array[] = { 
  BTN_TA1, BTN_TA2, BTN_TA3, BTN_TA4, BTN_TA5, BTN_TA6 
};


void button_pressed(struct device* dev, struct gpio_callback *cb, uint32_t pins)
{
  static int last;
  uint32_t sa, sb;
  gpio_pin_read(dev, BTN_DRA, &sa);
  gpio_pin_read(dev, BTN_DRB, &sb);

  if(pins & (BIT(BTN_DRA) | BIT(BTN_DRB)))
  {
    printk("enc A event sa: %x, sb: %x\n", sa, sb);
    
    enum enc_state st = enc_state_update(sa, sb);

    switch (st)
    {
      case ENC_STOP:
        printk("STOP\n");
        break;
      case ENC_LEFT:
        printk("LEFT\n");
        break;
      case ENC_LEFT_FAST:
        printk("LEFT_FAST\n");
        break;
      case ENC_RIGHT:
        printk("RIGHT\n");
        break;
      case ENC_RIGHT_FAST:
        printk("RIGHT_FAST\n");
        break;
    }

    return;
  }
	printk("Button %x\n", pins);
}

void board_init( void )
{
	int i = 0;

  leds_port = device_get_binding(LEDS_PORT);
	power_hold_port = device_get_binding(POWER_HOLD_GPIO_CONTROLLER);
	buttons_port = device_get_binding(BTN_PORT);
	
  gpio_pin_configure(leds_port, LED_GREEN, GPIO_DIR_OUT);
	gpio_pin_configure(leds_port, LED_RED, GPIO_DIR_OUT);
	gpio_pin_configure(power_hold_port, POWER_HOLD_GPIO_PIN, GPIO_DIR_OUT);

	gpio_init_callback(&gpio_cb, button_pressed, BIT(BTN_TA1) | BIT(BTN_TA2)
    | BIT(BTN_TA3) | BIT(BTN_TA4) | BIT(BTN_TA5) | BIT(BTN_TA6) 
    | BIT(BTN_DRA) | BIT(BTN_DRB)
  );

	gpio_add_callback(buttons_port, &gpio_cb);
  
  for( i = 0; i < ARRAY_SIZE(btn_array); i++)
  {
    gpio_pin_configure(buttons_port, btn_array[i], BTN_GPIO_FLAGS);
  	gpio_pin_enable_callback(buttons_port, btn_array[i]);
  }

  gpio_pin_configure(buttons_port, BTN_DRA, ENC_GPIO_FLAGS);
	gpio_pin_enable_callback(buttons_port, BTN_DRA);

  gpio_pin_configure(buttons_port, BTN_DRB, ENC_GPIO_FLAGS);
	gpio_pin_enable_callback(buttons_port, BTN_DRB);

  gpio_pin_write(power_hold_port, POWER_HOLD_GPIO_PIN, 1);
}