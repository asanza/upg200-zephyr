# SPDX-License-Identifier: Apache-2.0

cmake_minimum_required(VERSION 3.20.0)

# Out-of-tree board definition lives in ./boards
list(APPEND BOARD_ROOT ${CMAKE_CURRENT_LIST_DIR})
if(NOT DEFINED BOARD AND NOT DEFINED ENV{BOARD})
  set(BOARD pulsegen)
endif()

set(CMAKE_EXPORT_COMPILE_COMMANDS ON)

find_package(Zephyr REQUIRED HINTS $ENV{ZEPHYR_BASE})
project(pulsegen)

target_include_directories(app PRIVATE
  src
  src/drivers/display/ssd1351/include
  src/lib/graphics/ugui/include
)

target_sources(app PRIVATE
  src/main.c
  src/board.c
  src/pulsehw.c
  src/pulse_calc.c
  src/pulse_engine.c
  src/statemgr.c
  src/ui.c
  src/drivers/display/ssd1351/src/hw_deps.c
  src/drivers/display/ssd1351/src/ssd1351.c
  src/lib/graphics/ugui/src/ugui.c
)
