cmake_minimum_required(VERSION 3.13)

# export compile commands
set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

# Re-direct the directory where the 'boards' directory is found from
# $ZEPHYR_BASE to this directory.
set(BOARD_ROOT ${CMAKE_CURRENT_LIST_DIR})

# This sample is only compatible with nrf52840_pca10065 because it has
# re-directed the 'boards' directory to a directory that only contains
# this board.
set(BOARD pulsegen)
include($ENV{ZEPHYR_BASE}/cmake/app/boilerplate.cmake NO_POLICY_SCOPE)
project(out_of_tree_board)
zephyr_cc_option(-Og -g3 -gdwarf-2)

target_include_directories(app PRIVATE src/drivers/display/ssd1351/include)
target_include_directories(app PRIVATE src/drivers/encoder/include)
target_include_directories(app PRIVATE src/lib/graphics/ugui/include)
target_include_directories(app PRIVATE src/drivers/dac/include)

target_sources(app PRIVATE src/main.c
  src/pulsehw.c
  src/statemgr.c
  src/ui.c
  src/drivers/display/ssd1351/src/hw_deps.c
  src/drivers/display/ssd1351/src/ssd1351.c
  src/drivers/encoder/src/encoder.c
  src/bsp/board.c
  src/lib/graphics/ugui/src/ugui.c
  src/drivers/dac/dac_stm32f1/src/dac_stm32f1.c
)

