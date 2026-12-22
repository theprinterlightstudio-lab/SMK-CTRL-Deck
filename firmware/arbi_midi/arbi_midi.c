/* SPDX-License-Identifier: GPL-3.0-only */
/* ARBI MIDI: one compilation unit (as firmware/src/felucca.c), the SMK-37 Elite as a MIDI controller.
 * A separate firmware personality from ARBI MPE 1 SMK37 (firmware/src/felucca.c): the same HAL, display and
 * update path, no synth. Build: ./build-arbi-midi.sh -> build/arbi-midi-smk37-elite.fwsc (tools/build_arbi_midi.py).
 *
 *   shared, unchanged:   firmware/hal/ (the SMK-37 input HAL, LCD, USB, flash, timers), firmware/src/libc.c,
 *                        lcd.c, gfx.c, ota.c, ota_hw.c, bigscreen.c (off); usb.c via its generated copy am_usb.c
 *                        (only the product string differs: "ARBI MIDI")
 *   copied, with source: am_knob.c (ui_draw.c's BANNER metal knob), am_main.c's wheel reader (main.c smk_wheels)
 *   ARBI MIDI's own:     am_core.h, am_proto_midi.c, am_proto_panel.c, am_proto_mcu.c (stub), am_map.c,
 *                        am_hid.h + am_hid.c (the USB HID mouse), am_mouse.c (Mouse Mode),
 *                        am_personality.c, am_ui.c, am_main.c
 * The order matters: each file uses what the files above it define. */
#ifndef BOARD_SMK37
#error "ARBI MIDI is an SMK-37 firmware: build with -DBOARD_SMK37=1 (build-arbi-midi.sh)"
#endif

/* ---------------------------------------------------- build options --- */
#define FELUCCA_OTA 1            /* usb.c: SysEx frames in and out (M-UPGRADE, PANEL) */
#define FELUCCA_UAC 0            /* no USB audio: no synth here */
#define FELUCCA_CDC 0
#define FELUCCA_UART 0           /* (TRS MIDI OUT: TODO, am_proto_midi.c) */
#define FELUCCA_BIGSCREEN 1      /* bigscreen.c: the Deck's SMK SCREEN window (am_screen.c: over the helper link) */
#define FELUCCA_BT 0
#define FM1_CPU1_USED 0          /* one core */
#ifndef FELUCCA_ID
#define FELUCCA_ID "SMK-37 Elite_900"   /* package identity (build: -DFELUCCA_ID) */
#endif
/* the flash windows the HAL's guarded erase / program accept (hal/fm1_flash_map.h's FL_RANGE_OK takes an override
 * defined before it): the SMK map's, plus ARBI MIDI's settings sectors (am_store.c: AM_ST_LO..AM_ST_HI, in the
 * map's free window, asserted below), and its titles' (AM_TT_LO..AM_TT_HI, just below) */
#define AM_ST_WIN_LO 0x000F0000u                        /* (0xF0000..0xF1FFF the titles, 0xF2000.. the settings) */
#define AM_ST_WIN_HI 0x000F4000u
#define AM_PP_WIN_LO 0x000ED000u                        /* (stage 2p) the PATCH pages: 3 sectors (am_patch.c AM_PP_*) */
#define AM_PP_WIN_HI 0x000F0000u
#define AM_PS_WIN_LO 0x000FE000u                        /* .. their slot titles: the map's other free sector */
#define AM_PS_WIN_HI 0x000FF000u
#define AM_FL_OURS(off, n) (FL_IN(off, n, AM_ST_WIN_LO, AM_ST_WIN_HI) || FL_IN(off, n, AM_PP_WIN_LO, AM_PP_WIN_HI) || \
                            FL_IN(off, n, AM_PS_WIN_LO, AM_PS_WIN_HI))
#define FL_RANGE_OK(off, n) (FL_STORE_OK(off, n) || FL_IN(off, n, FL_OTA_LO, FL_OTA_HI) || FL_STOCKTAG_OK(off, n) ||                              AM_FL_OURS(off, n))
#define RING_PUBLISH() __asm__ volatile("" ::: "memory")   /* (core.h's) slot store before the index update */

/* ------------------------------------------------------------- HAL --- */
#include <stdint.h>
#include "fm1_time.h"
#include "fm1_sys.h"
#include "fm1_irq.h"
#include "fm1_guard.h"
#include "smk_input.h"           /* SMK-37: keys, buttons, encoders, LEDs, pads, faders, wheels */
#include "smk_compat.h"
#include "fm1_timer.h"
#include "fm1_lcd_hw.h"
#include "fm1_flash.h"
_Static_assert(FL_WIN_SAFE(AM_ST_WIN_LO, AM_ST_WIN_HI), "ARBI MIDI settings overlap a protected range");
_Static_assert(AM_ST_WIN_LO >= FL_SNDOV_HI && AM_ST_WIN_HI <= FL_USRRES_LO, "ARBI MIDI settings: in the free window, "
               "above ARBI MPE's sound store, below the stock resources");
