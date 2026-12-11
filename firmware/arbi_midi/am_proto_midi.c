/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI: the standard MIDI adapter, USB MIDI device (cable 0; usb.c's EP1 ring midi_out_q).
 * send(): note on / off, CC, pitch bend, panic. on_rx(): channel messages from the host (stage 1: counted and
 * shown as activity; later stages: MIDI learn, the Dumb MIDI feedback).
 * TODO (stage 2+): TRS MIDI OUT. SMK37.md / felucca.c: the TRS jack is an output on UART1 TX, no driver exists,
 * and the pin named for it (PC7) is the LCD's chip select in hal/fm1_lcd_hw.h: confirm the SMK's TX pin on the
 * hardware first, then add a hal/ TX helper and send every message from here to both. */

#include "am_usbmidi.h"                                 /* the 3 cables (stage 2m; also in the build's am_usb.c) */
static uint32_t am_rx_count, am_rx_ms;                 /* (the header's MIDI IN activity) */
static uint8_t am_cable;                                /* the cable (port) the next message goes out on */
static uint32_t am_tx_count, am_tx_ms, am_tx_drop;

/* one USB-MIDI event packet into usb.c's out ring (usb_poll sends it from TIMER5). The ring is the main loop's
 * alone here (no audio ISR in this firmware); a full ring waits up to 3 ms, then the packet is dropped */
static void am_usb_put(uint32_t pkt)
{
    uint32_t t0 = fm1_ms;
    if (!usb.config)
        return;
    while (mo_w - mo_r >= MQ) {
        if (fm1_ms - t0 > 3u || !usb.config) {
            am_tx_drop++;
            return;
        }
        fm1_wdt_feed();
    }
    midi_out_event(pkt);
    am_tx_count++;
    am_tx_ms = fm1_ms;
}
static void am_midi_short(uint32_t st, uint32_t d1, uint32_t d2)
{
    am_usb_put((st >> 4) | (uint32_t)(am_cable & 15u) << 4 | st << 8 | (d1 & 0x7Fu) << 16 | (d2 & 0x7Fu) << 24);
}

static void am_midi_send(const am_msg_t *m)
{
    uint32_t ch = m->ch & 15u;
    switch (m->type) {
    case AM_M_NOTE_ON:
        am_midi_short(0x90u | ch, m->d1, m->d2 ? m->d2 : 1u);
        break;
    case AM_M_NOTE_OFF:
        am_midi_short(0x80u | ch, m->d1, 0);
        break;
    case AM_M_CC:
        am_midi_short(0xB0u | ch, m->d1, m->d2);
        break;
    case AM_M_BEND: {
        int32_t v = m->val + 8192;
        v = v < 0 ? 0 : v > 16383 ? 16383 : v;
        am_midi_short(0xE0u | ch, (uint32_t)v & 0x7Fu, (uint32_t)v >> 7);
        break;
    }
    case AM_M_PC:
        am_midi_short(0xC0u | ch, m->d1 & 0x7Fu, 0);
        break;
    case AM_M_PANIC:                                    /* CC 123 all notes off, CC 64 0 on the channel */
        am_midi_short(0xB0u | ch, 64, 0);
        am_midi_short(0xB0u | ch, 123, 0);
        break;
    default:
        break;
    }
}

static void am_midi_on_rx(const uint8_t *p, uint32_t n)
{
    (void)p;
    (void)n;
    am_rx_count++;
    am_rx_ms = fm1_ms;
    /* TODO stage 2: MIDI learn (the next CC received names a control), soft feedback of CC values */
}

static void am_midi_poll(void) {}

static const am_proto_t AM_PROTO_MIDI = {"MIDI", am_midi_send, am_midi_on_rx, am_midi_poll};
