#!/bin/sh
# Regenerate the UI fonts in src/fonts: Montserrat Medium and the two
# FontAwesome symbols the UI uses, reduced to the characters on screen.
# The full LVGL built-in fonts take 33 KB of flash.
#
# Needs node (lv_font_conv is fetched by npx) and ZEPHYR_BASE set.
#
# SPDX-License-Identifier: Apache-2.0

set -e

FONTS="${ZEPHYR_BASE:?source zephyr-env.sh first}/../modules/lib/gui/lvgl/scripts/built_in_font"
OUT="$(cd "$(dirname "$0")/.." && pwd)/src/fonts"
CONV="npx --yes lv_font_conv@1.5.3"
COMMON="--bpp 4 --no-compress --force-fast-kern-format --format lvgl --lv-include lvgl.h"

# LV_SYMBOL_PLAY, LV_SYMBOL_STOP
SYMBOLS=0xF04B,0xF04D

mkdir -p "$OUT"

# small: labels, units and sequence names (printable ASCII + micro sign)
$CONV $COMMON --size 12 \
	--font "$FONTS/Montserrat-Medium.ttf" -r 0x20-0x7E,0xB5 \
	--font "$FONTS/FontAwesome5-Solid+Brands+Regular.woff" -r $SYMBOLS \
	--lv-font-name ui_font_12 -o "$OUT/ui_font_12.c"

# big: numeric values only
$CONV $COMMON --size 20 \
	--font "$FONTS/Montserrat-Medium.ttf" --symbols " %+-.0123456789:HVckmnostuz~µ" \
	--lv-font-name ui_font_20 -o "$OUT/ui_font_20.c"
