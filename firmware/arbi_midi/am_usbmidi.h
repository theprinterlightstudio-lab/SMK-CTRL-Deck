/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI (stage 2m): three USB MIDI ports ("cables") on the one MIDI streaming interface, its endpoints as before
 * (EP1 OUT / EP1 IN bulk, 64 bytes). Included by the build's copy of firmware/src/usb.c (tools/build_arbi_midi.py,
 * build/arbi-midi/gen/am_usb.c) after its descriptor macros; usb.c itself is not changed (ARBI MPE stays as it is).
 *
 *   cable 0  "ARBI MIDI"    MIDI CTRL: knobs, faders, pads (PAD PORT MIDI), program change; IN: the DAW's feedback
 *   cable 1  "ARBI KEYS"    the keybed (notes, per-key CCs), wheels, pedal, pads (PAD PORT KEYS); IN: reserved
 *   cable 2  "ARBI MACKIE"  MCU / HUI (Mackie2Daw out, Daw2Mackie in)
 *
 * Jacks per cable c: embedded IN 1 + 4c (the host's OUT port), external IN 2 + 4c, embedded OUT 3 + 4c (the host's IN
 * port, from external IN 2 + 4c), external OUT 4 + 4c (from embedded IN 1 + 4c): cable 0 keeps jacks 1..4 as before.
 * The embedded jacks carry the names (iJack 4, 5, 6): macOS and Windows MIDI Services show them; classic WinMM shows
 * "ARBI MIDI", "MIDIIN2 (ARBI MIDI)", "MIDIIN3 (ARBI MIDI)". bcdDevice + 1 (0x0301): the computer reads the new
 * layout instead of a cached one. */
#ifndef AM_USBMIDI_H
#define AM_USBMIDI_H

#define AM_CABLES 3u
enum { AM_CBL_MIDI, AM_CBL_KEYS, AM_CBL_MACKIE };

#define AM_JACKS(c)                                                                                  \
    6, 0x24, 2, 1, 1 + 4 * (c), 4 + (c),                   /* embedded IN (from the host), named */      \
    6, 0x24, 2, 2, 2 + 4 * (c), 0,                         /* external IN */                             \
    9, 0x24, 3, 1, 3 + 4 * (c), 1, 2 + 4 * (c), 1, 4 + (c), /* embedded OUT (to the host), named */      \
    9, 0x24, 3, 2, 4 + 4 * (c), 1, 1 + 4 * (c), 1, 0,      /* external OUT */
#define AM_MS_LEN (7 + 3 * 30 + 9 + 7 + 9 + 7)             /* the class-specific MS total (129) */
#undef D_MIDI
#define D_MIDI(m)                                                                                    \
    9, 4, (m), 0, 2, 1, 3, 0, 0,                                                                     \
    7, 0x24, 1, 0x00, 0x01, AM_MS_LEN & 0xFF, AM_MS_LEN >> 8,                                        \
    AM_JACKS(0) AM_JACKS(1) AM_JACKS(2)                                                              \
    9, 5, 0x01, 2, 64, 0, 0, 0, 0,                                                                   \
    7, 0x25, 1, 3, 1, 5, 9,                                /* EP1 OUT: embedded IN jacks 1 5 9 */        \
    9, 5, 0x81, 2, 64, 0, 0, 0, 0,                                                                   \
    7, 0x25, 1, 3, 3, 7, 11,                               /* EP1 IN: embedded OUT jacks 3 7 11 */
#undef AUD_LEN
#define AUD_LEN (18 + 9 + AM_MS_LEN + (63 + FMT_LEN) * FELUCCA_UAC)   /* (was 92: one cable) */
#undef BCD_LO
#define BCD_LO(cdc)                                                                                  \
    (0x10 * (FELUCCA_UAC + FELUCCA_UAC_48K) + 0x08 * FELUCCA_UAC_AS_FIRST + ((cdc) ? 0x01 + 2 * FELUCCA_USB_LAYOUT : 0) + 1)

/* the port names (string descriptors 4 5 6) */
static const uint8_t AM_STR4[] = {20, 3, 'A', 0, 'R', 0, 'B', 0, 'I', 0, ' ', 0, 'M', 0, 'I', 0, 'D', 0, 'I', 0};
static const uint8_t AM_STR5[] = {20, 3, 'A', 0, 'R', 0, 'B', 0, 'I', 0, ' ', 0, 'K', 0, 'E', 0, 'Y', 0, 'S', 0};
static const uint8_t AM_STR6[] = {24, 3, 'A', 0, 'R', 0, 'B', 0, 'I', 0, ' ', 0, 'M', 0, 'A', 0, 'C', 0, 'K', 0,
                                  'I', 0, 'E', 0};
#define AM_STR_CASES                                                                                 \
    case 4: *d = AM_STR4; *l = sizeof AM_STR4; return 1;                                             \
    case 5: *d = AM_STR5; *l = sizeof AM_STR5; return 1;                                             \
    case 6: *d = AM_STR6; *l = sizeof AM_STR6; return 1;

/* MCU / HUI SysEx (LCD, display) from the Mackie cable: assembled here, off the update loader's frame path (one frame
 * at a time there; a DAW sends the LCD strips back to back). Producer: usb.c's midi_in_event (the USB ISR), the cable
 * of the packet in am_sx_cable; consumer: the main loop (am_main.c). A frame: the bytes between F0 and F7. */
#ifndef RING_PUBLISH
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")
#endif
#define AM_MKSX_N 8u
#define AM_MKSX_LEN 128u                                   /* (an MCU LCD write: 6 + 112 bytes) */
static uint8_t am_sx_cable;
static uint8_t am_mksx[AM_MKSX_N][AM_MKSX_LEN], am_mksx_len[AM_MKSX_N], am_mksx_on;
static volatile uint32_t am_mksx_w, am_mksx_r;
static uint32_t am_mksx_pos, am_mksx_drop;
static void am_mk_sx_byte(uint8_t b)
{
    uint8_t *f = am_mksx[am_mksx_w % AM_MKSX_N];
    if (b >= 0xF8u)
        return;                                         /* realtime may occur anywhere */
    if (b == 0xF0u) {
        am_mksx_on = am_mksx_w - am_mksx_r < AM_MKSX_N;
        if (!am_mksx_on)
            am_mksx_drop++;
        am_mksx_pos = 0;
        return;
    }
    if (!am_mksx_on)
        return;
    if (b == 0xF7u) {
        am_mksx_len[am_mksx_w % AM_MKSX_N] = (uint8_t)am_mksx_pos;
        RING_PUBLISH();
        am_mksx_w++;
        am_mksx_on = 0;
    } else if (b & 0x80u) {
        am_mksx_on = 0;                                 /* another status: the frame is broken */
    } else if (am_mksx_pos < AM_MKSX_LEN) {
        f[am_mksx_pos++] = b;
    } else {
        am_mksx_on = 0;                                 /* too long: not MCU / HUI */
        am_mksx_drop++;
    }
}

#endif
