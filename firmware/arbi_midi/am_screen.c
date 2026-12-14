/* SPDX-License-Identifier: GPL-3.0-only
 * SMK CTRL DECK: stream LCD framebuffer to Helper over USB HID
 * 240x240 RGB565 = 115.2KB; sent as SCREEN_CHUNK (0x50) in 64-byte HID reports
 * Only sends when screen changes (framebuffer hash comparison) */

#include <string.h>
#include "firmware/arbi_midi/am_ui.h"      /* lcd_window, lcd_data, LCD_BAUD, etc */
#include "firmware/arbi_midi/am_hid.h"     /* HID protocol */

/* Screen streaming state */
static struct {
    uint32_t last_hash;                    /* Previous framebuffer hash (CRC32) */
    uint8_t chunks_sent;                   /* Chunks sent in current transfer */
    uint16_t screen_data[240 * 240];       /* Current framebuffer (RGB565) */
    uint8_t enabled;                       /* Streaming enabled when Helper connects */
} am_screen = { .last_hash = 0, .chunks_sent = 0, .enabled = 0 };

/* Simple CRC32 for framebuffer change detection */
static uint32_t am_screen_crc32(const void *data, int len)
{
    static const uint32_t crc32_table[] = {
        0x00000000, 0x77073096, 0xEE0E612C, 0x990951BA,
        0x076DC419, 0x706AF48F, 0xE963A535, 0x9E6495A3
    };
    uint32_t crc = 0xFFFFFFFFu;
    const uint8_t *p = (const uint8_t *)data;

    for (int i = 0; i < len; i++) {
        crc = (crc >> 4) ^ crc32_table[(crc ^ (p[i] >> 0)) & 0x0F];
        crc = (crc >> 4) ^ crc32_table[(crc ^ (p[i] >> 4)) & 0x0F];
    }
    return crc ^ 0xFFFFFFFFu;
}

/* Track if screen has been updated since last hash check */
static uint8_t am_screen_dirty = 0;

/* Capture LCD framebuffer from display buffer
 * Returns 1 if screen should be sent (enabled and have data to send) */
static int am_screen_capture(void)
{
    /* When screen_update_region() is called, dirty flag is set.
     * Hash comparison in am_screen_send() determines if actual send needed.
     * This just returns whether we should attempt to send. */
    return am_screen.enabled && (am_screen_dirty || am_screen.last_hash == 0);
}

/* Send screen framebuffer via HID (SCREEN_CHUNK messages)
 * 240x240 RGB565 = 115,200 bytes
 * HID report = 64 bytes, so needs ~1800 bytes overhead
 * Send in chunks: 30 bytes per chunk to fit in 64-byte report
 * [0] = 0x50 (SCREEN_CHUNK), [1] = seq, [2] = chunk_idx, [3..62] = 60 bytes of RGB565 data */
static void am_screen_send(void)
{
    uint8_t buf[64];
    uint32_t hash = am_screen_crc32(am_screen.screen_data, sizeof(am_screen.screen_data));

    /* Only send if screen changed */
    if (hash == am_screen.last_hash)
        return;

    am_screen.last_hash = hash;
    am_screen_dirty = 0;  /* Clear dirty flag after sending */

    /* Send framebuffer as SCREEN_CHUNK messages (30 bytes = 15 RGB565 pixels per chunk) */
    uint8_t *src = (uint8_t *)am_screen.screen_data;
    int total_bytes = sizeof(am_screen.screen_data);

    for (int chunk = 0; chunk < 2000; chunk++) {  /* ~1920 chunks for full frame */
        int offset = chunk * 60;
        if (offset >= total_bytes)
            break;

        int bytes_to_send = (total_bytes - offset > 60) ? 60 : (total_bytes - offset);

        memset(buf, 0, sizeof(buf));
        buf[0] = 0x50;  /* SCREEN_CHUNK */
        buf[1] = chunk & 0xFF;
        buf[2] = (chunk >> 8) & 0xFF;
        memcpy(&buf[3], &src[offset], bytes_to_send);

        am_hid_send(buf, sizeof(buf));
    }
}

/* Call this whenever LCD is drawn to update shadow framebuffer */
void am_screen_update_region(int x0, int y0, int x1, int y1, const uint16_t *data)
{
    /* Copy region to shadow buffer for streaming */
    for (int y = y0; y < y1 && y < 240; y++) {
        for (int x = x0; x < x1 && x < 240; x++) {
            am_screen.screen_data[y * 240 + x] = *data++;
        }
    }
    am_screen_dirty = 1;  /* Mark for sending */
}

/* Periodic screen update (call from main loop ~10Hz) */
void am_screen_tick(void)
{
    if (!am_screen.enabled)
        return;

    if (am_screen_capture()) {
        am_screen_send();
    }
}

/* Full screen update (call this to sync the entire LCD to screen_data buffer) */
void am_screen_update_full(const uint16_t *framebuffer_240x240)
{
    if (framebuffer_240x240) {
        memcpy(am_screen.screen_data, framebuffer_240x240, sizeof(am_screen.screen_data));
    }
    am_screen_dirty = 1;
}

/* Enable screen streaming when Helper connects */
void am_screen_enable(void)
{
    am_screen.enabled = 1;
    am_screen.last_hash = 0;  /* Force send on next tick */
    am_screen_dirty = 1;
}

/* Disable when Helper disconnects */
void am_screen_disable(void)
{
    am_screen.enabled = 0;
}
