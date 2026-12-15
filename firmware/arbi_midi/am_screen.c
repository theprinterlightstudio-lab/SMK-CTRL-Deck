/* SPDX-License-Identifier: GPL-3.0-only */
/* SMK CTRL Deck's SMK SCREEN window: the SMK's screen on the PC, over the helper link (HID EP3), not USB MIDI (the DAW
 * holds the MIDI ports). The pictures are bigscreen.c's (the MPE fork's Big Screen, version 2): what lcd_fill /
 * lcd_blit draw is coded as RECT messages as it goes to the panel; nothing of the screen is kept (no frame buffer), and
 * nothing is coded unless a viewer said hello in the last BS_TIMEOUT ms.
 *   PC -> SMK  AM_VH_SCREEN flags        the Deck's hello, every second while its window is open (flags bit 0: all of
 *                                        the screen again)
 *   SMK -> PC  AM_VH_SCREEN_UP f n d[n]  a piece of a message (f bit 0: its first piece, bit 1 its last; n 1..60): the
 *                                        message's bytes F0 7D 'B' 'S' .. F7 as bigscreen.c codes them (INFO, RECT,
 *                                        SYNC)
 * Sent from the main loop while the report ring is less than half full (the other reports keep their room), at most
 * AM_SCR_PASS pieces a pass. A redraw asked for (a new viewer, a hello asking for all, a message that found no room):
 * the whole screen drawn again. During that whole redraw only, bs_put waits for the link (bs_drain, AM_SCR_DRAIN_MS at
 * most a time); the sound and MIDI never do. */

#ifndef AM_SCR_YIELD
#define AM_SCR_YIELD() fm1_wdt_feed()                   /* (bs_drain's wait: TIMER5 empties the report ring; the test:
                                                         * it takes them itself) */
#endif
#define AM_SCR_PIECE 60u
#define AM_SCR_PASS 4u
#define AM_SCR_DRAIN_MS 100u
static struct {
    uint8_t m[BS_MSG + 8u];                             /* the message going out */
    uint32_t n, at;                                     /* its length, what of it went */
    uint32_t hellos, pieces, redraws;                   /* (the tests) */
} ams;

static void am_screen_hello(const uint8_t *m)           /* AM_VH_SCREEN: m[2] the flags */
{
    const uint8_t p[6] = {0x7D, 'B', 'S', 0, 2, m[2]};
    bs_hello(p, sizeof p, fm1_ms);
    ams.hellos++;
}
/* up to budget pieces into the report ring while it is less than half full; how many went */
static uint32_t am_screen_pump(uint32_t budget)
{
    uint8_t a[2u + AM_SCR_PIECE];
    uint32_t sent = 0, k;
    while (sent < budget && am_vq_w - am_vq_r < AM_VQ / 2u) {
        if (ams.at >= ams.n) {
            ams.n = bs_next(fm1_ms, ams.m);
            ams.at = 0;
            if (!ams.n)
                break;
        }
        k = ams.n - ams.at > AM_SCR_PIECE ? AM_SCR_PIECE : ams.n - ams.at;
        a[0] = (uint8_t)((ams.at == 0u ? 1u : 0u) | (ams.at + k == ams.n ? 2u : 0u));
        a[1] = (uint8_t)k;
        memcpy(a + 2, ams.m + ams.at, k);
        if (!am_vh_send(AM_VH_SCREEN_UP, a, 2u + k))
            break;
        ams.at += k;
        ams.pieces++;
        sent++;
    }
    return sent;
}
/* (bigscreen.c, a whole redraw with its queue full) what is queued out until a message fits again; AM_SCR_DRAIN_MS at
 * most (the link gone: the rest dropped, redrawn later) */
static void bs_drain(void)
{
    uint32_t t0 = fm1_ms, idle = 0;
    while (BS_Q - (bs.qw - bs.qr) < BS_MSG + 2u && fm1_ms - t0 < AM_SCR_DRAIN_MS && idle < 100000u) {
        if (am_screen_pump(AM_VQ))
            idle = 0;
        else
            idle++;                                     /* (the ring full: TIMER5 empties it) */
        AM_SCR_YIELD();
    }
}
/* the main loop's: a redraw when one is due, then what is queued out */
static void am_screen_tick(void)
{
    if (bs_redraw_due(fm1_ms)) {
        am_shown_ok = 0;                                /* (every part of the page drawn again, as on a page change) */
        am.dirty = AM_D_ALL;
        ams.redraws++;
    }
    am_screen_pump(AM_SCR_PASS);
}
