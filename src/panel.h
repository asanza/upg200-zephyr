/*
 * Copyright (c) 2026 Diego Asanza
 * SPDX-License-Identifier: Apache-2.0
 */

#ifndef PANEL_H
#define PANEL_H

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Finish the OLED setup the upstream ssd1351 driver leaves out, with the
 * values from the original ELV init sequence. Call after the display
 * driver is initialized.
 */
int panel_init(void);

#ifdef __cplusplus
}
#endif

#endif /* PANEL_H */
