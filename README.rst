UPG 200 pulse generator firmware
################################

Replacement Zephyr firmware for the ELV UPG 200 universal pulse generator
(ELVjournal 1/2014, kit #1271). Schematics and datasheets are in ``doc/``.

Hardware
********

* STM32F107RC, 24 MHz crystal, 72 MHz system clock
* 128x128 SSD1351 OLED on an 8-bit 8080 bus (PC0..PC14)
* Keys TA1..TA5 (PB8..PB12), encoder DR1 (PB15/PB14) with push button TA6 (PB13)
* Pulse output PC8 (open drain to +Uvar), trigger input PB0
* Output level +Uvar = 2 x DAC1 (PA4), 2..5 V
* Console on USART2 (PA2/PA3) through the on-board CP2102 (USB), 115200 8N1
* Power latch HOLD on PB1

The board definition is in ``boards/elv/pulsegen``.

Building
********

Builds against Zephyr 4.4 (main) with Zephyr SDK 1.0.1.

.. code-block:: console

   source ~/zephyrproject/zephyr/zephyr-env.sh
   west build -b pulsegen

Flashing
********

With a J-Link on the SWD/JTAG header ST6:

.. code-block:: console

   west flash

Or through the ROM bootloader on USART1 (header PRG1, BOOT0 high):

.. code-block:: console

   west flash -r stm32flash --device /dev/ttyUSBx
