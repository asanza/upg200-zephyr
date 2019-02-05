board_runner_args(jlink "--device=STM32F107RC" "--speed=4000")
include(${ZEPHYR_BASE}/boards/common/jlink.board.cmake)
