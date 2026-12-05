/*
 * LVGL font configuration, force-included into everything built against
 * LVGL (see CMakeLists.txt): the trimmed UI fonts replace the built-in
 * ones, and the small one becomes LVGL's default so no built-in font gets
 * linked.
 *
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef UI_FONTS_CONF_H
#define UI_FONTS_CONF_H

#define LV_FONT_CUSTOM_DECLARE LV_FONT_DECLARE(ui_font_12) LV_FONT_DECLARE(ui_font_20)
#define LV_FONT_DEFAULT        (&ui_font_12)

#endif /* UI_FONTS_CONF_H */
