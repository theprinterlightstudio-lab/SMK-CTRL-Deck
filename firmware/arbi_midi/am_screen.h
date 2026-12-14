/* SPDX-License-Identifier: GPL-3.0-only
 * SMK CTRL DECK: LCD framebuffer streaming to Helper */

#pragma once

/* Update a region of the shadow framebuffer (call when LCD is drawn) */
void am_screen_update_region(int x0, int y0, int x1, int y1, const uint16_t *data);

/* Update entire screen at once (240x240 RGB565 buffer) */
void am_screen_update_full(const uint16_t *framebuffer_240x240);

/* Periodic tick to check for changes and send (call ~10Hz from main loop) */
void am_screen_tick(void);

/* Enable streaming when Helper connects */
void am_screen_enable(void);

/* Disable when Helper disconnects */
void am_screen_disable(void);