_Static_assert(AM_ST_WIN_HI <= FL_OTA_LO || AM_ST_WIN_LO >= FL_OTA_HI, "ARBI MIDI settings overlap the OTA staging");
_Static_assert(FL_WIN_SAFE(AM_PP_WIN_LO, AM_PP_WIN_HI) && FL_WIN_SAFE(AM_PS_WIN_LO, AM_PS_WIN_HI),
               "the PATCH pages overlap a protected range");
_Static_assert(AM_PP_WIN_LO >= FL_SNDOV_HI && AM_PP_WIN_HI <= AM_ST_WIN_LO,
               "the PATCH pages: above ARBI MPE's sound store, below the titles");
_Static_assert(AM_PS_WIN_LO >= FL_USRRES_HI && AM_PS_WIN_HI <= FL_KEYMAC_LO,
               "the PATCH titles: between the stock resources and key_mac");
_Static_assert(AM_PS_WIN_HI <= FL_OTA_LO || AM_PS_WIN_LO >= FL_OTA_HI, "the PATCH titles overlap the OTA staging");

/* ----------------------------------------------------- base, display --- */
#include "libc.c"
#include "bigscreen.c"
#include "lcd.c"
#include "gfx.c"
#include "am_core.h"

/* ------------------------------------------------- USB, update path --- */
#include "am_usb.c"              /* build/arbi-midi/gen: firmware/src/usb.c, product "ARBI MIDI", + the HID mouse */
#include "am_hid.c"              /* the HID mouse's EP2 (am_hid.h: descriptors, report ring) */
static uint8_t flash_ok;                                /* JEDEC id matched at boot (am_main.c) */
static void audio_silence(void) {}                      /* (ota_hw.c: no audio buffer here) */
static int st_read(uint32_t off, void *dst, uint32_t n)   /* (storage_hw.c's, copied) 256-byte IRQ-off windows */
{
    uint8_t *d = dst;
    while (n) {
        uint32_t k = n > 256u ? 256u : n, f = irq_save();
        int rc = FL_FAR(fl_read_ram)(off, d, k);
        irq_restore(f);
        if (rc)
            return rc;
        off += k;
        d += k;
        n -= k;
    }
    return 0;
}
#define BOOTGUARD_MAGIC 0x42475244u                     /* (core.h's: two failed boots in a row -> UBOOT) */
struct { uint32_t magic, failed, pending; } bootguard __attribute__((section(".noinit")));   /* (ota_hw.c, am_main.c) */
#include "ota.c"
#include "ota_hw.c"

/* ------------------------------------------------------- ARBI MIDI --- */
static int am_fl_read(uint32_t off, void *dst, uint32_t n) { return st_read(off, dst, n); }
static int am_fl_erase(uint32_t off)                    /* the HAL's (FL_GUARD); IRQs off for the erase, ~50 ms */
{
    uint32_t took;
    if ((off & 0xFFFu) || !AM_FL_OURS(off, 0x1000u))
        return -8;
    return fl_erase4k(off, &took);
}
static int am_fl_prog(uint32_t off, const void *src, uint32_t n)
{
    if (!AM_FL_OURS(off, n))
        return -8;
    return fl_write(off, src, n);
}
#include "am_store.c"
#include "am_chord.c"
_Static_assert(AM_TT_LO == AM_ST_WIN_LO && AM_TT_HI == AM_ST_LO && AM_ST_HI == AM_ST_WIN_HI, "am_store.c's window");
#include "am_knob.c"
#include "am_proto_midi.c"
#include "am_proto_panel.c"
#include "am_proto_mcu.c"
#include "am_map.c"
#include "am_keys.c"             /* the scale-aware keybed, the velocity curves (stage 2k) */
#include "am_play.c"             /* the KEYS page: chords, their feel, the arpeggiator (stage 2o) */
#include "am_mouse.c"
#include "am_v2.c"               /* V2: the plugin action transport over the helper link */
#include "am_personality.c"
#include "am_patch.c"            /* the PATCH pages (stage 2p) */
_Static_assert(AM_PP_LO == AM_PP_WIN_LO && AM_PP_HI == AM_PP_WIN_HI && AM_PS_LO == AM_PS_WIN_LO && AM_PS_HI == AM_PS_WIN_HI,
               "am_patch.c's windows");
#include "am_ableton.c"          /* DAW MODE's ABLETON PUSH (the remote script SMK_AbletonPush) */
#include "am_battery.c"          /* Battery management: percentage, charging status */
#include "am_ui.c"
#include "am_screen.c"          /* the Deck's SMK SCREEN window: bigscreen.c's pictures over the helper link */
#include "am_enc.c"              /* the knobs' decoder, every frame (fast turns: no detents lost) */
#include "am_main.c"

