#include <zephyr.h>
#include <device.h>
#include <drivers/gpio.h>
#include "stm32f1xx_hal.h"
#include "stm32f1xx_hal_rcc.h"
#include "stm32f1xx_hal_gpio.h"


#define DISPL_PORT  GPIOC

#define DISPL_VDIO  GPIO_PIN_14
#define DISPL_CS    GPIO_PIN_13
#define DISPL_DC    GPIO_PIN_12
#define DISPL_RES   GPIO_PIN_11
#define DISPL_ERD   GPIO_PIN_10
#define DISPL_RW    GPIO_PIN_9
#define DISPL_DAT   0x00FFU

void SSD1351_write_command(unsigned char Data)
{
   /*
    * This is faster than using zephyr api functions
    */
   DISPL_PORT->ODR &= ~( DISPL_DC | DISPL_CS | DISPL_RW | 0xFF );
   DISPL_PORT->ODR |= Data;
   DISPL_PORT->ODR |= ( DISPL_RW | DISPL_CS | DISPL_DC);
}

void SSD1351_write_data(unsigned char Data)
{
   /*
    * This is faster than using zephyr api functions
    */
   DISPL_PORT->ODR |= DISPL_DC;
   DISPL_PORT->ODR &= ~( DISPL_CS | DISPL_RW | 0xFF );
   DISPL_PORT->ODR |= Data;
   DISPL_PORT->ODR |= ( DISPL_RW | DISPL_CS | DISPL_DC);
}

void SSD1351_reset( void )
{
   struct device *reset_port;
   // reset_port = device_get_binding(DT_GPIO_LEDS_RESET_GPIOS_CONTROLLER);
   /* reset display */
   // gpio_pin_set(reset_port, DT_GPIO_LEDS_RESET_GPIOS_PIN, 0);
   /* from datasheet, we need to wait 50ms for display to be reset */
 	// k_sleep(50);
   // gpio_pin_set(reset_port, DT_GPIO_LEDS_RESET_GPIOS_PIN, 1);
}

void SSD1351_hw_init( void ) {

   struct device *data_port;
   struct device *reset_port;

   // data_port = device_get_binding(DT_GPIO_LEDS_DATA_GPIOS_CONTROLLER_0);
   // reset_port = device_get_binding(DT_GPIO_LEDS_RESET_GPIOS_CONTROLLER);

   // gpio_pin_configure(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_0 , GPIO_OUTPUT );
   // gpio_pin_configure(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_1 , GPIO_OUTPUT );
   // gpio_pin_configure(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_2 , GPIO_OUTPUT );
   // gpio_pin_configure(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_3 , GPIO_OUTPUT );
   // gpio_pin_configure(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_4 , GPIO_OUTPUT );
   // gpio_pin_configure(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_5 , GPIO_OUTPUT );
   // gpio_pin_configure(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_6 , GPIO_OUTPUT );
   // gpio_pin_configure(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_7 , GPIO_OUTPUT );
   // gpio_pin_configure(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_8 , GPIO_OUTPUT );
   // gpio_pin_configure(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_9 , GPIO_OUTPUT );
   // gpio_pin_configure(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_10, GPIO_OUTPUT );
   // gpio_pin_configure(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_11, GPIO_OUTPUT );
   // gpio_pin_configure(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_12, GPIO_OUTPUT );

   // gpio_pin_configure(reset_port, DT_GPIO_LEDS_RESET_GPIOS_PIN, GPIO_OUTPUT );

   // gpio_pin_set(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_0,  1);
   // gpio_pin_set(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_1,  1);
   // gpio_pin_set(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_2,  1);
   // gpio_pin_set(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_3,  1);
   // gpio_pin_set(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_4,  1);
   // gpio_pin_set(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_5,  1);
   // gpio_pin_set(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_6,  1);
   // gpio_pin_set(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_7,  1);
   // gpio_pin_set(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_8,  1);
   // gpio_pin_set(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_9,  1);
   // gpio_pin_set(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_10, 1);
   // gpio_pin_set(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_11, 1);
   // gpio_pin_set(data_port, DT_GPIO_LEDS_DATA_GPIOS_PIN_12, 1);

   SSD1351_reset();
}
