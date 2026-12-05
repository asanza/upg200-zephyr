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

target_include_directories(app PRIVATE src)

# Trimmed UI fonts (scripts/gen_fonts.sh) replace the LVGL built-in ones;
# make the small one LVGL's default too, so no built-in font gets linked.
target_compile_options(LVGL INTERFACE
  -include ${CMAKE_CURRENT_SOURCE_DIR}/src/fonts/ui_fonts_conf.h
)

target_sources(app PRIVATE
  src/main.c
  src/board.c
  src/pulsehw.c
  src/pulse_calc.c
  src/pulse_engine.c
  src/seq.c
  src/seq_catalog.c
  src/seq_image.c
  src/seq_store.c
  src/seq_shell.c
  src/remote.c
  src/remote_shell.c
  src/statemgr.c
  src/ui.c
  src/ui_format.c
  src/panel.c
  src/oled_bus.c
  src/fonts/ui_font_12.c
  src/fonts/ui_font_20.c
)
