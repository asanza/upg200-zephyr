#include <kernel.h>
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
   DISPL_PORT->ODR &= ~( DISPL_DC | DISPL_CS | DISPL_RW | 0xFF );
   DISPL_PORT->ODR |= Data;
   DISPL_PORT->ODR |= ( DISPL_RW | DISPL_CS | DISPL_DC);
}

void SSD1351_write_data(unsigned char Data)
{
   DISPL_PORT->ODR |= DISPL_DC;
   DISPL_PORT->ODR &= ~( DISPL_CS | DISPL_RW | 0xFF );
   DISPL_PORT->ODR |= Data;
   DISPL_PORT->ODR |= ( DISPL_RW | DISPL_CS | DISPL_DC);
}

void SSD1351_hw_init( void ) {
    GPIO_InitTypeDef cfg;

 	cfg.Mode = GPIO_MODE_OUTPUT_PP;
 	cfg.Pull = GPIO_NOPULL;
 	cfg.Speed = GPIO_SPEED_FREQ_HIGH;

 	cfg.Pin  = DISPL_DAT | DISPL_VDIO | DISPL_RW | DISPL_ERD | DISPL_RES;
 	cfg.Pin |= DISPL_DC | DISPL_CS;

 	__HAL_RCC_GPIOC_CLK_ENABLE();

 	HAL_GPIO_Init(DISPL_PORT, &cfg);
 	HAL_GPIO_WritePin(DISPL_PORT, cfg.Pin, GPIO_PIN_SET);
    /* reset display */
    HAL_GPIO_WritePin(DISPL_PORT, DISPL_RES, GPIO_PIN_RESET);
 	k_sleep(50);
 	HAL_GPIO_WritePin(DISPL_PORT, DISPL_RES, GPIO_PIN_SET);
}
