# SPDX-License-Identifier: Apache-2.0

board_runner_args(jlink "--device=STM32F107RC" "--speed=4000")
# ROM bootloader on USART1 (PA9/PA10, header PRG1, BOOT0 pulled high)
board_runner_args(stm32flash "--start-addr=0x08000000")

include(${ZEPHYR_BASE}/boards/common/jlink.board.cmake)
include(${ZEPHYR_BASE}/boards/common/stm32flash.board.cmake)
